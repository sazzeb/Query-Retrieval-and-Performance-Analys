// Runs prepared queries and measures retrieval separately from optional evaluation.
#include "analysis/QueryExecution.h"

#include <chrono>

namespace ir {

// Collects ranked matches, traversal statistics, and metrics for one query.
TopicRun retrieveTopic(const PreparedAnalysis& analysis, const VectorSpaceRetriever& retriever,
    const QueryAnalysis& query, const std::string& topicId) {
    using Clock = std::chrono::steady_clock;
    TopicRun run;
    run.topicId = topicId;
    const auto retrievalStarted = Clock::now();
    run.results = retriever.searchPrepared(query, analysis.options.maximumResults, &run.statistics);
    run.timing.retrievalSeconds = std::chrono::duration<double>(Clock::now() - retrievalStarted).count();
    // Measures evaluation only when relevance judgments are available for comparison.
    if (analysis.judgments) {
        const auto evaluationStarted = Clock::now();
        run.metrics = RetrievalEvaluator().evaluate(topicId, run.results, *analysis.judgments,
            analysis.collection, analysis.options.evaluationCutoff);
        run.timing.evaluationSeconds =
            std::chrono::duration<double>(Clock::now() - evaluationStarted).count();
    }
    return run;
}

}
