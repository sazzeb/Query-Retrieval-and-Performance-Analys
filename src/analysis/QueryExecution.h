#pragma once

#include "application/QueryRun.h"
#include "analysis/AnalysisService.h"

namespace ir {

// Retrieves one prepared query and optionally evaluates its ranked results.
TopicRun retrieveTopic(const PreparedAnalysis& analysis, const VectorSpaceRetriever& retriever,
    const QueryAnalysis& query, const std::string& topicId);

}
