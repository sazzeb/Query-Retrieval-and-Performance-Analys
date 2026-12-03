// Provides lightweight assertions, isolated fixtures, and consistent test result reporting.
#pragma once

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace ir::test {

// Reports a test failure when the supplied condition is false.
inline void expect(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

// Checks finite numeric results against the shared absolute error tolerance.
inline void expectNear(double actual, double expected, const std::string& message) {
    if (!std::isfinite(actual) || std::abs(actual - expected) > 1e-12) {
        throw std::runtime_error(message + ": actual=" + std::to_string(actual) +
            ", expected=" + std::to_string(expected));
    }
}

// Requires the supplied action to raise a standard exception.
template<typename Action>
void expectThrows(Action action, const std::string& message) {
    try {
        action();
    } catch (const std::exception&) {
        return;
    }

    throw std::runtime_error(message);
}

// Creates fixture directories and writes complete binary test file contents.
inline void writeFile(const std::filesystem::path& path, const std::string& text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream output(path, std::ios::binary);
    output << text;
    output.close();
    expect(static_cast<bool>(output), "Cannot create fixture: " + path.string());
}

// Reads fixture contents for exact output comparisons within tests.
inline std::string readFile(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    expect(static_cast<bool>(input), "Cannot open fixture: " + path.string());
    std::ostringstream text;
    text << input.rdbuf();
    return text.str();
}

// Owns an isolated fixture directory and removes it after each test.
class TemporaryDirectory {
public:
    // Creates a unique temporary directory without overwriting existing fixture data.
    TemporaryDirectory() {
        const auto timestamp = std::chrono::steady_clock::now().time_since_epoch().count();

        for (std::size_t attempt = 0; attempt < 100; ++attempt) {
            path_ = std::filesystem::temp_directory_path() /
                ("ir-query-tests-" + std::to_string(timestamp) + "-" + std::to_string(attempt));

            if (std::filesystem::create_directory(path_)) {
                return;
            }
        }

        throw std::runtime_error("Cannot create an isolated test directory.");
    }

    // Removes test artifacts without allowing cleanup failures to escape destruction.
    ~TemporaryDirectory() {
        std::error_code error;
        std::filesystem::remove_all(path_, error);
    }

    TemporaryDirectory(const TemporaryDirectory&) = delete;
    TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;

    // Provides the isolated fixture directory for constructing test file paths.
    const std::filesystem::path& path() const noexcept {
        return path_;
    }

private:
    std::filesystem::path path_;
};

// Executes named checks independently and returns failure status when any check fails.
inline int runTests(
    const std::vector<std::pair<std::string, std::function<void()>>>& tests) {
    std::size_t failures = 0;

    for (const auto& [name, action] : tests) {
        try {
            action();
            std::cout << "PASS " << name << '\n';
        } catch (const std::exception& error) {
            ++failures;
            std::cerr << "FAIL " << name << ": " << error.what() << '\n';
        }
    }

    std::cout << tests.size() - failures << '/' << tests.size() << " checks passed.\n";
    return failures == 0 ? 0 : 1;
}

}
