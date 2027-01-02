#!/usr/bin/env bash
# Standalone offline checks while FS-0 interfaces are under review.
set -euo pipefail
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
flags=(-std=c++20 -O2 -Wall -Wextra -Wconversion -Wsign-conversion -Werror
       -ffp-contract=off -fno-fast-math -D_GLIBCXX_ASSERTIONS
       -fsanitize=undefined -fno-sanitize-recover=all
       -Isrc/core/include -Isrc/performance_clock)
tests=tests/playback_timing
python3 -B -m unittest discover -s "$tests"
for src in src/core/{result,rational}.cpp src/performance_clock/{clock,tempo,waits,marks,occurrences,timeline,grace,flows,passes,navigation,range,notes,articulation,chains,dynamics,projection}.cpp; do
    "${CXX:-g++}" "${flags[@]}" -c "$src" -o "$work/$(basename "$src").o"
done
"${CXX:-g++}" "${flags[@]}" -Isrc/audio_boundary -Isrc/mix_kernel "$tests/test_pipeline.cpp" src/audio_boundary/boundary.cpp "$work"/*.o -o "$work/pipeline"
"$work/pipeline"
"${CXX:-g++}" "${flags[@]}" -Isrc/mix_kernel "$tests/written.cpp" "$work"/*.o -o "$work/written"
"$work/written"
for name in probe ramp_probe wait_probe test_marks test_occurrences test_timeline test_grace grace_probe test_flows test_passes test_navigation test_voltas test_range test_notes test_articulation test_chains test_dynamics test_projection test_chunks test_phrase; do
    "${CXX:-g++}" "${flags[@]}" "$tests/$name.cpp" "$work"/*.o -o "$work/$name"
done
"$work/test_marks"
"$work/test_occurrences"
"$work/test_timeline"
"$work/test_grace"
"$work/test_flows"
"$work/test_passes"
"$work/test_navigation"
"$work/test_voltas"
"$work/test_range"
"$work/test_notes"
"$work/test_articulation"
"$work/test_chains"
"$work/test_dynamics"
"$work/test_projection"
"$work/test_chunks"
"$work/test_phrase"
echo "Tempo marks and integrated hold checks passed"
python3 -B "$tests/check_clock.py" "$work/probe"
python3 -B "$tests/check_ramp.py" "$work/ramp_probe"
python3 -B "$tests/check_waits.py" "$work/wait_probe"
python3 -B "$tests/check_grace.py" "$work/grace_probe"
