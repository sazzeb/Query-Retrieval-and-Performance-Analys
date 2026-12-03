// Checks content synchronization, source protection, locking, and recoverable publication failures.
#include "TestSupport.h"
#include "application/ResourceInputs.h"

#include <algorithm>

using namespace ir::test;

namespace {

// Provides isolated authoritative resources with project and runtime copy destinations.
class ResourceFixture {
public:
    // Creates fixture sources across the configured resource catalog categories.
    ResourceFixture()
        : catalog{directory_.path() / "project resources", directory_.path() / "build resources",
            directory_.path() / "dataset inputs"} {
        for (const auto& resource : catalog.files()) {
            writeFile(resource.source, "source content for " + resource.source.filename().string());
        }
    }

    // Returns the synchronization lock location within the isolated fixture.
    std::filesystem::path lockDirectory() const {
        return catalog.projectResources / ".resource-sync.lock";
    }

    // Synchronizes fixture resources through the production resource publication interface.
    ir::SynchronizationReport synchronize() const {
        return ir::ResourceSynchronizer().synchronize(lockDirectory(), catalog.files());
    }

    // Builds analysis defaults pointing at the fixture's runtime resource copies.
    ir::RunOptions defaultOptions() const {
        ir::RunOptions options;
        options.indexDirectory = catalog.runtimeResources / "index";
        options.topicsFile = catalog.runtimeResources / "queries/topics.txt";
        options.judgmentsFile = catalog.runtimeResources / "queries/main.qrels";
        options.stopwordsFile = catalog.runtimeResources / "text/stoplist.txt";
        return options;
    }

private:
    TemporaryDirectory directory_;

public:
    ir::ResourceCatalog catalog;
};

// Checks initial copies, unchanged resources, source edits, and damaged destination repair.
void createsAndRefreshesCopiesByContent() {
    ResourceFixture fixture;
    const auto sources = fixture.catalog.files();
    auto report = fixture.synchronize();
    expect(report.checkedFiles == 9 && report.updatedFiles == 9,
        "The initial run should create all runtime files and bundled dataset mirrors.");

    for (const auto& resource : sources) {
        expect(ir::sameFileContents(resource.source, resource.destination),
            "Every managed copy should match its source exactly.");
    }

    const auto destination = fixture.catalog.runtimeResources / "queries/topics.txt";
    const auto originalTime = std::filesystem::last_write_time(destination);
    report = fixture.synchronize();
    expect(report.updatedFiles == 0 && std::filesystem::last_write_time(destination) == originalTime,
        "Unchanged copies should retain their modification time.");

    const auto source = fixture.catalog.datasetDirectory / "topics.txt";
    const auto sourceTime = std::filesystem::last_write_time(source);
    auto replacement = readFile(source);
    replacement.front() = 'X';
    writeFile(source, replacement);
    std::filesystem::last_write_time(source, sourceTime);
    report = fixture.synchronize();
    expect(report.updatedFiles == 2, "Same-size, same-timestamp source edits must refresh both copies.");
    expect(readFile(destination) == replacement &&
        readFile(fixture.catalog.projectResources / "queries/topics.txt") == replacement,
        "Dataset changes must reach both project and runtime copies.");
    expect(readFile(source) == replacement && std::filesystem::last_write_time(source) == sourceTime,
        "Synchronization must leave the original source untouched.");

    writeFile(destination, "damaged copy");
    report = fixture.synchronize();
    expect(report.updatedFiles == 1 && readFile(destination) == replacement,
        "A damaged runtime copy should be repaired even when the source is unchanged.");
    expect(!std::filesystem::exists(fixture.lockDirectory()), "Successful runs must release the lock.");
}

// Verifies binary equality across empty files, buffer boundaries, and trailing differences.
void comparesBinaryFilesAcrossBufferBoundaries() {
    TemporaryDirectory directory;
    const auto first = directory.path() / "first.txt";
    const auto second = directory.path() / "second.txt";

    for (const std::size_t size : {std::size_t{0}, std::size_t{65536}, std::size_t{131073}}) {
        std::string contents(size, '\0');

        if (!contents.empty()) {
            contents.back() = 'z';
        }

        writeFile(first, contents);
        writeFile(second, contents);
        expect(ir::sameFileContents(first, second), "Equal binary files should compare exactly.");

        if (!contents.empty()) {
            contents.back() = 'y';
            writeFile(second, contents);
            expect(!ir::sameFileContents(first, second), "Trailing differences must be detected.");
        }

        writeFile(second, contents + 'x');
        expect(!ir::sameFileContents(first, second), "Different lengths must not compare equal.");
    }

    expectThrows([&] { ir::sameFileContents(first, directory.path() / "missing.txt"); },
        "An unreadable comparison input should report an error.");
}

// Ensures missing sources stop synchronization before any existing copies change.
void rejectsMissingSourcesWithoutPartialUpdates() {
    ResourceFixture fixture;
    fixture.synchronize();
    const auto source = fixture.catalog.datasetDirectory / "topics.txt";
    const auto destination = fixture.catalog.runtimeResources / "queries/topics.txt";
    const auto original = readFile(destination);
    writeFile(source, "new topic content");
    std::filesystem::remove(fixture.catalog.datasetDirectory / "main.qrels");
    expectThrows([&] { fixture.synchronize(); }, "A missing configured source must fail.");
    expect(readFile(destination) == original &&
        readFile(fixture.catalog.projectResources / "queries/topics.txt") == original,
        "Missing sources must not cause partial updates or a silent bundled fallback.");
    expect(readFile(source) == "new topic content", "Source inputs must remain untouched.");
    expect(!std::filesystem::exists(fixture.lockDirectory()), "Validation failure must not leave a lock.");
}

// Verifies inaccessible destinations preserve previous copies and release staging locks.
void stagesAllCopiesBeforeReplacingAny() {
    TemporaryDirectory directory;
    const auto source = directory.path() / "source.txt";
    const auto destination = directory.path() / "destination.txt";
    const auto blocker = directory.path() / "blocked directory";
    const auto lock = directory.path() / "sync lock";
    writeFile(source, "new content");
    writeFile(destination, "previous content");
    writeFile(blocker, "regular file");
    const std::vector<ir::ResourceFile> resources{
        {source, destination, ir::ResourceKind::topics},
        {source, blocker / "destination.txt", ir::ResourceKind::topics}
    };
    expectThrows([&] { ir::ResourceSynchronizer().synchronize(lock, resources); },
        "An unusable destination directory must fail.");
    expect(readFile(destination) == "previous content" && readFile(source) == "new content",
        "Staging failures must preserve previous copies and authoritative inputs.");
    expect(!std::filesystem::exists(lock), "Failed staging must release its own lock.");
}

// Checks source aliases, duplicate destinations, and lock contents cannot become unsafe outputs.
void protectsSourcesAndRejectsConflictingDestinations() {
    TemporaryDirectory directory;
    const auto source = directory.path() / "source.txt";
    const auto destination = directory.path() / "destination.txt";
    const auto hardLink = directory.path() / "hard link.txt";
    const auto symbolicLink = directory.path() / "symbolic link.txt";
    const auto lock = directory.path() / "sync lock";
    writeFile(source, "authoritative content");
    writeFile(destination, "existing copy");
    std::filesystem::create_hard_link(source, hardLink);
    std::filesystem::create_symlink(source, symbolicLink);

    for (const auto& unsafe : {source, hardLink, symbolicLink, lock / "copy.txt"}) {
        expectThrows([&] {
            ir::ResourceSynchronizer().synchronize(lock, {{source, unsafe, ir::ResourceKind::topics}});
        }, "Source aliases and lock contents must not become destinations.");
    }

    const ir::ResourceFile duplicate{source, destination, ir::ResourceKind::topics};
    expectThrows([&] { ir::ResourceSynchronizer().synchronize(lock, {duplicate, duplicate}); },
        "Duplicate destinations must fail before publishing.");
    expect(readFile(source) == "authoritative content" && readFile(destination) == "existing copy",
        "Rejected mappings must leave existing files intact.");
}

// Ensures concurrent synchronization cannot remove foreign locks or publish new copies.
void respectsExistingSynchronizationLocks() {
    ResourceFixture fixture;
    const auto marker = fixture.lockDirectory() / "recovery.txt";
    writeFile(marker, "preserve recovery data");
    expectThrows([&] { fixture.synchronize(); }, "An existing lock must prevent concurrent updates.");
    expect(readFile(marker) == "preserve recovery data", "A foreign lock must never be removed.");
    expect(!std::filesystem::exists(fixture.catalog.runtimeResources),
        "A locked run must not publish any resource copies.");
}

// Checks bundled sources and explicit paths avoid copying files onto themselves.
void supportsBundledInputsAndExplicitDatasetPaths() {
    ResourceFixture fixture;
    fixture.synchronize();
    fixture.catalog.datasetDirectory.clear();
    auto report = fixture.synchronize();
    expect(report.checkedFiles == 7 && report.updatedFiles == 0,
        "Bundled mode should verify the seven runtime resources.");
    const auto source = fixture.catalog.projectResources / "queries/topics.txt";
    writeFile(source, "updated bundled topics");
    report = fixture.synchronize();
    expect(report.updatedFiles == 1 &&
        readFile(fixture.catalog.runtimeResources / "queries/topics.txt") == "updated bundled topics",
        "Bundled query edits must refresh runtime copies.");

    fixture.catalog.datasetDirectory = fixture.catalog.projectResources / "queries";
    report = fixture.synchronize();
    expect(report.checkedFiles == 7 && report.updatedFiles == 0,
        "An explicit dataset path matching bundled inputs must not copy sources onto themselves.");
}

// Verifies resource selection respects custom paths and disabled relevance evaluation.
void respectsCustomInputsAndDisabledEvaluation() {
    ResourceFixture fixture;
    auto options = fixture.defaultOptions();
    expect(ir::defaultInputResources(options, fixture.catalog).size() == 9,
        "All default inputs should be selected for verification.");
    options.evaluateResults = false;
    auto selected = ir::defaultInputResources(options, fixture.catalog);
    expect(selected.size() == 7 && std::none_of(selected.begin(), selected.end(), [](const auto& resource) {
        return resource.kind == ir::ResourceKind::judgments;
    }), "Disabled evaluation must not require or refresh judgments.");
    std::filesystem::remove(fixture.catalog.datasetDirectory / "main.qrels");
    const auto report = ir::ResourceSynchronizer().synchronize(fixture.lockDirectory(), selected);
    expect(report.updatedFiles == 7, "Retrieval-only synchronization must work without judgments.");

    options.indexDirectory = "custom index";
    options.topicsFile = "custom topics.txt";
    options.stopwordsFile = "custom stoplist.txt";
    options.judgmentsFile = "custom judgments.txt";
    options.evaluateResults = true;
    selected = ir::defaultInputResources(options, fixture.catalog);
    expect(selected.empty(), "Explicit custom inputs must not be synchronized.");
    expect(ir::ResourceSynchronizer().synchronize(fixture.lockDirectory(), selected).checkedFiles == 0,
        "Custom-only runs must not require configured dataset sources.");

    const auto inaccessibleParent = fixture.catalog.projectResources / "unusable dataset parent.txt";
    writeFile(inaccessibleParent, "not a directory");
    fixture.catalog.datasetDirectory = inaccessibleParent / "dataset";
    expect(ir::defaultInputResources(options, fixture.catalog).empty(),
        "Custom-only selection must not inspect an unusable configured source path.");

    options.topicsFile = fixture.catalog.runtimeResources / "queries/topics.txt";
    selected = ir::defaultInputResources(options, fixture.catalog);
    expect(selected.size() == 2 && std::all_of(selected.begin(), selected.end(), [](const auto& resource) {
        return resource.kind == ir::ResourceKind::topics;
    }), "Mixed custom and default inputs must synchronize only selected default categories.");
}

}

// Runs resource synchronization checks and reports each independent validation result.
int main() {
    return runTests({
        {"Content verification and copy refresh", createsAndRefreshesCopiesByContent},
        {"Binary comparisons across buffer boundaries", comparesBinaryFilesAcrossBufferBoundaries},
        {"Missing source protection", rejectsMissingSourcesWithoutPartialUpdates},
        {"Staging failure protection", stagesAllCopiesBeforeReplacingAny},
        {"Source and destination alias protection", protectsSourcesAndRejectsConflictingDestinations},
        {"Concurrent synchronization protection", respectsExistingSynchronizationLocks},
        {"Bundled and explicit dataset sources", supportsBundledInputsAndExplicitDatasetPaths},
        {"Custom input and evaluation selection", respectsCustomInputsAndDisabledEvaluation}
    });
}
