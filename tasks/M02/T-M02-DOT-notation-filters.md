# T-M02-DOT — Notation, rhythm, lines and text selection (phases 2–6)

Owner-directed ENV-I AI-authored GPT work from Dot's selection filter
branch 59f1d3b66cc7e4cba4263523ca85515de305aec0. Phase 1 independent jazz
test branch (603eea2963abbb8d36418ba5ae38480ad389945d) is separate and
passed 485 checks on Astra's 8134f36. No changes to Astra branches or
dedicated Jazz Turn/Shake production implementation, parsing,
serialization, performance optimization, licensing or dependencies.

Specs: SPEC-023 v0.4 reviewed provisional R-65 C1/C7/C9, R-61/R-62/71/74/75,
R-81/87/89; SPEC-021 v0.8 R-018 start/whole-containment rules;
SPEC-001 v0.5 approved R-061/062/066/068/069/070/074/075/077/084/085/086/087.
Pinned SHA-256 hashes in module/test PROVENANCE.json.

| Phase | Result |
|---|---|
| 2 | Ornament (all eight), fermata (all six variants, ANY class and exact), breath/caesura (all six), arpeggio (all five directions; direct cross-staff spanner), existing exact articulation enum coverage (all 23 kinds). Actual attachment IDs distinct from event/note matches. |
| 3 | Single strokes vs buzz, same-staff two-note container, cross-staff tremolo spanner; optional 1–5 strokes; note/event membership in the container or cross-staff anchored events. |
| 4 | Octave, pedal, trill line direct targets; octave/pedal subtype filters; under-line onset coverage by staff/voice with exact half-open endpoints, crossing bar and search scope, overlapping intervals. Direct bar scopes select starts; current-range scope respects filtered full containment, including an endpoint equal to range end. |
| 5 | Lyrics, chord symbols, rehearsal marks as real attachment IDs. Explicit stored ASCII rehearsal label search equal/contains/prefix, case-sensitive option. C20 full Unicode/display text deliberately deferred (see limitations). |
| 6 | Independent synthetic fixtures, combined/negated filters, name scope, hidden counts, current-selection, navigation, repeated deterministic read-only evaluations, fresh/foreign selection, named structured query reused on another document. Portable saved-search acceptance vectors for Astra, not a serialization schema. |

## Integration boundary

Separate notation_filters.h/.cpp/private header and minimal shared dispatch
in selection.h/query.cpp/CMake. Review must reconcile appended CriterionValue
alternatives with Astra's independent beats/ties/jazz/phrasing branch; retain
stable semantic IDs and do not serialize enum indices. Keep both predicate
families. Existing simple filters are unchanged. Current range uses the existing filtered enumeration, including
full containment, without changing shared range operations. No integration performed.

## Limitations

- Full C20 requires Unicode NFC/default folding and a displayed-text service.
  ExplicitRehearsalLabelCriterion intentionally tests only stored ASCII labels;
  auto labels and Unicode labels are inapplicable even under negation.
  Lyrics and chord symbols have direct selection, not text searches here.
  Rendered/transposed chord symbol text, rehearsal automatic numbering,
  Unicode names and catalogue family/type scoping remain for integration.
- Saved-search JSON manifest is hand-authored acceptance data for the future
  serializer/parser. No persistence implementation or round-trip claim.
- Cross-staff arpeggios are directly selectable spanners, not event-level C7
  attachments. Time-anchored line coverage uses model staff/voice/flow
  and layout scope, not visual placement or drawn line extensions.
- Large fixture is not the SPEC-023 R-88 >100,000-result qualification or
  a performance benchmark. No local Windows/macOS or sanitizers.
- Claude retains final review, integration and scanning.

## Verified results (31 December 2026)

Direct GNU C++20 Linux strict compilation (-O0 -Wall -Wextra -Wpedantic
-Werror) against identical core/model/snapshot trees from the exact base.
- New notation suite: **39,808 checks passed**, including all stored
  ordinary articulation/ornament/breath/arpeggio enums, direct and event
  targets, cross-staff and same-staff tremolos, overlapping lines,
  exact half-open endpoints, bar/current-range containment, voice/hidden
  scope, text label matching, invalid values, combination/negation,
  forward/backward navigation, two document-local ID spaces, immutable dumps.
- Large fixture: 256 additional bars, 2,048 added chord events and
  6,144 added notes. Reusable name-based ornament/top-note query finds
  512 notes, repeated eight times in identical order; result selection
  and canonical document preservation verified.
- Existing selection suite: 1,460 checks; prior simple filters: 518 checks.
- Independent Dot chord-regression suite locally reused from abdfac7:
  65,738 checks, plus prior spec-order regression, passed.
- Clean-room guard and PR-tier provenance checker: 9 passed/9 expected
  skips. CI native/other configurations not yet verified.
- No defect reproduced in Astra's Jazz Turn/Shake implementation. The
  independent tests confirmed current range enumeration already requires
  full containment, while bar-ID scope uses starts; no rewrite of
  shared range operations was needed.
