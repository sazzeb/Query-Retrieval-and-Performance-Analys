#pragma once

#include "application/QueryRun.h"

namespace ir {

// Describes measured differences among query settings and explains collection coverage limits.
std::string interpretResults(const std::vector<QueryRun>& runs);

// Summarizes measured differences without repeating the detailed metric report tables.
std::string interpretFindings(const std::vector<QueryRun>& runs);

}
