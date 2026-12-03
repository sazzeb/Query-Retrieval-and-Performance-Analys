#pragma once

#include "index/CollectionIndex.h"

#include <filesystem>

namespace ir {

// Loads collection files and verifies forward and inverted index consistency.
class IndexReader {
public:
    // Returns a validated collection assembled from the specified index directory.
    CollectionIndex read(const std::filesystem::path& directory) const;
};

}
