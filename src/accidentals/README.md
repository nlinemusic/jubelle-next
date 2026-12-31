# Headless accidentals and spelling (WP-M06-ACCIDENTALS-001)

Proprietary Jubelle Next, provisional SPEC-040 v0.3. This library does
not edit model objects or draw notation. All pitch/time operations use
integer and checked exact rational arithmetic; there is no font or
third-party runtime dependency.

## Integration entry points

- `spelling.h`: line-of-fifths position, standard/custom/open signature
  alteration, written key (including per-change override and suppression),
  written/displayed pitch and inverse entry conversion with a written
  override when needed. The spelling service takes onsets in the
  caller-selected concert or written key domain, in exact meter-group
  beats; step time looks backward, batch also resolves a chromatic note
  toward the following diatonic neighbour. Chords use bounded candidate
  fifths sets, exact dispersion and a deterministic tie-break.
- `accidentals.h`: geometry-free staff-bar input with already presented
  notes, controls, settings, and bounded previous-bar context. Resolve
  required signs on each shared staff across voices, then courtesy reasons,
  user overrides, glyphs, tie-restatement candidates and proofread flags.
  Inputs must put cross-staff notes on the printing staff and supply exact
  beats; partner staff-bars from the same bar enable piano and same-onset
  instrument courtesy. Context merges are deterministic, including
  disagreements; a partner's enabled rule can require retaining bounded
  data on a staff whose own courtesy switch is off.
- `state_at`: reader state immediately before notes at an instant; absent
  slots use the returned key. `would_show` on the resolved note ignores
  the user visibility override while `shown` honors it. `at_system_start`
  consumes a tie candidate after breaks, independently of courtesy.
- `score_resolver.h`: immutable-model convenience adapter for a complete
  flow and layout, using only public ObjectRef, ContentIndex, BarMap, key
  and spanner services. It derives staff/instrument, written-key domain,
  grace positions, local/global meter, clef/line controls, cross-staff and
  real mirror content, and follows tie-chain roots. Per-staff settings are
  passed explicitly; no registry or engraving pipeline modifications.
- `resolved_dump`: G10 stable text, bar order as supplied, staff and notes
  canonically ordered; displayed pitch, reason, enclosure, glyph and
  warning/restatement flags.

## Explicit provisional choices and boundaries

Required accidentals default to plain signs, carry through all voices on
the same staff and octave until the barline, reset at key changes, retain
state at clef changes, and conflict altered slots at octave-line boundaries.
Identical simultaneous attacks share one required sign in canonical
voice/pitch/ID order; different simultaneous alterations conflict the slot
and every attacking note gets a sign. A tie continuation does not change
reader state or acquire a required sign, including a simultaneous clash;
this follows R-40 item 7 and is called out for review against item 6.

Default courtesy switch **off** pending Q-040-01. Standard values: one bar,
same octave/staff, after grace and cancellation-hidden key changes.
Thorough adds two bars, other octaves/staves and after clef changes.
Both leave parentheses off. Cross-instrument same-onset rule off by default;
explicit user overrides win even when they hide/enclose a required sign
(proofread flags). Tie system-start restatement plain; keyless written
simplification on. Chord avoidance margin three positions. Catalogue
transposition tie side follows R-31. The 8va sounding-to-display direction
subtracts the octave count; octave clef direction is treated as display
shift only where an instrument octave transposition does not already
account for it. These are review/confirmation points, not new owner policy.

The caller's planned S0 layer supplies condensed/derived presented staff
sets, resolved visibility/style and incremental scheduling. The pure
staff-bar API has no later-bar input; complete-flow adaptation is a
convenience/reference path, not an incremental performance qualification.
Tie roots are derived by the adapter; S0 integration should carry the
non-default continuing tie spellings in its context. Other-staff beat
distances assume compatible meter-group coordinates; changed rule settings
require recomputing bounded entry contexts. Repeat-aware and system-break-
only courtesy (M07), full proofreading queries, automatic style/engraving
registry descriptors/live examples, MusicXML and edit commands remain
with their owning modules. Fallback glyphs flag the unsupported exact
tuning for caller aggregation. Custom key accidental display is supported;
automatic input spelling is 12-tone standard/open by design.

All new fixtures are independently authored. No files or code from
unapproved sources or dependencies entered this module.
