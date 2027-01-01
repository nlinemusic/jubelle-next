# T-M02-DOT-time-insert-test-determinism

Owner-authorized independent narrow CI follow-up, 31 Dec 2026, Dot (GPT),
ENV-I. Branch `impl/m02-dot-time-insert-test-determinism`, exact base
`92a4a478f4d755dc829c8fcef81df2928bb9f89b` (own time-insert-spanner fix).
Scope only existing seeded clipboard test's RNG ordering, additional tiny
draw-order test, task/provenance records. Read CLEANROOM.md and the pinned
SPEC-021 v0.8 (R-222, INV-06), SPEC-001 v0.5, existing task and CI logs.
No production changes, dependency changes, legacy/competitor/comparison
material or similarity scan. No merge, no force-push, no certification.

## Exact diagnosis

Linux CI run 53061816439 on 92a4a478: Release passed. ASan and single-thread
both failed solely at existing `CHECK(done[k] > 0)` with `mergeChords`,
17,150/17,151 assertions passed. Their Catch2 seeds differed (739391212 vs
32146510), but each generator shard has its own fixed seed `0xc11b +
shard * 7919`; debug/sanitizer/default 300 actions per shard. Both jobs
separately passed the real R-102 scripted `mergeChords` success/refusal test.

Local C++20 GNU 14.2 with the exact approved Catch2 v3.16.1 archive, strict
Release objects from original shared 0212896 and the single exact
92a4a478 `edit_time.cpp` object, same 3,000 actions via environment:
- Unmodified property test, baseline: 16,905 assertions passed.
- Unmodified property test, patched: 16,815 assertions passed. All ten
  shards committed mergeChords; counts [11,10,7,6,5,5,5,5,5,3].
- An untracked diagnostic copy explicitly evaluated the two unspecified
  C++ draw-order sites left-to-right (chained overloaded `operator+` with
  triplet note/rest draws, and two arguments to `add_staff_item`). Baseline
  passed 17,172 assertions. Patched gave **exactly the CI signature**:
  17,151 assertions, 17,150 passed, same sole `done[mergeChords]` failure.
  It identified shard 9 (3/8, meter change). Baseline merge commits at
  actions 15 and 115; patched had 10 merge attempts, 8 genuine no-ops
  and 2 `X-NO-TARGET` refusals, no invalid document or undo/redo failures.
  Patching time insertion changes legitimate earlier command outcomes and
  subsequent randomized score/selection evolution. This is a compiler-
  dependent random coverage gap, not a reproduced production merge defect.
  Clang is unavailable locally; diagnostic exact count and gate match are
  evidence, not a substitute for actual Clang CI.

## Correction and verification

Explicitly order the two independent draws as previously observed in the
GNU test stream: last triplet pitch, middle kind/pitch, first pitch; staff
marking kind before offset. This keeps exactly the historically exercised
GNU data, not a newly selected seed. All existing seeds, counts, per-shard
coverage gates, assertions, refusal expectations and test selection remain.
The 3,000-action GNU output after explicit sequencing was byte-identical to
the previous 92a4a478 GNU stdout (same Catch2 seed). Add a small R-222 test
of two triplet/rest fixtures and two marking kinds/offsets, checking exact
next RNG values from hand-checked standard `mt19937_64` draws. No production
code or workflow modified. Actual project CI required for native Clang.

Final local pinned Catch2 run: new draw-order case 10 assertions passed;
3,000 original actions / 16,815 assertions passed, log byte-identical;
10,000 original actions / 56,538 assertions passed. Compile strict GNU
`-std=c++20 -O2 -DNDEBUG -Wall -Wextra -Wpedantic -Wconversion
-Wsign-conversion -Werror`, with only pre-existing GCC 14
`-Wdangling-reference` warning disabled in the existing property TU as in
prior tests. Real Catch2 upstream pinned archive SHA-256
`d16bd1b8b2364918bd472cb216394acb93bde6784890df0d91bccfb3f28d777d`.
Clean-room guard clean; PR provenance 9 passed, 9 expected skips; full
Clang project preset CI required. No owner decision or production changes.
