#include "retrieval/CosineScore.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace ir {

// Checks mathematical bounds before permitting a small numerical boundary adjustment.
double validatedCosineScore(double score) {
    constexpr double boundaryTolerance = 1e-12;
    if (!std::isfinite(score) || score < -boundaryTolerance || score > 1.0 + boundaryTolerance) {
        throw std::runtime_error("Invalid cosine score: expected a finite value between zero and one.");
    }
    return std::clamp(score, 0.0, 1.0);
}

}
