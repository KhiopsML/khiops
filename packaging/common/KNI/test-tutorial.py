# Copyright (c) 2023-2026 Orange. All rights reserved.
# This software is distributed under the BSD 3-Clause-clear License, the text of which is available
# at https://spdx.org/licenses/BSD-3-Clause-Clear.html or see the "LICENSE" file for more details.

"""Build and run the KNI tutorial examples against a configured build."""

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path


def run(command, cwd, env, library_dir=None):
    """Run a command; on Unix, verify native library loading when requested."""
    print("+", subprocess.list2cmdline([str(arg) for arg in command]), flush=True)

    # Windows C tests copy the built DLL beside the executables; tracing below is Unix-specific.
    if library_dir is None or sys.platform == "win32":
        subprocess.run(command, cwd=cwd, env=env, check=True)
    else:
        trace_env = env.copy()
        # Trace loaded libraries to verify that the example uses the current build.
        if sys.platform == "darwin":
            trace_env["DYLD_PRINT_LIBRARIES"] = "1"
        else:
            trace_env["LD_DEBUG"] = "libs"
        result = subprocess.run(
            command, cwd=cwd, env=trace_env, capture_output=True, text=True
        )
        print(result.stdout, end="")
        print(result.stderr, end="", file=sys.stderr)
        result.check_returncode()
        if not any(
            str(library_dir) in line
            and "libKhiopsNativeInterface" in line
            and (sys.platform == "darwin" or "calling init:" in line)
            for line in result.stderr.splitlines()
        ):
            raise RuntimeError(f"Native example did not load KNI from {library_dir}")


def check_output(actual, reference):
    """Compare an output with its reference, ignoring CRLF versus LF."""
    if not actual.is_file():
        raise RuntimeError(f"Missing output: {actual}")
    crlf, lf = b"\r\n", b"\n"
    if actual.read_bytes().replace(crlf, lf) != reference.read_bytes().replace(
        crlf, lf
    ):
        raise RuntimeError(f"Output differs from reference: {actual} vs {reference}")


def test_c(root, build, tutorial, library, references, env):
    """Build and run the C examples and compare their outputs."""
    windows = sys.platform == "win32"
    lib_dir = library.parent

    if windows:
        shutil.copy2(library, tutorial / library.name)
        (tutorial / "bin").mkdir()
        shutil.copy2(library, tutorial / "bin")
        (tutorial / "lib").mkdir()
        shutil.copy2(build / "lib/KhiopsNativeInterface.lib", tutorial / "lib")
        env["KNI_HOME"] = str(tutorial)
        run(
            ["cmd", "/c", str(root / "packaging/common/KNI/build-c-windows.cmd")],
            tutorial,
            env,
        )
    else:
        # build-c-linux.sh is not fully tested in its documented environment:
        # these paths use the build tree rather than an installed DEB or RPM package.
        env["CPATH"] = str(tutorial / "include")
        env["LIBRARY_PATH"] = str(lib_dir)
        env["DYLD_LIBRARY_PATH" if sys.platform == "darwin" else "LD_LIBRARY_PATH"] = (
            str(lib_dir)
        )
        run(
            ["bash", "-e", str(root / "packaging/common/KNI/build-c-linux.sh")],
            tutorial,
            env,
        )

    # Check that both C examples were compiled.
    for example in ("KNIRecodeFile", "KNIRecodeMTFiles"):
        if windows:
            executable = tutorial / f"{example}.exe"
        else:
            executable = tutorial / example
        if not executable.is_file():
            raise RuntimeError(f"Compilation did not produce {executable}")

    # Run the Mono-table C example on the Iris dataset.
    iris = ["data/ModelingIris.kdic", "SNB_Iris", "data/Iris.txt"]
    run(
        [
            tutorial / ("KNIRecodeFile.exe" if windows else "KNIRecodeFile"),
            *iris,
            "R_Iris.txt",
        ],
        tutorial,
        env,
        lib_dir,
    )
    check_output(tutorial / "R_Iris.txt", references / "R_Iris.txt")

    # Run the Multi-table C example on the SpliceJunction dataset.
    splice = [
        "-d",
        "data/ModelingSpliceJunction.kdic",
        "SNB_SpliceJunction",
        "-i",
        "data/SpliceJunction.txt",
        "1",
        "-s",
        "DNA",
        "data/SpliceJunctionDNA.txt",
        "1",
        "-o",
    ]
    run(
        [
            tutorial / ("KNIRecodeMTFiles.exe" if windows else "KNIRecodeMTFiles"),
            *splice,
            "R_SpliceJunction.txt",
        ],
        tutorial,
        env,
        lib_dir,
    )
    check_output(tutorial / "R_SpliceJunction.txt", references / "R_SpliceJunction.txt")


def test_java(root, tutorial, jna, library, references, env):
    """Build and run the Java example and compare its output."""
    windows = sys.platform == "win32"
    lib_dir = library.parent

    # Build java example
    shutil.copy2(jna, tutorial / "jna.jar")
    if windows:
        java_build = [
            "cmd",
            "/c",
            str(root / "packaging/common/KNI/build-java.cmd"),
        ]
    else:
        java_build = ["bash", "-e", str(root / "packaging/common/KNI/build-java.sh")]
    run(java_build, tutorial, env)

    # Run the Java example on the Iris dataset.
    env["JAVA_TOOL_OPTIONS"] = f'-Djna.debug_load=true -Djna.library.path="{lib_dir}"'
    if windows:
        java = ["cmd", "/c", str(root / "packaging/common/KNI/run-java-windows.cmd")]
    else:
        java = ["bash", "-e", str(root / "packaging/common/KNI/run-java-linux.sh")]
    print("+", subprocess.list2cmdline(java), flush=True)
    result = subprocess.run(java, cwd=tutorial, env=env, capture_output=True, text=True)
    print(result.stdout, end="")
    print(result.stderr, end="", file=sys.stderr)
    result.check_returncode()
    if not any(
        "Found library" in line and str(library) in line
        for line in result.stderr.splitlines()
    ):
        raise RuntimeError(f"Java did not load the expected KNI library: {library}")
    check_output(tutorial / "R_Iris_java.txt", references / "R_Iris.txt")
    env.pop("JAVA_TOOL_OPTIONS")


def test_python(root, tutorial, library, references, env):
    """Run the Python examples and compare their outputs."""
    windows = sys.platform == "win32"
    venv = tutorial / ".venv"
    run([sys.executable, "-m", "venv", "--without-pip", str(venv)], tutorial, env)
    if windows:
        scripts = venv / "Scripts"
    else:
        scripts = venv / "bin"
    shutil.copy2(library, scripts / library.name)
    env["PYTHONPATH"] = str(root / "packaging/pip/kni")
    env["PATH"] = str(scripts) + os.pathsep + env["PATH"]
    python = scripts / ("python.exe" if windows else "python")
    run(
        [
            python,
            "python/KNIRecodeFile.py",
            "data/ModelingIris.kdic",
            "SNB_Iris",
            "data/Iris.txt",
            "R_Iris_python.txt",
        ],
        tutorial,
        env,
    )
    check_output(tutorial / "R_Iris_python.txt", references / "R_Iris.txt")
    run(
        [
            python,
            "python/KNIRecodeMTFiles.py",
            "-d",
            "data/ModelingSpliceJunction.kdic",
            "SNB_SpliceJunction",
            "-i",
            "data/SpliceJunction.txt",
            "1",
            "-s",
            "DNA",
            "data/SpliceJunctionDNA.txt",
            "1",
            "-o",
            "R_SpliceJunction_python.txt",
        ],
        tutorial,
        env,
    )
    check_output(
        tutorial / "R_SpliceJunction_python.txt", references / "R_SpliceJunction.txt"
    )


def main():
    """Build and run all tutorial examples and compare their outputs."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build_dir", type=Path)
    parser.add_argument("tutorial_dir", type=Path)
    parser.add_argument("jna_jar", type=Path)
    args = parser.parse_args()

    root = Path(__file__).resolve().parents[3]
    build = args.build_dir.resolve()
    tutorial = args.tutorial_dir.resolve()
    jna = args.jna_jar.resolve(strict=True)
    references = root / "packaging/common/KNI/results.ref"
    if sys.platform == "win32":
        library = build / "bin/KhiopsNativeInterface.dll"
    elif sys.platform == "darwin":
        library = build / "lib/libKhiopsNativeInterface.dylib"
    else:
        library = build / "lib/libKhiopsNativeInterface.so"

    # Fail early if the built library is missing or its symlink is broken.
    library.resolve(strict=True)
    env = os.environ.copy()

    # Prevent local configuration from loading another library or Python module.
    for name in (
        "LD_LIBRARY_PATH",
        "LD_PRELOAD",
        "DYLD_LIBRARY_PATH",
        "DYLD_FALLBACK_LIBRARY_PATH",
        "DYLD_INSERT_LIBRARIES",
        "PYTHONPATH",
        "JAVA_TOOL_OPTIONS",
    ):
        env.pop(name, None)

    # Refuse stale outputs so each comparison checks a newly generated file.
    for output in (
        "R_Iris.txt",
        "R_SpliceJunction.txt",
        "R_Iris_java.txt",
        "R_Iris_python.txt",
        "R_SpliceJunction_python.txt",
    ):
        if (tutorial / output).exists():
            raise RuntimeError(f"Output already exists: {tutorial / output}")

    # Run the C, Java, and Python tests in sequence.
    test_c(root, build, tutorial, library, references, env)
    test_java(root, tutorial, jna, library, references, env)
    test_python(root, tutorial, library, references, env)


if __name__ == "__main__":
    main()
