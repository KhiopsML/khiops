#!/usr/bin/env bash
# Copyright (c) 2023-2026 Orange. All rights reserved.
# This software is distributed under the BSD 3-Clause-clear License, the text of which is available
# at https://spdx.org/licenses/BSD-3-Clause-Clear.html or see the "LICENSE" file for more details.

# Assemble the tutorial from local sources and CMake-generated files in an empty directory.
set -euo pipefail

if [ "$#" -ne 2 ]; then
    echo "Usage: bash $0 <build directory> <empty output directory>" >&2
    exit 1
fi

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
build="$1"
output="$2"
kni="$root/packaging/common/KNI"

if [ -e "$output" ] || [ -L "$output" ]; then
    if [ ! -d "$output" ]; then
        echo "Output path is not a directory: $output" >&2
        exit 1
    fi
    contents="$(find "$output" -mindepth 1 -maxdepth 1 -print -quit)"
    if [ -n "$contents" ]; then
        echo "Output directory is not empty: $output" >&2
        exit 1
    fi
fi

mkdir -p "$output"/{cpp,include,java,python,data}
cp -p "$build/tmp/kni.README.md" "$output/README.md"
cp -p "$build/tmp/KNIRecodeFile.c" "$build/tmp/KNIRecodeMTFiles.c" "$output/cpp/"
cp -p "$root/src/Learning/KNITransfer/KNIRecodeFile.h" \
    "$root/src/Learning/KNITransfer/KNIRecodeMTFiles.h" "$output/cpp/"
cp -p "$root/src/Learning/KhiopsNativeInterface/KhiopsNativeInterface.h" "$output/include/"
cp -p "$kni/java/KNI.java" "$kni/java/KNIRecodeFile.java" "$output/java/"
cp -p "$kni/python/KNIRecodeFile.py" "$kni/python/KNIRecodeMTFiles.py" "$output/python/"
cp -p "$root/test/LearningTest/datasets/Iris/Iris.kdic" \
    "$root/test/LearningTest/datasets/Iris/Iris.txt" \
    "$root/test/UnitTests/KNITest/ModelingIris.kdic" "$output/data/"
cp -p "$root/test/LearningTest/MTdatasets/SpliceJunction/SpliceJunction.kdic" \
    "$root/test/LearningTest/MTdatasets/SpliceJunction/SpliceJunction.txt" \
    "$root/test/LearningTest/MTdatasets/SpliceJunction/SpliceJunctionDNA.txt" \
    "$kni/data/ModelingSpliceJunction.kdic" "$output/data/"
