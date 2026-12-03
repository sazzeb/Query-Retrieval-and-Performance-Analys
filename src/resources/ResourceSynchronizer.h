// Declares content comparison and coordinated publication of changed resource copies.
#pragma once

#include "resources/ResourceCatalog.h"

#include <cstddef>

namespace ir {

// Reports how many resource mappings were checked and refreshed.
struct SynchronizationReport {
    std::size_t checkedFiles = 0;
    std::size_t updatedFiles = 0;
};

// Compares complete binary contents and reports failures during file reading.
bool sameFileContents(const std::filesystem::path& first, const std::filesystem::path& second);

// Synchronizes resource copies with input protection and recoverable staged publication.
class ResourceSynchronizer {
public:
    // Refreshes changed resources while holding the requested synchronization directory lock.
    SynchronizationReport synchronize(
        const std::filesystem::path& lockDirectory,
        const std::vector<ResourceFile>& resources) const;
};

}
