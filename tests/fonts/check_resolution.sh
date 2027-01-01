#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
${CXX:-c++} -std=c++20 -Wall -Wextra -Wconversion -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -DJUBELLE_FONT_STANDALONE -Isrc/core/include -Isrc/fonts/include tests/fonts/resolution.cpp src/fonts/resolution.cpp src/fonts/registry.cpp src/fonts/metadata.cpp src/core/rational.cpp src/core/result.cpp -o "$dir/test"
"$dir/test"
