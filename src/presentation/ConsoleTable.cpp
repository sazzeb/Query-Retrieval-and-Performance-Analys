// Formats readable console tables and bounded previews for analysis presentations.
#include "presentation/ConsoleTable.h"

#include <algorithm>
#include <iomanip>
#include <locale>
#include <ostream>
#include <sstream>
#include <stdexcept>

namespace ir {
namespace {

// Limits cell width and replaces control characters with printable spaces.
std::string displayCell(const std::string& value) {
    std::string text = value.size() > 36 ? value.substr(0, 33) + "..." : value;

    for (char& character : text) {
        const auto byte = static_cast<unsigned char>(character);

        if (byte < 32 || byte == 127) {
            character = ' ';
        }
    }

    return text;
}

}

// Formats decimal values consistently using the requested number of fractional digits.
std::string formatNumber(double value, int precision) {
    std::ostringstream output;
    output.imbue(std::locale::classic());
    output << std::fixed << std::setprecision(precision) << value;
    return output.str();
}

// Converts fractional metrics into percentages with three decimal places.
std::string formatPercentage(double value) {
    return formatNumber(100.0 * value, 3) + "%";
}

// Aligns sanitized table cells after checking every row has matching columns.
void writeConsoleTable(
    std::ostream& output, const std::vector<std::string>& headings,
    const std::vector<std::vector<std::string>>& rows) {
    std::vector<std::size_t> widths;

    for (const auto& heading : headings) {
        widths.push_back(displayCell(heading).size());
    }

    for (const auto& row : rows) {
        if (row.size() != headings.size()) {
            throw std::invalid_argument("Console table column counts must match.");
        }

        for (std::size_t column = 0; column < row.size(); ++column) {
            widths[column] = std::max(widths[column], displayCell(row[column]).size());
        }
    }

    // Pads each displayed cell to its computed column width.
    const auto writeRow = [&](const std::vector<std::string>& row) {
        for (std::size_t column = 0; column < row.size(); ++column) {
            const auto cell = displayCell(row[column]);
            output << cell << std::string(widths[column] - cell.size(), ' ')
                   << (column + 1 == row.size() ? "\n" : " | ");
        }
    };

    writeRow(headings);

    for (std::size_t column = 0; column < widths.size(); ++column) {
        output << std::string(widths[column], '-')
               << (column + 1 == widths.size() ? "\n" : "-+-");
    }

    for (const auto& row : rows) {
        writeRow(row);
    }

    if (rows.empty()) {
        output << "(none)\n";
    }
}

// Displays a bounded token list while reporting any omitted tokens.
void writeTokenPreview(
    std::ostream& output, const std::string& label,
    const std::vector<std::string>& tokens) {
    output << label << " (" << tokens.size() << "):";
    const auto count = std::min(tokens.size(), std::size_t{40});

    for (std::size_t position = 0; position < count; ++position) {
        output << ' ' << displayCell(tokens[position]);
    }

    if (tokens.size() > count) {
        output << " ... [" << tokens.size() - count << " more]";
    } else if (tokens.empty()) {
        output << " (none)";
    }

    output << '\n';
}

}
