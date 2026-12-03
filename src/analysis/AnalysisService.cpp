// Prepares validated inputs and describes the methods used throughout each analysis.
#include "analysis/AnalysisService.h"
#include "application/EvaluationSettings.h"
#include "application/ResourceInputs.h"
#include "index/IndexReader.h"
#include "input/CollectionBuilder.h"
#include "input/QueryFileReader.h"
#include "query/TopicReader.h"

#include <chrono>
#include <ostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace ir {
namespace {

using Clock = std::chrono::steady_clock;

// Measures elapsed preparation time using a clock unaffected by system adjustments.
double elapsedSeconds(Clock::time_point started) {
    return std::chrono::duration<double>(Clock::now() - started).count();
}

// Prevents query, judgment, and stopword files from becoming collection documents.
void validateRoles(const RunOptions& options) {
    std::vector<std::filesystem::path> controlFiles{options.topicsFile, options.stopwordsFile};

    if (options.evaluateResults) {
        controlFiles.push_back(options.judgmentsFile);
    }

    for (const auto& document : options.documentFiles) {
        for (const auto& control : controlFiles) {
            if (std::filesystem::equivalent(document, control)) {
                throw std::runtime_error(
                    "The document collection includes a query, judgment or stopword file: " +
                    document.string() + ". Choose a folder containing only documents.");
            }
        }
    }
}

}

// Validates settings, loads resources, and assembles inputs before retrieval begins.
PreparedAnalysis prepareAnalysis(const RunOptions& options, std::ostream& output) {
    const auto started = Clock::now();
    validateEvaluationSettings(options);

    if (options.modes.empty() || options.evaluationCutoff == 0 ||
        std::set<QueryMode>(options.modes.begin(), options.modes.end()).size() != options.modes.size()) {
        throw std::invalid_argument("Select unique query settings and a positive evaluation cutoff.");
    }

    const auto synchronized = synchronizeDefaultInputs(options);

    if (synchronized.checkedFiles != 0) {
        output << "Default input contents verified: " << synchronized.checkedFiles
               << "; copies refreshed: " << synchronized.updatedFiles << ".\n";
    }

    auto topics = options.uploadedQueries ? QueryFileReader().read(options.topicsFile)
                                          : TopicReader().read(options.topicsFile);

    if (options.uploadedQueries) {
        validateQueryModes(topics, options.modes);
    }

    auto parser = TextParser::fromStopwordFile(options.stopwordsFile);
    validateRoles(options);
    std::vector<std::string> previews;
    double indexingSeconds = 0;
    // Loads the existing index or builds one from selected documents.
    auto collection = [&] {
        if (options.documentFiles.empty()) {
            return IndexReader().read(options.indexDirectory);
        }

        const auto indexingStarted = Clock::now();
        auto built =
            CollectionBuilder().build({options.documentFiles, options.documentRoot, 0}, parser, output);
        indexingSeconds = elapsedSeconds(indexingStarted);
        previews = std::move(built.previews);
        return std::move(built.index);
    }();

    // Checks judgment coverage while preserving the original relevant document totals.
    std::optional<RelevanceJudgments> judgments;
    std::vector<std::string> warnings;
    std::vector<std::filesystem::path> protectedInputs{options.topicsFile, options.stopwordsFile};

    if (options.evaluateResults) {
        judgments = RelevanceJudgments::fromFile(options.judgmentsFile);
        protectedInputs.push_back(options.judgmentsFile);

        for (const auto& topic : topics) {
            const auto& entries = judgments->forTopic(topic.identifier);
            std::size_t matched = 0;

            for (const auto& [document, relevant] : entries) {
                static_cast<void>(relevant);
                matched += collection.containsDocument(document) ? 1 : 0;
            }

            if (options.uploadedQueries && matched == 0) {
                throw std::runtime_error(
                    "Judgments for query " + topic.identifier +
                    " do not match any document identifiers in the selected collection.");
            }

            if (matched < entries.size()) {
                warnings.push_back("Query " + topic.identifier + ": " +
                                   std::to_string(entries.size() - matched) +
                                   " judged documents are outside this collection. "
                                   "Recall still uses all relevant judgments.");
            }
        }
    } else {
        warnings.push_back("Evaluation unavailable: no relevance judgments were selected.");
    }

    // Records collection inputs so report writing cannot overwrite source data.
    if (options.documentFiles.empty()) {
        for (const auto& name :
             {"doc_dictionary.txt", "text_dictionary.txt", "forward_index.txt", "inverted_index.txt"}) {
            protectedInputs.push_back(options.indexDirectory / name);
        }
    } else {
        protectedInputs.insert(protectedInputs.end(), options.documentFiles.begin(),
                               options.documentFiles.end());
    }

    // Explains why a single document produces zero inverse document frequencies.
    if (collection.documents().size() == 1) {
        warnings.push_back("A one-document collection gives log10(N/df) = 0 for every term; cosine retrieval "
                           "returns no positive scores.");
    }

    return {options,
            std::move(topics),
            std::move(parser),
            std::move(collection),
            std::move(judgments),
            std::move(protectedInputs),
            std::move(previews),
            std::move(warnings),
            elapsedSeconds(started),
            indexingSeconds};
}

// Describes configuration, retrieval methods, data structures, warnings, and input provenance.
std::string analysisDescription(const PreparedAnalysis& analysis) {
    const auto& options = analysis.options;
    std::ostringstream description;
    description << "IR Engine Query Retrieval and Performance Analysis\n\n"
                << "Query file: " << std::filesystem::absolute(options.topicsFile).string()
                << "\nQueries: " << analysis.topics.size() << "\nCollection: "
                << (options.documentFiles.empty() ? options.indexDirectory.string() : "selected documents")
                << "\nDocuments: " << analysis.collection.documents().size()
                << "\nVocabulary: " << analysis.collection.terms().size()
                << "\nWeighting: raw TF * log10(N/df); full L2 document and query normalization.\n"
                << "Preprocessing: lowercase ASCII letters; punctuation separates tokens; discard tokens containing digits; "
                   "remove stopwords before Porter stemming. Identical processing is used for queries and uploaded documents.\n"
                << "Query fields: title; title + description; title + narrative. Narrative mode excludes description.\n"
                << "Default field weighting is equal; repeated terms across fields increase raw TF.\n"
                << "IDF uses the collection document count and document frequencies; unseen query terms are ignored.\n"
                << "Document norms include all indexed terms. Zero-length vectors produce no positive results.\n"
                << "Ranking: positive cosine scores descending; ties use document name ascending.\n"
                << "Scores must be finite and within [0,1]; only boundary drift up to 1e-12 is clamped.\n"
                << "Four-column ranking format: TOPIC<TAB>DOCUMENT<TAB>UNIQUE#<TAB>COSINE_VALUE; rank restarts at 1.\n"
                << "vsm_output.txt uses title when all settings run, otherwise the selected setting.\n"
                << "Sample output demonstrates the format; different sample topics do not define expected scores.\n"
                << "Stopwords: " << options.stopwordsFile.string() << "\nSettings:";

    for (const auto mode : options.modes) {
        description << ' ' << queryModeName(mode);
    }

    description << "\nSaved results per query: "
                << (options.maximumResults == 0 ? "all positive scores"
                                                : std::to_string(options.maximumResults))
                << "\nEvaluation: "
                << (options.evaluateResults ? options.judgmentsFile.string() : "unavailable (no judgments)")
                << '\n';

    description << evaluationDescription(options);

    description << "Output: " << options.outputDirectory.string() << '\n'
                << "Input preparation time (includes indexing): " << analysis.preparationSeconds << " seconds\n"
                << "Collection indexing time: " << analysis.indexingSeconds << " seconds\n"
                << "Weighting experiments: " << (options.compareWeighting ? "raw/log TF with title multiplier 1/2" : "disabled")
                << "\nManaged outputs are emptied when saving begins; unused reports are removed after saving.\n"
                << "A save failure after clearing cannot restore previous report contents.\n"
                << "\nData structures and design\n"
                << "CollectionIndex: vectors of documents, terms and postings; hash maps for direct ID/name lookup.\n"
                << "IndexReader: cross-checks forward and inverted term frequencies before retrieval.\n"
                << "TextParser / PorterStemmer: shared normalization with a hash set for stopword membership.\n"
                << "TopicReader / QueryTopic: structured query records retain title, description and narrative.\n"
                << "TfIdfModel: caches collection IDFs and complete document norms once per model.\n"
                << "VectorSpaceRetriever: ordered query-term counts and sparse score hash map; traverses only matching inverted lists.\n"
                << "Sorting: full ordering for all results; partial sorting for a requested top K.\n"
                << "RelevanceJudgments: topic/document hash maps support evaluation lookups.\n"
                << "RetrievalEvaluator: precision, recall, AP and coverage use original judgments without modifying them.\n"
                << "ResultWriter: input protection and output locking precede clearing and publishing reports.\n"
                << "\nQuery identifiers:";
    for (const auto& topic : analysis.topics) {
        description << ' ' << topic.identifier;
    }
    description << '\n';

    for (const auto& warning : analysis.warnings) {
        description << "Notice: " << warning << '\n';
    }

    description << "Prepared query preview (up to five queries):\n";
    for (std::size_t position = 0; position < analysis.topics.size() && position < 5; ++position) {
        const auto& topic = analysis.topics[position];
        description << "Query " << topic.identifier << "\nTitle: " << topic.title.substr(0, 200)
                    << "\nDescription: " << topic.description.substr(0, 150)
                    << "\nNarrative: " << topic.narrative.substr(0, 150) << '\n';
    }

    if (!options.documentFiles.empty()) {
        description << "Uploaded document files:\n";
        for (const auto& file : options.documentFiles) {
            description << file.string() << '\n';
        }
        description << "Text preview (up to five documents):\n";
        for (const auto& preview : analysis.previews) {
            description << preview << '\n';
        }
    }

    description << "Input provenance (absolute paths and byte sizes):\n";
    for (const auto& file : analysis.protectedInputs) {
        description << std::filesystem::absolute(file).string() << '\t'
                    << std::filesystem::file_size(file) << " bytes\n";
    }

    return description.str();
}

}
