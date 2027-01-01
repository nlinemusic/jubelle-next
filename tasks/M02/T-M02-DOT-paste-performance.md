# T-M02-DOT-paste-performance: R-210 isolated optimization

Owner authorization 31 December 2026: priority paste performance while other
work remains separately assigned. Dot (GPT), ENV-I. Own branch
`impl/m02-dot-paste-performance`, exact integration base
`021289637ff63c33ab18b80129a9af13bfa3433e` (`impl/m02-t08-base`). Checked
current task ledger, review record and branch heads; the R-210 gap after
T-M01-15 remained open without an assigned editing implementation branch.
No review or acceptance claim. Read CLEANROOM.md and approved-copy
SPEC-021 v0.8 (Reviewed (agent), SHA-256
`02a57e340342818ae65e512741e841c2664facefc8a214cb4b74ada6cc047e58`),
SPEC-001 v0.5 and relevant own editing/model public interfaces. Never used
legacy, competitor or scanner material. No new dependencies or model changes.

## Investigation and changes

Existing `tests/editing/clip_bench_test.cpp` unchanged. Exact original
synthetic `jm_perf::bb_like(200)` and `orch_like(40,37,300)` with all original
pipeline stages and undo after each sample. Direct GNU C++20 Release on cloud
AMD EPYC 9V74, GCC 14.2.0 `-O2 -DNDEBUG -Wall -Wextra -Wpedantic -Wconversion
-Wsign-conversion -Werror -DJUBELLE_SINGLE_THREAD=0 -DJUBELLE_SANITIZER_BUILD=0`;
actual Catch2 3.16.1 pinned archive verified SHA-256
`d16bd1b8b2364918bd472cb216394acb93bde6784890df0d91bccfb3f28d777d`.
No reference-machine qualification. Uncommitted core profile (BB):
allocation 0.15 ms, voice composition 3.02 ms, tie sweep 0.14 ms, emit 14.20
ms, creates 1.87 ms; core 20.3 ms, stages 37.4 ms, apply 6.7 ms,
incremental validator 19.2 ms. ORCH emit 573 ms of core 759 ms.

- Avoid copying entire existing cell/event/attachment subtrees merely to
  find note IDs for the deletion tie sweep (R-049). Traverse owned children
  of selected existing cells, preserving the note set and all existing
  actual primitive plans/applications. No delete policy bypass.
- Reuse `StageContext::after` in rhythm tidy instead of applying the same
  proposal again (R-005, R-075). Standalone `tidy` still checks/replays its
  own inputs. The same algorithms, IDs and reference repair remain.
- Optional exact-stage-replay handoff: only a stage that already replayed
  its full final primitive list can set `computed_after`; built-in tidy
  supplies the exact immutable snapshot it already built. Pipeline discards
  the cache after core or a stage that supplies nothing. Never infer
  equality from primitive count. Final transaction still applies, validates
  and commits through history, unchanged. Other stages default to replay.

Initial A/B before optional stage handoff: 40 BB and 5 ORCH samples, exact
unchanged benchmark (both runs 7,096 assertions passed; same primitive counts).

| Workload | Baseline median | Two-change median | Baseline tail | Two-change tail |
|---|---:|---:|---:|---:|
| BB 8×18 / 457 primitives | 83.0 ms | 75.2 ms | p95 88.0 ms | p95 81.5 ms |
| ORCH 32×40 / 4,201 primitives | 3024.2 ms | 2745.5 ms | max 3111.0 ms | max 2867.0 ms |

R-210 30 ms p95 is not met on this container. Improvements must not be
mistaken for reference-machine compliance. The remaining model apply and
validation plus editing re-emission are substantial; a bigger change to
model batch planning/validation belongs to a separately assigned task.

Final A/B, including exact-stage-replay handoff, on the same unchanged
benchmark and flags: BB median **68.8 ms**, p95 **72.3 ms** (17.1% and 17.8%
less latency relative to initial baseline), undo median 27.4 ms; ORCH median
**2397.8 ms**, max **2458.0 ms** (20.7% less median), undo median 1371.0 ms.
Both final primitive counts unchanged; 7,096 benchmark assertions passed.
The local latency comparison is an incremental rebuild of the modified
translation units and the benchmark after the appended optional StageContext
field (all constructing call sites rebuilt); full consistent editing
module rebuild and correctness runs follow separately. Timing is container
observational; undo fluctuations are not claimed improvements.

New actual Catch2 regressions test SPEC-021-R-005/R-075/R-202 exact standalone
versus stage primitive and canonical score equality, explicitly exercise
both no-change and rewrite paths, and prove nested/edge ties and undo/redo
across pasted staves (R-099/R-100). The pipeline handoff regression exercises
clearing cache after core, cached unchanged stage and same-length primitive
rewrite with no supplied snapshot, and compares a later stage to fresh
replay. First final fixture run: 119 test cases, 3,295 assertions passed
(existing command, input-value, rhythm-value/golden/write and clipboard
value/serial/session tests plus 3 new cases / 53 assertions). The unchanged
clipboard property test's GCC 14 `-Wdangling-reference` warning on temporary
Score span loops requires disabling only that warning for its local object;
no source or expectation edits to earlier tests. Full native and actual
Clang project preset CI still separate; no certification.

Full 30-translation-unit editing module rebuild against the extended stage
header, with unchanged exact core/model/snapshots objects, succeeded under
the same strict GNU Release flags. Reran all 119 fixture cases (3,295
assertions), all passed. No older test expectation was modified.

Additional independent Dot clipboard regression file (other test-only
branch commit `1991f42`, not merged or copied here) rebuilt against the
full final editing objects: 3 test cases / 773 assertions passed. This is
local cross-branch test execution, not acceptance or certification.

Reduced local seeded smoke (`JUBELLE_PROPERTY_CASES=10000`,
`JUBELLE_RHYTHM_CASES=1000` per each of ten shards): 10,000 clipboard actions
and 10,000 rhythm writes, four property cases / **152,010 assertions passed**.
The existing property runner logs atomic INV-030 refusals for insert-mode
pastings (time range without start < end). Several are already invalid in
`time.insert` alone, addressed by the separate time-insert task; some occur
in the paste core after a valid time insertion. They are reported before
tidy/repair, not accepted by validation. No new failed assertion. Independent
follow-up on paste-time-spanner clipping remains for the integrator rather
than broadening a performance-only patch. Full default local stress
(`JUBELLE_PROPERTY_CASES=100000`, `JUBELLE_RHYTHM_CASES=10000`) started separately.
It remained in progress at publication; no full-count result claimed.
Clean-room guard printed clean and PR-tier provenance passed 9 checks with
9 expected skips. No similarity scanner was accessed. Pull fast-forward
only before publishing own branch; Claude retains review/integration/scan.
