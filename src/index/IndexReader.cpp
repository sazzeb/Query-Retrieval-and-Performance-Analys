// This module reconstructs the collection and checks consistency between stored indexes.
#include "index/IndexReader.h"
#include "io/TextFile.h"

#include <algorithm>
#include <stdexcept>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace ir {
namespace {

// Pair a dictionary name with its parsed numeric identifier.
struct DictionaryEntry {
    std::string name;
    Identifier identifier;
};

// Validate a dictionary row and extract its name and identifier.
DictionaryEntry parseDictionaryEntry(const std::string& line) {
    const auto separator = line.find('\t');

    if (separator == std::string::npos) {
        throw std::runtime_error("Expected a name and an identifier separated by a tab.");
    }

    const auto name = line.substr(0, separator);

    if (!isRecordName(name)) {
        throw std::runtime_error("Invalid dictionary name.");
    }

    return {name, parseUnsigned(trim(std::string_view(line).substr(separator + 1)))};
}

// Read index delimiters and identifiers while tracking the remaining row.
class IndexRow {
public:
    // Initialize a parsing view without copying the original index row.
    explicit IndexRow(std::string_view line) : remaining_(line) {}

    // Read the next unsigned identifier and advance beyond its digits.
    Identifier readIdentifier() {
        skipWhitespace();
        const auto end = remaining_.find_first_not_of("0123456789");
        const auto length = end == std::string_view::npos ? remaining_.size() : end;
        const auto identifier = parseUnsigned(remaining_.substr(0, length));
        remaining_.remove_prefix(length);
        return identifier;
    }

    // Consume the required delimiter or report malformed index syntax.
    void expect(char delimiter) {
        skipWhitespace();

        if (remaining_.empty() || remaining_.front() != delimiter) {
            throw std::runtime_error(std::string("Expected '") + delimiter + "' in index row.");
        }

        remaining_.remove_prefix(1);
    }

    // Check whether the index row contains any remaining nonwhitespace characters.
    bool empty() {
        skipWhitespace();
        return remaining_.empty();
    }

private:
    // Skip permitted spacing before reading the next index row component.
    void skipWhitespace() {
        while (!remaining_.empty() &&
            (remaining_.front() == ' ' || remaining_.front() == '\t')) {
            remaining_.remove_prefix(1);
        }
    }

    std::string_view remaining_;
};

// Load document dictionary rows while preserving their external document names.
std::vector<DocumentRecord> readDocuments(const std::filesystem::path& path) {
    std::vector<DocumentRecord> documents;
    readTextLines(path, [&](const std::string& line, std::size_t) {
        const auto entry = parseDictionaryEntry(line);
        documents.push_back({entry.identifier, entry.name});
    });
    return documents;
}

// Load term dictionary rows and require lowercase English stem names.
std::vector<TermRecord> readTerms(const std::filesystem::path& path) {
    std::vector<TermRecord> terms;
    readTextLines(path, [&](const std::string& line, std::size_t) {
        const auto entry = parseDictionaryEntry(line);

        if (entry.name.find_first_not_of("abcdefghijklmnopqrstuvwxyz") != std::string::npos) {
            throw std::runtime_error("Indexed terms must be lowercase English stems.");
        }

        terms.push_back({entry.identifier, entry.name, {}});
    });
    return terms;
}

// Verify forward frequencies against inverted postings and ensure document coverage.
std::size_t validateForwardIndex(
    const std::filesystem::path& path,
    const CollectionIndex& collection) {
    std::unordered_set<Identifier> seenDocuments;
    std::size_t postingCount = 0;
    readTextLines(path, [&](const std::string& line, std::size_t) {
        IndexRow row(line);
        const auto documentId = row.readIdentifier();
        row.expect(':');
        collection.documentPosition(documentId);

        if (!seenDocuments.insert(documentId).second) {
            throw std::runtime_error("Duplicate forward index document.");
        }

        Identifier previousTerm = 0;

        while (!row.empty()) {
            const auto termId = row.readIdentifier();
            row.expect(':');
            const auto frequency = row.readIdentifier();
            row.expect(';');

            if (termId <= previousTerm) {
                throw std::runtime_error("Forward terms must have unique increasing identifiers.");
            }

            previousTerm = termId;
            const auto& postings = collection.terms()[collection.termPosition(termId)].postings;
            const auto posting = std::lower_bound(
                postings.begin(), postings.end(), documentId,
                [](const Posting& candidate, Identifier identifier) {
                    return candidate.documentId < identifier;
                });

            if (posting == postings.end() || posting->documentId != documentId ||
                posting->frequency != frequency) {
                throw std::runtime_error("Forward and inverted index frequencies disagree.");
            }

            ++postingCount;
        }
    });

    if (seenDocuments.size() != collection.documents().size()) {
        throw std::runtime_error("The forward index is missing documents.");
    }

    return postingCount;
}

}

// Load collection dictionaries and validate every stored inverted index posting.
CollectionIndex IndexReader::read(const std::filesystem::path& directory) const {
    CollectionIndex collection(
        readDocuments(directory / "doc_dictionary.txt"),
        readTerms(directory / "text_dictionary.txt"));
    std::unordered_set<Identifier> seenTerms;
    std::size_t postingCount = 0;

    readTextLines(directory / "inverted_index.txt",
        [&](const std::string& line, std::size_t) {
            IndexRow row(line);
            const auto termId = row.readIdentifier();
            row.expect(':');
            auto& term = collection.terms_[collection.termPosition(termId)];

            if (!seenTerms.insert(termId).second) {
                throw std::runtime_error("Duplicate inverted index term.");
            }

            Identifier previousDocument = 0;

            while (!row.empty()) {
                const auto documentId = row.readIdentifier();
                row.expect(':');
                const auto frequency = row.readIdentifier();
                row.expect(';');
                collection.documentPosition(documentId);

                if (documentId <= previousDocument) {
                    throw std::runtime_error(
                        "Postings must have unique increasing document identifiers.");
                }

                previousDocument = documentId;
                term.postings.push_back({documentId, frequency});
                ++postingCount;
            }

            if (term.postings.empty()) {
                throw std::runtime_error("An indexed term must have at least one posting.");
            }
        });

    if (seenTerms.size() != collection.terms().size()) {
        throw std::runtime_error("The inverted index is missing terms.");
    }

    // Compare posting totals to detect entries missing from the forward index.
    if (validateForwardIndex(directory / "forward_index.txt", collection) != postingCount) {
        throw std::runtime_error("The forward index is missing postings.");
    }

    return collection;
}

}
