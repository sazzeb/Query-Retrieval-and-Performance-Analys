// Declares reusable graphical selection and execution entry points for uploaded analysis.
#pragma once

#include "application/RunOptions.h"
#include "upload/DialogService.h"

#include <iosfwd>

namespace ir {

// Collects validated input selections and settings or returns explicit cancellation.
std::optional<RunOptions> selectAnalysisInputs(DialogService& dialogs, const RunOptions& defaults,
                                               std::ostream& output);
// Coordinates confirmation, analysis execution, error recovery, and optional output browsing.
int runUploadWorkflow(DialogService& dialogs, const RunOptions& defaults, std::ostream& output);
// Starts the upload workflow using the native desktop dialog service.
int runUploadApplication();

}
