// Declares reusable vector space retrieval and detailed document score explanations.
#pragma once

#include "index/CollectionIndex.h"
#include "retrieval/TfIdfModel.h"
#include "retrieval/QueryAnalysis.h"
#include "text/TextParser.h"

#include <string>
#include <string_view>
#include <vector>

namespace ir {

// Identifies a retrieved document and its calculated cosine similarity score.
struct SearchResult {
    Identifier documentId;
    std::string documentName;
    double cosineScore;
};

// Ranks collection documents using shared text preprocessing and cached weighting statistics.
class VectorSpaceRetriever {
public:
    // Binds collection and parser references while preparing the selected weighting model.
    VectorSpaceRetriever(const CollectionIndex& collection, const TextParser& parser,
        WeightingScheme weighting = {});

    // Prepares query text and returns positive matches under an optional result limit.
    std::vector<SearchResult> search(
        std::string_view query,
        std::size_t maximumResults = 0) const;

    // Builds query weights with optional title emphasis and full vector normalization.
    QueryAnalysis prepareQuery(std::string_view query, std::string_view title = {}) const;
    // Scores prepared query terms and optionally records posting traversal statistics.
    std::vector<SearchResult> searchPrepared(
        const QueryAnalysis& query,
        std::size_t maximumResults = 0,
        RetrievalStatistics* statistics = nullptr) const;
    // Reconstructs shared term contributions and normalization for a specified document.
    DocumentExplanation explainDocument(
        const QueryAnalysis& query, Identifier documentId) const;

private:
    const CollectionIndex& collection_;
    const TextParser& parser_;
    TfIdfModel model_;
    WeightingScheme weighting_;
};

}
