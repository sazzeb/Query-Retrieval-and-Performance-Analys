#pragma once

#include "index/CollectionIndex.h"
#include "retrieval/WeightingScheme.h"

#include <vector>

namespace ir {

// Caches collection inverse document frequencies and complete document vector lengths.
class TfIdfModel {
public:
    // Builds cached statistics using the selected term frequency weighting scheme.
    explicit TfIdfModel(const CollectionIndex& collection, TermWeighting weighting = TermWeighting::raw);

    // Returns the cached collection inverse frequency for an indexed term.
    double inverseDocumentFrequency(std::size_t termPosition) const;
    // Returns the full vector length for the specified document position.
    double documentLength(std::size_t documentPosition) const;
    // Combines transformed term frequency with the term's collection inverse frequency.
    double termWeight(std::size_t termPosition, TermFrequency frequency) const;

private:
    TermWeighting weighting_;
    std::vector<double> inverseDocumentFrequencies_;
    std::vector<double> documentLengths_;
};

}
