// Starts native upload interactions and reports unavailable desktop interface services.
#include "upload/UploadWorkflow.h"
#include "upload/NativeDialogService.h"

#include <exception>
#include <iostream>

namespace ir {

// Creates native dialogs and runs the complete graphical upload workflow.
int runUploadApplication() {
    try {
        NativeDialogService dialogs;
        return runUploadWorkflow(dialogs, RunOptions{}, std::cout);
    } catch (const std::exception& error) {
        std::cerr << "Upload interface unavailable: " << error.what() << '\n';
        return 1;
    }
}

}
