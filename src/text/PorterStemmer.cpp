// This module reduces English words using the established Porter stemming stages.
#include "text/PorterStemmer.h"

#include <initializer_list>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace ir {
namespace {

// Classify letters while handling alternating vowel behavior in consecutive y characters.
bool isConsonant(std::string_view word, std::size_t position) {
    bool inverted = false;

    while (position > 0 && word[position] == 'y') {
        inverted = !inverted;
        --position;
    }

    const bool consonant =
        std::string_view("aeiou").find(word[position]) == std::string_view::npos;
    return inverted ? !consonant : consonant;
}

// Count vowel followed by consonant groups within the candidate stem.
std::size_t measure(std::string_view word) {
    std::size_t groups = 0;
    bool previousWasVowel = false;

    for (std::size_t position = 0; position < word.size(); ++position) {
        const bool consonant = isConsonant(word, position);

        if (consonant && previousWasVowel) {
            ++groups;
        }

        previousWasVowel = !consonant;
    }

    return groups;
}

// Check whether the candidate stem contains at least one vowel.
bool containsVowel(std::string_view word) {
    for (std::size_t position = 0; position < word.size(); ++position) {
        if (!isConsonant(word, position)) {
            return true;
        }
    }

    return false;
}

// Check the ending without accessing characters outside the supplied word.
bool endsWith(std::string_view word, std::string_view suffix) {
    return word.size() >= suffix.size() &&
        word.substr(word.size() - suffix.size()) == suffix;
}

// Recognize repeated final consonants used by the inflection reduction rules.
bool endsWithDoubleConsonant(std::string_view word) {
    return word.size() >= 2 && word.back() == word[word.size() - 2] &&
        isConsonant(word, word.size() - 1);
}

// Detect final consonant vowel consonant patterns excluding specific ending letters.
bool endsWithShortSyllable(std::string_view word) {
    if (word.size() < 3) {
        return false;
    }

    const auto last = word.size() - 1;
    return isConsonant(word, last) && !isConsonant(word, last - 1) &&
        isConsonant(word, last - 2) &&
        std::string_view("wxy").find(word.back()) == std::string_view::npos;
}

// Reduce plurals and verb endings before processing longer derivational suffixes.
void reduceInflections(std::string& word) {
    if (endsWith(word, "sses")) {
        word.resize(word.size() - 2);
    } else if (endsWith(word, "ies")) {
        word.replace(word.size() - 3, 3, "i");
    } else if (endsWith(word, "s") && !endsWith(word, "ss")) {
        word.pop_back();
    }

    if (endsWith(word, "eed")) {
        if (measure(std::string_view(word).substr(0, word.size() - 3)) > 0) {
            word.pop_back();
        }
    } else {
        const std::size_t suffixLength = endsWith(word, "ed") ? 2 :
            (endsWith(word, "ing") ? 3 : 0);
        const auto stem = std::string_view(word).substr(0, word.size() - suffixLength);

        if (suffixLength > 0 && containsVowel(stem)) {
            word.resize(stem.size());

            if (endsWith(word, "at") || endsWith(word, "bl") || endsWith(word, "iz")) {
                word += 'e';
            } else if (endsWithDoubleConsonant(word)) {
                if (std::string_view("lsz").find(word.back()) == std::string_view::npos) {
                    word.pop_back();
                }
            } else if (measure(word) == 1 && endsWithShortSyllable(word)) {
                word += 'e';
            }
        }
    }

    if (endsWith(word, "y") &&
        containsVowel(std::string_view(word).substr(0, word.size() - 1))) {
        word.back() = 'i';
    }
}

using SuffixRule = std::pair<std::string_view, std::string_view>;

// Apply the first matching replacement when the stem measure permits.
void replaceSuffix(
    std::string& word,
    std::initializer_list<SuffixRule> rules) {
    for (const auto& [suffix, replacement] : rules) {
        if (!endsWith(word, suffix)) {
            continue;
        }

        const auto stemLength = word.size() - suffix.size();

        if (measure(std::string_view(word).substr(0, stemLength)) > 0) {
            word.replace(stemLength, suffix.size(), replacement);
        }

        return;
    }
}

// Remove eligible derivational endings while preserving the required stem structure.
void removeDerivationalSuffix(std::string& word) {
    for (const std::string_view suffix : {
            "al", "ance", "ence", "er", "ic", "able", "ible", "ant",
            "ement", "ment", "ent", "ion", "ou", "ism", "ate", "iti",
            "ous", "ive", "ize"}) {
        if (!endsWith(word, suffix)) {
            continue;
        }

        const auto stem = std::string_view(word).substr(0, word.size() - suffix.size());

        if (suffix == "ion" && (stem.empty() ||
            (stem.back() != 's' && stem.back() != 't'))) {
            return;
        }

        if (measure(stem) > 1) {
            word.resize(stem.size());
        }

        return;
    }
}

// Remove eligible final letters after earlier suffix processing has completed.
void finishStem(std::string& word) {
    if (endsWith(word, "e")) {
        const auto stem = std::string_view(word).substr(0, word.size() - 1);
        const auto stemMeasure = measure(stem);

        if (stemMeasure > 1 || (stemMeasure == 1 && !endsWithShortSyllable(stem))) {
            word.pop_back();
        }
    }

    if (endsWith(word, "ll") && measure(word) > 1) {
        word.pop_back();
    }
}

}

// Validate lowercase input and apply the ordered Porter transformation stages.
std::string PorterStemmer::stemWord(std::string word) const {
    if (word.find_first_not_of("abcdefghijklmnopqrstuvwxyz") != std::string::npos) {
        throw std::invalid_argument("The stemmer requires lowercase English letters.");
    }

    if (word.size() <= 2) {
        return word;
    }

    reduceInflections(word);
    replaceSuffix(word, {
        {"ational", "ate"}, {"tional", "tion"}, {"enci", "ence"},
        {"anci", "ance"}, {"izer", "ize"}, {"bli", "ble"},
        {"alli", "al"}, {"entli", "ent"}, {"eli", "e"}, {"ousli", "ous"},
        {"ization", "ize"}, {"ation", "ate"}, {"ator", "ate"},
        {"alism", "al"}, {"iveness", "ive"}, {"fulness", "ful"},
        {"ousness", "ous"}, {"aliti", "al"}, {"iviti", "ive"},
        {"biliti", "ble"}, {"logi", "log"}
    });
    replaceSuffix(word, {
        {"icate", "ic"}, {"ative", ""}, {"alize", "al"},
        {"iciti", "ic"}, {"ical", "ic"}, {"ful", ""}, {"ness", ""}
    });
    removeDerivationalSuffix(word);
    finishStem(word);
    return word;
}

}
