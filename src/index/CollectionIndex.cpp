// This module stores validated collection records with efficient identifier and name lookups.
#include "index/CollectionIndex.h"

#include <stdexcept>
#include <utility>

namespace ir {

// Build lookup maps and reject duplicate document or term dictionary entries.
CollectionIndex::CollectionIndex(
    std::vector<DocumentRecord> documents,
    std::vector<TermRecord> terms)
    : documents_(std::move(documents)), terms_(std::move(terms)) {
    if (documents_.empty()) {
        throw std::runtime_error("The document dictionary is empty.");
    }

    for (std::size_t position = 0; position < documents_.size(); ++position) {
        const auto& document = documents_[position];

        if (!documentPositions_.emplace(document.identifier, position).second ||
            !documentNames_.emplace(document.name, position).second) {
            throw std::runtime_error("Duplicate document dictionary entry: " + document.name);
        }
    }

    for (std::size_t position = 0; position < terms_.size(); ++position) {
        const auto& term = terms_[position];

        if (!termPositions_.emplace(term.identifier, position).second ||
            !termNames_.emplace(term.text, position).second) {
            throw std::runtime_error("Duplicate term dictionary entry: " + term.text);
        }
    }
}

// Expose collection documents without copying or allowing changes through this reference.
const std::vector<DocumentRecord>& CollectionIndex::documents() const noexcept {
    return documents_;
}

// Expose collection terms and postings without copying their stored records.
const std::vector<TermRecord>& CollectionIndex::terms() const noexcept {
    return terms_;
}

// Resolve a document identifier into its position within the collection.
std::size_t CollectionIndex::documentPosition(Identifier identifier) const {
    const auto found = documentPositions_.find(identifier);

    if (found == documentPositions_.end()) {
        throw std::runtime_error("Unknown document identifier: " + std::to_string(identifier));
    }

    return found->second;
}

// Resolve a term identifier into its position within the vocabulary.
std::size_t CollectionIndex::termPosition(Identifier identifier) const {
    const auto found = termPositions_.find(identifier);

    if (found == termPositions_.end()) {
        throw std::runtime_error("Unknown term identifier: " + std::to_string(identifier));
    }

    return found->second;
}

// Look up a normalized term and indicate whether it exists.
std::optional<std::size_t> CollectionIndex::findTerm(const std::string& text) const {
    const auto found = termNames_.find(text);
    return found == termNames_.end() ? std::nullopt :
        std::optional<std::size_t>(found->second);
}

// Check whether a document name belongs to the indexed collection.
bool CollectionIndex::containsDocument(const std::string& name) const {
    return documentNames_.count(name) != 0;
}

}
