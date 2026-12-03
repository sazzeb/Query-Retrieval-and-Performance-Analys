// Defines calculation records shared by retrieval, performance reporting, and score explanations.
#pragma once

#include "index/CollectionIndex.h"
#include "text/TextAnalysis.h"

namespace ir {

// Stores one indexed query term's frequency, collection statistics, and weights.
struct WeightedQueryTerm {
    std::size_t position;
    std::string text;
    TermFrequency frequency;
    std::size_t documentFrequency;
    double inverseDocumentFrequency;
    double weight;
    double normalizedWeight;
};

// Retains preprocessing decisions, known term weights, and the complete query norm.
struct QueryAnalysis {
    TextAnalysis text;
    std::vector<std::string> unknownTerms;
    std::vector<WeightedQueryTerm> terms;
    double length = 0.0;
};

// Counts visited postings and candidate documents during sparse score accumulation.
struct RetrievalStatistics {
    std::size_t postingListsVisited = 0;
    std::size_t postingsVisited = 0;
    std::size_t candidateDocuments = 0;
    std::size_t positiveDocuments = 0;
};

// Records one shared term's contribution to a document's similarity score.
struct DocumentContribution {
    std::string term;
    TermFrequency frequency;
    double queryWeight;
    double documentWeight;
    double dotProductContribution;
    double cosineContribution;
};

// Collects document normalization and term contributions for a worked cosine example.
struct DocumentExplanation {
    std::string documentName;
    double documentLength = 0.0;
    double dotProduct = 0.0;
    double cosineScore = 0.0;
    std::vector<DocumentContribution> contributions;
};

}
