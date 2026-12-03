// This module validates batch options and explains supported program settings.
#include "application/CommandLine.h"
#include "application/EvaluationSettings.h"
#include "io/TextFile.h"

#include <limits>
#include <ostream>
#include <stdexcept>
#include <unordered_set>

namespace ir {
namespace {

// Convert an unsigned option value while checking the supported size range.
std::size_t parseSize(const std::string& value, bool allowZero) {
    const auto number = parseUnsigned(value, allowZero);

    if (number > std::numeric_limits<std::size_t>::max()) {
        throw std::invalid_argument("The numeric option exceeds the supported size.");
    }

    return static_cast<std::size_t>(number);
}

}

// Apply explicit options to defaults and reject conflicting or repeated arguments.
RunOptions parseCommandLine(const std::vector<std::string>& arguments) {
    RunOptions options;
    std::unordered_set<std::string> seenOptions;

    for (std::size_t position = 0; position < arguments.size(); ++position) {
        const auto& option = arguments[position];

        if (!seenOptions.insert(option).second) {
            throw std::invalid_argument("Repeated option: " + option);
        }

        if (option == "--help") {
            options.showHelp = true;
            continue;
        }

        if (option == "--batch") {
            continue;
        }

        if (option == "--compare-weighting") {
            options.compareWeighting = true;
            continue;
        }

        if (option == "--no-evaluation") {
            options.evaluateResults = false;
            continue;
        }

        // Require a following argument before consuming an option value.
        const auto readValue = [&]() -> const std::string& {
            if (position + 1 >= arguments.size() || arguments[position + 1].empty() ||
                arguments[position + 1].compare(0, 2, "--") == 0) {
                throw std::invalid_argument("Missing value for " + option);
            }

            return arguments[++position];
        };

        if (option == "--index") {
            options.indexDirectory = readValue();
        } else if (option == "--topics") {
            options.topicsFile = readValue();
        } else if (option == "--stopwords") {
            options.stopwordsFile = readValue();
        } else if (option == "--qrels") {
            options.judgmentsFile = readValue();
        } else if (option == "--output") {
            options.outputDirectory = readValue();
        } else if (option == "--mode") {
            options.modes = parseQueryModes(readValue());
        } else if (option == "--top-k") {
            options.maximumResults = parseSize(readValue(), true);
        } else if (option == "--cutoff") {
            options.evaluationCutoff = parseSize(readValue(), false);
        } else if (option == "--presentation") {
            options.presentation.mode = parsePresentationMode(readValue());
        } else if (option == "--detail-topic") {
            const auto& value = readValue();
            options.presentation.detailedTopic = value == "all" ? value :
                std::to_string(parseUnsigned(value));
        } else {
            throw std::invalid_argument("Unknown option: " + option);
        }
    }

    if (!options.evaluateResults &&
        (seenOptions.count("--qrels") != 0 || seenOptions.count("--cutoff") != 0)) {
        throw std::invalid_argument("--qrels and --cutoff require evaluation.");
    }

    if (options.presentation.mode == PresentationMode::off &&
        !options.presentation.detailedTopic.empty()) {
        throw std::invalid_argument("--detail-topic requires auto or step presentation.");
    }

    validateEvaluationSettings(options);
    return options;
}

// Describe inputs, retrieval settings, evaluation measures, and generated output reports.
void printUsage(std::ostream& output) {
    output
        << "QueryProcessor [options]\n\n"
        << "Run without arguments to process the default files and queries.\n"
        << "Run UploadQueryProcessor to select inputs through native file and folder dialogs.\n"
        << "The upload interface accepts text queries, TREC topics, text documents and TREC collections.\n"
        << "Batch retrieval uses raw TF * log10(N/df) and cosine normalization.\n"
        << "Batch defaults process all topics and all three query modes with evaluation.\n\n"
        << "  --batch              Optional compatibility flag; batch processing is the default\n"
        << "  --compare-weighting  Compare raw/log TF and title weights 1/2; preserve baseline rankings\n"
        << "  --index DIRECTORY    Project 2 dictionaries, forward and inverted indexes\n"
        << "                       Default: managed build resources/index\n"
        << "  --topics FILE        TREC topics; default: managed resources/queries/topics.txt\n"
        << "  --stopwords FILE     Project 2 stoplist; default: managed resources/text/stoplist.txt\n"
        << "  --qrels FILE         Binary judgments; default: managed resources/queries/main.qrels\n"
        << "  --output DIRECTORY   Result destination; default: project-root/output\n"
        << "  --mode MODE          all, title, title-description, or title-narrative\n"
        << "  --top-k NUMBER       Maximum results per topic; 0 means all positive scores\n"
        << "  --cutoff NUMBER      Supplementary P@K/R@K cutoff; default: 10\n"
        << "                       Must not exceed a positive --top-k when evaluating\n"
        << "  --no-evaluation      Retrieve without opening relevance judgments\n"
        << "  --presentation MODE off, auto, or step; default: auto\n"
        << "  --detail-topic ID    Explain this topic in every mode, or all; default: first\n"
        << "  --help               Show this help\n\n"
        << "Default input paths are absolute and independent of the working directory.\n"
        << "Custom paths may be absolute or relative to the working directory.\n"
        << "Default inputs are compared by content and synchronized before builds and runs.\n"
        << "CMake IR_DATASET_DIRECTORY selects the source of topics and qrels.\n"
        << "An empty dataset directory uses bundled inputs; a configured missing source fails.\n"
        << "Explicit custom inputs are not synchronized or overwritten.\n"
        << "Step mode: Enter continues; q cancels before saving. Closed input uses auto.\n"
        << "The console shows top 10; --top-k controls the saved/evaluated result count.\n"
        << "Detailed tables preview up to 40 terms; every term contributes to scoring.\n"
        << "Primary precision and recall use the same saved list; P@K and R@K use its first K ranks.\n"
        << "Each results row is TOPIC<TAB>DOCUMENT<TAB>UNIQUE#<TAB>COSINE_VALUE.\n"
        << "Ranks start at 1 per topic; equal scores sort by document name.\n"
        << "Out-of-vocabulary terms are ignored; zero-length queries return no results.\n"
        << "Recall uses all relevant qrels documents, including any outside the index.\n"
        << "Unjudged documents count as nonrelevant; precision@K divides by K.\n"
        << "vsm_output.txt contains the selected mode, or title results in all mode.\n"
        << "Its previous contents are completely replaced, never appended.\n"
        << "Managed result/report files are replaced on each successful run.\n"
        << "Every run saves analysis_summary.txt and query_performance.txt.\n"
        << "Evaluation includes AP, MAP, collection recall and recall ceilings.\n"
        << "AP uses the saved ranking and all relevant judgments; top-k truncates AP.\n"
        << "Weighting experiments save weighting_comparison.txt; metrics are unavailable without judgments.\n"
        << "Managed outputs are emptied before writing; cancelled selections do not clear files.\n";
}

}
