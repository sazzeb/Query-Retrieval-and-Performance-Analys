// This module reads document markup and decodes supported text entities.
#include "input/MarkupText.h"

#include <charconv>
#include <stdexcept>

namespace ir {

// Read one bounded markup segment while respecting comments and quoted values.
std::string readMarkup(std::istream& input) {
    std::string markup;
    char character = 0;
    char quote = 0;

    while (input.get(character)) {
        markup += character;

        if (markup.size() > 4096) {
            throw std::runtime_error("TREC markup exceeds 4096 bytes.");
        }

        if (markup.compare(0, 3, "!--") == 0) {
            if (markup.size() >= 5 && markup.compare(markup.size() - 3, 3, "-->") == 0) {
                return markup;
            }
        } else if (quote != 0) {
            if (character == quote) {
                quote = 0;
            }
        } else if (character == '\'' || character == '"') {
            quote = character;
        } else if (character == '>') {
            return markup;
        }
    }

    throw std::runtime_error("Unclosed TREC markup.");
}

// Decode supported entities and separate unsupported values with whitespace.
std::string decodeTextEntities(const std::string& text) {
    std::string decoded;

    for (std::size_t index = 0; index < text.size(); ++index) {
        if (text[index] != '&') {
            decoded += text[index];
            continue;
        }

        const auto end = text.find(';', index + 1);

        if (end == std::string::npos || end - index > 16) {
            decoded += ' ';
            continue;
        }

        const auto entity = text.substr(index + 1, end - index - 1);

        if (entity == "amp") {
            decoded += '&';
        } else if (entity == "lt") {
            decoded += '<';
        } else if (entity == "gt") {
            decoded += '>';
        } else if (entity == "quot") {
            decoded += '"';
        } else if (entity == "apos") {
            decoded += '\'';
        } else if (!entity.empty() && entity.front() == '#') {
            // Interpret numeric entities only when their values fit supported ASCII characters.
            const bool hexadecimal = entity.size() > 2 && (entity[1] == 'x' || entity[1] == 'X');
            const auto digits = entity.substr(hexadecimal ? 2 : 1);
            unsigned value = 0;
            const auto parsed =
                std::from_chars(digits.data(), digits.data() + digits.size(), value, hexadecimal ? 16 : 10);
            decoded += parsed.ec == std::errc{} && parsed.ptr == digits.data() + digits.size() && value > 0 &&
                               value < 128
                           ? static_cast<char>(value)
                           : ' ';
        } else {
            decoded += ' ';
        }

        index = end;
    }

    return decoded;
}

}
