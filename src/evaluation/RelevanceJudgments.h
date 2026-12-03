#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>

namespace ir {

// Stores binary document relevance by topic for repeated evaluation lookups.
class RelevanceJudgments {
public:
    // Loads validated topic and document judgments from the supplied file.
    static RelevanceJudgments fromFile(const std::filesystem::path& path);

    // Returns judgments for one topic and rejects unknown topic identifiers.
    const std::unordered_map<std::string, bool>& forTopic(
        const std::string& topicId) const;

private:
    std::unordered_map<std::string, std::unordered_map<std::string, bool>> topics_;
};

}
