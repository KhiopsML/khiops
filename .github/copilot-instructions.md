# Khiops Workspace Instructions

## Project Overview

**Khiops** is an AutoML suite for supervised and unsupervised learning with data preparation, feature engineering, and scoring capabilities. It's a multi-platform C++ core with Python distribution (wheels, pip, conda) and native installers (Windows, Linux, macOS). Key features include:
- **MODL**: Minimum Description Length-based model selection for decision trees and Naive Bayes classifiers
- **Feature Selection**: Automatic selection of relevant features for modeling
- **Discretization**: Optimal binning of continuous variables

- **License**: BSD-3-Clause-Clear
- **Website**: https://khiops.org
- **Source**: https://github.com/KhiopsML/khiops

## 🔐 Mandatory Pre-Editing Protocol

**BEFORE editing ANY file in this workspace**, the agent MUST follow this protocol:

### Step 1: Identify the File Type
- Determine the file extension: `.cpp`, `.h`, `CMakeLists.txt`, `*.py`, etc.

### Step 2: Load Applicable Instructions
Check the `.github/instructions/` directory for matching instruction files:
- **`.cpp` or `.h` files** → Use the `KhiopsC++` workflow in [`.github/agents/AGENTS.md`](agents/AGENTS.md) or load [`.github/instructions/cpp-changes.instructions.md`](instructions/cpp-changes.instructions.md)
- **`CMakeLists.txt` files** → Load [`.github/instructions/cmake-changes.instructions.md`](instructions/cmake-changes.instructions.md)
- **`test/LearningTestTool/` files or LearningTest datasets, scenarios, dictionaries, and references (including external checkouts)** → Load [`.github/instructions/learning-test-tool.instructions.md`](instructions/learning-test-tool.instructions.md)
- **`.github/workflows/` or `.github/actions/` files** → Load [`.github/instructions/ci-workflows.instructions.md`](instructions/ci-workflows.instructions.md)
- **UI-related files** → Load [`.github/instructions/ui-changes.instructions.md`](instructions/ui-changes.instructions.md)
- **Python wheel files** → Load [`.github/instructions/python-wheel.instructions.md`](instructions/python-wheel.instructions.md)

### Step 3: Review Rules
- Read the full applicable instruction file
- Apply all rules BEFORE writing any code
- Flag violations and fix them proactively

### Step 4: Edit & Format
- Apply all applicable coding guidelines to any code you create or modify.
- Format changed files using the applicable formatter (see Pre-commit Hooks below).
- Before completing the task, review the final changes for compliance, including rules not enforced by automated tools.

### Step 5: Validation
- Documentation-only changes need no build or tests unless documentation tests exist.
- For code changes, build affected targets and run focused tests. Broaden validation for cross-module or high-risk changes.
- Before pushing, run `scripts/check-encoding.py` and `scripts/check-obsolete-copyright.py` on changed files and ensure pre-commit hooks pass.

---

**This protocol is non-negotiable. Pre-commit hooks will reject code that violates these conventions.**

## Clarify Conflicting Requirements

If the user's stated requirement conflicts with a linked issue or document, explain the discrepancy and ask which source to follow before changing behavior.

When simplifying or refactoring, preserve behavior, including boundary cases. If an unrelated behavior change appears necessary, explain it and ask before making it.

When assessing whether a feature is unused, distinguish code references, tests, documentation and possible external usage. Report the scope and limits of the search; absence of local usage does not establish external compatibility.

## Interaction and Design Decisions

- Treat requests for opinions or recommendations as analysis-only unless implementation is explicitly requested.
- Respect the requested scope and exclusions; do not modify unrelated files, test sets, or external checkouts unless explicitly requested.
- When asked to cancel a change, revert only that change and preserve earlier work.
- Before changing a method contract, inspect its callers and preserve valid existing use cases.
- Prioritize long-term human maintainability; making the change work or minimizing lines of code is not sufficient by itself.
- Favor cohesive modules and clear service semantics and contracts.
- Choose reuse or duplication based on shared semantics, invariants, and change patterns—not code volume alone. Avoid abstractions that obscure distinct concepts.
- For non-trivial design choices, inspect the existing design, consider alternatives, and explain significant tradeoffs.
- Before introducing a special-case method or flag, check whether the behavior belongs in an existing abstraction. For cross-layer changes, examine where related responsibilities already live and propose a consistent contract across those layers.
- Before finishing, review the final diff for scope, coupling, contract enforcement, logical grouping, and stale or redundant comments—not just build/test success. Report changed files and validation performed, including tests not run.

## Specialized Workflows

- **Debugging failing LearningTest non-regression tests**: load skill
  [`.github/skills/khiops-learningtest-debugging.md`](skills/khiops-learningtest-debugging.md) whenever the user
  points to a `LearningTest` checkout and reports failing tests (e.g. via `kht_test`/`kht_apply`). It encodes the
  run → collect errors → inspect `comparisonResults.log` → diff vs `results.ref*` → fix loop so no clarifying
  questions are needed to get started.

## Repository Structure

```
src/
  ├─ Learning/        # ML algorithms, MODL, SNBPredictor, DTForest, data prep
  ├─ Norm/            # Core numerical algorithms, base functionality
  └─ Parallel/        # MPI-based parallelization
test/
  ├─ UnitTests/       # CTest unit tests (norm_test, parallel_test, etc.)
  ├─ LearningTest/    # Integration/standard tests
  ├─ LearningTestTool/ # Python test infrastructure for non-regression tests
  └─ MemoryStatsVisualizer/
scripts/              # Python and CMake helpers, copyright/encoding checks
packaging/            # Conda, Linux RPM/Debian, Windows NSIS configs
```

## Core Development Conventions

### C++ Code Guidelines

The authoritative [C++ coding guidelines](../doc/development//coding-guidelines.md) cover style, naming, class structure, and language restrictions. C++ task workflow and validation are in [`.github/instructions/cpp-changes.instructions.md`](instructions/cpp-changes.instructions.md).

### Pre-commit Hooks

All commits must pass `.pre-commit-config.yaml`:

- **C++/Java**: `clang-format` (strict)
- **Python**: `black` (3.9+)
- **CMake**: `cmake-format`
- **JSON**: Auto-format (except test data)
- **Custom Checks**: Copyright year verification, UTF-8 encoding

### Naming Conventions

- **Learning module**: `KW*` prefix (e.g., `KWData`, `KWUtils`, `KWKhiopsVersion`)
  - `KD*`: Domain knowledge / feature construction (`KDDomainKnowledge/`)
  - `KNI*`: Khiops Native Interface (`KhiopsNativeInterface/`, `KNITransfer/`)
  - `MH*`: Histogram models (`MHHistograms/`, `genum/`, `khisto/`)
  - `SNB*`: Selective Naive Bayes predictor (`SNBPredictor/`)
  - `DT*`: Decision trees and random forests (`DTForest/`)
  - `CC*`: Coclustering (`MODL_Coclustering/`)
  - `KI*`: Model interpretation / Shapley values (`KIInterpretation/`)
- **Parallel module**: `PL*` prefix (e.g., `PLParallelTask`)
- **Norm module**: Core/base prefixes
- **Tests**: Separate implementation per module (`UnitTests/`, `StandardTests/`)

### Version Management

Version is defined by `KHIOPS_VERSION` in `src/Learning/KWUtils/KWKhiopsVersion.h`.

Python wheel version is automatically extracted from this via scikit-build-core metadata provider (in `packaging/pip/pyproject-khiops.toml` and `pyproject-kni.toml`).

## Common Development Workflows

### Adding a Feature

1. **Branch from** `main` (or active feature branch)
2. **Code** in appropriate module (`src/Learning`, `src/Norm`, or `src/Parallel`)
3. **Validate** the affected behavior following Step 5 above.
4. **Format** changed files using the configured pre-commit hooks.
5. **Push & PR**: Ensure pre-commit checks pass before pushing

### Debugging C++ Code

- Use CMake preset with `Debug` build type: `cmake --preset macos-clang-debug`
- Executables in `build/<preset>/bin/`
- Use native debuggers (lldb on macOS, gdb on Linux)
- Set breakpoints in `GlobalExit()` (`src/Norm/base/Standard.cpp`) to catch assertion failures and memory leaks — it is the only call to `exit` in the codebase

### Cross-Platform Considerations

- **Windows**: Uses MSVC, MS-MPI (standalone installer) or Intel MPI `impi-rt` (pip wheels), NSIS installer
- **macOS**: Both Intel and Apple Silicon (ARM64) supported
- **Linux**: x86_64 and ARM64 support, RPM/Debian packages
- Always test platform-specific paths in `packaging/` directory

## Important Patterns & Pitfalls

### ✅ DO

- Use `**/*.cpp` and `**/*.h` glob patterns for C++ code changes
- Check GitHub Actions workflows in `.github/workflows/`
- Use CMake presets for consistent configuration across platforms
- Respect pre-commit formatting — don't override clang-format

### ❌ DON'T

- Modify version in `CMakeLists.txt` (use `KWKhiopsVersion.h` only)
- Assume MPI availability (some distributions exclude it; mark as optional)
- Add Python dependencies to `pyproject.toml` without team review (wheel is C++-only)
- Commit unformatted code (pre-commit will block it)
- Mix platform-specific code without guards (`#ifdef _WIN32`, etc.)

## GitHub Actions CI/CD

CI workflow details are maintained in [`.github/instructions/ci-workflows.instructions.md`](.github/instructions/ci-workflows.instructions.md).

Quick trigger conventions:
- **Automatic on PR**: run test/packaging checks when relevant files change
- **Automatic on tag push**: build release packaging artifacts
- **Manual (`workflow_dispatch`)**: heavy/specialized jobs (e.g., macOS packaging, conda tests, container builds)

## Module Reference

| Module | Language | Purpose |
|--------|----------|---------|
| **src/Learning** | C++ | MODL, decision trees, Naive Bayes, feature selection, discretization |
| **src/Norm** | C++ | Numerical algorithms, base data structures, memory allocator, assertions (`require`/`ensure`/`assert`), error management, GUI launcher |
| **src/Parallel** | C++ | MPI task distribution, resource management |
| **test/UnitTests** | C++ | Isolated component tests (norm_test, parallel_test) |
| **test/LearningTest** | JSON and other textual formats| 800+ non-regression scenarios (Khiops, Coclustering, KNITransfer). Managed by `test/LearningTestTool/` |
| **test/LearningTestTool** | Python | Test infrastructure for non-regression tests (comparison engine, result context management, timeout handling) |
| **packaging/** | CMake, YAML, Python | Distribution configs, Conda, Docker, installers |


## Building Khiops

See the [development environment setup page](../doc/development/setting-up-dev-environment.md) before executing any of these steps.
For a concise build walkthrough, see [Building Khiops](../doc/development/building-khiops.md).

### Prerequisites

- **CMake** ≥ 3.22
- **Ninja** (default generator, required)
- **MPI**: OpenMPI/MPICH (Linux/macOS) or MS-MPI (Windows standalone) / Intel MPI `impi-rt` (Windows pip)
- **Python** ≥ 3.9 (for wheel builds)

### Build System

Built with **CMake** and **Ninja**. Python wheels use **scikit-build-core** (configs in `packaging/pip/`). Native packages (RPM, Debian) are generated with **CPack**.

### CMake Presets

Khiops uses CMake presets for standard build configurations on each platform:

| Platform | Debug Preset | Release Preset |
|----------|-------------|----------------|
| **Windows** | `windows-msvc-debug` | `windows-msvc-release` |
| **Linux** | `linux-gcc-debug` | `linux-gcc-release` |
| **macOS** | `macos-clang-debug` | `macos-clang-release` |

```bash
# List available presets
cmake --list-presets

# Configure + build (example: macOS release)
cmake --preset macos-clang-release
cmake --build --preset macos-clang-release
```

### Quick Build from Scratch

```bash
cd khiops
# Configure project and override default CMake options if needed (e.g., -DTESTING=OFF, -DMPI=OFF)
cmake --fresh -S . -B build -D TESTING=OFF -D CMAKE_BUILD_TYPE=Release
cmake --build build/ --parallel
```

### Custom CMake Options

| Option | Default | Purpose |
|--------|---------|---------|
| `MPI` | ON | MPI support |
| `TESTING` | OFF | Build and run unit tests with googletest |
| `BUILD_LEX_YACC` | OFF | Rebuild JSON and Khiops Dictionary parsers (requires Flex/Bison) |
| `BUILD_JARS` | ON | Build JARs for the Khiops Desktop GUI |
| `C11` | ON | Use C++11 standard |
| `GENERATE_VIEWS` | OFF | Regenerate GUI C++ files from `.dd` files |

Presets can be modified via:
- `CMakePresets.json`: shared file committed to the repo (for common/temporary settings)
- `CMakeUserPresets.json`: user-specific file, not committed

### Packaging (CPack and Python Wheels)

Detailed packaging guidance is maintained in dedicated instruction files:
- Python wheels (`khiops-core`, `khiops-kni`), `pyproject.toml`, and pip/conda distribution rules: [`.github/instructions/python-wheel.instructions.md`](.github/instructions/python-wheel.instructions.md)
- CPack packaging (DEB, RPM, NSIS, archives), `packaging/install.cmake`, and `packaging/packaging.cmake`: [`.github/instructions/cmake-changes.instructions.md`](.github/instructions/cmake-changes.instructions.md)

Use these instruction files as the source of truth for packaging changes.

### Running Tests

Use LearningTest for non-regression coverage; do not add unit tests unless requested. Existing unit tests may still be run when relevant.

```bash
# Unit tests with CTest (requires -DTESTING=ON)
ctest --preset <preset-name>
ctest --preset macos-clang-debug -j<N>   # Parallel execution

# Test executables
./build/<preset>/bin/norm_test
./build/<preset>/bin/parallel_test
./build/<preset>/bin/learning_test
```

### Non-regression Tests (kht_test)

The LearningTest suite lives in a separate repository, cloned locally alongside this one (e.g. `../LearningTest/`). Tests are run with `kht_test` from `test/LearningTestTool/py/`:

```bash
# Syntax: kht_test <source_dir> <binaries> [-p N] [-f family]
#   source_dir : any level of the LearningTest tree (home/tool/suite/test dir)
#   binaries   : r (release), d (debug), or check (compare only, no re-run)
#   -p N       : number of MPI processes (default: 1)
#   -f family  : basic | full (default) | complete

# Run a specific crash test with 4 processes, release binary
python test/LearningTestTool/py/kht_test.py ../LearningTest/TestKhiops/CrashTests/trainclassifier_KWDatabaseSlicerTask r -p 4

# Re-compare results only (after manual inspection or binary rebuild)
python test/LearningTestTool/py/kht_test.py ../LearningTest/TestKhiops/CrashTests check -f full -p 4

# Run all standard Khiops tests
python test/LearningTestTool/py/kht_test.py ../LearningTest/TestKhiops r -p 4
```

The `comparisonResults.log` in each test dir records the comparison outcome. Use `kht_apply errors` to list all failing tests across a suite.

## Debugging and Testing

For debugging and testing, see the [Debugging and Testing guide](../doc/development/debugging-and-testing.md) and the testing guidance above. C++-specific assertions and validation practices are in [`.github/instructions/cpp-changes.instructions.md`](instructions/cpp-changes.instructions.md).

## User Interface Development

Detailed UI guidelines (MVC pattern, `.dd` files, `genere`, and CMake integration) are in [`.github/instructions/ui-changes.instructions.md`](.github/instructions/ui-changes.instructions.md) and apply when editing UI-related files.

## Parallel Library

Detailed parallel-programming guidelines (`PLParallelTask`, shared variables, registration, simulated mode) are in [`src/Parallel/doc/bibliotheque parallele.md`](../src/Parallel/doc/bibliotheque%20parallele.md). C++ changes should also follow [`.github/instructions/cpp-changes.instructions.md`](instructions/cpp-changes.instructions.md).

## Contact & Resources

- **Team Email**: khiops.team@orange.com
- **Developer Wiki**: https://github.com/KhiopsML/khiops/wiki
- **Issue Tracker**: https://github.com/KhiopsML/khiops/issues