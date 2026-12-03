// Exposes reusable query processing entry points and command line application startup.
#pragma once

#include "application/RunOptions.h"

#include <iosfwd>

namespace ir {

// Runs query processing using standard input for optional presentation pauses.
void runQueryProcessor(const RunOptions& options, std::ostream& output);
// Runs query processing with explicit streams for presentation and testing.
void runQueryProcessor(const RunOptions& options, std::ostream& output, std::istream& input);
// Handles command line startup and returns a process completion status.
int runQueryApplication(int argumentCount, char* arguments[]);

}
