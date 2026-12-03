// This module validates document selections and creates stable names for uploaded files.
#include "input/CollectionSelection.h"
#include "input/InputValidation.h"

#include <algorithm>
#include <set>
#include <stdexcept>

namespace ir {
namespace {

// Accept supported text and TREC extensions before reading document contents.
bool supportedDocument(const std::filesystem::path& path) {
    const auto extension = lowercaseExtension(path);
    return extension.empty() || extension == ".txt" || extension == ".trec" || extension == ".sgm" ||
           extension == ".sgml";
}

}

// Resolve selected files and enforce uniqueness, format, and total size limits.
CollectionSelection selectCollectionFiles(const std::vector<std::filesystem::path>& paths) {
    if (paths.empty() || paths.size() > InputLimits::files) {
        throw std::runtime_error("Select between 1 and " + std::to_string(InputLimits::files) +
                                 " document files.");
    }

    CollectionSelection selected;
    std::set<std::filesystem::path> unique;
    std::uintmax_t totalBytes = 0;

    for (const auto& path : paths) {
        if (!supportedDocument(path)) {
            throw std::runtime_error("Unsupported document format: " + path.string() +
                                     ". Select text or TREC documents.");
        }

        const auto resolved = requireInputFile(path);

        if (!unique.insert(resolved).second) {
            throw std::runtime_error("The same file was selected more than once: " + path.string());
        }

        const auto bytes = std::filesystem::file_size(resolved);

        if (bytes > InputLimits::fileBytes || bytes > InputLimits::collectionBytes - totalBytes) {
            throw std::runtime_error("The collection exceeds the file or total input size limit.");
        }

        totalBytes += bytes;
        selected.files.push_back(resolved);
    }

    std::sort(selected.files.begin(), selected.files.end());
    return selected;
}

// Collect supported documents recursively while excluding hidden entries and symbolic links.
CollectionSelection selectCollectionFolder(const std::filesystem::path& directory) {
    const auto root = std::filesystem::canonical(directory);

    if (!std::filesystem::is_directory(root)) {
        throw std::runtime_error("Select an accessible document folder.");
    }

    std::vector<std::filesystem::path> files;
    std::size_t ignored = 0;
    std::size_t entries = 0;

    for (auto entry = std::filesystem::recursive_directory_iterator(root);
         entry != std::filesystem::recursive_directory_iterator(); ++entry) {
        if (++entries > 100000 || entry.depth() > 32) {
            throw std::runtime_error("Selected folder is too large or too deeply nested.");
        }

        const auto name = entry->path().filename().string();

        if ((!name.empty() && name.front() == '.') || entry->is_symlink()) {
            entry.disable_recursion_pending();
            ++ignored;
        } else if (entry->is_regular_file()) {
            if (supportedDocument(entry->path())) {
                files.push_back(entry->path());

                if (files.size() > InputLimits::files) {
                    throw std::runtime_error("The selected folder contains too many document files.");
                }
            } else {
                ++ignored;
            }
        }
    }

    auto selected = selectCollectionFiles(files);
    selected.rootDirectory = root;
    selected.ignoredEntries = ignored;
    return selected;
}

// Create a stable relative document name with unsafe bytes escaped.
std::string documentFileIdentifier(const std::filesystem::path& file, const std::filesystem::path& root) {
    const auto relative = root.empty() ? file.filename() : file.lexically_relative(root);

    if (relative.empty() || *relative.begin() == "..") {
        throw std::runtime_error("A selected document is outside the collection folder.");
    }

    // Encode reserved filename bytes so document identifiers remain valid output fields.
    constexpr char hexadecimal[] = "0123456789ABCDEF";
    std::string identifier;

    for (const char rawCharacter : relative.generic_u8string()) {
        const auto character = static_cast<unsigned char>(rawCharacter);
        if ((character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
            (character >= '0' && character <= '9') || character == '-' || character == '_' ||
            character == '.' || character == '/') {
            identifier += static_cast<char>(character);
        } else {
            identifier += '%';
            identifier += hexadecimal[character >> 4];
            identifier += hexadecimal[character & 15];
        }
    }

    return identifier;
}

}
