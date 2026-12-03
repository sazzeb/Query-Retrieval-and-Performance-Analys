// This module maps query settings to labels and selected topic fields.
#include "query/QueryTopic.h"

#include <stdexcept>

namespace ir {

// Return the readable label associated with a supported query setting.
std::string_view queryModeName(QueryMode mode) {
    switch (mode) {
        case QueryMode::title:
            return "title";
        case QueryMode::titleDescription:
            return "title-description";
        case QueryMode::titleNarrative:
            return "title-narrative";
    }

    throw std::invalid_argument("Unknown query mode.");
}

// Return the stable filename component used for this query setting.
std::string_view queryModeFileStem(QueryMode mode) {
    switch (mode) {
        case QueryMode::title:
            return "title";
        case QueryMode::titleDescription:
            return "title_description";
        case QueryMode::titleNarrative:
            return "title_narrative";
    }

    throw std::invalid_argument("Unknown query mode.");
}

// Convert a setting name into one mode or all available modes.
std::vector<QueryMode> parseQueryModes(std::string_view value) {
    if (value == "all") {
        return {QueryMode::title, QueryMode::titleDescription, QueryMode::titleNarrative};
    }

    for (const auto mode : {QueryMode::title, QueryMode::titleDescription,
            QueryMode::titleNarrative}) {
        if (value == queryModeName(mode)) {
            return {mode};
        }
    }

    throw std::invalid_argument(
        "Query mode must be all, title, title-description, or title-narrative.");
}

// Combine the title with only the expansion selected for retrieval.
std::string QueryTopic::queryText(QueryMode mode) const {
    queryModeName(mode);

    if (mode == QueryMode::title) {
        return title;
    }

    const auto& expansion = mode == QueryMode::titleDescription ? description : narrative;

    if (expansion.empty()) {
        throw std::runtime_error(
            "Topic " + identifier + " is missing text for " + std::string(queryModeName(mode)));
    }

    return title + " " + expansion;
}

}
