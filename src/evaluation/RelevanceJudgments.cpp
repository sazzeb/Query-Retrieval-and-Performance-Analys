// This module loads validated relevance labels for each topic and document.
#include "evaluation/RelevanceJudgments.h"
#include "io/TextFile.h"
#include "input/InputValidation.h"

#include <sstream>
#include <stdexcept>

namespace ir {

// Parse binary judgments and reject malformed records or conflicting labels.
RelevanceJudgments RelevanceJudgments::fromFile(const std::filesystem::path& path) {
    RelevanceJudgments judgments;
    // Validate each judgment record before adding its topic and document mapping.
    const auto consumeLine = [&](const std::string& line) {
        if (trim(line).empty()) {
            return;
        }

        std::istringstream record(line);
        std::string topic;
        std::string iteration;
        std::string document;
        std::string relevance;
        std::string extra;

        if (!(record >> topic >> iteration >> document >> relevance) ||
            (record >> extra) || !isRecordName(document)) {
            throw std::runtime_error("Expected TOPIC ITERATION DOCUMENT RELEVANCY.");
        }

        topic = std::to_string(parseUnsigned(topic));
        parseUnsigned(iteration, true);

        if (relevance != "0" && relevance != "1") {
            throw std::runtime_error("Relevance judgments must be 0 or 1.");
        }

        const bool relevant = relevance == "1";
        const auto [entry, inserted] = judgments.topics_[topic].emplace(document, relevant);

        if (!inserted && entry->second != relevant) {
            throw std::runtime_error("Conflicting judgments for topic " + topic + ": " + document);
        }
    };
    std::istringstream input(readInputText(path, InputLimits::fileBytes));
    std::string line;
    std::size_t lineNumber = 0;

    while (std::getline(input, line)) {
        ++lineNumber;
        try {
            consumeLine(line);
        } catch (const std::exception& error) {
            throw std::runtime_error(path.string() + ":" + std::to_string(lineNumber) + ": " + error.what());
        }
    }

    if (judgments.topics_.empty()) {
        throw std::runtime_error("The relevance judgments file is empty.");
    }

    return judgments;
}
// Find judgments for one topic or report a missing evaluation source.

const std::unordered_map<std::string, bool>& RelevanceJudgments::forTopic(
    const std::string& topicId) const {
    const auto topic = topics_.find(topicId);

    if (topic == topics_.end()) {
        throw std::runtime_error("No relevance judgments for topic " + topicId);
    }

    return topic->second;
}

}
