# IR Engine Query Retrieval and Performance Analysis

I developed this project to retrieve ranked documents and explain how different query settings affect the results. I completed the default query processor, the graphical file-selection workflow, and the evaluation reports. In this README, I describe how I configure the project, what I built, and what the recorded results show.

## 1. How I prepare the project

I wrote these instructions for a computer with CLion or Visual Studio Code already installed. I use the setup path that matches the editor and operating system. My project runs as a desktop program; the MacBook setup uses **macOS**, not iOS.

1. I extract the whole ZIP into a folder I can write to.
2. I open the extracted folder containing [CMakeLists.txt](CMakeLists.txt), not the ZIP itself or only one source file.
3. I keep [app](app/), [src](src/), [tests](tests/), and [resources](resources/) together.
4. I use a fresh build directory on my computer. I do not reuse compiled programs or CMake caches shipped from another computer.
5. I keep an internet connection during the first configuration. CMake downloads the pinned native file-dialog dependency, including when I only intend to run the default processor.

I included the following inputs so the default analysis can run from the extracted project:

| Location | Purpose |
| --- | --- |
| [resources/index](resources/index/) | Document dictionary, term dictionary, forward index, and inverted index |
| [resources/queries/topics.txt](resources/queries/topics.txt) | Default queries |
| [resources/queries/main.qrels](resources/queries/main.qrels) | Relevance judgments for evaluation |
| [resources/text/stoplist.txt](resources/text/stoplist.txt) | Words removed before stemming |

I made the bundled project independent of a separate Project 2 directory or external Proj3 folder.

I use the settings below to select the bundled data. Without that setting, CMake may detect a Proj3 folder under the home Downloads directory and use its query and judgment files. The bundled document index remains unchanged.

I keep build settings local to each computer. If an inherited `.idea` folder contains old CLion paths, I move it aside before opening the project. For VS Code, I replace machine-specific CMake entries with the workspace settings below.

## 2. Tools I use for each operating system

I built the project with **C++17** and require **CMake 3.21 or newer**. I use Ninja for the local build configurations described below. The application does not depend on Python, Java, or a database.

### macOS

On macOS, I use Apple's Command Line Tools for the compiler and system development tools. If they are missing, I open Terminal and run:

```sh
xcode-select --install
```

I finish the installation before reopening the editor. I follow [Apple's installation guide](https://developer.apple.com/documentation/xcode/installing-the-command-line-tools).

- **CLion:** I select the System toolchain with Apple Clang, bundled CMake, and bundled Ninja.
- **VS Code:** I install CMake and Ninja separately and make both available on PATH.

For the Homebrew setup, I install the VS Code build tools with:

```sh
brew install cmake ninja
```

If Homebrew is missing, I follow the [Homebrew installation instructions](https://brew.sh/) first. I use the packages listed in the [CMake formula](https://formulae.brew.sh/formula/cmake) and [Ninja formula](https://formulae.brew.sh/formula/ninja).

I choose tools that match the Mac's processor instead of copying compiler paths between Apple Silicon and Intel machines.

### Windows

For **CLion on Windows**, I provide a setup path using bundled MinGW, CMake, and Ninja where available. This does not require a separate Visual Studio installation. I based this path on [CLion's Windows setup guide](https://www.jetbrains.com/help/clion/quick-tutorial-on-configuring-clion-on-windows.html).

For **VS Code on Windows**, I use the following configuration steps:

1. I install Visual Studio Build Tools from Microsoft's official installer.
2. I select **Desktop development with C++**, including the MSVC compiler and a Windows SDK.
3. I install a stable [CMake release](https://cmake.org/download/) of at least version 3.21. I enable its installer option to add CMake to PATH.
4. I download the matching Windows binary from the official [Ninja releases](https://github.com/ninja-build/ninja/releases).
5. I extract Ninja into a permanent folder, such as `C:\Tools\Ninja`, and add that folder to my user PATH.
6. I close existing VS Code windows. I open the matching **Developer Command Prompt for Visual Studio**, navigate to the extracted project folder, and enter `code .`.
7. If the `code` command is unavailable, I enable the VS Code installer's PATH option and reopen the developer prompt.

I match the compiler environment to the Windows processor, using x64 tools for a typical x64 computer. For Windows on ARM, I select the matching toolchain. I use Microsoft's [MSVC setup guide](https://code.visualstudio.com/docs/cpp/config-msvc) for the compiler workload and developer environment.

I recommend a local Windows toolchain for the native file dialogs. WSL uses a separate Linux environment and needs working Linux desktop support for uploads.

### Linux

For Linux, I include a package-manager setup using a C++ compiler and the required build tools. On Ubuntu or Debian, the installation commands are:

```sh
sudo apt update
sudo apt install build-essential cmake ninja-build gdb
```

I include these packages for graphical file selection and opening the output folder:

```sh
sudo apt install zenity xdg-utils debianutils
```

I select CMake 3.21 or newer, using the [official CMake downloads](https://cmake.org/download/) when the distribution package is older.

For other distributions, I use equivalent GCC or Clang, CMake, Ninja, and desktop packages. I designed the Linux upload checks to require a graphical session, the `which` utility, and a supported dialog service. The supported services are Zenity, KDialog, MateDialog, and Qarma.

I kept the default processor usable without a desktop. The upload chooser requires desktop access, which I check in [DesktopEnvironment.cpp](src/upload/DesktopEnvironment.cpp). My recorded local runs were on macOS; the Windows and Linux sections provide setup instructions rather than separate platform test results.

## 3. How I configure and run the project in CLion

### Set the toolchain

1. I open CLion and choose **Open**.
2. I select the extracted project root.
3. I open **Settings → Build, Execution, Deployment → Toolchains**.
4. I select **System** on macOS or Linux, or **MinGW** on Windows when using CLion's bundled compiler.
5. I check that the C++ compiler, CMake, build tool, and debugger are detected.
6. I use bundled CMake and Ninja where available. I confirm that the CMake version meets the project's minimum.

I use the toolchain settings to select the compiler and supporting build tools. CLion checks whether they are available. I follow the [CLion toolchain guide](https://www.jetbrains.com/help/clion/how-to-create-toolchain-in-clion.html) for these settings.

### Create a local build profile

I open **Settings → Build, Execution, Deployment → CMake** and add this local profile:

| Setting | Value |
| --- | --- |
| Name | Local Debug |
| Enable profile | Checked |
| Build type | Debug |
| Toolchain | The working toolchain selected above |
| Generator | Ninja |
| Build directory | `cmake-build-local` |
| CMake options | `-DBUILD_TESTING=ON -DIR_DATASET_DIRECTORY:PATH=` |

I leave the value after `IR_DATASET_DIRECTORY:PATH=` empty to select the bundled queries and judgments.

I enable this local profile and disable unused inherited profiles. I then apply the settings, reload the CMake project, and wait for configuration and dependency download to finish.

I included a Unix Makefiles preset in [CMakePresets.json](CMakePresets.json). For the setup documented here, I use the local Ninja profile instead, without removing the preset file. I follow [CLion's CMake profile guide](https://www.jetbrains.com/help/clion/cmake-profile.html) when selecting the active profile.

### Run the actual program

1. I select the **Local Debug** profile.
2. I choose **QueryProcessor** from the run configuration list.
3. I leave program arguments empty for my first run.
4. I keep the default **Build** step enabled, then click **Run**.
5. I read the results in the **Run** window.

When adding the run configuration manually, I open **Run → Edit Configurations**, add a **CMake Application**, and select the `QueryProcessor` target and executable. I use the project root as the working directory.

I select **UploadQueryProcessor** when I want graphical file selection. I designed this executable to run without program arguments.

I separated the application targets from the supporting tools. Targets ending in `Tests` run checks, while `ResourceSync` verifies and copies inputs. I select one of the two query processors to run an analysis.

## 4. How I configure and run the project in VS Code

### Install the extensions

In the Extensions panel, I install Microsoft's:

- **C/C++**
- **CMake Tools**

I install the operating-system build tools before configuring VS Code because the editor does not include a compiler. I use the [official CMake Tools tutorial](https://code.visualstudio.com/docs/cpp/cmake-linux) as the reference for this workflow.

### Replace machine-specific workspace settings

1. I choose **File → Open Folder** and open the extracted project root.
2. I open the Command Palette using **Command+Shift+P** on macOS, or **Ctrl+Shift+P** on Windows and Linux.
3. I choose **Preferences: Open Workspace Settings (JSON)**.
4. I replace the project's existing CMake settings with the following values. I keep unrelated settings if I have added any.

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

I use these settings to replace saved Mac-specific tool paths and avoid the Unix Makefiles preset. I make CMake and its test runner available on PATH, or enter their actual local executable paths.

I select a local compiler kit rather than a preset for this setup. I follow the official [CMake settings reference](https://github.com/microsoft/vscode-cmake-tools/blob/main/docs/cmake-settings.md) and [preset guide](https://github.com/microsoft/vscode-cmake-tools/blob/main/docs/cmake-presets.md) for these options.

### Configure, build, and launch

I use the Command Palette and CMake sidebar in this order:

1. I run **CMake: Scan for Kits** if the compiler is not listed.
2. I run **CMake: Select a Kit**.
3. I select Apple Clang on macOS, GCC or Clang on Linux, or the installed Visual Studio/MSVC kit on Windows.
4. I run **CMake: Select Variant** and choose **Debug**.
5. I run **CMake: Configure** and wait for it to finish.
6. I run **CMake: Build**. I build all targets if I also want to run the tests.
7. I open the CMake sidebar. Under **Project Status → Launch**, I select **QueryProcessor**.
8. I click the play button beside **Launch** to run the program in the terminal.

I switch the launch target to **UploadQueryProcessor** when I want file and folder dialogs. I use the launch selector described in the [CMake launch guide](https://github.com/microsoft/vscode-cmake-tools/blob/main/docs/debug-launch.md).

I build through CMake rather than **Run Code** or **Build Active File**, so the full project and its libraries are included. I also use **CMake: Configure** instead of the inherited **Configure query processor** task, which selects the original preset.

I can launch either application through CMake without creating a separate debug configuration.

## 5. What I built and achieved

I completed a C++ information retrieval engine that ranks documents using a vector space model. I applied raw term frequency multiplied by `log10(N/df)` to both document and query terms. I used full vector lengths to calculate true cosine scores between zero and one.

I implemented three query settings: title alone, title with description, and title with narrative. I kept the description out of the narrative setting so the comparison reflects the intended query fields. I ranked documents by decreasing cosine and used document names to resolve exact ties.

I separated input handling, text processing, indexing, retrieval, evaluation, and output into reusable components. I reused the same analysis process in both executables, so selecting local files does not introduce a different scoring method.

For my recorded default run, I processed **5,368 documents**, **32,645 indexed terms**, and **four topics** across all three settings. I saved **2,557 title ranking rows**, **7,625 title-and-description rows**, and **12,030 title-and-narrative rows**.

I evaluated primary precision and recall using **all retrieved documents with positive cosine scores**. I also included precision and recall for the first ten results as separate measures, labeled P@10 and R@10 in the console. I calculated average precision for each query and its mean across queries to show how relevant documents were ranked.

My recorded results in [comparison.txt](output/comparison.txt) were:

| Query setting | Mean precision | Mean recall | Mean average precision |
| --- | ---: | ---: | ---: |
| Title only | 1.810% | 19.083% | 10.714% |
| Title and description | 0.234% | 22.219% | 12.178% |
| Title and narrative | 0.190% | 24.492% | 14.757% |

I found that title-only queries gave the highest full-list precision, while title-and-narrative queries gave the highest mean recall and mean average precision. These results show that longer queries can find more relevant documents while also returning many unrelated matches. I treat these findings as results for this collection and these four topics, not as a rule for every dataset.

I kept missing relevant documents in the recall denominator and displayed the collection's recall ceiling separately. This makes the limits of the available collection visible without changing the original judgments.

I added a console walkthrough covering preprocessing, weights, normalization, rankings, and evaluation. In [ComparisonPresentation.cpp](src/presentation/ComparisonPresentation.cpp), I separated the main comparison from the first-ten measures and timing results. The completed project produces both a readable demonstration and saved text reports for reviewing the analysis.

## 6. File upload feature I added

I added a separate upload executable so the engine can analyze selected local files instead of only the default inputs. I use native file and folder dialogs for selection. Processing stays on the computer; I do not send the selected documents to an online retrieval service.

### Inputs I support

| Analysis goal | Required selection |
| --- | --- |
| Search the existing collection without evaluation | One query file |
| Search the existing collection and measure quality | A query file and matching relevance judgments |
| Search a custom collection | A query file, plus a document folder or selected document files |
| Search a custom collection and measure quality | The same inputs, plus matching relevance judgments |

I made the document source and relevance judgments separate choices, so an analysis does not always require three files. A selected folder may hold many files, while one structured TREC file may contain many documents.

### How I run an upload analysis

1. I run **UploadQueryProcessor** from my editor.
2. I select a query file and confirm the preview.
3. I choose **Yes** to search the existing collection, or **No** to select my own documents.
4. For my own collection, I select a document folder or choose individual document files. Folder selection includes supported files in subfolders.
5. I decide whether to provide relevance judgments. Without them, retrieval still works, but quality measures are unavailable.
6. I choose all supported query settings or select one setting.
7. I choose all positive matches or only the first ten results per query.
8. I decide whether to compare optional weighting schemes. I choose **No** for the standard baseline.
9. I choose whether to show the detailed console walkthrough.
10. I review the prepared inputs and confirm the run. After completion, I can open the output folder.

I kept the upload process in dialogs rather than requiring typed file paths or command-line upload arguments. I also preserved existing output when selection is cancelled before saving.

### Supported input formats

**Queries:** I support plain `.txt` files with one query per nonempty line:

```text
Antarctica exploration
journalist risks
```

I assign IDs 1 and 2 to these lines and treat them as title-only queries. For comparisons that include descriptions and narratives, I support structured TREC topics such as:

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

I accept structured query files with `.txt`, `.trec`, `.topics`, `.sgm`, or `.sgml` extensions. I offer an expanded query setting only when every selected query contains its required fields.

**Documents:** I treat each plain `.txt` file as one document. I also support TREC `<DOC>` records with unique `<DOCNO>` identifiers in `.txt`, `.trec`, `.sgm`, `.sgml`, and extensionless files. I did not include PDF, Word, image, or ZIP parsing; changing an extension does not convert those formats into supported text.

I keep query, judgment, and stopword files outside the selected document folder. For a useful custom example, I use at least two documents with different vocabulary. A one-document collection gives zero IDF for every term; one structured file containing several documents avoids that limitation.

**Judgments:** I read four fields on each line: query ID, iteration number, document name, and binary relevance label:

```text
1 0 article_a.txt 1
1 0 article_b.txt 0
```

I use 1 for relevant and 0 for not relevant. I identify individually selected text files by filename, folder documents by relative path, and TREC records by DOCNO. I encode spaces and reserved filename characters, so judgment names must match the identifiers shown in the preview or results.

I use judgments that match both the query meaning and its ID. Changing an unrelated query's number to match an existing judgment file would not give a valid quality measure.

I added checks for malformed records, duplicate document identifiers, binary content, and oversized inputs. I set limits of 8 MiB for a query file, 64 MiB per document input file, 256 MiB per collection, and 4,096 selected document files. I limit each document record to 8 MiB and build uploaded indexes in memory without replacing the bundled index.

### How I reuse the bundled data through upload

I select [resources/queries/topics.txt](resources/queries/topics.txt), choose the existing collection, and provide [resources/queries/main.qrels](resources/queries/main.qrels). I select all query settings, all positive matches, and no weighting experiments.

This lets me run the same inputs through either executable. With the same settings, the rankings and quality measures match, while timing measurements can differ.

## 7. Outputs and demonstration options I included

I save all managed reports as text files under the project-root [output](output/) folder:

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

I save optional weighting experiments in `weighting_comparison.txt`. I retain only the ranking settings and reports used in the current analysis.

I write each ranking row using four TAB-separated columns:

```text
TOPIC    DOCUMENT    UNIQUE#    COSINE_VALUE
```

I use this layout without adding a header to the ranking files. I restart UNIQUE# at 1 for each topic and place the true cosine score in the final column.

I empty existing managed outputs before writing new results, rather than appending to an earlier run. I remove unused managed reports after saving. When I want to keep an earlier result, I copy it elsewhere before running another analysis because a failure after clearing cannot restore its contents.

I added these optional program arguments to control the default processor's demonstration:

| Goal | Program arguments |
| --- | --- |
| Explain every query automatically | `--presentation auto --detail-topic all` |
| Pause between explanation steps | `--presentation step --detail-topic all` |
| Show a compact summary | `--presentation off` |
| Run only title and description | `--mode title-description` |
| Save and evaluate only the first ten matches | `--top-k 10 --cutoff 10` |
| Compare alternative weighting schemes | `--compare-weighting` |

In CLion, I enter these under **Run → Edit Configurations → Program arguments** for QueryProcessor. In VS Code, I add an `args` array inside `cmake.debugConfig` in workspace settings:

```json
"cmake.debugConfig": {
  "args": ["--presentation", "step", "--detail-topic", "all"]
}
```

I place this property inside the existing settings object, not in a separate JSON file. If `cmake.debugConfig` already exists, I update only its `args` property. I select QueryProcessor, use the CMake Launch play button, and clear the argument array when returning to a normal run. CMake Tools also uses these arguments without debugging, as recorded in its [official changelog](https://github.com/microsoft/vscode-cmake-tools/blob/main/CHANGELOG.md).

In paused mode, I press Enter to continue or type `q` to cancel before saving. I use these arguments with QueryProcessor; UploadQueryProcessor takes its choices from dialogs.

I require a positive result limit to be at least as large as the supplementary evaluation cutoff. For five saved results, I use `--top-k 5 --cutoff 5` instead of keeping the default ten-result cutoff.
