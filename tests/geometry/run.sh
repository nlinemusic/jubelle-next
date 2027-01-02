#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
for test in tests/geometry/*.cpp; do
    ${CXX:-c++} -std=c++20 -Wall -Wextra -Wconversion -Wsign-conversion -Werror -pedantic -O2 -fsanitize=undefined -fno-sanitize-recover=all -Isrc/geometry "$test" -o "$dir/test"
    "$dir/test"
done
