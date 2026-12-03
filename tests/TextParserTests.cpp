// Checks shared normalization rules, Porter stemming examples, and invalid text rejection.
#include "TestSupport.h"
#include "text/PorterStemmer.h"
#include "text/TextParser.h"

#include <map>

using namespace ir::test;

namespace {

// Verifies token splitting, stopword removal, digit rejection, and compatible stemming.
void preservesProjectTwoNormalization() {
    std::istringstream stopwords("\xEF\xBB\xBFThe AND is");
    const ir::TextParser parser(stopwords);
    expect(parser.stopwordCount() == 3, "Stopwords should load with BOM and lowercase conversion.");
    const auto terms = parser.parseText("The RUNNING cats, and dogs! X12 1991 abc3def co-operating.");
    expect(terms == std::vector<std::string>({"run", "cat", "dog", "co", "oper"}),
        "Tokenization, stopword removal, digit rejection, and stemming should match Project 2.");
}

// Compares stemmed words against known examples spanning the supported suffix rules.
void matchesPorterExamples() {
    const ir::PorterStemmer stemmer;
    const std::map<std::string, std::string> examples{
        {"caresses", "caress"}, {"ponies", "poni"}, {"ties", "ti"},
        {"caress", "caress"}, {"cats", "cat"}, {"feed", "feed"},
        {"agreed", "agre"}, {"plastered", "plaster"}, {"bled", "bled"},
        {"motoring", "motor"}, {"sing", "sing"}, {"conflated", "conflat"},
        {"troubled", "troubl"}, {"sized", "size"}, {"hopping", "hop"},
        {"tanned", "tan"}, {"falling", "fall"}, {"hissing", "hiss"},
        {"fizzed", "fizz"}, {"failing", "fail"}, {"filing", "file"},
        {"happy", "happi"}, {"sky", "sky"}, {"relational", "relat"},
        {"conditional", "condit"}, {"vietnamization", "vietnam"},
        {"triplicate", "triplic"}, {"formative", "form"},
        {"formalize", "formal"}, {"electriciti", "electr"},
        {"electrical", "electr"}, {"hopeful", "hope"}, {"goodness", "good"},
        {"revival", "reviv"}, {"allowance", "allow"}, {"inference", "infer"},
        {"airliner", "airlin"}, {"gyroscopic", "gyroscop"},
        {"adjustable", "adjust"}, {"defensible", "defens"},
        {"replacement", "replac"}, {"adoption", "adopt"},
        {"homologou", "homolog"}, {"communism", "commun"},
        {"activate", "activ"}, {"angulariti", "angular"},
        {"homologous", "homolog"}, {"effective", "effect"},
        {"bowdlerize", "bowdler"}, {"probate", "probat"},
        {"rate", "rate"}, {"cease", "ceas"}, {"controll", "control"},
        {"roll", "roll"}, {"y", "y"}, {"yy", "yy"}, {"", ""}
    };

    for (const auto& [word, expected] : examples) {
        expect(stemmer.stemWord(word) == expected, "Incorrect Porter stem for " + word);
    }
}

// Checks empty normalized text and rejects oversized or unnormalized tokens.
void handlesEmptyAndInvalidInputs() {
    std::istringstream stopwords("the");
    const ir::TextParser parser(stopwords);
    expect(parser.parseText("THE 123 !").empty(), "Removed tokens should produce no terms.");
    expectThrows([&] { parser.parseText(std::string(4097, 'a')); },
        "Oversized tokens should be rejected.");
    expectThrows([] { ir::PorterStemmer().stemWord("MixedCase"); },
        "Stemmer should reject unnormalized words.");
    expectThrows([] { ir::PorterStemmer().stemWord("word2"); },
        "Stemmer should reject digits.");
}

}

// Runs text preprocessing checks and reports failures through the shared test harness.
int main() {
    return runTests({
        {"Project 2 normalization", preservesProjectTwoNormalization},
        {"Porter reference examples", matchesPorterExamples},
        {"Empty and invalid text", handlesEmptyAndInvalidInputs}
    });
}
