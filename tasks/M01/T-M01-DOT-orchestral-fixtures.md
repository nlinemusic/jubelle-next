# T-M01-DOT-orchestral-fixtures — supplementary performance fixture

Owner authorisation: 31 December 2026, priority 5, autonomous development during Claude's temporary absence. Base `021289637ff63c33ab18b80129a9af13bfa3433e` (combined candidate), branch `test/m01-dot-orchestral-fixtures`. Independent test-only work. No integration, scan or certification.

## Scope
SPEC-900-R-22/R-23/R-24, SPEC-001-R-181/R-208. Existing JG1 ORCH-40×300 and BB-18×200 have already been generated and benchmarked on reviewed `8989b04`. That branch's real-document generator is not present in this model candidate (only JG1 plans). Do not copy the old implementation or label the supplemental fixture as a JG1 budget document. Reuse the present coordinate-seeded SplitMix64 stream and the current-model public primitives, with no production changes.

`DOT-ORCH-SCALE-v1` is an original 48-staff scale study: six desks of eight named instruments (woodwind, brass, strings, pitched percussion, plucked); Bb and F transpositions; every fourth staff has two voices; every third staff doubles at the octave; every fourth main-voice event is a rest. Meters cycle in eight-bar blocks 4/4, 3/4, 6/8, with tempo/key changes at each block. Music is independently synthetic, not a recognizable work. Each staff/bar coordinate has an isolated JG1 pitch stream with flow discriminator 71. The main fixture is reusable via `dot_orch::generate(periods)`, 1–10 periods (24–240 bars); period prefixes preserve music independent of length, not necessarily IDs. Each full period contains 8,640 events, 1,536 rests, 9,152 notes, 1,440 voices and 1,152 cells, calculated independently from the construction rules. Canonical equality includes IDs for repeated identical parameters.

## Running
Build the normal project test preset and run the discovered Catch2 test `SPEC-900-R-22 R-23 R-24 SPEC-001-R-208 supplemental deterministic orchestra scale fixture`. Default is 24 bars; set `JUBELLE_DOT_ORCH_FULL=1` in the process environment to exercise 240 bars. The test prints canonical-byte counts, FNV-1a digest and generation wall clock; those times are descriptive only, not reference machine budget evidence. Only model generation/validation tested; native/MusicXML serialization, layouts, real playback, full official JG1 corpus and reference timing are not certified by these results.

## Executed checks (31 December 2026)
Strict local GNU C++20 (`-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror`, test `-O2`, shared model/core/snapshots `-O0`, `JUBELLE_SINGLE_THREAD=0`) using actual pinned Catch2 3.16.1 amalgamation. The shared objects were compiled from first-sound base `23b7776`, whose relevant core/model/snapshots sources are identical to `0212896`; no first-sound code linked. Both runs used the same test executable. The 24-bar run passed 38,038 assertions, 240-bar run passed 38,310 assertions. Each generated two identical scores, validated complete model, and compared one period against a different-length run by musical coordinates. Local wall-clock generation 0.113 s and 1.734 s respectively; not a reference-machine budget measurement. Canonical dump observation (not an R-21 official JG1 manifest):

| Bars | Events | Notes | Bytes | FNV-1a64 |
| ---: | ---: | ---: | ---: | --- |
| 24 | 8,640 | 9,152 | 15,896,639 | `97a4873bf9ff7e0d` |
| 240 | 86,400 | 91,520 | 158,707,575 | `010eaf9135d9d9b9` |

Clean-room guard passed; PR provenance checks 9 passed / 9 skipped (existing baseline omissions). Project-preset CI will be separate; native Windows/macOS not locally tested. No defects reproduced within this fixture scope. The official JG1 real generator still needs coordinator integration on the current model; this test does not substitute for that work.
