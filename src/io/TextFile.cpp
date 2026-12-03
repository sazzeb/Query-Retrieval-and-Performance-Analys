// Provides shared text reading, whitespace trimming, and strict value validation.
#include "io/TextFile.h"

#include <charconv>
#include <fstream>
#include <stdexcept>
#include <system_error>

namespace ir {

// Reads normalized lines and attaches file locations to parsing failures.
void readTextLines(const std::filesystem::path& path, const LineConsumer& consume) {
    std::ifstream input(path, std::ios::binary);

    if (!input) {
        throw std::runtime_error("Cannot open input: " + path.string());
    }

    std::string line;
    std::size_t lineNumber = 0;

    while (std::getline(input, line)) {
        ++lineNumber;

        // Removes an optional byte order mark before processing the first line.
        if (lineNumber == 1 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) {
            line.erase(0, 3);
        }

        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        try {
            consume(line, lineNumber);
        } catch (const std::exception& error) {
            throw std::runtime_error(
                path.string() + ":" + std::to_string(lineNumber) + ": " + error.what());
        }
    }

    if (input.bad() || (input.fail() && !input.eof())) {
        throw std::runtime_error("Cannot finish reading: " + path.string());
    }
}

// Returns text without surrounding spaces, tabs, or line ending characters.
std::string trim(std::string_view value) {
    constexpr std::string_view whitespace = " \t\r\n";
    const auto first = value.find_first_not_of(whitespace);

    if (first == std::string_view::npos) {
        return {};
    }

    const auto last = value.find_last_not_of(whitespace);
    return std::string(value.substr(first, last - first + 1));
}

// Parses a complete unsigned integer and enforces the configured zero policy.
std::uint64_t parseUnsigned(std::string_view value, bool allowZero) {
    if (value.empty()) {
        throw std::invalid_argument("An unsigned integer cannot be empty.");
    }

    std::uint64_t number = 0;
    const auto result = std::from_chars(value.data(), value.data() + value.size(), number);

    if (result.ec != std::errc{} || result.ptr != value.data() + value.size() ||
        (!allowZero && number == 0)) {
        throw std::invalid_argument("Invalid unsigned integer: " + std::string(value));
    }

    return number;
}

// Rejects empty identifiers containing whitespace, control characters, or markup delimiters.
bool isRecordName(std::string_view value) {
    if (value.empty()) {
        return false;
    }

    for (char rawCharacter : value) {
        const auto character = static_cast<unsigned char>(rawCharacter);

        if (character <= 32 || character == 127 || character == '<' || character == '>') {
            return false;
        }
    }

    return true;
}

}
