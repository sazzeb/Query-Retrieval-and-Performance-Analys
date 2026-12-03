#pragma once

#include "application/QueryRun.h"
#include "application/RunOptions.h"
#include "retrieval/QueryAnalysis.h"

#include <iosfwd>
#include <optional>

namespace ir {

// Presents retrieval stages using injected streams and configurable walkthrough detail.
class ConsolePresenter {
public:
    // Creates a presenter after validating modes and available detailed topics.
    ConsolePresenter(
        const PresentationOptions& options, const std::vector<QueryTopic>& topics,
        std::ostream& output, std::istream& input);

    // Reports whether the current configuration enables detailed analysis presentation.
    bool enabled() const noexcept;
    // Checks whether the specified topic receives detailed calculation explanations.
    bool explains(const std::string& topicId) const;
    // Presents collection inputs, record counts, and the system's main data structures.
    void showCollection(
        const RunOptions& options, const CollectionIndex& collection,
        std::size_t stopwordCount);
    // Displays original topic fields before presenting individual query calculations.
    void showTopics(const std::vector<QueryTopic>& topics);
    // Introduces the current topic and its selected query field setting.
    void beginQuery(const QueryTopic& topic, QueryMode mode);
    // Displays preprocessing decisions and terms absent from the indexed vocabulary.
    void showPreparation(const QueryAnalysis& query);
    // Shows term frequencies, collection statistics, and calculated query weights.
    void showWeights(const QueryAnalysis& query, std::size_t documentCount);
    // Explains vector lengths and document score contributions using an optional example.
    void showNormalization(
        const QueryAnalysis& query, const std::optional<DocumentExplanation>& example);
    // Previews ranked documents alongside traversal statistics and optional relevance judgments.
    void showRanking(
        const TopicRun& topic, const RetrievalStatistics& statistics,
        const RelevanceJudgments* judgments);
    // Displays evaluated metrics or explains why quality evaluation is unavailable.
    void showEvaluation(const TopicRun& topic, QueryMode mode, bool detailed);
    // Compares query settings using topic metrics, summary averages, and timings.
    void showComparison(const std::vector<QueryRun>& runs);
    // Displays the destination and provides a final pause before report clearing.
    void beforeSaving(const std::filesystem::path& directory);
    // Reports saved output locations and distinguishes processing from elapsed time.
    void showSaved(
        const std::filesystem::path& directory, const std::vector<QueryRun>& runs,
        double processingSeconds, double elapsedSeconds);

private:
    // Writes a numbered heading for the current analysis presentation stage.
    void stage(unsigned number, const std::string& title);
    // Handles optional presentation pauses, cancellation requests, and closed input streams.
    void checkpoint();

    PresentationOptions options_;
    std::ostream& output_;
    std::istream& input_;
};

}
