// Declares input validation helpers and bounded resource limits for uploads.
#pragma once

#include <cstddef>
#include <filesystem>
#include <string>

namespace ir {

// Centralizes byte and record limits used across upload processing.
struct InputLimits {
    static constexpr std::size_t queryBytes = 8 * 1024 * 1024;
    static constexpr std::size_t fileBytes = 64 * 1024 * 1024;
    static constexpr std::size_t collectionBytes = 256 * 1024 * 1024;
    static constexpr std::size_t recordBytes = 8 * 1024 * 1024;
    static constexpr std::size_t files = 4096;
    static constexpr std::size_t documents = 100000;
    static constexpr std::size_t queries = 10000;
};

// Requires a readable regular file and returns its canonical path.
std::filesystem::path requireInputFile(const std::filesystem::path& path);
// Reads bounded text contents while rejecting unsupported binary input data.
std::string readInputText(const std::filesystem::path& path, std::size_t maximumBytes);
// Returns a lowercase extension for consistent supported file checks.
std::string lowercaseExtension(const std::filesystem::path& path);

}
