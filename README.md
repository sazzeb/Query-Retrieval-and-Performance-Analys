# IR Engine Query Retrieval and Performance Analysis

## 1. Start with the ZIP file

This guide assumes that CLion or Visual Studio Code is already installed. You only need to follow the section for your editor. A MacBook runs **macOS**, not iOS; this project is a desktop program.

1. Extract the whole ZIP into a folder you can write to.
2. Open the extracted folder containing [CMakeLists.txt](CMakeLists.txt), not the ZIP itself or only one source file.
3. Keep [app](app/), [src](src/), [tests](tests/), and [resources](resources/) together.
4. Use a fresh build directory on your computer. Do not reuse compiled programs or CMake caches shipped from another computer.
5. Keep an internet connection during the first configuration. CMake downloads the pinned native file-dialog dependency, including when you only intend to run the default processor.

The required bundled inputs are:

| Location | Purpose |
| --- | --- |
| [resources/index](resources/index/) | Document dictionary, term dictionary, forward index, and inverted index |
| [resources/queries/topics.txt](resources/queries/topics.txt) | Default queries |
| [resources/queries/main.qrels](resources/queries/main.qrels) | Relevance judgments for evaluation |
| [resources/text/stoplist.txt](resources/text/stoplist.txt) | Words removed before stemming |

You do **not** need a separate Project 2 directory or an external Proj3 folder to run the bundled project.

The setup below explicitly selects bundled data. Without that setting, CMake may detect a Proj3 folder under your home Downloads directory and use its query and judgment files. This only changes those inputs, not the bundled document index.

If the ZIP includes old IDE settings, do not keep compiler paths belonging to another computer. For CLion, move an inherited `.idea` folder aside before opening the project if it causes old paths to load. For VS Code, use the workspace settings shown below.

## 2. Prepare your operating system

The project requires **CMake 3.21 or newer** and a **C++17 compiler**. The steps below use Ninja as the build tool across all three operating systems. You do not need Python, Java, or a database for this project.

### macOS

Install Apple's Command Line Tools if a C++ compiler is not already available. Open Terminal and run:

```sh
xcode-select --install
```

Finish the installation window before opening your editor again. This supplies the compiler and system development tools. See [Apple's installation guide](https://developer.apple.com/documentation/xcode/installing-the-command-line-tools).

- **CLion:** Use the System toolchain with Apple Clang, bundled CMake, and bundled Ninja.
- **VS Code:** Install CMake and Ninja separately and make them available on your PATH.

If you already use [Homebrew](https://brew.sh/), install the VS Code build tools with:

```sh
brew install cmake ninja
```

If Homebrew is not installed, follow its installation instructions first. These packages are documented in the [CMake formula](https://formulae.brew.sh/formula/cmake) and [Ninja formula](https://formulae.brew.sh/formula/ninja).

Choose tools that match your Mac's processor. Do not copy an Apple Silicon compiler path onto an Intel Mac.

### Windows

For **CLion**, select its bundled MinGW toolchain if available. Use bundled CMake and Ninja with it. CLion supports this setup without a separate Visual Studio installation. See [CLion's Windows setup guide](https://www.jetbrains.com/help/clion/quick-tutorial-on-configuring-clion-on-windows.html).

For **VS Code**, use this setup:

1. Install Visual Studio Build Tools from Microsoft's official installer.
2. Select **Desktop development with C++**, including the MSVC compiler and a Windows SDK.
3. Install a stable [CMake release](https://cmake.org/download/) of at least version 3.21. Enable its installer option to add CMake to PATH.
4. Download the matching Windows binary from the official [Ninja releases](https://github.com/ninja-build/ninja/releases).
5. Extract Ninja into a permanent folder, such as `C:\Tools\Ninja`, and add that folder to your user PATH.
6. Close existing VS Code windows. Open the matching **Developer Command Prompt for Visual Studio**, navigate to the extracted project folder, and enter `code .`.
7. If the `code` command is unavailable, enable the VS Code installer's PATH option and reopen the developer prompt.

For a typical x64 Windows computer, use an x64 compiler environment and x64 tools. Follow the matching toolchain instructions if using Windows on ARM. Microsoft's [MSVC setup guide](https://code.visualstudio.com/docs/cpp/config-msvc) explains the compiler workload and developer environment.

Use a local Windows toolchain for the simplest file-dialog experience. WSL is a separate Linux environment and needs working Linux desktop support for uploads.

### Linux

Install a C++ compiler and the build tools through your distribution's package manager. On Ubuntu or Debian, the following installs the build tools and a debugger:

```sh
sudo apt update
sudo apt install build-essential cmake ninja-build gdb
```

For graphical file selection and opening the output folder, also install:

```sh
sudo apt install zenity xdg-utils debianutils
```

Confirm that your package source supplies CMake 3.21 or newer. If it does not, use a suitable stable version from the [official CMake downloads](https://cmake.org/download/).

On another distribution, install the equivalent GCC or Clang compiler, CMake, Ninja, and desktop packages. Uploads need a graphical desktop session, the `which` utility, and either Zenity or KDialog. The program also recognizes MateDialog and Qarma.

A terminal-only server or an SSH session without desktop access can run the default processor, but cannot open the upload chooser. These checks are implemented in [DesktopEnvironment.cpp](src/upload/DesktopEnvironment.cpp).

## 3. Configure and run with CLion

### Set the toolchain

1. Open CLion and choose **Open**.
2. Select the extracted project root.
3. Open **Settings → Build, Execution, Deployment → Toolchains**.
4. Select **System** on macOS or Linux, or **MinGW** on Windows when using CLion's bundled compiler.
5. Check that the C++ compiler, CMake, build tool, and debugger are detected.
6. Use bundled CMake and Ninja where available. Confirm the CMake version meets the project's minimum.

A toolchain is simply the compiler and supporting tools used to build the program. CLion checks these entries and reports missing tools. See the [CLion toolchain guide](https://www.jetbrains.com/help/clion/how-to-create-toolchain-in-clion.html).

### Create a local build profile

Open **Settings → Build, Execution, Deployment → CMake** and add a regular local profile:

| Setting | Value |
| --- | --- |
| Name | Local Debug |
| Enable profile | Checked |
| Build type | Debug |
| Toolchain | The working toolchain selected above |
| Generator | Ninja |
| Build directory | `cmake-build-local` |
| CMake options | `-DBUILD_TESTING=ON -DIR_DATASET_DIRECTORY:PATH=` |

The empty value after `IR_DATASET_DIRECTORY:PATH=` is intentional. It selects the bundled queries and judgments.

Disable inherited profiles you are not using, especially a preset that expects Unix Makefiles on Windows. Keep this local profile enabled, apply the settings, and reload the CMake project. Wait for configuration and dependency download to finish.

The included [CMakePresets.json](CMakePresets.json) uses Unix Makefiles. You can keep that preset file; the local Ninja profile avoids depending on it. See [CLion's CMake profile guide](https://www.jetbrains.com/help/clion/cmake-profile.html).

### Run the actual program

1. Select the **Local Debug** profile.
2. Choose **QueryProcessor** from the run configuration list.
3. Leave program arguments empty for your first run.
4. Keep the default **Build** step enabled, then click **Run**.
5. Read the results in the **Run** window.

If the application is missing from the list, open **Run → Edit Configurations**, add a **CMake Application**, and select the `QueryProcessor` target and executable. Use the project root as the working directory.

To use the graphical upload feature, select **UploadQueryProcessor** instead. It needs no program arguments.

Targets ending in `Tests` run automated checks. `ResourceSync` only verifies and copies input resources. Neither replaces running the actual query processor.

## 4. Configure and run with VS Code

### Install the extensions

In the Extensions panel, install Microsoft's:

- **C/C++**
- **CMake Tools**

VS Code alone does not install a C++ compiler. Complete the operating-system preparation first. The [official CMake Tools tutorial](https://code.visualstudio.com/docs/cpp/cmake-linux) explains how the compiler, extensions, and build tools work together.

### Replace machine-specific workspace settings

1. Choose **File → Open Folder** and open the extracted project root.
2. Open the Command Palette using **Command+Shift+P** on macOS, or **Ctrl+Shift+P** on Windows and Linux.
3. Choose **Preferences: Open Workspace Settings (JSON)**.
4. Replace the project's existing CMake settings with the following values. Keep unrelated settings if you have added any.

```json
{
  "cmake.cmakePath": "cmake",
  "cmake.ctestPath": "ctest",
  "cmake.useCMakePresets": "never",
  "cmake.configureOnOpen": false,
  "cmake.generator": "Ninja",
  "cmake.buildDirectory": "${workspaceFolder}/build/vscode-local",
  "cmake.configureSettings": {
    "CMAKE_BUILD_TYPE": "Debug",
    "BUILD_TESTING": "ON",
    "IR_DATASET_DIRECTORY": ""
  }
}
```

This replaces saved Mac-specific tool paths and avoids the Unix Makefiles preset. CMake and its test runner must be available on PATH. If they are not, fix PATH or use the actual executable paths from your own installation.

This example uses a local compiler kit instead of presets. The official [CMake settings reference](https://github.com/microsoft/vscode-cmake-tools/blob/main/docs/cmake-settings.md) and [preset guide](https://github.com/microsoft/vscode-cmake-tools/blob/main/docs/cmake-presets.md) describe these options.

### Configure, build, and launch

Use the Command Palette for the following steps:

1. Run **CMake: Scan for Kits** if the compiler is not listed.
2. Run **CMake: Select a Kit**.
3. Select Apple Clang on macOS, GCC or Clang on Linux, or the installed Visual Studio/MSVC kit on Windows.
4. Run **CMake: Select Variant** and choose **Debug**.
5. Run **CMake: Configure** and wait for it to finish.
6. Run **CMake: Build**. Build all targets if you also want to run the tests.
7. Open the CMake sidebar. Under **Project Status → Launch**, select **QueryProcessor**.
8. Click the play button beside **Launch** to run the program in the terminal.

Switch the launch target to **UploadQueryProcessor** when you want file and folder dialogs. The [CMake launch guide](https://github.com/microsoft/vscode-cmake-tools/blob/main/docs/debug-launch.md) explains the launch selector and play button.

Do not use **Run Code** or **Build Active File** for this project. Those actions can compile only the open source file and miss the other libraries. Also avoid the inherited **Configure query processor** task when following this guide; it explicitly selects the original preset.

You do not need to create a debug configuration just to run either application.

## 5. Confirm that the setup works

For the unchanged bundled dataset, the default run should load **5,368 documents**, process **four topics**, and compare **three query settings**.

Look for the final message beginning:

```text
Processed 4 topics in 3 modes
```

Then open [output/vsm_output.txt](output/vsm_output.txt). The bundled title run produces 2,557 ranking rows. The program prints the full output location, so there is no need to search the build folder.

Build the full project before running tests:

- **CLion:** Select **All Tests** in the run configuration list and click **Run**. Some versions label this configuration **All CTest**. If it is missing, reload CMake and check the [CTest setup guide](https://www.jetbrains.com/help/clion/ctest-support.html).
- **VS Code:** Open the **Testing** sidebar after building and run the tests discovered by CMake Tools. If discovery is still pending, reload the CMake configuration and check the CMake output panel.

A standalone copy normally registers **12 CTest entries**. Two additional compatibility tests appear only when an external reference project is explicitly configured. Seeing 12 instead of 14 does not mean the ZIP is incomplete.

The tests check scoring, parsing, output replacement, evaluation, and the upload workflow. The collection test writes its results under the active build directory instead of replacing your main results.

## 6. Fix common setup problems

| Problem | What to check |
| --- | --- |
| A tool path starts with another person's Mac folders | Replace workspace CMake paths or choose a fresh CLion toolchain. |
| CMake reports no C++ compiler | Install the compiler and select the correct kit or toolchain. Restart the editor after installation. |
| Ninja cannot be found | Install Ninja and add it to PATH, or select CLion's bundled Ninja. |
| Windows reports that Unix Makefiles are unavailable | Use the local Ninja setup above instead of the supplied preset. |
| A generator or source-directory mismatch appears | Select a new empty build directory and configure again. Do not reuse another machine's cache. |
| CMake cannot download portable-file-dialogs | Check internet access, proxy settings, and access to GitHub, then retry configuration. |
| A required resource is missing | Restore the complete bundled resources and confirm the dataset directory setting is empty. |
| The processor still refers to an old location after moving the project | Reconfigure and rebuild in the new location; executable defaults contain paths set during configuration. |
| Tests run, but no query demonstration appears | Select QueryProcessor, not a target ending in Tests. |
| No upload chooser appears on Linux | Run inside a graphical desktop and install the required dialog utility and `which`. |
| Uploaded queries cannot be evaluated | Check that their query IDs and document names match the selected judgment file. |
| A custom collection returns no matches | Check vocabulary and preprocessing; a one-document collection has zero IDF for every term. |
| The output is reported as locked | Finish other runs first. After a crash, inspect the lock directory named in the error before removing any stale lock. |

The project needs write access to its build, resource-copy, and output locations. Running from an extracted user folder is simpler than running from a protected system folder.

## 7. About the project

The engine searches a document collection using a vector space model. It applies raw term frequency multiplied by `log10(N/df)` to both document and query terms. Full vector lengths normalize the score into cosine similarity.

The default analysis compares title alone, title with description, and title with narrative. The narrative setting does not include the description. Results are ranked by decreasing cosine, with document names breaking exact ties.

Primary precision and recall use **all positive-score retrieved documents** in the default run. The first-ten precision and recall figures are extra checks of early ranking quality. Their console labels are P@10 and R@10. Average precision and its mean across queries provide further ranking information.

The console explains preprocessing, weights, normalization, rankings, evaluation, and comparisons. [ComparisonPresentation.cpp](src/presentation/ComparisonPresentation.cpp) groups the main measures separately from the first-ten measures.

A relevant document missing from the collection still counts in the recall denominator. The displayed recall ceiling explains why the available collection may not reach full recall.

## 8. Add-on: select your own files

Here, “upload” means choosing local files through desktop dialogs. Your documents are processed locally; they are not sent to an online retrieval service.

### Which files do you need?

| Your goal | What to select |
| --- | --- |
| Search the existing collection without evaluation | One query file |
| Search the existing collection and measure quality | A query file and matching relevance judgments |
| Search your own documents | A query file, plus a document folder or selected document files |
| Search your own documents and measure quality | The same inputs, plus matching relevance judgments |

You do not always need three files. A document folder may contain many files, while one structured TREC file may contain many documents.

### Follow the upload windows

1. Run **UploadQueryProcessor** from your editor.
2. Select a query file and confirm the preview.
3. Choose **Yes** to search the existing collection, or **No** to select your own documents.
4. For your own collection, select a document folder or choose individual document files. Folder selection includes supported files in subfolders.
5. Decide whether to provide relevance judgments. Without them, retrieval still works, but quality measures are unavailable.
6. Choose all supported query settings or select one setting.
7. Choose all positive matches or only the first ten results per query.
8. Decide whether to compare optional weighting schemes. Choose **No** for the standard baseline.
9. Choose whether to show the detailed console walkthrough.
10. Review the prepared inputs and confirm the run. After completion, you can open the output folder.

The upload flow uses dialogs, not typed file paths or command-line upload arguments. Cancelling before saving preserves the previous output.

### Supported input formats

**Queries:** A plain `.txt` file can contain one query per nonempty line:

```text
Antarctica exploration
journalist risks
```

These lines receive query IDs 1 and 2 and support title-only searches. To compare descriptions and narratives, use structured TREC topics. Each query must contain the fields required by the selected setting:

```text
<top>
<num> Number: 1
<title> Antarctica exploration
<desc> Description:
Scientific investigations in Antarctica.
<narr> Narrative:
Documents about Antarctic research expeditions are relevant.
</top>
```

Structured query files may use `.txt`, `.trec`, `.topics`, `.sgm`, or `.sgml`.

**Documents:** Plain `.txt` files each become one document. TREC documents use `<DOC>` records with unique `<DOCNO>` identifiers and can use `.txt`, `.trec`, `.sgm`, or `.sgml`. Extensionless TREC files are also accepted. PDF, Word, image, and ZIP files are not supported document inputs; renaming their extensions does not convert them.

Keep queries, judgments, and the stopword file outside a selected document folder. Use at least two documents with different vocabulary for a meaningful custom example. One structured file containing several documents also works.

**Judgments:** Each line contains a query ID, iteration number, document name, and binary relevance label:

```text
1 0 article_a.txt 1
1 0 article_b.txt 0
```

Here, 1 means relevant and 0 means not relevant. For individually selected text files, document names are filenames. Folder uploads use relative paths, and TREC uploads retain their DOCNO values. Spaces and other reserved filename characters are encoded; use the document identifiers shown in the preview or results.

Judgments must match the actual query meaning as well as its ID. Renumbering unrelated queries to match existing judgments does not produce a valid evaluation.

The upload checks reject malformed records, duplicate document identifiers, binary content, and oversized inputs. Main limits are 8 MiB for a query file, 64 MiB per document input file, 256 MiB for the collection, and 4,096 selected document files. An individual document record is limited to 8 MiB. Uploaded collections are indexed in memory for the run; they do not replace the bundled index.

### Try the upload feature with the bundled data

Select [resources/queries/topics.txt](resources/queries/topics.txt), choose the existing collection, and provide [resources/queries/main.qrels](resources/queries/main.qrels). Select all query settings, all positive matches, and no weighting experiments.

This uses the same inputs as the default processor. Rankings and quality measures should match; timing measurements can differ.

## 9. Read the output and adjust a demonstration

All managed reports are text files under the project-root [output](output/) folder:

| File | Contents |
| --- | --- |
| [vsm_output.txt](output/vsm_output.txt) | Main ranking; title results when all settings run |
| [title_results.txt](output/title_results.txt) | Title-only ranking |
| [title_description_results.txt](output/title_description_results.txt) | Title and description ranking |
| [title_narrative_results.txt](output/title_narrative_results.txt) | Title and narrative ranking |
| [evaluation.txt](output/evaluation.txt) | Per-query measures when evaluation is enabled |
| [comparison.txt](output/comparison.txt) | Average measures across queries |
| [analysis_summary.txt](output/analysis_summary.txt) | Inputs, methods, settings, coverage, and findings |
| [query_performance.txt](output/query_performance.txt) | Timings and retrieval work counts |

Optional weighting experiments also create `weighting_comparison.txt`. Only the selected settings and enabled reports are retained.

Ranking rows contain four TAB-separated columns:

```text
TOPIC    DOCUMENT    UNIQUE#    COSINE_VALUE
```

This is a layout guide, not an extra header in the ranking files. UNIQUE# starts at 1 for each topic. The last column contains the true cosine score.

Existing managed outputs are emptied before new content is written, never appended. Unused managed reports are removed after saving. Copy results elsewhere before another run if you want to keep them. A failure after clearing cannot restore the previous contents.

For the default processor, optional program arguments include:

| Goal | Program arguments |
| --- | --- |
| Explain every query automatically | `--presentation auto --detail-topic all` |
| Pause between explanation steps | `--presentation step --detail-topic all` |
| Show a compact summary | `--presentation off` |
| Run only title and description | `--mode title-description` |
| Save and evaluate only the first ten matches | `--top-k 10 --cutoff 10` |
| Compare alternative weighting schemes | `--compare-weighting` |

In CLion, enter these under **Run → Edit Configurations → Program arguments** for QueryProcessor. In VS Code, add an `args` array inside `cmake.debugConfig` in workspace settings:

```json
"cmake.debugConfig": {
  "args": ["--presentation", "step", "--detail-topic", "all"]
}
```

Add this property inside the existing settings object; it is not a separate complete JSON file. If `cmake.debugConfig` already exists, add or replace only its `args` property. Select QueryProcessor and use the CMake Launch play button. Clear the array when returning to a normal run. CMake Tools also uses these arguments for launching without debugging, as recorded in its [official changelog](https://github.com/microsoft/vscode-cmake-tools/blob/main/CHANGELOG.md).

In paused mode, press Enter to continue or type `q` to cancel before saving. These arguments belong to QueryProcessor; UploadQueryProcessor gets its choices from dialogs.

A positive result limit must be at least as large as the supplementary evaluation cutoff. For example, use `--top-k 5 --cutoff 5`, not a five-result limit with the default ten-result cutoff.
