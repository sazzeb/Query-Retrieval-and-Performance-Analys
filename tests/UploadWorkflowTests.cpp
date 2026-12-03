// Checks graphical upload decisions through scripted dialogs without requiring desktop interaction.
#include "IndexFixture.h"
#include "upload/UploadWorkflow.h"

#include <deque>

using namespace ir::test;
using ir::DialogChoice;

namespace {

// Simulates native dialogs using queued selections and expected workflow questions.
class FakeDialogs final : public ir::DialogService {
public:
    std::deque<std::vector<std::filesystem::path>> files;
    std::deque<std::optional<std::filesystem::path>> folders;
    std::deque<std::pair<std::string, DialogChoice>> answers;
    std::vector<std::string> messages;
    bool opened = false;

    // Returns the next scripted file selection and rejects unexpected picker calls.
    std::vector<std::filesystem::path> chooseFiles(const std::string&, const std::filesystem::path&,
                                                   const std::vector<std::string>&, bool) override {
        expect(!files.empty(), "Unexpected file picker.");
        auto selected = files.front();
        files.pop_front();
        return selected;
    }

    // Returns the next scripted folder selection, including explicit cancellation.
    std::optional<std::filesystem::path> chooseFolder(const std::filesystem::path&) override {
        expect(!folders.empty(), "Unexpected folder picker.");
        auto selected = folders.front();
        folders.pop_front();
        return selected;
    }

    // Checks question ordering before returning the next scripted user response.
    DialogChoice ask(const std::string& title, const std::string& message) override {
        messages.push_back(title + ": " + message);
        expect(!answers.empty(), "Unexpected question: " + title + ": " + message);
        const auto [expectedTitle, answer] = answers.front();
        answers.pop_front();
        expect(title == expectedTitle, "Expected " + expectedTitle + ", received " + title + ": " + message);
        return answer;
    }

    // Records workflow information messages for later assertions without displaying dialogs.
    void inform(const std::string&, const std::string& message, bool) override {
        messages.push_back(message);
    }

    // Checks results exist before recording the requested output folder opening.
    void openDirectory(const std::filesystem::path& directory) override {
        expect(std::filesystem::is_regular_file(directory / "vsm_output.txt"),
               "Results must exist before opening.");
        opened = true;
    }
};

// Provides reusable uploaded queries, defaults, and existing results for workflow tests.
class WorkflowFixture {
public:
    // Creates isolated workflow inputs and a previous ranking for replacement checks.
    WorkflowFixture() {
        options.indexDirectory = index.path();
        options.stopwordsFile = index.path() / "stoplist.txt";
        options.outputDirectory = index.path() / "output";
        queries = index.path() / "queries.txt";
        writeFile(queries, "cat\n");
        writeFile(options.stopwordsFile, "the");
        writeFile(options.outputDirectory / "vsm_output.txt", "previous results");
    }

    // Scripts a complete query upload using the existing collection without evaluation.
    FakeDialogs plainWorkflow() const {
        FakeDialogs dialogs;
        dialogs.files.push_back({queries});
        dialogs.answers = {
            {"Query preview", DialogChoice::yes},      {"Document collection", DialogChoice::yes},
            {"Relevance judgments", DialogChoice::no}, {"Ranking size", DialogChoice::yes},
            {"Weighting experiments", DialogChoice::no},
            {"Live presentation", DialogChoice::no},   {"Ready to analyze", DialogChoice::yes},
            {"Analysis complete", DialogChoice::yes}};
        return dialogs;
    }

    IndexFixture index;
    ir::RunOptions options;
    std::filesystem::path queries;
};

// Verifies one selected query file completes analysis without requesting terminal input.
void runsOneFileWorkflowWithoutTerminalInput() {
    WorkflowFixture fixture;
    auto dialogs = fixture.plainWorkflow();
    std::ostringstream output;
    expect(ir::runUploadWorkflow(dialogs, fixture.options, output) == 0 && dialogs.opened,
           "A single selected query file should complete the native workflow.");
    expect(readFile(fixture.options.outputDirectory / "vsm_output.txt").find("1\tD-B\t1\t1") == 0,
           "Selected queries must reach the existing retrieval engine.");
    expect(output.str().find("Evaluation unavailable") != std::string::npos &&
               output.str().find("Press Enter") == std::string::npos,
           "The upload workflow must not require terminal input or fabricate evaluation.");
    expect(!std::filesystem::exists(fixture.options.outputDirectory / "evaluation.txt"),
           "Unevaluated uploads must not create numeric evaluation reports.");
}

// Checks every preparation cancellation leaves the previous ranking contents intact.
void cancelsAtEveryQuestionWithoutReplacingResults() {
    WorkflowFixture fixture;
    for (std::size_t position = 0; position < 7; ++position) {
        auto dialogs = fixture.plainWorkflow();
        dialogs.answers[position].second = DialogChoice::cancel;
        std::ostringstream output;
        expect(ir::runUploadWorkflow(dialogs, fixture.options, output) == 0,
               "Cancellation should terminate successfully.");
        expect(readFile(fixture.options.outputDirectory / "vsm_output.txt") == "previous results",
               "Every pre-run cancellation must preserve prior output.");
    }

    FakeDialogs dialogs;
    dialogs.files.push_back({});
    std::ostringstream output;
    expect(ir::runUploadWorkflow(dialogs, fixture.options, output) == 0,
           "Closing the initial picker must cancel cleanly.");
}

// Checks folder indexing, optional evaluation, presentation, and weighting experiments work together.
void usesFolderUploadsAndOptionalJudgments() {
    WorkflowFixture fixture;
    const auto folder = fixture.index.path() / "documents";
    const auto judgments = fixture.index.path() / "judgments.qrels";
    writeFile(folder / "first.txt", "cat cat dog");
    writeFile(folder / "second.txt", "fish");
    writeFile(judgments, "1 0 first.txt 1\n1 0 second.txt 0\n");
    auto dialogs = fixture.plainWorkflow();
    dialogs.files.push_back({judgments});
    dialogs.folders.push_back(folder);
    dialogs.answers = {{"Query preview", DialogChoice::yes},    {"Document collection", DialogChoice::no},
                       {"Select documents", DialogChoice::yes}, {"Relevance judgments", DialogChoice::yes},
                       {"Ranking size", DialogChoice::no},      {"Weighting experiments", DialogChoice::yes},
                       {"Live presentation", DialogChoice::yes},
                       {"Ready to analyze", DialogChoice::yes}, {"Analysis complete", DialogChoice::no}};
    std::ostringstream output;
    expect(ir::runUploadWorkflow(dialogs, fixture.options, output) == 0, "Folder analysis should complete.");
    expect(readFile(fixture.options.outputDirectory / "vsm_output.txt").find("1\tfirst.txt\t1\t") == 0,
           "Uploaded documents must replace the default collection for this analysis.");
    expect(std::filesystem::is_regular_file(fixture.options.outputDirectory / "evaluation.txt") &&
               output.str().find("[9/9]") != std::string::npos,
           "Judgments and presentation must remain available.");
    expect(readFile(judgments) == "1 0 first.txt 1\n1 0 second.txt 0\n",
           "Uploaded originals must not change.");
    expect(readFile(fixture.options.outputDirectory / "weighting_comparison.txt").find("log_title_2") !=
        std::string::npos, "The graphical workflow must enable weighting experiments without terminal input.");
}

// Verifies invalid inputs can be retried and secondary picker cancellation preserves results.
void retriesInvalidUploadsAndCancelsSecondaryPickers() {
    WorkflowFixture fixture;
    const auto invalid = fixture.index.path() / "invalid.txt";
    writeFile(invalid, "<top><num>1<title>cat");
    auto dialogs = fixture.plainWorkflow();
    dialogs.files.push_front({invalid});
    dialogs.answers.push_front({"Cannot analyze these inputs", DialogChoice::yes});
    std::ostringstream output;
    expect(ir::runUploadWorkflow(dialogs, fixture.options, output) == 0,
           "Users must be able to reselect after an invalid file.");

    for (const bool folder : {false, true}) {
        writeFile(fixture.options.outputDirectory / "vsm_output.txt", "previous results");
        FakeDialogs cancelled;
        cancelled.files.push_back({fixture.queries});
        cancelled.answers = {{"Query preview", DialogChoice::yes},
                             {"Document collection", DialogChoice::no},
                             {"Select documents", folder ? DialogChoice::yes : DialogChoice::no}};
        if (folder) {
            cancelled.folders.push_back(std::nullopt);
        } else {
            cancelled.files.push_back({});
        }
        expect(ir::runUploadWorkflow(cancelled, fixture.options, output) == 0 &&
                   readFile(fixture.options.outputDirectory / "vsm_output.txt") == "previous results",
               "Cancelling document selection must not publish output.");
    }

    FakeDialogs cancelled;
    cancelled.files = {{fixture.queries}, {}};
    cancelled.answers = {{"Query preview", DialogChoice::yes},
                         {"Document collection", DialogChoice::yes},
                         {"Relevance judgments", DialogChoice::yes}};
    expect(ir::runUploadWorkflow(cancelled, fixture.options, output) == 0 &&
               readFile(fixture.options.outputDirectory / "vsm_output.txt") == "previous results",
           "Cancelling judgment selection must not silently run without evaluation.");
}

// Checks multiple document uploads support all available or individually selected query settings.
void selectsMultipleFilesAndStructuredQuerySettings() {
    WorkflowFixture fixture;
    const auto first = fixture.index.path() / "first.txt";
    const auto second = fixture.index.path() / "second.txt";
    writeFile(first, "cat cat dog");
    writeFile(second, "fish");
    writeFile(fixture.queries, "<top><num>352<title>cat<desc>dog<narr>fish</top>");

    for (const bool allSettings : {true, false}) {
        FakeDialogs dialogs;
        dialogs.files = {{fixture.queries}, {first, second}};
        dialogs.answers = {{"Query preview", DialogChoice::yes},
                           {"Document collection", DialogChoice::no},
                           {"Select documents", DialogChoice::no},
                           {"Relevance judgments", DialogChoice::no},
                           {"Query settings", allSettings ? DialogChoice::yes : DialogChoice::no}};

        if (!allSettings) {
            dialogs.answers.push_back({"Select query setting", DialogChoice::no});
            dialogs.answers.push_back({"Select query setting", DialogChoice::no});
            dialogs.answers.push_back({"Select query setting", DialogChoice::yes});
        }

        dialogs.answers.push_back({"Ranking size", DialogChoice::yes});
        dialogs.answers.push_back({"Weighting experiments", DialogChoice::yes});
        dialogs.answers.push_back({"Live presentation", DialogChoice::no});
        dialogs.answers.push_back({"Ready to analyze", DialogChoice::yes});
        dialogs.answers.push_back({"Analysis complete", DialogChoice::no});
        std::ostringstream output;
        expect(ir::runUploadWorkflow(dialogs, fixture.options, output) == 0,
               "Multiple document selection and structured query settings must complete graphically.");
        const auto selectedResults = allSettings ? "title_results.txt" : "title_narrative_results.txt";
        expect(readFile(fixture.options.outputDirectory / "vsm_output.txt") ==
                   readFile(fixture.options.outputDirectory / selectedResults),
               "The main output must correspond to the selected primary query setting.");
        expect(std::filesystem::exists(fixture.options.outputDirectory / "title_description_results.txt") ==
                   allSettings,
               "A later single-setting run must remove obsolete expansion outputs.");
    }
}

}

// Runs scripted upload scenarios and reports each workflow validation result.
int main() {
    return runTests(
        {{"One-file native workflow", runsOneFileWorkflowWithoutTerminalInput},
         {"Cancellation at every question", cancelsAtEveryQuestionWithoutReplacingResults},
         {"Folder collection and judgment workflow", usesFolderUploadsAndOptionalJudgments},
         {"Retry and secondary picker cancellation", retriesInvalidUploadsAndCancelsSecondaryPickers},
         {"Multiple files and structured settings", selectsMultipleFilesAndStructuredQuerySettings}});
}
