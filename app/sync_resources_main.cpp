// This executable refreshes managed resource copies before building dependent targets.
#include "resources/ResourceCatalog.h"
#include "resources/ResourceSynchronizer.h"

#include <exception>
#include <iostream>

// Synchronize configured resources and report failures through the process status.
int main() {
    try {
        const auto catalog = ir::configuredResources();
        const auto report = ir::ResourceSynchronizer().synchronize(
            catalog.projectResources / ".resource-sync.lock", catalog.files());
        std::cout << "Resources verified by content: " << report.checkedFiles
                  << "; refreshed: " << report.updatedFiles << ".\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Resource synchronization failed: " << error.what() << '\n';
        return 1;
    }
}
