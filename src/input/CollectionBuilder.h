#pragma once

#include "index/CollectionIndex.h"
#include "input/CollectionSelection.h"
#include "text/TextParser.h"

#include <iosfwd>

namespace ir {

// Returns the constructed index with document previews and input byte totals.
struct BuiltCollection {
    CollectionIndex index;
    std::vector<std::string> previews;
    std::size_t inputBytes;
};

// Builds reusable collection indexes from selected text and TREC documents.
class CollectionBuilder {
public:
    // Indexes selected documents with shared preprocessing while reporting collection progress.
    BuiltCollection build(const CollectionSelection& selection, const TextParser& parser,
                          std::ostream& progress) const;
};

}
