// Coordinates upload selection, validation, confirmation, analysis, and optional output browsing.
#include "upload/UploadWorkflow.h"
#include "analysis/AnalysisService.h"

#include <exception>
#include <ostream>
#include <sstream>

namespace ir {

// Runs confirmed analyses and offers input selection again after failures.
int runUploadWorkflow(DialogService& dialogs, const RunOptions& defaults, std::ostream& output) {
    while (true) {
        std::optional<RunOptions> options;

        try {
            options = selectAnalysisInputs(dialogs, defaults, output);

            if (!options) {
                output << "Selection cancelled. Existing output was not changed.\n";
                return 0;
            }

            output << "Preparing selected inputs...\n" << std::flush;
            const auto analysis = prepareAnalysis(*options, output);
            const auto description = analysisDescription(analysis);
            output << description << std::flush;
            const auto preview = analysisPreview(analysis);

            // Confirms prepared inputs before execution can replace existing managed reports.
            if (dialogs.ask("Ready to analyze",
                            preview + "\nRun analysis and replace the previous output files?") !=
                DialogChoice::yes) {
                output << "Analysis cancelled. Existing output was not changed.\n";
                return 0;
            }

            std::istringstream automaticInput;
            runPreparedAnalysis(analysis, output, automaticInput);
        } catch (const std::exception& error) {
            output << "Analysis failed: " << error.what() << '\n';
            if (dialogs.ask("Cannot analyze these inputs",
                            std::string(error.what()) + "\n\nSelect inputs again?") == DialogChoice::yes) {
                continue;
            }
            return 1;
        }

        try {
            if (dialogs.ask("Analysis complete",
                            "Results were saved successfully to:\n" + options->outputDirectory.string() +
                                "\n\nMain ranking: vsm_output.txt\nRun details: analysis_summary.txt\n"
                                "Query timings: query_performance.txt\n" +
                                (options->compareWeighting ? "Experiments: weighting_comparison.txt\n" : "") + "Open "
                                "the output folder?") == DialogChoice::yes) {
                // Opens saved results only after the user requests folder browsing.
                dialogs.openDirectory(options->outputDirectory);
            }
        } catch (const std::exception& error) {
            output << "Results are saved, but the output folder could not be opened: " << error.what()
                   << '\n';
        }

        return 0;
    }
}

}
