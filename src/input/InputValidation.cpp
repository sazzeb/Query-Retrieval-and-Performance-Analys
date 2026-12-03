// This module checks input accessibility, content limits, and supported text bytes.
#include "input/InputValidation.h"
#include "io/TextFile.h"

#include <array>
#include <fstream>
#include <stdexcept>

namespace ir {

// Require a readable regular file and return its canonical path.
std::filesystem::path requireInputFile(const std::filesystem::path& path) {
    if (!std::filesystem::is_regular_file(path)) {
        throw std::runtime_error("Select an accessible regular file: " + path.string());
    }

    std::ifstream input(path, std::ios::binary);

    if (!input) {
        throw std::runtime_error("Cannot read selected file: " + path.string());
    }

    return std::filesystem::canonical(path);
}

// Read bounded text while rejecting empty content and unsupported control bytes.
std::string readInputText(const std::filesystem::path& path, std::size_t maximumBytes) {
    const auto resolved = requireInputFile(path);

    if (std::filesystem::file_size(resolved) > maximumBytes) {
        throw std::runtime_error("Input exceeds the " + std::to_string(maximumBytes) +
                                 " byte limit: " + path.string());
    }

    std::ifstream input(resolved, std::ios::binary);
    std::string content;
    std::array<char, 16384> buffer{};

    // Enforce size limits during reading because files may change after validation.
    while (input.read(buffer.data(), static_cast<std::streamsize>(buffer.size())) || input.gcount() > 0) {
        const auto count = static_cast<std::size_t>(input.gcount());

        if (count > maximumBytes - content.size()) {
            throw std::runtime_error("Input grew beyond its size limit: " + path.string());
        }

        content.append(buffer.data(), count);
    }

    if (input.bad() || (input.fail() && !input.eof())) {
        throw std::runtime_error("Cannot finish reading: " + path.string());
    }

    if (content.compare(0, 3, "\xEF\xBB\xBF") == 0) {
        content.erase(0, 3);
    }

    for (const char rawCharacter : content) {
        const auto character = static_cast<unsigned char>(rawCharacter);
        if ((character < 32 && character != '\t' && character != '\n' && character != '\r') ||
            character == 127) {
            throw std::runtime_error("Input contains binary or unsupported control bytes: " + path.string());
        }
    }

    if (trim(content).empty()) {
        throw std::runtime_error("The selected text file is empty: " + path.string());
    }

    return content;
}

// Normalize filename extensions without changing the selected file path.
std::string lowercaseExtension(const std::filesystem::path& path) {
    auto extension = path.extension().string();

    for (auto& character : extension) {
        if (character >= 'A' && character <= 'Z') {
            character = static_cast<char>(character + ('a' - 'A'));
        }
    }

    return extension;
}

}
