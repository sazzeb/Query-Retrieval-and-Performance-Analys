// This module calculates reusable collection weights and complete document vector lengths.
#include "retrieval/TfIdfModel.h"

#include <cmath>

namespace ir {

// Precompute collection IDFs and document norms using the selected frequency scheme.
TfIdfModel::TfIdfModel(const CollectionIndex& collection, TermWeighting weighting)
    : weighting_(weighting), documentLengths_(collection.documents().size(), 0.0) {
    weightedFrequency(1.0, weighting_);
    const auto documentCount = static_cast<double>(collection.documents().size());
    inverseDocumentFrequencies_.reserve(collection.terms().size());

    for (const auto& term : collection.terms()) {
        const double inverseFrequency =
            std::log10(documentCount / static_cast<double>(term.postings.size()));
        inverseDocumentFrequencies_.push_back(inverseFrequency);

        for (const auto& posting : term.postings) {
            const auto position = collection.documentPosition(posting.documentId);
            const double weight = weightedFrequency(static_cast<double>(posting.frequency), weighting_) *
                inverseFrequency;
            documentLengths_[position] = std::hypot(documentLengths_[position], weight);
        }
    }
}

// Return the cached inverse document frequency for one indexed term.
double TfIdfModel::inverseDocumentFrequency(std::size_t termPosition) const {
    return inverseDocumentFrequencies_.at(termPosition);
}

// Return the cached full vector length for one indexed document.
double TfIdfModel::documentLength(std::size_t documentPosition) const {
    return documentLengths_.at(documentPosition);
}

// Combine the selected frequency transformation with the cached collection IDF.
double TfIdfModel::termWeight(std::size_t termPosition, TermFrequency frequency) const {
    return weightedFrequency(static_cast<double>(frequency), weighting_) *
        inverseDocumentFrequency(termPosition);
}

}
