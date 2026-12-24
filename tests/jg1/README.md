# JG1 in-memory reference scores (provisional continuation T-M01-08b)

This is the public-model adapter for the planning stage accepted in T-M01-08a.
It runs on the pinned candidate `55ad6fa013450dc44d9712b36bd9ad0ccaf607c4`.
It is test support, not a file exporter or a certified performance corpus.
The existing `plan.h`, `events.h`, and `plan_test.cpp` are unchanged.

`jg1::generate(Score::orchestra)` and `jg1::generate(Score::band)` return
immutable `model::Score` values. Every object is created using the public
`allocate_ids` and `apply_primitive(CreatePrimitive)` operations, with a
public Set for the title. The flow and its content are one parent-first
subtree, so the model sees allocated IDs and the final reference graph even
for forward ties. Construction failures report the model error and abort
(the API is for tests). Every result passes `validate_document`, including
layout presence, before returning. No private model interface or replacement
of a document's backing parts is used.

The adapter adds the specified ensemble, a part per player and full-score
layout (page sizes, staff heights, margins, full-score staves always shown,
condensing off and part multibar rests on), drum-kit maps, instrument
transpositions, range overrides, meter/key/tempo plans, repeats, voltas,
navigation markers, rehearsal marks and BB Medium swing. It stores planned
rests, pitched/unpitched/slash notes, chords, exact notated durations,
3:2 and 6:4 tuplets, and note-by-note ties across beats and bars. Silent
staff-bars are implicit bar rests. It attaches planned articulations and
adds deterministic dynamics, text, hairpins, slurs, choir lyrics, the BB
chord cycle, pedal/octave/trill/glissando lines and ORCH ritardandos and final
fermatas. All random marking choices use the purpose streams in Appendix A.

## Running and local evidence

The existing planning test is retained. A second CTest target links the
model:

```sh
cmake --preset linux-clang-release
cmake --build --preset linux-clang-release --target jubelle_jg1_tests jubelle_jg1_model_tests
ctest --preset linux-clang-release -R 'JG1'
```

The adapter test reads back every event from the actual score against the
accepted planning data, including the model's derived positions and durations,
the presence and ratio of tuplets, pitched MIDI values and bounds, percussion
keys and kit references, slash notes, ties including exact source/target IDs,
the player/layout structure and style values, meter/key/tempo changes,
repeats/navigation and representative marking counts. It independently calls
the complete validator and generates both documents twice, comparing the
complete canonical dump bytes (including IDs). The 64-bit dump fingerprints
below are **local regression values**, not the R-21 SHA-256 corpus manifest.

Local Linux evidence: GCC 14.2 with C++20; the code for this unit was compiled
with `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror` and the
pinned model/core/snapshot source files were compiled with `-O1 -DNDEBUG`.
All source files retrieved for the direct build were verified against
their GitHub blob IDs at the pinned commit. Both executables passed. CMake
was not installed in that environment, so CMake/CTest, GitHub CI, Windows,
macOS, ASan/UBSan and TSan results are not asserted here.

| Model count | ORCH-40x300 | BB-18x200 |
|---|---:|---:|
| Players / staves / bars | 37 / 40 / 300 | 17 / 18 / 200 |
| Active staff-bars | 12,000 | 2,789 |
| Events | 149,179 | 24,320 |
| Notes (including drum/slash notes) | 167,492 | 27,771 |
| Pitched notes | 161,106 | 24,496 |
| Drum/slash notes | 6,386 / 0 | 2,899 / 376 |
| Explicit rests | 9,739 | 1,142 |
| Tied note pairs (across bars) | 7,990 (661) | 1,191 (152) |
| Tuplets | 2,068 | 871 |
| Attachments | 95,782 | 17,691 |
| Lyrics syllables | 13,541 | 0 |
| Chord symbols | 0 | 720 |
| Spanners | 11,933 | 2,650 |
| Hairpins / slurs | 5,392 / 6,220 | 1,233 / 1,317 |
| Total live objects | 451,691 | 79,445 |
| Local canonical dump bytes | 338,232,450 | 57,422,025 |
| Local regression fingerprint | `7debecb44efb01df` | `feec552faa54c242` |

## Review / remaining conformance

The accepted rhythm/pitch plan's original choices and its existing
`[confirm]` notes are carried forward unchanged. This adapter makes
additional choices where the specification does not supply exact data:
local instrument catalogue IDs/names before a catalogue exists, clefs,
drum MIDI keys and positions, the 64 neutral lyric syllables and a final
ritardando target of 75% (no final target BPM is given). The model's
spelled note for a tie continuation is carried from its source even across
key changes. The first two score IDs use distinct fixed SplitMix64 streams.

Marking generation remains a provisional interpretation of A.4:
slurs are within the bar and first voice (clipped to the available
non-rest events); hairpins end within the bar; lyric words use neutral
syllables, with the last word completed; chord symbols are attached to
upper piano and guitar staves rather than repeated on the piano's lower
staff. Dynamics use the deterministic phrase clock (every other active
bar in BB, every fourth with 0.5 probability in ORCH). Pedal lines
belong to the lower piano staff, one for every two active bars. The
full-score page and staff dimensions/visibility are set explicitly;
detailed staff/system spacing and engraving-rule/style registry settings are
not populated pending review of the engraving specifications and actual
layout support.

A.5 estimates are approximate: events, notes and attachments are within
15%, but the stored spanner counts are about 20.4% (ORCH) and 24.3% (BB)
below their estimates. Note ties are note references, not spanners.
The above counts include all generated spanners; no padding has been
added. The discrepancy requires the R-21 comparison/review before
accepting frozen counts, including the scope/length choices for slurs
and hairpins and the hand-estimate arithmetic. The statistical
per-family T-02 conformance tolerance, common-prefix variants, other JG1
parameter sets, cross-platform/thread-count determinism, SHA-256 canonical
dump manifest and native/MusicXML bytes, and pages remain open. No
generator/corpus version is frozen here.

This work also does not establish the M01 million-random-primitive run,
single-note snapshot budget, model-memory budget, both-platform green status,
or similarity-scan clearance. Integration and acceptance remain with the
coordinator. No files outside this unit are modified.

## T-M01-08c: optional model/runtime diagnostics

This benchmark builds on the exact T-M01-08b commit
`ef141f2c825c74205ff1d39a266346b7814da3d0`. It does not change JG1's
planning code, generated documents, model adapter, or correctness tests.
It measures the **actual** two generated models, not a simulated container
of records. It does not run automatically as a CTest test or fail on a
wall-clock budget. A failed operation, wrong revision, incorrect
change-summary, unexpected digest, or leaked persistent nodes does fail
the process.

Build the optional target explicitly (no extra dependencies):

```sh
cmake --preset linux-clang-release
cmake --build --preset linux-clang-release --target jubelle_jg1_bench
```

Run the resulting executable (in the preset's build tree). For example,
from the directory containing the binary:

```sh
./jubelle_jg1_bench bb --micro 10000 --edits 4 --idle-seconds 10 > bb.jsonl
./jubelle_jg1_bench orch --micro 10000 --edits 4 --idle-seconds 10 > orch.jsonl
```

For independent processes and reproducible raw records, run each
document five times (substitute the executable directory and the exact
source SHA; the latter is optional, but necessary to identify a build):

```sh
for r in 1 2 3 4 5; do
  ./jubelle_jg1_bench bb --run "$r" --micro 10000 --edits 64 --source-commit "$sha" >> bb.jsonl
  ./jubelle_jg1_bench orch --run "$r" --micro 10000 --edits 64 --source-commit "$sha" >> orch.jsonl
done
```

The default sample counts are 10,000 micro-operations and 64 note
transactions per process; `--edits` is separately configurable because
the current general note validator is a full-document validation and can
take seconds. Five processes of 10,000 micro-operations are the
R-51 micro-benchmark run-set size, but 64 single-note transactions each
are only a **diagnostic sample**, not the R-51 full micro-operation
sample requirement. The optional smaller smoke runs above are not
statistically qualified.

### Timing intervals and verification

All timings use `std::chrono::steady_clock` and raw integer nanoseconds
(SPEC-900-R-31). One untimed operation warms each micro-operation; two
untimed pitch transactions warm the edit path and restore its initial
state. One clock-pair baseline is separately recorded; no clock time
is subtracted from any sample. Use the raw samples to recompute the
nearest-rank p50, p95, p99 and maximum (R-52); none is discarded (R-56).

- **JG1 generation / R-28**: entry into `generate` through return
  (including its full validator), measured once per process; not a
  parsed-stream open benchmark.
- **SPEC-001-R-194 / SPEC-002-R-160**: uncontended public
  `ModelDocument::acquire`, typed snapshot-handle copy, and underlying
  immutable `Score` value copy are timed separately. The copied/acquired
  objects are verified to refer to the same revision and shared note
  storage. Destruction is outside the measured intervals.
- **SPEC-002-R-159**: separately measure the runtime
  `snapshots::Document::publish` of a prepared revision holding a real
  JG1 Score; construct the draft before timing and pump reclamation
  afterwards. This is the uncontended, no-subscriber publication path,
  independent of transaction preparation. Revisions and payload identity
  are verified after each publication. Contended 16-reader / 1 kHz
  measurements are the separate snapshot runtime tests, not this harness.
- **SPEC-001-R-191**: choose the lowest eligible stable note ID in
  bar 150: pitched, monophonic, no ties in either direction, no written
  override or string assignment, away from MIDI limits. Alternately change
  its concert pitch by a semitone and restore it via one public
  `note_pitch` Set primitive. Time `ModelDocument::submit` only
  (apply, current full validator, summary, commit, publication and one
  subscriber's notification). Request construction, verification,
  subscriber consumption and reclamation are outside timing.
  Verify each publication, exact note identity/pitch, old snapshot
  immutability, one modified note in the summary and notification
  revision. An odd sample count is restored by an untimed transaction.
  The final complete canonical dump fingerprint must match the input,
  which must itself equal the existing 08b fixture fingerprint (64-bit
  regression digest, **not** R-21's SHA-256 corpus manifest).

### Memory intervals and what the numbers mean

The executable records process-wide OS readings and existing engine node
counters at the same defined points. The generated-model node delta is
`after_generate - before_generate`. For one measured edit, the only
superseded typed snapshot is retained while the cell's retirement queue
is collected; the difference in persistent live-node bytes before and
after releasing the old handle and collecting measures *that snapshot's
exclusive persistent-node storage*. Other temporary Score copies have
already been dropped. Idle points are taken after the configurable wait
(default ten seconds); the document is actually destroyed at close.
The persistent-node baseline must be restored after close.

- Linux: current process RSS from `/proc/self/statm`.
- Windows: current working set and private commit from process memory
  counters; macOS: resident and physical footprint from task VM info.
  An unavailable measurement is JSON `null`, never zero.
- `persistent_live_bytes`, `persistent_live_nodes`,
  `persistent_allocations_total`, and `persistent_allocated_bytes_total`
  are the existing core container allocation counters. These account
  nodes, including their inline values, but **not** all allocations made
  by values' vectors/strings, root metadata, transaction records,
  runtime handle bookkeeping, or allocator overhead. A zero persistent
  allocation delta does not prove zero general heap allocations. OS
  readings are process totals (including allocator retention, temporary
  validator/dump storage, test instrumentation, executable and libraries),
  not the accounted model category. The document's own runtime
  exclusive-byte bookkeeping is a lower-bound estimate, not a governor,
  and is deliberately not presented as measured bytes.

### Qualification limits

These are model/runtime-only, provisional JG1 diagnostics, with no
rendering, presentation, playback, history, file parsing or command
layer; no budget verdict or comparative speed claim. ORCH-40x300 is
the dense score, **not RD-1** (SPEC-900-R-18); BB-18x200 is RD-2.
R-190/R-191 specifically target RD-1 on reference hardware and cannot
be certified by this measurement. R-194 and R-159/R-160 remain open for
complete allocation accounting and contended/reference-machine tests.
R-44 is partial: OS snapshots plus persistent-node accounting, no
100-ms footprint sampling/peak, footprint calibration, full governor
by category, or five-run memory qualification. R-51/R-54/R-87 also
require full run sets, calibrated machine/conditions, two-level
bootstrap confidence intervals, machine fingerprint, environmental
sampling, exact corpus SHA-256 and a complete results schema; this
diagnostic JSONL intentionally does not claim those. Raw timings and
memory bytes are still retained per process. This standalone test
executable is provisional until integration into the headless CLI,
corpus freeze and calibrated measurement infrastructure. No changes
to performance budgets, CI gates or existing test acceptance criteria.

### Local execution evidence (23 Dec 2026; not reference hardware)

One process per document, 10,000 measured operations for each micro
metric and **four** measured note transactions per document (plus the
untimed warm-ups). Linux 6.18.64 x86-64 virtual executor, AMD EPYC 9V74
(reported 80-core CPU model; executor exposed nine logical CPUs),
9,967 MiB available total reported memory. Other workload, power mode,
thermal state, and machine conditions were not qualified. GCC Debian
14.2.0-19, C++20, direct build of the pinned library source list from
the core, model and snapshots CMakeLists, flags `-O1 -DNDEBUG
-DJUBELLE_CHECK_LEVEL=0 -DJUBELLE_SINGLE_THREAD=0
-DJUBELLE_SANITIZER_BUILD=0 -DJUBELLE_BUILD_FLAVOUR="Release"
-fno-fast-math -ffp-contract=off -pthread`; include paths
`src/core/include`, `src/model/include`, `src/snapshots`. Test and
benchmark translation units additionally used `-Wall -Wextra -Wpedantic
-Wconversion -Wsign-conversion -Werror`. The three libraries' 57 source
files were compiled to objects and archived with `ar rcs`; the test
executables were linked with the same adapter/model/core/snapshot
objects where applicable. CMake and Clang were unavailable, so these
were direct GCC builds, **not** CMake preset or reference Release
runs. The benchmark raw samples are retained in
`diagnostic-results-2026-12-23.jsonl` (two records; source_commit null
because they were taken before committing this exact harness).
No user score content is in those records.

Commands actually executed:

```sh
build-direct/jg1_tests
build-direct/jg1_model_tests
build-direct/jubelle_jg1_bench bb --micro 10000 --edits 4 --idle-seconds 10 > build-direct/bb.jsonl
build-direct/jubelle_jg1_bench orch --micro 10000 --edits 4 --idle-seconds 10 > build-direct/orch.jsonl
```

Both unchanged JG1 test executables exited 0 (both documents, all
existing readback and canonical byte-comparison checks); both optional
benchmark invocations exited 0. For both JSONL records, a separate
Python check sorted every raw sample series, checked exact counts and
recomputed every nearest-rank percentile and maximum, which matched
the reported summaries. Both start/end canonical fingerprints matched
the 08b pinned fingerprints. Four edit samples make the p95 and p99
the observed maximum, not reliable high-percentile estimates.

| Diagnostic (one process each) | BB-18x200 | ORCH-40x300 |
|---|---:|---:|
| JG1 generation, incl. validator | 0.857 s | 7.71 s |
| Acquire typed snapshot p99 / max | 91 ns / 105 µs | 110 ns / 21.8 µs |
| Copy typed handle p99 | 71 ns | 81 ns |
| Copy immutable Score value p99 | 31 ns | 40 ns |
| Publish prepared runtime revision p99 / max | 101 ns / 192 µs | 111 ns / 195 µs |
| Actual note-pitch transaction p50 / max | 337 ms / 549 ms | 3.86 s / 3.86 s |
| Generated model, persistent node bytes only | 99,945,992 B | 527,324,784 B |
| Superseded snapshot, exclusive persistent node bytes only | 84,520 B | 105,912 B |
| Process RSS after edits and 10 s idle | 172,724,224 B | 645,775,360 B |
| Process RSS after close and 10 s idle | 112,336,896 B | 583,323,648 B |
| Persistent live nodes / bytes after close | 0 / 0 | 0 / 0 |

The measured acquire/copy and isolated publish intervals are distinct
from the full edit transaction; the M01 snapshot micro-target (50 µs)
must not be used to disguise the edit latency. Even though local p99
snapshot values were small, some maxima exceeded 50 µs; this is *not*
a machine-qualified exit pass. The full edit path is slow and the
persistent-node-only footprint is large; even the measured exclusive
node bytes exceed 64 KB for each document, without counting all heap
allocations. These are concrete follow-up issues; further measurement
on designated reference machines and proper model memory accounting
are needed. The OS retained considerable RSS after close even when all
persistent nodes were released; no process-wide leak claim is made.
