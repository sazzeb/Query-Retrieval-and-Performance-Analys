// Declares shared markup and entity handling for structured document input.
#pragma once

#include <istream>
#include <string>

namespace ir {

// Reads a complete markup tag while enforcing input structure limits.
std::string readMarkup(std::istream& input);
// Converts supported text entities into characters used by text preprocessing.
std::string decodeTextEntities(const std::string& text);

}
