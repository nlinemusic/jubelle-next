#!/bin/sh
set -eu
here=$(dirname "$0")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
${CXX:-c++} -std=c++20 -O2 -Wall -Wextra -Werror -I"$here/../../src/mix_kernel" "$here/audition.cpp" -o "$tmp/mix"
python3 "$here/audition.py" "$tmp/mix" "${1:-$tmp/check.wav}"
