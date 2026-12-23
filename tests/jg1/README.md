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
