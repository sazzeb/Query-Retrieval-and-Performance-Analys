// Groups query results, effectiveness metrics, traversal counts, and processing timings.
#pragma once

#include "evaluation/RetrievalEvaluator.h"
#include "query/QueryTopic.h"
#include "retrieval/VectorSpaceRetriever.h"

#include <optional>
#include <string>
#include <vector>

namespace ir {

// Tracks query processing phases separately from presentation and file writing.
struct QueryTiming {
    double preparationSeconds = 0.0;
    double retrievalSeconds = 0.0;
    double evaluationSeconds = 0.0;

    // Sums query preparation, retrieval, and evaluation durations for one execution.
    double totalSeconds() const noexcept {
        return preparationSeconds + retrievalSeconds + evaluationSeconds;
    }
};

// Stores one topic ranking with optional evaluation and measured execution details.
struct TopicRun {
    std::string topicId;
    std::vector<SearchResult> results;
    std::optional<EvaluationMetrics> metrics;
    QueryTiming timing;
    RetrievalStatistics statistics;
};

// Groups topic results produced under the same query field setting.
struct QueryRun {
    QueryMode mode;
    std::vector<TopicRun> topics;
};

}
