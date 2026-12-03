// Refreshes resource copies by content while protecting sources and concurrent synchronization.
#include "resources/ResourceSynchronizer.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <set>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

namespace ir {
namespace {

// Opens a binary resource stream and reports inaccessible source files.
std::ifstream openInput(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);

    if (!input) {
        throw std::runtime_error("Cannot read resource: " + path.string());
    }

    return input;
}

// Resolves available path components for consistent source and destination comparisons.
std::filesystem::path canonicalPath(const std::filesystem::path& path) {
    return std::filesystem::weakly_canonical(std::filesystem::absolute(path));
}

// Owns the synchronization directory and retains files when recovery fails.
class SynchronizationLock {
public:
    // Reserves an exclusive directory before staging any resource updates.
    explicit SynchronizationLock(std::filesystem::path directory)
        : directory_(std::move(directory)) {
        std::filesystem::create_directories(directory_.parent_path());

        if (!std::filesystem::create_directory(directory_)) {
            throw std::runtime_error("Resource synchronization is active or was interrupted: " +
                directory_.string() + ". Finish the other run or inspect this directory before retrying.");
        }
    }

    // Removes synchronization files unless recovery requires keeping them for inspection.
    ~SynchronizationLock() {
        if (!preserve_) {
            std::error_code error;
            std::filesystem::remove_all(directory_, error);
        }
    }

    SynchronizationLock(const SynchronizationLock&) = delete;
    SynchronizationLock& operator=(const SynchronizationLock&) = delete;

    // Keeps recovery files available after an unsuccessful resource restoration attempt.
    void preserve() noexcept {
        preserve_ = true;
    }

private:
    std::filesystem::path directory_;
    bool preserve_ = false;
};

// Tracks staged contents, backups, and publication progress for each changed resource.
struct StagedResource {
    std::filesystem::path destination;
    std::filesystem::path staged;
    std::filesystem::path backup;
    bool backedUp = false;
    bool published = false;
};

// Checks every resource mapping before allowing any destination to change.
void validateResources(
    const std::filesystem::path& lockDirectory, const std::vector<ResourceFile>& resources) {
    std::set<std::filesystem::path> sources;
    std::set<std::filesystem::path> destinations;
    const auto lock = canonicalPath(lockDirectory);

    for (const auto& resource : resources) {
        if (!std::filesystem::is_regular_file(resource.source)) {
            throw std::runtime_error("Required source resource is missing or not a regular file: " +
                resource.source.string() + ". Restore it or configure the intended resource source.");
        }

        sources.insert(canonicalPath(resource.source));
    }

    for (const auto& resource : resources) {
        const auto destination = canonicalPath(resource.destination);
        const auto relative = destination.lexically_relative(lock);

        if (relative.empty() || *relative.begin() != "..") {
            throw std::invalid_argument("A resource destination cannot be inside its synchronization lock.");
        }

        if (!destinations.insert(destination).second || sources.count(destination) != 0) {
            throw std::invalid_argument("Resource destinations must be unique and separate from sources: " +
                resource.destination.string());
        }

        if (std::filesystem::is_symlink(std::filesystem::symlink_status(resource.destination)) ||
            (std::filesystem::exists(resource.destination) &&
             !std::filesystem::is_regular_file(resource.destination))) {
            throw std::runtime_error("Resource destination must be a regular file: " +
                resource.destination.string());
        }

        if (std::filesystem::exists(resource.destination)) {
            for (const auto& source : sources) {
                if (std::filesystem::equivalent(source, resource.destination)) {
                    throw std::invalid_argument("A resource copy cannot overwrite an authoritative source.");
                }
            }
        }
    }
}

}

// Compares binary streams in bounded buffers without trusting timestamps or sizes alone.
bool sameFileContents(const std::filesystem::path& first, const std::filesystem::path& second) {
    auto firstInput = openInput(first);
    auto secondInput = openInput(second);
    std::array<char, 65536> firstBuffer{};
    std::array<char, 65536> secondBuffer{};

    while (true) {
        firstInput.read(firstBuffer.data(), static_cast<std::streamsize>(firstBuffer.size()));
        secondInput.read(secondBuffer.data(), static_cast<std::streamsize>(secondBuffer.size()));

        if (firstInput.bad() || secondInput.bad() ||
            (firstInput.fail() && !firstInput.eof()) || (secondInput.fail() && !secondInput.eof())) {
            throw std::runtime_error("Cannot finish comparing resources: " + first.string() +
                " and " + second.string());
        }

        if (firstInput.gcount() != secondInput.gcount() ||
            !std::equal(firstBuffer.begin(), firstBuffer.begin() + firstInput.gcount(), secondBuffer.begin())) {
            return false;
        }

        if (firstInput.gcount() == 0) {
            return true;
        }
    }
}

// Stages verified replacements before publishing changed resources under an exclusive lock.
SynchronizationReport ResourceSynchronizer::synchronize(
    const std::filesystem::path& lockDirectory, const std::vector<ResourceFile>& resources) const {
    if (resources.empty()) {
        return {};
    }

    validateResources(lockDirectory, resources);
    SynchronizationLock lock(lockDirectory);
    std::vector<StagedResource> changes;

    for (const auto& resource : resources) {
        if (std::filesystem::exists(resource.destination) &&
            sameFileContents(resource.source, resource.destination)) {
            continue;
        }

        const auto number = std::to_string(changes.size());
        const auto staged = lockDirectory / (number + ".new");
        std::filesystem::copy_file(resource.source, staged);

        // Verifies each staged copy matches its source before publishing begins.
        if (!sameFileContents(resource.source, staged)) {
            throw std::runtime_error("Source changed while copying: " + resource.source.string());
        }

        changes.push_back({resource.destination, staged, lockDirectory / (number + ".previous")});
    }

    for (const auto& change : changes) {
        std::filesystem::create_directories(change.destination.parent_path());
    }

    try {
        for (auto& change : changes) {
            if (std::filesystem::exists(change.destination)) {
                std::filesystem::rename(change.destination, change.backup);
                change.backedUp = true;
            }

            std::filesystem::rename(change.staged, change.destination);
            change.published = true;
        }
    } catch (...) {
        bool recoveryFailed = false;

        // Restores previous destinations in reverse order after a publication failure.
        for (auto change = changes.rbegin(); change != changes.rend(); ++change) {
            std::error_code error;

            if (change->published) {
                std::filesystem::remove(change->destination, error);
                recoveryFailed = recoveryFailed || static_cast<bool>(error);
            }

            if (change->backedUp) {
                error.clear();
                std::filesystem::rename(change->backup, change->destination, error);
                recoveryFailed = recoveryFailed || static_cast<bool>(error);
            }
        }

        if (recoveryFailed) {
            lock.preserve();
            throw std::runtime_error("Resource synchronization failed; recovery files remain in " +
                lockDirectory.string());
        }

        throw;
    }

    return {resources.size(), changes.size()};
}

}
