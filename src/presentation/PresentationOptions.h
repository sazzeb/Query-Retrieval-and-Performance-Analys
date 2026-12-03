#pragma once

#include <string>
#include <string_view>

namespace ir {

// Defines whether presentations are disabled, automatic, or paused between stages.
enum class PresentationMode { off, automatic, step };

// Stores presentation behavior and the topic selected for detailed explanations.
struct PresentationOptions {
    PresentationMode mode = PresentationMode::automatic;
    std::string detailedTopic;
};

// Converts a supported presentation option into its corresponding enumeration value.
PresentationMode parsePresentationMode(std::string_view value);

}
