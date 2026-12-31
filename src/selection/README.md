# Headless selection and structured Find & Select (provisional T-M02-03-selection)

Implemented from SPEC-023 v0.4 (Reviewed (agent), owner review pending) and
SPEC-001 v0.5, pinned at implementation base
`cf0a9b4d27232328b6662bd299974b7afe7701b7`. This is a deliberately
isolated first slice, not the completed milestone or full specification.

`jubelle::selection` is an editing-layer library with no UI or platform
dependency. An Index is built from an immutable model Score, revision and
view's real staff order/visibility. Each operation returns a fresh Selection
value (none/single/list/single-flow range); a range stores its anchor interval,
active ends, staff set and filter. Positions use exact model rationals with
end-of-bar anchors; outward snapping and atomic tuplet/tremolo extent
checks prevent accidental inward clipping. Inapplicable or stale requests
are refused. The caller supplies the prior Index for remapping and must
remap before publishing a value against a different revision.

## Covered slice

- Stable, distinct real IDs, list anchor/update operations, selection
  clear, filtered range enumeration, list/range conversion for placed
  events and notes, bar selection, event/bar/flow-edge extension and
  staff extension on the supplied visible staff order.
- New selections default to "All music"; all six named presets and
  opt-in layout/playback/link categories are modelled. Ties remain note
  properties (the filter is available for eventual command integration).
  Status text identifies non-default voices and categories.
- Remapping explicit IDs by liveness/successor hints, single-note host and
  onset fallback, stable bar anchors on insertion/deletion, rebar time
  clamping, staff and layout clipping. A reversed/reordered range is
  conservatively cleared rather than guessing a new block.
- Structured queries: targets notes, pitched notes, chords, rests, events,
  articulations, dynamics and any range-selectable object; AND criteria,
  OR values, criterion negation, validation, exact C2 voice, C3 pitch
  (written/sounding), C5 notated value, C6 individual logical length,
  C7 event articulation, C11 grace yes/no, C12 cue size, C17 chord size,
  and articulation/dynamic kinds. These support the four R-73 examples.
  Scope uses explicit live flow/bar/player/staff IDs plus exact ASCII
  player/instrument names, union within a part and intersection between
  parts. Current-selection scope uses filtered enumeration, with listed
  event children expanded. Evaluation is read-only, ordered and
  duplicate-free; counts include players and hidden staff matches.
  Selection application re-evaluates, combines into lists, and leaves
  the current selection untouched when no result survives.

- SPEC-023-R-87 (provisional): find_next steps forward or backward
  from a placed item ID, excluding that item. With no cursor, it starts
  at the corresponding edge. It stops without wrapping and reports
  zero or one hit. A chord's notes remain individually reachable.
  Callers retain the original selection for scoped searches. Arbitrary
  time positions between items and UI controls remain open.

- SPEC-023-R-65 C18 (provisional): select the nth note from either
  edge of a pitched chord, or all inner notes. Rank the whole event by
  sounding pitch, even within a partial selection. A lone note is both
  top and bottom. Equal pitches keep event order from bottom to top
  [confirm]. Mixed or unpitched events have no rank.

- SPEC-023-R-65 C4 and R-66: pitch classes ignore octave and use
  the explicit written or sounding basis. Exact spelling is the default.
  Optional enharmonic matching compares fractional semitones modulo 12.
  Displayed pitch and UI input remain pending.

- R-65 C8 finds dynamics at the same staff and onset, respecting
  optional voice restrictions. An empty kind set means any dynamic.
  C16 checks enclosing tuplets, optionally requiring exact written
  counts. Negation finds events outside tuplets.
- C23 and R-66 compare written or sounding notes with inclusive
  score-defined instrument ranges. Comfortable stands for amateur
  [confirm]. Missing ranges are unknown even under negation. Catalogue
  defaults and displayed pitch are still pending.
- R-81 and R-87 enumerate notes of a chord low to high for search
  and navigation. Equal sounding pitches use ID as a stable tie-break.

## Deliberately incomplete

- Compound ranges, alias resolution and cycling, view notification and
  transaction/history integration, command-specific owner deduplication,
  clipboard/paste and serialization are not implemented by this slice.
- No beat/system/page units, arbitrary target interval navigation or
  complete whole/similar selection operations. List-to-range refuses
  multi-flow or unplaced/zero-duration seeds rather than guessing.
- Enumeration uses deterministic flow/time/staff/voice/event/pitch/ID ordering and
  stored range-selectable kinds; exact complete command enumeration and
  all SPEC-021 ownership/overlap policies await integration. Other stored
  selectable kinds, per-position hidden staff state and full layout
  semantics still need coverage.
- No text query parser, saved queries, Unicode NFC/case folding, displayed
  bar labels/rehearsal-mark scope resolution, displayed pitch basis,
  tie-chain lengths, all remaining criteria/target classes, or async
  cancellable count jobs. Non-ASCII name criteria are refused rather than
  silently treated as a broader query. The structured evaluator accepts
  only the supported criterion types; newer versions are refused.
- Index construction and range work currently scan the model's immutable
  indexes; performance bounds R-23, R-50 and R-150–R-154 are not qualified.
  Exact cross-platform ordering/large-result budgets and the complete
  T-23-30 golden suite remain future work.

## Verification

`tests/selection/selection_test.cpp` is a standalone CTest executable
requiring only the model/core libraries. It constructs its own model,
checks complete document invariants, and exercises selection/filter
presets, grace/tuplet boundaries, staff extension and gapped staff sets,
remap/deletion and stable end anchors, stale guards, the four R-73 queries,
pitch relations, logical vs notated durations, scopes and combination
modes, and unchanged score equality. These are targeted subsets of
T-23-01, T-23-02, T-23-05, T-23-06, T-23-09, T-23-30 and T-23-32,
not claims that all their required cases pass.

### Structured notation filters (Dot, provisional)

The notation_filters module extends existing target and criterion enums with
separate attachment/spanner/rhythm predicates. Existing variant alternatives
and target values retain their ordinal on this branch. Do not use raw ordinal
values as persistent IDs; the registry/serialization belongs to Astra.

- Ornaments and fermatas: select actual attachment IDs, or match the owning
  event and all its notes (event-level only, R-71). FermataCriterion accepts
  the six fermata kinds; empty means any fermata. Exact ArticulationCriterion
  remains available for every model articulation kind.
- Breath marks/caesuras: select actual staff-position marks, not nearby
  notes. Arpeggios: select event attachments and cross-staff arpeggio
  spanners; the event-level criterion applies to attachments only.
- Tremolos: direct target selects the real event, two-note container or
  cross-staff spanner, never a derived glyph. Musical targets can match an
  event's single-stroke/buzz property, its two-note container or the two
  actual anchored cross-staff endpoint chords. Optional strokes are 1–5.
- Octave, pedal and trill line targets select their real spanner IDs.
  UnderLineCriterion tests the onset against half-open spans on its own
  staff and voice, independent of scope clipping; overlapping spans
  coalesce and results remain duplicate-free. Direct bar scopes match starts. Current-range scope uses existing
  filtered enumeration and requires full line containment; the end may
  equal the range boundary.
- Lyrics, chord symbols and rehearsal marks select actual attachments.
  ExplicitRehearsalLabelCriterion supports only stored printable ASCII
  labels (equal/contains/prefix; ASCII case fold unless match-case).
  Automatic or non-ASCII marks are inapplicable, including under negation.
  This is explicitly not full R-65 C20: the display-text resolver (automatic
  rehearsal labels, rendered/transposed chord symbols, text runs) and
  Unicode NFC/default folding are not yet supplied. Do not map the generic
  C20 parser to the restricted criterion.
