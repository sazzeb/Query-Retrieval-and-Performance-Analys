// Defines structured query topics and supported combinations of query fields.
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace ir {

// Selects title text alone or combined with description or narrative.
enum class QueryMode {
    title,
    titleDescription,
    titleNarrative
};

// Returns the display name associated with a query field setting.
std::string_view queryModeName(QueryMode mode);
// Returns the stable filename prefix for a query setting's results.
std::string_view queryModeFileStem(QueryMode mode);
// Parses a requested query setting or expands the all settings option.
std::vector<QueryMode> parseQueryModes(std::string_view value);

// Keeps the query identifier and each original topic field separate.
struct QueryTopic {
    std::string identifier;
    std::string title;
    std::string description;
    std::string narrative;

    // Combines only the fields required by the selected query setting.
    std::string queryText(QueryMode mode) const;
};

}
