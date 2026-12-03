// Declares the shared preparation and execution interface for both application workflows.
#pragma once

#include "application/RunOptions.h"
#include "evaluation/RelevanceJudgments.h"
#include "index/CollectionIndex.h"
#include "text/TextParser.h"

#include <iosfwd>
#include <optional>

namespace ir {

// Keeps validated inputs, collection data, warnings, and preparation timings together.
struct PreparedAnalysis {
    RunOptions options;
    std::vector<QueryTopic> topics;
    TextParser parser;
    CollectionIndex collection;
    std::optional<RelevanceJudgments> judgments;
    std::vector<std::filesystem::path> protectedInputs;
    std::vector<std::string> previews;
    std::vector<std::string> warnings;
    double preparationSeconds = 0;
    double indexingSeconds = 0;
};

// Validates requested inputs and returns everything required for query execution.
PreparedAnalysis prepareAnalysis(const RunOptions& options, std::ostream& output);
// Returns the complete methods, settings, and provenance description for reporting.
std::string analysisDescription(const PreparedAnalysis& analysis);
// Returns a compact settings preview suitable for native confirmation dialogs.
std::string analysisPreview(const PreparedAnalysis& analysis);
// Executes prepared queries, presents results, and saves the resulting reports.
void runPreparedAnalysis(const PreparedAnalysis& analysis, std::ostream& output, std::istream& input);

}
