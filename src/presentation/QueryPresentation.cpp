// Explains query preprocessing, term weighting, normalization, ranking, and relevance evaluation.
#include "presentation/ConsolePresenter.h"
#include "presentation/ConsoleTable.h"

#include <algorithm>
#include <ostream>

namespace ir {

// Displays retained stems alongside removed tokens and unknown vocabulary terms.
void ConsolePresenter::showPreparation(const QueryAnalysis& query) {
    stage(3, "Prepare query text - TextParser and PorterStemmer");
    std::vector<std::string> normalized;
    std::vector<std::string> stopwords;
    std::vector<std::string> digitTokens;

    for (const auto& token : query.text.tokens) {
        normalized.push_back(token.normalizedText);

        if (token.disposition == TokenDisposition::stopword) {
            stopwords.push_back(token.normalizedText);
        } else if (token.disposition == TokenDisposition::containsDigit) {
            digitTokens.push_back(token.normalizedText);
        }
    }

    output_ << "ASCII letters are lowercased; punctuation separates tokens.\n"
            << "Whole alphanumeric tokens containing digits are discarded.\n";
    writeTokenPreview(output_, "Lowercase tokens", normalized);
    writeTokenPreview(output_, "Removed stopwords", stopwords);
    writeTokenPreview(output_, "Removed digit tokens", digitTokens);
    writeTokenPreview(output_, "Resulting stems", query.text.terms);
    writeTokenPreview(output_, "Stems absent from the index (ignored)", query.unknownTerms);
    checkpoint();
}

// Displays collection frequencies and calculated weights for a bounded term preview.
void ConsolePresenter::showWeights(const QueryAnalysis& query, std::size_t documentCount) {
    stage(4, "Calculate term weights - TfIdfModel");
    output_ << "N = " << documentCount << " documents. df = number of documents containing a term.\n"
            << "idf(t) = log10(N / df(t)); weight(t, x) = raw_tf(t, x) * idf(t).\n"
            << "The same collection IDF is used for documents and queries.\n";
    std::vector<std::vector<std::string>> rows;

    for (std::size_t position = 0; position < std::min(query.terms.size(), std::size_t{40}); ++position) {
        const auto& term = query.terms[position];
        rows.push_back({term.text, std::to_string(term.frequency),
            std::to_string(term.documentFrequency), formatNumber(term.inverseDocumentFrequency),
            formatNumber(term.weight), formatNumber(term.normalizedWeight)});
    }

    writeConsoleTable(output_, {"Term", "Query TF", "DF", "IDF", "TF-IDF", "L2 weight"}, rows);

    if (query.terms.size() > rows.size()) {
        output_ << "Showing " << rows.size() << " of " << query.terms.size()
                << " weighted terms; all terms are used in scoring.\n";
    }

    output_ << "Terms occurring in every document have IDF zero.\n";
    checkpoint();
}

// Explains full vector normalization using contributions from the highest ranked document.
void ConsolePresenter::showNormalization(
    const QueryAnalysis& query, const std::optional<DocumentExplanation>& example) {
    stage(5, "Normalize vectors and explain a document score");
    output_ << "||x|| = sqrt(sum of squared TF-IDF weights).\n"
            << "Normalized weight = weight / ||x||.\n"
            << "cosine(q,d) = dot(q,d) / (||q|| * ||d||).\n"
            << "Query length: " << formatNumber(query.length, 9) << '\n'
            << "Document lengths include ALL indexed document terms, even those absent from the query.\n";

    if (query.length == 0.0) {
        output_ << "The query has no positive-weight indexed terms; no division or retrieval is performed.\n";
    } else if (!example) {
        output_ << "No positive-score document is available for a worked example.\n";
    } else {
        output_ << "Worked example: " << example->documentName
                << " (highest-ranked document).\nFull document length: "
                << formatNumber(example->documentLength, 9) << '\n';
        std::vector<std::vector<std::string>> rows;

        for (std::size_t position = 0;
             position < std::min(example->contributions.size(), std::size_t{40}); ++position) {
            const auto& term = example->contributions[position];
            rows.push_back({term.term, std::to_string(term.frequency),
                formatNumber(term.queryWeight), formatNumber(term.documentWeight),
                formatNumber(term.dotProductContribution), formatNumber(term.cosineContribution)});
        }

        writeConsoleTable(output_,
            {"Term", "Doc TF", "Query weight", "Doc weight", "Dot contribution", "Cosine contribution"},
            rows);

        if (example->contributions.size() > rows.size()) {
            output_ << "Remaining contributions are included in the totals below.\n";
        }

        output_ << "Total dot product: " << formatNumber(example->dotProduct, 9) << '\n'
                << "Cosine = " << formatNumber(example->dotProduct, 9) << " / ("
                << formatNumber(query.length, 9) << " * "
                << formatNumber(example->documentLength, 9) << ") = "
                << formatNumber(example->cosineScore, 9) << '\n'
                << "This is the true cosine, not an unnormalized dot product.\n";
    }

    output_ << "Score safeguard: nonfinite values and excursions beyond [0,1] by more than 1e-12 fail.\n"
            << "Only negligible boundary drift is clamped; zero scores are not retrieved.\n";
    checkpoint();
}

// Displays retrieval statistics and previews ranked matches with available relevance judgments.
void ConsolePresenter::showRanking(
    const TopicRun& topic, const RetrievalStatistics& statistics,
    const RelevanceJudgments* judgments) {
    stage(6, "Retrieve and rank - VectorSpaceRetriever");
    output_ << "Posting lists visited: " << statistics.postingListsVisited
            << "; posting entries visited: " << statistics.postingsVisited << '\n'
            << "Candidate documents accumulated in the score hash map: "
            << statistics.candidateDocuments << '\n'
            << "Positive-score documents: " << statistics.positiveDocuments
            << "; returned after the result limit: " << topic.results.size() << '\n'
            << "Scores descend; exact ties are resolved by document name.\n";
    if (topic.results.empty()) {
        output_ << "No positive-score documents were retrieved; this topic has no ranking rows.\n";
    } else {
        output_ << "Returned cosine range: " << formatNumber(topic.results.back().cosineScore, 12)
                << " to " << formatNumber(topic.results.front().cosineScore, 12) << " (valid range: 0 < cosine <= 1).\n";
    }
    output_ << "Top 10 preview (this preview does not limit saved results):\n";
    std::vector<std::vector<std::string>> rows;

    for (std::size_t position = 0; position < std::min(topic.results.size(), std::size_t{10}); ++position) {
        const auto& result = topic.results[position];
        std::string relevance = "not evaluated";

        if (judgments) {
            const auto& topicJudgments = judgments->forTopic(topic.topicId);
            const auto found = topicJudgments.find(result.documentName);
            relevance = found == topicJudgments.end() ? "unjudged -> nonrelevant" :
                (found->second ? "relevant" : "nonrelevant");
        }

        rows.push_back({std::to_string(position + 1), result.documentName,
            formatNumber(result.cosineScore, 9), relevance});
    }

    writeConsoleTable(output_, {"Rank", "Document", "Cosine", "Judgment"}, rows);
    checkpoint();
}

// Presents query metrics with their actual numerators and denominators.
void ConsolePresenter::showEvaluation(const TopicRun& topic, QueryMode mode, bool detailed) {
    if (!enabled()) {
        output_ << queryModeName(mode) << " | topic " << topic.topicId
                << " | retrieved " << topic.results.size();

        if (topic.metrics) {
            output_ << " | P " << formatNumber(topic.metrics->precision, 4)
                    << " | R " << formatNumber(topic.metrics->recall, 4)
                    << " | P@" << topic.metrics->cutoff << ' '
                    << formatNumber(topic.metrics->precisionAtCutoff, 4)
                    << " | R@" << topic.metrics->cutoff << ' '
                    << formatNumber(topic.metrics->recallAtCutoff, 4)
                    << " | relevant in collection " << topic.metrics->relevantInCollection
                    << '/' << topic.metrics->relevant;
        } else {
            output_ << " | Evaluation disabled";
        }

        output_ << '\n';
        return;
    }

    stage(7, "Evaluate query results - RetrievalEvaluator");

    if (!topic.metrics) {
        output_ << "Evaluation disabled; relevance judgments were not opened.\n";
    } else {
        const auto& metrics = *topic.metrics;
        output_ << "Retrieved: " << metrics.retrieved
                << "; relevant retrieved: " << metrics.relevantRetrieved
                << "; relevant in judgments: " << metrics.relevant
                << "; relevant in collection: " << metrics.relevantInCollection << '\n';
        // Formats evaluation arithmetic while explicitly identifying zero denominator conventions.
        const auto equation = [&](const std::string& name, std::size_t numerator,
                                  std::size_t denominator, double value) {
            output_ << name << " = " << numerator << " / " << denominator << " = "
                    << formatPercentage(value)
                    << (denominator == 0 ? " (zero denominator: reported as zero)" : "") << '\n';
        };
        output_ << "Primary evaluation - entire saved result list:\n";
        equation("Precision", metrics.relevantRetrieved, metrics.retrieved, metrics.precision);
        equation("Recall", metrics.relevantRetrieved, metrics.relevant, metrics.recall);
        output_ << "Supplementary evaluation - first " << metrics.cutoff << " ranks ("
                << std::min(metrics.cutoff, metrics.retrieved) << " available):\n";
        equation("P@" + std::to_string(metrics.cutoff), metrics.relevantRetrievedAtCutoff,
            metrics.cutoff, metrics.precisionAtCutoff);
        equation("R@" + std::to_string(metrics.cutoff), metrics.relevantRetrievedAtCutoff,
            metrics.relevant, metrics.recallAtCutoff);

        if (detailed) {
            output_ << "Unjudged documents count as nonrelevant. P@K divides by K even with fewer results.\n"
                    << "Recall uses all relevant judgments, including documents outside this collection.\n";
        }

        if (metrics.relevantInCollection < metrics.relevant) {
            equation("Recall ceiling for this collection", metrics.relevantInCollection,
                metrics.relevant, metrics.recallCeiling);
            output_ << metrics.relevant - metrics.relevantInCollection
                    << " relevant documents are outside the collection; weighting cannot recover missing documents.\n";
        } else if (metrics.relevant == 0) {
            output_ << "No relevant judgments: zero recall is a reporting convention, not evidence of collection completeness.\n";
        }
        if (detailed) {
            equation("Supplementary collection recall", metrics.relevantRetrieved,
                metrics.relevantInCollection, metrics.collectionRecall);
            output_ << "Low full-list precision can reflect many nonrelevant matches; it is not a cosine calculation error.\n";
        }
    }

    checkpoint();
}

}
