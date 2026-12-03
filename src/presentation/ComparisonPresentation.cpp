// Presents query setting comparisons using measured effectiveness and query processing times.
#include "presentation/ConsolePresenter.h"
#include "presentation/ConsoleTable.h"
#include "application/RunSummary.h"
#include "analysis/ResultInterpretation.h"

#include <ostream>

namespace ir {

// Combines individual query results, equal topic averages, and interpretation in one presentation.
void ConsolePresenter::showComparison(const std::vector<QueryRun>& runs) {
    if (!enabled()) {
        return;
    }

    stage(8, "Compare query settings");
    const bool evaluated = runs.front().topics.front().metrics.has_value();
    std::vector<std::vector<std::string>> rows;
    std::vector<std::vector<std::string>> cutoffRows;
    const auto cutoff = evaluated ? std::to_string(runs.front().topics.front().metrics->cutoff) : "";

    for (const auto& topic : runs.front().topics) {
        for (const auto& run : runs) {
            for (const auto& candidate : run.topics) {
                if (candidate.topicId != topic.topicId) {
                    continue;
                }

                std::vector<std::string> row{candidate.topicId,
                    std::string(queryModeName(run.mode)), std::to_string(candidate.results.size())};

                if (evaluated) {
                    const auto& metrics = candidate.metrics.value();
                    row.insert(row.end(), {std::to_string(metrics.relevantRetrieved),
                        formatPercentage(metrics.precision), formatPercentage(metrics.recall),
                        formatPercentage(metrics.averagePrecision)});
                    cutoffRows.push_back({candidate.topicId, std::string(queryModeName(run.mode)),
                        formatPercentage(metrics.precisionAtCutoff), formatPercentage(metrics.recallAtCutoff),
                        formatPercentage(metrics.collectionRecall)});
                }

                rows.push_back(std::move(row));
            }
        }
    }

    std::vector<std::string> headings{"Topic", "Setting", "Retrieved"};

    if (evaluated) {
        output_ << "PRIMARY: precision and recall over each query's entire saved ranking.\n"
                << "AP also uses that ranking and all relevant judgments. Values below are percentages.\n";
        headings.insert(headings.end(), {"Relevant", "Precision", "Recall", "AP"});
    }

    writeConsoleTable(output_, headings, rows);

    if (evaluated) {
        output_ << "\nSUPPLEMENTARY: P@" << cutoff << " and R@" << cutoff << " use the first " << cutoff << " ranks.\n"
                << "Collection recall uses hits in the entire saved list divided by indexed relevant documents.\n";
        writeConsoleTable(output_, {"Topic", "Setting", "P@" + cutoff, "R@" + cutoff, "Collection recall"}, cutoffRows);
        rows.clear();
        cutoffRows.clear();

        for (const auto& run : runs) {
            const auto summary = summarizeRun(run);
            rows.push_back({std::string(queryModeName(run.mode)), std::to_string(summary.topics),
                formatPercentage(summary.precision), formatPercentage(summary.recall),
                formatPercentage(summary.meanAveragePrecision)});
            cutoffRows.push_back({std::string(queryModeName(run.mode)),
                formatPercentage(summary.precisionAtCutoff), formatPercentage(summary.recallAtCutoff)});
        }

        output_ << "\nMacro averages: each topic has equal weight, including topics without results.\n";
        writeConsoleTable(output_, {"Setting", "Topics", "Mean precision", "Mean recall", "MAP"}, rows);
        output_ << "Supplementary macro averages:\n";
        writeConsoleTable(output_, {"Setting", "Mean P@" + cutoff, "Mean R@" + cutoff}, cutoffRows);

        rows.clear();
        for (const auto& topic : runs.front().topics) {
            const auto& metrics = topic.metrics.value();
            rows.push_back({topic.topicId, std::to_string(metrics.relevant),
                std::to_string(metrics.relevantInCollection),
                std::to_string(metrics.relevant - metrics.relevantInCollection),
                metrics.relevant == 0 ? "N/A: no relevant qrels" : formatPercentage(metrics.recallCeiling)});
        }
        output_ << "\nCollection coverage (unchanged across all query settings):\n";
        writeConsoleTable(output_, {"Topic", "Relevant qrels", "Indexed", "Missing", "Recall ceiling"}, rows);
        output_ << "Recall ceiling = relevant indexed / all relevant judgments. Missing documents cannot be retrieved.\n"
                << "Low full-list precision is possible when retrieving every positive match; compare P@K separately.\n"
                << "AP averages precision at relevant ranks using all relevant judgments; MAP averages AP across queries.\n";
    } else {
        output_ << "Precision and recall are unavailable because evaluation is disabled.\n";
    }

    if (runs.size() == 1) {
        output_ << "Only one setting ran. Comparing expansions requires description or narrative fields.\n";
    }

    rows.clear();
    for (const auto& run : runs) {
        double total = 0.0;
        for (const auto& topic : run.topics) {
            total += topic.timing.totalSeconds();
        }
        rows.push_back({std::string(queryModeName(run.mode)), formatNumber(total * 1000.0, 3),
            formatNumber(total * 1000.0 / static_cast<double>(run.topics.size()), 3)});
    }
    // Shows measured query latency separately from preparation and presentation overhead.
    writeConsoleTable(output_, {"Setting", "Total query ms", "Mean query ms"}, rows);
    output_ << "Query timing excludes collection loading, model setup, presentation and file writing.\n"
            << "Each query is timed once; use repeated measurements before drawing speed conclusions.\n"
            << interpretFindings(runs);
    checkpoint();
}

}
