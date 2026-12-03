// This module coordinates preparation, retrieval, presentation, evaluation, and report generation.
#include "application/QueryApplication.h"
#include "analysis/AnalysisService.h"
#include "analysis/QueryExecution.h"
#include "analysis/ResultInterpretation.h"
#include "analysis/WeightingComparison.h"
#include "application/CommandLine.h"
#include "application/EvaluationSettings.h"
#include "application/QueryRun.h"
#include "evaluation/RetrievalEvaluator.h"
#include "io/ResultWriter.h"
#include "presentation/ConsolePresenter.h"
#include "retrieval/VectorSpaceRetriever.h"

#include <chrono>
#include <exception>
#include <iomanip>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <unordered_set>
#include <utility>

namespace ir {

// Run the processor using standard input for optional presentation checkpoints.
void runQueryProcessor(const RunOptions& options, std::ostream& output) {
    runQueryProcessor(options, output, std::cin);
}

// Prepare validated inputs before starting the shared query analysis workflow.
void runQueryProcessor(const RunOptions& options, std::ostream& output, std::istream& input) {
    const auto analysis = prepareAnalysis(options, output);
    runPreparedAnalysis(analysis, output, input);
}

// Execute every selected query setting using the prepared collection and judgments.
void runPreparedAnalysis(const PreparedAnalysis& analysis, std::ostream& output, std::istream& input) {
    const auto& options = analysis.options;
    validateEvaluationSettings(options);
    const auto& topics = analysis.topics;
    const auto& parser = analysis.parser;
    const auto& collection = analysis.collection;
    const auto& judgments = analysis.judgments;
    const auto started = std::chrono::steady_clock::now();
    ConsolePresenter presenter(options.presentation, topics, output, input);
    const auto modelStarted = std::chrono::steady_clock::now();
    const VectorSpaceRetriever retriever(collection, parser);
    const double modelSeconds = std::chrono::duration<double>(
        std::chrono::steady_clock::now() - modelStarted).count();
    double processingSeconds = analysis.preparationSeconds + modelSeconds;
    double retrievalSeconds = 0;
    output << "\nIR Engine Query Retrieval and Performance Analysis\n"
           << "Loaded " << collection.documents().size() << " documents and "
           << collection.terms().size() << " terms.\n"
           << "Baseline weighting: raw TF * log10(N/df); full L2 normalization for documents and queries.\n"
           << "Logarithmic TF and boosted title weights are optional, separately labeled experiments.\n"
           << evaluationDescription(options);

    for (const auto& warning : analysis.warnings) {
        output << warning << '\n';
    }

    presenter.showCollection(options, collection, parser.stopwordCount());
    presenter.showTopics(topics);

    std::vector<QueryRun> runs;
    std::unordered_set<std::string> seenModes;

    for (const auto mode : options.modes) {
        if (!seenModes.insert(std::string(queryModeName(mode))).second) {
            throw std::invalid_argument("Query modes must be unique.");
        }

        QueryRun run{mode, {}};

        for (const auto& topic : topics) {
            presenter.beginQuery(topic, mode);
            const bool detailed = presenter.explains(topic.identifier);
            auto operationStarted = std::chrono::steady_clock::now();
            const auto query = retriever.prepareQuery(topic.queryText(mode));
            const auto querySeconds = std::chrono::duration<double>(
                std::chrono::steady_clock::now() - operationStarted).count();
            processingSeconds += querySeconds;
            retrievalSeconds += querySeconds;

            if (detailed) {
                presenter.showPreparation(query);
                presenter.showWeights(query, collection.documents().size());
            }

            auto topicRun = retrieveTopic(analysis, retriever, query, topic.identifier);
            topicRun.timing.preparationSeconds = querySeconds;
            const auto searchSeconds = topicRun.timing.retrievalSeconds + topicRun.timing.evaluationSeconds;
            processingSeconds += searchSeconds;
            retrievalSeconds += searchSeconds;

            if (detailed) {
                std::optional<DocumentExplanation> example;

                if (!topicRun.results.empty()) {
                    example = retriever.explainDocument(query, topicRun.results.front().documentId);
                }

                presenter.showNormalization(query, example);
            }

            if (presenter.enabled()) {
                presenter.showRanking(topicRun, topicRun.statistics, judgments ? &*judgments : nullptr);
            }

            presenter.showEvaluation(topicRun, mode, detailed);
            run.topics.push_back(std::move(topicRun));
        }

        runs.push_back(std::move(run));
    }

    presenter.showComparison(runs);

    // Run optional weighting comparisons without replacing the baseline retrieval results.
    WeightingComparison experiments;
    if (options.compareWeighting) {
        output << "Comparing four weighting schemes using the same collection and queries...\n" << std::flush;
        experiments = compareWeightingSchemes(analysis, runs);
        processingSeconds += experiments.processingSeconds;
        output << experiments.report;
    }

    presenter.beforeSaving(options.outputDirectory);
    const auto summary = options.saveAnalysisSummary ? analysisDescription(analysis) +
        "Baseline IDF and document normalization setup: " + std::to_string(modelSeconds) + " seconds\n" +
        "Query processing and evaluation time: " + std::to_string(retrievalSeconds) + " seconds\n" +
        "Additional weighting experiment time: " + std::to_string(experiments.processingSeconds) + " seconds\n" +
        "Timing excludes graphical selection, preview confirmation, and presentation waits.\n" +
        "Per-query timings and work counts: query_performance.txt. Timings vary between runs.\n" +
        interpretResults(runs) : std::string{};
    // Measure report publication separately from retrieval and interactive presentation time.
    const auto writingStarted = std::chrono::steady_clock::now();
    ResultWriter().write(options.outputDirectory, runs, analysis.protectedInputs, summary, experiments.report);
    processingSeconds += std::chrono::duration<double>(
        std::chrono::steady_clock::now() - writingStarted).count();
    const auto elapsed = analysis.preparationSeconds + std::chrono::duration<double>(
        std::chrono::steady_clock::now() - started).count();

    output << "Collection indexing: " << analysis.indexingSeconds << " seconds; query processing and evaluation: "
           << retrievalSeconds << " seconds.\n";

    presenter.showSaved(options.outputDirectory, runs, processingSeconds, elapsed);
    if (options.saveAnalysisSummary) {
        output << "Run explanation: " << (options.outputDirectory / "analysis_summary.txt").string() << '\n';
    }
    output << "Query timings: " << (options.outputDirectory / "query_performance.txt").string() << '\n';
    if (options.compareWeighting) {
        output << "Weighting comparison: " << (options.outputDirectory / "weighting_comparison.txt").string() << '\n';
    }
    output << "Processed " << topics.size() << " topics in " << runs.size()
           << " modes in " << std::fixed << std::setprecision(3) << processingSeconds
           << " seconds of processing.\n"
           << "Results saved to "
           << std::filesystem::absolute(options.outputDirectory / "vsm_output.txt").string()
           << '\n';
}

// Translate command line arguments into execution and report application failures.
int runQueryApplication(int argumentCount, char* arguments[]) {
    try {
        std::vector<std::string> values;

        for (int position = 1; position < argumentCount; ++position) {
            values.emplace_back(arguments[position]);
        }

        const auto options = parseCommandLine(values);

        if (options.showHelp) {
            printUsage(std::cout);
            return 0;
        }

        runQueryProcessor(options, std::cout);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n'
                  << "Use --help for supported options.\n";
        return 1;
    }
}

}
