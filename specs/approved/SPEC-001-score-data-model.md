# SPEC-001: Score data model

| Field | Value |
|---|---|
| ID | SPEC-001 |
| Title | Score data model |
| Status | **Approved (owner), 12 Dec 2026, OD-912** (revision of owner-approved v0.4; independent review R25, `reviews/SPEC-001-v0.5-review-R25.md`; owner answers to Q-27 to Q-32 recorded); three remaining items answered 13 Dec 2026, OD-913 |
| Version | 0.5 |
| Date | 1 Dec 2026 (0.3: 5 Dec 2026; 0.4: 6 Dec 2026; 0.5: 11 Dec 2026, session A-001v05, under owner decision OD-911; approved 12 Dec 2026, OD-912) |
| Authoring session | A3 (`sessions/2026-12-01-A3-SPEC-001-score-model.prompt.md`), fresh specification agent, environment ENV-A |
| Reviewers | R1 (`sessions/2026-12-01-R1-review-SPEC-001.prompt.md`), fresh agent; review in `reviews/SPEC-001-review-R1.md`. Blocker and Major findings applied in version 0.2; Minor findings open. |
| Inventory items covered | Re-checked in review R1 against the final `FEATURE_INVENTORY.md` (draft 1, session A1b), closing Q-19. "(data)" = this specification defines only the stored data; the behaviour belongs to a later specification. **Core:** NOT-082; NOT-083 and NOT-028 (data: transactions, undo model, selection addressing, copy semantics); NOT-057 (open, Q-01). **Notation:** NOT-004 to NOT-013, NOT-015 to NOT-026, NOT-029, NOT-036 to NOT-047 (NOT-045 partial: figured-bass host only), NOT-050 (data), NOT-051, NOT-052 (partial: feathered beams only), NOT-053 (partial), NOT-054, NOT-055, NOT-056 (data: written-spelling overrides), NOT-058, NOT-059, NOT-061, NOT-066 (data), NOT-073, NOT-076 (partial: flow-level tacet), NOT-084 (aligned local meters; non-aligned reserved), NOT-085 (partial). **Engraving and layout (data):** ENG-003, ENG-004 (staff-distance overrides), ENG-010, ENG-011, ENG-013, ENG-014, ENG-020, ENG-023 (applied-preset provenance), ENG-026 to ENG-030, ENG-033, ENG-034, ENG-035, ENG-036, ENG-042 to ENG-045, ENG-052, ENG-053, ENG-058, ENG-060 to ENG-065, ENG-067, ENG-068 to ENG-073 (frame-item data), ENG-074, ENG-075, ENG-078, ENG-092, ENG-104. **Condensing (data):** ENG-017 to ENG-019, CND-006, CND-008, CND-014, CND-033 to CND-044, CND-054, CND-056, CND-064. **Playback (data):** PLY-011 to PLY-015, PLY-017, PLY-024, PLY-036, PLY-037, PLY-040 to PLY-042, PLY-044, PLY-045, PLY-050, PLY-051, PLY-054, PLY-059 to PLY-061, PLY-068 to PLY-070, PLY-074, PLY-075, PLY-079 to PLY-081, PLY-084, PLY-086, PLY-089, PLY-091, PLY-092, PLY-099, PLY-131 to PLY-133, PLY-140. **Files:** FIL-026 (schema version), FIL-029, FIL-049 (validator on load). **Application (data):** APP-009, APP-084, APP-086, APP-088, APP-090 (timeline); APP-035, APP-056, APP-092 (New Score and project metadata); APP-050 (dismissals); APP-143 (value and its source); APP-144. **Arranging (data):** NOT-001, NOT-031, ARR-001, ARR-003, ARR-007, ARR-011 (generation records and tags); NOT-014, ARR-057 (chord-symbol provenance and conventions); NOT-030, ARR-059 to ARR-061, ARR-065, ARR-067 (linked passages). **Removed from the draft-0 list:** NOT-002, NOT-003, NOT-027 (interface and editing features: SPEC-02x, SPEC-09x); PLY-016 (a listening-quality requirement, no model data); PLY-031 (audio export of instrument parts has no model data; the drum-component data is PLY-061, PLY-074, PLY-075). NOT-001, NOT-014, NOT-030 and NOT-031 keep their IDs but are listed under ARR in the final inventory. Known coverage gaps are listed in the review (finding m14). Every feature named in the A3 prompt is traced in Appendix A. |

## 0. Summary for the owner (plain language)

This document defines **what a Jubelle Next score is made of** inside the program: players, instruments, staves, bars, notes, markings, layouts and Jubelle's own settings. Every other part of the program (saving, editing, undo, engraving, playback, condensing) is built on it.

The main choices, and why:
1. **The music is stored once.** The full score, each part and any custom layout are different *views* of the same music. A part can have its own breaks, spacing and positions, but never its own copy of the notes. So a correction in a part is a correction in the score.
2. **Time is exact.** Every rhythm is stored as an exact fraction of a whole note (a triplet eighth is exactly 1/12), never a rounded number. Rounding errors can't creep in, however many tuplets are nested.
3. **Places in the music don't depend on bar numbers.** Every bar has a permanent identity. Timeline markers, condensing changes, linked passages and playback passages are anchored to "this bar, this beat", so inserting or deleting bars earlier in the score never moves them to the wrong music. (This fixes a limitation of the current Jubelle's condensed copy.)
4. **Notes are stored at concert pitch with their spelling**; the written pitch for a transposing instrument is worked out from it, and the arranger can override a written spelling when needed.
5. **Everything that can be worked out is worked out, not saved:** page layout, beams by default, accidentals, multi-bar rests, the condensed display, swing timing. Only your choices are saved. This keeps files small and reliable.
6. **Every edit is a reversible transaction.** An edit either happens completely or not at all, and Undo restores the score *exactly*. Layout, playback and autosave work on frozen copies ("snapshots") so they never see a half-finished edit, and editing never waits for them.

Questions for you are in section 12.

---

## 1. Scope and non-goals

### 1.1 Scope
This specification defines:
- the objects that make up a Jubelle Next score document, their properties and relationships;
- exact representations of musical time, pitch and spelling;
- object identity and reference behaviour;
- invariants that every committed document state satisfies;
- the primitive mutations, the transaction and change-set model, change notification, and immutable snapshots;
- which data is stored and which is derived;
- measurable performance targets for the model layer;
- test obligations.

### 1.2 Non-goals (and where they go)
| Not defined here | Belongs to |
|---|---|
| The file format, compression, versioning on disk, atomic save | SPEC-010 to 019 (file handling) |
| Editing commands (note input, paste rules, linked-passage propagation algorithm, Big Band Harmony algorithm) | SPEC-020 to 029, SPEC-140 to 149 |
| Undo stack user interface, autosave timing and recovery procedure | SPEC-020 to 029 (they consume §8 of this specification) |
| Layout geometry: spacing, positions, systems, pages, collision avoidance, beaming algorithm, accidental algorithm | SPEC-030 to 049 (this specification only defines the stored hooks: breaks, locks, overrides) |
| Rendering and PDF | SPEC-050 to 059 |
| Playback interpretation (what swing, articulations, dynamics and tempo sound like), plug-in hosting | SPEC-060 to 079 (this specification only stores the settings) |
| The condensing algorithm and condensed presentation | SPEC-080 to 089 (this specification stores condensing settings and manual changes) |
| Project folders, categories and project pictures on disk, and the project library *(0.3: SPEC-010 under D-009; was "SPEC-090 to 119")* | SPEC-010 (library interface: SPEC-095) |
| Templates as files, user presets libraries | SPEC-090 to 119 |
| Real-time collaborative editing, multi-user merge | Not planned; the identity scheme (§6) does not preclude it |
| Non-aligned polymeter (staves whose barlines fall at different times) | A data hook only (§5.6.6); see Q-02 |

---

## 2. Inputs used

**Owner requirements (permitted inputs):**
- `inputs/user/2026-11-14 Requirements (authoritative).md` [REQ]: automatic condensing; engraving presets; courtesy accidentals; chord identification; advanced articulation playback; swing engine and automatic swing marking; repeat playback controls (§5); drum-component stem export (§6); composition timeline and custom markers; project organisation and New Score setup (initial key, time, tempo, pickup, metadata); defined linked musical passages; Windows and macOS file compatibility (§10).
- `inputs/user/2026-12-01 Jubelle Next - Begin the Independent Development Process.md` [BR]: §1 overall goal, §3 inventory topics, §7 ("Prioritize a strong underlying score model"), §8 performance benchmarks.
- `inputs/user/2026-12-01 Owner messages (verbatim).md` [OM].
- `inputs/screened/feature-brief.md` [FB], sections C, F, Q, R, S, T, V, W, X, Y, Z, AA, AB, AD (cited by section letter).
- `inputs/screened/condensing-requirements.md` [CR].
- `inputs/screened/big-band-harmony-requirements.md` [BBH].
- `sessions/2026-12-01-A1-draft0-FEATURE_INVENTORY.md` [INV0] (draft 0, for inventory IDs only). Superseded for IDs by `FEATURE_INVENTORY.md` [INV] (draft 1); the `INV0` IDs cited in the body (NOT-042, NOT-052, FIL-029, NOT-057) have the same meaning in [INV] (checked in review R1).

**Public standards and literature (concepts only, restated in our own words):**
- W3C Music Notation Community Group, *MusicXML 4.0* (W3C Community Final Specification Agreement): the concepts of parts, measures, divisions-based durations, voices, ties vs tied notation, directions, harmony elements (root, kind, degree, bass), frame (fretboard) elements, lyric syllabic types, sound-only playback data. Used for completeness checking and to keep interchange possible (SPEC-01x), not as a design template.
- W3C Music Notation Community Group, *MNX* draft specification (w3c.github.io/mnx): the concepts of global (score-wide) measure content separated from part content, and of independent event sequences within a measure.
- W3C Music Notation Community Group, *Standard Music Font Layout (SMuFL)* 1.4: glyph names, the idea of ranges (groups of related glyphs) and of recommended noteheads, accidentals and articulations. The model refers to symbols by **SMuFL glyph names** where it needs to name a specific glyph.
- Elaine Gould, *Behind Bars: The Definitive Guide to Music Notation* (Faber Music, 2011): conventions for pickups, irregular bars, tuplets and nested tuplets, grace notes, ties, transposing scores, key signatures for transposing instruments, instrument changes, voltas and repeat structures, cues, chord symbols, divisi and a2 notation, parts preparation.
- Gardner Read, *Music Notation: A Manual of Modern Practice* (2nd ed., 1969): general notation conventions (cross-check).
- Computer-science literature: J. R. Driscoll, N. Sarnak, D. D. Sleator, R. E. Tarjan, "Making Data Structures Persistent" (*JCSS* 38, 1989); C. Okasaki, *Purely Functional Data Structures* (Cambridge, 1998); P. Bagwell, "Ideal Hash Trees" (EPFL, 2001); the command and memento patterns (Gamma et al., *Design Patterns*, 1994); property-based testing (Claessen and Hughes, "QuickCheck", ICFP 2000).

**Black-box statements** are marked "(black-box)". No source code of any notation program, and no description of any program's internal structures, was used.

---

## 3. Design principles (the reasoning behind the model)

These principles were derived from the owner's requirements; each is cited.

**P1. One music, many views.** Parts and the full score must never disagree, the condensed display "is never saved, played, exported or put into parts" [FB Y; CR], and Apply Part Layout copies "breaks… never notes" [FB Z]. Therefore musical content is stored once, owned by players and instruments, and *layouts* are views carrying only presentation choices.

**P2. Exact time.** Nested tuplets, swing (playback only), grace notes and recorded tempo need positions that never drift. Binary floating point cannot represent 1/3 or 1/5 exactly, so positions and durations are exact rationals of a whole note.

**P3. Stable anchors.** "Markers must remain correctly positioned when measures are inserted, deleted, or rearranged" [REQ Timeline]; condensing changes "are anchored to musical time, never to bar numbers" [CR]; linked passages must survive inserted or deleted bars [REQ]. Absolute time and bar numbers both shift when bars are inserted. So every bar has a permanent identity, and an anchor is *(bar identity, offset in the bar)*. Absolute time and bar numbers are derived.

**P4. Store intent, derive presentation.** Accidentals, beaming, written pitch, multi-bar rests, bar numbers, layout and condensing are derived from stored intent plus rules. Only explicit user overrides are stored. This prevents stale presentation data ("Reduce unnecessary engraving recalculations" [REQ] is met by incremental derivation, not by caching in the document).

**P5. Written notation and playback are separate.** "Changes to playback behavior must not alter the written notation" [REQ]; swing is "playback-only" [REQ]; recorded tempo is "hidden in print" [FB V]. Playback settings are separate objects that refer to the music but are never part of it.

**P6. Explicit precedence, never silent override.** "A text marking must never silently override the user's chosen feel" [FB Y]. Every multi-level setting (articulation playback, swing, engraving rules, style) has a defined, inspectable precedence chain, and the model can answer "where does this value come from?" [FB AD "value / default / Use default"].

**P7. Atomic, reversible change.** "Saving never corrupts the last valid version" [REQ]; one Undo removes a whole tempo recording [FB Q]; Apply Part Layout is "one undo step" [FB Z]. All mutation goes through transactions made of primitives with exact inverses.

**P8. Concurrent readers without locks on the editor.** "Editing always ahead of background work" [FB M]. Readers (layout, playback, autosave) use immutable snapshots; the writer never waits for them.

---

## 4. Concepts and definitions (glossary)

| Term | Definition |
|---|---|
| **Document** | The complete in-memory state of one Jubelle Next score file: one Score with everything it owns. |
| **Score** | The root object. Owns metadata, players, flows, layouts, style, and Jubelle-specific settings. |
| **Project** | The folder on disk containing the score file, backups and exports [REQ Project Organization]. A disk-level concept (SPEC-010, which covers project folders and the library under D-009; *0.3, was "SPEC-09x"*). The data model holds only project metadata that must travel inside the score file (§5.3). |
| **Flow** | A continuous span of music with its own bars, meters, keys, tempo and structure: a movement, song or section that starts fresh. A score has one or more flows. |
| **Player** | A performer (or a desk of performers sharing a part) in the ensemble, e.g. "Trumpet 1", "Piano", "Percussion 1". Parts are made per player. |
| **Instrument** | An instrument that a player holds, e.g. "B♭ Trumpet", "Flugelhorn". A player holds one or more instruments (doublings). |
| **Staff** | One staff belonging to an instrument (a piano has two). Has a staff type (standard, percussion, tablature, slash). |
| **Bar** | A span of time in a flow, with a permanent identity, an index (derived) and a duration. All staves of a flow share the same bars. |
| **Cell** | The content of one staff in one bar: its voices. |
| **Voice** | An independent rhythmic stream within a cell, numbered 1, 2, 3, … |
| **Item** | An element of a voice's sequence: an event, or a container (tuplet, two-note tremolo) holding items. |
| **Event** | A chord (one or more notes), a rest, or a space (invisible, silent filler), occupying a duration in its voice. |
| **Note** | One pitched, unpitched (percussion) or rhythm-slash note inside a chord. |
| **Attachment** | A marking attached to one host (note, event, staff position or system position): articulations, dynamics, text, lyrics, chord symbols, and so on. |
| **Spanner** | A marking with a start and an end: slurs, hairpins, lines, octave lines, pedal, glissandos, voltas, trill lines… |
| **Rational** | An exact fraction `n/d` of a whole note (or a plain exact fraction when used as a ratio). |
| **Position** | An anchor in a flow: (bar, offset in bar, grace slot). See §5.6.4. |
| **Flow time** | The derived absolute time of a position: the sum of the durations of earlier bars plus the offset. A rational, in whole notes. Not stored. |
| **Concert pitch** | The sounding pitch (with spelling). The stored pitch of every pitched note. |
| **Written pitch** | The pitch shown for a transposing instrument in a transposed layout. Derived, with optional spelling override. |
| **Layout** | A view of the score: the full score, a part, or a custom layout (e.g. a combined part). Holds per-view settings, breaks, locks and overrides. |
| **Condensing change** | A manual condensing instruction stored in a layout and anchored to a position. |
| **Linked passage** | A range of music in one staff that is linked to ranges in other staves so that chosen kinds of edit propagate [REQ]. |
| **Playback passage** | A hidden, never-printed range on one instrument carrying articulation-playback overrides [FB Z]. |
| **Revision** | A committed document state. Numbered; each committed transaction creates the next revision. |
| **Snapshot** | An immutable view of one revision, safe to read on any thread. |
| **Primitive** | The smallest mutation with an exact inverse (§8.1). |
| **Transaction** | An ordered list of primitives applied atomically, validated, committed as one revision, undone as one step. |

### 4.1 Structure overview

```
Score
├── ScoreMetadata, ProjectMetadata
├── Style (house style settings) + EngravingRules
├── Libraries: DrumKitDefinitions, TuningDefinitions (tablature), SwingFeels,
│              ChordSymbolConventions, TextStyles
├── Players[]                         (ordered = default score order)
│   └── Instruments[]                 (doublings)
│       └── Staves[]                  (staff type, clef defaults)
├── Flows[]
│   ├── FlowHeader (title, players taking part, numbering)
│   ├── BarMap: Bars[] (stable IDs, durations, numbering overrides, barlines)
│   ├── MeterMap, KeyMap (global)          ← "global" musical content (cf. MNX)
│   ├── TempoMap, RecordedTempo, SwingMap
│   ├── Structure: repeats, voltas, markers, jumps, section starts
│   ├── SystemAttachments (tempo text, rehearsal marks, system text)
│   ├── Per player: InstrumentChanges[]
│   ├── Per staff: StaffTimeline (clefs, local meters, local keys,
│   │              staff attachments, Cells by bar → Voices → Items → Events → Notes)
│   ├── Spanners[]
│   ├── TimelineMarkers[] (custom, never printed)
│   ├── LinkedPassageGroups[], PlaybackPassages[]
│   └── GenerationRecords[] (Big Band Harmony provenance)
├── Layouts[]  (full score, parts, custom)
│   ├── players, settings, style overrides, page setup
│   ├── Breaks, Locks, Spacers (anchored to bars)
│   ├── ElementOverrides (keyed by element ID)
│   ├── Frames and page furniture (title page items)
│   └── CondensingSettings, CondensingGroups, CondensingChanges
├── PlaybackSettings
│   ├── ArticulationPlayback (score level, per instrument)
│   ├── Repeat playback defaults
│   ├── PlaybackSetup (sound assignments, mixer, opaque plug-in state)
│   └── StemExportSetup (drum component groups)
├── ProofreadDismissals[]
└── Extensions (unknown data preserved for forward compatibility)
```

---

## 5. Normative requirements

Conventions: "MUST", "SHOULD", "MAY" as in RFC 2119. Field lists are normative for *content*; names are illustrative and the implementation may choose its own identifiers. Every object listed with "(object)" has a stable ID (§6).

### 5.1 Fundamental value types

**SPEC-001-R-001** Durations, positions and offsets MUST be exact rationals `n/d` of a whole note, with `d > 0`, stored normalised (`gcd(|n|, d) = 1`). Floating point MUST NOT be used for any stored musical time. *Reasoning: P2.*

**SPEC-001-R-002** Rational components MUST be at least 64-bit signed integers. Every arithmetic operation on stored rationals MUST detect overflow; an operation whose result would overflow MUST fail with error `E-OVERFLOW` and leave the document unchanged. The model MUST support any duration expressible with nesting of at least 4 tuplet levels with ratios whose terms are ≤ 64, and note values from the maxima (8 whole notes) to the 1024th note with up to 4 dots. *Reasoning: the denominators of real music are small products; 64-bit numerators and denominators give ample headroom, and checked arithmetic makes the limit safe instead of silent.*

**SPEC-001-R-003** A **spelled pitch** MUST consist of: letter (C D E F G A B), alteration as a rational number of semitones (−3 to +3; 0 natural, ±1 sharp/flat, ±1/2 quarter tones, other fractions allowed for microtonal systems), and octave (scientific pitch notation, C4 = middle C). The model MUST provide the derived **pitch class step** (diatonic step count from C0) and **semitone pitch** (`12 × (octave+1) + letter semitone + alteration`, i.e. MIDI-compatible, possibly fractional). A separate optional **tuning offset in cents** (−100 to +100, playback only) MAY be stored on a note.

**SPEC-001-R-004** A **spelled interval** MUST consist of a diatonic step count (signed integer) and a chromatic semitone count (signed rational), so that e.g. a major ninth (+8 steps, +14 semitones) and a diminished tenth (+9 steps, +14 semitones) are distinct. Transposing a spelled pitch by a spelled interval MUST be exact and deterministic.

**SPEC-001-R-005** Optional per-element **colour** (sRGB with alpha) MAY be stored on any visible element; absence means "style default".

### 5.2 The score root

**SPEC-001-R-006** A document MUST have exactly one Score. The Score MUST own: a document identifier (128-bit random UUID, created once and kept for the file's life, used for recovery and cross-document clipboard), a schema version, an ID allocator state (§6), metadata (§5.3), players (§5.5), flows (§5.4), layouts (§5.13), style and engraving rules (§5.15.6), libraries (drum kits, tablature tunings, swing feels, chord-symbol conventions, text styles), playback settings (§5.11, §5.15.2), proofread dismissals (§5.15.5), and an extension store (§6.6).

### 5.3 Score and project metadata

**SPEC-001-R-007** The Score MUST store these metadata fields, each an optional plain-text string: title, subtitle, composer, arranger, lyricist, orchestrator/transcriber, copyright, publisher, opus/catalogue number, work number, dedication, instructions/notes, creation date (ISO 8601), last-modified date, the application version that last saved it, and an ordered list of **custom fields** (name, value). [REQ New Score Setup "title, subtitle, composer, and other metadata"; INV0 FIL-029.] *(0.3, A-XREF-1; review R1 m13, SPEC-010 C-16, SPEC-020 C-12.)* The last-modified date and the application version that last saved are **save stamps**, as are the values of SPEC-001-R-008 refreshed at save, the new document identifier given by Save As (SPEC-001-R-217) and *(0.5, OD-911, P-09)* the last-resolved font records (SPEC-001-R-219): a save sets them as SPEC-010-R-25 defines (the file holds `stamp(S, w)`, and the open document adopts *w*), **outside the undo history**, as SPEC-020-R-115 defines (no undo step, no dirtying, never reverted by undo, redo or a history jump, recorded in the journal's save records so that recovery restores them). They are the only document values changed other than by an undoable change set (SPEC-001-R-171), and the equality of undo and redo results (SPEC-001-R-172) excludes them (SPEC-020-R-08). They stay document data (not file-level metadata).

**SPEC-001-R-008** The Score MUST store **project metadata** that has to travel with the file: the composition name (used for the project folder name, [REQ §3 Additional Project Setup "Composition Name"]), and a list of user tags. It MUST NOT store the project picture ("stored beside the project, never inside the score file" [FB X]) or the folder location. The project category MAY be stored as a hint for re-filing a file brought in from outside, but the project library (~~SPEC-09x~~ SPEC-010, D-009; SPEC-010-R-26) is authoritative. *(0.3, A-XREF-1: the former `[confirm]` is settled by SPEC-010-R-26: for a project's main score, the composition name, tags and category hint are refreshed from the project at each save as save stamps, SPEC-001-R-007.)*

**SPEC-001-R-009** Each flow MUST have its own optional title, subtitle and number, and the text items of title pages MAY refer to score or flow metadata by token (e.g. `{title}`, `{flow.title}`, `{composer}`, `{part.name}`) so that editing metadata updates every page (§5.13.8).

**SPEC-001-R-220** *(added in 0.5, OD-911, P-07; SPEC-013-R-101, review R13 m15 (b))* The Score MUST store an ordered list of **import records** (object), one per import that built or added to the document, oldest first; default: empty (a document never imported has none). Each record MUST hold: the **source kind** (enumeration: `musicxml`, `musicxml-compressed`, `midi-file`; later importers add values), the **import options** used (a sparse map from option ID to value, whose option IDs and value types are defined by the importer's specification, SPEC-012 or SPEC-013), the application version that imported, and the import date (ISO 8601). It MUST NOT hold the source file's path or name (SPEC-013-R-101; SPEC-010 privacy rules). The record is created by the import's own transaction (SPEC-010-R-114) and is ordinary document data: saved by SPEC-010 with the rest of the model, undoable as part of the transaction that created it, and never changed by editing commands. The import report itself and its persistence are SPEC-010's (SPEC-010-R-114, C-28), not this record. *Reasoning: re-import and reporting need to know how a score was brought in (R13 m15 (b)); a structured record avoids overloading the custom metadata fields of SPEC-001-R-007.*

### 5.4 Flows

**SPEC-001-R-010** A Flow (object) MUST contain: header (title, number), the set of players taking part (a subset of the score's players; a player not taking part is *tacet* for the flow), the bar map (§5.6), the meter and key maps, the tempo map, recorded tempo, swing map, structure objects, system attachments, per-player instrument-change lists, per-staff timelines, spanners, timeline markers, linked-passage groups, playback passages and generation records.

**SPEC-001-R-011** Flows MUST be ordered. Bar numbering, rehearsal-mark sequencing and playback restart at each flow by default; layout and playback MAY play flows consecutively.

**SPEC-001-R-012** A flow MUST contain at least one bar.

### 5.5 Players, instruments and staves

#### 5.5.1 Players
**SPEC-001-R-013** A Player (object) MUST have: name (full and short, e.g. "Trumpet 1", "Tpt. 1"), an optional number for players of the same name (numbering "numbered parts for players with the same name" [FB S]), a kind (individual or section: a section player stands for several performers reading one part, e.g. "Violins I"), an ordered list of instruments, and a family-grouping hint (for brackets and engraving-rule scopes). The order of players in the Score is the default score order.

**SPEC-001-R-014** The Score MUST store **player groups** (object): named, ordered, nestable groups of adjacent players (e.g. "Saxophones", "Rhythm section") with bracket and barline-joining hints [FB X "a bracket per horn section… barlines joined within each section"]. Groups are used by layouts, condensing defaults and engraving-rule scopes.

#### 5.5.2 Instruments
**SPEC-001-R-015** An Instrument (object) MUST have:
- an **instrument type** reference: an identifier into the instrument catalogue (SPEC-09x) such as `brass.trumpet.bflat`, with family (woodwind, brass, percussion, keyboards, strings, voices, plucked, electronic, other), used for condensing groups ("same instrument type" [CR]), engraving-rule scopes, ranges and default sounds;
- full and short names (overridable; default from catalogue), and optional per-instrument naming used in instrument-change labels ("To Flute");
- **transposition**: a spelled interval from written to concert pitch (concert = written + interval), e.g. B♭ trumpet −(M2), E♭ alto sax −(M6), tenor sax −(M9), guitar −(P8) [FB X];
- an **octave-transposition flag** set: whether the octave part of the transposition is kept in concert-pitch layouts (default: kept for piccolo, guitar, bass, contrabassoon, glockenspiel, etc., per catalogue) (Gould: octave-transposing instruments normally keep their octave in a concert score);
- **ranges** (professional and comfortable, low and high, concert pitch) as catalogue defaults with optional score-level override [FB R "professional and comfortable ranges"];
- an ordered list of staves (≥ 1);
- **key-signature policy**: normal, or "no key signature" (written accidentals instead; e.g. horns or timpani by tradition) (Gould);
- for unpitched percussion, a drum-kit definition reference (§5.5.6); for fretted instruments, a tablature tuning reference (§5.5.7);
- playback hints (MIDI program, articulation key-switch map reference) are **not** here; they live in the playback setup (§5.15.10).

**SPEC-001-R-016** Each flow MUST store, per player, an ordered list of **instrument changes** (object): (position, instrument). The first entry is at the flow start. At any position exactly one instrument of the player is **active**, except for players whose kind allows simultaneous instruments (percussion players, see SPEC-001-R-017). Content (events other than rests and spaces, and staff attachments that sound) MUST exist only on staves of the active instrument. *Reasoning: music belongs to the instrument that plays it, so transposition, range, sound and condensing groups are always right; the "To Flute" label, the change label and doubling warning time are derived from these change records [FB K "warning about instrument-change (doubling) time"].*

**SPEC-001-R-017** A player whose kind is `percussion-multi` MAY have several instruments active at once (e.g. a percussionist with suspended cymbal and triangle on separate staves). Such players are excluded from instrument-change derivation.

**SPEC-001-R-018** Instrument changes MUST be at bar starts or at event positions in the outgoing instrument's voice 1 timeline; they SHOULD normally be placed by commands where the player has rests (editing spec).

#### 5.5.3 Staves
**SPEC-001-R-019** A Staff (object) MUST have: owning instrument; staff type (§5.5.4); line count (default from staff type: 5 standard, 1 or 5 percussion, string count for tablature); initial clef; a "mirror" option (SPEC-001-R-020); and a default size factor (e.g. 0.8 for the solo staff above the piano in "Solo + Piano" [FB X], overridable per layout).

**SPEC-001-R-020** A staff MAY be a **mirror staff**: it has no content of its own and presents the content of a source staff of the same instrument in another staff type (the standard use: notation staff plus tablature staff for guitar). Mirror staves MUST have no cells; they MAY have their own clef and staff-type-specific attachments (e.g. tablature-only markings) `[confirm]`. *Reasoning: avoids two copies of the same music that could disagree (P1).*

#### 5.5.4 Staff types
**SPEC-001-R-021** The model MUST support these staff types, each with type-specific properties:

| Staff type | Properties |
|---|---|
| `standard` | line count (default 5), clefs, key signatures, notehead set default |
| `percussion` | line count (1–5), a drum-kit definition (the instrument's), percussion clef; notes are unpitched (§5.7.6) |
| `tablature` | tuning reference, fret-number style, rhythm display (none, stems, full), whether to show clef "TAB" |
| `slash` | all events shown as rhythm slashes or beat slashes, no pitches; for rhythm-section parts and chord charts |

**SPEC-001-R-022** In addition to slash staves, the model MUST support **slash regions** on standard staves (spanner kind `slashRegion`: beat slashes for a range, content derived) and **rhythm-slash notes** (§5.7.5) [FB T "Fill with slashes, Rhythmic slashes"; FB X "slashes and chord symbols in the rhythm parts"].

#### 5.5.5 Clefs
**SPEC-001-R-023** Each staff timeline MUST hold clef changes (object): position, clef kind (G, F, C, percussion, TAB, none), staff line (for movable clefs: e.g. C clef on line 3 = alto, line 4 = tenor), octave displacement (−2…+2, e.g. treble 8vb for tenor voice and guitar), and an **applies-to** flag: `both`, `transposed-only`, `concert-only`, so that e.g. a bass clarinet can read treble clef transposed but bass clef in a concert score. A clef change MAY be at a grace slot (before grace notes, §5.6.4).

**SPEC-001-R-024** Courtesy clefs at system ends are derived (not stored); suppression is a layout override on the clef.

#### 5.5.6 Drum-kit definitions
**SPEC-001-R-025** The Score MUST store drum-kit definitions (object), each an ordered list of **components** (object). A component MUST have:
- name and short name (e.g. "Closed hi-hat", "C.H.H.");
- **stem-export category** (one of: kick, snare, closed hi-hat, open hi-hat, hi-hat pedal, high tom, mid tom, floor tom, ride cymbal, crash cymbal, tambourine, other percussion; plus user-defined categories) [REQ §6];
- staff line/space position (integer staff step) and default notehead (SMuFL notehead name, e.g. `noteheadXBlack`);
- default stem direction and default voice (e.g. cymbals up, kick down);
- playback mapping: a ~~General-MIDI-style key number~~ *(0.5, OD-911, P-05; SPEC-012-R-133, review R12 M7)* **MIDI note number, 0-based (0–127)**, as in General MIDI's percussion key map (e.g. 36 = bass drum 1), as default (importers and exporters convert other numberings at their boundary), plus an optional sound-library-specific mapping held in the playback setup;
- an optional entry shortcut (letter) for note input.

**SPEC-001-R-026** A component MAY define named **variants** (e.g. open hi-hat with circle articulation, rim shot, cross-stick) each with its own notehead/articulation and playback key. Notes refer to (component, variant).

#### 5.5.7 Tablature tunings
**SPEC-001-R-027** The Score MUST store tablature tunings (object): ordered strings (from highest to lowest pitch), each a spelled concert pitch (written pitch derived via the instrument's transposition), the number of frets, and an optional **capo** fret (which may also be changed at a position via a staff attachment). Standard tunings are catalogue presets; any tuning MUST be representable (e.g. drop D, DADGAD, 4/5/6-string bass, 7-string guitar, banjo with a short fifth string: a per-string first-fret offset).

### 5.6 Time: bars, meters, pickups, positions

#### 5.6.1 Bars and the bar map
**SPEC-001-R-028** Each flow MUST have an ordered **bar map** of Bars (object). A Bar MUST have:
- a stable ID (§6), never reused, independent of its index;
- **actual duration** (rational > 0). Normally equal to the nominal duration of the meter in force; it differs for pickups and other irregular bars (SPEC-001-R-030);
- an optional **nominal-duration override flag** (`irregular = true`) marking that the actual duration intentionally differs from the meter;
- bar-numbering properties: `countsForNumbering` (default true; false for a pickup and for the second half of a split bar), an optional **numbering restart** value, and an optional **display text override** (e.g. "12a");
- a **section start** flag (SPEC-001-R-031);
- the barline at its **end** (and, for the first bar, at its start): kind (single, double, final, dashed, dotted, short, tick, heavy, heavy-heavy, none) and repeat semantics are separate (§5.10).

**SPEC-001-R-029** Bar **index** (0-based position in the bar map) and **displayed bar number** MUST be derived, never stored as identity.

**SPEC-001-R-030** A **pickup** (anacrusis) is the first bar of a flow with `irregular = true`, `countsForNumbering = false` and an actual duration shorter than nominal. The model MUST NOT require a "completing" final bar; a final bar MAY also be irregular (Gould: the final bar of a piece with a pickup is often, but not necessarily, shortened). Irregular bars MAY appear anywhere (e.g. a bar split for a page turn, or a cadenza bar).

**SPEC-001-R-031** A bar's **section start** flag marks the start of a new musical section within a flow (e.g. a new song section in a medley). It MAY restart numbering and MAY carry a playback pause (rational seconds, ≥ 0). Layout behaviour at section starts (new system or page, long names) is a per-layout setting. *Note: this is musical structure; a plain system or page break is a layout break (§5.13.4).*

#### 5.6.2 Meters (time signatures)
**SPEC-001-R-032** A **meter** (object) MUST consist of:
- one or more **groups**, each a list of numerators and a denominator, to express simple (3/4), compound (6/8), additive (2+2+3/8) and combined (3/4 + 6/8 interchangeable, or 4/4 + 3/8 additive sum) signatures;
- a derived **bar duration** = sum of numerators/denominators of the first (sounding) group;
- a **beat grouping** (ordered list of rationals summing to the bar duration) used for beaming and beat-relative positions; default derived from the signature (Gould: compound meters beat in dotted values; additive meters by their groups);
- display style: numeric, common time (𝄴), cut time (𝄵), numerator only, hidden, or a custom glyph sequence (SMuFL time-signature glyph names);
- an optional "open / senza misura" flag for unmetered bars (bars of any length; the bar's actual duration is set explicitly).

**SPEC-001-R-033** Each flow MUST have a **global meter map**: meter changes (object) at bar starts only. The first bar MUST have a meter. The meter in force at a bar defines its nominal duration.

**SPEC-001-R-034** A staff timeline MAY carry **local meter** changes at bar starts. In this version a local meter MUST have the same bar duration as the global meter at those bars (it changes display and beat grouping, e.g. 6/8 against 3/4, or 12/8 against 4/4). Non-aligned polymeter is reserved (§5.6.6).

#### 5.6.3 Durations
**SPEC-001-R-035** A **notated value** MUST be: a base value (maxima, longa, breve, whole, half, quarter, 8th, 16th, 32nd, 64th, 128th, 256th, 512th, 1024th) and a dot count (0–4). Its **plain duration** = base × (2 − 2^−dots).

**SPEC-001-R-036** An event's **logical duration** (the time it occupies) MUST equal its plain duration multiplied by the product of the ratios of all enclosing tuplets (and halved for members of a two-note tremolo group, SPEC-001-R-062). It is derived and MUST NOT be stored independently of the notated value and containers (no "duration that disagrees with notation" is representable).

**SPEC-001-R-037** For imported or unusual content, an event MAY carry an **explicit logical duration** together with a notated value, flagged `irregularNotation`, when the notation cannot express the duration (e.g. imported rhythms with no valid notated value). Such events MUST be reported by proofreading; they are never created by ordinary editing commands~~ `[confirm]`~~. *(0.5, OD-911, P-08; review R13 m15 (c))* Importers (SPEC-012, SPEC-013) MAY create them, with an import report entry; the former `[confirm]` is removed.

#### 5.6.4 Positions
**SPEC-001-R-038** A **Position** MUST be the triple (bar ID, offset, grace slot), where offset is a rational with `0 ≤ offset < bar.actualDuration`, or `offset = bar.actualDuration` only for an **end-of-bar** anchor (permitted for spanner ends ~~and for structure items at the barline~~, *(0.4, A-XREF-2; SPEC-023 review R9 M1, SPEC-023 C-15)* for structure items at the barline, and for the end of a selection range, which is application state stored in the normal form of SPEC-023-R-164, the same rule as linked-passage ends, SPEC-141-R-09), and grace slot is an integer ≤ 0: 0 = at the principal time, −k = the k-th grace position counted backwards before that time. *Reasoning: P3. The grace slot gives clefs, key changes and spanner ends an unambiguous place among grace notes.*

**SPEC-001-R-039** The model MUST provide derived conversions: Position → flow time; flow time → Position (choosing the bar whose half-open interval contains it, or the end of the last bar); Position → (displayed bar number, beat) using the meter's beat grouping. These conversions MUST run in O(log B) for B bars (via a derived prefix-sum index rebuilt incrementally).

**SPEC-001-R-040** Positions MUST be totally ordered within a flow by (flow time, grace slot).

#### 5.6.5 Tuplets
**SPEC-001-R-041** A **tuplet** (object) is a container item in a voice sequence holding an ordered list of items (events or nested tuplets). It MUST have: the **ratio** `actual : normal` (e.g. 3:2), the **unit** notated value (e.g. eighth) so that "3 eighths in the time of 2 eighths" is distinct from "3 quarters in the time of 2 quarters" in display; display options (number style: none, actual, ratio, ratio with note; bracket: auto, on, off). Its logical duration = `normal × unit duration × (product of the outer ratios)`. Its content's plain durations (scaled by inner ratios) MUST sum to `actual × unit` (SPEC-001-INV-015).

**SPEC-001-R-042** Tuplets MUST nest to at least 4 levels (SPEC-001-R-002).

**SPEC-001-R-043** In this version a tuplet MUST lie within one bar. Tuplets that cross barlines are reserved (Q-12).

#### 5.6.6 Polymeter hook
**SPEC-001-R-044** The staff timeline MUST reserve a field for a future **independent barline map** (non-aligned polymeter). Documents with that field set MUST be rejected with a clear message by versions that don't support it, rather than misread. (Q-02.)

### 5.7 Voices, events and notes

#### 5.7.1 Cells and voices
**SPEC-001-R-045** Musical content MUST be stored per (staff, bar) **cell**. A missing cell MUST mean: voice 1 holds one **bar rest** (a whole-bar rest whose logical duration is the bar's actual duration) and no other voices. *Reasoning: an orchestral score is mostly rests in many staves; implicit empty cells keep memory low and make inserting bars cheap.*

**SPEC-001-R-046** A cell MUST support voices numbered 1 to 8 (at least 4 MUST be usable through the interface; Q-03). Each voice present in a cell holds an ordered item sequence whose logical durations sum exactly to the bar's actual duration (SPEC-001-INV-014). A voice that is "absent" for part of a bar fills that time with **space** events (SPEC-001-R-050). Spaces are permitted in voice 1 as well (the model does not forbid them), but proofreading MUST report any bar whose voice 1 is not filled by notes and rests ("every bar full in voice 1" [FB S]).

**SPEC-001-R-047** A voice in a cell MAY carry a default stem direction override (auto, up, down) for that cell.

#### 5.7.2 Events
**SPEC-001-R-048** An **event** (object) is one of:
- **chord**: one or more notes (SPEC-001-R-054) sharing a notated value, stem and tuplet membership;
- **rest**: a rest with a notated value; or a **bar rest** (`isBarRest = true`, logical duration = bar duration, displayed as a whole-bar rest regardless of meter);
- **space** (SPEC-001-R-050).

*(0.3, A-XREF-1; SPEC-021 C-21-15.)* The variant (chord, rest or space) is a **property of the event**, not part of its identity: a command MAY change an event between chord, rest and space keeping its ID, and under `ReplaceItems` such a change is a modification of the same object (SPEC-001-R-209 (a)), not a delete and create. The command MUST, in the same transaction, delete the notes and attachments that the new variant cannot hold or host (so that SPEC-001-INV-029 holds); the on-delete policies of references to them apply as usual (SPEC-001-R-161).

Every event MUST have: stable ID; notated value; optional grace data (SPEC-001-R-052); attachments list; layout-independent flags: `visible` (default true), `cue` size flag, stem direction (auto, up, down), **beam mode** (SPEC-001-R-051), **staff shift** for cross-staff notation (−1, 0, +1, … to an adjacent staff of the same instrument; the event remains owned by its home cell) [INV0 NOT-042], and an optional **generation tag** (SPEC-001-R-149).

**SPEC-001-R-049** A rest MAY store a vertical position override (staff step) used when voices overlap; absence means "derived".

**SPEC-001-R-050** A **space** event occupies time, is invisible and silent, and has no attachments except spanner anchors. It exists so that every voice sums exactly to the bar (SPEC-001-INV-014), making "incomplete voice" explicit rather than implicit.

**SPEC-001-R-051** **Beam mode** of an event MUST be one of: `auto` (derived from the meter's beat grouping and style), `begin` (start a new beam here), `continue` (join with the previous event), `break-all`, `break-to-level-n` (keep primary beam, break secondary beams below level n; e.g. break 16ths inside an 8th group), `none` (flag individually). Beams are otherwise derived. Feathered beams MAY be stored as a beam-group property on the first event (`feather: accelerando | ritardando`) [INV0 NOT-052].

#### 5.7.3 Grace notes
**SPEC-001-R-052** A grace event MUST have logical duration 0 and MUST be stored in a **grace group** attached to a principal event: either *before* (the usual case) or *after* (e.g. a trill termination or "Nachschlag"). A grace group is an ordered list of chords (and, rarely, rests) each with a notated value, plus group properties: kind (acciaccatura = slashed, appoggiatura = unslashed), slur-to-principal default, and **playback placement** (on the beat, before the beat, or automatic; with an optional explicit playback duration as a fraction of the principal note or as a rational of a whole note). Grace notes at the end of a bar, with no following principal event in the bar, attach *after* the last event.

**SPEC-001-R-053** Grace notes within a group MAY be beamed; beam modes apply within the group.

#### 5.7.4 Notes
**SPEC-001-R-054** A **note** (object) inside a chord MUST have:
- **pitch kind**: `pitched`, `unpitched` (SPEC-001-R-060) or `slash` (SPEC-001-R-059);
- for pitched: the **concert spelled pitch** (SPEC-001-R-003) and an optional **written spelling override** (SPEC-001-R-055);
- optional **tuning offset** (cents), playback only;
- **accidental display override**: `auto` (derived), `force-show`, `force-hide`, `courtesy-parentheses`, `courtesy-brackets`, plus an optional explicit accidental glyph (SMuFL name) for microtonal or editorial accidentals; *the accidental itself is derived from the pitch and accidental rules; only overrides are stored* [REQ courtesy accidentals];
- **notehead**: `auto` or an explicit notehead kind (SMuFL notehead name: normal, x, diamond, slash, triangle, square, circle-x, ghost/parenthesised, shape-note heads), and a `parenthesised` flag;
- **tie forward**: none, a reference to a target note (SPEC-001-R-057), or `laissez-vibrer`;
- a **tie-from-elsewhere** flag for ties that arrive from a non-adjacent bar (e.g. into a second ending);
- an optional **string assignment** (string index) on tablature-capable instruments (SPEC-001-R-058);
- note-level attachments (fingering, string number, note-level articulations such as harmonics);
- `visible`, `cue size`, colour;
- an optional **playback velocity override** and **playback-skip** flag (e.g. a ghost note not played).

**SPEC-001-R-055** The written spelling override MUST be enharmonically equal (same semitone pitch) to the concert pitch transposed by the instrument's transposition (SPEC-001-INV-023). It serves arrangers who need a particular written spelling for a player [BBH §2.10 "Spell per player, as written for that player"]. When the instrument changes transposition (e.g. the instrument type is changed), overrides that no longer satisfy the invariant MUST be removed by the same transaction.

**SPEC-001-R-056** Pitched notes MUST be stored at **concert pitch**. *Reasoning: harmony, chord identification, condensing comparisons (identical pitches for a2 [CR]), linked passages and playback all work in sounding pitch; written pitch is a function of the instrument and the layout's concert/transposed setting. Storing one canonical pitch prevents the two from disagreeing.* Editing in a transposed layout MUST convert input written pitches to concert pitch exactly via the spelled interval. *(0.5, OD-911, S-13; SPEC-040-R-33, review R20 M2; wording only.)* "The spelled interval" here is the instrument's spelled interval **combined with the written key's enharmonic adjustment** (SPEC-001-R-111), so that the stored note derives back to exactly the written pitch entered; the conversion function is SPEC-040-R-33's. Where the derivation cannot return the entered pitch (overflow, keyless simplification, tie chains), the command stores a written-spelling override instead (SPEC-001-R-055; SPEC-040-R-03). *(Last sentence: 0.5 corrections, review R25 m2.)*

**SPEC-001-R-057** A **tie** connects a note to a later note. A tie MUST satisfy SPEC-001-INV-026 and SPEC-001-INV-027. Ties MAY connect notes in different voices of the same staff and MAY cross barlines and staff shifts. A tie is drawn and played; the tied notes keep their separate notated values.

**SPEC-001-R-058** For an instrument with a tuning, a pitched note MAY have a string assignment. The **fret** is derived (concert semitone pitch − string's open pitch − capo), and MUST satisfy SPEC-001-INV-024. Without a string assignment, the string is derived by the tablature rules (SPEC-03x).

#### 5.7.5 Rhythm-slash notes
**SPEC-001-R-059** A note of kind `slash` has no pitch; it shows rhythm only (slash notehead on the middle line, or a stemmed slash). It is silent unless chord-symbol playback is on (playback specification). It MAY carry articulations (e.g. accents for rhythm-section "kicks").

#### 5.7.6 Unpitched percussion notes
**SPEC-001-R-060** A note of kind `unpitched` MUST refer to a (drum-kit component, variant) of its instrument's kit. Its staff position, notehead and default stem direction are derived from the component; notehead MAY be overridden. Unpitched notes on a one-line staff or a five-line kit staff are the same data; only the staff type differs.

#### 5.7.7 Tremolos
**SPEC-001-R-061** A **single-note tremolo** MUST be an event property: stroke count (1–5) or `buzz` (z-on-stem), with playback interpretation in the playback specification.

**SPEC-001-R-062** A **two-note tremolo** MUST be a container item holding exactly two chords (each with the same notated value V) and a stroke count; the container's logical duration is V (each member counts as V/2 in time). *Reasoning (Gould): a two-note tremolo between two half notes lasts one half note; notating both members at full value is the convention, so a container makes this exact without special cases.*

### 5.8 Attachments

#### 5.8.1 Hosts and common properties
**SPEC-001-R-063** Every attachment (object) MUST have exactly one **host**:
- a **note** (note-level: fingering, string number, harmonic circle, note-level articulation, per-note tie properties; *0.5:* guitar bend and tapping, SPEC-001-R-221);
- an **event** (event-level: articulations, ornaments, jazz articulations, fermatas, tremolo strokes, lyrics, arpeggio, single-note tremolo);
- a **staff position** (staff, Position, optional voice): dynamics, staff text, expression text, chord symbols, fretboard diagrams, breath marks and caesuras, capo changes, playing-technique text, local key/meter/clef changes, figured bass, harp pedal diagrams;
- a **system position** (flow, Position): tempo marks and tempo text, rehearsal marks, system text, structure items (§5.10).

**SPEC-001-R-064** Every attachment MUST have: placement (`auto`, `above`, `below`), visibility (default visible), **layout scope** (`all`, `score-only`, `parts-only`, or an explicit set of layout IDs) so that part-specific text such as "Solo" cues or "V.S." is possible without duplicating music, colour, and an optional **playback override block** (type-specific, §5.15.2). Positions on the page are never stored here (§5.13.6 holds per-layout offsets). *(OD-913, R25 m9.)* When a layout is deleted, its ID is removed from attachments' explicit layout sets (`nullify`, SPEC-001-R-161), as for engraving rules (SPEC-001-R-145); an attachment whose explicit set becomes empty is kept and shown as applying to no layout.

**SPEC-001-R-065** Staff-position attachments that relate to one player's line in condensing (dynamics, hairpins, expressions) MUST record the voice they apply to (`all-voices` or a voice number). [CR Markings: "different → each by its voice".]

#### 5.8.2 Articulations and ornaments
**SPEC-001-R-066** Event-level **articulations** (object) MUST cover at least: staccato, staccatissimo (wedge and stroke), tenuto, portato (tenuto-staccato), accent, marcato ("rooftop" accent), stress, unstress, soft accent, fermata (short, normal, long, very long, Henze variants), up-bow, down-bow, harmonic, open, stopped (+), snap pizzicato, left-hand pizzicato. Each MUST be stored as a kind identifier (with its SMuFL glyph names derived from kind and placement) and MAY carry a playback override block.

**SPEC-001-R-067** **Jazz articulations** MUST be event-level attachments with a kind and a **direction/style** where applicable: fall (short/long; smooth/rough), doit (short/long), scoop (plop-up), plop, lift (rip), smear, bend (dip; with an optional depth in semitones), flip, shake (lip trill), **jazz turn**, valve trill. Each MUST accept the per-element playback overrides the owner specified [FB T, Z]: for falls, doits, scoops, plops, lifts, smears and bends: *start, range, length, curve*; for the jazz turn: *speed, width (half or whole step), start (on or before the beat)*. [REQ "Jazz turns should perform an actual musical ornament during playback"; FB C.]

**SPEC-001-R-068** **Ornaments** MUST include: trill (with optional auxiliary-note accidental or explicit auxiliary spelled pitch, and an optional trill-line spanner, SPEC-001-R-087), mordent, inverted mordent (and long variants), turn, inverted turn, turn with slash, plus accidentals above/below the ornament as spelled alterations. Ornaments MAY carry playback overrides (speed, starting note).

**SPEC-001-R-069** An **arpeggio** MUST be an event attachment (direction: none, up, down, bracket, non-arpeggio) or, when it spans several staves of one instrument, a spanner from the top event to the bottom event.

**SPEC-001-R-070** Breath marks and caesuras MUST be staff-position attachments (kind: comma, tick, upbow-like, caesura, thick caesura, short caesura) with an optional playback pause.

#### 5.8.3 Dynamics
**SPEC-001-R-071** A **dynamic** (object) MUST store: a kind (ppppp … fffff, mp, mf, sf, sfz, sffz, sfp, sfpp, fp, rf, rfz, fz, n (niente), plus combinations like "sfp") or custom text, optional prefix/suffix text ("più", "subito", "molto"), and an optional **playback level override** (dB relative to mf for the instrument family, per [FB T "what it plays as (dB relative to mf…)"]; absence means the family table in the playback settings).

#### 5.8.4 Text
**SPEC-001-R-072** Text attachments MUST have a **text kind** that selects style, placement defaults and semantics:

| Kind | Host | Semantics |
|---|---|---|
| staff text | staff position | printed only |
| expression | staff position | printed; MAY carry a playback effect (e.g. "legato", "mute") by explicit playing-technique link only |
| playing technique | staff position | e.g. "con sord.", "pizz.", "arco"; changes playback technique state for the instrument until cancelled |
| system text | system position | printed above designated staves (§5.13.3) |
| tempo text | system position | tempo marks (SPEC-001-R-097) |
| rehearsal mark | system position | SPEC-001-R-074 |
| swing marking | system position | generated and linked (SPEC-001-R-107) |
| instrument-change label | derived only | never stored |
| frame text | layout frame | title page items (§5.13.8) |

**SPEC-001-R-073** Text content MUST be a sequence of runs, each with: plain Unicode text or a **music symbol** (SMuFL glyph name) or a **field token** (metadata, page number, part name), plus optional bold, italic, underline, font family override, size override, superscript/subscript. Text styles (object) are named in the score's library, and runs refer to them.

**SPEC-001-R-215** *(added in review R1)* A **playing-technique** attachment MUST store a **technique identifier** (a built-in catalogue ID such as `strings.pizzicato`, `strings.arco`, `brass.mute.straight`, `brass.mute.open`, `general.ordinario`, or a user-defined ID held in the score library) and the technique's **cancel group** (techniques of one group replace each other, e.g. pizz./arco, mute/open), plus its displayed text (derived from the catalogue, overridable). The playback technique state "until cancelled" (SPEC-001-R-072) MUST be derived from identifiers and cancel groups only, never by interpreting displayed text. An expression text's "explicit playing-technique link" (SPEC-001-R-072) is a reference to a technique identifier. Condensing ("mute" in one player [CR Markings]) and playback (PLY-015, expression maps PLY-022) use the identifier. *Reasoning: P6 and the observed failure where plain text silently changed playback [FB Y]. The catalogue's contents belong to the playback specification (SPEC-06x) `[confirm]` (Q-24).*

**SPEC-001-R-074** A **rehearsal mark** MUST store: `auto` sequencing (label derived from its order in the flow and the style's sequence: A, B, …, Z, AA or A, B, … with I/O skipped; or numeric; or the bar number) or an explicit label; and enclosure (box, circle, none). Rehearsal marks are the source of timeline markers (derived) [REQ Rehearsal mark integration].

#### 5.8.5 Lyrics
**SPEC-001-R-075** A **lyric syllable** (object) MUST be an event attachment with: a **line number** (verse 1, 2, …), a **line kind** (verse, chorus, translation; for styling), the syllable text (rich text runs), **syllabic** type (single, begin, middle, end), an optional **elision** to the next syllable on the same event (shown with an undertie), and an optional **extender**: a reference to the last event of the melisma (on the same staff and voice). Hyphens are derived from syllabic types. Verse labels ("1.", "2.") are lyric properties on the first syllable of a line.

**SPEC-001-R-076** Lyrics MUST attach to events of a specified voice, so different verses can follow different voices (e.g. a divided choir staff).

#### 5.8.6 Chord symbols
**SPEC-001-R-077** A **chord symbol** (object) is a staff-position attachment and MUST store its harmony **semantically**:
- **root**: letter and alteration (concert pitch);
- **quality**: major, minor, diminished, half-diminished, augmented, dominant, suspended-2, suspended-4, power (5), "N.C." (no chord), plus "other" with text;
- **extensions**: highest stacked extension (6, 7, maj7, 9, maj9, 11, 13, maj13, 6/9) as the music literature's convention (MusicXML's "kind" concept), and **added** tones;
- **alterations**: ordered list of degree alterations (♭5, ♯5, ♭9, ♯9, ♯11, ♭13, and any other degree ± alteration), **omissions** (omit3, omit5) and **additions** (add9, add2…);
- **bass**: an optional bass note (letter, alteration) for slash chords and inversions;
- **polychord**: an optional second chord symbol (upper structure) with a polychord display (over line or slash);
- **optional/parenthesised** flag, and a **display override**: the user's original typed string, kept when it was typed and parsed, so a symbol can be shown exactly as typed if the user chooses.

**SPEC-001-R-078** **Display conventions** (object, score library) MUST define how semantics render: e.g. "maj7" vs "Δ7" vs "M7", "m" vs "−" vs "min", "ø" vs "m7♭5", superscript extensions, alteration ordering and parentheses, "alt", jazz handwritten look. The score MUST have a default convention, overridable per layout and per symbol [REQ "customizable chord-symbol conventions"].

**SPEC-001-R-079** Chord symbols MUST be stored in concert pitch and derived in written pitch on staves of transposing instruments in transposed layouts (written root and bass derived by the same spelled-interval transposition as notes, with the layout's enharmonic policy).

**SPEC-001-R-080** A chord symbol MAY record that it was **identified** (by the built-in chord identifier) with the identifier's version; this is provenance only [REQ Built-in chord identification].

#### 5.8.7 Fretboard diagrams
**SPEC-001-R-081** A **fretboard diagram** (object) MUST store: string count, fret count shown, the **base fret**, per-string state (open, muted, or a fret with an optional finger number 1–4/T), **barres** (fret, from string, to string, finger), optional dot shapes (for interval/scale diagrams), and an optional link to the chord symbol at the same position (so that editing the chord can update or flag the diagram). It is a staff-position attachment.

#### 5.8.8 Fingerings and string indications
**SPEC-001-R-082** **Fingerings** MUST be note-level attachments with: text (digits 0–5, T, p/i/m/a/c for plucked strings, substitution "4–3"), placement, and an optional **finger-substitution** pair. **String numbers** (circled) are a separate kind. Bowing and harmonic indications are articulations (SPEC-001-R-066).

**SPEC-001-R-221** *(added in 0.5, OD-911, P-03 limited by the owner to these four; NOT-025; SPEC-012-R-74, review R12 §4.3)* The model MUST support these **guitar techniques**, distinct from the brass jazz bend (dip) of SPEC-001-R-067:
- **guitar bend**: a note-level attachment on a pitched note, with **amount** (rational number of semitones, > 0 and ≤ 4; default 2, a "full" bend) ~~`[confirm]` (Q-31)~~ *(OD-912, Q-31: confirmed)*, **pre-bend** flag (the string is bent before the note sounds; default false) and **release** flag (the bend returns to the written pitch within the note; default false). *(OD-912, Q-31.)* A release always happens within the note and has no position of its own; a bend released on the next note is stored as a second bend on that note with pre-bend and release set;
- **hammer-on** and **pull-off**: note-anchored spanners (SPEC-001-R-083) from one pitched note to a later pitched note on the same staff (normally the next note), with an optional label text override (absent: the derived "H" or "P");
- **tapping**: a note-level attachment on a pitched note (the derived label "T"), with no further properties.
Each has the common properties of SPEC-001-R-064, including a playback override block whose parameters the playback specification defines (SPEC-06x). All four are ordinary document data: saved by SPEC-010 as part of the model, created, changed and deleted only by undoable transactions; their stored values are the fields above (no default is stored where absence is the default). Hammer-ons and pull-offs follow the spanner delete and copy policies (SPEC-001-R-161, R-164) like slurs. *Reasoning: the owner's guitar parts need them (NOT-025); MusicXML's `bend`, `hammer-on`, `pull-off` and `tap` (SPEC-012-R-74) then have a place to go. A bend changes one string's pitch and a tap is played on one string, so both are note-level, like fingerings; a hammer-on or pull-off joins two notes, so it is note-anchored, like a glissando.*

### 5.9 Spanners

**SPEC-001-R-083** A **spanner** (object) MUST have: a kind, a **start anchor** and an **end anchor**, a **scope** (note, voice, staff, instrument (several staves), or system), attachments-like common properties (SPEC-001-R-064), and kind-specific properties. Anchors are one of:
- **note anchor** (note ID): slurs, glissandos and other note-to-note lines, ties (ties are a note property, SPEC-001-R-057, not spanners);
- **event anchor** (event ID): slurs on chords, arpeggio across staves, tuplet-like brackets (playback passages excluded);
- **time anchor** (staff or system Position): hairpins, lines, octave lines, pedal, trill lines, voltas, playback passages, linked passages, slash regions.

**SPEC-001-R-084** Time-anchored spanners MUST denote the half-open interval [start, end) of flow time. "Until the end of an event" is expressed with end = event's end position. Note- and event-anchored spanners include both anchored items.

**SPEC-001-R-085** The model MUST support at least these spanner kinds and properties:

| Kind | Anchors | Key properties |
|---|---|---|
| slur | note or event | direction (auto/up/down), style (solid, dashed, dotted), cross-voice and cross-staff allowed; nested slurs allowed (phrase over slurs) |
| hairpin | time (staff, optional voice) | crescendo/diminuendo, niente circle, style (wedge, "cresc." text with dashes, "dim."), optional target dynamic for playback |
| octave line | time (staff) | 8va, 8vb, 15ma, 15mb, 22ma, 22mb; affects display only (SPEC-001-R-086) |
| pedal | time (staff) | sustain, sostenuto, una corda; style (text, lines, mixed); **pedal change** points (positions inside the span where the pedal is released and depressed again) |
| trill line | time (staff, voice) | linked to a trill ornament on the start event (SPEC-001-R-087) |
| glissando / portamento / slide | note → note | line style (straight, wavy), optional text ("gliss."), **playback kind** (continuous, chromatic, white-key, black-key, harp, auto), playback **start** as a fraction 0–0.9 of the first note or as a musical position, speed curve [FB R Glissando] |
| generic line | time (staff or system) | start text, continuation text, end text/hook, line style; used for "rit.", "accel.", "cresc.", "let ring", "palm mute", brackets, "8va" alternatives |
| tempo change | time (system) | SPEC-001-R-098 |
| volta | time (system), bar-aligned | SPEC-001-R-091 |
| slash region | time (staff) | SPEC-001-R-022 |
| playback passage | time (instrument) | SPEC-001-R-136 |
| linked passage | time (staff, voice list); *(0.3, SPEC-141-R-06)* **range semantics only**: passages are owned by their link group (SPEC-001-R-131) and are not in the flow's spanner list | SPEC-001-R-132 |
| ossia | time (staff), bar-aligned | holds its own cells (SPEC-001-R-088) |
| cue | time (staff) | SPEC-001-R-089 |
| bar repeat | time (staff), bar-aligned | group size n ∈ {1, 2, 4}, count label (SPEC-001-R-094) |
| hammer-on, pull-off *(0.5, OD-911, P-03)* | note → note, same staff | label text override (SPEC-001-R-221) |
| two-staff arpeggio | event → event | direction |
| tremolo (two-note across staves) | event → event | strokes (cross-staff only; same-staff uses SPEC-001-R-062) |
| tuplet bracket override | (none: tuplets are containers) | — |

**SPEC-001-R-086** An octave line MUST NOT change stored pitches; written display under the line is shifted by its octave count (derived). *Reasoning: P4/P5; concert pitch stays the single truth.*

**SPEC-001-R-087** A trill line MUST start at the event carrying a trill ornament (or carry its own trill symbol flag) and MAY extend over tied notes and further events.

**SPEC-001-R-088** An **ossia** spanner MUST own cells for the bars it covers (an alternative version of the music, not played by default) [FB K "cue and ossia sizes"]. Its content follows all cell invariants.

**SPEC-001-R-089** A **cue** spanner MUST reference a **source** (player and instrument, staff, voice set) and a time range; the cue's notes are **derived** from the source (never copied), shown at cue size in the target staff, transposed for the target instrument (with clef and octave choices), with a label (derived from the source name, overridable). Cues are never played and never condensed [CR Markings "Cues: not condensed"]. Cue display is normally parts-only (layout scope).

### 5.10 Structure and navigation

**SPEC-001-R-090** Repeat structure MUST be stored as bar properties and flow objects:
- **start repeat** flag at a bar's start;
- **end repeat** at a bar's end, with a **play count** (default 2 = played twice) and a **playback switch** `playRepeat` (default true): when false, playback goes straight on and the printed signs stay [REQ §5; FB AB];
- these are independent of the barline drawing kind.

**SPEC-001-R-091** A **volta** (ending) MUST be a system-level spanner aligned to bar boundaries, with: a list of ending numbers (e.g. [1, 2] for "1.–2."), display text override, open or closed end hook, and a playback switch `play` (default true) [FB Y "Repeat playback section for any … volta"].

**SPEC-001-R-092** **Navigation markers** (object, system position) MUST include: Segno (and variants), Coda (and variants), Fine, To Coda (and "To Coda 2" etc.), each with a **label** used by jumps (e.g. "coda", "coda2", "segno2"), and printed text/glyph (SMuFL names).

**SPEC-001-R-093** A **jump** (object, system position, normally at a bar end) MUST store: kind (D.C., D.S., D.S.S., D.C./D.S. al Fine, al Coda, al Segno, custom), **references to markers by ID**: jump target (Segno or start), **play-until** (Fine or To Coda), **continue-at** (Coda); a **play repeats after the jump** flag (default false, Gould/common practice: repeats are not taken after D.C./D.S. unless indicated); and a playback switch `play` (default true) [FB AB "D.C. and D.S. jumps keep their own 'play repeats' option"]. The printed text is derived from kind and references, overridable.

**SPEC-001-R-094** **Bar repeats** (one-, two- and four-bar repeat signs) MUST be stored as a bar-aligned, staff-scoped, time-anchored spanner of kind `barRepeat` with a **group size** n ∈ {1, 2, 4} and a count-label setting (none, or number every k-th repetition). The spanner's length in bars MUST be a positive multiple of n. The music repeated is the n bars on the same staff immediately before the spanner's start, resolved after any earlier bar repeats (derived); playback of the covered bars is derived from it. Cells of the covered bars on that staff MUST be absent or hold only a voice-1 bar rest (SPEC-001-INV-051). On bar deletion the spanner is clipped to the largest remaining multiple of n, or deleted if none remains. *Changed in review R1: version 0.1 made this a multi-bar event, which contradicted SPEC-001-INV-014 (each voice of a cell sums to its own bar) and the event kinds of SPEC-001-R-048.*

**SPEC-001-R-095** Section starts (SPEC-001-R-031) and flow boundaries are the structural "section breaks"; their layout effects are per layout.

**SPEC-001-R-096** The model MUST provide a derived **playback order**: the sequence of (bar ID, pass number) visited, computed from repeats, voltas, jumps, markers and their playback switches. It is not stored. Invalid structures (see SPEC-001-INV-037) never reach this computation.

### 5.11 Tempo, recorded tempo and swing

#### 5.11.1 Tempo map
**SPEC-001-R-097** A **tempo mark** (object, system position) MUST store: beats per minute (rational, > 0), the **beat unit** (notated value incl. dots, e.g. dotted quarter), optional text ("Allegro", "Medium swing"), display options (text only, metronome only, both, hidden, parenthesised), and an **is-relative** option for marks like "a tempo", "Tempo I" (references an earlier mark by ID, or "previous tempo before the last gradual change"). Metric modulation marks (𝅘𝅥 = 𝅘𝅥.) MUST be representable as a tempo mark with a beat-unit equation.

**SPEC-001-R-098** A **gradual tempo change** (spanner, system) MUST store: direction (rit./rall./accel./allarg., or custom text), target as an absolute BPM, a percentage of the start tempo, or "until the next tempo mark", and a **curve** (linear, ease-in, ease-out, or a power exponent).

**SPEC-001-R-099** Fermatas (articulations) MUST carry playback overrides: hold factor (multiple of the note's duration), or absolute added time in seconds, plus a pause after.

**SPEC-001-R-100** The **effective tempo function** (tempo at every flow time, and the mapping from flow time to seconds following the playback order) MUST be derived, not stored.

#### 5.11.2 Recorded tempo
**SPEC-001-R-101** Each flow MUST support a **recorded tempo track** (object), hidden in print and PDF [FB V]:
- an **enabled** flag (playback follows it when on);
- an ordered list of **takes** (object), each covering a half-open range [start Position, end Position) and holding ordered **tempo points** (object): (Position, BPM as a rational, transition to the next point: step, linear, curve with shape parameter);
- per take: smoothing strength used (informational), input source (key, mouse, MIDI note, sustain pedal; *(0.5, OD-911, P-06; SPEC-013-R-27, review R13 m15 (a))* or `imported`, for a take created by an importer from a file's tempo map), and creation date.

**SPEC-001-R-102** Where the track is enabled and a take covers a time, the take's points define the tempo; elsewhere the printed tempo map applies. Printed tempo marks are never changed by recording [FB W "printed tempo markings are untouched"]. Takes MUST NOT overlap (SPEC-001-INV-039); re-recording bars N–M replaces the parts of existing takes in that range (splitting them) in one transaction [FB V "re-record a selected section without affecting the rest"; FB Q "one Undo removes the whole recording"].

**SPEC-001-R-103** In this version, tempo points apply per written bar (all passes of a repeat); a later version MAY add a pass number to points ("repeat-aware") [FB W]. The point record MUST reserve an optional pass number field.

#### 5.11.3 Swing feels and scopes
**SPEC-001-R-104** The score library MUST store **swing feels** (object). Each feel MUST store: a name, a **subdivision** (8th or 16th), and a **parameter set** whose schema is defined by the playback specification. The model MUST be able to store at least: a fixed ratio; a tempo-dependent ratio (low tempo, ratio at low tempo, high tempo, ratio at high tempo, interpolation); and per-**role** adjustments (drums, horns, rhythm section, other) of onset offsets, lengths and velocities, as needed for Basie-style feels [FB AB, Y]. Built-in feels (Straight, Light, Medium, Heavy, 2:1, 3:1, Basie) are identified by stable built-in IDs; custom feels are user-created and stored in the score ("saved custom feels" [FB Y]). *No numeric values are fixed here: the owner reported the previous values as wrong [OM 17:31; FB R, AB `[confirm]`].*

**SPEC-001-R-105** Swing assignments MUST exist at three scopes [FB AB "Where it applies"]:
1. **score default** feel (one per score; "Straight" means off);
2. **positional changes** (object, system position): from this position on, feel X (per flow), optionally restricted to a set of players;
3. **per-instrument override** (object): for an instrument, feel X, for the whole flow or from a position.

**SPEC-001-R-106** The effective feel at (instrument, time) MUST be resolved by this precedence, highest first: (a) per-instrument override in force; (b) the latest positional change in force that includes the instrument; (c) the score default. `[confirm]` (Q-07: whether a later positional change should win over an earlier instrument override). The model MUST expose the resolved feel **and its source** for the Properties "where does this come from" display (P6).

**SPEC-001-R-107** Text MUST NOT change swing by itself. A positional swing change MAY be **linked** to a visible text item (the **swing marking**); the link is explicit and two-way: the marking's displayed text is generated from the change (style: text only, text plus rhythmic equation in music font, or the user's custom description) and the marking can be hidden. A plain text that says "Swing" without a link has no playback effect [FB Y "a plain 'Swing' text… silently overrode the feel… must never"]. A generated marking MUST be identified as generated so it is never duplicated [FB AB "recognised so it is never duplicated"]. *(Amended in review R1.)* A generated marking is linked to one **swing source**: either the score default feel as it applies at the start of one flow, or one positional swing change. This makes the automatic marking for a score whose whole default feel is swung representable [REQ Automatic swing marking "when swing is enabled"; FB AB "just above the first tempo marking (or at the start)"]; version 0.1 allowed links to positional changes only.

**SPEC-001-R-214** *(added in review R1)* The Score MUST store the **automatic swing marking setting**: enabled (on or off; the default is `[confirm]`, Q-23), style (text only; text plus rhythmic equation in the music font; the user's custom description text), and placement rule (just above the first tempo mark of the flow, else at the flow start) [REQ Automatic swing marking; FB AB]. When enabled, the editing layer creates, updates and removes the generated markings so that SPEC-001-INV-041 holds; when disabled, generated markings are removed in the same transaction. Swing playback never depends on whether a marking exists (SPEC-001-R-107).

### 5.12 Key signatures

**SPEC-001-R-108** A **key signature** (object) MUST store either:
- a **standard key**: number of fifths (−7 … +7, and beyond for theoretical keys, −15 … +15) and an optional mode (major, minor, dorian, … , or none); or
- a **custom key**: an ordered list of (letter, alteration, optional octave for display) for non-standard and microtonal signatures; or
- **open/atonal**: no key signature (C major display, but semantically "none").

**SPEC-001-R-109** Each flow MUST have a **global key map** (concert pitch) with key changes at bar starts (MUST) and MAY allow mid-bar key changes at event positions (SHOULD be supported by layout). Cancellation naturals at a change are derived, with a style option and a per-change override (show/hide cancellation).

**SPEC-001-R-110** A staff timeline MAY carry **local key** changes (e.g. a part in a different key in polytonal music, or "no key" for one instrument), which replace the global key for that staff from that position until the next local or global change, as a per-change option `[confirm]`.

**SPEC-001-R-111** The **written key** of a transposing instrument MUST be derived: concert key transposed by the instrument's spelled interval, then **enharmonically simplified** by the layout's policy (default: prefer the spelling with fewer accidentals, never more than 7, choose flats at a tie for B♭ and E♭ instruments) `[confirm]` (Q-14). A per-instrument-per-key-change **written-key override** MAY be stored (e.g. force D♭ rather than C♯). Notes then derive written spellings consistent with the written key unless they have their own override.

### 5.13 Layouts

#### 5.13.1 Layout kinds
**SPEC-001-R-112** The Score MUST have exactly one **full-score layout**, one **part layout** per player (created automatically when a player is added, removed with the player), and any number of **custom layouts** (object). Each layout MUST store:
- name; kind (full score, part, custom); an ordered list of **players shown** (a part: one player; a combined part "Trumpets 1–2": two players [CR "A combined part… is a layout with two players and condensing on"]; full score: all players, order overridable);
- **concert pitch** flag (default: false for parts; per layout for the score);
- **flows shown** (default all) and per flow "start on new page" option;
- **page setup**: page size (width × height in mm, plus a named class such as Letter, Tabloid/11×17, 9×12, A4, A3, B4), orientation, margins (odd and even pages), staff size, two-sided flag [FB A, X];
- **style overrides** (§5.15.6): the layout's own values for any style setting;
- multi-bar rests on/off (and their style), bar-number settings, instrument-name settings (long names first system, short names later);
- breaks, locks and spacers (§5.13.4); element overrides (§5.13.6); staff overrides (§5.13.5); frames and page furniture (§5.13.8); condensing settings and changes (§5.14);
- **system-item staves**: the players above which system attachments (tempo, rehearsal marks, system text) are shown (e.g. "above the saxes" and "above the trumpets" [FB X]); default: top of the score.

**SPEC-001-R-113** Layouts MUST NOT own events, notes, or musical attachments; they MAY own **layout-only text** (frame text, page text). Music-attached text that should appear in only some layouts uses the attachment's layout scope (SPEC-001-R-064).

#### 5.13.2 Linked behaviour
**SPEC-001-R-114** Edits to music in any layout MUST change the shared music (P1). Edits that are layout-specific (positions, breaks, visibility in this layout, staff spacing) MUST be stored in that layout only. Commands MUST state which kind they are (editing spec).

#### 5.13.3 Default and per-layout properties
**SPEC-001-R-115** Each presentation property MUST resolve, highest first: (1) the element override in this layout (§5.13.6); (2) the value stored on the element itself where §5 gives the element that property (e.g. attachment placement SPEC-001-R-064, stem direction and beam mode SPEC-001-R-048 and SPEC-001-R-051, rest position SPEC-001-R-049), where `auto` or absence means "not set"; (3) the layout style override; (4) engraving rules (SPEC-001-R-145), most specific scope first; (5) the score style; (6) the built-in default. The model MUST expose the winning level for every resolved property (P6; APP-143 "where a value comes from"). *(Amended in review R1: version 0.1 omitted level 2, so the same property stored on the element and in a layout override had no defined order. The relative order of levels 3 and 4 is the author's~~ and is `[confirm]`, Q-21~~.)* *(0.5, OD-911, S-01; review R18 M1, SPEC-030-R-51.)* Q-21 is settled with this order unchanged: the layout style override (3) ranks above engraving rules (4).

#### 5.13.4 Breaks, locks and spacers
**SPEC-001-R-116** Each layout MUST store **breaks** (object): kind (system break, page break, frame break, "no break" (keep with next)), anchored to a **bar ID** (break *after* that bar), and an **origin** (`user`, `page-turn-tool`, `apply-part-layout`; *(0.5, OD-911, P-01; SPEC-012-R-97)* `import`, a break read from an imported file's layout, so that imported breaks can be told apart from the user's own and removed together) [FB Q "Remove Jubelle's turns"; FB T "Page-turn break placed by the tool: keep as my own break, remove"]. Converting a tool *(0.5: or imported)* break to a user break changes only its origin. *(0.5, OD-911, S-14; SPEC-035 C-035-04, SPEC-034-R-55; wording only.)* A **frame break** ends the system after its bar, exactly as a system break does (a forced system boundary, SPEC-034-R-55), and has no page effect of its own (SPEC-035). It is independent of frames: a frame placed before a bar (SPEC-001-R-124) needs no frame break, because the frame itself already forces a system boundary before any bar other than its flow's first (SPEC-034-R-55, SPEC-035-R-70).

**SPEC-001-R-117** Each layout MUST store **system locks** (bars to be kept on one system: start bar ID, end bar ID), **keep-together** ranges, and **bars-per-system** settings over ranges, plus per-bar **width factors** ("Stretch") [FB Z "system locks, per-bar widths"]. *(0.5, OD-911, S-08 to S-10; SPEC-034-R-55, R-24, review R22 m10.)* Their fields:
- a **bars-per-system range** (object; S-08) MUST hold: start bar ID, end bar ID (inclusive, same flow, start not after end), **min** and **max** (integers 0–64, 0 meaning "no limit" on that side, min ≤ max when both are > 0; the range of `breaking.barsPerSystemMin`/`…Max`, SPEC-034 Appendix A) ~~`[confirm]` (Q-27)~~ *(OD-912, Q-27: confirmed)*. The command "Measures per system N" stores a range with min = max = N over the selection. Ranges of one layout MUST NOT overlap (SPEC-001-INV-052), because SPEC-034-R-55 takes a system's limits from "the" stored range containing its first unit. *(OD-912, Q-27.)* A command that stores a range over existing ones MUST, in the same transaction, clip the older ranges to their bars outside the new range (deleting any with no bars left): the newest instruction wins. ~~Whether an older range that encloses the new one on both sides keeps both outer parts (as two ranges with its values) is `[confirm]` (§12);~~ *(OD-913, Q-27 follow-up.)* An older range that encloses the new one on both sides is split into two ranges, one on each side of the new range, each keeping the older range's values (as re-recorded tempo takes are split, SPEC-001-R-102);
- a **keep-together range** (object; S-09) MUST hold: start bar ID, end bar ID (inclusive, same flow, start not after end), meaning **no system break inside** the range (SPEC-034-R-55; SPEC-035-R-83 also honours it at page level, without further data);
- a **width factor** (object; S-10) MUST hold: bar ID and the factor as an **exact ratio in thousandths**, an integer from 100 to 10 000 (0.1× to 10×); at most one per (layout, bar); absence means 1000 (1×), and "Reset" removes the record (SPEC-001-R-122). *(OD-913, R25 m5.)* A width factor of exactly 1000 is never stored: setting a bar's factor to 1000 removes the record, so absence and a stored 1000 cannot both occur.
All three are layout data (SPEC-001-R-114): no default record exists (absence means "no instruction"); saved by SPEC-010 as part of the model; created, changed and removed only by undoable transactions; copied by Apply Part Layout (SPEC-001-R-148).

**SPEC-001-R-118** Each layout MUST store **staff spacers** (object): (bar ID, staff, kind: above/below/fixed, distance in staff spaces).

**SPEC-001-R-119** Breaks, locks and spacers *(0.5, OD-911, S-08 to S-10, P-04, S-11: and bars-per-system ranges, keep-together ranges, width factors, staff visibility ranges and system visibility overrides, SPEC-001-R-117, R-120)* are anchored to bar IDs (not numbers), so they follow inserted and deleted bars (SPEC-001-R-161). *(0.5)* On bar deletion and bar moves, bars-per-system, keep-together and staff visibility ranges behave like system locks (`clip`, SPEC-001-R-161; SPEC-001-R-212 (c)); a width factor or system visibility override whose bar is deleted is deleted with it (`cascade`), and is not moved by SPEC-001-R-162 item 3. *(OD-912, Q-27; review R25 M1.)* If a bar move would make two bars-per-system ranges of one layout overlap, the range whose start comes earlier in the new bar order MUST keep its bars, and the other MUST be clipped, in the same transaction, to start at the first bar after the earlier range's end (deleted if no bars remain), so that SPEC-001-INV-052 keeps holding.

#### 5.13.5 Staff overrides
**SPEC-001-R-120** Each layout MAY override per staff: visibility (hidden always / hide when empty / always shown), size factor, line count display, name text, bracket/brace membership, and distance to the next staff. *(0.5, OD-911, P-04 with S-11; SPEC-012-R-97, SPEC-035 §10.3 P-035-01.)* Two bar-anchored records, designed together, MAY refine a staff's visibility in a layout:
- a **staff visibility range** (object; P-04): staff ID, start bar ID, end bar ID (inclusive, same flow, start not after end), meaning "this staff is hidden in these bars" (e.g. MusicXML `staff-details/@print-object="no"` over a range);
- a **system visibility override** (object; S-11): staff ID, bar ID and a value `shown` or `hidden`, meaning "show (or hide) this staff in the system that contains this bar", so that one system can differ from the hide-empty rule without changing the staff's setting for the whole layout; at most one per (layout, staff, bar).
The effective visibility of a staff in a system MUST resolve, highest first: (1) a system visibility override in that system; (2) a staff visibility range covering the system's bars; (3) the per-staff visibility above; (4) the layout's hide-empty style setting (SPEC-035-R-51). *Reasoning: the narrowest instruction wins, as in SPEC-001-R-115; a per-system override is the user's explicit choice for one system, a range is narrower than a whole-layout setting.* ~~The order of (1) and (2), how a range that covers only part of a system is shown, and which of several system overrides of one staff in one system wins, are `[confirm]` (Q-28, for SPEC-035).~~ *(OD-912, Q-28.)* The order above is confirmed: a system visibility override ranks above a staff visibility range. A staff visibility range hides the staff only in systems lying **wholly** inside the range; in a system it covers only partly, it does not apply (levels 3 and 4 decide). Of several system visibility overrides of one staff in one system, the one anchored to the **latest bar** wins. Apply Part Layout (SPEC-001-R-148) does not copy these records. Both records are layout data (SPEC-001-R-114): none exists by default; saved by SPEC-010 as part of the model; created and removed only by undoable transactions; deleted with their staff (`cascade`); anchoring per SPEC-001-R-119.

#### 5.13.6 Element overrides
**SPEC-001-R-121** Each layout MUST store **element overrides** keyed by element ID: position offset (in staff spaces, relative to the computed position), "keep my position" lock [FB W "a 'keep my position' lock that survives layout resets"], automatic placement on/off [FB AA "Manual overrides always win"], visibility in this layout, placement above/below, shape overrides for curves (slur/tie control-point offsets), beam slope overrides, stem length override, and text alignment (left/centre/right). Overrides referring to deleted elements are removed in the same transaction (SPEC-001-R-161).

**SPEC-001-R-122** A "reset to default" MUST be expressible as removal of the override record (no "default" value stored).

**SPEC-001-R-213** *(added in review R1)* Element overrides (SPEC-001-R-121) MUST also be able to target **derived items** that have no stored object of their own, because users drag, hide and lock them like any other item [ENG-010; ENG-052; CR Labels "placed like any text"]. A derived item is addressed by a **derived key** = (ID of the stored object it is derived from, role, ordinal). Roles form a closed list defined by the layout specification (SPEC-03x); examples: the bar number shown at bar B; the multi-bar rest starting at bar B and its count; the instrument-change label of instrument-change record C; the courtesy clef or key after the break following bar B on staff S; the beam group starting at event E (beam slope); the bracket and number of tuplet T; the label of cue spanner C; the condensing player label of group G at the phrase starting at Position P; the "To X" warning of record C. An override whose derived key no longer resolves (the item is not derived at the moment, e.g. after an edit) MUST be kept **dormant** and ignored until the key resolves again; it MUST NOT be applied to a different item. It is deleted with its source object (`cascade`, SPEC-001-R-161). *Reasoning: derived items are recomputed after every edit, so they cannot carry IDs; a key built only from stored identities is stable across edits, save and load. Version 0.1 keyed overrides by element ID only, which left beams, labels, bar numbers and multi-bar rests impossible to adjust (see also Q-16).*

#### 5.13.7 Multi-bar rests and bar numbers
**SPEC-001-R-123** Multi-bar rests MUST be derived per layout; a layout MAY store **multi-bar-rest breaks** (bar IDs where a multi-bar rest must break) in addition to the derived breaks at rehearsal marks, double bars, key/meter/tempo changes [FB S].

#### 5.13.8 Frames, title pages and page furniture
**SPEC-001-R-124** Each layout MUST store **frames** (object): kind (text frame, title frame, horizontal spacer frame, image frame), placement (before a bar ID, before a flow start, or after the last bar), height/width (*(0.5, OD-911, S-12; SPEC-035 §10.3 P-035-02)* the height MAY be `auto`: the frame is as tall as its content, computed by the page layout (SPEC-035, SPEC-081), so that title frames need not be sized by hand; ~~which value a newly created frame gets is the creating command's `[confirm]` (Q-32)~~ *(OD-912, Q-32)* new title frames and text frames are created with `auto` height, image frames and horizontal spacer frames with a fixed size; saved by SPEC-010 with the frame; changed only by undoable transactions), and owned **frame items**: rich text with field tokens, images (reference to an image asset embedded in the document), each with alignment and offsets [FB Z Title-page alignment]. The full score and each part have **separate** title-page frames [FB Z "a part's title page is separate from the score's"]. *(0.5, S-14, wording only.)* A frame placed before a bar other than its flow's first forces a system boundary there (SPEC-034-R-55, SPEC-035-R-70); it needs no stored frame break (SPEC-001-R-116).

**SPEC-001-R-125** Headers, footers and page numbers MUST be stored as per-layout **page templates** (first page, odd pages, even pages) of rich text with tokens.

### 5.14 Condensing data

**SPEC-001-R-126** Each layout MUST store **condensing settings** (object): enabled (default **off** for the full score [CR Options]; always off for single-player parts and not offered there), families included (default woodwind and brass), max chord span (default octave), allow crossing (default no), phrase rest threshold (default "1 beat in all players or 1 bar in one"), minimum phrase length (default 1 bar), unison label ("a2/a3" or "unis."), solo labels ("1./2." or "Solo"), rests for the silent player (shown in two-voice texture, hidden in solo texture), horn pairing (1+3/2+4 or 1+2/3+4), staff label style ("Trumpet 1.2", "Trumpets 1.2", stacked numbers; owner preference "Tpt. 1.2" style [CR]), condense when the system is tacet (yes), and the transposition-mixing option for concert layouts (off) [CR Groups].

**SPEC-001-R-127** Each layout MUST store **condensing groups**: derived default groups (not stored) unless the user customises; custom groups (object) are ordered lists of 2–4 player IDs (validated: same instrument type, transposition, staff type, unless the option permits).

**SPEC-001-R-128** Each layout MUST store **condensing changes** (object): (Position anchor, group ID or player set, action: `separate-from-here`, `condense-here`, `reset-to-automatic`), and an optional end Position (if absent, the change lasts until the next change or a phrase boundary as the condensing spec defines). Changes are anchored to Positions (bar ID + offset), never bar numbers [CR "Manual changes are anchored to musical time"]. *(Amended in review R1.)* A condensing change MAY also carry a sparse **option-override block**: values for any option of SPEC-001-R-126 except `enabled`, applying to the change's group from the change until the next change [CR Options "per layout, overridable per change"; CND-044]. Version 0.1 had no place for these overrides.

**SPEC-001-R-129** The "View › Show condensing" toggle is **application view state**, not document data [CR].

**SPEC-001-R-130** The condensed presentation (which staves are shared, textures, labels) MUST NOT be stored in the document (SPEC-001-INV-046).

### 5.15 Jubelle-specific data

#### 5.15.1 Linked passages
**SPEC-001-R-131** A flow MUST store **linked-passage groups** (object). A group MUST have:
- a **leader** passage and one or more **follower** passages. A passage (object) is (staff, ~~voice set~~ **ordered voice list**, start Position, end Position) on one instrument *(0.3, SPEC-141-R-04, R-05: ordered, so that leader and follower voices correspond by list index)*;
- **sync categories** per group, overridable per follower: note positions and rhythms; note durations; articulations; dynamics and expression markings; slurs, ties and other markings [REQ Linked passages]; plus "all" as shorthand; *(0.3, SPEC-141-R-05)* a follower's categories MAY be `inherit` (use the group's set, the default);
- per follower: a **pitch relation** (`independent` pitches, `transpose by spelled interval`, ~~or~~ `diatonic shift by n steps in key`, *(0.3, SPEC-141-R-11)* or `transpose by written interval`, which keeps the written interval when an instrument's transposition changes), the default being `independent` (only rhythm and markings follow) [REQ example "preserving their individual pitches and octave differences"]; *(0.5, OD-911, P-11; review R16 A-02; wording only)* `independent` is the stored name (SPEC-010's schema, SPEC-901-R-163, SPEC-021); the interface calls it "own pitches" (SPEC-141-R-11's "own"). This closes Q-26;
- a **correspondence map**: for each leader event ID, the follower event ID(s) that correspond (maintained by editing operations);
- per follower, a set of **own-edit marks**: element IDs (events, notes, attachments) that the user has edited by hand in the follower, which propagation MUST NOT overwrite until re-synced [REQ "Changes … should not unexpectedly overwrite independent musical differences"; FB Y "'your own' notes marked with a small dot"]; *(0.3, SPEC-141-R-13)* each mark carries the set of **protected categories** for that element;
- *(0.3, SPEC-141-R-05, R-36; SPEC-021 C-21-03)* per follower, a set of **guessed notes**: IDs of follower notes whose pitch the program supplied and that are shown "please check" until the user confirms or edits them;
- *(0.3, SPEC-141-R-03, R-56)* per group, an optional **restored-from** group ID: the ID of the group that a Cut removed and that this group restores on paste;
- ~~per follower: **linked** or **unlinked** state (unlinking one follower keeps the others [REQ]).~~ *(0.3, SPEC-141-R-07)* No linked/unlinked state is stored: unlinking a follower removes its follower object (the link record) from the group, keeping its music and the other followers [REQ]; per follower, an optional **paused** flag (default false) is stored only if the owner adopts SPEC-141's optional "Pause following" (Q-141-04).

*(0.3)* The exact fields, their on-delete and copy policies (SPEC-141-R-08) and the invariants SPEC-141-INV-01 to INV-07 that refine SPEC-001-INV-047 are specified in SPEC-141 §6.

**SPEC-001-R-132** Passage ranges are time-anchored (SPEC-001-R-038) and follow bar insertion and deletion (SPEC-001-R-161). Passages of one group MUST have equal durations at creation; after bars are inserted inside one passage only, the editing spec defines whether the others grow (Q-05).

**SPEC-001-R-133** Whether edits in a **follower** propagate back to the leader and other followers is `[owner]` (Q-05). The model stores leader/follower roles so either behaviour is implementable.

#### 5.15.2 Articulation-playback levels
**SPEC-001-R-134** Articulation playback settings MUST exist at four levels with this precedence, highest first: **element** (a playback override block on the articulation, jazz articulation, ornament, glissando instance) → **passage** (playback passages, SPEC-001-R-136) → **instrument** → **score** → built-in default [FB Z APO "passage → instrument → whole score → built-in"; FB C "four levels"].

**SPEC-001-R-135** A **playback override block** MUST be a sparse map from parameter ID to value; parameters are per articulation kind: length (% of written note) for staccato, staccatissimo, tenuto, marcato, accent; loudness (dB or velocity delta) for accent, marcato; start/range/length/curve for falls, doits, scoops, plops, lifts, smears, bends; speed/width/start for the jazz turn; start/speed for glissandos [FB Z, AB]. Absent parameters inherit from the next level.

**SPEC-001-R-136** A **playback passage** (spanner kind) MUST be scoped to one instrument, cover [start, end), never print, and carry a playback override block per articulation kind. One passage per instrument per creation command ("one per instrument in the selection" [FB Z]). Overlapping passages on one instrument: the **later-starting** passage wins per articulation `[confirm]` [FB Z].

**SPEC-001-R-137** The model MUST expose, for any (element, parameter), the resolved value and its **source level** (element, passage ID, instrument, score, built-in) [FB AD "value / default / Use default"].

**SPEC-001-R-138** Playback settings at any level MUST NOT change notation data (P5).

**SPEC-001-R-139** The playback settings MUST store the **dynamic level table** (dB relative to mf per dynamic, per instrument family), with per-instrument trims [FB C "Dynamics ppp–fff by decibels and instrument family"].

#### 5.15.3 Repeat playback switches
**SPEC-001-R-140** Repeat playback switches are stored on the structure objects themselves (SPEC-001-R-090, SPEC-001-R-091, SPEC-001-R-093). The "Repeats" overview (all repeated sections with checkboxes, Play all, Play none [FB AB]) is a derived list over them.

#### 5.15.4 Timeline custom markers
**SPEC-001-R-141** A flow MUST store **timeline markers** (object): name, Position, optional colour, optional comment, creation date. They MUST never print or export as notation [REQ Custom timeline markers]. They MUST be visually distinguishable from rehearsal marks (a view concern; the data marks them as `custom`). Rehearsal-mark markers are derived from rehearsal marks and are not stored as timeline markers.

#### 5.15.5 Proofread "intentional" marks
**SPEC-001-R-142** The Score MUST store **proofread dismissals** (object): check ID (stable identifier of the check, e.g. `range.professional`), check version, the IDs of the elements the finding was about, an optional Position, the kind (`intentional` or `dismissed` [FB W "Dismiss; Mark as intentional, which is saved with the score"]), and a **content fingerprint** of the relevant data at the time. A dismissal whose fingerprint no longer matches becomes **stale** and the finding is shown again `[confirm]` (Q-08). Dismissals referring to deleted elements are removed (SPEC-001-R-161).

#### 5.15.6 Style, engraving rules and presets
**SPEC-001-R-143** The Score MUST store a **style**: a typed settings dictionary (setting ID → value) covering page, spacing, text styles, music font and text fonts, chord-symbol convention, accidental rules, beaming defaults, multi-bar rests, bar numbers, instrument names, magnetic-layout switches and the collision-avoidance switch [FB AA], courtesy-accidental preset and on/off [REQ; FB F]. Only values that differ from the built-in defaults MUST be required to be stored (file spec may store all).

**SPEC-001-R-144** The music font MUST be a style setting identified by font family name; missing fonts MUST be reported and the setting MUST NOT be silently replaced in the stored document [FB X "never silently replaced in the saved score"]. *(0.5)* What a missing font was is told from its last-resolved record (SPEC-001-R-219).

**SPEC-001-R-219** *(added in 0.5, OD-911, P-09; SPEC-031-R-116, review R15 F-13; SPEC-002-R-185)* The Score MUST store the **last-resolved font records** of SPEC-031-R-116: one record per font reference (SPEC-031-R-08) that the document uses, holding its roles (SPEC-031-R-10) and the other fields SPEC-031-R-116 lists (that specification owns the record's content). Default: none (a document that has never been saved has no records). They are **save stamps** (SPEC-001-R-007): set only by a save, as SPEC-010-R-25's `stamp(S, w)` and SPEC-020-R-115 define, **outside the undo history** (no undo step, no dirtying, never reverted by undo, redo or a history jump), refreshed at each save for the references the document then uses, except that the record of a reference that is **missing** at save time is kept unchanged (SPEC-031-R-116). They are saved by SPEC-010 with the document, are excluded from the equality of undo and redo results like the other save stamps (SPEC-001-R-007, R-172) and from the canonical comparison form (SPEC-002-R-185), and MUST NOT be changed by any edit or used to choose a face (SPEC-031-R-117). *Note:* they reveal which versions of the fonts the score uses were installed on the computer that saved it (R15 F-13); only fonts the score uses are recorded.

**SPEC-001-R-145** The Score MUST store **engraving rules** (object): an ordered list, each with: **scope** (whole score, a player group/family, an instrument type, or one instrument), **target element kind** (dynamics, slurs, ties, articulations, beams, hairpins, text kinds…), **property** (placement, minimum distance, shape limits, beam behaviour, spacing addition), **value**, and **enabled** flag [FB AA "Engraving rules"]. Precedence among rules: narrower scope wins over wider; at equal scope, later in the list wins. *(0.5, OD-911, S-02; SPEC-030 P-030-01, SPEC-030-R-51.)* A rule MAY also carry a **layout scope**: `all` (the default), `score-only` (full score only), `parts-only`, or an explicit set of layout IDs, with the same values as an attachment's layout scope (SPEC-001-R-064). A rule applies in a layout only if the layout is within its layout scope; otherwise it takes no part in that layout's resolution (SPEC-001-R-115 level 4). Saved by SPEC-010 with the rule; changed only by undoable transactions. When a listed layout is deleted, its ID is removed from the set (`nullify`). ~~Whether a narrower layout scope also counts as a narrower scope in the precedence above, and what a rule whose explicit set becomes empty does, are `[confirm]` (Q-29, for SPEC-030/SPEC-038).~~ *(OD-912, Q-29.)* The layout scope only filters where a rule applies; it takes no part in the precedence above. A rule whose explicit layout set becomes empty is kept and shown as applying to no layout.

**SPEC-001-R-146** **Engraving presets** (Standard, Jazz big band, Choral, Orchestral, and user presets) are libraries outside the score (SPEC-09x). Applying a preset MUST copy its rules and style values into the score and record ~~the preset's name and version as provenance (object `appliedPreset`)~~ *(0.5, OD-911, S-03; SPEC-030 P-030-02, SPEC-030-R-81, ARCH §5.5)* provenance as an **applied-style record** (object), which generalises v0.4's `appliedPreset` to presets, house styles and style files: **kind** (`engraving-preset`, `house-style`, `style-file`), **name** (text), **ID** (the library item's identifier, as text), **version** (text) and **date** applied (ISO 8601) [REQ "Save and reuse engraving presets"]. The Score stores an ordered list of these records, oldest first; default: empty. Applying a preset, house style or style file appends one record in the same transaction that copies the values (SPEC-030-R-81), so it is undoable with it; records are saved by SPEC-010 with the score and changed by no other command. The "where does this value come from?" display (SPEC-001-R-115) ~~MAY name~~ *(OD-912, Q-30)* names the newest record (e.g. "Score style (from Big band house style v3)"); no value is attributed to a particular older record. ~~Whether old records are ever pruned, and whether a value is attributed to a particular record, are `[confirm]` (Q-30, for SPEC-030).~~ Records are never pruned.

#### 5.15.7 Page-turn breaks
**SPEC-001-R-147** Page-turn suggestions are derived (SPEC-03x). Applied turns are **breaks** with origin `page-turn-tool` (SPEC-001-R-116). The model MUST allow removing all breaks of that origin in one transaction, and MUST keep user breaks untouched.

#### 5.15.8 Part layouts (Apply Part Layout)
**SPEC-001-R-148** Apply Part Layout is a composite operation (§8.3) that **replaces** the destination layouts' breaks, locks, keep-togethers, bars-per-system, width factors, spacers (where staff counts match) and page and spacing style values with the source's, as one transaction; it MUST NOT touch music, element overrides or section starts [FB Z, AB]. Copied breaks record origin `apply-part-layout`.

#### 5.15.9 Big Band Harmony output
**SPEC-001-R-149** Generated music MUST be ordinary events and notes (fully editable) [BBH §1 "apply as ordinary, editable notes"]. Each Big Band Harmony application MUST create a **generation record** (object) in the flow: technique and options chosen, the melody passage (staff, range), the target staves and ranges, chord-symbol sources used, the engine's rule-set version, creation date, and the report summary. Generated events MUST carry a **generation tag** (the record ID) so that "regenerate one passage without changing the rest" can find them [BBH §1]. A tag is removed from an element when the user edits it by hand (it becomes "own" material) `[confirm]`.

**SPEC-001-R-150** The up-to-four comparison versions [BBH §1] are **preview state** and MUST NOT be stored in the document unless the owner decides otherwise `[owner]` (Q-04).

**SPEC-001-R-151** Chord symbols written by Big Band Harmony (on piano, else guitar, else top staff [BBH §1]) are ordinary chord symbols with the generation tag.

#### 5.15.10 Playback setup and drum stem export
**SPEC-001-R-152** The Score MUST store a **playback setup** (object) per instrument: sound source assignment (built-in sound ID, SoundFont preset, or plug-in instance), an **opaque plug-in state blob** with the plug-in's identifier and version (VST3 presets "saved with the score" [FB D]), mixer channel state (volume, pan, mute, solo, sends), level trim, pitch-bend range for plug-ins [FB R "per-instrument plug-in bend range"], and a key-switch map reference. The model treats blobs as opaque bytes; their meaning is SPEC-06x/07x.

**SPEC-001-R-153** The Score MUST store a **stem-export setup** (object) per percussion instrument: an ordered list of **export groups** (name, list of drum-kit component IDs), where every component is in at most one group or exported individually [REQ §6 "Create, rename, and delete groups… Move components between groups"]. Reusable grouping presets are user-library data (SPEC-09x); the score stores the setup last used `[confirm]` (Q-09).

#### 5.15.11 Courtesy accidentals and chord identification
**SPEC-001-R-154** Courtesy-accidental rules (preset Off/Standard/Thorough and individual rule switches) MUST be style settings (SPEC-001-R-143); the accidentals themselves are derived; per-note overrides are SPEC-001-R-054 accidental display overrides.

---

## 6. Identity and references

### 6.1 IDs
**SPEC-001-R-155** Every object listed as "(object)" in §5, and every event, note, attachment, spanner, bar, cell, voice, item container, player, instrument, staff, flow and layout, MUST have an **ID**: a 64-bit unsigned integer, unique within the document, never 0.

**SPEC-001-R-156** IDs MUST be allocated from a **per-document monotonic counter** stored in the document. An ID MUST never be reused within the document, even after the object is deleted. Undo of a creation MUST NOT roll the counter back; redo MUST recreate the object with **the same ID** (the primitive records it). *Reasoning: deterministic IDs make tests and diffs reproducible; never reusing IDs means a stale reference can never silently point to a different object. 64 bits cannot be exhausted by editing.*

**SPEC-001-R-157** IDs MUST be preserved by save and load (file spec), by undo/redo, and by moving objects (e.g. moving bars, reordering players, moving a note between voices if the command chooses to preserve identity).

**SPEC-001-R-216** *(added in review R1)* The native file format (SPEC-010) MUST store every object's ID and the allocator counter unchanged; IDs MUST NOT be renumbered on save or load. A file format MAY encode IDs compactly (e.g. as deltas) provided loading reproduces exactly the same values. *Reasoning: the recovery journal replays primitives that name IDs against the saved base file (ARCHITECTURE ARCH-R-16, ARCH-R-19), and element overrides, links and dismissals refer to IDs; renumbering would break journal replay and make SPEC-001-R-157 untestable. This settles the first point of Q-11.*

**SPEC-001-R-158** IDs are internal. Text shown to the user MUST NOT contain IDs ("no technical text on screen" [FB Y]).

### 6.2 References
**SPEC-001-R-159** All references between objects MUST be by ID, typed (a reference declares the kind of object it may point to). Ownership (parent → child) is separate from references: each object has exactly one owner, except the Score.

**SPEC-001-R-160** The model MUST maintain a derived **reverse-reference index** (for each object, which objects refer to it) so that deletion policies run in time proportional to the number of referrers.

### 6.3 Deletion policies
**SPEC-001-R-161** Each reference field MUST declare one **on-delete policy**, applied in the same transaction that deletes the target (as additional primitives, so undo restores everything):

| Policy | Meaning | Used by |
|---|---|---|
| `cascade` | delete the referrer | attachments of a deleted host; element overrides; dismissals; spanners whose both ends are deleted; the playback setup and stem-export setup of a deleted instrument; generation records whose generated elements are all deleted; *(0.5)* width factors and system visibility overrides of a deleted bar, and staff visibility ranges and system visibility overrides of a deleted staff (SPEC-001-R-119, R-120) |
| `nullify` | clear the reference | tie target (tie removed); lyric extender end (extender reverts to "none"); chord symbol ↔ fretboard link; generation tag; *(0.5)* a deleted layout's ID in an engraving rule's layout scope (SPEC-001-R-145); *(OD-913)* a deleted layout's ID in an attachment's layout scope (SPEC-001-R-064) |
| `retarget-nearest` | move the anchor to the nearest surviving equivalent | spanner end note/event (to the nearest event in the same voice within the original span; if none, `cascade`); time anchors in deleted bars (see below) |
| `clip` | shrink a range | time-anchored ranges partly in deleted bars: linked passages, playback passages, voltas, slash regions, ossias, cues, condensing changes with ranges, recorded-tempo takes, system locks; *(0.5)* bars-per-system ranges, keep-together ranges, staff visibility ranges (SPEC-001-R-119) |
| `forbid` | the deletion is refused (error `E-REFERENCED`) unless the command first removes the referrers | a **navigation marker referenced by a jump** (the command must delete or retarget the jump in the same transaction); a **drum-kit component used by notes** (the command must remap or delete those notes); a **swing feel or text style in use** |

*(0.3)* The policies of the linked-passage reference fields are those of SPEC-141-R-08.

**SPEC-001-R-162** When bars are deleted:
1. cells of those bars and every staff- or system-position attachment hosted in them are deleted (`cascade`), including rehearsal marks, **except state-carrying objects**, which follow SPEC-001-R-211 *(amended in review R1: version 0.1 also deleted tempo marks here, which silently changed the tempo of the music after the cut)*;
2. time-anchored ranges are clipped; a range lying wholly inside the deleted bars is deleted;
3. **point anchors that are not musical content** (timeline markers, condensing changes without range, breaks) MUST be moved to the start of the first bar after the deleted range (or to the end of the flow if none), unless an anchor of the same kind already exists there, in which case the moved one is deleted `[confirm]` (Q-10). *Reasoning: such anchors express "from here on" intent; keeping them at the join preserves the state of the music after the cut.*
4. structure objects in the deleted bars (repeats, voltas, markers, jumps) are deleted, and any jump that referred to a deleted marker MUST be deleted or retargeted by the command in the same transaction, so that SPEC-001-INV-037 holds;
5. *(added in review R1)* ties whose source or target note is deleted are removed (`nullify`), and ties that cross the cut are removed or converted to the tie-from-elsewhere flag as SPEC-02x defines, so that SPEC-001-INV-027 holds.

**SPEC-001-R-163** Moving bars (reordering) MUST preserve bar IDs, so everything anchored to the moved bars moves with them. Spanners whose start would end up after their end MUST be clipped or deleted by the same transaction (SPEC-001-INV-030). State, ties and structure follow SPEC-001-R-212.

**SPEC-001-R-210** *(added in review R1)* **Flow-start objects.** The invariants require these objects at the start of each flow: the first global meter (SPEC-001-INV-011), the first global key (SPEC-001-INV-011), the first tempo mark (SPEC-001-INV-038) and each player's first instrument-change entry (SPEC-001-INV-006). When bars are inserted before the first bar of a flow, the same transaction MUST move these objects to offset 0 of the new first bar, or create equivalents there, so that the invariants hold. By default they are moved, so the inserted bars take the flow's initial meter, key, tempo and instruments; the command MAY add explicit changes at the old first bar to keep the old state there (SPEC-02x). Whether the old first bar keeps its pickup properties is decided by the editing command. When the first bar(s) of a flow are deleted, SPEC-001-R-211 carries these objects to the new first bar. *Reasoning: version 0.1 stated that inserting bars changes no other object, which is false at the flow start and would make "insert bars at bar 1" (SPEC-001-R-192) fail validation.*

**SPEC-001-R-211** *(added in review R1)* **State-carrying objects in deleted bars.** Global and local meter changes, global and local key changes, clef changes, tempo marks, positional swing changes, instrument changes and capo changes each set a state "from here on". When bars containing them are deleted, then for each kind and scope (flow, staff or player) the **last** such object inside the deleted range MUST be moved to offset 0 (grace slot 0) of the first surviving bar after the range, unless that bar already has an object of the same kind and scope at that position, in which case the moved one is deleted. If no bar survives after the range, they are deleted. A moved relative tempo mark whose reference was deleted becomes absolute at the tempo that was in force. So the music after a cut keeps the meter, key, clef, tempo, swing and instrument it had before the cut, and SPEC-001-INV-006, INV-010 and INV-011 keep holding. `[confirm]` (Q-22). *Reasoning: the same "from here on" argument as SPEC-001-R-162 item 3; without this rule, deleting a bar that holds a meter change would leave the following bars with the wrong nominal duration, and the transaction would be rejected.*

**SPEC-001-R-212** *(added in review R1)* **Moving bars.** A move of a range of bars MUST, in the same transaction: (a) keep the meter, key, clef, tempo, swing and instrument state in force at every bar unchanged (both in the moved bars and in the bars after the old and new joins), by creating, moving or deleting state-carrying objects as needed, the editing specification choosing the minimal set; (b) remove ties, or convert them to the tie-from-elsewhere flag, wherever source and target are no longer adjacent (SPEC-001-INV-027); (c) treat time-anchored ranges by bar order after the move: a range contains the bars between its start and end bars in the new order, ranges whose start would follow their end are clipped or deleted, and linked passages and playback passages lying wholly inside the moved bars move with them [REQ Linked "measures being inserted, deleted, or rearranged"]; (d) leave a repeat structure that satisfies SPEC-001-INV-035 to INV-037, or fail with `E-INVARIANT`. `[confirm]` (Q-22).

### 6.4 Copy semantics
**SPEC-001-R-164** Copying a selection MUST produce a self-contained **fragment** in which every object receives a fresh ID on paste. References **inside** the fragment MUST be remapped to the new IDs. References to objects **outside** the fragment MUST follow a per-field copy policy:

| Copy policy | Meaning | Examples |
|---|---|---|
| `keep` | refer to the same external object | drum-kit component (when pasting into the same instrument), text style, chord convention, swing feel |
| `rebind` | rebind to the equivalent object at the destination | instrument, staff, voice; drum component by stem-export category and name when pasting into another kit (else the paste reports an unmapped note) |
| `drop` | omit the reference | tie to a note outside the fragment (becomes a tie-from/to-elsewhere flag or is removed by the paste command), linked-passage membership, generation tag (`[confirm]`), proofread dismissals |

**SPEC-001-R-165** Pasting a fragment from another document MUST rebind or copy library objects (drum kits, tunings, styles, conventions) by value with new IDs when no equivalent exists, and MUST never reuse foreign IDs.

**SPEC-001-R-217** *(added in review R1)* A **new document identifier** (SPEC-001-R-006) MUST be generated when a document is created from a template, saved under a new name or duplicated ("Save As", "Duplicate"), or created by import. Because a file copied outside Jubelle Next keeps its identifier, a paste MUST NOT decide "same document" from the identifier alone: a fragment MUST carry the values of the library objects its `keep` references point to, and the destination MUST keep a reference only if the ID resolves to a live object of the declared kind whose value equals the carried value; otherwise it rebinds or copies by value (SPEC-001-R-165). *Reasoning: two documents made from one template would otherwise share an identifier while their per-document ID counters diverge, so a `keep` reference could silently point to a different object.*

### 6.5 Element addressing for selections
**SPEC-001-R-166** A selection (application state) MUST be expressible as: a set of element IDs, or a **range** (flow, start Position, end Position, set of staff IDs, ~~voice filter~~ *(0.4, A-XREF-2; SPEC-023 review R9 m23, SPEC-023 C-15)* filter: allowed voices **and** element categories, SPEC-021-R-020, SPEC-023 §5.5). The model MUST provide enumeration of the elements within a range in time order.

### 6.6 Extensions
**SPEC-001-R-167** Every object MAY carry an **extension store**: an ordered map from namespaced keys to opaque values, preserved unchanged through edits that do not delete the object, and through save/load. It is for forward compatibility (data written by a newer Jubelle Next) and is never interpreted by this version.

---

## 7. Invariants

Every committed revision MUST satisfy every invariant below. Operations that would violate one MUST fail (§8.5). Each invariant is testable by the **full validator** (§8.6).

**Structure and identity**
- **SPEC-001-INV-001** Every ID is unique in the document and non-zero; no ID exceeds the allocator's counter.
- **SPEC-001-INV-002** Every object except the Score has exactly one owner; the ownership graph is a tree.
- **SPEC-001-INV-003** Every non-null reference resolves to a live object of the declared kind.
- **SPEC-001-INV-004** The reverse-reference index equals the index recomputed from scratch.

**Players, instruments, staves**
- **SPEC-001-INV-005** Every instrument has ≥ 1 staff; every staff's line count matches its staff type's allowed range.
- **SPEC-001-INV-006** For every player (not `percussion-multi`) and every flow, the instrument-change list starts at the flow start, is strictly ordered, refers to the player's own instruments, and no non-rest, non-space event exists on a staff of an inactive instrument.
- **SPEC-001-INV-007** A mirror staff has no cells and its source is a non-mirror staff of the same instrument.
- **SPEC-001-INV-008** A flow's players are score players; no cells exist for staves of players not taking part.

**Time**
- **SPEC-001-INV-009** Every stored rational is normalised with positive denominator.
- **SPEC-001-INV-010** Every bar's actual duration is > 0; if `irregular = false`, it equals the nominal duration of the meter in force (unless the meter is "open").
- **SPEC-001-INV-011** The first bar of every flow has a global meter and a global key.
- **SPEC-001-INV-012** Global meter changes and local meter changes are at bar starts (offset 0, grace slot 0); local meters have the same bar duration as the global meter at every bar where they are in force.
- **SPEC-001-INV-013** Every Position refers to a live bar of the same flow as its owner, with 0 ≤ offset ≤ bar duration (offset = duration only where an end-of-bar anchor is permitted) and grace slot ≤ 0 (grace slot < 0 only where a grace position exists at that time in the relevant staff, or for system anchors where any staff has one).

**Voices and events**
- **SPEC-001-INV-014** In every cell, every present voice's items have logical durations summing exactly to the bar's actual duration. (A bar rest counts as the bar's duration.)
- **SPEC-001-INV-015** In every tuplet, the content's durations (each plain duration scaled by inner ratios) sum exactly to `actual × unit`; every tuplet has ≥ 1 item; ratio terms are positive integers.
- **SPEC-001-INV-016** A two-note tremolo container holds exactly two chords with equal notated values.
- **SPEC-001-INV-017** Grace events have no tuplet ancestry of their own outside their group, logical duration 0, and are owned by a grace group attached to an event in the same voice.
- **SPEC-001-INV-018** Every chord has ≥ 1 note; no two pitched notes in one chord have the same spelled pitch; unpitched notes in one chord have distinct (component, variant) pairs.
- **SPEC-001-INV-019** Rests and spaces have no notes; spaces have no attachments (spanner anchors excepted); bar rests are the only event in their voice.
- **SPEC-001-INV-020** Pitched notes appear only on standard or tablature staves (or mirror sources); unpitched notes only on percussion staves of instruments with a drum kit, referencing a component of that kit; slash notes on any staff.
- **SPEC-001-INV-021** An event's staff shift targets an existing staff of the same instrument.
- **SPEC-001-INV-022** Voice numbers are 1–8.

**Pitch and spelling**
- **SPEC-001-INV-023** A written spelling override has the same semitone pitch as concert pitch transposed by the instrument's transposition.
- **SPEC-001-INV-024** A note with a string assignment has a derived fret in [0, fret count] (after capo and per-string offset).
- **SPEC-001-INV-025** Every concert pitch lies within C−1 … G9 (MIDI 0–127 range plus spelling), alteration within [−3, +3].

**Ties**
- **SPEC-001-INV-026** A tie connects notes with equal semitone pitch (including microtonal alteration) and the same pitch kind; for unpitched notes, the same component and variant.
- **SPEC-001-INV-027** A tie's target note's event starts exactly at the flow time where the source note's event ends (in the playback-free written sense: next bar's start for a note ending at a barline), on the same instrument; or the source is `laissez-vibrer`; ties into the first bar of a volta from before a repeat use the tie-from-elsewhere flag instead of a reference.
- **SPEC-001-INV-028** Each note has at most one incoming tie reference.

**Attachments and spanners**
- **SPEC-001-INV-029** Every attachment's host exists and is of an allowed host kind for its attachment kind.
- **SPEC-001-INV-030** Every spanner's start precedes or equals its end in (flow time, grace slot) order; note-anchored and event-anchored spanners have both ends in the same flow; slurs and glissandos *(0.5)* and hammer-ons and pull-offs (SPEC-001-R-221; both ends pitched notes on one staff) have start strictly before end; time ranges have start < end.
- **SPEC-001-INV-031** Staff-scoped spanners have both anchors on the same staff (or, for instrument scope, on staves of the same instrument); voltas and system spanners are bar-aligned where required.
- **SPEC-001-INV-032** A lyric extender ends on an event of the same staff and voice at or after its host event.
- **SPEC-001-INV-033** Chord symbol roots and basses have valid letters and alterations in [−2, +2]; "N.C." has no root.
- **SPEC-001-INV-034** Fretboard per-string data length equals its string count; barres are within the string range.

**Structure**
- **SPEC-001-INV-035** Every end repeat has a matching start repeat at or before it in the same flow, or an implicit start (flow start, section start, or the bar after the previous end repeat); play counts are ≥ 2.
- **SPEC-001-INV-036** Voltas are bar-aligned, do not overlap, their ending numbers within one repeat group are unique positive integers, and each volta group is preceded by an end repeat within or at its first volta.
- **SPEC-001-INV-037** Every jump's marker references resolve to markers in the same flow of the right kind (Segno-type for "al Segno"/D.S.; Fine for "al Fine"; To Coda and Coda for "al Coda").

**Tempo and swing**
- **SPEC-001-INV-038** Every flow has a tempo mark at its start (explicit or a hidden default, created with the flow).
- **SPEC-001-INV-039** Recorded-tempo takes of a flow do not overlap; points in a take are strictly ordered and lie within the take's range; BPM > 0.
- **SPEC-001-INV-040** Every swing assignment refers to a feel in the score library or a built-in feel.
- **SPEC-001-INV-041** Every generated swing marking is linked to exactly one swing source (the score default feel at the start of one flow, or one positional swing change; SPEC-001-R-107), and each source has at most one linked marking per flow. *(Amended in review R1.)*

**Layouts and condensing**
- **SPEC-001-INV-042** Exactly one full-score layout; exactly one part layout per player; every layout's players are score players without duplicates.
- **SPEC-001-INV-043** At most one break of each kind per (layout, bar).
- **SPEC-001-INV-044** Condensing groups have 2–4 distinct players that satisfy the group compatibility rules (or the layout's options permit the exception); a player is in at most one group per layout.
- **SPEC-001-INV-045** Single-player part layouts have condensing disabled.
- **SPEC-001-INV-046** The document stores none of the data listed as derived in §9 (checked by schema: no field exists for them).

**Jubelle-specific**
- **SPEC-001-INV-047** Linked-passage groups have exactly one leader and ≥ 1 follower; passages are on distinct staves or distinct voice sets; correspondence-map keys are events inside the leader passage and values are events inside the follower; own-edit marks refer to elements inside the follower passage. *(0.3)* Refined by SPEC-141-INV-01 to INV-07, which the validators also check.
- **SPEC-001-INV-048** Playback passages refer to an existing instrument and have start < end.
- **SPEC-001-INV-049** In a stem-export setup, each component appears in at most one group and belongs to the instrument's kit.
- **SPEC-001-INV-050** Every generation tag refers to an existing generation record in the same flow.

**Added in review R1**
- **SPEC-001-INV-051** Every `barRepeat` spanner is bar-aligned on one staff; its length in bars is a positive multiple of its group size n ∈ {1, 2, 4}; at least n bars precede its start in the same flow; and every covered cell on its staff is absent or holds only a voice-1 bar rest.

**Added in 0.5 (OD-911)**
- **SPEC-001-INV-052** In every layout: every bars-per-system range, keep-together range and staff visibility range has its start and end bars in one flow, with the start not after the end in bar order; bars-per-system ranges do not overlap, and each has 0 ≤ min ≤ 64, 0 ≤ max ≤ 64, and min ≤ max when both are > 0; there is at most one width factor per bar, with a value from 100 to 10 000 and never exactly 1000 *(OD-913)*; there is at most one system visibility override per (staff, bar). (SPEC-001-R-117, R-120.)

---

## 8. Operations

### 8.1 Primitive mutations
**SPEC-001-R-168** Every change to the document MUST be expressed as a sequence of the following primitives. Each primitive MUST record enough data to apply its exact inverse:

| Primitive | Effect | Inverse |
|---|---|---|
| `Create(parent, slot, index, object subtree)` | insert a new object subtree (IDs already allocated) into an ordered child list or keyed slot | `Delete` of that subtree |
| `Delete(id)` | remove an object subtree; records the full removed subtree and its position | `Create` with the recorded subtree and position |
| `Set(id, property, old, new)` | change one scalar or value-typed property (including references) | `Set(id, property, new, old)` |
| `Move(id, oldParent, oldSlot, oldIndex, newParent, newSlot, newIndex)` | change owner or order, keeping ID | reverse `Move` |
| `ReplaceItems(voiceRef, oldItems, newItems)` | replace a voice's whole item sequence in one cell (the commonest musical edit: insert, delete, change duration) | `ReplaceItems(voiceRef, newItems, oldItems)` |
| `AllocateIds(count)` | advance the ID counter | none (the counter is never rolled back; SPEC-001-R-156) |

*Reasoning: a small, closed set of primitives makes inverse correctness provable by exhaustive testing of each primitive, independent of the hundreds of editing commands built on them (command pattern, Gamma et al.).*

**SPEC-001-R-169** Each primitive MUST validate its preconditions (target exists, old value matches, index in range) and fail with `E-PRECONDITION` otherwise.

**SPEC-001-R-209** *(added in review R1)* **Identity under `ReplaceItems`.** `ReplaceItems` MUST behave exactly as the equivalent sequence of `Delete`, `Create` and `Set` on the voice's item subtree: (a) an object whose ID appears in both the old and the new items is the **same object**: it keeps its ID, and its changed properties and children are reported as modified in the change summary (*0.3:* this includes a change of an event's variant, SPEC-001-R-048); (b) an object whose ID appears only in the old items (including its notes, attachments and grace groups) is deleted, and the on-delete policies of every reference to it MUST be applied in the same transaction (SPEC-001-R-161); (c) an ID appearing only in the new items is a creation and MUST have been allocated (SPEC-001-R-156) and not be live anywhere else; (d) an object MUST NOT move into or out of the voice through `ReplaceItems`; moving uses `Move`. Editing commands SHOULD keep the IDs of events and notes whose musical identity survives an edit (e.g. changing a note's duration keeps its event's and notes' IDs), so that ties, spanners, linked-passage correspondence, element overrides and dismissals survive; SPEC-02x defines this per command. *Reasoning: version 0.1 did not say whether `ReplaceItems` preserves identity or triggers delete policies, which left stable IDs, reference integrity and exact undo undefined for the commonest edit.*

### 8.2 Transactions and change sets
**SPEC-001-R-170** A **transaction** MUST: begin on the latest revision; apply primitives to a private working state; run the **incremental validator** (§8.6) over the regions touched; on success, commit atomically as revision `r+1` and produce a **change set**; on any failure, discard the working state, leaving revision `r` current and unchanged, and return the error.

**SPEC-001-R-171** A **change set** MUST contain: the revision numbers before and after; a user-visible label (e.g. "Add slur") for Undo/Redo menus; the ordered list of applied primitives with inverse data; a **change summary** (SPEC-001-R-176); and a flag whether it is **undoable** (all document changes are, except the save stamps of SPEC-001-R-007 *(0.3)*; ID allocation alone is not a separate step).

**SPEC-001-R-172** **Undo** of a change set MUST apply the inverses in reverse order as a new transaction that yields a document **structurally identical** to the revision before the change set (all objects, properties, IDs and order; only the revision number and allocator counter differ). **Redo** MUST re-apply the original primitives and yield a document identical to the revision after it. *The undo/redo stack policy (linear, cleared on new edits, size limits) is SPEC-02x.*

**SPEC-001-R-208** *(added in review R1)* **Document equality.** Wherever this specification says two documents are "identical", "structurally identical" or "equal", it means **canonical equality**: the same live objects with the same IDs, kinds, owners and child order, the same property values (rationals compared in normalised form), the same references and the same extension stores. Revision numbers, derived indexes and caches are excluded. The allocator counter is excluded for undo and redo (SPEC-001-R-172) and **included** for a failed transaction (SPEC-001-R-179), which must leave the document wholly unchanged. The model MUST provide this comparison and a canonical, deterministic text dump of a document, independent of the file format, for tests and diagnostics. The "byte-identical serialisation" in SPEC-001-R-201 item 4 means equal canonical dumps (and, once SPEC-010 exists, equal native serialisations).

**SPEC-001-R-173** Composite commands MUST be able to build one transaction from sub-steps (e.g. a paste plus linked-passage propagation plus condensing-change clipping), so the user sees one undo step [FB Z "one undo step"; FB Q "one Undo removes the whole recording"].

**SPEC-001-R-174** At most one transaction MUST be open at a time per document; transactions MUST be applied on a single **writer** context. Background producers (e.g. the tempo recorder, Big Band Harmony preview) MUST submit their changes as transactions to the writer.

**SPEC-001-R-175** A transaction prepared against revision `r` MAY be submitted after other commits only if it declares itself rebasable; otherwise it MUST fail with `E-STALE` (prevents a long-running background computation from overwriting newer edits). *(Amended in review R1.)* **Rebasing** MUST re-check every primitive's preconditions (SPEC-001-R-169) against the latest revision, in particular every `Set`'s old value and the current owner and index of every object deleted or moved, then run the incremental validator; if any check fails, the transaction MUST fail with `E-STALE` and change nothing. The inverse data recorded for undo MUST be taken from the revision the transaction is actually applied to. A transaction prepared off the writer context MUST NOT allocate IDs itself: it uses provisional local IDs, which the writer replaces with freshly allocated IDs (remapping every reference inside the transaction) when it applies the transaction. *Reasoning: version 0.1 did not say what rebasing does, so a background result could overwrite a newer edit or collide with IDs allocated meanwhile.*

### 8.3 Composite operations (informative list)
Editing commands are defined in SPEC-02x and SPEC-14x. To check that the primitives suffice, these representative composites were expressed with them:
- *Insert bars* at index i: `AllocateIds`, `Create` bars in each flow's bar map (cells absent = bar rests), plus `Create` of meter changes if needed. Apart from moving the flow-start objects when i = 0 (SPEC-001-R-210), no other object changes, because anchors refer to bar IDs.
- *Delete bars*: per SPEC-001-R-162 and SPEC-001-R-211: `Delete` cells and hosted attachments, `Set` clipped ranges, `Set` moved point anchors and state-carrying objects, `Set` removed ties, `Delete` bars.
- *Change meter from bar k*: `Create`/`Set` meter change; for each affected bar `Set` actual duration; `ReplaceItems` in every affected voice (re-barring is an editing algorithm; the model only requires the result to satisfy SPEC-001-INV-014).
- *Enter a note*: `ReplaceItems` on one voice; `Set` tie references if tying.
- *Transpose selection*: `Set` pitches (and remove invalidated written overrides).
- *Apply Part Layout*: `Delete` destination breaks/locks/spacers, `Create` copies, `Set` style values, across all destination layouts in one transaction.
- *Record tempo take*: `Create` take with points, `Set`/`Delete` overlapped parts of old takes.
- *Big Band Harmony apply*: `Create` generation record, `ReplaceItems` on target voices, `Create` chord symbols.
- *Linked-passage propagation*: the edit's primitives plus the corresponding primitives on followers, plus `Set` correspondence-map updates.

### 8.4 Change notification
**SPEC-001-R-176** Each committed change set MUST publish a **change summary** containing:
- **touched objects**: IDs created, deleted, modified (with property IDs);
- **dirty music regions**: per flow, (staff set, [first bar ID, last bar ID]) ranges whose musical content or attachments changed; and whether the bar map, meter, key, tempo, swing or structure changed (these widen the affected region);
- **dirty layout scope**: which layouts are affected (all, or a set) and whether the change is music-level, layout-only or style-level;
- **playback scope**: whether playback-relevant data changed (and where), so cached rendering can be invalidated "automatically on any change" [FB M];
- **metadata/library** flags.

**SPEC-001-R-177** Subscribers (layout, condensing, playback, autosave, timeline, accessibility) MUST receive summaries in commit order, each with the new revision's snapshot (SPEC-001-R-182). Notification MUST NOT run subscriber work on the writer context beyond enqueuing (P8).

**SPEC-001-R-178** A change summary MAY over-approximate dirty regions but MUST NOT under-approximate them. Tests MUST check this (SPEC-001-R-202).

### 8.5 Errors
**SPEC-001-R-179** Operations MUST report errors by stable codes with a location and a plain-language message for the user: `E-PRECONDITION`, `E-INVARIANT(INV-id, location)`, `E-OVERFLOW`, `E-REFERENCED`, `E-STALE`, `E-UNSUPPORTED` (e.g. a reserved feature). A failed transaction MUST have no effect on the document (atomicity), and MUST NOT consume an undo step.

### 8.6 Validation
**SPEC-001-R-180** The incremental validator MUST check every invariant that could be affected by the primitives in a transaction, restricted to the touched objects and the touched regions (cells of touched bars, spanners whose anchors were touched, references to deleted objects, structure in touched bars).

**SPEC-001-R-181** A **full validator** MUST check every invariant over the whole document. It MUST be run: in tests after every transaction (debug builds), on load (file spec), and before every save (release builds) [REQ "Ensure saving never corrupts the last valid version"].

### 8.7 Snapshots and concurrency
**SPEC-001-R-182** Each committed revision MUST be available as an **immutable snapshot**: a read-only view that never changes after commit, can be read from any thread without locks, and remains valid as long as a reader holds it, regardless of later commits.

**SPEC-001-R-183** Snapshots MUST be implemented with **structural sharing** (persistent data structures: path copying, Driscoll et al.; Okasaki; hash-array mapped tries, Bagwell; or equivalent) so that taking a snapshot is O(1) and a commit copies only the changed paths (O(k log n) for k changed objects in a document of n objects). Copying the whole document per commit is NOT acceptable.

**SPEC-001-R-184** Derived indexes (flow-time prefix sums, reverse references, per-staff position indexes) MUST either be part of the persistent snapshot (updated incrementally at commit) or be computed lazily per snapshot in a thread-safe way; readers MUST never see an index from another revision.

**SPEC-001-R-185** Memory of superseded revisions MUST be reclaimed when no reader holds them (reference counting or equivalent).

**SPEC-001-R-186** Layout, playback preparation, condensing, autosave and export MUST read only from snapshots, never from the writer's working state.

---

## 9. Derived versus stored data

**SPEC-001-R-187** The following MUST NOT be stored in the document (they are derived from stored data; caches MAY exist in memory but MUST NOT be authoritative or saved):

| Derived data | Derived from |
|---|---|
| bar indices, displayed bar numbers | bar map and numbering properties |
| flow time of positions; time in seconds | bar map; tempo map, recorded tempo, playback order |
| playback order (repeat unfolding) | structure objects and switches |
| written pitches and written key signatures (except overrides) | concert pitch, transposition, layout concert flag, enharmonic policy |
| displayed accidentals, courtesy accidentals, cancellation naturals | pitch, key, accidental rules, overrides |
| beams (except beam-mode overrides), stem directions (except overrides), rest vertical positions (except overrides) | meter beat grouping, style, voices |
| tie and slur shapes; all positions on the page; system and page breaks (except stored breaks); multi-bar rests (except stored mmrest breaks); hidden empty staves | layout engine |
| instrument-change labels and "To X" warnings | instrument changes |
| cue notes | cue spanner source |
| fret numbers | pitch, string assignment, tuning, capo |
| lyric hyphens | syllabic types |
| tablature string choice where not assigned | tablature rules |
| rehearsal-mark labels in auto mode | order of rehearsal marks |
| default condensing groups; the whole **condensed presentation** (shared staves, textures, labels, shared-staff accidentals) | condensing settings and changes |
| performance data: note onsets after swing, articulation lengths, dynamics in dB, MIDI events, rendered audio | music + playback settings |
| timeline view content (rehearsal markers, structure lane) | rehearsal marks, structure, timeline markers |
| proofread findings (only dismissals are stored) | music and checks |
| chord-symbol rendered text | semantics + convention (unless display override chosen) |
| page-turn suggestions (only applied breaks are stored) | layout |

**SPEC-001-R-188** Conversely, the following user decisions MUST be stored even though related data is derived: overrides of every derived property listed above where §5 allows one; user breaks; manual condensing changes; recorded tempo; timeline markers; dismissals; swing assignments; articulation-playback settings at every level.

---

## 10. Performance and scale targets

### 10.1 Reference documents
**SPEC-001-R-189** The test suite MUST include generated reference documents:

| ID | Description | Approx. size |
|---|---|---|
| RD-1 | Orchestral: 40 staves (~~34 players incl. piano and harp with 2 staves each~~ *0.3:* 37 players; piano, harp and celesta with 2 staves each; two choir staves with lyrics; exact ensemble in SPEC-900 Appendix A.2), 300 bars, mixed 4/4 and 3/4 with 6 meter changes, dense strings (8ths and 16ths), winds with rests, 2 voices in some staves, tuplets, slurs, dynamics, hairpins, articulations | ≈ 60 000 events, ≈ 80 000 notes, ≈ 40 000 attachments, ≈ 8 000 spanners |
| RD-2 | Big band: 18 staves (5 saxes, 4 trumpets, 4 trombones, piano (2), guitar, bass, drums), 200 bars, swing feels, chord symbols every 2 beats on piano/guitar, slash regions, jazz articulations, drum kit staff | ≈ 23 000 events, ≈ 26 000 notes, ≈ 16 000 attachments *(0.3, SPEC-900 A.5; was ≈ 25 000, 45 000, 20 000)* |
| RD-3 | Stress: 100 staves × 1 000 bars, random content | ≈ 350 000 events *(0.3, SPEC-900 A.5; was ≈ 400 000)* |
| RD-4 | Pathological rhythms: 4-level nested tuplets with ratios up to 13:8, all note values, grace groups | small |

*(0.3, A-XREF-1; SPEC-900 v0.2 R-16, R-18.)* RD-1 is **not** the ORCH-40×300 score of ARCHITECTURE §8.7/§9.2 and BENCH-T §2.3 (≈ 150 000 events); it is a different, ≈ 60 000-event score. RD-1, RD-2 and RD-3 are generated by SPEC-900's generator JG1; RD-2 is generated as SPEC-900's **BB-18×200** and RD-3 as **STRESS-100×1000** (aliases). The approximate sizes above follow SPEC-900 Appendix A.5; the exact counts are frozen at first generation (SPEC-900-R-21).

The owner's own scores (e.g. the 39-staff, 285-bar orchestral score and the 18-staff big-band chart used for legacy measurements [FB M]) SHOULD be added once importable, for like-for-like comparison [BR §8 "Compare the same documents"].

### 10.2 Targets
Measured on the reference machines of SPEC-900 §5.1 (RM-W, with the stand-in profile RM-W0 until the owner's machine is recorded, and RM-M) *(0.3; was: "the reference machine (to be defined in SPEC-900; provisionally a 4-core x86-64 or Apple-silicon laptop from 2021 or later, 16 GB RAM) `[confirm]`")*, release build, model layer only (no layout, no playback):

**SPEC-001-R-190** Resident memory of the model for RD-1 MUST be ≤ 48 MB, and SHOULD be ≤ 32 MB; average memory per note (including its event share, attachments share and indexes) SHOULD be ≤ 200 bytes; empty cells MUST cost 0 bytes (SPEC-001-R-045).

**SPEC-001-R-191** A single-note edit transaction (apply, incremental validation, commit, change summary) on RD-1 MUST complete in ≤ 1 ms at the 99th percentile, SHOULD be ≤ 0.2 ms median.

**SPEC-001-R-192** Transposing all notes of RD-1 in one transaction MUST complete in ≤ 500 ms; inserting 10 bars at bar 1 of RD-1 (all staves) MUST complete in ≤ 5 ms (anchors don't move because they refer to bar IDs).

**SPEC-001-R-193** Undo or redo of a single-note edit on RD-1 MUST complete in ≤ 1 ms (p99); of the full-score transposition in ≤ 500 ms.

**SPEC-001-R-194** Acquiring a snapshot MUST take ≤ 1 µs and allocate nothing; holding one superseded snapshot after a single-note edit MUST cost ≤ 64 KB extra memory.

**SPEC-001-R-195** Position ↔ flow-time conversion MUST take ≤ 1 µs; enumerating all events of one staff in a 16-bar range of RD-1 MUST take ≤ 50 µs; resolving an effective setting with source (swing, articulation playback) ≤ 5 µs.

**SPEC-001-R-196** The full validator MUST run on RD-1 in ≤ 200 ms and on RD-3 in ≤ 2 s.

**SPEC-001-R-197** Building RD-1 in memory from an already-parsed stream (the model part of "open") MUST take ≤ 150 ms; producing a full serialisation stream from a snapshot (the model part of "save") ≤ 100 ms, off the writer thread.

**SPEC-001-R-198** These benchmarks MUST run in the automated suite with results recorded per build; ~~a regression of more than 10% on any target MUST fail the benchmark job (thresholds reviewable in SPEC-900).~~ *(0.3, A-XREF-1)* regressions MUST be detected with the thresholds of SPEC-900 §5.9: more than 5% on per-change instruction, allocation and memory counts fails the change (SPEC-900-R-77); more than 10% on nightly wall-clock medians, confirmed by a re-run, is a regression (SPEC-900-R-81); a cumulative 10% against the milestone baseline also fails (SPEC-900-R-82).

---

## 11. Test obligations

**SPEC-001-R-199** **Unit tests** for every value type: rational arithmetic (normalisation, overflow detection at limits), spelled pitch and interval arithmetic (all 35 common spellings × transposition intervals of the catalogue's transposing instruments, round trip written ↔ concert), notated-value durations (all values × 0–4 dots), meter bar durations (simple, compound, additive, open).

**SPEC-001-R-200** **Primitive inverse tests**: for each primitive kind and each object kind it can apply to, `apply; inverse` yields a document structurally identical to the start (deep equality including IDs and order).

**SPEC-001-R-201** **Property-based tests** (QuickCheck-style, Claessen and Hughes 2000), with a generator of random **valid** documents and random **command sequences** (not only primitives: insert/delete notes, change durations, tuplets, ties, bars insert/delete/move, meter and key changes, instrument changes, spanners, linked passages, playback passages, layout breaks, condensing changes, copy/paste, recorded-tempo takes), with shrinking:
1. after every committed transaction, the full validator passes (all invariants);
2. for every transaction T: `undo(T)` restores the exact previous document; `redo` restores the exact next document;
3. undoing an entire random sequence returns the initial document; redoing it all returns the final document;
4. a failed transaction leaves the document unchanged (byte-identical serialisation);
5. the same command sequence from the same document gives identical results, including IDs (determinism);
6. anchors: for every point anchor not in deleted bars, its (bar ID, offset) is unchanged by inserting or deleting bars elsewhere, and its derived bar number shifts by exactly the number of bars inserted/deleted before it [REQ Timeline; CR "inserting or deleting bars before them"];
7. copy/paste: a pasted fragment has no ID in common with the source, and all internal references resolve inside the fragment.
Each property MUST run ≥ 10 000 cases per CI run and ≥ 1 000 000 in a nightly or pre-release run `[confirm]` (CI cost, FB V budget note).

**SPEC-001-R-202** **Change-summary tests**: for random transactions, recompute derived data (e.g. a reference layout input hash per bar and staff) from scratch before and after; every bar/staff whose derived inputs changed MUST be inside the summary's dirty regions (SPEC-001-R-178).

**SPEC-001-R-203** **Concurrency tests**: reader threads continuously traverse snapshots and compute checksums while the writer applies random transactions; each reader's checksum MUST equal the checksum of that revision computed single-threaded; run under a thread sanitiser.

**SPEC-001-R-204** **Golden tests**: hand-built documents for: pickups and irregular bars; nested tuplets; grace before/after; two-note tremolo; ties across barlines, voices and into voltas; instrument changes and doublings (alto sax ↔ flute); written overrides; local meters; key changes for transposing instruments (written-key derivation table); repeat structures with voltas, D.S. al Coda and switches off → expected playback order; recorded tempo precedence; swing precedence (each level, with "source" output); articulation-playback precedence (element → passage → instrument → score → built-in, including overlapping passages); delete policies for every reference field.

**SPEC-001-R-218** *(added in review R1)* **Tests for the review-R1 requirements:** golden tests for inserting bars before the first bar (SPEC-001-R-210); deleting bars that hold meter, key, clef, tempo, swing and instrument changes, including the first bar (SPEC-001-R-211); moving bars across changes of state, ties and repeats (SPEC-001-R-212); `ReplaceItems` identity and delete policies (SPEC-001-R-209); dormant and re-resolving derived-key overrides (SPEC-001-R-213); rebased and stale background transactions, including provisional ID remapping (SPEC-001-R-175); paste between two documents created from the same template (SPEC-001-R-217); save and load keeping every ID and the allocator counter (SPEC-001-R-216). The random command sequences of SPEC-001-R-201 MUST include bar moves and bar insertion and deletion at the flow start, and its property 6 applies to anchors in moved bars as well.

**SPEC-001-R-222** *(added in 0.5, OD-911)* **Tests for the 0.5 changes:** golden tests for bars-per-system ranges (including "Measures per system N" storing min = max = N), keep-together ranges and width factors at their bounds (100 and 10 000) and their clipping or deletion when bars are deleted or moved, including *(OD-912)* a new range clipping older ones and the bar-move repair of two bars-per-system ranges that would overlap (SPEC-001-R-117, R-119, INV-052); staff visibility ranges and system visibility overrides, each level of their precedence, and their deletion with a bar or staff (SPEC-001-R-120); breaks of origin `import` converted to `user` (SPEC-001-R-116); engraving rules with each layout scope, and a listed layout deleted (SPEC-001-R-145); applied-style records appended and undone with their application (SPEC-001-R-146); import records (SPEC-001-R-220); guitar bends, hammer-ons, pull-offs and tapping, including their delete and copy policies (SPEC-001-R-221); `auto` frame heights (SPEC-001-R-124); last-resolved font records set by save outside the undo history, not dirtying, kept unchanged for a missing font, and excluded from the undo and redo equality (SPEC-001-R-219, R-007). The random command sequences of SPEC-001-R-201 MUST include the new layout records (ranges, width factors, visibility records) and the new spanner kinds.

**SPEC-001-R-205** **Negative tests**: for each invariant, at least one transaction that would violate it MUST be rejected with `E-INVARIANT` naming that invariant.

**SPEC-001-R-206** **Benchmarks** for every target in §10.2, on RD-1 to RD-4.

**SPEC-001-R-207** **Traceability**: each requirement and invariant in this specification MUST be linked to at least one test ID in the implementation repository's test register.

---

## 12. Open questions

**For the owner `[owner]`:**
- **Q-01** Undo history: should Undo history survive closing and reopening a score (INV0 NOT-057 proposes "unlimited undo that survives save")? It affects the file format, not this model.
- **Q-02** Do you need staves with **different barlines at the same time** (true polymeter, e.g. 4/4 against 5/4 with barlines not lining up)? The model already supports different time signatures that share bar lengths (3/4 vs 6/8). Full polymeter is reserved.
- **Q-03** How many **voices per staff** do you need? The model allows 8; the interface needs at least 4.
- **Q-04** Big Band Harmony keeps up to four versions for comparison. Should those versions be **saved with the score** (so you can compare tomorrow), or only during the session?
- **Q-05** Linked passages: if you edit a **follower** (e.g. Trumpet 3's copy), should the edit go back to the leader and the others, or stay local (and be marked as "your own")? And if you insert a bar inside one linked passage only, should the others grow too?
- **Q-06** Should a **player be able to play two instruments at once** outside percussion (e.g. a keyboard player with piano and synth staves both playing)? The model allows it only for percussion players.
- **Q-07** Swing precedence: if Trumpet 1 has its own swing feel and later the whole band gets a new swing marking, should the band marking take over for Trumpet 1 from that point?
- **Q-08** A proofreading finding marked "intentional": when the note it was about is later changed, should the finding come back?
- **Q-09** Drum stem export groups: kept with each score, as reusable presets, or both? (The model stores the last-used setup in the score.)
- **Q-10** When bars containing a **timeline marker** are deleted, should the marker move to the bar after the cut (proposed), or be deleted?
- **Q-14** Written key for transposing instruments: when a concert key gives a written key with many sharps (e.g. concert B major → C♯ major for B♭ trumpet), should Jubelle switch to the simpler enharmonic key (D♭ major) automatically? Proposed: yes, with a per-instrument override.

**For later specifications `[confirm]`:**
- **Q-11** File format (SPEC-010): ~~how to serialise IDs (keep 64-bit IDs on disk, or renumber densely on save and keep a mapping)~~ settled in review R1 by SPEC-001-R-216 (IDs kept unchanged on disk); whether the full style is saved or only changes; image assets embedded or referenced.
- **Q-12** Tuplets crossing barlines (Gould discusses them as an exceptional notation): needed for import fidelity? Reserved for now.
- **Q-13** Import repair (SPEC-01x): MusicXML bars whose voices don't sum to the bar length must be repaired on import (padding with spaces, irregular bars, or `irregularNotation` events) with an import report.
- **Q-15** Editing spec: the exact rule for a tie into a second ending (tie-from-elsewhere flag) and for l.v. ties in playback.
- **Q-16** Engraving spec: how per-layout element overrides behave when condensing moves an element to a shared staff (offsets relative to which staff?).
- **Q-17** Playback spec: the parameter schema for swing feels and articulation playback (this model stores sparse parameter maps and needs a schema version per parameter set).
- **Q-18** ~~SPEC-900: definition of the reference machine for §10.~~ *(0.3)* Answered by SPEC-900 §5.1 (§10.2 updated).
- **Q-19** ~~Inventory: re-check the inventory IDs in the header against the final `FEATURE_INVENTORY.md`.~~ Done in review R1 (header updated).
- **Q-20** Whether the generation tag should survive copy and paste (SPEC-001-R-164 proposes `drop`).

**Added in review R1:**
- **Q-21** ~~`[confirm]` Property precedence (SPEC-001-R-115): should a layout's style override beat a scoped engraving rule (the author's order, kept for now), or should engraving rules beat layout style values?~~ *(0.5, S-01)* Settled by review R18 (SPEC-030-R-51): the layout style override ranks above engraving rules; R-115's order is unchanged.
- **Q-22** `[owner]` When bars are deleted or moved, should the music after the cut keep the meter, key, clef, tempo, swing and instrument it had (proposed, SPEC-001-R-211 and R-212), or take the state from before the deleted bars?
- **Q-23** `[owner]` Automatic swing marking (SPEC-001-R-214): on by default whenever swing is on (as in current Jubelle, FB AB), or off until switched on?
- **Q-24** `[confirm]` Playing-technique catalogue (SPEC-001-R-215): the built-in technique identifiers and cancel groups are for the playback specification (SPEC-06x) to define.

**Added in 0.3 (A-XREF-1):**
- **Q-25** `[confirm]` Audio tracks and their sync points (ARCHITECTURE ARCH-R-63; architecture review R2 finding m-26) have no object in this model. Adding one is a model design change outside a consistency revision; it is left for the next SPEC-001 revision or the specification that owns audio tracks.
- **Q-26** ~~`[confirm]` Stored name of the default pitch relation: SPEC-141 calls `independent` "own" (SPEC-141-R-11, §20.2 item 2). Naming only; the name in the file is fixed by SPEC-010's schema (SPEC-010-R-23).~~ *(0.5, P-11)* Closed: `independent` is stored; the interface says "own pitches" (SPEC-001-R-131).

**Added in 0.5 (A-001v05, OD-911):**
- **Q-27** ~~`[confirm]` Bars-per-system ranges (SPEC-001-R-117): the value range 0–64 with 0 as "no limit" (taken from the style settings' range), and the rule that ranges of one layout do not overlap (SPEC-001-INV-052), which SPEC-034-R-55's "the stored range" implies; how a command setting a range over an existing one behaves is SPEC-021's. *(0.5 corrections, review R25 M1.)* Not yet defined: a **bar move** (SPEC-001-R-212 (c)) can make two non-overlapping ranges overlap (moving a range's start bar into an earlier range), and the transaction would then fail SPEC-001-INV-052; the repair the move applies (for example, clip the range that starts later in the new bar order so that it starts after the earlier range's end, deleting it if nothing remains) needs a decision.~~ *(OD-912)* Answered: 0–64 with 0 = no limit, and no overlap, are confirmed; a new range clips older ones (SPEC-001-R-117); after a bar move the earlier-starting range keeps its bars and the other is clipped (SPEC-001-R-119; closes review R25 M1).
- **Q-28** ~~`[confirm]` Staff visibility (SPEC-001-R-120), for SPEC-035: the order of system overrides above ranges; how a staff visibility range that covers only part of a system is shown (hidden in that whole system, only in systems lying wholly inside the range, or cut away within the system); which of several system overrides of one staff in one system wins (proposed: the one anchored to the latest bar); and whether Apply Part Layout (SPEC-001-R-148) copies these records.~~ *(OD-912)* Answered (SPEC-001-R-120): system override above range; a range hides a staff only in systems lying wholly inside it; of several overrides in one system, the one on the latest bar wins; Apply Part Layout does not copy these records.
- **Q-29** ~~`[confirm]` Engraving-rule layout scope (SPEC-001-R-145), for SPEC-030/SPEC-038: whether a narrower layout scope ranks as a narrower scope in rule precedence (proposed: no, layout scope only filters), and whether a rule whose explicit layout set becomes empty is kept (applying nowhere) or deleted.~~ *(OD-912)* Answered (SPEC-001-R-145): layout scope only filters, with no effect on precedence; a rule whose layout set becomes empty is kept and shown as applying nowhere.
- **Q-30** ~~`[confirm]` Applied-style records (SPEC-001-R-146), for SPEC-030: whether the list is ever pruned (e.g. one record per kind), and whether "where does this value come from?" names the record that last wrote each value, which would need per-value provenance not stored here.~~ *(OD-912)* Answered (SPEC-001-R-146): records are not pruned; "where does this value come from?" names the newest record.
- **Q-31** ~~`[confirm]` Guitar bend (SPEC-001-R-221): the amount's range (> 0, ≤ 4 semitones) and default (2, a "full" bend), and whether a release needs its own position; the techniques' playback parameters are SPEC-06x's.~~ *(OD-912)* Answered (SPEC-001-R-221): amount > 0 and ≤ 4 semitones, default 2; the release happens within the note; a bend released on the next note is a second bend with pre-bend and release set.
- **Q-32** ~~`[confirm]` Frame height `auto` (SPEC-001-R-124): whether new title frames are created with `auto` (SPEC-081).~~ *(OD-912)* Answered (SPEC-001-R-124): new title and text frames get `auto` height; image and spacer frames a fixed size.

**Left open after OD-912 (review R25 Minors needing a design choice; no new question numbers):**
- **R25 m5** ~~`[confirm]` Width factor 1000 (SPEC-001-R-117, R-122, R-208): absence means 1000, but nothing forbids a stored record with 1000, so two documents that look and behave the same can differ. Either SPEC-001-INV-052 forbids the value 1000, or commands that produce 1000 remove the record. Not decided here.~~ *(OD-913)* Answered: a width factor of exactly 1000 is never stored; setting it to 1000 removes the record, so absence and 1000 cannot both occur (SPEC-001-R-117, INV-052).
- **R25 m9** ~~`[confirm]` Deleted layout IDs in attachments (SPEC-001-R-064, R-161): an attachment's explicit layout set has no stated on-delete policy, unlike an engraving rule's (`nullify`, SPEC-001-R-145). Whether attachments get the same `nullify` and empty-set rule is not decided here.~~ *(OD-913)* Answered: a deleted layout's ID is removed from attachments' explicit layout sets (`nullify`), as for engraving rules; an attachment whose set becomes empty is kept and shown as applying nowhere (SPEC-001-R-064, R-161 table).
- ~~`[confirm]` (SPEC-001-R-117, follow-up to Q-27) Whether an older bars-per-system range that encloses a new one on both sides keeps both outer parts, as two ranges with its values (the precedent of re-recorded tempo takes, SPEC-001-R-102, is to split), or only one of them.~~ *(OD-913)* Answered: the older range is split into two ranges, one on each side of the new one, each keeping the older values, as tempo takes are split (SPEC-001-R-117, R-102).

**Deferred by the owner (OD-911):**
- **S-04** (per-player field for doublings on one staff, SPEC-030 P-030-04): deferred by the owner (OD-911), to be raised only if a later specification proves it needed.
- **S-05** ("annotation-only" dirty layout scope in the change summary, SPEC-032 P-032-01, SPEC-001-R-176): deferred by the owner (OD-911), to be raised only if a later specification proves it needed.

---

## 13. Change log

| Version | Date | Author | Change |
|---|---|---|---|
| 0.1 | 1 Dec 2026 | Session A3 (ENV-A) | First draft. |
| 0.2 | 1 Dec 2026 | Review R1 (fresh agent) | Applied the 13 Major findings of `reviews/SPEC-001-review-R1.md` (no Blockers were found): M1 header inventory IDs re-checked against the final inventory (Q-19 closed); M2 document equality defined (new R-208); M3 `ReplaceItems` identity and delete policies (new R-209); M4 flow-start objects on bar insertion (new R-210, §8.3); M5 state-carrying objects and ties on bar deletion and moves (new R-211, R-212; R-162 items 1 and 5; R-163); M6 overrides on derived items (new R-213); M7 property precedence includes the element's own value (R-115); M8 automatic swing marking for the score-default feel (R-107, new R-214, INV-041); M9 per-change condensing option overrides (R-128); M10 semantic playing-technique identifiers (new R-215); M11 bar repeats as a bar-aligned spanner (R-094, spanner table, new INV-051); M12 rebasing and IDs of background transactions (R-175); M13 IDs kept on disk and document identity on copies (new R-216, R-217; Q-11). Tests for these: new R-218. New questions Q-21 to Q-24. Requirement and invariant numbering unchanged; new IDs only. 24 Minor findings remain open (see the review). Status set to "Reviewed (agent)". |
| 0.3 | 5 Dec 2026 | Consistency revision, session A-XREF-1 (fresh agent) | Changes made at the request of other specifications' reviews, listed one by one for the owner; nothing else changed. (1) §1.2 and the glossary "Project": project folders, categories and the library belong to SPEC-010 (D-009; architecture review R2 m-36), not "SPEC-090 to 119"/"SPEC-09x"; templates and preset libraries stay with SPEC-090 to 119. (2) R-007: the last-modified date, the application version that last saved, the values of R-008 refreshed at save and the Save As document identifier are **save stamps**, set by a save outside the undo history as SPEC-010-R-25 (`stamp(S, w)`) and SPEC-020-R-115 define (review R1 m13; SPEC-010 C-16; SPEC-020 C-12); R-171 names them as the one exception to "all document changes are undoable". (3) R-008: the project library is SPEC-010's, and its `[confirm]` is settled by SPEC-010-R-26. (4) R-048 and R-209 (a): an event MAY change between chord, rest and space keeping its ID; the command deletes what the new variant cannot hold (SPEC-021 C-21-15, review R5 M10). (5) R-131 (linked passages, as requested by SPEC-141 §20.2): ordered voice list; follower categories MAY be `inherit`; pitch relation "transpose by written interval" added; own marks carry protected categories; new per-follower **guessed notes** set (the "pitch guessed" mark, SPEC-021 C-21-03); optional `restoredFrom` per group; the linked/unlinked state is struck out (unlinking removes the follower record and keeps the music, SPEC-141-R-07); optional `paused` only if the owner adopts Q-141-04; pointer to SPEC-141 §6. Spanner table (R-085): "linked passage" is range semantics only (SPEC-141-R-06; review R1 m7). Note before R-162: link-field policies are SPEC-141-R-08's. INV-047: refined by SPEC-141-INV-01 to INV-07. (6) §10.1 (SPEC-900 v0.2, review R8 §3.3): RD-1's ensemble corrected to 40 staves and 37 players as SPEC-900 Appendix A.2 (adds celesta and two choir staves with lyrics, R8 X-02/m1); RD-2 approximate sizes ≈ 23 000 events, ≈ 26 000 notes, ≈ 16 000 attachments; RD-3 ≈ 350 000 events (R8 X-03); new note: RD-1 is not ORCH-40×300; RD-2 ≡ BB-18×200 and RD-3 ≡ STRESS-100×1000. §10.2: reference machines are SPEC-900 §5.1 (Q-18 answered). R-198: thresholds are SPEC-900 §5.9's (5% per change on counts, 10% nightly wall clock with confirmation, 10% cumulative), replacing the single 10% rule (R8 X-04; SPEC-901 review R7 m17). (7) New `[confirm]` Q-25 (audio tracks, m-26: a design change, not made here) and Q-26 (stored name `independent`/`own`). No targets changed; requirement numbering unchanged. Status stays **Reviewed (agent)**: all changes are confined to the cross-reference items assigned to A-XREF-1. |
| 0.4 | 6 Dec 2026 | Consistency revision, session A-XREF-2 (fresh agent) | Two changes requested by review R9 of SPEC-023 (§3; SPEC-023 C-15), listed one by one for the owner; nothing else changed. (1) R-038: the end-of-bar anchor is also permitted for the **end of a selection range** (application state, stored in SPEC-023-R-164's normal form, the same rule as linked-passage ends in SPEC-141-R-09), so that bars inserted just after a selection stay outside it (R9 M1); old wording struck. (2) R-166: a range carries a **filter of allowed voices and element categories** (SPEC-021-R-020, SPEC-023 §5.5), not only a voice filter (R9 m23); old wording struck. INV-013 needs no change (it refers to R-038's permitted uses). No targets changed; requirement numbering unchanged. Status stays **Reviewed (agent)**: the changes are confined to the cross-reference items assigned to A-XREF-2; still awaiting the owner's review. |
| 0.5 | 11 Dec 2026 | Revision session A-001v05 (fresh agent), under owner decision OD-911 | Applies exactly the changes the owner approved on 11 Dec 2026 from the merged list of `reviews/CONSISTENCY-review-R24.md` §4; nothing else changed. **Needed:** P-09 last-resolved font records stored with the document as save stamps, outside undo, refreshed at save (new **R-219**; R-007, R-144); S-08 bars-per-system range (start bar ID, end bar ID, min, max; "Measures per system N" = min = max = N), S-09 keep-together range (start bar ID, end bar ID; no system break inside), S-10 width factor (integer thousandths, 100–10 000) (R-117, R-119; R-161 table; new **INV-052**). **Wording only:** P-05 drum-kit playback key is a 0-based MIDI note number (R-025); P-08 `[confirm]` removed, importers may create `irregularNotation` events (R-037); P-11 `independent` stored, "own pitches" in the interface (R-131; Q-26 closed); S-01 `[confirm]` removed from R-115's note (Q-21 settled by R18, order unchanged); S-13 "via the spelled interval" includes the written key's enharmonic adjustment (R-056); S-14 meaning of the stored frame break (R-116, R-124). **Optional, approved:** P-01 break origin `import` (R-116); P-03 limited to guitar bend, hammer-on, pull-off and tapping (new **R-221**; R-063, R-085 table, INV-030); P-04 staff visibility range with S-11 per-system staff visibility override and their precedence (R-120, R-119; R-161 table; INV-052); S-02 layout scope on engraving rules (R-145; R-161 table); S-03 `appliedPreset` generalised to applied-style records (R-146); S-12 `auto` frame height (R-124); P-07 import records (new **R-220**); P-06 take input source `imported` (R-101). Tests: new **R-222**. New `[confirm]` questions Q-27 to Q-32. **Deferred by the owner (OD-911):** S-04 and S-05, recorded in §12. **Dropped by the owner (OD-911), not applied:** P-10, P-12, S-06 (with R16's P-02); S-07 and P-13 need no change. Requirement and invariant numbering unchanged; new IDs R-219 to R-222 and INV-052 only. Status: Draft, awaiting independent review, then owner approval. |
| 0.5 corrections by review R25 | 11 Dec 2026 | Review R25 (fresh agent, not the writer; `reviews/SPEC-001-v0.5-review-R25.md`) | 0 Blocker, 1 Major, 9 Minor. Corrections confined to the new text, no scope change, version not bumped: (1) R-219: one record per font reference holding its roles, as SPEC-031-R-116 defines (was "per reference and role") (m1); (2) R-056: the S-13 sentence no longer claims every entered pitch derives back exactly; where it cannot, the command stores a written-spelling override (SPEC-001-R-055, SPEC-040-R-03) (m2); (3) Q-27: the missing repair when a bar move makes two bars-per-system ranges overlap (INV-052) is recorded as an open `[confirm]` point, with a proposed rule; no normative text changed (M1). Status set to **Reviewed (agent), awaiting owner approval**. |
| 0.5: owner answers Q-27 to Q-32 recorded (OD-912) | 12 Dec 2026 | Consistency revision, session A-XREF-3 (fresh agent) | Records the owner's approval of v0.5 with the recommended defaults (OD-912); version not bumped. R-117: 0–64 range confirmed; a new bars-per-system range clips older ones (Q-27). R-119: after a bar move, the earlier-starting bars-per-system range keeps its bars and the other is clipped (Q-27; closes review R25 M1). R-120: system override above range; a range applies only in systems wholly inside it; latest-bar override wins; not copied by Apply Part Layout (Q-28). R-145: layout scope only filters; a rule with an empty layout set is kept, applying nowhere (Q-29). R-146: no pruning; the newest record is named (Q-30). R-221: bend amount > 0 to 4 semitones, default 2; release within the note; release on the next note is a second bend with pre-bend and release (Q-31). R-124: new title and text frames `auto`, image and spacer frames fixed (Q-32). R-222: tests for the new range clipping and the bar-move repair. §12: Q-27 to Q-32 closed; R25 m5, m9 and the enclosing-range case left open as `[confirm]`. No new IDs. Status set to **Approved (owner), 12 Dec 2026, OD-912**. |
| 0.5: three remaining items answered (OD-913) | 13 Dec 2026 | Session A-906v04 (fresh agent) | Records the owner's answers of 13 Dec 2026 (OD-913); version not bumped. R-117: an older bars-per-system range enclosing a new one is split into two ranges, each keeping the older values (Q-27 follow-up); a width factor of exactly 1000 is never stored, setting 1000 removes the record (R25 m5; INV-052). R-064 and the R-161 table: a deleted layout's ID is removed from attachments' explicit layout sets (`nullify`); an attachment with an empty set is kept, applying nowhere (R25 m9). §12: the three items closed. No new IDs. Status stays **Approved (owner)**. |

---

## Appendix A: Traceability of the features named in the A3 commission

| Feature (A3 prompt) | Where |
|---|---|
| Project and score metadata; flows/movements | §5.2, §5.3, §5.4 |
| Players, instruments, staves; instrument changes and doublings | §5.5.1–5.5.3 |
| Transposition (written vs concert) | SPEC-001-R-015, SPEC-001-R-056, SPEC-001-R-055, SPEC-001-R-111 |
| Clefs | §5.5.5 |
| Staff types (standard, percussion, tablature, slash) | §5.5.4, SPEC-001-R-022, SPEC-001-R-059 |
| Drum-kit definitions | §5.5.6 |
| Tablature string definitions | §5.5.7, SPEC-001-R-058 |
| Exact rational time, bars, meters, pickups | §5.1, §5.6 |
| Local and global meters | SPEC-001-R-033, SPEC-001-R-034, SPEC-001-R-044 |
| Tuplets (nested), grace notes, ties, dotted values | SPEC-001-R-041, SPEC-001-R-052, SPEC-001-R-057, SPEC-001-R-035 |
| Voices, notes, chords, rests; spelling; notehead; tie state; unpitched percussion | §5.7 |
| Articulations, ornaments, jazz articulations | §5.8.2 |
| Dynamics; text (staff, system, tempo, rehearsal) | §5.8.3, §5.8.4 |
| Lyrics (verses, syllables, extenders) | §5.8.5 |
| Chord symbols (root, quality, extensions, alterations, bass, convention) | §5.8.6 |
| Fretboard diagrams; fingerings | §5.8.7, §5.8.8 |
| Spanners (slurs, hairpins, lines, octave lines, pedal, glissandos, voltas, trills) | §5.9 |
| Repeats, endings, jumps and markers; playback-repeat switches; section breaks | §5.10, §5.15.3 |
| Tempo map, gradual changes, recorded tempo, swing feels and scopes | §5.11 |
| Key signatures, changes, transposing instruments | §5.12 |
| Layouts: full score, parts, custom; overrides; breaks and locks; condensing | §5.13, §5.14 |
| Linked passages | §5.15.1 |
| Condensing settings and manual changes | §5.14 |
| Articulation-playback levels (score, instrument, passage, element) | §5.15.2 |
| Swing feels | §5.11.3 |
| Repeat-playback switches | §5.10, §5.15.3 |
| Timeline custom markers | §5.15.4 |
| Recorded tempo | §5.11.2 |
| Proofread "intentional" marks | §5.15.5 |
| Engraving rules and presets | §5.15.6 |
| Page-turn breaks | SPEC-001-R-116, §5.15.7 |
| Part layouts (Apply Part Layout) | §5.15.8 |
| Big Band Harmony output | §5.15.9 |
| Drum-kit maps for stem export | §5.5.6, SPEC-001-R-153 |
| Project metadata | SPEC-001-R-008 |
| Identity, references, delete and copy behaviour | §6 |
| Invariants | §7 |
| Primitives, transactions, change sets, notification, snapshots | §8 |
| Derived vs stored | §9 |
| Performance targets | §10 |
| Test obligations (property-based; undo exact inverse) | §11 |
| Open questions | §12 |
