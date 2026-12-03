// Checks Porter stemming compatibility against vocabulary from the reference project corpus.
#include "TestSupport.h"
#include "text/PorterStemmer.h"

#include <stemmer.h>

#include <algorithm>
#include <set>

using namespace ir::test;

namespace {

// Adapts words to the reference stemmer's expected mutable buffer layout.
std::string referenceStem(const std::string& word) {
    std::vector<char> buffer(word.size() + 3, '\0');
    std::copy(word.begin(), word.end(), buffer.begin() + 1);
    const int last = ::stem(buffer.data(), 1, static_cast<int>(word.size()));
    return std::string(buffer.data() + 1, static_cast<std::size_t>(last));
}

// Compares every distinct accepted corpus token against the reference stemmer.
void verifyCorpusVocabulary(const std::filesystem::path& directory) {
    std::set<std::string> vocabulary;

    for (const auto& entry : std::filesystem::directory_iterator(directory)) {
        if (!entry.is_regular_file()) {
            continue;
        }

        const auto content = readFile(entry.path());
        std::string token;
        bool hasDigit = false;
        // Retains completed tokens only when they contain no numeric characters.
        const auto finish = [&] {
            if (!token.empty() && !hasDigit) {
                vocabulary.insert(token);
            }

            token.clear();
            hasDigit = false;
        };

        for (char rawCharacter : content) {
            auto character = static_cast<unsigned char>(rawCharacter);

            if (character >= 'A' && character <= 'Z') {
                character = static_cast<unsigned char>(character + ('a' - 'A'));
            }

            const bool digit = character >= '0' && character <= '9';

            if ((character >= 'a' && character <= 'z') || digit) {
                token.push_back(static_cast<char>(character));
                hasDigit = hasDigit || digit;
            } else {
                finish();
            }
        }

        finish();
    }

    expect(!vocabulary.empty(), "The reference corpus vocabulary must not be empty.");
    const ir::PorterStemmer stemmer;

    for (const auto& word : vocabulary) {
        expect(stemmer.stemWord(word) == referenceStem(word),
            "Stem differs from Project 2 for " + word);
    }

    std::cout << "Matched " << vocabulary.size() << " distinct corpus tokens to Project 2.\n";
}

}

// Requires a reference corpus directory before running stemming compatibility checks.
int main(int argumentCount, char* arguments[]) {
    if (argumentCount != 2) {
        std::cerr << "Expected the Project 2 corpus directory.\n";
        return 1;
    }

    return runTests({
        {"Project 2 corpus stemming compatibility", [&] { verifyCorpusVocabulary(arguments[1]); }}
    });
}
