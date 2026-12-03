// Defines collection records and indexed lookups shared across retrieval components.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace ir {

using Identifier = std::uint64_t;
using TermFrequency = std::uint64_t;

// Pairs an internal document identifier with its external document name.
struct DocumentRecord {
    Identifier identifier;
    std::string name;
};

// Stores a document identifier and that document's frequency for one term.
struct Posting {
    Identifier documentId;
    TermFrequency frequency;
};

// Associates an indexed term with its identifier and document postings.
struct TermRecord {
    Identifier identifier;
    std::string text;
    std::vector<Posting> postings;
};

class IndexReader;
class CollectionBuilder;

// Owns collection records and maps identifiers and names to vector positions.
class CollectionIndex {
public:
    // Provides read access to the complete collection document records.
    const std::vector<DocumentRecord>& documents() const noexcept;
    // Provides read access to indexed terms and their posting lists.
    const std::vector<TermRecord>& terms() const noexcept;
    // Finds the stored position associated with a known document identifier.
    std::size_t documentPosition(Identifier identifier) const;
    // Finds the stored position associated with a known term identifier.
    std::size_t termPosition(Identifier identifier) const;
    // Looks up normalized vocabulary text and reports missing terms explicitly.
    std::optional<std::size_t> findTerm(const std::string& text) const;
    // Checks whether the collection includes the specified external document name.
    bool containsDocument(const std::string& name) const;

private:
    friend class IndexReader;
    friend class CollectionBuilder;

    // Builds lookup maps from document and term records supplied by trusted builders.
    CollectionIndex(
        std::vector<DocumentRecord> documents,
        std::vector<TermRecord> terms);

    std::vector<DocumentRecord> documents_;
    std::vector<TermRecord> terms_;
    std::unordered_map<Identifier, std::size_t> documentPositions_;
    std::unordered_map<Identifier, std::size_t> termPositions_;
    std::unordered_map<std::string, std::size_t> documentNames_;
    std::unordered_map<std::string, std::size_t> termNames_;
};

}
