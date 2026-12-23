#!/bin/bash
set -euo pipefail

for tool in clang clang++ git python3 sips cmake ctest ninja zip unzip shasum; do
    if ! command -v "$tool" >/dev/null; then
        echo "Missing $tool. Install Xcode Command Line Tools (xcode-select --install) and run: brew install cmake ninja" >&2
        exit 1
    fi
done

clang++ --version
cmake --version
ninja --version
