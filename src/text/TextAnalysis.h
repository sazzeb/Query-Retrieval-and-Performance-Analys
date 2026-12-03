// Preserves token processing decisions alongside retained stems for retrieval explanations.
#pragma once

#include <string>
#include <vector>

namespace ir {

// Records whether a token survives preprocessing or why it was discarded.
enum class TokenDisposition { retained, stopword, containsDigit };

// Stores normalized token text, its stem, and the preprocessing decision.
struct TokenAnalysis {
    std::string normalizedText;
    std::string stem;
    TokenDisposition disposition;
};

// Groups retained terms with detailed token records from the same input.
struct TextAnalysis {
    std::vector<std::string> terms;
    std::vector<TokenAnalysis> tokens;
};

}
