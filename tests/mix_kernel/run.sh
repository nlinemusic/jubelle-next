#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
${CXX:-c++} -std=c++20 -Wall -Wextra -Wconversion -Werror -pedantic -O2 -fsanitize=undefined -fno-sanitize-recover=all -Isrc/mix_kernel tests/mix_kernel/test.cpp -o "$dir/test"
"$dir/test"
