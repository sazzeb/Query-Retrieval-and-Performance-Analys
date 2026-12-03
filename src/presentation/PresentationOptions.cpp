// Translates presentation options into supported automatic, paused, or disabled modes.
#include "presentation/PresentationOptions.h"

#include <stdexcept>

namespace ir {

// Accepts supported presentation names and rejects every unrecognized option value.
PresentationMode parsePresentationMode(std::string_view value) {
    if (value == "off") {
        return PresentationMode::off;
    }

    if (value == "auto") {
        return PresentationMode::automatic;
    }

    if (value == "step") {
        return PresentationMode::step;
    }

    throw std::invalid_argument("Presentation must be off, auto, or step.");
}

}
