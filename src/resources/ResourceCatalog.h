// Defines configured resource locations and mappings between authoritative and runtime files.
#pragma once

#include <filesystem>
#include <vector>

namespace ir {

// Identifies resource categories required by different analysis execution settings.
enum class ResourceKind { index, topics, judgments, stopwords };

// Describes one authoritative source and its intended synchronized destination.
struct ResourceFile {
    std::filesystem::path source;
    std::filesystem::path destination;
    ResourceKind kind;
};

// Stores project, runtime, and optional dataset resource directory locations.
struct ResourceCatalog {
    std::filesystem::path projectResources;
    std::filesystem::path runtimeResources;
    std::filesystem::path datasetDirectory;

    // Returns resource mappings needed to maintain project and runtime copies.
    std::vector<ResourceFile> files() const;
};

// Creates the resource catalog from configured build directory definitions.
ResourceCatalog configuredResources();

}
