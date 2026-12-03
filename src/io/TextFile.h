// Declares reusable line reading and validation helpers for project text formats.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

namespace ir {

// Receives each normalized input line with its original line number.
using LineConsumer = std::function<void(const std::string&, std::size_t)>;

// Reads normalized text lines and reports parsing errors with file locations.
void readTextLines(const std::filesystem::path& path, const LineConsumer& consume);
// Removes surrounding whitespace while preserving characters inside the input text.
std::string trim(std::string_view value);
// Validates complete unsigned integers with an explicit policy for zero values.
std::uint64_t parseUnsigned(std::string_view value, bool allowZero = false);
// Checks whether an identifier excludes whitespace, control characters, and markup delimiters.
bool isRecordName(std::string_view value);

}
