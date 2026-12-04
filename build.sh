#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Builds and tests the SDK from Linux (32-bit Windows binaries), and installs it; ./build.sh --help.
set -euo pipefail

usage() {
    cat <<'TEXT'
./build.sh [--config Release|Debug] [--clean] [--test] [--wow <Wow.exe>] [--install <prefix>]

  --test       runs ctest; the tests are Windows programs, run under wine
  --wow        the stock 3.3.5a Wow.exe the stock-image test maps (kept in the cache); without it the test is skipped
  --install    installs the package into <prefix>, for find_package(WarcraftXL) with CMAKE_PREFIX_PATH=<prefix>

Toolchain: $CMAKE_TOOLCHAIN_FILE when set (e.g. clang-cl with the MSVC CRT and SDK), otherwise
cmake/toolchain/mingw-i686.cmake (clang mingw-w64).
TEXT
}

root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
build_dir="$root/build/x86"
config="Release"
wow=""
prefix=""
clean=0
test=0
reconfigure=0

while [[ $# -gt 0 ]]; do
    case "$1" in
        --config)  config="$2"; shift 2 ;;
        --clean)   clean=1; shift ;;
        --test)    test=1; shift ;;
        --wow)     wow="$(cd "$(dirname "$2")" && pwd)/$(basename "$2")"; reconfigure=1; shift 2 ;;
        --install) prefix="$2"; shift 2 ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown option: $1" >&2; usage >&2; exit 2 ;;
    esac
done

toolchain="${CMAKE_TOOLCHAIN_FILE:-$root/cmake/toolchain/mingw-i686.cmake}"

if [[ $clean -eq 1 ]]; then
    rm -rf "${build_dir:?}"
fi
if [[ $clean -eq 1 || $reconfigure -eq 1 || ! -f "$build_dir/CMakeCache.txt" ]]; then
    cmake -S "$root" -B "$build_dir" -G Ninja \
        -DCMAKE_BUILD_TYPE="$config" \
        -DCMAKE_TOOLCHAIN_FILE="$toolchain" \
        ${wow:+-DWXL_WOW_EXE="$wow"}
fi
cmake --build "$build_dir" --parallel

if [[ $test -eq 1 ]]; then
    # One wine server for every test, instead of one started and stopped per test; it leaves 30 s after the last.
    if command -v wineserver >/dev/null; then
        (wineserver -p30 >/dev/null 2>&1 &)
    fi
    ctest --test-dir "$build_dir" --output-on-failure
fi

if [[ -n "$prefix" ]]; then
    cmake --install "$build_dir" --prefix "$prefix"
fi
