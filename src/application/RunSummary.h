// Declares equal topic summaries and selection of the primary ranking setting.
#pragma once

#include "application/QueryRun.h"

namespace ir {

// Stores average effectiveness metrics with the topic count and evaluation cutoff.
struct RunSummary {
    std::size_t topics = 0;
    std::size_t cutoff = 0;
    double precision = 0.0;
    double recall = 0.0;
    double precisionAtCutoff = 0.0;
    double recallAtCutoff = 0.0;
    double meanAveragePrecision = 0.0;
};

// Averages evaluated topic metrics with equal weight for every query.
RunSummary summarizeRun(const QueryRun& run);
// Selects title results when available, otherwise the first completed query setting.
const QueryRun& primaryRun(const std::vector<QueryRun>& runs);

}
