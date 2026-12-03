// Collects query files, document sources, evaluation settings, and presentation preferences.
#include "upload/UploadWorkflow.h"
#include "input/CollectionSelection.h"
#include "input/QueryFileReader.h"

#include <ostream>
#include <sstream>
#include <stdexcept>

namespace ir {
namespace {

// Requires one selected file while allowing users to cancel selection.
std::optional<std::filesystem::path> selectOneFile(DialogService& dialogs, const std::string& title,
                                                   const std::filesystem::path& directory,
                                                   const std::vector<std::string>& filters) {
    const auto selected = dialogs.chooseFiles(title, directory, filters, false);
    if (selected.empty()) {
        return std::nullopt;
    }
    if (selected.size() != 1) {
        throw std::runtime_error("Select exactly one file for " + title);
    }
    return selected.front();
}

// Shows bounded query field previews before users confirm their selection.
std::string queryPreview(const std::vector<QueryTopic>& topics) {
    std::ostringstream preview;
    preview << "Detected " << topics.size() << " queries. Preview of the first five:\n\n";

    for (std::size_t index = 0; index < topics.size() && index < 5; ++index) {
        const auto& topic = topics[index];
        preview << "ID: " << topic.identifier << "\nTitle: " << topic.title.substr(0, 200)
                << "\nDescription: " << topic.description.substr(0, 150)
                << "\nNarrative: " << topic.narrative.substr(0, 150) << "\n\n";
    }

    preview << "Plain-text lines receive sequential IDs beginning at 1.\nUse these queries?";
    return preview.str();
}

// Offers only query settings supported by every uploaded topic.
std::optional<std::vector<QueryMode>> selectModes(DialogService& dialogs,
                                                  const std::vector<QueryTopic>& topics) {
    const auto available = availableQueryModes(topics);

    if (available.size() == 1) {
        dialogs.inform("Query settings", "Title-only queries detected. Description and narrative comparisons "
                                         "require those fields for every query.");
        return available;
    }

    const auto compare = dialogs.ask(
        "Query settings",
        "Compare all available query settings?\nYes: run every supported setting.\nNo: select one setting.");
    if (compare == DialogChoice::cancel) {
        return std::nullopt;
    }
    if (compare == DialogChoice::yes) {
        return available;
    }

    for (const auto mode : available) {
        const auto selected = dialogs.ask("Select query setting", "Run " + std::string(queryModeName(mode)) +
                                                                      "?\nNo: show the next setting.");
        if (selected == DialogChoice::cancel) {
            return std::nullopt;
        }
        if (selected == DialogChoice::yes) {
            return std::vector<QueryMode>{mode};
        }
    }

    return std::nullopt;
}

}

// Builds analysis settings through native questions and file selection dialogs.
std::optional<RunOptions> selectAnalysisInputs(DialogService& dialogs, const RunOptions& defaults,
                                               std::ostream& output) {
    auto options = defaults;
    output << "Select a query file in the graphical chooser.\n" << std::flush;
    const auto queries = selectOneFile(
        dialogs, "Select queries for IR analysis", {},
        {"Queries and topics", "*.txt *.trec *.topics *.sgm *.sgml *.TXT *.TREC *.TOPICS *.SGM *.SGML",
         "All files", "*"});
    if (!queries) {
        return std::nullopt;
    }
    options.topicsFile = *queries;
    options.uploadedQueries = true;
    options.saveAnalysisSummary = true;
    const auto topics = QueryFileReader().read(options.topicsFile);
    if (dialogs.ask("Query preview", queryPreview(topics)) != DialogChoice::yes) {
        return std::nullopt;
    }

    // Lets users reuse the project index or select their own documents.
    const auto existing =
        dialogs.ask("Document collection", "Search the existing project collection?\nYes: use the existing "
                                           "index.\nNo: select your own documents.");
    if (existing == DialogChoice::cancel) {
        return std::nullopt;
    }
    options.documentFiles.clear();
    options.documentRoot.clear();

    if (existing == DialogChoice::no) {
        const auto folder =
            dialogs.ask("Select documents", "Select a document folder?\nYes: browse a folder and its "
                                            "subfolders.\nNo: select one or more document files.");
        if (folder == DialogChoice::cancel) {
            return std::nullopt;
        }
        CollectionSelection selected;

        if (folder == DialogChoice::yes) {
            const auto directory = dialogs.chooseFolder(queries->parent_path());
            if (!directory) {
                return std::nullopt;
            }
            selected = selectCollectionFolder(*directory);
        } else {
            const auto files =
                dialogs.chooseFiles("Select document files", queries->parent_path(),
                                    {"Text and TREC documents",
                                     "*.txt *.trec *.sgm *.sgml *.TXT *.TREC *.SGM *.SGML", "All files", "*"},
                                    true);
            if (files.empty()) {
                return std::nullopt;
            }
            selected = selectCollectionFiles(files);
        }

        options.documentFiles = selected.files;
        options.documentRoot = selected.rootDirectory;
        dialogs.inform(
            "Document selection",
            std::to_string(selected.files.size()) +
                " supported files selected. Hidden items, symlinks and unsupported folder entries skipped: " +
                std::to_string(selected.ignoredEntries) +
                ".\nPlain-text files each become one document; TREC files preserve their DOCNO identifiers.");
    }

    // Makes relevance judgments optional while preserving explicit evaluation status.
    const auto evaluation = dialogs.ask(
        "Relevance judgments", "Add matching relevance judgments to measure precision and recall?\nYes: "
                               "select a judgment file.\nNo: retrieve without evaluation.");
    if (evaluation == DialogChoice::cancel) {
        return std::nullopt;
    }
    options.evaluateResults = evaluation == DialogChoice::yes;
    options.judgmentsFile.clear();

    if (options.evaluateResults) {
        const auto judgments =
            selectOneFile(dialogs, "Select relevance judgments", queries->parent_path(),
                          {"Relevance judgments", "*.qrels *.txt *.QRELS *.TXT", "All files", "*"});
        if (!judgments) {
            return std::nullopt;
        }
        options.judgmentsFile = *judgments;
    }

    const auto modes = selectModes(dialogs, topics);
    if (!modes) {
        return std::nullopt;
    }
    options.modes = *modes;
    const auto allResults = dialogs.ask(
        "Ranking size", "Save all positive-scoring results?\nYes: all matches.\nNo: the top 10 per query.");
    if (allResults == DialogChoice::cancel) {
        return std::nullopt;
    }
    options.maximumResults = allResults == DialogChoice::yes ? 0 : 10;
    options.evaluationCutoff = 10;
    // Offers weighting comparisons without changing the primary retrieval ranking scheme.
    const auto experiments = dialogs.ask(
        "Weighting experiments",
        "Compare alternative weighting schemes?\nYes: compare raw and logarithmic term frequency with "
        "normal and doubled title weight. This takes additional time.\nNo: use only the reference baseline.\n"
        "Main ranking files always retain baseline results. Quality metrics require matching judgments.");
    if (experiments == DialogChoice::cancel) {
        return std::nullopt;
    }
    options.compareWeighting = experiments == DialogChoice::yes;
    // Selects automatic presentation so graphical uploads never require terminal responses.
    const auto presentation =
        dialogs.ask("Live presentation",
                    "Show the detailed retrieval walkthrough in the Run window?\nYes: show preprocessing, "
                    "weighting, normalization and evaluation.\nNo: show a compact result summary.");
    if (presentation == DialogChoice::cancel) {
        return std::nullopt;
    }
    options.presentation.mode =
        presentation == DialogChoice::yes ? PresentationMode::automatic : PresentationMode::off;
    options.presentation.detailedTopic.clear();
    return options;
}

}
