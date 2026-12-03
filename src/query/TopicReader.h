#pragma once

#include "query/QueryTopic.h"

#include <filesystem>
#include <vector>

namespace ir {

// Parses structured topic records while preserving their separate query fields.
class TopicReader {
public:
    // Loads and validates structured query topics from a text file.
    std::vector<QueryTopic> read(const std::filesystem::path& path) const;
    // Parses already loaded topic contents and rejects malformed record structure.
    std::vector<QueryTopic> parseContent(const std::string& content) const;
};

}
