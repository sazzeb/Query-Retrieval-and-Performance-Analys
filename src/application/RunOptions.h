#pragma once

#include "query/QueryTopic.h"
#include "presentation/PresentationOptions.h"

#include <filesystem>
#include <vector>

namespace ir {

// Collects reusable defaults and user selections for both query application workflows.
struct RunOptions {
    std::filesystem::path indexDirectory = std::filesystem::path(IR_DEFAULT_RESOURCE_DIRECTORY) / "index";
    std::filesystem::path topicsFile = std::filesystem::path(IR_DEFAULT_RESOURCE_DIRECTORY) / "queries/topics.txt";
    std::filesystem::path stopwordsFile = std::filesystem::path(IR_DEFAULT_RESOURCE_DIRECTORY) / "text/stoplist.txt";
    std::filesystem::path judgmentsFile = std::filesystem::path(IR_DEFAULT_RESOURCE_DIRECTORY) / "queries/main.qrels";
    std::filesystem::path outputDirectory = IR_DEFAULT_OUTPUT_DIRECTORY;
    // An empty document selection uses the existing configured collection index.
    std::vector<std::filesystem::path> documentFiles;
    std::filesystem::path documentRoot;
    std::vector<QueryMode> modes = {
        QueryMode::title, QueryMode::titleDescription, QueryMode::titleNarrative
    };
    // Zero retains every positive match instead of applying a ranking limit.
    std::size_t maximumResults = 0;
    std::size_t evaluationCutoff = 10;
    PresentationOptions presentation;
    bool evaluateResults = true;
    bool showHelp = false;
    bool uploadedQueries = false;
    bool saveAnalysisSummary = true;
    bool compareWeighting = false;
};

}
