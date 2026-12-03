// This module extracts document identifiers and text from validated TREC records.
#include "input/TrecDocumentReader.h"
#include "input/InputValidation.h"
#include "input/MarkupText.h"
#include "io/TextFile.h"

#include <sstream>
#include <stdexcept>

namespace ir {

// Parse document boundaries and deliver complete records to the supplied consumer.
void TrecDocumentReader::read(const std::string& content, const Consumer& consume) const {
    std::istringstream input(content);
    SourceDocument document;
    bool insideDocument = false;
    bool insideName = false;
    bool insideText = false;
    bool nameSeen = false;
    bool textSeen = false;
    std::size_t recordBytes = 0;
    std::size_t documents = 0;
    char character = 0;

    while (input.get(character)) {
        if (insideDocument && ++recordBytes > InputLimits::recordBytes) {
            throw std::runtime_error("TREC document exceeds the record size limit.");
        }

        if (character != '<') {
            if (insideName) {
                document.identifier += character;
            } else if (insideText) {
                document.text += character;
            } else if (!insideDocument && std::string(" \t\r\n").find(character) == std::string::npos) {
                throw std::runtime_error("Unexpected text outside a TREC document.");
            }

            continue;
        }

        const auto markup = readMarkup(input);

        if (insideDocument) {
            recordBytes += markup.size();

            if (recordBytes > InputLimits::recordBytes) {
                throw std::runtime_error("TREC document exceeds the record size limit.");
            }
        }

        if (markup.front() == '!' || markup.front() == '?') {
            continue;
        }

        auto tag = trim(markup.substr(0, markup.size() - 1));

        if (tag.empty()) {
            throw std::runtime_error("Empty TREC tag.");
        }

        const bool closing = tag.front() == '/';
        const bool selfClosing = tag.back() == '/';
        if (closing) {
            tag.erase(0, 1);
        }
        if (selfClosing && !tag.empty()) {
            tag.pop_back();
        }
        tag = trim(tag);
        tag = tag.substr(0, tag.find_first_of(" \t\r\n"));

        for (auto& letter : tag) {
            if (letter >= 'a' && letter <= 'z') {
                letter = static_cast<char>(letter - ('a' - 'A'));
            }
        }

        // Open or finish document records while enforcing required field boundaries.
        if (tag == "DOC") {
            if (selfClosing) {
                throw std::runtime_error("A DOC record cannot be self-closing.");
            }

            if (!closing) {
                if (insideDocument) {
                    throw std::runtime_error("Nested DOC records are invalid.");
                }
                insideDocument = true;
                document = {};
                nameSeen = textSeen = false;
                recordBytes = markup.size() + 1;
            } else {
                if (!insideDocument || insideName || insideText || !nameSeen || !textSeen) {
                    throw std::runtime_error("Incomplete TREC document or content field.");
                }

                document.identifier = trim(decodeTextEntities(document.identifier));
                if (!isRecordName(document.identifier)) {
                    throw std::runtime_error("Invalid DOCNO identifier.");
                }
                document.text = decodeTextEntities(document.text);
                consume(document);
                ++documents;
                insideDocument = false;
            }
        // Keep document names separate from indexed content and reject repeated identifiers.
        } else if (tag == "DOCNO") {
            if (!insideDocument || selfClosing || insideText) {
                throw std::runtime_error("Invalid DOCNO field.");
            }

            if (!closing) {
                if (nameSeen || insideName) {
                    throw std::runtime_error("Repeated DOCNO field.");
                }
                insideName = nameSeen = true;
            } else {
                if (!insideName) {
                    throw std::runtime_error("Unexpected closing DOCNO tag.");
                }
                insideName = false;
            }
        // Collect indexed text while validating its surrounding document and field boundaries.
        } else if (tag == "TEXT") {
            if (!insideDocument || insideName) {
                throw std::runtime_error("TEXT outside its document.");
            }

            if (closing) {
                if (!insideText) {
                    throw std::runtime_error("Mismatched TEXT closing tag.");
                }
                insideText = false;
                document.text += '\n';
            } else {
                if (insideText) {
                    throw std::runtime_error("Nested TEXT fields.");
                }
                textSeen = true;
                insideText = !selfClosing;
            }
        } else {
            if (insideName) {
                throw std::runtime_error("Markup is not allowed inside DOCNO.");
            }
            if (insideText) {
                document.text += ' ';
            }
        }
    }

    if (insideDocument || documents == 0) {
        throw std::runtime_error("No complete TREC collection was found.");
    }
}

}
