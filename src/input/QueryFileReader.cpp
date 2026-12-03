// This module accepts plain query lines and structured TREC topic files.
#include "input/QueryFileReader.h"
#include "input/InputValidation.h"
#include "io/TextFile.h"
#include "query/TopicReader.h"

#include <algorithm>
#include <sstream>
#include <stdexcept>

namespace ir {

// Detect supported query formats and assign identifiers to plain text lines.
std::vector<QueryTopic> QueryFileReader::read(const std::filesystem::path& path) const {
    const auto extension = lowercaseExtension(path);

    if (extension != ".txt" && extension != ".trec" && extension != ".topics" && extension != ".sgm" &&
        extension != ".sgml") {
        throw std::runtime_error("Select a .txt query file or a TREC topic file.");
    }

    const auto content = readInputText(path, InputLimits::queryBytes);

    if (trim(content).front() == '<') {
        return TopicReader().parseContent(content);
    }

    if (extension != ".txt") {
        throw std::runtime_error("Structured topic files must contain <top> records.");
    }

    std::istringstream input(content);
    std::vector<QueryTopic> topics;
    std::string line;

    while (std::getline(input, line)) {
        line = trim(line);

        if (line.empty()) {
            continue;
        }

        if (line.size() > 65536 || topics.size() >= InputLimits::queries) {
            throw std::runtime_error("Query length or query count exceeds the supported limit.");
        }

        topics.push_back({std::to_string(topics.size() + 1), line, {}, {}});
    }

    return topics;
}

// Offer expansion settings only when every query contains the required field.
std::vector<QueryMode> availableQueryModes(const std::vector<QueryTopic>& topics) {
    if (topics.empty()) {
        throw std::runtime_error("At least one query is required.");
    }

    std::vector<QueryMode> modes{QueryMode::title};

    if (std::all_of(topics.begin(), topics.end(),
                    [](const auto& topic) { return !trim(topic.description).empty(); })) {
        modes.push_back(QueryMode::titleDescription);
    }

    if (std::all_of(topics.begin(), topics.end(),
                    [](const auto& topic) { return !trim(topic.narrative).empty(); })) {
        modes.push_back(QueryMode::titleNarrative);
    }

    return modes;
}

// Reject requested query settings that the selected topics cannot support.
void validateQueryModes(const std::vector<QueryTopic>& topics, const std::vector<QueryMode>& modes) {
    const auto available = availableQueryModes(topics);

    for (const auto mode : modes) {
        if (std::find(available.begin(), available.end(), mode) == available.end()) {
            throw std::runtime_error("Every query needs the fields required for " +
                                     std::string(queryModeName(mode)));
        }
    }
}

}
