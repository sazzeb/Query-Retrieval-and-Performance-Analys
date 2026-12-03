#pragma once

#include <string>

namespace ir {

// Provides reusable English word stemming using the Porter suffix rules.
class PorterStemmer {
public:
    // Returns the stem produced by applying the supported Porter transformations.
    std::string stemWord(std::string word) const;
};

}
