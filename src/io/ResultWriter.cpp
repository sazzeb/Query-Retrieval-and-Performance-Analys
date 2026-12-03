// Clears managed reports and publishes rankings, evaluation, and performance outputs.
#include "io/ResultWriter.h"
#include "application/RunSummary.h"

#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <locale>
#include <stdexcept>
#include <string>
#include <system_error>
#include <unordered_set>

namespace ir {
namespace {

// Defines the report files managed together during every save operation.
const std::array<std::string, 9> resultNames{
    "vsm_output.txt",
    "title_results.txt", "title_description_results.txt", "title_narrative_results.txt",
    "evaluation.txt", "comparison.txt", "analysis_summary.txt",
    "query_performance.txt", "weighting_comparison.txt"
};

// Opens an empty output stream with consistent numeric formatting across locales.
std::ofstream openOutput(const std::filesystem::path& path) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);

    if (!output) {
        throw std::runtime_error("Cannot create output: " + path.string());
    }

    output.imbue(std::locale::classic());
    output << std::setprecision(17);
    return output;
}

// Closes an output stream and reports any remaining write failure.
void finishOutput(std::ofstream& output) {
    output.close();

    if (!output) {
        throw std::runtime_error("Cannot finish writing a result file.");
    }
}

// Coordinates exclusive output access, staged publication, and failed publication recovery.
class OutputTransaction {
public:
    // Creates the output directory and reserves an exclusive staging directory.
    explicit OutputTransaction(const std::filesystem::path& directory)
        : directory_(directory), staging_(directory / ".query-output.lock") {
        std::filesystem::create_directories(directory_);

        if (!std::filesystem::create_directory(staging_)) {
            throw std::runtime_error("Another run may be using output: " + staging_.string());
        }
    }

    // Removes temporary files unless failed recovery requires preserving them for inspection.
    ~OutputTransaction() {
        if (!preserveRecoveryFiles_) {
            std::error_code error;
            std::filesystem::remove_all(staging_, error);
        }
    }

    OutputTransaction(const OutputTransaction&) = delete;
    OutputTransaction& operator=(const OutputTransaction&) = delete;

    // Exposes the locked staging directory for writing new report contents.
    const std::filesystem::path& stagingDirectory() const noexcept {
        return staging_;
    }

    // Publishes staged reports and removes managed reports unused by this run.
    void commit() {
        std::vector<std::string> backedUp;
        std::vector<std::string> published;
        backedUp.reserve(resultNames.size());
        published.reserve(resultNames.size());

        try {
            for (const auto& name : resultNames) {
                const auto destination = directory_ / name;

                if (std::filesystem::exists(destination)) {
                    backedUp.push_back(name);
                    std::filesystem::rename(destination, staging_ / (name + ".previous"));
                }

                if (std::filesystem::exists(staging_ / name)) {
                    published.push_back(name);
                    std::filesystem::rename(staging_ / name, destination);
                }
            }
        } catch (...) {
            for (const auto& name : published) {
                std::error_code error;
                std::filesystem::remove(directory_ / name, error);
                preserveRecoveryFiles_ = preserveRecoveryFiles_ || static_cast<bool>(error);
            }

            // Restores prepublication files after failure, although their previous contents were already cleared.
            for (const auto& name : backedUp) {
                std::error_code error;
                const auto backup = staging_ / (name + ".previous");

                if (std::filesystem::exists(backup)) {
                    std::filesystem::rename(backup, directory_ / name, error);
                    preserveRecoveryFiles_ = preserveRecoveryFiles_ || static_cast<bool>(error);
                }
            }

            if (preserveRecoveryFiles_) {
                throw std::runtime_error(
                    "Output publication failed; recovery files remain in " + staging_.string());
            }

            throw;
        }
    }

private:
    std::filesystem::path directory_;
    std::filesystem::path staging_;
    bool preserveRecoveryFiles_ = false;
};

// Rejects unsafe destinations and prevents outputs from overwriting protected input files.
void validateDestinations(
    const std::filesystem::path& directory,
    const std::vector<std::filesystem::path>& inputFiles) {
    for (const auto& name : resultNames) {
        const auto destination = directory / name;

        if (std::filesystem::is_symlink(std::filesystem::symlink_status(destination)) ||
            (std::filesystem::exists(destination) && !std::filesystem::is_regular_file(destination))) {
            throw std::runtime_error("Output must be a regular file: " + destination.string());
        }

        for (const auto& input : inputFiles) {
            const bool samePath = std::filesystem::weakly_canonical(destination) ==
                std::filesystem::weakly_canonical(input);
            const bool sameFile = std::filesystem::exists(destination) &&
                std::filesystem::exists(input) && std::filesystem::equivalent(destination, input);

            if (samePath || sameFile) {
                throw std::runtime_error("An output would overwrite input: " + input.string());
            }
        }
    }
}

// Verifies ranking integrity before clearing any previously saved output contents.
void validateRanking(const TopicRun& topic) {
    std::unordered_set<Identifier> identifiers;
    std::unordered_set<std::string> names;
    const SearchResult* previous = nullptr;
    if (topic.topicId.empty() || topic.topicId.find_first_of("\t\r\n") != std::string::npos) {
        throw std::invalid_argument("A ranking requires a valid single-column topic identifier.");
    }
    for (const auto& result : topic.results) {
        if (!std::isfinite(result.cosineScore) || result.cosineScore <= 0.0 || result.cosineScore > 1.0) {
            throw std::invalid_argument("Saved cosine scores must be finite, positive and no greater than one.");
        }
        if (result.documentName.empty() || result.documentName.find_first_of("\t\r\n") != std::string::npos ||
            !identifiers.insert(result.documentId).second || !names.insert(result.documentName).second) {
            throw std::invalid_argument("A ranking requires unique documents with single-column names.");
        }
        if (previous && (result.cosineScore > previous->cosineScore ||
            (result.cosineScore == previous->cosineScore && result.documentName < previous->documentName))) {
            throw std::invalid_argument("Rankings must descend by cosine, with document names resolving ties.");
        }
        previous = &result;
    }
}

// Writes four ranking columns and restarts rank numbering for each query.
void writeRankings(const std::filesystem::path& path, const QueryRun& run) {
    auto output = openOutput(path);

    for (const auto& topic : run.topics) {
        for (std::size_t position = 0; position < topic.results.size(); ++position) {
            const auto& result = topic.results[position];
            output << topic.topicId << '\t' << result.documentName << '\t'
                   << position + 1 << '\t' << result.cosineScore << '\n';
        }
    }

    finishOutput(output);
}

// Writes individual query metrics and equally weighted summaries for each setting.
void writeEvaluation(
    const std::filesystem::path& directory,
    const std::vector<QueryRun>& runs) {
    auto details = openOutput(directory / "evaluation.txt");
    auto comparison = openOutput(directory / "comparison.txt");
    details << "mode\ttopic\tretrieved\trelevant_in_qrels\trelevant_in_collection"
            << "\trelevant_retrieved\tprecision\trecall\tcutoff\tprecision_at_cutoff"
            << "\trecall_at_cutoff\taverage_precision\tcollection_recall\trecall_ceiling\n";
    comparison << "mode\ttopics\tmean_precision\tmean_recall\tcutoff"
               << "\tmean_precision_at_cutoff\tmean_recall_at_cutoff\tmean_average_precision\n";

    for (const auto& run : runs) {
        for (const auto& topic : run.topics) {
            const auto& metrics = topic.metrics.value();
            details << queryModeName(run.mode) << '\t' << topic.topicId << '\t'
                    << metrics.retrieved << '\t' << metrics.relevant << '\t'
                    << metrics.relevantInCollection << '\t' << metrics.relevantRetrieved << '\t'
                    << metrics.precision << '\t' << metrics.recall << '\t'
                    << metrics.cutoff << '\t' << metrics.precisionAtCutoff << '\t'
                    << metrics.recallAtCutoff << '\t' << metrics.averagePrecision << '\t'
                    << metrics.collectionRecall << '\t' << metrics.recallCeiling << '\n';
        }

        const auto summary = summarizeRun(run);
        comparison << queryModeName(run.mode) << '\t' << summary.topics << '\t'
                   << summary.precision << '\t' << summary.recall << '\t'
                   << summary.cutoff << '\t' << summary.precisionAtCutoff << '\t'
                   << summary.recallAtCutoff << '\t' << summary.meanAveragePrecision << '\n';
    }

    finishOutput(details);
    finishOutput(comparison);
}

// Records query phase timings and traversal counts without presentation delays.
void writePerformance(const std::filesystem::path& directory, const std::vector<QueryRun>& runs) {
    auto output = openOutput(directory / "query_performance.txt");
    output << "mode\ttopic\tquery_preparation_seconds\tretrieval_seconds\tevaluation_seconds"
           << "\ttotal_query_seconds\tposting_lists\tpostings\tcandidate_documents\tpositive_documents"
           << "\treturned_documents\tevaluated\n";
    for (const auto& run : runs) {
        for (const auto& topic : run.topics) {
            const auto& timing = topic.timing;
            const auto& statistics = topic.statistics;
            output << queryModeName(run.mode) << '\t' << topic.topicId << '\t'
                   << timing.preparationSeconds << '\t' << timing.retrievalSeconds << '\t';
            if (topic.metrics) {
                output << timing.evaluationSeconds;
            } else {
                output << "NA";
            }
            output << '\t' << timing.totalSeconds() << '\t' << statistics.postingListsVisited << '\t'
                   << statistics.postingsVisited << '\t' << statistics.candidateDocuments << '\t'
                   << statistics.positiveDocuments << '\t' << topic.results.size() << '\t'
                   << (topic.metrics ? "yes" : "no") << '\n';
        }
    }
    finishOutput(output);
}

}

// Validates each batch before clearing managed files and staging replacement reports.
void ResultWriter::write(
    const std::filesystem::path& directory,
    const std::vector<QueryRun>& runs,
    const std::vector<std::filesystem::path>& inputFiles, const std::string& analysisSummary,
    const std::string& weightingComparison) const {
    if (runs.empty() || runs.front().topics.empty()) {
        throw std::invalid_argument("A result batch must contain topics.");
    }

    const bool evaluated = runs.front().topics.front().metrics.has_value();

    for (const auto& run : runs) {
        if (run.topics.empty()) {
            throw std::invalid_argument("Each query mode must contain topics.");
        }

        for (const auto& topic : run.topics) {
            if (topic.metrics.has_value() != evaluated) {
                throw std::invalid_argument("Evaluation must be consistent across a batch.");
            }
            validateRanking(topic);
        }
    }

    validateDestinations(directory, inputFiles);
    OutputTransaction transaction(directory);
    for (const auto& name : resultNames) {
        // Completely empties each managed destination before any replacement content is written.
        auto output = openOutput(directory / name);
        finishOutput(output);
    }

    for (const auto& run : runs) {
        writeRankings(transaction.stagingDirectory() /
            (std::string(queryModeFileStem(run.mode)) + "_results.txt"), run);
    }

    writeRankings(transaction.stagingDirectory() / "vsm_output.txt", primaryRun(runs));
    writePerformance(transaction.stagingDirectory(), runs);

    if (evaluated) {
        writeEvaluation(transaction.stagingDirectory(), runs);
    }

    if (!analysisSummary.empty()) {
        auto summary = openOutput(transaction.stagingDirectory() / "analysis_summary.txt");
        summary << analysisSummary;
        finishOutput(summary);
    }

    if (!weightingComparison.empty()) {
        auto comparison = openOutput(transaction.stagingDirectory() / "weighting_comparison.txt");
        comparison << weightingComparison;
        finishOutput(comparison);
    }

    transaction.commit();
}

}
