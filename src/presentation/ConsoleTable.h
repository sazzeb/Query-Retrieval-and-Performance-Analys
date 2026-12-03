// Declares consistent numeric formatting and bounded console table display helpers.
#pragma once

#include <iosfwd>
#include <string>
#include <vector>

namespace ir {

// Formats a decimal value with the requested fixed fractional precision.
std::string formatNumber(double value, int precision = 6);
// Formats a fractional metric as a percentage for presentation.
std::string formatPercentage(double value);
// Writes aligned columns after validating that each row matches the headings.
void writeConsoleTable(
    std::ostream& output,
    const std::vector<std::string>& headings,
    const std::vector<std::vector<std::string>>& rows);
// Displays a bounded selection of tokens with their total count.
void writeTokenPreview(
    std::ostream& output, const std::string& label,
    const std::vector<std::string>& tokens);

}
