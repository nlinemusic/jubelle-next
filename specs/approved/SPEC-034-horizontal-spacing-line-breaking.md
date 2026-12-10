# SPEC-034: Horizontal spacing and line breaking

| Field | Value |
|---|---|
| ID | SPEC-034 |
| Title | Horizontal spacing and line breaking: multi-bar rest grouping (S0.1); onset columns, the duration-to-space function, springs and rods, system-start and system-end items (S2); the cost model, constraints and declarations behind SPEC-032's breaking methods (S3); justification and multi-bar rest extents (S4.1); parts, condensing and linked-passage interactions; registry settings, targets and tests |
| Status | **Reviewed (agent)** |
| Version | 0.3 |
| Date | 10 Dec 2026 (0.1 to 0.3) |
| Authoring session | fresh specification agent (prompt stored by the coordinator in `sessions/`) |
| Reviewers | R22 (`reviews/SPEC-034-review-R22.md`, 10 Dec 2026): 0 Blocker, 6 Major, 15 Minor; Majors applied in 0.2 |
| Roadmap | order 21; milestone **M06** (ROADMAP §M06: stages S2–S3, multi-bar rests; the line-breaking comparison for DN-20). Lyrics and chord-symbol widths (§5.6 R-34) take effect when SPEC-037/SPEC-039/SPEC-041 deliver those shapes (M07) |
| Depends on | SPEC-001 v0.4 **Approved (owner)** (R-028, R-031, R-032, R-034, R-036, R-090, R-091, R-095, R-112, R-116, R-117, R-119, R-148; OD-901); SPEC-030 v0.2 (R-01 to R-06, R-10, R-11, R-23, R-31, R-41, R-105, R-112, R-121, §5.9, EQ-03 to EQ-06, EQ-11, Appendix A); SPEC-032 v0.2 (R-01, R-10, R-14, R-15, R-23, R-24, R-27, R-29, R-31, R-32, R-40 to R-44, R-47, R-66, R-68, R-70); SPEC-033 v0.2 (R-14, R-15, R-56, R-72, R-90, R-100 to R-104); SPEC-040 v0.2 (R-42, R-53); SPEC-031 (R-100, R-104, R-126); SPEC-050 (R-01, R-02); SPEC-141 (R-72, INV-13); SPEC-900 (R-63, PB-006, PB-007, PB-020 to PB-024); SPEC-901 (R-54, R-55) |
| Feeds | SPEC-032 (the contracts of its §5.10 for S0.1, S2, S3), SPEC-033 (justified x for S4 sub-step 2), SPEC-035 (system membership, courtesy-item widths, available width interface), SPEC-036 to SPEC-039, SPEC-041 (column x positions; text rows' extents as rods), SPEC-080/084 (parts), SPEC-082/083 (condensing rounds), SPEC-085 (page-turn breaks), SPEC-091/094 (Stretch, Measures per system, Style pages) |
| Inventory items covered | **Primary:** ENG-024, ENG-083 (spacing proportional to duration), ENG-093, NOT-023 (multi-bar rests), ENG-003 (breaks, locks, keep-together, per-bar widths, measures per system: S3 side), ENG-057 (spacing controls), APP-121 and APP-125 (bars per system, measured), APP-141 (Stretch, Measures per system: semantics). **Shared:** NOT-009, NOT-010, NOT-011 (courtesy clef, key and meter at system ends: widths and placement), ENG-098 (courtesy items at page turns, via system ends), ENG-051 (steadiness, breaking side), ENG-061, ENG-065, ENG-095 (Apply Part Layout data as S3 input), ENG-032 (lyric widths, horizontal part, M07), ENG-074, ENG-075 (page-turn breaks as stored input), CND-017, CND-062 (interfaces), NOT-036 (grace spacing), NOT-006 (tuplet spacing), NOT-084 (local meters' widths) |

## 0. Summary for the owner (plain language)

This document decides how far apart the notes stand, how many bars go on each line (system), and how each line is stretched to the page width.

1. **Space follows duration, gently.** A note twice as long gets about 1.4 times the space (adjustable, the "spacing ratio" you asked for, ENG-024), not twice. Notes that sound together on different staves line up exactly. Triplets, dotted notes and grace notes follow the same rule (§5.3, §5.4).
2. **Space is consistent across a line.** The shortest note on a line decides how roomy the whole line is, so a quarter note gets the same space throughout a system (§5.4 R-23).
3. **Nothing collides.** Accidentals, dots, flags, grace notes, ledger lines, and later lyrics and chord symbols push notes apart only as much as needed (§5.5).
4. **Clefs, key and time signatures and barlines never stretch.** Only the space between notes stretches when a line is filled out (§5.6 R-41).
5. **At the end of a line** Jubelle shows the courtesy key and time signature, and a clef change, before the next line starts in the new key, time or clef; a repeat sign that starts the next line goes after its clef and key (§5.6).
6. **Multi-bar rests** form automatically where every staff rests, and break at rehearsal marks, double barlines, key, time and tempo changes and the other places you listed (ENG-093) (§5.2).
7. **Line breaks** are chosen by a cost that prefers evenly filled lines, avoids breaks inside ties, beams and hyphenated words, and prefers to start lines at rehearsal marks. Your own breaks, locks, keep-together ranges and "bars per system" (4–8 for big band) are always obeyed when they can be, with a plain warning when they can't (§5.9).
8. **The last line of a piece** is filled out only when it is at least three-quarters full; otherwise it is left at its natural width (§5.9 R-58).
9. **Both line-breaking methods you will compare at M06** (DN-20: best spacing vs. stability) use the same costs; you will get PDFs of each on your charts, with the number of lines that moved per edit and the speeds (§5.9 R-65).

Questions for you are in §10.1 (four, each with a proposed default). Proposed clarifications of the approved score model are listed separately in §10.3; none changes stored data you approved.

---

## 1. Scope and non-goals

### 1.1 Scope
1. S0 sub-step (1): multi-bar rest grouping and its local boundary predicate (SPEC-030-R-11; SPEC-032-R-32).
2. S2 as lead (SPEC-030-R-11): onset columns across staves, the duration-to-space function, springs (ideal widths), rods (minimum distances), optical adjustments, grace, clef-change and text widths, fixed items, system-start and system-end widths, the per-bar summary that S3 reads.
3. S3 as lead: feasibility, badness, penalties and constraints for the methods of SPEC-032 (`totalFit`, `firstFit`, `totalFitLockedSegments`), and every declaration SPEC-032-R-41, R-42, R-66 and R-70 require.
4. S4 sub-step (1): justified x positions (the system geometry record's x values, SPEC-030-R-23) and multi-bar rest extents and drawing.
5. Horizontal placement and visibility rules of courtesy clefs, keys and meters at system ends, and of repeat barlines at breaks.
6. Differences between parts and the score; the interactions with condensing and linked passages that SPEC-030 and SPEC-032 assign to S2 and S3.

### 1.2 Non-goals (and where they go)
| Topic | Owner |
|---|---|
| Pipeline mechanics: units, caching, invalidation, incremental DP reuse, convergence cutoff, survivor merging, scheduling | SPEC-032 (followed, not redefined) |
| Glyph shapes, column skylines, anchors, tie and hook rods, start/end item glyph widths | SPEC-033 |
| Which accidentals print, tie restatement candidates | SPEC-040 |
| Available width per system (page, margins, indents, names, brackets), vertical layout, page breaking, page-turn costs and look-ahead | SPEC-035; page-turn suggestions SPEC-085 |
| Lyrics, chord symbols, text shapes and rows (their widths enter here as rods) | SPEC-037, SPEC-039, SPEC-041 (M07) |
| Volta and line drawing across breaks | SPEC-039 `[confirm]` |
| Condensing classification and rounds | SPEC-082, SPEC-083; SPEC-032-R-31 |
| Commands (Stretch, Measures per system, Lock, Apply Part Layout) | SPEC-021, SPEC-091; data SPEC-001-R-116, R-117, R-148 |
| The default breaking method | DN-20 `[owner]` (stays open) |

## 2. Inputs used

**Owner (verbatim):** `inputs/user/2026-11-14 Requirements (authoritative).md` §2 "Custom engraving controls" ("More detailed control over note spacing and measure spacing"; "Save and reuse engraving presets"); §1 ("Reduce unnecessary engraving recalculations"). `inputs/user/2026-12-01 … Begin the Independent Development Process.md` (independent engine; professional engraving). No owner statement prefers a particular spacing formula; the "spacing ratio" wording comes from the inventory (ENG-024).

**Screened:** `inputs/screened/feature-brief.md` [FB] §S (spacing proportional to duration; multimeasure rests in parts broken at rehearsal marks, double bars, key, time and tempo changes; courtesy clefs and keys at page turns, still open; lyric hyphen spacing, still open), §X (house styles set "spacing and minimum bar width; multimeasure rests"; Big Band **4–8 bars per system**, measured), §Z and §AB (Apply Part Layout copies breaks, locks, keep-togethers, per-bar widths; a break inside a multimeasure rest: warning and skip option), §AA (steadiness; only affected systems move), §T (Stretch, Measures per system). `inputs/screened/condensing-requirements.md` [CR] (parts never condensed; tacet groups; convergence).

**Repository:** the specifications in "Depends on"; `architecture/ARCHITECTURE.md` §5.6 (S2 spring-and-rod model, S3 options (a)–(c), ARCH-R-26 no platform transcendental functions in decision paths); `ROADMAP.md` §M06; `DECISIONS.md` Part 3 (OD-901), DN-20 (open); `FEATURE_INVENTORY.md`.

**Public literature** (facts restated in our own words; chapter references from memory are marked `[confirm]`, as SPEC-030 C-030-14 does):
- Elaine Gould, *Behind Bars* (Faber Music, 2011): Section I, ch. 1 "Ground Rules", horizontal spacing of rhythms (proportional, not linear; consistent within a system; rests spaced like notes; grace notes close to their note); ch. 1 "Clefs" (a clef change at a barline goes before the barline); ch. 3 (key changes and courtesy signatures at system ends); ch. 5 (grace notes); ch. 6 (time signatures, courtesy meters); the layout chapters on scores and parts (systems, multi-bar rests and where they break, final systems) `[confirm]` section titles.
- Ted Ross, *The Art of Music Engraving and Processing* (1970): spacing set from the shortest value present in a line; fixed spaces around clefs, signatures and barlines `[confirm]`.
- Gardner Read, *Music Notation* (2nd ed., 1969): spacing proportional to duration, alignment of simultaneous notes, multi-measure rests `[confirm]`.
- Helene Wanske, *Musiknotation* (1988): Notenabstände and Zeilenausschluss (spacing and justification) `[confirm]`.
- John S. Gourlay, "Spacing a Line of Music" (Ohio State University, technical report, 1987): columns of simultaneous events, ideal spaces from the shortest duration in a column, justification by stretching the ideal spaces.
- Lippold Haken and Dorothea Blostein, "A New Algorithm for Horizontal Spacing of Printed Music" (*Proc. ICMC*, 1995): springs (stretchable ideal spaces) and rods (minimum distances that springs cannot compress below).
- W. Hegazy and J. S. Gourlay, "Optimal line breaking in music" (1987): bars as boxes, systems as lines, total-fit breaking for music.
- D. E. Knuth and M. F. Plass, "Breaking Paragraphs into Lines" (*Software: Practice and Experience*, 1981): badness as a cubic of the adjustment ratio, demerits (line penalty plus badness, squared, plus penalties), forced and forbidden breaks, the special last line.

No web page was fetched for this draft (one web search returned nothing relevant). No notation program's source, internals or algorithms were consulted.

## 3. Design principles (the reasoning)

- **DP1. Springs and rods.** Each gap between successive onset columns is a spring (an ideal width from durations, which stretches and compresses) and a set of rods (minimum distances from ink, which it may not compress below) (Gourlay; Haken and Blostein). This separates the musical question ("how much time passes") from the graphical one ("what must not touch"), and makes justification a monotone one-parameter problem.
- **DP2. Bars are independent units.** Every rod is kept inside one bar (ties and text crossing a barline are split into per-bar halves, R-34). So a bar's widths do not depend on its neighbours' positions, the per-bar summary is exact for S3, and an edit changes the summaries of only the bars it touches (SPEC-032 IP3).
- **DP3. Uniform scaling cancels in justification.** The shortest-note rule (R-23) multiplies every spring of a system by one factor. Justification rescales all springs to fill the width anyway, so this factor changes only what counts as a system's **natural** width (which S3 costs, and which an unjustified last system uses), never the relative spacing inside a justified system. This keeps the rule cheap and exact.
- **DP4. Integers, one rounding.** Every value S3 compares and every coordinate S4 emits is an integer in quanta (SPEC-032-R-01), rounded once by round-half-to-even from an exact rational of integer inputs; scalar factors are 16-fraction-bit fixed point rounded once; no platform transcendental function is used (ARCH-R-26). The duration function needs only powers of a rational and linear interpolation (R-20), so it is exact.
- **DP5. Instructions first, then quality.** The user's breaks, locks, keep-togethers and bars-per-system limits are constraints; quality costs decide only among breakings that satisfy them; where none does, the least-violating breaking is chosen and warned (EQ-06; SPEC-030-R-10).

## 4. Concepts and definitions

| Term | Meaning |
|---|---|
| **Unit** | A bar, or a multi-bar rest run (S0.1), treated by S2 and S3 as one unbreakable item. |
| **Position** | In a break segment (SPEC-032), position p ∈ 0 … n is the boundary after the p-th unit; a system **(i, j]** holds units i+1 … j. |
| **Onset column** | The set of event columns (SPEC-033 §4), across every presented staff of the layout, whose events start at one onset within a bar; grace notes excluded. Its **x** is the shared anchor x (SPEC-033-R-14) of its event columns. |
| **Gap g** | The span between column g and column g+1 (or the bar's end), with onset difference Δ_g (rational, whole notes). |
| **Governing duration d_g** | The shortest logical duration (SPEC-001-R-036) of any note or rest, any staff, any voice, not grace, that sounds throughout gap g; d_g = Δ_g if none does. Always d_g ≥ Δ_g. |
| **Spring** | A gap's ideal width w_g at relative stretch 1, in quanta. |
| **Rod** | A minimum distance between two x positions of one bar (column anchors, bar start, barline), in quanta. A **fixed item** is a rod with a zero spring. |
| **Relative stretch ρ** | The factor applied to every spring of a system (ρ = 1: natural; ρ = 0: rods only). |
| **Width function L(ρ)** | The width of a bar or system laid out at ρ by the forward pass of R-46; non-decreasing in ρ. |
| **Natural width N**, **minimum width M** | L(1) and L(0) of a system (with the system's shortest-note factor applied). |
| **Fill ratio σ** | A ÷ N for a system with available width A; SPEC-030 EQ-05's "stretch (actual ÷ natural width)". |
| **Duration class c(d)** | ⌊log₂ d⌋ for d in whole notes, computed exactly on rationals (c = −2 for any d in [¼, ½)). |
| **Mid-system start items**, **system-start items** | What stands at a bar's start when it does not, or does, begin a system (§5.6). |
| **System-end extra** | Width added when a unit ends a system (courtesy key and meter, end-only barline form), §5.6. |
| **Demerits** | The integer cost of one candidate system (§5.9). |

## 5. Normative requirements

Requirement IDs are `SPEC-034-R-nn`. "M R-nnn" abbreviates SPEC-001-R-nnn, "S-030", "S-032", "S-033" the other specifications' requirements. Settings are in Appendix A (values in SPEC-030-R-31's stored forms).

### 5.1 Stage contracts and numerics
*Answers SPEC-032-R-70 and C-032-01, C-032-04 for SPEC-034.*

**SPEC-034-R-01 S0.1 declaration.** Unit: bar (one boolean per bar, R-10); runs are derived by a prefix pass over the flags. Reads: bars b−1 and b of the layout's players (events, attachments, bar properties, key, meter and tempo maps, repeat and volta data, navigation markers, section starts) and the layout's stored breaks, locks and bars-per-system ranges at the boundary between them, and the layout's multi-bar rest switch (M R-112). Reach: the bar after (a bar's flag reads its predecessor). Style footprint: `mmrests.minBars`. No font footprint; geometry-free (S-030-R-06). Rounds: none. Warnings: none.

**SPEC-034-R-02 S2 declaration.** Unit: bar or multi-bar rest run (S-032 R-10, R-32), keyed by first bar ID (and length for a run). Reads: S1 results of the unit's bars (every presented staff) and of the **next bar** (its clef, key and meter changes, its start repeat, and the continuations of ties, beams, slurs and hyphenated lyrics across the boundary); S0 results of the unit's bars and the next bar; the S0.1 flags of the unit's bars and the next bar; the unit's width factors (M R-117); the reference staff space only through settings already converted by S-030-R-31. Reach: the bar before (its boundary facts read this bar). Style footprint: `spacing.*`, `mmrests.*` (widths), `breaking.courtesyKey`, `…Meter`, `…Clef` (they decide the end extra). Font footprint: through S1 only. Outputs: two parts (S-032-R-14): the **summary** (R-48), read by S3, and the **columns** (R-49), read by S4. Rounds: one per condensing round (R-71). Warnings: none (S4 and S3 report).

**SPEC-034-R-03 S3 declaration.** Unit: break segment (S-032 R-10). Reads: S2 summaries of the segment's units; the available width A(i) for a system starting at each position (SPEC-035; S-032-R-43 item 1); stored breaks, locks, keep-together ranges, bars-per-system ranges (M R-116, R-117); the flow's end. Style footprint: `breaking.*`. Output: system membership per system and the final-prefix part (S-032-R-66). DP state, tie rule, per-term reads and W: R-60 to R-62. Warnings: W-034-03, W-034-04 (§7).

**SPEC-034-R-04 S4 sub-step (1) declaration.** Unit: system (S-032 R-10). Reads: the S2 columns parts of the system's units; its system context (S-032-R-24: first unit, last unit, whether it is the flow's last system and unjustified, A, the shortest-note factor k of R-23). Style footprint: `spacing.*`, `mmrests.*` (drawing), `breaking.lastSystemJustify`, `engraving.hBarThickness`. Outputs: R-54. Warnings: W-034-01, W-034-02.

**SPEC-034-R-05 Numerics.** All widths, rods and positions MUST be integers in quanta of the layout's reference staff space (S-032-R-01). A value derived from settings and durations MUST be computed as an exact rational (arbitrary-precision or 128-bit integers, whichever never overflows for the allowed ranges) and rounded **once** to its integer unit by round-half-to-even (SPEC-031-R-100). Scalar factors (k of R-23, ρ of R-50, r of R-57) MUST be held in fixed point with 16 fraction bits, each rounded once. Sums MUST use 64-bit integers; products during justification and in badness (R-57) 128-bit *(0.2, R22 M1)*. No floating-point value and no platform transcendental function MAY reach any output or decision (ARCH-R-26; S-030-R-121). Lengths in staff spaces use the **reference** staff space (1 sp = 1024 q), except grace distances, which are multiplied by `staff.graceScale`.

### 5.2 Multi-bar rests (S0.1 grouping; S2 width; S4 drawing)
*Covers ENG-093, NOT-023, ENG-065 (layout side), C-032-04. Lit.: Gould, layout of parts, multi-bar rests `[confirm]`; Read, multi-measure rests `[confirm]`; FB §S.*

**SPEC-034-R-10 Boundary predicate.** Bar b MUST **join** the run of bar b−1 if and only if all of the following hold, from the data of bars b−1 and b only:
1. the layout's multi-bar rests are on (M R-112) and b is not the first bar of the flow;
2. both bars are **resting** for every player in the layout: each of the player's staves holds only rests (visible or hidden) in every voice, no cue notes, no bar-repeat, slash or other notation region, and no staff or system attachment anchored in the bar (annotation layers excepted, R-72);
3. no boundary marker lies between them: no rehearsal mark, tempo mark or tempo change, key change, meter change (global or local on any staff of the layout), section start or navigation marker in b; no jump at the end of b−1; the end barline of b−1 is `single` (any other kind, or an end repeat, breaks); no start repeat at b; no volta starts at b or ends at b−1;
4. no stored system, page or frame break after b−1, no system-lock or bars-per-system range boundary between them (R-14; Q-034-01).
*Reasoning:* items 2–3 are FB §S's list (rehearsal marks, double bars, key, time and tempo changes) completed with the other places a player must see the bar (repeats, voltas, signs, text). Emptiness is judged per **player**, not per presented staff, so grouping is independent of condensing and of hidden staves (R-71, R-73). The predicate reads two adjacent bars only, as S-032-R-32 requires.

**SPEC-034-R-11 Runs.** A **run** is a maximal sequence of bars in which every bar after the first joins its predecessor. A run of at least `mmrests.minBars` bars MUST be one multi-bar rest unit; shorter runs remain ordinary bars (each with its whole-bar rest). A run never crosses a flow boundary.

**SPEC-034-R-12 Width.** A multi-bar rest unit MUST have the structure of R-40 with one spring of ideal width `mmrests.width` (not multiplied by the shortest-note factor, R-23), a rod from content start to the end barline of at least `mmrests.minWidth`, and no columns. Its displayed count is the number of bars in the run.

**SPEC-034-R-13 Drawing (S4).** On every presented staff the unit MUST show: an H-bar, a filled rectangle of height `engraving.hBarThickness` centred on the middle line (step 0), from content start + `mmrests.hBarInset` to the end barline's left edge − `mmrests.hBarInset`, with a vertical stroke of thickness `engraving.thinBarlineThickness` and height `mmrests.serifHeight` centred on the middle line at each end; and the count in time-signature digits (SPEC-033-R-102's digit glyphs), centred over the H-bar, its lowest ink `mmrests.numberGap` above the top staff line (Gould: the number above the staff `[confirm]`). Roles `multiBarRest`, `multiBarRestNumber` (S-030 Appendix A). The H-bar is never shortened below `mmrests.minWidth` − 2 × inset.

**SPEC-034-R-14 Stored breaks inside a run.** Provisionally (Q-034-01), a stored break, lock end or bars-per-system range end inside a run MUST split the run (R-10 item 4), as S-030-R-11 lists stored breaks among the grouping inputs and EQ-06 obeys the user's instructions. Apply Part Layout's warning and "skip breaks that fall inside this part's multimeasure rests" option (ENG-065) MUST use the same predicate (computed without the copied breaks) to find such breaks.

### 5.3 Onset columns and alignment
*Covers EQ-03, NOT-006 (tuplets), NOT-036 (grace), NOT-084 (local meters). Lit.: Gourlay 1987 (columns); Gould ch. 1 (vertical alignment of simultaneous notes) `[confirm]`.*

**SPEC-034-R-15 Columns.** Each bar's onset columns MUST be the distinct onsets (exact rationals, tuplets and nested tuplets by their logical durations, M R-036) of all non-grace events of all voices of all presented staves, plus the positions of attachments whose owning specification declares them **column-creating** (chord symbols, by SPEC-041 `[confirm]`). A whole-bar rest creates no column. A bar with no column has one gap from content start to the end barline with d = Δ = the bar's actual duration.

**SPEC-034-R-16 Alignment.** Every event column of an onset column MUST have its anchor x (S-033-R-14: left edge of the normal-side noteheads; for rests, the rest glyph's left ink `[confirm]` C-034-05) at the onset column's x, exactly (EQ-03: 0 q). Displacements inside an event column (seconds, unisons, offset voices, S-033-R-15) are within its skylines, not separate columns.

**SPEC-034-R-17 Whole-bar rests.** A whole-bar rest MUST be centred horizontally between its bar's content start and the end barline's left edge (Gould ch. 1 "rests" `[confirm]`), whatever other staves contain.

**SPEC-034-R-18 Grace columns.** Grace columns (S-033-R-90, reported with their own anchors) before a principal MUST be placed right to left: the last grace column's right ink `spacing.graceToPrincipal` before the principal column's leftmost ink on that staff, and each earlier one with its anchor `spacing.graceSpace` × `staff.graceScale` before the next, or further where their inks would come closer than `spacing.minimumGap` × `staff.graceScale`. Grace columns with the same index counted from the principal MUST share one x across staves (the further left of the candidates). Grace notes after a principal (NOT-036) are placed by the same rule before the next column or barline, as that item's left ink `[confirm]` C-034-05. The grace group is part of its column's **left ink** for R-26 and R-30; grace notes never take part in durations (R-15, R-23). *Reasoning:* Gould places grace notes close to the note they ornament and takes their room from the space before it `[confirm]`.

### 5.4 Duration to space: springs
*Covers ENG-024, ENG-083, EQ-04. Lit.: Gould ch. 1 (spacing proportional but not linear; consistent within a system) `[confirm]`; Ross and Read (spacing from the shortest value present) `[confirm]`; Gourlay 1987; Wanske `[confirm]`.*

**SPEC-034-R-20 Duration function.** The ideal space f(d) in staff spaces for a governing duration d (whole notes, rational) MUST be, with c = c(d), t = d ÷ 2^c − 1 ∈ [0, 1), e = c + 2 (e = 0 for the quarter):
- `spacing.durationModel` = `ratio` (default): **f(d) = Q · r^e · (1 + (r − 1) · t)**, Q = `spacing.quarterSpace`, r = `spacing.durationRatio`;
- `spacing.durationModel` = `increment`: **f(d) = max(Q ÷ 4, Q + I · (e + t))**, I = `spacing.durationIncrement`.
*Reasoning and literature conflict (S-030-R-112):* the literature agrees that space grows with duration but less than proportionally; it gives two families. (1) A **constant ratio** per doubling (a power law; r = √2 is the square-root law SPEC-030 registered as the starting value): it keeps long notes from becoming too wide and short notes from becoming too narrow in the same proportion. (2) A **constant increment** per doubling (a logarithmic law), the shape of the classical engravers' tables as commonly described `[confirm]` Ross, Wanske. Both are offered; `ratio` is the default because SPEC-030 and ENG-024 name a "spacing ratio". At powers of two each law is exact; between them (dots, tuplets) f is interpolated linearly in d, which is monotone, needs no logarithm (ARCH-R-26) and stays within 1.5 % of the pure power law at r = √2 (dotted values deviate most: 1.207 Q instead of 1.225 Q for a dotted quarter).

**SPEC-034-R-21 Monotone and sub-linear.** For every allowed setting, f MUST be non-decreasing in d, and for `ratio` with r ≤ 2, f(2d) ≤ 2 f(d). (Both follow from R-20: within an octave f is linear with non-negative slope and is continuous at powers of two.)

**SPEC-034-R-22 Springs.** The governing duration d_g of each gap (§4) MUST be computed from all presented staves and voices (rests count like notes; Gould: rests take the space of notes of the same value `[confirm]`). The gap's spring, in quanta, MUST be
**w_g = round( κ_b · ( f(d_g) · Δ_g ÷ d_g + a_g ) · 1024 )**,
with κ_b the bar's width factor (M R-117; 1 when absent; it multiplies springs only, never rods or fixed items) and a_g the optical additions of R-25 and R-26 (in sp). *Reasoning:* a long note that sounds over several gaps (a half note against eighths) receives the spacing of the shorter values that subdivide it, and each gap receives its share Δ_g ÷ d_g of the governing note's space (Gourlay). The last gap of a bar runs to the end barline.

**SPEC-034-R-23 Shortest-note factor (consistency within a system).** For a system, let s be the shortest logical duration of any non-grace note or rest in its units (multi-bar rests excluded) and c* = c(s). Every duration spring of the system MUST be multiplied by **k = K(c*) = min(k_max, max(1, m ÷ f(2^c*)))**, with m = `spacing.shortestNoteSpace` and k_max = `spacing.shortestScaleMax`, held in fixed point (R-05); with `spacing.shortestNoteScope` = `off`, k = 1; a system of multi-bar rests only has k = 1. Multi-bar rest springs and fixed items are not multiplied. *Reasoning:* Gould, Ross and Read set the space of every value from the shortest value present, so that a quarter note looks the same throughout a system and a line of sixteenths does not crowd them below a readable minimum `[confirm]`. Using the **class** of s (its power of two) keeps S2's summary finite (14 classes, R-48); tuplet values count with the next shorter plain value (a triplet eighth as a sixteenth), slightly roomier. By DP3 the factor changes natural widths (and so line breaking and an unjustified last system), not the proportions inside a justified system. A per-bar scope was rejected: it breaks the consistency the literature asks for.

**SPEC-034-R-24 Width factor ("Stretch").** The per-bar width factor (M R-117; APP-141 "Stretch") MUST act as κ_b in R-22 and nowhere else, so that a bar's springs grow or shrink without changing its rods, fixed items or the rest of the system's proportions (the justification then redistributes).

**SPEC-034-R-25 Stem-direction optical adjustment.** For gap g, if on every staff that has a single stemmed, non-grace chord in a voice of role `single` at both column g and column g+1 the stem directions are up then down, a_g MUST include + `spacing.stemOptical`; if they are down then up on every such staff, − `spacing.stemOptical`; otherwise nothing. The total a_g MUST NOT make the spring smaller than half its duration part. *Reasoning:* an up-stem stands at its head's right and a down-stem at its head's left, so up-then-down puts the stems a head-width closer than the noteheads and the gap looks tight, and down-then-up looks loose; engravers compensate slightly `[confirm]` (Gould, Ross on optical spacing). It applies only where all staves agree, so that it never disturbs alignment.

**SPEC-034-R-26 Ink shares.** a_g MUST also include `spacing.leftInkShare` × the widest left-attached ink of column g+1 left of its anchor over all staves (accidental stacks, displaced heads left of a stem, arpeggios, grace groups, mid-bar clefs), and `spacing.rightInkShare` × the widest right-attached ink of column g right of its notehead (dots, flags, displaced heads), both in sp. *Reasoning:* rods (R-30) only prevent collisions; a small share of the attached ink in the spring keeps a note with an accidental from looking cramped against its predecessor at ordinary stretch (Gould: accidentals take their room from the preceding space `[confirm]`). Dots get no share by default because the duration function already gives dotted values more room.

### 5.5 Rods
*Covers ENG-083 ("no accidental or dot collisions" horizontally), ENG-032 (horizontal part, M07). Lit.: Haken and Blostein (rods); SPEC-031-R-104 (skylines); S-030-R-105 (conservative approximations).*

**SPEC-034-R-30 Ink rods.** For every staff and every pair of **consecutive occupied** event columns on it (columns a < b), the rod between the onset columns of a and b MUST be the smallest distance between their anchors at which, in every horizontal band of the skylines (SPEC-031-R-104 resolution) where both have ink after each is widened vertically by `spacing.verticalClearance`, a's right ink and b's left ink are at least `spacing.minimumGap` apart; plus the rods S-033-R-90 requests (ties, hooks). Ledger lines, accidental stacks, dots, flags, offset voices, grace groups and mid-bar clefs are part of the skylines. Columns on different staves have no mutual rods, except through cross-staff ink, which belongs to the staff it is printed on. *Reasoning:* skylines (exact, conservative ink profiles) let an accidental tuck under a preceding flag where they do not overlap, as engravers do, while never under-covering ink (S-030-R-105).

**SPEC-034-R-31 Minimum bar width.** Each bar MUST have a rod from content start to the end barline's left edge of at least `spacing.minimumBarWidth` (FB §X "minimum bar width"). This floor also bounds W (R-61).

**SPEC-034-R-32 Clef changes.** A clef change at an offset > 0 MUST stand before the column at its position, as that column's left ink with `spacing.clefChangeGap` between the clef's right ink and the column's other left ink. A clef change at a bar's start MUST stand **before the barline** at the end of the previous bar, with at least `spacing.minimumGap` after the last column's right ink and `spacing.clefToBarline` before the barline (Gould ch. 1 "Clefs": clef changes precede the barline, key and time changes follow it `[confirm]`); it belongs to the previous unit's end items. Its glyph is S-033-R-100's change size.

**SPEC-034-R-33 Text rows (M07).** For each text row on a staff (each lyric line, the chord-symbol row; SPEC-037, SPEC-039, SPEC-041 declare rows and give each item's left and right extents relative to its column's anchor), consecutive items of the row in one bar at columns a < b MUST have a rod of right(a) + left(b) + gap, the gap being `spacing.lyricGap`, `spacing.lyricHyphenSpace` when a hyphen stands between two syllables, or `spacing.chordSymbolGap`; each item MUST also lie inside its bar: left ink ≥ content start + `spacing.textBarlineGap`, right ink ≤ end barline − `spacing.textBarlineGap` (proposed; Q-034-04). Two consecutive syllables of one lyric line in consecutive bars joined by a hyphen MUST in addition have the cross-boundary rod right(a) + `spacing.lyricHyphenSpace` + left(b), split by R-34; under Q-034-04 option (b) every consecutive pair of a row across a barline is treated so, and the inside-the-bar condition is dropped *(0.2, R22 M6)*. Extender lines create no rod. *Reasoning:* this is the "lyric and chord-symbol widths push notes apart" requirement (FB §S, ENG-032); keeping text inside its bar, and splitting the few rods that cross a barline (R-34), keeps bars independent (DP2) while giving a hyphen across a barline its room.

**SPEC-034-R-34 Rods across a barline.** A **cross-boundary rod** of length R between an item of bar b and an item of bar b+1 (a tie from the last column of bar b to the first column of bar b+1, S-033-R-90 (a); a hyphenated syllable pair, R-33; under Q-034-04 (b), any text pair of R-33) MUST be split into two per-bar rods: from the item's right ink to bar b's end barline's left edge, and from bar b+1's content start to the other item's left ink, each at least ⌈max(0, R − G) ÷ 2⌉, where G = `engraving.thinBarlineThickness` in quanta (the least distance between bar b's end barline's left edge and bar b+1's content start, R-40, R-44) *(0.2, R22 M6)*. No other rod crosses a barline. *Reasoning:* DP2; the split is conservative (each bar carries half of what the barline region does not already provide), so the pair can never collide mid-system, and at a system break each half gives the hanging tie or the hyphen its room on its own system. Ties across barlines are normal and the halves are usually satisfied by the barline gaps alone.

**SPEC-034-R-35 Voices, tuplets, cross-staff.** Multiple voices MUST be spaced by the union of their onsets (R-15) with the governing duration over all voices (R-22); tuplets by logical durations; nothing else is special. Tuplet brackets and numbers create no rod `[confirm]` C-034-05.

### 5.6 Bar structure, fixed items, system-start and system-end items, repeats
*Covers NOT-009 to NOT-011 (courtesy items), ENG-098. Lit.: Gould ch. 1 "Clefs", "Barlines", ch. 3 "Key signatures" (courtesy signatures, cancellation), ch. 6 "Time signatures" (courtesy meters) `[confirm]`; Ross on fixed spaces `[confirm]`.*

**SPEC-034-R-40 Bar structure.** A unit MUST be laid out, left to right, as: bar start (the previous unit's end, or the system's content left edge given by SPEC-035); **start items** in their mid-system form (R-43) or system-start form (R-42); **content start**; the onset columns; end items (a clef change for the next bar, R-32); the **end barline** in its mid-system (combined) or end-of-system form (R-44); then, at a system end only, courtesy items (R-43). The first column's anchor MUST stand at least `spacing.barlineToNote` (mid-system) or `spacing.startItemsToNote` (system start) after the start items' right edge (the barline's right edge if none), and its left ink at least `spacing.minimumGap` after it. On every staff, the end barline's left edge (or the left ink of a clef change before it, R-32) MUST stand at least `spacing.noteToBarline` after the right ink of the bar's last occupied column (dots, flags, displaced heads, after-graces included) *(0.2, R22 M4)*.

**SPEC-034-R-41 Fixed items do not stretch.** Start items, end items, barlines, courtesy items and the gaps of R-40, R-42 and R-43 MUST be fixed (rods with zero spring): justification changes only duration springs and multi-bar rest springs (Gould, Ross: only the space between notes is justified `[confirm]`).

**SPEC-034-R-42 System-start items.** A unit that begins a system MUST show, in order: each staff's clef (normal size) at `spacing.systemStartClefIndent` from the content left edge; `spacing.clefToKey`; the key signature in force, without cancellation naturals (Gould ch. 3 `[confirm]` C-034-11); `spacing.keyToMeter`; the time signature if a meter takes effect at this bar; if the bar has a start repeat, `spacing.itemsToRepeat` and the start-repeat barline (Gould: a repeat that begins a system follows the clef and key `[confirm]`); then the content start. Tie-restatement accidentals (SPEC-040-R-42) are left ink of the first column **in the system-start form only** (they never enter the mid-system rods of R-30), and their width is part of Δstart (R-45; S-030-R-06, S-033-R-104) *(0.2, R22 M5)*. Each item kind MUST occupy one x range shared by all presented staves (left-aligned at the widest staff's item), so items align vertically; absent items and their gaps collapse.

**SPEC-034-R-43 Mid-system start items and courtesy items.** A bar whose key or meter changes MUST show, mid-system, after its boundary barline at `spacing.barlineToItem`: the key change (with cancellations, S-033-R-101), `spacing.keyToMeter`, the meter change. At a **system end** whose next bar (in the same flow) changes key or meter, the courtesy key (with cancellations) when `breaking.courtesyKey` and the courtesy meter when `breaking.courtesyMeter` MUST stand after the end barline at the same gaps; the system's right edge is then the courtesy items' right ink, and A applies to that edge. A clef change for the next bar stands before the barline whether or not a break follows (R-32); at a system end it is omitted when `breaking.courtesyClef` is false. A courtesy item MUST NOT appear at the end of a flow's last system *(0.2, R22 m4)*. Because each page's last system is a system end, courtesy items appear at page turns (ENG-098). These visibility rules belong to SPEC-034 because S3 must cost them exactly (S-030-R-06) and every input they read is S2/S3 data; SPEC-035 keeps drawing the staff lines under them. Decided by review R22 (m7); SPEC-030's division table, which names SPEC-035, is to be amended (C-034-03).

**SPEC-034-R-44 Barlines and repeats at boundaries.** Mid-system, the boundary between bars b and b+1 MUST carry one barline formed from b's end kind, b's end repeat and b+1's start repeat (an end repeat followed by a start repeat being drawn as the two repeat forms sharing their thick line `[confirm]` C-034-05). When a system ends after b, b's end barline MUST take its end-only form (kind and end repeat), and b+1's start repeat moves to the next system's start items (R-42). A volta that spans the break continues on the next system (drawing SPEC-039 `[confirm]` C-034-09).

**SPEC-034-R-45 Extras.** From R-42 to R-44, S2 MUST compute, per unit u, the fixed differences **Δstart_u** = (system-start items + start-to-note gap) − (mid-system start items + barline-to-note gap) and **endExtra_u** = (end-only barline + courtesy items, or minus an omitted courtesy clef) − (combined barline), each exact in quanta (either may be negative), using for each the same first-column left-ink rule as R-40, per staff, maximised over staves; in the system-start form the first column's left ink includes the tie-restatement accidentals of R-42 *(0.2, R22 M5)*. Widths are taken over **all presented staves**, including staves that S5 may later hide (R-73).

### 5.7 Width functions and the S2 summary
*Answers SPEC-032-R-41 and R-70 (S2 summary contents).*

**SPEC-034-R-46 Forward pass.** For relative stretch ρ ≥ 0 (fixed point) and factor k, the positions of a unit or system MUST be computed left to right by x_j = max( x_{j−1} + ρ · k · w_{j−1} (ρ · w for a multi-bar rest spring; 0 for a fixed item), max over rods (i, j) of x_i + rod_ij ), exactly (R-05). Its width L(ρ) is non-decreasing in ρ; L(0) is the **minimum width**, L(1) the **natural width**.

**SPEC-034-R-47 System widths in S3.** For a candidate system (i, j] with c* the minimum of c_u over its units, S3 MUST use **N(i, j) = Σ N_u[c*] + Δstart_{i+1} + endExtra_j** and **M(i, j) = Σ M_u + Δstart_{i+1} + endExtra_j**, with c* the class giving k = 1 when the scope is `off`. These sums are exact integers. (S4's exact forward pass may differ from N by at most one quantum per unit; S3's decisions are not revisited, and the difference is invisible.)

**SPEC-034-R-48 Summary part.** For each unit u, the S2 summary MUST contain: (1) M_u = L_u(0) in mid-system form; (2) N_u[c] = L_u(1) in mid-system form with k = K(c), for every class c from −10 (1024th) up to c_u (for a multi-bar rest, one value, used for every c); (3) c_u, the class of its shortest non-grace duration (none for a multi-bar rest); (4) Δstart_u and endExtra_u (R-45); (5) the **boundary facts** after u: the numbers of ties, beam groups (S-033-R-32 `continue` across a barline), slurs and hyphenated lyric syllables continuing into the next bar (the last two from M07), whether the boundary is inside a volta, whether the next bar has a rehearsal mark or section start, whether u's end barline kind is other than `single`; (6) its bar count for bars-per-system (1 for a run, Q-034-02). Each value MUST be rounded once (R-05). Size: ≤ 128 bytes per unit.

**SPEC-034-R-49 Columns part.** For each unit the columns part MUST contain what S4 needs to lay out any system containing it without reading other units: onset columns with their per-staff event columns, springs w_g, rods, both start forms and both end forms with their item x offsets, grace and clef-change placements, text-row rods, the multi-bar rest geometry.

### 5.8 Justification (S4 sub-step 1)
*Covers EQ-05, SPEC-030-R-23 (x values). Lit.: Gourlay 1987 (stretching ideal spaces); Knuth and Plass (adjustment ratio).*

**SPEC-034-R-50 Justified systems.** Unless R-51 or R-52 applies, S4 MUST find the largest ρ (fixed point, 0 ≤ ρ ≤ 64) with L_sys(ρ) ≤ A by binary search over the integer representation of ρ, lay the system out at that ρ, and give the residual A − L_sys(ρ) (less than the sum of the duration springs × 2^−16) to the system's last duration spring, so that the system's right edge (end barline or courtesy items) is at A exactly. Every x MUST then be rounded once to quanta.

**SPEC-034-R-51 Unjustified last system.** A flow's last system that R-58 leaves unjustified MUST be laid out at ρ = 1 (natural width, with its k).

**SPEC-034-R-52 Overflow fallback.** If M_sys > A (a single unit too wide, or a lock that cannot fit), the system MUST be laid out at ρ = 0 and extend past the right margin, with warning W-034-01 (S-030-R-10). Music is never dropped or scaled.

**SPEC-034-R-53 Out-of-range stretch.** A justified system whose fill ratio σ = A ÷ N lies outside [`breaking.compressLimit`, `breaking.stretchLimit`] (through the user's instructions, a fallback, or bars too wide to share a line, such as a segment of bars each about 60 % of the line; *0.2, R22 m2*) MUST be laid out by R-50 and reported with W-034-02 (EQ-05).

**SPEC-034-R-54 Outputs.** Per system, S4.1 MUST output: every onset column's x, every bar's start x (excluding system-start extras) and end x for the geometry record (S-030-R-23), start-item, end-item and courtesy-item x positions, grace and clef-change x, multi-bar rest extents and items (R-13), and, for tests, k, ρ and σ.

### 5.9 Line breaking: constraints and costs (S3)
*Covers ENG-003 (S3 side), APP-121, APP-125, EQ-05, EQ-06, EQ-11, ENG-051; DN-20 stays open. Lit.: Knuth and Plass 1981 (badness, demerits, penalties, forced breaks, last line); Hegazy and Gourlay 1987 (total-fit for music); Gould, layout chapters (where systems should start; final systems) `[confirm]`.*

**SPEC-034-R-55 Stored instructions.** Within a flow, S3 MUST treat as **forced** positions (break-segment boundaries, S-032 R-40): stored system, page and frame breaks of any origin (M R-116; page-turn breaks of SPEC-085 and Apply Part Layout breaks included); section starts whose layout setting starts a new system (M R-031, R-095); the position before any bar, other than a flow's first, that has a frame placed before it (M R-124), because the frame is a page item between two systems (SPEC-035-R-70; *0.3, R24*, C-035-04; what the stored "frame break" kind of M R-116 means beyond this stays `[confirm]` C-035-04); both ends of each system lock; both ends of each bars-per-system range (`[confirm]` C-034-07). It MUST treat as **hard-forbidden** every position strictly inside a lock (a lock is exactly one system, ARCH §5.6), and as **soft-forbidden** every position strictly inside a keep-together range and the position after a bar carrying a "no break" break. A stored system, page or frame break strictly inside a lock MUST split the lock there into two locks, with W-034-03 (the explicit break is the more specific instruction) *(0.2, R22 M3)*. "Forbidden" always refers to a break **at** the position: a system (i, j] breaks at i and j only. The bars-per-system limits [min, max] of a system MUST be those of the stored range containing its first unit, else `breaking.barsPerSystemMin` and `…Max` (0 = no limit; big-band house style 4 and 8, FB §X). Positions inside a multi-bar rest do not exist.

**SPEC-034-R-56 Feasibility.** *(Rewritten in 0.2, R22 M3.)* A candidate system (i, j] MUST be **admissible** if and only if neither i nor j is hard-forbidden and either (1) A(i) ≥ M(i, j) and A(i) × 1000 ≥ N(i, j) × `breaking.compressLimit` (thousandths), or (2) it is a **fallback candidate**: a single unit (j = i + 1), or exactly one lock (i and j its ends), that fails a width test of (1). A fallback candidate carries e = 1 (R-59) and is laid out by R-52 or R-53. Hence every segment has at least one admissible breaking (its units singly, its locks whole), as S-030-R-10 and SPEC-032-R-41 require. A(i) is SPEC-035's available width for a system starting at position i.

**SPEC-034-R-57 Badness.** With N = N(i, j) and A = A(i), S3 MUST compute r = (A − N) · 1000 ÷ (N · (`breaking.stretchLimit` − 1000)) when A ≥ N, and r = (N − A) · 1000 ÷ (N · (1000 − `breaking.compressLimit`)) otherwise; r_fp = min(2^20, round(r · 2^16)); **b = min(10^6, round(10^4 · r_fp^3 ÷ 2^48))**. b = 10^4 at either limit (Knuth and Plass's 100 at adjustment ratio 1, scaled by 100 for integer resolution).

**SPEC-034-R-58 Last system of a flow.** For j = n where position n is the flow's end: if N · 1000 ≥ A · `breaking.lastSystemJustify`, the system is justified and costed by R-57; otherwise it is left at natural width (R-51) and b = 0 when N · 1000 ≥ A · `breaking.lastSystemMinFill`, else b is R-57's formula with r = (A · φ − 1000 · N) ÷ (A · φ), φ = `breaking.lastSystemMinFill`. *Reasoning:* Knuth and Plass let the last line stay short; engravers fill a final system that is nearly full and avoid a final system of a bar or two `[confirm]` Gould. A segment end that is not a flow end (a stored break) is justified like any system.

**SPEC-034-R-59 Penalties and demerits.** *(Rewritten in 0.2, R22 M1, M2.)* The penalty at a break position j < n MUST be p_j = 100 × (`breaking.penalty.tie` × [ties > 0] + `…beam` × [beam groups > 0] + `…slur` × [slurs > 0] + `…lyricHyphen` × [hyphenated syllables > 0] + `…volta` × [inside a volta] + `…rehearsalMark` × [the next bar has a rehearsal mark or section start] + `…specialBarline` × [the end barline is not `single`]), where [x] is 1 when x holds and 0 otherwise, from the summary's boundary facts (R-48 item 5); p_n = 0. Each kind counts **once per boundary**, however many staves carry it, so that a score and its parts weigh a boundary alike and a full score's sustained ties do not outweigh spacing; |p_j| ≤ 7 · 10^5. The demerits of (i, j] MUST be the **triple**
**D(i, j) = (e, v, q)** with **q = (l + b)² + sgn(p_j) · p_j²**,
where l = 100 × `breaking.systemPenalty`; e = 1 for a fallback candidate (R-56 (2)), else 0; v the number of violated soft constraints of the system: 1 if j is soft-forbidden, plus 1 if its number of bars (R-48 item 6) lies outside [min, max] of R-55, except a segment's last system when it has fewer than min (a remainder is then unavoidable). Triples MUST be added componentwise and compared **lexicographically** (e first, then v, then q), each component a 64-bit integer: |q| < 2^41 per system, so a segment of up to 2^21 systems cannot overflow. *Reasoning:* q is Knuth and Plass's demerit form, which prefers fewer, evenly filled systems and makes one bad system costlier than two mediocre ones; ties, beams, slurs and hyphenated words across a break make reading harder (Gould `[confirm]`); a system starting at a rehearsal mark or after a double barline helps the reader, so its penalty is negative. The lexicographic order makes the physical width (e) and then the user's instructions (v) dominate **every** sum of quality terms, which no finite weight inside one integer guarantees for unbounded segments (DP5; R22 M1). A tuple of integers under componentwise addition and lexicographic order is an ordered group, so SPEC-032-R-41's shift-invariance argument holds with δ a triple.

**SPEC-034-R-60 Total-fit: state, tie rule, reads.** For `totalFit` and `totalFitLockedSegments`, S3 MUST compute best[0] = (0, 0, 0) and best[j] = min over admissible i ∈ [j − W, j) of best[i] + D(i, j) in the order of R-59 (values are triples, *0.2, R22 M1*), the **DP state being the position alone** (A depends only on the start position, C-034-06); ties (equal triples) MUST go to the **largest** i (a comparison of positions only, so shift-invariant, S-032-R-41). The term D(i, j) reads: the summaries of units i+1 … j (whose S2 reach includes the bar after j, R-02); A(i); the stored instructions at positions i … j and the bars-per-system range containing unit i+1; whether j is the flow's end. Hence a changed summary of unit u is a change at positions u − 1 and u (k ≤ u, m ≥ u − 1); a changed instruction or A(·) at position p is a change at p; a changed bars-per-system range changes every position in it (answers C-032-01).

**SPEC-034-R-61 W.** The bound W of S-032-R-41 MUST be W = max(L_lock, ⌊A_max ÷ B_min⌋ + 1), where A_max is the largest A(·) of the segment, B_min = min(`spacing.minimumBarWidth`, `mmrests.minWidth`) in quanta, and L_lock the longest lock in units. *Proof of validity:* every unit's content part is at least B_min (R-31, R-12), the extras never reduce a system below the sum of its content parts (R-45: start items and barlines are non-negative), so any admissible multi-unit system with more than ⌊A_max ÷ B_min⌋ units has M > A; single units and locks are covered by the max. W depends only on the current revision's settings, page setup and locks. No look-ahead beyond W and the summaries' one-bar reach is needed for survivor merging (S-032-R-66).

**SPEC-034-R-62 First-fit.** For `firstFit`, starting at the segment's first position and at each chosen break i, S3 MUST choose j as: the largest j in J = {admissible j > i, no fallback, A(i) · 1000 ≥ N(i, j) · `breaking.firstFitFill`, and j − i ≤ max when max > 0} whose system violates no soft constraint; else the largest j in J; if J is empty, the smallest admissible j that is not a fallback candidate (compressed), or else the fallback candidate starting at i (the single unit, or the lock starting at i; R-56 (2)) *(0.2, R22 M3)*. If then j − i < min and j < n, j MUST be increased towards i + min while admissible. The decision for a system starting at i reads the summaries of units i+1 … j+1 (the unit after j, to know it did not fit), A(i) and the instructions at positions i … j+1 (S-032-R-42's restart declaration). The last-system rule R-58 applies to the justification of the flow's last system only. Restart and re-join are S-032-R-42's, with the state = position.

**SPEC-034-R-63 The third method.** Because a lock is a hard single system bounded by forced breaks in every method (R-55), `totalFitLockedSegments` MUST produce exactly the result of `totalFit` for the same stored data. It is kept so that the DN-20 comparison can show total-fit with the owner's own locks (ARCH §5.6 option (c)); whether the value stays in the registry is `[confirm]` C-034-04.

**SPEC-034-R-64 Instruction outcomes.** Under every method: every forced and hard-forbidden instruction MUST be honoured in 100 % of cases; every soft instruction MUST be honoured whenever some breaking of the segment with the fewest fallback systems honours all of them (the lexicographic order of R-59 puts v before every quality term; *0.2, R22 M1*), and otherwise the chosen breaking MUST minimise the number of violations and report each with W-034-03 (EQ-06).

**SPEC-034-R-65 DN-20 comparison package.** For the M06 owner check, SPEC-034's implementation MUST produce, for 5 of the owner's charts and 3 public-domain works: PDFs of each chart under `totalFit` and `firstFit` (and `totalFit` with a few of the owner's locks applied, illustrating option (c)); their G3a dumps (SPEC-901-R-55); for the scripted edits of T-032-01, the counts of systems moved before and after the edited bar per method (S-032-R-44); the timings of B-EDIT-2 and B-LAYOUT per method (SPEC-900-R-63); and each method's fill-ratio histogram (EQ-05). The package states facts only; the choice is the owner's (DN-20).

### 5.10 Parts, condensing, linked passages, hidden staves
*Covers ENG-095, ENG-061 and ENG-065 (inputs), CND-017 and CND-062 (interfaces), APP-123.*

**SPEC-034-R-70 Parts and the score.** Parts MUST use the same algorithms with their own layout's data: presented staves (one player, or two for a combined part), style values (parts take `layoutDefaults.parts.*`, never the score's page or spacing values, FB §AJ; S-030-R-85), multi-bar rests (on by default in parts through the house style), stored breaks, locks, keep-togethers, ranges and width factors (including those copied by Apply Part Layout, M R-148, and page-turn breaks, SPEC-085). S2 and S3 results are per layout (S-032-R-47); a part's spacing is computed from its own staves only, so the same bar is usually narrower in a part than in the score.

**SPEC-034-R-71 Condensing.** Under condensing (SPEC-082, SPEC-083), S2 MUST read each bar's presented staff set from P for the current round (S-032-R-31); onsets, governing durations and springs do not depend on condensing, only skylines and rods do (two players on one staff). S3 runs once per round within S-032-R-31's bound. Multi-bar rest grouping does not depend on condensing (R-10). A condensed staff tacet for a whole system (CND-017) shows a whole-bar rest per bar; a multi-bar rest across bars appears only where every player of the layout rests `[confirm]` C-034-08.

**SPEC-034-R-72 Linked passages.** Linked-passage markers and link data MUST NOT be inputs of S0.1, S2 or S3 (S-032-R-30; SPEC-141-INV-13); propagated edits reach spacing as ordinary music edits. The same holds for every annotation layer.

**SPEC-034-R-73 Hidden empty staves.** S2 widths (system-start items, key and meter widths, skylines) MUST include every presented staff, before S5 hides empty ones (S-030-R-01). Hiding a staff therefore never changes x positions or breaks. *Reasoning:* the stage order puts hiding after breaking; the cost is a slightly conservative system start when a hidden staff has the widest key signature.

## 6. Invariants

- **SPEC-034-INV-01** All event columns of one onset column have the same x in a system (EQ-03).
- **SPEC-034-INV-02** Within a system, column x positions strictly increase with onset (rods include `spacing.minimumGap` > 0 or a positive spring).
- **SPEC-034-INV-03** A justified system's right edge is at A exactly; an unjustified last system is at its natural width; only an overflow system (W-034-01) exceeds A.
- **SPEC-034-INV-04** Every bar of a flow belongs to exactly one system; a multi-bar rest run lies within one system; every lock is exactly one system.
- **SPEC-034-INV-05** f is non-decreasing (R-21); within a system where no rod binds, the space after a longer governing duration is never smaller than after a shorter one (EQ-04 (a)).
- **SPEC-034-INV-06** S0.1, S2 and S3 results are functions of the snapshot, layout and resolved style only; incremental results equal fresh results under every method (S-032-R-40, INV-02).

## 7. Operations and behaviours

**Commands' data meaning** (commands themselves: SPEC-021, SPEC-091): *Stretch* multiplies or divides the selected bars' width factors (R-24); *Measures per system N* stores a bars-per-system range over the selection with min = max = N (P-034-01); *Lock* stores a lock for each current system in the selection; *Reset* removes width factors, ranges and locks in the selection. All are layout data (M R-114), undoable, and copied by Apply Part Layout (M R-148).

**Fallbacks and warnings** (S-030-R-10; plain language; D1 outputs readable by Proofread):

| ID | When | Behaviour | Message (example) |
|---|---|---|---|
| W-034-01 | a single bar, or a locked system, is wider than the line even with all spacing at its minimum | laid out at minimum spacing, extends into the right margin (R-52) | "Bar 48 is too wide for the line; it runs into the margin." |
| W-034-02 | a justified system is stretched more than `breaking.stretchLimit` or compressed below `breaking.compressLimit` | justified anyway (R-53) | "The system at bar 12 is spaced very widely because of your system lock." |
| W-034-03 | a keep-together, "no break" or bars-per-system instruction cannot be honoured | fewest violations chosen (R-64) | "Bars 5–20 can't stay on one line; it has been broken at bar 13." |
| W-034-04 | a stored break, lock end or range end falls inside what would be a multi-bar rest | the rest is split there (R-14; Q-034-01) | "Your system break after bar 30 splits the 16-bar rest in the Trumpet 2 part." |

Errors: none; S0.1 to S4.1 always complete (S-030-R-10).

## 8. Performance and quality targets

Performance targets are SPEC-034's shares of SPEC-032 §8 (ORCH-40×300, BB-18×200 on RM-W0; `[confirm]` C-034-13 by measurement at M06).

| ID | Target | Document | Statistic | Value | Within |
|---|---|---|---|---|---|
| PT-034-01 | S2, all units, cold caches | ORCH-40×300 | median | ≤ 100 ms | PT-032-04 S2 |
| PT-034-02 | S3, all segments, fresh (each method) | ORCH-40×300 | median | ≤ 20 ms | PT-032-04 S3 |
| PT-034-03 | S3 after a reflowing edit (B-EDIT-2, each method) | ORCH-40×300 | p95 | ≤ 1 ms | PT-032-02 S3 |
| PT-034-04 | S4.1 justification per system | ORCH-40×300 | median | ≤ 0.3 ms | PT-032-04 S4–S6 |
| PT-034-05 | S2 memory: summary per unit; columns part per staff-bar | ORCH and BB | fitted | ≤ 128 B; ≤ 0.4 KB | S-032-R-48 S2 ≤ 0.5 KB |

| ID | Quality target | Measure |
|---|---|---|
| Q-T-01 | EQ-03 alignment | 0 q difference, 100 % of onset columns of G3 spacing set and corpus |
| Q-T-02 | EQ-04 | (a) INV-05 in 100 % of systems; (b) every spring equals R-22's exact value within 1 q (well within EQ-04's 1 %) |
| Q-T-03 | EQ-05 | 100 % of justified systems within [0.90, 1.60] except those warned by W-034-02; ≥ 95 % of corpus systems within [0.95, 1.40] `[confirm]` C-030-09 |
| Q-T-04 | EQ-06 | R-64: 100 % |
| Q-T-05 | Optimality | `totalFit` equals exhaustive search on every segment of ≤ 14 units in the property set |
| Q-T-06 | ENG-093 | multi-bar rests break at every R-10 boundary in 100 % of cases |
| Q-T-07 | Determinism | identical G3a and G3 on Windows and macOS (D1) |

## 9. Test obligations

| Test | Verifies | Kind |
|---|---|---|
| **T-034-01** Duration-function table: exact f for every plain, dotted, double-dotted and tuplet value from 1024th to maxima, both models, several r and I; monotonicity and sub-linearity properties | R-20, R-21, INV-05 | golden + property |
| **T-034-02** Alignment: random multi-staff, multi-voice bars with tuplets, cross-staff notes and graces; every onset column shares x | R-15, R-16, R-18, INV-01 | property (G3 spacing set) |
| **T-034-03** EQ-04 rule check: governing durations and springs against the exact formula; longer never narrower where no rod binds | R-22, Q-T-02 | rule check |
| **T-034-04** No horizontal ink overlap between columns (accidentals, dots, seconds, ledger lines, grace groups, clef changes, and M07 text rows) with S-030-R-104's exact checker; also at ρ = 0 between a dotted or flagged last note and the end barline (R-40), and a hyphenated syllable pair across a barline, mid-system and at a break (R-34, M07) *(0.2, R22 M4, M6)* | R-30 to R-34, R-40 | property |
| **T-034-05** Fixed items: changing page width or ρ never changes start, end, courtesy or barline gaps | R-41 | metamorphic |
| **T-034-06** Shortest-note factor: adding one 32nd to one bar raises every duration spring of its system by the same factor; a justified system's relative positions are unchanged (DP3) | R-23 | metamorphic |
| **T-034-07** Items at breaks: key, meter and clef changes at a break and mid-system; end and start repeats at a break and back to back; no courtesy at a flow end; each courtesy switch; tie-restatement accidental at a system start | R-32, R-42 to R-45 | rule goldens (G3) |
| **T-034-08** Multi-bar rests: each R-10 boundary case; locality (the two-bar predicate equals a whole-flow recomputation after random edits); a part with an Apply Part Layout break inside a rest (W-034-04) | R-10 to R-14 | rule goldens + property |
| **T-034-09** Optimality: DP result (triple value in lexicographic order, breaks, tie rule) equals exhaustive enumeration on random segments of ≤ 14 units with random instructions, including penalty values at the registry's extremes (±1 000) | R-55 to R-60, Q-T-05 | property |
| **T-034-10** Instructions: random breaks, locks, keep-togethers, "no break" and ranges; feasible ones honoured 100 %, infeasible ones warned and minimised; a lock wider than the line (one fallback system, W-034-01); a stored break inside a lock (split, W-034-03); a keep-together range wholly inside one system counts no violation *(0.2, R22 M3)* | R-55, R-56, R-62, R-64, EQ-06 | property |
| **T-034-22** Penalties per boundary: the same music with 1 and with 30 staves tied across a barline gives the same p_j; a score and its part give the same p_j at the same boundary *(0.2, R22 M2)* | R-59 | metamorphic |
| **T-034-23** Tie-restatement accidentals change Δstart only: mid-system widths (M_u, N_u) equal those with the accidental's alteration in the key *(0.2, R22 M5)* | R-42, R-45 | metamorphic |
| **T-034-11** W: no optimal or first-fit system spans more than W positions, including adversarial minimum-width bars and long locks | R-61 | property |
| **T-034-12** Incremental = fresh for each method, including the convergence cutoff, pending offsets and survivor merging, with this cost model (runs inside T-032-01 and T-032-08) | R-60 to R-62, INV-06 | differential |
| **T-034-13** First-fit steadiness: no system before the edited bar's system changes (EQ-11) | R-62 | property |
| **T-034-14** Justification: right edge = A; ρ + 2^−16 would exceed A; unjustified last system at natural width; overflow fallback | R-50 to R-53, INV-03 | unit + golden |
| **T-034-15** Last-system rule at fill ratios around `lastSystemJustify` and `lastSystemMinFill` | R-58 | unit |
| **T-034-16** Condensing on/off: springs identical, only rods differ; grouping identical | R-71 | property (M16) |
| **T-034-17** Linked-passage and annotation changes create no S0.1, S2 or S3 job | R-72 | with T-032 (SPEC-032-R-30) |
| **T-034-18** Courtesy accidentals off restores G3 byte for byte, including breaks (SPEC-040-R-53, our side: tie-restatement widths are independent of the courtesy switch) | R-45 | with T-040-22 |
| **T-034-19** Cross-platform determinism of G3a and G3 | Q-T-07 | CI on both platforms |
| **T-034-20** Benchmarks PT-034-01 to 05 (within T-032-14) | §8 | benchmark |
| **T-034-21** Owner check M06: PDFs of 5 charts and 3 public-domain works with the FB §S spacing checklist; Big Band charts measured for 4–8 bars per system (APP-125); the DN-20 package of R-65 | R-65, ENG-083, APP-121 | owner check |

## 10. Open questions

### 10.1 For the owner `[owner]`
- **Q-034-01 A system break inside a multi-bar rest.** If you put a system break in the middle of a long rest (or Apply Part Layout copies one from another part), should it (a) split the rest there, e.g. 12 bars, then 4 bars on the next line (proposed; it follows your instruction, and you get a warning), or (b) be ignored, as the old Jubelle did?
- **Q-034-02 Multi-bar rests and "bars per system".** When a part is set to, say, 4 bars per system, should a 16-bar rest count as (a) one bar (proposed; how players read a part), or (b) sixteen?
- **Q-034-03 The last line of a piece.** Should it be (a) stretched to the full width only when it is at least three-quarters full, otherwise left at its natural length (proposed), (b) always stretched, or (c) never stretched?
- **Q-034-04 Lyrics and chord symbols near barlines (from M07).** Should a long syllable or chord symbol (a) always stay inside its bar, widening the bar if needed (proposed; keeps bars tidy), or (b) be allowed to hang over a barline, as long as it doesn't touch the next bar's text? Both can be built equally well (R-33, R-34); you may answer separately for lyrics and for chord symbols. In either case a hyphen between two syllables across a barline always gets its room *(0.2, R22 M6)*.
- **DN-20** (which line-breaking method is the default) stays open; R-65 prepares your comparison.

### 10.2 Items to confirm `[confirm]`
| ID | Item | With |
|---|---|---|
| C-034-01 | Literature references from memory: Gould's section titles (spacing, clefs before barlines, courtesy signatures, final systems, multi-bar rests), Ross's and Read's shortest-value rule, Wanske's tables, Gould on optical spacing | the books (as C-030-14) |
| C-034-02 | Every default in Appendix A (Q, r, I, m, k_max, gaps, minimum bar width, multi-bar rest sizes, penalties, limits, θ, φ) | owner PDFs at M06; C-030-01 |
| C-034-03 | **Decided by review R22 (m7):** SPEC-034 owns the visibility, widths and horizontal placement of courtesy clefs, keys and meters at system ends (R-43), because S3 must cost them; SPEC-035 keeps staff lines extending under courtesy items. SPEC-030 §5.1's division table (which names SPEC-035) is to be amended — *applied in SPEC-030 v0.3 and SPEC-040 v0.3 (R24); SPEC-035-R-30 already extends the lines* | — (closed) |
| C-034-04 | `totalFitLockedSegments` gives the same result as `totalFit` (R-63): keep it as a comparison label or remove the value | SPEC-030, SPEC-032 |
| C-034-05 | SPEC-033: rest anchors (left ink), after-grace anchoring, the back-to-back repeat barline form, tuplet brackets creating no rod — *recorded in SPEC-033 v0.3 as C-033-19 (R24)* | SPEC-033 |
| C-034-06 | SPEC-035: A(i) depends only on the start position (first system of a flow, section starts with long names) — *answered by SPEC-035-R-20 (A depends on the flow and the start class only; R24)* | — (closed) |
| C-034-07 | Bars-per-system range ends as forced breaks (R-55) | owner check M06; P-034-01 |
| C-034-08 | CND-017's "multimeasure rest" read as whole-bar rests per bar on a tacet condensed staff | SPEC-082 |
| C-034-09 | Volta continuation across a break (drawing) | SPEC-039 |
| C-034-10 | Sign and size of the stem-direction adjustment (R-25) | owner PDFs M06 |
| C-034-11 | Key signature at a system start without cancellation naturals | Gould ch. 3 |
| C-034-12 | The text-row extent interface (R-33) for lyrics and chord symbols; which attachments create columns (R-15) | SPEC-037, SPEC-039, SPEC-041 (M07) |
| C-034-13 | All §8 numbers | M06 measurement |

### 10.3 Proposed clarifications of SPEC-001 (approved by the owner; proposals only, nothing changed here)
- **P-034-01** Bars-per-system range (M R-117): fields (start bar ID, end bar ID, min, max), anchored like locks (M R-119); "Measures per system N" stores min = max = N.
- **P-034-02** Keep-together range (M R-117): fields (start bar ID, end bar ID), meaning "no system break inside"; whether a page-level keep-together also exists is SPEC-035's question.
- **P-034-03** Width factor (M R-117): an exact ratio in thousandths, 100 to 10 000 (0.1× to 10×).
- **P-034-04** System lock (M R-117): documented as "exactly one system from the start bar to the end bar" (ARCH §5.6), as R-55 reads it.

*Review R22 (m10):* P-034-01, P-034-02 and P-034-03 are needed (SPEC-001 gives no fields or types for these objects), and P-034-01 and P-034-02 should add bars-per-system and keep-together ranges to SPEC-001-R-119's bar-ID anchoring. P-034-04 is **not needed**: SPEC-001's "bars to be kept on one system" is compatible with R-55, and the layout meaning belongs here.

### 10.4 Proposed amendments to SPEC-030
- Add Appendix A's settings to the registry (§5.9) and confirm `spacing.durationRatio`'s meaning (constant ratio per doubling, R-20), `spacing.quarterSpace` = 3.500 and `spacing.minimumGap` = 0.250 as provisional defaults.
- The division-table row of C-034-03.

*Both applied in SPEC-030 v0.3 (R24); `breaking.method`'s third value carries a note citing R-63 and C-034-04.*

### 10.5 Uncertainties stated plainly
- The default numbers are reasoned starting points, not measured from the literature (C-034-01, C-034-02); the owner's PDFs decide.
- Linear interpolation between powers of two gives dotted values about 1.5 % less space than a pure power law; whether that is visible is unknown.
- Grouping the shortest-note rule by power-of-two class makes triplet passages slightly roomier than plain eighths; deliberate, but untested on real charts.
- How soon survivor paths merge on real scores (S-032-R-66, C-032-13) depends on these costs; strongly negative rehearsal-mark penalties could delay merging slightly.
- Skyline rods let accidentals tuck under preceding flags; in very tight systems this may look crowded, which the left-ink share (R-26) is meant to soften.

## 11. Change log

| Version | Date | Author | Changes |
|---|---|---|---|
| 0.1 | 9 Dec 2026 | fresh specification agent | First draft. |
| 0.2 | 10 Dec 2026 | review R22 (fresh agent, not the author; `reviews/SPEC-034-review-R22.md`) | 0 Blocker, 6 Major, 15 Minor. **Majors applied:** M1 demerits as a lexicographic triple (e, v, q), badness in 128-bit (R-05, R-59, R-60, R-64); M2 break penalties count once per boundary (R-59, Appendix A); M3 feasibility by endpoints, a lock or single unit always admissible as a fallback, breaks inside locks split them, v counted at j only, first-fit fallback (R-55, R-56, R-59, R-62); M4 rod from the last column to the end barline, new `spacing.noteToBarline` (R-40, Appendix A); M5 tie-restatement accidentals in the system-start form and Δstart only (R-42, R-45); M6 cross-boundary rods split for ties and hyphenated syllables, Q-034-04 reworded (R-33, R-34, Q-034-04). **Minors applied:** m2 (R-53 wording), m4 (R-43 "MUST NOT"), m7 (C-034-03 decided for SPEC-034; SPEC-030 to amend), m10 (§10.3 note), m14 (with M6). Tests T-034-04, -09, -10 extended; T-034-22, T-034-23 added. Requirement numbering unchanged. Status set to **Reviewed (agent)**. |
| 0.3 | 10 Dec 2026 | review R24, combined engraving consistency pass (fresh agent; `reviews/CONSISTENCY-review-R24.md`) | R-55: a frame placed before a mid-flow bar is a forced position (SPEC-035 C-035-04's first part); C-034-03, C-034-06 closed, C-034-05 moved to SPEC-033 C-033-19; §10.4 marked applied in SPEC-030 v0.3. Requirement numbering unchanged; status stays **Reviewed (agent)**. |

## Appendix A. Registry descriptors (namespaces `spacing.`, `mmrests.`, `breaking.`)

Lengths in thousandths of the **reference** staff space (S-030-R-31; `scale: reference`), except where noted; ratios in thousandths. All are rule-targetable only at score and layout level (a spacing value cannot differ between staves of one system); "Stage" is the reading stage. Defaults are provisional `[confirm]` C-034-02.

| Setting | Type | Default | Range | Meaning | Stage |
|---|---|---|---|---|---|
| `spacing.durationModel` | enum `ratio`, `increment` | `ratio` | — | Family of the duration function (R-20) | S2 |
| `spacing.durationRatio` | ratio | 1.414 | 1.000–2.000 | Space ratio per doubling (SPEC-030 entry; R-20) | S2 |
| `spacing.durationIncrement` | length.sp | 1.000 | 0.000–5.000 | Space added per doubling (`increment`) | S2 |
| `spacing.quarterSpace` | length.sp | 3.500 | 1.000–10.000 | Q: ideal space of a quarter (SPEC-030 entry) | S2 |
| `spacing.shortestNoteScope` | enum `system`, `off` | `system` | — | Shortest-note rule (R-23) | S2, S3, S4 |
| `spacing.shortestNoteSpace` | length.sp | 2.000 | 0.500–6.000 | m: least ideal space of a system's shortest class | S2, S4 |
| `spacing.shortestScaleMax` | ratio | 2.000 | 1.000–4.000 | k_max | S2, S4 |
| `spacing.minimumGap` | length.sp | 0.250 | 0.000–2.000 | Least ink gap between columns (SPEC-030 entry) | S2 |
| `spacing.verticalClearance` | length.sp | 0.100 | 0.000–1.000 | Vertical widening of skylines for rods | S2 |
| `spacing.stemOptical` | length.sp | 0.150 | 0.000–1.000 | R-25 | S2 |
| `spacing.leftInkShare`, `…rightInkShare` | ratio | 0.250, 0.000 | 0.000–1.000 | R-26 | S2 |
| `spacing.minimumBarWidth` | length.sp | 4.000 | 1.000–40.000 | R-31 (FB §X) | S2, S3 (W) |
| `spacing.barlineToNote` | length.sp | 1.250 | 0.000–5.000 | Barline to first anchor, mid-system | S2 |
| `spacing.barlineToItem` | length.sp | 0.750 | 0.000–3.000 | Barline to a key or meter change or courtesy item | S2 |
| `spacing.noteToBarline` | length.sp | 0.500 | 0.000–3.000 | Last column's right ink to the end barline, a rod (R-40; 0.2, R22 M4) | S2 |
| `spacing.systemStartClefIndent`, `…clefToKey`, `…keyToMeter`, `…itemsToRepeat`, `…startItemsToNote` | length.sp | 0.750, 1.000, 1.000, 0.750, 1.500 | 0.000–5.000 | R-42 | S2 |
| `spacing.clefChangeGap`, `…clefToBarline` | length.sp | 0.500, 0.500 | 0.000–3.000 | R-32 | S2 |
| `spacing.graceSpace`, `…graceToPrincipal` | length.sp (× grace scale for the first) | 1.250, 0.250 | 0.000–4.000 | R-18 | S2 |
| `spacing.lyricGap`, `…lyricHyphenSpace`, `…chordSymbolGap`, `…textBarlineGap` | length.sp | 0.500, 1.500, 1.000, 0.250 | 0.000–5.000 | R-33 (M07) | S2 |
| `mmrests.minBars` | int | 2 | 2–16 | Shortest run shown as a multi-bar rest (R-11) | S0.1 |
| `mmrests.width`, `…minWidth` | length.sp | 10.000, 4.000 | 2.000–40.000 | Spring and floor of a multi-bar rest (R-12) | S2, S3 (W) |
| `mmrests.hBarInset`, `…serifHeight`, `…numberGap` | length.sp | 0.750, 2.000, 1.000 | 0.000–5.000 | R-13 | S4 |
| `breaking.method` | per SPEC-030 | per SPEC-030 (DN-20 `[owner]`) | — | R-60, R-62, R-63 | S3 |
| `breaking.barsPerSystemMin`, `…Max` | per SPEC-030 | 0, 0 (big band 4, 8) | 0–64 | R-55 | S3 |
| `breaking.compressLimit`, `…stretchLimit` | ratio | 0.900, 1.600 | 0.500–1.000; 1.000–4.000 | R-56, R-57 (EQ-05) | S3, S4 |
| `breaking.lastSystemJustify`, `…lastSystemMinFill` | ratio | 0.750, 0.400 | 0.000–1.000 | R-58 (Q-034-03) | S3, S4 |
| `breaking.firstFitFill` | ratio | 1.000 | 0.500–2.000 | R-62 | S3 |
| `breaking.systemPenalty` | int | 10 | 0–1 000 | l ÷ 100 (R-59) | S3 |
| `breaking.penalty.tie`, `.beam`, `.slur`, `.lyricHyphen`, `.volta`, `.rehearsalMark`, `.specialBarline` | int | 20, 100, 10, 50, 0, −20, −10 | −1 000–1 000 | R-59 (each counts once per boundary when present; 0.2, R22 M2) | S3 |
| `breaking.courtesyKey`, `…courtesyMeter`, `…courtesyClef` | bool | true, true, true | — | R-43 | S2 |
