#pragma once

namespace ir {

// Rejects invalid cosine values and corrects only negligible floating point drift.
double validatedCosineScore(double score);

}
