#pragma once

#include "query/QueryTopic.h"

#include <filesystem>

namespace ir {

// Loads uploaded queries from plain text or structured topic files.
class QueryFileReader {
public:
    // Reads validated topics and assigns identifiers to plain text queries.
    std::vector<QueryTopic> read(const std::filesystem::path& path) const;
};

// Returns query settings whose required fields exist for every topic.
std::vector<QueryMode> availableQueryModes(const std::vector<QueryTopic>& topics);
// Rejects requested settings when uploaded topics lack their required fields.
void validateQueryModes(const std::vector<QueryTopic>& topics, const std::vector<QueryMode>& modes);

}
