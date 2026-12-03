#pragma once

#include "application/RunOptions.h"

#include <string>

namespace ir {

// Rejects evaluation settings that would truncate the requested supplementary ranking.
void validateEvaluationSettings(const RunOptions& options);

// Describes primary and supplementary evaluation scopes consistently across application workflows.
std::string evaluationDescription(const RunOptions& options);

}
