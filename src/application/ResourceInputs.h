// Declares resource selection and synchronization operations for current analysis settings.
#pragma once

#include "application/RunOptions.h"
#include "resources/ResourceSynchronizer.h"

namespace ir {

// Selects default resource copies needed by the requested analysis configuration.
std::vector<ResourceFile> defaultInputResources(
    const RunOptions& options, const ResourceCatalog& catalog);
// Refreshes required default inputs before reading their runtime copies.
SynchronizationReport synchronizeDefaultInputs(const RunOptions& options);

}
