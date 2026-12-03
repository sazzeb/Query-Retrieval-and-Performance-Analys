// Checks uploaded query formats, document indexing, judgment coverage, and source protection.
#include "IndexFixture.h"
#include "analysis/AnalysisService.h"
#include "application/QueryApplication.h"
#include "input/CollectionBuilder.h"
#include "input/InputValidation.h"
#include "input/QueryFileReader.h"
#include "input/TrecDocumentReader.h"
#include "retrieval/VectorSpaceRetriever.h"

#include <map>

using namespace ir::test;

namespace {

// Checks plain and structured queries while rejecting unavailable expansions and unsupported inputs.
void readsQueriesAndRestrictsUnavailableModes() {
    TemporaryDirectory directory;
    const auto queryFile = directory.path() / "queries with spaces.txt";
    writeFile(queryFile, "\xEF\xBB\xBF cats and dogs\r\n\nfish\r\n");
    const auto topics = ir::QueryFileReader().read(queryFile);
    expect(topics.size() == 2 && topics[0].identifier == "1" && topics[1].identifier == "2" &&
               topics[0].title == "cats and dogs",
           "Plain queries need stable IDs and BOM/CRLF handling.");
    expect(ir::availableQueryModes(topics) == std::vector<ir::QueryMode>{ir::QueryMode::title},
           "Plain queries must not invent description or narrative fields.");
    expectThrows([&] { ir::validateQueryModes(topics, {ir::QueryMode::titleNarrative}); },
                 "Unavailable query expansions must fail.");
    writeFile(queryFile, "<top><num>352<title>cats<desc>dogs<narr>fish</top>");
    expect(ir::availableQueryModes(ir::QueryFileReader().read(queryFile)).size() == 3,
           "Structured queries should retain all three settings.");

    for (const auto& invalid :
         {std::string(""), std::string(" \n\t"), std::string("x\0y", 3), std::string("<top><num>1<title>cat"),
          std::string("<top><num>1<title>x</top><top><num>1<title>y</top>")}) {
        writeFile(queryFile, invalid);
        expectThrows([&] { ir::QueryFileReader().read(queryFile); }, "Invalid query input must be rejected.");
    }

    const auto unsupported = directory.path() / "queries.pdf";
    writeFile(unsupported, "cat");
    expectThrows([&] { ir::QueryFileReader().read(unsupported); },
                 "Unsupported formats must not be misread as text.");
    writeFile(queryFile, std::string(ir::InputLimits::queryBytes + 1, 'a'));
    expectThrows([&] { ir::QueryFileReader().read(queryFile); },
                 "Oversized query files must fail before parsing.");
}

// Verifies recursive selection skips unsafe entries and preserves stable document identifiers.
void validatesFoldersAndStableDocumentNames() {
    TemporaryDirectory directory;
    const auto root = directory.path() / "documents";
    writeFile(root / "one file.txt", "cat");
    writeFile(root / "nested/two.txt", "dog");
    writeFile(root / ".hidden.txt", "ignored");
    writeFile(root / "image.png", "ignored");
    std::filesystem::create_directory_symlink(root, root / "cycle");
    const auto selection = ir::selectCollectionFolder(root);
    expect(selection.files.size() == 2 && selection.ignoredEntries == 3,
           "Folder selection must avoid symlink cycles and disclose ignored entries.");
    expect(ir::documentFileIdentifier(root / "one file.txt", root) == "one%20file.txt" &&
               ir::documentFileIdentifier(root / "nested/two.txt", root) == "nested/two.txt",
           "Plain document identifiers must preserve stable relative names without whitespace.");
    expectThrows([&] { ir::selectCollectionFiles({root / "one file.txt", root / "one file.txt"}); },
                 "Duplicate file selections must fail.");
    expectThrows([&] { ir::selectCollectionFiles({root / "image.png"}); },
                 "Unsupported selected documents must fail.");
    expectThrows([&] { ir::documentFileIdentifier(directory.path() / "outside.txt", root); },
                 "Documents outside a selected root must fail.");
}

// Checks uploaded documents use shared preprocessing and rebuild after content changes.
void rebuildsSelectedCollectionsWithSharedPreprocessing() {
    TemporaryDirectory directory;
    const auto first = directory.path() / "first.txt";
    const auto second = directory.path() / "second.txt";
    writeFile(first, "The cats cats dog123 dog");
    writeFile(second, "fish fish");
    std::istringstream stopwords("the");
    const ir::TextParser parser(stopwords);
    const auto selection = ir::selectCollectionFiles({second, first});
    std::ostringstream output;
    const auto built = ir::CollectionBuilder().build(selection, parser, output);
    expect(built.index.documents().size() == 2 && built.index.terms().size() == 3,
           "Uploaded collections must use the existing stopword, stemming and numeric-token rules.");
    const auto cat = built.index.findTerm("cat").value();
    expect(built.index.terms()[cat].postings.front().frequency == 2,
           "Index frequencies must reflect document tokens.");
    const ir::VectorSpaceRetriever retriever(built.index, parser);
    const auto results = retriever.search("cats", 0);
    expect(results.size() == 1 && results.front().documentName == "first.txt",
           "Queries must search the selected collection.");
    const auto previousTime = std::filesystem::last_write_time(first);
    writeFile(first, "The fish fish dog123 dog");
    std::filesystem::last_write_time(first, previousTime);
    const auto refreshed = ir::CollectionBuilder().build(selection, parser, output);
    expect(!refreshed.index.findTerm("cat"), "Uploaded documents must never reuse a stale index.");
    writeFile(second, "");
    expectThrows([&] { ir::CollectionBuilder().build(selection, parser, output); },
                 "Empty documents must be identified.");
}

// Checks TREC text extraction, entity decoding, document boundaries, and duplicate identifiers.
void parsesTrecBoundariesAndRejectsMalformedRecords() {
    std::vector<ir::SourceDocument> documents;
    ir::TrecDocumentReader().read(
        "<!-- comment --><DOC><DOCNO>D-A</DOCNO><HEADLINE>ignore headline</HEADLINE>"
        "<TEXT>cat &amp; <B>dog</B> &#102;ish</TEXT></DOC><DOC><DOCNO>D-B</DOCNO><TEXT/></DOC>",
        [&](const auto& document) { documents.push_back(document); });
    expect(documents.size() == 2 && documents[0].identifier == "D-A" &&
               documents[0].text.find("fish") != std::string::npos &&
               documents[0].text.find("headline") == std::string::npos,
           "TREC uploads must retain DOCNO and use TEXT fields like Project 2.");

    for (const std::string content :
         {"<DOC><DOCNO>A</DOCNO><TEXT>x</TEXT>", "<DOC><DOCNO>A</DOCNO><DOCNO>B</DOCNO><TEXT>x</TEXT></DOC>",
          "<DOC><DOCNO>A B</DOCNO><TEXT>x</TEXT></DOC>", "<DOC><DOCNO>A</DOCNO><TEXT>x</DOC>",
          "<DOC><DOC><DOCNO>A</DOCNO><TEXT>x</TEXT></DOC>"}) {
        expectThrows([&] { ir::TrecDocumentReader().read(content, [](const auto&) {}); },
                     "Malformed TREC records must fail.");
    }

    TemporaryDirectory directory;
    const auto corpus = directory.path() / "duplicate.trec";
    writeFile(corpus,
              "<DOC><DOCNO>A</DOCNO><TEXT>cat</TEXT></DOC><DOC><DOCNO>A</DOCNO><TEXT>dog</TEXT></DOC>");
    std::istringstream stopwords;
    const ir::TextParser parser(stopwords);
    std::ostringstream output;
    expectThrows([&] { ir::CollectionBuilder().build(ir::selectCollectionFiles({corpus}), parser, output); },
                 "Duplicate document IDs must not silently overwrite earlier documents.");
}

// Verifies upload parity and rejects unrelated judgments before replacing existing reports.
void preservesExistingResultsAndValidatesJudgmentCoverage() {
    IndexFixture fixture;
    ir::RunOptions options;
    options.indexDirectory = fixture.path();
    options.topicsFile = fixture.path() / "topics.txt";
    options.stopwordsFile = fixture.path() / "stopwords.txt";
    options.judgmentsFile = fixture.path() / "main.qrels";
    options.outputDirectory = fixture.path() / "output";
    options.presentation.mode = ir::PresentationMode::off;
    writeFile(options.topicsFile, "<top><num>1<title>cat<desc>dog<narr>fish</top>");
    writeFile(options.stopwordsFile, "the");
    writeFile(options.judgmentsFile, "1 0 D-B 1\n1 0 OUTSIDE 1\n");
    std::ostringstream output;
    ir::runQueryProcessor(options, output);
    std::map<std::string, std::string> baseline;
    for (const auto& entry : std::filesystem::directory_iterator(options.outputDirectory)) {
        baseline[entry.path().filename().string()] = readFile(entry.path());
    }

    options.uploadedQueries = true;
    options.saveAnalysisSummary = true;
    ir::runQueryProcessor(options, output);
    for (const auto& [name, contents] : baseline) {
        if (name == "analysis_summary.txt" || name == "query_performance.txt") {
            continue;
        }
        expect(readFile(options.outputDirectory / name) == contents,
               "Uploading existing inputs must preserve every ranking and evaluation byte.");
    }
    expect(readFile(options.outputDirectory / "analysis_summary.txt").find("outside this collection") !=
               std::string::npos,
           "Limited judgment coverage must be disclosed in the analysis report.");
    writeFile(options.judgmentsFile, "2 0 D-B 1\n");
    expectThrows([&] { ir::runQueryProcessor(options, output); },
                 "Missing query judgments must fail before publication.");
    writeFile(options.judgmentsFile, "1 0 WRONG-COLLECTION 1\n");
    expectThrows([&] { ir::runQueryProcessor(options, output); },
                 "Unrelated judgment collections must fail.");
    expect(readFile(options.outputDirectory / "vsm_output.txt") == baseline.at("vsm_output.txt"),
           "Failed uploads must preserve previous results.");
    options.evaluateResults = false;
    options.judgmentsFile.clear();
    ir::runQueryProcessor(options, output);
    expect(
        !std::filesystem::exists(options.outputDirectory / "evaluation.txt") &&
            readFile(options.outputDirectory / "analysis_summary.txt").find("unavailable (no judgments)") !=
                std::string::npos,
        "Absent judgments must produce unavailable evaluation rather than invented zero metrics.");
}

// Checks input aliases remain protected and unmatched queries clear previous rankings.
void protectsUploadedSourcesAndClearsNoMatchOutput() {
    IndexFixture fixture;
    ir::RunOptions options;
    options.indexDirectory = fixture.path();
    options.stopwordsFile = fixture.path() / "stopwords.txt";
    options.outputDirectory = fixture.path() / "output";
    options.topicsFile = options.outputDirectory / "analysis_summary.txt";
    options.uploadedQueries = true;
    options.saveAnalysisSummary = true;
    options.evaluateResults = false;
    options.modes = {ir::QueryMode::title};
    options.presentation.mode = ir::PresentationMode::off;
    writeFile(options.stopwordsFile, "the");
    writeFile(options.topicsFile, "cat");
    writeFile(options.outputDirectory / "vsm_output.txt", "previous result");
    std::ostringstream output;
    expectThrows([&] { ir::runQueryProcessor(options, output); },
                 "The new analysis report must not overwrite a selected query input.");
    expect(readFile(options.topicsFile) == "cat" &&
               readFile(options.outputDirectory / "vsm_output.txt") == "previous result",
           "Output alias rejection must preserve all original files.");

    options.topicsFile = fixture.path() / "query.txt";
    writeFile(options.topicsFile, "unseenqueryterm");
    ir::runQueryProcessor(options, output);
    expect(readFile(options.outputDirectory / "vsm_output.txt").empty(),
           "A no-match upload must clear all previous ranking bytes.");

    options.documentFiles = {options.topicsFile};
    expectThrows([&] { ir::prepareAnalysis(options, output); },
                 "A query file must not also be indexed as a document.");
}

}

// Runs upload parsing and validation checks with isolated input fixtures.
int main() {
    return runTests(
        {{"Plain and structured query input", readsQueriesAndRestrictsUnavailableModes},
         {"Folder selection and document identity", validatesFoldersAndStableDocumentNames},
         {"Collection rebuilding and shared preprocessing",
          rebuildsSelectedCollectionsWithSharedPreprocessing},
         {"TREC boundaries, entities and malformed records", parsesTrecBoundariesAndRejectsMalformedRecords},
         {"Existing result parity and evaluation coverage",
          preservesExistingResultsAndValidatesJudgmentCoverage},
         {"Uploaded source protection and no-match replacement",
          protectsUploadedSourcesAndClearsNoMatchOutput}});
}
