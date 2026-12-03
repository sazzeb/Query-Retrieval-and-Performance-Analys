// This module builds fresh collection postings from selected text or TREC documents.
#include "input/CollectionBuilder.h"
#include "input/InputValidation.h"
#include "input/TrecDocumentReader.h"
#include "io/TextFile.h"

#include <map>
#include <ostream>
#include <set>
#include <stdexcept>
#include <utility>

namespace ir {

// Validate selected files and construct a reusable collection entirely in memory.
BuiltCollection CollectionBuilder::build(const CollectionSelection& selection, const TextParser& parser,
                                         std::ostream& progress) const {
    const auto validated = selectCollectionFiles(selection.files);
    std::vector<DocumentRecord> documents;
    std::map<std::string, std::vector<Posting>> inverted;
    std::set<std::string> names;
    std::vector<std::string> previews;
    std::size_t totalBytes = 0;
    std::size_t postingCount = 0;

    // Index each validated document using shared preprocessing and resource limits.
    const auto consume = [&](const SourceDocument& document) {
        if (documents.size() >= InputLimits::documents || document.text.size() > InputLimits::recordBytes) {
            throw std::runtime_error("Document count or document size exceeds the supported limit.");
        }

        if (!names.insert(document.identifier).second) {
            throw std::runtime_error("Duplicate document identifier: " + document.identifier +
                                     ". Select a folder to preserve distinct relative filenames.");
        }

        const Identifier identifier = documents.size() + 1;
        documents.push_back({identifier, document.identifier});
        // Count document terms before adding one posting per distinct stem.
        std::map<std::string, TermFrequency> frequencies;

        for (const auto& term : parser.parseText(document.text)) {
            ++frequencies[term];
        }

        for (const auto& [term, frequency] : frequencies) {
            if (++postingCount > 5000000) {
                throw std::runtime_error("The collection exceeds the supported posting count.");
            }

            inverted[term].push_back({identifier, frequency});
        }

        if (inverted.size() > 500000) {
            throw std::runtime_error("The collection exceeds the supported vocabulary size.");
        }

        if (previews.size() < 5) {
            previews.push_back(document.identifier + ": " + trim(document.text).substr(0, 300));
        }
    };

    std::size_t completed = 0;

    // Read each selected file and dispatch its supported document format.
    for (const auto& file : validated.files) {
        progress << "Indexing file " << ++completed << '/' << validated.files.size() << ": "
                 << file.filename().string() << '\n'
                 << std::flush;
        const auto content = readInputText(file, InputLimits::fileBytes);

        if (content.size() > InputLimits::collectionBytes - totalBytes) {
            throw std::runtime_error("The collection grew beyond its total size limit.");
        }

        totalBytes += content.size();

        try {
            if (trim(content).front() == '<' || lowercaseExtension(file) != ".txt") {
                TrecDocumentReader().read(content, consume);
            } else {
                consume({documentFileIdentifier(file, selection.rootDirectory), content});
            }
        } catch (const std::exception& error) {
            throw std::runtime_error(file.string() + ": " + error.what());
        }
    }

    if (inverted.empty()) {
        throw std::runtime_error("The selected documents contain no indexable terms after preprocessing.");
    }

    // Assign stable term identifiers following the ordered vocabulary traversal.
    std::vector<TermRecord> terms;
    terms.reserve(inverted.size());

    for (auto& [term, postings] : inverted) {
        terms.push_back({terms.size() + 1, term, std::move(postings)});
    }

    return {CollectionIndex(std::move(documents), std::move(terms)), std::move(previews), totalBytes};
}

}
