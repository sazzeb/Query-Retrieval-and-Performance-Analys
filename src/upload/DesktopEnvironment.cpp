// Checks native dialog availability and opens output folders through desktop services.
#include "upload/DesktopEnvironment.h"

#include <cstdlib>
#include <stdexcept>
#include <string>
#include <system_error>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#else
#include <cerrno>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

namespace ir {
namespace {

// Reads an environment value while treating missing variables as empty strings.
std::string environmentValue(const char* name) {
    const auto value = std::getenv(name);
    return value == nullptr ? std::string{} : std::string(value);
}

// Checks directory availability without throwing for inaccessible or missing paths.
bool usableDirectory(const std::filesystem::path& directory) {
    std::error_code error;
    return !directory.empty() && std::filesystem::is_directory(directory, error) && !error;
}

#ifdef __linux__
// Searches executable locations for programs required by Linux dialog services.
bool hasProgram(const std::string& name) {
    const auto search = environmentValue("PATH");
    std::size_t start = 0;

    while (start <= search.size()) {
        const auto end = search.find(':', start);
        const auto folder = search.substr(start, end - start);
        const auto candidate =
            (folder.empty() ? std::filesystem::path(".") : std::filesystem::path(folder)) / name;

        if (::access(candidate.c_str(), X_OK) == 0) {
            return true;
        }
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }

    return false;
}
#endif

}

// Reports missing desktop prerequisites before the upload workflow opens dialogs.
void requireDesktopDialogs() {
#ifdef __linux__
    if (environmentValue("DISPLAY").empty() && environmentValue("WAYLAND_DISPLAY").empty()) {
        throw std::runtime_error("File selection requires a graphical desktop session.");
    }

    if (!hasProgram("which") || (!hasProgram("zenity") && !hasProgram("kdialog") &&
                                 !hasProgram("matedialog") && !hasProgram("qarma"))) {
        throw std::runtime_error(
            "Install Zenity or KDialog and the which utility to use native file selection.");
    }
#elif defined(__APPLE__)
    if (!std::filesystem::is_regular_file("/usr/bin/osascript")) {
        throw std::runtime_error("The macOS file selection service is unavailable.");
    }
#endif
}

// Chooses an accessible starting folder using requested and user directory preferences.
std::filesystem::path initialDialogDirectory(const std::filesystem::path& requested) {
    if (usableDirectory(requested)) {
        return requested;
    }
#ifdef _WIN32
    const auto homeDirectory = std::filesystem::u8path(environmentValue("USERPROFILE"));
#else
    const auto homeDirectory = std::filesystem::u8path(environmentValue("HOME"));
#endif
    if (usableDirectory(homeDirectory / "Downloads")) {
        return homeDirectory / "Downloads";
    }
    if (usableDirectory(homeDirectory)) {
        return homeDirectory;
    }
    std::error_code error;
    const auto current = std::filesystem::current_path(error);
    return error ? std::filesystem::path{} : current;
}

// Opens an existing output directory using the platform file manager.
void openDesktopDirectory(const std::filesystem::path& directory) {
    const auto resolved = std::filesystem::canonical(directory);
    if (!std::filesystem::is_directory(resolved)) {
        throw std::runtime_error("Output folder is unavailable.");
    }
#ifdef _WIN32
    const auto result = reinterpret_cast<std::intptr_t>(
        ShellExecuteW(nullptr, L"open", resolved.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
    if (result <= 32) {
        throw std::runtime_error("Cannot open the output folder.");
    }
#else
#ifdef __APPLE__
    std::string program = "/usr/bin/open";
#else
    std::string program = "xdg-open";
#endif
    auto pathText = resolved.string();
    // Passes the folder as a separate argument without shell interpretation.
    char* arguments[]{program.data(), pathText.data(), nullptr};
    pid_t process = 0;
    const auto error = posix_spawnp(&process, program.c_str(), nullptr, nullptr, arguments, environ);
    if (error != 0) {
        throw std::system_error(error, std::generic_category(), "Cannot open output folder");
    }
    int status = 0;
    while (waitpid(process, &status, 0) < 0) {
        if (errno != EINTR) {
            throw std::runtime_error("Cannot wait for the file manager.");
        }
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        throw std::runtime_error("The file manager could not open the output folder.");
    }
#endif
}

}
