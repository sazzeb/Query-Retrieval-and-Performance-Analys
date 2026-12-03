// Checks collection loading, index consistency, sparse identifiers, and empty vocabulary handling.
#include "IndexFixture.h"
#include "TestSupport.h"
#include "index/IndexReader.h"

using namespace ir::test;

namespace {

// Verifies sparse identifiers resolve correctly and empty documents remain counted.
void loadsSparseIdentifiersAndEmptyDocuments() {
    IndexFixture fixture;
    const auto index = fixture.read();
    expect(index.documents().size() == 4, "Empty documents must count toward N.");
    expect(index.terms().size() == 3, "All dictionary terms should load.");
    expect(index.documents()[index.documentPosition(90)].name == "D-EMPTY",
        "Sparse document identifiers should resolve correctly.");
    expect(index.terms()[index.termPosition(85)].postings.front().frequency == 3,
        "Raw term frequencies should be retained.");
    expect(!index.findTerm("missing"), "Missing terms should have no position.");
}

// Rejects duplicate identifiers, malformed postings, and inconsistent forward index contents.
void rejectsInvalidIndexes() {
    const std::vector<std::pair<std::string, std::string>> cases{
        {"doc_dictionary.txt", "D-A\t2\nD-A\t9\n"},
        {"doc_dictionary.txt", "D-A\t2\nD-B\t2\n"},
        {"doc_dictionary.txt", "D-A 2\n"},
        {"text_dictionary.txt", "cat\t3\ncat\t17\nfish\t85\n"},
        {"text_dictionary.txt", "CAT\t3\ndog\t17\nfish\t85\n"},
        {"inverted_index.txt", "3: 2: 0; 9: 1;\n17: 2: 1; 42: 1;\n85: 42: 3;\n"},
        {"inverted_index.txt", "3: 2: 2; 2: 1;\n17: 2: 1; 42: 1;\n85: 42: 3;\n"},
        {"inverted_index.txt", "3: 2: 2; 99: 1;\n17: 2: 1; 42: 1;\n85: 42: 3;\n"},
        {"inverted_index.txt", "3: 2: 2; 9: 1; trailing\n"},
        {"inverted_index.txt", "3: 2: 2; 9: 1;\n17: 2: 1; 42: 1;\n"},
        {"inverted_index.txt", "3:\n17: 2: 1; 42: 1;\n85: 42: 3;\n"},
        {"forward_index.txt", "2: 3: 3; 17: 1;\n9: 3: 1;\n42: 17: 1; 85: 3;\n90:\n"},
        {"forward_index.txt", "2: 3: 2; 17: 1;\n9: 3: 1;\n42: 17: 1;\n90:\n"},
        {"forward_index.txt", "2: 3: 2; 17: 1;\n9: 3: 1;\n42: 17: 1; 85: 3;\n"},
        {"forward_index.txt", "2: 3: 2; 3: 2; 17: 1;\n9: 3: 1;\n42: 17: 1; 85: 3;\n90:\n"},
        {"forward_index.txt", "2: 3: 2; 17: 1;\n9: 3: 1;\n42: 17: 1; 85: 3;\n90:\n90:\n"}
    };

    for (const auto& [filename, contents] : cases) {
        IndexFixture fixture;
        writeFile(fixture.path() / filename, contents);
        expectThrows([&] { fixture.read(); }, "Malformed index should fail: " + filename);
    }
}

// Checks byte order marks, Windows line endings, and collections without indexed terms.
void supportsCrLfAndEmptyVocabulary() {
    IndexFixture fixture;
    writeFile(fixture.path() / "doc_dictionary.txt", "\xEF\xBB\xBF" "EMPTY\t55\r\n");
    writeFile(fixture.path() / "text_dictionary.txt", "");
    writeFile(fixture.path() / "inverted_index.txt", "");
    writeFile(fixture.path() / "forward_index.txt", "55:\r\n");
    const auto index = fixture.read();
    expect(index.documents().size() == 1 && index.terms().empty(),
        "An all-empty collection should load safely.");
}

}

// Runs collection loading checks with shared assertion and status reporting.
int main() {
    return runTests({
        {"Sparse IDs and empty documents", loadsSparseIdentifiersAndEmptyDocuments},
        {"Malformed index validation", rejectsInvalidIndexes},
        {"CRLF and empty vocabulary", supportsCrLfAndEmptyVocabulary}
    });
}
