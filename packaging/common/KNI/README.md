# KNI Tutorial

## Overview

Khiops contains the sources and data for the [KNI-tutorial](https://github.com/KhiopsML/KNI-tutorial) examples. The tutorial is prepared from these local files and CMake-generated files, then used for both testing and publication.

The independent tutorial test builds the KNI shared library and runs the C, Java and Python examples. The publication workflow updates the tutorial repository without running the examples.

## Testing Locally

The Python test runner builds and runs the C and Java examples and runs both Python examples. It compares their outputs with the reference results.

Prerequisites: CMake, Bash, Python, a C compiler, a JDK and JNA 5.13.0. On Windows, run from an environment with the Visual C++ compiler available.

From the Khiops repository root, use an existing build directory configured with a CMake preset. For example, with the Linux GCC debug preset:

```bash
cmake --build --preset linux-gcc-debug --target KhiopsNativeInterface
bash packaging/common/KNI/prepare-tutorial.sh build/linux-gcc-debug build/tutorial-output
python packaging/common/KNI/test-tutorial.py build/linux-gcc-debug build/tutorial-output /path/to/jna-5.13.0.jar
```

Replace `linux-gcc-debug` with the preset used for your build. The `tutorial-output` directory must be empty or absent.

## Sources and Data

The Java and Python examples are maintained in `java/` and `python/`. C examples are generated from `src/Learning/KNITransfer/` and the public header is maintained in `src/Learning/KhiopsNativeInterface/`.

The tutorial uses Iris data and dictionaries from `test/LearningTest/datasets/Iris/` and `test/UnitTests/KNITest/`. Its Splice Junction data and dictionary come from `test/LearningTest/MTdatasets/SpliceJunction/`; only the modeled dictionary is kept under `packaging/common/KNI/data/`.

Tutorial and Python wheel tests compare their outputs with the files in `results.ref/`:

- `R_Iris.txt` - Expected output for the Iris single-table example
- `R_SpliceJunction.txt` - Expected output for the Splice Junction multi-table example

## Scripts and Templates

These scripts are injected into the KNI-tutorial README during CMake configuration and executed by the tutorial tests on the applicable platforms. This ensures that the tutorial examples and commands work as documented.

| Script                     | Purpose                        |
| -------------------------- | ------------------------------ |
| `build-c-linux.sh`         | Compile C examples on Linux    |
| `build-c-windows.cmd`      | Compile C examples on Windows  |
| `build-java.sh`            | Compile Java examples          |
| `run-java-linux.sh`        | Run Java example on Linux      |
| `run-java-windows.cmd`     | Run Java example on Windows    |
| `run-python.sh`            | Run Python mono-table example  |
| `run-multitable-python.sh` | Run Python multi-table example |

| File                 | Purpose                                                                                                                                                              |
| -------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `README.txt.in`      | Template for native KNI package README (DEB, RPM, NSIS, tarballs). Installed with the package. **Not used for pip wheels** (pip uses `packaging/pip/README-kni.md`). |
| `template-README.md` | Template for KNI-tutorial repository README. Contains `@PLACEHOLDER@` variables replaced by CMake during configure. Used by `update-kni-tutorial.yml` workflow.      |

## CI and Publication

- **Tutorial**: `test-kni-tutorial.yml` builds the shared library and runs the prepared C, Java and Python examples on Linux and Windows.
- **Native KNI packages**: the Debian, RPM and Windows workflows run the standard KNI tests against the installed package's library.
- **pip package**: `pack-pip.yml` runs the standard KNI tests and both Python tutorial examples against the installed `khiops-kni` wheel.

The `update-kni-tutorial.yml` workflow is triggered manually to update the KNI-tutorial repository:

1. CMake generates the C examples and README from the Khiops sources and templates.
2. The preparation script assembles the generated files, headers, Java and Python examples, and data.
3. `pydoc-markdown` generates `python/docs/kni.md` from `packaging/pip/kni/kni.py`.
4. The workflow synchronizes the managed directories, including additions and removals, then commits the changes and creates a version tag and branch.
