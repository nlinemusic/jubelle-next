#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
${CXX:-c++} -std=c++20 -O2 -Wall -Wextra -Wconversion -Wsign-conversion -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -Isrc/arranging -Isrc/core/include -Isrc/model/include tests/arranging/check.cpp src/model/organisation/pitch.cpp src/core/rational.cpp src/core/result.cpp -o "$dir/check"
"$dir/check"
