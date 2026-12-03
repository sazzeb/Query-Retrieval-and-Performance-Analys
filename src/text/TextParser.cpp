// This module shares token normalization between document indexing and query processing.
#include "text/TextParser.h"

#include <fstream>
#include <stdexcept>
#include <utility>

namespace ir {
namespace {

// Recognize English alphabetic characters without depending on system locale settings.
bool isLetter(unsigned char character) {
    return (character >= 'A' && character <= 'Z') ||
        (character >= 'a' && character <= 'z');
}

// Convert uppercase English letters while preserving all other character values.
char lowercase(unsigned char character) {
    return static_cast<char>(character >= 'A' && character <= 'Z'
        ? character + ('a' - 'A') : character);
}

}

// Load normalized stopwords into a reusable set for token filtering.
TextParser::TextParser(std::istream& stopwordInput) {
    std::string word;

    while (stopwordInput >> word) {
        if (word.compare(0, 3, "\xEF\xBB\xBF") == 0) {
            word.erase(0, 3);
        }

        for (char& character : word) {
            character = lowercase(static_cast<unsigned char>(character));
        }

        if (!word.empty()) {
            stopwords_.insert(word);
        }
    }

    if (stopwordInput.bad() || (stopwordInput.fail() && !stopwordInput.eof())) {
        throw std::runtime_error("Cannot read stopwords.");
    }
}

// Open the stopword source and construct a configured text parser.
TextParser TextParser::fromStopwordFile(const std::filesystem::path& path) {
    std::ifstream input(path);

    if (!input) {
        throw std::runtime_error("Cannot open stopwords: " + path.string());
    }

    return TextParser(input);
}

// Return retained stems using the same preprocessing pipeline as detailed analysis.
std::vector<std::string> TextParser::parseText(std::string_view text) const {
    return analyzeText(text).terms;
}

// Normalize tokens and retain explanations for accepted or discarded words.
TextAnalysis TextParser::analyzeText(std::string_view text) const {
    TextAnalysis analysis;
    std::string token;
    bool containsDigit = false;

    // Classify the completed token before resetting its temporary parsing state.
    const auto finishToken = [&] {
        if (!token.empty()) {
            if (containsDigit) {
                analysis.tokens.push_back({token, {}, TokenDisposition::containsDigit});
            } else if (stopwords_.count(token) != 0) {
                analysis.tokens.push_back({token, {}, TokenDisposition::stopword});
            } else {
                auto stem = stemmer_.stemWord(token);
                analysis.terms.push_back(stem);
                analysis.tokens.push_back({token, std::move(stem), TokenDisposition::retained});
            }
        }

        token.clear();
        containsDigit = false;
    };

    for (char rawCharacter : text) {
        const auto character = static_cast<unsigned char>(rawCharacter);
        const bool digit = character >= '0' && character <= '9';

        if (isLetter(character) || digit) {
            if (token.size() >= 4096) {
                throw std::runtime_error("Token exceeds 4096 bytes.");
            }

            token.push_back(lowercase(character));
            containsDigit = containsDigit || digit;
        } else {
            finishToken();
        }
    }

    finishToken();
    return analysis;
}

// Expose the loaded stopword count for collection summaries and presentations.
std::size_t TextParser::stopwordCount() const noexcept {
    return stopwords_.size();
}

}
