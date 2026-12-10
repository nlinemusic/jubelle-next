# SPEC-033: Notes, chords, accidentals placement and rhythm shaping

| Field | Value |
|---|---|
| ID | SPEC-033 |
| Title | Notes, chords, accidental placement and rhythm shaping: the S0 decisions (beam groups, stem directions, rest positions in several voices, grace groups, tuplet display, tie directions) and the S1/S4 shapes (noteheads, seconds and unisons, ledger lines, stems, flags, beams, rests, dots, accidental stacks, tuplet brackets and numbers, tie endpoints, clefs, key and time signatures, barlines); the stage contracts of S0 and S1; the services M04 needs; registry settings, targets and tests |
| Status | **Reviewed (agent)** |
| Version | 0.3 |
| Date | 9 Dec 2026 (0.1, 0.2); 10 Dec 2026 (0.3) |
| Authoring session | `sessions/2026-12-09-A-SPEC-033-notes-chords-rhythm.prompt.md`, fresh specification agent |
| Reviewers | R21 (fresh agent, not the author; `reviews/SPEC-033-review-R21.md`), 9 Dec 2026 |
| Roadmap | order 20; milestone **M06** (ROADMAP §M06: notes, rests, chords, accidentals, stems, flags, dots, beams including cross-staff, ties, nested tuplets, grace notes, clefs, keys, meters, barlines, multiple voices); feathered beams and tremolo strokes M07 (ROADMAP §M07, NOT-052, NOT-038) |
| Depends on | SPEC-001 v0.4 **Approved (owner)** (R-032, R-034, R-035, R-036, R-041 to R-043, R-045 to R-054, R-057, R-059, R-060, R-062, R-089, R-120, R-121, R-213; OD-901); SPEC-030 v0.2 (R-01, R-02, R-03, R-06, R-09, R-10, R-11, R-17, R-19 to R-21, R-30 to R-33, R-40 to R-45, R-100, R-104, R-105, R-109, R-110 EQ-01, EQ-02, EQ-08, EQ-09, EQ-16, EQ-17, R-112, §5.9, Appendix A); SPEC-032 v0.2 (R-01, R-10 to R-14, R-23 to R-26, R-43, R-47, R-68, R-70, PT-032-01, PT-032-04, PT-032-10); SPEC-040 v0.2 (R-40 to R-43, R-60, R-71, R-80, R-81, R-82, C-040-06, C-040-15); SPEC-031 (R-19, R-21, R-29, R-31, R-33, R-34, R-35, R-76, R-87, R-98, R-100, R-103, R-104, R-126); SPEC-050 (R-01, R-03, R-10 to R-13, R-25, R-36); SPEC-012 (R-53, R-67, R-73, R-109, C-12-07); SPEC-021 (R-043); SPEC-900; SPEC-901 (R-50, R-54, R-55, R-58, R-69, R-74) |
| Feeds | SPEC-034 (shapes, column extents, rods, system-start extras), SPEC-035 (vertical envelopes and height bounds, cross-staff beam demands, clef/key/meter shapes for courtesy items), SPEC-036 (tie endpoints and directions; slur endpoints use the same anchors), SPEC-037 (articulation anchors), SPEC-038 (structural intended contacts and clearances), SPEC-041 (stem and beam rules reused for slash and percussion), SPEC-012 and SPEC-013 (notation-resolver services), SPEC-082/083 (shared-staff voices), SPEC-094 (Style pages) |
| Inventory items covered | **Primary:** NOT-004, NOT-005 (display), NOT-006 (display), NOT-007, NOT-021 (display), NOT-036 (display), NOT-042, NOT-043 (cue size display), ENG-006, ENG-007 (tie part), ENG-083 (no accidental or dot collisions; beat 3 visible; beaming by beat), ENG-084, ENG-097 (cue and grace sizes as settings), ENG-001 and BUG-002 (layout side), EQ-02 (class A), EQ-08, EQ-09 (placement), EQ-16, EQ-17 (tie endpoints). **Shared:** NOT-009, NOT-010, NOT-011 (shapes; courtesy placement SPEC-035), NOT-023 (single-bar rests; multi-bar rests SPEC-034), NOT-038 and NOT-052 (geometry here, M07), NOT-051 (stacking of microtonal glyphs), NOT-084 (beaming under local meters), ENG-008 (anchors only; placement SPEC-037), ENG-043 (beam and stem rules as rule-targetable settings), ENG-046 (structural part of the intended-contact table), ENG-055 (accidental parentheses are part of the note). |

## 0. Summary for the owner (plain language)

This document fixes how Jubelle Next draws and arranges the notes themselves: noteheads, stems, flags, beams, rests, dots, ledger lines, the accidentals in front of a chord, tuplet brackets and the direction of ties. Which accidentals print is decided by SPEC-040; this document only places them.

The main choices, and why:
1. **Rhythm reads by the beat.** Beams follow the time signature's beats, never hide beat 3 of 4/4, and follow your beam overrides exactly. Each time signature has an editable beaming table (§5.4).
2. **Stems follow the staff position** (up below the middle line, down above it), and in two-voice writing voice 1 goes up and voice 2 down; your stem overrides always win (§5.3).
3. **Beams are placed the way engravers place them:** slanted with the music but gently, never leaving a thin white wedge against a staff line, with no stem shorter than a stated minimum (§5.5). This is checked by a program on every test page.
4. **Accidentals in chords are stacked the standard way** (top accidental first, then the bottom one, then working inwards), as close to the notes as the symbols allow, with no overlaps (§5.8).
5. **Seconds, unisons and dots** follow the standard rules: the lower note of a second on the left, shared noteheads where two voices sing the same note, dots always in spaces (§5.2, §5.7).
6. **Every symbol is drawn at the exact proportions its font defines.** Nothing is ever squeezed to fit; when space is short, symbols move instead (the guard against the "squished symbols" problem you reported, BUG-002) (R-13).
7. **Everything is a setting** with a name, a default and a range, and the beam and stem rules can be set per instrument or family by engraving rules (e.g. "flat beams for repeated notes in the drums") (Appendix A).
8. **Import needs a small part of this early:** MusicXML import (M04) uses the beam-grouping and stem-direction functions defined here, so it can keep only the beaming that differs from Jubelle's own (§5.15).

Questions for you are in §10.1 (four, each with a proposed default). Proposed changes to the approved score model are listed separately in §10.3; none is needed for M06.

---

## 1. Scope and non-goals

### 1.1 Scope
1. S0 sub-step (3) (S-030-R-11): beam groups and secondary-beam breaks, stem directions, rest positions in several voices, grace groups, tuplet display decisions, tie directions; the S0 stage contract as lead (S-030-R-11; S-032-R-70) (§5.1, §5.3, §5.4, §5.6, §5.9, §5.10).
2. S1 shapes of the M06 structural elements: noteheads, chord arrangement, ledger lines, unbeamed stems, flags, rests, dots, accidental stacks, grace and cue sizes, clefs, key signatures, time signatures, barlines; the S1 stage contract as lead (§5.2 to §5.8, §5.12).
3. S4 sub-step (2): beamed stems and beams (including cross-staff and across system breaks), tuplet brackets and numbers, tie endpoints (§5.5, §5.9, §5.10).
4. The structural part of the intended-contact and clearance tables (C-030-04) (§5.13); articulation anchors for SPEC-037 (§5.11).
5. The notation-resolver services M04 needs (SPEC-012 C-12-07) (§5.15).

### 1.2 Non-goals (and where they go)
| Topic | Owner |
|---|---|
| Which accidentals print; spelling; tie restatement decisions | SPEC-040 |
| Multi-bar rests: grouping (S0.1), the H-bar, its number, its width | SPEC-034 (this spec supplies only the single whole-bar rest, R-40) |
| x positions, rods' use, column alignment (EQ-03), line breaking | SPEC-034 |
| Staff distances, courtesy clefs, keys and meters at system ends, system furniture, spans of barlines across staves | SPEC-035 |
| Tie and slur curve shapes (`ties.shape.*`), slur placement | SPEC-036 (an M06 provisional tie shape is in Appendix D) |
| Articulation, ornament and fingering placement (incl. ENG-089 inside/outside slurs) | SPEC-037 (this spec supplies anchors, R-80) |
| Collision handling of class B and C items (S6) | SPEC-038 |
| Tablature, percussion noteheads and maps, slash notation | SPEC-041 (they reuse this spec's stem and beam rules) |
| Rhythm *writing* (how durations are split and tied when entered, DN-30) | SPEC-021 |
| Cue-note derivation from cue spanners (M R-089) | SPEC-080; this spec draws events at cue size |

## 2. Inputs used
**Owner's requirements and decisions:** `inputs/user/2026-11-14 Requirements (authoritative).md` §2 "Custom engraving controls" ("Custom rules for beams, ties, slurs…", "More control over positioning of notation elements"); `inputs/user/2026-12-01 Jubelle Next - Begin the Independent Development Process.md`, "Music notation and editing" ("Rhythms, rests, ties, tuplets, beams…", "Multiple voices") and "Engraving and layout" ("Beam, slur, tie, and articulation placement"; "Symbol-related issues"); `inputs/user/2026-12-01 Owner messages (verbatim).md` 17:31 and 17:36 (symbols "all squished", BUG-002); `DECISIONS.md` Part 3 (OD-901: SPEC-001 v0.4 approved; Q-03 eight voices in the model); DN-07 (development font Bravura); DN-30 (not decided here).
**Screened inputs:** `inputs/screened/feature-brief.md` (FB) §B (fonts, BUG-002), §K (cue and ossia sizes), §N item 2, §S "Notes and rhythm" (spacing, no accidental or dot collisions, beat 3 of 4/4, beaming by beat and metre, stem directions by staff position, voices up and down, two-voice rests kept clear), §AA (rule-controlled "stem direction in beamed groups", "beam across rests", "flat beams for repeated notes"; exact-outline overlaps; "courtesy-accidental parentheses are part of the note outlines").
**Repository:** the specifications in the header; `ROADMAP.md` §M04, §M06, §M07; `FEATURE_INVENTORY.md` (IDs cited).
**Public literature** (practices restated in our own words; no text or figures copied):
- Elaine Gould, *Behind Bars: The Definitive Guide to Music Notation* (Faber Music, 2011), Section I "General Conventions": ch. 1 "Ground Rules" (noteheads, stems, tails, beams, ledger lines, rest symbols, barlines); ch. 2 "Chords – Dotted notes – Ties" (adjacent-note chords, unisons, double-stemmed writing, dotted unisons, tie direction for single notes, chords and double-stemmed writing, open ties); ch. 3 "Accidentals and Key Signatures" (placing, arranging accidentals for chords, accidentals in double-stemmed writing, key-signature order and spacing, key changes, microtones); ch. 5 (grace notes); ch. 6 "Metre" (beaming according to the metre, grouping inner beams, horizontal position of rests, beaming across rests); ch. 7 "Tuplets" (numeral, bracket, placing, tuplet beaming, tuplets within tuplets); ch. 8 (tremolos). Chapter titles checked against the publisher's table of contents (web, below); statements of practice are from general knowledge of the book and marked `[confirm]` where a number matters (C-033-01).
- Ted Ross, *The Art of Music Engraving and Processing* (1970): chapters on noteheads, stems, beams (beam positions relative to staff lines: sitting, straddling, hanging; slant by interval), accidentals, dots, ties.
- Gardner Read, *Music Notation: A Manual of Modern Practice* (2nd ed., 1969): chapters on stems, beams, rests, accidentals, ties.
- Steven Powell, *Music Engraving Today* (2002): beams, accidental stacking, multiple voices.
- Helene Wanske, *Musiknotation* (1988): sections on stems (Hälse), beams (Balken), accidentals (Vorzeichen).
- Music Publishers Association, *Standard Music Notation Practice*, as restated in FB §S.
**Standard:** SMuFL 1.4 (glyph names, registration, anchors `stemUpSE`, `stemDownNW`, `splitStem*`, `cutOut*`, `graceNoteSlash*`, `numeralTop`/`numeralBottom`, `opticalCenter`; engraving defaults), through SPEC-031.
**Web pages fetched:** `https://behindbarsnotation.co.uk/contents/toc.pdf` (Gould's table of contents, chapter and section titles only). No other page was fetched; SMuFL names are taken from SPEC-031 and its `[confirm]` C-031-01.
**Not used:** the source code, internal names or algorithms of any notation program. The beam-placement search (§5.5) and the accidental-stacking procedure (§5.8) are designed here from the literature's stated rules; the reasoning is given with each.

## 3. Design principles (the reasoning)
- **DP1. Decide in steps, draw in quanta.** All S0 decisions are made on integer **staff steps** and exact rational times, never on glyph sizes (S-030-R-06). *Reason:* exporters and proofreading need the decisions without fonts, and a font change must not change which way a stem points.
- **DP2. Every rule is a total, ordered procedure with a data tie-break.** The literature states tendencies ("usually", "preferably"); each is turned into a procedure that always gives one answer, with ties broken by staff position, then voice, then element ID (S-032-R-68 item 6).
- **DP3. The font is the authority for shapes** (SPEC-031 FP1; S-030-R-32). Widths, anchors, cut-outs and line weights come from SPEC-031's metrics interface; only distances *between* symbols are style settings.
- **DP4. Never squeeze, always move.** A glyph is never scaled to fit a space; symbols move, columns widen, stems lengthen (R-13; BUG-002).
- **DP5. Constraints first, then preference.** Placement problems with several acceptable answers (beams, accidental columns, rest positions) are solved as: enumerate candidates on a fixed grid, discard those that break a hard rule (collision, white wedge, minimum stem), pick the one with the lowest integer cost. *Reason:* it is deterministic, testable rule by rule, and the hard rules are exactly the EQ checks.
- **DP6. Overrides win and stay local** (S-030-R-50; M R-121): an override changes its own item and is an input to the rules for the others, never the reverse.

## 4. Concepts and definitions
| Term | Meaning |
|---|---|
| **Staff step** (step) | Half a staff space. Step 0 is the middle line of a five-line staff; positive is upward; lines are even steps (−4, −2, 0, 2, 4 on five lines). For staves with other line counts, step 0 is the middle of the staff and lines are at the even steps the staff type defines (SPEC-041 for 1-line and tablature staves). y in quanta = −step × 512 q × (staff size), relative to the middle line (y downward, SPEC-050-R-03). |
| **Event column** | The events of one staff that start at one onset (all voices, excluding grace notes), with their noteheads. |
| **Anchor x** | The x of an event's **principal column**: the left edge of the noteheads that lie on the normal side of the stem (R-14). S1 gives every item's x relative to it; SPEC-034 aligns anchors (EQ-03). |
| **Normal / displaced side** | In a chord, noteheads on the side of the stem usual for its direction are on the **normal** side (left of an up-stem, right of a down-stem); heads moved across the stem for a second are **displaced**. |
| **Beam-side note** | Of a chord, the note nearest the stem end (highest for up-stems, lowest for down-stems). |
| **Beam group** | Consecutive events of one voice joined by a primary beam. **Level** k ≥ 1 is the k-th beam (8th = 1, 16th = 2…). A **subgroup** at level k is a maximal run of the group's events all having ≥ k beams and not broken at level k. A **hook** (fractional beam) is a level-k beam on one event alone. |
| **Beam pitch** p | Distance between the outer edges of successive beams: `engraving.beamThickness` + `engraving.beamSpacing` (SMuFL defaults 0.5 + 0.25 = 0.75 sp; SPEC-030 §5.9). |
| **Sit / straddle / hang** | A beam whose edge rests on a staff line from above (sit), whose centre is on the line (straddle), or whose edge hangs from the line below it (hang) (Ross). |
| **White wedge** | A gap between the ink of a beam and of a staff line, inside the staff, that is positive but thinner than `beams.minWedge` (EQ-16). |
| **Voice role** | For an event at its onset: `single` when no other voice of the staff has a visible note or rest in the stem-direction scope (R-21), else `upper` or `lower` by the voice's direction (odd up, even down, SPEC-021-R-043) or its overrides. |
| **Effective scale** f | Exact rational: staff size factor (M R-120) × `staff.cueScale` if cue × `staff.graceScale` if grace. Every glyph of the event uses E = round(4096 × f) (SPEC-031-R-126); every length setting of `scale: staff` for the event is multiplied by the cue/grace part of f as well. |
| **Stack** | The accidentals of one event column (all voices), arranged in front of it (§5.8). |
| **Resolved notation** | S0's output per staff-bar (S-030-R-06), listed in R-03. |

---
## 5. Normative requirements
"M R-nnn" is SPEC-001-R-nnn; "S-030", "S-032" abbreviate SPEC-030, SPEC-032. All lengths in settings are `length.sp`, scale `staff` (S-030-R-41 item 12), unless stated; Appendix A lists every setting with its range and source.

### 5.1 Stage contracts (S0 and S1 as lead; S4 sub-step 2)
*Answers S-032-R-70 for S0 and S1, C-032-03 and C-040-06 (context), C-032-14 (system independence), SPEC-031-R-33 (derived anchors, Appendix C).*

**SPEC-033-R-01 S0 declaration.** As lead of S0 (S-030-R-11), SPEC-033 declares S0.2 and S0.3 to run per **staff-bar** of a presented staff, as S-032-R-10 states, with SPEC-040-R-80 for sub-step (2). For sub-step (3):

| Item | Declaration |
|---|---|
| Unit | staff-bar (staff ID, bar ID) |
| Reads | the staff-bar's content (all voices, grace groups, tuplets, overrides M R-047 to R-051, R-054 notehead, R-121 beam and stem overrides of the layout); sub-step (2)'s displayed pitches (steps need written letter and octave); the entry context (R-02); the meter in force for the staff (local or global, M R-032, R-034) and its beaming record (R-30); for events with a staff shift, and for staff-bars receiving them, the **partner staff-bars of the same instrument in the same bar** (content and sub-step (2) results); the **next staff-bar of the same staff**: its first events' beam modes always, and its content only when a beam group continues across the barline (M R-051 `continue` on the next bar's first event); a group continuing over further barlines takes its direction from the first two bars (R-02 item 5) *(0.2, R21 m4)* |
| Reach | own bar; partner staves of the same instrument in the same bar; the next bar of the same staff when a beam continues into it (as S-032-R-10's S0 row already allows) |
| Style footprint | `beams.*` (grouping and direction settings, and `beams.maxSlant` for R-41's nominal extents), `stems.*` (direction settings, and `stems.length` for R-41), `rests.*` (vertical settings), `tuplets.bracketAuto`, `tuplets.side`, `grace.*`, `ties.*` (direction only), per staff scope; **no font-dependent setting** (answers C-032-16 for SPEC-033) *(0.2, R21 M2)* |
| Fonts | none (S-030-R-06) |
| Outputs | R-03 |
| Rounds | none |
| Warnings | W-033-01 to W-033-03 (R-07) |

**SPEC-033-R-02 S0 context: SPEC-033's part.** The entry context of a staff at a bar start MUST hold exactly: (1) the **clef in force** (kind, line, octave transposition), as the last clef change at or before the bar start; (2) the **key in force** as SPEC-040 uses it (one shared field, read by both sub-steps, answering C-040-06: the key, clef and tie facts are held once, in SPEC-033's part); (3) the **meter in force** for the staff and the version hash of its beaming record (R-30); (4) **incoming ties**: for each tie from the previous bar into this one, (source note ID, target note ID, direction decided at the source, R-70); (5) an **incoming beam group**, if a beam continues across the barline: (group ID = first event ID, stem direction of the group, the group's beam count at its last event). The bar in which a group starts decides its direction (R-24) over the group's events in that bar and the next; every later bar of the group inherits it through this field *(0.2, R21 m4)*. Equality is field-wise equality, lists in canonical order (by note ID). *Reasoning:* these are the only facts a bar reads from earlier bars; everything else is decided inside the bar, so a context ripple stops at the next bar whose clef, key, meter, ties and beams are unchanged (S-032-R-26).

**SPEC-033-R-03 S0 outputs (resolved notation, SPEC-033 part).** Per staff-bar: per event: stem direction (`up`, `down`, `none`) with its **source** (override, voice-cell override, voice role, staff position, beam group, cross-staff rule, grace rule); voice role; staff on which it is printed; per note: staff step, notehead glyph *kind* (not metrics), normal/displaced side in its chord (R-14); per beam group: member events, levels per event, breaks per level, hook directions (R-33), feather; per rest: staff step (R-41) and source; per grace group: its events, stem direction, beam group, slash; per tuplet: shown number form, bracket shown or not, side (R-61); per tie: direction (R-70); the exit context. Ordinals follow S-030-R-16 (events in onset order, then voice, then ID). These outputs are D1 and are dumped in the resolved-notation dump (T-033-18).

**SPEC-033-R-04 S1 declaration.**

| Item | Declaration |
|---|---|
| Unit | staff-bar (S-032-R-10) |
| Reach | own staff-bar; the **partner staff-bars of the same instrument in the same bar**, for cross-staff events printed on this staff (their S0 results). SPEC-032-R-10's S1 row ("own unit") is to be amended to this, under S-032-R-10's rule that the table follows the lead *(0.2, R21 M7)* |
| Reads | S0 results of the staff-bar (and of partner staff-bars for cross-staff events printed here); SPEC-040's resolved accidentals; SPEC-031 metrics (R-103), outlines and skylines (R-104) for the music font roles; the staff's em sizes E for each effective scale used; S1 style hash |
| Style footprint | `notes.*`, `stems.*` (lengths), `rests.*`, `dots.*`, `grace.*`, `clefs.*`, `keys.*`, `meters.*`, `barlines.*`, `beams.*` (envelope and `beams.hookLength` for rods, R-38, R-90), `ties.minLength` and `ties.innerGap` (rods, R-90), `staff.cueScale`, `staff.graceScale`, `glyphs.*`, `engraving.*` (line weights) |
| Fonts | music font, music fallback font; `fonts.musicText` only for tuplet numbers set in text (R-62) |
| Outputs | per event column: items with outlines in local quanta relative to the anchor x (R-14), part roles and ordinals; the column's left and right **extents** as skylines (SPEC-031-R-104 resolution, conservative, S-030-R-105); rods it requests (R-90); per beamed group a conservative vertical envelope (R-38); per bar the system-start and system-end extras (clef, key signature, restated tie accidentals as SPEC-040-R-42 candidates) as separate widths (S-030-R-06) |
| Rounds | none |
| Warnings | W-033-04, W-033-05 (S4 adds W-033-06, W-033-07) |

**SPEC-033-R-05 S4 sub-step (2) declaration.** Per **system** (S-032-R-10): reads the S1 results and S2 columns of its bars, the justified x positions of sub-step (1), and the **system context** (S-032-R-24), to which SPEC-033 adds: for a beam group or tuplet crossing the system's start or end, the group's events, directions and levels from S0 (geometry-free); for a tie crossing it, the tie's direction and both notes' steps and accidentals. Produces: beamed stems and beams (§5.5), tuplet brackets and numbers (§5.9), tie endpoints and the provisional tie shape (§5.10), and for cross-staff beams the **staff-gap demand** of R-37. It MUST NOT read another system's S4–S6 result (S-032-R-24; answers C-032-14 for SPEC-033).

**SPEC-033-R-06 Invalidation.** Before early cutoff, these changes MUST make the listed SPEC-033 units candidates (S-032-R-20, R-23); the context chain (R-02) then runs until an exit context is unchanged:

| Change | Units |
|---|---|
| An event's notated value, voice, beam mode, stem override, staff shift, grace group, tuplet, cue flag; a note's pitch, notehead or tie | S0.3 and S1 of its staff-bar; of the partner staff-bar when a staff shift is involved; of the previous staff-bar when a beam continues into this bar; S4 of the containing system(s) |
| A voice's stem override in a cell (M R-047) | S0.3, S1 of that staff-bar |
| A clef change, meter change (global or local), key change | from the change to the next change of the same kind, through the context chain; S1 of each bar whose S0 result changed |
| A beaming record or any S0 setting in a scope | every staff-bar in the scope (S-032-R-28) |
| An S1-only setting, a font change, a staff size factor change | S1 of the staves in scope (not S0, S-032-R-25) |
| A tuplet's display options (M R-041) | S0.3 and S1 of the staff-bars it spans; S4 of the containing system(s) *(0.2, R21 m3)* |
| A layout override read by S0 (tie placement, R-70; stem hide, R-23 item 6) | S0.3 and S1 of the item's staff-bar; S4 of the containing system *(0.2, R21 m3)* |
| A layout override read only by S4 (beam slope, stem length, R-35 item 8, R-23 item 5); an S4-only setting (Appendix A, stage S4) | S4 of the containing system(s) or of the systems in scope *(0.2, R21 m3)* |
| Justified x positions of a system | S4 of that system only |

**SPEC-033-R-07 Warnings.** Layout warnings (S-030-R-10) of this specification: **W-033-01** a beam mode that cannot be honoured (e.g. `continue` across a tuplet boundary or onto a quarter note) is ignored at that event; **W-033-02** a beam group that would cross the half-bar of 4/4 against the record was produced only by user modes (information, not an error; listed for Proofread); **W-033-03** an event that is longer or shorter than its notation can display (M R-037 `irregularNotation`) is drawn with its notated value; **W-033-04** a glyph missing from every font (SPEC-031-R-39); **W-033-05** a stack or dot arrangement needed the fallback of R-55 or R-46; **W-033-06** a beam needed the window extension of R-35; **W-033-07** (S4) a user beam-slope or stem-length override leaves a stem shorter than 0.5 sp. Each names its bar, staff and voice in plain language.

### 5.2 Noteheads, chords and ledger lines (S0 sides; S1 shapes)
*Gould ch. 1 "Noteheads", "Ledger lines"; ch. 2 "Adjacent-note chords", "Chords with single-stemmed unison notes", "Double-stemmed writing"; Ross, noteheads; Read.*

**SPEC-033-R-10 Steps.** A pitched note's step MUST be computed from its displayed letter and octave (SPEC-040 §4) and the clef in force (including octave-transposing clefs): step = 7 × (octave − o_c) + (letter index − l_c) + s_c, where (o_c, l_c) is the pitch on the clef's reference line and s_c that line's step (letter index C = 0 … B = 6). *Examples:* treble clef (G4 on step −2): G4 → −2, B4 → 0, F5 → 4; bass clef (F3 on step 2): F3 → 2, D3 → 0; alto clef (C4 on step 0): C4 → 0; tenor clef (C4 on step 2): C4 → 2 *(0.2, R21 M1: v0.1 had − s_c)*. Unpitched and slash notes take the step their kit component or slash rule gives (M R-059, R-060; SPEC-041; until M07, slash notes on step 0).

**SPEC-033-R-11 Notehead glyph.** The glyph kind MUST be chosen from the notated value and the note's notehead property (M R-054): `auto` → `noteheadDoubleWhole` (breve; `noteheadDoubleWholeSquare` when `notes.breveStyle` = `square`), `noteheadWhole`, `noteheadHalf`, `noteheadBlack` (quarter and shorter); longa and maxima per SMuFL's names `[confirm]` C-031-01; an explicit kind maps through Appendix B's table to the SMuFL head of the right duration class (e.g. x → `noteheadXBlack`, `noteheadXHalf`, `noteheadXWhole`). The `parenthesised` flag adds `noteheadParenthesisLeft` and `noteheadParenthesisRight` (or the enclosing glyphs SPEC-031 names) as part of the note's outline (ENG-055). `glyphs.noteheadSize` selects large variants through SPEC-031's lookup only.

**SPEC-033-R-12 Sizes.** Every glyph of an event MUST be drawn with the em size of its effective scale f (§4) and nothing else; small optical variants follow `glyphs.opticalSmall` (S-030-R-45) by SPEC-031's lookup. Cue grace notes take the product of both scales. Defaults (`staff.cueScale` 0.750, `staff.graceScale` 0.650, owned by SPEC-030 and confirmed here) follow common practice: cue notes about three-quarters size, grace notes about two-thirds (Gould ch. 5; Part III on cues) `[confirm]` C-033-01, and ENG-097's house-style table sets them per house style (SPEC-081).

**SPEC-033-R-13 No squeezing (BUG-002, ENG-001).** SPEC-033 MUST NOT request any non-uniform transform, and MUST NOT change any glyph's em size to fit a space: not to fit an accidental column, a crowded chord, a short stem, a flag on a short stem or a tuplet number between beams. Where space is short, items move (R-53, R-45), stems lengthen (R-23, R-34) or the event requests a larger rod from SPEC-034 (R-90). Every metric used comes from SPEC-031-R-103 with the event's E (S-030-R-32). *Reasoning:* the reported defect (symbols "all squished") is what a layout does when it fits symbols into boxes it computed itself; a rule that only positions symbols cannot produce it.

**SPEC-033-R-14 Chord arrangement (seconds).** In each chord (one stem), notes MUST be sorted by step and each assigned to the normal or displaced side:
1. Determine the chord's stem direction d (R-20 to R-24; a stemless chord, e.g. whole notes, uses the direction a stem would have).
2. If d = up: walk the notes from the lowest upward; a note goes to the **displaced** side (right of the stem) exactly when the note one step below it is on the normal side; otherwise it is normal. If d = down: walk from the highest downward with the same rule (displaced = left of the stem).
3. Two notes on the **same step** in one chord (e.g. F and F♯) are treated as a second for this rule, the one with the lower alteration first in the walk `[confirm]` C-033-02 (Gould ch. 2 shows both heads side by side).
*Effect:* in an isolated second the lower note is always left of the upper one, whichever way the stem points, and clusters alternate outwards from the stem end, as Gould (ch. 2, "Adjacent-note chords"), Ross and Read describe.
Geometry (S1): normal heads are placed so that, for d = up, their `stemUpSE` anchors share one x (the stem's right edge, x_s) and, for d = down, their `stemDownNW` anchors share one x (the stem's left edge). A displaced head is placed so that its opposite anchor meets the stem on the other side (for d = up: its `stemDownNW`.x = x_s − stem thickness; for d = down: its `stemUpSE`.x = stem left edge + stem thickness), so both heads overlap the stem's thickness and touch each other. Stemless chords place displaced heads touching (right edge of the left head = left edge of the right head). The anchor x of the event is the left edge of its normal-side heads. Heads of different widths in one chord (e.g. an x-head with a normal head) align on the stem anchors, not on their left edges (Gould ch. 2).

**SPEC-033-R-15 Two voices at one onset: shared and offset heads.** For each pair of voices with notes at the same onset on a staff, with the upper-role voice U (stem up) and the lower-role voice L (stem down):
1. **Shared head (unison):** a note of U and a note of L on the same step MUST share one printed notehead when `notes.shareUnisons` = `whenIdentical` (default) and: same alteration, same head glyph (so not black against half, nor half against whole), same dot count, same notehead kind and size, both visible; the shared head carries both stems (Gould ch. 2, "Chords with single-stemmed unison notes", "Double-stemmed writing"). Accidentals and dots are then drawn once.
2. **Offset:** otherwise, when any head of U would overlap any head of L (same step, a second, or voice crossing where U's note lies at or below L's), the whole column of U MUST be moved right so that its noteheads clear L's by 0 q gap (touching, as Gould shows) or, if U's displaced heads or dots demand it, further; L stays at the anchor. *Reasoning:* the up-stem voice to the right keeps both stems clear of the other voice's heads, which is the reason Gould and Read give.
3. **Dotted unisons** (Gould ch. 2 "Dotted unisons"): a dotted head and an undotted head on one step are not shared (item 1) and offset (item 2).
4. **More than two voices:** voices are processed in voice-number order; each further voice is offset from the columns already placed by the same rule, up-stem voices to the right of down-stem ones, a further up-stem voice right of earlier up-stem voices `[confirm]` C-033-02.
The offset is an S1 result (it depends on head widths); whether heads are shared is S0 (it depends only on steps, glyph kinds and dots).

**SPEC-033-R-16 Ledger lines.** For each note outside the staff, ledger lines MUST be drawn at every line step between the staff's outer line and the note (inclusive of the note's own step if it is a line). Each ledger line is a rectangle of height `engraving.legerLineThickness`, centred on its step, extending `engraving.legerLineExtension` beyond the extreme left and right ink of the noteheads it serves **at that step or beyond**, in that chord; normal and displaced heads of one chord share one continuous ledger line (Gould ch. 1). Different voices' columns get separate ledger lines, merged into one when they would touch. Where an accidental of the same column lies at a ledger line's height, the line's left extension MUST be shortened to keep `notes.ledgerAccidentalGap` from the accidental, but not below `notes.ledgerMinExtension` (Ross); the accidental then moves left as R-53 requires. Ledger lines are band 1, role `ledgerLine`, snap `y` (S-030-R-19, R-20) and join their noteheads by ≥ 32 q (S-030-R-21; they cross the head).

### 5.3 Stems and flags
*Gould ch. 1 "Stems", "Tails"; ch. 2 "Double-stemmed writing"; ch. 5 (grace notes); Ross, stems; Read, stems; Wanske, Hälse.*

**SPEC-033-R-20 Precedence.** An event's stem direction MUST be, in order: (1) the event's own override (M R-048 `up`/`down`; L2); (2) the voice's override in the cell (M R-047); (3) for a member of a beam group, the group's direction (R-24), unless the group is cross-staff (R-37); (4) for a grace event, R-25; (5) for a voice in role `upper` or `lower`, up or down respectively; (6) for role `single`, R-22.

**SPEC-033-R-21 Voice roles.** A voice's role at an event MUST be `single` when, within the **stem scope**, no other voice of the same staff (counting cross-staff events printed on it) has a visible note or visible rest; otherwise `upper` for odd voices and `lower` for even voices (SPEC-021-R-043), each changed to the other only by a voice-cell override (M R-047). The stem scope is `stems.multiVoiceScope`: `bar` (default; the whole staff-bar) or `event` (the event's own time span). *Reasoning:* Gould (ch. 2, "Double-stemmed writing") keeps each part's stems on its own side throughout a passage, including where one part rests; switching inside a bar makes the parts hard to follow. `event` serves editors who prefer single-voice stems wherever the second part is silent `[confirm]` C-033-03.

**SPEC-033-R-22 Single voice by staff position.** A single note MUST take stem up when its step < 0 and down when its step > 0. On the middle line (step 0) the stem is down when `stems.middleLine` = `down` (default; Gould ch. 1, Read), or follows the nearer neighbouring unbeamed event in the same voice and bar when `followNeighbours` (previous first, then next; down if neither has a direction from position). For a chord: let a = top step, b = bottom step; stem down if a + b > 0 (the outer note farther from the middle line is above), up if a + b < 0; if a + b = 0, down if more notes lie above step 0 than below, up if fewer, and else by `stems.middleLine` (Gould ch. 1; Read).

**SPEC-033-R-23 Unbeamed stem length (S1).** The stem MUST run from the attachment anchor of the note farthest from the stem end to the stem end, where the stem end is at distance L from the beam-side note's step:
1. L₀ = `stems.length` (default 3.5 sp: an octave, Gould ch. 1, Ross, Read); with the event's effective scale.
2. **Tails:** for 32nd notes and shorter (3 or more flags), L₀ += (flags − 2) × `stems.extraPerFlag` (Gould ch. 1 "Tails": stems lengthen so tails clear the head) `[confirm]` C-033-01.
3. **Middle line:** if `stems.extendToMiddleLine` (default true) and the stem points toward the middle line, the stem end MUST reach at least step 0 (Gould ch. 1; Ross; Read).
4. **Outward shortening:** if the stem points away from the middle line and the beam-side note's distance from the middle line in the stem direction, d (in steps), is ≥ 4, L = max(`stems.outwardMin`, L₀ − (d − 3) × `stems.outwardShortenStep`) (defaults 2.5 sp and 0.25 sp: a stem on a top-line note in an upper voice becomes 3.25 sp, two ledger lines up 2.5 sp). This occurs only with forced directions (voices, overrides). Gould and Ross both allow shortening of such stems to keep them within the system; the exact progression is a Jubelle design choice `[confirm]` C-033-01.
5. **Override:** a stem-length override (M R-121) replaces L, clamped to 0.5–12 sp.
6. **Hidden stem** (P-033-01; hide override on the derived key (event ID, `stem`), Appendix B): the event is drawn without stem and without flag, is not beamable (it breaks a beam group as mode `none` does, R-31, R-32), and keeps the stem direction S0 computed for chord sides (R-14), ties (R-70) and dots. The override is per layout (M R-121); importers that mean "stemless everywhere" write it in every layout of the score *(0.2, R21 m7)*.
The stem is a rectangle of width `engraving.stemThickness`, its outer edge on the attachment anchors (`stemUpSE` for up, its right edge; `stemDownNW` for down, its left edge; split-stem anchors for heads that define them), its notehead end at the anchor y of the note farthest from the stem end, extended into that head by at least 32 q (S-030-R-21). Missing anchors are derived by Appendix C.

**SPEC-033-R-24 Beamed groups: one direction.** All events of a beam group on one staff MUST share one stem direction, computed over the group's notes: with `beams.directionRule` = `extreme` (default), the direction of R-22's chord rule applied to the group's highest and lowest steps (Gould ch. 1 "Beams": the note farthest from the middle line decides); with `majority`, down if the sum of the steps of all notes of the group is positive, up if negative (the "average" rule Read and Ross describe), and `extreme` when it is zero. Literature difference (S-030-R-112): Gould favours the extreme note, Read and Ross also describe the average; the setting is rule-targetable (ENG-043 "stem direction in beamed groups"). A member's own override (R-20 (1)) sets the whole group's direction; conflicting member overrides: the first event's wins and W-033-01 is listed.

**SPEC-033-R-25 Grace notes.** Grace events MUST take stems up when the principal's voice role is `single` and `grace.stemDirection` = `up` (default; Gould ch. 5), and otherwise the direction of their voice role; an override on the grace event wins. Grace stems use the grace scale for every length.

**SPEC-033-R-26 Flags.** An unbeamed event with a notated value shorter than a quarter MUST carry the flag glyph for its value and direction (`flag8thUp` … `flag1024thDown`; `glyphs.flagStyle` alternates through SPEC-031), placed with its origin at the stem end, using the flag's `stemUpNW` / `stemDownSW` anchors when present, so that the flag overlaps the stem by ≥ 32 q (S-030-R-21). An acciaccatura's slash (R-85) is added after the flag.

**SPEC-033-R-27 Tremolo strokes (M07).** Single-note tremolo strokes (M R-061) are centred on the stem (or at the notehead's `opticalCenter` for stemless notes), at least 0.5 sp from the notehead and from any flag or beam; the stem lengthens by (strokes − 1) × p when the strokes do not fit `[confirm]` (Gould ch. 8). Two-note tremolo beams use §5.5's beam with the strokes as unattached beams. Placeholder at M06 (S-030-R-09).

### 5.4 Beam grouping (S0)
*Gould ch. 6 "Beaming according to the metre", "Grouping inner beams", "Beaming across rests", "Beaming to reflect musical structure"; ch. 7 "Tuplet beaming"; ch. 5 (grace notes); FB §S; ENG-043, NOT-007, NOT-084.*

**SPEC-033-R-30 The beaming record.** The setting `beams.grouping` (record list, S-030-R-42) MUST hold, per meter (numerators, denominator, or `default`), a **beaming record**: (a) `primary`: list of rationals summing to the bar duration: the spans no primary beam may cross; (b) `joinWhenUniform`: optional coarser list: adjacent spans of (a) MAY be joined into one group when every event in the joined span is a note (no rest) with **exactly one beam** (an undotted eighth, or the one-beam value of the meter's unit), all of the same notated value, with no tuplet; sixteenths and shorter are never joined across a `primary` boundary by this rule (Gould ch. 6: the half-bar grouping of 4/4 and the whole-bar grouping of 3/4 are allowances for eighth notes) *(0.2, R21 M3)*; (c) `secondary`: for level k ≥ 2, the list of spans no level-k beam crosses (default: the spans of (a)). When a meter has no entry, the record MUST be derived from the meter's beat grouping (M R-032): for a denominator of 8 or shorter, `primary` = the beat groups (5/8, 7/8, 2+2+3/8: the groups are the beamed units); for a denominator of 4 or longer, `primary` = one span per denominator unit (a quarter in x/4, a half in x/2), except that a compound group (numerator a multiple of 3 greater than 3) uses the dotted unit; `joinWhenUniform` none; `secondary` = `primary`. *Reasoning:* in 5/4 written 3+2, or 7/4 written 2+2+3, eighths are beamed by the quarter beat and the grouping of beats shows in the bar's rhythm, not by a beam across three beats (Gould ch. 6, irregular metres) `[confirm]` C-033-17 *(0.2, R21 M4: v0.1 took the beat groups as `primary` for every meter)*. The **built-in table** (Appendix A.2) states the records for common meters, following Gould ch. 6: simple meters beam by the beat; 4/4 also joins eighths by half bar (`beams.fourFourEighths`, Q-033-01) and **never across the middle of the bar** (FB §S "show beat 3 of 4/4"); 2/2 beams by the half; compound meters beam by the dotted beat; additive meters by their groups (2+2+3/8 → 2/8, 2/8, 3/8). Local meters use the staff's meter (NOT-084).

**SPEC-033-R-31 Automatic groups.** For each voice of a staff-bar, events MUST be grouped as follows:
1. **Beamable:** a chord with a notated value shorter than a quarter, not grace; rests are beamable only inside a group when `beams.acrossRests` = `inside` (default `never`, Q-033-02); spaces and invisible events are never beamable and always break.
2. Two adjacent beamable events of the voice are joined iff (i) no boundary of `primary` lies in the half-open interval (first onset, second onset], or a `joinWhenUniform` span covering both applies (R-30 (b): all its events one-beam notes of one value); (ii) they are in the same innermost tuplet, or the tuplet boundary between them is also a boundary on which both tuplets end and start and neither tuplet is shorter than the beat (Gould ch. 7: a tuplet is beamed as a unit and not joined to notes outside it; a tuplet longer than a beat is grouped by its own beats: (actual / beats of the tuplet's normal duration)); (iii) no event between them is a rest unless rests are beamable.
3. A group of one event is not a group (it takes a flag).
4. With `beams.acrossRests` = `inside`, rests at the start or end of a group are excluded from it; `beams.stemlets` (default false) draws stemlets on included rests.
5. Secondary beams: a level-k beam (k ≥ 2) joins two adjacent events of a group iff both have ≥ k beams and no `secondary` boundary for level k lies in (first onset, second onset].
*Reasoning:* testing boundaries in (first onset, second onset] makes every note that **starts** on a beat begin a new group (so each beat is seen), while a note that merely sustains across a beat inside the interval also breaks the beam there, which is Gould's advice in "Sustaining notes across beats" (show the beat, ch. 6).

**SPEC-033-R-32 Beam modes (M R-051) win.** On top of R-31, the stored mode of each event MUST be applied in order: `none`: the event is unbeamed (flagged) and breaks the group on both sides; `begin`: a new group starts at this event; `continue`: the event joins the previous beamable event of the voice at every level both have (even across a primary or `joinWhenUniform` boundary, a barline (R-02 item 5) or a rest-free gap), unless the previous event is not beamable or a tuplet boundary would be crossed against R-31 (ii), in which case W-033-01; `break-all`: same as `begin`; `break-to-level-n` (n ≥ 2): the event joins the previous one at every level < n that both have (even where R-31 would break) and starts new subgroups at all levels ≥ n. Modes of grace events act within their grace group (M R-053). `auto` applies R-31.

**SPEC-033-R-33 Hooks.** An event of a group that has a level-k beam but no neighbour joined at level k MUST get a **hook** at level k pointing: right if it is the group's first event; left if it is the last; otherwise right if the event's onset is a boundary of the level-(k−1) subdivision it belongs to (the start of a beam-level unit of twice its value, measured from the start of its level-(k−1) subgroup), else left. *Check against Gould (ch. 1 "Beams"; ch. 6):* dotted eighth + sixteenth → the hook points left (towards the dotted note); sixteenth + dotted eighth → right; sixteenth, eighth, sixteenth → both hooks inward. Hook length: `beams.hookLength` (default `auto` = the width of the group's black notehead), never more than half the distance between the two stems it lies between.

**SPEC-033-R-34 Grace groups.** Two or more consecutive grace chords of a group with values shorter than a quarter MUST be beamed as one group when `grace.beam` (default true; Gould ch. 5), with secondary beams joined throughout; modes of R-32 apply within the group.

### 5.5 Beam geometry (S1 envelope; S4 final)
*Ross, beams (sit/straddle/hang; slant by interval); Gould ch. 1 "Beams"; Read; Powell; EQ-16; ENG-006, ENG-043, NOT-042, NOT-052.*

**SPEC-033-R-35 Placement as a constrained search.** For each beam group on one staff, S4 MUST choose the vertical position of the primary beam's outer edge at the first stem (y₁) and at the last stem (y₂) (slant s = y₂ − y₁ in quanta, negative upward) as follows. Let the beam-side note of event i be at step nᵢ, its stem x be xᵢ (stem centre, from justified positions), kᵢ its beam count, w = x_last − x_first, and p the beam pitch. Directions are expressed so that "away from the notes" is positive along the stem.
1. **Ideal stem** for event i: Lᵢ = `stems.length` + max(0, kᵢ − 2) × p, extended to the middle line by R-23 item 3; **minimum stem**: Mᵢ = `beams.minStem` + (kᵢ − 1) × p (2.5 sp for one beam by default, one beam pitch more for each further beam) (Ross; Gould ch. 1 "Beams": stems of beamed notes are not shortened much below an octave, and lengthen with each extra beam) `[confirm]` C-033-01. Stem length is measured from the note's step to the outer edge of the primary beam at xᵢ.
2. **Desired slant** s_d: zero (flat) when (a) the first and last beam-side notes are on the same step; (b) `beams.flatWhenInnerExceeds` (default true) and some inner beam-side note lies beyond both ends in the stem direction (Gould: a concave group takes a horizontal beam); (c) `beams.flatForRepeatedPattern` (default true) and the sequence of beam-side steps is two or more repetitions of a pattern of length ≥ 2 (ENG-043 "flat beams for repeated notes"; Gould); (d) the group is cross-staff and `beams.crossStaffSlant` = `flat` (R-37). Otherwise s_d has the direction of the last note minus the first and magnitude min(`beams.slantPerStep` × |n_last − n_first|, `beams.maxSlant`, `beams.maxSlope` × w) (defaults 0.25 sp per step, 1 sp, ratio 0.5: a second slants 1/4 sp, a third 1/2 sp, a fifth or more 1 sp; Ross's progression) `[confirm]` C-033-01.
3. **Candidates:** y₁ and s on a grid of `beams.quantumInStaff` (0.25 sp) when the beam end lies within the staff (between the outer lines, extended by half a beam thickness) and `beams.quantumOutside` (0.125 sp) elsewhere; slant candidates from 0 to s_d's direction only (never against it), |s| ≤ max(|s_d|, `beams.slantPerStep`); y₁ in a window from the position giving the shortest ideal stem minus 2 sp to the longest plus 4 sp.
4. **Hard constraints** (a candidate failing any is discarded): (H1) every event's stem ≥ Mᵢ; (H2) **no white wedge**: for every beam (all levels, at their actual extents, hooks included) and every staff line it crosses or approaches *inside the staff*, the gap between the beam's ink and the line's ink is ≤ 0 or ≥ `beams.minWedge` (default 0.3 sp, EQ-16, answering C-030-16 for beams; *0.2, R21 M8*) at both ends of the beam segment; (H3) the beam clears by `beams.restClearance` the ink envelope (R-38's nominal extents) of any rest inside the group (Gould ch. 6 "Beaming across rests": the rest stays in place, the beam moves); (H4) inner events' stems ≥ Mᵢ as well (a slanted beam must not run into an inner note).
5. **Cost** (integer, in quanta): C = W_SLANT × |s − s_d| + Σᵢ (W_LONG × max(0, lenᵢ − Lᵢ) + W_SHORT × max(0, Lᵢ − lenᵢ)), with the listed constants W_SLANT = 4, W_LONG = 1, W_SHORT = 3 (internal constants, S-030 DP3: no engraver tunes them; they say "slant follows the music; short stems are worse than long ones").
6. **Choice:** the candidate with the least C; ties broken by smaller |s|, then by y₁ nearer the staff's middle, then by smaller y₁.
7. If no candidate passes, the window MUST be extended outward in steps of 1 sp up to 12 sp beyond the staff; a solution always exists there (outside the staff H2 does not apply and stems only lengthen); W-033-06.
8. **Override:** a beam-slope override (M R-121, derived key: the group's first event, role `beam`) gives y₁ and y₂ offsets (sp) replacing the result; H1 to H4 are not enforced (the user wins), W-033-07 if a stem falls below 0.5 sp.
*Reasoning:* Ross's rule that beam ends inside the staff sit on, straddle or hang from lines is a consequence of H2 with a 1/4-space grid and a 1/2-space beam: those are exactly the positions that leave no thin wedge, and the rule then also covers secondary beams, hooks and fonts whose beam thickness differs from 1/2 space, which a fixed table would not. The threshold separates the two cases on that grid: the excluded "quarter-off" position leaves a gap of 0.25 sp − half the staff-line thickness (< 0.25 sp for any font), while sit, straddle and hang leave at least 1 − (beam thickness) − half the line thickness to the other neighbouring line (≥ 0.33 sp for beams up to 0.6 sp thick); 0.3 sp lies between them for staff lines from 0.08 to 0.2 sp *(0.2, R21 M8: v0.1's 0.2 sp admitted the quarter-off wedge with staff lines thinner than 0.1 sp)*. The cost makes the slant follow the outer notes (Gould) without shortening stems.

**SPEC-033-R-36 Beam drawing.** Each beam (each level's segment and each hook) MUST be a filled parallelogram path (SPEC-050-R-12) with vertical ends, thickness `engraving.beamThickness` measured vertically, parallel to the primary, the level-k beam offset by (k − 1) × p towards the notes. A segment runs from the outer edge of its first stem to the outer edge of its last stem (left edge of the first, right edge of the last); a hook runs from its stem's edge for its length. Each stem MUST end at the primary beam's outer edge evaluated at the stem's inner corner (the corner where that edge is nearer the notehead), so that no stem corner shows beyond the beam and the stem reaches within 32 q of the beam's far edge at its other corner (S-030-R-21). Grace and cue groups use their scale for thickness, pitch and every setting.

**SPEC-033-R-37 Cross-staff beams.** A group whose events are printed on two staves of one instrument (staff shifts, M R-048) MUST, unless a member's override says otherwise, take stems **down** on the upper staff's events and **up** on the lower staff's events, with the beam between the staves (Gould; "kneed" beams). Because S4 runs before staff distances are known (S-030-R-01), S4 MUST compute the group at the **nominal staff gap** D₀ (the default distance SPEC-035 states for the two staves) and output: (a) the geometry at D₀, with every vertex tagged by a coefficient κ ∈ {0, ½, 1}: 0 for items attached to the upper staff, 1 for the lower staff, ½ for the beam (kept midway, with `beams.crossStaffSlant` = `flat` by default, so the slant does not depend on the gap); (b) the **staff-gap demand** D_min: the smallest gap for which every stem keeps Mᵢ and the beams' ink stays at least `beams.crossStaffClearance` (default 0.5 sp `[confirm]` C-033-06) outside the outer lines of both staves (H2 is not checked between the staves). Vertices with κ = 0 or κ = 1 are output in integer quanta; vertices with κ = ½ (beam corners, stem ends at the beam) MUST be output **unrounded**, as exact rationals at D₀. SPEC-035 MUST then choose a gap D ≥ D_min (in integer quanta) and evaluate each vertex as y + κ × (D − D₀), rounding a κ = ½ vertex **once**, half to even, from its exact value (S-030 DP7; SPEC-031-R-100) before emission *(0.2, R21 M6, m10: v0.1 rounded such vertices at D₀ and again after adding the gap change)*. *Reasoning:* this keeps S4 forward-only (S-030-R-04) and makes the result a pure function of D; the beam stays midway, as Gould shows, whatever SPEC-035 chooses `[confirm]` SPEC-035, SPEC-032 (C-033-06). Stems spanning two staves are class A items anchored to the home staff (S-030-R-20).

**SPEC-033-R-38 S1 vertical envelope.** For each beam group, S1 MUST provide a conservative vertical envelope independent of x: the range of y the beams and stems can occupy over every slant allowed by R-35 (|s| ≤ `beams.maxSlant`) and the position window's possible results, so that S5's height bounds (S-032-R-43) are valid before S4 runs. The **nominal step extents** of rest glyph kinds used by S0's rest rule (R-41) are the constant table of Appendix A.3, not an S1 output; H3 uses the rests' actual S1 ink *(0.2, R21 M2)*.

**SPEC-033-R-39 Beams across a system break; feathered beams.** (a) A group crossing a system break MUST be drawn as one beam per system, each placed by R-35 over its own events, extended `beams.systemBreakExtension` beyond its last (first) stem towards the break (Gould ch. 1) `[confirm]`. (b) **Feathered beams** (M R-051 `feather`; NOT-052; display at M07): the primary beam is placed by R-35 as a flat-or-slanted beam; `beams.featherLines` − 1 further lines run straight from the primary's position at the narrow end (left for `accelerando`, right for `ritardando`) to their full pitch offsets (k − 1) × p at the wide end; stems end at the primary. At M06 a feathered group is drawn as an ordinary beam with the placeholder warning (S-030-R-09).

### 5.6 Rests (S0 position; S1 shape)
*Gould ch. 1 "Rest symbols"; ch. 6 "Horizontal position of rests", "Grouping rests according to the metre"; ch. 2 "Double-stemmed writing"; Read, rests; FB §S "two-voice rests kept clear".*

**SPEC-033-R-40 Glyphs and single-voice positions.** Rests MUST use `restDoubleWhole`, `restWhole`, `restHalf`, `restQuarter`, `rest8th` … `rest1024th` (and longa per SMuFL `[confirm]` C-031-01). In role `single`, every rest's **reference step** is: whole rest hangs from the line at step 2; half rest sits on the line at step 0; all others centred on the staff as the font registers them on step 0 (Gould ch. 1); the glyph's registration relative to its reference line is the font's (SMuFL) `[confirm]` C-031-01. A **bar rest** (M R-048 `isBarRest`) is a whole rest at step 2 whatever the meter, except that bars of two whole notes or longer use `restDoubleWhole` (on the space between steps 0 and 2) when `rests.breveBarRest` (default true; Gould ch. 1) `[confirm]` C-033-01; its horizontal centring in the bar is SPEC-034's.

**SPEC-033-R-41 Rests in several voices (S0).** For a rest of a voice whose role is `upper` or `lower`, S0 MUST choose its step as follows:
1. If voices sharing the onset all have a rest of the same notated value and `rests.mergeIdentical` (default true), only the lowest-numbered voice's rest is drawn, at its single-voice position; the others are not drawn (Gould ch. 2: one rest serves both parts) `[confirm]` C-033-04.
2. Otherwise, start from the single-voice reference step moved `rests.voiceOffsetSteps` (default 2) towards the voice's side (up for `upper`, down for `lower`).
3. Move further in steps of 2 (whole spaces, so whole and half rests stay on lines) until the rest's **nominal step extent** (Appendix A.3, conservative for the bundled fonts) is separated by at least `rests.voiceClearanceSteps` (default 1 step) from every note step, stem and beam of the other voices whose time spans overlap the rest's span, each taken as a **geometry-free nominal extent in steps** computed in S0 from settings only: a stem runs from its notes to the beam-side note's step ± ⌈2 × `stems.length`⌉, extended to step 0 when R-23 item 3 applies; a beam group occupies, between its first and last event, the band from the stem ends ± ⌈2 × `beams.maxSlant`⌉ steps, widened outward by `nominalBeamSteps` = 1 + (number of levels) steps (an internal constant, conservative for beam pitches up to 1 sp). No font metric and no S1 result is read (INV-01) *(0.2, R21 M2: v0.1 read R-38's S1 envelope here)*.
4. A whole or half rest whose reference line lies outside the staff uses `restWholeLegerLine` / `restHalfLegerLine` (Gould ch. 1: such rests carry a short ledger line).
5. A rest position override (M R-049, a step) wins (L2).
*Reasoning:* steps rather than outlines keep the decision in S0 (S-030-R-01); the nominal extents are calibrated to contain every bundled font's rest glyphs (S-030-R-105), and the overlap checker (S-030-R-104) verifies the exact result.

**SPEC-033-R-42 Rests in beamed groups.** A rest inside a beam group (R-31 item 4) keeps its R-40/R-41 position; the beam yields (R-35 H3).

**SPEC-033-R-43 Multi-bar rests.** Bars grouped by S0.1 into a multi-bar rest are drawn entirely by SPEC-034 (H-bar, number, width; `mmrests.*`). SPEC-033 draws no rest in them.

### 5.7 Augmentation dots (S1)
*Gould ch. 2 "Dotted notes", "Dotted unisons"; Ross, dots; Read; FB §S "no accidental or dot collisions".*

**SPEC-033-R-45 Vertical.** Each dotted note MUST have its dots in one **space**: a note in a space uses that space; a note on a line (including ledger lines) uses the space above, except that in voice role `lower` the space below is used when `dots.lowerVoiceBelow` (default true) (Gould ch. 2). In a chord, notes are processed from the top down (for role `lower`, from the bottom up); a note whose preferred space is already taken by another note's dot in the same dot column takes the nearest free space in the other direction, then the next free space either side, searching up to two spaces away. A shared head (R-15) has one set of dots. A rest's dots go in the space nearest its glyph's `opticalCenter` height, the upper one when equidistant.

**SPEC-033-R-46 Horizontal.** All dots of one event column on a staff MUST stand in one **dot column** (Gould ch. 2: dots aligned vertically, including those of an offset voice, which stand right of the right-hand column): the first dot's left ink at `dots.noteGap` (default 0.25 sp) right of the rightmost ink, over the dot's vertical band ± `notes.minClearance`, of the column's heads (normal, displaced, offset), flags and rests; each further dot at `dots.betweenDots` (default 0.25 sp) after the previous one. *Fallback:* if R-45 finds no free space within two spaces, the dot shares its preferred space and is placed in a second dot column one dot width + `dots.betweenDots` further right; W-033-05.

**SPEC-033-R-47 Dots and later items.** The dot column is part of the event's right extent (R-90); ties start after it where R-71 says.

### 5.8 Accidental stacks (S1; which accidentals: SPEC-040)
*Gould ch. 3 "Placing", "Arranging accidentals for chords", "Accidentals in double-stemmed writing"; Ross, accidentals; Powell, accidentals; Wanske, Vorzeichen; ENG-083, ENG-055, EQ-09.*

**SPEC-033-R-50 Items.** For each note whose resolved accidental is shown (SPEC-040 §4, R-41 to R-43, R-60), the stack MUST hold one **item**: the glyph SPEC-040 names (R-71 of SPEC-040, or the explicit glyph), at the note's step (SMuFL registers accidentals on their note's line or space centre), enclosed by `accidentalParensLeft`/`accidentalParensRight` or `accidentalBracketLeft`/`accidentalBracketRight` when the enclosure says so `[confirm]` C-031-01, the enclosure being part of the item (ENG-055). A shared head (R-15) has one item. One stack per event column per staff includes the items of **all voices** of the column, offset voices included (Gould ch. 3, "Accidentals in double-stemmed writing"); grace chords have their own stacks at grace scale; cross-staff notes stack on the staff where they are printed.

**SPEC-033-R-51 Obstacles and outlines.** An item's outline is its glyph outline; for placement it MAY be approximated by its bounding box minus its SMuFL cut-out rectangles (SPEC-031-R-103) when `notes.accidentalUseCutOuts` (default true), else by its bounding box. Obstacles are the column's noteheads (normal, displaced, offset), their ledger lines (after R-16 shortening), the stems of the column that lie left of heads (down-stems), notehead parentheses, and items already placed. Distances are measured between these approximations, with the clearances `notes.accidentalGap` (default 0.2 sp) to note ink and ledger lines and `notes.accidentalStackGap` (default 0.1 sp) between items `[confirm]` C-033-01.

**SPEC-033-R-52 Order.** Items MUST be placed in this order: the highest; the lowest; the second highest; the second lowest; and so on inwards (Gould ch. 3; Ross; Powell: outer accidentals first, alternating top and bottom). Items on the same step: the one of the lower voice number first.

**SPEC-033-R-53 Placement.** Each item, in order, MUST be placed at the **largest x** (nearest the notes) at which it keeps the clearances of R-51 from every obstacle, computed on the horizontal profiles of the outlines (sampled in rows of 1/16 sp, a listed constant, each row taking the extreme ink over the whole row: conservative, S-030-R-105), with two refinements:
1. **Octaves:** if an item's note lies seven steps from an already placed item with the same glyph and enclosure, the item first tries that item's x, and takes it if it fits (Gould ch. 3: accidentals an octave apart align).
2. **Tidy columns:** after all items are placed, items whose x lies within `notes.accidentalAlignTolerance` (default 0.15 sp) to the right of another item's x are moved left to that x when this keeps every clearance, processing items from left to right.
*Reasoning:* "as far right as it fits, outer items first" reproduces the column arrangements the literature shows (a sixth or more apart shares the first column; seconds and thirds step left alternately; inner accidentals fill gaps), uses the font's cut-outs so that flats nest, and never depends on a fixed column width, so microtonal and enclosed accidentals (NOT-051) need no special case.

**SPEC-033-R-54 Ledger lines and stems.** R-16's shortened ledger lines are obstacles (R-51); an item never crosses a stem; for a down-stem chord with displaced heads on the left, the whole stack stands left of them.

**SPEC-033-R-55 Verification and fallback.** After placement, the exact overlap checker (S-030-R-104) MUST be run on the stack against its obstacles. If it reports an overlap (a font whose cut-outs do not match its outlines), the stack MUST be placed again with bounding boxes only (no cut-outs) and W-033-05 listed, naming the font. Boxes contain the ink (SPEC-031-R-32), so the second placement is clear.

**SPEC-033-R-56 Restated accidentals at system starts.** Tie-continuation accidentals restated at a system start (SPEC-040-R-42) are placed in S4 by R-50 to R-55 with the column's S1 geometry; S1 includes their width in the system-start extra (R-04).

### 5.9 Tuplets (S0 display; S4 brackets and numbers)
*Gould ch. 7 "The tuplet numeral", "The tuplet bracket", "Placing tuplet indications", "Tuplet beaming", "Tuplets within tuplets"; Read; NOT-006.*

**SPEC-033-R-60 Bracket shown (S0).** A tuplet's bracket is shown when its display option is `on`, hidden when `off`, and, when `auto`: hidden iff `tuplets.bracketAuto` = `whenNotBeamed` (default, Q-033-03) and the tuplet's events are exactly one beam group's events (the primary beam starts at its first event and ends at its last); otherwise shown. A tuplet that starts or ends with a rest is never covered by a beam, so it shows its bracket (Gould ch. 7: the bracket makes the group's extent clear wherever a beam does not). The number form is the tuplet's stored style (M R-041); `none` shows neither number nor bracket.

**SPEC-033-R-61 Side (S0).** With `tuplets.side` = `stemSide` (default): the side of the stems when every stemmed event of the tuplet points the same way; above when they differ or no event has a stem; in roles `upper`/`lower`, above/below. `above` always above; `noteheadSide` opposite the stems. *Literature difference (S-030-R-112):* Gould (ch. 7) puts the indication on the stem (beam) side and above when stems are mixed; some editions place an unbeamed tuplet's number at the noteheads (Read describes both). The setting is rule-targetable.

**SPEC-033-R-62 Number.** The number MUST use the SMuFL tuplet digits `tuplet0` … `tuplet9` and `tupletColon` at the staff's E, or text in the `tupletNumber` style when `tuplets.numberFont` = `text` (SPEC-031-R-87); "ratio with note" appends the note glyph of the tuplet's unit `[confirm]` C-031-01. Its vertical extent is taken from `numeralTop`/`numeralBottom` (Appendix C).

**SPEC-033-R-63 Geometry (S4).** The **tuplet line** MUST be: for a beamed tuplet on the beam side, parallel to the primary beam at `tuplets.beamGap` (default 0.5 sp) beyond its outer edge; otherwise the line through the outermost ink, on the tuplet's side, of the first and last events (heads, stems, flags, rests), with its slope clamped to `beams.maxSlope` and then moved outwards until every class A item of the tuplet's events (heads, stems, flags, beams, dots, accidentals, ledger lines, rests) clears it by `tuplets.clearance` (default 0.5 sp) `[confirm]` C-033-01. The **bracket** runs along the line from the left ink of the first event's head (or rest) to the right ink of the last event's head (or rest) (Gould ch. 7), with end hooks of `tuplets.hookLength` (default 0.5 sp) towards the notes, thickness `engraving.tupletBracketThickness`, interrupted around the number by `tuplets.numberGap` (default 0.2 sp). The **number** is centred on the line at the midpoint of the bracket's span (without a bracket: of the span from the first to the last stem). Brackets and numbers are class B (S-030-R-100); S6 may move them only further from the notes.

**SPEC-033-R-64 Nesting and cross-staff.** Inner tuplets MUST be placed first; an outer tuplet's line clears the inner's bracket and number by `tuplets.clearance`. A cross-staff tuplet is placed relative to its beam, with the coefficient κ of R-37 for its vertices.

### 5.10 Ties: direction (S0) and endpoints (S4)
*Gould ch. 2 "Tie design", "Tie direction for single notes", "… on single-stemmed chords", "… in double-stemmed writing", "Tied unisons", "Open ties"; Read; Ross; EQ-17; ENG-007; NOT-005.*

**SPEC-033-R-70 Direction.** Each tie's direction (`above` = curving up, `below`) MUST be, in order: (1) the placement override on the tie's derived key (note ID, role `tie`, ordinal 0; Appendix B; M R-121, R-213); (2) in voice role `upper` above, `lower` below (Gould ch. 2); (3) for a single note: opposite to its stem, or, stemless, opposite to the stem it would have (R-22); (4) in a chord of m notes (all notes counted, tied or not): the upper ⌊m/2⌋ notes above, the lower ⌊m/2⌋ below, and for odd m the middle note opposite to the stem (Gould ch. 2); (5) a tie to a note of another voice takes the source note's direction. Tied unisons between voices follow (2) (Gould ch. 2 "Tied unisons"). `[confirm]` C-033-13 whether untied chord notes count in (4).

**SPEC-033-R-71 Endpoints.** A tie is **outer** when it is the only tie of its note's chord in its direction or the outermost one in that direction; otherwise **inner**.
1. **Outer:** start x = source head's horizontal centre + `ties.outerInset` (default 0.3 sp, scaled), end x = target head's centre − `ties.outerInset`; y = the head's ink edge on the tie's side + `ties.headGap` (default 0.2 sp) in the tie's direction. If the source has dots whose ink lies in the start band, the start moves right of the dot column.
2. **Inner:** start x = right ink of the source column at the note's height band (heads, displaced heads, dots) + `ties.innerGap` (default 0.15 sp); end x = left ink of the target column at that band (heads, accidentals) − `ties.innerGap`; y = the note's step, moved half a step in the tie's direction when the step is a line.
3. **Lines:** when `ties.avoidLines` (default true), an endpoint inside the staff whose y lies within `ties.lineClearance` (default 0.15 sp) of a staff line's centre moves in the tie's direction until clear (Gould ch. 2: tie ends sit in spaces).
4. The endpoints and the tie's direction are passed to SPEC-036 (shape) and are the "required gap" of S-030-R-104's intended contact.

**SPEC-033-R-72 Across a system break.** The first segment MUST end at the system's last bar end minus `ties.breakGap` (default 0.5 sp), the second start at the right ink of the system-start extras (clef, key, restated accidental) plus `ties.breakGap`, or `ties.continuationLength` (default 1.5 sp) before the target's endpoint if that is further right; each open end at the y of its closed end. Each segment is drawn from its own system's data (S-032-R-24).

**SPEC-033-R-73 Laissez-vibrer.** A `laissez-vibrer` tie (M R-054) is an outer tie whose end lies `ties.lvLength` (default 1.5 sp) after its start, shortened to end `ties.innerGap` before the next column's ink at its height (Gould ch. 2 "Open ties") `[confirm]` C-033-01.

**SPEC-033-R-74 Shape and minimum length.** The curve between the endpoints is SPEC-036's (`ties.shape.*`, M07); until SPEC-036 is approved, M06 draws the provisional shape of Appendix D. Each tie requests a rod (R-90) so that its length is at least `ties.minLength` (default 1.0 sp) between endpoints.

### 5.11 Articulation anchors; grace slashes; cue size
**SPEC-033-R-80 Anchors for SPEC-037 (ENG-008, ENG-089).** For every chord and rest, S4 MUST provide to SPEC-037: (a) the **notehead-side anchor**: x = the `opticalCenter` of the outermost head on the notehead side, y = that head's ink edge (for a rest, its ink edge on the placement side); (b) the **stem-side anchor**: x = stem centre, y = stem end (unbeamed) or the outer edge of the outermost beam at the stem (beamed); (c) whether the event is beamed and its group's direction; (d) the tie directions and dot spaces of its notes. Where articulations go is SPEC-037's (EQ-12, FB §S "articulations on the notehead side").

**SPEC-033-R-85 Grace slash.** An acciaccatura (M R-052 kind) MUST carry a slash drawn as a straight stroke of thickness `grace.slashThickness` (default: `engraving.stemThickness`) from the `graceNoteSlashSW` to the `graceNoteSlashNE` anchor of its flag glyph (stem up; the `…NW`/`…SE` pair for stem down), or, without anchors, by Appendix C's derived slash. In a beamed grace group with `grace.slashBeamed` = `firstStem` (default; Gould ch. 5) the slash crosses the first stem and the beams at the same angle and length. The slash is class A, role `graceSlash`.

**SPEC-033-R-86 Cue-size events.** Events and notes with the cue flag (M R-048, R-054) MUST be drawn at cue scale by R-12 with every SPEC-033 length scaled; their voice roles, beams and stems follow §5.3–§5.5 like any events. How cue passages derived from cue spanners choose voices is SPEC-080's `[confirm]`.

### 5.12 Clefs, key signatures, time signatures, barlines (S1 shapes)
*Gould ch. 1 "Clefs", "Barlines"; ch. 3 "Key signatures"; ch. 6 "Time signatures"; NOT-009 to NOT-011. Where these go on the page, and courtesy items at system ends, are SPEC-034's and SPEC-035's.*

**SPEC-033-R-100 Clefs.** The clef glyph MUST be chosen by kind (SMuFL `gClef`, `fClef`, `cClef`, octave forms such as `gClef8vb`, `unpitchedPercussionClef1`; tablature clefs SPEC-041) and placed with its origin on its reference line's step (G clef step −2, F clef step 2, C clef on its line) `[confirm]` C-031-01. A clef change inside a system uses scale `clefs.changeScale` (default 0.75; Gould ch. 1: change clefs are smaller), by the font's change-clef variant when SPEC-031's lookup offers one, otherwise the normal glyph uniformly scaled.

**SPEC-033-R-101 Key signatures.** Accidentals MUST appear in the order F C G D A E B (sharps) and B E A D G C F (flats), at the steps of Appendix E for the clef in force (Gould ch. 3 "Placing and order of accidentals"), each after the previous one's right ink at `keys.accidentalGap` (default 0.1 sp), with cut-out nesting when `keys.useCutOuts` (default true) and no overlap. A shown cancellation (M R-109) MUST precede the new signature: with `keys.cancel` = `changedOnly` (default) naturals for the old accidentals that the new key does not keep, `all` for all of them (Gould ch. 3 "Key changes": modern practice cancels only what is needed; changing to a key without accidentals cancels all), in the old signature's order, then `keys.cancelGap` (default 0.5 sp), then the new signature. A key with no accidentals and no cancellation has no item.

**SPEC-033-R-102 Time signatures.** Digits `timeSig0` … `timeSig9` MUST be centred horizontally on each other, the numerator on the line at step 2 and the denominator on step −2 for five-line staves (on other line counts: centred on the staff, the same distance apart) `[confirm]`; `timeSigCommon`, `timeSigCutCommon` on step 0; additive numerators with `timeSigPlus`; several groups (M R-032) side by side at `meters.groupGap` (default 0.5 sp); "numerator only" centred on step 0; `hidden` draws nothing. `glyphs.timeSignatureSize` (answers C-030-06): `large` and `largeNarrow` select the font's large time-signature glyphs by SPEC-031's lookup (SMuFL optional glyphs or stylistic set for large time signatures, names `[confirm]` C-031-01) and fall back to `normal` with a font-report entry when the font has none; they are never scaled up (R-13). Their placement across staves is SPEC-035's.

**SPEC-033-R-103 Barlines (one staff).** Single (thin), double (thin–thin at `engraving.barlineSeparation`), final (thin–thick at `engraving.thinThickBarlineSeparation`), start repeat (thick–thin, `repeatDot` glyphs to the right) and end repeat (thin–thick, dots to the left), the dots in the two spaces either side of the middle line at `engraving.repeatBarlineDotSeparation` from the thin line *(0.2, R21 m1)*, dashed (`engraving.dashedBarline*`), dotted (a dot in each space), and none, with thicknesses from `engraving.*`, each as rectangles (dots as glyphs) spanning from the top edge of the top line to the bottom edge of the bottom line (S-030-R-21), snap-x (S-030-R-20). Joining across staves is SPEC-035's.

**SPEC-033-R-104 Extras.** S1 MUST report per bar, as separate widths (S-030-R-06): the system-start extra (clef, key signature, tie-restatement accidentals, R-56) and the system-end extra (courtesy key with cancellation, meter, clef at change scale), from R-100 to R-102.

### 5.13 Extents, rods, intended contacts and clearances
**SPEC-033-R-90 Extents and rods for SPEC-034.** S1 MUST give, per event column: the anchor x; the left and right **skylines** of all its class A ink (accidental stack, offset voices, displaced heads, dots, flags, rests, grace columns reported separately with their own anchors); the notehead width of the principal column; and these **rods** (minimum distances between columns, before SPEC-034's own gap): (a) tie: from the tied column's right ink to the target column's left ink ≥ `ties.minLength` + 2 × `ties.innerGap` (R-74); (b) hooks: between two adjacent stems of a group at least `beams.hookLength` + `notes.minClearance` where a hook lies between them; (c) none other. All other horizontal decisions are SPEC-034's.

**SPEC-033-R-110 Intended contacts (structure; answers C-030-04 for class A).** The overlap checker MUST treat these pairs as intended contacts: stem–notehead (its chord's); stem–beam and stem–hook (its group's); flag–stem; slash–stem, flag and beams of its grace group; ledger line–notehead; displaced notehead–normal notehead and stem of the same chord; offset voices' noteheads touching at 0 gap (R-15) and a shared notehead–both stems; notehead–its parentheses; accidental–its enclosure; any staff-anchored item–its staff lines and ledger lines (including whole and half rests on their ledger line); barline–staff lines; repeat dots–staff lines; cross-staff stem–the lines of the staff it crosses; beam–staff lines where H2 allows (gap ≤ 0); tie endpoint–head at the R-71 gap.

**SPEC-033-R-111 Clearances (structure).** Between other class A items of one staff the overlap checker MUST use these minimum distances: accidental–note ink `notes.accidentalGap` − 1 q; accidental–accidental `notes.accidentalStackGap` − 1 q; dot–head and dot–dot `dots.noteGap`, `dots.betweenDots`; rest–ink of other voices `rests.voiceClearanceSteps`; beam–rest `beams.restClearance`; any other pair `notes.minClearance` (default 0.1 sp). SPEC-038 adopts these values for class A pairs in its `collision.clearance.*` table `[confirm]` C-033-07.

### 5.14 Determinism
**SPEC-033-R-130 Arithmetic and order.** All SPEC-033 computations MUST use integers in quanta and exact rationals (times, steps, slopes); no floating point. A setting converts to quanta once (S-030-R-31); a derived position (e.g. a beam's y at a stem's x, y₁ + s × (x − x₁) / w) is rounded once, half to even. Candidate lists (R-35, R-45, R-53) are enumerated in a fixed order; every remaining tie is broken by step, then voice number, then element ID (S-032-R-68). Results are D1 (S-030-R-121).

### 5.15 Services for M04 (SPEC-012 C-12-07)
**SPEC-033-R-120 Geometry-free services.** The notation resolver (S-030-R-06) MUST offer, for any range, needing no font and no layout geometry: `beamGroups(range, layout)` (R-30 to R-34: groups, joins per level, hooks); `beamModesFor(range, layout, targetBeaming)` (R-121); `stemDirections(range, layout)` (R-20 to R-25, R-37 directions); `tieDirections(range, layout)` (R-70); `tupletDisplay(range, layout)` (R-60, R-61). Together with SPEC-040-R-82 they are what SPEC-012 needs for R-53, R-67, R-73 and R-109, and what SPEC-013 needs for beaming of imported MIDI. For a range that does not start at the flow's first bar, a service MUST build the entry context of R-02 itself: clef, key and meter from the stored maps, and incoming ties and beam groups from the previous bar's content, so that it needs no pipeline (M04 precedes it) *(0.2, R21 m8)*.

**SPEC-033-R-121 Inverse beaming (import).** Given a voice's target beaming (for MusicXML: per event and level 1–8, `begin`, `continue`, `end`, `forward hook`, `backward hook`), `beamModesFor` MUST return stored modes as follows, processing events left to right and recomputing R-31/R-32 on the prefix with the modes chosen so far: let J_t be the number of levels at which the target joins event i to event i − 1 (0 if either is unbeamed in the target) and J_c the same for the current result; if J_t = J_c, `auto`; else if J_t = 0: `none` when event i is unbeamed in the target, otherwise `begin`; else if J_t equals the smaller beam count of the two events: `continue`; else `break-to-level-(J_t + 1)`. A `none` on event i also breaks the pair (i, i + 1); the recomputation on the prefix includes it, so J_c at i + 1 is taken with it. **Representable targets.** Stored modes express exactly the targets in which (a) every joined event is beamable by R-31 item 1 (no quarter or longer, no space, no rest unless `beams.acrossRests` = `inside`, grace events only within their grace group), (b) no join crosses a tuplet boundary against R-31 (ii), and (c) the joined levels of each pair are nested (a join at level k implies joins at levels 1 … k − 1). Before computing modes, a non-representable target MUST be reduced to its **nearest representable target**: joins violating (a) or (b) are removed, and each pair's joins are cut to the longest nested prefix of levels; each reduction gives SPEC-012 an `approximated` entry. Hook directions cannot be stored (M R-051); where the target's hook direction differs from R-33's, SPEC-012 reports an `approximated` entry. *Property:* for every representable target (and for the reduction of any other), applying R-31/R-32 to the returned modes reproduces the target's joins at every level (T-033-19), and no mode other than `auto` is stored where automatic beaming already agrees (SPEC-012-R-73 "only where it differs") *(0.2, R21 M5: v0.1 claimed the property for every target)*.

**SPEC-033-R-122 Schedule (recommendation).** The services of R-120 SHOULD be implemented as the first slice of S0, during M04, so that SPEC-012's derivation-dependent paths and round-trip tests run with derivations from the start, and M06 reuses the same implementation (S-030 §5.13's recommendation). Until they exist, SPEC-012's fallbacks apply.

---

## 6. Invariants
- **SPEC-033-INV-01** S0 outputs depend on no font, metric or geometry (R-01; S-030-R-06).
- **SPEC-033-INV-02** All events of one beam group on one staff share one stem direction; a cross-staff group's directions follow R-37.
- **SPEC-033-INV-03** Without stored modes, no primary beam crosses a `primary` boundary of the record, so beat 3 of 4/4 is always visible (EQ-08).
- **SPEC-033-INV-04** Without beam overrides, no beam inside a staff leaves a white wedge thinner than `beams.minWedge`, and every beamed stem is at least its minimum (EQ-16).
- **SPEC-033-INV-05** Dots are centred in spaces, never on lines.
- **SPEC-033-INV-06** Every accidental of a stack lies entirely left of its column's noteheads, and no two class A items of a staff overlap except intended contacts (EQ-02, EQ-09).
- **SPEC-033-INV-07** Every music glyph is drawn at its event's E with a similarity transform (EQ-01, BUG-002).
- **SPEC-033-INV-08** Modes from R-121 reproduce the target beaming under R-31/R-32 for every representable target, and its nearest representable target otherwise (R-121).

## 7. Operations and behaviours
1. **Flip a stem, change a beam mode, move a rest vertically, set a tie's direction** (SPEC-021 commands): each stores an override (M R-048, R-051, R-049; R-121 placement on the `tie` derived key); the next layout follows R-20, R-32, R-41, R-70; "Use default" removes it (S-030-R-53).
2. **Drag a beam end or a stem end:** stores a beam-slope or stem-length override (M R-121); R-35 item 8, R-23 item 5.
3. **Change a beaming record or a beam/stem rule for an instrument family:** an ordinary style or rule edit (S-030 §5.6); only the staff-bars in scope recompute (R-06).
4. **Change the music font:** S0 is untouched; S1 and later recompute; stacks and beams follow the new font's metrics (ENG-078).
5. **Errors:** layout never fails (S-030-R-10); impossible modes are ignored with W-033-01; font problems give W-033-04/05; all warnings name the bar, staff and voice.

## 8. Performance and quality targets
Shares of SPEC-032 §8 budgets (reference machines and documents of SPEC-900; `[confirm]` at M06, C-033-15):

| ID | Target | Document | Statistic | Limit |
|---|---|---|---|---|
| PT-033-01 | S0.3 for a one-note edit (edited staff-bar and context chain until cutoff) | ORCH-40×300 | p95 | ≤ 0.2 ms (of S0's 0.5 ms; SPEC-040 has the rest) |
| PT-033-02 | S1 of one staff-bar of typical content | ORCH-40×300 | p95 | ≤ 0.35 ms (of S1's 0.7 ms per edit) |
| PT-033-03 | S4 sub-step (2) for one system | ORCH-40×300 | p95 | ≤ 1.0 ms (of S4's 2.5 ms) |
| PT-033-04 | Full layout shares | ORCH-40×300 | median | S0.3 ≤ 60 ms; S1 ≤ 250 ms; S4.2 ≤ 140 ms (within PT-032-04) |
| PT-033-05 | One beam placement (R-35), 8-event group | — | mean | ≤ 10 µs |
| PT-033-06 | Memory per staff-bar | ORCH, BB | mean | S0.3 part ≤ 0.5 KB; S1 ≤ 3.5 KB (S-032-R-48) |

Quality targets: EQ-02 (class A), EQ-08, EQ-09 (placement), EQ-16 and EQ-17 (tie endpoints) with 0 violations on all M06 goldens and the corpus; EQ-01 with 0 non-uniform music glyphs.

## 9. Test obligations
Golden kinds follow S-030-R-111. "Literature cases" are cases **authored by us** that reproduce a rule a cited book states, with the book and chapter in the case's description; no figure is copied. All goldens run with each bundled music font (S-030 §5.13, ENG-112).

| Test | Verifies | Kind |
|---|---|---|
| T-033-01 Steps for every clef (incl. octave clefs) over the full range | R-10 | verified |
| T-033-02 Chord sides: every chord of 2 to 7 notes within an octave with every pattern of adjacent steps, both stem directions; same-step pairs; literature cases (Gould ch. 2) | R-14 | verified (exhaustive) |
| T-033-03 Two voices at one onset: head types × dots × interval (unison, second, crossing), three and four voices | R-15 | verified |
| T-033-04 Ledger lines: lengths, merging across normal/displaced heads and voices, shortening beside accidentals | R-16 | verified on G3 |
| T-033-05 Stem direction: table over all steps and chord shapes; property: reflecting all steps about step 0 flips every derived direction except middle-line ties resolved by `stems.middleLine` | R-20 to R-22, R-24 | verified + property |
| T-033-06 Voice roles under both `stems.multiVoiceScope` values; overrides at event and cell level | R-20, R-21 | verified |
| T-033-07 Unbeamed stem lengths per step, flags, middle-line extension, outward shortening, overrides; joins ≥ 32 q | R-23, R-26 | verified on G3 |
| T-033-08 Beam grouping per Appendix A.2 meter with authored rhythms (Gould ch. 6 literature cases), including eight sixteenths in a half bar of 4/4 (beamed by the beat) and eighths in 5/4 and 7/4 with combined beat groups (beamed by the quarter); properties: groups never cross a `primary` boundary without a mode; no event with two or more beams is joined across a `primary` boundary by `joinWhenUniform`; beat 3 of 4/4 visible; local meters | R-30, R-31, INV-03 | verified + property |
| T-033-09 Beam modes, including `break-to-level-n` and `continue` across a barline; hooks for dotted rhythms | R-32, R-33 | verified |
| T-033-10 Beam placement: random groups (pitches, rhythms, beam counts, rests, staff positions): every result meets H1–H4, slant never against s_d, \|s\| ≤ limits; authored literature cases (Ross: seconds, thirds, wide leaps, repeated notes, concave groups, beams outside the staff) | R-35, R-36, INV-04, EQ-16 | property + verified |
| T-033-11 Cross-staff beams evaluated at gaps D₀ − 2 sp … D₀ + 6 sp: stems ≥ Mᵢ and beams clear of both staves for D ≥ D_min; beam midway; each κ = ½ vertex equals round(exact value at D) (one rounding) | R-37 | verified |
| T-033-12 Rests: single-voice positions; two to four voices: nominal extents clear by the clearance; the exact checker finds 0 overlaps; merging; ledger-line rests; override | R-40 to R-42 | verified + checker |
| T-033-13 Dots: chords and clusters, voices, rests; property: no dot centred on a line | R-45, R-46, INV-05 | verified + property |
| T-033-14 Accidental stacks: all chords of up to 6 accidentals (random glyphs, enclosures, microtonal) → 0 overlaps, order of R-52, octave alignment; literature cases (Gould ch. 3); defect injection: a font with wrong cut-outs triggers R-55's fallback and W-033-05 | R-50 to R-55, EQ-09 | property + verified |
| T-033-15 Tuplets: bracket shown/hidden, sides, nesting clearances, cross-staff | R-60 to R-64 | verified |
| T-033-16 Ties: direction table (single, chords odd/even, voices, overrides); endpoint gaps; line avoidance; system breaks; l.v.; rod honoured by SPEC-034 | R-70 to R-74, EQ-17 | verified on G3 |
| T-033-17 BUG-002 guard: every music glyph run of every M06 golden has a similarity transform and em size round(4096 f) for its event's f; injected non-uniform scale is detected (with S-030 T-030-13, SPEC-031 T-031-16) | R-12, R-13, INV-07 | G3 scan |
| T-033-18 Resolved-notation dump (proposed addition to SPEC-901-R-69, C-033-12): S0 run alone without fonts equals the pipeline's S0 | R-01, R-03, INV-01 | verified (S-030 T-030-10) |
| T-033-19 Inverse beaming: random target beamings over random meters and rhythms, representable and not → reduction (R-121) → modes → R-31/R-32 reproduce the (reduced) target; every reduction reported; no non-`auto` mode where automatic beaming agrees; MusicXML round trip with SPEC-012 | R-121, INV-08 | property |
| T-033-20 Invalidation: each R-06 row recomputes only its listed units; incremental = from scratch after random edits | R-06, R-02 | property (SPEC-032 T-032 series) |
| T-033-21 Clefs, key signatures for every key in treble, bass, alto, tenor (Appendix E), cancellations, meters (simple, compound, additive, common, large), barlines | R-100 to R-103 | verified |
| T-033-22 Overlap checker on all M06 goldens and the corpus: 0 class A overlaps | EQ-02, R-110, R-111 | checker |
| T-033-23 Determinism: S0 to S4 outputs identical across platforms and thread counts | R-130 | D1 parity |
| T-033-24 Performance PT-033-01 to PT-033-06 | §8 | benchmark |
| T-033-25 Owner check M06: rows "stems", "beaming by beat", "accidentals", "dots", "two-voice rests" of the FB §S checklist on the owner's charts and three public-domain works | EQ-15 | owner |

## 10. Open questions

### 10.1 For the owner `[owner]`
- **Q-033-01 Four eighth notes in 4/4.** When a half bar of 4/4 is all eighth notes, beam them in one group of four (proposed: common in big-band charts and allowed by Gould, and beat 3 still shows) or always in pairs by the beat? Rhythms with sixteenths or rests are beamed by the beat either way.
- **Q-033-02 Beams across rests.** Break beams at rests (proposed default, as most charts do), or carry the beam over a rest inside a beat (Gould's preference in complex rhythms)? Either way you can set it per instrument or family with an engraving rule.
- **Q-033-03 Brackets on beamed triplets.** Hide the bracket when the beam already shows the triplet, showing just the "3" (proposed), or always show brackets?
- **Q-033-04 Stems in two-voice bars.** In a bar where voice 2 appears only part of the time, keep voice 1's stems up for the whole bar (proposed; Gould's practice) or let them follow the staff position where voice 2 is silent?

### 10.2 Items to confirm `[confirm]`
| ID | Item | Where settled |
|---|---|---|
| C-033-01 | Numbers from the literature quoted from general knowledge: stem lengths, extra length per flag, outward shortening progression, beamed minimum stem, slant per step and maxima, cue and grace scales, dot and accidental gaps, hook length, tuplet distances, rest positions, breve bar rest, l.v. length | check against Gould, Ross, Read; owner's M06 PDFs |
| C-033-02 | Same-step notes in one chord (R-14 item 3); offsets with three or more voices (R-15 item 4) | literature check; M06 goldens |
| C-033-03 | `stems.multiVoiceScope` default (with Q-033-04) | owner |
| C-033-04 | Merging identical rests of several voices (R-41 item 1) | literature check |
| C-033-05 | SMuFL names: longa and maxima heads and rests, notehead parentheses, accidental enclosures, large time-signature glyphs, change-clef variants, flag anchors' registration (Appendix C) | SPEC-031 C-031-01 |
| C-033-06 | Cross-staff evaluation by SPEC-035 with coefficients κ from exact rationals (R-37); the staff-gap demand as an S5 input; `beams.crossStaffClearance` default — *evaluation answered by SPEC-035 (R-41, R-42 (4), R-44 one rounding, R-91 never stretched; §5.14, R24); the default stays to calibrate* | M06 goldens |
| C-033-07 | Class A clearances adopted into `collision.clearance.*`; the intended-contact table (R-110, R-111) | SPEC-038 |
| C-033-08 | `beams.minWedge` = 0.3 sp (C-030-16; 0.2, R21 M8), calibrated on the corpus and on fonts with beam thickness ≠ 0.5 sp and staff lines ≠ 0.13 sp | M06 goldens |
| C-033-09 | Nominal rest extents (Appendix A.3) contain every bundled font's rest glyphs | M06 font check |
| C-033-10 | S-030-R-02's "stem lengths" in S4 read as **beamed** stems; unbeamed stems are S1 (R-23), because S2 needs flag extents and they do not depend on x — *applied in SPEC-030 v0.3 (R24)* | — (closed) |
| C-033-11 | Appendix B role additions to S-030 Appendix A (`tie`, `stem` hide override, `restLedger`, `keyCancellation`) — *applied in SPEC-030 v0.3 Appendix A, with every row of Appendix B (R24)* | — (closed) |
| C-033-12 | Resolved-notation dump added to SPEC-901-R-69 (G10), beside SPEC-040's C-040-12 — *applied in SPEC-901 v0.5 (R24)* | — (closed) |
| C-033-13 | Ties of partly tied chords (R-70 item 4); endpoint constants; whether a tie between notes whose stems point different ways curves above (Gould ch. 2), instead of following the source note (R-70 item 3) (R21 m5) | literature check |
| C-033-14 | Key-signature steps for soprano, mezzo-soprano, baritone and other C and F clef positions (Appendix E) | literature check |
| C-033-15 | Performance shares of §8 | M06 measurement |
| C-033-16 | Answer to C-040-15: SPEC-040's `maxBeats` counts the **meter's beat grouping** (M R-032), not the beaming record's spans, so a beaming preference never changes which courtesy accidentals print | SPEC-040 (no change needed) |
| C-033-17 | Beaming records for 6/4, 3/8 and 3/4 (`beams.threeFourEighths`) in Appendix A.2; the derived rule for x/4 and x/2 meters with combined beat groups (R-30, R21 M4); an optional record breaking sixteenth beams by the eighth in 6/8, 9/8, 12/8 (R21 m9) | literature check |
| C-033-18 *(0.3, R24; SPEC-035 C-035-02)* | An **S1 upper bound** of the cross-staff staff-gap demand D_min (R-37), so that SPEC-035's S5b height bounds (SPEC-035-R-60 item 2), which read no S4 result, stay conservative for cross-staff beams. Not designed by any review | SPEC-033 revision, with SPEC-035 |
| C-033-19 *(0.3, R24; SPEC-034 C-034-05)* | Checks SPEC-034 relies on: rest anchors at the rest's left ink; after-grace anchoring; the back-to-back repeat barline form; tuplet brackets create no rod | SPEC-033 revision, with SPEC-034 |

### 10.3 Proposed changes to SPEC-001 (for the owner; none needed for M06)
SPEC-001 v0.4 is approved (OD-901); nothing here changes it without the owner's approval.
- **P-033-01 Stemless notes.** MusicXML `stem none` and some styles need a note drawn without a stem (SPEC-012-R-67 now approximates it). Preferred: no model change, by letting the `stem` part role accept a hide override keyed by (event ID, `stem`) through M R-213's derived keys (C-033-11). Only if the owner's model review finds that M R-213 does not cover parts of a stored element, add an event flag `stemless`. What a hidden stem does is R-23 item 6 (no flag, not beamed); because the override is per layout, SPEC-012 writes it in every layout of the score (R21 m7).
- **No change** is needed for tie direction (an override on the `tie` derived key, R-70), hook direction (reported as approximated on import, R-121), cross-staff beams (M R-048 staff shift) or feathered beams (M R-051).

### 10.4 Uncertainties stated plainly
- Chapter titles of Gould were checked against the publisher's table of contents; the practices are stated from general knowledge of the books, and several numbers (C-033-01) need checking against the printed editions.
- The beam search (R-35) and the accidental placement (R-53) are designed here; their costs and tolerances have not yet been tried on a corpus.

## 11. Change log
| Version | Date | Author | Change |
|---|---|---|---|
| 0.1 | 9 Dec 2026 | fresh specification agent (session `2026-12-09-A-SPEC-033-notes-chords-rhythm`) | First draft. |
| 0.2 | 9 Dec 2026 | Review R21 (fresh agent, not the author; `reviews/SPEC-033-review-R21.md`): 0 Blocker, 8 Major, 12 Minor. **Majors applied:** M1 step formula sign (R-10, with examples); M2 S0 rest rule uses geometry-free nominal extents from settings, no S1 result or font (R-41 item 3, R-38, R-01 footprint, Appendix A stages); M3 `joinWhenUniform` limited to one-beam notes (R-30 (b), R-31 (i), record type); M4 derived beaming for x/4 and x/2 meters by the denominator unit (R-30, A.2 rows 5/4, 7/4, other); M5 inverse beaming: representable targets, reduction and reporting, contradictory sentence replaced (R-121, INV-08, T-033-19); M6 cross-staff κ = ½ vertices output exact and rounded once by SPEC-035, D_min keeps beams clear of both staves (R-37, new `beams.crossStaffClearance`, T-033-11, C-033-06); M7 S1 reach declared for cross-staff partner staff-bars (R-04); M8 `beams.minWedge` default 0.3 sp with reasoning (R-35, Appendix A, C-033-08). **Minors applied:** m1 repeat barlines (R-103); m2 footprints (R-01, R-04); m3 invalidation rows (R-06); m4 beam groups over several barlines (R-01, R-02 item 5); m7 hidden stems (R-23 item 6, P-033-01); m8 service entry context (R-120); m10 with M6; m5 and m9 recorded as `[confirm]` (C-033-13, C-033-17). T-033-08 extended. No owner decision added; requirement numbering unchanged. Status set to **Reviewed (agent)**. |
| 0.3 | 10 Dec 2026 | Review R24, combined engraving consistency pass (fresh agent; `reviews/CONSISTENCY-review-R24.md`) | C-033-06, C-033-10, C-033-11, C-033-12 marked answered or applied (SPEC-035, SPEC-030 v0.3, SPEC-901 v0.5); new C-033-18 (S1 upper bound of D_min, from SPEC-035 C-035-02) and C-033-19 (SPEC-034 C-034-05's checks), both `[confirm]`; Appendix B heading. No requirement text changed; status stays **Reviewed (agent)**. |

---
## Appendix A. Registry descriptors (namespaces `notes.`, `stems.`, `beams.`, `rests.`, `dots.`, `tuplets.`, `grace.`, `clefs.`, `keys.`, `meters.`, `ties.` endpoints)
Common to all rows unless stated: levels L3 (layout), L4 (engraving rule, when **R** is marked: rule-targetable by instrument, type or family scope), L5 (score) (S-030-R-50); not font-dependent; scale `staff`; since style schema 1; legacy value = default (no earlier Jubelle Next files exist); UI group Style › Notes, Beams, Rests and dots, Tuplets, Ties, Clefs and signatures (SPEC-094). Lengths in sp. Footprint: the stage that reads the setting (S0, S1, S4). Defaults marked † are `[confirm]` C-033-01. `barlines.` needs no setting of its own at M06 (line weights are `engraving.*`).

### A.1 Settings
| ID | Type | Default | Range | Stage | R | Meaning (tooltip) | Source |
|---|---|---|---|---|---|---|---|
| `staff.cueScale`, `staff.graceScale` (SPEC-030 namespace; values confirmed here) | ratio | 0.750†, 0.650† | 0.500–1.000 | S1 | – | Size of cue and grace notes. | Gould ch. 5, Part III; ENG-097 |
| `notes.breveStyle` | enum `round`, `square` | `round` | — | S1 | – | Shape of breve noteheads. | Gould ch. 1 |
| `notes.shareUnisons` | enum `whenIdentical`, `never` | `whenIdentical` | — | S0 | – | Let two voices share one notehead on the same note. | Gould ch. 2 |
| `notes.accidentalGap` | length.sp | 0.200† | 0.000–1.000 | S1 | R | Space between an accidental and its note. | Gould ch. 3 |
| `notes.accidentalStackGap` | length.sp | 0.100† | 0.000–1.000 | S1 | – | Space between accidentals in a chord. | Gould ch. 3; Ross |
| `notes.accidentalUseCutOuts` | bool | true | — | S1 | – | Let accidentals nest using the font's cut-outs. | SMuFL; Jubelle design |
| `notes.accidentalAlignTolerance` | length.sp | 0.150 | 0.000–0.500 | S1 | – | Line up nearly aligned accidentals in a chord. | Jubelle design |
| `notes.ledgerAccidentalGap` | length.sp | 0.100† | 0.000–0.500 | S1 | – | Space between an accidental and a shortened ledger line. | Ross |
| `notes.ledgerMinExtension` | length.sp | 0.150† | 0.000–0.500 | S1 | – | Shortest ledger-line overhang beside an accidental. | Ross |
| `notes.minClearance` | length.sp | 0.100 | 0.000–0.500 | S1, S4 | – | Smallest gap between other note symbols. | Jubelle design |
| `stems.length` (SPEC-030 §5.9) | length.sp | 3.500 | 2.000–6.000 | S0 (R-41 nominal), S1, S4 | R | Normal stem length (an octave). | Gould ch. 1; Ross; Read |
| `stems.middleLine` | enum `down`, `followNeighbours` | `down` | — | S0 | R | Stem direction of a note on the middle line. | Gould ch. 1; Read |
| `stems.extendToMiddleLine` | bool | true | — | S1, S4 | – | Stems of notes far from the staff reach the middle line. | Gould ch. 1; Ross |
| `stems.extraPerFlag` | length.sp | 0.500† | 0.000–1.500 | S1 | – | Extra length per flag beyond two. | Gould ch. 1 |
| `stems.outwardMin`, `stems.outwardShortenStep` | length.sp | 2.500†, 0.250† | 1.500–3.500, 0.000–0.500 | S1 | R | Shortest stem and shortening per step for stems pointing away from the staff. | Gould; Ross; Jubelle design |
| `stems.multiVoiceScope` | enum `bar`, `event` | `bar` (Q-033-04) | — | S0 | R | Over what span a second voice makes stems go up and down. | Gould ch. 2 |
| `beams.grouping` | list<record BeamingRecord> | Appendix A.2 | — | S0 | R | How notes are beamed in each time signature. | Gould ch. 6 |
| `beams.fourFourEighths` | enum `halfBar`, `beat` | `halfBar` (Q-033-01) | — | S0 | R | Beam four eighths together in each half of 4/4. | Gould ch. 6; FB §S |
| `beams.threeFourEighths` | enum `beat`, `wholeBar` | `beat` | — | S0 | R | Beam six eighths of 3/4 together. | Gould ch. 6 (C-033-17) |
| `beams.acrossRests` | enum `never`, `inside` | `never` (Q-033-02) | — | S0 | R | Carry beams over rests inside a group. | Gould ch. 6; FB §AA |
| `beams.stemlets` | bool | false | — | S0, S4 | R | Short stems on rests under a beam. | Gould ch. 6 |
| `beams.directionRule` | enum `extreme`, `majority` | `extreme` | — | S0 | R | Which notes decide a beamed group's stem direction. | Gould ch. 1; Read; Ross; ENG-043 |
| `beams.hookLength` | optional<length.sp> `auto` | `auto` (notehead width) | 0.500–2.000 | S1, S4 | – | Length of a fractional beam. | Gould ch. 1 |
| `beams.minStem` | length.sp | 2.500† | 1.500–3.500 | S4 | R | Shortest beamed stem (for one beam). | Ross; Gould ch. 1 |
| `beams.slantPerStep` | length.sp | 0.250† | 0.000–0.500 | S4 | R | Beam slant per step between the outer notes. | Ross |
| `beams.maxSlant` | length.sp | 1.000† | 0.000–3.000 | S0 (R-41 nominal), S1, S4 | R | Largest beam slant. | Ross; Gould ch. 1 |
| `beams.maxSlope` | ratio | 0.500† | 0.000–1.000 | S4 | R | Largest slant per unit of beam length. | Jubelle design |
| `beams.flatWhenInnerExceeds` | bool | true | — | S4 | R | Flat beam when an inner note is beyond both ends. | Gould ch. 1 |
| `beams.flatForRepeatedPattern` | bool | true | — | S4 | R | Flat beam for repeated note patterns. | Gould; FB §AA; ENG-043 |
| `beams.quantumInStaff`, `beams.quantumOutside` | length.sp | 0.250, 0.125 | 0.0625–0.500 | S4 | – | Steps in which beam positions are chosen. | Ross; Jubelle design |
| `beams.minWedge` | length.sp | 0.300 (C-033-08; R21 M8) | 0.000–0.500 | S4 | – | Thinnest white gap allowed between a beam and a staff line. | Ross; EQ-16 |
| `beams.restClearance` | length.sp | 0.250† | 0.000–1.000 | S4 | – | Gap between a beam and a rest under it. | Gould ch. 6 |
| `beams.crossStaffSlant` | enum `flat`, `contour` | `flat` | — | S4 | R | Slant of beams between two staves. | Gould; Jubelle design |
| `beams.crossStaffClearance` *(0.2, R21 M6)* | length.sp | 0.500† | 0.000–2.000 | S4 | – | Smallest gap between a cross-staff beam and the staves it lies between. | Jubelle design (C-033-06) |
| `beams.systemBreakExtension` | length.sp | 1.000† | 0.000–3.000 | S4 | – | Overhang of a beam continued on the next system. | Gould ch. 1 |
| `beams.featherLines` (M07) | int | 3 | 2–6 | S4 | – | Lines in a feathered beam. | Gould; NOT-052 |
| `rests.breveBarRest` | bool | true† | — | S0, S1 | – | Use a breve rest for whole-bar rests of long bars. | Gould ch. 1 |
| `rests.mergeIdentical` | bool | true† | — | S0 | R | One rest for several voices resting together. | Gould ch. 2 (C-033-04) |
| `rests.voiceOffsetSteps` | int | 2 | 0–8 | S0 | R | How far rests of voices move up or down (steps). | Gould ch. 2 |
| `rests.voiceClearanceSteps` | int | 1 | 0–4 | S0 | – | Gap between a voice's rest and the other voice's notes (steps). | FB §S |
| `dots.noteGap`, `dots.betweenDots` | length.sp | 0.250†, 0.250† | 0.000–1.000 | S1 | – | Gap before the first dot and between dots. | Gould ch. 2 |
| `dots.lowerVoiceBelow` | bool | true | — | S1 | – | Lower voice: dots of line notes in the space below. | Gould ch. 2 |
| `tuplets.bracketAuto` | enum `whenNotBeamed`, `always` | `whenNotBeamed` (Q-033-03) | — | S0 | R | When tuplet brackets show. | Gould ch. 7 |
| `tuplets.side` | enum `stemSide`, `above`, `noteheadSide` | `stemSide` | — | S0 | R | Side for tuplet numbers and brackets. | Gould ch. 7; Read |
| `tuplets.numberFont` | enum `music`, `text` | `music` | — | S1, S4 | – | Tuplet numbers from the music font or a text style. | SPEC-031-R-87 |
| `tuplets.beamGap`, `tuplets.clearance` | length.sp | 0.500†, 0.500† | 0.000–2.000 | S4 | R | Distance of tuplet numbers from beams and notes. | Gould ch. 7 |
| `tuplets.hookLength`, `tuplets.numberGap` | length.sp | 0.500†, 0.200† | 0.000–1.500 | S4 | – | Bracket end hooks; gap around the number. | Gould ch. 7 |
| `grace.stemDirection` | enum `up`, `followVoice` | `up` | — | S0 | R | Grace-note stems in single-voice music. | Gould ch. 5 |
| `grace.beam` | bool | true | — | S0 | – | Beam groups of grace notes. | Gould ch. 5 |
| `grace.slashBeamed` | enum `firstStem`, `none` | `firstStem` | — | S4 | – | Slash on beamed acciaccaturas. | Gould ch. 5 |
| `grace.slashThickness` | optional<length.sp> `auto` | `auto` (stem thickness) | 0.050–0.300 | S1, S4 | – | Thickness of the grace slash. | Jubelle design |
| `ties.outerInset`, `ties.headGap`, `ties.innerGap` | length.sp | 0.300†, 0.200†, 0.150† | 0.000–1.000 | S4 | R | Where ties start and end near noteheads. | Gould ch. 2 |
| `ties.avoidLines`, `ties.lineClearance` | bool; length.sp | true; 0.150† | —; 0.000–0.500 | S4 | – | Keep tie ends off staff lines. | Gould ch. 2 |
| `ties.breakGap`, `ties.continuationLength` | length.sp | 0.500†, 1.500† | 0.000–3.000 | S4 | – | Ties across a system break. | Gould ch. 2 |
| `ties.lvLength` | length.sp | 1.500† | 0.500–4.000 | S4 | R | Length of "let ring" ties. | Gould ch. 2 |
| `ties.minLength` | length.sp | 1.000† | 0.250–3.000 | S1 (rod) | – | Shortest tie. | Jubelle design |
| `clefs.changeScale` | ratio | 0.750† | 0.500–1.000 | S1 | – | Size of clef changes. | Gould ch. 1 |
| `keys.accidentalGap`, `keys.cancelGap` | length.sp | 0.100†, 0.500† | 0.000–1.500 | S1 | – | Spacing in key signatures and before a new key. | Gould ch. 3 |
| `keys.useCutOuts` | bool | true | — | S1 | – | Let key-signature accidentals nest. | Jubelle design |
| `keys.cancel` | enum `changedOnly`, `all` | `changedOnly` | — | S1 | – | Which old accidentals are cancelled at a key change. | Gould ch. 3 |
| `meters.groupGap` | length.sp | 0.500† | 0.000–2.000 | S1 | – | Space between parts of a combined time signature. | Jubelle design |

**Record type `BeamingRecord`** (S-030-R-42): `meter` (list of numerators, denominator; or `default`); `primary` (list of rationals, sum = bar duration); `joinWhenUniform` (optional list of rationals, each a sum of consecutive `primary` spans; applies only to one-beam notes, R-30 (b)); `secondary` (map from level k ≥ 2 to a list of rationals; missing levels = `primary`). Validation: sums equal the bar duration, every span > 0; an invalid record is refused by commands and clamped on load to the derived default with a load-report entry (S-030-R-43).

### A.2 Built-in beaming table
Durations as fractions of a whole note. "Derived" = from the meter's beat grouping (M R-032). `[confirm]` C-033-17 for the rows marked †.

| Meter | `primary` | `joinWhenUniform` | `secondary` |
|---|---|---|---|
| 2/4 | 1/4, 1/4 | — | as primary |
| 3/4 | 1/4 × 3 | 3/4 when `beams.threeFourEighths` = `wholeBar` † | as primary |
| 4/4 | 1/4 × 4 | 1/2, 1/2 when `beams.fourFourEighths` = `halfBar` | as primary |
| 2/2, 3/2, 4/2 | 1/2 per beat | — | level 2 and below: 1/4 per span |
| 3/8 † | 3/8 | — | as primary |
| 6/8, 9/8, 12/8 | 3/8 per beat | — | as primary |
| 6/4 † | 1/4 × 6 | 3/4, 3/4 | as primary |
| additive (e.g. 2+2+3/8) | the groups | — | as primary |
| 5/4, 7/4 (any beat grouping) † | 1/4 per quarter | — | as primary |
| other | derived (R-30: beat groups for denominators of 8 or shorter; denominator units, or dotted units for compound groups, for 4 or longer) | — | as primary |

### A.3 Nominal rest extents (steps, relative to the reference step, upward positive) `[confirm]` C-033-09
whole [−1, 0]; half [0, +1]; quarter [−3, +3]; eighth [−2, +2]; 16th [−4, +2]; 32nd [−4, +4]; 64th [−6, +4]; 128th [−6, +6]; each further value adds 2 steps alternately below and above. Breve [−2, 0]. These are conservative envelopes to be checked against every bundled font at M06 (they must contain each font's ink, S-030-R-105).

## Appendix B. Part roles added to S-030 Appendix A (entered in SPEC-030 v0.3, R24; C-033-11 closed)
| Role | Kinds | D / ordinal | Band | Snap | Hit | Mob | Ovr |
|---|---|---|---|---|---|---|---|
| `tie` | note (tie forward) | D / S (note ID, 0): handle for the whole tie's direction | – (not printed; its segments are `tieSegment`) | – | – | B | placement (above/below) |
| `stem` (amended) | chord | – | 3 | staff | H3 | A | S (length), **H (hide)** (P-033-01) |
| `restLedger` | rest | – | 1 | y, staff | – | A | – |
| `keyCancellation` | key change | – | 3 | staff | H2 | A | H |
| `noteheadParenthesis`, `accidentalEnclosure` | note | – | 3 / 4 | staff | – | A | – |
| `beamHook` (part of `beam`) | beam group | D / S (first event of group, level, event) | 3 | staff | H3 | A | – |

## Appendix C. Derived anchors (answers SPEC-031-R-33 for SPEC-033's elements)
Each derived anchor is flagged with provenance (c) (SPEC-031-R-31). Coordinates in the glyph's own space (SMuFL registration).
| Glyph class | Anchor | Derived value |
|---|---|---|
| noteheads | `stemUpSE` | (bBoxNE.x, 0) (SPEC-031-R-33); the stem's right edge is placed on it (R-23) |
| noteheads | `stemDownNW` | (bBoxSW.x, 0); the stem's left edge is placed on it |
| noteheads | `splitStem*` | the corresponding `stemUpSE` / `stemDownNW` |
| noteheads, rests | `opticalCenter` | (bounding-box horizontal centre, 0) |
| flags (up) | `stemUpNW` | (0, 0): the flag's origin at the stem end's left edge `[confirm]` C-033-05 |
| flags (down) | `stemDownSW` | (0, 0) |
| flags | `graceNoteSlashSW` → `…NE` (up); `…NW` → `…SE` (down) | a segment of length 1.6 sp crossing the stem at one third of its length from the stem end, at 45° rising to the right (up stems) or falling to the right (down stems) `[confirm]` |
| accidentals, key-signature accidentals | `cutOut*` | none (solid box) |
| tuplet digits, time-signature digits | `numeralTop`, `numeralBottom` | bounding-box top and bottom |

## Appendix D. Provisional tie shape (M06, until SPEC-036 is approved)
For endpoints P₀ = (x₀, y₀) and P₃ = (x₃, y₃), direction σ (+1 above, −1 below), length ℓ = x₃ − x₀: height h = clamp(0.15 × ℓ, 0.25 sp, 0.8 sp) (listed provisional constants); outer curve: cubic with P₁ = (x₀ + ℓ/4, y₀ − σ × 4h/3), P₂ = (x₃ − ℓ/4, y₃ − σ × 4h/3) (a symmetric cubic reaches 3/4 of its control height); inner curve: the same with height h − `engraving.tieMidpointThickness` and endpoints moved by `engraving.tieEndpointThickness` towards the notes; the tie is the closed, filled path outer P₀ → P₃, then inner back to P₀ (SPEC-050-R-12). Every control point is computed in exact rationals and rounded once. Any value SPEC-036 defines replaces this appendix (a class (c) or (d) change under S-030-R-73 only if SPEC-036's shape differs for existing scores: SPEC-036 states which).

## Appendix E. Key-signature steps (R-101)
Steps of the accidentals in signature order (step 0 = middle line), from Gould ch. 3's standard patterns; other clefs `[confirm]` C-033-14.
| Clef | Sharps F C G D A E B | Flats B E A D G C F |
|---|---|---|
| treble (and treble 8va/8vb) | 4, 1, 5, 2, −1, 3, 0 | 0, 3, −1, 2, −2, 1, −3 |
| bass (and bass 8vb) | 2, −1, 3, 0, −3, 1, −2 | −2, 1, −3, 0, −4, −1, −5 |
| alto (C on step 0) | 3, 0, 4, 1, −2, 2, −1 | −1, 2, −2, 1, −3, 0, −4 |
| tenor (C on step 2) | −2, 2, −1, 3, 0, 4, 1 | 1, 4, 0, 3, −1, 2, −2 |

## Appendix F. Requirement-to-inventory traceability
| Requirements | Inventory and goals |
|---|---|
| R-01 to R-07 | ENG-002, ENG-041 (stage frame), APP-152 (locality) |
| R-10 to R-16 | NOT-004, NOT-021, NOT-042, NOT-043, ENG-097, ENG-001, BUG-002, ENG-055, EQ-01 |
| R-20 to R-27 | NOT-021, NOT-036, NOT-038, ENG-084, ENG-043, EQ-08 |
| R-30 to R-34 | NOT-007, NOT-006, NOT-036, NOT-084, ENG-083, EQ-08 |
| R-35 to R-39 | ENG-006, ENG-043, NOT-042, NOT-052, EQ-16 |
| R-40 to R-43 | NOT-004, NOT-021, NOT-023, ENG-084 |
| R-45 to R-47 | NOT-004, ENG-083, EQ-09 |
| R-50 to R-56 | NOT-029 (placement), NOT-051, ENG-055, ENG-083, EQ-09 |
| R-60 to R-64 | NOT-006, ENG-046 (tuplet numbers), EQ-02 |
| R-70 to R-74 | NOT-005, ENG-007, EQ-17 |
| R-80, R-85, R-86 | ENG-008, ENG-089 (interface), NOT-036, NOT-043 |
| R-90, R-110, R-111 | ENG-046, ENG-083, EQ-02, APP-050 |
| R-100 to R-104 | NOT-009, NOT-010, NOT-011 |
| R-120 to R-122 | FIL-006 and SPEC-012 C-12-07 (MusicXML beams, stems), NOT-007 |
| R-130 | ENG-051, EQ-10 |
