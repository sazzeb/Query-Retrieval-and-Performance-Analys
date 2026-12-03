// Checks batch configuration, topic parsing, output formatting, clearing, and input protection.
#include "IndexFixture.h"
#include "TestSupport.h"
#include "application/CommandLine.h"
#include "application/QueryApplication.h"
#include "io/ResultWriter.h"
#include "query/TopicReader.h"

#include <algorithm>
#include <limits>

using namespace ir::test;

namespace {

// Supplies one matching topic and one unknown query across all settings.
const std::string topicsText =
    "<top>\n<num> Number: 1\n<title> cat\n"
    "<desc> Description:\ndog\n<narr> Narrative:\nfish\n</top>\n"
    "<top><num>2</num><title>unknownword</title>"
    "<desc>unknownword</desc><narr>unknownword</narr></top>\n";

// Checks field isolation and rejects malformed or duplicated topic structures.
void parsesTopicFieldsWithoutMetadata() {
    TemporaryDirectory directory;
    const auto path = directory.path() / "topics.txt";
    writeFile(path, topicsText);
    const auto topics = ir::TopicReader().read(path);
    expect(topics.size() == 2 && topics[0].identifier == "1", "Topic IDs should parse.");
    expect(topics[0].queryText(ir::QueryMode::title) == "cat", "Title should be isolated.");
    expect(topics[0].queryText(ir::QueryMode::titleDescription) == "cat dog",
        "Description label should not enter the query.");
    expect(topics[0].queryText(ir::QueryMode::titleNarrative) == "cat fish",
        "Narrative should extend the title, without description text.");

    for (const std::string text : {
            "", "<top><num>1<title>x", "<top><num>1</top>",
            "<top><num>1<title>x<title>y</top>",
            "<top><num>1<title>x</top><top><num>1<title>y</top>",
            "<top><num>1<title>x</desc></top>",
            "<top><num>1<title>x<unexpected>y</top>"}) {
        writeFile(path, text);
        expectThrows([&] { ir::TopicReader().read(path); }, "Malformed topics must fail.");
    }
}

// Verifies default paths and rejects malformed, duplicate, or conflicting command options.
void validatesCommandLineArguments() {
    const auto defaults = ir::parseCommandLine({});
    expect(defaults.indexDirectory.is_absolute() && defaults.topicsFile.is_absolute() &&
        defaults.stopwordsFile.is_absolute() && defaults.judgmentsFile.is_absolute(),
        "Default inputs must be independent of the IDE working directory.");
    expect(ir::parseCommandLine({}).outputDirectory ==
        std::filesystem::path(IR_DEFAULT_OUTPUT_DIRECTORY),
        "Default output must use the configured project-root directory.");
    expect(ir::parseCommandLine({}).outputDirectory.is_absolute(),
        "Default output must be independent of the IDE working directory.");
    const auto options = ir::parseCommandLine({
        "--index", "custom index", "--mode", "title-description",
        "--top-k", "25", "--cutoff", "5"
    });
    expect(options.maximumResults == 25 && options.evaluationCutoff == 5,
        "Numeric options should parse.");
    expect(options.modes == std::vector<ir::QueryMode>{ir::QueryMode::titleDescription},
        "Mode options should parse.");

    for (const auto& arguments : std::vector<std::vector<std::string>>{
            {"--bad"}, {"--index"}, {"--top-k", "-1"}, {"--cutoff", "0"},
            {"--top-k", "2x"}, {"--mode", "description"},
            {"--top-k", "5"}, {"--top-k", "5", "--cutoff", "10"},
            {"--mode", "title", "--mode", "all"},
            {"--no-evaluation", "--qrels", "qrels.txt"},
            {"--index", "--output", "result"}}) {
        expectThrows([&] { ir::parseCommandLine(arguments); }, "Invalid options should fail.");
    }
    expect(ir::parseCommandLine({"--top-k", "5", "--cutoff", "5"}).maximumResults == 5,
        "Equal result and evaluation limits must be accepted.");
    expect(ir::parseCommandLine({"--top-k", "1", "--no-evaluation"}).maximumResults == 1,
        "Unevaluated retrieval should not be constrained by an unused cutoff.");
}

// Preserves prior output when configured limits or supplied ranking records are invalid.
void rejectsInvalidSettingsAndRankingsBeforeClearing() {
    TemporaryDirectory directory;
    ir::RunOptions options;
    options.outputDirectory = directory.path() / "results";
    const auto destination = options.outputDirectory / "vsm_output.txt";
    writeFile(destination, "previous valid results");
    options.maximumResults = 5;
    std::ostringstream console;
    expectThrows([&] { ir::runQueryProcessor(options, console); },
        "Direct application callers must also reject a cutoff exceeding the saved limit.");
    expect(console.str().empty(), "Invalid evaluation settings must fail before loading inputs.");

    const std::vector<std::vector<ir::SearchResult>> invalidRankings{
        {{1, "A", std::numeric_limits<double>::quiet_NaN()}},
        {{1, "A", std::numeric_limits<double>::infinity()}},
        {{1, "A", 1.01}}, {{1, "A", 0.0}}, {{1, "A", -0.1}},
        {{1, "A", 0.2}, {2, "B", 0.4}},
        {{1, "B", 0.4}, {2, "A", 0.4}},
        {{1, "A", 0.4}, {1, "B", 0.2}},
        {{1, "A", 0.4}, {2, "A", 0.2}},
        {{1, "broken\tname", 0.4}}
    };
    for (const auto& ranking : invalidRankings) {
        ir::TopicRun topic;
        topic.topicId = "1";
        topic.results = ranking;
        expectThrows([&] {
            ir::ResultWriter().write(options.outputDirectory, {{ir::QueryMode::title, {topic}}}, {});
        }, "Malformed rankings must fail before clearing prior output.");
        expect(readFile(destination) == "previous valid results",
            "Validation failures must preserve the previous main ranking.");
        expect(!std::filesystem::exists(options.outputDirectory / ".query-output.lock"),
            "Invalid rankings must not begin an output transaction.");
    }
}

// Checks complete batch reports and preserves outputs when validation or locking fails.
void runsBatchAndProtectsExistingResults() {
    IndexFixture fixture;
    ir::RunOptions options;
    options.indexDirectory = fixture.path();
    options.topicsFile = fixture.path() / "topics.txt";
    options.stopwordsFile = fixture.path() / "stopwords.txt";
    options.judgmentsFile = fixture.path() / "qrels.txt";
    options.outputDirectory = fixture.path() / "results";
    writeFile(options.topicsFile, topicsText);
    writeFile(options.stopwordsFile, "the and");
    writeFile(options.judgmentsFile, "1 0 D-B 1\n2 0 D-C 1\n");
    const auto originalJudgments = readFile(options.judgmentsFile);
    std::ostringstream output;
    ir::runQueryProcessor(options, output);

    const auto titlePath = options.outputDirectory / "title_results.txt";
    const auto titleResults = readFile(titlePath);
    expect(readFile(options.outputDirectory / "vsm_output.txt") == titleResults,
        "The main output must contain title results when all modes run.");
    std::istringstream rows(titleResults);
    std::string line;
    std::size_t rank = 0;

    while (std::getline(rows, line)) {
        expect(std::count(line.begin(), line.end(), '\t') == 3,
            "Rankings must have exactly four tab-separated columns.");
        std::istringstream fields(line);
        std::string topic;
        std::string document;
        std::size_t actualRank = 0;
        double score = 0;
        fields >> topic >> document >> actualRank >> score;
        expect(topic == "1" && actualRank == ++rank && score > 0.0 && score <= 1.0,
            "Ranks and cosine scores should be valid.");
    }

    expect(rank == 2, "Title-only query should retrieve two documents.");
    expect(titleResults.find("1\tD-B\t1\t1\n") == 0, "Best document should be first.");
    expect(readFile(options.outputDirectory / "title_description_results.txt") != titleResults,
        "Description expansion should affect the ranking.");
    expect(readFile(options.outputDirectory / "evaluation.txt").find(
        "title\t2\t0\t1\t1\t0\t0\t0\t10\t0\t0") != std::string::npos,
        "No-hit topics must still appear in evaluation.");
    expect(readFile(options.judgmentsFile) == originalJudgments, "Qrels must remain unchanged.");
    expect(readFile(options.outputDirectory / "comparison.txt").find(
        "title\t2\t0.25\t0.5\t10\t0.050000000000000003\t0.5") != std::string::npos,
        "Macro averages must include topics without results.");

    writeFile(options.topicsFile, "<top><num>1<title>cat");
    expectThrows([&] { ir::runQueryProcessor(options, output); }, "Invalid input must fail.");
    expect(readFile(titlePath) == titleResults, "Failed runs must preserve previous results.");

    writeFile(options.topicsFile, topicsText);
    std::filesystem::create_directory(options.outputDirectory / ".query-output.lock");
    expectThrows([&] { ir::runQueryProcessor(options, output); }, "Concurrent output must fail.");
    std::filesystem::remove(options.outputDirectory / ".query-output.lock");
    expect(readFile(titlePath) == titleResults, "Locked output must stay intact.");

    options.topicsFile = titlePath;
    writeFile(titlePath, topicsText);
    expectThrows([&] { ir::runQueryProcessor(options, output); },
        "Output aliases to input files must be rejected.");
    expect(readFile(titlePath) == topicsText, "Protected input must not be overwritten.");
}

// Checks limited rankings, unavailable evaluation, stale report removal, and output clearing.
void supportsRetrievalWithoutEvaluation() {
    IndexFixture fixture;
    ir::RunOptions options;
    options.indexDirectory = fixture.path();
    options.topicsFile = fixture.path() / "topics.txt";
    options.stopwordsFile = fixture.path() / "stopwords.txt";
    options.judgmentsFile = fixture.path() / "not-present.qrels";
    options.outputDirectory = fixture.path() / "results";
    options.evaluateResults = false;
    options.modes = {ir::QueryMode::title};
    options.maximumResults = 1;
    writeFile(options.topicsFile, topicsText);
    writeFile(options.stopwordsFile, "");
    writeFile(options.outputDirectory / "evaluation.txt", "old report");
    writeFile(options.outputDirectory / "title_narrative_results.txt", "old results");
    std::ostringstream output;
    ir::runQueryProcessor(options, output);
    expect(readFile(options.outputDirectory / "title_results.txt") == "1\tD-B\t1\t1\n",
        "Top K should affect saved rankings.");
    expect(!std::filesystem::exists(options.outputDirectory / "evaluation.txt") &&
        !std::filesystem::exists(options.outputDirectory / "title_narrative_results.txt"),
        "Obsolete managed reports must not describe the new run.");

    const auto mainOutput = options.outputDirectory / "vsm_output.txt";
    const std::vector<std::string> managedOutputs{
        "vsm_output.txt", "title_results.txt", "title_description_results.txt",
        "title_narrative_results.txt", "evaluation.txt", "comparison.txt", "analysis_summary.txt",
        "query_performance.txt", "weighting_comparison.txt"
    };
    for (const auto& name : managedOutputs) {
        const auto destination = options.outputDirectory / name;
        writeFile(destination, std::string(10000, 'x'));
        // Keeps the original file accessible to verify truncation before replacement occurs.
        std::filesystem::create_hard_link(destination, fixture.path() / ("previous_" + name));
    }
    const auto unrelatedOutput = options.outputDirectory / "personal_notes.txt";
    writeFile(unrelatedOutput, "Keep these notes.");
    options.modes = {ir::QueryMode::titleDescription};
    ir::runQueryProcessor(options, output);
    for (const auto& name : managedOutputs) {
        expect(std::filesystem::file_size(fixture.path() / ("previous_" + name)) == 0,
            "Every existing managed output must be emptied before publishing new results.");
    }
    expect(readFile(unrelatedOutput) == "Keep these notes.",
        "Unrelated output directory files must remain untouched.");
    expect(readFile(mainOutput) ==
        readFile(options.outputDirectory / "title_description_results.txt"),
        "Selected-mode output must replace all previous bytes without appending.");

    writeFile(options.topicsFile,
        "<top><num>1<title>unknownword<desc>unknownword</top>\n");
    ir::runQueryProcessor(options, output);
    expect(readFile(mainOutput).empty(), "A no-match run must clear previous results.");
}

}

// Runs batch application checks through the shared test reporting harness.
int main() {
    return runTests({
        {"Topic fields and malformed topics", parsesTopicFieldsWithoutMetadata},
        {"Command line validation", validatesCommandLineArguments},
        {"Settings and ranking validation before clearing", rejectsInvalidSettingsAndRankingsBeforeClearing},
        {"Batch output and input protection", runsBatchAndProtectsExistingResults},
        {"Retrieval without evaluation", supportsRetrievalWithoutEvaluation}
    });
}
