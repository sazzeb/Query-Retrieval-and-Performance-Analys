// Summarizes prepared analysis settings for the final native confirmation dialog.
#include "analysis/AnalysisService.h"
#include "application/EvaluationSettings.h"

#include <sstream>

namespace ir {

// Limits query previews and warnings to keep the confirmation readable.
std::string analysisPreview(const PreparedAnalysis& analysis) {
    const auto& options = analysis.options;
    std::ostringstream preview;
    preview << "Queries: " << analysis.topics.size()
            << "\nDocuments: " << analysis.collection.documents().size()
            << "\nCollection: " << (options.documentFiles.empty() ? "existing project index" : "selected documents")
            << "\nQuery file: " << options.topicsFile.filename().string()
            << "\nSettings:";
    for (const auto mode : options.modes) {
        preview << ' ' << queryModeName(mode);
    }
    preview << "\nResults per query: "
            << (options.maximumResults == 0 ? "all positive matches" : std::to_string(options.maximumResults))
            << "\nQuality evaluation: " << (options.evaluateResults ? "precision, recall, AP and MAP" : "unavailable; no judgments")
            << '\n' << evaluationDescription(options)
            << "Weighting experiments: " << (options.compareWeighting ? "four schemes" : "baseline only")
            << "\n\nPrepared query preview:\n";
    for (std::size_t index = 0; index < analysis.topics.size() && index < 5; ++index) {
        const auto& topic = analysis.topics[index];
        preview << "Query " << topic.identifier << ": " << topic.title.substr(0, 160)
                << "\nDescription: " << topic.description.substr(0, 120)
                << "\nNarrative: " << topic.narrative.substr(0, 120) << "\n\n";
    }
    for (std::size_t index = 0; index < analysis.warnings.size() && index < 3; ++index) {
        preview << analysis.warnings[index] << '\n';
    }
    if (analysis.warnings.size() > 3) {
        preview << "Additional collection notices appear in the Run window and saved summary.\n";
    }
    preview << "\nOutput: " << options.outputDirectory.string()
            << "\nExisting managed outputs will be emptied when saving begins."
            << "\nFull methods, settings and comparisons will be saved in the text reports.";
    return preview.str();
}

}
