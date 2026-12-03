#pragma once

#include "text/PorterStemmer.h"
#include "text/TextAnalysis.h"

#include <filesystem>
#include <istream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace ir {

// Applies shared normalization, stopword removal, and stemming to searchable text.
class TextParser {
public:
    // Initializes reusable preprocessing rules from a supplied stopword input stream.
    explicit TextParser(std::istream& stopwordInput);

    // Creates a parser using stopwords loaded from the supplied file.
    static TextParser fromStopwordFile(const std::filesystem::path& path);

    // Returns retained stems using the same preprocessing rules as document indexing.
    std::vector<std::string> parseText(std::string_view text) const;
    // Returns retained stems and token decisions for detailed retrieval presentations.
    TextAnalysis analyzeText(std::string_view text) const;
    // Reports the number of distinct stopwords loaded into the parser.
    std::size_t stopwordCount() const noexcept;

private:
    std::unordered_set<std::string> stopwords_;
    PorterStemmer stemmer_;
};

}
