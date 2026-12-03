// Declares document selection and stable identifier generation for uploaded collections.
#pragma once

#include <filesystem>
#include <vector>

namespace ir {

// Carries accepted files, their identifier root, and ignored entry counts.
struct CollectionSelection {
    std::vector<std::filesystem::path> files;
    std::filesystem::path rootDirectory;
    std::size_t ignoredEntries = 0;
};

// Validates explicitly selected document files and determines their shared root.
CollectionSelection selectCollectionFiles(const std::vector<std::filesystem::path>& paths);
// Collects supported documents recursively while skipping unsuitable folder entries.
CollectionSelection selectCollectionFolder(const std::filesystem::path& directory);
// Creates a stable encoded document identifier from its relative file path.
std::string documentFileIdentifier(const std::filesystem::path& file, const std::filesystem::path& root);

}
