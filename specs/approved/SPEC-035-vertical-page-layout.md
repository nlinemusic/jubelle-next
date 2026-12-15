# SPEC-035: Vertical and page layout

| Field | Value |
|---|---|
| ID | SPEC-035 |
| Title | Vertical and page layout: system furniture (instrument names, brackets, braces, sub-brackets, joined barlines, bar numbers; S4 sub-step 5); vertical spacing within a system from the staves' ink contours (S5), the stacking order of items above and below staves at overview level, cross-staff items, hidden empty staves; system height bounds; page geometry (sizes, margins, staff size per layout, conversion to quanta); available width per system for S3; frames, headers and footers, first-page differences; page breaking (S7) with costs, constraints, look-ahead, the page-turn rule for parts, locks and manual breaks; vertical justification; parts versus score; condensing, linked-passage and continuous-view interactions; interfaces with SPEC-050 and SPEC-051 |
| Status | **Reviewed (agent)** |
| Version | 0.4 |
| Date | 10 Dec 2026 (0.1 to 0.3); 12 Dec 2026 (0.4) |
| Authoring session | `sessions/2026-12-10-A-SPEC-035-vertical-page-layout.prompt.md`, fresh specification agent |
| Reviewers | R23 (`reviews/SPEC-035-review-R23.md`), fresh agent, not the author |
| Roadmap | order 22; milestone **M06** (ROADMAP §M06: "pipeline stages … S5 and S7 (… vertical layout, page layout) for … bar numbers, instrument names, brackets and braces, hidden empty staves"); parts-only items (the page-turn rule, part defaults) are exercised from **M08** |
| Depends on | SPEC-030 v0.2 (R-01, R-02, R-04, R-10, R-11, R-19 to R-23, R-31, R-40, R-47, R-85, R-100 to R-109, EQ-07, EQ-18); SPEC-032 v0.2 (R-10, R-13 to R-15, R-24, R-25a, R-29, R-31, R-43, R-43a, R-63, R-66, R-70, §8); SPEC-033 v0.2 (R-37, R-38, R-103); SPEC-034 v0.2 (R-03, R-40, R-42, R-43, R-55, R-56, R-60, C-034-03, C-034-06, P-034-02); SPEC-031 v0.3 (R-75, R-99, R-100, R-104, R-105, R-126); SPEC-050 v0.3 (R-01, R-30 to R-34); SPEC-051 (R-15, R-16, R-64); SPEC-001 v0.5 **Approved (owner)**, OD-912 (*0.4*: was v0.4) (R-014, R-031, R-095, R-112, R-116 to R-120, R-123 to R-126, R-147, R-148); SPEC-141 v0.3 (L7); SPEC-900 (Appendix A.6, PB-020, PB-021, PB-024); SPEC-901 (R-55, P5) |
| Feeds | SPEC-034 (available width A(i)); SPEC-033 (nominal gap D₀); SPEC-036 to SPEC-039, SPEC-041 (stacking order, S1 extent obligations); SPEC-038 (S6 → S5 demands); SPEC-050 (placements, placement order); SPEC-051 (page size in quanta, page of a flow start); SPEC-080, SPEC-081, SPEC-084, SPEC-085 (parts, frames and templates, part preparation, page-turn suggestions); SPEC-082/083 (condensed staff sets); SPEC-091 (continuous view); SPEC-094 (Style pages) |
| Inventory items covered | **Primary:** ENG-025 (vertical justification), ENG-030 (hide empty staves), ENG-026 (brackets, braces, barline grouping), ENG-027 (long then short names), ENG-028 (bar numbers), ENG-029 (headers, footers, page numbers, copyright line: placement), ENG-031 (system dividers), ENG-011, ENG-012, ENG-058, ENG-059, ENG-096 (page sizes and classes: geometry), ENG-003 (page breaks and staff spacers: S5/S7 side), APP-119, APP-120 (big-band layout: layout side, measured), EQ-07, EQ-18. **Shared:** ENG-094 and ENG-074 to ENG-077 (page turns: the automatic rule here, the suggestion tool SPEC-085), ENG-098 (staff lines under courtesy items; their visibility is SPEC-034's), ENG-091 (title on the first page: placement), ENG-035, ENG-013 (part layouts: same rules, own data), ENG-036 (flows share or start pages), ENG-055 (linked-passage markers take no space), CND-017 (tacet condensed staff and hiding), ENG-020, ENG-068 to ENG-073 (frame item positions are fixed inputs), NOT-016 (frames: placement), ENG-032 (lyric lines: vertical reservation only), ENG-086, ENG-090 (stacking order only), APP-008 (continuous view distances), APP-121, APP-125 (measured), BUG-003 (layout side) |

## 0. Summary for the owner (plain language)

This document decides **how staves are stacked in a system and how systems are put on pages**: the last step of the copyist's work before printing.

1. **Staves are spaced by what is actually on them.** Each staff has a set distance to the next one (tighter within an instrument, wider between sections, as your big-band house style asks: FB §X), and Jubelle widens a gap only where the music above and below really needs it, measured from the exact outline of the ink, so a high trumpet note over a low alto line pushes the staves apart only as far as needed (§5.5).
2. **Instrument names, brackets, braces and joined barlines** follow the section grouping (a bracket per horn section, the rhythm section bracketed with a brace on the piano, barlines joined within sections; FB §X, APP-117). Long names on the first system, short names later (§5.4).
3. **Hiding empty staves** in full scores is a setting per layout and per staff; the first system of each movement always shows everyone; a piano's two staves hide together (§5.6). Proposed default: off for big band (your one-system-per-page layout keeps all 18 staves), on after the first system for orchestral house styles (Q-035-01).
4. **Pages are filled in order**: as many systems as fit, then the next page. Your own page breaks are always obeyed, and so are "start on a new page" for movements. Jubelle never moves a system to another line because of the page (the systems are fixed before pages are filled, so an edit late in a piece never re-breaks earlier lines) (§5.9).
5. **Pages are filled to the bottom margin** by spreading the extra room between systems first and then, within limits, between sections, never between a piano's two staves; a movement's last page is filled only if it is at least three-quarters full (Q-035-02) (§5.10).
6. **Page turns in parts:** at a page turn, Jubelle may move up to two systems to the next page so that the turn falls where the player rests for at least about two seconds; if there is no such place nearby it says so plainly. Your own breaks are kept. Moving whole lines to find better turns stays the job of the Page turns tool (FB §W) (§5.9, Q-035-03). A held or tied note is never counted as rest, and cue notes are (§5.9). You can choose to start a two-sided part on a left-hand page, so that a two-page part needs no turn (Q-035-05).
7. **Page sizes** are exact (Letter, 9×12, 11×17 portrait and landscape, A4, B4, A3, custom), each layout with its own margins and staff size, so the trumpet part can be Letter at 7 mm while the score is 11×17 at 5.5 mm (§5.2).

Questions for you are in §10.1. No change to the approved score model (SPEC-001) is required; two optional proposals are in §10.3.

---

## 1. Scope and non-goals

### 1.1 Scope
1. S4 sub-step 5, **system furniture**: instrument names, brackets, sub-brackets, braces, the system barline, joined barlines, bar numbers, system dividers (§5.4).
2. **S5**, vertical layout of one system: staff distances from ink contours, spacers and overrides, cross-staff items, the stacking order of items above and below staves at overview level, hidden empty staves, the system's extents and height bounds (§5.5 to §5.7).
3. **Page geometry**: page sizes, orientation, margins, staff size per layout, conversion to quanta, the available width A(i) for S3 (§5.2, §5.3).
4. **S7**, page layout: frames, headers and footers, first-page differences, page breaking, the page-turn rule, vertical justification, page numbering, page state for incremental re-joining (§5.8 to §5.10).
5. Parts versus score; condensing, linked-passage and continuous-view interactions (§5.11, §5.12).
6. Interfaces with SPEC-050 and SPEC-051: placements, placement order, page size in quanta, the page of a flow start (§5.13).

### 1.2 Non-goals (and where they go)
| Topic | Where |
|---|---|
| Courtesy clefs, keys and meters at system ends (visibility, widths, horizontal placement) | SPEC-034-R-43 (review R22, C-034-03); this spec only extends staff lines under them (R-31) |
| System membership (line breaking), justified x positions, multi-bar rests | SPEC-034 |
| Shapes, beams, cross-staff geometry at the nominal gap and the gap demand | SPEC-033 (R-37); this spec chooses the gap and evaluates once |
| Default rows and placement of markings, lyrics, chord symbols; collision moves; magnetic rows | SPEC-036, SPEC-037, SPEC-039, SPEC-041 (S4); SPEC-038 (S6) |
| Frame and page-template content, title-page items, house-style content, Apply Part Layout, part preparation | SPEC-081, SPEC-099, SPEC-084, SPEC-080 |
| Page-turn **suggestions** (analysis over the whole part, re-breaking systems, review dialog) | SPEC-085 (writes breaks with origin `page-turn-tool`, M R-147) |
| Condensing classification, staff labels' text | SPEC-082, SPEC-083 |
| Caching, invalidation, scheduling, budgets' division | SPEC-032 (used, not redefined) |
| Display-list format, PDF boxes and writing | SPEC-050, SPEC-051 |
| Page Setup dialog, Style dialog pages | SPEC-094, SPEC-09x |

### 1.3 Inventory coverage by section
| Section | Items |
|---|---|
| §5.2 Page geometry | ENG-011, ENG-012, ENG-058, ENG-059, ENG-096 |
| §5.3 Available width | ENG-027 (indent), ENG-036 (flow starts) |
| §5.4 Furniture | ENG-026, ENG-027, ENG-028, ENG-031, APP-117, ENG-092 (short names) |
| §5.5 Vertical spacing | ENG-003 (spacers), APP-120, ENG-032, ENG-086, ENG-090 (order only) |
| §5.6 Hidden staves | ENG-030, CND-017 |
| §5.7 Bounds | (SPEC-032 contract) |
| §5.8 Frames, furniture | ENG-029, ENG-091, NOT-016, ENG-020, ENG-068 to ENG-073 (fixed inputs) |
| §5.9 Page breaking | ENG-003, ENG-094, ENG-074 to ENG-077 (interface), ENG-036, EQ-06 |
| §5.10 Justification | ENG-025, EQ-18 |
| §5.11 Parts and score | ENG-013, ENG-035, ENG-096, APP-119, APP-121, APP-125 |
| §5.12 Interactions | CND-017, ENG-055, APP-008 |

## 2. Inputs used
**Owner's requirements and decisions:** `inputs/user/2026-12-01 Jubelle Next - Begin the Independent Development Process.md` "Engraving and layout" ("Page and system layout", "Staff spacing and collision avoidance", "Manual layout adjustments", "Page templates and custom paper sizes", "Part extraction and linked parts"; big band "Landscape 11 × 17 page format"); `inputs/user/2026-12-01 Owner messages (verbatim).md` (big band: five saxophones, four trumpets, four trombones, rhythm section, landscape 11 × 17); `inputs/user/2026-11-14 Requirements (authoritative).md` (part and combined-part exports; video of static pages). `DECISIONS.md` Part 3 (OD-901: SPEC-001 v0.4 approved), DN-20 (line breaking, open).
**Screened inputs:** `inputs/screened/feature-brief.md` [FB] §A (page sizes by ensemble, owner decision T6), §N item 3 (big-band template formatting broken), §Q and §W (Page turns tool of the current Jubelle), §S (engraving and part-preparation standards), §X (house styles; Big Band design T1), §Z (Apply Part Layout, title-page alignment), §AA (joint layout); `inputs/screened/condensing-requirements.md` [CR] "Layout interaction", "Labels".
**Repository:** the specifications in the header; `ROADMAP.md` §M06; `FEATURE_INVENTORY.md` (items cited).
**Public literature** (practices restated in our own words, cited by title and part; chapter titles and any numbers quoted from memory are marked `[confirm]`): Elaine Gould, *Behind Bars* (Faber Music, 2011), Part I (staff sizes, dynamics placement), Part II (vocal music: lyrics and dynamics placement; keyboard: grand staff), Part III "Layout and presentation" (score layout: brackets, braces, sub-brackets, instrument names, hiding empty staves, system dividers; parts: page turns, page numbering, headers) `[confirm]` chapter titles; Ted Ross, *The Art of Music Engraving and Processing* (1970), on laying out the plate and staff placement `[confirm]`; Gardner Read, *Music Notation* (2nd ed., 1969), on score order, bracketing and part preparation `[confirm]`; Steven Powell, *Music Engraving Today* (2002), on page layout, margins and vertical spacing `[confirm]`. **General computer science:** D. E. Knuth, *The TeXbook* (1984), ch. 15 (greedy page building with bounded look-ahead and penalties); M. F. Plass, *Optimal Pagination Techniques for Automatic Typesetting Systems* (Stanford PhD thesis, 1981), for why globally optimal pagination is rejected here. **Standards:** SMuFL 1.4 (glyphs `brace`, `bracketTop`, `bracketBottom`, `systemDivider`; engraving defaults `bracketThickness`, `subBracketThickness`), through SPEC-031; ISO 216 (A and B sizes).
**No web pages were fetched** for this draft.

## 3. Design principles (the reasoning)
- **VP1. Contours, not boxes.** Staff distances are computed from the ink's top and bottom profile (skyline, SPEC-031-R-104) of each staff over the system's width, not from each staff's highest and lowest point. *Reason:* a high note at the start of a bar and a low note in the next staff at the end of the bar do not collide; boxes would push every staff apart by the sum of the extremes and waste a page in a big-band score (APP-119). Skylines are conservative (S-030-R-105), so a gap found clear is clear exactly.
- **VP2. Settings are floors, ink only widens.** Every staff gap is at least its style distance; content can only increase it. *Reason:* readers expect regular staff positions (Gould Part III, score layout `[confirm]`); a gap that shrinks when a staff has little ink makes systems irregular.
- **VP3. Pages never change lines.** S7 places fixed systems; it never feeds back into S3 (SPEC-032-R-43). Page-driven re-breaking (better page turns, filling a last page) is done by a tool that writes stored breaks (SPEC-085), which the user sees and can undo. *Reason:* keeps the stage order acyclic and edits local (EQ-11).
- **VP4. Greedy pages with a short look-back, not global optimisation.** Page breaking is first-fit with one system of look-ahead and a bounded look-back of at most `pages.backtrack` systems (TeX's page builder is the model, *The TeXbook* ch. 15). *Reason:* SPEC-032-R-43 requires prefix-decidability; globally optimal pagination (Plass 1981) makes page 1 depend on the last page, so a late edit could move every page turn of a part. The look-back is what the page-turn rule and "keep with next" need, and nothing more.
- **VP5. Widths before heights.** Everything that S3 needs (available widths) depends only on data known before S3 and never on vertical results (SPEC-032-R-43 item 1). Where a horizontal quantity would depend on a vertical one (a brace's width depends on its height), a conservative reserved width is used.
- **VP6. Exact until one rounding** (S-030 DP7). Millimetre values convert to quanta once; justification shares are distributed in integers with a defined remainder rule; a vertex anchored between two staves is rounded once from its exact value.

## 4. Concepts and definitions
| Term | Meaning |
|---|---|
| **Shown staff** | A presented staff (after P and condensing) that is not hidden in this system (§5.6). |
| **Staff gap** d(a, b) | For consecutive shown staves a above b in a system: the vertical distance from a's bottom line to b's top line (line centres), in quanta. SPEC-033's "staff gap" D for cross-staff groups is this quantity. |
| **Relation** of a gap | `withinInstrument` (two staves of one instrument, e.g. a grand staff), `withinGroup` (same innermost player group of M R-014 that has a bracket or brace), `betweenGroups` (otherwise). |
| **Style distance** d_style(a, b) | The gap's floor from settings (§5.5 R-41). |
| **Top / bottom skyline** of a staff | For each skyline column x of the system (SPEC-031-R-104 resolution), the highest ink above the staff's top line and the lowest ink below its bottom line among the items anchored to that staff, as signed offsets (0 where no ink extends beyond the line). |
| **System extents** | a: ink above the first shown staff's top line; h: distance from that line to the last shown staff's bottom line; b: ink below that bottom line. Also the system's top and bottom skylines (those of its first and last shown staff, widened by system-level items). |
| **Music area** | The page's rectangle inside its margins, reduced by the header and footer bands present on that page (§5.8). Height H_m. |
| **Page item** | A system or a frame, in reading order (M R-124). |
| **Look-ahead** | The page items S7 reads beyond the last item of page p to decide page p: here, the next system and any frames before it (R-84). |
| **Turn boundary** | A page boundary at which the player turns the leaf: after every page in a one-sided layout, after each right-hand page in a two-sided layout (FB §W: "after each odd page"; the side is set by R-75). |
| **Reference sp** | The layout's reference staff space = `staff.height` ÷ 4 (S-030 §4). Page-level lengths use it (S-030-R-31 scale `reference`). |

---

## 5. Normative requirements
Requirement IDs are `SPEC-035-R-nn`. "M R-nnn" abbreviates SPEC-001-R-nnn; "S-0nn" abbreviates SPEC-0nn. All lengths are integers in quanta of the layout's reference staff space (S-030-R-30) unless stated; settings are in Appendix A.

### 5.1 Stage declarations (S-030-R-03, R-11; S-032-R-70)

**SPEC-035-R-01 S4 sub-step 5: system furniture.** Unit: system (S-032-R-10), cached as its own part (S-032-R-13). Reads: S3 membership; the system context (S-032-R-24: whether the system starts a flow or a long-name section, its available width, its condensed staff set); presented staves and their player groups (M R-014) and staff overrides (M R-120); instrument names and condensing labels; prefix values for displayed bar numbers (S-032 R-33); S2 columns (x of the system start and of bars); the furniture footprint (`instrumentNames.*`, `barNumbers.*`, `brackets.*`, `systems.firstIndent`, `engraving.staffLineThickness`, `engraving.bracketThickness`, `engraving.subBracketThickness`, the name and bar-number text styles). Output: the items of §5.4 for **every presented staff**, each with a horizontal position in system quanta and a **vertical anchor** (R-47), not an absolute y. Warnings: W-035-07.

**SPEC-035-R-02 S5: vertical layout.** Unit: system. Reads: the system's S0 results (emptiness, R-50), S4 results of every sub-step, the system context, spacers (M R-118) and staff overrides (M R-120) of its bars, the extra-clearance demands of an S6 round (R-46), the footprint `staves.*`, `staff.smallScale`. Output parts: (1) **shown staves** and the staff y positions (the geometry record's y values, S-030-R-23); (2) the resolved items (anchors evaluated, R-47); (3) the system extents (a, h, b) and the system's top and bottom skylines; (4) per staff gap its **stretch capacity** (weight and cap, R-91); (5) warnings W-035-02, W-035-04. Order of work: hiding (§5.6), gaps (§5.5), anchors.

**SPEC-035-R-03 S5b: system bounds and turn summary.** A separate unit per system, reading **only** S0 and S1 results of the system's bars, S2 summaries, the system context, spacers and staff overrides, and the tempo in force at the system's start (for R-82): output (1) lower and upper bounds of a, h and b (R-60); (2) the **turn summary**: the silent time at the system's start and at its end over all staves of the layout (R-82). *Reasoning:* S7 must be able to decide most "does it fit" questions without S4 (S-032-R-43), so the bounds cannot be part of the S4-dependent S5 result. *(0.2, R23 M6.)* Declaration (S-032-R-70): identity, the system's (S-032-R-10 S4–S6 row); **reach**, own system only; context, the system context (S-032-R-24); the tempo in force at the system's first bar MUST be read as a **prefix value** (S-032-R-33; that kind is to be added there, C-035-06), and tempo marks inside the system from its own bars, so a tempo edit makes candidates only of the systems whose start tempo or bars changed; style footprint `staves.distance.*`, `staves.minClearance`, `staves.horizontalClearance`, `staves.hideEmpty`, `staves.hideEmptyUnit`, `staff.smallScale`, and the font footprint of the name and bar-number text styles (intrinsic heights, R-60); no rounds (the bounds hold for every S6 round); no warnings.

**SPEC-035-R-04 S7: page layout.** Unit: page, plus the layout's **page-break sequence** (S-032-R-10). Reads: per system its bounds and turn summary (R-03) and, only where the bounds do not decide, its exact extents and skylines (R-02); frames (M R-124), page setup and margins (M R-112), page templates (M R-125), stored page and frame breaks (M R-116), flows' "start on new page" options, prefix values (page numbers), environment inputs for clock- or file-derived tokens (S-032-R-25a item 4); footprint `pages.*`, `systems.*`, `page.margins`, `staff.height`. Outputs per page: the page items and their placements, the within-system stretch per system (S-032-R-43 item 2), the furniture block content (header, footer, system dividers), the page's displayed number and side; warnings W-035-01, W-035-03, W-035-05, W-035-06. Look-ahead: R-84. Page state: R-85.

### 5.2 Page geometry and staff size
*Covers ENG-011, ENG-012, ENG-058, ENG-059, ENG-096. Lit.: Gould Part I (staff sizes) and Part III (parts); Powell (margins) `[confirm]`.*

**SPEC-035-R-10 Page sizes.** The named page classes MUST have these exact sizes (portrait width × height, in micrometres): Letter 215 900 × 279 400; 9×12 228 600 × 304 800; 11×17 (Tabloid) 279 400 × 431 800; A4 210 000 × 297 000; A3 297 000 × 420 000; B4 250 000 × 353 000 (ISO 216) `[confirm]` whether the owner's "9×12 → B4" equivalent (ENG-058) means ISO B4 or JIS B4 (257 × 364 mm); custom sizes 50 000 to 1 189 000 in each dimension. Landscape swaps width and height. The class name is recorded (M R-112) and used by templates and export folders; geometry uses only the size.

**SPEC-035-R-11 Margins.** Each layout's page setup has top, bottom, inner and outer margins for odd and for even pages (M R-112). In a **two-sided** layout, odd (right-hand) pages use the odd margins with inner on the left, even pages the even margins with inner on the right; in a one-sided layout every page uses the odd margins, inner on the left. A Page Setup command that leaves a music area under 40 mm in either dimension MUST be refused with a plain message (S-030-R-43) `[confirm]` SPEC-094.

**SPEC-035-R-12 Staff size per layout.** The reference staff space of a layout is `staff.height` ÷ 4 (layout-held, S-030-R-47). A staff with size factor f (M R-120; `staff.smallScale` for small staves) has staff space E_f ÷ 4096 reference sp (S-030-R-31, SPEC-031-R-126). Staff and system distances are reference-scaled (S-030-R-41 item 12), so a small solo staff above a piano keeps normal distances. *Lit.:* Gould gives larger staves for parts and smaller for full scores, decreasing with the number of staves `[confirm]` values; the house styles of SPEC-081 set them (FB §X; benchmark styles SPEC-900 A.6: parts 7 mm, big-band score 5.5 mm).

**SPEC-035-R-13 Conversion to quanta (answers SPEC-051-R-16, C-051-16 first part).** Each page dimension, margin and millimetre setting MUST be converted once, q = round-half-even(v_µm × 1024 ÷ s_µm), s the reference staff space as an exact rational (S-030-R-31). Every derived page quantity (music-area width and height, positions) MUST be computed from those integers by integer arithmetic only. The page's size in quanta (SPEC-050-R-31) is therefore the rounded millimetre size, within ½ q of SPEC-051's MediaBox.

### 5.3 Available width for line breaking (answers S-032-R-43 item 1, C-034-06)
*Covers ENG-027 (indent), ENG-036.*

**SPEC-035-R-20 Definition.** The available width A(i) of a system starting at position i (SPEC-034-R-56) MUST be A(i) = T − I(c), where T is the layout's **text width** (page width minus inner and outer margins) and I(c) the left indent of the system's **start class** c ∈ {`flowStart`, `longNames`, `later`}: `flowStart` for a flow's first system; `longNames` for a system starting at a section start (M R-031) when `instrumentNames.atSectionStart` = `long`; `later` otherwise. I(c) = N(c) + (N(c) > 0 ? `instrumentNames.gap` : 0) + K + (c = `flowStart` ? `systems.firstIndent` : 0). Systems end at the right margin; SPEC-034 includes courtesy items in the system's width (SPEC-034-R-43).

**SPEC-035-R-21 Name column width N(c).** N(c) MUST be the largest advance width (SPEC-031-R-105 logical box; the widest line of a multi-line name) among **all** names and staff labels the layout can show at class c in that flow (the name form of R-31 for that class), for every staff presented in the flow and **every instrument that staff holds in the flow** (doublings and instrument changes, e.g. a saxophone doubling flute), including the condensing labels of SPEC-083 in both forms; 0 when the class shows no names *(0.2, R23 m2)*. *Reasoning:* the width must not depend on which staves are hidden or which condensed set a system gets (both decided after S3); taking the maximum also keeps every later system's left edge in one place, which is the usual practice (Gould Part III, score layout `[confirm]`). Cost: a little width lost in systems whose longest-named staves are hidden.

**SPEC-035-R-22 Bracket columns K.** K MUST be the sum, over the bracket columns the layout's group structure uses (R-33), of each column's reserved width plus its gap: bracket column `engraving.bracketThickness` + the bracket end glyph's overhang (SPEC-031 metrics) + `brackets.bracketGap`; sub-bracket column `brackets.subBracketHook` + `brackets.bracketGap`; brace column `brackets.braceMaxWidth` + `brackets.braceGap`. *Reasoning:* a brace's width depends on its height (S-030-R-22), which is known only after S5; reserving the maximum keeps S3 independent of vertical layout (VP5).

**SPEC-035-R-23 Unequal text widths (answers S-032-R-43 item 1's `[confirm]`).** When a two-sided layout's odd and even text widths differ, T MUST be the narrower, every system is placed at its page's left margin (the inner margin on right-hand pages, the outer margin on left-hand pages, R-11), and W-035-06 is shown once per layout *(0.2, R23 m3)*. Refusing such a setup was rejected: users mirror margins for binding, and a small width loss is harmless.

### 5.4 System furniture (S4 sub-step 5)
*Covers ENG-026, ENG-027, ENG-028, ENG-031, APP-117, ENG-092. Lit.: Gould Part III, score layout (brackets, braces, sub-brackets, names, bar numbers, system dividers) `[confirm]`; Read (score order and bracketing) `[confirm]`; SMuFL 1.4.*

**SPEC-035-R-30 Staff lines.** For each shown staff, S4.5 MUST draw its lines (the staff definition's line count) from the system's left content edge (the system barline's x, or the system's left edge where there is none) to the system's right edge, which includes courtesy items at a system end (SPEC-034-R-43; C-034-03), with `engraving.staffLineThickness`, centred on the staff's line positions, role `staffLine`, overlapping barlines by S-030-R-21.

**SPEC-035-R-31 Instrument names.** A system of class `flowStart` MUST show long names when `instrumentNames.first` = `long`, short when `short`, none when `none`; a system of class `longNames` MUST show long names (that class exists only when `instrumentNames.atSectionStart` = `long`, R-20); other systems follow `instrumentNames.later` *(0.2, R23 m2)*. Names follow the instrument the staff holds at the system's first bar. A name MUST be right-aligned (or centred, `instrumentNames.align`) in the name column, ending `instrumentNames.gap` left of the bracket columns, and vertically centred on the middle of its staff, or for an instrument with several staves on the midpoint between its first shown staff's top line and its last shown staff's bottom line (an exact rational anchor, rounded once, R-47). Condensed staves show SPEC-083's staff labels the same way (CR "Labels"). Names of hidden staves are omitted (R-53).

**SPEC-035-R-32 Grouping source.** Brackets, sub-brackets, braces and barline joining MUST come from the score's player groups and their hints (M R-014; FB §X "a bracket per horn section; the rhythm section bracketed, with a brace on the piano; barlines joined within each section"), overridden per staff by the layout's bracket and brace membership (M R-120). A multi-staff instrument (piano, organ, harp) always has a brace unless its override removes it.

**SPEC-035-R-33 Brackets, sub-brackets, braces.** A top-level group with a bracket hint MUST get a **bracket**: a vertical bar of `engraving.bracketThickness` from its first shown staff's top line to its last shown staff's bottom line, with `bracketTop` and `bracketBottom` at its ends, in column 1 (nearest the system barline, `brackets.bracketGap` to its left). A bracketed group nested in another MUST get a **sub-bracket**: a line of `engraving.subBracketThickness` with horizontal hooks of `brackets.subBracketHook` at both ends, in column 2, left of the main bracket. A **brace** spans its instrument's (or brace group's) shown staves; it MUST stand left of every bracket and sub-bracket of the groups enclosing it when `brackets.bracePosition` = `outside` (default), or directly at the system barline with the bracket outside it when `inside`. Its glyph is chosen and scaled by S-030-R-22 at its final height, in E. A bracketed group with one shown staff keeps its bracket when `brackets.singleStaff` is true (default); a brace with fewer than two shown staves is omitted. *Authorities:* Gould shows sub-brackets outside the main bracket `[confirm]`; where a keyboard brace stands inside a bracketed section, published scores differ, hence the setting (S-030-R-112). The owner's big-band design (piano brace inside the rhythm-section bracket) is satisfied by either value.

**SPEC-035-R-34 System barline.** A system with two or more shown staves MUST begin with a barline (`engraving.thinBarlineThickness`) from its first shown staff's top line to its last shown staff's bottom line; a single-staff system has none unless `brackets.systemBarlineSingleStaff` is true (Gould: a single staff starts without a barline `[confirm]`).

**SPEC-035-R-35 Joined barlines.** Each barline of SPEC-033-R-103 MUST be extended across the gap between two consecutive shown staves when the **innermost** player group containing both staves joins barlines, or a staff override says so; otherwise not *(0.2, R23 m5)*; groups of family `voices` default to not joined (Gould Part II, vocal music: lyrics run between the staves `[confirm]`). A join runs from the upper staff's bottom line to the lower staff's top line with the join overlap of S-030-R-21; repeat dots stay per staff. Across a hidden staff the join spans the gap between the shown staves.

**SPEC-035-R-36 Bar numbers.** With `barNumbers.show` = `everySystem` a number MUST appear at the first bar of each system, except on a flow's first system when its first bar's displayed number is 1 or the bar is a pickup *(0.2, R23 m6)*, `everyBar` at every bar, `everyN` at every bar whose displayed number is a multiple of `barNumbers.interval` and at each system start; `none` shows none. The number is the bar's displayed number (prefix value), of a multi-bar rest its first bar's; it is placed above the top shown staff (and above each system-item staff, M R-112, when `barNumbers.staves` = `systemItemStaves`), at the start-items' x for a system start and at the barline otherwise, in its default row (class C, S-030-R-100; role `barNumber`, derived key M R-213). Exact offsets and text style are SPEC-037's `[confirm]`.

**SPEC-035-R-37 System dividers (ENG-031).** With `systems.dividers` = `auto`, a `systemDivider` glyph MUST be drawn at the left edge of the text area (inside the margins, EQ-07; *0.2, R23 m7*), centred in the gap between two consecutive systems on one page of a full-score layout when both have at least `systems.dividerMinStaves` shown staves; `always` draws one between any two systems of one page; `none` never. Dividers are S7 output, emitted in the page's furniture block. Wherever a divider could be drawn (both systems meet the condition, whatever page they land on) the system distance MUST also leave the divider's height plus 2 × `systems.minClearance` clear at the left edge of the text area (R-71), so the decision to draw never changes what fits (prefix-decidability). *Lit.:* Gould recommends dividers in scores with many staves when a page holds more than one system `[confirm]`.

### 5.5 Vertical spacing within a system (S5)
*Covers ENG-003 (spacers), APP-120, ENG-032, ENG-086, ENG-090 (order only), EQ-02 (between staves). Lit.: Gould Part III, score layout (regular staff positions; more space between sections than within them) `[confirm]`; Ross, on placing staves on the plate `[confirm]`; Powell, vertical spacing `[confirm]`.*

**SPEC-035-R-40 Staff skylines.** For each shown staff s, S5 MUST build its top skyline T_s(x) and bottom skyline B_s(x) at SPEC-031-R-104's column resolution (1/8 sp `[confirm]`), measured from the centre of its top line (upwards) and of its bottom line (downwards), from the ink of every printed item anchored to s: classes A to D (S-030-R-100) at their S4 (or, after an S6 round, S6) positions, the staff's own lines (so T_s, B_s ≥ half the staff-line thickness wherever the staff runs), and its instrument name in the name column. Each item's profile MUST first be widened by `staves.horizontalClearance` on both sides. Excluded: items anchored between two staves (vertices with κ ∉ {0, 1}, R-47), joined barlines, the system barline, brackets and braces, which adapt to the gap; room for the other between-staff items is reserved by R-42 (6) *(0.2, R23 M1)*. A cross-staff item's κ = 0 parts belong to the upper staff and κ = 1 parts to the lower (SPEC-033-R-37).

**SPEC-035-R-41 Style distance.** d_style(a, b) MUST be the layout's staff override "distance to the next staff" on a (M R-120) when set; otherwise `staves.distance.withinInstrument`, `.withinGroup` or `.betweenGroups` by the gap's relation (§4), plus `staves.distance.extraAbove` resolved for b when b is the first staff of a player group. `staves.distance.*` and `extraAbove` are rule-targetable by player group and instrument family (S-030 §5.6), so the big-band "tighter within sections, wider between them, extra room above the rhythm section" (FB §X, APP-120) is a house-style setting, not code. **Nominal gap for SPEC-033 (answers C-033-06):** D₀ = d_style(a, b), computable in S4 from style and overrides alone.

**SPEC-035-R-42 Staff gap.** Unless a `fixed` spacer applies, the gap MUST be the smallest integer d(a, b) satisfying all of: (1) d ≥ d_style(a, b); (2) **contour clearance:** for every column x, B_a(x) + T_b(x) + `staves.minClearance` ≤ d; (3) **spacers** of the system's bars (M R-118, distances converted once at the reference scale): an `above` spacer on b or a `below` spacer on a requires d ≥ its distance; (4) d ≥ D_min of every cross-staff group across (a, b) (SPEC-033-R-37); (5) d ≥ the S6 demand for the gap, if any (R-46); (6) **between-staff items** *(0.2, R23 M1)*: for every printed item anchored between a and b (0 < κ < 1, R-47; e.g. a grand staff's dynamics and hairpins, the κ = ½ parts of cross-staff beams), other than the gap-spanning furniture of R-47, with its vertices evaluated at d as y + κ × (d − D₀) from their exact values (R-44; for an item anchored by (a, b, κ, offset), y = κ × d + offset below a's bottom line), and for every column x its profile covers (widened by `staves.horizontalClearance`): its top ink lies at least `staves.minClearance` below B_a(x), and its bottom ink at least `staves.minClearance` above b's top skyline, i.e. bottom + `staves.minClearance` + T_b(x) ≤ d. Because 0 < κ < 1, both distances grow with d, so the smallest d meeting (6) exists and is found per column in closed form (a ceiling of a rational). Collisions among between-staff items themselves are SPEC-038's and SPEC-041's. A `fixed` spacer on a (it fixes the gap below a) MUST set d to its distance exactly, the largest if several in the system; if (2) or (6) then fails, W-035-04. On the first shown staff an `above` spacer is a floor for the system's top extent a, and on the last a `below` spacer a floor for b. *Reasoning:* (1) is VP2; (2) is VP1, and since skylines contain the ink, a gap meeting (2) has no ink overlap between the staves' items; (6) extends the same guarantee to items between the staves, which R-40 keeps out of the skylines because they move with the gap; (3) and (5) are the user's and S6's instructions; a fixed spacer is the user's explicit choice and wins (S-030-R-100 class D logic).

**SPEC-035-R-43 Staff positions.** The first shown staff's top line MUST be at y = 0 of the system block; each next shown staff b below a at y_b = y_a + h_a + d(a, b), where h_a = (line count − 1) × a's staff space (0 for a one-line staff). These are the geometry record's y values (S-030-R-23).

**SPEC-035-R-44 Cross-staff evaluation (answers C-033-06's SPEC-035 part).** With the gap D = d(a, b) of R-42, every κ = ½ vertex of a cross-staff group MUST be evaluated as y + κ × (D − D₀) from its exact rational value and rounded **once**, half to even (SPEC-031-R-100); κ = 0 and κ = 1 vertices move with their staff. Gaps holding cross-staff items are never stretched by S7 (R-91), so D is final in S5 and no second evaluation is needed.

**SPEC-035-R-45 Stacking order (overview).** S5 does not place markings; it reserves room for them through the skylines. The default rows that S4 sub-step 6 builds (SPEC-036, SPEC-037, SPEC-039, SPEC-041) MUST stack outwards from the staff in this order `[confirm]` with each of them:

| Side | Order, nearest the staff first |
|---|---|
| above | notes, stems, beams (A); articulations, ornaments, fingerings, tuplets, ties, slurs (B); octave and trill lines; dynamics and hairpins of **vocal** staves; expression, technique and staff text; fretboard diagrams; chord symbols; then, on system-item staves only (M R-112): voltas, tempo marks, rehearsal marks |
| below | notes, stems, beams (A); B items on that side; dynamics and hairpins of **instrumental** staves (ENG-086); expression text placed below; figured bass and Roman-numeral text `[confirm]`; lyric lines in verse order, verse 1 nearest (ENG-032); pedal lines |

*Lit.:* Gould: dynamics below instrumental staves and above vocal staves, lyrics below the vocal staff, tempo and rehearsal marks above the system and repeated above section staves in large scores `[confirm]` (FB §S, ENG-090). Where authorities differ (rehearsal mark above or beside the tempo mark), SPEC-037 decides. *Keyboard (0.2, R23 m9):* dynamics and hairpins that apply to both hands of a grand staff usually stand between the two staves (Gould, keyboard chapter `[confirm]`); they are anchored between the staves (R-47) and get their room from R-42 (6), not from the rows above.

**SPEC-035-R-46 S6 → S5 rounds.** S6 MAY return, per staff gap, a minimum gap (extra-clearance demand); S5 MUST then re-run with it as an input (S-030-R-04, S-032-R-15). Demands only raise gaps, rounds start from the canonical round 0, and at most `2` rounds run (proposal of S-030-R-04, C-030-02 `[confirm]` SPEC-038), the last result being kept. At M06 S6 is the identity and no round runs.

**SPEC-035-R-47 Vertical anchors.** Every item S4 sub-step 5 creates (and every item of other S4 sub-steps that lies between two staves) MUST carry a vertical anchor: (staff, offset) or (upper staff, lower staff, κ rational, offset), with κ = 0 at the upper staff's bottom line and κ = 1 at the lower staff's top line. S5 resolves anchors from R-43's positions, rounding a non-integer κ once. Items spanning a gap that S7 may stretch (brackets, sub-brackets, braces, joined barlines, the system barline, a name centred on a multi-staff instrument) MUST be re-resolved by E from the same exact anchors with the stretch (R-92), again rounded once from the exact value.

**SPEC-035-R-48 System extents.** S5 MUST output a = max_x T_first(x), b = max_x B_last(x) and h = y_last + h_last over the shown staves, with T_first and B_last as the system's top and bottom skylines, including system-level items anchored to the first or last shown staff.

### 5.6 Hidden empty staves
*Covers ENG-030, CND-017 (interface). Owner input: none beyond the model's per-staff visibility (M R-120) and the benchmark convention "empty staves shown" (SPEC-900 A.6); the rules below are from the literature and are proposed (Q-035-01). Lit.: Gould Part III, score layout ("French" or cut-away scores and omitting tacet staves) `[confirm]`; Read (reduced scores) `[confirm]`.*

**SPEC-035-R-50 Empty.** A presented staff MUST be **empty** in a system if and only if, in every bar of the system on that staff, it has no event other than rests and spaces (cue and grace notes count as notes), no printed attachment or text anchored to it, no printed spanner that starts, ends or passes through the system on it, no note of another staff printed on it (cross-staff), and no clef, local key or meter change or instrument-change label. The predicate MUST use only S0 results and stored data (geometry-free).

**SPEC-035-R-51 Hidden.** *(0.4, A-XREF-3: effective visibility follows M R-120's four levels and SPEC-001 Q-28's answer, OD-912; was "M R-120 staff override, else the layout's `staves.hideEmpty`".)* The **effective visibility** of a presented staff in a system MUST resolve, highest first: (1) a system visibility override of that staff in that system (M R-120; of several, the one anchored to the latest bar wins): `shown` or `hidden`; (2) a staff visibility range of that staff (M R-120), only if the system lies **wholly** inside the range: hidden; (3) the layout's per-staff visibility (M R-120); (4) the layout's `staves.hideEmpty`. Where level 1 or 2 applies, it decides alone (the empty test, the hide-empty unit and R-52 do not apply). Otherwise, a presented staff MUST be hidden in a system when: its effective visibility ~~(M R-120 staff override, else the layout's `staves.hideEmpty`)~~ is `hidden always`; or it is "hide when empty" (`afterFirstSystem`) and it is empty and the system is not its flow's first system (R-52); with `staves.hideEmptyUnit` = `instrument` (default) the staves of one instrument are hidden only together, when all are empty (keyboard staves read as one, Gould Part II `[confirm]`); with `staff`, each on its own. If every presented staff would be hidden, the first presented staff MUST stay shown. The continuous view never hides empty staves (`[confirm]` SPEC-091).

**SPEC-035-R-52 First systems.** A flow's first system MUST show every presented staff (unless `hidden always`), so that the full instrumentation is listed once (Gould `[confirm]`). An owner who wants a cut-away first system uses per-staff overrides.

**SPEC-035-R-53 Consequences.** For a hidden staff, S5 MUST drop its S4 items from emission, recompute names, brackets, braces and joins over the shown staves (R-31 to R-35), mark it hidden in the geometry record (S-030-R-23), and report the shown set in G3a (SPEC-901-R-55). System-level items (tempo, rehearsal marks, system text) on a hidden system-item staff MUST move to the nearest shown staff below it in the system, else above it `[confirm]` SPEC-037.

**SPEC-035-R-54 Condensing.** Hiding MUST apply to the presented staff set after condensing (SPEC-082). A condensed staff that only carries a tacet group's rests (CR: "a group that is tacet across a whole system becomes one condensed staff with the rest") is empty under R-50 and is hidden when hiding is in force for it, otherwise shown with its rest `[confirm]` SPEC-082.

### 5.7 System height bounds (answers S-032-R-43, C-032-02 first part)

**SPEC-035-R-60 Bounds.** For each system, S5b (R-03) MUST compute, from S0, S1 and S2 results, the system context, spacers and staff overrides only, integers with a_L ≤ a ≤ a_U, h_L ≤ h ≤ h_U and b_L ≤ b ≤ b_U for every result S5 can produce after every S6 round:
1. the shown-staff set exactly (R-50 is geometry-free);
2. per gap: g_L = the fixed spacer if any, else max(d_style, spacer floors); g_U = the fixed spacer if any, else max(d_style, spacer floors, X_below(a) + X_above(b) + `staves.minClearance`, D_min^U), where X_below(s) and X_above(s) are the **stacked extents** of staff s: the extremes over the system's bars of its class A ink from S1 (beam groups by their S1 envelope, SPEC-033-R-38), plus the sum of the S1 intrinsic heights of **every** class B and C item S4 can produce on that side of the staff in those bars at the milestone in force (at M06 bar numbers and the staff's instrument name or label, by its text style's line metrics; from M07 every marking), with their row gaps and clearances, as if each stood outside all the others *(0.2, R23 M3: v0.1 began this at M07, which missed M06's bar numbers and names)*; g_U MUST also be at least the smallest d meeting R-42 (6) for every between-staff item of the gap with B_a and T_b replaced by X_below(a) and X_above(b) and the item's S1 intrinsic extent *(0.2, R23 M1)*; D_min^U is an upper bound of the cross-staff demand from the group's S1 envelope (`[confirm]` C-035-02 SPEC-033); where no finite bound exists, g_U = ∞;
3. h_L, h_U: the shown staves' heights plus the sums of g_L, g_U; a_L = the class A ink above the first shown staff fixed by S1 (noteheads, rests, clefs, accidentals, ledger lines, which S4 does not move vertically), a_U = X_above(first) including system-level items; b likewise.
SPEC-036 to SPEC-039 and SPEC-041 MUST provide each item's S1 intrinsic height, and SPEC-038 MUST guarantee that S6 never places an item beyond its staff's stacked extent `[confirm]` C-035-03. *Reasoning:* skyline clearance (R-42 (2)) never exceeds the sum of the two staves' extremes, and stacking every free item outside every other is the worst case any placement can reach; so these are true bounds, and they are tight for the common case of staves whose free items fit in one row.

**SPEC-035-R-61 Contract check.** In Debug and Test builds every exact S5 result MUST be checked against its bounds; a violation is a contract error naming the system and the item (T-035-07). Decisions MUST equal those made with exact heights (S-032-R-43), which holds whenever INV-035-01 holds.

### 5.8 Frames, headers, footers and the first page
*Covers ENG-029, ENG-091, NOT-016; frame content and page templates are SPEC-081's. Lit.: Gould Part III, parts (page numbers, the part name on every page after the first) `[confirm]`.*

**SPEC-035-R-70 Page items in reading order.** For each flow shown in the layout, in order, S7 MUST sequence: frames placed before the flow start; then the flow's systems, each preceded by the frames placed before its first bar; then frames placed after the last bar (M R-124). A frame placed before a bar other than the flow's first MUST be a forced system boundary for S3 (SPEC-034-R-55, *0.3, R24*; ~~the meaning of the stored "frame break" kind stays `[confirm]` C-035-04~~ *0.4:* M R-116 defines it: a frame break ends the system after its bar, like a system break, with no page effect; C-035-04 closed). Horizontal spacer frames lie inside systems and are not page items (SPEC-034).

**SPEC-035-R-71 Vertical stacking on a page.** With the music area's top at Y₀ (R-73), S7 MUST place the items of a page from the top with these minimum distances, all in quanta: page top to a first system's top line max(`pages.firstStaffDistance`, a); page top to a first frame 0; between consecutive systems k and k+1, from k's last bottom line to k+1's top line, the **system distance** s_k = max(`systems.distance`, max_x (B_k(x) + T_{k+1}(x)) + `systems.minClearance`, divider room where R-37 applies); between a frame and a system, `pages.frameGap` from the frame's box to the system's ink (a or b); between frames `pages.frameGap`; and below the last item, a last system's bottom line plus max(`pages.lastStaffDistance`, b). The page's **used height** U_p is the bottom of that last allowance minus Y₀; the items **fit** when U_p ≤ H_m.

**SPEC-035-R-72 Frames.** A frame MUST take the text width and its stored height (M R-124); *(0.4, A-XREF-3)* a frame whose stored height is `auto` (M R-124; new title and text frames, SPEC-001 Q-32) takes the height of its laid-out content. Its content is laid out by SPEC-081 with field tokens resolved per layout and page (SPEC-031-R-75); **a line whose only content is fields that resolve empty MUST collapse** (answers SPEC-031-R-75's `[confirm]`); the frame's height does not change *(0.4: for a frame of fixed height)*. Content that overflows the frame is drawn and reported (W-035-05; FB §Z). Frame items keep their positions (title-page alignment, ENG-020, ENG-068 to ENG-073; S-030-R-107).

**SPEC-035-R-73 Headers and footers.** Each page MUST use its layout's page template (M R-125): `first` for the layout's first page, otherwise `odd` or `even` by the page's side (R-75); a one-sided layout uses `odd` for all later pages. The header's top stands `pages.headerOffset` below the page's top edge and the footer's bottom `pages.footerOffset` above the bottom edge, each at least `pages.minPrinterMargin` from the page edges. The music area of the page is the margin rectangle reduced so that it begins at least `pages.headerGap` below the header's ink and ends at least `pages.headerGap` above the footer's ink; H_m is its height. Field tokens are resolved per page in S7 (page numbers after page breaking; clock- or file-derived tokens only as environment inputs, S-032-R-25a item 4, answering C-032-20 for this spec); because a header's height comes from its text styles' line metrics and not from the resolved digits, a page number never changes H_m (SPEC-031-R-75). Default content (title and part name, page number at the outer corner, copyright on the first page) is SPEC-081's `[confirm]`.

**SPEC-035-R-74 First page.** The first page differs only by its template (`first`, typically no header) and by the title frame the layout places before its first flow; the first system additionally takes `systems.firstIndent` (R-20). Whether a flow that starts on a new page later in the layout uses the `first` template is SPEC-081's `[confirm]` (proposed: no, `odd`/`even`).

**SPEC-035-R-75 Page numbers and sides.** Page index p (from 0) MUST have the displayed number `pages.firstNumber` + p. In a two-sided layout its side MUST be: with `pages.firstPageSide` = `byNumber` (default, v0.1's rule and the book convention), **odd** (right-hand) when the displayed number is odd; with `right`, right-hand when p is even; with `left`, right-hand when p is odd (page 1 faces page 2, so a two-page part needs no turn; Q-035-05). In a one-sided layout every page is right-hand. Odd/even margins (R-11), templates (R-73) and turn boundaries (§4) follow the side, not the number *(0.2, R23 M5)*.

### 5.9 Page breaking (S7)
*Covers ENG-003, ENG-094, ENG-036, EQ-06, EQ-07; interfaces ENG-074 to ENG-077 (SPEC-085). Lit.: Gould Part III, parts (turns where the player rests; failing that, an awkward turn is marked or the layout is changed) `[confirm]`; Read, parts `[confirm]`; Knuth, The TeXbook ch. 15 (page builder); Plass 1981.*

**SPEC-035-R-80 Hard constraints.** S7 MUST: put every system wholly on one page (EQ-07); keep the order of page items; end a page after the system that ends at a bar carrying a stored page break of any origin (S3 has made that bar a system end, SPEC-034-R-55); start a page at each flow whose "start on new page" option is set (M R-112), and at each section start when `pages.newPageAtSectionStart` is true; keep a frame on the page of the system (or the next frame) that follows it, unless the two do not fit together on an empty page. Flows without the option share pages (S-030-R-08).

**SPEC-035-R-81 Greedy fill.** For each page, starting with the first unplaced page item s, S7 MUST determine k_max, the last system such that the items from s through k_max (with the frames bound to the next one excluded) fit (R-71) and no hard constraint ends the page earlier. If not even the first item fits on an empty page, it is placed alone (R-87). The page then ends after the system k* chosen by R-83.

**SPEC-035-R-82 Turn summary.** For each system, S5b MUST compute rest_start, the time from the system's start to the start of its first **sounding** note, and rest_end, the time from the end of its last sounding note to the system's end, over every staff and voice of the layout. A note sounds from its onset, or from the system's start when it is tied or held into the system from the previous one (then rest_start = 0), to its end including tied continuations; grace notes sound; **cue notes do not** (the player rests through them) *(0.2, R23 M6: v0.1 measured rest_start to the first onset, so a note tied across the turn counted as rest)*. Times MUST be in milliseconds from the flow's notated tempo (tempo marks; recorded tempo is not used `[confirm]`), from the tempo in force at the system's start (a prefix value, R-03) and the tempo marks inside it, as exact rationals floored once. A page end after system k at a **turn boundary** is **good** when rest_end(k) + rest_start(k + 1) ≥ `pages.turnMinRest`, when system k + 1 starts a new flow, or when k is the layout's last system.

**SPEC-035-R-83 Choosing the page end.** The candidates MUST be the systems k with max(s, k_max − `pages.backtrack`) ≤ k ≤ k_max for which the page from s to k still has U_p ≥ `pages.backtrackMinFill` × H_m, together with k_max itself. Each candidate gets the penalties p₁ = 1 if a page end after k lies strictly inside a keep-together range or after a bar carrying "no break" (M R-116, R-117), else 0 (answers P-034-02: keep-together ranges and "no break" also count at page level, without new data); p₂ = 1 if the page boundary is a turn boundary, the turn rule applies to the layout (R-102) and the end after k is not good, else 0. S7 MUST choose the candidate with the smallest (p₁, p₂, −k), compared lexicographically, so that among equally good ends the fullest page wins. If the chosen end has p₂ = 1, W-035-03 MUST name the bars at the turn. *Reasoning:* the user's keep-together is an explicit instruction (EQ-06) and outranks the automatic turn preference; backtracking is bounded so that page fill stays acceptable and the decision stays local (VP4). The rule only moves whole systems to the next page; finding turns that need different system breaks is SPEC-085's tool, whose breaks S3 and S7 then obey. *Black-box:* the current Jubelle's Page turns tool, as screened (FB §W, §Q), defines turn boundaries the same way (after odd pages when two-sided, every page otherwise), prefers rests before and after the turn, keeps the user's page breaks fixed and warns when there is no good turn; R-82 and R-83 adopt these observable rules for the automatic case only.

**SPEC-035-R-84 Look-ahead (answers S-032-R-43, C-032-02).** The decision for page p MUST read nothing beyond the system after k_max, the frames before it, and that system's turn summary: a look-ahead of **one system**. Page p's decision therefore depends only on the layout's items up to the first system of page p + 1 plus that one system, as SPEC-032-R-43 requires; with S-032-R-66, page 1 is final once S3's final prefix reaches one system beyond page 1's last system.

**SPEC-035-R-85 Page state, restart and re-join (answers S-032-R-43a).** The page state MUST be: the page's first item; its side and the parity of its displayed number (R-75); the template kind (first, odd, even); whether a hard constraint started the page; and H_m. *(0.2, R23 M2.)* After a plan, incremental S7 MUST restart at the **earliest page whose decision read a changed input**: a page whose items, frames, look-ahead system (R-84) or that system's turn summary include a system whose bounds, exact extents (where read), turn summary or membership changed, or whose frames, stored page instructions, template or page setup changed. In particular, when the first changed system is the first system of its page, the restart is at the page **before** it, which read it as look-ahead. S7 MUST re-join the old sequence only at a new page that starts at the same item, with the same page state, **after every changed item** of the plan; every later decision then reads unchanged inputs and its membership is unchanged (only prefix values such as page numbers may change, S-032-R-33).

**SPEC-035-R-86 Deciding with bounds.** Every fit question of R-81 and every fill test of R-83 MUST first be answered with bounds: with each system's (a_U, h_U, b_U) and system-distance upper bounds max(`systems.distance`, divider room, b_U(k) + a_U(k + 1) + `systems.minClearance`), U_p ≤ H_m means "fits"; with the lower bounds (a_L, h_L, b_L; system distance max(`systems.distance`, divider room)), U_p > H_m means "does not fit"; otherwise S7 MUST obtain the exact S5 results of the page's undecided systems, in page order, re-testing after each. The answer equals the answer with exact heights (S-032-R-43).

**SPEC-035-R-87 Fallback.** A system or frame taller than H_m MUST be placed alone on its page, at the music area's top, and overflow the bottom margin, with W-035-01 (S-030-R-10). Nothing is ever scaled to fit.

### 5.10 Vertical justification (S7)
*Covers ENG-025, EQ-18. Lit.: Gould Part III, layout (pages filled to the bottom margin, space spread between systems) `[confirm]`; Ross: on the engraved plate staff positions were planned for the whole page in advance, so space was distributed when the staves were scribed rather than stretched afterwards `[confirm]`. The authorities agree on full pages and evenly spaced systems; they differ on whether staves within a system may move apart, which Ross's fixed plates did not allow; we allow it only between sections and within a limit (EQ-18), as the default of a setting.*

**SPEC-035-R-90 When.** With `pages.justify` = `always` every page MUST be justified; with `never` none; with `auto` (default) every page except one whose fill U_p ÷ H_m is below `pages.lastPageJustifyFill` and which is the layout's last page or is followed by a page started by a hard constraint (R-80).

**SPEC-035-R-91 Capacities.** The **system gaps** of a page (between consecutive systems) MAY grow up to `systems.maxDistance`; gaps next to frames do not grow. A **staff gap** MAY grow by at most ⌊d × (`staves.maxJustify` − 1000) ÷ 1000⌋ with weight `staves.justifyWeight.withinInstrument`, `.withinGroup` or `.betweenGroups` by its relation, and with weight 0 when it holds a cross-staff item, an item anchored between its two staves (other than R-47's furniture) or a fixed spacer.

**SPEC-035-R-92 Distribution.** With extra space E = H_m − U_p, S7 MUST, in integers: (1) raise the smallest system gaps first towards a common level (water-filling), each capped, to the highest level that E allows, then give the remaining quanta of that phase one each to the gaps at that level, from the top; (2) distribute what remains over the staff gaps of the page's systems in proportion to their weights, each capped, by the largest integer multiplier t with Σ min(w × t, cap) ≤ remaining, then one quantum each to uncapped gaps with w > 0 from the top; (3) leave any rest at the bottom. The per-gap staff stretch of each system MUST be an S7 output part per system and an input of that system's E (S-032-R-43 item 2). *Reasoning:* equalising system gaps gives the even look the literature asks for; staff gaps take the remainder only within limits so that a short page is not blown apart; since gaps only grow and items between two staves are excluded (weight 0) or re-resolved from exact anchors (R-47), justification creates no new overlap and needs no S6 re-run.

### 5.11 Parts and score
*Covers ENG-013, ENG-035, ENG-096, APP-119, APP-121, APP-125; FB §X, §Z.*

**SPEC-035-R-100 Same rules, own data.** Every layout MUST be laid out by the same S4.5, S5, S5b and S7 rules with its own page setup, staff size, style values (parts start from `layoutDefaults.parts.*`, never from the score's page or spacing values; S-030-R-85, FB §X "Parts don't inherit the full-score spacing or page"), breaks, spacers, frames and templates, including those copied by Apply Part Layout (M R-148).

**SPEC-035-R-101 Proposed part defaults** (set by SPEC-081's house styles `[confirm]`): `instrumentNames.first` and `.later` = `none` for one-player parts (the name is in the title frame and header, Gould Part III parts `[confirm]`); two-sided pages (FB §X: portrait Letter or A4); `barNumbers.show` = `everySystem` (FB §S).

**SPEC-035-R-102 Scope of the turn rule.** `pages.turnRule` = `parts` (default) MUST apply R-83's p₂ to part layouts and custom layouts showing one or two players, `all` to every layout, `off` to none (Q-035-03).

**SPEC-035-R-103 Page-turn tool interface.** SPEC-085 MUST use R-82's turn summary and §4's turn boundaries as its definition of a good turn, so that the tool and the automatic rule agree; its applied turns are ordinary breaks with origin `page-turn-tool` (M R-147) that S3 and S7 obey; removing them restores R-83's behaviour.

### 5.12 Condensing, linked passages, continuous view, flows

**SPEC-035-R-110 Condensing.** S5 MUST lay out a system's condensed staff set (P, SPEC-082) like any staves (S-030-R-107; CR "Page filling uses the real system heights"); a condensed staff's gaps take the relation of the players' group. Condensing rounds complete with S3 before S4 (S-032-R-31), so S5 and S7 never start one. Staff labels enter N(c) (R-21) and hiding (R-54).

**SPEC-035-R-111 Linked passages.** Linked-passage markers are a never-printed annotation layer (SPEC-141 L7; ENG-055; S-030-R-107): they MUST NOT enter skylines, gaps, bounds, page breaking or justification, and a link edit MUST NOT invalidate S5, S5b or S7.

**SPEC-035-R-112 Continuous view (answers S-032-R-63's SPEC-035 part).** The continuous view MUST have no pages, no justification and no hidden staves. If Q-032-01 is answered "uniform" (proposed), each staff gap of a flow is the maximum over its segments of R-42's gap, kept by SPEC-032's reduction tree; otherwise each segment's own. Names: long at the flow start only `[confirm]` SPEC-091.

**SPEC-035-R-113 Flows.** The page of a flow's start MUST be the page holding its first page item (its title frame if any, else its first system) (answers SPEC-051-R-64, C-051-16).

### 5.13 Emission and output interfaces

**SPEC-035-R-120 Placements.** S7 MUST give each block an integer offset in page quanta: a system block at (the page side's left text edge, the y of its first shown staff's top line); a frame block at (left text edge, the frame's top); the furniture block at (0, 0).

**SPEC-035-R-121 Placement order (answers SPEC-050-R-34, C-050-04).** Placements on a page MUST be ordered: the furniture block; then frames and systems interleaved in reading order, top to bottom; then page-annotation blocks. This refines SPEC-050's provisional order only by interleaving frames with systems, which keeps the order stable when a frame moves between systems.

**SPEC-035-R-122 Nothing outside the page (EQ-07).** Printed ink MUST lie within the margins except header and footer furniture (which must lie within the page and at least `pages.minPrinterMargin` from its edges, R-73) and the overflow of W-035-01. Names and brackets lie inside the text width by R-20.

### 5.14 Answers to cross-specification items
| Item (source) | Answer |
|---|---|
| C-032-02 (SPEC-032-R-43, R-43a, R-63): height bounds, look-ahead, page-independent widths, within-system stretch, page state, continuous view | R-60, R-61; R-84 (one system); R-20 to R-23; R-91, R-92; R-85; R-112 |
| SPEC-032-R-10 rows | *(Applied in SPEC-032 v0.3, R24.)* **Amendment requested** (S-032-R-70 permits it): add the S5b unit (R-03) and its reads (S0–S2 of its bars, system context, spacers, staff overrides, tempo in force at the system start; reach own system); the S7 row reads S5b's bounds and turn summary, exact S5 results only where read. Also *(0.2, R23)*: S-032-R-43 "bounds from S1 and S2" to read "from S0–S2 (S5b)"; S-032-R-43a to cite R-85 for restart and re-join (look-ahead page); S-032-R-33 to add "tempo in force at a bar" to the prefix-value kinds; S-032 §8 to add an S5b row (≤ 0.2 ms, from the reserve) (C-035-06) |
| C-032-20 (S-032-R-25a item 4) | R-73: clock- and file-derived tokens are environment inputs of S7 |
| C-033-06 (SPEC-033-R-37) | D₀ = d_style (R-41); D chosen by R-42 (4); one rounding (R-44); cross-staff gaps never stretched (R-91) |
| C-034-06, P-034-02 (SPEC-034) | A depends on the flow and the start class only (R-20); keep-together and "no break" count at page level as soft penalties (R-83) |
| C-034-03 | Accepted: courtesy items are SPEC-034's; staff lines run under them (R-30). SPEC-030-R-02's row "courtesy clefs, keys and meters … SPEC-035" and SPEC-040 §1.2's table should name SPEC-034 (*applied in SPEC-030 v0.3 and SPEC-040 v0.3, R24*) |
| C-030-02 (S-030-R-04) | S6 → S5 at most 2 rounds (R-46) `[confirm]` SPEC-038 |
| C-030-15, S-030-R-22 | `brackets.braceMaxWidth` proposed 1.5 sp (Appendix A) `[confirm]` symbol sheet; `braceFlat` is not adopted |
| C-030-16 (EQ-18) | `pages.minFill` 0.75 and `staves.maxJustify` 1.5 proposed; **EQ-18 amendment requested** *(completed 0.2, R23 m8)*: "every page but a flow's last, a page ended by a stored page break, and a page that SPEC-035-R-83 ended early for a keep-together range or a page turn (which still holds at least `pages.backtrackMinFill`), holds music over at least `pages.minFill` …; no page has room for the next system unless a user break, lock or keep-together prevents it, or SPEC-035-R-83 chose an earlier end for a keep-together range or a page turn" (C-035-05) |
| C-050-04 (SPEC-050-R-34) | R-121 |
| C-051-16 (SPEC-051-R-16, R-64) | R-13 (page size in quanta is the rounded mm size); R-113 |
| SPEC-031-R-75 `[confirm]` SPEC-035 | R-72 (empty-field lines collapse), R-73 (page-number widths never feed back) |
| SPEC-031-R-104 resolution | 1/8 sp adopted for S5 skylines `[confirm]` with SPEC-034, SPEC-038 |

## 6. Invariants
| ID | Invariant | Checked by |
|---|---|---|
| INV-035-01 | For every system and every S6 round: a_L ≤ a ≤ a_U, h_L ≤ h ≤ h_U, b_L ≤ b ≤ b_U (R-60) | T-035-07 |
| INV-035-02 | Every system lies on exactly one page; page items keep their order; each stored page break ends its page (R-80) | T-035-08 |
| INV-035-03 | Every staff gap ≥ its style distance and meets the contour clearance, including that of items between the staves, except under a fixed spacer (warned) (R-42) | T-035-01, T-035-02, T-035-03 |
| INV-035-04 | A(i) is a function of (flow, start class) and page setup only (R-20) | T-035-06 |
| INV-035-05 | After justification: each gap within its cap; total used height ≤ H_m; the stretch sums to the distributed E (R-92) | T-035-10 |
| INV-035-06 | Hiding uses geometry-free data only; a flow's first system shows every presented staff not `hidden always` (R-50 to R-52) | T-035-04 |

## 7. Operations, behaviours and warnings
Layout always completes (S-030-R-10). Commands that write layout data (spacers, staff distance overrides, page breaks, page setup, frames) are SPEC-021's; this specification gives their layout effect (invalidation by S-032-R-29) and the Page Setup refusal of R-11. Warnings are D1 outputs listed in the layout result with location, in plain words (ARCH P10):

| ID | When | Text (draft) |
|---|---|---|
| W-035-01 | A system or frame is taller than the page's music area (R-87) | "The system at bars X–Y is taller than the page and runs past the bottom margin. Reduce the staff size, hide empty staves or remove spacers." |
| W-035-02 | A staff gap exceeds 3 × its style distance because of content (R-42) | "Staves A and B are far apart at bars X–Y because of very high or low notes." |
| W-035-03 | No good page turn within reach (R-83) | "No rest for a page turn near bars X–Y. Try Page turns… or add a page break." |
| W-035-04 | A fixed spacer leaves ink of two staves overlapping (R-42) | "The fixed staff distance at bar X makes the staves' music overlap." |
| W-035-05 | Frame content overflows its frame (R-72) | "The text in the title frame runs outside the frame." |
| W-035-06 | Two-sided margins give different text widths (R-23) | "Left and right pages have different text widths; the narrower is used for all systems." |
| W-035-07 | Names and brackets take more than a third of the text width (R-20) | "Instrument names take N mm of each system; consider shorter names." |

## 8. Performance and quality targets
| ID | Target | Document | Statistic | Value | Source |
|---|---|---|---|---|---|
| PT-035-01 | S5, one system, 40 staves, no S6 round | ORCH-40×300 | p95 | ≤ 1.0 ms (≤ 0.5 ms chain 2) | SPEC-032 §8 |
| PT-035-02 | S7, affected page after an edit, decided with bounds | ORCH-40×300; BB-18×200 | p95 | ≤ 0.3 ms; ≤ 0.2 ms *(0.2, R23 m1)* | SPEC-032 §8 |
| PT-035-03 | Share of S7 fit questions decided by bounds alone | ORCH-40×300, BB-18×200 at SPEC-900 A.6 styles | fraction | ≥ 90 % `[confirm]` measured at M06 (C-035-07) | S-032 §10.4 |
| PT-035-04 | S5b per system | ORCH-40×300 | median | ≤ 0.2 ms | inside S-032 PT-032-04; per edit, from PT-032-01's reserve until SPEC-032 §8 has an S5b row (C-035-06) |
| PT-035-05 | S7 for all pages, full layout | ORCH-40×300; PAGES-1000 | median | ≤ 30 ms; ≤ 100 ms `[confirm]` | PT-032-04 |
| QT-035-01 | EQ-07: printed ink outside the margins other than R-122's exceptions | corpus G3 | count | 0 | SPEC-030 |
| QT-035-02 | EQ-18: page fill ≥ `pages.minFill` before justification on every page except a flow's last and those ended by hard constraints or R-83 | corpus G3a | fraction of pages | 100 % (reported per page otherwise) | SPEC-030 |
| QT-035-03 | Overlaps between class A items of different staves (EQ-02, M06) | corpus G3 | count | 0 | SPEC-030 |
| QT-035-04 | Big band (APP-119 to APP-121, BUG-003): BB-18×200 full score, 11×17 landscape, 5.5 mm, big-band house style (Appendix B until SPEC-081 sets it): one system per page, no ink outside margins, all gaps ≥ their style distances, 4–8 bars per system | BB-18×200, BB-DENSE | count of violations | 0; owner verdict decides (EQ-15) | FB §X |

*Note for SPEC-081 and SPEC-900, from the arithmetic of QT-035-04 (rewritten 0.2, R23 M4):* at 5.5 mm (sp = 1.375 mm), an 11×17 landscape page with 12.7 mm margins has 254 mm = 184.7 sp of height; 18 staves take 72 sp; the 17 gaps are 13 within sections, 1 within the piano and 3 between sections. With v0.1's general defaults (6.0 / 5.0 / 7.5 sp, plus 4 + 4 sp at the page edges) they needed 113.5 sp against 112.7 available, so even empty staves did not fit; ORCH-40 at 5 mm on 11×17 portrait (325.1 sp) needed 406.5 sp. Since settings are floors (VP2) and justification fills pages (R-92), the general defaults are now 4.5 sp within groups and 6.0 sp between groups (Appendix A): empty BB-18 then needs 161.5 sp (23 sp to spare). ORCH-40 at 5 mm still needs 352.5 sp, more than the page, with any acceptable floors; at a 4 mm staff it fits with 54 sp to spare, which is SPEC-900 A.6's choice. The big-band house-style proposal and its budget, including contour growth and the page-1 title frame, are in Appendix B; real charts must be checked on BB-DENSE and the owner's PDFs. This arithmetic is a likely cause class for the "broken formatting" of BUG-003 `[confirm]`.

## 9. Test obligations
Golden kinds per S-030-R-111; levels per SPEC-901.

| Test | Covers | Kind / level |
|---|---|---|
| T-035-01 Contour gaps: hand-built staves with known ink (a high note over a low note at different x, the same x, chord symbols above, dynamics below; a hairpin and a dynamic anchored between the staves of a grand staff over ledger-line chords, κ = ½ and other κ): d equals R-42 exactly, between-staff items clear both skylines by `staves.minClearance`; boxes would give a larger gap | R-40 to R-43, INV-035-03 | verified, L2 |
| T-035-02 Spacers and overrides: above, below, fixed (several in one gap), staff distance override, engraving rule on `extraAbove`; fixed spacer overlap gives W-035-04 | R-41, R-42, W-035-04 | verified |
| T-035-03 Cross-staff: gaps D₀ − 2 … D₀ + 6 sp; D ≥ D_min; the beam clears a ledger-line chord and a dynamic of either staff (R-42 (6)); κ = ½ vertices equal round(exact) once; the gap gets no justification stretch | R-41, R-44, R-91 | verified (with T-033-11) |
| T-035-04 Hiding: each clause of R-50 (rests only; dynamic; slur passing; cross-staff note; clef change; cue notes); first system; instrument unit; all-empty system keeps one staff; brackets, names and joins recomputed; condensed tacet staff | R-50 to R-54, INV-035-06 | verified |
| T-035-05 Furniture: long and short names, centring on grand staves, bracket, sub-bracket and brace columns for both `bracePosition` values, single-staff bracket, system barline, joined barlines by group and over hidden staves, unjoined vocal staves, bar numbers for each `barNumbers.show`; anchors re-resolved after stretch | R-30 to R-37, R-47 | verified; owner-reviewed on the M06 PDFs |
| T-035-06 Available width: property test over random layouts: A(i) depends only on flow and start class; equals T − I(c); names of hidden staves and condensing labels included; unequal two-sided widths give the narrower and W-035-06 | R-20 to R-23, INV-035-04 | L3 property |
| T-035-07 Bounds contain exact: random documents (hidden staves, spacers, cross-staff, between-staff dynamics, condensing on, bar numbers and multi-line and grand-staff names from M06, M07 markings once available): INV-035-01 on every system and S6 round | R-60, R-61 | L3 property |
| T-035-08 Page breaking equals the exact-height decision and the incremental re-join equals fresh (with T-032-09), including an edit that changes only the first system of a page (its height bound, or its rest_start with the turn rule on), which must change the previous page's end when it should, and edits in two separate places; stored page breaks, flows on new pages, frames kept with their systems | R-80 to R-86, INV-035-02 | L3 |
| T-035-09 Page turns: synthetic parts with rests at known places: largest good candidate chosen; keep-together outranks turns; no good turn gives W-035-03 naming the bars; a note tied across the boundary is never a good turn; cue notes count as rest; a tempo change before the system changes the times; one-sided and two-sided boundaries for each `firstPageSide` (a two-page part with `left` has no turn); `turnRule` scopes | R-82, R-83, R-102 | verified |
| T-035-10 Justification: integer water-filling and weighted phase; caps; remainder top-first; `auto` last-page rule; stretch part re-emits only the systems whose stretch changed | R-90 to R-92, INV-035-05 | verified, L3 |
| T-035-11 EQ-07 and EQ-18 on the corpus | QT-035-01, QT-035-02 | measured, G3/G3a |
| T-035-12 Frames and furniture: templates first/odd/even; header and footer offsets; empty-field line collapse; page numbers from `pages.firstNumber`; sides for each `pages.firstPageSide` value, margins and templates following the side; tokens from environment inputs only | R-70 to R-75 | verified |
| T-035-13 Page geometry: every named size and orientation converts once; music area by integer arithmetic; page size in quanta within ½ q of SPEC-051's MediaBox; Page Setup refusal | R-10 to R-13 | verified (with SPEC-051 G9) |
| T-035-14 Placement order and offsets; page of a flow start | R-113, R-120, R-121 | verified, G3 |
| T-035-15 Big band check, with Appendix B's values until SPEC-081 sets the house style: the budget of B.2 measured per page (a, b, contour growth per gap) on BB-18×200 and BB-DENSE | QT-035-04 | measured; owner (M06 PDFs, M15 template) |
| T-035-16 Linked-passage markers: a link edit invalidates no S5, S5b or S7 unit; markers absent from skylines | R-111 | L3 |
| T-035-17 Performance | PT-035-01 to PT-035-05 | SPEC-900 harness |

## 10. Open questions

### 10.1 Questions for the owner `[owner]`
- **Q-035-01 Hiding empty staves.** In full scores, should staves with nothing to play be left out of a system? Proposed: **off** in the big-band house style (your design shows all 18 staves on one system per page); **on after the first system** in orchestral, concert-band and choral house styles; a piano's two staves hide together; the first system of each movement always shows everyone. You can change it per score, per layout and per staff.
- **Q-035-02 Filling pages.** Proposed: every page is filled to the bottom margin by spreading the extra room evenly between systems, then (within limits) between sections, never between a piano's two staves; the last page of a movement is filled only if it is at least three-quarters full. Agree?
- **Q-035-03 Page turns in parts.** Proposed: on by default in parts: at a page turn Jubelle may move up to two systems to the next page so that the turn falls where the player has at least about **2 seconds** of rest (counted at the written tempo), never leaving the page less than half full; otherwise it warns. Your own page and system breaks always win, and the Page turns tool remains for re-arranging lines. Is 2 seconds right, and should this apply to the conductor's score too (proposed: no)?
- **Q-035-04 System dividers.** In full scores with two or more systems on a page, should the two slanted marks at the left margin separate the systems? Proposed: yes, when both systems have at least 8 staves.
- **Q-035-05 Two-page parts** *(added 0.2, review R23)*. In parts printed on both sides, page 1 is normally a right-hand page, so the first page turn comes after page 1, even in a two-page part. Should parts be able to start on a left-hand page, so that pages 1 and 2 face each other and a two-page part needs no turn at all? Proposed: keep the usual book layout (page 1 on the right, as the current Jubelle's Page turns tool assumes) as the default, with a per-layout choice "start on a left-hand page". Would you rather have left-hand starts as the default for parts?

### 10.2 Items to confirm `[confirm]`
| ID | Item | Where settled |
|---|---|---|
| C-035-01 | Literature citations from memory (Gould Part III chapter titles; Ross, Read, Powell sections) and the practices attributed to them (R-33 bracket order, R-34, R-35 vocal barlines, R-36 bar numbers, R-37 dividers, R-45 stacking, R-51 keyboard unit, R-52, R-90 justification) | next review with the books |
| C-035-02 | An S1 upper bound of the cross-staff demand D_min (R-60 item 2) | SPEC-033 |
| C-035-03 | S1 intrinsic heights of every M07 item kind, and S6 never placing an item beyond the stacked extent (R-60) | SPEC-036 to SPEC-039, SPEC-041, SPEC-038 |
| C-035-04 | A frame placed before a mid-flow bar is a forced system boundary for S3 (R-70); the meaning of the stored "frame break" kind (M R-116), treated here as no page effect — *closed (0.4): SPEC-001 v0.5 R-116 states that meaning, and SPEC-034-R-55 the boundary* | — (closed) |
| C-035-05 | EQ-18 amendment for stored page breaks and R-83's soft ends (both clauses, §5.14); SPEC-030-R-02 and SPEC-040 tables to name SPEC-034 for courtesy items; registry row for `pages.firstPageSide` — *applied in SPEC-030 v0.3 (EQ-18, R-02, §5.9 note) and SPEC-040 v0.3 (§1.2) (R24)* | — (closed) |
| C-035-06 | SPEC-032-R-10 amended with the S5b unit and S7's reads; R-43 (bounds from S0–S2), R-43a (restart and re-join by R-85), R-33 (tempo in force as a prefix value), §8 (S5b row) — *applied in SPEC-032 v0.3 (R24); the BB figure of the S5b row is `[confirm]` C-032-13* | — (closed) |
| C-035-07 | All default values of Appendix A, PT-035-03 and PT-035-05, calibrated at M06 on the corpus and the owner's PDFs | M06 |
| C-035-08 | B4 size (ISO or JIS) for the "9×12 → B4" equivalent (R-10); custom size range | SPEC-081, owner's templates |
| C-035-09 | System items move from a hidden system-item staff to the nearest shown staff (R-53); stacking order rows (R-45); bar-number offsets (R-36) | SPEC-037, SPEC-039 |
| C-035-10 | Hiding of a condensed tacet staff (R-54) | SPEC-082 |
| C-035-11 | Tempo source for turn times (notated tempo, not recorded tempo) (R-82) | SPEC-060s |
| C-035-12 | Continuous view: no hidden staves; long names at flow start only (R-51, R-112) | SPEC-091 |
| C-035-13 | Default content of headers and footers; template for later flows starting on new pages (R-73, R-74); part defaults (R-101) | SPEC-081 |
| C-035-14 | *(0.2, R23)* Appendix B's big-band values and budget estimates (a, b, contour growth, title band ≤ 12 sp; 0.5 sp clearance readable), and whether 5.5 mm is the owner's staff size (his own charts decide, FB §A) | SPEC-081, M06 owner PDFs |
| C-035-15 | *(0.2, R23)* SPEC-900 A.6: reference styles to name their staff distances; ORCH-40's 5 mm staff cannot fit 40 staves on 11×17 with acceptable floors (4 mm fits) — *distances named in SPEC-900 v0.6 A.6 (R24); the staff height is SPEC-900 C-20* | SPEC-900 (C-20) |

### 10.3 Proposed changes to SPEC-001 (for the owner)
SPEC-001 v0.4 is approved (OD-901). **None is required.** Optional, not needed for M06: *(0.4, A-XREF-3: both were approved (OD-911) and are applied in SPEC-001 v0.5, Approved (owner), OD-912: P-035-01 as the system visibility override with a staff visibility range, M R-120, read by R-51; P-035-02 as the `auto` frame height, M R-124, read by R-72.)*
- **P-035-01** A per-system staff visibility override in a layout, anchored to a bar ID ("show (or hide) this staff in the system containing bar B"), so that a single system can differ from the hide-empty rule without changing the staff's setting for the whole layout.
- **P-035-02** An `auto` value for a frame's height (fit the content), so that title frames need not be sized by hand.

### 10.4 Uncertainties stated plainly
- Defaults in Appendix A are proposals from general practice, not measurements; the literature figures were cited from memory. *(0.2, R23)* The staff-distance defaults were lowered after the arithmetic of §8's note; whether the densest big-band tutti fits at 5.5 mm (Appendix B) is an estimate until BB-DENSE is measured.
- Whether greedy page filling with a two-system look-back gives page turns good enough for the owner's parts is unknown until M08; SPEC-085's tool is the remedy where it does not.
- How tight the stacked-extent bounds are once M07 markings exist depends on SPEC-036 to SPEC-039; PT-035-03 will show it. Correctness does not depend on tightness.

## 11. Change log
| Version | Date | Change |
|---|---|---|
| 0.1 | 10 Dec 2026 | First draft (session `2026-12-10-A-SPEC-035-vertical-page-layout`). Status **Draft**. |
| 0.2 | 10 Dec 2026 | Review R23 (fresh agent, not the author; `reviews/SPEC-035-review-R23.md`): 0 Blocker, 6 Major, 12 Minor. **Majors applied:** M1 room for items between two staves (new R-42 (6); R-40, R-45 note, R-60 item 2, INV-035-03, T-035-01, T-035-03); M2 incremental restart at the page that read a changed system as look-ahead, re-join only after every changed item (R-85, T-035-08); M3 height bounds include M06's bar numbers and names (R-60 item 2, T-035-07); M4 general staff-distance defaults lowered (`withinGroup` 4.5, `betweenGroups` 6.0 sp) so that reference ensembles fit, big-band arithmetic rewritten, new informative Appendix B with a big-band house-style proposal and budget (§8 note, QT-035-04, T-035-15, C-035-14, C-035-15); M5 new `pages.firstPageSide`, sides drive margins, templates and turns (R-75, §4, R-85, Q-035-05, T-035-09, T-035-12); M6 turn summary: held and tied notes sound, cue notes don't, start tempo as a prefix value; S5b declaration completed (R-03, R-82, T-035-09). **Minors applied:** m1 (PT-035-02, PT-035-04), m2 (R-21, R-31), m3 (R-23), m5 (R-35), m6 (R-36), m7 (R-37), m8 (EQ-18 amendment, §5.14), m9 (R-45 note). Cross-document needs listed in the review §6 and C-035-05, C-035-06. One owner question added (Q-035-05); no owner decision assumed. Requirement numbering unchanged. Status set to **Reviewed (agent)**. |
| 0.3 | 10 Dec 2026 | Review R24, combined engraving consistency pass (fresh agent; `reviews/CONSISTENCY-review-R24.md`): R-70's frame boundary now stated in SPEC-034-R-55 (C-035-04 first part); §5.14 and C-035-05, C-035-06, C-035-15 marked applied in SPEC-030, SPEC-032, SPEC-040 and SPEC-900. No requirement text changed otherwise; status stays **Reviewed (agent)**. |
| 0.4 | 12 Dec 2026 | Consistency revision, session A-XREF-3 (fresh agent; OD-912). Follow-ups from review R25 of SPEC-001 v0.5 (§4), nothing else: R-51: effective visibility uses M R-120's four levels (system override, staff visibility range, per-staff visibility, `staves.hideEmpty`) with SPEC-001 Q-28's answers (override above range; a range applies only to systems wholly inside it; latest-bar override wins); R-70 and C-035-04: frame-break meaning settled by M R-116, closed; R-72: a frame of `auto` height takes its content's height (M R-124, Q-32); §10.3: P-035-01 and P-035-02 marked applied; header: depends on SPEC-001 v0.5. Consistency with SPEC-001 v0.5 (OD-912); confined to cross-reference items, status unchanged. |

## Appendix A. Settings (registry descriptors in short form)
Units and stored forms per S-030-R-31; `ref` = reference scale (S-030-R-41 item 12); "L" = layout-held (S-030-R-47). All defaults `[confirm]` C-035-07 unless owner-decided.

| Setting | Type | Default | Range | Meaning | Stage |
|---|---|---|---|---|---|
| `staves.distance.withinInstrument` | length.sp ref | 5.000 | 0–40 | Gap between staves of one instrument; also D₀ for cross-staff | S4, S5 |
| `staves.distance.withinGroup` | length.sp ref | 4.500 (0.1: 6.000; R23 M4) | 0–40 | Gap within a bracketed or braced group | S5 |
| `staves.distance.betweenGroups` | length.sp ref | 6.000 (0.1: 7.500; R23 M4) | 0–40 | Gap between groups | S5 |
| `staves.distance.extraAbove` | length.sp ref, rule-targetable | 0.000 | 0–20 | Extra gap above a group's first staff (big band: above the rhythm section) | S5 |
| `staves.minClearance` | length.sp ref | 0.750 | 0–4 | Ink-to-ink clearance between staves | S5 |
| `staves.horizontalClearance` | length.sp ref | 0.250 | 0–2 | Widening of skylines in x | S5 |
| `staves.maxJustify` | ratio | 1.500 | 1.000–3.000 | Largest justified gap ÷ natural gap (EQ-18) | S7 |
| `staves.justifyWeight.withinInstrument`, `.withinGroup`, `.betweenGroups` | int | 0, 1, 2 | 0–10 | Share of justification per relation | S7 |
| `staves.hideEmpty` (SPEC-030) | enum `never`, `afterFirstSystem` | `never` (Q-035-01) | — | Hide empty staves | S5 |
| `staves.hideEmptyUnit` | enum `instrument`, `staff` | `instrument` | — | Hide an instrument's staves together | S5 |
| `systems.distance` | length.sp ref | 10.000 | 0–40 | Minimum gap between systems (line to line) | S7 |
| `systems.minClearance` | length.sp ref | 1.000 | 0–8 | Ink-to-ink clearance between systems | S7 |
| `systems.maxDistance` | length.sp ref | 20.000 | 0–80 | Largest system gap after justification | S7 |
| `systems.firstIndent` | length.sp ref | 0.000 | 0–40 | Extra indent of a flow's first system | S3 input |
| `systems.dividers` | enum `none`, `auto`, `always` | `auto` (Q-035-04) | — | System dividers | S7 |
| `systems.dividerMinStaves` | int | 8 | 2–64 | Staves per system for `auto` dividers | S7 |
| `pages.firstStaffDistance`, `pages.lastStaffDistance` | length.sp ref | 4.000, 4.000 | 0–20 | Least distance from the music area's top to the first staff line, and from the last staff line to its bottom | S7 |
| `pages.frameGap` | length.sp ref | 2.000 | 0–20 | Gap between frames and systems | S7 |
| `pages.headerOffset`, `pages.footerOffset` | length.mm | 6.000, 6.000 | 0–60 | Header top and footer bottom from the page edge | S7 |
| `pages.headerGap` | length.sp ref | 2.000 | 0–20 | Gap between header or footer ink and the music area | S7 |
| `pages.minPrinterMargin` | length.mm | 4.000 | 0–20 | Least distance of any ink from the page edge | S7 |
| `pages.justify` | enum `always`, `auto`, `never` | `auto` (Q-035-02) | — | Vertical justification | S7 |
| `pages.lastPageJustifyFill` | ratio | 0.750 | 0–1.000 | Fill above which a last page is justified | S7 |
| `pages.minFill` | ratio | 0.750 | 0–1.000 | EQ-18 measure only | test |
| `pages.backtrack` | int | 2 | 0–8 | Systems S7 may move to the next page for a better end | S7 |
| `pages.backtrackMinFill` | ratio | 0.500 | 0–1.000 | Least fill when moving systems | S7 |
| `pages.turnRule` | enum `off`, `parts`, `all` | `parts` (Q-035-03) | — | Where the page-turn preference applies | S7 |
| `pages.turnMinRest` | int (milliseconds) | 2000 (Q-035-03) | 0–20000 | Rest time that makes a good turn | S7 |
| `pages.newPageAtSectionStart` | bool | false | — | Section starts begin a page | S7 |
| `pages.firstNumber` (L) | int | 1 | 0–9999 | Displayed number of the first page | S7 |
| `pages.firstPageSide` (L) *(0.2, R23 M5)* | enum `byNumber`, `right`, `left` | `byNumber` (Q-035-05) | — | Side of the first page in a two-sided layout (R-75) | S7 |
| `instrumentNames.first`, `.later` (SPEC-030, L) | enum | `long`, `short` (parts: `none`, R-101) | — | Names per system class | S3, S4 |
| `instrumentNames.atSectionStart` | enum `long`, `short` | `short` | — | Names at section starts | S3, S4 |
| `instrumentNames.gap` | length.sp ref | 1.000 | 0–10 | Name to bracket columns | S3, S4 |
| `instrumentNames.align` | enum `right`, `centre` | `right` | — | Alignment in the name column | S4 |
| `barNumbers.show` (SPEC-030, L) | enum | `everySystem` | — | Bar numbers | S4 |
| `barNumbers.interval` | int | 5 | 2–100 | For `everyN` | S4 |
| `barNumbers.staves` | enum `top`, `systemItemStaves` | `top` | — | Where numbers appear | S4 |
| `brackets.bracketGap`, `brackets.braceGap` | length.sp ref | 0.250, 0.250 | 0–4 | Gaps of bracket and brace columns | S3, S4 |
| `brackets.subBracketHook` | length.sp ref | 0.750 | 0–4 | Hook length of sub-brackets | S3, S4 |
| `brackets.braceMaxWidth` (SPEC-030) | length.sp ref | 1.500 | 0.500–4.000 | Reserved brace width (R-22; S-030-R-22) | S3, E |
| `brackets.bracePosition` | enum `outside`, `inside` | `outside` | — | Brace outside or inside enclosing brackets | S4 |
| `brackets.singleStaff` | bool | true | — | Bracket a group with one shown staff | S4 |
| `brackets.systemBarlineSingleStaff` | bool | false | — | System barline on one-staff systems | S4 |

## Appendix B. Big-band score: proposed house-style values and page budget (informative)
*Added in 0.2 (review R23 M4). Informative: the big-band house style is SPEC-081's (FB §X); these values are a starting point for it and the values T-035-15 uses until it exists. All `[confirm]` C-035-14 on BB-DENSE and the owner's PDFs (EQ-15).*

### B.1 Values
| Setting | Value | Reason |
|---|---|---|
| Page, orientation | 11 × 17 in, landscape | owner design T1 (FB §X) |
| `staff.height` | 5.5 mm | SPEC-900 A.6 benchmark value; the owner's own charts decide (FB §A) |
| Margins top / bottom; inner / outer | 10 mm / 10 mm; 12.7 mm / 12.7 mm | height is the constraint, width is not |
| `staves.distance.withinGroup` | 4.5 sp | "tighter within sections" (FB §X); contours widen where shouts or dynamics need it |
| `staves.distance.withinInstrument` (piano) | 5.0 sp | dynamics between the hands (R-42 (6)) |
| `staves.distance.betweenGroups` | 6.0 sp | "wider between sections" (FB §X) |
| `staves.distance.extraAbove`, rule for the rhythm-section group | 2.0 sp | "extra room above the rhythm section"; chord symbols above the piano (FB §X, APP-119) |
| `staves.minClearance` | 0.5 sp (0.69 mm) | dense charts; readability checked by the owner |
| `pages.firstStaffDistance`, `pages.lastStaffDistance` | 3.0 sp, 3.0 sp | the top is set in practice by the rehearsal, tempo and style marks above the saxes |
| `staves.hideEmpty` | `never` | all 18 staves on every system (Q-035-01) |
| Title frame on page 1 | at most 12 sp (16.5 mm): title, composer and arranger in one band | page 1 must hold all 18 staves too |

### B.2 Budget (in reference sp; a and b and contour growth are estimates)
| Item | Pages after the first | Page 1 |
|---|---|---|
| Music area H_m (259.4 mm ÷ 1.375 mm) | 188.7 | 188.7 |
| 18 staves × 4 sp | 72.0 | 72.0 |
| 13 gaps within sections × 4.5 | 58.5 | 58.5 |
| 1 piano gap × 5.0 | 5.0 | 5.0 |
| 3 gaps between sections × 6.0 | 18.0 | 18.0 |
| Extra above the rhythm section | 2.0 | 2.0 |
| Top: max(3.0, a ≈ 6) | 6.0 | 6.0 |
| Bottom: max(3.0, b ≈ 3) | 3.0 | 3.0 |
| Title frame + `pages.frameGap` | — | 12.0 + 2.0 |
| **Floors total** | **164.5** | **178.5** |
| **Room left for contour growth** | **24.2 (33 mm)** | **10.2 (14 mm)** |

The densest tutti (lead trumpet four ledger lines above the staff over the baritone's dynamics, trumpets 2–4 high, sax soli, trombones high, guitar chord symbols over the piano's left hand) is estimated at 20–24 sp of growth with 0.75 sp clearance, less with skylines (the worst ink of two neighbouring staves seldom shares a column) and with 0.5 sp clearance. The proposal therefore fits with acceptable clearances except perhaps on the most extreme page, which W-035-01 reports. If BB-DENSE overflows, a 5.0 mm staff adds about 19 sp; that is a change of look for the owner to judge. With SPEC-900 A.6's 12.7 mm margins the room left is 20.2 sp (later pages) and 6.2 sp (page 1).
