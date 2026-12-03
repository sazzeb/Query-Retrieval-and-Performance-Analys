// This module evaluates ranked results against the original binary relevance judgments.
#include "evaluation/RetrievalEvaluator.h"

#include <stdexcept>
#include <unordered_set>

namespace ir {
namespace {

// Divide counts safely and report zero for an empty denominator.
double ratio(std::size_t numerator, std::size_t denominator) {
    return denominator == 0 ? 0.0 :
        static_cast<double>(numerator) / static_cast<double>(denominator);
}

}

// Calculate ranking effectiveness while retaining every relevant judgment in recall.
EvaluationMetrics RetrievalEvaluator::evaluate(
    const std::string& topicId,
    const std::vector<SearchResult>& results,
    const RelevanceJudgments& judgments,
    const CollectionIndex& collection,
    std::size_t cutoff) const {
    if (cutoff == 0) {
        throw std::invalid_argument("The evaluation cutoff must be positive.");
    }

    const auto& topic = judgments.forTopic(topicId);
    EvaluationMetrics metrics;
    metrics.cutoff = cutoff;
    metrics.retrieved = results.size();

    for (const auto& [documentName, relevant] : topic) {
        if (relevant) {
            ++metrics.relevant;

            if (collection.containsDocument(documentName)) {
                ++metrics.relevantInCollection;
            }
        }
    }

    // Reject repeated results so duplicate documents cannot inflate effectiveness metrics.
    std::unordered_set<std::string> seenDocuments;

    for (std::size_t position = 0; position < results.size(); ++position) {
        const auto& result = results[position];

        if (!seenDocuments.insert(result.documentName).second ||
            !collection.containsDocument(result.documentName)) {
            throw std::invalid_argument("Results must contain unique indexed documents.");
        }

        const auto judgment = topic.find(result.documentName);

        if (judgment != topic.end() && judgment->second) {
            ++metrics.relevantRetrieved;
            // Accumulate precision only at ranks containing a relevant retrieved document.
            metrics.averagePrecision += ratio(metrics.relevantRetrieved, position + 1);

            if (position < cutoff) {
                ++metrics.relevantRetrievedAtCutoff;
            }
        }
    }

    metrics.precision = ratio(metrics.relevantRetrieved, metrics.retrieved);
    metrics.recall = ratio(metrics.relevantRetrieved, metrics.relevant);
    metrics.precisionAtCutoff = ratio(metrics.relevantRetrievedAtCutoff, cutoff);
    metrics.recallAtCutoff = ratio(metrics.relevantRetrievedAtCutoff, metrics.relevant);
    metrics.averagePrecision = metrics.relevant == 0 ? 0.0 :
        metrics.averagePrecision / static_cast<double>(metrics.relevant);
    // Report collection coverage separately without changing the standard recall definition.
    metrics.collectionRecall = ratio(metrics.relevantRetrieved, metrics.relevantInCollection);
    metrics.recallCeiling = ratio(metrics.relevantInCollection, metrics.relevant);
    return metrics;
}

}
