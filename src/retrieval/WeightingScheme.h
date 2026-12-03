// Defines reusable term frequency transformations and optional query title emphasis.
#pragma once

#include <string>

namespace ir {

// Selects either raw or logarithmic transformation of term frequencies.
enum class TermWeighting { raw, logarithmic };

// Combines a frequency transformation with the query title contribution multiplier.
struct WeightingScheme {
    TermWeighting termFrequency = TermWeighting::raw;
    unsigned titleMultiplier = 1;
};

// Transforms a frequency according to the selected weighting scheme.
double weightedFrequency(double frequency, TermWeighting scheme);
// Returns a stable descriptive label for the selected weighting combination.
std::string weightingName(const WeightingScheme& scheme);

}
