// Explains observed retrieval quality and collection coverage across query settings.
#include "analysis/ResultInterpretation.h"
#include "application/RunSummary.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>

namespace ir {
namespace {

// Formats metric differences as signed percentage points for readable comparisons.
std::string change(double difference) {
    std::ostringstream text;
    text.imbue(std::locale::classic());
    text << std::showpos << std::fixed << std::setprecision(3) << 100.0 * difference;
    return text.str() + " percentage points";
}

}

// Builds evidence from measured results without assuming query expansion improves quality.
std::string interpretResults(const std::vector<QueryRun>& runs) {
    if (runs.empty()) {
        return {};
    }
    std::ostringstream report;
    report.imbue(std::locale::classic());
    report << std::fixed << std::setprecision(3);
    report << "\nResults interpretation\n"
           << "Main ranking setting: " << queryModeName(primaryRun(runs).mode)
           << ". Separate ranking files retain each selected setting.\n";
    if (runs.front().topics.empty() || !runs.front().topics.front().metrics) {
        report << "Precision, recall, AP and MAP are unavailable without relevance judgments.\n"
               << "Retrieval counts and timings alone cannot establish retrieval quality.\n";
        return report.str();
    }
    report << "Precision uses the entire saved list. P@K divides relevant hits in the first K ranks by K.\n"
           << "Recall and AP use ALL relevant judgments, including documents outside the collection.\n"
           << "AP sums precision at each relevant rank and divides by all relevant judgments.\n"
           << "MAP is the mean AP across every query, including zero-result queries.\n"
           << "If a result limit is selected, AP uses that truncated ranking; unretrieved documents contribute zero.\n"
           << "Unjudged documents are nonrelevant. Undefined zero-denominator metrics are reported as zero.\n"
           << "Collection recall is supplementary: relevant retrieved / relevant indexed.\n\n"
           << "Collection coverage and maximum possible recall\n"
           << "topic\trelevant_in_judgments\trelevant_indexed\trelevant_missing\trecall_ceiling_percent\n";
    for (const auto& topic : runs.front().topics) {
        const auto& metrics = topic.metrics.value();
        report << topic.topicId << '\t' << metrics.relevant << '\t' << metrics.relevantInCollection
               << '\t' << metrics.relevant - metrics.relevantInCollection << '\t'
               << 100.0 * metrics.recallCeiling << '\n';
        if (metrics.relevant == 0) {
            report << "Query " << topic.topicId << ": no relevant judgments; a zero recall ceiling does not measure collection completeness.\n";
        }
    }
    report << "Missing documents cannot be recovered by changing weights. Keep the assigned collection and judgments unchanged.\n"
           << "\nQuery-setting comparison (percentages)\n"
           << "topic\tsetting\tprecision\trecall\tP@K\tR@K\tAP\tcollection_recall\n";
    for (const auto& run : runs) {
        for (const auto& topic : run.topics) {
            const auto& m = topic.metrics.value();
            report << topic.topicId << '\t' << queryModeName(run.mode) << '\t' << 100.0 * m.precision
                   << '\t' << 100.0 * m.recall << '\t' << 100.0 * m.precisionAtCutoff
                   << '\t' << 100.0 * m.recallAtCutoff << '\t' << 100.0 * m.averagePrecision
                   << '\t' << 100.0 * m.collectionRecall << '\n';
        }
    }
    report << "\nMacro averages (percentages; each query has equal weight)\n"
           << "setting\tqueries\tprecision\trecall\tP@K\tR@K\tMAP\n";
    for (const auto& run : runs) {
        const auto m = summarizeRun(run);
        report << queryModeName(run.mode) << '\t' << m.topics << '\t' << 100.0 * m.precision
               << '\t' << 100.0 * m.recall << '\t' << 100.0 * m.precisionAtCutoff
               << '\t' << 100.0 * m.recallAtCutoff << '\t' << 100.0 * m.meanAveragePrecision << '\n';
    }

    report << interpretFindings(runs);
    return report.str();
}

// Builds concise conclusions from measured differences while preserving tied winners.
std::string interpretFindings(const std::vector<QueryRun>& runs) {
    if (runs.empty() || runs.front().topics.empty() || !runs.front().topics.front().metrics) {
        return "Retrieval counts and timings alone cannot establish retrieval quality.\n";
    }
    std::ostringstream report;
    report.imbue(std::locale::classic());
    report << std::fixed << std::setprecision(3) << "\nMeasured findings\n";

    // Finds the title baseline before describing changes from additional fields.
    const auto titleRun = std::find_if(runs.begin(), runs.end(), [](const QueryRun& run) {
        return run.mode == QueryMode::title;
    });
    if (titleRun != runs.end()) {
        for (const auto& run : runs) {
            if (run.mode == QueryMode::title) {
                continue;
            }
            for (const auto& topic : run.topics) {
                const auto baseline = std::find_if(titleRun->topics.begin(), titleRun->topics.end(),
                    [&](const TopicRun& candidate) { return candidate.topicId == topic.topicId; });
                if (baseline == titleRun->topics.end()) {
                    continue;
                }
                const auto& current = topic.metrics.value();
                const auto& original = baseline->metrics.value();
                report << "\nQuery " << topic.topicId << ", " << queryModeName(run.mode) << " versus title:\n"
                       << "Retrieved " << original.retrieved << " -> " << current.retrieved
                       << "; relevant retrieved " << original.relevantRetrieved << " -> " << current.relevantRetrieved
                       << ".\nPrimary precision " << change(current.precision - original.precision)
                       << "; recall " << change(current.recall - original.recall)
                       << ".\nSupplementary P@" << current.cutoff << ' ' << change(current.precisionAtCutoff - original.precisionAtCutoff)
                       << "; R@" << current.cutoff << ' ' << change(current.recallAtCutoff - original.recallAtCutoff)
                       << ".\nSaved-ranking AP " << change(current.averagePrecision - original.averagePrecision) << ".\n";
                if (current.retrieved > original.retrieved && current.relevantRetrieved == original.relevantRetrieved) {
                    report << "Expansion added results without increasing relevant hits in the saved list.\n";
                }
                if (current.relevantInCollection > 0 && current.relevantRetrieved == current.relevantInCollection) {
                    report << "All relevant indexed documents were retrieved; recall has reached the collection ceiling.\n";
                }
            }
        }
    }
    if (runs.size() > 1) {
        // Lists every setting tied for the highest selected summary metric.
        const auto best = [&](auto metric) {
            double maximum = -1.0;
            std::string names;
            for (const auto& run : runs) {
                const double value = metric(summarizeRun(run));
                if (value > maximum + 1e-12) {
                    maximum = value;
                    names = queryModeName(run.mode);
                } else if (std::abs(value - maximum) <= 1e-12) {
                    names += ", " + std::string(queryModeName(run.mode));
                }
            }
            return names;
        };
        report << "\nHighest mean full-list precision: " << best([](const RunSummary& s) { return s.precision; })
               << "\nHighest mean recall: " << best([](const RunSummary& s) { return s.recall; })
               << "\nHighest mean P@K: " << best([](const RunSummary& s) { return s.precisionAtCutoff; })
               << "\nHighest MAP: " << best([](const RunSummary& s) { return s.meanAveragePrecision; }) << '\n';
    } else {
        report << "Only one query setting ran; cross-setting conclusions are unavailable.\n";
    }
    report << "These observations describe this collection and these queries; they do not establish a universal best setting.\n";
    return report.str();
}

}
