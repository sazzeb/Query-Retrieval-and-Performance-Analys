// Defines relevance metrics and the interface for evaluating ranked query results.
#pragma once

#include "evaluation/RelevanceJudgments.h"
#include "index/CollectionIndex.h"
#include "retrieval/VectorSpaceRetriever.h"

#include <string>
#include <vector>

namespace ir {

// Stores result counts, effectiveness measures, and collection coverage information.
struct EvaluationMetrics {
    std::size_t retrieved = 0;
    // Counts all relevant judgments, including documents outside the indexed collection.
    std::size_t relevant = 0;
    std::size_t relevantInCollection = 0;
    std::size_t relevantRetrieved = 0;
    std::size_t relevantRetrievedAtCutoff = 0;
    std::size_t cutoff = 10;
    double precision = 0.0;
    double recall = 0.0;
    double precisionAtCutoff = 0.0;
    double recallAtCutoff = 0.0;
    double averagePrecision = 0.0;
    // Measures retrieved relevant documents against relevant documents available in the collection.
    double collectionRecall = 0.0;
    // Expresses the maximum recall permitted by the collection's relevant document coverage.
    double recallCeiling = 0.0;
};

// Calculates retrieval effectiveness using unchanged judgments and the indexed collection.
class RetrievalEvaluator {
public:
    // Evaluates the returned ranking with full judgment denominators and optional cutoff metrics.
    EvaluationMetrics evaluate(
        const std::string& topicId,
        const std::vector<SearchResult>& results,
        const RelevanceJudgments& judgments,
        const CollectionIndex& collection,
        std::size_t cutoff = 10) const;
};

}
