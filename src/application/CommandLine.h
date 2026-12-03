// Declares command line configuration parsing and application usage display functions.
#pragma once

#include "application/RunOptions.h"

#include <iosfwd>
#include <string>
#include <vector>

namespace ir {

// Converts supplied arguments into validated settings for a batch analysis.
RunOptions parseCommandLine(const std::vector<std::string>& arguments);
// Writes supported options and examples to the requested output stream.
void printUsage(std::ostream& output);

}
