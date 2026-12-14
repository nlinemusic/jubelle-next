# SPEC-030: Engraving overview and style model

| Field | Value |
|---|---|
| ID | SPEC-030 |
| Title | Engraving overview and style model: the engraving pipeline at overview level (stages, inputs, outputs, owners), the layout result and stable item identity, units at the engraving boundary, the style model (typed settings, registry, defaults, ranges), the resolver and its precedence chain, engraving rules as scoped setting values, versioning of defaults and of engraving behaviour, house styles, presets and style files, collision and placement policy, measurable engraving quality goals, and the interfaces with SPEC-031, SPEC-050, SPEC-002 and SPEC-900 |
| Status | **Reviewed (agent)** |
| Version | 0.4 |
| Date | 12 Dec 2026 (0.3: 10 Dec 2026) |
| Authoring session | `sessions/2026-12-09-A-SPEC-030-engraving-overview-style.prompt.md`, fresh specification agent, environment ENV-A |
| Reviewers | R18 (`reviews/SPEC-030-review-R18.md`): 0 Blocker, 10 Major (all applied), 18 Minor; R24 combined engraving consistency pass (`reviews/CONSISTENCY-review-R24.md`) |
| Roadmap | order 17; needed by milestone **M06** (ROADMAP §M06 "Engraving core": "the style model, and the settings resolver with source levels") |
| Depends on | SPEC-001 **v0.5, Approved (owner)** (OD-912; *0.4*: was v0.4, OD-901); SPEC-002, SPEC-010, SPEC-012, SPEC-013, SPEC-020, SPEC-021, SPEC-023, SPEC-031, SPEC-050, SPEC-051, SPEC-141, SPEC-900, SPEC-901, SPEC-906 (Reviewed (agent) or as stated in their headers); ARCHITECTURE (ARCH) §5.5, §5.6; BENCHMARKS-AND-TESTING (BENCH-T) §3.3 |
| Feeds | SPEC-032 (pipeline, caching, incremental layout), SPEC-040 (spelling, courtesy accidentals), SPEC-033 (notes, chords, accidentals, rhythm shaping), SPEC-034 (horizontal spacing, line breaking), SPEC-035 (vertical and page layout); later SPEC-036 to SPEC-039, SPEC-041, SPEC-080 to SPEC-085, SPEC-091, SPEC-094, SPEC-099, SPEC-143 |
| Inventory items covered | **Primary (frame and contract):** ENG-002, ENG-021, ENG-022 (policy level), ENG-041, ENG-045, ENG-047, ENG-051 (policy), ENG-052, ENG-053, ENG-054 (data), ENG-057 (as settings), ENG-078 (as a setting), ENG-112 (frame), APP-143 (value source), BUG-002 (contract side). **Data and format frame only** (content in the named specs): ENG-023, ENG-042 to ENG-044 (SPEC-038), ENG-082 (SPEC-081), ENG-024 (SPEC-034). **Quality goals stated here, checked by the detailed specs:** ENG-083, ENG-084, ENG-085 (display part), ENG-086 to ENG-093 (as goals; placement in SPEC-037, parts in SPEC-084), ENG-101 (owner review). **Interfaces only:** ENG-003, ENG-004, ENG-006 to ENG-010, ENG-025 to ENG-030, ENG-046, ENG-048 to ENG-050, ENG-055, ENG-056, ENG-109, ENG-005, ENG-036 (flows start systems), APP-050 (shared overlap definition), APP-151, APP-152, CND-009, CND-062, NOT-084 (local meters in the pipeline). Section-level coverage is in §1.3. |

## 0. Summary for the owner (plain language)

This document is the **frame for everything about how Jubelle Next engraves music**. The detailed rules (how far apart notes go, where beams sit, how systems and pages are filled) are in later documents; this one fixes the vocabulary and the agreements they all share, so that they fit together and can be tested.

The main choices, and why:
1. **Engraving happens in a fixed order of steps**, like a copyist working: decide the notation (spelling, accidentals, beams, stems), draw the symbols, space each bar, choose the systems, finish each system, stack the staves, avoid collisions, fill the pages. Each step has one owner document and a defined input and output, so each can be tested on its own and only the affected bars are redone after an edit (§5.1).
2. **Every engraving setting has a name, a type, a unit, a default and an allowed range** (for example "stem length, in staff spaces, default 3.5, between 2 and 6"). There is one list of them, and nothing in the engine may use a number that is not on that list or derived from it (§5.4).
3. **For every value, Jubelle can tell you where it came from**: your adjustment to this item, a setting on the item, this layout (for example the trumpet part), an engraving rule (for example "brass: dynamics below"), the score's style, the music font's own design, or Jubelle's built-in default (§5.5). This is the "Where does this value come from?" display you asked for in the Properties panel. The order is the one in the score model you approved (a part's own setting beats an engraving rule; the panel shows you when a rule is being overridden) (§5.5).
4. **Your old scores don't change look by themselves.** A score keeps every style value it was saved with, so improving a default in a later version changes only new scores. Genuine engraving improvements are introduced as settings that old scores keep switched off, unless you decide otherwise (Q-030-02, §5.7).
5. **House styles and engraving presets are copied into the score when you apply them**, with a note of which one and which version, so a score never depends on a preset file that might later change or go missing (§5.8).
6. **"Professional-grade" is made measurable** (§5.11): symbols drawn exactly at their font's proportions (the "squished symbols" guard), no unintended collisions, notes that sound together lined up exactly, spacing that follows duration, systems neither crammed nor stretched beyond stated limits, the same result on Windows and Mac, and the same result whether laid out from scratch or after many edits. Your own judgement of printed PDFs remains the final test and cannot be overruled by any measurement.
7. **Collisions follow the priority order you approved on 15 Nov** (notes, then articulations, then slurs and ties, then dynamics and hairpins, then lyrics, then text, then rehearsal marks and tempo); anything you placed by hand never moves and becomes an obstacle for the rest (§5.10).

Questions for you are in §10.1 (marked `[owner]`; Q-030-01 was withdrawn in review). Proposed changes to the approved score model (SPEC-001) are listed separately in §10.3; none is required for M06.

---

## 1. Scope and non-goals

### 1.1 Scope
1. The engraving pipeline at overview level: stages, what each consumes and produces, what is derived and what is stored, and which specification owns each stage (§5.1).
2. The **layout result** and the identity of laid-out items: the part-role registry, the z-band table, the system geometry record (§5.2).
3. Units and numbers at the engraving boundary, consistent with SPEC-031 and SPEC-050 (§5.3).
4. The **style model**: the settings registry, setting descriptors, value types and units, defaults and ranges, the core catalogue needed by M06 (§5.4, §5.9).
5. The **resolver**: the precedence chain, source levels, "where does this value come from?", engraving rules as scoped values (§5.5, §5.6).
6. Versioning of defaults and of engraving behaviour (§5.7).
7. House styles, engraving presets and style files as data (§5.8).
8. Collision and placement policy at overview level (§5.10).
9. Measurable engraving quality goals (§5.11).
10. Runtime interfaces with SPEC-002 and SPEC-900 (§5.12).
11. Answers to, or assignment of, the cross-specification `[confirm]` items addressed to "SPEC-030" or "SPEC-03x" (§5.13).

### 1.2 Non-goals (and where they go)
| Topic | Where |
|---|---|
| Stage algorithms: spelling and courtesy rules; beaming, stems, accidental stacking; spacing and breaking; vertical and page layout | SPEC-040, SPEC-033, SPEC-034, SPEC-035 |
| Caching, invalidation regions, scheduling of layout jobs, the layout quantum's final value | SPEC-032 (this spec adopts 1/1024 staff space provisionally, as ARCH-R-26 and SPEC-050-R-01 do) |
| Curves and spanners, markings and text placement, the joint layout algorithm (priority moves, magnetic rows), lyrics and chord symbols, tablature and percussion | SPEC-036, SPEC-037, SPEC-038, SPEC-039, SPEC-041 |
| Layouts and parts, house-style content, page formats and frames, Apply Part Layout, page turns | SPEC-080, SPEC-081, SPEC-084, SPEC-085 |
| Condensing classification and its presentation | SPEC-082, SPEC-083 |
| Fonts, glyph lookup, metrics, text shaping | SPEC-031 |
| Display list, rendering, hit testing | SPEC-050, SPEC-051 |
| The Style dialog, Properties panel, preset manager (interface) | SPEC-094, SPEC-105 |
| The content of bundled templates and house styles | SPEC-099, SPEC-081 |
| Stored data of the score (style dictionary, rules, overrides, breaks) | SPEC-001 (approved; this spec only uses it, §10.3 lists proposals) |

### 1.3 Inventory coverage by section
| Section | Items |
|---|---|
| §5.1 Pipeline | ENG-002, ENG-041, APP-152 (frame), NOT-084 (local meters pass through S0–S2) |
| §5.2 Layout result, identity | ENG-010, ENG-052 (derived-item addressing), ENG-112 (dump keys) |
| §5.3 Units | ENG-001, BUG-002 |
| §5.4–§5.6 Style model, resolver, rules | ENG-022, ENG-042, ENG-043, ENG-045, ENG-054, ENG-057, ENG-078, APP-143 |
| §5.7 Versioning | ENG-053, ENG-051 (no silent change) |
| §5.8 House styles, presets | ENG-023, ENG-044, ENG-082 (data frame) |
| §5.10 Collision and placement | ENG-005, ENG-022, ENG-046 to ENG-052, ENG-055, ENG-056 (policy level) |
| §5.11 Quality goals | ENG-021, ENG-083 to ENG-101 (as goals), ENG-109, BUG-002 |
| §5.12 Runtime | APP-151, APP-152, CND-009, CND-062 |

## 2. Inputs used
**Owner's requirements and decisions:**
- `inputs/user/2026-11-14 Requirements (authoritative).md` §2 "Custom engraving controls" (note and measure spacing, positioning, collision avoidance, custom rules, "Save and reuse engraving presets"), "Automatic courtesy accidentals"; §1 ("Reduce unnecessary engraving recalculations").
- `inputs/user/2026-12-01 Jubelle Next - Begin the Independent Development Process.md`, "Engraving and layout" list.
- `inputs/user/2026-12-01 Owner messages (verbatim).md`, 17:31 (symbols "all squished"; jazz band template formatting).
- `DECISIONS.md` Part 3 (OD-901: SPEC-001 v0.4 approved), DN-07 (default music font), DN-17 (ROADMAP §8 items 2 and 14), DN-20 (line breaking, **open**).
**Screened inputs:** `inputs/screened/feature-brief.md` (FB) §A, §B, §F, §K, §N, §S (Engraving Standards Audit), §W (magnetic layout, steadiness), §X (house styles, Big Band design T1, fonts), §AA (joint layout system G3, approved 15 Nov), §AD; `inputs/screened/condensing-requirements.md` (CR) "Layout interaction", "Test obligations".
**Repository:** SPEC-001 v0.4 (§5.13, §5.15.6, §5.15.11, §9, R-213, Q-16, Q-21); SPEC-002 §5.2.2, §5.4, §5.11; SPEC-010-R-28, R-29, R-40; SPEC-012-R-53, R-67, R-73, R-109, C-12-07; SPEC-013 C-13-09; SPEC-021-R-043, R-196, C-21-12; SPEC-031 §5.6.2, §5.9, §5.13, §5.17, §5.18, §10.2, §11; SPEC-050 §5.1, §5.4 to §5.7, §5.10.5, C-050-03; SPEC-051-R-104, C-051-12; SPEC-141 (ENG-055); SPEC-900 §5.5, §5.7, Appendix A.6; SPEC-901 §5.9 to §5.11, §5.18; ARCH §3, §5.5, §5.6, §5.7, Q16, Q18; BENCH-T §3.3; FEATURE_INVENTORY (ENG, APP, CND items cited); ROADMAP §M06, §M07, §3, §8; reviews R1 (m21, Q-16), R14 (§3, M2, M5, M9).
**Public literature** (facts and practices restated in our own words; cited by title; no text copied): Elaine Gould, *Behind Bars: The Definitive Guide to Music Notation* (Faber Music, 2011); Ted Ross, *The Art of Music Engraving and Processing* (1970); Gardner Read, *Music Notation: A Manual of Modern Practice* (2nd ed., 1969); Steven Powell, *Music Engraving Today* (2002); Helene Wanske, *Musiknotation: Von der Syntax des Notenstichs zum EDV-gesteuerten Notensatz* (1988); Music Publishers Association, *Standard Music Notation Practice* (as cited by FB §S); John S. Gourlay, "Spacing a Line of Music" (Ohio State University technical report, 1987); W. Hegazy and J. Gourlay, "Optimal line breaking in music" (1987); D. E. Knuth and M. F. Plass, "Breaking Paragraphs into Lines" (*Software: Practice and Experience*, 1981). **Standard:** SMuFL 1.4 (engraving defaults, glyph registration, brace glyphs), through SPEC-031.
**No web pages were fetched** for draft 0.1. Review R18 fetched SMuFL 1.3's "Staff brackets and dividers" table (`https://www.w3.org/2019/03/smufl13/tables/staff-brackets-and-dividers.html`) for R-22. Values cited from the literature from memory are marked `[confirm]` where a number matters.

## 3. Design principles (the reasoning)
- **DP1. One owner per decision.** Each engraving decision (a beam slope, a system break, a staff distance) is made in exactly one stage, owned by exactly one specification. Later stages may read it, never remake it. *Reason:* two places deciding the same thing is how layouts oscillate and how incremental and from-scratch layout drift apart (ARCH-R-24, ARCH-R-27).
- **DP2. Layout is a function.** The layout of a layout (score, part) is a pure function of (snapshot, layout ID, resolved style, font set, engine version). Nothing else: no edit history, view, zoom, platform, thread count or time (ARCH P4, SPEC-002-R-115, R-116). *Reason:* this single property makes goldens, cross-platform identity, "laying out twice changes nothing" (ENG-051) and incremental = from-scratch testable.
- **DP3. No unnamed numbers.** Every engraving quantity that a musician might want to change, or that a stage compares against, is a **style setting** in one registry, with units and a documented meaning. Constants inside algorithms are allowed only for things no engraver would tune (e.g. iteration bounds), and they are listed in the owning spec. *Reason:* the owner asked for "more detailed control" (REQ §2); a number hidden in code can neither be controlled nor tested.
- **DP4. Values are stored where the user put them, and resolved in one place.** One resolver, one precedence chain, one "source level" answer for every value (ARCH §5.5; SPEC-001-R-115, R-137 pattern; APP-143).
- **DP5. Copy, don't link, at application time.** House styles and presets are copied into the score with provenance (SPEC-001-R-146). *Reason:* a score must look the same on another machine and in ten years, without the preset file.
- **DP6. Old scores keep their look** unless the user changes something (SPEC-010-R-28, R-40; FB §AA "existing scores look the same").
- **DP7. Exact until one rounding.** Settings are exact decimals; geometry becomes integer quanta at one defined point per value (SPEC-031-R-100, SPEC-002-R-119).
- **DP8. Conservative approximations, exact verdicts.** Placement may use cheap outlines (boxes, envelopes) only if they never under-cover ink; the verdict "these overlap" is always made on exact outlines by one shared checker (FB §AA "using exact outlines"; "the same overlap definition is used by Proofread").

## 4. Concepts and definitions
| Term | Meaning |
|---|---|
| **Staff space (sp)** | The distance between adjacent lines of a five-line staff of the size being drawn (SPEC-031 §4). |
| **Reference staff space** | The staff space of the layout's default staff size (layout page setup, SPEC-001-R-112). Staves with a size factor `f` (SPEC-001-R-120) have staff space `f` × reference. |
| **Quantum (q)** | 1/1024 of the reference staff space: the unit of all layout geometry and of the display list (ARCH-R-26; SPEC-050-R-01; final value SPEC-032 `[confirm]`). |
| **Stage** | One step of the pipeline (S0 to S7, P and E; §5.1). |
| **Layout result** | The complete output of S0–S7 for one (layout, snapshot): decisions (G3a, SPEC-901-R-55), per-system geometry, shapes with positions, warnings. Derived; never saved (SPEC-001-R-187). |
| **Item** | One drawable piece of a laid-out element (a notehead, a stem, the second segment of a slur), identified by (source key, part role, ordinal) (SPEC-050-R-50, R-51). |
| **Part role** | The kind of piece an item is (notehead, stem, beam…). One registry for display-list roles and derived-key roles (§5.2). |
| **Style setting** | A named, typed engraving parameter with a descriptor in the settings registry (§5.4). |
| **Setting ID** | A stable dotted name, e.g. `stems.length`, `spacing.durationRatio`. Never reused or renamed. |
| **Resolved value** | The value a stage uses for (setting, element, staff, layout), with its **source level** (§5.5). |
| **Source level** | Where a resolved value came from: element override, element property, layout style, engraving rule (with rule ID), score style, music font, built-in default (§5.5). |
| **Engraving rule** | A scoped value of one style setting for one element kind (SPEC-001-R-145; §5.6). |
| **House style** | A named, versioned, partial style document (settings, text styles, rules, layout defaults for score and parts) for one ensemble type (ENG-082; content SPEC-081). |
| **Engraving preset** | A named, versioned set of engraving rules and style values (ENG-023, ENG-044; SPEC-001-R-146; content SPEC-038). |
| **Style file** | The exchange file for a house style, preset or the user's default style (§5.8). |
| **Engraving revision** | An integer in the engine identifying its engraving behaviour; changes when any D1 layout output can change (§5.7). |
| **Style schema version** | The version of the settings registry; changes when a setting is added (§5.7). |
| **Ink** | The filled area a printed item actually paints (glyph outline, stroked path, rectangle). |
| **Overlap** | Two items whose ink intersects with positive area, or whose distance is below the required clearance, and whose pair is not an intended contact (§5.10). |
| **Obstacle** | An item that automatic placement must avoid and may not move (§5.10). |

---

## 5. Normative requirements

Requirement IDs are `SPEC-030-R-nn`. "The detailed specifications" means SPEC-032 to SPEC-041 and SPEC-080 to SPEC-085. "M R-nnn" abbreviates SPEC-001-R-nnn.

### 5.1 The engraving pipeline (overview)
*Covers ENG-002, ENG-041, APP-152 (frame), NOT-084. Refines ARCH §5.6 (stage table) and §5.5 (`present`).*

**SPEC-030-R-01 Stages.** Engraving of one layout MUST run as the following stages, in this order. A stage MUST read only its declared inputs: the snapshot, the layout, the resolved style (§5.5), the font services (SPEC-031), and outputs of **earlier** stages. Where a row names several specifications, R-11 names the stage's lead and the order of their sub-steps.

| Stage | Owning spec(s) | Consumes | Produces (cache unit) | Milestone |
|---|---|---|---|---|
| **P** Present | **SPEC-030** (resolver, full-score layout); SPEC-080 (parts, custom layouts); SPEC-082 (condensing) | snapshot; layout (M R-112); style dictionary, rules, overrides (M §5.13, §5.15.6) | presentation model: flows and staves presented (before hiding empty staves), pitch mode (concert or transposed), the **resolved-style view** with per-stage style hashes (§5.5), the presented-item → model-ID map (per layout) | M06 (score), M08, M16 |
| **S0** Resolve | SPEC-034 (multi-bar rest grouping, R-11); SPEC-040 (written spelling in the layout's pitch mode, displayed and courtesy accidentals); SPEC-033 (beam groups, stem directions, rest positions in several voices, grace groups, tuplet display decisions) | P; stored overrides (beam modes M R-051, stem direction M R-048, rest position M R-049, accidental display M R-054, written spelling M R-055) | **resolved notation** per bar × staff (geometry-free, R-06) | M06 |
| **S1** Shape | SPEC-033 (M06 elements); SPEC-036 to SPEC-041 add their intrinsic shapes (M07) | S0; SPEC-031 metrics and outlines | **shapes** per bar × staff: items with outlines in local quanta, anchors, per-column left/right extents, rods (minimum distances) | M06 |
| **S2** Horizontal spacing | SPEC-034 | S1; spacing settings; per-bar width factors (M R-117) | per bar: onset columns across staves, springs (ideal widths from durations), rods, natural and minimum width, stretchability; system-start and system-end extras (R-06) | M06 |
| **S3** Line breaking | SPEC-034 (method: DN-20 `[owner]`); SPEC-035 supplies available width per system (page width, margins, indents for names and brackets) | S2; stored breaks, locks, keep-togethers, bars-per-system (M R-116, R-117); breaking settings | system membership per **break segment** (ARCH §5.6) | M06 |
| **S4** System finishing | SPEC-034 (justified x positions, multi-bar rests, courtesy clefs, keys and meters at system ends *(0.3, R24)*); SPEC-033 (final beams and stems, cross-staff beams, tuplets, tie endpoints); SPEC-035 (instrument names, brackets and braces, joined barlines, bar numbers); SPEC-036, 037, 039, 041 (M07) | S3; S1; S2 | per system: items at system-local positions; initial positions of markings in their default rows | M06 (M07 for markings) |
| **S5** Vertical layout | SPEC-035 | S4 | per system: staff positions from envelopes and minimum distances, hidden empty staves, system height; per-system geometry record (R-23) | M06 |
| **S6** Collision and magnetic layout | SPEC-038 | S4, S5 | final positions of class B and C items (§5.10) | M07 (identity function in M06) |
| **S7** Page layout | SPEC-035; SPEC-081 (frames, page templates); SPEC-085 (page-turn suggestions); SPEC-084 (part preparation) | S5, S6; frames, page setup, breaks | pages: system placement, vertical justification, page breaks, furniture | M06 (M08 additions) |
| **E** Emission | SPEC-050 (format and rules); SPEC-032 (place, cache key); **SPEC-030** (roles, z-bands, hints: §5.2) | finished S4–S7 results | display-list blocks (SPEC-050 §5.4) | M06 |
| **EA** Annotation emission | SPEC-050-R-42a; SPEC-141, SPEC-091 for content | published printed blocks; snapshot | annotation item lists | M06 onwards |

*Reasoning:* the order follows a copyist's work, as ARCH §5.6 explains: notation decisions before drawing, drawing before spacing, spacing before breaking, breaking before finishing (beam slopes and curves need final x positions), finishing before stacking (staff distances need the finished ink), stacking before collision handling (S6 needs the vertical space), and pages last. Separating S0 from S1 is what lets non-graphical consumers (export, proofreading, accessibility) use notation decisions without drawing anything (R-06).

**SPEC-030-R-02 One owner per decision.** Each decision in the table below MUST be made in the named stage only; later stages MAY read it and MUST NOT remake it (DP1).

| Decision | Stage |
|---|---|
| multi-bar rest grouping (which bars form one rest; geometry-free, from stored data) *(0.2, R18 M2)* | S0 (SPEC-034) |
| written spelling, accidental shown or not, courtesy and cautionary accidentals within a system | S0 (SPEC-040) |
| beam groups, stem direction, voice rest positions | S0 (SPEC-033) |
| accidental stacking order and columns, notehead side for seconds, dot positions | S1 (SPEC-033) |
| ideal and minimum widths, column alignment | S2 (SPEC-034) |
| system boundaries | S3 (SPEC-034) |
| x positions after justification; beam slope and **beamed** stem lengths (unbeamed stem lengths are S1, SPEC-033-R-23, because S2 needs flag extents; *0.3, R24, C-033-10*); multi-bar rest extents | S4 |
| restated accidentals and courtesy clefs, keys and meters that depend on a break | S4, by rules owned by SPEC-040 (accidentals) and SPEC-034 (visibility, widths and horizontal placement of clefs, keys and meters, SPEC-034-R-43, because S3 must cost them); SPEC-035 extends the staff lines under them (SPEC-035-R-30) *(0.3, R24: was "SPEC-035 (clefs, keys, meters)"; C-034-03, C-035-05)* |
| staff and system distances, hidden empty staves | S5 (SPEC-035) |
| moves of markings to avoid collisions; magnetic rows | S6 (SPEC-038) |
| page membership, vertical justification | S7 (SPEC-035) |
| paint order (z-band), part role, screen hints | E (by the tables of §5.2) |

**SPEC-030-R-03 Stage contract.** Each stage's specification MUST declare: (a) its **cache unit** (bar × staff, bar, break segment, system, page, block); (b) its inputs, including its **style footprint**: the set of setting IDs it reads (from the registry's descriptors, R-41 item 7); (c) its outputs; (d) its warnings. A stage MUST be a pure function of its declared inputs (DP2; SPEC-002-R-115, R-116) and its results MUST carry the snapshot revision they were computed from (SPEC-002-R-42). The cache key of a stage's result MUST include the hash of the resolved values of its style footprint in its scope (the **stage style hash**), so that changing a setting a stage does not read never invalidates that stage (ARCH-R-24 "relevant style hash"). The stage style hash MUST be computed over the **resolved** values, after `font` sentinels are resolved against the music font (SPEC-031-R-35) and lengths are converted to quanta (R-31), so that a font change that alters a value a stage reads changes that stage's hash, and one that does not leaves it unchanged (SPEC-032-R-25, R-28) *(0.3, R24, C-032-16)*.

**SPEC-030-R-04 No backward writes; bounded re-runs.** A stage MUST NOT change an earlier stage's output. Where a later stage needs a different earlier result (S6 needing more room between staves; condensing needing different system contents, CR "Layout interaction"), it MUST be done by re-running the earlier stage with an explicit additional input (e.g. an extra-clearance demand per staff gap), with a fixed maximum number of rounds, after which the last result is kept (ARCH-R-27, SPEC-002-R-124). The specification that owns the later stage MUST state the maximum (proposed: 2 rounds for S6 → S5 per system `[confirm]` SPEC-038; 3 passes for condensing, CR).

**SPEC-030-R-05 Derived, never stored.** Every output of P, S0–S7, E and EA is derived data (M R-187): it MUST NOT be written to the document or the file, and MUST NOT be authoritative for anything that is saved. Layout influences stored data only through **commands** the user starts (for example "Lock these bars into one system", "Make position manual", applying page-turn suggestions as breaks with origin `page-turn-tool`, M R-147), which are ordinary transactions (SPEC-021). The stored inputs the pipeline reads are exactly those M R-188 lists, plus style, rules and layout properties (M §5.13, §5.15.6).

**SPEC-030-R-06 S0 is geometry-free (the notation resolver).** S0 outputs MUST depend only on the snapshot, the layout's pitch mode and the resolved style, never on fonts, widths or breaks. Consequently no setting in S0's style footprint may be font-dependent (R-41 item 6); a descriptor that declares both MUST be rejected when the registry is built *(0.3, R24, C-032-16: checked against the S0 settings of SPEC-033, SPEC-034 and SPEC-040 Appendices A, none of which accepts `font`)*. S0 MUST be callable on its own, for a range of bars and staves, as the **notation resolver service**, by MusicXML export (SPEC-012-R-53, R-67, R-73, R-109), MIDI import and export (SPEC-013), proofreading and accessibility. Decisions that depend on breaks (an accidental restated on a tied note at the start of a new system, courtesy clefs, keys and meters at a system's end) MUST NOT be made in S0; S1/S2 MUST provide per bar the **system-start extra** (clef, key signature and restated accidentals as they would appear at a system start) and the **system-end extra** (courtesy key, meter, clef) as separate widths, so S3 can cost each candidate break exactly, and S4 places them. *Reasoning:* it keeps exporters out of the layout engine and keeps S0's cache valid across reflows.

**SPEC-030-R-07 Local meters.** S0–S2 MUST handle different time signatures per staff with a shared bar length (M polymeter scope, NOT-084); columns in S2 are formed from onsets in flow time, so simultaneous events align across staves whatever their meters. True polymeter (non-aligned barlines) is out of scope until the owner schedules it (OD-901, Q-02).

**SPEC-030-R-08 Flows.** Each flow MUST start a new system (ENG-036); break segments and S3's optimisation never span two flows. Whether a flow also starts a new page is a layout property (M R-112).

**SPEC-030-R-09 M06 subset.** At M06 the pipeline MUST be complete for the M06 element list (ROADMAP §M06: notes, rests, chords, accidentals, stems, flags, dots, beams including cross-staff, ties, nested tuplets, grace notes, clefs, keys, meters, barlines, multiple voices, multi-bar rests, bar numbers, instrument names, brackets and braces, hidden empty staves). S6 is the identity in M06. Elements of later milestones present in a document MUST still be laid out by a **placeholder rule** (drawn at a default position, never dropped) and listed once in the layout warnings ("Dynamics are drawn without collision avoidance in this build").

**SPEC-030-R-10 Layout always completes.** Layout MUST always produce a complete result for every bar, however unusual the input; it MUST NOT drop music. Situations the rules cannot satisfy (a bar wider than the available width; a system taller than the page; a collision that cannot be cleared) MUST be resolved by a documented fallback in the owning spec (compress below ideal down to minimum width, then overflow the margin; place the system alone on a page; keep the best position) and reported as a **layout warning** with its location, in plain language (ARCH P10). Layout warnings are D1 outputs listed in the layout result and readable by Proofread (APP-050).

**SPEC-030-R-11 Stage leads and sub-step order.** *(0.2, R18 M2.)* SPEC-032 owns the stage framework (scheduling, caching, invalidation) for every stage. Each stage MUST have one **lead** specification, which owns the stage's contract of R-03 (its cache unit; its style footprint as the union of its sub-steps'; its warnings; the lead **declares** the unit and SPEC-032-R-10's table follows the declaration, *0.3, R24*) and states the sub-steps the other named specifications contribute: P: SPEC-030 at M06, SPEC-080 from M08; S0 and S1: SPEC-033; S2, S3 and S4: SPEC-034; S5 and S7: SPEC-035; S6: SPEC-038; E: SPEC-032 (format SPEC-050). Sub-steps MUST run in this order, each reading only the outputs of earlier sub-steps and stages:
- **S0:** (1) multi-bar rest grouping (SPEC-034): which bars form one multi-bar rest, from rests, rehearsal marks, double bars, key, meter and tempo changes and stored breaks (ENG-093), so that S2 and S3 treat each such rest as one unbreakable unit; (2) written spelling, displayed and courtesy accidentals (SPEC-040); (3) beam groups, stem directions, rest positions in several voices, grace groups, tuplet display decisions, tie directions (SPEC-033), which need the written staff positions of (2).
- **S4:** (1) justified x positions, multi-bar rest extents and courtesy items at system ends (SPEC-034); (2) final stems and beams, cross-staff beams, tuplet brackets and numbers, tie endpoints (SPEC-033); (3) note-attached marks: articulations, ornaments, fingerings (SPEC-037); (4) ties and slurs, which enclose or avoid the marks of (3) by rule (SPEC-036; ENG-089); SPEC-036 MAY adjust the tie endpoints of (2) to enclose or avoid the marks of (3) (EQ-17); (5) system furniture: instrument names, brackets and braces, joined barlines, bar numbers (SPEC-035); (6) default rows of free items (SPEC-037, SPEC-039, SPEC-041).
A lead MAY change the order only by amending this requirement. *Reasoning:* stem directions depend on written staff positions; slurs must know where articulations sit to keep them inside or outside; tuplet brackets need final beams. Without one fixed order each contributing specification would assume it runs last.

### 5.2 The layout result and item identity
*Covers ENG-010, ENG-052, ENG-112; SPEC-001-R-213; SPEC-050-R-25, R-45, R-46, R-46a, R-51, R-53, R-92, R-106, R-106b, R-11a, R-121 (C-050-03); SPEC-031-R-76 (C-031-11); SPEC-051 C-051-12.*

**SPEC-030-R-15 Layout result.** The layout result of a (layout, snapshot) MUST provide: the layout decisions in the form SPEC-901-R-55 dumps (G3a); per system the geometry record (R-23); the items of every block with their keys (R-16); the layout warnings (R-10); the engraving revision and style schema version used (§5.7). Provenance of values is not part of the result; it is answered by the resolver on demand (§5.5).

**SPEC-030-R-16 Item keys from the start.** Every item MUST carry its source key (element key or derived key, M R-213; SPEC-050-R-50), part role (R-17) and ordinal from the stage that creates it (S1 or later) to emission, unchanged. Ordinals MUST be assigned by a rule defined on the data (e.g. dots in order of staff position from the top; slur segments in system order), never by creation or thread order (SPEC-002-R-116).

**SPEC-030-R-17 One role registry.** The part roles of display-list items (SPEC-050-R-51) and the roles of derived keys (M R-213) MUST be one closed, versioned registry, kept in Appendix A of this specification. Each entry MUST state: role name; the element kinds it applies to; whether it is a **derived** item; its z-band (R-19); its snap class (R-20); whether it is hittable and its hit-priority class (values set by SPEC-091, SPEC-050-R-53); its collision class (§5.10); which overrides it accepts (offset, hide, lock, shape, M R-121); and whether its ordinal is **stable** (computed from stored identities, e.g. "the multi-bar rest starting at bar B") or **layout-dependent** (e.g. "the second system segment of slur S"). Detailed specifications add roles by amending Appendix A; role names are never reused or renamed.

**SPEC-030-R-18 Overrides on layout-dependent ordinals.** An override keyed to a layout-dependent ordinal (e.g. the shape of a slur's second segment) MUST be dormant while that ordinal does not exist and MUST NOT be applied to a different item (M R-213). The owning specification (SPEC-036 for curves) MUST state what the user sees when an override becomes dormant `[confirm]` SPEC-036, SPEC-094.

**SPEC-030-R-19 Z-bands (answers SPEC-050-R-45).** Each printed item MUST be emitted in one of these bands, bottom to top; emission sorts by (band, emission order), stably:

| Band | Content |
|---|---|
| 0 | frame backgrounds |
| 1 | staff lines, ledger lines |
| 2 | barlines, repeat barlines, brackets, braces, system dividers |
| 3 | noteheads, stems, flags, beams, rests, clefs, key and time signatures, multi-bar rest bars, tremolo strokes |
| 4 | accidentals, augmentation dots, articulations, ornaments, fingerings, grace-note slashes |
| 5 | ties, slurs, hairpins, lines (octave, pedal, trill, glissando, voltas), tuplet brackets |
| 6 | **erasure masks** (SPEC-050-R-46) of band-7 items |
| 7 | text, dynamics, tempo and rehearsal marks, chord symbols, lyrics, bar and tuplet numbers, fretboards, condensing labels |
| 8 | frame text and images |

*Correction to SPEC-050-R-45's proposal:* erasure masks MUST be **above** the staff lines, lines and curves they hide and directly below the text they protect (band 6), not in the bottom band; a mask painted first would hide nothing. A mask for an item in a lower band (rare, e.g. a figured-bass rule `[confirm]` SPEC-037) is emitted immediately below that item within its band.

*Masks never hide music (0.2, R18 M8).* A mask is an intended contact (R-104) only with staff and ledger lines (band 1) and with the band-5 lines and curves it interrupts. Any intersection of a mask with ink in bands 2 to 4 (barlines, brackets, noteheads, stems, beams, rests, clefs, accidentals, dots, articulations) is an **overlap** under R-104. If such an overlap remains after S6 (R-108), emission MUST drop that mask, so that the collision stays visible on the page and is reported, never hidden.

**SPEC-030-R-20 Screen hints and snap groups (answers SPEC-050-R-106, R-106b).** Emission MUST set these hints on rectangles: staff lines and ledger lines `snap-y` + `floor`; barlines and the straight parts of brackets `snap-x` + `floor`; stems `floor` only *(0.2, R18 m1: a stem snapped in x while its notehead is not can move away from the notehead by more than the join overlap of R-21 at 100 % zoom)*. Every printed item whose vertical position is defined relative to one staff (the **staff-anchored** snap class in Appendix A: noteheads, rests, accidentals, dots, clefs, key and time signatures, stems, flags, beams, articulations, ties, slurs with both ends on that staff (0.2, R18 m2), ledger lines and the staff's lines) MUST carry that staff's **snap-group** number, so that the screen back-end moves the whole staff's music by the group offset and noteheads stay centred on their lines. Items anchored to a system or to two staves (barlines across staves, brackets, cross-staff beams) carry the group of their **home staff** or none (barlines, brackets: none). *Reasoning:* translating the whole staff's content by less than half a device pixel changes no proportion and keeps every join intact; snapping only lines and noteheads would open sub-pixel gaps at stems and beams.

**SPEC-030-R-21 Ink overlap at joins (answers SPEC-050-R-25).** Where printed shapes are meant to join, they MUST overlap by at least **32 q (1/32 sp)**: stem and notehead (the stem enters the notehead to its anchor); stem and beam (the stem runs at least to the beam's far edge less 32 q, never short of it); flag and stem; ledger line and notehead; segments of a broken bracket or line; barline and the outer staff lines (the barline spans from the top edge of the top line to the bottom edge of the bottom line). The exact geometry is SPEC-033's and SPEC-035's.

**SPEC-030-R-22 Braces and stretchable glyphs (answers SPEC-050-R-11a, SPEC-031-R-76, C-031-11).** *(0.2, R18 M7; replaces 0.1's square-root stretch.)* To draw a brace of height h, emission MUST choose, among `brace` and the font's optional SMuFL alternates `braceSmall`, `braceLarge` and `braceLarger` (`braceFlat` only if SPEC-035 adopts it), the glyph whose natural height is nearest to h, and scale it **uniformly** to height h. This is SMuFL's recommendation: the brace glyph is designed one staff (1 em) tall and is to be scaled proportionally in both dimensions, and the alternates exist so that large braces don't become too wide and bold (SMuFL 1.3, "Staff brackets and dividers"). Braces are therefore not an exception to uniform scaling, and the stretchable-glyph list (SPEC-031-R-76, SPEC-050-R-11a) is **empty**, except for one fallback: when the font has no suitable alternate and the uniformly scaled glyph would be wider than `brackets.braceMaxWidth` (length.sp, SPEC-035, default `[confirm]` C-030-15), emission MAY draw `brace` with vertical factor sy = h / natural height and horizontal factor sx = √sy (square root is correctly rounded in IEEE 754, SPEC-002-R-118), and MUST add a layout warning naming the font. In that fallback `brace` is the only entry on the stretchable-glyph list. Every other music glyph MUST be drawn with a uniform scale. *Reasoning:* uniform scaling of a well-chosen alternate keeps the brace in the font designer's proportions, which is the BUG-002 guard; the fallback exists only for fonts without alternates, and the warning lets the owner see where it is used.

**SPEC-030-R-23 System geometry record (answers SPEC-050-R-92).** Each system block MUST carry, as metadata (not as drawn items): for each presented staff, its index, the source staff ID, the y of its top and bottom lines (in block coordinates) and its hidden/shown state; for each bar, its bar ID and the x of its start and end (after justification, excluding system-start extras). SPEC-034 provides the x values, SPEC-035 the y values. Selection highlights, playback cursor and accessibility read this record.

**SPEC-030-R-24 Page colour (answers SPEC-050-R-121).** A layout style setting `page.screenColour` (colour, default opaque white) MAY tint the page on screen only; it is never printed or exported, and `paper` (SPEC-050-R-46a) resolves to it on screen only. Not required for M06.

**SPEC-030-R-25 Knock-outs are masks (answers SPEC-050-R-46a, SPEC-051 C-051-12).** Knock-outs MUST be emitted as `paper` erasure masks only; clip-out knock-outs are not produced by this version. Transparent-background outputs resolve `paper` to white and say so (SPEC-051-R-104). *Reasoning:* a second emission form doubles the D1 surface for a minor case. Revisit if the owner answers Q-051-04 for true transparency `[owner]` (via SPEC-051).

### 5.3 Units and numbers at the engraving boundary
*Covers ENG-001, BUG-002. Consistent with SPEC-031 §5.17 and SPEC-050 §5.1.*

**SPEC-030-R-30 Geometry in quanta.** From S1 onwards, all layout geometry MUST be signed integers in quanta of the layout's reference staff space (SPEC-050-R-01). The quantum's final value is SPEC-032's: 1/1024 sp (SPEC-032-R-01; *0.3, R24*, C-030-13); every requirement here holds for any quantum of the form 1/2ⁿ sp.

**SPEC-030-R-31 Stored forms of style values (answers SPEC-031-R-97's `[confirm]`).** Style values MUST be exact, held in these integer forms: staff-space lengths in **thousandths of a staff space** (e.g. 3.5 sp = 3500); millimetre lengths in **micrometres**; point sizes in **hundredths of a point**; ratios in **thousandths** (1.414 = 1414); angles in **tenths of a degree**; counts as integers; colours as 8-bit sRGB plus alpha. A value converts to quanta once, by round-half-to-even of the exact rational (SPEC-031-R-100), **with the same scale SPEC-031 uses for that staff** *(0.2, R18 M3)*: a staff-space length v (in thousandths) on a staff of size factor f converts as q = round(v × E_f / 4000), where E_f = round(4096 × f) is SPEC-031-R-126's em size in quanta for that staff (for f = 1: E = 4096 and q = round(v × 1024 / 1000)); a millimetre length v (in micrometres) converts as q = round(v × 1024 / s), with s the reference staff space in micrometres as the exact rational of SPEC-050-R-01. Whether a staff-space length uses the item's staff (size factor f) or the reference staff space (f = 1) is stated by its descriptor (R-41 item 12); lengths of system- and page-level items (system distances, indents, brackets across staves) use the reference staff space. *Reasoning (scale):* SPEC-031-R-103 returns the font's engraving defaults, and user overrides of them, through E_f, and SPEC-031-R-126 forbids a second scale; converting style values with the unrounded f could make an explicit value differ by 1 q from the same number taken from the font. *Reasoning:* decimal thousandths are what a user types and reads ("0.12 sp"); binary fractions would show as 0.1201… in the Style dialog. The serialised form in files is SPEC-010's (SPEC-010-R-28).

**SPEC-030-R-32 Metrics only from SPEC-031.** No stage may read a font file or compute a glyph metric itself: every bounding box, anchor, advance, outline, envelope and engraving default MUST come from SPEC-031's metrics interface (SPEC-031-R-103 to R-105), already in quanta and in page orientation, with the single scale `E` of SPEC-031-R-126. *Reasoning:* the "squished symbols" defect (BUG-002) is exactly a disagreement between the size layout assumes and the size drawn; one source and one scale remove it by construction.

**SPEC-030-R-33 Trigonometry and curves.** Values that need transcendental functions (slur shapes, rotated text, beam angles shown as angles) MUST follow SPEC-002-R-118 (own deterministic implementations or exact arithmetic) and be quantised once before they influence a decision (SPEC-002-R-119). Settings that express slopes SHOULD be stored as ratios (rise over run), not angles, so that most beam and line decisions need no trigonometry.

### 5.4 The style model: settings and the registry
*Covers ENG-022, ENG-054, ENG-057, ENG-078, APP-143 (data side); M R-143, R-144, R-154; SPEC-031-R-21, R-30, R-35, R-52, R-74 (X-031-01).*

**SPEC-030-R-40 One registry.** Every style setting MUST be described in one versioned **settings registry**: a data file in the implementation repository, from which the engine's setting table, the Style dialog's metadata and a human-readable list are generated. Engine code MUST NOT read an engraving parameter that is not in the registry (DP3). This specification defines the descriptor format (R-41), the types (R-42) and the cross-cutting core settings (§5.9); each detailed specification adds its own settings, in descriptor form, in an appendix of its own, under a **reserved namespace**:

| Namespace | Owner |
|---|---|
| `page.`, `staff.`, `fonts.`, `glyphs.`, `engraving.` (line weights), `text.` (text styles), `layout.` (pipeline-wide switches) | SPEC-030 (with SPEC-031 for `fonts.`, `glyphs.`, `text.` fields) |
| `accidentals.`, `spelling.` | SPEC-040 |
| `notes.`, `stems.`, `beams.`, `rests.`, `dots.`, `tuplets.`, `grace.`, `clefs.`, `keys.`, `meters.`, `barlines.`, `ties.` (endpoints) | SPEC-033 |
| `spacing.`, `breaking.`, `mmrests.` | SPEC-034 |
| `staves.`, `systems.`, `pages.`, `instrumentNames.`, `barNumbers.`, `brackets.` | SPEC-035 |
| `slurs.`, `ties.shape.`, `hairpins.`, `lines.` | SPEC-036 |
| `articulations.`, `dynamics.`, `expressions.`, `tempo.`, `rehearsal.`, `staffText.`, `systemText.` | SPEC-037 |
| `collision.`, `magnetic.` | SPEC-038 |
| `lyrics.`, `chordSymbols.`, `fretboards.` | SPEC-039 |
| `tab.`, `percussion.`, `slashes.` | SPEC-041 |
| `parts.`, `frames.`, `condensing.` (display), `layoutDefaults.` (R-85) | SPEC-080, SPEC-081, SPEC-082 |

**SPEC-030-R-41 Descriptor.** Each setting's descriptor MUST hold:
1. **id**: stable dotted name in a reserved namespace; never reused or renamed (a renamed concept gets a new ID plus a migration, SPEC-010-R-34);
2. **type** (R-42) and **unit**;
3. **default** (the built-in value for new scores at this schema version);
4. **range**: minimum, maximum and step for numbers; the closed value list for enums;
5. **levels**: at which levels it may be set (element override, element property, layout, engraving rule, score; §5.5), and, if rule-targetable, for which element kinds;
6. **font-dependent** flag: the setting accepts the value `font` ("use the music font's engraving default", SPEC-031-R-35);
7. **stage footprint**: which stages read it (R-03);
8. **since**: the style schema version that introduced it, and the **legacy value** for older files (SPEC-010-R-40; R-71);
9. **meaning**: one or two plain-language sentences, used as the Style dialog's tooltip (ARCH P10);
10. **source**: the literature (title and part), the owner's requirement or decision, or "Jubelle design choice";
11. **UI group**: the Style dialog page and section (SPEC-094);
12. **scale** *(0.2, R18 M3)*, for `length.sp` settings: `staff` (the staff space of the item's staff, size factor f) or `reference` (the layout's reference staff space) (R-31).

**SPEC-030-R-42 Types.** Setting types MUST come from this closed list: `bool`; `enum` (closed list of value names); `int` (a count); `length.sp`, `length.mm`, `length.pt` (stored forms of R-31); `ratio`; `angle`; `colour`; `fontRef` (SPEC-031 font reference); `textStyleRef`; `glyphName` (SMuFL name); `optional<T>` with the sentinels `font`, `auto` or `none` as the descriptor allows; `list<T>`; and **record types** declared in the registry for structured settings (e.g. the beat-grouping table per meter owned by SPEC-033, the staff-distance table owned by SPEC-035). A new type needs an amendment of this specification.

**SPEC-030-R-43 Validation.** Every write of a setting (command, preset application, file load, MusicXML import) MUST check the type and range. A command with an out-of-range value MUST fail with a plain message naming the range ("Stem length must be between 2 and 6 spaces"); a file or style file with an out-of-range value MUST load with the value **clamped** to the range and the fact listed in the load report (SPEC-010's validator).

**SPEC-030-R-44 Text styles are settings (answers SPEC-031-R-52, R-74 for the stored form).** Each field of a text style (SPEC-031-R-74: font, size, scales-with-staff, bold, italic, features, language, enclosure, alignment…) MUST be addressable as a setting `text.<styleId>.<field>`, so that text styles follow the same resolution and the same Properties pattern as every other value. The built-in text-style IDs MUST be at least: `title`, `subtitle`, `composer`, `arranger`, `lyricist`, `copyright`, `header`, `footer`, `pageNumber`, `frameText`, `instrumentNameLong`, `instrumentNameShort`, `barNumber`, `multiBarRestNumber`, `tupletNumber` (when the text font is used, SPEC-031-R-87), `tempo`, `metronome`, `swingMarking`, `expression`, `technique`, `staffText`, `systemText`, `rehearsalMark`, `chordSymbol`, `lyricsVerse`, `lyricsChorus`, `lyricsTranslation`, `fingering`, `stringNumber`, `condensingLabel`, `partName`. The font-set roles of SPEC-031-R-52 map onto these IDs `[confirm]` SPEC-037, SPEC-039 for their kinds' lists. User text styles get IDs in a `user.` sub-namespace.

**SPEC-030-R-45 Glyph variant options (answers SPEC-031-R-21's list).** The variant options that select glyph alternates MUST be these settings: `glyphs.opticalSmall` (bool, default true: use a font's small-optical-size variants for cue, grace and small staves); `glyphs.flagStyle` (enum `standard`, `straight`, `short`; default `standard`); `glyphs.timeSignatureSize` (enum `normal`, `large`, `largeNarrow`; default `normal`) `[confirm]` SPEC-033 against SMuFL's set types; `glyphs.noteheadSize` (enum `normal`, `large`; default `normal`); `glyphs.stylisticSets` (list of set-type names the font declares, default empty). Only these may change which glyph a lookup returns.

**SPEC-030-R-46 Font settings (answers SPEC-031-R-30 and X-031-01).** `fonts.music`, `fonts.musicFallback` (default: SPEC-031's reference music font, R-28 item 4), `fonts.musicText`, the font-set provenance `fonts.look` and the engraving-default overrides (`engraving.*`, font-dependent, default `font`) are registry settings. **No change to SPEC-001 is needed** for them: M R-143 defines the style as a typed dictionary, and adding a setting is a registry change plus SPEC-010's migration rule.

**SPEC-030-R-47 Layout-held properties.** Properties that SPEC-001 stores in the layout itself (page setup, staff size, multi-bar rests on/off, bar-number and instrument-name settings, M R-112) MUST also have registry descriptors (marked `storage: layout`), so that the resolver, validation and the Properties pattern treat them uniformly; their only levels are "layout" and the built-in default; a new layout takes its initial values from the score's layout defaults (R-85), and applying a house style writes them (R-81).

### 5.5 Resolution: the precedence chain and "where does this value come from?"
*Covers APP-143, ENG-052 (overrides win), ENG-078; M R-115 (approved), M Q-21; SPEC-031-R-35; ARCH §5.5.*

**SPEC-030-R-50 The chain.** The value of a setting for an element in a layout MUST resolve at the first of these levels that holds a value, highest first:

| Level | Source | Stored where |
|---|---|---|
| L1 | element override in this layout (M R-121; derived items by derived key, M R-213) | layout |
| L2 | the element's own property, where SPEC-001 gives it one (placement M R-064, stem direction M R-048, beam mode M R-051, rest position M R-049, accidental display M R-054) | element |
| L3 | the layout's style override (M R-112) | layout |
| L4 | engraving rules (M R-145): narrowest matching scope first; at equal scope, later in the list wins | score |
| L5 | the score style (M R-143), which includes values copied in from house styles and presets (§5.8) | score |
| L6 | the music font's `engravingDefaults`, only for font-dependent settings whose L5 value is `font` (SPEC-031-R-35) | font |
| L7 | the registry default (only for a setting absent from the dictionary, which R-70 makes rare) | engine |

`auto`, `none`-as-unset or absence at a level means "not set here". This is M R-115's chain, unchanged, with SPEC-031's font level placed between the score style and the built-in default as SPEC-031-R-35 requires. The relative order of L3 and L4 is settled (R-51).

*Staff overrides and layout instructions (0.2, R18 M9).* A layout's per-staff overrides (M R-120: visibility, size factor, line count, name, bracket and brace membership, distance to the next staff) are **L1 values whose element is the staff** in that layout (proposed label "Set on this staff (in this layout)"). Spacers, breaks, locks, keep-togethers, bars-per-system ranges and width factors (M R-116 to R-118) are **layout instructions** read by S2 to S7, not settings, and have no resolver levels. An attachment's layout scope (M R-064) decides whether an item is presented at all, not a value.

House styles and presets are not live levels: they are copied into L5 (and into layout properties and the layout defaults of R-85) when applied (DP5, R-81), which is how ARCH §5.5's "house style → engraving preset" chain is realised under SPEC-001.

**SPEC-030-R-51 Q-21 settled: layout style override above engraving rules.** *(0.2, R18 M1; replaces 0.1's recommendation to the owner.)* M R-115's order of L3 and L4 stands, and SPEC-001 Q-21 is settled as a technical `[confirm]` item. The commission for 0.1 listed the chain in a different order; the coordinator has recorded that wording as a prompt error, not an owner decision. *Reasons:* (1) ARCH §5.5 states the same order twice ("… rules → layout overrides → element overrides"; "… instrument or family → layout → passage → element"); (2) where the owner stated a precedence himself (articulation playback, FB §Z: passage → instrument → whole score → built-in default), the narrower setting wins, and a part's layout override, covering one player's music in one layout, is narrower than a family rule on both dimensions; (3) parts are formatted separately from the score (FB §S, §X "part defaults"), and a score-wide rule must not silently undo what the user set for a part; (4) the remaining case, a layout-wide override in a multi-player layout hiding an instrument-scoped rule, is rare, deliberate and visible (R-52 "shadowed"), and the user can remove the override or set the value on the element. P-030-01 would add a way to limit a rule to some layouts. *(0.4, A-XREF-3)* SPEC-001 v0.5 adds it (M R-145): a rule's layout scope only filters the layouts in which the rule applies and does not change the order above or the precedence among rules (OD-912, SPEC-001 Q-29).

**SPEC-030-R-52 The answer.** The resolver MUST return, for any (setting, element or derived key, staff, layout): the value; the **source level**; the **source identity** (override record ID, element ID, layout ID, rule ID with its scope and position, "score style", font key and font name, or "built-in"); the **provenance** of an L5 value ~~if it was last written by applying a house style or preset (from the provenance records, R-81)~~ *(0.4, A-XREF-3; OD-912, SPEC-001 Q-30)*: the **newest** applied-style record (M R-146, R-81), if there is one; no value is attributed to a particular older record, and records are never pruned; and the list of **shadowed** lower levels that also hold a value. This is the data behind APP-143's "set here / from whole score / from [instrument] / default" display; the wording is SPEC-094's, with these level names as the proposed plain-language labels: "Set on this item (in this layout)", "Set on this item", "Set for this layout", "Engraving rule: ‹rule name›", "Score style", "Music font (‹name›)", "Jubelle default".

**SPEC-030-R-53 Use default.** "Use default" at a level MUST remove the value at that level (M R-122), never store a copy of the next level's value. Each such edit, and every write at a level, is an ordinary undoable transaction (SPEC-021-R-196).

**SPEC-030-R-54 Resolution is pure and cheap.** The **resolved-style view** for (snapshot, layout) MUST be built at most once per snapshot and layout (a once-cell, SPEC-002-R-21) and reused for the next snapshot by handle when the change summary shows no style, rule, override or layout-property change in its scope (SPEC-002-R-22). Lookups MUST be constant-time on average; the per-stage style hashes (R-03) are computed with it. Targets: PT-030-01 to PT-030-03 (§8).

### 5.6 Engraving rules as scoped setting values
*Covers ENG-022, ENG-042, ENG-043, ENG-045; M R-145.*

**SPEC-030-R-60 A rule sets a setting.** An engraving rule's **property** (M R-145) MUST be a registry setting marked rule-targetable for the rule's **target element kind**, and its value MUST pass the setting's validation (R-43). There is no rule-only logic: what a rule can control is exactly the set of rule-targetable settings (FB §AA's list: placement, minimum distances, shape limits, beam behaviour, spacing additions). *Reasoning:* "one rule set with no conflicting logic" (ENG-022) holds by construction when rules, styles and overrides all address the same settings.

**SPEC-030-R-61 Scope matching.** A rule's scope MUST be resolved to a set of instruments from the instrument definitions (family membership, instrument type; M §5.5.2); "narrower" means: one instrument < one instrument type < one family or player group < whole score. Disabled rules are ignored. Precedence among matching rules is M R-145's. *(0.4, A-XREF-3; OD-912, SPEC-001 Q-29.)* A rule whose layout scope (M R-145) excludes the layout being resolved takes no part in it; layout scope never counts towards "narrower". A rule whose explicit layout set has become empty is kept and shown as applying to no layout. Scope is evaluated per staff, so an element takes the rules of the instrument that owns its staff (a cross-staff note takes its home staff's) `[confirm]` SPEC-038.

**SPEC-030-R-62 Rules never change music.** Rules, styles and overrides change presentation only, never stored music, playback or exports of music (ARCH P9).

**SPEC-030-R-63 Joint-layout switches are settings.** Collision avoidance on/off, each magnetic behaviour on/off and the sideways limit (FB §AA "one style page") MUST be ordinary settings (`collision.enabled`, `magnetic.rows`, `magnetic.nudge`, `magnetic.steadiness`, `magnetic.nudgeDefault`, `magnetic.nudgeMax`), rule-targetable where SPEC-038 says so.

### 5.7 Versioning: defaults and engraving behaviour
*Covers ENG-051 ("only affected systems move"; no silent change), ENG-053; SPEC-010-R-28, R-40; SPEC-002-R-126.*

**SPEC-030-R-70 Materialised style.** A new score's style dictionary MUST be **materialised in full** at creation: the registry defaults of the current schema, overlaid by the template's house style, then by the user's default style where the template allows it (§5.8). Together with SPEC-010-R-28 (style written in full), this means a later change of a built-in default affects only scores created later. *Reasoning:* "improving a default in a later version must not change the look of existing scores" (SPEC-010 F5).

**SPEC-030-R-71 Settings added later.** Every setting MUST declare its legacy value (R-41 item 8), chosen to reproduce the earlier behaviour exactly; SPEC-010's migration inserts it into older files (SPEC-010-R-40). A setting whose earlier behaviour cannot be reproduced exactly MUST say so in its descriptor and in the release notes.

**SPEC-030-R-72 Engraving revision.** The engine MUST carry an **engraving revision** (an integer) that changes whenever any D1 layout output can change for the same inputs; it is written in G3 and G3a headers (SPEC-901-R-54, R-55) and in the layout result. Golden changes follow SPEC-002-R-126 and SPEC-901 §5.9.3.

**SPEC-030-R-73 Classes of engraving change.** An engraving change in a new version MUST be classified before release:
- (a) **new capability** (a new behaviour that moves existing music): introduced as a setting whose legacy value is the old behaviour (off), so existing scores are unchanged;
- (b) **better default** for an existing setting: a new registry default, affecting new scores only (R-70);
- (c) **defect correction** (the old output violates a MUST of an engraving specification or a §5.11 goal, e.g. a collision, a symbol at the wrong proportions): applies to all scores, listed in the release notes in plain language as "may move music in existing scores" (SPEC-002-R-126);
- (d) an **improvement that cannot be expressed as a setting** and is not a defect correction (e.g. a better spacing algorithm): `[owner]` Q-030-02 decides whether these apply to existing scores (proposed: yes, as (c), with the notice of R-74).

**SPEC-030-R-74 Notice on opening.** *(Proposed, `[owner]` Q-030-02.)* When a score last saved by a version with a different engraving revision is opened and the release notes between the two list a class (c) or (d) change, Jubelle SHOULD show one non-blocking notice ("This score was last saved with Jubelle ‹version›. Engraving improvements since then may move some systems. Undo is not needed: nothing in your music has changed.") with a "What changed?" link to those notes. The engraving revision of the saving version is derived from the application version already stored (M R-007), through a table shipped with the application; no new stored field is needed.

**SPEC-030-R-75 Fonts.** Changes in a font's design or metadata are handled by SPEC-031 (font hash in every cache key, last-resolved font records); a music-font update is not an engraving-revision change.

**SPEC-030-R-76 Built-in fallback values are versioned.** *(0.2, R18 M4.)* The built-in engraving defaults used when a font-dependent setting is `font` and the font lacks the key (L6 fallback, SPEC-031-R-34) MUST be selected by the registry setting `engraving.fallbackTable` (int: the version of the fallback table; default for new scores: the current table; legacy value: 1, SPEC-031-R-34's table). The registry keeps every table version. A change to a fallback value MUST be published as a new table version, which makes it a class (b) change (R-73) affecting only scores created later or scores whose user changes the setting. *Reasoning:* font-dependent settings are materialised as `font` (R-46, R-70), so the number behind them is not in the file; without this rule, improving a fallback line weight would silently re-weight every old score whose font lacks that key (DP6).

### 5.8 House styles, engraving presets and style files
*Covers ENG-023, ENG-044, ENG-082 (data frame); M R-146; REQ §2 "Save and reuse engraving presets"; FB §A, §X, §AA.*

**SPEC-030-R-80 House style content.** A house style (ENG-082; content SPEC-081) MUST consist of: ID, name, version, ensemble category, origin (bundled or user); a **partial** style dictionary (any settings, by ID); text styles; engraving rules (optional); and layout defaults for the full score and for parts (page size class and orientation, margins, staff size, multi-bar rests, bar numbers, instrument names; FB §X "Each sets…").

**SPEC-030-R-81 Applying a house style or preset.** Applying MUST be one transaction that: writes each value the style or preset defines into the score style (L5), and each layout default into the layouts it targets (full score, all parts, as SPEC-081 states); leaves every setting it does not define unchanged; replaces or keeps the score's engraving rules as SPEC-038 decides for presets (proposed: replace, with an "add to my rules" option `[confirm]` SPEC-038); writes a house style's layout defaults also into the score's layout defaults (R-85); and records **provenance** ~~(name, ID, version, date; M R-146's `appliedPreset` for presets; for house styles see P-030-02)~~ *(0.4, A-XREF-3)* by appending one **applied-style record** (M R-146: kind `engraving-preset`, `house-style` or `style-file`; name, ID, version, date) in the same transaction. It MUST NOT change music, element overrides or breaks. *Reasoning:* "copy, don't link" (DP5).

**SPEC-030-R-82 New-score overlay order.** The style of a new score MUST be built as: registry defaults → the template's house style (or the general house style for a blank score) → the user's **default style**, if the user has one and the template is the blank one (FB §A "unless the user has their own default style"). Which templates take the user's default style beyond the blank one is SPEC-099's `[confirm]`.

**SPEC-030-R-83 Saving a preset from a score.** "Save as engraving preset" (ENG-023) MUST capture the score's engraving rules and the style settings the user selects (by Style dialog page, default: the pages the rules touch), with a name and version 1 (incremented on overwrite). Presets live in the user library (SPEC-010), never inside score files except as applied copies.

**SPEC-030-R-84 Style files.** House styles, presets and the user's default style MUST be exchanged as JSON (RFC 8259) files (SPEC-901 §5.13 lists "engraving presets, style files" among the JSON readers to fuzz), holding: `formatVersion`; `kind` (`houseStyle`, `engravingPreset`, `defaultStyle`); `styleSchemaVersion`; name, ID, version; settings by ID in the stored forms of R-31; text styles; rules; layout defaults. On reading: unknown setting IDs MUST be preserved in the file object and listed in the import report (never silently dropped); out-of-range values clamped and reported (R-43); settings missing from an older file take their legacy values (R-71). Style files MUST NOT contain music. The detailed schema is SPEC-081's and SPEC-038's.

**SPEC-030-R-85 Layout defaults travel with the score.** *(0.2, R18 M5.)* The layout defaults of a house style (R-80) MUST also be held in the score style as registry settings `layoutDefaults.fullScore.*` and `layoutDefaults.parts.*` (one per layout-held property of R-47; namespace owned by SPEC-080 with SPEC-081; their defaults in a new score come from the overlay of R-82). Every layout created later (the part of a newly added player, a custom layout) MUST be initialised from them, by copying their values into the new layout in the transaction that creates it. *Reasoning:* a part created after a house style was applied (a player added to a big-band chart) must get the house style's part format (FB §X: Letter portrait, multi-bar rests) without consulting the house-style file (DP5). No SPEC-001 change is needed: the style is a typed dictionary (M R-143).

### 5.9 The core settings catalogue (cross-cutting, M06)
*Covers ENG-024, ENG-053, ENG-057, ENG-078; SPEC-031-R-34 (C-031-03); SPEC-900 Appendix A.6.*

Defaults marked `[confirm]` are provisional: the owning specification confirms or changes them, and the owner's M06 check (PDFs of five charts and three public-domain works) calibrates them. Units are those of R-31. "Lit." cites the literature of §2 for the practice, not for the exact number unless stated.

| Setting | Type | Default | Range | Meaning and source | Owner |
|---|---|---|---|---|---|
| `staff.height` (layout) | length.mm | 7.000 mm `[confirm]` per house style | 2.000–12.000 | Height of a five-line staff at size factor 1 (top line to bottom line). Lit.: Gould, Part I, staff sizes (larger for parts, smaller for full scores). | SPEC-035, SPEC-081 |
| `staff.cueScale` | ratio | 0.750 `[confirm]` | 0.500–1.000 | Size of cue notes relative to normal (ENG-097 asks for a house-style table). Lit.: Gould, Part I, cues. | SPEC-033 |
| `staff.graceScale` | ratio | 0.650 `[confirm]` | 0.500–1.000 | Size of grace notes. | SPEC-033 |
| `staff.smallScale` | ratio | 0.750 `[confirm]` | 0.500–1.000 | Size factor of "small staff" (e.g. a solo staff above a piano, FB §X). | SPEC-035 |
| `page.margins` (layout) | length.mm ×4, odd/even | 12.700 each `[confirm]` | 0–60 | Page margins (SPEC-900 A.6 uses 12.7 mm). | SPEC-081 |
| `page.screenColour` | colour | #FFFFFFFF | — | Screen-only page tint (R-24). | SPEC-030 |
| `fonts.music` | fontRef | development: Bravura (DN-07 `[owner]`) | — | The music font (M R-144; ENG-078). | SPEC-031 |
| `fonts.musicFallback` | fontRef | SPEC-031 reference font | — | Font for single missing glyphs (SPEC-031-R-30). | SPEC-031 |
| `fonts.musicText` | fontRef | the music font's text companion | — | Music symbols inside text (SPEC-031 §5.13.3). | SPEC-031 |
| `engraving.staffLineThickness` … `engraving.hBarThickness` (the SMuFL engraving-default keys) | optional<length.sp> with `font` | `font` | 0.010–2.000 | Line weights; when `font`, the font's value (L6), else SPEC-031-R-34's built-in values: staff line 0.130, stem 0.120, beam 0.500, beam spacing 0.250, leger line 0.160 (extension 0.400), thin barline 0.160, thick barline 0.500, barline separation 0.400, thin–thick 0.400, repeat dots 0.160, bracket 0.500, sub-bracket 0.160, slur/tie ends 0.100 and middles 0.220, other lines 0.160, dashed barline 0.500/0.250, H-bar 1.000. Lit.: Gould Part I; Ross, on line weights. Adopted as SPEC-031 proposed `[confirm]` M05/M06 symbol sheets (answers C-031-03). | SPEC-030 |
| `stems.length` | length.sp | 3.500 | 2.000–6.000 | Normal stem length: one octave from the notehead. Lit.: Gould, Read and Ross all state the octave rule. | SPEC-033 |
| `spacing.durationRatio` | ratio | 1.414 `[confirm]` | 1.000–2.000 | How much more space a note gets than one of half its duration (ENG-024 "adjustable spacing ratio"). Proportional, sub-linear spacing: Gould, Part I, spacing; Gourlay 1987. The value √2 is a common starting point, to be calibrated. Meaningful if SPEC-034 adopts a constant-ratio model; SPEC-034 MAY replace it by the parameter of its own model under R-112 (0.2, R18 M6). *0.3, R24:* SPEC-034 adopts it as the constant ratio per doubling of duration (SPEC-034-R-20, `spacing.durationModel` = `ratio`). | SPEC-034 |
| `spacing.quarterSpace` | length.sp | 3.500 `[confirm]` (SPEC-034 Appendix A, C-034-02) | 1.000–10.000 | Ideal space after a quarter note at stretch 1. | SPEC-034 |
| `spacing.minimumGap` | length.sp | 0.250 `[confirm]` (SPEC-034 Appendix A, C-034-02) | 0.000–2.000 | Smallest gap between the ink of adjacent columns (rods). | SPEC-034 |
| `breaking.method` | enum `totalFit`, `firstFit`, `totalFitLockedSegments` | development only: `totalFit`; **DN-20 `[owner]` decides** | — | ARCH §5.6 Q18 options (a), (b), (c). *0.3, R24:* `totalFitLockedSegments` gives the same result as `totalFit` for the same stored data (SPEC-034-R-63); it is kept as a comparison label for DN-20, and whether it stays in the registry is `[confirm]` C-034-04. | SPEC-034 |
| `breaking.barsPerSystemMin`, `…Max` | int (0 = no limit) | 0, 0 (big-band house style: 4, 8, FB §X T1) | 0–64 | Bars per system limits. | SPEC-034 |
| `staves.hideEmpty` | enum `never`, `afterFirstSystem` | `never` `[confirm]` per house style | — | Hide staves with no music in a system (ENG-030). | SPEC-035 |
| `staves.distance.*`, `systems.distance`, `systems.firstIndent` | length.sp | `[confirm]` SPEC-035 per house style | 0–40 | Distances within an instrument, within a section, between sections, between systems; first-system indent (FB §X). | SPEC-035 |
| `instrumentNames.first`, `…later` (layout) | enum `long`, `short`, `none` | `long`, `short` | — | FB §X, §S. | SPEC-035 |
| `barNumbers.show` (layout) | enum `everySystem`, `everyBar`, `everyN`, `none` | `everySystem` | — | FB §S "every system, or every bar in parts by choice". | SPEC-035 |
| `accidentals.courtesy.enabled`, `…preset` | bool; enum `off`, `standard`, `thorough`, `custom` *(0.3)* | `enabled`: **false, provisional until the owner answers Q-040-01**; SPEC-040 owns this default (SPEC-040-R-50); `preset`: `standard` *(0.3, R24: was "true; `standard` `[confirm]` SPEC-040"; C-040-11)* | — | M R-154; REQ "Option to enable or disable". Footprints as SPEC-040 Appendix A: S0, plus S4 for `tieRestateAtSystemStart` and `acrossSystemBreakOnly`. | SPEC-040 |
| `collision.enabled` | bool | true (new scores); legacy false | — | FB §AA. | SPEC-038 |
| `magnetic.rows`, `magnetic.nudge`, `magnetic.steadiness` | bool | true (new scores); legacy false (`[owner]` Q-030-03) | — | FB §AA G3 defaults "on for new scores, off for existing". | SPEC-038 |
| `magnetic.nudgeDefault`, `magnetic.nudgeMax` | length.sp | 0.500, 2.000 | 0.000–4.000 | FB §AA (owner-approved values). | SPEC-038 |
| `glyphs.*` | per R-45 | per R-45 | — | Glyph variants. | SPEC-030, SPEC-031 |
| `engraving.fallbackTable` *(0.2)* | int | current table (new scores); legacy 1 | 1–current | Which version of the built-in fallback line weights applies when the music font lacks a value (R-76). | SPEC-030 |
| `layoutDefaults.fullScore.*`, `layoutDefaults.parts.*` *(0.2)* | as the layout-held property | registry default, overlaid by the house style (R-82) | as the property | Initial values for layouts created later (R-85). | SPEC-080, SPEC-081 |
| `brackets.braceMaxWidth` *(0.2)* | length.sp (reference) | 1.500 proposed by SPEC-035 Appendix A `[confirm]` C-030-15 | 0.500–4.000 | Widest brace drawn by uniform scaling before R-22's fallback applies. | SPEC-035 |

*Registry entries of the detailed specifications (0.3, R24).* Under R-40 the settings appendices of SPEC-033, SPEC-034, SPEC-035 and SPEC-040 are the registry entries of their namespaces, including settings not in this table (for example `spacing.noteToBarline`, SPEC-034; `pages.firstPageSide`, SPEC-035; `staves.hideEmpty` is unchanged). Where a row above names a value as `[confirm]` with an owning specification, the owning specification's appendix gives the current provisional value.

**SPEC-030-R-90 Benchmark reference style (answers SPEC-900 Appendix A.6's `[confirm]`).** Benchmarks and engraving goldens MUST use the registry defaults of the engine version measured, overlaid by SPEC-900 Appendix A.6's table (page, staff height, empty staves shown, margins, font; 0.2, R18 m6), then by the corpus item's own style, with `collision.enabled` and the magnetic switches **on** (the new-score defaults of ENG-053) and condensing **off**, unless a benchmark states otherwise; the style schema version and engraving revision are recorded with each result.

### 5.10 Collision and placement policy (overview)
*Covers ENG-005, ENG-022, ENG-046 to ENG-052, ENG-055, ENG-056 (policy level); FB §AA (G3, owner-approved); APP-050 (shared overlap definition). Algorithms: SPEC-033 (structural items), SPEC-036, SPEC-037, SPEC-039 (default placement), SPEC-038 (S6).*

**SPEC-030-R-100 Mobility classes.** Every part role (Appendix A) MUST belong to one mobility class:

| Class | Items | Placed by | May S6 move it? |
|---|---|---|---|
| **A, structure** | staff and ledger lines, barlines, brackets, braces, clefs, keys, meters, noteheads, stems, flags, beams, rests, augmentation dots, accidentals, tremolo strokes | rules in S1/S4 (SPEC-033, SPEC-035); their rules MUST avoid overlaps among themselves without S6 | no |
| **B, attached** | articulations, ornaments, fingerings, tuplet brackets and numbers, ties, slurs, arpeggios, grace slashes | rules in S4 relative to their notes (SPEC-033, SPEC-036, SPEC-037) | only in the directions their owning spec allows (e.g. further from the notehead along the stem axis) |
| **C, free** | dynamics, hairpins, expression and technique text, staff and system text, tempo, rehearsal marks, lyrics, chord symbols, fretboards, bar numbers, octave, pedal and other lines, condensing labels | default rows in S4 (SPEC-037, SPEC-039) | yes, under R-102 |
| **D, manual** | any item with an offset, a "keep my position" lock, or automatic placement off (M R-121) | the user | **never**; it is an obstacle for all others (ENG-052) |

**SPEC-030-R-101 Priority (ENG-047, owner-approved G3).** When two items of classes B or C overlap, the item of lower priority moves; priority from high to low: notes (class A) > articulations > slurs and ties > dynamics and hairpins > lyrics > text > rehearsal marks and tempo. Kinds not named by G3 are placed provisionally: ornaments, fingerings, tuplets and arpeggios with articulations; octave, pedal and other lines with slurs and ties; chord symbols and fretboards with text; bar numbers and condensing labels with rehearsal marks and tempo `[confirm]` SPEC-038 (proposal only; the owner's table is not changed). At equal priority, the item later in (staff order, onset, element ID) moves. Overlaps with class A and class D items are governed by R-109.

**SPEC-030-R-102 Moves.** A moving item MUST try, in order (ENG-048): a small vertical move away from the staff; for text-like items only (dynamics, expressions, staff text, chord symbols), a sideways move of up to `magnetic.nudgeMax` starting from `magnetic.nudgeDefault`, where a dynamic never leaves its note's beat (ENG-050); then a further vertical push. Automatic moves MUST NOT put a class B or C item inside the staff (between top and bottom line) unless its kind allows it, MUST NOT switch it to the other side of the staff (only a rule or the user changes placement side), and MUST NOT move it into another staff's area.

**SPEC-030-R-103 Deterministic and bounded.** S6 MUST process items in a fixed order defined by the data (system, staff order, priority, onset, element ID) with a fixed maximum number of passes (SPEC-002-R-124); its result MUST be identical however often layout runs (ENG-051 "laying out twice changes nothing").

**SPEC-030-R-104 One overlap definition (ENG-046; FB §AA; APP-050).** There MUST be one **overlap checker**, used by S6's final verification, by Proofread's collision check, and by the tests. Two printed items **overlap** when their exact ink (SPEC-031-R-104 outlines; SPEC-050-R-54 geometry) intersects with positive area, or their distance is less than the **clearance** for their pair of collision classes (`collision.clearance.*`, values `[confirm]` SPEC-038) minus 1 q, **unless** the pair is an **intended contact**. Intended contacts (closed table owned by SPEC-033 for structure and SPEC-038 for markings) include at least: stem–notehead, stem–beam, flag–stem, ledger line–notehead, any staff-anchored item–its staff lines, barline–staff lines, bracket or brace–barline, an accidental's parentheses as part of its note (ENG-055), a text item over staff lines (and over the band-5 lines and curves it interrupts) when it has an erasure mask, never over the ink of bands 2 to 4 (R-19), and a tie or slur endpoint at its required gap from its notehead.

**SPEC-030-R-105 Conservative approximations (DP8).** Placement MAY use bounding boxes, envelopes (SPEC-031-R-104 skylines) or other simplified outlines, provided every approximation **contains** the exact ink (never under-covers it). A placement found clear by such an approximation is then clear exactly; the overlap checker of R-104 always decides on exact outlines.

**SPEC-030-R-106 Steadiness without history.** Layout MUST NOT depend on earlier layouts or on edit history (DP2). The "small hysteresis while editing" of FB §AA MUST be realised as **thresholds in the snapshot's own terms** (e.g. an item leaves its magnetic row only if staying would need a move greater than a set amount, and returns when the overlap is gone), never by remembering where an item was `[confirm]` SPEC-038. "Only affected systems move" is the job of locality (SPEC-032 regions) and of DN-20's breaking method, not of memory.

**SPEC-030-R-107 Who takes part.** Annotation layers (linked-passage markers, playback passages, layout aids) MUST NOT take part in placement (ENG-055, SPEC-050-R-42); title-page frame items keep their fixed positions; condensed staves take part like ordinary staves (FB §AA).

**SPEC-030-R-108 Unresolvable collisions.** When no allowed move clears an overlap, S6 MUST keep the position its rules rank best and add a layout warning with the location and the two kinds (R-10); Proofread's collision check reports the same overlap.

**SPEC-030-R-109 Obstacles, base positions and rule-settled relations.** *(0.2, R18 M10.)* (a) Class A and class D items are **obstacles** for every class B and C item: when a B or C item overlaps one, the B or C item moves (R-102), never the obstacle; R-101's priority orders only pairs of B and C items. (b) A class D item with an offset (M R-121) is drawn at its **S4 default position** plus the offset; that base position is computed before S6 and never depends on other items' S6 moves, so a user's offset item is never moved by others' collision handling (ENG-051, ENG-052). (c) Relations that engraving practice settles by rule rather than by priority (articulations inside or outside a slur, ENG-089; a tuplet number on the beam side; a tie or slur endpoint beside an accidental) are decided in S4 by the owning specification (R-11) and appear in the intended-contact and clearance tables (R-104), not as S6 collisions.

### 5.11 Engraving quality goals (what "professional-grade" means here)
*Covers ENG-021, ENG-083 to ENG-101 (as goals), ENG-109, ENG-112, BUG-002, APP-151. Grounded in the literature of §2 (Gould, Ross, Read, Powell, Wanske; the MPA practice and AFM copying categories as FB §S restates them) and in the owner's requirements and reports (FB §S, §AA, §X; BUG-002; the "broken" big-band template, FB §N item 3).*

**SPEC-030-R-110 Goals.** Jubelle's engraving MUST meet the goals below (EQ-16 to EQ-18 added in 0.2, review R18 M6). Each detailed specification MUST map its rules to these goals and provide the tests named; a goal is met only when its test has run (SPEC-901 §5.1).

| ID | Goal | Measure and threshold | Verified by | Owner, from |
|---|---|---|---|---|
| EQ-01 | **Symbols at their true proportions** (BUG-002) | every music glyph drawn with a similarity transform, except `brace` in R-22's reported fallback; G4g: ink box within 1/100 sp of metadata, aspect ratio within 2 % | SPEC-901-R-58 (verified goldens); SPEC-050 validator | SPEC-031, SPEC-050; M05 |
| EQ-02 | **No unintended overlaps** | overlap checker (R-104) finds 0 overlaps on the corpus among the elements in scope (M06: structure, class A; M07: all) | checker on all goldens (BENCH-T §3.3); defect-injection (SPEC-901-R-74) | SPEC-033 (M06), SPEC-038 (M07) |
| EQ-03 | **Simultaneous events aligned** | events with the same onset in a system share one column x exactly (0 q), except documented displacements (seconds and unisons, grace notes, mid-bar clefs); which point of a note defines its column (e.g. notehead left edge or centre) is SPEC-034's | verified rule check on G3 | SPEC-034; M06 |
| EQ-04 | **Spacing follows duration** (ENG-083; Gould, spacing) | within a system, where no rod is binding: (a) the space after a longer note is never less than after a shorter one; (b) ideal widths equal SPEC-034's declared duration-to-space function (sub-linear: doubling a duration multiplies its space by a factor above 1 and below 2; constant ratio or constant increment per doubling is SPEC-034's choice under R-112) within 1 % *(0.2, R18 M6)* | verified rule check on G3 of the spacing set | SPEC-034; M06 |
| EQ-05 | **Systems neither crammed nor stretched** | justified systems' stretch (actual ÷ natural width) within [0.90, 1.60]; outside it, a layout warning; a flow's last system is exempt when SPEC-034's rule leaves it unjustified; ≥ 95 % of corpus systems within [0.95, 1.40] `[confirm]` calibration at M06 | measured on G3a of the corpus | SPEC-034; M06 |
| EQ-06 | **The user's layout instructions are obeyed** | stored breaks, locks, keep-togethers, bars-per-system limits and spacers honoured in 100 % of feasible cases; infeasible ones warned | verified on G3a | SPEC-034, SPEC-035; M06 |
| EQ-07 | **Nothing outside the page** | no printed ink outside the page's margins except permitted items (e.g. bracket ends, page furniture by its own rules); no system split across pages | verified on G3 | SPEC-035; M06 |
| EQ-08 | **Rhythm reads by the beat** (FB §S) | beaming by beat and meter; beat 3 of 4/4 visible; stem direction by staff position; voices up and down; two-voice rests clear | verified rule goldens, one per rule | SPEC-033; M06 |
| EQ-09 | **Accidentals and spelling** (FB §S, §F) | simplest spelling; courtesy accidentals per the chosen preset; no accidental or dot collisions | verified rule goldens | SPEC-040, SPEC-033; M06 |
| EQ-10 | **Same everywhere** | layout decisions and G3 identical on Windows and macOS, every thread count | SPEC-002-R-115 D1; SPEC-901 platform parity | SPEC-032; M06 |
| EQ-11 | **Steady** (ENG-051) | laying out twice changes nothing; incremental = from-scratch after random edit sequences; an edit never moves a system outside its break segment, and with `firstFit` never a system before the edited one | property tests on G3a | SPEC-032, SPEC-034; M06 |
| EQ-12 | **Markings by the book** (FB §S) | instrumental dynamics below, vocal above; one baseline through a phrase; tempo and rehearsal marks above the system; articulations on the notehead side | verified rule goldens | SPEC-037, SPEC-038; M07 |
| EQ-13 | **Templates fit** (FB §X; FB §N item 3) | every bundled template filled with generator material lays out with 0 overlaps, no overflow, within its bars per system (BENCH-T §3.3) | template check | SPEC-099; M15 (M06 for the big-band house style with M06 elements) |
| EQ-14 | **Quality is not traded for speed** (APP-151, E7) | a speed change that alters any G3 must pass the golden review as an engraving change, never as a performance change | SPEC-901 §5.9.3 | all |
| EQ-15 | **The owner's verdict** | the roadmap owner checks (M06: five charts and three public-domain works with the FB §S checklist; M07; M08) are passed by the owner; a Fail stands until a later Pass (SPEC-901-R-113) | owner judgement sessions (SPEC-901-R-112) | coordinator |
| EQ-16 *(0.2)* | **Beams by the book** (Ross; Gould, beams) | beam slope within `beams.*` limits and in the direction of the outer notes (flat where SPEC-033's rules say); beam ends sit on, straddle or hang from staff lines so that no white wedge thinner than `beams.minWedge` appears between a beam and a staff line inside the staff; stems in beamed groups no shorter than SPEC-033's minimum; thresholds `[confirm]` C-030-16 (`beams.minWedge` proposed 0.300 sp by SPEC-033, C-033-08; *0.3, R24*) | verified rule goldens; checker on G3 (0 violations) | SPEC-033; M06 |
| EQ-17 *(0.2)* | **Ties and slurs clear and well shaped** (Gould, ties and slurs) | a tie or slur does not touch a notehead, stem, accidental, dot or enclosed articulation it does not end on (clearance `[confirm]` C-030-16); its midpoint does not run along a staff line (gap or clean crossing, `[confirm]`); endpoints at the required gap from their noteheads; height within `slurs.*` / `ties.shape.*` limits | verified rule goldens; checker on G3 | SPEC-033 (tie endpoints), SPEC-036; M06 for ties, M07 for slurs |
| EQ-18 *(0.2; reworded 0.3, R24, from SPEC-035 §5.14, C-035-05)* | **Pages well filled** | every page but a flow's last, a page ended by a stored page break, and a page that SPEC-035-R-83 ended early for a keep-together range or a page turn (which still holds at least `pages.backtrackMinFill`), holds music over at least `pages.minFill` of the height between margins before vertical justification (proposed 0.75 `[confirm]` C-030-16); vertical justification never spreads staff distances beyond `staves.maxJustify` × their natural value; no page has room for the next system unless a user break, lock or keep-together prevents it, or SPEC-035-R-83 chose an earlier end for a keep-together range or a page turn | measured on G3a and G3 of the corpus | SPEC-035; M06 |

**SPEC-030-R-111 Goldens by kind.** Engraving goldens MUST say their kind (SPEC-901 P5): `verified` where the expected value comes from a rule of this or a detailed specification (EQ-03, EQ-04, EQ-06 to EQ-09, EQ-12, EQ-16 to EQ-18) or from font metadata (EQ-01); `owner-reviewed` for the owner's corpus pages after EQ-15; `characterisation` otherwise. A claim that Jubelle's engraving is correct MUST cite only verified or owner-reviewed goldens.

**SPEC-030-R-112 Literature conflicts.** Where the cited sources disagree on a practice (for example the exact spacing proportions, or the side of the stem for articulations in some voices), the owning specification MUST state the alternatives, choose one with its reasoning, and expose the choice as a setting where a musician could reasonably want the other.

### 5.12 Runtime interfaces: SPEC-002 and SPEC-900
*Covers APP-151, APP-152, CND-009, CND-062; SPEC-002 §5.2.2, §5.4, §5.11; SPEC-900 §5.5, §5.7.*

**SPEC-030-R-120 Jobs and snapshots.** Every stage runs in layout jobs on worker threads (W) on immutable snapshots (SPEC-002-R-02, R-35); never on the UI thread. Visible pages are laid out at Interactive priority, the rest of the current layout at Preparation, other layouts at Background (SPEC-002-R-36; ARCH-R-25). Supersession keys and job granularity (per break segment, per system) are SPEC-032's; jobs MUST reach a checkpoint at least every 2 ms (Interactive) or 1 ms (other classes) (SPEC-002-R-38).

**SPEC-030-R-121 Determinism class.** Layout decisions, the layout result's geometry in quanta, the layout warnings and the display-list dump are **D1** (SPEC-002-R-115). Cancellation, caching and parallelism MUST NOT change them (SPEC-002-R-116, R-123, R-125).

**SPEC-030-R-122 Budgets.** The pipeline MUST meet SPEC-900's layout budgets: PB-020 and PB-021 (full layout of ORCH-40×300: first visible page ≤ 300 ms, all pages ≤ 1.5 s median, ≤ 2.0 s p95), PB-022, PB-024, PB-025, PB-026, PB-027, PB-028, PB-028a, PB-029, **PB-030** (joint layout ≤ 1.10 × PB-021, ENG-109; 0.2, R18 m10) and the layout shares of chains 1 to 4 (SPEC-900-R-71: ≤ 10 ms in chain 1, ≤ 6 ms in chain 2, ≤ 15 ms for visible systems in chain 3). SPEC-032 MUST divide each layout share among the stages; this specification's own share (P and the resolver) is set in §8.

**SPEC-030-R-123 Speed never buys a different result.** A faster path (skipped stage, cheaper approximation, early exit) MUST produce the same D1 output as the full path (EQ-14; SPEC-002-R-123).

### 5.13 Answers to cross-specification items
*Each item addressed to "SPEC-030" or "SPEC-03x" in the reviewed specifications, with its answer here or its owner.*

| Item (source) | Answer or assignment |
|---|---|
| SPEC-050-R-45, C-050-03: z-band table | answered: R-19 (with a correction: masks above staff lines; 0.2: masks never hide bands 2 to 4). SPEC-050-R-45's proposed list should be replaced by a reference to R-19 |
| SPEC-050-R-51, C-050-03; M R-213: part roles and derived-key roles | answered: one registry, R-17 and Appendix A |
| SPEC-050-R-53: hit priorities per role | role → hit-priority class in Appendix A; numeric values SPEC-091 |
| SPEC-050-R-25: ink overlap at joins | answered: R-21 (MUST, 32 q); geometry SPEC-033, SPEC-035 |
| SPEC-050-R-106: hint defaults | answered: R-20 |
| SPEC-050-R-106b: which glyphs follow a staff's snap group (notehead snapping) | answered: R-20 (all staff-anchored items, by snap class) |
| SPEC-050-R-11a, SPEC-031-R-76, C-031-11: stretchable glyphs (stretched braces) | answered: R-22 (0.2: nearest SMuFL alternate scaled uniformly, as SMuFL recommends; list empty except `brace` in the no-alternates fallback). Both proposals ("stretched vertically") should change |
| SPEC-050-R-46, R-46a; SPEC-051 C-051-12: erasure masks, clip-out knock-outs | answered: R-19 band 6, R-25 (masks only) |
| SPEC-050-R-92: per-system staff and bar geometry | answered: R-23 |
| SPEC-050-R-121: page colour style value | answered: R-24 |
| SPEC-050-R-34 (C-050-04): block placement order | SPEC-035 (unchanged) |
| SPEC-050-R-32, R-32a, R-42a: segment size, segment hash, annotation scope bookkeeping | SPEC-032 |
| SPEC-031 C-031-03: built-in engraving defaults (R-34) | adopted as proposed, `[confirm]` at the M05/M06 symbol sheets (§5.9) |
| SPEC-031-R-21: variant options list | answered: R-45 |
| SPEC-031-R-30, X-031-01: new style settings (fallback font, music text font, engraving-default overrides, text-style fields) | answered: R-44, R-46 (registry additions; no SPEC-001 change) |
| SPEC-031-R-52: text-style roles of font sets | answered: R-44 (list); kind-specific additions SPEC-037, SPEC-039 |
| SPEC-031-R-74, R-97: stored form of text-style fields and sizes | answered: R-31, R-44; file encoding SPEC-010 |
| SPEC-031-R-33 (C-031-05): derived anchors | SPEC-033, SPEC-037 (unchanged) |
| SPEC-031-R-104: skyline resolution (1/8 sp proposed) | SPEC-034, SPEC-035 and SPEC-038; R-105 requires only that it be conservative (each column takes the extreme of the ink over the whole column) |
| SPEC-031 header, ENG-112: per-font and per-template engraving goldens | SPEC-032's corpus: every M06 engraving golden set runs with each bundled music font; per-template checks are EQ-13 (0.2, R18 m4) |
| SPEC-031 R-102, R-75 items for SPEC-035, SPEC-037 | unchanged |
| SPEC-012 C-12-07: beaming, accidental and stem derivations at M04 | the derivations are S0, the geometry-free **notation resolver** (R-06), owned by SPEC-033 (beams, stems) and SPEC-040 (accidentals). They exist from M06; SPEC-012's stated fallbacks apply until then. *Recommendation to the coordinator:* schedule the S0 resolver as the first M06 task, then re-run SPEC-012's round-trip tests with derivations on |
| SPEC-012-R-53 `force-hide` "needs SPEC-03x accidental rules" | SPEC-040 |
| SPEC-013 C-13-09: spelling service | SPEC-040, called through S0's resolver interface unchanged |
| SPEC-021-R-043: default stem directions of secondary voices | SPEC-033 (S0); SPEC-021's rule (odd voices up, even down) is the input |
| SPEC-021 C-21-12: spelling consistent with step-time entry; reset overrides read as `auto` | SPEC-040 |
| SPEC-021-R-142, C-21-09; M R-058: slash staves; tablature string choice | SPEC-041 |
| SPEC-021 R-150 (C-21-11): fretboard shape catalogue | SPEC-039 |
| M R-147: page-turn suggestions | SPEC-085 |
| M Q-16: element overrides under condensing (offsets relative to which staff?) | SPEC-083. Policy here: an offset is relative to the item's computed position wherever it is presented (M R-121), so it follows the item onto a shared staff; SPEC-083 decides exceptions |
| M review R1 m21: "a player's instruments share one presented staff" | SPEC-080 (presentation of doublings); may need a model field, see P-030-04 |
| SPEC-141 (ENG-055): linked-passage markers take no part in layout | answered: R-107 (and SPEC-050-R-42) |
| SPEC-002-R-119, C-05; SPEC-901 C-901-05; ARCH Q16: the layout quantum | SPEC-032 (this spec adopts 1/1024 sp provisionally, R-30) |
| SPEC-900 Appendix A.6: reference styles for benchmarks | answered: R-90 |
| SPEC-900-R-63, X-20, C-06: both breaking methods' results; first page without whole-score layout | SPEC-034 and SPEC-032 |
| SPEC-900 C-19 (layout share of imports; display documents of unshown layouts) | SPEC-032 |
| ARCH §5.6 Q18 / DN-20: line breaking | stays **open** `[owner]`; SPEC-034 prepares the comparison PDFs (R-90's style) |
| ROADMAP §8 item 2: magnetic layout default | `[owner]` Q-030-03 (G3's "on for new, off for existing" kept provisionally) |

---

## 6. Invariants
- **SPEC-030-INV-01** Every number an engraving stage compares or uses as a parameter is either a registry setting's resolved value, a value derived from settings and font metrics, or a constant listed in the owning specification (DP3).
- **SPEC-030-INV-02** Every resolved value has exactly one source level and one source identity (R-52).
- **SPEC-030-INV-03** No pipeline output is stored in the document (R-05; M R-187).
- **SPEC-030-INV-04** For the same (snapshot, layout, style, fonts, engine version), the layout result is identical (D1), whatever the history, cache state, thread count or platform (DP2).
- **SPEC-030-INV-05** Every printed item has a source key (or `none`), a part role from Appendix A, an ordinal, and one z-band; the item key is unique within its display document (SPEC-050-INV-10).
- **SPEC-030-INV-06** No music glyph is scaled non-uniformly, except `brace` in R-22's no-alternates fallback, which is always reported as a layout warning.
- **SPEC-030-INV-07** No class D item is moved by automatic placement (R-100).
- **SPEC-030-INV-08** Every setting in a score's dictionary is in the registry of the schema version that wrote it, or preserved as unknown (R-84; SPEC-010's unknown-data rules).

## 7. Operations and behaviours
1. **Change a style value** (Style dialog, Properties at score or layout level): one transaction (SPEC-021-R-196); the change summary names the setting IDs; SPEC-032 invalidates only the stages whose style footprint contains them (R-03). An out-of-range value is refused with a message naming the range (R-43).
2. **Override one item** (drag, hide, lock, Properties at item level): writes L1 for that element or derived key; "Use default" removes it (R-53). A locked or dragged item becomes class D (R-100).
3. **Add, edit, reorder, disable an engraving rule**: one transaction each; the rule's setting and value are validated (R-60). Properties shows which items the rule wins for and where a layout value hides it (R-52).
4. **Apply a house style or preset**: one transaction (R-81); a summary lists how many settings and rules changed ("Big band house style applied: 46 settings, 3 layouts").
5. **Save a preset; export or import a style file**: R-83, R-84; import reports unknown and clamped settings by name.
6. **Open a score from an older version**: legacy values inserted for new settings (R-71); notice per R-74 if the owner adopts it (Q-030-02).
7. **Change the music font**: one style edit (`fonts.music`); font-dependent settings set to `font` follow the new font (L6); switching back restores the previous look exactly (ENG-078; SPEC-031-R-35).
8. **Errors and warnings:** layout never fails (R-10); unsatisfiable instructions, overflow and unresolved collisions produce layout warnings with locations, visible in Proofread; registry or style-file problems are load-report entries, never silent.

## 8. Performance and quality targets
| ID | Target | Measured on | Statistic | Limit |
|---|---|---|---|---|
| PT-030-01 | Build of the resolved-style view for one layout (all settings, all rules, all staves) | ORCH-40×300 | median | ≤ 2 ms |
| PT-030-02 | One resolver lookup (setting, element, layout) from a built view | ORCH-40×300 | mean | ≤ 100 ns |
| PT-030-03 | Style edit of one setting outside every stage footprint except S7 (e.g. top or bottom page margin; left and right margins change the available width and so S3, SPEC-032-R-29; *0.3, R24, C-032-10*): layout work outside S7 | ORCH-40×300 | count | 0 stage re-runs before S7 |
| — | Layout budgets PB-020 to PB-029 and chain shares | SPEC-900 | as SPEC-900 | adopted by R-122; divided among stages by SPEC-032 |
| — | Quality goals EQ-01 to EQ-18 | corpus, owner checks | as §5.11 | as §5.11 |

The values of PT-030-01 and PT-030-02 are estimates from the nature of the work (a dictionary of a few hundred settings plus tens of rules, flattened once per snapshot), to be confirmed on RM-W0 at M06 `[confirm]`.

## 9. Test obligations
| Test | Verifies | Kind |
|---|---|---|
| T-030-01 **Registry completeness**: a build check that every setting read by engine code is in the registry and every registry entry has all descriptor fields of R-41 (static scan plus a run-time read log on the corpus) | R-40, R-41, INV-01 | build check |
| T-030-02 **Style footprint honesty**: for each stage and each setting not in its footprint, changing the setting leaves the stage's output unchanged; for each setting in it, the stage style hash changes (property test over random settings and corpus bars) | R-03 | property |
| T-030-03 **Resolver precedence**: a table-driven test with one case per pair of levels (L1–L7) and per rule-scope pair, checking value, source level, source identity and shadowed list | R-50 to R-53, R-61 | verified |
| T-030-04 **Use default** removes the level's value and undo restores it exactly | R-53 | G2 command case |
| T-030-05 **Validation**: out-of-range writes refused by commands and clamped with a report on load and style-file import; unknown settings preserved | R-43, R-84 | verified |
| T-030-06 **Old scores keep their look**: files written by schema version n opened by n+1 (with a new setting and a changed default added in the test registry) produce identical G3 | R-70, R-71, DP6 | verified |
| T-030-07 **Apply house style / preset**: only defined settings change, provenance recorded, music and overrides untouched, one undo step | R-81 | G2 |
| T-030-08 **Determinism of layout**: G3 and G3a identical across Windows and macOS, 1 to 64 threads, with and without caches, after cancellation | R-121, INV-04, EQ-10 | D1 parity |
| T-030-09 **Incremental = from scratch** after random edit sequences (style edits included), and layout twice = once | EQ-11, R-106 | property |
| T-030-10 **S0 stands alone**: the notation resolver called for a range gives the same S0 output as the full pipeline, and needs no font loaded | R-06 | verified |
| T-030-11 **Item identity**: every item has a registry role, unique item keys, ordinals independent of thread count | R-16, R-17, INV-05 | D1 |
| T-030-12 **Z-bands and masks**: paint order sorted by band; every erasure mask lies above the staff lines it covers and below its text; no emitted mask intersects ink of bands 2 to 4 (an injected text-on-notehead collision is reported and its mask dropped) | R-19, R-108 | verified on G3 |
| T-030-13 **Uniform scale and braces**: no music glyph run with a non-similarity transform, except `brace` in R-22's fallback with its warning; braces of 1 to 10 staves use the nearest alternate, uniformly scaled | R-22, INV-06, EQ-01 | G3 scan (with SPEC-031 T-031-16) |
| T-030-14 **Joins**: every listed join overlaps by ≥ 32 q | R-21 | verified on G3 |
| T-030-15 **Overlap checker**: detects each injected overlap (SPEC-901-R-74 defects plus a moved accidental, a dynamic on a lyric, a tuplet number on a slur); reports none on intended contacts | R-104, EQ-02 | verified |
| T-030-16 **Class D never moves**: with random manual offsets and locks, S6 leaves them in place and moves others around them | R-100, INV-07 | property (M07) |
| T-030-17 **Quality goals report**: EQ-03 to EQ-09 and EQ-16 to EQ-18 measured on the corpus, reported per goal with pass counts | §5.11 | report |
| T-030-18 **Owner checks** M06 to M08 per SPEC-901-R-112 | EQ-15 | owner |
| T-030-19 **Resolver performance**: PT-030-01 to PT-030-03 | §8 | benchmark |
| T-030-20 **Style-file reader fuzzing** (SPEC-901 §5.13): no crash, no hang, every rejection or clamp reported | R-84, R-43 | fuzz |
| T-030-21 *(0.2)* **Layout defaults**: apply a house style, then add a player: the new part has the house style's part defaults; the house-style file is absent during the test | R-85 | G2 |
| T-030-22 *(0.2)* **Fallback table versioning**: with a test registry holding fallback tables 1 and 2 and a font lacking a key, a score saved with table 1 lays out identically (G3) after the engine's default moves to table 2; a new score uses table 2 | R-76 | verified |
| T-030-23 *(0.2)* **Resolver: staff overrides and settled order**: a part's layout override beats an instrument-scoped rule and the rule is listed as shadowed; a staff's distance override reports L1 "Set on this staff (in this layout)" | R-50, R-51 | verified |

## 10. Open questions

### 10.1 For the owner `[owner]`
- **Q-030-01** *Withdrawn in 0.2 (review R18 M1):* the order of a layout's own settings and engraving rules is the one in SPEC-001, which you approved (a part's own setting wins; the Properties panel shows a rule that is being overridden). It was settled technically from the architecture and from the precedence you chose yourself for articulation playback (R-51); it needs no decision from you.
- **Q-030-02 Engraving improvements and your existing scores.** When a later version of Jubelle engraves something better in a way that can't be offered as a setting (for example, a better spacing method), should your existing scores (a) get the improvement when you open them, with a one-time notice "some systems may move" (proposed; costs nothing extra to build), or (b) keep the old engraving until you switch the improvement on (closest to your rule that existing scores keep their look, but every such improvement then has to keep the old method working beside the new one, release after release)? Corrections of real errors (collisions, wrong symbol sizes) would apply in both cases.
- **Q-030-03 Magnetic layout and collision avoidance default** (ROADMAP §8 item 2). You approved "on for new scores, off for existing scores" on 15 Nov (G3); an earlier plan said "off by default at first". Proposed: on for new scores, including scores imported from MusicXML or MIDI; off only for Jubelle Next files saved before the feature existed. Is that right?
- **Q-030-04 Line breaking** (DN-20) stays open as before: you will compare PDFs of each method on your own charts at M06.

### 10.2 Items to confirm `[confirm]`
| ID | Item | Where settled |
|---|---|---|
| C-030-01 | Provisional defaults in §5.9 (staff height, cue, grace and small-staff scales, margins, spacing ratio, built-in line weights) | owning specs; owner M05/M06 symbol sheets and PDFs |
| C-030-02 | Rounds of S6 → S5 re-runs (proposed 2; SPEC-035-R-46 adopts 2, *0.3*) | SPEC-038 |
| C-030-03 | Priority of kinds not named in G3 (R-101) | SPEC-038 |
| C-030-04 | Clearances per pair class; intended-contact tables | SPEC-033, SPEC-038 |
| C-030-05 | Braces (R-22): alternate names confirmed from SMuFL 1.3 in 0.2; the no-alternates fallback (√ rule) still to confirm | SPEC-031 (C-031-01), SPEC-035, owner symbol sheet |
| C-030-06 | Time-signature size variants against SMuFL set types (R-45) | SPEC-033, SPEC-031 |
| C-030-07 | Rule scope for cross-staff notes (R-61) | SPEC-038 |
| C-030-08 | Snapshot-only thresholds replacing hysteresis (R-106) | SPEC-038 |
| C-030-09 | EQ-05 stretch limits (calibration on the corpus and the owner's charts) | SPEC-034, M06 |
| C-030-10 | Preset application: replace or add rules (R-81); which templates take the user's default style (R-82) | SPEC-038, SPEC-099 |
| C-030-11 | Dormant overrides on layout-dependent ordinals: what the user sees (R-18) | SPEC-036, SPEC-094 |
| C-030-12 | PT-030-01, PT-030-02 measured at M06 | SPEC-032 |
| C-030-13 | The quantum (R-30) — *answered (0.3, R24):* SPEC-032-R-01 adopts 1/1024 of the reference staff space, in agreement with SPEC-050-R-01 | — (closed) |
| C-030-14 | Literature numbers quoted from memory: review R18 is confident of the octave stem rule (3.5 sp), sub-linear spacing, beam sit/straddle/hang practice and dynamics placement; staff heights by rastral size, cue and grace sizes, the √2 starting ratio and the built-in line weights remain to check against the cited books | owning specs, when the books are available |
| C-030-15 *(0.2)* | `brackets.braceMaxWidth` default and the no-alternates fallback (R-22); *0.3:* SPEC-035 proposes 1.5 sp and does not adopt `braceFlat` (SPEC-035 §5.14) | owner M05/M06 symbol sheet |
| C-030-16 *(0.2)* | Thresholds of EQ-16 to EQ-18 (`beams.minWedge`, slur and tie clearances, staff-line gap, `pages.minFill`, `staves.maxJustify`); *0.3:* proposed `beams.minWedge` 0.300 sp (SPEC-033), `pages.minFill` 0.75 and `staves.maxJustify` 1.5 (SPEC-035) | SPEC-033, SPEC-035, SPEC-036; calibrated at M06/M07 |

### 10.3 Proposed changes to SPEC-001 (for the owner; none needed for M06)
SPEC-001 v0.4 is approved (OD-901); these are proposals only, each needing the owner's approval before SPEC-001 changes. *(0.4, A-XREF-3.)* Outcome: P-030-01 and P-030-02 were approved (OD-911) and are applied in SPEC-001 v0.5 (M R-145, R-146; Approved (owner), OD-912); P-030-03 needed no change; P-030-04 is deferred by the owner (SPEC-001 §12, S-04).
- **P-030-01 Layout scope on engraving rules.** Add an optional **layout scope** to an engraving rule (all layouts, full score only, parts only, or listed layouts), so that a rule such as "in parts, brass dynamics are placed higher" is possible without a layout-wide override. Useful under the settled order of R-51. *Reason:* R-51's mitigation.
- **P-030-02 Provenance for house styles.** M R-146 records `appliedPreset` for engraving presets only. Generalise it to an **applied-style record** with a kind (engraving preset, house style, style file), name, ID, version and date, so "Where does this value come from?" can say "Score style (from Big band house style v3)".
- **P-030-03 None for the style settings of SPEC-031.** For clarity: new settings are registry additions (R-46); SPEC-001 needs no change for them.
- **P-030-04 Doublings on one staff** (review R1 m21): if SPEC-080 finds that whether a player's instruments share one presented staff must be stored, a per-player presentation field would be added then.

## 11. Change log
| Version | Date | Change |
|---|---|---|
| 0.1 | 9 Dec 2026 | First draft (session `2026-12-09-A-SPEC-030-engraving-overview-style`). |
| 0.2 | 9 Dec 2026 | Review R18 (fresh agent, not the author; `reviews/SPEC-030-review-R18.md`): 0 Blocker, 10 Major, 18 Minor. **Majors applied:** M1 SPEC-001 Q-21 settled (R-51 rewritten; R-50 note replaced; Q-030-01 withdrawn; §0 item 3; P-030-01); M2 new R-11 (stage leads, sub-step order of S0 and S4) and multi-bar rest grouping in S0 (R-01, R-02); M3 unit conversion through SPEC-031's E (R-31) and descriptor item 12 `scale` (R-41); M4 new R-76 (`engraving.fallbackTable`); M5 new R-85 (`layoutDefaults.*`), R-47, R-81, namespace table; M6 EQ-04 and EQ-05 amended, new EQ-16 to EQ-18, `spacing.durationRatio` meaning; M7 R-22 braces scaled uniformly per SMuFL 1.3, INV-06; M8 masks never hide bands 2 to 4 (R-19, R-104); M9 staff overrides are L1, layout instructions are not settings (after R-50); M10 new R-109 (obstacles, base positions, rule-settled relations). **Minors applied:** m1, m2 (R-20, Appendix A), m4 (§5.13 ENG-112), m5 (Q-030-02), m6 (R-90), m10 (R-122 PB-030), m12 (EQ-03), m13, m15 (C-030-05), m18 (T-030-12, T-030-13, T-030-17, new T-030-21 to T-030-23); new C-030-15, C-030-16; C-030-14 updated. Requirement numbering unchanged; new IDs only. Status set to **Reviewed (agent)**. |
| 0.3 | 10 Dec 2026 | Review R24, combined engraving consistency pass (`reviews/CONSISTENCY-review-R24.md`): follow-ups of reviews R19 to R23 applied. Stage table S4 row and R-02: courtesy clefs, keys and meters at system ends owned by SPEC-034, staff lines under them by SPEC-035 (C-034-03, C-035-05); R-02: beamed stem lengths in S4, unbeamed in S1 (C-033-10); R-03: stage style hash over resolved values after `font` resolution and conversion to quanta (C-032-16); R-06: no font-dependent setting in S0's footprint (C-032-16); R-11: the lead declares the unit, SPEC-032-R-10 follows; tie directions in S0 (3), tie endpoints in S4 (2), SPEC-036 may adjust them in S4 (4), courtesy items in S4 (1) (R21 m6); §5.9: `spacing.durationRatio` meaning, `spacing.quarterSpace` 3.500, `spacing.minimumGap` 0.250, `breaking.method` note (C-034-04 stays `[confirm]`), `accidentals.courtesy.enabled` default false provisional until Q-040-01, `preset` gains `custom` (C-040-11), `brackets.braceMaxWidth` 1.500 proposed, a note on the detailed specifications' appendices (`spacing.noteToBarline`, `pages.firstPageSide`); EQ-16 `beams.minWedge` 0.300 proposed; EQ-18 reworded as SPEC-035 §5.14; PT-030-03 top and bottom margins only (C-032-10); Appendix A: SPEC-033 Appendix B's roles (C-033-11); R-30 and C-030-02, C-030-13, C-030-15, C-030-16 updated. Requirement numbering unchanged; no owner question changed. Status stays **Reviewed (agent)**. |
| 0.4 | 12 Dec 2026 | Consistency revision, session A-XREF-3 (fresh agent; OD-912). Follow-ups from review R25 of SPEC-001 v0.5 (§4), nothing else: R-81: provenance is an applied-style record appended in the applying transaction (M R-146; was `appliedPreset`); R-52: the provenance shown is the newest applied-style record, with no per-value attribution and no pruning (SPEC-001 Q-30); R-51 and R-61: a rule's layout scope only filters and does not affect precedence; a rule with an empty layout set is kept, applying nowhere (M R-145, SPEC-001 Q-29); §10.3: P-030-01 and P-030-02 marked applied, P-030-04 deferred (OD-911); header: depends on SPEC-001 v0.5. Consistency with SPEC-001 v0.5 (OD-912); confined to cross-reference items, status unchanged. |

---

## Appendix A. The part-role registry (initial)
Columns: **role**; **kinds** (element kinds it applies to); **D** = derived item (addressed by derived key, M R-213), with **ordinal** S = stable (from stored identities) or L = layout-dependent; **band** (R-19); **snap** (R-20: `staff` = staff-anchored; `x` = snap-x rectangle; `y` = snap-y rectangle; `–` none); **hit** class (H1 highest … H4 lowest, `–` not hittable; numeric values SPEC-091); **mob** = mobility class (R-100); **ovr** = overrides accepted (O offset, H hide, K keep-position lock, S shape). Detailed specifications extend this table; entries are never removed or renamed, only marked "retired".

| Role | Kinds | D / ordinal | Band | Snap | Hit | Mob | Ovr |
|---|---|---|---|---|---|---|---|
| `staffLine` | staff in a system | D / S (staff, system's first bar) | 1 | y, staff | H4 | A | – (line count is a staff override, M R-120) |
| `ledgerLine` | note | – | 1 | y, staff | – | A | – |
| `barline` | bar | D / S (bar ID, staff group) | 2 | x | H3 | A | – |
| `bracket`, `brace`, `subBracket` | staff group | D / S (group, system's first bar) | 2 | x (bracket straight part) | H3 | A | O |
| `systemDivider` | system | D / S | 2 | – | H3 | C | O, H |
| `notehead` | note | – | 3 | staff | H1 | A | H |
| `stem` | chord | – | 3 | staff (no x snap, R-20) | H3 | A | S (length), H (hide; *0.3, R24, from SPEC-033 Appendix B*: a hidden stem has no flag and is not beamed, SPEC-033-R-23 item 6) |
| `tie` *(0.3)* | note (tie forward) | D / S (note ID, 0): handle for the whole tie's direction | – (not printed; segments are `tieSegment`) | – | – | B | placement (above/below) |
| `restLedger` *(0.3)* | rest | – | 1 | y, staff | – | A | – |
| `keyCancellation` *(0.3)* | key change | – | 3 | staff | H2 | A | H |
| `noteheadParenthesis`, `accidentalEnclosure` *(0.3)* | note | – | 3 / 4 | staff | – | A | – |
| `beamHook` *(0.3; part of `beam`)* | beam group | D / S (first event of group, level, event) | 3 | staff | H3 | A | – |
| `flag` | chord | – | 3 | staff | H3 | A | – |
| `beam` | beam group | D / S (first event of group) | 3 | staff | H3 | A | S (slope) |
| `rest` | rest | – | 3 | staff | H1 | A | O (vertical) |
| `multiBarRest`, `multiBarRestNumber` | layout, bars | D / S (start bar ID) | 3 / 7 | staff | H2 | A / C | O, H |
| `clef`, `courtesyClef` | clef / break | – / D S (bar ID, staff) | 3 | staff | H2 | A | H |
| `keySignature`, `courtesyKey` | key / break | – / D S | 3 | staff | H2 | A | H |
| `timeSignature`, `courtesyTime` | meter / break | – / D S | 3 | staff | H2 | A | H |
| `tremoloStroke` | chord | – | 3 | staff | H3 | A | – |
| `accidental` | note | – | 4 | staff | H2 | A | H |
| `augmentationDot` | note | – | 4 | staff | H3 | A | – |
| `graceSlash` | grace chord | – | 4 | staff | – | A | – |
| `articulation`, `ornament` | attachment | – | 4 | staff | H2 | B | O, H, K |
| `fingering`, `stringNumber` | attachment | – | 4 | – | H2 | B | O, H, K |
| `tupletBracket`, `tupletNumber` | tuplet | D / S (tuplet ID) | 5 / 7 | – | H3 / H2 | B | O, H |
| `tieSegment` | tie | – / L (system order) | 5 | staff | H3 | B | S |
| `slurSegment` | slur | – / L | 5 | staff (both ends on one staff), else – | H3 | B | S, O |
| `hairpinSegment`, `lineSegment` | spanner | – / L | 5 | – | H3 | C | O, K |
| `erasureMask` | owner item | – | 6 | – | – | – | – |
| `text`, `dynamic`, `tempo`, `rehearsalMark`, `chordSymbol`, `lyricSyllable`, `lyricExtender`, `fretboard` | attachment | – | 7 | – | H2 | C | O, H, K |
| `barNumber` | bar | D / S (bar ID) | 7 | – | H2 | C | O, H, K |
| `instrumentName` | staff, system | D / S (staff, system's first bar) | 7 | – | H2 | C | O, H |
| `instrumentChangeLabel`, `toInstrumentWarning` | instrument change | D / S (record ID) | 7 | – | H2 | C | O, H, K |
| `cueLabel` | cue spanner | D / S | 7 | – | H2 | C | O, H, K |
| `condensingLabel` | condensing group, phrase | D / S (group, Position) | 7 | – | H2 | C | O, H, K |
| `frameText`, `frameImage` | frame item | – | 8 | – | H2 | – (fixed by the frame, R-107) | O |

The derived roles listed are those M R-213 names as examples plus the M06 elements; SPEC-033 to SPEC-041 and SPEC-080 to SPEC-085 complete the list for their elements `[confirm]`. *0.3, R24:* SPEC-033 Appendix B's additions are entered above (C-033-11); SPEC-034, SPEC-035 and SPEC-040 add no role beyond those listed.

## Appendix B. Requirement-to-inventory traceability
| Requirements | Inventory |
|---|---|
| R-01 to R-11 | ENG-002, ENG-041, ENG-036, ENG-093 (R-11 grouping), NOT-084, APP-152 |
| R-15 to R-25 | ENG-010, ENG-052, ENG-112, BUG-002 (R-22) |
| R-30 to R-33 | ENG-001, BUG-002 |
| R-40 to R-47, R-90 | ENG-054, ENG-057, ENG-078, ENG-024 |
| R-50 to R-54 | APP-143, ENG-052 |
| R-60 to R-63 | ENG-022, ENG-042, ENG-043, ENG-045 |
| R-70 to R-76 | ENG-053, ENG-051 |
| R-80 to R-85 | ENG-023, ENG-044, ENG-082 |
| R-100 to R-109 | ENG-005, ENG-046 to ENG-052, ENG-055, ENG-056, ENG-089, APP-050 |
| R-110 to R-112 | ENG-021, ENG-083 to ENG-101, ENG-109, ENG-112 |
| R-120 to R-123 | APP-151, APP-152, CND-009, CND-062 |
