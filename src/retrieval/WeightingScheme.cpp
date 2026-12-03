// This module defines frequency transformations and names for weighting experiments.
#include "retrieval/WeightingScheme.h"

#include <cmath>
#include <stdexcept>

namespace ir {

// Transform a nonnegative frequency while rejecting unsupported or invalid values.
double weightedFrequency(double frequency, TermWeighting scheme) {
    if (!std::isfinite(frequency) || frequency < 0.0) {
        throw std::invalid_argument("Term frequency must be finite and nonnegative.");
    }
    switch (scheme) {
        case TermWeighting::raw:
            return frequency;
        case TermWeighting::logarithmic:
            return frequency == 0.0 ? 0.0 : 1.0 + std::log10(frequency);
    }
    throw std::invalid_argument("Unknown term weighting scheme.");
}

// Validate the weighting settings and produce a consistent experiment label.
std::string weightingName(const WeightingScheme& scheme) {
    weightedFrequency(1.0, scheme.termFrequency);
    if (scheme.titleMultiplier == 0 || scheme.titleMultiplier > 100) {
        throw std::invalid_argument("Title multiplier must be between 1 and 100.");
    }
    return std::string(scheme.termFrequency == TermWeighting::raw ? "raw" : "log") +
        "_title_" + std::to_string(scheme.titleMultiplier);
}

}
