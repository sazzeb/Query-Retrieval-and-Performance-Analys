// Checks relevance metrics against known rankings, coverage limits, and invalid judgments.
#include "IndexFixture.h"
#include "TestSupport.h"
#include "evaluation/RelevanceJudgments.h"
#include "evaluation/RetrievalEvaluator.h"

using namespace ir::test;

namespace {

// Verifies full judgment denominators, unjudged results, cutoff conventions, and collection coverage.
void calculatesPrecisionAndRecall() {
    IndexFixture fixture;
    const auto collection = fixture.read();
    const auto path = fixture.path() / "qrels.txt";
    writeFile(path, "1 0 D-A 1\n1 0 D-A 1\n1 0 D-B 0\n1 0 OUTSIDE 1\n");
    const auto judgments = ir::RelevanceJudgments::fromFile(path);
    const std::vector<ir::SearchResult> results{
        {2, "D-A", 0.9}, {42, "D-C", 0.8}, {9, "D-B", 0.7}
    };
    const auto metrics = ir::RetrievalEvaluator().evaluate("1", results, judgments, collection, 5);
    expect(metrics.relevant == 2 && metrics.relevantInCollection == 1,
        "Outside documents should remain in the recall denominator.");
    expectNear(metrics.precision, 1.0 / 3.0, "Unjudged documents count as nonrelevant.");
    expectNear(metrics.recall, 0.5, "Recall uses all relevant judgments.");
    expectNear(metrics.precisionAtCutoff, 0.2, "P@K must divide by K, even with fewer results.");
    expectNear(metrics.recallAtCutoff, 0.5, "Recall at cutoff");
    expectNear(metrics.averagePrecision, 0.5, "AP denominator must include relevant documents outside the index.");
    expectNear(metrics.collectionRecall, 1.0, "Collection recall must use only relevant indexed documents.");
    expectNear(metrics.recallCeiling, 0.5, "Recall ceiling must reflect collection coverage.");
    expectThrows([&] {
        ir::RetrievalEvaluator().evaluate(
            "1", {results[0], results[0]}, judgments, collection);
    }, "Duplicate retrieved documents must not inflate metrics.");
}

// Checks zero denominator behavior and rejection of missing topic judgments.
void handlesEmptyResultsAndNoRelevantDocuments() {
    IndexFixture fixture;
    const auto collection = fixture.read();
    const auto path = fixture.path() / "qrels.txt";
    writeFile(path, "1 0 D-A 0\n");
    const auto judgments = ir::RelevanceJudgments::fromFile(path);
    const auto metrics = ir::RetrievalEvaluator().evaluate("1", {}, judgments, collection);
    expectNear(metrics.precision, 0.0, "Empty precision is zero.");
    expectNear(metrics.recall, 0.0, "No-relevant-document recall is zero.");
    expectNear(metrics.averagePrecision, 0.0, "No-relevant-document AP is zero.");
    expectNear(metrics.collectionRecall, 0.0, "No-relevant-document collection recall is zero.");
    expectThrows([&] { judgments.forTopic("2"); }, "Missing topics should be reported.");
}

// Rejects malformed judgment fields, unsupported relevance values, and conflicting duplicates.
void rejectsMalformedJudgments() {
    IndexFixture fixture;
    const auto path = fixture.path() / "qrels.txt";

    for (const std::string text : {
            "", "1 0 D-A 2\n", "1 0 D-A 1 extra\n",
            "1 0 D-A 1\n1 0 D-A 0\n", "x 0 D-A 1\n", "1 -1 D-A 1\n"}) {
        writeFile(path, text);
        expectThrows([&] { ir::RelevanceJudgments::fromFile(path); },
            "Invalid qrels should be rejected.");
    }
}

// Checks average precision uses relevant ranks and retains full denominators after truncation.
void calculatesAveragePrecisionFromRelevantRanks() {
    IndexFixture fixture;
    const auto collection = fixture.read();
    const auto path = fixture.path() / "qrels.txt";
    writeFile(path, "1 0 D-A 1\n1 0 D-B 1\n1 0 OUTSIDE 1\n");
    const auto judgments = ir::RelevanceJudgments::fromFile(path);
    const std::vector<ir::SearchResult> ranking{{42, "D-C", 0.9}, {2, "D-A", 0.8}, {9, "D-B", 0.7}};
    const auto full = ir::RetrievalEvaluator().evaluate("1", ranking, judgments, collection, 1);
    expectNear(full.averagePrecision, (0.5 + 2.0 / 3.0) / 3.0,
        "AP must sum precision at each relevant rank independently of the P@K cutoff.");
    const auto limited = ir::RetrievalEvaluator().evaluate("1", {ranking[0], ranking[1]}, judgments, collection, 1);
    expectNear(limited.averagePrecision, 0.5 / 3.0,
        "Truncated AP must retain the full relevance denominator.");
}

}

// Runs evaluation checks covering numeric correctness and invalid judgment handling.
int main() {
    return runTests({
        {"Precision, recall, and collection coverage", calculatesPrecisionAndRecall},
        {"Rank-sensitive average precision", calculatesAveragePrecisionFromRelevantRanks},
        {"Empty result evaluation", handlesEmptyResultsAndNoRelevantDocuments},
        {"Relevance judgment validation", rejectsMalformedJudgments}
    });
}
