// Selects default resources requiring synchronization before an analysis can begin.
#include "application/ResourceInputs.h"

namespace ir {
namespace {

// Compares normalized absolute paths to identify explicitly selected default inputs.
bool usesDefault(const std::filesystem::path& selected, const std::filesystem::path& expected) {
    return std::filesystem::absolute(selected).lexically_normal() ==
        std::filesystem::absolute(expected).lexically_normal();
}

}

// Includes only default resources required by the current analysis settings.
std::vector<ResourceFile> defaultInputResources(
    const RunOptions& options, const ResourceCatalog& catalog) {
    std::vector<ResourceFile> selected;

    for (const auto& resource : catalog.files()) {
        bool required = false;

        switch (resource.kind) {
            case ResourceKind::index:
                required = options.documentFiles.empty() &&
                    usesDefault(options.indexDirectory, catalog.runtimeResources / "index");
                break;
            case ResourceKind::topics:
                required = usesDefault(options.topicsFile, catalog.runtimeResources / "queries/topics.txt");
                break;
            case ResourceKind::judgments:
                required = options.evaluateResults &&
                    usesDefault(options.judgmentsFile, catalog.runtimeResources / "queries/main.qrels");
                break;
            case ResourceKind::stopwords:
                required = usesDefault(options.stopwordsFile, catalog.runtimeResources / "text/stoplist.txt");
                break;
        }

        if (required) {
            selected.push_back(resource);
        }
    }

    return selected;
}

// Refreshes selected resources under a shared lock protecting concurrent runs.
SynchronizationReport synchronizeDefaultInputs(const RunOptions& options) {
    const auto catalog = configuredResources();
    return ResourceSynchronizer().synchronize(catalog.projectResources / ".resource-sync.lock",
        defaultInputResources(options, catalog));
}

}
