# WP-M06-ACCIDENTALS-001: headless accidental engine

**Status:** implementation and local tests ready for Claude's review.
Owner-authorised OD-948. Dot (GPT), ENV-I, 31 December 2026.
Branch `impl/m06-dot-accidentals` from exact M01 candidate
`f9084a2fc830ceadda5272c623724bc23d0352ad`.
Owner handoff: `jubelle-next-specs/handoff/dot/WP-M06-ACCIDENTALS-001.md`.
Read CLEANROOM.md and pinned SPEC-040 v0.3 (reviewed-agent provisional),
SPEC-001 v0.5 approved, SPEC-900 v0.6 and SPEC-901 v0.5.
Hashes verified against PROVENANCE.md; detailed module/test provenance
records. Only the new src/accidentals and tests/accidentals modules,
task record and top-level build registration changed. No dependencies,
legacy material, scanner packages, integration, merges or force-pushes.

## Implemented headless scope

- R-01, R-03/04, R-10..15, R-30..35: exact spelling service in explicit key
  domain, chromatic approach/resolution, moving centre, chord candidate
  sets, deterministic tie-breaks, written key simplification/override,
  octave transpositions and inverse entry with necessary override.
- R-40..44, R-50..55, R-60..62, R-70..72: shared-staff reader state,
  bar and mid-bar key resets, octave and grace handling, simultaneous
  clashes, tie continuation/restatement, courtesy rule order and
  horizon, partner staff and concert-pitch clash, required signs,
  override locality, exact rational alterations, glyph/fallback flags.
- R-80..82, R-83 partial, R-85: pure staff-bar service, bounded context,
  context merge, state query, immutable full-flow adapter on new ObjectRef
  model, per-note hidden/enclosed/stale override flags, unusual-spelling
  helper and G10 dump. No drawing or score mutation.

## Test results

All goldens are **verified** (SPEC-901-R-38); checker/author: Dot (GPT)
against pinned SPEC-040, independent conventional fifths/accidental order
tables, explicit hand-written musical expectations and original synthetic
fixtures, not captured from implementation output. The G10 example is
committed next to the tests; test runs never rewrite it.

- GNU C++20 Release (-O2 -DNDEBUG): **664 golden cases, 40,741 checks**.
  Includes 210 major/minor written-key cases, 105 standard key-letter
  entries, 217 theoretical key-letter entries, 35 fifths spellings,
  additional hand-checked spelling/bar/courtesy/model cases and thousands
  of inverse entry/key-window checks. Actual ObjectRef score fixtures
  include concert/transposed views, tie across written key change,
  cross-staff note, standard mirror, canonical score preservation.
- Release: **100,000 independent seeded reader/property cases,
  20,697,105 checks**, seed 71110731112486. Random keys, exact quarter
  tone alterations, voices, simultaneous unisons/clashes, hidden notes,
  grace notes, tie continuations, octave boundaries/key changes,
  pure courtesy addition, override locality, reversal/determinism,
  pitch and written-entry roundtrip. Independent reader uses conventional
  signature order rather than the production fifths mapping. Includes
  required-sign minimality for unambiguous non-clashing attacks.
  Local release run about 6.5 s; NOT a SPEC-900 reference-machine benchmark.
- Strict GCC warnings include -Wall -Wextra -Wpedantic -Wconversion
  -Wsign-conversion -Werror for new code. Release and Debug test targets
  registered in CMake. This environment lacks CMake; direct equivalent
  builds against current model/core/snapshots source lists used.
- PR-tier provenance and guard results recorded below; no similarity scan.

## Owner questions and integration limits

Q-040-01: courtesy master switch remains OFF pending owner approval;
recommend Standard on for new scores. Q-040-02: Standard one bar,
same octave/staff, after grace and hidden-cancellation key; Thorough two
bars, other octaves/staves and after clef; parentheses off. Q-040-03:
manual hide/brackets on required sign kept and flagged. Q-040-04:
other-instrument same-onset reminder offered, off by default. Q-040-05:
new-system tie restatement plain, option parentheses/none.
C-040-03 chord avoidance margin 3; C-040-04 written key tie flat for
positive shift, sharp for negative, keep original side at zero;
C-040-05 keyless simplification on. C-040-08 glyph names exactly those
listed by approved pin, independent font verification pending. C-040-09
custom/microtonal keys beyond scope of automatic 12-tone spelling.
C-040-10 clef octave versus transposition and clash/tie precedence
(see README), other-staff beat grouping if incompatible meters.
C-040-14 absolute performance budgets unqualified.

Remaining coordinator work: resolve actual style/layout and condensed
staff presentation, incremental planner/context tie-spelling carry,
full proofreading integration, M07 system-break-only rule, full
repeat-aware handling, MusicXML and editing hooks, owner-rendered
examples and benchmark/reference-machine qualification. Public bar
service is independent of all those layers. Full SPEC-901 milestone
million-case qualification not claimed; owner handoff 100k minimum
met. Native Windows/macOS and sanitizer CI pending. Claude reviews,
integrates and scans; no owner data or external implementation consulted.

Final local Debug run: **664 golden cases / 40,741 checks**, **10,000
seeded property cases / 2,069,654 checks**, passed. Final Release numbers
above passed on the same source. Clean-room guard clean; PR provenance
9 passed / 9 expected skips. No protected-material copying scan was
performed by Dot.
