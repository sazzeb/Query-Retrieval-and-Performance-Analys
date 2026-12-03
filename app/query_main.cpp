// This executable starts batch retrieval with default inputs or supplied options.
#include "application/QueryApplication.h"

// Run the query application and return its completion status.
int main(int argumentCount, char* arguments[]) {
    return ir::runQueryApplication(argumentCount, arguments);
}
