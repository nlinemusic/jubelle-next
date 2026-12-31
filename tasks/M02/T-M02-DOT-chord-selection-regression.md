# T-M02-DOT · Independent chord-position regression
Owner assigned test-only ENV-I work from `c0e546278fe4f3bb4ef0414cf4877153312f17a4`
on `impl/m02-selection-chord-position`, published separately as
`test/m02-dot-chord-selection`. SPEC-023 v0.4 (R-65 C18, R-59..R-72,
R-81, R-87, R-166), SPEC-021 v0.8 R-018 and SPEC-001 v0.5 INV-018,
from pinned approved copies. AI-authored (GPT). No product source changes,
dependencies, legacy source, competitor code or scanner packages used.

## Executed, Linux direct GNU C++20 strict build

CMake unavailable locally; compiled existing core, snapshot, model and
selection CMake-listed sources with -std=c++20 -O0 -Wall -Wextra -Wpedantic
-Werror and linked both runners against unchanged objects.

| Runner | Actual |
|---|---|
| Existing selection_test | Pass, 1,022 assertions |
| New chord_position_regression_test | Pass, 65,738 assertions including fixture validation |
| New chord_position_regression_test spec-order | **Fail (exit 1), reproduced order issue below** |

New tests exercise original synthetic musical content:
- Four-note Bb trumpet and five-note Eb alto/baritone sax voicings; all 24
  and 120 possible entry permutations. Top, bottom, every rank, inner and
  out-of-range ranks. Singleton both edges, two-note octave doubles, incomplete
  voicing and rests. Same-pitch unison across concurrent voices; two
  identical spelled pitches within one chord invalid per SPEC-001 INV-018.
  Enharmonic equal pitches retain event order bottom-to-top as Astra's
  documented provisional [confirm] policy; spelling and enharmonic criteria
  distinguished.
- Explicit concert/written filters for trumpet (+M2), alto (+M6), baritone
  (+M13); full-event ranking unaffected by filtering or single-note selection.
  Event articulation, notated eighths, logical triplet length, overlapping
  voices, independent ranks on both sides of a tie, positive/negative grace
  criteria and default exclusion.
- Player/name/staff/bar/current-selection intersections, hidden staff opt-in,
  voice-filtered range, empty matches, invalid criteria. Find Next/Previous
  step through exclusive cursors, no wrap, scope retained.
- 192 bars, 2,304 chord events / 10,752 notes, three instrument staves;
  independently expected ordered edge IDs and unordered inner membership;
  repeated scans and rebuilt revision, per-player counts, stale selection
  refusal. Canonical dumps including allocator and save stamps unchanged
  after searches and selection application. Local large fixture creation,
  validation, indexing and checks 2.84 s (not a performance qualification).

## Defect for Astra: inner-note result and navigation order

**Confirmed existing evaluator enumeration-order gap; not a ranking/membership
failure.** SPEC-023-R-81 requires SPEC-021-R-018 order: time, staff, voice,
then pitch low to high. The first synthetic trumpet chord is concert Bb3, D4,
F4, A4, entered F4, Bb3, A4, D4. Scope is that chord event, criterion C18 inner.

Expected result **D4, F4**, Find Next starts D4, Find Previous starts F4.
Actual result **F4, D4**, Find Next F4, Find Previous D4. Both notes are
correctly matched, but output/navigation is entry-ID ordered. This reverses
traversal within an out-of-order chord. The existing index ordering key
uses event and ID rather than pitch for same-onset notes; Astra's README
already notes incomplete exact enumeration. No product changes made.

Reproduction with CTest:
```
ctest --output-on-failure -R 'SPEC-023 R-81 R-87 inner-note pitch order'
```
Or run `jubelle_chord_position_regression_tests spec-order`.
Both test cases registered normally. Second assertion is deliberately
**not disabled or marked WILL_FAIL**: this test branch is expected red until
the implementation owner resolves it. The first runner validates membership
independently and does not silently certify ordering.

## Remaining gaps

Windows/macOS not tested; no full M02 integration, UI/text query parser,
displayed pitch basis, C15 tie query or tied-chain length option, Unicode
name matching, real score inputs or >100,000-result throughput qualification.
Current provisional equal-semitone tie policy needs owner confirmation; tests
document it without making a product decision. C18 operates on each stored
chord event, not harmony assembled from independent instrument staves.
Singleton edges and tie policy follow the current provisional contract.
Claude owns review and copying scan; Astra owns implementation and any fix.
