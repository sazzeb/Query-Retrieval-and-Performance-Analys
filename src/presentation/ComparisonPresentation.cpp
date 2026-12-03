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
                        formatPercentage(metrics.precisionAtCutoff),
                        formatPercentage(metrics.recallAtCutoff), formatPercentage(metrics.averagePrecision),
                        formatPercentage(metrics.collectionRecall)});
                }

                rows.push_back(std::move(row));
            }
        }
    }

    std::vector<std::string> headings{"Topic", "Setting", "Retrieved"};

    if (evaluated) {
        const auto cutoff = std::to_string(runs.front().topics.front().metrics->cutoff);
        headings.insert(headings.end(), {"Relevant", "Precision", "Recall", "P@" + cutoff, "R@" + cutoff,
            "AP", "Collection recall"});
    }

    writeConsoleTable(output_, headings, rows);

    if (evaluated) {
        rows.clear();

        for (const auto& run : runs) {
            const auto summary = summarizeRun(run);
            rows.push_back({std::string(queryModeName(run.mode)), std::to_string(summary.topics),
                formatPercentage(summary.precision), formatPercentage(summary.recall),
                formatPercentage(summary.precisionAtCutoff), formatPercentage(summary.recallAtCutoff),
                formatPercentage(summary.meanAveragePrecision)});
        }

        output_ << "\nMacro averages: each topic has equal weight, including topics without results.\n";
        const auto cutoff = std::to_string(runs.front().topics.front().metrics->cutoff);
        writeConsoleTable(output_, {"Setting", "Topics", "Mean precision", "Mean recall",
            "Mean P@" + cutoff, "Mean R@" + cutoff, "MAP"}, rows);
        output_ << "Full-list precision and recall evaluate the saved result list.\n"
                << "Query expansion may improve recall while adding nonrelevant results.\n"
                << "Compare each topic as well as the averages; a few topics cannot establish a universal best setting.\n";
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
            << interpretResults(runs);
    checkpoint();
}

}
