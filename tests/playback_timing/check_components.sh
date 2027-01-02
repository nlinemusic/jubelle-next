#!/bin/sh
# Pass clean worktree roots for the three standalone feature branches,
# or no arguments after all four components share one checkout.
set -eu
root=$(CDPATH= cd "$(dirname "$0")/../.." && pwd)
if [ "$#" -ne 0 ] && [ "$#" -ne 3 ]; then
    echo "usage: $0 [geometry-root midi-root arranging-root]" >&2
    exit 2
fi
for suite in "${1:-$root}/tests/geometry/run.sh" "${2:-$root}/tests/midi/run.sh" \
             "${3:-$root}/tests/arranging/run.sh" "$root/tests/mix_kernel/run.sh" \
             "$root/tests/playback_timing/run_checks.sh"; do
    echo "Checking $suite"
    bash "$suite"
done
