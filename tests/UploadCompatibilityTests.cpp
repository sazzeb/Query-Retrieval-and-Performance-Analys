// Checks uploaded collections and queries preserve original retrieval behavior and outputs.
#include "TestSupport.h"
#include "application/QueryApplication.h"
#include "index/IndexReader.h"
#include "input/CollectionBuilder.h"
#include "input/QueryFileReader.h"
#include "retrieval/VectorSpaceRetriever.h"

#include <map>

using namespace ir::test;

namespace {

// Rebuilds the reference collection and compares vocabulary, postings, rankings, and scores.
void verifiesOriginalCollection(const std::filesystem::path& resources, const std::filesystem::path& corpus) {
    const auto original = ir::IndexReader().read(resources / "index");
    const auto parser = ir::TextParser::fromStopwordFile(resources / "text/stoplist.txt");
    std::ostringstream progress;
    const auto rebuilt = ir::CollectionBuilder().build(ir::selectCollectionFolder(corpus), parser, progress);
    expect(rebuilt.index.documents().size() == original.documents().size() &&
               rebuilt.index.terms().size() == original.terms().size(),
           "The uploaded Project 2 corpus must reproduce all documents and vocabulary terms.");

    for (const auto& term : original.terms()) {
        const auto position = rebuilt.index.findTerm(term.text);
        expect(position.has_value(), "Rebuilt vocabulary is missing " + term.text);
        std::map<std::string, ir::TermFrequency> expected;
        std::map<std::string, ir::TermFrequency> actual;

        for (const auto& posting : term.postings) {
            expected.emplace(original.documents()[original.documentPosition(posting.documentId)].name,
                             posting.frequency);
        }

        for (const auto& posting : rebuilt.index.terms()[*position].postings) {
            actual.emplace(rebuilt.index.documents()[rebuilt.index.documentPosition(posting.documentId)].name,
                           posting.frequency);
        }

        expect(expected == actual, "Rebuilt frequencies differ for " + term.text);
    }

    const ir::VectorSpaceRetriever originalRetriever(original, parser);
    const ir::VectorSpaceRetriever uploadedRetriever(rebuilt.index, parser);
    const auto topics = ir::QueryFileReader().read(resources / "queries/topics.txt");
    std::size_t compared = 0;

    for (const auto& topic : topics) {
        for (const auto mode :
             {ir::QueryMode::title, ir::QueryMode::titleDescription, ir::QueryMode::titleNarrative}) {
            const auto expected = originalRetriever.search(topic.queryText(mode), 0);
            const auto actual = uploadedRetriever.search(topic.queryText(mode), 0);
            expect(expected.size() == actual.size(), "Uploaded corpus retrieval count changed.");

            for (std::size_t index = 0; index < actual.size(); ++index) {
                expect(actual[index].documentName == expected[index].documentName,
                       "Uploaded corpus ranking changed for topic " + topic.identifier);
                expectNear(actual[index].cosineScore, expected[index].cosineScore,
                           "Uploaded corpus cosine differs from the original index");
                ++compared;
            }
        }
    }

    std::cout << "Verified " << original.documents().size() << " documents, " << original.terms().size()
              << " terms and " << compared << " ranked scores from uploaded Project 2 files.\n";
}

// Compares deterministic report contents between default and uploaded query execution.
void verifiesDefaultUploadOutputParity(const std::filesystem::path& resources) {
    TemporaryDirectory directory;
    ir::RunOptions options;
    options.indexDirectory = resources / "index";
    options.topicsFile = resources / "queries/topics.txt";
    options.stopwordsFile = resources / "text/stoplist.txt";
    options.judgmentsFile = resources / "queries/main.qrels";
    options.outputDirectory = directory.path() / "batch";
    options.presentation.mode = ir::PresentationMode::off;
    std::ostringstream output;
    ir::runQueryProcessor(options, output);
    options.outputDirectory = directory.path() / "upload";
    options.uploadedQueries = true;
    options.saveAnalysisSummary = true;
    ir::runQueryProcessor(options, output);

    for (const auto& entry : std::filesystem::directory_iterator(directory.path() / "batch")) {
        if (entry.path().filename() == "analysis_summary.txt" ||
            entry.path().filename() == "query_performance.txt") {
            continue;
        }
        expect(readFile(entry.path()) == readFile(options.outputDirectory / entry.path().filename()),
               "Original Proj3 upload output must match the existing batch output byte for byte.");
    }
}

}

// Runs compatibility checks using explicit resource and reference corpus directories.
int main(int count, char* arguments[]) {
    if (count != 3) {
        std::cerr << "Expected resource and reference corpus directories.\n";
        return 1;
    }

    return runTests({{"Uploaded Project 2 collection equivalence",
                      [&] { verifiesOriginalCollection(arguments[1], arguments[2]); }},
                     {"Default Proj3 upload output equivalence",
                      [&] { verifiesDefaultUploadOutputParity(arguments[1]); }}});
}
