#pragma once

#include "upload/DialogService.h"

namespace ir {

// Implements upload interactions using native file choosers and message dialogs.
class NativeDialogService final : public DialogService {
public:
    // Checks platform support before the first native dialog is shown.
    NativeDialogService();
    // Returns validated paths from a native single or multiple file chooser.
    std::vector<std::filesystem::path> chooseFiles(const std::string& title,
                                                   const std::filesystem::path& directory,
                                                   const std::vector<std::string>& filters,
                                                   bool multiple) override;
    // Returns a validated directory from the native folder chooser.
    std::optional<std::filesystem::path> chooseFolder(const std::filesystem::path& directory) override;
    // Displays a native question and maps its response to workflow choices.
    DialogChoice ask(const std::string& title, const std::string& message) override;
    // Displays a native information or error message for the current workflow.
    void inform(const std::string& title, const std::string& message, bool error = false) override;
    // Opens an existing output folder using the desktop file manager.
    void openDirectory(const std::filesystem::path& directory) override;
};

}
