// Compares alternative weighting schemes while preserving the baseline ranking outputs.
#include "analysis/WeightingComparison.h"
#include "analysis/QueryExecution.h"
#include "application/RunSummary.h"

#include <chrono>
#include <iomanip>
#include <locale>
#include <sstream>

namespace ir {

// Evaluates four weighting combinations using identical queries and collection settings.
WeightingComparison compareWeightingSchemes(const PreparedAnalysis& analysis,
    const std::vector<QueryRun>& baseline) {
    using Clock = std::chrono::steady_clock;
    const auto started = Clock::now();
    std::ostringstream report;
    report.imbue(std::locale::classic());
    report << std::setprecision(17)
           << "Weighting experiment: identical queries, collection, stopwords, cutoff and result limit.\n"
           << "Default ranking files always use raw_title_1. Experiments do not replace them.\n"
           << "Raw: g(tf)=tf. Log: g(tf)=1+log10(tf) for tf>0, otherwise zero.\n"
           << "Document weight=g(raw_tf)*log10(N/df). Query weight=g(effective_tf)*log10(N/df).\n"
           << "effective_tf=title_multiplier*title_tf+expansion_tf; repeated terms across fields are combined.\n"
           << "All schemes use full L2 norms for both vectors. Log schemes recompute document norms.\n"
           << "Title multiplier=2 is an exploratory fixed value, not a tuned optimum.\n"
           << "Metrics are fractions. AP uses all relevant judgments even when results are limited.\n"
           << "Mean rows use equal query weights; their average_precision column is MAP and query_seconds is mean latency.\n"
           << "Delta columns subtract the raw_title_1 result for the same query and setting; positive means higher effectiveness.\n"
           << "With all positive matches retained, weighting can change rank order without changing full-list precision or recall.\n"
           << "Use P@K and AP/MAP to assess those ranking changes. Raw title-only scaling cancels during cosine normalization.\n"
           << "Latency is one observation, excludes presentation and model setup; cache/order effects prevent firm speed conclusions.\n"
           << "Baseline rows reuse the actual baseline run. Zero differences are valid outcomes.\n\n"
           << "scope\tscheme\tmode\ttopic\tretrieved\tprecision\trecall\tprecision_at_cutoff\trecall_at_cutoff"
           << "\taverage_precision\tdelta_precision\tdelta_recall\tdelta_precision_at_cutoff\tdelta_average_precision\tquery_seconds\n";

    for (const WeightingScheme scheme : {WeightingScheme{},
            WeightingScheme{TermWeighting::logarithmic, 1},
            WeightingScheme{TermWeighting::raw, 2},
            WeightingScheme{TermWeighting::logarithmic, 2}}) {
        const bool isBaseline = scheme.termFrequency == TermWeighting::raw && scheme.titleMultiplier == 1;
        const auto setupStarted = Clock::now();
        std::optional<VectorSpaceRetriever> retriever;
        // Recomputes model weights and document norms for each alternative scheme.
        if (!isBaseline) {
            retriever.emplace(analysis.collection, analysis.parser, scheme);
        }
        const double setupSeconds = std::chrono::duration<double>(Clock::now() - setupStarted).count();
        for (const auto& originalRun : baseline) {
            QueryRun run{originalRun.mode, {}};
            double totalSeconds = 0.0;
            for (std::size_t index = 0; index < analysis.topics.size(); ++index) {
                const auto& topic = analysis.topics[index];
                const auto& original = originalRun.topics.at(index);
                TopicRun current;
                if (isBaseline) {
                    // Reuses measured baseline results instead of introducing another timing observation.
                    current = original;
                } else {
                    const auto queryStarted = Clock::now();
                    const auto query = retriever->prepareQuery(topic.queryText(originalRun.mode), topic.title);
                    const double querySeconds = std::chrono::duration<double>(Clock::now() - queryStarted).count();
                    current = retrieveTopic(analysis, *retriever, query, topic.identifier);
                    current.timing.preparationSeconds = querySeconds;
                }
                const double seconds = current.timing.totalSeconds();
                totalSeconds += seconds;
                report << "query\t" << weightingName(scheme) << '\t' << queryModeName(run.mode)
                       << '\t' << topic.identifier << '\t' << current.results.size();
                if (current.metrics) {
                    const auto& m = *current.metrics;
                    const auto& b = *original.metrics;
                    report << '\t' << m.precision << '\t' << m.recall << '\t' << m.precisionAtCutoff
                           << '\t' << m.recallAtCutoff << '\t' << m.averagePrecision
                           << '\t' << m.precision - b.precision << '\t' << m.recall - b.recall
                           << '\t' << m.precisionAtCutoff - b.precisionAtCutoff
                           << '\t' << m.averagePrecision - b.averagePrecision;
                } else {
                    report << "\tNA\tNA\tNA\tNA\tNA\tNA\tNA\tNA\tNA";
                }
                report << '\t' << seconds << '\n';
                run.topics.push_back(std::move(current));
            }
            // Aggregates query metrics equally and reports changes against the baseline.
            report << "mean\t" << weightingName(scheme) << '\t' << queryModeName(run.mode) << "\tALL\tNA";
            if (analysis.judgments) {
                const auto m = summarizeRun(run);
                const auto b = summarizeRun(originalRun);
                report << '\t' << m.precision << '\t' << m.recall << '\t' << m.precisionAtCutoff
                       << '\t' << m.recallAtCutoff << '\t' << m.meanAveragePrecision
                       << '\t' << m.precision - b.precision << '\t' << m.recall - b.recall
                       << '\t' << m.precisionAtCutoff - b.precisionAtCutoff
                       << '\t' << m.meanAveragePrecision - b.meanAveragePrecision;
            } else {
                report << "\tNA\tNA\tNA\tNA\tNA\tNA\tNA\tNA\tNA";
            }
            report << '\t' << totalSeconds / static_cast<double>(run.topics.size()) << '\n';
        }
        report << "Model setup seconds for " << weightingName(scheme) << ": ";
        if (isBaseline) {
            report << "reused; see analysis_summary.txt\n";
        } else {
            report << setupSeconds << '\n';
        }
    }
    report << "\nCompare improvements and regressions per query as well as MAP.\n"
           << "Keep raw_title_1 as the reference baseline. Validate any proposed default change on additional held-out queries.\n"
           << "Without judgments, quality comparisons are unavailable; NA values must not be interpreted as zero.\n";
    return {report.str(), std::chrono::duration<double>(Clock::now() - started).count()};
}

}
