# SPEC-032: Engraving pipeline, caching and incremental layout

| Field | Value |
|---|---|
| ID | SPEC-032 |
| Title | Engraving pipeline, caching and incremental layout: running the stages of SPEC-030 as pure, cached units; the layout quantum; dependency tracking and invalidation from change summaries; line-break stabilisation under both DN-20 policies; caches, keys, sharing, memory bounds and eviction; the incrementality guarantee; scheduling of layout jobs (visible first, cancellation, single-threaded mode, page and continuous views); determinism; the division of SPEC-900's layout budgets among stages; test obligations |
| Status | **Reviewed (agent)** |
| Version | 0.2 |
| Date | 9 Dec 2026 |
| Authoring session | `sessions/2026-12-09-A-SPEC-032-layout-pipeline.prompt.md` (fresh specification agent) |
| Reviewers | R19 (`reviews/SPEC-032-review-R19.md`, 9 Dec 2026): 1 Blocker, 8 Major, 11 Minor, all applied in 0.2 |
| Roadmap | order 18; milestone **M06** ("caching and region invalidation; visible-first scheduling; determinism quantisation"; exit: incremental = from-scratch after random edit sequences, ORCH-40×300 full layout ≤ 2 s, single-edit relayout ≤ 8 ms p95) |
| Depends on | SPEC-030 v0.2 (stage table R-01, leads and sub-step order R-11, stage contract R-03, R-04, R-06, R-54, §5.12); SPEC-001 v0.4 **Approved (owner)** (§5.13, §8.2, §8.4, §8.7, §9); SPEC-002 v0.2 (§5.2, §5.4, §5.11, §5.12, §5.14); SPEC-020 v0.3; SPEC-031 v0.3 (§5.17, §5.19); SPEC-050 v0.3 (§5.4, §5.6 to §5.8); SPEC-141 v0.3 (R-72, R-93); SPEC-900 (§5.6.2, §5.6.6, §5.6.8, §5.7); SPEC-901 (R-27 to R-29, R-54, R-55); ARCH §5.6 (ARCH-R-24 to R-27), Q16, Q18 |
| Feeds | SPEC-033, SPEC-034, SPEC-035, SPEC-038, SPEC-040 (the contracts of §5.10), SPEC-082, SPEC-083 (condensing rounds), SPEC-080 (other layouts), SPEC-091 (visible region, pending pages) |
| Inventory items covered | **Primary:** APP-152 (only affected systems recomputed), ENG-051 (steadiness: no creep, only affected systems move, laying out twice changes nothing; incremental side), ENG-041 (independent engine: pipeline framework), APP-151 (editing ahead of background layout), CND-063 (incremental = from scratch, layout side), CND-062 (bounded rounds, framework side). **Budgets and runtime side:** APP-031, BUG-032, APP-032, APP-153, APP-150 (cache budgets per profile), APP-034 (single-threaded mode), APP-008 (page and continuous views: layout side), ENG-013 (layout of parts: scheduling and sharing), ENG-109 and CND-009 (shares only), ENG-112 (golden corpus per music font, SPEC-030 §5.13), ENG-055 (link markers trigger no layout). |

## 0. Summary for the owner (plain language)

SPEC-030 fixed the copyist's order of work: decide the notation, draw the symbols, space each bar, choose the systems, finish each system, stack the staves, avoid collisions, fill the pages. This document says **how Jubelle does that work quickly and safely after every edit**:

1. **Each step works on small pieces and remembers its results** (a bar of one staff, a bar across the score, a system, a page). After an edit, Jubelle works out exactly which pieces your change can have affected, redoes only those, and stops spreading the work as soon as a redone piece comes out the same as before (§5.3, §5.4).
2. **The result never depends on what you did before.** The page you see after a hundred edits is identical to the page Jubelle would draw if you closed and reopened the score. This is tested automatically on hundreds of thousands of random edit sequences (§5.7, §9).
3. **What you are looking at comes first.** The pages on screen are laid out before anything else; the rest of the score, and your parts, follow in the background and never slow your typing. Work made out of date by a newer edit is abandoned at once (§5.8).
4. **Line breaking:** both candidate methods you will compare at M06 (DN-20) are supported behind one setting. Either way, an edit never moves a system outside the stretch between your own fixed breaks; with "stability first", it never moves a system before the one that holds the edited bar. Even with "best spacing", Jubelle stops recomputing as soon as the systems after the edit come out the same, so typically only a few systems near the edit move (§5.5).
5. **Memory stays bounded.** Remembered results have a fixed budget (about 200 MB for a 40-staff, 300-bar score); under memory pressure, the least useful ones are dropped and recomputed when needed, which may cost speed but never changes the result (§5.6).
6. **Speed:** a one-note edit re-lays out in at most 8 ms on the 40-staff reference score (§8), the M06 goal.

Questions for you are in §10.1: how the continuous (scroll) view spaces staves, and whether parts are prepared in the background. DN-20 (line breaking) stays yours, as before. No change to the approved score model (SPEC-001) is needed (§10.3).

---

## 1. Scope and non-goals

### 1.1 Scope
1. The layout quantum's final value (§5.1).
2. Running the stages of SPEC-030-R-01: units, their inputs and outputs as data, purity, records, sub-step order (§5.2).
3. Change intake from SPEC-001 change summaries (and SPEC-020 undo, redo and history jumps, which are ordinary commits) (§5.3).
4. Dependency tracking and invalidation, including style, fonts, layout instructions, linked passages, condensing and prefix-dependent values (§5.4).
5. Line-break and page-break stabilisation after an edit, under every `breaking.method` (§5.5).
6. Caches: content, keys, sharing between layouts, memory bounds, eviction (§5.6).
7. The incrementality guarantee, stable identity and the layout delta that SPEC-050's damage is computed from (§5.7).
8. Scheduling on SPEC-002's executor (§5.8); determinism (§5.9).
9. The contracts that SPEC-033, SPEC-034, SPEC-035, SPEC-038, SPEC-040 and SPEC-082 must meet so that their algorithms plug in (§5.10).
10. Division of SPEC-900's layout budgets and shares among stages (§8); test obligations (§9).

### 1.2 Non-goals (and where they go)
| Topic | Where |
|---|---|
| Stage algorithms: spelling, beaming, stems, shapes, spacing, breaking costs, vertical and page layout, collisions | SPEC-040, SPEC-033, SPEC-034, SPEC-035, SPEC-038 |
| Stage table, owners, sub-step order, style model, resolver, item roles, z-bands, quality goals | SPEC-030 (used, not redefined) |
| Display-list format, assembly, damage computation, tiles | SPEC-050 (this spec supplies the layout delta, R-52) |
| Condensing classification and presentation | SPEC-082, SPEC-083 (this spec fixes the round framework, R-31) |
| Layouts other than the full score, page-turn tools | SPEC-080, SPEC-084, SPEC-085 |
| Executor, snapshots, memory governor | SPEC-002 (used) |
| What the canvas shows while pages are pending | SPEC-091 |

### 1.3 Inventory coverage by section
| Section | Items |
|---|---|
| §5.1 Quantum | ENG-001 (via ARCH-R-26) |
| §5.2 Running the stages | ENG-041, ENG-002 (frame) |
| §5.3–§5.4 Intake and invalidation | APP-152, BUG-032, ENG-051, ENG-055, CND-009 |
| §5.5 Breaks | ENG-051, DN-20 |
| §5.6 Caches | APP-032, APP-150, APP-153, ENG-013 |
| §5.7 Incrementality | CND-063, ENG-051, APP-152 |
| §5.8 Scheduling | APP-151, APP-031, APP-008, APP-034, ENG-013 |
| §5.9 Determinism | ENG-051, CND-062 |
| §8 Budgets | APP-031, BUG-032, ENG-109, CND-009, APP-153 |

## 2. Inputs used
**Owner's requirements:** `inputs/user/2026-11-14 Requirements (authoritative).md` §1 ("Reduce unnecessary engraving recalculations"); `inputs/user/2026-12-01 Jubelle Next - Begin the Independent Development Process.md` (engraving and layout list). **Screened:** `inputs/screened/feature-brief.md` (FB) §M (editing ahead of background work), §R ("collision avoidance and rules only on the systems an edit touches"), §W item 3 and §AA (steadiness: no creep, only affected systems move); `inputs/screened/condensing-requirements.md` (CR) "Layout interaction" (bounded passes, default 3; staff set fixed per system), goals and tests (CND-009, CND-062, CND-063).
**Decisions:** `DECISIONS.md` DN-20 (line breaking, open), Part 3 OD-901 (SPEC-001 v0.4 approved).
**Repository:** as listed under "Depends on"; `ROADMAP.md` §M06; `FEATURE_INVENTORY.md` (IDs cited).
**Public literature (restated in our own words):** U. A. Acar, *Self-Adjusting Computation* (PhD thesis, Carnegie Mellon University, 2005) and M. A. Hammer et al., "Adapton: Composable, Demand-Driven Incremental Computation" (*PLDI* 2014): change propagation over a recorded dependency graph; A. Mokhov, N. Mitchell and S. Peyton Jones, "Build Systems à la Carte" (*ICFP* 2018): verifying traces and **early cutoff**; D. E. Knuth and M. F. Plass, "Breaking Paragraphs into Lines" (1981) and W. Hegazy and J. Gourlay, "Optimal line breaking in music" (1987): the dynamic programme whose incremental form §5.5 uses; R. Šrámek, B. Brejová and T. Vinař, "On-line Viterbi algorithm for analysis of long biological sequences" (*WABI* 2007): survivor-path merging, used for the first page (R-66; added in 0.2 by review R19); P. M. Fenwick, "A New Data Structure for Cumulative Frequency Tables" (*Software: Practice and Experience*, 1994): prefix sums under point updates; A. Muthitacharoen, B. Chen and D. Mazières, "A Low-bandwidth Network File System" (*SOSP* 2001): content-defined chunking (SPEC-050-R-32a); G. L. Steele, D. Lea and C. H. Flood, "Fast Splittable Pseudorandom Number Generators" (*OOPSLA* 2014): the SplitMix64 mixing function; R. D. Blumofe and C. E. Leiserson (1999): work stealing (through SPEC-002).
**No web pages were fetched.** No notation program's source, internals or documentation was used; nothing here describes how any other program lays out music.

## 3. Design principles (the reasoning)
- **IP1. Layout is a function; caching is memoisation of its pieces.** SPEC-030 DP2 makes the layout a pure function of (snapshot, layout, resolved style, fonts, engine version). Any piece of that function whose inputs are unchanged may be reused, and nothing else may be. So the whole design reduces to two questions per piece: *what exactly did it read?* and *has any of that changed?* This is the model of self-adjusting computation and of build systems with verifying traces (Acar; Mokhov et al.), applied to engraving.
- **IP2. Record what was read, not what might be read.** Each cached result carries a **trace**: the identities and stamps of the inputs it actually read. Validity is checked against the trace, so a stage that reads a neighbour bar only sometimes (a tie into the next bar, a cross-staff beam) is invalidated exactly when that read matters. Declared **reach** bounds (R-23) keep the search for candidates local.
- **IP3. Early cutoff stops the ripple.** When a recomputed result equals the old one, nothing downstream of it is dirtied. This is what turns "a key signature change at bar 1" into "re-spell until the first bar whose outgoing state is unchanged", and an edited bar whose width did not change into "no line breaking at all".
- **IP4. No memory of earlier layouts in any decision.** Caches decide only *whether* to compute, never *what* is computed. Iterative rounds (condensing ↔ breaking, S6 → S5) always start from the same canonical state as a fresh layout, never from the previous revision's answer (SPEC-030-R-106). This is what makes "incremental = from scratch" true by construction and testable.
- **IP5. Exact answers from cheap bounds.** Where a global decision (a page break) depends on expensive data (finished system heights), it is first tried with conservative lower and upper bounds; exact data is computed only where the bounds do not decide. The decision is the same as with exact data (SPEC-030 DP8's principle applied to scheduling).
- **IP6. Work ordered by what the user sees.** The scheduler computes the dependency cone of the visible pages first and everything else later, cancelling work that a newer snapshot has made unnecessary (ARCH-R-25; SPEC-002 §5.4).

## 4. Concepts and definitions
| Term | Meaning |
|---|---|
| **Layout state** | For one (document, layout), the immutable set of cached stage results that describe the layout of one snapshot revision, indexed by unit. Published by handle like a snapshot (SPEC-002-R-30). |
| **Unit** | The piece of work one stage does at a time, equal to the stage's cache unit (SPEC-030-R-03): staff-bar, bar, mmrest run, break segment, system, segment (continuous view), page, block (§5.2 table). |
| **Unit identity** | Data-defined name of a unit: (staff ID, bar ID), bar ID, (flow ID, first bar ID) and so on. Never an index that shifts when bars are inserted, except where the unit is itself positional (pages). |
| **Input unit** | A piece of the snapshot or of the layout's stored data that a stage reads: the content of one staff-bar, the bar map entry of one bar, one layout instruction, one per-staff override, the style values of one footprint in one scope, the font faces of one role, one frame or page template. |
| **Stamp** | For an input unit, the document revision (or, for environment inputs, the environment epoch) at which it was last marked changed (§5.3). Stamps decide cache validity; they never feed a layout output. |
| **Context** | A small value carried from one unit to the next in musical order (e.g. the S0 state at a bar's start: clef, key, meter grouping, carried accidentals, open ties). A unit reads its **entry context** and produces an **exit context**. |
| **Trace** | The record attached to a cached result: every input unit read (with its stamp), every context and every **part** of an earlier-stage result read (with its **changed-at stamp**, R-14; *0.2, R19 M3*), the stage style hash (SPEC-030-R-03), the **font footprint hash** (R-25), the scale inputs read (R-25a) and the engraving revision. |
| **Part** | A named piece of a unit result with its own changed-at stamp, so that dependants that read one piece are not invalidated by a change in another (R-14). |
| **Changed-at stamp** | For a result part: the (revision, environment epoch) at which its canonical bytes last changed (R-27). Decides validity of dependants; never feeds an output. |
| **Environment** | The inputs of layout that are not document data: the document's font resolution (SPEC-031-R-56) and any other value a stage may read from outside the snapshot (R-25a). It changes by advancing the document's **environment epoch** (R-21; *0.2, R19 M5*). |
| **Valid** | A cached result is valid for a revision if every entry of its trace is unchanged at that revision. |
| **Dirty** | Possibly invalid; to be checked or recomputed. |
| **Early cutoff** | Stopping the propagation of dirtiness when a recomputed result is equal (R-27) to the result it replaces. |
| **Reach** | The declared maximum distance, in bars or units, between a unit and anything it may read (R-23). |
| **Plan** | The set of units to recompute for one target revision and its order, built from the change intake (§5.8). |
| **Layout delta** | For a newly published layout state: the blocks re-emitted, the pages whose placements changed, the pages still pending (R-52). |
| **Prefix value** | A derived value at a point that depends on everything before it in the flow or layout: displayed bar numbers, automatic rehearsal labels, page numbers and sides, the x offset of a continuous-view segment. |
| **Bounds** | Conservative lower and upper limits of an expensive value (a system's height) computed from cheaper results (R-43). |
| **Round** | One pass of a bounded re-run of earlier stages with an extra input (SPEC-030-R-04). |

---
## 5. Normative requirements

Requirement IDs are `SPEC-032-R-nn`. "M R-nnn" abbreviates SPEC-001-R-nnn; "RT-nnn" SPEC-002-R-nnn; "S-030-R-nn" SPEC-030-R-nn.

### 5.1 The layout quantum
*Answers ARCH Q16, S-030 C-030-13, SPEC-050 C-050-02, SPEC-901 C-901-05, RT-119's `[confirm]`.*

**SPEC-032-R-01 Quantum.** The layout quantum MUST be **1/1024 of the layout's reference staff space** (S-030 §4; SPEC-050-R-01). All layout geometry from S1 onwards and every quantity a decision compares (RT-119) MUST be a signed integer in quanta, converted once from exact values (S-030-R-31, SPEC-031-R-126). *Reasoning:* (1) at the largest common staff space (about 2 mm, rastral 0), 1 q ≈ 2 µm, a fifth of the dot pitch of a 2 400 dpi imagesetter, so no visible position is lost; (2) a power of two makes sp ↔ q exact for every binary fraction of a staff space down to 1/1024 and keeps SPEC-031's em size E = 4 096 × f integer for common factors; decimal thousandths (S-030-R-31) convert as v × 128 / 125, exact only when 125 divides v, and are otherwise rounded once by S-030-R-31 *(0.2, R19 m4)*; (3) block-local coordinates within ±2³⁰ q (SPEC-050-INV-01) give ±1 048 576 sp per block, far beyond any system or continuous-view segment (R-62 caps a segment at 2 048 sp), so 32-bit storage suffices within a block and 64-bit arithmetic is needed only for cumulative prefix sums (R-63); (4) the three specifications already written for it (SPEC-030, SPEC-031, SPEC-050) need no change.

### 5.2 Running the stages
*Covers ENG-041, ENG-002 (frame). Builds on S-030-R-01, R-03, R-04, R-06, R-11; does not change them.*

**SPEC-032-R-10 Units per stage.** Each stage of S-030-R-01 MUST be run per unit as follows. The cache unit of each stage is declared by its lead (S-030-R-03, R-11); the table states the units this framework supports and the identities it uses, and when a lead declares a different unit or further reads, this table MUST be amended to follow the lead's declaration (R-70).

| Stage (sub-step) | Unit and identity | Reads (the trace's possible entries) | Writes | Reach (R-23) |
|---|---|---|---|---|
| **P** | the layout (one per revision), with per-staff and per-system **parts** (R-14) | presentation data of the snapshot; layout properties (M R-112); style dictionary, rules, overrides (M §5.13, §5.15.6); condensing settings and changes (M §5.14); for settings whose value is `font`, the music font's face key and `engraving.fallbackTable` (S-030-R-76; R-25a) | presentation model; resolved-style view with per-stage, per-scope style hashes (S-030-R-54); presented staves per system (condensing rounds, R-31) | layout |
| **S0.1** multi-bar rest grouping | **mmrest run**: (flow ID, first bar ID) | per bar: "all presented staves rest", boundary marks (rehearsal mark, double bar, key, meter, tempo change, stored mmrest break, M R-123), layout mmrest setting | run membership and count per bar | the run and one bar each side |
| **S0.2–S0.3** spelling, accidentals; beams, stems, rests | **staff-bar**: (staff ID, bar ID) | the staff-bar's content; entry context; cross-staff partner staff-bars; the next staff-bar of the same staff where a tie, slur or beam continues into it; pitch mode; S0 style hash for the staff; S0.1 result for the bar | resolved notation; exit context | own bar, next bar, partner staves |
| **S1** shape | staff-bar | S0 result; S1 style hash; font footprint hash (R-25); the staff's em size E_f (size factor f, SPEC-031-R-98, R-126); the reference staff space if the unit holds text sized in points (SPEC-031-R-99) or reads a millimetre value (S-030-R-31) (R-25a) | shapes, extents, rods; system-start and system-end extras (S-030-R-06) | own unit |
| **S2** horizontal spacing | **bar**: bar ID (an mmrest run counts as one unit) | S1 results of the bar's presented staves; width factor (M R-117); S2 style hash | columns, springs, rods, natural and minimum width, stretchability, extras; **summary** for S3 (widths, stretch, extras, break penalties) | own bar |
| **S3** line breaking | **break segment**: (flow ID, first bar ID of the segment) | S2 summaries of the segment's bars; stored breaks, locks, keep-togethers, bars-per-system (M R-116, R-117); available width per system state (from SPEC-035, R-43 item 1), with its own inputs: page setup and the reference staff space, instrument names and their text widths (font footprint of the name text styles), bracket and brace widths; S3 style hash including `breaking.method` | system membership, one part per system, and the final-prefix part (R-66); the DP table with its pending offsets as auxiliary skeleton state, not compared by early cutoff (R-41) | the segment |
| **S4, S5, S6** finishing, vertical, collisions | **system**: (flow ID, first bar ID, last bar ID) plus its **system context** (R-24) | S1 and S2 results of its bars; system context; spacers (M R-118); staff overrides (M R-120); S4–S6 style hashes; font footprint hash | finished items, system geometry record (S-030-R-23), height and **bounds** (R-43), warnings | own system only (R-24) |
| **S4–S6, continuous view** | **segment** (SPEC-050-R-32a; R-62) | as for a system, plus the S2 results of at most one neighbouring segment on each side | as for a system | segment ± 1 |
| **S7** page layout | **page**: (layout ID, page index), and per layout the **page-break sequence** (flows may share pages, S-030-R-08) | system heights or bounds and widths; frames (M R-124), page setup, page breaks, page templates (M R-125); prefix values | pages: system placements, vertical justification, any within-system stretch (R-43 item 2), furniture | prefix (R-43, R-43a) |
| **E** emission | **block**: SPEC-050-R-33 block key | finished S4–S6 results of the block and, for a system block, its within-system stretch from S7 if any (R-43 item 2); or S7 results for frames and furniture | printed and annotation item lists (SPEC-050-R-32) | block |
| **EA** annotation emission | block | published printed list; annotation data in the block's scope (R-34) | annotation list (SPEC-050-R-42a) | block |

**SPEC-032-R-11 Purity.** A unit's computation MUST read only the inputs its row lists, through the **layout input interface** (R-12), and MUST NOT read the clock, thread identity, other layouts' states, view state, or any cache except through R-12. Its output MUST be a deterministic function of what it read (S-030-R-03; RT-35, RT-116).

**SPEC-032-R-12 Every read is recorded.** All reads of a unit MUST go through one interface that appends a trace entry for each input unit (with its stamp), context and earlier-stage result **part** (with its changed-at stamp, R-14), style footprint, font role and scale input (R-25a) read. A read not recorded is a contract violation in Debug and Test builds (T-032-03). *Reasoning:* the trace is the only thing invalidation trusts (IP2); an unrecorded read would let a stale result survive an edit, which is exactly the failure the incremental = from-scratch test exists to catch, but this check catches it at its cause.

**SPEC-032-R-13 Sub-step order.** Within S0 and S4 the sub-steps MUST run in the order S-030-R-11 fixes. Each sub-step's result is part of its stage's unit result and is cached with it; a sub-step MAY additionally be cached on its own (with its own trace) where its lead states so, which this specification recommends for S4 sub-step (5), system furniture, so that a change of a prefix value (R-33) re-runs only that sub-step.

**SPEC-032-R-14 Result records.** Every cached unit result MUST carry: unit identity; stage; trace (R-12); its **parts** (below), each with a 128-bit **output hash** of its canonical bytes and a **changed-at stamp** (revision, environment epoch) set by R-27; the revision and environment epoch it was computed from (RT-42); its warnings (S-030-R-10); its accounted size in bytes (RT-133). Results are immutable once published and shared by handle (RT-30). *(0.2, R19 M3.)* A result MUST be divided into parts so that each dependant reads only the parts it needs; at least: P, one part per presented staff (S0/S1 inputs) and per system (condensed staff set), plus the resolved-style view per scope; S2, the **summary** (read by S3) and the **columns** (read by S4); S3, one membership part per system (first bar, last bar, system state) and the **final-prefix** part (R-66); S4–S6, the furniture sub-step's output as its own part (R-13); S7, one part per page. Leads MAY add parts. *Reasoning:* without parts, any change inside a large unit (P is one per layout; a break segment is usually a whole flow) would invalidate every dependant, contradicting R-41 item 4, R-33 and PT-032-10.

**SPEC-032-R-15 Bounded rounds.** Where a later stage needs an earlier one re-run with an extra input (S-030-R-04), the round MUST be expressed as a new unit computation whose trace includes that extra input, so that its result is cached separately from the round-0 result. Rounds MUST start from the canonical round-0 state for the current snapshot, never from a previous revision's final round (IP4), and MUST stop at a fixed-point or at the maximum stated by the owning specification (S-030-R-04: S6 → S5 2 rounds proposed; condensing 3 passes, CR), keeping the last result (RT-124).

### 5.3 Change intake
*Covers APP-152, BUG-032. Uses M R-176 to R-178, RT-24, SPEC-020-R-06.*

**SPEC-032-R-20 Stamps from change summaries.** Each document MUST have one **stamp index** (shared by all its layouts): a persistent map from input units to stamps, derived per snapshot as a once-cell (RT-21) from the previous snapshot's index and the change summary (M R-176). Every input unit inside a summary's dirty music regions, touched objects or dirty layout scope MUST get the new revision as its stamp; all others keep theirs, shared by handle (RT-22). Specifically:
1. **dirty music regions** (flow, staff set, bar range): the staff-bar content units in the range; where the summary says the bar map, meter, key, tempo or structure changed, also the bar map units of the bars affected and the S0.1 boundary marks;
2. **touched objects** that are layout data (breaks, locks, spacers, width factors, staff and element overrides, frames, page templates, condensing changes): the corresponding input unit of their layout, located by the object's bar or staff anchor;
3. **style-level changes**: the style input of each setting ID changed, in its scope (score, layout, rule scope); P recomputes per-stage style hashes (S-030-R-54);
4. **annotation data** (links and their marks, timeline markers, playback passages, proofread dismissals; SPEC-141-R-72): the annotation input of the bars concerned, read only by EA (R-34);
5. **score-level objects** touched (with their property IDs, M R-176) *(0.2, R19 M4)*: players, instruments (long and short names, transposition, instrument changes), staff definitions (line count, staff type, default clef, size factor), flows (name, properties), and score metadata used by frames and header and footer tokens (title, composer, part name; the summary's metadata flags): each is an input unit of its own, stamped, and read by the units that use it (P, S0 for transposition and staff definitions, S3 for name indents, S4 furniture for names, S7 and E for frames and furniture);
6. **catch-all:** a touched object of a kind that has no mapping above MUST stamp a document-wide input unit that every unit's trace contains, so that a missing mapping costs speed, never correctness (T-032-04 reports every use of the catch-all, so that a mapping is added).
A change summary MAY over-approximate (M R-178); over-approximation costs recomputation but is cut off by R-27.

**SPEC-032-R-21 Every commit is ordinary.** Undo, redo, history jumps (SPEC-020-R-06, R-09; RT-176 slices), large edits, recovery replay and linked-passage propagation (SPEC-141) MUST reach layout only as committed change summaries. There is no special path (SPEC-050-R-70). The **only other trigger** is a change of the document's environment *(0.2, R19 M5)*: when the font resolution changes without a commit (a new catalogue, a font finishing validation, the system part of the catalogue arriving after open; SPEC-031-R-06, R-56), the font layer MUST advance the document's **environment epoch** and notify the layout driver on E, which stamps the changed font roles with the new epoch (R-25) and plans like any edit. Plans, layout states and publication are per (revision, environment epoch). A newly opened or recovered document has no layout state and is laid out fresh (R-66).

**SPEC-032-R-22 Coalescing.** The layout subscriber MUST record each summary on E within RT-24's 50 µs and submit at most one plan per (document, layout) per `frameTick`, against the latest snapshot, covering the **union** of the summaries since the last plan (RT-24). Because stamps are per revision and derived in commit order, a plan for revision r reads the stamp index of r, which already includes every earlier summary; the union is needed only to locate candidate units (R-23).

### 5.4 Dependency tracking and invalidation
*Covers APP-152, ENG-051, ENG-055, CND-009. Realises ARCH-R-24 with traces and early cutoff (IP2, IP3).*

**SPEC-032-R-23 Candidates by reach, validity by trace.** For a target revision, the planner MUST find **candidate** units: every unit within its stage's declared reach (R-10 table) of a newly stamped input unit, and every unit that reads an earlier-stage result recomputed in this plan with a changed output (R-27). A candidate whose trace is still valid (every entry unchanged) MUST be reused without recomputation; any other candidate MUST be recomputed. Units not reached this way MUST be reused. Each lead MUST declare its stage's reach (R-70); the planner relies on it, and T-032-03 checks that no trace entry lies outside it. *(0.2, R19 M3.)* (a) **Order:** validity MUST be checked in dependency order: a trace entry naming an earlier-stage result part or a context is checked only after that result has been brought up to date (reused or recomputed) for the target (revision, epoch), by comparing its changed-at stamp; never against a result of another target (the verifying-trace discipline of Mokhov et al.). (b) **Non-local inputs:** inputs that are not located by distance (style hashes per scope, font roles, scale inputs, environment inputs, prefix values, system contexts, score-level objects, the catch-all of R-20 item 6) MUST be mapped to their dependant units by a **reverse dependency index** (input → units whose traces hold it), maintained from the traces and kept in the skeleton (R-49 item 3); a change of such an input makes exactly those units candidates.

**SPEC-032-R-24 System independence.** An S4, S5 or S6 unit MUST NOT read another system's S4–S6 results. Everything a system needs from outside its own bars (incoming and outgoing ties, slurs and other spanners; the courtesy items at its end; the displayed number of its first bar; whether it is the first system of its flow, and so long or short instrument names; its available width; its condensed staff set) MUST come from S0–S3 results or prefix values, and is collected as the system's **system context**, which is part of its trace. *Reasoning:* this makes systems independent of each other, so they can be finished in parallel, finished in any order (visible first), and reused whenever their own bars and context are unchanged. A spanner across two systems is drawn as two pieces, each from geometry-free data about the other end (S-030-R-02 lists the deciding stages). SPEC-033 to SPEC-039 MUST respect this `[confirm]` C-032-14.

**SPEC-032-R-25 Font footprint.** A unit's trace MUST record the **resolved face keys** (SPEC-031-R-56, R-07) of the font roles it used (music font, music text font, each text style's face, fallbacks actually used), and the **font footprint hash** is the hash of those face keys with the font layer's algorithm version. A font change (new resolution, a font file changed, `fonts.music` edited) MUST invalidate exactly the units whose footprint contains a changed face, together with the units whose stage style hash changes because a `font`-valued setting now resolves differently (R-25a, R-28); a resolution change without a commit is stamped with the new environment epoch (R-21). S0 has no font footprint (S-030-R-06) and is never invalidated by a font change, provided no S0 setting is font-dependent `[confirm]` SPEC-030. Switching fonts back restores a cached result whose trace is valid again, if it has not been evicted (ENG-078 "switching back restores the previous look exactly" is guaranteed by purity either way).

**SPEC-032-R-25a Scale and font-derived inputs.** *(0.2, R19 M6, m9.)* A unit's trace MUST contain: (1) the em size E_f of each staff whose staff-space values or music metrics it converts (SPEC-031-R-98, R-126; S-030-R-31); (2) the layout's reference staff space whenever it converts a millimetre value (style values, page setup, frames; S-030-R-31) or a point size (SPEC-031-R-99); (3) for P, the music font's face key and `engraving.fallbackTable` whenever a setting in any footprint has the value `font` (S-030-R-41 item 6, R-76; SPEC-031-R-103); (4) any value from outside the snapshot that furniture or frames would show (a print date, a file name), taken only as an **environment input** with its epoch (R-21), never read from the clock or the file system (R-11) `[confirm]` SPEC-035, SPEC-081. *Reasoning:* these inputs change the quanta of a result without changing any stored music; omitting them would let a staff-size or font change leave stale shapes, widths or style values.

**SPEC-032-R-26 Context chains.** For units that read an entry context (S0 staff-bars; S0.1 runs; any later stage whose lead declares one), the exit context of bar b on a staff is the entry context of the next bar of that staff in the flow. When bar b is recomputed and its exit context is equal to the old one, the next bar MUST NOT be dirtied through the context. When it differs, the next bar is a candidate, and so on. *Example:* changing the key at bar 1 re-spells bar by bar until the next key change, where the exit context becomes equal again and the propagation stops. The **content** of each context (which fields; their equality) is SPEC-040's and SPEC-033's `[confirm]` C-032-03, and MUST include every fact a later bar reads from an earlier one, so that no bar reads any earlier bar directly.

**SPEC-032-R-27 Early cutoff.** A recomputed unit result MUST be compared, part by part, with the result it replaces: equal output hashes MUST then be confirmed by comparing canonical bytes (as SPEC-050-R-35 does); a part whose bytes are equal keeps its old **changed-at stamp** (and the old bytes, with the new trace), and its dependants are not dirtied through it; any other part, including every part of a recomputation for which no old result is resident (evicted, R-49), gets the target (revision, epoch) as its changed-at stamp. A hash alone MUST NOT decide equality; dependants' traces record changed-at stamps, not hashes (R-12), so a hash collision can cost a comparison but never keep a stale dependant *(0.2, R19 M3)*. The **canonical bytes** of a part MUST include every field any dependant or the layout result may read, including its warnings and item keys, and MUST exclude the trace, the revision, the accounted size and the changed-at stamp *(0.2, R19 m10)*.

**SPEC-032-R-28 Style changes.** A style, rule or override edit MUST invalidate exactly the units whose stage style hash for their scope changed (S-030-R-03; PT-030-03). Style hashes are computed per stage and per scope (per staff for staff-scoped stages, since rules are scoped by instrument, S-030-R-61; per layout for system and page stages), over the **resolved values after `font` resolution and after conversion to quanta in that scope** (S-030-R-31), so that a font change or a staff-size change alters exactly the hashes whose values change *(0.2, R19 M6; `[confirm]` S-030-R-03 wording)*. A change to a setting outside every footprint in scope invalidates nothing.

**SPEC-032-R-29 Layout instructions.** Changes of stored layout data MUST invalidate as follows (before early cutoff): a break, lock, keep-together or bars-per-system range: S3 of the break segments that contain or adjoin the anchor (a new break splits a segment; a removed one merges two); a width factor: S2 of that bar; a spacer: S5 of the system containing its bar (and S7 through the system's height); a staff override (visibility, size, distance, bracket membership): P, then every unit of that staff in the layout, and S2 onward where the set of presented staves changes; page setup: S3 (available widths) and S7, and S1 only where the reference staff space is in the trace (R-10 S1 row); a frame or page template: S7 of the pages concerned.

**SPEC-032-R-30 Linked passages.** Linked-passage propagation reaches layout as ordinary music edits of the follower staves in the same change summary (SPEC-141; M §8.3), and is laid out like any edit. Creating, changing, showing, hiding or removing links, and their markers, MUST NOT create any layout job: they are annotation data (R-20 item 4) and are handled by annotation emission only (R-34; SPEC-141-R-72, R-93; SPEC-050-R-42a; SPEC-141-INV-13).

**SPEC-032-R-31 Condensing.** Condensing (SPEC-082, SPEC-083) MUST plug in as part of P with this contract `[confirm]` C-032-05:
1. **affected range:** SPEC-082 MUST provide a function from dirty bars to the bars whose condensing classification may change (the enclosing phrases, by its phrase rules), which defines the reach of condensing in P;
2. **rounds:** because the staff set is fixed per system (CR), condensing and S3 run in rounds (R-15): round 0 classifies phrases without system boundaries; round i + 1 reclassifies with the system boundaries of round i; at most 3 passes (CR), stopping when the boundaries repeat;
3. **canonical start:** round 0 never uses a previous revision's boundaries (IP4);
4. **locality:** rounds are run per break segment, so an edit re-runs the rounds only for the segments its affected range touches; where a phrase spans a stored break, SPEC-082 MUST either clip its affected range at break-segment boundaries or the rounds MUST run over the union of the segments the phrase touches *(0.2, R19 m11)*.
CND-009's ≤ 2 ms per edit (PB-028) is SPEC-082's and SPEC-083's share inside the edit budgets (§8).

**SPEC-032-R-32 Multi-bar rests.** S0.1 grouping MUST be decidable from a **local boundary predicate** (whether a bar can join the run of the bar before it, from those two bars' data and the layout settings) `[confirm]` C-032-04 SPEC-034, so that an edit changes only the runs containing or adjoining dirty bars. A run's S2 unit and its displayed count are keyed by the run's first bar ID and length.

**SPEC-032-R-33 Prefix values.** Prefix values (displayed bar numbers, automatic rehearsal labels, page numbers and sides, continuous-view segment offsets) MUST be computed from per-unit contributions by a structure that supports point updates and prefix queries in O(log n) (a Fenwick tree or a balanced reduction tree; Fenwick 1994), per flow or per layout, and MUST enter traces as values (not as "everything before"). A unit whose trace holds a prefix value is dirty only when that value changes, and where a sub-step is cached separately (R-13), only that sub-step re-runs. *Example:* inserting a bar at bar 10 changes the displayed numbers of every later bar; every later system re-runs only its furniture sub-step and is re-emitted, at the priorities of §5.8; its notes are not re-finished unless its bars changed.

**SPEC-032-R-34 Annotation emission scope.** EA's key (SPEC-050-R-42a) MUST be (block key; printed list content hash; the stamps of the annotation inputs in the block's bars and staves; the revision of each analysis result in scope, such as proofread findings). An annotation-only summary MUST lead to EA jobs only, for the blocks whose annotation scope it stamped.

### 5.5 Line and page breaks after an edit
*Covers ENG-051, DN-20 (both policies supported; the owner decides the default). Refines ARCH §5.6 "S3 and incremental line breaking".*

**SPEC-032-R-40 Policies behind one setting.** Every value of `breaking.method` (S-030 §5.9: `totalFit`, `firstFit`, `totalFitLockedSegments`) MUST be supported by the incremental scheme below, with incremental results equal to fresh results under each. The default stays SPEC-030's (development default `totalFit`) until the owner decides DN-20 `[owner]` Q-032-03; changing the method is a style edit like any other (R-28). Line breaking runs per **break segment** (ARCH §5.6), so for every method an edit MUST NOT move a system outside the break segments it touches (EQ-11).

**SPEC-032-R-41 Incremental total-fit.** For `totalFit` and `totalFitLockedSegments` S3 is a shortest-path dynamic programme over a segment's breakable positions 0 … n (Knuth and Plass; Hegazy and Gourlay), with `best[j] = min over feasible i < j of best[i] + cost(i, j)`, its DP state and integer cost function defined by SPEC-034. SPEC-034 MUST declare, for each cost term `cost(i, j)`, the positions whose data it reads (at least the bars between i and j, the system-start extra of the bar after i, the system-end extra and break penalty at j, any read of the bar after j) and the position-indexed stored data it reads (breaks, locks, keep-togethers, bars-per-system ranges). *(0.2, R19 M1.)* Let a position be **changed** if any such input at it changed (S2 summary part after early cutoff, R-27; a stored instruction; the available width for a state at it). Let k be the smallest position j for which some term `cost(h, j)` reads a changed position, and m the largest position i for which some term `cost(i, j)` reads a changed position. If a **segment-wide** S3 input changed (S3 style hash, `breaking.method`, the available width function as a whole), then k = 0 and the convergence cutoff MUST NOT be used in that plan. Then:
1. `best[i]` and its argmin for i < k MUST be reused from the cached DP table **as read** (stored values plus pending offsets, item 2): none of their terms reads a changed position;
2. `best[j]` MUST be recomputed for j ≥ k, in increasing j; **exact convergence cutoff (SHOULD):** let W be an upper bound, **valid for the current revision**, on the number of positions any feasible system can span, including locked ranges and the overflow fallback of S-030-R-10 (a single over-wide bar is always feasible), as SPEC-034 states; where SPEC-034 gives no such bound, the cutoff MUST NOT be used. If, at some j with j − W > m, the new values and the old values **as read** satisfy `best'[i] = best[i] + δ` for one constant δ over every state i of the window [j − W, j) (a state unreachable in one table MUST be unreachable in the other), then every later value is `best[i] + δ` with the same argmin under the same tie rule, and the recomputation MAY stop at j. *(0.2, R19 B1.)* When it stops, the table MUST record a **pending offset** (j, δ): every stored value at a position ≥ j is read as stored value + δ. Offsets of successive plans compose (a sorted list of (start position, cumulative δ), read in O(log n)), and are folded into stored values whenever that part of the table is recomputed. The table as read MUST equal, value for value and argmin for argmin, the table a fresh layout computes (INV-02); values are 64-bit integers;
3. the optimal path MUST be retraced from the segment's end: through the reused part of the table it follows the old path, so every system after the convergence point is unchanged; from where the path enters the recomputed part, it follows the new argmins;
4. systems whose (first bar, last bar), system state and system context are unchanged keep their S4–S6 results (R-24): their S3 membership parts keep their changed-at stamps (R-27).
The DP table and its offsets are auxiliary state of the S3 unit, kept in the skeleton (R-49 item 3); they are not a part compared by early cutoff and no dependant reads them.
*Reasoning (2):* by induction, if all feasible predecessors of a state have their values shifted by the same δ and every cost from them is unchanged (they lie after m, so no term from them reads a changed position), the minimum shifts by δ and the set of minimisers is unchanged; with integer costs (ARCH-R-26) and a tie rule that compares (value, data) the comparison is exact and shift-invariant. Without the recorded offset the stored values beyond j would stay δ away from the fresh ones, and a later edit whose window straddles j would compare values on two different bases (R19 B1). This answers the worry behind ARCH Q18 that total-fit must recompute to the end of a long segment: it usually stops within a few systems of the edit, so typically only nearby systems before and after the edit move. Where SPEC-034's DP state includes more than the position (e.g. a system index, because the first system is indented), "state" in (2) means every state at those positions `[confirm]` C-032-01. The cutoff changes cost, never the result.

**SPEC-032-R-42 Incremental first-fit.** For `firstFit`, with k and m as in R-41, S3 MUST restart greedy breaking at the start of the **earliest system whose break decision read any changed position**: the system containing k, or the system before it when k is that system's first position (greedy breaking ended the earlier system because the bar at k did not fit) or when SPEC-034's declared cost reads reach back further *(0.2, R19 M2)*. It MUST stop when a new break coincides with an old break at a position > m with the same DP state (for example, the same system index where widths depend on it); every later system is then unchanged. Systems before the restart system MUST NOT change; in the terms of EQ-11, no system before the one that contains the edited bar after the edit changes.

**SPEC-032-R-43 Page breaking: prefix-decidable, decided with bounds.** S7's page breaking MUST be **prefix-decidable**: the systems of page p are determined by the layout's systems up to the first system of page p + 1 (and the frames, page setup and stored page breaks), with at most a bounded look-ahead stated by SPEC-035 `[confirm]` C-032-02. S5 MUST provide, for each system, besides its exact height, **height bounds** computable from S1 and S2 results of its bars and its system context alone (lower and upper, both conservative). S7 MUST decide each "does the next system fit" question with the bounds where they decide it, and compute the exact S4–S5 of a system only where they do not. The decision MUST equal the decision made with exact heights. *Reasoning:* page membership of the visible page depends on every system before it; without bounds, a reflowing edit at bar 10 viewed at page 37 would need every system in between finished before page 37 could be shown (IP5). *(0.2, R19 M7.)* To keep the stage order of S-030-R-01 acyclic, SPEC-035 MUST also meet:
1. **page-independent widths:** the available width of a system MUST be a function of data known before S3 (flow, system index within the flow, page setup, instrument names and brackets), never of the page or the position on a page the system lands on; a page setup whose left and right pages have different text widths MUST be laid out with one width per layout (the narrower) or be refused with a message `[confirm]` SPEC-035;
2. **within-system stretch as an input:** if S7's vertical justification changes distances **inside** a system (between its staves), the stretch per staff gap MUST be an S7 output part per system and an input of that system's E (and of S6 if SPEC-038 reads it), recorded in their traces, so that a page-fill change re-emits the system instead of reusing a stale block.

**SPEC-032-R-43a Incremental page breaking.** *(0.2, R19 M7.)* The page-break sequence is per layout (flows may share pages, S-030-R-08). After a plan, S7 MUST restart at the page holding the first system whose bounds, exact height (where read), membership or page-relevant data changed, and MUST stop when a new page starts at the same system as an old page with the same **page state** (page-number parity, page template, the stored page instructions in force, and SPEC-035's look-ahead satisfied); every later page's membership is then unchanged, and only its prefix values (page numbers, R-33) can change. Page units are positional: when pages are inserted or removed, later pages' placements are compared by content, so unchanged system blocks are reused (SPEC-050-R-33, R-64).

**SPEC-032-R-44 Steadiness measured.** For every edit of the differential tests (T-032-01), the harness MUST record per method the number of systems whose (first bar, last bar) changed before and after the edited bar (from G3a, SPEC-901-R-55). SPEC-034 presents these counts with the DN-20 comparison PDFs (SPEC-900-R-63).

### 5.6 Caches
*Covers APP-032, APP-150, APP-153, ENG-013. Uses RT-30, RT-123, RT-129, RT-133, RT-134; SPEC-900 PB-114, PB-120, R-70.*

**SPEC-032-R-45 What is cached.** For each (document, layout) the **layout state** of the latest laid-out revision MUST hold, by unit identity, the current result of every stage that has run (R-14), plus the **skeleton** (R-49 item 3). Layout states are persistent structures: the state for revision r + 1 shares every unchanged result of r by handle, and building it costs O(changed units × log n) (M R-183's principle). Earlier layout states are released when no display document or job holds them (RT-26, RT-27).

**SPEC-032-R-46 Keys.** A cached result is found by (stage, unit identity) and is usable only if its trace is valid for the requesting revision and layout (R-23). This realises ARCH-R-24's key "(input revisions of its scope, relevant style hash, font hash)": the stamps are the input revisions, the stage style hash and font footprint hash are trace entries, and the engraving revision (S-030-R-72) is an entry of every trace. Stamps MUST NOT influence any output (RT-122): they only decide reuse.

**SPEC-032-R-47 Sharing between layouts and parts.** S0, S0.1 and S1 results MUST be looked up in a per-document **shared store** keyed by (stage, unit identity) holding up to **4** variants per unit (distinct traces, e.g. a concert-pitch score and transposed parts), each validated by its trace evaluated for the requesting layout (pitch mode, that layout's style hashes and font footprint). A valid variant MUST be shared by handle, never copied. S2 and later stages depend on the set of presented staves and are per layout. *Reasoning:* a part shows exactly one player's staff-bars; when its pitch mode, staff size factor and style footprint for S0/S1 equal the score's, its notation and shapes are the score's, so a part's first layout reuses most of S0.2–S0.3 and S1 (PB-032: part view first page ≤ 300 ms); S0.1 reads the layout's presented staves and in practice rarely matches across layouts, but sharing its lookup costs nothing *(0.2, R19 m8)*. Because quanta are relative to the reference staff space (R-01), music shapes are shared even when the part's staff size differs from the score's, **for units that read no millimetre value and no point size** (R-25a); units that do carry the reference staff space in their trace and are shared only between layouts with equal staff space *(0.2, R19 M6)*.

**SPEC-032-R-48 Memory accounting and budgets.** Every layout state, shared-store entry and display document MUST be registered with the memory governor (RT-133) under the category "layout", accounted once however many layouts share it. Targets per laid-out staff-bar (all pages, ORCH and BB profiles; PB-120 ≤ 16 KB MUST, ≤ 8 KB SHOULD): S0 ≤ 1.0 KB; S1 ≤ 3.5 KB; S2 ≤ 0.5 KB; S3 ≤ 0.1 KB; S4–S6 ≤ 4.0 KB; traces, stamp index and bookkeeping ≤ 0.9 KB; display documents ≤ 5.5 KB (SPEC-050 T-11); total ≤ 15.5 KB, so ORCH-40×300 (12 000 staff-bars) stays ≤ 186 MB within PB-114's 200 MB `[confirm]` at M06 (C-032-13). The **layout budget** MUST be 256 MB per process with the Automatic and High Performance profiles and, with Low Resource, 128 MB and never more than 50 % of the Automatic profile's PB-114/PB-120 values for the documents open (100 MB for ORCH-40×300; SPEC-900-R-70) *(0.2, R19 m2)* `[confirm]` SPEC-900 C-19; above it the governor evicts (R-49).

**SPEC-032-R-49 Eviction.** The layout caches' eviction function (RT-133) MUST evict in this order, and within a class the entries furthest (in pages, or viewport widths in the continuous view) from every visible region first, then least recently used:
1. layout states of layouts shown in no view and not being exported or printed (answers SPEC-900 C-19: display documents of unshown layouts are evictable and accounted under PB-114 while resident), except their skeleton when they were shown in the last 10 minutes `[confirm]`;
2. S4–S6 results whose display blocks exist; then S1 results and shared-store variants no layout state references; then S0 results; then display blocks outside the visible region and its adjacent pages;
3. never, while the layout is shown: the **skeleton**: S0 exit contexts, S0.1 runs, S2 summaries, S3 DP tables with their pending offsets (R-41) and system membership, system heights and bounds, S7 page decisions, prefix structures, the stamp index and the reverse dependency index (R-23). The skeleton MUST stay ≤ 1.5 KB per staff-bar (within R-48's total) and keeps planning and reflow cost independent of eviction;
4. results needed for the visible pages last (RT-134).
Under OS memory pressure the governor evicts to 50 % of the budget (RT-134); results then recomputed are identical (RT-123), only slower; PB-001/PB-002 within 2× still apply (SPEC-900-R-67).

**SPEC-032-R-50 Caches never leak into results.** A layout produced with any subset of cached results evicted, including none cached and all cached, MUST be identical (RT-123); a result whose computation was cancelled MUST NOT be cached (RT-43); a unit that completed inside a cancelled job MAY be cached, because its result is complete and keyed by its trace.

### 5.7 The incrementality guarantee and identity
*Covers CND-063, ENG-051, APP-152; S-030 EQ-11, INV-04; SPEC-050-R-69; SPEC-901-R-28 items 1 and 2.*

**SPEC-032-R-51 Incremental equals from scratch (testable invariant).** For every document history H (any sequence of commits, including undo, redo, history jumps, large edits, style, font and layout-instruction edits, link propagation and condensing changes; any sequence of environment changes, R-21; any coalescing of them; any cancellation, eviction and job order; any executor and thread count 1–64; any adaptive profile and profile change) ending at snapshot s with environment v, and every layout L:
`canon(L, H) = canon(L, fresh(s, v))`
where `canon` is the canonical form of the layout result (S-030-R-15: G3a decisions, per-system geometry records, warnings) and of the display document once it has no pending page (G3 full and printed-only, SPEC-901-R-54; SPEC-050-R-69), and `fresh(s, v)` is the layout of s with environment v computed by the same build in **reference mode**: empty caches and every reuse path disabled (shared store, trace reuse, DP reuse and pending offsets, early cutoff, the convergence cutoff of R-41 and the survivor merging of R-66), so that the comparison exercises all of them *(0.2, R19 m5; `[confirm]` SPEC-901 that this meets SPEC-901-R-29's oracle independence, as SPEC-901-R-29 names from-scratch recomputation)*. Before every page is complete, each complete page MUST already equal the fresh page (SPEC-050-R-69). In addition, every cached unit result that is valid for s MUST equal that unit's fresh computation for s (INV-032-02).

**SPEC-032-R-52 Layout delta.** With each published layout state the layout layer MUST hand to display-list assembly (SPEC-050-R-63) the **layout delta**: the block keys re-emitted, the pages whose placement lists changed, and the pages still pending (SPEC-050-R-67). The delta MAY over-approximate (assembly's reuse test, SPEC-050-R-64, discards a re-emitted block equal to the old one) and MUST NOT omit a changed block or placement. Damage (change areas) is then computed by SPEC-050-R-66 from the two display documents, so it is a function of the documents alone, not of the delta.

**SPEC-032-R-53 Stable identity.** Unit identities, block keys (SPEC-050-R-33) and item keys (S-030-R-16) MUST be derived from stored IDs and data-defined ordinals only, never from job, plan or creation order. Consequently a system that starts at the same bar keeps its block key after any edit elsewhere and, if its content is unchanged, its block (moved by offset only); a system whose first bar changes is a new block; an item keeps its key whenever its source, role and ordinal persist. Overrides on layout-dependent ordinals follow S-030-R-18.

**SPEC-032-R-54 Laying out twice.** Laying out an unchanged snapshot again MUST produce an identical result and MUST recompute no unit (every candidate trace is valid; ENG-051 "laying out twice changes nothing").

### 5.8 Scheduling
*Covers APP-151, APP-031, APP-008, APP-034, ENG-013. Uses RT-24, RT-34 to RT-48, RT-149 to RT-152; ARCH-R-25.*

**SPEC-032-R-55 Driver and plan.** Each (document, layout) MUST have a **layout driver** on E that only records summaries and the views' visible regions and submits work (RT-24). All planning MUST run on W in a **plan job** (Interactive), which reads the snapshot, its stamp index and the current layout state, computes candidates (R-23) in the order of R-56, and submits **unit jobs** with dependencies (RT-44, RT-45). Unit results flow into a new layout state, which is posted to E for publication with its layout delta (R-52; SPEC-050-R-65).

**SPEC-032-R-56 Priorities.** Unit jobs MUST be classed (RT-36):
- **Interactive:** the plan; the **cone** of the visible region and the pages adjacent to it: every unit whose result those pages need, including S0–S2 of dirty bars anywhere in the break segments of the visible systems (S3 needs them), the context chains that feed those bars, and the S4–S5 of earlier systems that S7's bounds cannot decide (R-43);
- **Preparation:** the rest of the current layout (the layout of the active view);
- **Background:** other layouts, by Q-032-02's policy; EA for non-visible blocks;
- **Bulk:** completing a layout for an export or print request, raised to Preparation while the user waits in front of it (RT-36).
Priority inheritance (RT-36) raises the dependencies of a raised job.

**SPEC-032-R-57 The visible region.** Views MUST report their visible region to the driver as (layout, view kind, visible page indexes or continuous-view x range, and an **anchor**: a bar ID and staff ID the view keeps in place) `[confirm]` C-032-11 SPEC-091. After a reflowing edit the planner MUST locate the anchor's system (S3, cheap) and page (S7 with bounds) first, and treat that page and its neighbours as visible.

**SPEC-032-R-58 Supersession and cancellation.** Unit jobs MUST carry the supersession key (document, layout, stage, unit identity) and the plan job (document, layout, "plan"). A new plan for revision r′ MUST cancel the older plan and every queued or running unit job of an older revision whose unit is a candidate in the new plan (RT-40). Jobs whose units are not candidates MAY run on; their results stay usable (R-59). A plan need not cancel a running older job whose unit it finds valid (R-23); whether its result is adopted is decided by R-59 alone. Cancellation MUST be observed within RT-38's checkpoint interval, leave no partial result (RT-43) and not change any result (RT-125).

**SPEC-032-R-59 Results across revisions.** A unit result computed for (revision r, epoch e) MAY be adopted into the layout state of (r′, e′) only after its trace is checked valid against r′'s stamp index, e′'s environment stamps and r′'s layout, in dependency order (R-23 (a)); it is then, by purity, the result for r′. No page may combine results not valid for one revision (RT-42); a page is published either wholly for r′ (complete) or as pending (SPEC-050-R-67). *Reading of RT-42:* this specification takes "results of different revisions" to mean results not valid for the published revision; a result whose full trace is unchanged is the result for both `[confirm]` C-032-07.

**SPEC-032-R-60 Granularity.** Unit jobs MUST offer a checkpoint at least every 2 ms (Interactive, Preparation) or 1 ms (others) on the reference machines (RT-38): S0–S2 jobs take groups of whole bars, splitting a bar by staves when it is wider; S3 checkpoints every ≤ 2 ms of positions; S4–S6 checkpoint between sub-steps and between staves. Independent units of one stage (staff-bars, bars, systems) SHOULD run in parallel by join-with-help (RT-44, RT-181), and MUST be combined in unit-identity order (RT-116).

**SPEC-032-R-61 Page view.** In page view, publication MUST follow SPEC-050-R-67 and R-68: complete visible pages are published as soon as their units are done; other pages stay pending with the previous revision's blocks until their units finish. Export, print, video and thumbnails take only a display document with no pending page (SPEC-050-R-67).

**SPEC-032-R-62 Continuous view: segments.** In the continuous view each flow is one system; S3 is trivial (one system per flow) and S4–S6 run per **segment**. Segment boundaries MUST follow SPEC-050-R-32a with these values (answering its `[confirm]`): minimum 4 bars; maximum 16 bars or 2 048 sp of natural width, whichever comes first; a bar starts a new segment when the minimum is met and `h(barID) mod 8 = 0`, where h is SplitMix64's output mixing function (Steele, Lea and Flood 2014) applied to `barID XOR 0x4A4E5345474D4E54` (fixed constant); the first bar of a flow always starts a segment. All three numbers are `[confirm]` by measurement at M06 (C-032-12). Segments are not justified: x positions within a segment are natural widths from S2.

**SPEC-032-R-63 Continuous view: offsets and staff distances.** A segment's x offset MUST be a prefix value (R-33) over natural bar widths, held in 64-bit integers; an edit that changes one bar's width changes later segments' **offsets** only (placements, not blocks; SPEC-050-R-66 item 2). Placements MUST stay within SPEC-050-INV-01's ±2³⁰ q (≈ 1 048 576 sp, about 26 000 bars at 40 sp); what the continuous view does beyond that is `[confirm]` SPEC-050 *(0.2, R19 m7)*. Staff distances in the continuous view MUST be uniform along a flow (proposed `[owner]` Q-032-01): each staff gap is the maximum of the segments' required distances, kept in a reduction tree; when that maximum changes, every segment of the flow is re-emitted, visible segments first (R-56) `[confirm]` C-032-02 SPEC-035.

**SPEC-032-R-64 Other layouts.** Layouts not shown in any view MUST run at Background (or lower) and are evictable first (R-49). Switching a view to a layout raises its units to Interactive (RT-36). Switching back to a layout whose state is resident MUST need only a plan (PB-034 ≤ 100 ms). Which hidden layouts are kept up to date in the background is Q-032-02 `[owner]`; proposed: every part already opened in this session, plus all parts while on mains power with the Automatic or High Performance profile.

**SPEC-032-R-65 Large changes.** When a plan's candidates exceed **50 %** of a layout's units (a style change read by S1, a font change, a large edit), the planner SHOULD skip trace checks and recompute all candidates, keeping early cutoff for S2 summaries and S3; the result is the same (R-51).

**SPEC-032-R-66 Fresh layout and the first page (answers SPEC-900 X-20, C-06).** A layout with no state (open, recovery, first view of a part) MUST be laid out by the same plan with an empty state, scheduled so that page 1 (or the anchor's page) is complete first: (1) S0–S2 of the bars of the first page's break segment **in bar order** (parallel across staves and within groups of bars), at Interactive priority up to the point where the first page is final and at Preparation after it; (2) S3 of that segment, run forward as S0–S2 results arrive; (3) S4–S6 of the first page's systems and of any system S7's bounds need (R-43); (4) S7 of the first page; (5) E. With `firstFit`, page 1 is final once S3 has passed the first page's end plus one system. *(0.2, R19 M8.)* With `totalFit`, S3 MUST use **survivor-path merging** (the technique of the on-line Viterbi algorithm, Šrámek, Brejová and Vinař 2007, applied to the same shortest-path recurrence): after computing `best[j]`, if every reachable state in the window [j − W, j) (W as in R-41) has a back-pointer chain through one common break b, then the optimal path from the segment's end, whatever the later bars, passes through b, so the breaks up to b are final and equal to the fresh result. S3 MUST publish them as its **final-prefix** part (R-14); page 1 is complete, and may be published for its (revision, epoch) under RT-42, as soon as b lies at or after the end of page 1's last system plus SPEC-035's look-ahead (R-43). If no merge happens before the segment's end, page 1 waits for the whole segment (pathological; reported by T-032-14). How soon merging happens on real scores is `[confirm]` by measurement at M06 on ORCH-40×300 and PAGES-1000 (PB-024) (C-032-13). Nothing in this path differs from an incremental plan except order, so its result is the fresh result by definition. *Reasoning:* without merging, a flow with no stored breaks is one break segment, so the first page would wait for S0–S2 of the whole score (≈ 500 ms on ORCH-40×300 by PT-032-04), beyond chain 4's 300 ms first-page share; with merging it waits only for the bars up to the merge point, typically a few systems beyond page 1.

**SPEC-032-R-67 Single-threaded mode.** In single-threaded mode (RT-149 to RT-152) the same plans and unit jobs MUST run on the single-threaded executor, Interactive first, with joins run inline (RT-152). Results MUST be identical to the threaded mode (RT-150). PB-027 (≤ 6 s for ORCH-40×300) SHOULD be met.

### 5.9 Determinism
*Covers ENG-051, CND-062; S-030-R-121; RT-115 to RT-125.*

**SPEC-032-R-68 Determinism.** Layout decisions, geometry in quanta, warnings and the canonical display-list dump are D1 (S-030-R-121). In addition to RT-116 to RT-125: (1) the planner's order, unit job boundaries, the number of workers and the executor MUST affect only time; (2) parallel unit results MUST be combined and reductions (prefix trees, maxima, sums) computed in unit-identity order with exact integer arithmetic; (3) stamps, revision numbers and cache state MUST NOT reach any output (R-46); (4) every hash used for equality or segmentation MUST be a fixed, specified algorithm (never a library's unspecified hash); (5) every bounded round and iterative stage stops by a fixed count or a fixed-point (R-15; RT-124); (6) ties in every decision are broken by data (RT-119), owned by the stage specifications.

### 5.10 Contracts the stage specifications must meet
**SPEC-032-R-70 Declarations.** Each lead (S-030-R-11) MUST declare, for each stage it leads, in a table reviewed against this specification: its unit (R-10); its **reach** (R-23); its context's content and equality (R-26); its style footprint (S-030-R-03); the font roles it reads (R-25); its rounds and their maximum (R-15); its warnings. Specific obligations:

| Spec | Obligation |
|---|---|
| SPEC-040, SPEC-033 (S0) | exit context complete (R-26); reads of the next bar and of partner staves only as declared reach; geometry-free (S-030-R-06) |
| SPEC-034 (S0.1) | local boundary predicate for mmrest grouping (R-32) |
| SPEC-034 (S2, S3) | S2 summary contents; integer costs; the DP state; the positions and stored data each cost term reads (R-41, defines k and m); a tie rule that is shift-invariant; W valid for the current revision, including locks and the overflow fallback (R-41); the survivor-merge look-ahead for the first page (R-66); restart and re-join rule for `firstFit` (R-42); identical results under every method's incremental and fresh paths |
| SPEC-033, SPEC-035, SPEC-036 to SPEC-039, SPEC-041 (S4) | system independence (R-24); the fields of the system context; furniture as a separately cached sub-step (R-13) |
| SPEC-035 (S5, S7) | conservative height bounds from S1–S2 (R-43); prefix-decidable page breaking with stated look-ahead; available widths independent of page placement, and any within-system stretch as an E input (R-43 items 1, 2); the page-state fields for re-joining (R-43a); continuous-view staff distances (R-63) |
| SPEC-038 (S6) | rounds S6 → S5 start canonical (R-15); identity function at M06 |
| SPEC-082, SPEC-083 (P) | affected range, clipped to break segments or rounds over their union; rounds with S3; canonical start (R-31) |
| SPEC-050 | assembly from the layout delta (R-52); emission keyed as R-10's E row |

**SPEC-032-R-71 Lead specifications test their stages in isolation.** Each stage MUST be callable on one unit with explicit inputs (without the planner), so that its lead's goldens and property tests (S-030 §9) run on units, and so that the differential tests can recompute a single unit fresh (INV-032-02).

### 5.11 Answers to cross-specification items
| Item (source) | Answer |
|---|---|
| ARCH Q16; S-030 C-030-13; SPEC-050 C-050-02; SPEC-901 C-901-05; SPEC-031 §5.17; RT-119 | quantum 1/1024 reference sp, settled (R-01) |
| SPEC-050-R-60, C-050-02: emission's place and cache key | E per block after S4–S6 (systems, segments) or S7 (frames, furniture); keyed by block key with a trace over the finished results it reads (R-10) |
| SPEC-050-R-32, R-32a: segment size, k, minimum, hash | R-62 (values `[confirm]` by measurement) |
| SPEC-050-R-42a: annotation scope bookkeeping | R-34 |
| SPEC-900 X-20, C-06: first page without whole-score layout | R-66: `firstFit` needs only a prefix; `totalFit` needs S0–S2 only up to the survivor-merge point (0.2, R19 M8), budgeted in PT-032-05 |
| SPEC-900 C-06: chain shares | §8 |
| SPEC-900 C-19: display documents of unshown layouts | evictable, class 1, accounted under PB-114 (R-49) |
| SPEC-900-R-63: both methods' results on B-EDIT-2 and B-LAYOUT | measured by T-032-14 with R-44's counts; presented by SPEC-034 |
| ARCH-R-24 S3 incremental scheme | adopted and extended with the exact convergence cutoff (R-41) |
| S-030 R-03 "stage style hash"; R-54 resolved-style view reuse | used as trace entries (R-28, R-46) |
| S-030 §5.13 ENG-112: per-font golden corpus | T-032-13 |

---
## 6. Invariants
- **SPEC-032-INV-01** For every history ending at snapshot s with environment v and every layout, the incrementally obtained layout result and complete display pages equal the fresh layout of (s, v) in canonical form (R-51).
- **SPEC-032-INV-02** Every cached unit result whose trace is valid for (s, v) equals that unit's fresh computation for (s, v); for S3, this includes the DP table as read, with its pending offsets (R-41, R-51, R-71).
- **SPEC-032-INV-03** Every input a unit read is in its trace, and lies within its stage's declared reach (R-12, R-23).
- **SPEC-032-INV-04** No stamp, revision number, cache state, job order or thread count is reflected in any layout output (R-46, R-68).
- **SPEC-032-INV-05** Every published page holds results valid for one (revision, environment epoch) (R-59, R-61).
- **SPEC-032-INV-06** An annotation-only change creates no layout job (R-30, R-34).
- **SPEC-032-INV-07** For `firstFit`, no system before the one that contains the edited bar after the edit changes; for every method, no system outside the touched break segments changes (R-40, R-42).
- **SPEC-032-INV-08** Accounted layout memory stays within the profile's layout budget after the governor's eviction pass, the skeleton excepted only while it alone exceeds the budget (R-48, R-49).

## 7. Operations and behaviours
1. **An edit** (any commit, including undo and redo): E records the summary; at the next frame tick a plan job stamps, finds candidates, re-runs what changed (stopping where results come out equal), publishes the visible pages, then the rest of the layout, then other layouts (§5.3, §5.4, §5.8).
2. **Typing faster than layout:** each new plan cancels the units it makes stale; units still valid are adopted; the screen shows the previous complete pages until the new ones are ready (R-58, R-59, R-61).
3. **Style, rule or font change:** only stages that read the changed values re-run; S0 never re-runs for a font change (R-25, R-28). A font re-resolution without an edit (fonts finished loading, a font installed) advances the environment epoch and is laid out like an edit (R-21).
4. **Break, lock, spacer, frame change:** S3, S5 or S7 of the affected segments, systems or pages (R-29).
5. **Linked-passage commands:** follower edits are laid out as edits; markers and link data only re-emit annotation lists (R-30).
6. **Open, recover, first view of a part:** fresh layout, first page first (R-66).
7. **Switch view or layout:** visible region and priorities change; a resident layout state needs only a plan (R-57, R-64).
8. **Export or print:** waits for (or raises) completion with no pending page (R-56, R-61).
9. **Memory pressure:** eviction by R-49; later work recomputes evicted results, identically (R-50).
10. **Errors:** a unit that raises an internal error is contained at the job (RT §5.8.3): the plan records it, the affected system or page is drawn by the fallback of S-030-R-10 with a layout warning ("this system couldn't be engraved; please report it"), the error is logged without musical content, and the next plan retries the unit. A contract violation found by R-12's or INV-032-02's checks in Test builds fails the test. Layout never stops the editor (RT-05).

## 8. Performance and quality targets
Reference machines, documents and statistics are SPEC-900's (RM-W0 until RM-W is recorded; ORCH-40×300, BB-18×200, PAGES-1000; p95 nearest rank). All values are **layer targets** inside SPEC-900's budgets and shares (SPEC-900-R-71) and are `[confirm]` by the first measurement at M06 (C-032-13). E (emission) is SPEC-050's share and is excluded unless stated.

**Edit relayout (chains 1 and 2; one-note edit B-EDIT-1 / B-NOTE, breaks unchanged), p95:**

| Step | ORCH-40×300 | BB-18×200 |
|---|---|---|
| Intake, stamps and plan (R-20, R-23, R-55) | ≤ 0.3 ms | ≤ 0.2 ms |
| P: reuse of the resolved-style view and presentation | ≤ 0.2 ms | ≤ 0.1 ms |
| S0 (edited staff-bars and context chain until cutoff) | ≤ 0.5 ms | ≤ 0.3 ms |
| S1 | ≤ 0.7 ms | ≤ 0.4 ms |
| S2 (edited bar, all presented staves) | ≤ 0.8 ms | ≤ 0.4 ms |
| S3 (DP from the edited position to cutoff, retrace) | ≤ 0.5 ms | ≤ 0.3 ms |
| S4 (one system) | ≤ 2.5 ms | ≤ 1.3 ms |
| S5 (one system) | ≤ 1.0 ms | ≤ 0.5 ms |
| S6 (identity at M06) | ≤ 0.3 ms | ≤ 0.2 ms |
| S7 (affected page) | ≤ 0.3 ms | ≤ 0.2 ms |
| Reserve | 0.9 ms | 0.6 ms |
| **PT-032-01 total** | **≤ 8.0 ms** (M06 exit; chain 1 share ≤ 10 ms) | **≤ 4.5 ms** (chain 2 share ≤ 6 ms) |

At M07, S6 in full (PB-031: ≤ 2 ms added) and condensing (PB-028: ≤ 2 ms added) are taken from the difference between PT-032-01 and the chain share; with both on, ORCH may reach the chain-1 share of 10 ms with no reserve, so SPEC-038 and SPEC-083 MUST measure their per-edit cost against this table `[confirm]` M07.

| ID | Target | Document | Statistic | Limit | Serves |
|---|---|---|---|---|---|
| PT-032-02 | Reflowing edit (B-EDIT-2), visible systems and pages: plan ≤ 1 ms; S0–S2 ≤ 2 ms; S3 ≤ 1 ms; S7 with bounds ≤ 1 ms; S4–S6 of changed visible systems ≤ 8 ms (parallel); reserve 2 ms | ORCH-40×300 | p95 | ≤ 15 ms | chain 3 layout share |
| PT-032-03 | Reflowing edit, all pages laid out (excluding E) | ORCH-40×300 | median | ≤ 0.5 s (E ≤ 0.4 s, SPEC-050 T-10; reserve 0.1 s) | PB-007 ≤ 1.0 s |
| PT-032-04 | Full layout, all pages, cold layout caches, default workers: P ≤ 10 ms; S0 ≤ 150 ms; S1 ≤ 250 ms; S2 ≤ 100 ms; S3 ≤ 20 ms; S4–S6 ≤ 340 ms; S7 ≤ 30 ms; total excluding E ≤ 0.9 s (0.2, R19 m1: 0.1's figures added up to 910 ms) | ORCH-40×300 | median | ≤ 0.9 s (E 0.4 s; reserve 0.2 s) | PB-021 ≤ 1.5 s; ROADMAP M06 ≤ 2 s |
| PT-032-05 | Fresh layout, first page complete (R-66), excluding E: S0–S2 of the bars up to the first page's final point (`totalFit`: the survivor-merge point) ≤ 180 ms; S3 ≤ 10 ms; S4–S7 of page 1 ≤ 50 ms; total ≤ 240 ms | ORCH-40×300 | median | ≤ 240 ms (E and reserve 60 ms) | PB-020, chain 4 first-page share ≤ 300 ms |
| PT-032-06 | Single-threaded full layout (R-67) | ORCH-40×300 | median | ≤ 6 s (SHOULD) | PB-027; PB-026 ≥ 2.5× speed-up |
| PT-032-07 | Part view, first page (shared store warm from the score) | BB-18×200, each part | p95 | ≤ 250 ms excluding E | PB-032 ≤ 300 ms |
| PT-032-08 | Locality: PT-032-01's work on BB-18×2000 ÷ BB-18×200, and PAGES-1000 ÷ PAGES-500 | as stated | p95 ratio | ≤ 1.2 | SPEC-900-R-68a |
| PT-032-09 | Accounted layout memory per staff-bar (R-48) | ORCH and BB profiles | fitted slope | ≤ 15.5 KB (SHOULD ≤ 8 KB) | PB-114, PB-120 |
| PT-032-10 | Units recomputed for a one-note edit with breaks unchanged | any | count | S0 ≤ 3 staff-bars plus context propagation; S1 as S0; S2 ≤ 2 bars; S4–S6 ≤ 1 system (2 where a tie or beam crosses into the next system) | APP-152 |
| PT-032-11 | Annotation-only edit (link command, marker toggle) | BB-18×200 + 50 passages | count | 0 layout jobs | SPEC-141-R-93 |
| PT-032-12 | Cancellation observed after supersession | any | max | ≤ 2 ms (Interactive), ≤ 1 ms (others) | RT-38 |

**Other layout budgets** *(0.2, R19 m6)*: PB-022 (BB-18×200 ≤ 0.6 s), PB-024 (PAGES-1000), PB-025 (STRESS-100×1000) and, at M07, PB-030 (joint layout ≤ 1.10 × PB-021) are met by the same per-staff-bar costs as PT-032-04, scaled by staff-bars; T-032-14 measures them, and a stage that misses one is re-divided here. SPEC-030's PT-030-01 and PT-030-02 (resolver) are measured by T-032-14 (C-030-12).

**Benchmark note** `[confirm]` SPEC-900 (C-032-08): B-LAYOUT triggers PB-020 and PB-021 by "staff size +5 %". Because quanta are relative to the staff space (R-01), that change leaves S0 and most S1 results valid (R-25a: only units reading millimetre or point values are invalidated), so the benchmark MUST clear the layout caches (keeping font caches warm) to measure a full layout, as its name says.

## 9. Test obligations
| Test | Verifies | Kind |
|---|---|---|
| **T-032-01 Differential: incremental vs fresh.** Random sequences of SPEC-021 commands (with undo, redo, history jumps, style, rule, font and layout-instruction edits, score-level object edits such as instrument names and staff size, environment changes (font re-resolution without a commit), link propagation, condensing toggles, view and layout switches) on C2 generated and C4 corpus documents, run on the seeded test executor (RT-186) with random cancellations, random evictions and random coalescing; at every 100th operation, and at every operation in dedicated runs, compare G3 (full and printed-only), G3a and the layout result with a fresh layout of the same snapshot and environment in reference mode (R-51). Counts: SPEC-901-R-27 (≥ 1 000 per change plus every 100th operation of the editing property tests; ≥ 100 000 nightly). Each `breaking.method` value is run; condensing on and off. Failing cases are shrunk and kept (SPEC-901 C7) | R-51, INV-01, INV-07 | L3 property |
| **T-032-02 Cache audit.** In Test builds (RT-94 level 3), after each plan, a sample of valid cached unit results (all in dedicated runs) is recomputed fresh by R-71 and compared byte for byte | INV-02, R-27 | L2/L3 |
| **T-032-03 Trace honesty.** A read-logging build records every read below R-12's interface; every logged read must be in the unit's trace and within its declared reach; and, per stage, changing an input not in a unit's trace leaves the unit's output unchanged (as T-030-02 does for style footprints) | R-12, R-23, INV-03 | L3 |
| **T-032-04 Stamp sufficiency.** For random commits and environment changes, every input unit (including score-level objects and scale and environment inputs, R-20 item 5, R-25a) whose canonical content changed has a new stamp (checked against content fingerprints computed fresh); every use of the catch-all (R-20 item 6) is reported | R-20, R-21, R-25a; M R-178 | L3 |
| **T-032-05 Determinism.** G3 and G3a identical on Windows and macOS, 1 to 64 workers, pool, single-threaded and seeded executors (RT-48), with and without caches, after cancellation | R-67, R-68, INV-04 | D1 parity |
| **T-032-06 Eviction invisibility.** As T-032-01 with the layout budget set to 1 MB and with simulated OS memory pressure (B-MEMPRESS) | R-49, R-50 | L3 |
| **T-032-07 Locality counters.** Per edit kind, the recomputed unit counts of PT-032-10 and the context propagation length are recorded and checked; B-EDIT on BB-18×200 vs BB-18×2000 and PAGES-500 vs PAGES-1000 | PT-032-08, PT-032-10, APP-152 | benchmark |
| **T-032-08 Line breaking.** (a) For each method, incremental S3 equals fresh S3 on **sequences** of random width, lock and break changes in long segments, including edits on both sides of an earlier convergence point; (b) the convergence cutoff (R-41 item 2) never changes the result (run with and without it), and after every edit the DP table as read (with pending offsets) equals the fresh table (INV-02); (c) INV-07, including a first bar of a system made narrower under `firstFit` (R-42); (d) R-44's moved-system counts reported per method; (e) the first-page final prefix of R-66 equals the corresponding prefix of the full fresh S3 | R-40 to R-42, R-44, R-66 | L3, report |
| **T-032-09 Page breaking with bounds.** For random documents, S7's decisions made with bounds equal those made with exact heights; bounds contain the exact height; after random height changes (spacers, added staves), incremental S7 with the restart and re-join rule equals fresh S7; a page-fill change re-emits systems whose within-system stretch changed | R-43, R-43a | L3 |
| **T-032-10 Publication.** No published page mixes revisions; exports never receive pending pages; the visible page is complete before any non-visible page of the same revision (event order on the seeded executor) | R-56, R-59, R-61, INV-05 | L3 |
| **T-032-11 Rounds canonical.** Condensing and S6 → S5 rounds reach the same result incrementally and fresh, and the same after edits that are undone | R-15, R-31 | L3 |
| **T-032-12 Continuous view.** Segment boundaries are a function of the snapshot; a single-bar insertion changes at most the containing segment and its successor in ≥ 99 % of cases on the corpus; offsets move without re-emitting unchanged segments | R-62, R-63 | L3, report |
| **T-032-13 Golden layouts.** G3 and G3a goldens for the M06 corpus with every bundled music font (S-030 §5.13, ENG-112), of kinds per S-030-R-111 | R-51 (fresh path) | golden |
| **T-032-14 Benchmarks.** PT-032-01 to PT-032-12, PB-022, PB-024, PB-025 (PB-030 from M07), PT-030-01 and PT-030-02, including both breaking methods on B-EDIT-2 and B-LAYOUT (SPEC-900-R-63), the survivor-merge distance of R-66, and the per-stage timestamps of SPEC-900-R-72 | §8, R-66 | benchmark |
| **T-032-15 Annotation only.** Link commands and marker toggles start no layout job; printed G3 unchanged | R-30, R-34, INV-06 | L3 |
| **T-032-16 Laying out twice.** A second layout of the same snapshot recomputes nothing and yields identical output | R-54 | L3 |
| **T-032-17 Sharing.** A part laid out after the score reuses S0/S1 variants where traces match, and its G3 equals a fresh part layout with an empty shared store | R-47 | L3 |

## 10. Open questions

### 10.1 For the owner `[owner]`
- **Q-032-01 Continuous (scroll) view: staff spacing.** In the continuous view, should the distance between two staves stay the same along the whole piece (proposed: yes, set by the most crowded passage, so staves never jump up or down while you scroll), or follow each passage's own needs (tighter on average, but staves shift slightly as you scroll)?
- **Q-032-02 Preparing parts in the background.** Should Jubelle keep every part laid out in the background while you work on the score (switching to any part is then instant, at the cost of more memory and some battery), or only the parts you have opened in this session? Proposed: parts you have opened, plus all parts while the computer is on mains power.
- **Q-032-03 Line breaking (DN-20)** remains your decision after the M06 comparison PDFs; both methods are built (R-40), and SPEC-034 will show you, beside the PDFs, how many systems moved per edit with each (R-44).

### 10.2 Items to confirm `[confirm]`
| ID | Item | Where settled |
|---|---|---|
| C-032-01 | Integer costs, DP state, per-term position reads (k, m), shift-invariant tie rule and a W valid for the current revision for the convergence cutoff; survivor-merge look-ahead; `firstFit` restart and re-join state (R-41, R-42, R-66) | SPEC-034 |
| C-032-02 | Height bounds, prefix-decidable page breaking and its look-ahead, page-independent available widths, within-system stretch as an E input, page state for re-joining, continuous-view staff distances (R-43, R-43a, R-63) | SPEC-035 |
| C-032-03 | Content and equality of S0 contexts; declared reads of the next bar and partner staves (R-26) | SPEC-040, SPEC-033 |
| C-032-04 | Local boundary predicate for multi-bar rests (R-32) | SPEC-034 |
| C-032-05 | Condensing affected range and rounds (R-31) | SPEC-082, SPEC-083 |
| C-032-06 | S6 → S5 rounds start canonical (R-15) | SPEC-038 |
| C-032-07 | Reading of RT-42: a result with an unchanged full trace is the result for the newer revision (R-59) | SPEC-002 |
| C-032-08 | B-LAYOUT clears layout caches; layout budget 256/128 MB; display documents accounted under PB-114 (R-48, §8 note) | SPEC-900 (C-19) |
| C-032-09 | Change summaries carry the setting IDs of style edits as property IDs, and annotation objects are recognisable by kind (R-20 items 3, 4); otherwise P-032-01 | SPEC-001 (no change expected) |
| C-032-10 | PT-030-03 ("page margin" edit causes no re-run before S7): true for top and bottom margins only; left and right margins change the available width and so S3 (R-29) | SPEC-030 |
| C-032-11 | Visible-region report with anchor (R-57) | SPEC-091 |
| C-032-12 | Segment parameters (4, 16 bars, 2 048 sp, k = 8) measured (R-62) | M06 measurement |
| C-032-13 | All §8 numbers and R-48's per-stage memory figures; `totalFit` first page on PAGES-1000 (R-66) | M06 measurement |
| C-032-14 | System independence respected by the M07 element specifications (R-24) | SPEC-036 to SPEC-039, SPEC-041 |
| C-032-15 | Skeleton kept 10 minutes for layouts no longer shown (R-49 item 1) | M06 measurement |
| C-032-16 | No S0 setting is font-dependent; stage style hashes are over resolved values after `font` resolution and conversion to quanta (R-25, R-28) | SPEC-030 |
| C-032-17 | Font re-resolution advances the document's environment epoch and notifies layout (R-21); "default staff space" in SPEC-031 means SPEC-050's reference staff space (R-01) | SPEC-031 |
| C-032-18 | Reference mode (all reuse paths off) as the from-scratch oracle under SPEC-901-R-29 (R-51) | SPEC-901 |
| C-032-19 | Continuous-view placements beyond ±2³⁰ q (R-63); emission per edit inside SPEC-050's chain shares (§8) | SPEC-050 |
| C-032-20 | Clock- or file-derived furniture tokens only as environment inputs (R-25a item 4) | SPEC-035, SPEC-081 |

### 10.3 Proposed changes to SPEC-001 (for the owner)
SPEC-001 v0.4 is approved (OD-901). **None is required**: stamps are derived from the change summary as M R-176 defines it. Optional only, if C-032-09 finds the summary insufficient:
- **P-032-01** Add "annotation-only" as an explicit value of the change summary's dirty layout scope (M R-176), alongside music-level, layout-only and style-level, so that link and marker commands (SPEC-141-R-72) declare it directly rather than being recognised by the kinds of objects they touch.

### 10.4 Uncertainties stated plainly
- The stage shares in §8 are estimates from the work's nature (a few microseconds per staff-bar per stage, one system per one-note edit), not measurements; the per-staff-bar memory split likewise.
- The convergence cutoff of R-41 is exact by the argument given (with the pending offsets of 0.2), but how often it fires early depends on SPEC-034's cost function; R-44's counts will show it. Likewise, how soon survivor paths merge for the first page (R-66) is unmeasured.
- Whether S7's height bounds are tight enough to avoid finishing earlier systems in practice depends on SPEC-035; T-032-09 checks correctness, PT-032-02 the speed.

## 11. Change log
| Version | Date | Change |
|---|---|---|
| 0.1 | 9 Dec 2026 | First draft (session `2026-12-09-A-SPEC-032-layout-pipeline`). Status **Draft**. |
| 0.2 | 9 Dec 2026 | Review R19 (`reviews/SPEC-032-review-R19.md`) applied. **B1:** convergence cutoff records pending offsets so the cached DP table as read equals the fresh table; W valid for the current revision (R-41, INV-02, T-032-08). **M1:** k and m from every position-indexed S3 input; segment-wide changes set k = 0 (R-41). **M2:** `firstFit` restarts at the earliest system whose decision read a changed position (R-42, INV-07). **M3:** result parts with changed-at stamps; validity checked in dependency order; reverse dependency index (§4, R-12, R-14, R-23, R-27). **M4:** score-level objects and a catch-all in change intake (R-20 items 5, 6). **M5:** environment epoch for font re-resolution without a commit (§4, R-21, R-25, R-51, R-59, INV-01, INV-05). **M6:** scale and font-derived inputs in traces (new R-25a; R-10 rows; R-28; R-47). **M7:** page-independent widths, within-system stretch as E input, incremental page breaking (R-43, new R-43a; R-10 S7 and E rows). **M8:** survivor-path merging for the first page with `totalFit` (R-66, PT-032-05, §5.11). Minor: m1 PT-032-04 sum; m2 Low Resource budget; m3 S7 reach reference; m4 R-01 reasoning; m5 reference-mode oracle; m6 other layout budgets; m7 INV-01 limit for continuous offsets; m8 S0.1 sharing; m9 clock-free furniture; m10 canonical bytes; m11 condensing across stored breaks. New items C-032-16 to C-032-20. No owner decision added. Status **Reviewed (agent)**. |
