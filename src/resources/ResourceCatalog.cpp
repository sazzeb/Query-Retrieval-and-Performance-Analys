// Defines authoritative resource sources and their project and runtime copies.
#include "resources/ResourceCatalog.h"

#include <string>

namespace ir {

// Builds resource mappings using configured dataset files or bundled defaults.
std::vector<ResourceFile> ResourceCatalog::files() const {
    std::vector<ResourceFile> resources;

    for (const std::string name : {
            "doc_dictionary.txt", "text_dictionary.txt", "forward_index.txt", "inverted_index.txt"}) {
        resources.push_back({projectResources / "index" / name,
            runtimeResources / "index" / name, ResourceKind::index});
    }

    resources.push_back({projectResources / "text/stoplist.txt",
        runtimeResources / "text/stoplist.txt", ResourceKind::stopwords});

    for (const auto& name : {std::string("topics.txt"), std::string("main.qrels")}) {
        const auto kind = name == "topics.txt" ? ResourceKind::topics : ResourceKind::judgments;
        const auto bundled = projectResources / "queries" / name;
        const auto source = datasetDirectory.empty() ? bundled : datasetDirectory / name;

        if (std::filesystem::absolute(source).lexically_normal() !=
            std::filesystem::absolute(bundled).lexically_normal()) {
            resources.push_back({source, bundled, kind});
        }

        resources.push_back({source, runtimeResources / "queries" / name, kind});
    }

    return resources;
}

// Reads resource directories supplied by the generated build configuration definitions.
ResourceCatalog configuredResources() {
    return {IR_PROJECT_RESOURCE_DIRECTORY, IR_DEFAULT_RESOURCE_DIRECTORY, IR_DATASET_DIRECTORY};
}

}
