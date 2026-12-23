#!/bin/sh
# Compile every re-implementation in this folder with its behaviour check
# enabled and run it. Prints one line per file and exits non-zero if any
# file fails to compile or any check fails.
set -u
here=$(cd "$(dirname "$0")" && pwd)
out=${TMPDIR:-/tmp}/reimpl-s3-checks
mkdir -p "$out"
cxx=${CXX:-g++}
status=0
for src in "$here"/d*.cpp; do
    name=$(basename "$src" .cpp)
    if ! "$cxx" -std=c++17 -Wall -Wextra -O1 -DREIMPL_S3_CHECK "$src" -o "$out/$name" 2> "$out/$name.log"; then
        echo "FAIL (compile) $name"
        cat "$out/$name.log"
        status=1
        continue
    fi
    if "$out/$name"; then
        echo "ok   $name"
    else
        echo "FAIL $name"
        status=1
    fi
done
exit $status
