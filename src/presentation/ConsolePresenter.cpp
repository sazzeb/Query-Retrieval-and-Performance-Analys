// Coordinates the console walkthrough from collection loading through completed report saving.
#include "presentation/ConsolePresenter.h"
#include "presentation/ConsoleTable.h"
#include "application/RunSummary.h"
#include "io/TextFile.h"

#include <algorithm>
#include <istream>
#include <ostream>
#include <stdexcept>

namespace ir {

// Validates presentation settings and selects the topic receiving detailed explanations.
ConsolePresenter::ConsolePresenter(
    const PresentationOptions& options, const std::vector<QueryTopic>& topics,
    std::ostream& output, std::istream& input)
    : options_(options), output_(output), input_(input) {
    if (topics.empty()) {
        throw std::invalid_argument("A presentation requires at least one topic.");
    }

    if (options_.mode != PresentationMode::off &&
        options_.mode != PresentationMode::automatic && options_.mode != PresentationMode::step) {
        throw std::invalid_argument("Unknown presentation mode.");
    }

    if (!enabled() && !options_.detailedTopic.empty()) {
        throw std::invalid_argument("A detailed topic requires presentation mode.");
    }

    if (options_.detailedTopic.empty()) {
        options_.detailedTopic = topics.front().identifier;
    } else if (options_.detailedTopic != "all" &&
        std::none_of(topics.begin(), topics.end(), [&](const QueryTopic& topic) {
            return topic.identifier == options_.detailedTopic;
        })) {
        throw std::invalid_argument("Detailed topic does not exist: " + options_.detailedTopic);
    }
}

// Reports whether the user requested an interactive or automatic walkthrough.
bool ConsolePresenter::enabled() const noexcept {
    return options_.mode != PresentationMode::off;
}

// Determines whether this topic should receive the detailed calculation walkthrough.
bool ConsolePresenter::explains(const std::string& topicId) const {
    return enabled() && (options_.detailedTopic == "all" || options_.detailedTopic == topicId);
}

// Prints a numbered heading within the nine analysis presentation stages.
void ConsolePresenter::stage(unsigned number, const std::string& title) {
    output_ << "\n[" << number << "/9] " << title << '\n'
            << std::string(72, '-') << '\n';
}

// Pauses when requested and supports cancellation before any reports are saved.
void ConsolePresenter::checkpoint() {
    if (options_.mode == PresentationMode::step) {
        while (true) {
            output_ << "Press Enter to continue, or q to cancel before saving: " << std::flush;
            std::string response;

            if (!std::getline(input_, response)) {
                if (input_.bad() || !input_.eof()) {
                    throw std::runtime_error("Cannot read presentation input.");
                }

                // Continues automatically when standard input closes without a read error.
                options_.mode = PresentationMode::automatic;
                output_ << "\nInput closed; continuing automatically.\n";
                break;
            }

            response = trim(response);

            if (response == "q" || response == "Q") {
                throw std::runtime_error("Presentation cancelled; no results were written.");
            }

            if (response.empty()) {
                break;
            }

            output_ << "Enter an empty line to continue, or q to cancel.\n";
        }
    }

    output_.flush();
}

// Introduces collection counts, input locations, and responsibilities of the core components.
void ConsolePresenter::showCollection(
    const RunOptions& options, const CollectionIndex& collection, std::size_t stopwordCount) {
    if (!enabled()) {
        return;
    }

    stage(1, "Load and validate the collection");
    if (options.documentFiles.empty()) {
        output_ << "Index: " << std::filesystem::absolute(options.indexDirectory).string() << '\n';
    } else {
        output_ << "Fresh index from " << options.documentFiles.size() << " selected document files.\n";
    }

    output_ << "Topics: " << std::filesystem::absolute(options.topicsFile).string() << '\n'
            << "Stopwords: " << std::filesystem::absolute(options.stopwordsFile).string() << '\n';

    if (options.evaluateResults) {
        output_ << "Judgments: " << std::filesystem::absolute(options.judgmentsFile).string() << '\n';
    }

    output_ << "Documents: " << collection.documents().size()
            << "; indexed terms: " << collection.terms().size()
            << "; stopwords: " << stopwordCount << '\n'
            << "Forward/inverted frequency consistency, identifiers and ordering: validated.\n";
    writeConsoleTable(output_, {"Component", "Structure", "Responsibility"}, {
        {"IndexReader", "Forward and inverted index", "Validate collection inputs"},
        {"CollectionIndex", "Vectors and hash maps", "Store terms, documents, postings"},
        {"TextParser / PorterStemmer", "Stopword hash set", "Normalize and stem query tokens"},
        {"TopicReader / QueryTopic", "Vector of topic records", "Separate title, description, narrative"},
        {"TfIdfModel", "IDF and document-length vectors", "Cache weights for this run"},
        {"VectorSpaceRetriever", "Ordered map / score hash map", "Count query TF and accumulate cosine"},
        {"RelevanceJudgments", "Topic/document hash maps", "Look up binary relevance"},
        {"RetrievalEvaluator", "EvaluationMetrics records", "Calculate precision and recall"},
        {"ResultWriter", "Staged text files", "Clear and publish current outputs"}
    });
    output_ << "Inverted lists avoid a full document scan for every query. Hash maps support direct lookup and sparse score accumulation.\n"
            << "Cached IDFs and full document norms are reused across all baseline queries.\n";
    checkpoint();
}

// Displays original query fields and explains the selected walkthrough detail.
void ConsolePresenter::showTopics(const std::vector<QueryTopic>& topics) {
    if (!enabled()) {
        return;
    }

    stage(2, "Read topics and select query fields");

    for (const auto& topic : topics) {
        output_ << "Topic " << topic.identifier << "\nTitle: " << topic.title
                << "\nDescription: " << topic.description << "\nNarrative: "
                << topic.narrative << "\n\n";
    }

    output_ << "Selected query settings appear with each query below.\n"
            << "Fields have equal weighting; repeated terms contribute raw TF.\n"
            << "Detailed walkthrough: " << options_.detailedTopic
            << ". All queries still appear in the comparison.\n"
            << "Displayed values are rounded; saved scores retain full precision.\n";
    checkpoint();
}

// Identifies the current query setting before presenting its processing steps.
void ConsolePresenter::beginQuery(const QueryTopic& topic, QueryMode mode) {
    if (!enabled()) {
        return;
    }

    output_ << "\nTopic " << topic.identifier << " | " << queryModeName(mode) << '\n';

    if (explains(topic.identifier)) {
        output_ << "Selected query text: " << topic.queryText(mode) << '\n';
    }
}

// Explains output clearing and provides the final presentation cancellation opportunity.
void ConsolePresenter::beforeSaving(const std::filesystem::path& directory) {
    if (enabled()) {
        stage(9, "Save the current results");
        output_ << "Destination: " << std::filesystem::absolute(directory).string() << '\n'
                << "Previous managed outputs will be emptied before writing, never appended.\n"
                << "A save failure after clearing cannot recover previous report contents.\n";
        checkpoint();
    }
}

// Lists saved reports and separates processing time from total elapsed time.
void ConsolePresenter::showSaved(
    const std::filesystem::path& directory, const std::vector<QueryRun>& runs,
    double processingSeconds, double elapsedSeconds) {
    output_ << "Saved main ranking (" << queryModeName(primaryRun(runs).mode) << "): "
            << std::filesystem::absolute(directory / "vsm_output.txt").string() << '\n';

    output_ << "Ranking validation passed: finite positive cosine scores <= 1; descending order; unique documents.\n"
            << "Four TAB-separated columns: TOPIC, DOCUMENT, UNIQUE#, COSINE_VALUE.\n"
            << "UNIQUE# counts 1, 2, 3, ... separately for each topic; cosine is the final column.\n";

    for (const auto& run : runs) {
        std::size_t resultCount = 0;
        for (const auto& topic : run.topics) {
            resultCount += topic.results.size();
        }
        output_ << "Saved " << resultCount << " ranking rows (" << queryModeName(run.mode) << "): "
                << std::filesystem::absolute(directory /
                    (std::string(queryModeFileStem(run.mode)) + "_results.txt")).string() << '\n';
    }

    if (runs.front().topics.front().metrics) {
        output_ << "Saved: " << std::filesystem::absolute(directory / "evaluation.txt").string()
                << "\nSaved: " << std::filesystem::absolute(directory / "comparison.txt").string()
                << '\n';
    }

    output_ << "All saved outputs use .txt. Replacement completed.\n"
            << "Processing time (loading, retrieval, evaluation, writing): "
            << formatNumber(processingSeconds, 3) << " seconds.\n"
            << "Elapsed time including presentation and user input: "
            << formatNumber(elapsedSeconds, 3) << " seconds.\n"
            << "Console rendering, worked examples and input waits are excluded from processing time.\n";
    output_.flush();
}

}
