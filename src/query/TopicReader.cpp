// This module parses structured topics while validating identifiers and field boundaries.
#include "query/TopicReader.h"
#include "io/TextFile.h"
#include "input/InputValidation.h"

#include <array>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace ir {
namespace {

// Remove optional field labels without adding metadata to query text.
std::string removeLabel(std::string_view value, std::string_view label) {
    auto text = trim(value);

    if (text.compare(0, label.size(), label) == 0) {
        text = trim(std::string_view(text).substr(label.size()));
    }

    return text;
}

// Maintain topic parsing state while rejecting duplicate fields and identifiers.
class TopicParser {
public:
    // Append text only when a recognized topic field is active.
    void appendText(std::string_view text) {
        if (activeField_) {
            fields_[*activeField_].append(text);
        } else if (!trim(text).empty()) {
            throw std::runtime_error("Topic text must follow a recognized field tag.");
        }
    }

    // Process topic boundaries and validate each opening or closing field tag.
    void readTag(std::string tag) {
        for (char& character : tag) {
            if (character >= 'A' && character <= 'Z') {
                character = static_cast<char>(character + ('a' - 'A'));
            }
        }

        if (tag == "top") {
            if (insideTopic_) {
                throw std::runtime_error("Nested topic blocks are not allowed.");
            }

            insideTopic_ = true;
            fields_ = {};
            seenFields_ = {};
            activeField_.reset();
            return;
        }

        if (!insideTopic_) {
            throw std::runtime_error("Expected an opening <top> tag.");
        }

        if (tag == "/top") {
            finishTopic();
            return;
        }

        constexpr std::array<std::string_view, 4> tags{"num", "title", "desc", "narr"};
        const bool closing = !tag.empty() && tag.front() == '/';
        const std::string_view name = std::string_view(tag).substr(closing ? 1 : 0);

        for (std::size_t field = 0; field < tags.size(); ++field) {
            if (name != tags[field]) {
                continue;
            }

            if (closing) {
                if (!activeField_ || *activeField_ != field) {
                    throw std::runtime_error("Mismatched topic field closing tag.");
                }

                activeField_.reset();
            } else {
                if (seenFields_[field]) {
                    throw std::runtime_error("Duplicate topic field: " + std::string(name));
                }

                seenFields_[field] = true;
                activeField_ = field;
            }

            return;
        }

        throw std::runtime_error("Unknown topic tag: <" + tag + ">");
    }

    // Return completed topics only after all structural checks have passed.
    std::vector<QueryTopic> finish() {
        if (insideTopic_) {
            throw std::runtime_error("Topic is missing its closing </top> tag.");
        }

        if (topics_.empty()) {
            throw std::runtime_error("No topics were found.");
        }

        return std::move(topics_);
    }

private:
    // Validate required topic fields before storing a uniquely identified query.
    void finishTopic() {
        if (topics_.size() >= InputLimits::queries) {
            throw std::runtime_error("The query count exceeds the supported limit.");
        }

        const auto identifier = std::to_string(
            parseUnsigned(removeLabel(fields_[0], "Number:")));
        const auto title = trim(fields_[1]);

        if (title.empty()) {
            throw std::runtime_error("Topic " + identifier + " has no title.");
        }

        if (!topicIdentifiers_.insert(identifier).second) {
            throw std::runtime_error("Duplicate topic identifier: " + identifier);
        }

        topics_.push_back({
            identifier, title,
            removeLabel(fields_[2], "Description:"),
            removeLabel(fields_[3], "Narrative:")
        });
        insideTopic_ = false;
        activeField_.reset();
    }

    bool insideTopic_ = false;
    std::optional<std::size_t> activeField_;
    std::array<std::string, 4> fields_;
    std::array<bool, 4> seenFields_{};
    std::unordered_set<std::string> topicIdentifiers_;
    std::vector<QueryTopic> topics_;
};

}

// Read a bounded topic file and attach its path to errors.
std::vector<QueryTopic> TopicReader::read(const std::filesystem::path& path) const {
    try {
        return parseContent(readInputText(path, InputLimits::queryBytes));
    } catch (const std::exception& error) {
        throw std::runtime_error(path.string() + ": " + error.what());
    }
}

// Separate markup from field text and assemble validated topic records.
std::vector<QueryTopic> TopicReader::parseContent(const std::string& content) const {
    if (content.size() > InputLimits::queryBytes) {
        throw std::runtime_error("Topic content exceeds the size limit.");
    }

    TopicParser parser;
    std::size_t position = 0;

    while (position < content.size()) {
        const auto opening = content.find('<', position);
        const auto end = opening == std::string::npos ? content.size() : opening;
        parser.appendText(std::string_view(content).substr(position, end - position));

        if (opening == std::string::npos) {
            break;
        }

        const auto closing = content.find('>', opening + 1);

        if (closing == std::string::npos) {
            throw std::runtime_error("Unterminated topic tag.");
        }

        parser.readTag(trim(std::string_view(content).substr(
            opening + 1, closing - opening - 1)));
        position = closing + 1;
    }

    return parser.finish();
}

}
