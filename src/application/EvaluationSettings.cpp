#include "application/EvaluationSettings.h"

#include <sstream>
#include <stdexcept>

namespace ir {

// Validates configured limits without requiring every query to return enough matches.
void validateEvaluationSettings(const RunOptions& options) {
    if (options.evaluationCutoff == 0) {
        throw std::invalid_argument("The supplementary evaluation cutoff must be positive.");
    }
    if (options.evaluateResults && options.maximumResults > 0 &&
        options.evaluationCutoff > options.maximumResults) {
        throw std::invalid_argument(
            "Evaluation cutoff " + std::to_string(options.evaluationCutoff) +
            " exceeds the saved result limit " + std::to_string(options.maximumResults) +
            ". Set --cutoff no higher than --top-k, or use --top-k 0 for all positive matches.");
    }
}

// Explains the shared evaluation policy using the actual selected result limits.
std::string evaluationDescription(const RunOptions& options) {
    if (!options.evaluateResults) {
        return "Evaluation disabled: precision, recall, AP and MAP require relevance judgments.\n";
    }
    std::ostringstream description;
    description << "Primary evaluation: precision and recall over ";
    if (options.maximumResults == 0) {
        description << "all positive-score retrieved documents";
    } else {
        description << "the saved top " << options.maximumResults << " positive-score documents";
    }
    description << " for each query.\n"
                << "Supplementary evaluation: P@" << options.evaluationCutoff
                << " and R@" << options.evaluationCutoff << " over the first "
                << options.evaluationCutoff << " ranks of that same list.\n"
                << "Primary precision divides by actual retrieved count; P@K divides by K, even with fewer matches.\n"
                << "Both recall measures divide by ALL relevant judgments, including documents outside the collection.\n"
                << "Every selected query setting uses these same scopes and denominators.\n";
    return description.str();
}

}
