// Adapts native desktop dialogs to the shared upload interaction interface.
#include "upload/NativeDialogService.h"
#include "upload/DesktopEnvironment.h"
#include "input/InputValidation.h"

#include <portable-file-dialogs.h>
#include <stdexcept>

namespace ir {

// Confirms desktop dialog support before accepting any upload selections.
NativeDialogService::NativeDialogService() {
    requireDesktopDialogs();
}

// Opens filtered file selection and validates every returned input path.
std::vector<std::filesystem::path> NativeDialogService::chooseFiles(const std::string& title,
                                                                    const std::filesystem::path& directory,
                                                                    const std::vector<std::string>& filters,
                                                                    bool multiple) {
    const auto selected = pfd::open_file(title, initialDialogDirectory(directory).u8string(), filters,
                                         multiple ? pfd::opt::multiselect : pfd::opt::none)
                              .result();

    if ((!multiple && selected.size() > 1) || selected.size() > InputLimits::files) {
        throw std::runtime_error("The number of selected files exceeds this selection's limit.");
    }

    std::vector<std::filesystem::path> files;
    for (const auto& path : selected) {
        files.push_back(requireInputFile(std::filesystem::u8path(path)));
    }
    return files;
}

// Returns a validated collection folder or records cancelled selection.
std::optional<std::filesystem::path>
NativeDialogService::chooseFolder(const std::filesystem::path& directory) {
    const auto selected = pfd::select_folder("Select a document collection folder",
                                             initialDialogDirectory(directory).u8string())
                              .result();

    if (selected.empty()) {
        return std::nullopt;
    }
    const auto resolved = std::filesystem::canonical(std::filesystem::u8path(selected));
    if (!std::filesystem::is_directory(resolved)) {
        throw std::runtime_error("Select an accessible folder.");
    }
    return resolved;
}

// Maps native question responses into the shared workflow choice values.
DialogChoice NativeDialogService::ask(const std::string& title, const std::string& message) {
    const auto result =
        pfd::message(title, message, pfd::choice::yes_no_cancel, pfd::icon::question).result();
    if (result == pfd::button::yes) {
        return DialogChoice::yes;
    }
    if (result == pfd::button::no) {
        return DialogChoice::no;
    }
    return DialogChoice::cancel;
}

// Displays informational messages or errors using the appropriate native dialog icon.
void NativeDialogService::inform(const std::string& title, const std::string& message, bool error) {
    pfd::message(title, message, pfd::choice::ok, error ? pfd::icon::error : pfd::icon::info).result();
}

// Delegates output folder opening to the platform desktop integration.
void NativeDialogService::openDirectory(const std::filesystem::path& directory) {
    openDesktopDirectory(directory);
}

}
