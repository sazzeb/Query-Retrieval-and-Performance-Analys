// This module summarizes query effectiveness and selects the main ranking output.
#include "application/RunSummary.h"

#include <stdexcept>

namespace ir {

// Average effectiveness across all topics while requiring consistent evaluation cutoffs.
RunSummary summarizeRun(const QueryRun& run) {
    if (run.topics.empty()) {
        throw std::invalid_argument("Cannot summarize an empty query run.");
    }

    RunSummary summary;
    summary.topics = run.topics.size();
    summary.cutoff = run.topics.front().metrics.value().cutoff;

    for (const auto& topic : run.topics) {
        const auto& metrics = topic.metrics.value();

        if (metrics.cutoff != summary.cutoff) {
            throw std::invalid_argument("Evaluation cutoffs must agree within a run.");
        }

        summary.precision += metrics.precision;
        summary.recall += metrics.recall;
        summary.precisionAtCutoff += metrics.precisionAtCutoff;
        summary.recallAtCutoff += metrics.recallAtCutoff;
        summary.meanAveragePrecision += metrics.averagePrecision;
    }

    const auto count = static_cast<double>(summary.topics);
    summary.precision /= count;
    summary.recall /= count;
    summary.precisionAtCutoff /= count;
    summary.recallAtCutoff /= count;
    summary.meanAveragePrecision /= count;
    return summary;
}

// Prefer title rankings when available, otherwise use the first selected setting.
const QueryRun& primaryRun(const std::vector<QueryRun>& runs) {
    if (runs.empty()) {
        throw std::invalid_argument("A primary result requires at least one query run.");
    }

    for (const auto& run : runs) {
        if (run.mode == QueryMode::title) {
            return run;
        }
    }

    return runs.front();
}

}
