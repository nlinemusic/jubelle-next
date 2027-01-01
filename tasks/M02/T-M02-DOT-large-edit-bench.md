# DOT large-score edit benchmark

Owner-authorized independent performance testing priority 3 while Claude unavailable. Exact base `021289637ff63c33ab18b80129a9af13bfa3433e` (`impl/m02-t08-base`), isolated branch `test/m02-dot-large-edit-bench`. No production modifications; no merge, scan or certification.

Reuses `tests/model/transactions/perf_support.h` on this candidate: BB-like 18 staves × 200 bars and ORCH-like 40 staves × 300 bars. Existing benchmarks test note entry, delete and individual commands; this harness supplements them with consistent entry/delete/undo/redo and public immutable selection index measurements on both profiles. The standalone 48-staff DOT fixture remains on its own branch, not merged; official JG1 generation is not integrated into this base. These are descriptive synthetic scores, not RD-1/RD-2 reference-budget certification.

Run the discovered Catch2 test with `JUBELLE_DOT_EDIT_FULL=1` to request full sizes, otherwise smaller 24-bar smoke shapes. `JUBELLE_DOT_EDIT_ONLY=band` or `orch` selects one profile. The harness takes 3 warm-up and 30 measured trials per full profile (5 measured in smoke mode), nearest-rank p50 and p95 and max. `steady_clock` timers surround the actual headless APIs; setup/validation outside measurement. Separates input-start and one eighth-note overwrite, musical delete, single-step undo/redo of both command types, selection index construction (one measurement), single selection, 16-bar range creation, enumeration, and whole-score all-note query. No GUI repaint, audio, disk I/O or reference hardware claims. Inputs are synthetic, not user scores. Canonical equality excludes the allocator and save stamps as SPEC-020-R-08 requires; validation of representative edited states plus baseline; independent range-note ID oracle traverses cells, voices and tuplets. Full validation and equality checks occur outside timing windows and can affect cache warmth.

The sample count is explicitly exploratory: SPEC-900-R-51 requires ≥1,024 pooled interaction samples across 16 runs for certification, and the reference machines are unavailable. Nearest-rank percentiles follow R-52, and no threshold assertion is used.

## Actual results (31 December 2026)

Machine: cloud Linux 6.18.64 x86_64, AMD EPYC 9V74 80-Core Processor reported by `/proc/cpuinfo` (~2.596 GHz reported), 9 available logical CPUs (`nproc`), ~9.75 GiB reported memory. GNU g++ 14.2.0 (Debian 14.2.0-19), `-std=c++20 -O2 -DNDEBUG -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror -DJUBELLE_SINGLE_THREAD=0 -DJUBELLE_SANITIZER_BUILD=0`; actual approved pinned Catch2 3.16.1. Selection built separately with identical flags and linked with shared core/model/snapshots/editing objects compiled from exact base 0212896. No other coordinated agent compiled or ran tests during the full timed pass (cloud-host noise, CPU frequency and thermal state not controlled). No native-platform or official CMake preset claim.

Correctness smoke (24 bars each, 5 samples, 3 warmups) passed 1,381 assertions. Full 30-sample run passed **8,982 assertions**. Full baseline shapes: BB-like 18 staves, 200 bars, 48,277 objects, 16,250 events, 16,250 notes; ORCH-like 40 staves, 300 bars, 447,571 objects, 144,000 events, 168,000 notes. Range oracle identified 1,300 and 8,960 notes respectively. First/last sampled edited document validated; all trials checked structural undo/redo canonical equality excluding allocator/save stamps and actual pitch/deletion result. No defects reproduced in these tested commands.

All timings below in **microseconds** (µs). Index-build-only has **one** observation, not a statistical percentile; its median/p95 columns are the same value only for consistent report format. Full run contains 30 measured observations per other row per score.

| Operation | BB n | BB p50 | BB p95 | BB max | ORCH n | ORCH p50 | ORCH p95 | ORCH max |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| input-start | 30 | 11765.33 | 12578.15 | 12831.76 | 30 | 199915.96 | 275631.08 | 291308.42 |
| note-entry | 30 | 561.77 | 596.12 | 633.56 | 30 | 201238.60 | 218665.85 | 221021.99 |
| delete | 30 | 139.84 | 166.42 | 196.83 | 30 | 278.18 | 357.26 | 373.02 |
| undo-entry | 30 | 122.58 | 447.04 | 454.42 | 30 | 255.58 | 3687.29 | 4342.05 |
| redo-entry | 30 | 114.71 | 151.69 | 352.34 | 30 | 228.79 | 316.65 | 372.06 |
| undo-delete | 30 | 90.04 | 402.43 | 421.97 | 30 | 184.76 | 3866.12 | 4067.29 |
| redo-delete | 30 | 87.94 | 120.05 | 122.92 | 30 | 181.37 | 233.29 | 290.36 |
| index-build-once | 1 | 258314.14 | 258314.14 | 258314.14 | 1 | 5956257.18 | 5956257.18 | 5956257.18 |
| single-select | 30 | 1.20 | 2.33 | 2.81 | 30 | 3.40 | 4.14 | 4.20 |
| range-create | 30 | 13071.68 | 17362.14 | 73244.18 | 30 | 202454.64 | 223193.11 | 227018.24 |
| range-enumerate | 30 | 6510.98 | 10233.67 | 10805.74 | 30 | 135813.06 | 143994.55 | 144674.71 |
| find-all-notes | 30 | 12766.59 | 20458.71 | 24866.39 | 30 | 303316.68 | 342327.29 | 346501.31 |

## Engineering follow-up (not certification)

- ORCH-like note entry (p95 218.67 ms) and input-start (275.63 ms) are materially slower than band (0.60 ms and 12.58 ms). The existing input command path warrants profiling of note-context and cross-object repair work before selecting a fix, especially with dense attachments/spanners/ties. We did not isolate causation or alter production code.
- Immutable selection index construction took 258 ms on band and 5.956 s on ORCH. Once built, single select is inexpensive (p95 2.33 and 4.14 µs), but range creation and enumeration remain costly (ORCH 223.19 / 143.99 ms p95) and whole-score note query 342.33 ms p95. Refer to the selection owner for independent profiling/optimization.
- Delete (ORCH 0.36 ms p95) and undo/redo of these single commands (ORCH ≤3.87 ms p95) are comparatively inexpensive under these particular headless scenarios. Undo/redo timing excludes repaint. No generalized budget conclusion: neither synthetic profile is the official reference corpus and no threshold assertion, full SPEC-900 R-51 run set, GUI timing, or native validation was performed.

### Comparison with the earlier T-M02-03 input benchmark

The older `tests/editing/input_bench_test.cpp` benchmark is not an ORCH measurement: in Release it generates 18 staves × 200 bars using populated alternating bars with quarter notes, starts input once on the middle staff by an explicit staff parameter, then enters an advancing sequence of eighth notes. Its command-core and full-pipeline timings are separate; the new benchmark repeatedly overwrites the same existing eighth event with another letter, starts input from an explicit selected event each trial and times that preparation independently, and includes undo/redo restoration between samples. The dense ORCH profile is the existing T-M01-12 model generator's 40 × 300 all-active score with already stored attachments, slurs, hairpins and ties. The target is voice 1, staff index 0, bar index 148, event index 9, an eighth not itself tied; this bar also has an incoming tie to its first event. The corresponding band target is voice 1, staff 0, bar 100, event 2 of an eighth-note sequence. Thus the ORCH timing is scenario-specific and not a measured regression against the older BB input benchmark.

Source-level profiling leads only (no phase timing performed): the selected-event `input.start` path in `src/editing/input_commands.cpp` explicitly constructs a whole-document `ContentIndex`; the input entry pipeline includes `tie_repair_stage()`, which scans notes touched by `ReplaceItems` etc. and builds another whole-document `ContentIndex` if any affected tie requires checking. The ORCH target's bar includes a tie endpoint even though its target is not itself tied. This is a specific hypothesis to verify with phase profiling rather than declaring the cause. The measured exact-base GNU build uses `NDEBUG`, no `JUBELLE_CHECK_LEVEL >= 2`, so `validate_transaction` takes the incremental validation route (which may internally fall back on full validation); the actual selected routes per command were not instrumented. The user-facing performance cost is the measured pipeline as a whole. Do not infer a full-validator fallback or make a code change from the numbers alone.
