# SPEC-023: Selection, clipboard and Find and Select (model level)

| Field | Value |
|---|---|
| ID | SPEC-023 |
| Title | Selection, clipboard and Find and Select (model level) |
| Status | **Reviewed (agent)** (not yet approved by the owner) |
| Version | 0.4 |
| Date | 4 Dec 2026 (0.1); 5 Dec 2026 (0.2, after review R9); 6 Dec 2026 (0.3, consistency revision A-XREF-2); 9 Dec 2026 (0.4, combined re-review R16) |
| Authoring session | `sessions/2026-12-01-A-SPEC-023-selection-clipboard-find.prompt.md` (prompt written 1 Dec, first used 4 Dec, with the coordinator's launch note of 4 Dec), fresh specification agent, environment ENV-A |
| Reviewers | R9 (`sessions/2026-12-05-R9-review-SPEC-023.prompt.md`), fresh agent; review in `reviews/SPEC-023-review-R9.md`: 0 Blocker, 14 Major (all applied in 0.2), 23 Minor (some applied, the rest open, §10.4) |
| Inventory items covered | **Primary (engine and data side; the dialogs and menus are SPEC-096):** NOT-049, NOT-067, NOT-068, NOT-069, NOT-070. **Shared with SPEC-021 (this spec adds the parts SPEC-021 leaves out, §5.1):** NOT-028 (selection anchoring, extending and shrinking, the clipboard service and the system-clipboard flavours; the copy, cut and paste *semantics* stay in SPEC-021 §10). **Interfaces only:** CND-051 (selection on condensed staves: the selection value this spec defines; the mapping is SPEC-083); ARR-059 (a selected passage as the input of "Link to…"; SPEC-141); PLY-014, PLY-045, PLY-047 (a selection as the input of "Articulation playback for selection"); PLY-026 (loop playback of a selection: the time span of a selection, *added: professional baseline*); APP-086 (a selected rehearsal mark highlights its timeline marker: the selection notification); APP-042 (status-bar data: SPEC-021-R-025, used unchanged); ENG-037 (the image flavour reuses page-graphics rendering, *added: professional baseline*). *(0.2, review R9 m1)* Also interfaces: NOT-001 and ARR-001 (Harmonise: "select a melody", R-128); NOT-014 (chord identification on a selection, R-128); NOT-012 (transpose a selection: the enumeration it acts on); PLY-131 (a stretch of recorded tempo points as a list selection, R-13); PLY-132 (re-record bars N–M: the span, R-124); APP-087 (a marker click may set the view's selection, R-29); NOT-015 (Copy lyrics reuses the lyric text rule of R-110). |
| Depends on | SPEC-001 v0.2 (Reviewed (agent)) *(0.4, R16 A-09: now v0.4, Approved (owner), OD-901; the requirements cited here are unchanged in substance)*; SPEC-021 v0.3 (Reviewed (agent)): §5.6, §6 and §10 are the base this spec builds on; SPEC-020 v0.3 (Reviewed (agent)): selection before and after each step; SPEC-010 v0.3 (Reviewed (agent)): the fragment package, SPEC-010-R-30, R-31, R-37; SPEC-002 v0.2 (Reviewed (agent)): contexts, jobs, untrusted-input limits; SPEC-900 v0.2 and SPEC-901 v0.2 (Reviewed (agent)): benchmark names, layer targets, test layers and tiers *(0.2, review R9 M14)* *(0.3, A-XREF-2: SPEC-900 v0.4 takes in this specification's targets, §8; reference-document names follow SPEC-900 v0.3 R-16 and R-18)*; SPEC-012 (MusicXML, not yet written), SPEC-083 (condensed editing, not yet written), SPEC-096 (selection and Find and Select UI, not yet written), SPEC-141 (linked passages, not yet written): `[confirm]` wherever they are used. *(0.3, A-XREF-2)* SPEC-141 is now written (v0.3, Reviewed (agent)); its points of contact with this specification (R-08, R-127, R-165, C24) are agreed with it. |

## 0. Summary for the owner (plain language)
This document defines, behind the screen, **what you have selected, how that selection behaves while you edit, what goes onto the clipboard when you copy, and how Find and Select finds music**. The dialogs and menus come later (SPEC-096); this is the part that must be exactly right so that the dialogs can be simple.

Another document (SPEC-021, editing operations) already says what Copy, Cut and Paste *do to the music*: for example, that music pasted from a trumpet onto an alto sax keeps its sounding pitch, and that a paste never changes time signatures. This document does not repeat or change those rules. It adds what SPEC-021 leaves open, and it lists every paste case as a test (Appendix C).

The main choices, and why:
1. **A selection is tied to the music, not to bar numbers or screen positions.** If you select bars 9–12 of the trumpets and then insert two bars at bar 1, your selection is still the same music (now bars 11–14). If you insert a bar *inside* the selection, it grows to include it; bars inserted just *after* it stay outside it, exactly as for linked passages. If music you selected is deleted, the selection shrinks to what is left, or moves to the rest that was left behind.
2. **One search engine does everything.** "Select similar", "Select all staccatos in this staff", "Select notes with the same pitch" and the full Find and Select dialog are all the same thing underneath: a *query*. So they behave consistently, they are all fast, and anything the right-click menu can do, the dialog can do too.
3. **Find and Select queries are built from plain criteria** taken from your requirements: kind of item, instrument, staff, voice, pitch range (written or sounding), length, articulation or marking, bar range, the current selection. Criteria combine with "and"; a criterion can accept several values ("staccato or tenuto") and can be turned round ("not in voice 1"). A live count is shown before anything is selected.
4. **Saved filters live in your own settings, not in the score**, as you asked. A saved filter names instruments by name ("Trumpet 1"), so it works in every score that has a Trumpet 1, and says plainly when a score has none.
5. **Queries also have a short written form**, e.g. `notes in "Trumpet 1" where has staccato and value is eighth`. You never have to type it; the dialog builds it. It exists so that saved filters can be read, shared, used in scripts and quoted in bug reports. Whether the dialog should show it at all is a question for you (§10).
6. **The clipboard holds an exact copy** in Jubelle's own format, so copy and paste between two scores, or between two open copies of Jubelle, loses nothing. At the same time Jubelle puts **MusicXML** on the clipboard so other notation programs can paste it, and **plain text** so that copying lyrics or text into an e-mail works. A **picture** of the selection is offered by a separate "Copy as image" command, not by every Copy, because drawing it takes time (§10 asks you to confirm).
7. **Nothing on the clipboard reveals private information**: no file paths, no user names, and clipboard contents never go into logs.
8. *(0.2)* **Selecting bars and pressing Delete never removes links, playback settings or page breaks** unless you ask for them in the selection filter; by default the filter covers "all music".

Questions for you are in §10.1.

---

## 1. Scope and non-goals
### 1.1 Scope
This specification defines, independently of any user interface:
- the **selection value** in full: its kinds (refining SPEC-021-R-017), its anchor and active ends, its staff set, its filter, its serial form for the history and the journal;
- **stable anchoring**: how a selection follows the music across edits, undo and redo, edits made in another window, layout switches and background transactions (refining SPEC-021-R-024);
- the **selection filter**: its categories mapped to SPEC-001 element kinds (refining SPEC-021-R-020), presets, and where it applies;
- **building, extending and shrinking** a selection: the units (event, beat, bar, system, page, flow, staff), anchor and active ends, minimum size, and how system and page units use the layout (refining SPEC-021-R-022, R-023);
- **select similar** and **select by property** as derived queries, with their scopes (NOT-069);
- **Find and Select**: the query model (targets, scopes, criteria, combination), its written text form (Appendix B), evaluation, the live count, results as a selection, combination with the current selection, saved queries in user settings (NOT-049, NOT-067, NOT-068);
- the **clipboard service**: the in-process clipboard slot, its lifecycle, the flavours put on and read from the system clipboard (private fragment, MusicXML, plain text, image `[confirm]`), versioning, size limits and privacy;
- **paste sources and destination resolution**: which clipboard content a paste uses, and how a selection becomes a SPEC-021 paste destination, including cases SPEC-021 does not yet settle (§5.14), proposed as `[confirm]` changes to SPEC-021;
- **derived uses** of a selection by other features: its time span and instrument set (loop playback, articulation playback for selection, linked-passage creation);
- performance targets, invariants and test obligations, including a paste case matrix (Appendix C) that tests SPEC-021's paste rules.

### 1.2 Boundary with SPEC-021, SPEC-010 and SPEC-020
The coordinator's launch note asks for a defined boundary instead of redefinition. This is it:

| Topic | Owner | This specification |
|---|---|---|
| Selection kinds none, single, list, range | SPEC-021-R-017 | adopts them; adds anchor and active ends, the compound range across flows `[confirm]` (R-07, R-08) |
| Range enumeration order and contents | SPEC-021-R-018, R-019 | uses them unchanged |
| Filter categories | SPEC-021-R-020, R-021 | maps each category to SPEC-001 kinds (Table 2), adds presets and rules for lists (§5.5); a category added here is proposed to SPEC-021 `[confirm]` |
| Selection operations (single, list, extend, select similar, Find engine) | SPEC-021-R-022, R-023 lists them | defines each one exactly (§5.6 to §5.10); SPEC-021-R-022's Find bullet is satisfied by §5.8 to §5.10 |
| Selection after an edit, undo and redo | SPEC-021-R-013 (each command's own resulting selection), R-024 (remapping) | refines R-024 into a full remapping algorithm (§5.3); does not change the command-supplied selections of R-013 |
| Copy, Cut, Paste, Paste special, Repeat selection, list-fragment paste, links and the clipboard | SPEC-021 §10 (R-096 to R-106) | **not redefined**. Cited. Appendix C turns those rules into a test matrix. §5.14 adds only: which source to paste from, destination resolution for selections SPEC-021 does not cover, each marked `[confirm]` for SPEC-021 |
| The fragment's bytes (package, `fragment.json`, `provenance.json`, the `editing` member) | SPEC-010-R-31; SPEC-021-R-107 | uses them; adds the clipboard-side rules (flavours, limits, staleness, privacy) and asks SPEC-010 for a private clipboard format name `[confirm]` (C-05) |
| History steps store selection before and after | SPEC-020-R-06, R-07, R-66 | defines the serial form of the selection value it stores (§5.16), with compaction for very large lists `[confirm]` (C-07) |
| Text clipboard inside a text editing session (typing in a text box) | the text editor of the UI (SPEC-096 and the text specification) | non-goal |

### 1.3 Non-goals (and where they go)
| Not defined here | Belongs to |
|---|---|
| Dialogs, menus, right-click entries, mouse gestures, shortcut keys, the selection highlight, the Find and Select window | SPEC-096 (selection and Find and Select UI), SPEC-092 (workflow profiles and shortcuts) |
| Hit testing (which element a click means) | SPEC-091 (canvas) and ARCH §5.7; on condensed staves SPEC-083 |
| What Paste does to the music | SPEC-021 §10 |
| Proofreading checks (they are not queries over a selection) | SPEC-143; it MAY reuse the query engine for "select all findings of this kind" |
| MusicXML encoding of a fragment and MusicXML reading | SPEC-012 (this spec states only that the flavours exist and how a paste chooses between them) |
| Rendering of the image flavour | the rendering specifications (SPEC-05x); this spec states what region is drawn and when |
| Accessibility announcements of selection changes | the accessibility specification (SPEC-9xx); this spec supplies the notification and the description text (SPEC-021-R-025) |
| A clipboard history (several earlier copies) | not planned; §10.1 Q-23-09 asks the owner |

---

## 2. Inputs used
**The owner's requirements (verbatim inputs):**
- `inputs/user/2026-12-01 Jubelle Next - Begin the Independent Development Process.md` (BR): §3, the feature list "Selection, copying, pasting, undo, and redo"; §12 "Do not copy the existing MuseScore-based interface".
- `inputs/user/2026-11-14 Requirements (authoritative).md` (REQ): "Defined Linked Musical Passages" ("manually select a passage in one instrument and link it…"); "Composition Timeline" ("Selecting a rehearsal mark in the score should highlight its corresponding timeline marker"); "Performance, stability, and reliability".
- `inputs/user/2026-12-01 Owner messages (verbatim).md`: no item on selection or the clipboard (checked).

**Screened inputs:**
- `inputs/screened/feature-brief.md` (FB): §Q ("Find and Select…: e.g. every staccato eighth in one instrument"); §W **Advanced selection: Find and Select** [P6P A2]: the criteria (element type, instrument by name, staff, voice, pitch range "above F5" written or sounding, duration range "shorter than an eighth", articulation or marking type "every staccato in Trumpet 1", measure range or the current selection), combined criteria, a live match count before selecting, filters saved in user settings and not in the score, quick entries in the right-click Select menu; the black-box baseline "select similar (whole score, same staff, in range), select by the same type, staff, measure, beat or system, and select notes by pitch, notehead, type, duration, string, beat, measure, staff or voice, with add, replace or subtract, within the selection"; "a selection filter (which voices and element types a range includes)"; §V (the owner approved "Advanced Selection and Filtering" second in the Phase 6 order); §Z (articulation playback passages "over the selection, one per instrument in the selection"; they move with copy and paste); §AG (links "move with cut-and-paste; a pasted copy is not a second link"); §Y and §U (plain language, no technical text on screen).
- `inputs/screened/condensing-requirements.md` (CR) "Editing": "clicking a note on a condensed staff selects its real note; for an a2 note, both players' notes are selected, and Tab cycles between them".

**Repository documents:** `FEATURE_INVENTORY.md` (items listed in the header); `ROADMAP.md` (M02 scope "selection model (range, list, filters)… Find and Select engine (criteria, counts)"; M13 "selection and Find and Select UI"; catalogue row 7); `DECISIONS.md` (D-009 numbering; DN-16; DN-18); `architecture/ARCHITECTURE.md` v0.3 (§5.2 editing layer; §5.7 hit testing, selection overlays drawn separately; §6 ARCH-R-31, ARCH-R-33, ARCH-R-58; §7 `SelectionChanged` per view); `architecture/BENCHMARKS-AND-TESTING.md` (B-EDIT-3 "select all, add staccato to every eighth (Find and Select)"; the reference documents); SPEC-001 v0.2 (R-006, R-028, R-038 to R-040, R-045, R-048, R-054, R-063, R-064, R-083 to R-089, R-112, R-114, R-155 to R-166, R-176, R-186, R-189, R-208, R-209, R-217); SPEC-002 v0.2 (R-02, R-03, R-05, R-07, R-34 to R-38, R-87, R-102, R-130); SPEC-010 v0.3 (R-30, R-31, R-37, P-20); SPEC-020 v0.3 (R-06, R-07, R-11, R-39, R-66; interface I-6); SPEC-021 v0.3 (R-002, R-012, R-013, R-015, R-016, R-017 to R-025, R-096 to R-107, R-214, R-215; C-21-04, C-21-14; Q-21-15, Q-21-23); SPEC-900 v0.2 (Reviewed (agent); interaction-latency sample sizes, B-SELECT, B-FIND, PB-011 to PB-013, PB-148); SPEC-901 v0.2 (Reviewed (agent); layers L2 to L13, tiers, fakes for OS services including the clipboard, R-160 cost register).

**Public standards and literature:**
- W3C Music Notation Community Group, *MusicXML 4.0* (2021): the media types `application/vnd.recordare.musicxml+xml` (uncompressed) and `application/vnd.recordare.musicxml` (compressed, `.mxl`), as registered with IANA; the `score-partwise` document structure. Used for the MusicXML clipboard flavour. Platform clipboard identifiers for MusicXML (a macOS Uniform Type Identifier, a Windows registered clipboard format name) were not found in the specification pages read for this draft: `[confirm]` in SPEC-012.
- *The Unicode Standard* and Unicode Standard Annex #15 (normalisation forms) and the default case folding of the Unicode Character Database: used for matching instrument names and text in queries.
- RFC 2119 (requirement words); RFC 8259 (JSON) for saved queries; ISO/IEC 14977 (EBNF) notation for Appendix B.
- Platform clipboard documentation (public, black-box): the Windows clipboard (registered clipboard formats, delayed rendering, the clipboard sequence number) and the macOS pasteboard (pasteboard types, lazy data providers, the change count). Used only for the general facts that both platforms support several flavours at once, custom flavours, deferred production of a flavour, and a counter that changes when another program takes the clipboard. Exact API choices belong to the application layer `[confirm]` in the platform specification.
- E. Gould, *Behind Bars* (Faber, 2011): beats and beat groupings in simple, compound and additive metres (used for the beat unit and beat criteria, through SPEC-001-R-032).
- General computer science: query evaluation by predicate filtering over an ordered scan (any database text); recursive-descent parsing of a context-free grammar (Aho, Lam, Sethi and Ullman, *Compilers: Principles, Techniques, and Tools*, 2nd ed., 2006).

**Black-box knowledge of other programs** is used only where the screened brief already records it (FB W "black-box baseline") and is labelled where it appears. No source code, internal names or file-reading code of any notation program was consulted.

---

## 3. Design principles (the reasoning behind the design)
- **P1. Selections name music, not places on the page.** A selection is made of model IDs and SPEC-001 Positions (bar ID, offset, grace slot). Bar IDs are permanent (SPEC-001-R-028, R-029), so a selection survives insertion and deletion of bars elsewhere without any work. Page coordinates, bar numbers and indexes are never stored. *Reasoning:* the same property that keeps timeline markers and linked passages attached to the right music (SPEC-001 §0 item 3) applies to the selection, and it makes remapping after an edit cheap (proportional to the change, not the score).
- **P2. Remapping is conservative and explainable.** After an edit, a selection keeps what still exists, replaces a deleted element by what took its place when the editing layer says so, and otherwise shrinks. It never grows to include music the user did not select, except where bars are inserted inside a selected range (the user selected "this stretch"; the stretch got longer) and where outward re-snapping (R-10) takes in the whole of a note that an edit wrote across the range's old boundary *(0.2, review R9 m6)*.
- **P3. One query engine.** Select similar, select by property, select all of a kind, the right-click Select entries and the Find and Select dialog all produce a **query** (§5.8) evaluated by one engine. *Reasoning:* the inventory lists about twenty selection commands (NOT-069); built separately they would disagree in edge cases (grace notes, cue notes, ties, hidden staves). One engine gives one set of rules and one set of tests.
- **P4. Queries are data.** A query is a value with a structured form (for the dialog and for storage) and a text form (for reading, scripts and bug reports), which convert into each other without loss. *Reasoning:* saved filters must outlive program versions and be inspectable; a value can be versioned, validated and tested; a dialog state cannot.
- **P5. The model clipboard is exact; other flavours are courtesy.** The private flavour carries SPEC-010's fragment package, which round-trips every object (SPEC-010-INV-11). MusicXML, plain text and images are lossy views produced for other programs. Paste prefers the exact flavour whenever it is present and current.
- **P6. Reading the clipboard is reading untrusted input.** Clipboard data can come from any program. It is validated with the same limits as a file (SPEC-002-R-87, R-130) and failure is a plain message, never a crash.
- **P7. Selection is view state.** It belongs to a view of a document, is never saved in the score file and is never an undo step (SPEC-020-R-39). The history stores it beside each step only so that undo and redo can restore it (SPEC-020-R-06, R-07).
- **P8. Engine functions are pure.** Every selection operation and every query evaluation is a deterministic function of (snapshot, selection, parameters), and where it needs the engraved layout (system and page units, the image flavour) it takes a layout snapshot as an explicit input. *Reasoning:* this is SPEC-021-R-002's rule for commands, extended to view operations so they can be tested headlessly (ROADMAP M02 owner check).

---

## 4. Concepts and definitions
SPEC-001 and SPEC-021 terms (Position, flow time, event, attachment, spanner, layout, fragment, destination, displayed pitch) are used with their meanings there.

| Term | Definition |
|---|---|
| **View** | One presentation of one document to which a selection belongs: a document window or tab showing one layout (full score, a part, a custom layout) in page or continuous mode. Two windows on the same document are two views with separate selections (ARCH §7, `SelectionChanged` per view). |
| **Selection value** | The complete description of what is selected in a view (§5.2): its kind, the elements or range, the anchor and active ends, the filter, and the revision it was last remapped to. |
| **Anchor end, active end** | Of a range: the end that stays fixed when the range is extended (where the user started) and the end that moves. Of a list: the anchor element is the last one added (SPEC-021-R-017). |
| **Compound range** | A range across several flows: an ordered sequence of single-flow ranges with one staff set, contiguous in flow order (R-08) `[confirm]`. |
| **Successor hint** | A pair (deleted ID → replacing ID) that an editing command may attach to its proposal, telling remapping what took a deleted element's place (e.g. a deleted note's event → the rest left behind). |
| **Presentation alias** | An element seen on screen that stands for one or more real model elements: a condensed note standing for two players' notes, a tablature fret standing for a note of the source staff, a cue note standing for its source note. The selection holds only the real elements (R-26). |
| **Filter** | The selection filter of SPEC-021-R-020: allowed voices and element categories (§5.5). |
| **Query** | A value describing a set of elements to find (§5.8): a target, a scope and criteria. |
| **Target** | What a query selects: notes, events, rests, or attachments or spanners of given kinds (Table 4). |
| **Scope** | Where a query looks: the whole score, some flows, a bar range, some instruments or staves, the current selection, or a combination (§5.8.2). |
| **Criterion** | One condition on a candidate element: a property, a relation and a value set, optionally negated (§5.8.3). |
| **Combination mode** | How a query's result combines with the current selection: replace, add, subtract, intersect (SPEC-021-R-022; FB W "add, replace or subtract, within the selection"). |
| **Derived query** | A query built automatically from an element and a scope by Select similar or Select by property (§5.7). |
| **Saved query** | A named query stored in user settings (NOT-068), optionally shown as a quick entry in the Select menu. |
| **Clipboard slot** | The process-wide in-memory record of the last fragment Jubelle copied (§5.12). |
| **Flavour** | One representation of the clipboard content on the system clipboard: private fragment, MusicXML, plain text, image (§5.13). |
| **System clipboard change counter** | The platform's counter that changes whenever any program replaces the system clipboard's content (public platform behaviour); used to tell whether the clipboard slot is still what the system clipboard holds. |
| **Span of a selection** | The flow-time interval and staff set a selection covers (§5.15). |

**Table 1. Abbreviations used for requirement references.** "M R-nnn" = SPEC-001-R-nnn; "E R-nnn" = SPEC-021-R-nnn; "U R-nn" = SPEC-020-R-nn; "F R-nn" = SPEC-010-R-nn; "RT R-nn" = SPEC-002-R-nn. In normative text full IDs are used.

---

## 5. Normative requirements
Conventions: MUST, SHOULD, MAY as in RFC 2119. Names of fields are illustrative; the implementation chooses its identifiers.

### 5.1 Boundary rules
*Covers NOT-028 (boundary).*

**SPEC-023-R-01** This specification MUST NOT change the effect of any SPEC-021 command on the document. Where a rule here needs a change in SPEC-021, SPEC-010 or SPEC-020, it is stated as a proposal marked `[confirm]` and listed in §10.2; until the other specification accepts it, the other specification's text governs.

**SPEC-023-R-02** The selection operations of §5.6 and §5.7, the query engine of §5.8 to §5.10 and the destination resolution of §5.14 MUST be implemented in the engine's editing layer (ARCH §5.2, L2 `edit`), with no dependency on a UI toolkit, so that `jubelle-cli` and the test suite can drive them (ARCH-R-01; ROADMAP M02 owner check).

**SPEC-023-R-03** The clipboard service of §5.12 and §5.13 MUST be split into (a) an engine part, which builds, encodes, decodes and validates flavours from snapshots and bytes, with no platform calls; and (b) a platform adapter in the application layer, which moves bytes to and from the operating system's clipboard. Tests MUST be able to replace (b) with a fake clipboard (SPEC-901 "fake clipboard").

**SPEC-023-R-04** Every selection operation, query evaluation and flavour encoding MUST be a deterministic function of its explicit inputs (snapshot, optional layout snapshot, selection value, parameters, user preferences), in the sense of SPEC-021-R-002: no clock, no random source, no reading of the writer's working state. *Exception:* the platform adapter reads the system clipboard and its change counter.

### 5.2 The selection value
*Covers NOT-028, NOT-070; refines SPEC-021-R-017, SPEC-001-R-166.*

**SPEC-023-R-05** A selection value MUST hold:
- **kind**: none, single, list or range (SPEC-021-R-017), or compound range (R-08, `[confirm]`);
- for **single**: one element ID;
- for **list**: an ordered sequence of distinct element IDs and an **anchor element** (a member of the list);
- for **range**: flow ID; start and end Positions (SPEC-001-R-038) in the normal form of R-164, start < end in (flow time, grace slot) order (SPEC-001-R-040); an **ordered staff set** (staff IDs, ordered by the active layout's staff order at the time the range was made); the **anchor interval** [a0, a1), the first unit the user selected (an event, a bar…), which lies inside [start, end); the **active end** (`start` or `end`, the end that moves when the range is extended, §5.6); and, for staff extension, the **anchor staff** (the staff where the range was begun) and the **active staff**;
- the **filter** in force (§5.5), for ranges; lists and singles carry no filter (R-33);
- the **revision** of the document the value was last remapped to (§5.3), and the **view** it belongs to.

**SPEC-023-R-06** A selection value MUST contain only IDs of **real model objects** (SPEC-001-R-155): never IDs of derived or presentation objects (condensed staves, cue notes, mirror-staff frets, beams, accidentals, multi-bar rests, instrument-change labels, generated layout objects). Selecting a derived object on screen MUST select the real object it stands for (R-26, R-27).

**SPEC-023-R-07** The anchor and active ends MUST be kept through every operation that does not replace the range. *Reasoning:* "extend to the right, then back to the left" must shrink, not flip, as users of notation programs expect (black-box common behaviour); this needs to know where the user started.

**SPEC-023-R-08** `[confirm]` (C-01; Q-23-08) **Compound range.** A range MAY cover several flows. It is stored as an ordered sequence of single-flow ranges with the same ordered staff set (staves of players not taking part in a flow are simply absent there, SPEC-001-INV-008), contiguous in flow order: every flow strictly between the first and the last is covered entirely, the first runs to its flow's end, the last starts at its flow's start. It is produced only by "Select all" in a score with several flows (R-46) and by extending a range across a flow boundary (R-41). Commands that need a single-flow range (Copy, Cut, Paste destination, linked-passage creation) MUST refuse a compound range with the message "This works on one flow at a time. Select music within one flow." (*0.3, A-XREF-2:* SPEC-141 v0.3 uses this message for "Link to…", its `L-SEVERAL-FLOWS`) Commands that act element by element (transpose, add articulation, delete, Find scope "current selection") MUST accept it. *Reasoning:* SPEC-021-R-017 defines a range as one flow, but "select all, then transpose" must work on a score with several movements. A sequence of ordinary ranges keeps every single-flow rule valid.

**SPEC-023-R-09** A selection value MUST be immutable once published to observers; every operation returns a new value. *Reasoning:* values can then be shared with background jobs (the live count, the image flavour) without locks (SPEC-002-R-35).

**SPEC-023-R-10** Range boundaries MUST satisfy SPEC-021-R-023 (they snap to event boundaries in the union of the selected staves' voices that pass the filter, and never cut an atomic block unless the range lies inside it). When remapping (§5.3) produces a boundary that is no longer an event boundary, the start MUST snap **earlier** and the end **later** to the nearest boundaries (outward snapping), so the range never loses part of an event it covered. *Reasoning:* outward snapping errs on the side of including the music the user had selected; inward snapping could silently drop a note from a following Copy.

**SPEC-023-R-11** A list MAY contain both an element and an element it owns (e.g. an event and one of its notes, or a note and its fingering), because the user may add both explicitly. Enumeration for commands MUST then treat the owned element as covered by its owner where the command acts on owners (e.g. "add staccato" acts on events), so that a command acts on each object once. *Reasoning:* a list made by Ctrl-clicking a chord and then one of its notes should not apply "add staccato" twice.

**SPEC-023-R-12** Every selection value MUST be convertible, by pure functions, to: (a) the **enumerated element list** (SPEC-021-R-018 order; for a list, the list's order); (b) the **span** (§5.15); (c) the status description (SPEC-021-R-025); (d) the serial form (§5.16).

**SPEC-023-R-13** Selections of non-musical objects (frame items, layout breaks, spacers, timeline markers, recorded tempo points in the timeline's tempo lane *(0.2, R9 m1; PLY-131)*, element overrides of the active layout) MUST be single or list selections; a range never contains layout-only objects unless the filter's "breaks and layout spacers" category asks for them (SPEC-021-R-019, R-020), and then only those of the view's layout.

**SPEC-023-R-14** A selection MUST NOT be written to the score file (SPEC-020-R-39). It MAY be written to the recovery journal only inside history steps (SPEC-020 step data, §5.16), and to the per-document view state that the application restores on reopening `[confirm]` (SPEC-096; whether the selection is restored on reopening is a UI decision).

### 5.3 Stable anchoring and remapping
*Covers NOT-028; refines SPEC-021-R-024. Reasoning P1, P2.*

**SPEC-023-R-15** After every committed transaction on a document (an edit in this view or another view of the same document, an undo or redo, a background transaction such as a tempo recording or a Big Band Harmony apply, a linked-passage propagation), every selection value of every view of that document MUST be remapped to the new revision before the next `SelectionChanged` notification or command in that view, using only the change summary (SPEC-001-R-176), the successor hints of the transaction (R-18), the **old snapshot** (the revision the value refers to) and the new snapshot. Remapping MUST NOT create a transaction. *(0.2, review R9 M3)* The old snapshot is needed for what the change summary does not hold: the old bar order (R-19 item 3) and the Positions of deleted events (R-17); it is an immutable handle (SPEC-002-R-19), released once every view of the document has been remapped. Lookups in it are O(log n) and do not change R-23's bound.

**SPEC-023-R-16** **Order.** In the view that issued the command, the command's own resulting selection (SPEC-021-R-013) replaces the selection first; on undo and redo, the stored selection before or after replaces it first (SPEC-020-R-06, R-07; SPEC-021-R-024); then remapping (R-17 to R-23) is applied to that value, so it refers only to live objects. In every other view, remapping is applied to the view's current selection. *(0.2, review R9 m4)* SPEC-020-R-06 and R-07 restore the stored selection in the **active** view; if that view shows another layout than the one the step was made in (e.g. undo in a part of a step made in the full score), the restored value is then reduced by R-22's layout-switch rule.

**SPEC-023-R-17** **Single and list.** For each ID in the value:
1. if the object is live in the new snapshot, it stays (its position in the list unchanged), **even if it moved** to another voice, staff or bar (identity preserved by SPEC-021-R-007);
2. otherwise, if a successor hint names a live replacing object, the replacing object takes its place, unless it is already in the list;
3. otherwise it is removed.

*(0.2, review R9 M2: v0.1's item 3 replaced a deleted note by its event in lists too, which contradicted P2 and INV-07.)* In a **list**, nothing replaces a removed element except a successor hint (item 2), because replacing a deleted note by its chord would add the chord's other notes, which the user did not select. A **single** selection whose element is removed becomes, in this order: (a) the successor named by a hint; (b) for a deleted note whose event is live, that event; (c) for a deleted note or event, the event (rest or chord) that now starts on the same staff and voice at the deleted event's onset, found through the deleted event's Position read from the old snapshot (R-15); (d) otherwise **none**. An anchor element that is removed passes to the last remaining list member. A list that becomes empty becomes none.

**SPEC-023-R-18** `[confirm]` (C-02) Editing commands SHOULD attach **successor hints** to their proposals wherever SPEC-021-R-007 or R-013 implies a replacement (an event split: first fragment; events merged: the merged event; a note deleted from a chord: the chord; a deleted chord: the rest left behind; re-barring: the event at the same flow time). The hints are view data: they are not primitives, are never journalled, and are not stored in the history. *Reasoning:* SPEC-021-R-024 already says a deleted single "becomes the element that replaced it"; hints make that precise without the selection layer having to understand each command.

**SPEC-023-R-19** **Range.** A range's start and end Positions are remapped as follows:
1. **bar still live and not re-barred**: the Position is unchanged (bar ID and offset). Inserting or deleting bars elsewhere therefore needs no work, and **bars inserted between the start bar and the end bar are inside the range** (the range grows; P2). Because of the normal form of R-164, the end bar of a range that ends on a barline is the **last selected bar**, so bars inserted after it, and the deletion of the bar after it, leave the range unchanged *(0.2, review R9 M1)*;
2. **bar re-barred** (its duration changed, SPEC-021 §11.6): the Position is re-anchored to the Position with the same flow time, as SPEC-021-R-008 requires for anchored items, clamped to the flow's end;
3. **bar deleted**: the start moves to offset 0 of the first surviving bar after the deleted range (in the old order); the end moves to the end-of-bar Position of the last surviving bar before the deleted range; if this makes start ≥ end, or no bar of the range survives, the range becomes **none**. *Reasoning:* the same "clip" policy SPEC-001-R-161 applies to time-anchored ranges, so the selection and, for example, a playback passage behave alike when bars are deleted;
4. **bars moved** (SPEC-001-R-163, R-212): the range keeps its bar IDs; if after the move the start bar follows the end bar, the range becomes the bars of the start bar's new contiguous block only `[confirm]` (rare; the editing layer normally supplies the moved range as the command's resulting selection, SPEC-021-R-013);
5. then boundaries are snapped outward (R-10) and put in the normal form of R-164, and the anchor interval is remapped by the same rules and clamped into [start, end) (if it becomes empty, it becomes the first event-boundary interval of the range at the anchor end's side).

**SPEC-023-R-20** **Staff set.** Deleted staves MUST be removed from a range's staff set (if none remains the range becomes none); added staves are never added. If the anchor staff is deleted, the first remaining staff becomes the anchor staff.

**SPEC-023-R-21** **Flow deleted.** A range in a deleted flow becomes none; in a compound range, the deleted flow's part is removed, and if the remaining parts are not contiguous (R-08), the range is reduced to the part containing the anchor end `[confirm]`.

**SPEC-023-R-22** **Layout switch.** When a view switches to another layout (e.g. from the full score to a part, SPEC-001-R-112), the selection MUST be kept if its elements are shown in the new layout; otherwise: list and single selections drop elements of players not in the layout and layout-only objects of the old layout; a range's staff set is intersected with the new layout's staves and reordered to the new layout's staff order. An empty result becomes none.

**SPEC-023-R-23** **Cost.** Remapping MUST cost O(size of the selection value + size of the change summary's deleted and moved sets) (hash lookups), never O(score). Targets: SPEC-021-R-214 (≤ 0.2 ms for a range) and R-150 below.

**SPEC-023-R-24** **Stale selection guard.** Every command and every query receiving a selection MUST check that the value's revision equals the snapshot's revision, and remap first if it does not. A command MUST never act on a selection that refers to a non-live ID (SPEC-021-INV-10).

**SPEC-023-R-164** *(0.2, review R9 M1)* **Normal form of range boundaries.** Every range boundary MUST be stored in this normal form, produced by every operation that creates or changes a range and by remapping:
- the **start** has grace slot as selected (≤ 0) and is never an end-of-bar anchor: a start that falls on a barline is (the following bar, offset 0);
- the **end**, when it falls on a barline, is the **end-of-bar anchor** of the bar before the barline (that bar's ID, offset = its actual duration, SPEC-001-R-038), never (next bar, offset 0); a mid-bar end keeps its offset in its bar;
- a range that ends at the end of its flow therefore ends with the end-of-bar anchor of the flow's last bar.

*Reasoning:* the same rule as SPEC-141-R-09 for linked passages, for the same reason: with an end stored as "the start of the next bar", inserting bars after a selection of bars 9–12 would make it bars 9–14, and deleting bar 13, which was never selected, would move it. The arranger's expectation (FB AF for links: "inserting or deleting bars outside a link shifts it; inserting inside extends it") must hold for selections too, so that a link or a playback passage made from a selection and the selection itself react alike. SPEC-001-R-038 permits the end-of-bar anchor "for spanner ends and structure items"; a selection is application state, not model data, but SPEC-001 should list selection-range ends among its uses `[confirm]` (C-15). *(0.3, A-XREF-2: SPEC-001 v0.4 R-038 now lists them.)*

### 5.4 Views, layouts and presentation aliases
*Covers CND-051 (interface), APP-086 (interface).*

**SPEC-023-R-25** Each view MUST own one selection value. Views of the same document MUST NOT share a selection; a command issued in a view uses only that view's selection. *Reasoning:* the owner may have the score and a part open side by side; a selection in one must not silently become the target in the other.

**SPEC-023-R-26** **Presentation aliases.** When the user acts on a presentation alias, the view MUST resolve it to real elements before calling any selection operation (SPEC-021-R-004):
- a **condensed note** resolves to the real note or notes it stands for; for an a2 note (both players play it), to **both** players' notes as a list whose anchor element is the upper player's note (CR "Editing": "for an a2 note, both players' notes are selected"); the mapping itself is SPEC-083 `[confirm]`;
- a **tablature fret** on a mirror staff resolves to the note of the source staff (SPEC-001-R-020);
- a **cue note** resolves to nothing selectable as a note; selecting it selects the **cue spanner** (SPEC-001-R-089), and SPEC-021-R-004's message applies to note edits;
- a **multi-bar rest** resolves to the range of the bars it stands for, on that staff;
- a **generated swing marking** (SPEC-001-R-107) resolves to itself (it is a stored, linked object).

**SPEC-023-R-27** **Cycling among aliases.** For a selection that came from an alias resolving to several elements, the engine MUST provide `cycleAlias(selection) → selection`, which makes a single selection of the next element of the alias group, in staff order, wrapping around, and a second function that restores the full group. The key that triggers it (Tab, per CR) is UI (SPEC-096, SPEC-083).

**SPEC-023-R-28** Ranges made on a condensed staff MUST contain the real staves of every player the condensed staff shows over that time (SPEC-083 supplies the set `[confirm]`); a range made on a mirror staff contains the source staff.

**SPEC-023-R-29** **Notification.** After every change of a view's selection value (by an operation or by remapping that changed it), the view MUST emit one `SelectionChanged(view, old value, new value)` (ARCH §7). Observers (Properties, status bar, timeline, playback loop range, accessibility tree) MUST read the value; they MUST NOT change it synchronously (ARCH-R-37). The timeline uses it to highlight the marker of a selected rehearsal mark (APP-086; REQ Timeline "Selecting a rehearsal mark in the score should highlight its corresponding timeline marker").

**SPEC-023-R-30** Several `SelectionChanged` notifications in one frame interval MAY be coalesced into one, carrying the first old value and the last new value.

### 5.5 The selection filter
*Covers NOT-070; refines SPEC-021-R-020, R-021.*

**SPEC-023-R-31** The filter MUST consist of: a set of allowed **voices** (1–8, SPEC-001-INV-022; default all) and a set of allowed **categories** (default: every category except the opt-in categories 13, 14 and 15, R-165). Each category MUST be defined by the SPEC-001 element kinds it admits, as in Table 2. Every selectable element kind MUST belong to exactly one category, so that "all categories" admits everything and no kind is filtered by two switches. Rows marked *(proposed)* are additions or assignments that SPEC-021-R-020 does not state; they are proposed to SPEC-021 `[confirm]` (C-03).

**Table 2. Filter categories and the element kinds they admit**

| # | Category (SPEC-021-R-020 wording) | SPEC-001 kinds admitted |
|---|---|---|
| 1 | Notes and rests | chords, notes (pitched, unpitched, slash), rests, bar rests, spaces (internal; never shown), tuplet and two-note-tremolo containers, single-note tremolo (an event property, so it follows its event); *(proposed)* slash regions and bar-repeat spanners (SPEC-001-R-085), because they stand for musical content |
| 2 | Grace notes | grace groups and their chords (SPEC-001-R-052) |
| 3 | Articulations and ornaments | articulations including fermatas (M R-066), jazz articulations (M R-067), ornaments (M R-068), single-staff arpeggios (M R-069); *(proposed)* breath marks and caesuras (M R-070) |
| 4 | Dynamics and hairpins | dynamics (M R-071), hairpins |
| 5 | Slurs | slurs |
| 6 | Ties | the tie property of notes (M R-057); excluding ties leaves them untouched by copy, paste and delete (SPEC-021-R-020) |
| 7 | Other lines | octave lines, pedal lines, trill lines, glissandos and slides, generic staff lines, cross-staff arpeggios and tremolos; *(proposed)* ossias and cue spanners |
| 8 | Staff text and expressions | staff text, expression text, playing techniques (M R-072, R-215); *(proposed)* harp pedal diagrams and capo changes |
| 9 | System text, tempo and rehearsal marks | system text, tempo marks and tempo text, tempo-change lines, rehearsal marks, swing markings; *(proposed)* voltas, repeat and navigation items (selection and deletion only; they never enter a range fragment, SPEC-021-R-096) |
| 10 | Chord symbols and fretboard diagrams | chord symbols (M R-077), fretboard diagrams; *(proposed)* figured bass |
| 11 | Lyrics | lyric syllables and their extenders (M R-075) |
| 12 | Fingering and string numbers | fingerings, string indications (M R-063 note-level) |
| 13 | Breaks and layout spacers | breaks, locks and spacers of the view's layout (M §5.13.4) |
| 14 | Playback passages | playback passages (M R-136) |
| 15 | Linked-passage markers | linked passages (M R-132) |
| 16 | *(proposed)* Clefs, local keys and local meters | clef changes, local key changes and local meter changes on staves (SPEC-021-R-096 already copies them, `[confirm]` there) |

**SPEC-023-R-32** The voice part of the filter MUST apply to events, notes and everything hosted on them, to spanners anchored to notes or events (by the voice of their start anchor), and to staff-position attachments and time-anchored spanners that carry an optional voice (M R-063, R-083). Staff-position attachments and spanners without a voice MUST pass the voice part of the filter. *Reasoning:* a dynamic for the whole staff belongs to every voice.

**SPEC-023-R-33** The filter MUST apply to **range** selections only: enumeration of a range (SPEC-021-R-018) yields only elements that pass. Single and list selections are explicit choices and MUST NOT be filtered. *Reasoning:* if the user Ctrl-clicked a slur, the filter must not make it disappear from the selection.

**SPEC-023-R-34** Changing the filter while a range is selected MUST produce a new selection value with the new filter (and a `SelectionChanged`), so that the highlight and the status description follow at once; the range's boundaries MUST then be re-snapped outward (R-10) because the voices that define event boundaries may have changed.

**SPEC-023-R-35** The filter MUST be view-session state (SPEC-021-R-021): it is kept per view across selections until changed, and a new view starts with the default filter "All music" (R-165). Whether the last filter is remembered between sessions is `[owner]` (Q-23-10); the proposal is no, because a forgotten filter silently changes what Copy copies.

**SPEC-023-R-36** When the filter is not the default "All music" (R-165), every status description of a range (SPEC-021-R-025) MUST say so in plain words ("Bars 9–12, 4 staves · filter: voice 1, notes only"), and the UI MUST show it (SPEC-096). *Reasoning:* the commonest surprise with selection filters in notation programs (black-box) is a filter left on by mistake.

**SPEC-023-R-37** The engine MUST provide named **filter presets**: "All music" (the default: all voices, categories 1 to 12 and 16), "Everything" (all voices and all categories, including the opt-in categories 13 to 15), "Notes only" (categories 1, 2, 6), "Markings only" (categories 3 to 5 and 7 to 12), "Voice 1 only", "Voice 2 only" (each with the categories of "All music"). *(0.2, review R9 M5: presets restated for the opt-in categories.)* Users MAY save their own presets in user settings (SPEC-096) `[confirm]`.

**SPEC-023-R-38** The filter MUST be honoured by Copy, Cut, Delete, Paste of a fragment made from a filtered range (the fragment contains only what passed, SPEC-021-R-096), transpose, the "current selection" scope of queries (§5.8.2) and "select similar within the range" (§5.7). It MUST NOT be applied to scopes other than the current selection.

**SPEC-023-R-165** *(0.2, review R9 M5)* **Opt-in categories.** Categories 13 (breaks and layout spacers), 14 (playback passages) and 15 (linked-passage markers) MUST be **opt-in**: they are off in the default filter and in every preset except "Everything", and a range admits their objects only while the user has turned them on. When any of them is on, the status description MUST say so (R-36). *Reasoning:* range enumeration feeds Delete, Cut and transpose (SPEC-021-R-021). With these categories on by default, selecting bars 9–12 and pressing Delete to clear the notes would also delete the links, playback overrides and system breaks in those bars, which an arranger never expects (FB AG: a link is removed when its *whole passage* is deleted, not when notes in it are cleared). SPEC-021-R-019 already excludes these objects "unless the filter asks for them explicitly", while SPEC-021-R-020 says the default is "all"; this requirement resolves that ambiguity the safe way and is proposed to SPEC-021 `[confirm]` (C-03). What a range Delete does to a link when category 15 is on is SPEC-141's `[confirm]` (C-13). *(0.3, A-XREF-2)* SPEC-141-R-107 states it: with category 15 off (the default), a range Delete leaves every link in place; with it on, the passages the range takes in leave their groups, with SPEC-141's group repair, and no music is removed beyond what the Delete itself removes (which passages a range takes in is SPEC-141's `[confirm]` C-141-08). A **single or list** selection of a link marker is never filtered (R-33); Delete on it unlinks a follower or asks before removing the whole link, as SPEC-141-R-75 defines. Categories 13 to 15 being opt-in is the default of owner question DN-38 (Q-23-16), which stays open; SPEC-021 v0.5 R-020 now states the same default.

### 5.6 Building, extending and shrinking
*Covers NOT-028, NOT-069 (select by staff, measure, beat, system); refines SPEC-021-R-022, R-023.*

**SPEC-023-R-39** **Units.** Extension and shrinking MUST support these units, each defined from the snapshot (and, where stated, the layout snapshot of the view):
- **event**: the next or previous event boundary (onset or end) in the union of the voices of the range's staves that pass the filter (grace slots count as distinct positions only when the filter includes grace notes);
- **beat**: the next or previous beat boundary of the meter's beat grouping (M R-032) in force at the active end; where the range's staves have local meters with different groupings (M R-034), the global meter's grouping is used;
- **bar**: the next or previous bar boundary;
- **system** and **page**: the next or previous system or page boundary of the view's layout, taken from the layout snapshot given as input (P8); if the region has not been laid out yet, the bar unit is used instead and the operation is flagged `layoutFallback` so the UI can repeat it once layout is ready `[confirm]` (SPEC-096);
- **flow edge**: the start or end of the flow;
- **staff**: the next or previous staff in the view's layout staff order that has a staff in the flow, skipping staves hidden in that layout and mirror staves (their sources are used, SPEC-021-R-019).

**SPEC-023-R-40** **Extending and shrinking a range.** `extend(selection, unit, direction)` MUST move the **active point** (the active end) by one unit in the direction given, then set the range to the smallest interval containing both the anchor interval and the active point. If the active point passes to the other side of the anchor interval, the active end changes side (the range "turns round" at the anchor). The range MUST NEVER become smaller than its anchor interval. *Reasoning:* storing the first selected unit as the anchor makes extend and shrink the same operation in two directions, and it reproduces the common behaviour of notation and text editors (black-box): extending right then left shrinks back to where you started, and continuing left extends on the other side.

**SPEC-023-R-41** Extending by event, beat, bar, system or page past the end (or start) of a flow MUST stop at the flow edge; a further extension in the same direction MUST make a compound range into the next flow (R-08) `[confirm]`, or do nothing if compound ranges are not accepted.

**SPEC-023-R-42** **Staff extension.** `extendStaff(selection, direction)` MUST move the active staff by one staff (R-39) and set the staff set to the contiguous block, in the view's layout order, between the anchor staff and the active staff. It MUST NOT change the time interval. *Reasoning:* a block of staves matches what a drag rectangle covers; non-contiguous staff sets are made with lists or with Find and Select.

**SPEC-023-R-43** **From single or list to range.** `extendTo(selection, target)` (Shift-click, black-box) with a single or list selection MUST create a range whose anchor interval is the anchor element's event interval on its staff (for an attachment, its host event's interval or its Position's event interval) and whose active point is the target's interval; the staff set is the contiguous block from the anchor element's staff to the target's staff. With a range selection it moves the active point and the active staff to the target.

**SPEC-023-R-44** **Single selection navigation.** The engine MUST provide `moveSingle(selection, direction)` for a single note, event, attachment or spanner end: next or previous event in the same voice (crossing barlines and flows), next or previous note in the chord (up or down by pitch), and the event at the same onset on the staff above or below (or the nearest earlier event if none starts there). These are view operations, bound to keys by SPEC-092.

**SPEC-023-R-45** **List building.** `add`, `remove`, `toggle` MUST keep list order (a new element goes to the end and becomes the anchor element); adding an element already present makes it the anchor element without duplicating it.

**SPEC-023-R-46** **Whole selections.** The engine MUST provide: select the bar (one staff) at an element; select bars a to b of given staves; select all in a staff (the whole flow, or with "all flows", a compound range); select the system at an element (all bars of that system in the layout snapshot, every staff of the view's layout: a system range, SPEC-021-R-017); select the flow; select all (every flow; a compound range when the score has several flows `[confirm]` (Q-23-08), otherwise a system range of the one flow).

**SPEC-023-R-47** **By the same staff, measure, beat or system** (FB W, black-box baseline): given a seed element, the engine MUST build: *same staff*: all in its staff (R-46); *same measure*: the bar range of its bar on its staff; *same measure, all staves*: the system range of its bar; *same beat*: the range of the beat containing its onset (R-39) on its staff; *same beat, all staves*: the same over every staff of the view's layout; *same system*: R-46. Each MAY be combined with the current selection by the four combination modes (R-84).

**SPEC-023-R-48** **Conversions.** Range → list MUST yield the filtered enumeration (SPEC-021-R-022); list → range MUST yield the smallest range covering the listed events' intervals **on exactly the staves of the listed elements**, in the view's layout staff order, gaps allowed (SPEC-021-R-017, R-022), with the default filter (R-165). *(0.2, review R9 M4: v0.1 used the contiguous staff block containing those staves; since SPEC-021-R-097 copies a list through this conversion and turns unselected events into rests, that would have copied a staff of rests for every staff in a gap, and a paste would then have overwritten music there. Contiguity applies only to ranges built by staff extension and dragging, R-42.)*

**SPEC-023-R-49** **Clear.** `clear(selection)` MUST yield none.

**SPEC-023-R-50** Every operation of this section MUST complete within the budget of R-151, and none may scan the whole score except "select all", "select all in staff" and the conversions, which are bounded by R-152.

### 5.7 Select similar and select by property
*Covers NOT-069. Reasoning P3: every operation here is a derived query (§5.8) evaluated by the same engine.*

**SPEC-023-R-51** **Seeds.** Select similar and select by property MUST take explicit **seed elements** (the element or elements the user acted on, normally the right-clicked element or the current single or list selection) as a parameter, separately from the current selection, which they may use as a scope. *Reasoning:* "select similar within the current range" needs both a seed and a range; deriving the seed from the selection would make that impossible.

**SPEC-023-R-52** **Similarity levels.** Every selectable kind MUST have a **class** and a **kind** (Table 3). "Select similar" MUST build a query whose target is the seeds' class; "Select similar (same kind)" MUST build one whose target is the seeds' kind. With several seeds, the target is the union of their classes (or kinds). Which of the two the plain "Select similar" entry uses by default for each class is `[owner]` (Q-23-07); the proposal is in Table 3's last column.

**Table 3. Classes and kinds for similarity (proposal)**

| Class | Kind (exact) | Plain "Select similar" uses |
|---|---|---|
| notes | pitched / unpitched / slash; grace or normal | class (all notes), excluding grace notes unless a seed is a grace note |
| rests | rest / bar rest | class |
| articulations | each articulation kind (staccato, accent, fall…) | **kind** (owner's example "every staccato in Trumpet 1", FB W) |
| ornaments | each ornament kind | kind |
| dynamics | each dynamic kind (mf, sfz…) | class (all dynamics) |
| hairpins | crescendo / diminuendo | class |
| slurs | — | class |
| lines | each line kind (octave line, pedal, trill line, glissando, generic line by start text) | kind |
| text | each text kind (staff text, expression, playing technique, system text, tempo text) | kind |
| rehearsal marks | — | class |
| chord symbols | — (MAY refine by quality) | class |
| lyrics | verse line number | kind (same verse line) |
| fingerings, string numbers | — | class |
| clefs, local keys and meters | each | kind |
| playback passages, linked passages, timeline markers, breaks | each | class |

**SPEC-023-R-53** **Scopes for select similar** (FB W "whole score, same staff, in range"): *whole score* (every flow, every staff of the view's layout players); *same staff* (the seeds' staves, every flow); *same instrument* (all staves of the seeds' instruments, every flow; *added: professional baseline*); *same voice in the same staff* (*added: professional baseline*); *current range* (the current selection's span and staff set, with its filter, R-38; refused with "Select a range first" when the current selection is not a range); *current selection* (for a list: elements of the list). When invoked in a part view, *whole score* means the players of that part's layout `[confirm]` (Q-23-11).

**SPEC-023-R-54** **Select by property** (FB W "select notes by pitch, notehead, type, duration, string, beat, measure, staff or voice"). Given seed notes, the engine MUST build a query with target notes and one criterion equal to the seeds' value of the property (OR over seeds), in the chosen scope:

| Property | Criterion built (§5.8.3) |
|---|---|
| pitch | `pitch is <displayed spelled pitch>` in the view's pitch basis (written in a transposed layout, sounding in a concert layout) |
| pitch, any octave *(added: professional baseline)* | `pitch class is <letter and alteration>` |
| notehead | `notehead is <kind>` |
| type | `grace is yes/no` and for grace notes `grace kind is <acciaccatura/appoggiatura>`; cue size flag |
| duration | `value is <notated value and dots>` |
| string | `string is <n>` (tablature-capable instruments only; otherwise refused with "These notes have no string") |
| beat | `beat is <n>` with the same offset within the beat |
| measure | scope restricted to the seeds' bars (all staves of the scope) |
| staff | scope restricted to the seeds' staves |
| voice | `voice is <v>` |

**SPEC-023-R-55** Select similar and select by property MUST default to combination mode **replace**, and MUST accept add, subtract and intersect (FB W "with add, replace or subtract, within the selection"; R-84).

**SPEC-023-R-56** The derived query MUST be available to the UI as a query value, so that "Open in Find and Select…" can show it for refinement (SPEC-096). *Reasoning:* the owner can start from a right-click and narrow it in the dialog without starting again.

**SPEC-023-R-57** Results of select similar MUST exclude derived content (cue notes, mirror staves, condensed presentation; SPEC-021-R-019) and MUST include elements on staves hidden in the view's layout only if the scope names those staves explicitly. *Reasoning:* selecting invisible music by a broad "select similar" and then deleting it would destroy music the user cannot see.

**SPEC-023-R-58** "Select all similar" MUST complete within R-153 on RD-1.

### 5.8 Find and Select: the query model
*Covers NOT-049, NOT-067; FB Q, FB W. Satisfies the Find-engine bullet of SPEC-021-R-022.*

#### 5.8.1 Structure
**SPEC-023-R-59** A **query** MUST be a value with: a **target** (§5.8.4, Table 4); a **scope** (§5.8.2); an ordered list of **criteria** (§5.8.3), possibly empty; a **pitch basis** (`written`, `sounding` or `displayed`), present **only** when the query has at least one pitch criterion (C3, C4, C23), and then always resolved to one of the three values when the query is created (from the view, R-66), never stored as "the view's default" *(0.2, review R9 M10)*; and a **format version** (R-91). Its meaning MUST be: *every live element of the target kinds, inside the scope, for which every criterion holds*. Criteria are combined by **AND**; inside one criterion, a **set of values** is combined by **OR** ("staccato or tenuto"); each criterion MAY be **negated** ("not in voice 1").

**SPEC-023-R-60** Nested boolean expressions (OR between different criteria, brackets) MUST NOT be part of the query model in this version. *Reasoning:* the owner asked for "several criteria combined" (FB W), which AND plus value sets covers; full boolean logic makes the dialog hard to read for a non-programmer and adds little, because a union of two queries is available through the "add" combination mode (R-84). This is revisited if the owner asks for it (Q-23-04).

**SPEC-023-R-61** A query MUST be **validated** before evaluation: every criterion applies to the target (Table 5's "applies to" column), values are well formed, ranges are non-empty. An invalid query MUST NOT be evaluated; the validator MUST return each problem with a plain-language message naming the criterion ("'String' only applies to notes; this query looks for dynamics.").

#### 5.8.2 Scope
**SPEC-023-R-62** The scope MUST be the intersection of these parts, each optional (absent = everything). *(0.2, review R9 M9)* Several items of the **same** part are combined by **union**, whatever separator the text form uses: `in "Alto Sax 1", "Alto Sax 2" and bars 33-40` means (Alto Sax 1 ∪ Alto Sax 2) ∩ (bars 33–40). Players, instruments, types and families form one part; staves another; bar intervals and rehearsal-mark spans another; flows another. *Reasoning:* "Alto 1 and Alto 2" means both in plain English, and an intersection of two different players is always empty, so no other reading is useful.
- **flows**: a set of flows (by flow ID when evaluated, by flow title or number when saved, R-92);
- **bars**: one or more bar intervals, given as displayed bar numbers (resolved per flow at evaluation, including display overrides such as "12a" and numbering restarts; where a displayed number occurs more than once in a flow, the first occurrence after the previous interval's end is used, and the evaluation report says so), or as rehearsal marks ("from B to D": from the bar of rehearsal mark B to the bar before mark D, or to the end of the flow) *(rehearsal-mark bounds: added: professional baseline)*;
- **players and instruments**: by name (R-63), by instrument type, or by family or section (e.g. all trumpets) `[confirm]` with the instrument catalogue specification;
- **staves**: particular staves (e.g. "Piano, lower staff");
- **current selection**: only elements in the current selection value (enumerated with its filter for a range, R-38; for a list, the listed elements and, for listed events, their notes and attachments);
- **layout**: by default, only players present in the view's layout (in a part view: that part) `[confirm]` (Q-23-11).

**SPEC-023-R-63** **Names.** A name in a scope MUST match, after Unicode NFC normalisation and default case folding, any of: the player's name, the instrument's full name, or its short name, as shown in the full score (e.g. "Trumpet 1", "Tpt. 1", "B♭ Trumpet 1"). A name that matches nothing MUST make the evaluation report "No instrument called 'Trumpet 5' in this score" and the result empty; it MUST NOT be treated as an error. A name that matches several players MUST match all of them (e.g. "Trumpet" alone matches no player unless one is named exactly so; the family scope is the way to say "all trumpets"). *Reasoning:* saved filters must work across scores by name (FB W "instrument (by name)"); exact matching after normalisation is predictable, whereas fuzzy matching would make a filter select a different instrument in another score.

**SPEC-023-R-64** Elements on staves hidden in the view's layout MUST be included only when the scope names their players or staves explicitly, or contains the item `hidden staves` (which adds every staff hidden in the view's layout to the candidates of the other scope parts) *(0.2, review R9 M8)*; the count MUST report how many matches are on hidden staves, if any. Derived content (cue notes, mirror staves, condensed presentation) is never a candidate (SPEC-021-R-019).

#### 5.8.3 Criteria
**SPEC-023-R-65** The query model MUST support the criteria of Table 5. Each criterion has a property, the relations allowed, a value type, the targets it applies to, and its source. Criteria marked *owner* come from FB W's list; *baseline* are added from the black-box baseline already recorded in FB W; *added* are this specification's additions, which are **not owner requirements** until the owner accepts them (inventory OD-01) and MAY be deferred.

**Table 5. Criteria**

| # | Property | Relations and values | Applies to | Source |
|---|---|---|---|---|
| C1 | element kind (beyond the target) | is / is not one of {kinds} | any | owner ("element type") |
| C2 | voice | is one of {1–8} | notes, events, attachments and spanners with a voice (R-32) | owner |
| C3 | pitch | above, below, at or above, at or below (one spelled pitch with octave); between (two, inclusive); is (spelled pitch); is enharmonic to (same semitone pitch) | pitched notes | owner ("above F5", written or sounding) |
| C4 | pitch class | is one of {letter + alteration}; enharmonic option | pitched notes | baseline ("pitch") |
| C5 | notated value | is one of {base value with 0–4 dots} | notes, events, rests | owner example ("staccato eighth"); baseline ("duration") |
| C6 | length | shorter than, longer than, at most, at least, between (inclusive), equal to (a duration given as a notated value, e.g. "an eighth", or as an exact fraction of a whole note); option `tied` (R-69) | notes, events, rests | owner ("shorter than an eighth") |
| C7 | has marking | has / has not one of {articulation, ornament, jazz articulation, fermata kinds, or a class} on the event | notes, events | owner ("every staccato in Trumpet 1") |
| C8 | has dynamic at onset | has / has not {dynamic kinds or any} at the event's onset on its staff (and voice, if the dynamic has one) | notes, events | added |
| C9 | under spanner | is / is not under {slur, hairpin, octave line, pedal, trill line, playback passage, linked passage…}: the event's onset lies within the spanner's span on the same staff (and voice where the spanner has one) | notes, events | added |
| C10 | notehead | is one of {notehead kinds}, or parenthesised | notes | baseline |
| C11 | grace | is / is not grace; grace kind is {acciaccatura, appoggiatura}; before / after | notes, events | baseline ("type") |
| C12 | cue size | is / is not cue-size | notes, events | baseline ("type") |
| C13 | string | is one of {string numbers} | notes on tablature-capable instruments | baseline |
| C14 | beat | beat number is {n…}; on the beat; off the beat; on the downbeat; offset within the beat is {fraction} | notes, events, rests, staff-position attachments | baseline ("beat") |
| C15 | tie | tied forward; tied from behind; not tied; laissez vibrer | notes | added |
| C16 | tuplet | in a tuplet; in a tuplet of ratio {a:b}; not in a tuplet | notes, events, rests | added |
| C17 | chord size | number of notes in the chord: relations as C6 on integers | notes, events | added |
| C18 | position in chord | top note; bottom note; n-th from top; n-th from bottom; inner note | notes | added (arranging: "select the lead line of these chords") |
| C19 | visibility | visible / hidden (M R-048 `visible`) | any element with a visible flag | added |
| C20 | text | contains; is; starts with (Unicode NFC, case-folded; option "match case") | text items, lyrics, rehearsal marks, chord symbols (their displayed text), playing techniques | added |
| C21 | dynamic kind | is one of {kinds} | dynamics | baseline (kind of the target) |
| C22 | percussion component | is one of {drum-kit component names, M R-060} | unpitched notes | added (supports the drum-stem work, REQ §6) |
| C23 | outside instrument range | outside {amateur, professional} range of the note's instrument `[confirm]` (range data belongs to the instrument catalogue) | pitched notes | added |
| C24 | generated and linked | generated by Big Band Harmony (M R-149 generation tag); in a linked leader; in a linked follower; marked "your own"; marked "please check" (SPEC-141-R-05, R-17 `[confirm]`) *(0.3, A-XREF-2: agreed with SPEC-141 v0.3 §20.5, which asks for no further criterion; the terms are SPEC-141's (§4): "your own" for an own mark, "please check" for a pitch-guessed mark; the dialog shows SPEC-141-R-76's on-screen words "Leads", "Follows", "Your own", "Pitches to check"; the text-form keywords are those of Appendix B)* | notes, events | added *(0.2: leader and "please check" added, review R9 M8 and m15)* |

**SPEC-023-R-66** **Pitch basis.** C3, C4 and C23 MUST be evaluated in the query's pitch basis:
- `sounding`: the stored concert pitch (M R-056);
- `written`: the pitch the player reads, i.e. the concert pitch transposed by the instrument's transposition, with its written spelling override if any (M R-055), **not** shifted by octave lines (an octave line changes where the note is printed, not which note is played, M R-086);
- `displayed`: the pitch as printed on the staff in the view's layout (concert or transposed per the layout, with octave lines applied).

The default basis MUST be `written` in a transposed layout and `sounding` in a concert-pitch layout; it is resolved into the query when the query is created or when its first pitch criterion is added (R-59), so a query value never depends on the view afterwards *(0.2, review R9 M10)*. A saved query keeps its basis. *Reasoning:* FB W asks for "written or sounding pitch for transposing instruments". The distinction between written and displayed matters for "above F5" in a passage under an 8va line; arrangers checking a trumpet's written range mean the written note, not its printed position. Whether `displayed` is needed at all is `[owner]` (Q-23-05).

**SPEC-023-R-67** **Pitch relations.** "Above X" MUST mean a semitone pitch strictly greater than X's; "at or above" greater or equal; "between X and Y" inclusive of both; "is X" MUST compare spelled pitches (letter, alteration and octave: F♯5 is not G♭5); "is enharmonic to X" compares semitone pitches. Quarter-tone alterations compare by their exact rational semitone value (M R-003). Whether the owner's "above F5" includes F5 is `[owner]` (Q-23-06); the proposal follows plain English (strictly above), with "at or above" available.

**SPEC-023-R-68** **Value and length.** C5 MUST compare the **notated value** (base value and dots, M R-035), so a triplet eighth **is** an eighth by C5. C6 MUST compare the **logical duration** (M R-036), so a triplet eighth (1/12) **is shorter than** an eighth (1/8). Grace notes are never matched by C6 and match C5 by their notated value when R-166 lets them be candidates. *Reasoning:* the owner's two examples use the two meanings: "staccato eighth" is about what is written; "shorter than an eighth" is about time.

**SPEC-023-R-69** **Tied length.** C6 MUST by default compare each note's own logical duration. With the option `tied`, it MUST compare the total logical duration of the tie chain the note belongs to, and only the first note of each chain matches. Whether the owner expects the tied total by default is `[owner]` (Q-23-05).

**SPEC-023-R-70** **Beats.** C14 MUST use the beat grouping of the meter in force on the element's staff (the local meter if any, M R-034, else the global meter), counting beats from 1 at the bar start; in a pickup bar, beats are counted as if the bar were complete and ended at the barline (so a quarter-note pickup in 4/4 is on beat 4) *(this follows common musicians' counting; `[confirm]`)*. "On the beat" means the onset equals a beat boundary; "off the beat" means it does not.

**SPEC-023-R-71** **Has marking.** C7 MUST look at event-level attachments of the event that owns the note (or the event itself). Applied to a note target, "has staccato" matches every note of a chord that has a staccato.

#### 5.8.4 Targets
**SPEC-023-R-72** The query target MUST be one or more of the classes and kinds of Table 3, or the special targets **notes** (every note; grace notes only as R-166 allows), **chords** (chord events), **rests**, **events** (chords and rests; never spaces) or **any** (every selectable element in the scope; equivalent to a range enumeration, SPEC-021-R-018).

**SPEC-023-R-166** *(0.2, review R9 M6)* **Grace notes.** The targets `notes`, `chords` and `events` MUST NOT match grace notes or grace events unless the query has a **positive** C11 criterion (`grace`, or a grace kind, or `grace before`/`after`); then only grace notes match that criterion as usual. C6 (length) MUST never match a grace note. *Reasoning:* v0.1 included grace notes by default and gave them length 0, so the owner's own query "shorter than an eighth" would have selected every grace note in the score, and "every staccato eighth" would have taken in eighth-note grace notes; a following duration change or delete would then act on notes the arranger never meant. Excluding them by default also makes Find and Select agree with Select similar (Table 3), as P3 requires.

**Table 4. What the result contains for each target**

| Target | Result elements |
|---|---|
| notes | note IDs |
| chords, rests, events | event IDs |
| an attachment class or kind (articulations, dynamics, text, lyrics…) | the attachment IDs |
| a spanner class or kind | the spanner IDs |
| any | every element that passes, in enumeration order |

**SPEC-023-R-73** The owner's examples MUST be expressible directly: "every staccato eighth in one instrument" = target notes, scope player "Trumpet 1", criteria C7 has staccato and C5 value eighth; "every staccato in Trumpet 1" = target articulations of kind staccato, scope "Trumpet 1"; "above F5, written" = target notes, C3 above F5, basis written; "shorter than an eighth" = target notes, C6 shorter than an eighth. These are golden tests (T-23-30).

**SPEC-023-R-74** The difference between selecting the **notes** with a staccato and selecting the **staccatos** themselves MUST be visible in the query (the target), because the following command differs: changing those notes' lengths needs the notes; deleting the staccatos needs the articulations. The dialog MUST make this choice explicit (SPEC-096).

**SPEC-023-R-75** The query model MUST be extensible by adding criteria and targets in later format versions without changing the meaning of existing ones (R-91).

### 5.9 The text form of a query
*Covers NOT-068 (saved filters readable and portable). Reasoning P4.*

**SPEC-023-R-76** Every query MUST have a **canonical text form**, defined by the grammar of Appendix B, such that `parse(print(q)) = q` for every valid query q and `print(parse(t))` is the canonical form of every valid text t. Example: `notes in "Trumpet 1" where has staccato and value is eighth`; `notes in bars 9-24 where pitch above F5 written`; `dynamics in "Alto Sax 1", "Alto Sax 2"`; `articulations of kind staccato in selection`.

**SPEC-023-R-77** The text form's keywords MUST be fixed English words (not translated), so that a saved query, a script or a bug report means the same thing in every interface language; quoted names and text values carry the user's own words. The UI MUST present queries in the user's language through the structured form (SPEC-096); the text form is a secondary, advanced view `[owner]` (Q-23-03).

**SPEC-023-R-78** Parse errors MUST be reported with the character position and a plain message ("Expected a pitch such as F5 after 'above'"), never with grammar terms.

**SPEC-023-R-79** Pitches in the text form MUST be written as letter, optional alteration (`#`, `b`, `x`, `bb`, or the Unicode ♯ ♭ 𝄪 𝄫 ♮, and quarter-tone forms `+`/`d` `[confirm]`), and octave in scientific pitch notation (C4 = middle C, M R-003); durations as `whole`, `half`, `quarter`, `eighth`, `16th`, `32nd`, `64th` (and the longer and shorter values of M R-035), prefixed by `dotted` or `double-dotted`, or as an exact fraction such as `1/12`.

**SPEC-023-R-80** Scripts (the plug-in and scripting specification) MUST be able to run a query given in text form or structured form, and receive the count and the result list (with IDs valid for that snapshot only, M R-158 forbids showing them to the user).

### 5.10 Evaluation, count and results
*Covers NOT-068 (live count, combined criteria), NOT-049.*

**SPEC-023-R-81** **Evaluation** MUST be a pure function `evaluate(snapshot, query, current selection, view's layout and players) → (ordered list of element IDs, report)`. The candidates MUST be enumerated in SPEC-021-R-018 order over the scope; each criterion is tested; the result is ordered and duplicate-free. The **report** holds: the total count; the count per player (for display) `[confirm]` SPEC-096; how many matches are on hidden staves (R-64); unmatched names (R-63); how displayed bar numbers were resolved where ambiguous (R-62).

**SPEC-023-R-82** **Live count.** While a query is being edited, the engine MUST evaluate it as a cancellable job on a snapshot (SPEC-002-R-34, R-35), in priority class **Preparation** while the dialog is in front `[confirm]` (SPEC-002-R-36 lists analysis as Background; a count the user is waiting for is closer to Preparation), with a supersession key per dialog so that each edit of the query cancels the previous evaluation. The count MUST be shown before anything is selected (FB W "a live match count shows before selecting").

**SPEC-023-R-83** **Freshness.** A result computed on revision r MUST NOT be turned into a selection on a later revision: when the user confirms, if the document's revision is no longer r, the engine MUST evaluate again on the current snapshot first (within R-154's budget, so the user does not notice). *Reasoning:* a list of IDs found before an edit may name deleted objects or miss new ones.

**SPEC-023-R-84** **Combination modes.** The result MUST be combined with the view's current selection by one of: **replace** (the result becomes the selection, as a list); **add** (current ∪ result); **subtract** (current − result); **intersect** (current ∩ result, which is "within the selection", FB W). For add, subtract and intersect with a current **range**, the range MUST first be converted to its filtered list (R-48). The combined list keeps the current selection's order followed by new elements in result order; the anchor element becomes the first element of the result that is in the combined list, or stays the current one if there is none.

**SPEC-023-R-85** **Empty result.** When the result is empty (or the combination yields an empty list) the current selection MUST be left unchanged and the report MUST say "Nothing found" with the unmatched names, if any. *Reasoning:* replacing a careful selection with nothing because of a typo is never what the user wants.

**SPEC-023-R-86** **Result as a selection.** A non-empty result MUST become a **list** selection (SPEC-021-R-017), never a range, even when the matches happen to be contiguous. *Reasoning:* a range would include unmatched elements in between (and change what Copy does).

**SPEC-023-R-87** **Next and previous match** *(added: professional baseline)*: the engine MAY provide `findNext(snapshot, query, from Position, direction)` returning the next match after a position, so the UI can step through matches one at a time without selecting all of them.

**SPEC-023-R-88** **Large results.** A result of more than 100 000 elements MUST still be selectable; commands on it follow the large-edit path (ARCH-R-58; SPEC-021-R-211's B-EDIT-3 case). The status description MUST give the count, not a list.

**SPEC-023-R-89** **Determinism.** The same snapshot, query and inputs MUST give the same result list in the same order on every platform and in every run (SPEC-002 §5.11).

**SPEC-023-R-90** Evaluation MUST NOT change the document, and MUST NOT require the layout except for scopes that use systems or pages (none in this version).

### 5.11 Saved queries and quick entries
*Covers NOT-068 ("filters can be saved (in user settings, not in the score); quick entries in the right-click Select menu").*

**SPEC-023-R-91** A saved query MUST be stored in **user settings**, never in the score file (FB W), as a JSON object (RFC 8259) holding: a `formatVersion` (integer, starting at 1), a user-given `name` (unique within the user's saved queries after case folding), the query in structured form, its canonical text form (informative, for reading and support), the default combination mode, a flag `inSelectMenu` (shown as a quick entry in the right-click Select menu, SPEC-096), and the Jubelle version that wrote it.

**SPEC-023-R-92** A saved query MUST NOT contain document IDs. Flows are saved by title or number, players and instruments by name, type or family, staves by player name and staff number, bars by displayed numbers or rehearsal marks; all are resolved when the query is run (R-62, R-63). A query whose scope is "current selection" is saved as such and uses the selection current when it runs.

**SPEC-023-R-93** A saved query written by a **newer** format version with criteria this version does not know MUST be kept unchanged in settings, listed with "Needs a newer Jubelle", and MUST NOT be run. *Reasoning:* running it without the unknown criterion would select more than the user meant, and a following delete would remove music the user wanted to keep.

**SPEC-023-R-94** The engine MUST provide the operations save, rename, duplicate, delete, reorder, and **export and import** of saved queries as a plain JSON file (*added: professional baseline*), and validation on import (R-61, R-93).

**SPEC-023-R-95** Jubelle MAY ship **built-in queries** (e.g. "All staccatos", "All notes above the written range", "All dynamics in this staff"), read-only, which the user can duplicate and edit. Which, if any, is `[owner]` (Q-23-12).

### 5.12 The clipboard service
*Covers NOT-028 (clipboard). Fragment content: SPEC-001-R-164, R-165, R-217; SPEC-021-R-096, R-097, R-106, R-107. Bytes: SPEC-010-R-31.*

**SPEC-023-R-96** The process MUST have one **clipboard slot**, owned by the E context (SPEC-002-R-03), shared by every document of the process. It MUST hold, after a Copy or Cut: the fragment (SPEC-021-R-096, R-097) as an immutable in-memory object; its SPEC-010 fragment package bytes (R-98); the system clipboard change counter observed right after Jubelle published its flavours (R-103); a digest of the package (the SPEC-010 manifest digest); and the plain-text description (R-110). The slot MUST NOT hold a reference to the source document's live state.

**SPEC-023-R-97** **Copy is not an edit.** Copy MUST NOT create a transaction or an undo step (SPEC-021 edit class `view`). Cut is one transaction (SPEC-021-R-098); its fragment MUST be built from the snapshot **before** the Cut's delete is applied.

**SPEC-023-R-98** **Building the fragment.** The fragment MUST be built from a snapshot. For fragments up to the size of SPEC-021-R-210's case (8 bars × 18 staves) the fragment and its package MUST be ready within R-155's budget on E; larger fragments MUST be built and encoded as a job (SPEC-010-P-20 gives ≤ 100 ms off E for 100 bars × 40 staves), during which the Paste command MUST be enabled and, if invoked, MUST wait for the job by posting itself as a continuation (never blocking E, SPEC-002-R-05) with a visible "Preparing…" state.

**SPEC-023-R-99** **Format and versioning.** The private flavour's bytes MUST be exactly SPEC-010's fragment package (SPEC-010-R-31), including the `editing` member of `fragment/provenance.json` defined by SPEC-021-R-107. Its versioning MUST be SPEC-010's format version (major.minor, SPEC-010-R-32); this specification adds no separate version number. A fragment from a newer format with unknown **compatible** data MUST paste with that data preserved where SPEC-010-R-37 and SPEC-001-R-167 preserve it; one with an unknown **incompatible** feature MUST be refused with "This music was copied from a newer Jubelle; update Jubelle to paste it." (SPEC-021-R-107).

**SPEC-023-R-100** **Self-contained.** The package MUST carry everything the paste needs without the source document: the values of library objects behind `keep` references (SPEC-001-R-217), the fragment shape (SPEC-021-R-107), referenced assets and blobs (SPEC-010-R-31). Pasting MUST work after the source document is closed, after the source file is deleted, and in another running instance of Jubelle.

**SPEC-023-R-101** **Privacy.** The private flavour, and every other flavour, MUST NOT contain file or folder paths, the user's account name, home folder, e-mail address, licence data, or IDs of other documents beyond the source document identifier that SPEC-010-R-31 requires (SPEC-021-R-107). The clipboard's content MUST NOT be logged (SPEC-002-R-102) and MUST NOT be included in diagnostics or bug reports unless the user adds it explicitly.

**SPEC-023-R-102** **Lifetime.** The slot MUST be replaced by every Copy or Cut, in any document of the process. It MUST be released when the process quits, after R-106's rules for leaving data on the system clipboard.

**SPEC-023-R-103** **Staleness.** Paste MUST use the clipboard slot **only if** the system clipboard change counter still equals the value stored in the slot (nothing else has replaced the system clipboard since Jubelle's Copy). Otherwise the slot is stale, and Paste MUST read the system clipboard (R-114 to R-117). *Reasoning:* users expect Paste to paste what they copied last, from any program; the slot is a fast path, not a second clipboard.

**SPEC-023-R-104** **No system clipboard.** Where the platform clipboard is unavailable (a headless `jubelle-cli` run, a test with no fake, a platform error), copy and paste MUST still work within the process through the slot, and the failure to publish MUST be logged without content and reported once per session in plain words ("Other programs can't paste this music right now.").

**SPEC-023-R-105** **Several documents.** Copy in one document and paste in another MUST follow SPEC-021-R-105 and SPEC-001-R-165, R-217. The slot MUST NOT keep the source snapshot alive after the package and the eager flavours are produced, except as R-107 allows for deferred flavours.

**SPEC-023-R-106** **On quit.** When Jubelle quits while it still owns the system clipboard, it MUST leave the private flavour and the plain-text flavour on the system clipboard; it SHOULD also leave the MusicXML flavour if producing it takes no more than 1 s; deferred flavours it cannot produce in time MUST be withdrawn rather than left as promises that fail. *Reasoning:* both platforms keep only rendered data after the owning program exits (public platform behaviour); a promise that fails after exit would make other programs' Paste fail without a message.

**SPEC-023-R-107** **Deferred flavours.** The MusicXML and image flavours MAY be published as promises (delayed rendering where the platform offers it) and produced only when another program asks. They MUST then be produced from the fragment and, for the image, from the layout snapshot captured at Copy time, never from the document as it is when asked. Holding that layout snapshot is bounded by R-158 (memory) and released when the slot is replaced or after 10 minutes, after which the promised flavour is produced at once or withdrawn `[confirm]` (SPEC-002-R-19 reports handles held more than 10 minutes).

### 5.13 System clipboard flavours
*Covers NOT-028 (exchange with other programs); ENG-037 (image, interface only).*

**SPEC-023-R-108** On Copy or Cut, Jubelle MUST put on the system clipboard, in this order of preference (most faithful first), one item with these flavours:

| # | Flavour | Content | When | Status |
|---|---|---|---|---|
| 1 | **Private Jubelle fragment** | the SPEC-010 fragment package bytes (R-99) | every Copy and Cut | MUST (SPEC-010-R-31); format name `[confirm]` (C-05) |
| 2 | **MusicXML** | an uncompressed MusicXML 4.0 `score-partwise` document holding the fragment's music (one part per copied staff group, measures covering the fragment's span, with the source's time and key signatures as attributes so that the document is valid on its own), media type `application/vnd.recordare.musicxml+xml` (IANA, MusicXML 4.0) | every Copy and Cut of a range fragment, or a list fragment containing events | SHOULD (SPEC-021-R-105; SPEC-010-R-31); encoder in SPEC-012 `[confirm]` (C-06); platform identifiers `[confirm]` |
| 3 | **Plain text** | R-110 | every Copy and Cut | SHOULD (SPEC-010-R-31) |
| 4 | **Image** | R-112 | only on **Copy as image** | `[confirm]` (Q-23-01) |

**SPEC-023-R-109** **Private flavour name.** The private flavour MUST use a private, versionless platform identifier (a custom clipboard format name on Windows, a custom pasteboard type in reverse-domain form on macOS) chosen together with SPEC-010's media-type decision (SPEC-010 C-02) `[confirm]`; the format version is inside the package (R-99), not in the name. *Reasoning:* a version in the name would make an older Jubelle not see a newer fragment at all, instead of refusing it with a helpful message.

**SPEC-023-R-110** **Plain-text flavour.** Its content MUST depend on what was copied:
- a list of **text-bearing items only** (text items, lyrics, chord symbols, rehearsal marks, tempo text, playing techniques): their displayed texts in fragment order, one per line; lyrics of one verse line joined into words using their syllabic types (hyphens removed inside a word, M R-075), lines separated by line breaks; chord symbols as displayed with their bar number ("bar 5: Cmaj7");
- **music** (a range or a list with events): a one-line plain description in the user's interface language, e.g. "Jubelle music: Trumpet 1, Trumpet 2 · bars 9–12 · 4 bars · 37 notes", produced from SPEC-021-R-025's description data, so that pasting into an e-mail or a bug report says what was copied without exposing anything else.
The plain text MUST be UTF-8 (or the platform's Unicode text flavour), NFC-normalised. *(0.2, review R9 m2)* The command **Copy lyrics** (NOT-015; its menu place is SPEC-096) MUST use the lyric rule above over the lyrics of the selection, or of the whole score when nothing is selected, one paragraph per verse line, and MUST put only the plain-text flavour on the clipboard.

**SPEC-023-R-111** **MusicXML content rules.** The MusicXML flavour MUST: represent sounding pitch as MusicXML requires for its encoding of transposing instruments (written pitches with a `transpose` element, per MusicXML 4.0) so that other programs read the correct sounding pitch; include only what passed the selection filter; carry no file paths or user names (R-101); and carry no Jubelle-private data. Its exact mapping is SPEC-012's `[confirm]`.

**SPEC-023-R-112** **Image flavour** `[confirm]` (Q-23-01). The command **Copy as image** MUST draw the selection's region as engraved in the view's layout: for a range, the bounding area of the selected staves over the selected bars (whole bars at the edges, because engraving is laid out by bars), including the staff and system items that belong to that area; for a list or single, the bounding box of the selected elements' drawn outlines, plus a margin. It MUST offer PNG (with a resolution chosen by the user, default 300 dpi `[confirm]`, transparent or white background) and SHOULD offer a vector flavour (PDF on macOS; SVG where the receiving program accepts it `[confirm]`). Drawing MUST use the rendering path of the page-graphics export (ENG-037, SPEC-05x) from the layout snapshot of Copy time; it MUST NOT include selection highlights, never-printed items (linked-passage brackets, playback-passage lines, timeline-only items) or screen-only colours. Copy as image MUST NOT replace the clipboard slot's fragment (the image is not music), but it does replace the system clipboard, so R-103 makes the slot stale.

**SPEC-023-R-113** **Size limits on publish.** If the MusicXML flavour would exceed 64 MB, or the image would exceed 100 megapixels, the flavour MUST be omitted and the user told once ("Too large to offer to other programs; it can still be pasted in Jubelle.") `[confirm]` limits.

### 5.14 Paste: sources and destination resolution
*Covers NOT-028 (paste). What a paste does to the music is SPEC-021 §10; this section only chooses the source and resolves the destination. Appendix C tests SPEC-021's rules case by case.*

**SPEC-023-R-114** **Choice of source.** Paste MUST choose its source in this order: (1) the clipboard slot, if not stale (R-103); (2) the private flavour on the system clipboard (another Jubelle instance, or this one after a restart), decoded and verified as a SPEC-010 package (R-117); if its digest equals the slot's, the slot's decoded fragment MAY be reused; (3) MusicXML (uncompressed, or compressed `.mxl` bytes, media type `application/vnd.recordare.musicxml`) read by SPEC-012's importer into a fragment (R-116); (4) when the destination is a text-bearing item being edited, plain text (handled by the text editor, a non-goal here); (5) an image, only when the destination is a frame or page and picture insertion is offered `[confirm]` (NOT-016 "images"); otherwise Paste MUST do nothing and say "There's nothing Jubelle can paste here." Plain text alone MUST NOT be interpreted as music in this version `[confirm]` (Q-23-02).

**SPEC-023-R-115** **The Paste command's enabled predicate** (SPEC-021-R-001) MUST be cheap: it MUST look only at the slot and the **clipboard summary** of R-167, never call the operating system and never decode a flavour. *(0.2, review R9 M12: v0.1 read the system clipboard's flavour list in the predicate.)*

**SPEC-023-R-167** *(0.2, review R9 M12)* **Clipboard summary.** The platform adapter (R-03 (b)) MUST keep a summary of the system clipboard: its change counter and the set of flavour identifiers present that Jubelle can use (private fragment, MusicXML uncompressed or compressed, plain text, image). It MUST refresh the summary when the platform reports a change (where it does), when the application becomes active, and before menus or toolbars update their enabled states, at most once per frame interval; the refresh runs in the application layer, off the engine's pure functions. The summary is an explicit input of `chooseSource` and of the enabled predicate, so both stay pure and can be tested with a fake summary. Paste itself (R-114) MUST re-read the counter and the flavours, because the summary may be up to one refresh old. *Reasoning:* asking the window system for its clipboard types can take an unbounded time (on macOS it is a request to a system service) and cannot be measured headlessly; menus are updated far more often than the clipboard changes.

**SPEC-023-R-116** **MusicXML as a source.** A fragment read from MusicXML MUST be a range fragment whose staves are the MusicXML parts' staves in document order, whose duration is the sum of the measures' durations, and whose notes are at the concert pitches the MusicXML encodes (applying `transpose`), so that SPEC-021-R-099's sounding-pitch rule applies. Time signatures, key signatures, barlines, repeats and other structure in the MusicXML MUST NOT be pasted (SPEC-021-R-096, Q-21-23); where its measures do not match the destination's bars, SPEC-021-R-099 step 4 (re-notation against the destination's meters) applies. The importer's report (unsupported items) MUST be shown as the paste's partial-completion report (SPEC-021-R-012). Details are SPEC-012's `[confirm]` (C-06).

**SPEC-023-R-117** **Untrusted input.** Every flavour read from the system clipboard MUST be treated as untrusted (SPEC-002-R-87): the private flavour verified as a SPEC-010 package (manifest, digests, schema, SPEC-010-R-37), the MusicXML parsed with SPEC-012's limits, all within SPEC-002-R-130's limits. Proposed limits for clipboard data: package ≤ 256 MB decompressed, ≤ 2 000 000 objects, nesting ≤ 64, any string ≤ 1 MB `[confirm]` (SPEC-010, SPEC-012). *(0.4, R16; SPEC-012 review R12 m9 (b).)* For the MusicXML flavour, SPEC-012's byte limit for clipboard data (L13, 64 MiB) applies, and its whole-file element limit (L2, 50 000 000) is replaced by the clipboard object limit above (2 000 000 elements), in proportion to L13 `[confirm]` (C-06, C-18). A failure MUST be a plain message ("The clipboard's music couldn't be read; nothing was pasted.") and the document MUST be unchanged.

**SPEC-023-R-118** **Destination resolution.** Paste MUST turn the view's selection into a SPEC-021 destination (flow, first staff, start Position, voice mapping) as follows. Rows 1 to 4 restate SPEC-021-R-099 step 1 and R-104; rows 5 to 9 are this specification's proposals for cases SPEC-021 does not settle, `[confirm]` with SPEC-021 (C-04):

| # | Current selection | Fragment | Destination | Source |
|---|---|---|---|---|
| 1 | single event or note | range | its staff; start = its event's onset | SPEC-021-R-099 |
| 2 | range | range | its first staff; start = range start | SPEC-021-R-099 |
| 3 | list with events | range | the anchor element's staff and onset `[confirm]` (SPEC-021-R-099 says "the selected event") | SPEC-021-R-099 |
| 4 | any with events | list fragment of attachments | once per destination event onset | SPEC-021-R-104 |
| 5 | range **longer** than the fragment | range | paste once at the range start; the rest of the range is untouched; the new selection is the pasted range (SPEC-021-R-099 item 8). Filling the range by repetition is available through Paste special `times` | proposed (Q-23-13) |
| 6 | range **shorter** than the fragment | range | paste the whole fragment from the range start (it overwrites beyond the range end), and the message says "Pasted 8 bars (more than the 4 selected)" | proposed (Q-23-13) |
| 7 | range of **n staves** | **one-staff** range fragment | paste the fragment into **each** selected staff, as one transaction (e.g. copy a rhythm-section figure, select all four horn staves, paste) | proposed (Q-23-14) |
| 8 | range of n staves | fragment of m > 1 staves, m ≠ n | SPEC-021-R-099's staff-offset rule from the first selected staff (the selection's size is ignored) | SPEC-021-R-099 |
| 9 | single attachment, spanner, bar, frame item, timeline marker, or none | range | the host event's onset and staff for an attachment; the start of the bar for a bar; refused for the others with "Select a note, rest or bar to paste music." | proposed |
| 10 | compound range (R-08) | any | refused with `S-ONE-FLOW` (§7.2): "This works on one flow at a time. Select music within one flow." *(0.4, R16; leftover of 6 Dec: 0.3 wrote "Select a place in one flow to paste.", which contradicted R-08's MUST and §7.2)* | proposed |

**SPEC-023-R-119** **Condensed, mirror and cue destinations.** A destination resolved from a presentation alias MUST use the real staff (R-26): on a condensed staff, the staff of the upper player at that point unless SPEC-083 says otherwise `[confirm]`; on a mirror (tablature) staff, its source staff; a cue's target staff only if the user selected real music there.

**SPEC-023-R-120** **Part views.** In a part view, SPEC-021-R-099's staff offsets MUST be counted in that part's layout staff order; fragment staves beyond the part's last staff are left out and reported (SPEC-021-R-099 item 1). *Reasoning:* the active layout's order is what SPEC-021 already specifies; this states the consequence for parts.

**SPEC-023-R-121** **Paste preview** *(added)*: the engine MAY compute a paste's proposal on a scratch transaction (SPEC-021-R-015 (c)) to show, before committing, the report SPEC-021 would give (staves left out, notes outside range, partial completion), for large pastes (more than 32 bars × 8 staves `[confirm]`).

**SPEC-023-R-122** **Selection after paste** is SPEC-021-R-099 item 8 (the pasted range); for row 7 of R-118, it is the range covering every staff pasted into.

**SPEC-023-R-123** **Paste special** parameters are SPEC-021-R-102's. This specification adds only that the dialog's category choices MUST use Table 2's categories (C-03) and that its voice map MUST offer only voices the fragment contains.

### 5.15 Derived uses of a selection
*Covers PLY-026, PLY-014, PLY-045, PLY-047, ARR-059 (interfaces).*

**SPEC-023-R-124** The engine MUST provide `span(selection) → (flow, [start time, end time), staff set, player set)` for every selection kind: for a range, its own interval and staves; for a list or single, the smallest interval covering the listed elements' intervals (events: onset to end; attachments: their host or Position; spanners: start to end) and their staves; for a compound range, one span per flow. Undefined (none) for an empty selection or for a list of layout-only objects.

**SPEC-023-R-125** **Loop playback of a selection** (PLY-026, *added: professional baseline*) MUST use `span` (flow time converted to playback time by the playback specification).

**SPEC-023-R-126** **Articulation playback for selection** (PLY-014, PLY-047; FB Z "one per instrument in the selection, covering the selected bars or beats") MUST receive the span's interval and the **instruments** of the span's staves (one playback passage per instrument, SPEC-021 §20.4 creates them).

**SPEC-023-R-127** **Link to…** (ARR-059; REQ "select a passage in one instrument and link it") MUST receive a single-flow range on one staff (or one staff and a voice set, M R-132); SPEC-141 defines what other selections it accepts `[confirm]`. *(0.2, review R9 m15)* The **voice set** handed to it is the voices allowed by the range's filter that hold events in the range, in ascending order (for a list, the voices of its events), so it matches the ordered voice list of a passage (SPEC-141-R-04) `[confirm]` with SPEC-141 §7.1. *(0.3, A-XREF-2)* Agreed: SPEC-141-R-20 (v0.3) defines the accepted selections (a range on one staff, a range on several staves, a list or single on one staff; a compound range refused with `S-ONE-FLOW`) and chooses the leader voices from this voice set; the two `[confirm]` marks above are closed. The range's normal form (R-164) is the passage normal form of SPEC-141-R-09, so the link starts and ends exactly where the selection did.

**SPEC-023-R-128** **Big Band Harmony** (ARR-001 "select a melody") and **chord identification** (FB AL "selection or whole score") MUST receive the selection value and `span`; they decide what they accept (SPEC-140 to SPEC-146).

### 5.16 Serial form for the history and the journal
**SPEC-023-R-129** A selection value MUST have a canonical serial form (JSON, RFC 8259) used by SPEC-020 for the *selection before* and *selection after* of each step (SPEC-020 step data, item 4) and by the view state of R-14: `{"kind": …, "ids": [...], "anchor": id, "flow": id, "start": {"bar": id, "offset": "n/d", "grace": g}, "end": {...}, "anchorInterval": [...], "activeEnd": "start"|"end", "staves": [...], "anchorStaff": id, "activeStaff": id, "filter": {"voices": [...], "categories": [...]}, "parts": [...]}` (`parts` for a compound range), with IDs as SPEC-010 encodes them and rationals as SPEC-010 encodes them. Decoding MUST validate it like any journal data; an invalid stored selection becomes none (it never blocks undo or recovery).

**SPEC-023-R-130** `[confirm]` (C-07) **Compaction.** A list selection of more than 1 024 IDs (e.g. after "Select all staccatos" in RD-1) SHOULD be stored in history steps in a compact form: the IDs sorted and delta-encoded, with the list's order kept as a permutation only when it differs from SPEC-021-R-018 order. *(0.2, review R9 M11: v0.1 also allowed storing the query that produced the list; a query holds instrument names and text values, which R-131 forbids in the serial form, and re-evaluating it on redo would need a snapshot that is no longer current.)* *Reasoning:* SPEC-020 stores a selection before and after every step; 20 000 IDs × 2 × many steps would dominate the undo memory budget (ARCH-R-15). Restoring a compacted selection MUST give exactly the stored list.

**SPEC-023-R-131** The serial form MUST NOT be shown to the user (M R-158) and MUST NOT contain names or text from the score (it holds only IDs, Positions and filter switches), so that a journal record of a selection carries no content.

---

## 6. Invariants
Every selection value published to observers, every query result turned into a selection, and every clipboard operation MUST satisfy these. The test suite checks them after every operation in the property tests (T-23-01).

- **SPEC-023-INV-01** Whenever a selection value is delivered to observers (`SelectionChanged`), to a command or to a query, its revision equals its document's current revision, and every ID it holds is live in that revision (with SPEC-021-INV-10). *(0.2, R9 m5: between a commit and the remapping of another view, that view's value may be one revision old.)*
- **SPEC-023-INV-02** No selection value holds the ID of a derived or presentation object (R-06).
- **SPEC-023-INV-03** A range has start < end in (flow time, grace slot) order; both are valid Positions of live bars of its flow (SPEC-001-INV-013); both are event boundaries in the union of its filtered voices or the range lies inside one atomic block (R-10, SPEC-021-R-023); its anchor interval lies within [start, end); its start and end are in the normal form of R-164.
- **SPEC-023-INV-04** A range's staff set is non-empty, without duplicates, contains only staves of players taking part in its flow, and is ordered by the view's layout staff order; its anchor staff and active staff are members.
- **SPEC-023-INV-05** A list is non-empty, without duplicates, and its anchor element is a member. A single holds exactly one ID. "none" holds nothing.
- **SPEC-023-INV-06** A compound range's parts are single-flow ranges in consecutive flows with the same staff set (restricted per flow), all inner flows covered entirely (R-08).
- **SPEC-023-INV-07** Remapping never adds to a **list** an element that was neither in it nor named by a successor hint; a **single** selection is replaced only by the elements R-17 (a) to (c) name (R-17, P2). *(0.2, review R9 M2.)*
- **SPEC-023-INV-08** Query evaluation does not change the document (its canonical dump, SPEC-001-R-208, is unchanged) and is deterministic (R-89).
- **SPEC-023-INV-09** `parse(print(q)) = q` for every valid query (R-76), where a query value is normalised as R-59 requires (basis present and resolved only with pitch criteria) and scope items of one part are compared as sets (R-62); saved queries round-trip through JSON unchanged (R-91).
- **SPEC-023-INV-10** A query result is duplicate-free, contains only elements of its target kinds that lie inside its scope, and is ordered as SPEC-021-R-018 orders them.
- **SPEC-023-INV-11** Copy then Paste of the private flavour into an empty copy of the same staves at the same metrical position reproduces the copied music: the pasted region's canonical dump equals the source region's except for IDs (consistent remapping) (with SPEC-021's own round-trip tests).
- **SPEC-023-INV-12** No flavour produced by Jubelle contains a file path, the user's account name or home folder (R-101); no log record contains clipboard content (SPEC-002-R-102).
- **SPEC-023-INV-13** A stale clipboard slot is never used by Paste (R-103).

---

## 7. Operations and behaviours, including errors
### 7.1 Operation summary
All operations are pure functions of their inputs (P8, R-04) unless marked *platform*. "Sel" = a selection value; "Snap" = a document snapshot; "Lay" = a layout snapshot of the view.

| Operation | Inputs | Result | Requirements |
|---|---|---|---|
| `select`, `add`, `remove`, `toggle`, `clear` | Snap, Sel, element | Sel | R-45, R-49 |
| `extendTo` | Snap, Sel, element or (staff, Position) | Sel (range) | R-43 |
| `extend`, `shrink` (one operation with a direction) | Snap, Lay, Sel, unit, direction | Sel | R-39 to R-41 |
| `extendStaff` | Snap, Lay, Sel, direction | Sel | R-42 |
| `moveSingle` | Snap, Sel, direction | Sel | R-44 |
| `selectBar`, `selectBars`, `selectStaff`, `selectSystem`, `selectFlow`, `selectAll` | Snap, Lay, seed or parameters | Sel | R-46 |
| `selectSame{Staff, Measure, Beat, System}` | Snap, Lay, seeds, mode, Sel | Sel | R-47 |
| `toList`, `toRange` | Snap, Sel | Sel | R-48 |
| `setFilter` | Snap, Sel, filter | Sel | R-34 |
| `cycleAlias`, `restoreAliasGroup` | Snap, Sel, alias group | Sel | R-27 |
| `remap` | old Snap, new Snap, change summary, successor hints, Sel | Sel | R-15 to R-24 |
| `similarQuery`, `propertyQuery` | Snap, seeds, level or property, scope | query | R-51 to R-54 |
| `validate`, `parse`, `print` | query or text | problems, query, text | R-61, R-76 to R-79 |
| `evaluate` | Snap, query, Sel, view's layout and players | result list, report | R-81 |
| `combine` | Snap, Sel, result, mode | Sel | R-84 to R-86 |
| `findNext` | Snap, query, Position, direction | element or none | R-87 |
| `span` | Snap, Sel | span(s) | R-124 |
| `encodeSelection`, `decodeSelection` | Sel or JSON | JSON or Sel | R-129, R-130 |
| `buildFragment` (SPEC-021-R-096, R-097) and `encodePackage` (SPEC-010-R-31) | Snap, Sel | fragment, bytes | R-97 to R-100 |
| `makeFlavours` | fragment, Snap, Lay (image only) | flavour bytes or promises | R-108 to R-113 |
| `publish`, `readClipboard`, `changeCounter` *(platform)* | flavours | — / flavours / counter | R-103, R-104, R-106 |
| `chooseSource` | slot, counter, available flavour identifiers | source | R-114, R-115 |
| `decodeSource` | bytes | fragment or error | R-116, R-117 |
| `resolveDestination` | Snap, Sel, fragment shape | SPEC-021 destination(s) or refusal | R-118 to R-120 |

### 7.2 Messages and errors
Every refusal or problem MUST be a plain-language message without IDs or technical words (M R-158; FB Y), with the location where one exists (displayed bar number and staff name). The codes are internal (for tests and logs).

| Code | When | Message (example) |
|---|---|---|
| `S-ONE-FLOW` | a single-flow command gets a compound range (R-08, R-118 row 10); *(0.3)* also "Link to…" (SPEC-141 `L-SEVERAL-FLOWS`, same message) | "This works on one flow at a time. Select music within one flow." |
| `S-NEED-RANGE` | "select similar in range" without a range (R-53) | "Select a range first." |
| `S-NO-STRING` | select by string on notes without strings (R-54) | "These notes have no string." |
| `S-QUERY-INVALID` | a query fails validation (R-61) | "'String' only applies to notes; this query looks for dynamics." |
| `S-QUERY-PARSE` | the text form fails to parse (R-78) | "Expected a pitch such as F5 after 'above' (at character 31)." |
| `S-QUERY-NEWER` | a saved query from a newer version (R-93) | "This filter needs a newer Jubelle." |
| `S-NOTHING-FOUND` | empty result (R-85) | "Nothing found. No instrument called 'Trumpet 5' in this score." |
| `S-PASTE-NOTHING` | no usable source (R-114) | "There's nothing Jubelle can paste here." |
| `S-PASTE-NEWER` | fragment from a newer incompatible format (R-99) | "This music was copied from a newer Jubelle; update Jubelle to paste it." |
| `S-PASTE-UNREADABLE` | the clipboard's data is invalid or over the limits (R-117) | "The clipboard's music couldn't be read; nothing was pasted." |
| `S-PASTE-WHERE` | the selection can't be a destination (R-118 row 9) | "Select a note, rest or bar to paste music." |
| `S-PASTE-LONGER` | fragment longer than the selected range (R-118 row 6), informative | "Pasted 8 bars (more than the 4 selected)." |
| `S-NO-SYSTEM-CLIPBOARD` | publishing failed (R-104), informative, once per session | "Other programs can't paste this music right now." |
| `S-FLAVOUR-TOO-LARGE` | a flavour omitted for size (R-113), informative | "Too large to offer to other programs; it can still be pasted in Jubelle." |

Paste's own failures and partial completions (destination past the flow end, tuplets across barlines, staff kinds, inactive instruments) are SPEC-021's (SPEC-021-R-011, R-099, R-101) and are not repeated here.

---

## 8. Performance and quality targets
Measured as SPEC-021 §22 measures: on the reference machines of **SPEC-900 §5.1** *(0.3, A-XREF-2; 0.2 said "(ARCHITECTURE §9.2, SPEC-900 `[owner]`)")*, release build, on SPEC-001-R-189's reference documents **RD-1** (orchestral, ≈ 60 000 events; **not** ORCH-40×300, the ≈ 150 000-event document of ARCHITECTURE §9.2, SPEC-900-R-16 and R-18) and **RD-2** (generated as SPEC-900's BB-18×200) *(0.3, A-XREF-2; 0.2 said "RD-1 (≈ ORCH-40×300) and RD-2 (≈ BB-18×200)"; SPEC-900 v0.3 R-16 and R-18; ORCH-40×300-H is withdrawn and not used)*, engine work only (no repaint), p95 unless stated. Already set elsewhere and **not repeated**: range enumeration of 16 bars × 40 staves ≤ 2 ms and remap after a commit ≤ 0.2 ms (SPEC-021-R-214); Find and Select over the whole score with three criteria, count only, ≤ 100 ms (SPEC-021-R-215); paste 8 bars × 18 staves ≤ 30 ms (SPEC-021-R-210); add staccato to every eighth found by Find and Select ≤ 300 ms (SPEC-021-R-211); fragment package of 100 bars × 40 staves ≤ 100 ms off E (SPEC-010-P-20).

| ID | Operation | Document | Target |
|---|---|---|---|
| **SPEC-023-R-150** | remap of a list selection of 20 000 IDs after a single-note edit; after deleting 10 bars on all staves | RD-1 | ≤ 1 ms; ≤ 5 ms |
| **SPEC-023-R-151** | any operation of §5.6 except those of R-152 (extend, shrink, staff extension, single navigation, select bar) | RD-1 | ≤ 0.1 ms p99 |
| **SPEC-023-R-152** | select all; select all in a staff; range → list of the whole of RD-1 (≈ 220 000 elements) | RD-1 | ≤ 1 ms; ≤ 1 ms; ≤ 40 ms |
| **SPEC-023-R-153** | select similar, whole score (all staccatos; all notes) | RD-1 | ≤ 50 ms; ≤ 80 ms |
| **SPEC-023-R-154** | evaluate a query with five criteria and select the result (≈ 20 000 matches) | RD-1 | ≤ 100 ms to the new selection; live count updates within 150 ms of a criterion change |
| **SPEC-023-R-155** | Copy of 8 bars × 18 staves: fragment, package, private and plain-text flavours published | RD-2 | ≤ 15 ms on E |
| **SPEC-023-R-156** | MusicXML flavour of 8 bars × 18 staves, produced on request | RD-2 | ≤ 200 ms (off E) *(0.4, R16; R12 m9 (a): the same target as SPEC-012-P-07, whose BB-18×200 is RD-2 (SPEC-900-R-18); "on request" is this specification's deferred flavour, R-107; SPEC-900 Appendix C)* |
| **SPEC-023-R-157** | Paste from the private flavour of another instance: read, verify, decode 8 bars × 18 staves (before SPEC-021-R-210's paste) | RD-2 | ≤ 30 ms |
| **SPEC-023-R-158** | memory: a list selection of 100 000 IDs; the clipboard slot for 100 bars × 40 staves (fragment + package) | RD-1 | ≤ 1 MB; ≤ 3 × the package size |
| **SPEC-023-R-159** | parse and validate a query text of ≤ 500 characters | — | ≤ 0.1 ms |
| **SPEC-023-R-160** | the Paste command's enabled predicate (R-115), reading the slot and a clipboard summary (R-167); the summary refresh itself is application-layer work, measured but not gated here | — | ≤ 50 µs p99 (SPEC-021-R-204) |

**SPEC-023-R-161** Cost MUST be proportional to the work, not the score (SPEC-021-R-219): R-151 and R-155 on RD-3 (100 staves × 1 000 bars; SPEC-900's STRESS-100×1000) MUST be within 20% of their RD-1 and RD-2 values.

**SPEC-023-R-162** **Quality targets.** (a) Zero wrong selections: in the property tests (T-23-01), 0 invariant failures in 10⁶ nightly cases. (b) Query correctness: on the query golden set (T-23-30), 100% agreement with the expected result lists. (c) Clipboard round trip: 100% of the fragment corpus (T-23-40) round-trips through the private flavour with equal canonical dumps.

**SPEC-023-R-163** *(0.2, review R9 M14: v0.1 declared "new" B-SELECT and B-FIND, which SPEC-900 v0.2 already defines with other content.)* These targets MUST be in the automated benchmark suite, gated as ARCH-R-44 requires, as **layer targets** of SPEC-900's existing benchmarks, in the way SPEC-900 already treats SPEC-021-R-214 and R-215: R-150 to R-152 and R-161 under **B-SELECT** (engine share of PB-011 to PB-013), R-153, R-154 and R-159 under **B-FIND** (with PB-148); and R-155 to R-158 and R-160 under one **new** benchmark **B-CLIP** (copy, flavours, paste source decoding). SPEC-900 should list these layer targets and adopt B-CLIP `[confirm]` (C-16). Interaction-latency sample sizes follow SPEC-900. *(0.3, A-XREF-2)* Done in SPEC-900 v0.4 (catalogue rows B-SELECT, B-FIND and B-CLIP; Appendix C), which measures R-161's R-155 half with B-CLIP's procedure. These targets are stated on RD-1 and RD-2, so by SPEC-900-R-18 they are layer targets, not the engine share of PB-011 to PB-013 on ORCH-40×300; SPEC-900 C-18 keeps that open.

---

## 9. Test obligations
All tests run headlessly through the engine API or `jubelle-cli` (R-02), with a fake system clipboard (R-03; SPEC-901), except T-23-48. *(0.2, review R9 M14)* SPEC-901 layers: T-23-01, T-23-04, T-23-31 (random part) and T-23-40 are L3; T-23-40 to T-23-42 also L5; T-23-43 is L10; T-23-60 is L11; T-23-48 is L13 at tier NIGHTLY; the others are L6 command goldens at tier PR (with L2 negative cases for INV-01 to INV-13). Owner-facing checks are written in the owner's checklist format (FB AL: where to find it, what to do, what you should see, what would be wrong, pass/fail, notes).

**Selection model**
- **T-23-01 Property tests** [R-05 to R-24, R-39 to R-49, INV-01 to INV-07]: random documents (SPEC-001-R-201's generator) and random sequences of selection operations interleaved with random SPEC-021 commands, undo and redo; after every step, the invariants hold and every published value is at the current revision. 10⁶ cases nightly (R-162 (a)).
- **T-23-02 Anchoring golden cases** [R-17, R-19, R-20, R-22]: (a) bars 9–12 of Trumpets 1–2 selected; insert 2 bars at bar 1 → the selection is displayed bars 11–14 of the same music; (b) insert 1 bar after bar 10 → the range covers 5 bars; (c) delete bars 11–20 → the range is bars 9–10; (d) delete bars 8–13 → none; (e) change the meter of bars 9–12 from 4/4 to 3/4 with re-barring → the range covers the same flow time, re-snapped outward; (f) delete Trumpet 2 → the range keeps Trumpet 1; (g) switch to the Trumpet 1 part → the range keeps only Trumpet 1; (h) a single note selected, its chord deleted → the rest left behind is selected (successor hint), and without hints the event at the same onset; *(0.2, review R9 M1, M2)* (i) bars 9–12 selected, insert 2 bars after bar 12 → still bars 9–12 (4 bars); (j) delete bar 13 → unchanged; (k) select to the end of the flow, append 4 bars → the range does not grow; (l) a list holding one note of a chord, that note deleted → the list loses it and does not gain the chord.
- **T-23-03 Other views** [R-15, R-25]: two views on one document; an edit in view A remaps view B's selection; B's selection never becomes A's.
- **T-23-04 Undo and redo** [R-16, R-129, SPEC-020-R-06, R-07]: after each step, undo restores the *selection before*, redo the *selection after*, both remapped; a compacted 20 000-ID list (R-130) restores exactly.
- **T-23-05 Extend and shrink** [R-39 to R-43]: scripted Shift-arrow sequences in 4/4, 6/8, 2+2+3/8, with tuplets (no boundary inside a tuplet), grace notes and two voices; extend right then left returns to the anchor; continuing turns round; never smaller than the anchor; system and page units with and without a layout snapshot (fallback flagged).
- **T-23-06 Filter** [R-31 to R-38, R-165]: each Table 2 category admits exactly its kinds (every SPEC-001 selectable kind in exactly one category); voice filtering of staff-position items without a voice; filtered range copy contains only what passed; status text names the filter; *(0.2)* with the default filter, Delete on bars holding a linked passage, a playback passage and a system break removes the music and leaves all three; with "Everything", they are enumerated.
- **T-23-09 List to range** [R-48] *(0.2, review R9 M4)*: a list of notes in Trumpets 1 and 3 converts to a range on exactly those two staves; copying the list and pasting it leaves the destination's Trumpet 2 untouched.
- **T-23-07 Presentation aliases** [R-26 to R-28]: with SPEC-083's test fixtures `[confirm]`: an a2 note selects both players' notes; cycling visits each and wraps; a fret selects the source note; a cue note selects the cue spanner; a multi-bar rest selects its bars.
- **T-23-08 Notification** [R-29, R-30]: one `SelectionChanged` per change (coalesced per frame); selecting a rehearsal mark lets the timeline observer find its marker (APP-086).

**Select similar and queries**
- **T-23-20 Select similar** [R-51 to R-58]: each class and kind of Table 3 in each scope of R-53, on RD-2; the result equals the equivalent hand-written query's result; hidden staves excluded unless named; cue and mirror content never included.
- **T-23-21 Select by property** [R-54]: each property row with seeds in a transposing instrument (pitch in written and in concert layouts).
- **T-23-30 Query golden set** [R-59 to R-73, R-162 (b)]: at least 150 hand-checked queries on a purpose-built score (all criteria of Table 5; each relation; negation; value sets; pitch bases with an 8va line and a transposing instrument; triplet eighths under C5 and C6; grace notes excluded from `notes` unless a positive C11 criterion is present, and never matched by C6 (R-166); scope union within a part (R-62); tie chains; beats in a pickup bar and in additive meters; names with accents and different case; ambiguous displayed bar numbers), including the owner's four examples (R-73).
- **T-23-31 Text form** [R-76 to R-79, INV-09]: round trip of the golden set; random query generation and `parse(print(q)) = q` (10⁵ cases); parse errors at each grammar point give a position and a plain message; Unicode accidentals and ASCII accidentals parse alike; *(0.2, review R9 M7, M8)* every row of Table 5 and every kind name of Table B-2 has at least one parsing case; the lexical cases of B.1 (`bb5`, `Bbb4`, `9-24` and `9 - 24`, `16th` as a value and `2nd from top`, `12a`); queries without pitch criteria round-trip without a basis.
- **T-23-32 Evaluation behaviour** [R-81 to R-90]: combination modes with list and range current selections; empty result leaves the selection unchanged; freshness: an edit between count and confirm causes re-evaluation; determinism across two runs and both platforms; > 100 000 results selectable.
- **T-23-33 Saved queries** [R-91 to R-95]: save, rename, duplicate, delete, reorder, export and import; a query naming "Trumpet 1" runs in a second score with a Trumpet 1 and reports in a score without one; a query file with an unknown criterion (newer version) is kept and not run.

**Clipboard and paste**
- **T-23-40 Fragment corpus round trip** [R-96 to R-100, INV-11]: for every object kind (SPEC-010 T-37's generator) and the RD-4 rhythms, copy → private flavour bytes → decode → paste into a blank copy of the same staves: canonical dumps equal up to ID remapping.
- **T-23-41 Staleness and sources** [R-103, R-114, INV-13]: copy in Jubelle, then the fake clipboard is replaced by "another program" with text → Paste pastes nothing musical and says so; with MusicXML → pastes from MusicXML; with the private flavour of a second instance → pastes it; slot used only while the counter is unchanged.
- **T-23-42 Between instances and after closing** [R-100, R-105, R-106]: two processes with a shared fake clipboard; the source document closed and its file deleted before the paste; the quit of the copying instance leaves private and plain-text flavours, and no failing promise.
- **T-23-43 Newer and broken fragments** [R-99, R-117]: a fragment with an unknown compatible member pastes and preserves it; an unknown incompatible feature is refused with `S-PASTE-NEWER`; fuzzed and truncated packages, zip bombs and deep nesting are refused within limits, document unchanged (SPEC-002 fuzzing).
- **T-23-44 Privacy** [R-101, INV-12]: the SPEC-002 R-T13 canary corpus: copy from documents whose titles, names and paths contain canaries; no flavour contains a path or the account name; no log contains clipboard content.
- **T-23-45 Flavour content** [R-108 to R-113]: plain text for lyrics (words rejoined), chord symbols (with bars) and music (the description); MusicXML validates against the MusicXML 4.0 schema and re-imports to the same sounding pitches for a B♭ trumpet and an E♭ alto; image: Copy as image of a range draws whole bars, no highlight, no never-printed items; size limits omit flavours with the message.
- **T-23-46 Destination resolution** [R-118 to R-122]: each row of R-118's table, including the proposed rows (marked provisional until C-04 is settled).
- **T-23-47 Paste case matrix** [SPEC-021 §10; Appendix C]: every row of Appendix C, as scripted tests with expected canonical dumps. Failures are reported against the SPEC-021 requirement named in the row.
- **T-23-48 Platform adapters** [R-03, R-104, R-109, R-167]: on a Windows and a macOS machine with an interactive desktop session, publish and read each flavour through the real system clipboard (a small smoke test), including the deferred flavours, and check that the clipboard summary (R-167) is refreshed after another program replaces the clipboard. *(0.2, review R9 M14)* Tier NIGHTLY (SPEC-901 L13); where no such machine is available at no cost, the test is reported "not run" (SPEC-901-R-160), never "passed".

**Performance**
- **T-23-60** Layer targets under SPEC-900's B-SELECT (R-150 to R-152, R-161) and B-FIND (R-153, R-154, R-159), and the new B-CLIP (R-155 to R-158, R-160), recorded per build and gated (R-163, C-16).

**Owner hands-on checks** (written for M13, when the UI exists; listed here so they are not forgotten):
- **O-23-1** Select bars 9–12 of the trumpets, insert two bars at the start of the score: the same music is still selected.
- **O-23-2** Find and Select "every staccato eighth in Trumpet 1": the count appears before selecting; selecting highlights exactly those notes.
- **O-23-3** Save that filter, open another chart with a Trumpet 1, run it from the right-click Select menu.
- **O-23-4** Copy four bars from one chart, paste them into another open chart, and into a second open copy of Jubelle: identical music.
- **O-23-5** Copy four bars, paste into another notation program that reads MusicXML: the notes sound the same.
- **O-23-6** Copy a verse of lyrics and paste into an e-mail: readable words.

---

## 10. Open questions
### 10.1 For the owner `[owner]`
Each question has a proposal that stands provisionally; nothing here is an owner decision.

- **Q-23-01 Pictures on the clipboard.** Should Jubelle offer a **Copy as image** command (a picture of the selected music, for documents and worksheets)? Should a plain Copy also put a picture on the clipboard? *Proposed:* yes to Copy as image (PNG at 300 dpi, plus PDF on macOS); no picture on a plain Copy, because drawing it slows every Copy.
- **Q-23-02 Pasting typed text as music.** Should text on the clipboard (for example "C D E F G") ever be pasted as notes? *Proposed:* no, in this version.
- **Q-23-03 The written form of a query.** Should the Find and Select window show the short written form of a query (e.g. `notes in "Trumpet 1" where has staccato`) in an "Advanced" field you can type into, or keep it hidden (used only for saving and scripts)? *Proposed:* shown under "Advanced", folded away at first.
- **Q-23-04 "Or" between criteria.** Is "this AND that" with value lists ("staccato or tenuto") enough, or do you need "either this criterion or that one" in one search? *Proposed:* enough; two searches with "Add to selection" cover the rest.
- **Q-23-05 Pitch and length details.** (a) For transposing instruments, Find uses the **written** note in a transposed score and the **sounding** note in a concert-pitch score. Do you also need "as printed under an 8va line"? (b) Should "shorter than an eighth" look at each written note (proposed) or at the whole length of tied notes?
- **Q-23-06 "Above F5".** Does "above F5" include F5 itself? *Proposed:* no ("at or above F5" is offered as well).
- **Q-23-07 Select similar.** Right-clicking a staccato and choosing Select similar: all **staccatos** (proposed) or all **articulations**? Right-clicking an **mf**: all **dynamics** (proposed) or only the mf's? Table 3 lists the proposal for every kind; both levels will be available.
- **Q-23-08 Select all with several flows.** In a score with several movements or songs, should Select all select every flow (proposed), and should a selection be able to run across the end of one flow into the next (proposed: only by Select all and by extending past the end)?
- **Q-23-09 Clipboard history.** Do you want a list of earlier copies to paste from? *Proposed:* no.
- **Q-23-10 Remembering the selection filter.** Should the selection filter be remembered after closing Jubelle? *Proposed:* no (a forgotten filter silently changes what Copy copies); saved filter presets are remembered.
- **Q-23-11 Searching in a part.** When Find and Select or Select similar is used while a part is open, should it look only in that part (proposed) or in the whole score?
- **Q-23-12 Built-in filters.** Should Jubelle come with some ready-made filters (e.g. "All staccatos", "Notes above the written range")? Which?
- **Q-23-13 Pasting into a selection of a different length.** If you select 4 bars and paste 8 copied bars, should all 8 be pasted (proposed, with a message), or only 4? If you select 16 bars and paste 4, should the 4 be pasted once (proposed) or repeated to fill the 16?
- **Q-23-14 Pasting one staff into several.** If you copy one staff and then select four staves, should Paste put the music into **all four** (proposed)?
- **Q-23-15 "From B to D".** *(0.2, review R9 m12)* When a search is limited "from rehearsal mark B to D", should the bars of section D be left out (proposed: B up to the bar before D, so "from B to D" means sections B and C) or included?
- **Q-23-16 What Delete leaves alone.** *(0.2, review R9 M5)* When you select bars and press Delete, Jubelle proposes to remove the music and its markings but **not** linked passages, playback settings for passages, or system and page breaks in those bars, unless you switch them on in the selection filter. Is that what you want?

### 10.2 Items to confirm with other specifications `[confirm]`
- **C-01 SPEC-021** (R-017): anchor interval and active end in the range kind (R-05); the compound range across flows (R-08), with the refusals of single-flow commands.
- **C-02 SPEC-021** (R-013, R-024): successor hints on proposals (R-18), and the outward re-snapping rule (R-10).
- **C-03 SPEC-021** (R-020): the category mapping of Table 2, including the proposed category 16 (clefs, local keys and meters) and the proposed assignments marked *(proposed)*; *(0.2)* and the opt-in categories 13 to 15 (R-165): SPEC-021-R-020's "default all" should read "all except breaks and layout spacers, playback passages and linked-passage markers", in line with its own R-019.
- **C-04 SPEC-021** (R-099, R-104): destination resolution rows 3 and 5 to 10 of R-118 (anchor element of a list; range longer or shorter than the fragment; one-staff fragment into several staves; non-music selections; compound ranges).
- **C-05 SPEC-010** (R-31, C-02 there): the private clipboard format name (R-109); naming the `editing` member (already asked by SPEC-021 C-21-02); clipboard reading limits (R-117).
- **C-06 SPEC-012**: the MusicXML flavour's encoding of a fragment (R-108 row 2, R-111) and reading MusicXML as a fragment (R-116); platform identifiers for MusicXML on the clipboard (a macOS type identifier, a Windows format name), which this draft could not confirm from the MusicXML 4.0 pages read.
- **C-07 SPEC-020**: the serial form of selections in step data (R-129) and compaction of large lists (R-130).
- **C-08 SPEC-083**: resolution of condensed-staff clicks to real notes, a2 alias groups, range staff sets on condensed staves, paste destination on a condensed staff (R-26 to R-28, R-119).
- **C-09 SPEC-096 and SPEC-092**: every dialog, menu and key; the "Advanced" text field (Q-23-03); the system/page fallback repeat (R-39); the per-player count display (R-81); view-state restore of the selection on reopening (R-14).
- **C-10 SPEC-05x (rendering)**: Copy as image region and exclusions (R-112).
- **C-11 SPEC-002**: the live count's priority class (R-82); the deferred-flavour layout snapshot held up to 10 minutes (R-107).
- **C-12 Instrument catalogue specification**: instrument types and families for scopes (R-62), and amateur and professional ranges for C23.
- **C-13 SPEC-141**: which selections "Link to…" accepts (R-127), and *(0.2)* the voice set handed to it; what a range Delete with category 15 on does to a link (R-165); the criterion C24 terms "leader", "your own" and "please check". The range normal form (R-164) already agrees with SPEC-141-R-09.
- **C-14 User settings specification (SPEC-09x)**: storage of saved queries and filter presets (R-37, R-91).
- **C-15 SPEC-001** *(0.2, review R9 M1)*: R-038 should list selection-range ends among the permitted uses of the end-of-bar anchor (R-164); R-166 should give a range a filter of voices **and categories** (SPEC-021-R-020), not only a voice filter (R9 m23).
- **C-16 SPEC-900** *(0.2, review R9 M14)*: list R-150 to R-160 as layer targets under B-SELECT, B-FIND and a new B-CLIP (R-163).
- **C-18 SPEC-012** *(0.4, R16; SPEC-012 review R12 m9)*: the clipboard element limit for the MusicXML flavour (R-117); SPEC-012-R-118 item 5 (reading plain text that contains MusicXML) is not adopted while this specification says that plain text alone is never music (R-114; Q-23-02, SPEC-012 C-12-10), so this specification governs until that changes; the byte encoding of the Windows registered format and the trimming of leading space on reading our own flavour back (R12 m9 (d), (e)) are SPEC-012's.
- **C-17 SPEC-020** *(0.2, review R9 m16)*: step data item 4 should cite this specification's serial form (R-129) rather than SPEC-001-R-166's, because restoring a range for further extension needs its anchor and active ends.

*Status in 0.3 (A-XREF-2):* **C-03** in part: SPEC-021 v0.5 R-020 adopts the opt-in categories 13 to 15 as the default (the rest of Table 2's mapping and category 16 stay open). **C-04** in part: SPEC-021 v0.5 R-099 item 1 adopts row 3 (the anchor element of a list) provisionally, `[confirm]` there (C-21-17; review R9 m20's alternative "the earliest selected event" stays for the owner); rows 5 to 10 stay open. **C-07**: SPEC-020 v0.5 step data item 4 cites R-129 and R-130; compaction (R-130) stays `[confirm]`. **C-13**: agreed with SPEC-141 v0.3 (R-20 voice set, R-107 range Delete, C24 terms, the several-flows message); SPEC-141's C-141-08 (which passages a range Delete takes in, and a pre-step in SPEC-021-R-005) stays open. **C-15**: done in SPEC-001 v0.4 (R-038, R-166), pending the owner's review of SPEC-001. **C-16**: done in SPEC-900 v0.4, with SPEC-900 C-18 open. **C-17**: done in SPEC-020 v0.5.

### 10.4 Review R9 findings not yet applied *(0.2)*
Minor findings of `reviews/SPEC-023-review-R9.md` left open for the next revision: m3 (Table 2 completeness and kinds outside the filter), m7 (empty result of subtract and intersect), m8 (bar numbers in several flows), m10 (change counter and deferred flavours), m11 (MusicXML concert-score indication, for SPEC-012), m12 in part (more natural canonical wording for `beat on`, quarter-tone accidentals, `tied from`), m13 (target `any` with criteria), m14 ("select all" in a part view), m17 (element count of RD-1 in R-152), m18 (where the view state is stored), m19 (close C-11's priority-class half), m20 (row 3 of R-118: anchor element or earliest event), m21 (compound range fallback until C-01 is accepted).

### 10.3 Uncertainties stated plainly
- The MusicXML clipboard identifiers on each platform are not confirmed (C-06). Programs that exchange MusicXML through the clipboard may use different names; interoperability with any particular program must be checked by black-box testing once SPEC-012 exists.
- The proposed beat counting in pickup bars (R-70) follows common practice but is not taken from a cited source.
- The budgets of §8 are first estimates sized against SPEC-021's and SPEC-001's; they need measurement in M02.

---

## 11. Change log
| Version | Date | Author | Change |
|---|---|---|---|
| 0.1 | 4–5 Dec 2026 | fresh specification agent (session prompt `sessions/2026-12-01-A-SPEC-023-selection-clipboard-find.prompt.md`, launch note of 4 Dec) | First draft. Written in stages; interrupted once at a usage limit after §10 and completed (change log and appendices) after the reset, with no change to §0 to §10. Builds on SPEC-021 v0.3 §6 and §10 and SPEC-010 v0.3 R-31 without redefining them; proposals to those specifications are listed as C-01 to C-07. |
| 0.2 | 5 Dec 2026 | Review R9 (fresh agent, not the author; `reviews/SPEC-023-review-R9.md`): 0 Blocker, 14 Major, 23 Minor | **All Major findings applied:** range boundary normal form, so bars inserted after a selection stay outside it, as for linked passages (M1: new R-164; R-05, R-19, INV-03, T-23-02 (i)–(k); C-15); single and list remapping made consistent with P2 and INV-07 (M2: R-17, INV-07); remapping takes the old snapshot (M3: R-15, R-17); list → range on exactly the listed staves, so copying a list no longer copies staves of rests (M4: R-48; T-23-09); breaks, playback passages and linked-passage markers are opt-in filter categories, so Delete never removes them by default (M5: new R-165; R-31, R-35 to R-37, §0 item 8, T-23-06, Q-23-16, C-03, C-13); grace notes excluded from `notes` unless asked for (M6: new R-166; R-68, R-72, T-23-30); Appendix B given lexical rules and a kind vocabulary, LL(1) claim corrected (M7: B.1, B.2); missing productions (C1, beat offset, not tied, visible, leader, please check) and the `hidden staves` scope item defined (M8: Appendix B, R-64, C24); union of items within a scope part (M9: R-62, Appendix B rule 6); the pitch basis resolved at creation and present only with pitch criteria (M10: R-59, R-66, INV-09, Appendix B rules 1 and 4); history compaction by query removed (M11: R-130); the Paste enabled predicate reads a clipboard summary, not the operating system (M12: new R-167; R-115, R-160, T-23-48); benchmarks as layer targets of SPEC-900's B-SELECT and B-FIND plus a new B-CLIP, SPEC-900/901 cited as v0.2, test layers and tiers named, the real-clipboard test moved to NIGHTLY (M14: R-163, header, §9, T-23-48, T-23-60, C-16); paste matrix completed with P-49 to P-62 (M13). **Minor findings applied:** m1 (interface items in the header and A.1; R-13 recorded tempo points), m2 (Copy lyrics, R-110), m4 (undo in another view, R-16), m5 (INV-01), m6 (P2), m9 (P-19, P-21), m12 in part (Q-23-15; `voice is not`), m15 (voice set for Link to…, R-127; C24), m16 and m23 (C-15, C-17). Other Minor findings open (§10.4). Requirement numbering unchanged; new IDs R-164 to R-167, T-23-09, P-49 to P-62, Q-23-15, Q-23-16, C-15 to C-17. Status set to Reviewed (agent). |
| 0.3 | 6 Dec 2026 | Consistency revision, session A-XREF-2 (fresh agent) | Cross-reference changes only (review R9 §3; review R10 m6, m7; A-XREF-1's note on reference machines), nothing else: §8 cites SPEC-900 §5.1 for the reference machines and names RD-1 (≈ 60 000 events, not ORCH-40×300) and RD-2 (BB-18×200) as SPEC-900 v0.3 R-16/R-18 do; R-161 names RD-3 as STRESS-100×1000; R-163 records SPEC-900 v0.4's adoption (B-SELECT and B-FIND layer targets, new B-CLIP) and SPEC-900 C-18; R-08 and §7.2 `S-ONE-FLOW`: SPEC-141's "Link to…" uses the same message; R-127: accepted selections and the voice set agreed with SPEC-141-R-20, `[confirm]` closed; R-165: what a range Delete does to links with category 15 on is SPEC-141-R-107, Delete on a marker is SPEC-141-R-75, DN-38 still open; Table 5 C24: terms agreed with SPEC-141 §4 and §20.5, dialog labels from SPEC-141-R-76; R-164 notes SPEC-001 v0.4 R-038; header updated (SPEC-141 written, SPEC-900 v0.4); §10.2 status of C-03, C-04, C-07, C-13, C-15, C-16, C-17. No requirement or target changed in substance; numbering unchanged. Status stays **Reviewed (agent)**: the changes are confined to the cross-reference items assigned to A-XREF-2. |
| 0.4 | 9 Dec 2026 | Combined re-review R16 (fresh agent; OD-904; `reviews/CONSISTENCY-review-R16.md`) | Leftover and follow-ups only: R-118 row 10 refuses a compound range with `S-ONE-FLOW`'s message, as R-08 and §7.2 require (old wording struck); R-117: the MusicXML flavour is read within L13 and the clipboard object limit, not L2 (SPEC-012 review R12 m9 (b), `[confirm]`); R-156 noted as the same target as SPEC-012-P-07 (R12 m9 (a)); new `[confirm]` C-18 (clipboard limit; plain text stays non-music; R12 m9 (c) to (e)); header: SPEC-001 is v0.4, Approved (owner) (R16 A-09). Numbering unchanged apart from C-18. Status stays **Reviewed (agent)**: changes confined to the listed items. |

---

## Appendix A: Traceability
### A.1 Inventory items (`FEATURE_INVENTORY.md`) → this specification
| Item | What it asks | Where | Shared with |
|---|---|---|---|
| NOT-028 | Selection (single, range, list), copy, paste, undo, redo | §5.2 to §5.6 (selection), §5.12 to §5.14 (clipboard, paste sources and destinations), §5.16 (history form) | SPEC-021 §6, §10 (semantics); SPEC-020 (undo) |
| NOT-049 | Find and Select… dialog | §5.8 to §5.10 (engine) | SPEC-096 (dialog) |
| NOT-067 | Find and Select criteria | §5.8.2, §5.8.3 (Table 5), R-66 to R-71 | — |
| NOT-068 | Combined criteria, live count, saved filters in user settings, quick entries | R-59, R-82, §5.11 | SPEC-096 (menu entries) |
| NOT-069 | Select similar; select by type, staff, measure, beat, system; notes by property; add, replace, subtract, within selection | §5.6 (R-46, R-47), §5.7, R-84 | — |
| NOT-070 | Selection filter | §5.5 (Table 2) | SPEC-021-R-020 |
| CND-051 | Selection on condensed staves (a2 selects both, Tab cycles) | R-26 to R-28 (interface) | SPEC-083 |
| ARR-059 | Select a passage and link it | R-127 (interface) | SPEC-141 |
| PLY-014, PLY-045, PLY-047 | Articulation playback for a selection | R-126 (interface) | SPEC-06x; SPEC-021 §20.4 |
| PLY-026 | Loop playback of a selection | R-125 (interface) | playback specification |
| APP-086 | Selected rehearsal mark highlights its timeline marker | R-29 (interface) | timeline specification |
| APP-042 | Status-bar data | R-36 (the filter note); otherwise SPEC-021-R-025 | SPEC-021 |
| ENG-037 | Graphics export | R-112 (Copy as image, interface) | SPEC-05x |
| NOT-001, ARR-001, NOT-014 *(0.2)* | Harmonise a selected melody; identify chords in a selection | R-128 (interface) | SPEC-140 to SPEC-146 |
| NOT-012 *(0.2)* | Transpose a selection | enumeration (R-12, R-38) | SPEC-021 |
| PLY-131, PLY-132 *(0.2)* | Select a stretch of recorded tempo; re-record bars N–M | R-13 (tempo points as list selections), R-124 (span) | tempo specification |
| APP-087 *(0.2)* | A marker click shows the place in the score | R-29 (the view may set its selection; notification) | timeline specification |
| NOT-015 *(0.2)* | Copy lyrics | R-110 | lyrics specification, SPEC-096 |

### A.2 Topics of the commission → this specification
| Topic named in the prompt | Where |
|---|---|
| Selection kinds and stable anchoring across edits | §5.2, §5.3, §5.4 |
| Selection filter | §5.5 |
| Extending and shrinking | §5.6 |
| "Select similar" scopes | §5.7 (R-53) |
| Internal clipboard format (self-contained, versioned) | §5.12 (R-96 to R-100) on SPEC-010-R-31 |
| System clipboard: plain text, MusicXML, image `[confirm]` | §5.13 |
| Paste rules across staves, voices, transposing instruments, time signatures, partial bars | boundary §1.2; §5.14; Appendix C (tests of SPEC-021 §10) |
| Find and Select queries, query language or structured form, results as a selection | §5.8 to §5.11; Appendix B |
| Boundary with SPEC-021 (and SPEC-010, SPEC-020) | §1.2, R-01, §10.2 |
| Requirement IDs, targets, tests, open questions | §5, §8, §9, §10 |

---

## Appendix B: Grammar of the query text form
*Normative for R-76 to R-79.* Notation: ISO/IEC 14977 EBNF; terminals in single quotes; keywords are case-insensitive; tokens are defined by B.1. The grammar becomes LL(1) after left factoring of the alternatives that share a first keyword (`pitch`, `has`, `tied`, `beat`), and is parsed by recursive descent with one token of look-ahead (Aho et al. 2006). *(0.2, review R9 M7: v0.1 claimed LL(1) for the unfactored grammar and had no lexical rules.)* Designed for this specification; it imitates no other program's syntax.

### B.1 Lexical rules *(0.2, review R9 M7)*
The text is NFC-normalised (Unicode) before tokenising. Tokens are read left to right, longest match first, from these classes; white space separates tokens and is otherwise ignored:
- **quoted name**: `"` … `"`, with `""` for an inner quote (production `name`); the only place where user text appears;
- **pitch token**: one letter A–G or a–g, then an optional accidental, then an octave of an optional `-` and one digit, with nothing between; the letter is always exactly one character, so `bb5` is B♭5, `Bbb4` is B𝄫4, `Ab4` is A♭4. Accidentals: `#`, `##`, `x`, `b`, `bb`, `♯`, `♭`, `𝄪`, `𝄫`, `♮`, and the quarter-tone forms `+` (quarter sharp) and `d` (quarter flat) `[confirm]`. A pitch name without octave (production `pitchName`, used only after `pitch class is`) is the same pattern without the octave;
- **ordinal or note value**: a digit sequence followed directly by `st`, `nd`, `rd` or `th` is one token (`2nd`, `16th`); the parser reads it as a note value after `value is`, `than`, `to`, `most`, `least`, `between` or `and` inside a length criterion, and as an ordinal before `from top`/`from bottom`;
- **bar reference**: a digit sequence optionally followed directly by one lower-case or upper-case letter (`12a`) — this `letter` is any of a–z, unlike the pitch letter; a bar range is `barRef - barRef` with or without spaces around `-`;
- **fraction**: `integer / integer` with or without spaces;
- **integer**: a digit sequence without sign; **digit**: 0–9;
- **punctuation**: `,`, `:`, `-`, `/`;
- **word**: a run of letters, digits and `-` starting with a letter, which is either a **keyword** (every quoted terminal of the grammar, compared case-insensitively) or a **kind name** (B.2). A kind name may never equal a keyword; where a kind would (e.g. a dynamic called `in`), the registry gives it another identifier.
- A run such as `d4` or `b` matches both a pitch form and a word; the parser decides by position: a pitch is expected only inside a pitch criterion (after `above`, `below`, `is`, `to`, `between` and its `and`) and a pitch name only after `pitch class is` and its `or`; everywhere else the run is a word.

### B.2 Kind vocabulary *(0.2, review R9 M7)*
`kindName`, the notehead words and the class names are drawn from a **kind registry** owned by this specification and versioned with the query format (R-75, R-91): one stable, lower-case, hyphenated English identifier per SPEC-001 kind (for example `staccato`, `staccatissimo`, `tenuto`, `accent`, `strong-accent`, `fermata`, `fall`, `doit`, `scoop`, `trill`, `mordent`, `turn`, `jazz-turn`, `p`, `mf`, `sfz`, `crescendo`, `diminuendo`, `octave-line`, `pedal`, `trill-line`, `glissando`, `staff-text`, `expression`, `playing-technique`, `system-text`, `tempo-text`, `harmon-mute`; noteheads `normal`, `x`, `diamond`, `slash`, `triangle`). The full registry is a table in the implementation's resources, generated from SPEC-001's kind lists and checked by T-23-31; adding an identifier is a minor format change, renaming or removing one is not allowed. The dialog shows translated labels for these identifiers (R-77); the identifiers themselves are never translated. A query naming an identifier this version does not know is a "newer" query (R-93), not a parse error, when it comes from saved settings.

```
query        = target , [ scope ] , [ 'where' , criterion , { 'and' , criterion } ] ;

target       = targetItem , { ',' , targetItem } ;
targetItem   = 'notes' | 'chords' | 'rests' | 'events' | 'any'
             | className , [ 'of' , 'kind' , kindName , { 'or' , kindName } ] ;
className    = 'articulations' | 'ornaments' | 'dynamics' | 'hairpins' | 'slurs'
             | 'lines' | 'text' | 'rehearsal' , 'marks' | 'chord' , 'symbols'
             | 'lyrics' | 'fingerings' | 'clefs' | 'playback' , 'passages'
             | 'linked' , 'passages' | 'timeline' , 'markers' | 'breaks' ;
kindName     = word ;                      (* e.g. staccato, mf, crescendo, fall *)

scope        = 'in' , scopeItem , { ( ',' | 'and' ) , scopeItem } ;
scopeItem    = name                                    (* player or instrument, R-63 *)
             | 'type' , ( word | name ) | 'family' , ( word | name )   (* R-62, [confirm] catalogue *)
             | 'staff' , integer , 'of' , name
             | 'bars' , barRef , [ '-' , barRef ]
             | 'from' , 'rehearsal' , name , [ 'to' , name ]
             | 'flow' , ( integer | name )
             | 'selection' | 'hidden' , 'staves' ;
barRef       = integer , [ letter ] ;               (* displayed bar number, e.g. 12a *)
name         = '"' , { character - '"' | '""' } , '"' ;

criterion    = [ 'not' ] , condition ;
condition    = 'kind' , 'is' , [ 'not' ] , kindOrClass , { 'or' , kindOrClass }   (* C1, 0.2 *)
             | 'voice' , 'is' , [ 'not' ] , integer , { 'or' , integer }        (* 'is not': 0.2 *)
             | 'pitch' , pitchRel , [ basis ]
             | 'pitch' , 'class' , 'is' , pitchName , { 'or' , pitchName } , [ 'enharmonic' ] , [ basis ]
             | 'value' , 'is' , value , { 'or' , value }
             | 'length' , lengthRel , [ 'tied' ]
             | 'has' , kindName , { 'or' , kindName }
             | 'has' , 'dynamic' , [ kindName , { 'or' , kindName } ]
             | 'under' , kindName , { 'or' , kindName }
             | 'notehead' , 'is' , word , { 'or' , word } | 'parenthesised'
             | 'grace' , [ 'acciaccatura' | 'appoggiatura' | 'before' | 'after' ]
             | 'cue' | 'tied' , [ 'forward' | 'from' , [ 'behind' ] ] | 'laissez' , 'vibrer'
                                   (* bare 'tied' = tied either way; 'not tied' = C15 "not tied", 0.2 *)
             | 'in' , 'tuplet' , [ integer , ':' , integer ]
             | 'string' , 'is' , integer , { 'or' , integer }
             | 'beat' , ( 'is' , integer , { 'or' , integer } | 'on' | 'off' | 'downbeat'
                        | 'offset' , 'is' , integer , '/' , integer )          (* offset: 0.2 *)
             | 'chord' , 'size' , countRel
             | ( 'top' | 'bottom' | 'inner' ) , 'note'
             | ordinal , 'from' , ( 'top' | 'bottom' )
             | 'hidden' | 'visible'                                            (* visible: 0.2 *)
             | 'text' , ( 'contains' | 'is' | 'starts' , 'with' ) , name , [ 'match' , 'case' ]
             | 'component' , 'is' , name , { 'or' , name }
             | 'outside' , ( 'amateur' | 'professional' ) , 'range'
             | 'generated' | 'leader' | 'follower' | 'your' , 'own' | 'please' , 'check' ;
                                   (* C24; 'leader', 'please check' and the wording 'your own'
                                      (SPEC-141's on-screen term; v0.1 had 'own edit'): 0.2 *)
kindOrClass  = kindName | className ;

pitchRel     = ( 'above' | 'below' | 'at' , 'or' , ( 'above' | 'below' ) | 'is' | 'enharmonic' , 'to' ) , pitch
             | 'between' , pitch , 'and' , pitch ;
basis        = 'written' | 'sounding' | 'displayed' ;
pitch        = pitchName , octave ;                (* C4 = middle C *)
pitchName    = letter , [ accidental ] ;           (* letter here: A-G or a-g only, B.1 *)
accidental   = '#' | '##' | 'b' | 'x' | 'bb' | '♯' | '♭' | '𝄪' | '𝄫' | '♮' | '+' | 'd' ;  (* +, d: quarter tones [confirm] *)
octave       = [ '-' ] , digit ;
value        = [ 'dotted' | 'double-dotted' | 'triple-dotted' | 'quadruple-dotted' ] , baseValue ;
baseValue    = 'maxima' | 'longa' | 'breve' | 'whole' | 'half' | 'quarter' | 'eighth'
             | '16th' | '32nd' | '64th' | '128th' | '256th' | '512th' | '1024th' ;
lengthRel    = ( 'shorter' , 'than' | 'longer' , 'than' | 'at' , 'most' | 'at' , 'least' | 'equal' , 'to' ) , duration
             | 'between' , duration , 'and' , duration ;
duration     = [ 'a' | 'an' ] , value | integer , '/' , integer ;
countRel     = ( 'is' | 'at' , 'least' | 'at' , 'most' ) , integer ;
ordinal      = integer , ( 'st' | 'nd' | 'rd' | 'th' ) ;
```

**Semantic rules** (checked by the validator, R-61):
1. A `basis` after a pitch criterion sets the query's pitch basis (R-66); all pitch criteria of one query MUST name the same basis or none. Without one, the parser resolves the view's default into the query (R-59), so the parsed value never depends on the view afterwards. A query without pitch criteria has no basis, and a `basis` is accepted only after a pitch criterion. *(0.2, review R9 M10)*
2. `has dynamic` is C8; `has` with any other kind name is C7; `under` is C9.
3. A criterion that does not apply to every target item (Table 5) is an error, not an empty match.
4. `print` writes keywords in lower case, one space between tokens (none around `-` in a bar range and `/` in a fraction), criteria in the order stored, value sets in the order stored, pitches with ASCII accidentals, and names in double quotes with `""` for an inner quote; the basis once, after the **last** pitch criterion; scope items of one part separated by `,` and different parts by `and`, parts in the order flows, players and instruments, staves, bars, selection, hidden staves; a negated `voice` or `kind` criterion as `voice is not …` / `kind is not …`, any other negated criterion with a leading `not`; `tied from` as `tied from behind`. This is the canonical form of R-76. *(0.2: basis placement, scope order, negation forms, review R9 M8 to M10.)*
5. Keywords are fixed English words (R-77); user names and texts are only ever inside quotes, so a player named "Bass" can never be mistaken for a keyword.
6. *(0.2, review R9 M9)* Scope items of the same part are combined by union and different parts by intersection (R-62), whether they are separated by `,` or `and`.
7. *(0.2)* `kind is` (C1) is valid only with the target `any` or a target of several classes; `beat offset is n/d` requires 0 ≤ n/d < the beat's length; `leader`, `follower`, `your own` and `please check` follow SPEC-141's definitions `[confirm]`. *(0.3, A-XREF-2: agreed with SPEC-141 v0.3 §4 and §20.5.)*

**Examples** (each is canonical):
- `notes in "Trumpet 1" where has staccato and value is eighth` (FB Q)
- `articulations of kind staccato in "Trumpet 1"` (FB W)
- `notes where pitch above F5 written` (FB W)
- `notes where length shorter than an eighth` (FB W)
- `notes in "Alto Sax 1", "Alto Sax 2" and bars 33-40 where voice is not 1` (both saxes, within bars 33–40, rule 6)
- `notes where tied from behind and beat offset is 1/8`
- `notes in family "trumpet" and from rehearsal "B" to "D" where top note and pitch at or above C6 written`

---

## Appendix C: Paste case matrix (tests of SPEC-021's rules)
*Informative for semantics, normative as a test list (T-23-47).* Each row is a scripted test. **The expected result is SPEC-021's rule**, cited in the last column; this appendix adds no paste semantics. Rows marked † depend on a `[confirm]` proposal of this specification (R-118) and are provisional until SPEC-021 accepts it (C-04). Abbreviations: Tpt = B♭ trumpet, ASx = E♭ alto sax, Tbn = trombone, Pno = piano.

| # | Area | Source → destination | Expected (summary) | SPEC-021 rule |
|---|---|---|---|---|
| P-01 | staves | 2 staves copied, pasted at staff 1 of 4 | staff offsets kept; staves 3–4 untouched | R-099 (1) |
| P-02 | staves | 3 staves copied, pasted at the second-last staff | the third fragment staff left out and reported | R-099 (1) |
| P-03 | staves | copied staves 1 and 3 (gap) | gap kept at destination | R-096, R-099 (1) |
| P-04 | staves | paste in a part view | offsets counted in the part's staff order (R-120) | R-099 (1) |
| P-05 † | staves | one-staff fragment into a 4-staff range | pasted into each staff, one undo step | proposed R-118 row 7 |
| P-06 | voices | fragment with voices 1 and 2 | both voices overwritten; destination voice 3 untouched | R-099 (3) |
| P-07 | voices | fragment with voice 2 only | destination voice 1 untouched | R-099 (3) |
| P-08 | voices | Paste special voice map 1 → 2 | music lands in voice 2 | R-102 |
| P-09 | voices | filtered copy (voice 1 only) | only voice 1 in the fragment | R-096, R-020 |
| P-10 | transposition | Tpt → ASx | same sounding pitch; shown in alto transposition | R-099 (5) |
| P-11 | transposition | Tpt with written-spelling override → Tpt | override kept | R-099 (5) |
| P-12 | transposition | Tpt with override → ASx | override dropped | R-099 (5) |
| P-13 | transposition | Paste special `pitch = written`, Tpt → ASx | written notes equal; sounding pitch changes | R-102 |
| P-14 | transposition | concert-pitch view vs transposed view | identical result (stored pitch is concert) | R-099 (5), R-009 |
| P-15 | meters | 4/4 → 4/4, same metric position | notation reproduced exactly | R-099 (4) |
| P-16 | meters | 4/4 fragment → 3/4 bars | re-notated against the destination's bars with ties across barlines | R-099 (4), §8 |
| P-17 | meters | 6/8 fragment → 2+2+3/8 | re-notated by the destination's beat grouping | R-099 (4), §8 |
| P-18 | meters | fragment with a triplet that would cross a destination barline | whole paste fails, bar named | R-099 (4), `X-TUPLET-CROSSES-BAR` |
| P-19 | meters | fragment never carries global meter, global key or bar changes | destination's global meters and keys unchanged (local changes: P-60) | R-096 (Q-21-23) |
| P-20 | partial bars | fragment from beat 3 of bar 5 to beat 2 of bar 7 pasted on beat 1 | written against destination bars; surrounding music kept | R-099 (2)–(4) |
| P-21 | partial bars | paste span with a destination tuplet partly inside it (e.g. starting in the middle of a triplet) | fails `X-SPLITS-ATOMIC` | R-099 (3) |
| P-22 | partial bars | fragment from a pickup bar into a full bar | placed at the onset; rest of the bar untouched | R-099 (2), (4) |
| P-23 | flow end | paste runs past the end of the flow | fails, offering "Add bars and paste"; with `appendBars` bars are appended | R-099 (2) |
| P-24 | ties | note tied out of the fragment, equal pitch follows at destination | re-tied | R-100 |
| P-25 | ties | destination note tied into the overwritten span | tie removed, or re-targeted if the pasted note has the same pitch | R-100 |
| P-26 | spanners | slur with one end outside the copy | slur dropped | R-096 |
| P-27 | spanners | hairpin running past the range end | clipped to the end | R-096 |
| P-28 | system items | range including the top system-item staff | tempo and rehearsal marks copied, and pasted only at a system-item staff | R-018, R-099 (6) |
| P-29 | staff kinds | pitched → percussion staff | notes left out, partial completion reported | R-101, R-012 |
| P-30 | staff kinds | kit A → kit B | components rebound by category and name; unmapped notes reported | R-101 |
| P-31 | staff kinds | guitar notation → guitar with another tuning | string assignments kept where valid, else removed | R-101, §18.3 |
| P-32 | instruments | destination player holds another instrument (doubling) there | whole paste fails `X-INACTIVE-INSTRUMENT` | R-101 |
| P-33 | instruments | notes outside the destination's range | pasted (proofreading reports them) | R-101 |
| P-34 | modes | `mergeChords` over the same rhythm | pitches added to chords | R-102 |
| P-35 | modes | `mergeChords` over a different rhythm | fails, naming the first place | R-102 |
| P-36 | modes | `insert` | later music in the destination voices pushed back to the ripple boundary | R-102, §9.3 |
| P-37 | modes | `times = 3` | three copies end to end, one undo step | R-102 |
| P-38 | modes | markings only | markings attached at matching onsets; notes unchanged; unmatched counted | R-102 |
| P-39 | lists | one accent copied, 20 notes selected | 20 accents | R-104 |
| P-40 | lists | list of events copied | unselected events in the span become rests or spaces | R-097 |
| P-41 | links | copy of linked music | ordinary music, no new link | R-106 |
| P-42 | links | cut of a whole link group, pasted once | group recreated; a second paste is ordinary | R-106 |
| P-43 | documents | paste into another document made from the same template | library references checked by value; no foreign IDs | R-105; M R-217 |
| P-44 | documents | paste from MusicXML (another program) | sounding pitches kept; time and key signatures not pasted; import report shown | R-105; this spec R-116 |
| P-45 † | selection shape | 4-bar range selected, 8-bar fragment | 8 bars pasted with the message `S-PASTE-LONGER` | proposed R-118 row 6 |
| P-46 † | selection shape | 16-bar range selected, 4-bar fragment | pasted once at the start | proposed R-118 row 5 |
| P-47 † | selection shape | compound range or a timeline marker selected | refused with a plain message | proposed R-118 rows 9–10 |
| P-48 | undo | undo of any paste above | document equal to before (canonical dump); selection before restored | M R-172; SPEC-020-R-06 |
| P-49 | cut | Cut of a range with the filter "voice 1 only" | one transaction labelled "Cut"; only voice 1 removed and in the fragment; undo restores all | R-098, R-020 |
| P-50 | repeat | Repeat selection on a 4-bar range | fragment pasted right after the range end on the same staves, one undo step; at the flow end, fails with "Add bars and paste" unless `appendBars` | R-103, R-099 (2) |
| P-51 | repeat | Repeat selection on a list of three dynamics | each pasted at the next event of its host's voice | R-103 |
| P-52 | staves | destination's second staff hidden in the active layout | the hidden staff still counts in the staff offsets and receives its fragment staff | R-099 (1) |
| P-53 | system items | fragment with a rehearsal mark pasted where the destination has one at the same place | the destination's mark is replaced, not doubled `[confirm]` | R-099 (6) |
| P-54 | lists | three dynamics and a hairpin copied, one event selected | items placed at the same relative offsets from it; an event-level item whose relative onset has no event is skipped and reported | R-104 |
| P-55 | lists | one accent copied, pasted on notes of which some have a marcato | the exclusive-group rule applies on each host | R-104, R-094 |
| P-56 | modes | Paste special with categories "dynamics and hairpins" and "slurs" only | only those items pasted; notes unchanged | R-102 |
| P-57 | modes | `mergeChords` where a destination host already has a staccato and the pasted event has one | no second staccato | R-102 |
| P-58 | links | Cut of a range holding the leader but not every follower of a link group | the removed passage leaves the group (leader promotion as SPEC-021-R-188); the fragment carries no link; pasting it makes ordinary music | R-106 |
| P-59 | links | Cut of a whole link group, pasted into **another** document | ordinary music, no link | R-106 |
| P-60 | staff items | fragment containing a local clef change and a local key change | pasted at the same relative positions on the destination staff `[confirm]` | R-096 |
| P-61 | staff kinds | slash notes pasted onto a percussion staff and a pitched staff | pasted on both | R-101 (M INV-020) |
| P-62 | instances | P-10 and P-24 repeated between two running instances (private flavour through the fake system clipboard) | results equal to the same-instance results | R-105, R-016 |
