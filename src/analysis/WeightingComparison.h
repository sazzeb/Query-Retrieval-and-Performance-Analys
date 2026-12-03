// Declares optional weighting experiments that retain the original baseline results.
#pragma once

#include "analysis/AnalysisService.h"
#include "application/QueryRun.h"

namespace ir {

// Carries the experiment report alongside its total processing duration.
struct WeightingComparison {
    std::string report;
    double processingSeconds = 0.0;
};

// Compares alternative weighting schemes against the supplied baseline query runs.
WeightingComparison compareWeightingSchemes(const PreparedAnalysis& analysis,
    const std::vector<QueryRun>& baseline);

}
