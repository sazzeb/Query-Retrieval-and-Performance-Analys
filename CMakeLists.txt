# Configures reusable libraries, application executables, resource synchronization, and automated project tests.
cmake_minimum_required(VERSION 3.21)
project(IRQueryAnalysis VERSION 1.0.0 LANGUAGES CXX)

# Prevents build artifacts from being generated inside the source directory.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR "Choose a build directory separate from the source directory.")
endif()

# Requires standard C++17 features without enabling compiler specific language extensions.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Detects available dataset inputs while retaining bundled resources as the fallback.
set(default_dataset_directory "")
if(EXISTS "$ENV{HOME}/Downloads/Proj3/topics.txt" AND
   EXISTS "$ENV{HOME}/Downloads/Proj3/main.qrels")
    set(default_dataset_directory "$ENV{HOME}/Downloads/Proj3")
endif()
set(IR_DATASET_DIRECTORY "${default_dataset_directory}" CACHE PATH
    "Authoritative dataset inputs; empty uses bundled queries and judgments")
if(IR_DATASET_DIRECTORY)
    get_filename_component(IR_DATASET_DIRECTORY "${IR_DATASET_DIRECTORY}" ABSOLUTE
        BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    message(STATUS "Dataset input source: ${IR_DATASET_DIRECTORY}")
else()
    message(STATUS "Dataset input source: bundled project resources")
endif()

# Builds shared resource discovery and synchronization functionality for every executable.
add_library(ir_resource_core STATIC
    src/resources/ResourceCatalog.cpp
    src/resources/ResourceSynchronizer.cpp)
target_include_directories(ir_resource_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_definitions(ir_resource_core PUBLIC
    IR_PROJECT_RESOURCE_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/resources"
    IR_DEFAULT_RESOURCE_DIRECTORY="${CMAKE_CURRENT_BINARY_DIR}/resources"
    IR_DATASET_DIRECTORY="${IR_DATASET_DIRECTORY}")

# Builds the reusable analysis, retrieval, evaluation, and presentation components.
add_library(ir_query_core STATIC
    src/analysis/AnalysisService.cpp
    src/analysis/AnalysisPreview.cpp
    src/analysis/QueryExecution.cpp
    src/analysis/ResultInterpretation.cpp
    src/analysis/WeightingComparison.cpp
    src/application/CommandLine.cpp
    src/application/EvaluationSettings.cpp
    src/application/QueryApplication.cpp
    src/application/RunSummary.cpp
    src/application/ResourceInputs.cpp
    src/evaluation/RelevanceJudgments.cpp
    src/evaluation/RetrievalEvaluator.cpp
    src/index/CollectionIndex.cpp
    src/index/IndexReader.cpp
    src/input/CollectionBuilder.cpp
    src/input/CollectionSelection.cpp
    src/input/InputValidation.cpp
    src/input/MarkupText.cpp
    src/input/QueryFileReader.cpp
    src/input/TrecDocumentReader.cpp
    src/io/ResultWriter.cpp
    src/io/TextFile.cpp
    src/presentation/ComparisonPresentation.cpp
    src/presentation/ConsolePresenter.cpp
    src/presentation/ConsoleTable.cpp
    src/presentation/PresentationOptions.cpp
    src/presentation/QueryPresentation.cpp
    src/query/QueryTopic.cpp
    src/query/TopicReader.cpp
    src/retrieval/TfIdfModel.cpp
    src/retrieval/CosineScore.cpp
    src/retrieval/WeightingScheme.cpp
    src/retrieval/VectorSpaceRetriever.cpp
    src/text/PorterStemmer.cpp
    src/text/TextParser.cpp)

target_include_directories(ir_query_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(ir_query_core PUBLIC ir_resource_core)
# Places generated analysis reports inside the project root output directory.
target_compile_definitions(ir_query_core PUBLIC
    IR_DEFAULT_OUTPUT_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/output")

# Applies consistent compiler warnings to each project library and executable.
function(enable_project_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /utf-8)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wconversion)
    endif()
endfunction()

enable_project_warnings(ir_query_core)
enable_project_warnings(ir_resource_core)

# Fetches the pinned native dialog dependency with archive integrity verification.
include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()
FetchContent_Declare(portable_dialogs
    URL https://github.com/samhocevar/portable-file-dialogs/archive/refs/tags/0.1.0.tar.gz
    URL_HASH SHA256=db57f02a45b169613c41d1fb94edab5f03020cc5cdc5033f538c08b4982cd5d4
    SOURCE_SUBDIR unused_header_only_directory)
FetchContent_MakeAvailable(portable_dialogs)
find_package(Threads REQUIRED)

# Builds graphical upload interactions separately from the shared query engine.
add_library(ir_upload_core STATIC
    src/upload/DesktopEnvironment.cpp
    src/upload/NativeDialogService.cpp
    src/upload/UploadApplication.cpp
    src/upload/UploadSelection.cpp
    src/upload/UploadWorkflow.cpp)
target_include_directories(ir_upload_core SYSTEM PRIVATE "${portable_dialogs_SOURCE_DIR}")
target_link_libraries(ir_upload_core PUBLIC ir_query_core PRIVATE Threads::Threads)
enable_project_warnings(ir_upload_core)
# Links Windows desktop services required by native dialogs and folder browsing.
if(WIN32)
    target_compile_definitions(ir_upload_core PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(ir_upload_core PRIVATE comdlg32 ole32 shell32 user32)
endif()

# Builds a standalone utility for verifying and refreshing resource copies.
add_executable(ResourceSync app/sync_resources_main.cpp)
target_link_libraries(ResourceSync PRIVATE ir_resource_core)
enable_project_warnings(ResourceSync)

# Verifies authoritative resource contents during builds before dependent executables run.
add_custom_target(SynchronizeResources ALL
    COMMAND $<TARGET_FILE:ResourceSync>
    DEPENDS ResourceSync
    VERBATIM
    COMMENT "Verify input contents and refresh managed resource copies")

# Builds the default batch application using the shared query engine.
add_executable(QueryProcessor app/query_main.cpp)
target_link_libraries(QueryProcessor PRIVATE ir_query_core)
enable_project_warnings(QueryProcessor)
add_dependencies(QueryProcessor SynchronizeResources)

# Builds the graphical upload application using native selection dialogs.
add_executable(UploadQueryProcessor app/upload_query_main.cpp)
target_link_libraries(UploadQueryProcessor PRIVATE ir_upload_core)
enable_project_warnings(UploadQueryProcessor)
add_dependencies(UploadQueryProcessor SynchronizeResources)

include(CTest)

# Registers automated checks for core behavior, uploads, presentation, and report generation.
if(BUILD_TESTING)
    foreach(suite TextParser IndexReader Retrieval Evaluation QueryApplication Presentation ResourceSynchronization UploadInput UploadWorkflow AnalysisReport)
        add_executable(${suite}Tests tests/${suite}Tests.cpp)
        if(suite STREQUAL "UploadWorkflow")
            target_link_libraries(${suite}Tests PRIVATE ir_upload_core)
        else()
            target_link_libraries(${suite}Tests PRIVATE ir_query_core)
        endif()
        target_include_directories(${suite}Tests PRIVATE tests)
        enable_project_warnings(${suite}Tests)
        add_dependencies(${suite}Tests SynchronizeResources)
        if(suite STREQUAL "Retrieval")
            add_test(NAME ${suite}Tests COMMAND ${suite}Tests
                "${CMAKE_CURRENT_BINARY_DIR}/resources")
        else()
            add_test(NAME ${suite}Tests COMMAND ${suite}Tests)
        endif()
    endforeach()

    add_test(NAME QueryProcessorHelp COMMAND QueryProcessor --help)
    # Checks complete collection processing while keeping generated reports inside build artifacts.
    add_test(NAME CollectionBatch
        COMMAND QueryProcessor --output "${CMAKE_CURRENT_BINARY_DIR}/test-results/collection")
    set_tests_properties(CollectionBatch PROPERTIES
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        PASS_REGULAR_EXPRESSION "Processed 4 topics in 3 modes")


    # Enables optional compatibility checks when an external reference project is explicitly configured.
    if(IR_REFERENCE_PROJECT AND
       EXISTS "${IR_REFERENCE_PROJECT}/vendor/stemmer.h" AND
       IS_DIRECTORY "${IR_REFERENCE_PROJECT}/resources/ft911")
        add_executable(ProjectTwoCompatibilityTests tests/ProjectTwoCompatibilityTests.cpp)
        target_link_libraries(ProjectTwoCompatibilityTests PRIVATE ir_query_core)
        target_include_directories(ProjectTwoCompatibilityTests SYSTEM PRIVATE
            "${IR_REFERENCE_PROJECT}/vendor")
        enable_project_warnings(ProjectTwoCompatibilityTests)
        add_dependencies(ProjectTwoCompatibilityTests SynchronizeResources)
        add_test(NAME ProjectTwoCompatibilityTests
            COMMAND ProjectTwoCompatibilityTests "${IR_REFERENCE_PROJECT}/resources/ft911")

        add_executable(UploadCompatibilityTests tests/UploadCompatibilityTests.cpp)
        target_link_libraries(UploadCompatibilityTests PRIVATE ir_query_core)
        enable_project_warnings(UploadCompatibilityTests)
        add_dependencies(UploadCompatibilityTests SynchronizeResources)
        add_test(NAME UploadCompatibilityTests COMMAND UploadCompatibilityTests
            "${CMAKE_CURRENT_BINARY_DIR}/resources" "${IR_REFERENCE_PROJECT}/resources/ft911")
    endif()
endif()
