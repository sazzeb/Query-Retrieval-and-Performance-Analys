// Declares desktop prerequisites, dialog starting locations, and output folder opening.
#pragma once

#include <filesystem>

namespace ir {

// Ensures native file selection services are available on the current desktop.
void requireDesktopDialogs();
// Chooses a usable starting directory for the next file chooser.
std::filesystem::path initialDialogDirectory(const std::filesystem::path& requested);
// Opens the specified existing folder through the platform file manager.
void openDesktopDirectory(const std::filesystem::path& directory);

}
