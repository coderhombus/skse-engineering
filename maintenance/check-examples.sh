#!/usr/bin/env bash
# Compiles the engine-independent examples and runs their tests with strict warnings, using
# every compiler given (default: g++ and clang++). Also checks that examples/release/my-mod.toml
# is what the tests generate.
#
# Needs toml11 and doctest headers:
#   TOML11_INCLUDE=/path/to/toml11/include DOCTEST_INCLUDE=/path/to/doctest maintenance/check-examples.sh [compiler...]
# (DOCTEST_INCLUDE is the directory that contains doctest/doctest.h.)
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
examples="$root/examples"
: "${TOML11_INCLUDE:?set TOML11_INCLUDE to the toml11 include directory}"
: "${DOCTEST_INCLUDE:?set DOCTEST_INCLUDE to the directory containing doctest/doctest.h}"
compilers=("$@")
[ ${#compilers[@]} -eq 0 ] && compilers=(g++ clang++)

out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT

for cxx in "${compilers[@]}"; do
    echo "== $cxx"
    "$cxx" -std=c++23 -O1 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror \
        -I"$examples/src" -isystem "$DOCTEST_INCLUDE" -isystem "$TOML11_INCLUDE" \
        -DMY_MOD_SOURCE_DIR="\"$examples\"" \
        "$examples"/tests/*.cpp "$examples"/src/config/*.cpp -o "$out/tests"
    "$out/tests"
done

"$out/tests" --write-default-config "$out/my-mod.toml" > /dev/null
diff -u "$examples/release/my-mod.toml" "$out/my-mod.toml"
echo "release/my-mod.toml is current"
