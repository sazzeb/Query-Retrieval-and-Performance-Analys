// Checks experimental weighting, report interpretation, timing records, and unchanged baseline outputs.
#include "IndexFixture.h"
#include "analysis/ResultInterpretation.h"
#include "application/CommandLine.h"
#include "application/QueryApplication.h"
#include "application/RunSummary.h"
#include "retrieval/VectorSpaceRetriever.h"

#include <map>

using namespace ir::test;

namespace {

// Checks logarithmic weights and title emphasis against independently calculated document scores.
void verifiesAlternativeWeightingAgainstHandCalculations() {
    IndexFixture fixture;
    const auto collection = fixture.read();
    std::istringstream empty;
    const ir::TextParser parser(empty);
    const double idf = std::log10(2.0);
    const double logTwo = 1.0 + std::log10(2.0);
    const ir::VectorSpaceRetriever logarithmic(collection, parser, {ir::TermWeighting::logarithmic, 1});
    const auto query = logarithmic.prepareQuery("cat cat dog");
    expectNear(query.terms[0].weight, logTwo * idf, "Logarithmic query TF must match the formula.");
    const auto document = logarithmic.explainDocument(query, 2);
    expectNear(document.documentLength, std::hypot(logTwo, 1.0) * idf,
        "Alternative document norms must be recomputed from the same logarithmic weighting.");
    expectNear(document.cosineScore, 1.0, "Identical log-weighted query and document must have cosine one.");
    const ir::VectorSpaceRetriever boosted(collection, parser, {ir::TermWeighting::raw, 2});
    const auto expansion = boosted.prepareQuery("cat dog", "cat");
    expectNear(expansion.terms[0].weight, 2.0 * idf, "Title terms must receive their selected multiplier.");
    expectNear(expansion.terms[1].weight, idf, "Expansion-only terms must retain normal weight.");
    const auto ranked = boosted.searchPrepared(expansion);
    expect(ranked.front().documentName == "D-A", "Extra title weight must affect the actual ranking.");
    expectNear(ranked.front().cosineScore, 1.0, "Boosted query must match the independently known document vector.");
    const ir::VectorSpaceRetriever combined(collection, parser, {ir::TermWeighting::logarithmic, 2});
    const auto repeated = combined.prepareQuery("cat cat dog", "cat");
    expectNear(repeated.terms[0].weight, (1.0 + std::log10(3.0)) * idf,
        "Overlapping title and expansion terms must be combined before logarithmic scaling.");
    expect(logarithmic.search("unknown").empty(), "Unknown query terms must stay harmless in log mode.");
    expectThrows([&] { ir::VectorSpaceRetriever invalid(collection, parser, {ir::TermWeighting::raw, 0}); },
        "A zero title multiplier must be rejected.");
    expectThrows([&] { boosted.prepareQuery("dog", "cat"); },
        "Title terms absent from the combined query must be rejected.");
}

// Verifies coverage reporting and tied settings without claiming unsupported improvements.
void reportsMapCoverageAndTiesWithoutInventingAnImprovement() {
    ir::EvaluationMetrics metrics;
    metrics.relevant = 4;
    metrics.relevantInCollection = 2;
    metrics.relevantRetrieved = 2;
    metrics.retrieved = 3;
    metrics.averagePrecision = 0.5;
    metrics.recall = 0.5;
    metrics.recallCeiling = 0.5;
    metrics.collectionRecall = 1.0;
    ir::TopicRun first{"1", {}, metrics, {}, {}};
    ir::TopicRun empty{"2", {}, ir::EvaluationMetrics{}, {}, {}};
    const ir::QueryRun baseline{ir::QueryMode::title, {first, empty}};
    const auto summary = ir::summarizeRun(baseline);
    expectNear(summary.meanAveragePrecision, 0.25, "MAP must include queries with AP zero.");
    const auto explanation = ir::interpretResults({baseline, {ir::QueryMode::titleNarrative, {first, empty}}});
    expect(explanation.find("1\t4\t2\t2\t50.000") != std::string::npos,
        "Coverage must report relevant missing documents and the actual recall ceiling.");
    expect(explanation.find("Highest MAP: title, title-narrative") != std::string::npos,
        "Tied settings must both be reported without inventing a winning setting.");
    expect(explanation.find("no relevant judgments") != std::string::npos,
        "Zero-relevant topics must explain the denominator convention.");
}

// Checks complete experiment reports while preserving baseline ranking and evaluation contents.
void writesExperimentsWithoutChangingBaselineResults() {
    IndexFixture fixture;
    ir::RunOptions options;
    options.indexDirectory = fixture.path();
    options.topicsFile = fixture.path() / "topics.txt";
    options.stopwordsFile = fixture.path() / "stopwords.txt";
    options.judgmentsFile = fixture.path() / "qrels.txt";
    options.outputDirectory = fixture.path() / "output";
    options.presentation.mode = ir::PresentationMode::off;
    writeFile(options.topicsFile, "<top><num>1<title>cat<desc>dog<narr>fish</top>\n"
        "<top><num>2<title>unknown<desc>unknown<narr>unknown</top>\n");
    writeFile(options.stopwordsFile, "the");
    writeFile(options.judgmentsFile, "1 0 D-A 1\n1 0 OUTSIDE 1\n2 0 D-A 1\n");
    std::ostringstream output;
    ir::runQueryProcessor(options, output);
    std::map<std::string, std::string> baseline;
    for (const auto& name : {"vsm_output.txt", "title_results.txt", "title_description_results.txt",
            "title_narrative_results.txt", "evaluation.txt", "comparison.txt"}) {
        baseline[name] = readFile(options.outputDirectory / name);
    }
    // Enables experiments after capturing the baseline files for exact comparison.
    options.compareWeighting = true;
    ir::runQueryProcessor(options, output);
    for (const auto& [name, contents] : baseline) {
        expect(readFile(options.outputDirectory / name) == contents,
            "Weighting experiments must preserve baseline ranking and evaluation bytes.");
    }
    const auto report = readFile(options.outputDirectory / "weighting_comparison.txt");
    std::istringstream lines(report);
    std::string line;
    std::size_t queries = 0;
    std::size_t means = 0;
    while (std::getline(lines, line)) {
        queries += line.compare(0, 6, "query\t") == 0 ? 1 : 0;
        means += line.compare(0, 5, "mean\t") == 0 ? 1 : 0;
    }
    expect(queries == 24 && means == 12,
        "All four weighting schemes must report every query, setting and macro average.");
    const auto summary = readFile(options.outputDirectory / "analysis_summary.txt");
    expect(summary.find("Query identifiers: 1 2") != std::string::npos &&
        summary.find("Data structures and design") != std::string::npos &&
        summary.find("Results interpretation") != std::string::npos,
        "Every run must save reproducible configuration and a useful interpretation.");
    // Checks every timing row includes valid phases and their matching total.
    std::istringstream timings(readFile(options.outputDirectory / "query_performance.txt"));
    std::getline(timings, line);
    std::size_t timingRows = 0;
    while (std::getline(timings, line)) {
        std::istringstream fields(line);
        std::string mode;
        std::string topic;
        double preparation = -1.0, retrieval = -1.0, evaluation = -1.0, total = -1.0;
        fields >> mode >> topic >> preparation >> retrieval >> evaluation >> total;
        expect(static_cast<bool>(fields) && preparation >= 0 && retrieval >= 0 && evaluation >= 0,
            "Each query must report nonnegative phase timings.");
        expectNear(total, preparation + retrieval + evaluation, "Timing phases must sum to the total.");
        ++timingRows;
    }
    expect(timingRows == 6, "No-hit queries must still receive timing rows.");
    // Verifies missing judgments remain unavailable instead of producing invented effectiveness values.
    options.evaluateResults = false;
    ir::runQueryProcessor(options, output);
    expect(readFile(options.outputDirectory / "weighting_comparison.txt").find("\tNA\tNA\tNA") != std::string::npos,
        "Unjudged experimental metrics must be unavailable, not fabricated zeros.");
    options.compareWeighting = false;
    ir::runQueryProcessor(options, output);
    expect(!std::filesystem::exists(options.outputDirectory / "weighting_comparison.txt"),
        "A later baseline run must remove stale experiment results.");
    expect(ir::parseCommandLine({"--compare-weighting"}).compareWeighting,
        "The batch experiment option must be recognized.");
}

}

// Runs weighting and analysis report checks with consistent test status reporting.
int main() {
    return runTests({
        {"Alternative weights against hand calculations", verifiesAlternativeWeightingAgainstHandCalculations},
        {"MAP, coverage and tied settings", reportsMapCoverageAndTiesWithoutInventingAnImprovement},
        {"Reports, timings and unchanged baseline", writesExperimentsWithoutChangingBaselineResults}
    });
}
