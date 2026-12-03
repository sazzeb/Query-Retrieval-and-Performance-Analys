// Defines replaceable upload interactions shared by native dialogs and workflow tests.
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace ir {

// Represents explicit acceptance, rejection, or cancellation of a workflow question.
enum class DialogChoice { yes, no, cancel };

// Separates upload decisions from the concrete desktop dialog implementation.
class DialogService {
public:
    // Allows concrete dialog services to clean up through their shared interface.
    virtual ~DialogService() = default;
    // Requests file selection with filters and optional multiple file support.
    virtual std::vector<std::filesystem::path> chooseFiles(const std::string& title,
                                                           const std::filesystem::path& directory,
                                                           const std::vector<std::string>& filters,
                                                           bool multiple) = 0;
    // Requests a document folder while preserving cancellation as an empty selection.
    virtual std::optional<std::filesystem::path> chooseFolder(const std::filesystem::path& directory) = 0;
    // Asks a workflow question with yes, no, and cancel responses.
    virtual DialogChoice ask(const std::string& title, const std::string& message) = 0;
    // Displays a workflow message with an optional error indication.
    virtual void inform(const std::string& title, const std::string& message, bool error = false) = 0;
    // Opens the selected directory after a user requests folder browsing.
    virtual void openDirectory(const std::filesystem::path& directory) = 0;
};

}
