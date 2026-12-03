#pragma once

#include "TestSupport.h"
#include "index/IndexReader.h"

namespace ir::test {

// Provides a small indexed collection with sparse identifiers and an empty document.
class IndexFixture {
public:
    // Writes consistent forward and inverted indexes for controlled retrieval tests.
    IndexFixture() {
        writeFile(path() / "doc_dictionary.txt",
            "D-A\t2\nD-B\t9\nD-C\t42\nD-EMPTY\t90\n");
        writeFile(path() / "text_dictionary.txt", "cat\t3\ndog\t17\nfish\t85\n");
        writeFile(path() / "inverted_index.txt",
            "3: 2: 2; 9: 1;\n17: 2: 1; 42: 1;\n85: 42: 3;\n");
        writeFile(path() / "forward_index.txt",
            "2: 3: 2; 17: 1;\n9: 3: 1;\n42: 17: 1; 85: 3;\n90:\n");
    }

    // Exposes the fixture directory containing the generated collection files.
    const std::filesystem::path& path() const noexcept {
        return directory_.path();
    }

    // Loads fixture files through the same validation used by production retrieval.
    CollectionIndex read() const {
        return IndexReader().read(path());
    }

private:
    TemporaryDirectory directory_;
};

}
