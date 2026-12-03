// Checks cosine retrieval using hand calculations and an independent forward index reference.
#include "IndexFixture.h"
#include "TestSupport.h"
#include "application/QueryApplication.h"
#include "query/TopicReader.h"
#include "retrieval/TfIdfModel.h"
#include "retrieval/CosineScore.h"
#include "retrieval/VectorSpaceRetriever.h"

#include <algorithm>
#include <map>
#include <limits>

using namespace ir::test;

namespace {

// Verifies known cosine scores include unmatched terms in full document norms.
void matchesHandCalculatedCosines() {
    IndexFixture fixture;
    const auto collection = fixture.read();
    std::istringstream stopwords("the");
    const ir::TextParser parser(stopwords);
    const ir::VectorSpaceRetriever retriever(collection, parser);
    const auto results = retriever.search("cats dogs");
    expect(results.size() == 3, "Only positively matching documents should be returned.");
    expect(results[0].documentName == "D-A" && results[1].documentName == "D-B" &&
        results[2].documentName == "D-C", "Documents should rank by cosine.");
    expectNear(results[0].cosineScore, 3.0 / std::sqrt(10.0), "D-A cosine");
    expectNear(results[1].cosineScore, 1.0 / std::sqrt(2.0), "D-B cosine");
    expectNear(results[2].cosineScore, 1.0 / std::sqrt(74.0),
        "D-C norm must include fish even though fish is absent from the query");
    const ir::TfIdfModel model(collection);
    expectNear(model.inverseDocumentFrequency(collection.termPosition(85)),
        std::log10(4.0), "IDF must use document frequency and include empty documents");
}

// Checks repeated query terms, unknown vocabulary, and preservation of leading results.
void countsQueryFrequencyAndLimitsResults() {
    IndexFixture fixture;
    const auto collection = fixture.read();
    std::istringstream stopwords;
    const ir::TextParser parser(stopwords);
    const ir::VectorSpaceRetriever retriever(collection, parser);
    const auto repeated = retriever.search("cat cat dog");
    expectNear(repeated[0].cosineScore, 1.0, "Repeated query terms must contribute TF.");
    expectNear(repeated[1].cosineScore, 2.0 / std::sqrt(5.0), "Query length normalization");
    const auto top = retriever.search("cat cat dog", 1);
    expect(top.size() == 1 && top.front().documentName == repeated.front().documentName,
        "Top K must preserve the highest result.");
    const auto single = retriever.search("cat unknownword");
    expect(single[0].documentName == "D-B", "Pure cat document should rank first.");
    expectNear(single[0].cosineScore, 1.0, "Unknown terms should be outside the vocabulary.");
    expect(retriever.search("123 unknownword").empty(), "Unknown queries should return no results.");
}

// Checks deterministic tied rankings and safe handling of zero weight vectors.
void handlesZeroWeightsAndTies() {
    IndexFixture fixture;
    writeFile(fixture.path() / "doc_dictionary.txt", "D-Z\t2\nD-A\t9\nD-C\t42\n");
    writeFile(fixture.path() / "text_dictionary.txt", "cat\t3\ncommon\t17\n");
    writeFile(fixture.path() / "inverted_index.txt",
        "3: 2: 1; 9: 3;\n17: 2: 1; 9: 1; 42: 1;\n");
    writeFile(fixture.path() / "forward_index.txt",
        "2: 3: 1; 17: 1;\n9: 3: 3; 17: 1;\n42: 17: 1;\n");
    const auto collection = fixture.read();
    std::istringstream stopwords("the");
    const ir::TextParser parser(stopwords);
    const ir::VectorSpaceRetriever retriever(collection, parser);
    const auto tied = retriever.search("cat");
    expect(tied.size() == 2 && tied[0].documentName == "D-A" &&
        tied[1].documentName == "D-Z", "Cosine ties must sort by DOCNO.");
    expect(retriever.search("common").empty(), "Ubiquitous terms have zero IDF.");
    expect(retriever.search("the").empty(), "Stopword-only queries should be empty.");
    expect(retriever.search("").empty(), "Empty queries should be empty.");
    expectNear(ir::TfIdfModel(collection).documentLength(collection.documentPosition(42)),
        0.0, "Zero-weight documents must not cause division by zero.");
}

// Rejects corrupt scores while preserving valid cosines and harmless numerical drift.
void rejectsInvalidCosinesBeforeClamping() {
    expectNear(ir::validatedCosineScore(0.42), 0.42, "Valid cosine must remain unchanged.");
    expect(ir::validatedCosineScore(-5e-13) == 0.0 &&
        ir::validatedCosineScore(1.0 + 5e-13) == 1.0,
        "Negligible boundary drift should be corrected.");
    IndexFixture fixture;
    const auto collection = fixture.read();
    std::istringstream stopwords;
    const ir::TextParser parser(stopwords);
    const ir::VectorSpaceRetriever retriever(collection, parser);
    const auto document = retriever.search("cat").front().documentId;
    for (const double score : {-0.01, 1.01, std::numeric_limits<double>::infinity(),
            -std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
        expectThrows([&] { ir::validatedCosineScore(score); },
            "Invalid values must not be silently clamped or discarded.");
        auto query = retriever.prepareQuery("cat");
        query.terms.front().normalizedWeight = score;
        expectThrows([&] { retriever.searchPrepared(query); },
            "Retrieval must validate accumulated scores before filtering positive matches.");
        expectThrows([&] { retriever.explainDocument(query, document); },
            "Worked explanations must reject the same invalid scores as retrieval.");
    }
}

// Calculates reference scores independently using forward document vectors and extended precision.
class ForwardReferenceIndex {
public:
    // Reads forward index frequencies and derives complete reference document vectors.
    explicit ForwardReferenceIndex(const std::filesystem::path& directory) {
        std::istringstream documents(readFile(directory / "doc_dictionary.txt"));
        std::istringstream terms(readFile(directory / "text_dictionary.txt"));
        std::string name;
        ir::Identifier identifier = 0;

        while (documents >> name >> identifier) {
            documentNames_.emplace(identifier, name);
            documentVectors_.emplace(identifier, std::map<ir::Identifier, long double>{});
        }

        while (terms >> name >> identifier) {
            termIdentifiers_.emplace(name, identifier);
        }

        std::map<ir::Identifier, std::size_t> documentFrequencies;
        std::istringstream forward(readFile(directory / "forward_index.txt"));
        std::string line;

        while (std::getline(forward, line)) {
            std::replace(line.begin(), line.end(), ':', ' ');
            std::replace(line.begin(), line.end(), ';', ' ');
            std::istringstream row(line);
            ir::Identifier documentId = 0;
            ir::Identifier termId = 0;
            ir::TermFrequency frequency = 0;
            expect(static_cast<bool>(row >> documentId), "Forward row must identify a document.");

            while (row >> termId >> frequency) {
                documentVectors_.at(documentId).emplace(termId, static_cast<long double>(frequency));
                ++documentFrequencies[termId];
            }
        }

        const auto documentCount = static_cast<long double>(documentNames_.size());

        for (const auto& [termId, frequency] : documentFrequencies) {
            inverseFrequencies_[termId] = std::log10(documentCount /
                static_cast<long double>(frequency));
        }

        for (auto& [documentId, weights] : documentVectors_) {
            long double squaredLength = 0;

            for (auto& [termId, weight] : weights) {
                weight *= inverseFrequencies_.at(termId);
                squaredLength += weight * weight;
            }

            documentLengths_[documentId] = std::sqrt(squaredLength);
        }
    }

    // Scores every reference document against the independently weighted query vector.
    std::map<std::string, double> score(const std::vector<std::string>& queryTerms) const {
        std::map<ir::Identifier, long double> queryWeights;

        for (const auto& term : queryTerms) {
            const auto found = termIdentifiers_.find(term);

            if (found != termIdentifiers_.end()) {
                ++queryWeights[found->second];
            }
        }

        long double squaredQueryLength = 0;

        for (auto& [termId, weight] : queryWeights) {
            weight *= inverseFrequencies_.at(termId);
            squaredQueryLength += weight * weight;
        }

        std::map<std::string, double> scores;
        const auto queryLength = std::sqrt(squaredQueryLength);

        if (queryLength == 0) {
            return scores;
        }

        for (const auto& [documentId, weights] : documentVectors_) {
            long double dotProduct = 0;

            for (const auto& [termId, weight] : weights) {
                const auto found = queryWeights.find(termId);

                if (found != queryWeights.end()) {
                    dotProduct += weight * found->second;
                }
            }

            if (dotProduct > 0) {
                scores.emplace(documentNames_.at(documentId), static_cast<double>(
                    dotProduct / (queryLength * documentLengths_.at(documentId))));
            }
        }

        return scores;
    }

private:
    std::map<ir::Identifier, std::string> documentNames_;
    std::map<std::string, ir::Identifier> termIdentifiers_;
    std::map<ir::Identifier, std::map<ir::Identifier, long double>> documentVectors_;
    std::map<ir::Identifier, long double> inverseFrequencies_;
    std::map<ir::Identifier, long double> documentLengths_;
};

// Validates every saved ranking row against independently calculated collection scores.
void verifiesCompleteCollectionOutput(const std::filesystem::path& resources) {
    TemporaryDirectory directory;
    ir::RunOptions options;
    options.indexDirectory = resources / "index";
    options.topicsFile = resources / "queries/topics.txt";
    options.stopwordsFile = resources / "text/stoplist.txt";
    options.judgmentsFile = resources / "queries/main.qrels";
    options.outputDirectory = directory.path() / "results";
    std::ostringstream console;
    ir::runQueryProcessor(options, console);

    const ForwardReferenceIndex reference(options.indexDirectory);
    const auto parser = ir::TextParser::fromStopwordFile(options.stopwordsFile);
    const auto topics = ir::TopicReader().read(options.topicsFile);
    std::size_t verifiedRows = 0;
    double maximumDifference = 0;

    for (const auto mode : options.modes) {
        std::map<std::string, std::map<std::string, double>> remainingScores;
        std::map<std::string, std::size_t> ranks;
        std::map<std::string, double> previousScores;

        for (const auto& topic : topics) {
            remainingScores.emplace(topic.identifier,
                reference.score(parser.parseText(topic.queryText(mode))));
            previousScores.emplace(topic.identifier, 1.0);
        }

        const auto path = options.outputDirectory /
            (std::string(ir::queryModeFileStem(mode)) + "_results.txt");
        std::istringstream rows(readFile(path));
        std::string line;

        while (std::getline(rows, line)) {
            expect(std::count(line.begin(), line.end(), '\t') == 3,
                "Every collection result must have four tab-separated columns.");
            std::istringstream fields(line);
            std::string topic;
            std::string document;
            std::size_t rank = 0;
            double score = 0;
            expect(static_cast<bool>(fields >> topic >> document >> rank >> score),
                "Every collection result must contain a valid topic, DOCNO, rank and score.");
            std::string extra;
            expect(!(fields >> extra), "A collection result must not contain extra fields.");
            auto& expected = remainingScores.at(topic);
            const auto found = expected.find(document);
            expect(found != expected.end(), "Unexpected or duplicate document: " + document);
            expectNear(score, found->second, "Forward-index reference cosine for " + document);
            maximumDifference = std::max(maximumDifference, std::abs(score - found->second));
            expect(rank == ++ranks[topic], "Ranks must restart at one for each topic.");
            expect(score > 0 && score <= previousScores.at(topic),
                "Scores must be positive, bounded by one, and sorted in descending order.");
            previousScores[topic] = score;
            // Removes each verified match so duplicate or missing documents are detected.
            expected.erase(found);
            ++verifiedRows;
        }

        for (const auto& [topic, remaining] : remainingScores) {
            expect(remaining.empty(), "Missing positive-score documents for topic " + topic);
        }
    }

    std::cout << "Verified " << verifiedRows << " saved collection rows against forward-index "
              << "cosines; largest absolute difference: " << maximumDifference << ".\n";
}

}

// Runs numeric retrieval checks and optional complete collection reference comparisons.
int main(int argumentCount, char* arguments[]) {
    std::vector<std::pair<std::string, std::function<void()>>> tests{
        {"Hand-calculated cosine scores", matchesHandCalculatedCosines},
        {"Query TF and top K", countsQueryFrequencyAndLimitsResults},
        {"Zero weights and deterministic ties", handlesZeroWeightsAndTies},
        {"Cosine validation before clamping", rejectsInvalidCosinesBeforeClamping}
    };

    if (argumentCount == 2) {
        tests.emplace_back("Complete collection output against forward-index reference",
            [&] { verifiesCompleteCollectionOutput(arguments[1]); });
    }

    return runTests(tests);
}
