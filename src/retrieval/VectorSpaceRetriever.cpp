// This module retrieves documents through inverted lists and normalized cosine scoring.
#include "retrieval/VectorSpaceRetriever.h"
#include "retrieval/CosineScore.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>
#include <unordered_map>

namespace ir {

// Initialize reusable collection statistics and validate the requested weighting scheme.
VectorSpaceRetriever::VectorSpaceRetriever(
    const CollectionIndex& collection,
    const TextParser& parser, WeightingScheme weighting)
    : collection_(collection), parser_(parser), model_(collection, weighting.termFrequency),
      weighting_(weighting) {
    weightingName(weighting_);
}

// Prepare the query and return its ranked positive document matches.
std::vector<SearchResult> VectorSpaceRetriever::search(
    std::string_view query,
    std::size_t maximumResults) const {
    return searchPrepared(prepareQuery(query), maximumResults);
}

// Count indexed query terms and normalize their selected frequency weights.
QueryAnalysis VectorSpaceRetriever::prepareQuery(std::string_view query, std::string_view title) const {
    QueryAnalysis analysis;
    analysis.text = parser_.analyzeText(query);
    std::map<std::size_t, TermFrequency> frequencies;

    for (const auto& token : analysis.text.terms) {
        if (const auto position = collection_.findTerm(token)) {
            ++frequencies[*position];
        } else {
            analysis.unknownTerms.push_back(token);
        }
    }

    // Track title occurrences separately so experiments can increase their influence.
    std::map<std::size_t, TermFrequency> titleFrequencies;
    if (weighting_.titleMultiplier != 1) {
        for (const auto& token : parser_.parseText(title)) {
            if (const auto position = collection_.findTerm(token)) {
                ++titleFrequencies[*position];
            }
        }
        for (const auto& [position, frequency] : titleFrequencies) {
            if (frequencies[position] < frequency) {
                throw std::invalid_argument("Title terms must be included in the query text.");
            }
        }
    }

    for (const auto& [position, frequency] : frequencies) {
        const auto& term = collection_.terms()[position];
        const double effectiveFrequency = static_cast<double>(frequency) +
            static_cast<double>(weighting_.titleMultiplier - 1) *
            static_cast<double>(titleFrequencies[position]);
        const auto weight = weightedFrequency(effectiveFrequency, weighting_.termFrequency) *
            model_.inverseDocumentFrequency(position);
        analysis.length = std::hypot(analysis.length, weight);
        analysis.terms.push_back({position, term.text, frequency, term.postings.size(),
            model_.inverseDocumentFrequency(position), weight, 0.0});
    }

    if (analysis.length > 0.0) {
        for (auto& term : analysis.terms) {
            term.normalizedWeight = term.weight / analysis.length;
        }
    }

    return analysis;
}

// Accumulate matching postings and rank documents using normalized cosine contributions.
std::vector<SearchResult> VectorSpaceRetriever::searchPrepared(
    const QueryAnalysis& query, std::size_t maximumResults,
    RetrievalStatistics* statistics) const {
    RetrievalStatistics observed;

    if (statistics) {
        *statistics = observed;
    }

    if (query.length == 0.0) {
        return {};
    }

    // Allocate scores only for documents encountered through matching posting lists.
    std::unordered_map<std::size_t, double> scores;

    for (const auto& term : query.terms) {
        const double queryWeight = term.normalizedWeight;

        if (queryWeight == 0.0) {
            continue;
        }

        ++observed.postingListsVisited;

        for (const auto& posting : collection_.terms().at(term.position).postings) {
            ++observed.postingsVisited;
            const auto documentPosition = collection_.documentPosition(posting.documentId);
            const double documentLength = model_.documentLength(documentPosition);

            if (documentLength > 0.0) {
                scores[documentPosition] += queryWeight *
                    (model_.termWeight(term.position, posting.frequency) / documentLength);
            }
        }
    }

    std::vector<SearchResult> results;
    results.reserve(scores.size());

    for (const auto& [position, score] : scores) {
        const double cosine = validatedCosineScore(score);
        if (cosine > 0.0) {
            const auto& document = collection_.documents()[position];
            results.push_back({
                document.identifier, document.name, cosine
            });
        }
    }

    const auto ranksBefore = [](const SearchResult& left, const SearchResult& right) {
        if (left.cosineScore != right.cosineScore) {
            return left.cosineScore > right.cosineScore;
        }

        return left.documentName < right.documentName;
    };

    observed.candidateDocuments = scores.size();
    observed.positiveDocuments = results.size();

    if (statistics) {
        *statistics = observed;
    }

    // Sort only the requested leading results when a retrieval limit applies.
    if (maximumResults > 0 && maximumResults < results.size()) {
        const auto end = results.begin() +
            static_cast<std::vector<SearchResult>::difference_type>(maximumResults);
        std::partial_sort(results.begin(), end, results.end(), ranksBefore);
        results.resize(maximumResults);
    } else {
        std::sort(results.begin(), results.end(), ranksBefore);
    }

    return results;
}

// Reconstruct one document score from its individual query term contributions.
DocumentExplanation VectorSpaceRetriever::explainDocument(
    const QueryAnalysis& query, Identifier documentId) const {
    const auto position = collection_.documentPosition(documentId);
    DocumentExplanation explanation;
    explanation.documentName = collection_.documents()[position].name;
    explanation.documentLength = model_.documentLength(position);

    for (const auto& term : query.terms) {
        const auto& postings = collection_.terms().at(term.position).postings;
        const auto found = std::lower_bound(postings.begin(), postings.end(), documentId,
            [](const Posting& posting, Identifier identifier) {
                return posting.documentId < identifier;
            });
        const TermFrequency frequency = found != postings.end() && found->documentId == documentId
            ? found->frequency : 0;
        const auto weight = model_.termWeight(term.position, frequency);
        const auto contribution = explanation.documentLength > 0.0
            ? term.normalizedWeight * (weight / explanation.documentLength) : 0.0;
        explanation.contributions.push_back({term.text, frequency, term.weight, weight,
            term.weight * weight, contribution});
        explanation.dotProduct += term.weight * weight;
        explanation.cosineScore += contribution;
    }

    explanation.cosineScore = validatedCosineScore(explanation.cosineScore);
    return explanation;
}

}
