// Declares streaming callbacks for documents parsed from structured TREC contents.
#pragma once

#include <functional>
#include <string>

namespace ir {

// Preserves each document identifier with the extracted searchable document text.
struct SourceDocument {
    std::string identifier;
    std::string text;
};

// Parses TREC document boundaries and rejects incomplete or malformed records.
class TrecDocumentReader {
public:
    using Consumer = std::function<void(const SourceDocument&)>;
    // Delivers each validated source document to the supplied consumer callback.
    void read(const std::string& content, const Consumer& consume) const;
};

}
