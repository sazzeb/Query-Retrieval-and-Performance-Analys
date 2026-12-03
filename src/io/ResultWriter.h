#pragma once

#include "application/QueryRun.h"

#include <filesystem>
#include <vector>

namespace ir {

// Writes managed text reports while protecting inputs and coordinating output access.
class ResultWriter {
public:
    // Clears managed destinations before saving rankings and any requested analysis reports.
    void write(
        const std::filesystem::path& directory,
        const std::vector<QueryRun>& runs,
        const std::vector<std::filesystem::path>& inputFiles,
        const std::string& analysisSummary = {},
        const std::string& weightingComparison = {}) const;
};

}
