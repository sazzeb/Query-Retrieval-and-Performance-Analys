// Checks presentation accuracy, stage coverage, cancellation, and stable saved retrieval results.
#include "IndexFixture.h"
#include "application/CommandLine.h"
#include "application/QueryApplication.h"
#include "retrieval/VectorSpaceRetriever.h"

#include <map>

using namespace ir::test;

namespace {

// Provides matching and unknown queries with controlled collection and judgment inputs.
class PresentationFixture {
public:
    // Creates isolated query, stopword, and judgment files for presentation checks.
    PresentationFixture() {
        options.indexDirectory = index.path();
        options.topicsFile = index.path() / "topics.txt";
        options.stopwordsFile = index.path() / "stopwords.txt";
        options.judgmentsFile = index.path() / "qrels.txt";
        options.outputDirectory = index.path() / "results";
        writeFile(options.topicsFile,
            "<top><num>1<title>the cats<desc>dogs<narr>fish</top>\n"
            "<top><num>2<title>unseen<desc>unseen<narr>unseen</top>\n");
        writeFile(options.stopwordsFile, "the");
        writeFile(options.judgmentsFile,
            "1 0 D-B 1\n1 0 OUTSIDE 1\n1 0 D-C 0\n2 0 D-C 1\n");
    }

    // Captures deterministic report contents while excluding files containing variable timings.
    std::map<std::string, std::string> savedFiles() const {
        std::map<std::string, std::string> files;

        for (const auto& entry : std::filesystem::directory_iterator(options.outputDirectory)) {
            expect(entry.path().extension() == ".txt", "All saved outputs must be text files.");
            if (entry.path().filename() == "analysis_summary.txt" ||
                entry.path().filename() == "query_performance.txt") {
                continue;
            }
            files.emplace(entry.path().filename().string(), readFile(entry.path()));
        }

        return files;
    }

    IndexFixture index;
    ir::RunOptions options;
};

// Counts repeated presentation markers without overlapping consecutive matched fragments.
std::size_t countOccurrences(const std::string& text, const std::string& fragment) {
    std::size_t count = 0;
    std::size_t position = 0;

    while ((position = text.find(fragment, position)) != std::string::npos) {
        ++count;
        position += fragment.size();
    }

    return count;
}

// Verifies diagnostic values and worked examples reconstruct actual retrieval calculations.
void exposesActualWeightsAndContributions() {
    IndexFixture fixture;
    const auto collection = fixture.read();
    std::istringstream stopwords("the");
    const ir::TextParser parser(stopwords);
    const ir::VectorSpaceRetriever retriever(collection, parser);
    const auto query = retriever.prepareQuery("The cats cats DOG mystery123 unseen");
    expect(query.text.tokens.size() == 6, "Every original normalized token should be tracked.");
    expect(query.text.tokens[0].disposition == ir::TokenDisposition::stopword &&
        query.text.tokens[4].disposition == ir::TokenDisposition::containsDigit,
        "Removed tokens must retain the actual exclusion reason.");
    expect(query.text.terms == std::vector<std::string>({"cat", "cat", "dog", "unseen"}) &&
        query.unknownTerms == std::vector<std::string>({"unseen"}),
        "Stemming and out-of-vocabulary diagnostics must reflect actual preprocessing.");
    expect(query.terms.size() == 2 && query.terms[0].frequency == 2 &&
        query.terms[0].documentFrequency == 2, "Query TF and collection DF should be exposed.");
    const double idf = std::log10(2.0);
    expectNear(query.terms[0].weight, 2 * idf, "Cat raw TF-IDF");
    expectNear(query.length, std::sqrt(5.0) * idf, "Query L2 norm");
    expectNear(query.terms[0].normalizedWeight, 2 / std::sqrt(5.0), "Normalized cat weight");
    ir::RetrievalStatistics statistics;
    const auto results = retriever.searchPrepared(query, 1, &statistics);
    expect(results.size() == 1 && statistics.postingListsVisited == 2 &&
        statistics.postingsVisited == 4 && statistics.candidateDocuments == 3 &&
        statistics.positiveDocuments == 3, "Statistics must describe retrieval before top-K truncation.");
    const auto example = retriever.explainDocument(query, results.front().documentId);
    expectNear(example.dotProduct, 5 * idf * idf, "Worked dot product");
    expectNear(example.cosineScore, results.front().cosineScore, "Worked score must equal retrieved score");
    double contributionSum = 0;

    for (const auto& term : example.contributions) {
        contributionSum += term.cosineContribution;
    }

    expectNear(contributionSum, 1.0, "Displayed contributions must reconstruct the score");
    const auto other = retriever.explainDocument(query, 42);
    expectNear(other.documentLength, std::sqrt(37.0) * idf,
        "Worked document norm must include terms absent from the query");
    expectNear(other.cosineScore, 1 / std::sqrt(185.0), "Document cosine including unmatched terms");
    expect(retriever.searchPrepared(retriever.prepareQuery("unseen"), 0, &statistics).empty() &&
        statistics.postingsVisited == 0, "Empty retrieval must reset diagnostic counters.");
}

// Checks every walkthrough stage while comparing saved rankings against concise execution.
void presentsEveryStageWithoutChangingFiles() {
    PresentationFixture fixture;
    fixture.options.presentation.mode = ir::PresentationMode::off;
    std::ostringstream concise;
    std::istringstream input;
    ir::runQueryProcessor(fixture.options, concise, input);
    const auto baseline = fixture.savedFiles();
    expect(baseline.size() == 6, "All three modes should save six managed text files.");
    expect(readFile(fixture.options.outputDirectory / "analysis_summary.txt").find("Results interpretation") !=
        std::string::npos, "Default runs must save their explanation even with presentation off.");
    expect(readFile(fixture.options.outputDirectory / "query_performance.txt").find("title-narrative\t2\t") !=
        std::string::npos, "Timing must include every query and setting, including no-hit queries.");
    fixture.options.presentation.mode = ir::PresentationMode::automatic;
    fixture.options.presentation.detailedTopic = "all";
    std::ostringstream automatic;
    ir::runQueryProcessor(fixture.options, automatic, input);
    expect(fixture.savedFiles() == baseline, "Presentation must not change any output bytes.");

    for (unsigned stage = 1; stage <= 9; ++stage) {
        expect(automatic.str().find("[" + std::to_string(stage) + "/9]") != std::string::npos,
            "The demonstration must include every presentation stage.");
    }

    expect(countOccurrences(automatic.str(), "[3/9]") == 6,
        "All-detail mode must explain both topics in all three settings.");
    expect(automatic.str().find("Precision = 1 / 2 = 50.000%") != std::string::npos &&
        automatic.str().find("Recall = 1 / 2 = 50.000%") != std::string::npos,
        "Evaluation must display arithmetic from actual relevance judgments.");
    expect(automatic.str().find("P@10 = 1 / 10 = 10.000%") != std::string::npos &&
        automatic.str().find("R@10 = 1 / 2 = 50.000%") != std::string::npos &&
        automatic.str().find("first 10 ranks (2 available)") != std::string::npos,
        "Fewer matches must not change the fixed K denominator or conceal the available count.");
    expect(automatic.str().find("Recall ceiling for this collection = 1 / 2 = 50.000%") != std::string::npos,
        "Coverage limits must show the indexed and complete relevance totals.");
    expect(automatic.str().find("Returned cosine range:") != std::string::npos &&
        automatic.str().find("Ranking validation passed:") != std::string::npos &&
        automatic.str().find("UNIQUE# counts 1, 2, 3") != std::string::npos,
        "Console evidence must distinguish numeric validation from output row numbering.");
    expect(countOccurrences(automatic.str(), "PRIMARY:") == 1 &&
        countOccurrences(automatic.str(), "SUPPLEMENTARY:") == 1 &&
        automatic.str().find("topic\tsetting\tprecision") == std::string::npos,
        "Readable comparison tables should not be duplicated as raw report tables.");
    expect(concise.str().find("Primary evaluation: precision and recall over all positive-score") != std::string::npos &&
        concise.str().find("Supplementary evaluation: P@10 and R@10") != std::string::npos &&
        concise.str().find(" | R@10 ") != std::string::npos &&
        concise.str().find("Saved main ranking (title)") != std::string::npos,
        "Concise execution must retain evaluation scope and main output identification.");
    expect(automatic.str().find("50.000%") != std::string::npos &&
        automatic.str().find("Recall ceiling") != std::string::npos &&
        automatic.str().find("Macro averages") != std::string::npos,
        "Coverage limitations and aggregate comparisons must be presented.");
    expect(automatic.str().find("no positive-weight indexed terms") != std::string::npos &&
        automatic.str().find("zero denominator: reported as zero") != std::string::npos,
        "No-match and zero-denominator cases must be explained.");
    expect(automatic.str().find("excluded from processing time") != std::string::npos,
        "Reported processing time must be distinguished from presentation time.");
    expect(automatic.str().find("Press Enter") == std::string::npos &&
        concise.str().find("[1/9]") == std::string::npos,
        "Automatic and off modes must not require interactive input.");

    fixture.options.presentation.detailedTopic = "2";
    std::ostringstream selected;
    ir::runQueryProcessor(fixture.options, selected, input);
    expect(countOccurrences(selected.str(), "[3/9]") == 3 &&
        selected.str().find("Worked example:") == std::string::npos,
        "Selected-topic detail must apply to that topic in each setting.");
}

// Confirms limited evaluation uses the saved ranking and reports its scope accurately.
void explainsLimitedRankingEvaluation() {
    PresentationFixture fixture;
    fixture.options.maximumResults = 1;
    fixture.options.evaluationCutoff = 1;
    fixture.options.modes = {ir::QueryMode::title};
    std::istringstream input;
    std::ostringstream console;
    ir::runQueryProcessor(fixture.options, console, input);
    const auto scope = "Primary evaluation: precision and recall over the saved top 1 positive-score documents";
    expect(console.str().find(scope) != std::string::npos &&
        readFile(fixture.options.outputDirectory / "analysis_summary.txt").find(scope) != std::string::npos,
        "Console and saved explanation must identify the same limited evaluation scope.");
    expect(console.str().find("Precision = 1 / 1 = 100.000%") != std::string::npos &&
        console.str().find("Recall = 1 / 2 = 50.000%") != std::string::npos &&
        console.str().find("P@1 = 1 / 1 = 100.000%") != std::string::npos,
        "Limited evaluation must use saved hits while preserving the complete recall denominator.");
}

// Checks paused execution, closed input fallback, and cancellation before saving.
void supportsPausingClosedInputAndCancellation() {
    PresentationFixture fixture;
    fixture.options.presentation.mode = ir::PresentationMode::step;
    std::istringstream enterKeys(std::string(100, '\n'));
    std::ostringstream stepped;
    ir::runQueryProcessor(fixture.options, stepped, enterKeys);
    const auto baseline = fixture.savedFiles();
    const auto promptCount = countOccurrences(stepped.str(), "Press Enter");
    expect(promptCount > 9 && stepped.str().find("Input closed") == std::string::npos,
        "Step mode must wait at presentation checkpoints.");
    std::istringstream closed;
    std::ostringstream automaticFallback;
    ir::runQueryProcessor(fixture.options, automaticFallback, closed);
    expect(countOccurrences(automaticFallback.str(), "Input closed") == 1 &&
        fixture.savedFiles() == baseline, "Closed stdin must switch to automatic mode without losing results.");
    writeFile(fixture.options.outputDirectory / "vsm_output.txt", "previous results");
    const auto previous = fixture.savedFiles();

    for (const auto& responses : {std::string("q\n"), std::string(promptCount - 1, '\n') + "q\n"}) {
        std::istringstream cancellation(responses);
        std::ostringstream output;
        expectThrows([&] { ir::runQueryProcessor(fixture.options, output, cancellation); },
            "Cancellation must stop before output publication.");
        expect(fixture.savedFiles() == previous,
            "Early and final-checkpoint cancellation must preserve every previous output file.");
    }

    std::istringstream broken;
    broken.setstate(std::ios::badbit);
    std::ostringstream output;
    expectThrows([&] { ir::runQueryProcessor(fixture.options, output, broken); },
        "A failed input stream must report an error.");
    expect(fixture.savedFiles() == previous, "Input failure must preserve existing results.");
}

// Rejects invalid presentation settings and supports demonstrations without relevance judgments.
void validatesOptionsAndSupportsUnevaluatedRuns() {
    const auto parsed = ir::parseCommandLine({"--presentation", "step", "--detail-topic", "0001"});
    expect(parsed.presentation.mode == ir::PresentationMode::step &&
        parsed.presentation.detailedTopic == "1", "Presentation options should parse and canonicalize IDs.");

    for (const auto& arguments : std::vector<std::vector<std::string>>{
            {"--presentation", "invalid"}, {"--presentation"}, {"--detail-topic", "0"},
            {"--detail-topic", "cat"}, {"--presentation", "off", "--detail-topic", "all"}}) {
        expectThrows([&] { ir::parseCommandLine(arguments); }, "Invalid presentation options must fail.");
    }

    PresentationFixture fixture;
    fixture.options.presentation.detailedTopic = "99";
    std::ostringstream output;
    std::istringstream input;
    expectThrows([&] { ir::runQueryProcessor(fixture.options, output, input); },
        "An unknown detailed topic must fail without writing results.");
    expect(!std::filesystem::exists(fixture.options.outputDirectory), "Invalid options must not publish output.");
    fixture.options.presentation.detailedTopic = "1";
    fixture.options.evaluateResults = false;
    fixture.options.judgmentsFile = fixture.index.path() / "missing.qrels";
    fixture.options.modes = {ir::QueryMode::title};
    ir::runQueryProcessor(fixture.options, output, input);
    expect(output.str().find("Evaluation disabled") != std::string::npos &&
        output.str().find("Only one setting ran") != std::string::npos &&
        fixture.savedFiles().size() == 2,
        "Single-mode unevaluated presentation must work without reading qrels or inventing metrics.");
}

}

// Runs presentation checks covering calculations, user interaction, and unchanged results.
int main() {
    return runTests({
        {"Actual preprocessing, weights and document contributions", exposesActualWeightsAndContributions},
        {"All presentation stages and unchanged saved results", presentsEveryStageWithoutChangingFiles},
        {"Limited ranking scope and arithmetic", explainsLimitedRankingEvaluation},
        {"Interactive pauses, EOF and cancellation", supportsPausingClosedInputAndCancellation},
        {"CLI validation and unevaluated presentation", validatesOptionsAndSupportsUnevaluatedRuns}
    });
}
