# SPEC-021: Editing operations and note input

| Field | Value |
|---|---|
| ID | SPEC-021 |
| Title | Editing operations and note input |
| Status | **Reviewed (agent)** (not yet approved by the owner) |
| Version | 0.8 |
| Date | 1 Dec 2026 (v0.1, §0 to §7.13); 4 Dec 2026 (v0.2, completed; v0.3, review R5 applied); 5 Dec 2026 (v0.4, consistency revision A-XREF-1); 6 Dec 2026 (v0.5, consistency revision A-XREF-2); 9 Dec 2026 (v0.6, combined re-review R16); 10 Dec 2026 (v0.7, combined engraving consistency pass R24); 12 Dec 2026 (v0.8, consistency revision A-XREF-3) |
| Authoring session | v0.1: `sessions/2026-12-01-A-SPEC-020-editing-operations.prompt.md`, fresh specification agent (interrupted at a usage limit inside §7.13). v0.2: `sessions/2026-12-04-A-SPEC-021b-editing-operations-completion.prompt.md`, a second fresh specification agent, who completed the document from §7.13 (see the change log, §25). |
| Reviewers | R5 (`sessions/2026-12-04-R5-review-SPEC-021.prompt.md`), fresh agent; review in `reviews/SPEC-021-review-R5.md`. Its Blocker and Major findings were applied in v0.3; Minor findings are open (listed in the review). |
| Inventory items covered | NOT-002, NOT-003, NOT-004, NOT-005, NOT-006, NOT-007 (beam commands), NOT-008 (adding articulations), NOT-009 to NOT-013, NOT-014 (applying identified chords only), NOT-015 to NOT-022 (NOT-019 instrument changes, NOT-020 and NOT-022 editing side), NOT-024, NOT-025, NOT-028, NOT-030, NOT-036 to NOT-044 (NOT-043 cue creation only), NOT-046, NOT-047, NOT-048, NOT-049 and NOT-067 to NOT-070 (selection engine only), NOT-050, NOT-051 (entry), NOT-054, NOT-056, NOT-060 (courtesy accidentals under editing, editing side), NOT-062, NOT-065, NOT-066, NOT-073 (ossia creation only), NOT-079, NOT-080, NOT-083, NOT-084 (local meters, editing side), NOT-086 (engine side), ARR-059 to ARR-067 (engine side; ARR-062 to ARR-064 and ARR-066 only as served to SPEC-141), APP-026 (engine side), APP-042 (status data), APP-084, APP-086, APP-088 (timeline-marker commands), PLY-009 (MIDI note input, engine side), PLY-070 (playback-passage creation), CND-054 (condensing commands, engine side), WFP-004, WFP-005, WFP-009 (note-input preferences only). Traced in Appendix A. |
| Depends on | SPEC-001 v0.5 (score data model, Approved (owner), OD-912; *0.8*: was v0.2, Reviewed (agent)); SPEC-020 v0.3 (Reviewed (agent): history, merging, journal), interface I-6 and I-7 answered in §5.8 and §21, `[confirm]`; SPEC-010 v0.3 (Reviewed (agent): subtree and fragment encoding, SPEC-010-R-30, R-31, R-37; this spec's members in §10.7, `[confirm]`); SPEC-141 (not yet written: linked-passage interface, §19.1, `[confirm]`). |

## 0. Summary for the owner (plain language)

This document says **exactly what every editing command does to the music**: how notes are entered and changed, what happens to the following music when a note gets longer or is deleted, how copy and paste behave, what a time-signature change does to the bars after it, how transposition chooses spellings, how lyrics and chord symbols are typed, and how your **linked passages** follow each other.

The main choices, and why:
1. **Every command is one complete, undoable step**, and it is worked out without the screen, so it can be tested automatically thousands of times. A command either succeeds completely or changes nothing and tells you why in plain words.
2. **Bars keep their length.** By default, typing or lengthening a note overwrites what follows (as in most notation programs); an **Insert** mode pushes later music along instead. Nothing ever silently falls off the end of the score.
3. **One rhythm-writing engine** decides how a duration is written (split at barlines and beats, tied, rests grouped to show the beat), following the conventions in Elaine Gould's *Behind Bars*. Paste across barlines, time-signature changes, Insert mode and "Regroup rhythms" all use it, so they all write rhythms the same way.
4. **A note that you still see as "the same note" keeps its identity** when you change its pitch or length. Slurs, lyrics, articulations, linked passages and your own layout adjustments stay attached to it.
5. **Spelling is musical.** Typed letters follow the key; MIDI input is spelled from the key and the surrounding notes; transposition keeps intervals exact; respelling acts on what you see (written or concert pitch).
6. **Linked passages** follow your categories (rhythm, durations, articulations, dynamics, slurs and other markings). Each change is copied **in the same undo step**. Notes you changed by hand in a follower are remembered as "your own" and never overwritten until you Re-sync. Where the program cannot follow a change safely (for example, a tuplet that doesn't fit the follower), it **refuses with a message** instead of guessing.

Questions for you are in §24.

---

## 1. Scope and non-goals

### 1.1 Scope
This specification defines, independently of any user interface:
- the **command model**: how a user action becomes one SPEC-001 transaction, the processing pipeline, identity preservation, errors;
- the **selection model** (single, list, range; selection filter; selection after an edit);
- **note input** semantics: the input state, step-time entry (overwrite and insert), re-pitch, MIDI step-time, real-time recording (later milestone), durations, rests, accidentals, intervals, chords, voices, ties, tuplets, grace notes, percussion and tablature entry;
- the **rhythm notation engine** that writes a duration stream as notes, rests and ties under a meter;
- editing existing music: changing durations, deleting, time-shifting, voices (exchange, move), regrouping rhythms, beam commands;
- **copy, cut and paste**, including partial bars, several staves and filtered paste;
- **bar and meter operations**: insert, append, delete, split, join, irregular bars, time-signature changes with re-barring, key and clef changes, removing empty trailing bars, unrolling repeats;
- **transposition** (chromatic, diatonic, by key, by octave), **enharmonic respelling** and automatic spelling;
- **explode and implode**, **slash notation**;
- **chord-symbol entry** (grammar, navigation) and **realisation**;
- **lyric entry** (syllables, hyphens, extenders, verses, elisions, copy lyrics);
- **text, dynamics, tempo and rehearsal-mark entry**;
- **lines and spanners** (creation, extension, deletion) and attachment commands;
- **linked staves** (standard notation plus tablature);
- **linked passages**: creation, propagation by category, "your own" differences, Re-sync, Unlink, bar edits;
- instrument changes and the minimum score-setup operations the edit layer must provide;
- how each command decomposes into SPEC-001 primitives (§21);
- performance targets and test obligations.

### 1.2 Non-goals (and where they go)
| Not defined here | Belongs to |
|---|---|
| Undo/redo stack policy, merging of consecutive typing into one step, the journal, autosave, recovery | SPEC-020 (this spec states the interface it assumes, §5.8) |
| File format, including the on-disk form of clipboard fragments | SPEC-010 (interface assumed, §10.7) |
| Keyboard shortcuts, menus, palettes, Properties panel, mouse gestures, the visual note-input cursor, the on-score linked-passage bracket | SPEC-092 to SPEC-096, SPEC-141 `[confirm numbering]` |
| Drag editing of positions on the page (layout offsets) | SPEC-091 (canvas) and SPEC-03x (layout overrides are SPEC-001 §5.13.6 data) |
| Editing on condensed staves (which real note a click means; the a2 question; voice-to-player routing) | SPEC-083 (this spec only assumes clicks resolve to real model IDs, CR "Editing") |
| Find and Select criteria dialog and saved filters | SPEC-023 / SPEC-096 `[confirm numbering]`; the selection engine it drives is here (§6) |
| Big Band Harmony generation, chord identification algorithm | SPEC-14x (they *apply* their results through §5 commands) |
| Playback meaning of anything (swing, articulations, fermatas, grace-note timing) | SPEC-06x |
| Beam, stem, accidental and rest-position *display* | SPEC-03x (derived; only overrides are edited here) |
| MusicXML and MIDI import | SPEC-012, SPEC-013 (they may reuse the rhythm notation engine, §8) |

**Numbering note:** following the coordinator's correction (1 Dec), this is SPEC-021 to match `ROADMAP.md`. Undo, transactions, the journal and recovery are SPEC-020; the native format is SPEC-010. `ROADMAP.md` lists SPEC-023 (selection, clipboard, Find and Select) and SPEC-141 (linked passages) separately; by commission, the selection model, copy and paste, and the *editing behaviour* of linked passages are specified here, and those later specs should build on this one (their UI, dialogs and panels) rather than redefine it `[confirm]`. (The session prompt file keeps its original name, `…-A-SPEC-020-editing-operations.prompt.md`.)

---

## 2. Inputs used

**Owner requirements (permitted inputs):**
- `inputs/user/2026-11-14 Requirements (authoritative).md` [REQ]: "Defined Linked Musical Passages" (whole section); "Automatic courtesy accidentals" ("Automatically update courtesy accidentals when notes are edited"); "Composition Timeline" ("Markers must remain correctly positioned when measures are inserted, deleted, or rearranged"); "Built-in chord identification"; Performance ("Faster … editing"; "Reduce unnecessary engraving recalculations").
- `inputs/user/2026-12-01 Jubelle Next - Begin the Independent Development Process.md` [BR]: §1, §3 ("Note entry and editing", "Selection, copying, pasting, undo, and redo", "Workflow profiles"), §7 ("Editing operations"; "Note entry and editing interface"), §8 (benchmarks for note entry, editing, undo).
- `inputs/user/2026-12-01 Owner messages (verbatim).md` [OM].
- `inputs/screened/feature-brief.md` [FB], sections F, P, Q, T, U, W, Y, AF, AG (cited by letter).
- `inputs/screened/condensing-requirements.md` [CR], section "Editing".
- `inputs/screened/big-band-harmony-requirements.md` [BBH] §1, §2.10 (spelling).
- `FEATURE_INVENTORY.md` [INV] (draft 1).
- `specs/SPEC-001-score-data-model.md` v0.2 [M] (cited by requirement ID; v0.2 kept the v0.1 numbering and added R-208 to R-218 and INV-051, which this version cites where relevant).
- `specs/SPEC-020-undo-journal-recovery.md` v0.3 (Reviewed (agent)) [U]: the history, merge keys and editing sessions (SPEC-020-R-14 to R-25), and its interface table items I-6 and I-7 (§21 of this document states the side this specification provides).
- `specs/SPEC-010-native-project-format.md` v0.3 (Reviewed (agent)): cited only for the subtree and clipboard fragment encoding (SPEC-010-R-30, R-31, R-37; §10.7, `[confirm]`).
- `architecture/ARCHITECTURE.md` [ARCH] §5.2, §5.3, §6; `architecture/BENCHMARKS-AND-TESTING.md` [BT] (B-NOTE, B-EDIT-1..3, property tests); `ROADMAP.md` M02, M13.

**Public literature (facts and conventions restated in our own words):**
- Elaine Gould, *Behind Bars: The Definitive Guide to Music Notation* (Faber Music, 2011) [Gould]: conventions for writing durations so that the beat and the half-bar are visible; rest grouping; ties; tuplets; grace notes; enharmonic spelling; lyrics (syllabification, hyphens, extenders, melismas, elisions); chord symbols; transposing parts; slash notation.
- Kurt Stone, *Music Notation in the Twentieth Century* (Norton, 1980) [Stone]: cross-check of rhythm-grouping and spelling conventions.
- Gardner Read, *Music Notation: A Manual of Modern Practice* (2nd ed., 1969) [Read]: cross-check.
- Fred Lerdahl and Ray Jackendoff, *A Generative Theory of Tonal Music* (MIT Press, 1983) [GTTM]: the metrical hierarchy (strong and weak beats at nested levels), used for the rhythm notation engine (§8).
- David Temperley, *The Cognition of Basic Musical Structures* (MIT Press, 2001) [Temperley]: the "line of fifths" model of pitch spelling, used for MIDI-input spelling (§12.6).
- David Meredith, "The ps13 Pitch Spelling Algorithm", *Journal of New Music Research* 35(2), 2006 [Meredith]; Elaine Chew and Yun-Ching Chen, "Real-Time Pitch Spelling Using the Spiral Array", *Computer Music Journal* 29(2), 2005 [Chew–Chen]: background on context-window pitch spelling (cited for the approach; no code used).
- Mark Levine, *The Jazz Theory Book* (Sher Music, 1995) [Levine]: chord-tone content of chord-symbol qualities and the usual omission of the natural eleventh on major and dominant chords (§14.5).
- W3C Music Notation Community Group, *MusicXML 4.0*: lyric syllabic types (single, begin, middle, end), harmony kinds; used for vocabulary and interchange compatibility only.
- W3C *SMuFL* 1.4: glyph names, where a specific symbol is meant.
- MIDI Association, *MIDI 1.0 Detailed Specification*: note-on/note-off and velocity semantics for MIDI note input.
- Gamma, Helm, Johnson, Vlissides, *Design Patterns* (1994): the command pattern (§5).

**Black-box statements** about other notation programs are general, user-level observations of how common notation programs behave, labelled "(black-box)". No source code of any notation program and no description of any program's internal structures was used. Where the owner asked for a "familiar workflow" (FB U, P), the behaviour is described in our own words as a configurable preference, not as a copy of any program.

---

## 3. Design principles (the reasoning behind the design)

**E1. Commands are pure functions; the transaction is the only way to change music.** [ARCH §5.2; M R-168 to R-173.] A command reads one immutable snapshot plus its parameters (the selection, the input state, user options) and produces a list of SPEC-001 primitives, a new selection and a new input state. It never touches the document directly. This makes every command testable without a UI and makes undo exact (SPEC-001-R-172).

**E2. One user action, one transaction, one undo step.** [M R-173; FB AF "each edit is copied in the same undo step"; ARCH-R-14.] Follow-on work (rest tidying, deletion policies, linked-passage propagation, string assignment repair) is added to the *same* transaction.

**E3. Fixed bar lengths by default; time-shifting only on request.** Most edits in common notation programs (black-box) keep every bar's length: a longer note overwrites what follows; deleting a note leaves a rest. This is safe for ensemble music, where the other staves would otherwise go out of alignment. Insert mode and "delete time" are explicit (§7.3, §9.3).

**E4. Write rhythms by the meter.** [Gould: durations are written so that the beat structure stays readable; GTTM metrical hierarchy.] A single rhythm notation engine (§8) turns sounding durations into notated values, ties and rests. Every command that has to *re-write* rhythms uses it; commands that only *change* one value write exactly what the user asked for.

**E5. Preserve identity for what the user perceives as the same object.** [M R-156, R-157, P3.] A note whose pitch or duration changes keeps its ID; an event split by a barline keeps its ID in its first fragment. Anchors (slurs, lyrics, linked-passage correspondence, own-edit marks, layout overrides, proofread dismissals) therefore survive edits.

**E6. Never guess silently; refuse with a reason.** [FB AG "refused with a message, never guessed"; FB U "Do not invent my decisions"; ARCH P9.] When a command cannot do what was asked (a tuplet would cross a barline; paste would split a tuplet; a link cannot follow), it fails as a whole, with a plain-language message naming the place, or it asks before it starts. Where a command must infer something (e.g. a pitch for a new note in a linked follower), the result is visibly flagged.

**E7. Concert pitch is the truth; the user edits what they see.** [M R-056, R-055.] Pitch input, respelling and transposition read and write the pitch *as displayed* (written or concert, depending on the layout) and convert exactly through the instrument's spelled interval.

**E8. Edits are layout-independent unless they say otherwise.** [M R-114.] Every command declares itself *music*, *layout* (stored only in the active layout) or *style*. An edit in a part changes the shared music.

**E9. Profiles change bindings and preferences, not semantics.** [FB P; WFP-009.] Workflow profiles bind keys to the commands defined here and choose among the *input preferences* listed in §7.12. A profile can never introduce a different meaning of "delete" or "paste".

**E10. Fast enough to feel instant.** [BR §8; BT B-NOTE.] Commands do work proportional to the region they touch, never to the score size (§22).

---

## 4. Concepts and definitions

| Term | Definition |
|---|---|
| **Command** | A named, parameterised editing operation (e.g. `note.enterPitch`, `paste`, `bars.insert`). It has a stable command ID used by the command registry (ARCH §6), profiles, scripting and Report a Bug. |
| **Proposal** | The output of a command's core: primitives + new selection + new input state + messages. A proposal becomes a transaction when the pipeline (§5.2) completes. |
| **Edit class** | `music` (changes shared music), `layout` (changes one layout's data), `style`, `metadata`, `view` (no document change: selection, caret, input state). |
| **Selection** | Application view state describing what the next command acts on (§6). Kinds: none, single, list, range. |
| **Caret** | The note-input position: (flow, staff, voice, Position) plus input state (§7.1). Exists only while note input is active. |
| **Voice stream** | The contents of one voice of one staff over a time span, flattened into an ordered list of *segments* (§8.1). The input to the rhythm notation engine. |
| **Segment** | A span [onset, onset + length) of a voice stream with a payload: a sounding chord (notes with pitches and attachments), a rest, a space, or an **atomic block** (a tuplet or two-note tremolo that must not be divided). |
| **Rhythm notation engine** | The function `notate(stream, bar map, meter map, options)` → voice items, defined in §8. |
| **Overwrite** | Time-preserving editing: content written at a time replaces what was there in the same voice; nothing moves. |
| **Insert (time-shifting)** | Content written at a time pushes later content of the same voice(s) later, up to the **ripple boundary** (§9.3). |
| **Ripple boundary** | The point at which time-shifting stops: the end of the flow, or the end of the first sufficient rest (§9.3). |
| **Fragment** | A self-contained copy of part of a score made by Copy or Cut (M R-164), with a shape (range or list) and provenance (§10). |
| **Destination** | Where a paste lands: (flow, first staff, start Position, voice mapping). |
| **Implicit rest** | A rest created by a command as a side effect (filling the gap after a shortened note, the remains of a deleted note). Distinguished from an **explicit rest** entered by the user in the same command (§8.5). |
| **Displayed pitch** | The pitch as the active layout shows it: concert pitch in a concert-pitch layout; written pitch (with spelling override, octave lines applied) otherwise (M R-055, R-086, R-111). |
| **Linked-passage group, leader, follower, correspondence, own-edit mark** | As SPEC-001-R-131. |
| **Sync category** | One of `rhythm` (note positions and rhythms), `durations`, `articulations`, `dynamics` (dynamics and expression markings), `markings` (slurs, ties and other markings) [REQ Linked]. |
| **Propagation** | Computing and adding the follower primitives that follow a leader change (§19.4). |

---

## 5. Command architecture

### 5.1 Command contract
**SPEC-021-R-001** Every editing command MUST be registered with: a stable command ID; a plain-language name used as the undo-step label (e.g. "Add staccato", "Paste", "Change time signature") [M R-171; ARCH-R-14]; its edit class (E8); its parameters with defaults; and an **enabled predicate** over (snapshot, selection, input state) that is cheap (≤ 50 µs, §22) so menus and toolbars can grey out unavailable commands.

**SPEC-021-R-002** A command's core MUST be a deterministic function of (snapshot, selection, input state, parameters, user preferences). It MUST NOT read the clock, random sources, the layout's positions, or the writer's working state. The same inputs MUST give byte-identical proposals, including allocated IDs (M R-201 item 5). *Exception:* real-time MIDI recording (§7.11) receives timestamps as parameters.

**SPEC-021-R-003** A command that produces no document change (e.g. "Add staccato" to notes that all already have one) MUST NOT create a transaction or an undo step; it MAY update the selection or show a status message.

**SPEC-021-R-004** Commands MUST act on the **music**, never on the presentation: when the user acts on an element shown in a condensed staff, a cue, or a mirror (tablature) staff, the application resolves it to the real model object first (CR "Editing"; M R-020, R-089). Cue notes are not editable as notes; selecting one and pressing an editing key MUST report "Cue notes follow their source; edit them in [source instrument]" and do nothing.

### 5.2 Processing pipeline
**SPEC-021-R-005** Every music-class command MUST be processed in this order, inside one SPEC-001 transaction (M R-170, R-173):

0. *(0.4, A-XREF-1; SPEC-141-R-54, §20.3 item 18)* **Link pre-step** (Cut ~~only~~, *(0.6, R16; SPEC-141-R-107 (b), §20.3 item 19, C-141-08)* and a range Delete while the selection filter's linked-passage category is on): every linked passage wholly contained in the Cut *(0.6)* or in that Delete's range is removed from its group, with group repair (SPEC-141-R-15), before the core runs, so that the rests the Cut *(0.6)* or the Delete leaves are neither propagated nor marked own. *(0.6)* Which passages a range Delete "takes in" (proposed: those contained, as for a Cut) stays `[confirm]` SPEC-141 C-141-08 (a). With the category off (the default, SPEC-023-R-165) a range Delete has no pre-step and leaves every link in place (SPEC-141-R-107).
1. **Core**: the command's own primitives (sections 7 to 20).
2. **Rhythm tidy** (§8.5): consolidation of implicit rests and removal of empty secondary voices in the voices the core touched.
3. **Reference repair**: the SPEC-001 deletion policies (M R-161, R-162, R-209, R-211) for every deleted object, plus the edit-level repairs in this spec (ties whose ends no longer meet, §7.8; string assignments made invalid, §18; written spelling overrides made invalid, M R-055; lyric extenders and spanner ends, §17.4).
4. **Linked-passage propagation** (§19.4), for every link group whose leader passage intersects the regions touched by steps 1 to 3.
5. **Repair of the propagated primitives** (steps 2 and 3 again, limited to follower regions). Propagation does not cascade: a follower change never triggers a further propagation (§19.4, SPEC-021-INV-07).
6. **Validation** (M R-180). On failure, the whole transaction is discarded and the error reported (M R-179); the document, selection and input state are unchanged.
7. **Commit**, producing the change set (M R-171, R-176) with the command's label.

*Reasoning:* a fixed order makes results reproducible and lets each stage be tested alone. Propagation runs after repair so followers see a consistent leader.

**SPEC-021-R-006** Layout-class commands (breaks, element offsets, staff visibility per layout, keep-my-position locks; *(0.8, A-XREF-3)* bars-per-system ranges ("Measures per system N"; a new range clips older ones) and keep-together ranges and width factors ("Stretch"), M R-117; staff visibility ranges and system visibility overrides, M R-120; these commands' own definitions are `[confirm]` for the layout-editing interface specification) MUST skip steps 2, 4 and 5, and MUST write only to the active layout's data (M R-114, R-121).

### 5.3 Identity preservation
**SPEC-021-R-007** Commands MUST preserve object IDs according to these rules (E5; this is the per-command identity rule that SPEC-001-R-209 delegates to the editing specification):

| Situation | Rule |
|---|---|
| Pitch, spelling, notehead, tie, accidental override or any property of a note changes | the note keeps its ID (`Set`) |
| An event's notated value, dots, beam mode, stem, visibility changes | the event keeps its ID |
| An event is **split** into fragments (at a barline, a beat, an insertion point) | the **first** fragment keeps the ID and the event-level attachments that belong to the attack (articulations, ornaments, lyrics, dynamics hosted on it, arpeggio, grace groups *before*); the **last** fragment receives grace groups *after*, the notes' outgoing ties (`tie forward` moves to the corresponding note of the last fragment) and the ends of spanners that ended on the original; fragments are joined by ties (notes) or simply adjacent (rests) |
| Several tied events are **merged** into one (Regroup rhythms, Join bars) | the first keeps its ID and attachments; attachments of the others that are not attack-related (fermata on the last, spanner ends) move to the merged event; attack-related attachments on non-first events are **dropped and reported** (they had no meaning under a tie) |
| A note moves to another voice or staff (move to voice, explode, implode) | a note moved as a whole keeps its ID when it is the only note leaving its chord and the destination receives exactly one copy; otherwise copies get fresh IDs |
| A bar is re-barred (meter change, §11.6) | existing bar IDs are reused in order for the new bars, new IDs allocated for extra bars, surplus bars deleted after their anchors are moved (§11.6.4) |
| Paste, duplicate, explode copies, realise | fresh IDs (M R-164) |

**SPEC-021-R-008** Every time-anchored item whose musical time is unchanged by a command MUST keep its (bar ID, offset) or, if its bar is re-barred, be re-anchored to the Position with the same flow time (M R-038, R-039). *Reasoning:* the owner's timeline, condensing and linked-passage anchors must stay with the music [REQ Timeline; CR "Editing"].

### 5.4 Edit targets in transposed and concert views
**SPEC-021-R-009** Any command that takes a pitch from the user (typed letter, MIDI key, interval, fret, respelling) MUST interpret it as a **displayed pitch** of the staff in the active layout and convert it to concert pitch exactly ~~with the instrument's spelled interval~~ *(0.7, R24; SPEC-040 C-040-01)* by SPEC-040-R-33's inverse derivation (the instrument's spelled interval combined with the written key's enharmonic adjustment, M R-004, R-056, R-111), and with active octave lines removed (M R-086). The result's written spelling MUST equal what the user entered: if the derived written spelling would differ (e.g. because the layout's enharmonic policy prefers another spelling of the written key), the command MUST store a written spelling override (M R-055).

**SPEC-021-R-010** Commands that report pitches in messages MUST use the displayed pitch and say which ("written C5 (sounds B♭4)").

### 5.5 Messages and errors
**SPEC-021-R-011** A command failure MUST produce a SPEC-001 error code (M R-179) plus an **editing reason code** from the table below, a location (bar number and beat as displayed, staff name) and a plain-language message with a suggestion. No IDs or technical text may appear (M R-158; FB Y).

| Reason code | When | Example message |
|---|---|---|
| `X-TUPLET-CROSSES-BAR` | a re-barring, paste or insert would make a tuplet cross a barline (M R-043) | "The triplet in bar 12 would cross the new barline. Change or remove the triplet first, or choose 'Fill the end of the bar with rests'." |
| `X-SPLITS-ATOMIC` | an edit would cut through a tuplet or a two-note tremolo | "This would cut the quintuplet in bar 8 in two." |
| `X-NOT-NOTATABLE` | a duration cannot be written with the allowed values and dots | "That length can't be written as one note; enter it as tied notes." |
| `X-NO-TARGET` | nothing to act on (no next note to tie to, no chord to add to) | "There is no next note at the same pitch to tie to." |
| `X-STAFF-KIND` | content not allowed on the destination staff (M INV-020) | "Drum notes can't be pasted onto the Trumpet staff; 12 notes were left out." (partial: see R-012) |
| `X-INACTIVE-INSTRUMENT` | content would go to an instrument that is not active (M INV-006) | "Bar 30: the player is holding the Flute here. Add an instrument change first." |
| `X-STRUCTURE` | a bar operation would break repeat, volta or jump structure (M INV-035 to INV-037) | "Joining bars 16–17 would remove the start of the 2nd ending." |
| `X-LINK-REFUSED` | a linked follower can't follow (§19.6) | "Trumpet 3 can't follow this change: its bar 5 has a tuplet where Trumpet 1 doesn't. The change was not made. Unlink Trumpet 3 or change it first." |
| `X-RANGE-LIMIT` | a pitch outside C−1…G9 (M INV-025) or alteration beyond ±3 | "That note would be below the lowest possible pitch." |
| `X-VOICE-LIMIT` | voice number above the usable maximum (M R-046, Q-03) | "This staff already uses 4 voices." |

**SPEC-021-R-012** Commands that act on many targets (paste, transpose, add articulation to a selection) MAY complete **partially** only where this spec says so explicitly (e.g. paste of drum notes onto a pitched staff, R-101 in §10). Partial completion MUST be reported with counts and the first five locations, and the report MUST be available afterwards from the undo step's details `[confirm]` (SPEC-020 history entry details).

### 5.6 Selection and input state after a command
**SPEC-021-R-013** Each command MUST define its resulting selection and caret. Default rule: after an edit, select the edited or created musical object(s); after a delete, select the rest(s) or the position left behind; after paste, select the pasted range. When undo or redo restores a document state, the selection that was current before (undo) or after (redo) the command MUST be restored, provided its IDs exist `[confirm]` (SPEC-020 stores the before/after selection with each history step).

### 5.7 Commands on parts and layouts
**SPEC-021-R-014** All music-class commands MUST be available in every layout (full score, part, custom layout) and MUST change the shared music (M R-114). A command that would change music *outside* the active layout's players (e.g. inserting bars, which affects every staff, M R-028) MUST be allowed, and its message MUST say so the first time per session ("Bars were inserted in the full score and every part").

### 5.8 Interfaces assumed with SPEC-020 and SPEC-010 `[confirm]`
**SPEC-021-R-015** This specification assumes from SPEC-020:
- (a) SPEC-020 owns the history: it receives each committed change set with its label and the selection before and after (R-013);
- (b) SPEC-020 MAY **coalesce** consecutive transactions into one history step only for command families that this spec marks *coalescible*: typing characters into one text item or lyric syllable, nudging one element repeatedly with arrow keys within 1 s, and consecutive changes to one Properties field (one step per field editing session, ended as SPEC-020-R-22; this row is not yet in SPEC-020-R-23's default table and is requested from SPEC-020 through its merge-key mechanism, SPEC-020-R-21, `[confirm]`, review R5 M9); note entry is **not** coalescible (each entered note or rest is one undo step, as in common notation programs, black-box);
- (c) a **scratch transaction** facility for previews (drag, Big Band Harmony preview, linked-passage creation preview) that is never journalled and never enters history (ARCH §6 canvas "live preview against a scratch transaction");
- (d) every committed transaction is journalled before the next command is processed, with no command-level involvement.

**SPEC-021-R-016** This specification uses SPEC-010's serialised **fragment** package (SPEC-010-R-31: `role: "fragment"`, `fragment/fragment.json` in the subtree encoding of SPEC-010-R-30, `fragment/provenance.json`, assets) for the clipboard, so that copy and paste between documents and between application instances is exact; the members this specification adds to the provenance are defined in §10.7 (R-107). *(Amended in review R5, M8: v0.2 described its own layout.)*

---

## 6. Selection model
*Inventory: NOT-028, NOT-049, NOT-067 to NOT-070 (engine), APP-042 (status data).*

### 6.1 Kinds of selection
**SPEC-021-R-017** A selection MUST be exactly one of (M R-166):
- **none**;
- **single**: one element ID (a note, an event, an attachment, a spanner, a bar, a frame item, a timeline marker…);
- **list**: an ordered set of element IDs of any kinds (Ctrl/Cmd-click in common programs, black-box), with an **anchor element** (the last one added);
- **range**: (flow, start Position, end Position, ordered set of staff IDs, filter). Start and end are **event boundaries** in the union of the selected staves' voices; a range whose start and end are bar starts is a **bar range**, and a bar range covering every staff of the flow is a **system range**.

*Reasoning:* the three kinds match how musicians think: "this", "these", and "this stretch of music in these instruments". A range is defined by time, not by element lists, so it stays meaningful after edits that create or delete elements inside it.

**SPEC-021-R-018** A range's elements MUST be enumerated (M R-166) in time order, then staff order, then voice, then pitch (low to high), and MUST include: events and notes whose onset lies in [start, end); grace groups attached to those events; attachments hosted on them; staff-position attachments at positions in [start, end) on the selected staves; system-position attachments in [start, end) **only if** the range includes the top staff of the layout's system-item staves (M R-112) `[confirm]`; spanners whose start lies in the range (and, for "fully contained" queries, whose end lies in the range too).

**SPEC-021-R-019** Range enumeration MUST NOT include: cue content (derived), mirror staves (their source is used instead), layout-only frame items, timeline markers, or playback passages, unless the filter asks for them explicitly.

### 6.2 Selection filter
**SPEC-021-R-020** A range MUST carry a **filter** with: a set of voices (1–8; default all), and a set of element categories (~~default all~~ *(0.5, A-XREF-2; SPEC-023 review R9 M5, SPEC-023 C-03)* default: every category **except** the three opt-in categories breaks and layout spacers, playback passages and linked-passage markers, which a range admits only while the user has turned them on, as SPEC-023-R-165 defines and in line with R-019; this is the default of owner question DN-38 (SPEC-023 Q-23-16), which stays open): notes and rests; grace notes; articulations and ornaments; dynamics and hairpins; slurs; ties (as a property of notes: excluding ties means copy/paste and delete leave ties alone); other lines; staff text and expressions; system text, tempo and rehearsal marks; chord symbols and fretboard diagrams; lyrics; fingering and string numbers; breaks and layout spacers (layout data); playback passages; linked-passage markers. [FB W "a selection filter (which voices and element types a range includes)".]

**SPEC-021-R-021** The filter MUST be a property of the selection session (application view state, kept per document window across selections until changed) and MUST be honoured by copy, cut, delete, paste-from-this-selection, transpose (only notes and chord symbols are affected anyway), and the Find and Select engine.

### 6.3 Building and extending selections
**SPEC-021-R-022** The engine MUST provide these selection operations as pure functions (snapshot, selection) → selection, so profiles and UI can bind them:
- select single element; add to / remove from list; toggle;
- extend range to an element or position (Shift-click, black-box); extend by one event, one beat, one bar, to the start or end of the bar, system, flow (time extension) and by one staff up or down (staff extension);
- select bar(s) of a staff; select all in staff; select the whole flow; select all;
- **select similar**: all elements of the same kind (and subkind: e.g. "staccato", "mf", "slur") in the whole score, in the same staff, or within the current range [FB W, black-box baseline];
- convert range → list (all filtered elements) and list → range (the smallest range covering the list's events on their staves);
- **Find and Select** engine: given criteria (element kind, instrument, staff, voice, pitch range written or sounding, duration range, articulation or marking kind, bar range or current selection) combined by AND, return the matching elements as a list selection, a count without selecting, and the combination modes add, replace, subtract, intersect [FB W; NOT-067, NOT-068]. The dialog, saved filters and right-click entries are UI (SPEC-023/SPEC-096).

**SPEC-021-R-023** Range boundaries MUST snap to event boundaries: extending a range by "one event" moves the end to the next event end in the union of selected voices that pass the filter; a range never starts or ends inside an event or an atomic block (tuplet or tremolo container) unless the range lies entirely inside that block. *Reasoning:* a range that cut a note in two would make copy and delete ambiguous.

### 6.4 Selection after edits
**SPEC-021-R-024** After every committed transaction (including undo and redo), the current selection MUST be **remapped** against the new snapshot: deleted IDs are removed from single and list selections; a single selection whose element was deleted becomes the element that replaced it at the same time (e.g. the rest left behind) or none; a range keeps its bar IDs and offsets (clipped to surviving bars; if all its bars are gone, it becomes none). A remapped list that becomes empty becomes none. On **undo and redo**, the selection stored with the history step (SPEC-020-R-06, R-07: *selection before* on undo, *selection after* on redo) first replaces the current selection, and the remapping above is then applied to it, so it refers only to live objects (SPEC-021-INV-10). *(Order stated in review R5, M9.)*

### 6.5 Status data
**SPEC-021-R-025** For any selection the engine MUST provide a description for the status bar (APP-042): kind and count ("3 notes, 1 rest"), and for a single note its displayed pitch, duration, voice, bar and beat ("Trumpet 1 · written E5 (sounds D5) · quarter · voice 1 · bar 12, beat 3"). This text is plain language, without IDs.

---

## 7. Note input
*Inventory: NOT-002, NOT-003, NOT-004, NOT-005, NOT-006, NOT-021, NOT-024, NOT-025, NOT-036, NOT-086, APP-026, PLY-009; WFP-004, WFP-005, WFP-009 (preferences).*

### 7.1 Input state
**SPEC-021-R-026** Note input MUST be modelled as a headless **input state machine** in the edit layer (ARCH §6 "input state machine in `edit`"). The input state MUST contain:
- `active` (on/off) and `mode`: `step-overwrite` (default), `step-insert`, `repitch`, `realtime` (later milestone);
- the **caret**: flow, staff, voice (1–8), Position;
- the **current duration**: notated value and dots (0–4) (M R-035);
- the **tuplet context**: a stack of open tuplets the caret is inside, with the remaining space in each;
- `graceMode`: off, or (before|after, acciaccatura|appoggiatura, notated value);
- `chordMode` flags: whether the next pitch adds to the last-entered chord (set by the "add to chord" command variant);
- pending modifiers for the **next** entered event: accidental (when the profile's accidental target is "next note", §7.12), tie (tie the next note to the previous), dot change, articulation set, `rest` flag;
- open spanners being built by entry: slur in progress, hairpin in progress, octave line in progress (each a spanner ID whose end follows the caret);
- the **octave reference**: the displayed pitch of the last entered or selected note on this staff (for letter-name octave choice, §7.4);
- for lyrics, chord symbols and text: the sub-mode and the item being typed (§14, §15, §16).

**SPEC-021-R-027** Starting note input MUST place the caret at: the selected event's onset (single or list selection: its first event), the start of a range, or, with no selection, the first bar shown in the current view on the first staff `[confirm]` (UI supplies "first visible bar"). The voice is the selected event's voice, else voice 1. The current duration is the selected event's notated value, else the last duration used in this document, else a quarter.

**SPEC-021-R-028** Caret movement commands MUST be: next/previous event (in the caret's voice), next/previous bar, next/previous staff (keeping the time, moving to the event that contains the caret's time in the target voice), and voice change (§7.7). Moving the caret MUST NOT change the document.

### 7.2 Step-time entry (overwrite)
**SPEC-021-R-029** In `step-overwrite` mode, entering a pitch (or rest) with current duration D at caret time t in voice v MUST:
1. if t is inside a tuplet context, apply §7.9 rules;
2. compute the span [t, t + D') where D' = D scaled by the enclosing tuplet ratios;
3. **overwrite** that span in voice v: events (or parts of events) of voice v that lie in the span are removed; an event that starts before t and overlaps the span is **shortened** to end at t (its remainder dropped); an event that starts inside the span and ends after it has its **tail kept** as rests (the sounding note does not survive partially overwritten: its remainder becomes an implicit rest, because a note's identity is its attack) `[confirm]`; a **tie chain** counts as one sound for this rule: when the span overwrites the attack of a chain, every later event of the chain that lies after the span also becomes an implicit rest, so the remainder never re-attacks (review R5, M11);
4. if t + D' crosses one or more barlines, split the new event at each barline into tied fragments written by the rhythm notation engine (§8) — a rest is split without ties — and continue overwriting in the following bars;
5. if the span would reach beyond the end of the flow, the entered value is **shortened** to end at the end of the flow and the user is told ("Shortened to fit the last bar; add bars to continue") `[confirm]` (alternative: append bars automatically, Q-21-02);
6. if voice v does not exist in the bar, create it: the parts of the bar outside the span become **rests** (preference `secondaryVoiceFill = rests | spaces`, default rests, Gould: when two voices share a staff each voice normally shows its rests while the other plays);
7. advance the caret to t + D' (the next event boundary after the new event);
8. set the octave reference to the entered pitch.

*Reasoning:* overwrite keeps every bar full and every staff aligned (E3); this is also how common notation programs behave by default (black-box).

**SPEC-021-R-030** Entering a value that overwrites **part of an atomic block** (a tuplet or a two-note tremolo that starts before t or ends after t + D') MUST fail with `X-SPLITS-ATOMIC`, unless the block lies entirely inside the span (then the whole block is replaced).

**SPEC-021-R-031** Entering a pitch on a **bar rest** treats the bar rest as a sequence of rests filling the bar (written by §8), then overwrites as above.

### 7.3 Step-time entry (insert)
**SPEC-021-R-032** In `step-insert` mode, entering an event of duration D' at caret time t in voice v MUST **insert** it: the content of voice v from t to the ripple boundary (§9.3) is shifted later by D'; the shifted content is re-barred by the rhythm notation engine (§8), atomic blocks moved whole (`X-TUPLET-CROSSES-BAR` if a moved tuplet would cross a barline); content pushed past the ripple boundary MUST NOT be lost: if the boundary is the end of the flow, bars are **appended** to the flow (in all staves, bar rests elsewhere) to hold it. Other voices and other staves are not shifted unless the preference `insertScope = voice | staff (all voices) | selected staves` says so (default `voice`, `[confirm]`, Q-21-03).

### 7.4 Pitch entry by letter name
**SPEC-021-R-033** Entering a letter (A–G) MUST produce the displayed pitch with that letter and:
- **alteration**: the key signature's alteration for that letter at the caret position on this staff (displayed key: written key on transposed staves, M R-111); then a pending accidental (§7.5) replaces it. The preference `letterUsesBarAccidentals` (default **off**, `[confirm]`) makes the alteration follow an accidental already written on the same letter and octave earlier in the bar instead;
- **octave**: of the two candidates, the letter at or above the octave reference and the letter below it, the one that lies **within three diatonic steps** (a fourth or less, counted by letters) of the reference. Because there are seven letters, the two candidates are d and 7 − d steps away (d = 0 to 6), so exactly one of them is within three steps and no tie can occur; the same letter as the reference (d = 0) gives the same octave. Examples: reference E4, typed B → B3 (three steps down; B4 would be four steps up); reference E4, typed A → A4 (three steps up). When the reference is a **chord**, the reference note is the note entered last; for a chord entered from MIDI or selected rather than typed, its top note `[confirm]`. With no reference (the first note on a staff in this input session), the same rule is applied with the staff's **middle line** under the current clef (displayed) as the reference. *(Rewritten in review R5, M2: v0.2 contained a self-correcting sentence.)*

*Reasoning:* choosing by diatonic step distance (a fourth or less) matches the way musicians hear a letter name as "the nearest one", and is total and deterministic.

**SPEC-021-R-034** Commands MUST exist to move the **last entered or selected** note(s) up or down an octave, and an input preference `octaveModifierOnEntry` (a held modifier key adds an octave up or down on entry, profile-bound) MAY be offered.

### 7.5 Accidentals and pitch adjustment
**SPEC-021-R-035** Accidental commands (double flat, flat, natural, sharp, double sharp; quarter-tone accidentals where the staff allows, NOT-051) MUST set the displayed alteration of the target note(s) while keeping their **letter** and octave. The target is, by preference `accidentalTarget` (§7.12): `next` (pending for the next entered note; Jubelle default `[confirm]`) or `last` (the last entered/selected note; the Finale-style profile, FB P "accidentals apply to the selected note").

**SPEC-021-R-036** "Pitch up/down a semitone" MUST change the semitone pitch by ±1 and choose the new spelling by the **spelling rule for chromatic steps**: moving up, prefer (1) the diatonic letter of the key if the result is diatonic in the key, else (2) a sharp spelling of the same letter if the note's current letter had no flat, else (3) natural of the current letter (removing a flat); moving down, the mirror (flats). When the result would need a double accidental, use the neighbouring letter. *Reasoning:* chromatic lines are conventionally spelled with sharps ascending and flats descending [Gould, spelling of chromatic passages; BBH §2.10 "descending chromatic lines in flats"].

**SPEC-021-R-037** "Pitch up/down diatonically" MUST move the note one letter up or down and take that letter's key-signature alteration (displayed key).

**SPEC-021-R-038** Changing pitch of a note MUST keep its ID, ties (when the tied partner is re-pitched too; see §7.8), articulations and attachments. A pitch change on the first note of a **tie chain** MUST apply to every note in that chain (the chain is one sound).

**SPEC-021-R-232** *(added in review R5, M6; REQ "Automatically update courtesy accidentals when notes are edited"; NOT-060 editing side)* Any command that changes a note's **displayed spelled pitch** (repitch, accidental commands, chromatic or diatonic steps, respell, every transposition, MIDI repitch, linked-passage pitch propagation) MUST, in the same transaction, reset that note's **accidental display override** (M R-054: force-show, force-hide, courtesy parentheses or brackets) to `auto`, because an override chosen for the old pitch has no meaning for the new one and could hide a needed accidental (Gould: cautionary accidentals depend on the surrounding pitches). An explicit accidental glyph set on a microtonal note is kept only if the note's alteration is unchanged. Commands that leave the displayed pitch unchanged (rhythm, voice, octave-line and layout commands; a concert-pitch respell in a transposed layout that leaves the written spelling unchanged) keep the override. Courtesy accidentals of the other notes are derived (M R-154) and need no command. `[confirm]` (C-21-12).

### 7.6 Intervals and chords
**SPEC-021-R-039** "Add interval above/below" with a diatonic number n (2nd to 9th, unison and octave included; FB P "1–8 add intervals above, Shift+2–9 below") MUST add to the target chord a note n−1 diatonic steps above (or below) the chord's **top** (or **bottom**) note, with the key-signature alteration of the new letter (displayed key). A variant with an explicit **quality** (major, minor, perfect, augmented, diminished) MUST produce the exactly spelled interval (M R-004).

**SPEC-021-R-040** "Add pitch to chord" (letter with the add-to-chord variant, or a MIDI note held with the chord) MUST add the pitch to the last entered event **without advancing** the caret; octave chosen nearest to the chord's *last added* note.

**SPEC-021-R-041** Adding a note whose spelled pitch is already in the chord MUST do nothing and report it (M INV-018). Adding a note with the same semitone pitch but a different spelling (e.g. F♯ and G♭) MUST be allowed (unisons of different spellings are legitimate in close voicings).

**SPEC-021-R-042** Entering a pitch onto an existing chord in `step-overwrite` mode replaces the whole chord (R-029). Deleting a note from a chord is §9.2.

### 7.7 Voices
**SPEC-021-R-043** Switching the caret to voice v (1–8; usable maximum per Q-03 of SPEC-001, at least 4) MUST NOT change the document. The first entry in voice v of a bar creates the voice per R-029 step 6. Secondary voices MUST get default stem directions (odd voices up, even down) as derived display (SPEC-03x); entry does not store a stem override.

**SPEC-021-R-044** Entry in voice ≥ 2 MUST NOT change voice 1.

### 7.8 Ties
**SPEC-021-R-045** "Tie" with a note or chord selected (or the last-entered event in input mode) MUST:
- for each selected note, find the **tie target**: a note with equal semitone pitch (M INV-026) in the event of the **same voice** that starts exactly where the note's event ends (crossing a barline as needed); if none, in **another voice of the same staff** at that time (M R-057 allows cross-voice ties); set `tie forward` (M R-054);
- in input mode, if no target exists, **enter** a new event with the current duration at the caret containing the same pitches and tie to it (common behaviour, black-box: "tie" extends the note);
- if no note of the selection has a target and not in input mode, fail with `X-NO-TARGET`.

**SPEC-021-R-046** Pending tie (R-026): the next entered note(s) are tied from the matching pitches of the previous event.

**SPEC-021-R-047** "Laissez vibrer" MUST set `tie forward = laissez-vibrer` on the selected notes.

**SPEC-021-R-048** "Tie into ending" MUST, for selected notes at the start of a volta other than the first, set `tie-from-elsewhere` (M R-054) when a note of the same pitch ends at the end of the bar before the first volta of the group. This answers SPEC-001 Q-15 provisionally `[confirm]`: the source note keeps its normal tie into the first ending; the later endings' notes carry the incoming flag; playback treats the flagged note as a continuation when reached from that bar (SPEC-06x).

**SPEC-021-R-049** After any command, a tie whose source and target no longer satisfy M INV-026/INV-027 (pitch changed on one side, events no longer adjacent) MUST be **removed** in the reference-repair stage (R-005 step 3), except that re-pitching a note re-pitches its whole tie chain (R-038), so ordinary re-pitching never breaks ties.

### 7.9 Tuplets
**SPEC-021-R-050** "Create tuplet a:n" (a actual in the time of n normal; presets 3:2, 5:4, 6:4, 7:4, 2:3, 4:3, and custom) applied to an event of duration D (or at the caret with the current duration D in input mode) MUST:
1. require the event to lie within one bar and not be part of another atomic block except as a nested member (nesting is allowed to SPEC-001-R-042's limit);
2. set the tuplet's **unit** = D / n; fail with `X-NOT-NOTATABLE` if D / n is not a notated value with ≤ 1 dot `[confirm]`;
3. replace the event with a tuplet container whose content is: the original event's content (chord or rest) with notated value = unit, followed by rests filling the remaining (a − 1) units (written as rests of value unit, consolidated by §8 within the tuplet);
4. in input mode, push the tuplet onto the tuplet context with the caret at its first member and the current duration set to the unit.

**SPEC-021-R-051** Inside a tuplet context, an entered value whose scaled length exceeds the space left in the innermost tuplet MUST be **shortened to fit** and the user told; the caret then leaves the tuplet (context popped) when its space is used up. *Reasoning:* the alternative (splitting the value across the tuplet boundary) produces a value that means different lengths on each side, which musicians do not write.

**SPEC-021-R-052** "Remove tuplet" MUST replace the tuplet with the rhythm-notation-engine rendering of a single segment of its logical duration: a **rest** if the tuplet holds only rests, else the **first sounding chord** of the tuplet held for the whole duration `[confirm]` (alternative: always a rest), keeping that chord's IDs.

**SPEC-021-R-053** Changing the ratio or unit of an existing tuplet whose content still fits the new `actual × unit` MUST keep its content and IDs; otherwise fail with `X-NOT-NOTATABLE` with a suggestion to remove and recreate.

### 7.10 Grace notes
**SPEC-021-R-054** "Add grace note (acciaccatura | appoggiatura, value, before | after)" MUST add a chord with the given pitch(es) to the selected event's grace group of that side (creating the group, M R-052); in input mode with `graceMode` on, each entered pitch adds a grace chord to the *before* group of the event at the caret (in order) without advancing time; leaving grace mode returns to normal entry. A grace note entered at the end of a bar with no following event attaches *after* the last event (M R-052).

**SPEC-021-R-055** Deleting the principal event of a grace group (turning it into a rest) MUST move a *before* group to the next chord in the same voice if the deletion leaves a rest at the same onset `[confirm]`, else delete the group and report. *Reasoning:* rests do not take grace notes in conventional notation; silently deleting grace notes would lose the user's music.

### 7.11 MIDI and other input devices
**SPEC-021-R-056** **MIDI step-time**: a MIDI note-on (MIDI 1.0 note number, velocity ignored for notation; M R-054 velocity override is not set) MUST be treated as a pitch entry with spelling by §12.6. Notes whose note-ons arrive while at least one earlier key is still held MUST form **one chord** (entered when the last key is released), so chords can be played naturally. A configurable **chord window** (default 0: hold-based) MAY be offered.

**SPEC-021-R-057** In `repitch` mode and with MIDI, the same chord rule applies.

**SPEC-021-R-058** **On-screen keyboard and fretboard** (NOT-086) MUST call the same pitch-entry commands (fretboard: string and fret, §18.2).

**SPEC-021-R-059** **Real-time recording** (later milestone, PLY-009) SHOULD be specified fully in a later revision; this revision fixes its contract: input = timestamped note-on/off events, the tempo map (or a click), a quantisation grid (smallest value and allowed tuplets), a split point or voice-assignment rule for keyboard staves; output = one transaction per take, produced by quantising onsets and offsets to the grid, merging overlapping notes into chords or voices (notes overlapping in time with different onsets go to voice 2), and writing the result through the rhythm notation engine (§8). Overwrite semantics apply to the recorded span.

### 7.12 Input preferences (bound by workflow profiles)
**SPEC-021-R-060** The following **input preferences** MUST exist, be stored in user settings per profile (FB P "note-input preferences"; WFP-009), and be the only way profiles change input behaviour (E9):

| Preference | Values | Jubelle default `[confirm]` | Profile notes (black-box approximations, FB P) |
|---|---|---|---|
| `accidentalTarget` | next, last | next | Finale-style: last |
| `durationKeyFirst` | duration chosen before pitch (yes) | yes | all |
| `spaceEntersRest` | Space enters a rest of the current duration | off | Noteflight-style: on |
| `letterUsesBarAccidentals` | on, off | off | — |
| `secondaryVoiceFill` | rests, spaces | rests | — |
| `insertScope` | voice, staff, selected staves | voice | — |
| `autoAdvanceAfterChordAdd` | on, off | off | — |
| `restEntryKeepsCaret` | on, off | off | — |
| `midiChordWindowMs` | 0 (hold-based) to 200 | 0 | — |
| `playNoteOnEntry` | on, off | on | — |
| `tieExtendsInInput` | on, off (R-045) | on | — |
| `appendBarsAtEnd` | ask, always, never (R-029 step 5) | never (shorten and tell) | — |

### 7.13 Rests, percussion and repitch
**SPEC-021-R-061** Entering a **rest** follows R-029 with a rest payload; rests entered this way are *explicit* (§8.5).

**SPEC-021-R-062** **Repitch mode** MUST keep every rhythm and change only pitches: each entered pitch (or chord) replaces the pitches of the next **sounding** event at or after the caret in the caret's voice (rests are skipped; tie chains count as one event and are re-pitched whole), keeping event IDs, durations and attachments, and keeps notes' IDs where the count of notes is unchanged (pitch `Set`, notes paired from the lowest up); where the count changes, R-066 says which note keeps its ID *(clarified in review R5, M1)*. The caret then moves to the next sounding event.

**SPEC-021-R-063** **Percussion entry** on a staff of an instrument with a drum kit: entry shortcuts are the components' entry letters (M R-025); an entered component goes to the component's **default voice** (M R-025) unless the user has chosen a voice explicitly in this input session; several components entered with the add-to-chord variant form one chord (distinct (component, variant), M INV-018). Pitched entry commands are disabled on percussion staves.

*(Text from here on was written by a second fresh agent, 4 Dec 2026, continuing the interrupted draft; see the change log.)*

**SPEC-021-R-064** **Percussion editing by staff position.** On a percussion staff, "pitch up/down" (R-036, R-037) MUST move the selected unpitched note to the **next kit component whose staff position is higher (or lower)** in the kit's order of staff positions; where several components share one staff position, "next variant/component at this position" MUST cycle through them in kit order. A pointer click on a staff position (UI, SPEC-093) MUST resolve to the first component in kit order at that position. A note moved onto a (component, variant) already present in its chord MUST fail with `X-NO-TARGET` ("The hi-hat is already on this beat"). Moving a note to a component with a different default voice does **not** move the note to that voice (the user's voice choice is kept); "Reset to default voice" is a separate command that moves the notes of the selection to their components' default voices (R-079). *Reasoning: a drummer's staff is a map of instruments, not of pitches; "up" means "the instrument drawn above", which is what the staff shows.*

**SPEC-021-R-065** **Rests.** The following rest operations MUST exist:
- "Turn into rest" = delete the notes of the selected events (§9.2): each event becomes a rest of the same notated value and tuplet membership, keeping its ID (the event identity is its place in time, so attachments that rests may carry, such as fermatas and spanner anchors, stay; attachments that rests cannot carry, such as articulations, ornaments and lyrics, MUST be removed by the command itself with `Delete` primitives in the same transaction, since the event survives and no `cascade` policy fires (SPEC-001-INV-029); the change of the event's variant from chord to rest under a kept ID is assumed to be a modification of the event (M R-048, R-209 (a)) `[confirm]` C-21-15) *(amended in review R5, M10)*;
- "Reset rest position" removes the rest's vertical position override (M R-049); "Move rest up/down" sets it in staff steps;
- **bar rests**: after any music-class command, in every cell the command touched, a voice 1 that contains only rests (no notes, no tuplet holding a note, no grace group, and no rest carrying an attachment or a spanner anchor, which would otherwise be lost) MUST be written as one bar rest (M R-048), because a fully silent bar is always shown with a whole-bar rest whatever the meter (Gould). This applies to explicit rests too; it is the only case in which the rhythm tidy (§8.5) rewrites explicit rests.

**SPEC-021-R-066** **Repitch details.** In `repitch` mode (R-062): entering a **rest** MUST turn the target sounding event into a rest of the same duration (its notes deleted as in R-065) and advance; "skip" (the next-event caret command) MUST advance without change; a chord entered onto a single note replaces it by the chord (the entered note **nearest in pitch** to the old note keeps the old note's ID, the lower one if two are equally near; the other notes get fresh IDs); a single pitch entered onto a chord replaces the chord by that note (the old note nearest in pitch to the entered one, the lower if equally near, keeps its ID; the others are deleted) *(made symmetric in review R5, M1)*. Repitch MUST never change any duration, tuplet, tie topology (a whole tie chain is re-pitched, R-038) or attachment other than those deleted with notes. When the caret reaches the end of the flow, repitch mode stays active and further pitches are refused with "No more notes to re-pitch".

---

## 8. The rhythm notation engine
*Inventory: NOT-004, NOT-005, NOT-007 (beat structure used by beams), NOT-062; used by NOT-003, NOT-028, NOT-011, PLY-009.*

### 8.1 Voice streams
**SPEC-021-R-067** A **voice stream** for (staff, voice, time span) MUST be computed by flattening the voice's items in that span into an ordered list of **segments**, each [onset, onset + length) with a payload:
- **sound**: a chord (its notes with pitches, noteheads, ties *out of* the segment, attachments) whose length is the sum of the logical durations of the events of one **tie chain** that lie inside the span (a tie chain = events whose every note is tied to a note of the next event and vice versa, with equal note counts; partial ties, where only some notes of a chord are tied, do **not** join events into one segment);
- **rest**: one or more adjacent rests merged into one silent segment, marked *explicit* if any of them is explicit for the running command (§8.5);
- **space**: adjacent spaces merged;
- **atomic block**: a tuplet (with everything inside it, unchanged) or a two-note tremolo container. Its length is its logical duration.

Grace groups travel with the segment of their principal event (a *before* group with the first event of the chain, an *after* group with the last). A stream is **sounding-equivalent** to another if they have the same sequence of (onset, length, payload kind, pitch set) after merging adjacent rests and spaces.

*Reasoning:* editing commands think in sounding durations ("this note lasts a dotted half"); notation is a separate decision. Separating the two lets one engine decide notation for every command, and makes "the music did not change" testable (sounding equivalence, SPEC-021-INV-05).

### 8.2 The metrical hierarchy
**SPEC-021-R-068** For each bar, the engine MUST derive a **metrical hierarchy** (GTTM: nested levels of strong and weak points) from the meter in force (the local meter if the staff has one, M R-034) and the bar's actual duration:
- **level 0**: the bar;
- **level 1**: the **beat groups**: for simple duple and quadruple meters, the half-bars (in 4/4: two halves; in 2/2: two halves, which are also the beats); for triple meters (3/4, 3/8, 9/8): none (level 1 = level 2); for additive meters (2+2+3/8): the groups of the signature; for compound quadruple (12/8): two halves of two dotted beats each;
- **level 2**: the **beats**, from the meter's beat grouping (M R-032): undotted values in simple meters, dotted values in compound meters, the signature's groups in additive meters;
- **level 3 and below**: each beat divided in two (simple) or three (compound: a dotted quarter beat into three eighths), then repeatedly in two down to the shortest value that occurs.

For an **irregular bar** (pickup, split bar): a pickup's hierarchy is the **end** of a full bar's hierarchy (its first point is the strength of that offset in a full bar), because a pickup is heard as the end of a bar (Gould); other irregular bars use beats of the meter's beat unit counted from the bar start, and an incomplete last beat is a weak group of its own. For **open (senza misura)** meters the hierarchy has only level 0 and level 3 subdivisions of a quarter.

The **strength** of a point is the smallest level whose boundaries include it.

### 8.3 Writing a sound or rest segment
**SPEC-021-R-069** `notate` MUST write each segment into one or more **notated values** (base value and dots, M R-035), tied (sounds) or adjacent (rests), by this deterministic recursive procedure, applied after splitting every segment at every barline:
1. **Single value test.** If the segment can be written as one value with at most `maxDots` dots (§8.4) **and** the result is *permitted* under R-070 (sounds) or R-071 (rests), write it as one value.
2. **Otherwise split** at the **strongest** metrical point strictly inside the segment (the earliest one if several are equally strong), and apply the procedure to both parts.
3. Inside a **tuplet**, the hierarchy is that of the tuplet's content: `actual` units of the tuplet's unit value, grouped as the conventional groupings of `actual` (2+2+… for even numbers, 3 for 3, 3+2 for 5, 2+2+3 for 7 `[confirm]`, 3+3 for 6 when the unit is an eighth of a 6:4 sextuplet) and then halved.

The result is always a sequence of notated values whose plain durations (scaled by the enclosing tuplet ratios) sum exactly to the segment's length, or the command fails with `X-NOT-NOTATABLE` (lengths not expressible as a sum of notated values within the bar's tuplet context; e.g. 1/5 of a whole note outside a quintuplet).

**SPEC-021-R-070** *(rewritten in review R5, M3)* A single value for a **sound** starting at offset s and lasting L is *permitted* when one of these holds (Gould's principle that a note should not hide the beat structure, restated as rules; Gould, *Behind Bars*, "Meter"; Stone, "Meter and rhythm"):
- (a) it starts on a point of strength k and does not cross a point of strength ≤ k (strictly stronger or equally strong) other than at its start; e.g. a half note on beat 1 or 3 of 4/4; a quarter on any beat; a dotted half on beat 1 of 4/4 or 3/4;
- (b) **dotted value on a beat**: it starts on a beat (strength ≤ 2) and its undotted part ends exactly on the next point of strength ≤ 2 (e.g. a dotted quarter on beat 1 or 3 of 4/4; a dotted quarter on beat 1 of 3/4 or 2/4), **except** that in quadruple meters with `splitAtHalfBar` on, a dotted value that starts after beat 1 MUST NOT cross the half-bar unless `allowDottedAcrossHalfBar` is on (so a dotted half on beat 2 of 4/4 is written quarter tied to half, and a dotted quarter on beat 2 as quarter tied to eighth by default, Q-21-09). One level down the same rule reads: a dotted value starting on a subdivision point (an eighth point in 2/4) is permitted only if its undotted part ends on the next point of the level above (a dotted eighth starting on a beat is permitted; one starting on the second sixteenth of a beat is not);
- (c) **central syncopation** within a two-beat group, if `allowCentralSyncopation` is on (§8.4): a value occupying exactly the middle half of a beat group of two equal beats (the quarter in 8th–quarter–8th within one 2/4 bar or one half of a 4/4 bar; the half in quarter–half–quarter within one 4/4 bar);
- (d) in **compound meters**, a value of two thirds of a beat that starts on the beat (quarter–eighth inside a dotted-quarter beat) or ends on the next beat (eighth–quarter inside a dotted-quarter beat), and a whole dotted beat or beats under rule (a);
- (e) in **simple triple meters** (3/4, 3/8, 3/2), a value of two beats starting on beat 2 (quarter–half in 3/4), which is the standard notation of that pattern.

**SPEC-021-R-071** A single value for a **rest** is *permitted* only under R-070 rule (a), with these extra limits (Gould: rests show the beat more strictly than notes): a rest never covers the half-bar point of a quadruple meter unless it is a whole-bar rest; dotted rests are permitted only for a whole dotted beat in compound meters and for a dotted half in 3/4 that fills the bar `[confirm]`; rests that start off the beat are split at every beat. A segment that fills a whole voice-1 bar is written as a bar rest (R-065).

**SPEC-021-R-072** Segments of kind **space** MUST be written by the rest rules (spaces are invisible, but consistent grouping keeps later conversions to rests correct). **Atomic blocks** are copied unchanged at their onset; if a barline falls strictly inside one, the command fails with `X-TUPLET-CROSSES-BAR` or `X-SPLITS-ATOMIC`.

### 8.4 Options
**SPEC-021-R-073** The engine MUST accept these options (style settings of the score, defaults `[confirm]`, Q-21-09): `maxDots` for automatically written values (default 1; values the user typed keep their own dots, R-074); `allowCentralSyncopation` (default on in simple meters, off in compound meters); `splitAtHalfBar` for 4/4 sounds (default on: a note never crosses the half-bar except under R-070 (b) and (c)); `preferDottedOverTie` (default on: use rule (b) where permitted); `allowDottedAcrossHalfBar` (default **off** `[confirm]`, Q-21-09: on, a dotted value starting on beat 2 of a quadruple meter may cross the half-bar, as is common in popular and jazz charts). The options MUST be the same for every command, so that paste, insert, re-barring and Regroup rhythms all write identical rhythms (E4).

**SPEC-021-R-074** **Typed values are kept.** When a command writes a value the user asked for explicitly (step-time entry of a dotted half on beat 2 of 4/4; "Set duration"), the engine MUST NOT re-split it as long as it fits in the bar and inside its tuplet context; only barline crossings are split (R-029 step 4). *Reasoning:* the user's choice of notation is respected (FB U "Do not invent my decisions"); Regroup rhythms (§8.7) is the explicit way to apply the conventions.

### 8.5 Rhythm tidy: implicit and explicit rests
**SPEC-021-R-075** A rest created by a command as a side effect (the remainder of a shortened or deleted note, the fill of a new secondary voice, the gap left by delete-time) is **implicit** for that command; a rest the user asked for in the same command (entered rest, "turn into rest", pasted rests) is **explicit**. The distinction lasts only for the command (no model field). The **rhythm tidy** (pipeline step 2, R-005) MUST, in each voice and bar touched by the core:
1. take every maximal run of adjacent rests that contains at least one implicit rest, re-write the run as one rest segment with `notate` (R-071), keeping the ID of the first rest of the run;
2. leave runs made only of explicit rests, and rests not adjacent to an implicit rest, unchanged (except the bar-rest rule of R-065);
3. remove a secondary voice (voice ≥ 2) from a cell if it then contains only rests and spaces and none of them is explicit or carries an attachment or spanner anchor (the cell's voice becomes absent, M R-046);
4. in a secondary voice with `secondaryVoiceFill = spaces`, write implicit fill as spaces instead of rests.

*Reasoning:* tidying only what the command disturbed keeps edits local and never rewrites rests the user deliberately entered elsewhere in the bar.

### 8.6 Identity in notate
**SPEC-021-R-076** When `notate` writes a segment that came from existing events, the identity rules of R-007 apply: the first notated value of a sound segment reuses the ID of the first event of its tie chain and the first note IDs; values that are the same in number and position as before keep their IDs one-to-one; new fragments get fresh IDs; ties between fragments are created by `tie forward` references on every note. A rest run keeps the first rest's ID.

### 8.7 Regroup rhythms
**SPEC-021-R-077** "Regroup rhythms" (NOT-062) on a range MUST, for each selected staff and voice, compute the voice stream over the range (bar-aligned to the bars the range touches), and write it again with `notate` under the current options, ignoring the user's previous choice of values (R-074 does not apply). It MUST be sounding-equivalent (SPEC-021-INV-05), keep pitches and spellings, merge tie chains that can be written as one value (R-007 merge rule) and split values that hide the beat. Attachments are kept by R-007. Explicit rests are regrouped too. Tuplets are regrouped inside (their content), never removed or created. The command is a no-op (R-003) where nothing changes.

---

## 9. Editing existing music
*Inventory: NOT-003, NOT-004, NOT-005, NOT-006, NOT-007, NOT-008, NOT-021, NOT-036, NOT-038, NOT-039, NOT-040, NOT-042, NOT-046, NOT-054.*

### 9.1 Changing durations
**SPEC-021-R-078** "Set duration" (a notated value and dots) applied to selected events MUST, for each event, in its voice, from its onset: write the new value with overwrite semantics (R-029 steps 2 to 6, including barline splitting and the end-of-flow rule) and keep the event's ID and its notes' IDs (R-007). Lengthening overwrites what follows (E3); shortening leaves an implicit rest after it (§8.5). When the selection holds several events of one voice, they are processed from the **last to the first**, so that lengthening an earlier event overwrites the already-changed later ones (the user sees the earlier choice win, as in common programs, black-box) `[confirm]`. A tie chain's duration change applies to the chain as a whole (it is one sound): the chain is rewritten from its first event as the new value. Events inside a tuplet are changed within the tuplet only (the new value is scaled; if it does not fit the tuplet's remaining space, R-051 applies: shortened to fit, and the user told).

**SPEC-021-R-079** These commands MUST also exist: add/remove one augmentation dot (cycling 0 → 1 → 2 → 0, profile may bind other cycles); **halve** and **double** the durations of a range (time-scaling: the range's voice streams are scaled by ½ or 2 about the range start and written with `notate`; halving leaves implicit rests at the end of the range; doubling overwrites what follows the range, with the end-of-flow rule; tuplets are scaled by changing their unit value, failing with `X-NOT-NOTATABLE` below the 1024th note); "Reset to default voice" for percussion (R-064).

### 9.2 Delete
**SPEC-021-R-080** "Delete" MUST act on the selection kind:
- **single or list of notes** inside chords: delete those notes; a chord that loses all its notes becomes a rest (R-065); ties into or out of deleted notes are removed (repair stage);
- **single or list of events**: voice 1 events become rests (explicit, R-065); events in secondary voices become **rests** that the tidy (§8.5 item 3) may remove: a secondary voice whose remaining content is only rests and spaces disappears from that bar;
- **attachments and spanners**: deleted (`Delete`), with the deletion policies of their dependants;
- **range**: every element enumerated by the range and allowed by the filter (R-018, R-020) is deleted; events become rests as above; attachments, spanners starting in the range and fully inside it (with the "markings" categories enabled), lyrics, chord symbols are deleted; **bar-level and structural items are not deleted by Delete** (meters, keys, repeat signs, voltas, rehearsal marks stay; they have their own delete commands) `[confirm]`; a range that covers whole bars of every staff of a flow ("system range") does **not** delete the bars (that is "Delete bars", §11.2).

Grace groups whose principal becomes a rest follow R-055. Deleting a **tuplet's** every member in one command removes the tuplet container (replaced by a rest of its logical duration written by §8, implicit); deleting some members leaves rests inside the tuplet.

**SPEC-021-R-081** "Clear bar contents" (Delete on a bar selection) MUST leave each selected cell absent (all voices removed, voice 1 = bar rest, M R-045), and delete staff-position attachments in those cells except state-carrying objects (clefs, local keys and meters, capo changes) `[confirm]`.

### 9.3 Time-shifting: insert time, delete time, ripple boundary
**SPEC-021-R-082** The **ripple scope** of a time-shifting command is a set of (staff, voice): from `insertScope` (R-060: one voice, all voices of the staff, or all voices of the selected staves). A command that would shift *every* staff of the flow by whole bars MUST be carried out as a bar operation instead (§11), because all staves must stay aligned (M R-028).

**SPEC-021-R-083** The **ripple boundary** for a shift of length d starting at flow time t is, by the preference `rippleBoundary` (default `nextRestingBar` `[confirm]`, Q-21-08):
- `nextRestingBar`: the start of the first bar b at or after the bar after t in which **every** voice in the ripple scope is entirely silent (rests or spaces, or the cell is absent), and which can absorb the shifted material: when inserting, the material pushed past b's start overwrites b's rests; if it would push beyond b's end, the next resting bar after b is used, and so on; when deleting time, the gap of length d is filled with implicit rests just before b;
- `endOfFlow`: the end of the flow; inserting appends bars as needed (R-032); deleting fills the gap with implicit rests at the end of the flow.

If no resting bar exists, `endOfFlow` applies. *Reasoning:* in ensemble writing a phrase usually ends in rests; letting the shift stop there means an insertion in one player's phrase does not push all their later entries out of line with the band. `endOfFlow` is offered for solo writing.

**SPEC-021-R-084** "Insert time" (insert a rest of duration d at t, or insert-mode entry, R-032) and "**Delete time**" (remove the selected range [s, e) from the ripple scope, pulling later content up to the ripple boundary earlier by e − s) MUST: flatten the affected voice streams from t to the boundary (§8.1), shift segments, re-write with `notate`, keep every shifted event's ID (R-007; an event split differently keeps its ID in its first fragment), and move with the content every attachment and spanner anchor hosted in the shifted region: time-anchored anchors of the shifted (staff, voice) are moved by ±d (re-anchored at the new Position, M R-038); spanners with one end inside and one outside the shifted region stretch or shrink; a time range that collapses to zero length is deleted (M INV-030). Staff-position attachments with `all-voices` scope (M R-065) move only when the ripple scope is the whole staff. Atomic blocks move whole; a block that would cross a barline after the shift fails the command with `X-TUPLET-CROSSES-BAR`. Grace groups move with their principals.

**SPEC-021-R-085** Delete time MUST NOT be offered on a range that contains a part of an atomic block, and MUST report "Bars after the cut now start with the music that followed it" the first time per session, because it changes the bar placement of later music in the scope.

### 9.4 Voices: move, exchange
**SPEC-021-R-086** "Move to voice v" on selected notes or events MUST, for each selected event (or the selected notes of a chord):
1. require the time span of the event in voice v of the same cell to be silent (rests, spaces or absent voice), **or** to contain exactly one chord with the same onset and logical duration, into which the notes are merged (pitch duplicates per R-041 are dropped and reported);
2. remove the notes from the source (a chord left empty becomes a rest, voice 1; or is removed by the tidy, secondary voices);
3. create the voice in the destination cell if needed (fill per `secondaryVoiceFill`), write the moved event at the same onset with the same notated value and tuplet context (moving an event that is a tuplet member requires the same tuplet to exist in the destination or the whole tuplet to be moved: else fail with `X-SPLITS-ATOMIC`);
4. keep IDs per R-007 (a whole event moved alone keeps its ID and its notes' IDs; uses `Move`, M R-168, R-209 (d));
5. move event-level attachments with the event, and set the voice of staff-position attachments with a voice scope that were hosted at the event's onset for that voice only if the whole voice content of that span moved `[confirm]`.

If any selected event cannot move, the whole command fails with a message naming the first place ("Voice 2 already has notes in bar 14, beat 3").

**SPEC-021-R-087** "Exchange voices v and w" on a range MUST swap the content of the two voices **within the range** of each selected staff: if the range boundaries are event boundaries in both voices and no atomic block crosses them, the two voice streams in the range are swapped (event IDs kept, M R-209 (d) via `Move`); otherwise the command fails with `X-SPLITS-ATOMIC`. Voice 1 MUST stay filled after the exchange: where the swapped-in material has spaces, they become implicit rests in voice 1. Voice-scoped staff attachments (M R-065) swap their voice numbers with the content.

### 9.5 Chords and notes
**SPEC-021-R-088** On existing music these chord commands MUST exist: add a pitch or interval to selected chords (R-039 to R-041 applied to each selected chord, octave chosen per chord); delete notes (R-080); "**Keep top/bottom note only**" and "**Delete top/bottom note**" (for reductions); **move note or chord to the staff above/below** (cross-staff, NOT-042: sets the event's staff shift, M R-048; refused if no adjacent staff of the same instrument exists, M INV-021; a selection of single notes from a chord cannot be shifted alone in this version, since staff shift is an event property); notehead change (M R-054), stem direction (auto, up, down), hide/show, cue size, colour (all music-class flags on the elements, E8: they are the same in every layout unless the user sets a layout override instead, M R-121).

### 9.6 Ties on existing music
**SPEC-021-R-089** These tie commands MUST exist in addition to R-045 to R-049: **remove tie** (selected notes' `tie forward` cleared); **tie selection** (for a range: every note that has a tie target per R-045 within the range, and is not already tied, is tied; notes without a target are left alone; no-op if none); **join tied notes** (a tie chain inside the selection is rewritten as one sound segment by `notate`, i.e. as few values as the rules permit; this is Regroup rhythms restricted to tie chains); **split note** at the caret or at a chosen beat (the event is cut into two tied events at that time with the rhythm engine; first fragment keeps the ID). A tie between notes in **different voices** (M R-057) is kept by every command that keeps both notes adjacent in time; the voice-move commands keep it when both notes still satisfy M INV-027.

### 9.7 Tuplets on existing music
**SPEC-021-R-090** "Create tuplet a:n" on a **range** of one voice (a selection spanning duration D from an event boundary to an event boundary, inside one bar) MUST create a tuplet over D whose unit is D / n (R-050 step 2) and whose content is the range's voice stream **scaled** by n/a and written with `notate` inside the tuplet (the members keep their notated values, as R-050 does for one event, and the tuplet's unused units are rests: two eighths selected and turned into a 3:2 triplet become triplet eighth, triplet eighth, triplet-eighth rest, with the same pitches in the same order; *example corrected in review R5, M4*; a conversion of straight eighths to a long–short triplet feel would be a different command, not tuplet creation) `[confirm]`; on a single event it behaves as R-050. Other tuplet commands: change number and bracket display (`Set`, any layout); "Select tuplet"; delete content (members become rests, R-080); remove tuplet (R-052). Nested creation inside an existing tuplet applies within the innermost tuplet, up to the nesting limit (M R-042).

### 9.8 Grace notes on existing music
**SPEC-021-R-091** Grace commands on existing music MUST include: change kind (acciaccatura/appoggiatura, all chords of a group), change notated value, add pitches to a grace chord (as R-039), move a group from *before* to *after* the previous event and back (when the target exists in the same voice), delete a grace chord or the whole group, and set playback placement (M R-052, data only). "**Make grace note real**" MUST convert a grace chord into an ordinary event of the grace chord's notated value **taking that time from the principal** (the principal is shortened from its start and keeps its ID; the new event gets a fresh ID); it fails with `X-NOT-NOTATABLE` if the principal is not longer than the grace value. "**Make note grace**" converts the selected event into a grace chord before the next sounding event of the voice and gives its time to the **previous** event (lengthening it, overwrite semantics) `[confirm]`.

### 9.9 Beams
**SPEC-021-R-092** Beam commands (NOT-007) MUST set the beam mode of the selected events (M R-051): begin beam, continue (join to previous), break all, break secondary beams (to level n), no beam, auto (reset); "Reset beams" on a range sets every event to `auto`; "**Beam together**" on a range sets the first event to `begin` and the others to `continue` (rests inside stay part of the group); feathered beams set the beam-group property on the first event. Beam commands are music-class (beams are the same in every layout) and never change durations.

### 9.10 Articulations, ornaments and other event markings
**SPEC-021-R-093** "Add marking K" (articulation, jazz articulation, ornament, fermata, tremolo strokes, arpeggio, fingering, string number, breath mark; NOT-008, NOT-037 to NOT-040, NOT-046, NOT-054) applied to a selection MUST add K to every eligible host in it:
- the host of an event-level marking is each selected **sounding event** (rests take only fermatas and breath marks; spaces nothing); for a **tie chain**, attack-related markings go on the first event and fermatas, after-marks (falls, doits) and breath marks after it go on the **last** event (Gould: an articulation belongs to the attack; a fall happens at the release) `[confirm]`;
- note-level markings (fingering, string number, harmonic; *(0.8, A-XREF-3)* guitar bend and tapping, M R-221) go on each selected note, or on every note of selected chords;
- staff-position markings (breath marks, caesuras) go to the position at the end of each selected event.

**SPEC-021-R-094** **Toggle and exclusivity.** If **every** eligible host already has K, the command removes K from all (toggle). Within an **exclusive group**, adding one member replaces the others on that host: {staccato, staccatissimo (any kind), portato}; {accent, marcato}; {tenuto, portato}; {up-bow, down-bow}; {each fermata kind}; {fall, doit} at the release; {each tremolo stroke count} `[confirm]` (Q-21-22). Other markings combine (an accented staccato is a legitimate combination). Placement defaults are derived; only an explicit above/below choice is stored (M R-064).

**SPEC-021-R-095** Adding a marking to more than 10,000 hosts in one command MUST use the large-edit path (ARCH-R-58: computed off the editing thread, applied as one transaction with a revision check).

---

## 10. Copy, cut and paste
*Inventory: NOT-028, NOT-003; ARR-067 (links and cut/paste).*

### 10.1 Copy
**SPEC-021-R-096** "Copy" of a **range** MUST produce a **range fragment** (M R-164) containing:
- its **shape**: duration D (flow time from start to end), the ordered list of copied staves with their **relative staff offsets** (the copied staves' positions in the active layout's staff order, relative to the first copied staff, so that gaps are kept), and for each staff its instrument type, transposition, staff type and drum kit (for rebinding on paste);
- per staff and per voice that passes the filter: the voice stream over [start, end) (§8.1) with full item detail (notated values, ties inside the fragment, tuplets, grace groups, notes and their properties, event- and note-level attachments that pass the filter);
- staff-position attachments in the range that pass the filter, including clef changes and local meter and key changes `[confirm]`; system-position attachments (tempo marks, rehearsal marks, system text) only under the condition of R-018;
- spanners whose **start** lies in the range and pass the filter: time-anchored spanners ending after the range end are **clipped** to the end; note- or event-anchored spanners whose other end lies outside the fragment are **dropped** (a slur half-copied has no meaning);
- **ties leaving the fragment**: a note tied forward to a note outside keeps a `tie-out` marker (the copy policy `drop`, M R-164, recorded so that paste can re-tie, R-100);
- **provenance**: document UUID, the source flow, the source bars' meters, keys and start Position (informative, for messages and "paste in place"), and the link-group payload of R-106.

Global meter and key changes, bars, repeat structure, voltas, jumps, tempo-map changes other than tempo marks, linked-passage passages, playback passages, cues and timeline markers MUST NOT be in a range fragment `[confirm]` (Q-21-23): a paste never changes the bar structure of the destination.

**SPEC-021-R-097** "Copy" of a **list** selection MUST produce a **list fragment**: if the list holds only attachments and spanners (e.g. three dynamics and a hairpin), a fragment of those items with their relative positions to the earliest; if it holds events or notes, the range fragment of the smallest range covering them on their staves (R-022 list → range), with every **unselected** event in it replaced by a rest (voice 1) or space (other voices), so that only the selected music is pasted. A **single** selection copies as a list of one.

**SPEC-021-R-098** "Cut" MUST be one transaction: Copy, then Delete (R-080) of the same selection with the same filter. Its undo label is "Cut".

### 10.2 Paste of a range fragment (overwrite)
**SPEC-021-R-099** "Paste" of a range fragment MUST:
1. **Destination.** Start Position = the onset of the selected event (single or list) or the range start; first destination staff = the selected staff; *(0.5, A-XREF-2; SPEC-023 review R9 m20, SPEC-023 C-04)* for a **list of several events**, "the selected event" is the list's **anchor element** (its event's onset and staff), as SPEC-023-R-118 row 3 proposes `[confirm]` (C-21-17); each fragment staff i goes to the staff at the same relative offset in the active layout's staff order. Fragment staves that fall below the last staff are left out and reported. A layout-hidden staff still counts (the music is shared). Voice v goes to voice v unless remapped (§10.3).
2. **Bounds.** The destination span is [t, t + D). If it runs past the end of the flow, the command MUST fail with a message offering the variant **"Add bars and paste"** (parameter `appendBars = true`, appending bars in every staff with the meter in force); it MUST NOT silently drop music (E6).
3. **Overwrite.** In every destination staff, for every voice present in the fragment, the span is overwritten (R-029 step 3 rules, including `X-SPLITS-ATOMIC` for destination tuplets partly inside the span). Destination voices not present in the fragment are untouched, except that voice 1 is always overwritten when the fragment's staff has voice 1 (a fragment staff with only voice 2 leaves the destination voice 1 alone).
4. **Rhythm.** Each fragment voice stream is placed at t and written by `notate` against the **destination's** bars and meters, keeping the values the fragment had wherever they do not cross a destination barline (R-074), so a paste at the same metrical position into the same meter reproduces the source notation exactly; a tuplet that would cross a destination barline fails the whole paste with `X-TUPLET-CROSSES-BAR` naming the bar.
5. **Pitch.** Notes keep their **concert pitch and spelling** (M R-056): music pasted from a trumpet into an alto sax sounds the same and is shown in the alto's transposition. Written spelling overrides are kept only if the destination instrument has the same transposition; otherwise dropped (M R-055). (Paste special can choose written-pitch pasting, ~~R-103~~ *(0.5, A-XREF-2; SPEC-023 review R9 m9)* R-102, `pitch = written`.)
6. **Attachments and spanners.** Placed at the same relative positions on the corresponding destination hosts; staff-position attachments are re-anchored at t + offset; system-position attachments are pasted only if the destination's first staff is a system-item staff of the active layout (R-018) and replace an attachment of the same kind at the same Position (e.g. a rehearsal mark) `[confirm]`.
7. **IDs.** Everything gets fresh IDs, internal references remapped (M R-164); library references kept, rebound or copied by value (M R-165, R-217).
8. **Selection after.** The pasted range (R-013).

**SPEC-021-R-100** **Ties at the edges.** A note with a `tie-out` marker (R-096) MUST be tied, after the paste, to the destination note immediately following with equal pitch in the same voice if one exists (M INV-026, INV-027), else left untied. A destination note that was tied *into* the overwritten span from before t loses its tie if its target was overwritten (repair stage), unless the pasted note at t has the same pitch, in which case the tie is re-targeted to it.

**SPEC-021-R-101** **Staff kinds and instruments.** Paste MUST check, per destination staff:
- pitched content onto a **percussion** staff, or unpitched onto a pitched staff: those notes are left out (their events become rests); the paste **completes partially** and reports `X-STAFF-KIND` with counts and the first five places (the case allowed by R-012);
- unpitched content between **different kits**: components rebound by stem-export category and name (M R-164 `rebind`); unmapped notes are left out and reported as above;
- **tablature** string assignments are kept where valid for the destination tuning, else removed (§18.3);
- slash notes go anywhere (M INV-020);
- a destination span where the destination player's **active instrument** is not the staff's instrument (M INV-006) MUST fail the whole paste with `X-INACTIVE-INSTRUMENT`;
- notes outside the destination instrument's range are pasted (proofreading reports them; APP-049 colours them).

### 10.3 Paste special and related commands
**SPEC-021-R-102** "Paste special" MUST accept these parameters, each a plain option in its dialog (UI: SPEC-096) and each usable from scripts:
| Parameter | Values | Default |
|---|---|---|
| `categories` | any subset of the filter categories of R-020 | all that are in the fragment |
| `voiceMap` | a map from fragment voices to destination voices (e.g. 1 → 2) | identity |
| `mode` | `overwrite`, `mergeChords`, `insert` | `overwrite` |
| `pitch` | `sounding`, `written` | `sounding` |
| `times` | repeat count n ≥ 1 | 1 |
| `appendBars` | on, off | off |

- `mergeChords`: pasted pitches are **added** to destination chords where a destination event in the same voice has exactly the same onset and logical duration as the pasted event; where the destination has rests or the voice is absent, the pasted event is written as in overwrite; where the destination has an event with a different rhythm, the command fails naming the first place (no guessing, E6). Attachments are added unless the host already has one of the same kind.
- `insert`: the fragment is inserted with time-shifting (§9.3) in the ripple scope made of the destination voices.
- `pitch = written`: each note is placed so that its **written** pitch on the destination equals its written pitch in the source (concert pitch recomputed through the destination's transposition), for copying a part's written line to an instrument in another key.
- `times = n`: the fragment is pasted n times end to end, as one transaction.
- Pasting **markings only** (categories without notes and rests) MUST attach the fragment's event-level markings to destination events with the same relative onset, and staff-position markings at the same relative positions, without changing any note; destination events without a counterpart are left alone and counted in the report. *Reasoning:* arrangers often copy the phrasing of a lead line onto other parts; this is the manual counterpart of linked-passage marking sync.

**SPEC-021-R-103** "**Repeat selection**" (duplicate) on a range MUST paste the range's fragment immediately after the range end on the same staves (one transaction), with `appendBars` as a parameter; on a list of attachments it pastes them at the next event of each host's voice.

### 10.4 Paste of a list fragment
**SPEC-021-R-104** A list fragment of attachments and spanners MUST be pasted onto **each** selected destination: for a single destination event (or position), the items are placed at the same relative offsets from it (staff-position items at the same relative times; event-level items on the events at those relative onsets in the destination's voice, skipped and reported where none exists); for a list or range destination, the whole fragment is applied once per destination **event onset**, in time order (e.g. copy one accent, select twenty notes, paste: twenty accents). Exclusive groups (R-094) apply.

### 10.5 Between documents and applications
**SPEC-021-R-105** Paste from another Jubelle Next document MUST follow M R-165 and R-217 (library objects rebound by value or copied; foreign IDs never reused); instruments are rebound by staff position (R-099). Paste between two running copies of the application MUST behave identically, through the serialised fragment (R-016). The application SHOULD also place a **MusicXML** rendering of every copied range fragment on the system clipboard (SPEC-012 exporter restricted to the fragment) so other programs can paste it, and MAY accept MusicXML from the clipboard as a paste source through the MusicXML importer (SPEC-012), pasted like a fragment.

### 10.6 Linked passages and the clipboard
**SPEC-021-R-106** A copied fragment MUST NOT carry live link membership: pasting a **copy** of linked music creates ordinary music, never a second link (FB AG "a pasted copy is not a second link"). **Cut and paste moves a link** (FB AG "links… move with cut-and-paste") under this rule: when a Cut removes **every** passage of a link group (all of them lie inside the cut range), the fragment records the group (sync categories, pitch relations, which pasted staff was the leader, the correspondence map and own-edit marks expressed in fragment-relative terms); pasting that fragment in the same document recreates the group on the pasted music with fresh IDs **only if no live group in the document has an ID or a `restoredFrom` value equal to the cut group's ID** (SPEC-141-R-56), and the recreated passages satisfy SPEC-141-R-10 and R-11: the first paste restores the link; a second paste is ordinary music; undoing the first paste lets the next paste restore it; once the Cut itself is undone (the original group is live again), every paste is ordinary music, so a pasted copy never becomes a second link. The decision is made from document data when the paste is applied, so it is deterministic and journal-safe (SPEC-020 design point D2, SPEC-020-R-121). A paste into another document creates ordinary music. *(0.6, R16 A-05; SPEC-141-R-56.)* With Paste special `times = n` or Repeat selection, only the first copy can restore the link; the others are ordinary music. *(0.4, A-XREF-1; SPEC-141 §20.3 item 13, review R10 M3. v0.3 said: "pasting that fragment once, in the same document, recreates the group…; any later paste of the same fragment … creates ordinary music", which depended on clipboard state.)* The payload is stored under the `link` sub-member of the `editing` member (R-107; SPEC-141-R-55). When a Cut removes only some passages of a group, the removed passages leave the group as in R-188, and the fragment carries no link `[confirm]` (C-21-03).

### 10.7 Fragment serialisation `[confirm]`
**SPEC-021-R-107** *(rewritten in review R5, M8)* The clipboard fragment MUST be serialised (R-016) as SPEC-010's fragment package (SPEC-010-R-31): the fragment's objects in `fragment/fragment.json` in the subtree encoding of SPEC-010-R-30 (with their original IDs; remapping to fresh IDs is done on paste, R-099), the values of library objects that `keep` references point to in `fragment/provenance.json` (M R-217), and the referenced assets. This specification adds to `fragment/provenance.json` an `editing` member holding: the fragment shape (kind range or list, duration D, the copied staves' relative offsets with instrument type, transposition, staff type and drum kit, R-096); the editing provenance (source flow, source bars' meters and keys, start Position, R-096); and the link payload of R-106 when present. *(0.4)* SPEC-010-R-31 (v0.4) reserves this member as `editing`, with the link payload under its sub-member `link` (SPEC-141-R-55), so SPEC-010's unknown-data and versioning rules cover it (C-21-02 resolved). A fragment that the running version cannot read is refused by SPEC-010-R-37's rules; the paste command reports it in plain words ("This music was copied from a newer Jubelle; update to paste it."). Fragments MUST NOT contain absolute file paths or user names.

---

## 11. Bars, meters, keys, clefs and structure
*Inventory: NOT-009, NOT-010, NOT-011, NOT-022 (editing side), NOT-047, NOT-065, NOT-066, NOT-080, NOT-084 (editing side).*

### 11.1 Insert and append bars
**SPEC-021-R-108** "Insert bars" (count n ≥ 1, before or after a selected bar, or at the caret's bar) and "Append bars" (at the end of the flow) MUST create n bars in the flow's bar map (`AllocateIds`, `Create`; all cells absent, M R-045) with the meter in force at the insertion point and `irregular = false`. Inserting before the first bar MUST follow M R-210: the flow-start objects move to the new first bar; the command then adds, at the old first bar, explicit copies of any of them whose state would otherwise change there (so the old music keeps its meter, key, tempo and instruments), and, if the old first bar was a pickup, the command MUST take the parameter `pickup = keepIrregular | makeFull`: `keepIrregular` (default `[confirm]`) leaves it as a short bar that now lies after the new bars (with `countsForNumbering` set to true, since it is no longer at the start) and tells the user; `makeFull` turns it into a full bar by adding the missing time at its **start** as implicit rests (as R-115 "Remove pickup"). *Reasoning:* a pickup moved into the middle of the music is no longer an anacrusis; the user decides whether it becomes a short bar or a full one. Anchors (breaks, markers, condensing changes, passages) are not touched (M R-119, P3). Rehearsal marks with auto labels re-sequence by derivation.

**SPEC-021-R-109** Inserting bars **inside a linked passage** of any staff extends the passages that contain the insertion point (their end anchor is after it, so the range grows by construction) (FB AF "inserting inside extends it"); see §19.7 for followers that do not contain it.

### 11.2 Delete bars; remove empty trailing bars
**SPEC-021-R-110** "Delete bars" on a bar range MUST follow M R-162, R-211 (state-carrying objects carried to the first bar after the cut, Q-22 of SPEC-001) and these editing rules: (a) ties whose source is before the cut and target after it are removed, unless the cut range contains a volta structure that is deleted whole, in which case nothing changes about ties outside it; (b) structure objects in the deleted bars are deleted, and a jump referring to a deleted marker is deleted in the same transaction and reported ("The D.S. al Coda in bar 40 was removed because its Coda was deleted"); (c) an end repeat whose matching start was deleted keeps an implicit start (M INV-035); (d) linked passages and other ranges are clipped (M R-161), a group whose leader passage is deleted promotes a follower (R-188); (e) deleting every bar of a flow is refused ("A flow needs at least one bar", M R-012). The selection afterwards is the bar after the cut (or the last bar).

**SPEC-021-R-111** "Remove empty trailing bars" (NOT-065) MUST delete the maximal run of bars at the end of the flow in which every cell of every staff is absent or contains only rests and spaces, and which host no attachments other than state-carrying objects and no structure items, keeping at least one bar and keeping a final barline (the barline kind of the last deleted bar moves to the new last bar if it was not `single`).

### 11.3 Split and join bars
**SPEC-021-R-112** "Split bar at Position p" (p strictly inside a bar, at an event boundary of every voice, or the command offers to split events) MUST replace the bar by two bars: the first keeps the bar's ID and has duration p's offset; the second gets a fresh ID, the remaining duration, `countsForNumbering = false` (M R-028) `[confirm]`; both `irregular = true` unless a duration equals the meter's. Events crossing p are split with ties (sounds) by `notate` (first fragment keeps the ID); a tuplet or tremolo crossing p fails the command with `X-SPLITS-ATOMIC`. Anchors at or after p are re-anchored into the second bar at the same flow time (R-008); bar-anchored layout items (breaks after the bar) move to the second bar (the break belonged to the end of the old bar) `[confirm]`.

**SPEC-021-R-113** "Join bars" on two or more adjacent bars MUST create one bar with the first bar's ID and the summed duration (`irregular = true` unless it equals the meter's nominal duration, M INV-010), concatenating each voice (a voice present in some of the bars and absent in others is filled with `secondaryVoiceFill` in the others; bar rests become rests of their bar's duration written by `notate`), deleting the other bars after moving their anchors to the joined bar at the same flow time. It MUST fail with `X-STRUCTURE` if a repeat sign, volta boundary, section start or flow-structure barline lies between the bars, or with a message if a global meter change lies inside (joining across a meter change is "change time signature", §11.6). Ties across the old barlines stay (the notes are adjacent).

### 11.4 Bar length, pickups and irregular bars
**SPEC-021-R-114** "Set bar duration" (make an irregular bar, e.g. for a cadenza or a page-turn split) MUST change a bar's actual duration and set `irregular` accordingly. **Lengthening** adds time at the end of every voice (implicit rests in voice 1; secondary voices extended with fill). **Shortening** removes time from the end; if any removed time contains notes, the command MUST fail and offer the variant "and remove the music that no longer fits" (parameter `discard = true`), listing how many notes would be lost (E6). An atomic block crossing the new end fails with `X-SPLITS-ATOMIC`.

**SPEC-021-R-115** "Create pickup" (NOT-047; also used by New Score, SPEC-099/SPEC-090) on the first bar of a flow with duration d MUST set the bar's actual duration to d, `irregular = true`, `countsForNumbering = false` (M R-030), keeping the **end** of the bar's content (an anacrusis is the end of a bar: the first nominal − d of time is removed from the **start**), with the same discard rule as R-114. "Remove pickup" makes the first bar regular again, adding the missing time at its **start** as implicit rests.

### 11.5 Moving bars
**SPEC-021-R-116** "Move bars" (rearranging, REQ Linked "rearranged"; also the transaction behind cut-and-paste of whole bars across all staves) MUST move a range of whole bars to before another bar of the same flow, keeping bar IDs (M R-163) and satisfying M R-212: state in force at every bar unchanged (the command inserts explicit meter, key, clef, tempo, swing or instrument-change objects at the new joins where needed, choosing the smallest set: an object is added only where the state at that bar would otherwise differ from before the move), ties across the old and new joins removed or converted (M R-212 (b)), repeat structure valid or the command fails with `X-STRUCTURE`. Linked passages wholly inside the moved bars move with them; passages partly inside are clipped to the part that stays in their original place and the user is told `[confirm]`. *(0.8, A-XREF-3)* Bar-anchored layout ranges follow M R-119: two bars-per-system ranges that would overlap after the move are repaired in the same transaction (the earlier-starting range keeps its bars, the other is clipped; OD-912, SPEC-001 Q-27).

### 11.6 Time-signature changes and re-barring
#### 11.6.1 Placing and removing a meter
**SPEC-021-R-117** "Set time signature M at bar k" MUST create or replace the global meter change at offset 0 of bar k (M R-033). If M's bar duration equals the duration of the meter it replaces at bar k **and** at every bar of the scope (§11.6.2), the command only sets the meter (beat grouping and display change; beams re-derive) and does not re-bar. Otherwise it re-bars (§11.6.3). "Remove time signature" at bar k deletes the change (refused at the flow's first bar, M INV-011) and re-bars the scope with the meter in force before k. A **local meter** (NOT-084, M R-034) can only be set where its bar duration equals the global one at every bar it covers; otherwise the command fails with "Different bar lengths on one staff aren't supported yet" (`E-UNSUPPORTED`, SPEC-001 Q-02; *0.6:* the owner reserved true polymeter for a later milestone, OD-901).

#### 11.6.2 Scope
**SPEC-021-R-118** The **scope** of a re-barring is from bar k up to (not including) the next bar that has a global meter change, or to the end of the flow. Irregular bars inside the scope (other than a pickup at k, which is never re-barred unless it is bar k of the change and the user chose it) are re-barred too, losing their irregularity `[confirm]`. A pickup at the start of the flow is never part of a scope that starts after it.

#### 11.6.3 Re-barring
**SPEC-021-R-119** Re-barring MUST:
1. compute T, the total duration of the scope, and N, the new nominal bar duration; the new bars are ⌈T / N⌉ bars of duration N; if T is not a multiple of N, the last new bar is, by parameter `incompleteLastBar`: `fillWithRests` (default `[confirm]`, Q-21-10: the bar is regular and its remaining time is filled with implicit rests in every staff, which adds N − (T mod N) of time before the next meter change) or `irregular` (the last bar has duration T mod N and `irregular = true`);
2. for every staff and voice, flatten the scope into one voice stream (§8.1) and write it by `notate` into the new bars (R-074: values that do not cross a new barline keep their notation);
3. fail with `X-TUPLET-CROSSES-BAR` if a tuplet or tremolo would cross a new barline, naming the first one (parameter `tupletsAcross = fail` is the only behaviour in this version);
4. reuse bar IDs (R-007 table, §11.6.4);
5. check the structure (§11.6.5).

#### 11.6.4 Anchors after re-barring
**SPEC-021-R-120** After re-barring, the old bars' IDs MUST be given to the new bars **in order** (the i-th new bar gets the i-th old bar's ID), new IDs are allocated for extra bars, and surplus old bars are deleted **after** their anchors are moved. Every time-anchored item in the scope (staff and system attachments, spanner ends, linked and playback passages, timeline markers, condensing changes, recorded-tempo takes and points, instrument changes, clef and key changes, M R-038) MUST be re-anchored to the Position with the **same flow time** (R-008). Items anchored to **bar IDs** (breaks, locks, spacers, multi-bar-rest breaks, width factors; *(0.8, A-XREF-3; review R25 m8)* bars-per-system ranges, keep-together ranges, staff visibility ranges, system visibility overrides, M R-117, R-120) stay on the bar ID they had, which now denotes the i-th bar of the scope; items on deleted surplus bars move to the last bar of the scope. *(0.8, M INV-052; the rule of SPEC-001 Q-27 and M R-162 item 3, OD-912.)* Where that move would give the last bar a second width factor, or a second system visibility override for the same staff, the record already on that bar is kept and the moved one is deleted; where it would make two bars-per-system ranges overlap, the earlier-starting range keeps its bars and the other is clipped to start after it (deleted if no bars remain), as M R-119 does for bar moves. *Reasoning:* time-anchored items belong to the music and must stay with it; layout items belong to the bar sequence, and keeping them on the same ordinal bar is the least surprising result for a layout that will be revisited anyway.

#### 11.6.5 Structure checks
**SPEC-021-R-121** Bar-aligned structure (start and end repeats, voltas, section starts, bar repeats, ossias, flow-ending barline kinds) MUST still fall on bar boundaries after re-barring: a structure boundary that would fall inside a new bar MUST fail the whole command with `X-STRUCTURE` naming it ("The repeat at the end of bar 16 would fall in the middle of a bar in 3/4"). Global **key changes** that end up mid-bar are allowed (M R-109 SHOULD) and reported once. Rehearsal marks that end up mid-bar are kept and reported once.

### 11.7 Key signatures and clefs
**SPEC-021-R-122** "Set key signature" at a position (bar start by default; mid-bar at an event position is allowed, M R-109) MUST create or replace a **global** key change in concert pitch: in a transposed layout the user chooses the key **as displayed for the staff they act on**, and the command converts it to concert by the instrument's interval (R-009). Notes are **not** changed (their spelled concert pitches stay; their accidentals are derived), unless the parameter `transposeMusic` is given (then §12.2 runs on the scope up to the next key change, as one transaction). "Set local key" (M R-110) acts on one staff. Key changes in transposed layouts may need a written-key override (M R-111), which the Properties panel sets (`Set`). Cancellation display is a property of the change.

**SPEC-021-R-123** "Add clef" at a Position (bar start, an event position, or a grace slot before a grace group, M R-023) on a staff MUST create a clef change with `applies-to = both` by default (the variant for transposed-only or concert-only is a parameter). Clefs never change pitches. A clef at a position that already has one replaces it. Deleting a clef reverts to the previous one; the first clef of a staff cannot be deleted, only changed.

### 11.8 Repeats, endings, jumps and markers (editing side)
**SPEC-021-R-124** Structure commands (NOT-022) MUST keep M INV-035 to INV-037 in every committed state:
- "Start repeat" / "End repeat" on a bar sets the flag (the end repeat's play count defaults to 2; the playback switch, M R-090, is a separate `Set`);
- "Add ending (volta)" on a bar range creates a volta spanner with the next unused ending number in its group; if the group has no end repeat at or within its first volta, the command adds one at the end of the first volta's last bar (M INV-036), and says so;
- adding a **jump** (D.C., D.S., al Fine, al Coda, …) whose markers do not exist MUST fail with a message ("Add a Coda first") unless the command variant "and add the markers" is used, which asks for their positions (UI) and creates them in the same transaction;
- deleting a marker referenced by a jump MUST delete or retarget the jump in the same transaction (M R-161 `forbid` resolved by the command), after a confirmation in the UI;
- playback switches are `Set` commands (FB AB).

**SPEC-021-R-125** "Unroll repeats" (NOT-080) on a flow MUST rewrite the flow so its written order equals its playback order (M R-096): bars visited the first time keep their IDs; each later visit of a bar becomes a **copy** with fresh IDs (cells, attachments and spanners inside copied; ties re-established between consecutive bars; lyrics of verse line n are kept on the n-th pass and removed from other passes `[confirm]`); repeat flags, voltas, jumps and markers are removed; timeline markers and condensing changes stay on the first visit; linked passages and playback passages are copied as ordinary music (not links) on later visits `[confirm]`. It runs on the large-edit path (ARCH-R-58) and is one undo step. The result is reported ("Bars 1–32 are now bars 1–64").

### 11.9 Rehearsal marks
**SPEC-021-R-126** "Add rehearsal mark" MUST create a rehearsal mark at the selected bar start (or Position) with `auto` labelling (M R-074); "Resequence rehearsal marks" (NOT-066) sets every rehearsal mark of the flow (or the selection) to `auto`, so their labels follow their order; the timeline follows by derivation (REQ Rehearsal mark integration). Editing a label sets an explicit label (and stops auto sequencing for that mark).

---

## 12. Transposition and spelling
*Inventory: NOT-012, NOT-020, NOT-056, NOT-013 (chord-symbol transposition); PLY-009 (MIDI spelling); ARR-052, ARR-053 (spelling principles, for reuse by SPEC-142).*

### 12.1 What transposition changes
**SPEC-021-R-127** Every transposition command MUST act on the **pitched notes** of the selection (filter permitting) and, unless the parameter `chordSymbols = off`, on the **chord symbols** in it (root, bass and polychord parts, M R-077), on **trill auxiliary pitches** given as spelled pitches (M R-068), and on **fretboard diagrams linked to transposed chord symbols** (marked "needs updating": the link is kept, the diagram is regenerated only if it was created automatically from the symbol, §14.6). Unpitched and slash notes are never transposed. Written spelling overrides (M R-055) are transposed by the same interval when that keeps M INV-023 true (it always does for chromatic transposition), and removed otherwise. String assignments made invalid are repaired (§18.3). Notes leaving C−1…G9 (M INV-025) fail the whole command with `X-RANGE-LIMIT` naming the first.

**SPEC-021-R-128** **Key signatures.** When the selection is a **system range** (all staves, R-017) the command MUST, by parameter `keys = transpose | keep` (default `transpose` for system ranges), transpose the global key changes in the range (standard keys by the interval's fifths count, M R-108; the result simplified if it exceeds 7 accidentals, choosing the enharmonic key with fewer, so C♯ major becomes D♭ major `[confirm]`), and, if the range does not start at a key change, insert one at its start, and one at its end restoring the old key if music follows. For ranges that are not system ranges, global keys are **kept** (the transposed notes get accidentals), and `keys = transpose` creates **local** key changes on the selected staves (M R-110) for the range `[confirm]`. *Reasoning:* the global key belongs to all instruments; transposing it for one staff would silently change everyone else's music.

### 12.2 Chromatic transposition
**SPEC-021-R-129** "Transpose by interval" MUST take a **spelled interval** (diatonic steps and semitones, M R-004; e.g. up a major third, down a diminished fifth, up an augmented second) and a direction, and transpose every target concert pitch exactly (M R-004): the letter moves by the steps, the alteration follows from the semitones. A result with an alteration beyond ±2 (e.g. B𝄪 up an augmented second) MUST be **respelled enharmonically** to the nearest spelling with |alteration| ≤ 2 that keeps the interval's diatonic step count if possible, else the spelling chosen by §12.6 for that pitch, and reported once ("3 notes were respelled to avoid triple sharps"). The option `simplify` (default **off** for transposition by interval, so that intervals stay exact as written) MAY respell results with double accidentals by §12.6.

**SPEC-021-R-130** "Transpose by key" MUST take a source key (default: the key in force at the selection start) and a target key and a direction (up, down, closest); the interval is the spelled interval between the two tonics in that direction (e.g. C major → E♭ major up = minor third up). Then R-129 applies with `simplify = on` for notes that become double-sharp or double-flat **while they were natural or single in the source**, so that diatonic notes stay diatonic in the target key. *Reasoning:* transposing a whole song to a singer's key is a different musical act from transposing a voice-leading line by an exact interval; the former wants the target key's normal spellings.

**SPEC-021-R-131** "Octave up / down" is transposition by a perfect octave (±7 steps, ±12 semitones) and never changes spelling. Alt-style shortcuts for the last-entered note during input are R-034.

### 12.3 Diatonic transposition
**SPEC-021-R-132** "Transpose diatonically by n steps" MUST, for each note, move its letter by n steps and set its alteration to **the key's alteration for the new letter plus the note's chromatic deviation from the key at the old letter** (e.g. in G major, F♯ up a step → G; F♮ (a lowered note in G) up a step → G♭; in C major, C♯ up a third → E♯ `[confirm]`), using the key in force at the note (global, or local if any; open/atonal keys behave as C major). Results beyond ±2 are respelled as in R-129. Chord symbols are moved by the same diatonic rule applied to their root and bass, and their **quality is kept** (a C major symbol moved up a step in C major becomes D major, not D minor) `[confirm]` (Q-21-24); a diatonic harmonisation of chord qualities is an arranging task, not a transposition.

### 12.4 Concert and written pitch
**SPEC-021-R-133** Transposition commands MUST act on concert pitch (M R-056) whatever the active layout shows; "up a major second" means the sounding music goes up a major second, which is also what the written music does, since the instrument's interval is constant. Changing an instrument's **transposition** (changing the instrument type, §20) MUST NOT change concert pitches; written pitches change by derivation. The concert-pitch view toggle is a layout `Set` (M R-112) and changes no music.

### 12.5 Enharmonic respelling
**SPEC-021-R-134** "Respell" (NOT-056) on the selected notes MUST cycle each note's **displayed** spelling through the enharmonic spellings with |alteration| ≤ 2 of the same semitone pitch, ordered by letter from the current one upward (e.g. F♯ → G♭ → E𝄪 → F♯; G♯ → A♭ → G♯, since no third spelling within ±2 exists), all selected notes moving together one step in their own cycles. In a **concert** layout it changes the concert spelling (`Set` on the pitch); any written override is then removed if it no longer satisfies M INV-023. In a **transposed** layout it changes the **written** spelling only, by setting or clearing a written spelling override (M R-055), and leaves the concert spelling alone `[confirm]` (Q-21-21). A tie chain respells as a whole (R-038). Respelling never changes the semitone pitch, so it never breaks ties.

**SPEC-021-R-135** "Respell up/down" (sharp-ward: G♭ → F♯; flat-ward: F♯ → G♭) and "**Respell automatically**" MUST exist; the latter applies §12.6 to the selected notes (displayed pitch: written in transposed layouts, via overrides) and is the tool for MIDI-imported or generated music. "Spell like the key" restores the default derived spelling (clears overrides; re-spells concert notes by §12.6 with no context window).

### 12.6 Automatic spelling (MIDI input, respell automatically, imports)
**SPEC-021-R-136** Automatic spelling MUST be computed on the **line of fifths** (Temperley): each spelling has an integer position (… F = −1, C = 0, G = 1, … F♯ = 6, C♯ = 7, …, B♭ = −2, E♭ = −3, …); each semitone pitch class has one candidate spelling per position congruent to it modulo 12. The procedure for one note (or chord) at a position in the music, deterministic:

*(0.7, R24; SPEC-040 C-040-02, review R20 M1, m9.)* **The procedure is SPEC-040 §5.2 (SPEC-040-R-11 to R-15)**, which is authoritative for automatic spelling (SPEC-040-R-10) and is called by every command of this section; in particular step 2's chromatic rule below, which would spell C D♭ E𝄫 …, is replaced by SPEC-040-R-11 step 3 (SPEC-040-R-15 (f)). Steps 1 to 5 are kept, struck through, for the record:
1. ~~**Key window.** For a major key with tonic at position τ, the 12 positions [τ − 4, τ + 7] spell each pitch class exactly once (in C major: A♭ E♭ B♭ F C G D A E B F♯ C♯); for a minor key with tonic at μ, use [μ − 5, μ + 6] (in A minor, μ = 3: B♭ F C G D A E B F♯ C♯ G♯ D♯, giving the raised sixth and seventh as sharps) `[confirm]` (Q-21-20). This default spelling applies unless step 2 or 3 overrides it. Open/atonal keys use C major's window.~~
2. ~~**Chromatic lines.** If the note is approached and left by semitone steps in the same direction (a chromatic passing note), or approached by a semitone step from a note with which it would otherwise share a letter, it MUST be spelled so that each step changes the letter: **sharps ascending, flats descending** (Gould; BBH §2.10 "descending chromatic lines take flats, even in sharp keys").~~
3. ~~**Context centre.** Otherwise, if the note's key-window spelling is more than 6 positions from the **centre of gravity** of the preceding context (the mean line-of-fifths position of the notes of the previous two beats in the same staff, or of the current chord, Temperley's idea of a moving centre), the candidate nearest that centre is chosen instead (e.g. an A♯ inside a passage in F♯ major written with the key of C).~~
4. ~~**Avoid** B♯, C♭, E♯, F♭ and double accidentals unless the key window itself contains them (keys of 6 or more accidentals), or step 2 requires them; then choose the next-nearest candidate (BBH §2.10).~~
5. ~~**Chords** are spelled together: candidate sets are compared by the sum of distances to their centre (a chord should be compact on the line of fifths, i.e. "intervals look the way they sound", BBH §2.10), ties broken by step 1.~~

*Reasoning:* the line of fifths captures the common-practice preference for spellings closely related to the key and to each other; Temperley shows it predicts conventional spelling well; Meredith and Chew–Chen describe related context-window methods (cited for the idea only). The fixed key window makes single notes predictable (a C♯ in C major is a C♯ unless the line descends), which matters more in step-time entry than statistical accuracy.

**SPEC-021-R-137** In **MIDI step-time** entry the context of step 3 is the music before the caret only (the future is unknown); in Respell automatically and imports it is the whole selection, processed left to right. A user's later respelling is never undone by automatic spelling except by an explicit Respell automatically.

---

## 13. Explode, implode and slash notation
*Inventory: NOT-048, NOT-044; ARR-021 (markings copied, as a shared convention).*

### 13.1 Explode
**SPEC-021-R-138** "Explode" (NOT-048) MUST take a **source** (a range on one staff, or on several staves read top to bottom as one chord stream) and **destinations** (n staves, by default the n selected staves below the source, or chosen in the dialog; the source staff may be one of them), and write, for every time segment of the source:
- a chord of k notes and n destinations: if k = n, the notes top-down go to the destinations top-down; if k > n, the top n − 1 notes go to the top n − 1 destinations and the remaining k − n + 1 notes form a chord in the last destination; if k < n, by parameter `fewerNotes`: `doubleLowest` (default `[confirm]`, Q-21-11: the notes go top-down and the lowest note is repeated in the remaining destinations), `restInRemaining` (the remaining destinations get rests), or `doubleMelody` (the top note is repeated in the remaining destinations, octave kept);
- a rest: rests in every destination;
- separate source voices are read as one chord stream when their rhythms coincide, else the command fails naming the first place where they differ ("Bar 9 has different rhythms in voices 1 and 2; explode them one at a time").

Each destination's voice 1 over the range is **overwritten** (paste semantics, R-099, concert pitch kept). Markings copied to every destination: articulations, jazz articulations, ornaments, ties (where the same destination note continues), slurs (between the destination events that correspond to the source slur's ends), dynamics and hairpins, breath marks; **not** copied: lyrics, chord symbols, other text, fingerings, octave lines, grace notes (as for generated harmony, BBH §1 / ARR-021) `[confirm]`. Destinations whose active instrument is not the staff's at a time fail the command (`X-INACTIVE-INSTRUMENT`). Fresh IDs throughout.

### 13.2 Implode
**SPEC-021-R-139** "Implode" (NOT-048) MUST support two forms:
- **staves → one staff**: the selected range on several staves is combined into a destination staff (default: the top selected staff; or a chosen one). Where all sources have the same rhythm (same event boundaries and tuplets) at a time, their pitches form one chord there (duplicates of the same spelled pitch merged, M INV-018; equal semitone pitch with different spelling kept, R-041); where rhythms differ, each distinct source rhythm goes to its own voice (source order = voice order), up to the voice limit, else the command fails naming the first place;
- **voices → chords**: within one staff, voices whose rhythms coincide are merged into voice 1 chords; where they differ, they stay in their voices.

Markings: event-level markings present on any merged source event are put on the merged event once (exclusive groups R-094 resolved by the top source); dynamics at the same position and of the same kind are kept once; slurs and hairpins are kept from the top source and from others only where they differ `[confirm]`. Source staves other than the destination are left unchanged (implode copies; it does not delete), unless the parameter `clearSources = on`. *Reasoning:* reductions (a piano reduction of the horns) are built from the original parts, which must stay intact.

### 13.3 Slash notation
**SPEC-021-R-140** "**Fill with slashes**" (NOT-044) on a range MUST, for every selected staff and every bar in the range whose voice 1 is entirely silent: write one **slash note** (M R-059) per beat of the meter's beat grouping in voice 1 (a dotted-quarter slash per beat in compound meters; an irregular bar gets slashes per beat unit and a shorter last one), replacing the rests. Bars that contain notes are skipped and reported (Q-21-18 asks whether the owner wants them overwritten instead). The variant "**as a slash region**" creates a `slashRegion` spanner over the range instead (M R-022), which shows beat slashes without storing notes and leaves the cells untouched; it is offered for rhythm-section parts whose notes the user wants to keep hidden.

**SPEC-021-R-141** "**Rhythmic slashes**" (convert to rhythm slashes) on selected chords MUST replace each chord's notes by one slash note (fresh ID; the event keeps its ID, rhythm, ties between consecutive converted events, and event-level markings such as accents for kicks), and record nothing about the old pitches (undo restores them). "Slash note entry" is a note-input variant (`rest`-like flag `slash`, R-026) entering slash notes with the current duration.

**SPEC-021-R-142** A **slash staff** (staff type `slash`, M R-021) accepts only rhythm entry: pitch commands enter slash notes, and pasted pitched notes are **converted** to slash notes on paste (rhythm and event-level markings kept, pitches discarded and the conversion reported). *Reasoning:* M R-021 says a slash staff shows no pitches; storing hidden pitches there would make the staff's content disagree with what it shows. `[confirm]` (C-21-09: whether SPEC-041 instead wants slash staves to keep pitches as hidden data).

---

## 14. Chord symbols
*Inventory: NOT-013, NOT-055 (stored convention choice only), NOT-079, NOT-025 (fretboard diagrams, editing side); ARR-057 (conventions), NOT-014 (applying identified chords).*

### 14.1 Entry mode
**SPEC-021-R-143** Chord-symbol entry MUST be a sub-mode of the input state (R-026) with a caret at (staff, Position). It starts at the onset of the selected event, or at the selected chord symbol (which is then edited), on the selected staff. While typing, the text is a **draft** (view state, not in the document). The draft is **committed** as one transaction (create or replace the chord symbol at the caret, M R-077) when the user moves on; committing an empty draft over an existing symbol deletes it. Navigation:
- **Space**: commit and move to the **next beat or the next event onset in any voice of the staff, whichever comes first** (black-box: common notation programs move by beat or by note; the earlier of the two serves both lead sheets and busy rhythm parts) `[confirm]` (Q-21-16);
- **Shift+Space**: commit and move back the same way; **Tab** / **Shift+Tab**: next / previous bar start;
- a duration key while in this mode (profile-bound): move by that duration;
- **Escape**: discard the draft and leave the mode; **Enter**: commit and leave.

Each committed symbol is one undo step (SPEC-020-R-23 "Chord-symbol entry: one step per chord symbol"); the draft itself is not undoable except as text editing inside the box.

### 14.2 Parsing
**SPEC-021-R-144** The typed text MUST be parsed into the semantic form of M R-077 by this grammar (case-insensitive for the root letter; written here informally):

```
symbol      := "N.C." | "NC" | chord ( "/" bass )? ( "|" chord )?        ; "|" = polychord (upper | lower)
chord       := "(" chord ")" | root quality? extension? alteration* addition* omission* suspension?
root, bass  := letter accidental?            ; letter A-G; accidental: b, #, bb, ##, x, ♭, ♯, 𝄫, 𝄪
quality     := major | minor | dim | halfdim | aug | power
major       := "maj" | "ma" | "M" | "Δ" | "^"          (only meaningful with an extension: Cmaj7)
minor       := "m" | "min" | "mi" | "-"
dim         := "dim" | "o" | "°"
halfdim     := "ø" | "m7b5" | "h" | "-7b5"
aug         := "aug" | "+"
power       := "5"
extension   := "6" | "7" | "9" | "11" | "13" | "6/9" | "69"
alteration  := ("b" | "#" | "♭" | "♯" | "+" | "-") ("5" | "9" | "11" | "13") | "alt"   ; may be in parentheses, comma-separated
addition    := "add" ("2" | "4" | "6" | "9" | "11" | "13") | "add" accidental? number
omission    := ("omit" | "no") ("3" | "5" | "root")
suspension  := "sus" | "sus4" | "sus2" | "sus24"
```

Rules: "maj" without an extension means a major triad; "M" in upper case after the root is major, "m" in lower case minor (the only case-sensitive token) `[confirm]`; "7" alone with no quality means dominant; "m(maj7)", "mΔ7", "-Δ7" mean minor-major seventh; "6/9" after a root is an extension, while "/" followed by a letter is a bass; "+" directly after the root is augmented, "+" before a number is a raised alteration. The typed string is kept as the **display override** (M R-077) and the symbol is shown with the score's convention unless the user chooses "show as typed".

**SPEC-021-R-145** Text that does not parse MUST NOT be guessed (E6): if it starts with a valid root (and optional bass after "/"), the root and bass are stored semantically and the rest is stored as quality `other` with the text, so transposition still works; otherwise the whole text is stored as `other` with no root, is not transposed, and is reported once ("'Cfoo' isn't a chord symbol Jubelle understands; it will be shown as typed and won't transpose"). Proofreading lists such symbols.

**SPEC-021-R-146** In a **transposed** layout, the typed root and bass are **written** pitches of the staff's instrument and MUST be converted to concert (R-009; M R-079). On a staff of a non-transposing instrument, or in a concert layout, they are concert.

### 14.3 Editing and moving chord symbols
**SPEC-021-R-147** Chord symbols MUST be movable to the next/previous beat or event position on their staff (keyboard), copyable and pasteable with the chord-symbol filter category (§10), deletable, and changeable through the Properties panel field by field (root, quality, extensions, alterations, bass, parentheses), each as a `Set` on the semantic form. "**Copy chord symbols to staff**" (e.g. from the piano to the guitar) is a paste special with only the chord-symbols category. Chord symbols written by the chord identifier (NOT-014, SPEC-140) or by Big Band Harmony (M R-151) are created with these same primitives; the identifier never replaces an existing symbol (FB AF) and records provenance (M R-080).

### 14.4 Transposition
**SPEC-021-R-148** Chord symbols are transposed with the notes (§12): root and bass by the same spelled interval; a result with a double accidental, or with B♯, C♭, E♯ or F♭ where the key window (R-136 step 1) offers a simpler spelling, is respelled to the key-window spelling **of the destination key** (chord symbols are read by rhythm players who expect the key's normal names, e.g. D♭7 rather than C♯7 in A♭ major) `[confirm]`. The display override (typed text) is dropped when the root or bass changes, because the old text would be wrong.

### 14.5 Realise chord symbols
**SPEC-021-R-149** "**Realise chord symbols**" (NOT-079) on a range MUST write, for each chord symbol in the range on the source staff, a chord on a **destination** (by default the staff holding the symbols; or a chosen staff or pair of staves, such as a piano grand staff):
- **Duration**: from the symbol's Position to the next symbol, an "N.C.", or the end of the range, whichever comes first, written by `notate`; parameter `rhythm = sustained | perBeat` (sustained: one chord, tied as needed; perBeat: one chord per beat);
- **Chord tones** from the semantic form, following common jazz-theory practice (Levine): the triad from the quality (sus replaces the third; power chord is root and fifth); the seventh implied by the extension (6 = major sixth instead of a seventh; 9 implies the seventh; 11 implies the seventh and ninth; 13 implies the seventh and ninth); an **implied** natural 11th (on 13th chords) is **omitted on major and dominant chords**, because it clashes with the major third (Levine, avoid notes); an **explicitly written** natural 11th ("C11", "Cadd11", "Cmaj11") is kept, and on a chord with a major third the **third** is then omitted, the jazz reading of a dominant 11th as a suspended chord (C11 sounding as C9sus4, Levine) `[confirm]`; minor chords keep both the minor third and the 11th *(amended in review R5, M5: v0.2 dropped the 11th from "11" chords)*; with four or more tones above the bass, the **fifth is omitted first** (and the root, by parameter `rootless = on`, for upper-structure piano voicings); alterations replace the degree they alter (♭5 replaces 5, ♯9 adds a raised second, "alt" = ♭9, ♯9, ♭5 (♯11), ♭13 as the default altered set `[confirm]`); additions add; omissions remove; the bass note (slash bass, else the root) is the lowest note;
- **Voicing**, by parameter `voicing`: `close` (default: the bass note, then the other tones in close position above it within an octave), `rootPlusClose` (two staves: bass note in the lower staff in the octave below the middle-C region, tones in close position in the upper staff), `drop2` (close position with the second voice from the top dropped an octave);
- **Register and voice leading**: the first chord's top note is placed nearest to a target (default: the top line of the treble staff for the upper part `[confirm]`); each later chord chooses, among the inversions of its close voicing, the one with the **smallest total semitone movement** from the previous chord (common-tone voice leading, a standard teaching principle), keeping the bass in its own register;
- **N.C.** and symbols of quality `other` without a root: rests, reported;
- polychords: the lower chord voiced below, the upper chord in close position above it.

The destination range is overwritten (paste semantics), pitches are concert and spelled with the chord symbol's own spelling (root and degrees spelled as intervals above the root, M R-004), and generated notes are ordinary notes (they are not Big Band Harmony output and carry no generation tag). One undo step.

### 14.6 Fretboard diagrams
**SPEC-021-R-150** "Add fretboard diagram" for a chord symbol MUST create a diagram (M R-081) **linked** to it, using the first shape for that chord in the shape catalogue for the instrument's tuning (catalogue content: SPEC-039 `[confirm]`); "Add fretboard diagram" with no chord symbol creates an empty diagram for editing. When a linked chord symbol's root, quality or bass changes, a diagram that was created automatically and **not edited since** is regenerated in the same transaction; an edited diagram is left alone and marked as no longer matching (shown in editing view, never printed) `[confirm]`. Fret and finger editing on the diagram are `Set` operations on its per-string data.

---

## 15. Lyrics
*Inventory: NOT-015.*

### 15.1 Entry
**SPEC-021-R-151** Lyric entry MUST be a sub-mode of the input state with a caret at (staff, voice, sounding event, line number). It starts on the selected event (line 1, or the line of a selected syllable). The current syllable is a draft until committed; each committed syllable is one transaction (SPEC-020-R-23) creating or replacing the lyric syllable (M R-075) of that line on that event. Keys (profile-bindable; the meanings are fixed here):
- **Space**: commit the syllable as the **end of a word** and move to the next sounding event of the voice;
- **hyphen ("-")**: commit the syllable as **not the end of a word** and move to the next sounding event; pressing hyphen again on an empty draft moves one more event **without** a syllable (a melisma inside a word, shown by the derived hyphen line);
- **underscore ("_")**: on an empty draft after a word-final syllable, **extend** the previous syllable's extender over the next sounding event (a melisma at the end of a word, shown by an extender line, Gould) and move there;
- **elision** key (profile-bound; e.g. a modified Space): commit and start a **second syllable on the same event**, joined by an elision (M R-075);
- a literal space or hyphen inside a syllable (e.g. a multi-word syllable) is typed with a modifier;
- **Up/Down**: change line (verse) on the same event, committing first; **Left/Right** in an empty draft: previous/next event; **Escape**/**Enter**: commit and leave.

"Next sounding event" skips rests, spaces and the continuation events of tie chains (a tie chain sings one syllable), and stays in the caret's voice (M R-076).

**SPEC-021-R-152** **Syllabic types** MUST be derived from the word structure at commit and kept consistent by every lyric command: a syllable committed with a hyphen after it is `begin` (if the previous syllable on this line ended a word or there is none) or `middle`; a syllable committed as end of word is `end` (if the previous syllable on the line was committed with a hyphen) or `single`. Re-committing or deleting a syllable MUST update its neighbours' types on the same line so that no `begin`/`middle` is followed by a `begin`/`single` and no `end` is preceded by an `end`/`single` (e.g. deleting the middle syllable of "beau-ti-ful" turns it into "beau-ful" with types begin/end). Extenders are allowed only on `end` and `single` syllables (Gould: a word-internal melisma is shown by the hyphen alone); typing "_" after a `begin`/`middle` syllable behaves as a hyphen-skip.

### 15.2 Editing lyrics
**SPEC-021-R-153** Lyric commands on existing music MUST include: edit a syllable's text (an editing session, merged per syllable, SPEC-020-R-23); delete syllables (with the R-152 repair); toggle the "end of word" status of a syllable; **shift syllables** left or right by one sounding event within a selection (each syllable of the selected line moves to the previous/next sounding event; the syllable pushed beyond the selection's last event is refused with a message rather than dropped); set verse number and line kind (verse, chorus, translation) for a line in a range; set the verse label on the first syllable of a line; and **extend or shorten an extender** by one event. When rhythm edits split an event that has a syllable, the syllable stays on the first fragment and an extender that ended on the old event is moved to the **last** fragment (R-007); when its end event is deleted, the extender is re-targeted to the last remaining sounding event of the melisma at or after its host, or removed if none (this edit-level repair replaces SPEC-001's `nullify` policy for extenders, M R-161, so a melisma does not lose its line merely because one of its notes was edited) `[confirm]`.

### 15.3 Copy lyrics
**SPEC-021-R-154** "**Copy lyrics**" (NOT-015) MUST copy the syllables of chosen lines from a source (staff, voice, range) to a destination (staff, voice, same-length range starting at a chosen Position), by parameter `match`:
- `onset` (default): a syllable goes to the destination sounding event with the same relative onset; source syllables whose onset has no destination event are left out and counted;
- `order`: the k-th sung syllable goes to the k-th sounding event of the destination; syllables beyond the destination's events are left out and counted.

Syllabic types, elisions and verse labels are copied; extenders are recomputed so that they end at the destination event that corresponds to their source end (by the same matching), or are dropped. Destination syllables on the same lines are replaced. One undo step with a report.

---

## 16. Text, dynamics, tempo, rehearsal and timeline items
*Inventory: NOT-016, NOT-017, NOT-018, NOT-066 (editing side), APP-084, APP-086, APP-088 (timeline marker commands; UI is SPEC-097).*

### 16.1 Text entry
**SPEC-021-R-155** Text items (staff text, expression, system text, tempo text, rehearsal-mark labels, frame text) MUST be created at the selected Position (event onset or bar start) with an empty draft and an **editing session** (SPEC-020-R-21 to R-23): the creation and all typing in the same box are one undo step, ended as SPEC-020-R-22 says. Rich-text runs (M R-073) are edited inside the box (bold, italic, music symbols from SMuFL, field tokens in frame text). Committing an empty new text creates nothing (no step); emptying an existing text and leaving deletes it. The text **kind** is chosen by the command ("Add staff text", "Add expression", "Add system text", …), never inferred from the words.

**SPEC-021-R-156** **Playing techniques** MUST be created only by the "Add playing technique" command (from the catalogue identifiers of M R-215, with their displayed text), never by recognising words typed in plain text, so that text never changes playback silently (FB Y; M R-107, R-215). When the user types plain staff text that exactly matches a catalogue technique's text ("pizz.", "arco", "con sord.", "senza sord.", "open"), the application MAY show a non-blocking suggestion "Use as a playing technique?" which, if accepted, replaces the text by a technique item in a separate undo step `[confirm]`.

### 16.2 Dynamics and hairpins
**SPEC-021-R-157** "Add dynamic" MUST create a dynamic (M R-071) at the onset of each selected event's first sounding event (or at the caret), on the event's staff, with voice scope `all-voices` when the staff has one voice at that time, else the event's voice (M R-065). Typed dynamic text MUST be parsed: the standard kinds (ppppp … fffff, mp, mf, sf, sfz, sffz, sfp, sfpp, fp, rf, rfz, fz, n), with optional prefix and suffix words ("subito", "sub.", "più", "meno", "poco", "molto", "sempre") split off as prefix/suffix text; anything else becomes a custom-text dynamic (shown as typed, no level for playback unless the user sets an override) and is reported once. A dynamic of the same kind already present at the same Position and voice scope is replaced, not duplicated. On a **range**, "Add dynamic" places it at the range start only; "Add hairpin" creates one hairpin over the range (§17).

### 16.3 Tempo marks
**SPEC-021-R-158** "Add tempo mark" MUST create a tempo mark (M R-097) at the selected Position. Typed tempo text MUST be parsed into: optional text ("Allegro", "Medium swing"), a metronome equation "unit = BPM" where the unit is a note value with dots typed as a SMuFL note symbol, a letter code (w, h, q, e, s with "." for dots) or the shortcut notation of the profile, and BPM a positive number (decimals allowed, stored as a rational); "a tempo", "Tempo I", "Tempo primo" create relative marks referring to, respectively, the tempo before the last gradual change and the flow's first tempo mark (M R-097); a metric modulation "unit = unit" creates an equation mark. A tempo mark at a Position that already has one replaces it. Gradual tempo changes are lines (§17). Text without a recognisable BPM keeps the tempo in force for playback (it is text only) and is said so in the Properties panel.

### 16.4 Swing markings and automatic markings
**SPEC-021-R-159** Every command that creates, changes or removes a **positional swing change** or the score default feel, or switches the automatic swing marking setting (M R-214), MUST, in the same transaction, create, update or remove the **generated swing markings** so that SPEC-001-INV-041 holds (one marking per source, placed above the first tempo mark of the flow or at the flow start for the default feel, else at the change's Position; text by the chosen style). A user's edit of a generated marking's text converts the marking style to "custom description" for that source (the link stays); deleting a generated marking when the automatic setting is on MUST ask whether to turn off the automatic marking or only hide this one (hidden = visibility off, link kept) `[confirm]`.

### 16.5 Timeline markers
**SPEC-021-R-160** Timeline-marker commands (add at a Position, rename, move to another Position, change colour or comment, delete; M R-141) MUST be music-class transactions on the flow's marker list (they are document data, not view state), each one undo step, never creating notation and never printing (REQ Custom timeline markers). "Add marker here" anchors at the Position under the playhead or the selection start. Markers keep their anchor through bar edits (M R-162 item 3, R-120).

---

## 17. Lines and spanners
*Inventory: NOT-005 (ties are §7.8 and §9.6), NOT-017 (hairpins), NOT-022 (voltas, §11.8), NOT-037 (trill lines), NOT-039 (glissandos), NOT-041, NOT-044 (slash regions, §13.3), NOT-054 (cross-staff arpeggio), NOT-043 (cues, creation only), NOT-073 (ossia, creation only).*

### 17.1 Creating spanners from a selection
**SPEC-021-R-161** Spanner creation commands MUST derive the anchors from the selection, by kind (M R-083 to R-085):

| Kind | From a range or list | From a single event | In note input |
|---|---|---|---|
| slur | event anchors: the first and last sounding events of the selection in the **first selected voice** of each selected staff (one slur per staff); fails with `X-NO-TARGET` if they are the same event | from the event to the next sounding event of its voice | starts a **slur in progress** at the last entered event; its end follows each new entry until the slur command is given again or input ends (R-026) |
| hairpin, generic line, octave line, pedal, trill line, gradual tempo change | time anchors [range start, range end) on each selected staff (system scope for tempo changes, rehearsal-like lines) | [event onset, event end) | in progress, end follows the caret (end = the caret's time) |
| glissando, portamento; *(0.8, A-XREF-3)* hammer-on, pull-off (M R-221; that the glissando rule fits them is `[confirm]`) | note anchors: from each note of the first selected chord to the corresponding note (same order from the top) of the next selected chord; or exactly two selected notes | from each note to the corresponding note of the next sounding event in the voice | — |
| two-staff arpeggio, cross-staff tremolo | event anchors on two selected events of adjacent staves of one instrument | — | — |
| volta, bar repeat, ossia, cue, slash region, playback passage | bar-aligned or time ranges per their own rules (§11.8, R-162, §13.3, §20.4) | — | — |

A **trill line** created where the first event has no trill ornament adds one (M R-087). An **octave line** changes no pitches (M R-086); the displayed pitches under it shift by derivation, and note entry under it interprets typed pitches as displayed (R-009). A spanner of the same kind and the same anchors as an existing one is not duplicated (no-op, R-003).

**SPEC-021-R-162** **Bar repeats, ossias and cues.** "Add bar repeat (n bars)" on a bar range on one staff MUST require at least n bars before it in the flow (M INV-051) and, because the covered cells must be empty (M R-094), MUST fail if any covered cell holds notes, offering the variant "and clear those bars" (parameter `clear = true`). "Add ossia" creates an ossia spanner over the bar range with cells copied from the staff as starting content (fresh IDs) `[confirm]`. "Add cue" creates a cue spanner referring to a chosen source (player, instrument, staff, voices) over a range of the target staff (M R-089); the target range must be silent in voice 1 (cues are for rests), else the command fails with a message.

### 17.2 Changing spanners
**SPEC-021-R-163** Commands to **extend or shorten** a selected spanner MUST move its end (or, with a modifier, its start) to the next or previous anchor of the right kind: next/previous **event** of the same voice for event and note anchors (a note anchor moves to the corresponding note of the new event: same position from the top, clamped), next/previous **event onset in the staff** for time anchors, next/previous **bar boundary** for bar-aligned spanners. A change that would make start ≥ end (M INV-030) is refused. Properties (direction, style, text, playback kind of glissandos, hairpin niente) are `Set` operations, music-class; their on-page shapes are layout overrides (M R-121).

### 17.3 Deleting spanners
**SPEC-021-R-164** Deleting a spanner deletes only it (`Delete`). Deleting a trill **ornament** that a trill line starts from deletes the line too (they are one marking for the user) `[confirm]`; deleting a volta follows R-124; deleting a cue or slash region removes only the derived display.

### 17.4 Repair of spanners and attachments after edits
**SPEC-021-R-165** The reference-repair stage (R-005 step 3) MUST apply, in addition to M R-161:
- **note- or event-anchored** spanner whose anchor was deleted: re-target to the nearest surviving event of the same voice **inside the original span** (M `retarget-nearest`); if the result has start = end for a slur or glissando, delete it;
- an anchor event that was **split** by the command: a start anchor stays on the first fragment, an end anchor moves to the last fragment (R-007);
- a note anchor whose note was **re-pitched** keeps the anchor (same ID); a glissando whose two notes now have the same pitch is kept (the user may be about to change it) but reported once;
- **time-anchored** spanners: anchors follow the time-shifting rules (R-084); a range that collapses (start ≥ end) is deleted;
- **lyric extenders**: R-153;
- **ties**: R-049; **string assignments**: R-170; **written overrides**: M R-055;
- a **slur in progress** in note input whose start was undone or deleted is ended.

The repair is part of the same transaction (M R-161), so undo restores the original spanner.

---

## 18. Linked staves: standard notation and tablature
*Inventory: NOT-025, NOT-086 (fretboard), NOT-053 (editing side of custom staff types: none beyond what is here).*

### 18.1 Mirror staves
**SPEC-021-R-166** "Add tablature staff" to a fretted instrument that has a tuning (M R-027) MUST create a **mirror staff** of staff type `tablature` whose source is the instrument's notation staff (M R-020, INV-007); "Add notation staff" to a tablature-only instrument does the reverse (the existing tablature staff stays the source, and the new standard staff mirrors it) `[confirm]`. A mirror has no content: every selection or edit made on it MUST be resolved to the source's notes and events (R-004) before the command runs. Removing a mirror staff deletes only that staff. Converting which staff is the source ("make tablature the main staff") moves the cells to the other staff (`Move`, IDs kept) and swaps roles, in one transaction.

### 18.2 Tablature and fretboard entry
**SPEC-021-R-167** On a tablature staff (or on a notation staff with the "tablature entry" variant), note input MUST have a **string caret** (string index) in addition to the caret of R-026: Up/Down move the string caret; typing **digits** enters a **fret number**: a digit starts a fret; a second digit typed within the **digit window** (default 600 ms `[confirm]`, C-21-10) extends it to a two-digit fret when the result is ≤ the tuning's fret count, otherwise the second digit starts a new entry; Enter or a non-digit key ends a fret at once. The entered pitch is the concert pitch of (open string + capo + per-string offset + fret) (M R-027, R-058), spelled by §12.6, with the note's **string assignment** set to the caret's string. A fret beyond the fret count fails with `X-RANGE-LIMIT` ("Fret 27 is beyond this guitar's 24 frets"). Entering a fret on another string at the same caret position (add-to-chord variant, or simply a string change without advancing, profile preference) adds the note to the chord; two notes on the **same string** in one chord are refused ("One string can't play two notes at once"). Duration, rest, tie and tuplet commands are those of §7.

**SPEC-021-R-168** The **on-screen fretboard** (NOT-086) MUST call the same command with (string, fret), and the **on-screen keyboard** calls pitch entry (R-058). Clicking an open string enters fret 0.

### 18.3 String assignments under editing
**SPEC-021-R-169** "Move to string above/below" MUST keep the pitch and change the string assignment, failing with `X-RANGE-LIMIT` when the new fret would be below 0 or above the fret count, or with a message when another note of the chord already uses that string. "Reset string" removes the assignment (the string is then derived by the tablature rules, SPEC-041).

**SPEC-021-R-170** When a pitch change, transposition, paste, tuning change or capo change leaves an assigned string unable to produce the note (M INV-024), or puts two notes of a chord on one string, the repair stage MUST **remove** the assignment of the affected note (the derived string takes over) rather than choose another string itself, and report the count once per command ("4 notes were moved to strings chosen automatically"). *Reasoning:* the derived choice belongs to the tablature rules (SPEC-041); repeating them in the editor would risk two disagreeing algorithms.

**SPEC-021-R-171** Changing the **tuning** or **capo** (a capo change at a Position is a staff attachment, M R-027) MUST keep concert pitches (frets change by derivation) and apply R-170. A command variant "**keep frets**" (for re-tuning a part written for another tuning) MUST instead re-pitch every note on that staff with a string assignment so that its fret stays the same, as one transaction.

### 18.4 Other staff pairs
**SPEC-021-R-172** Staves of **different instruments** are never linked by this section; following one instrument's music in another is a linked passage (§19) or a cue (M R-089). A **percussion** instrument shown on both a five-line kit staff and single-line staves is outside this version (one staff type per staff) `[confirm]`.

---

## 19. Linked passages (editing side)
*Inventory: NOT-030, ARR-059, ARR-060, ARR-061, ARR-065 and ARR-067 (engine side); ARR-062 to ARR-064 and ARR-066 are interface items for SPEC-141, which this section serves.*

### 19.1 Division of work with SPEC-141 `[confirm]`
**SPEC-021-R-173** This section defines **what happens to the music**: creating and removing links, which edits follow, how they follow, own edits, Re-sync, Unlink, and bar operations. SPEC-141 (v0.2, Reviewed (agent); *0.4: was "not yet written", C-141-02*) defines the interface (the on-score bracket with link icon and the leading staff's name, never printed; "Link to…" target picking in the score; the Properties section; the "your own" dots; a Linked Passages panel; wording with no technical text) and MAY refine defaults. This section assumes from SPEC-141 and, where marked, asks SPEC-001 for:
- (a) the commands `link.create`, `link.createAndMatch`, `link.setCategories`, `link.setPitchRelation`, `link.resync`, `link.unlink`, `link.delete` with the parameters below, issued by the UI;
- (b) a per-follower **"pitch guessed" mark** set (element IDs of follower notes whose pitch was inferred by R-180), stored like own-edit marks, shown in editing view, cleared when the user edits the note or chooses "Accept guessed pitches". *(0.4)* SPEC-001 v0.3 R-131 now stores it as the follower's **guessed notes** set (SPEC-141-R-05, R-36); until that model field is implemented, guessed notes are listed in the step's report and selected after the command (C-21-03);
- (c) a per-group **"rhythm sync suspended"** state (R-191), derived (not stored) from unequal passage durations.

### 19.2 Categories of edits
**SPEC-021-R-174** Every change that a command makes inside a leader passage MUST be classified into exactly these **sync categories** (REQ Linked; M R-131), from the transaction's primitives after the repair stage:

| Category | Changes that belong to it |
|---|---|
| `rhythm` (note positions and rhythms) | the set of onsets of sounding events and rests in the passage's voices; events created, deleted, split or merged; tuplets created, removed or changed; a note turned into a rest or a rest into a note |
| `durations` | the length of a sounding event whose onset is unchanged (and the rest that follows it), with the set of onsets unchanged |
| `articulations` | event-level articulations, jazz articulations, ornaments, fermatas, single-note tremolo strokes, arpeggios |
| `dynamics` (dynamics and expression markings) | dynamics, hairpins, expression text, playing techniques (M R-215) |
| `markings` (slurs, ties and other markings) | slurs, ties, glissandos, trill lines, breath marks and caesuras, generic lines on the staff |
| *pitch* (not a REQ category; governed by the follower's pitch relation, M R-131) | spelled pitches of notes, chord membership (notes added to or removed from a chord without a rhythm change) |
| *never synced* | lyrics, chord symbols, fretboard diagrams, fingerings and string numbers, string assignments, noteheads, staff text, octave lines, clefs, cue spanners, beam modes, stem and layout flags; grace notes when the follower's pitch relation is `independent` are not copied, and a leader change that creates, removes or changes them is refused for such a follower by R-233 rather than skipped silently `[confirm]` (Q-21-14, Q-21-25) |

*Reasoning:* the REQ lists five kinds; "never synced" lists what belongs to one player (fingering, octave lines, words) or to the staff's display. Grace notes carry pitches that cannot be derived for an independent follower; R-183 handles them for transposing relations.

### 19.3 Creating a link
**SPEC-021-R-175** `link.create(leader range, target staves, categories, pitch relations, follower start)` MUST create a linked-passage group (M R-131): the **leader passage** is the selected range on one staff with its voice set (the filter's voices, default voice 1); each **follower passage** is on one target staff, with the same voice set mapped in order, starting at `follower start` (default: the leader's start, δ = 0; a different start, δ ≠ 0, links passages at different places, e.g. a recapitulation) and with the leader's duration. It MUST refuse (with a message, no transaction):
- passages of unequal duration (M R-132), or a follower running past the end of the flow (*0.4, SPEC-141-R-25, §20.3 item 12:* the refusal offers **"Add bars and link"**, which appends the bars needed at the end of the flow, as R-099 does for paste, and links in the same transaction; declined, the refusal stands);
- a follower on the leader's own staff and voices (M INV-047), or overlapping in time and voices **any passage of any group** on its staff (an element belongs to at most one passage) `[confirm]`;
- a pitch relation other than `independent` for a percussion follower.

Any combination of categories is allowed, including `durations` without `rhythm` and `rhythm` without `durations` (R-179, R-181). Categories default to all five; the pitch relation defaults to `independent` (REQ example "preserving their individual pitches and octave differences").

**SPEC-021-R-176** **Linking changes nothing in the music** (FB AG). At creation the **correspondence map** (M R-131) MUST be built by matching each leader sounding event with the follower sounding event (in the mapped voice) that has the **same relative onset** (onset − passage start). Wherever leader and follower differ in a synced category at link time (unmatched events, different lengths, different articulations…), the differing follower elements (and, for differences of rhythm, every follower event and rest in the differing beat) MUST be marked **own** (M R-131 own-edit marks), so they are protected exactly like later hand edits. `link.createAndMatch` = `link.create` followed by `link.resync` (R-187) on every follower, in one transaction, for users who want the followers to take the leader's rhythm and markings at once. *(0.4, A-XREF-1; SPEC-141-R-23, R-103, §20.3 item 11.)* A third start option, **`copyLeader`** ("Fill with the leading staff's notes"), overwrites the follower span with the leader's music by SPEC-141-R-23 (every follower event then corresponds; nothing is own; nothing is guessed). Both writing options (`createAndMatch`/`matchRhythm` and `copyLeader`) are subject to SPEC-141-R-103: where a target already has notes in its span that the option would remove or change, the number of notes replaced is stated per target, the option is not preselected for that target, and an explicit confirmation is needed with Cancel as the default; `keep` (this requirement's "linking changes nothing") stays the default.

### 19.4 Propagation
**SPEC-021-R-177** **When propagation runs.** After the repair stage of every music-class command (R-005 step 4), for each link group whose **leader passage** intersects the regions the command touched, and for each **linked** follower, the edit layer MUST compute follower primitives for each category that has a change (R-174) and that the follower syncs, and add them to the same transaction. Followers are processed in score order. Propagation reads the leader's state **before** and **after** the command (both available inside the transaction) and the follower's state before. It never triggers further propagation (SPEC-021-INV-07). Direct edits inside a follower passage are not propagated anywhere (R-186), pending Q-21-12.

**SPEC-021-R-178** **Change region.** For a category c, the leader's change region is the smallest span [a, b) of passage time, extended outwards to event boundaries in **both** the leader (before and after) and the follower, that contains every change of category c. The corresponding follower span is [a + δ, b + δ). Propagation of c MUST change nothing in the follower outside that span.

**SPEC-021-R-179** **Rhythm.** If `rhythm` changed and is synced, the follower's voice streams over its change span MUST be replaced by the leader's **new** streams over [a, b), with each leader segment's payload mapped as follows:
- a leader rest → a rest;
- a leader sound whose first event **existed before** the command and had a corresponding follower event f → f's notes (same note IDs, same pitches, same note-level data); if the leader event was split into several fragments, each fragment maps to the corresponding fragment of f (R-007), tied as in the leader;
- a leader sound with no prior correspondence (a new note) → pitches by R-180;
- leader atomic blocks → the same tuplet or tremolo structure in the follower, with each member mapped by the two rules above; for an `independent` follower, a change that would need a guessed pitch for a tuplet member is refused by R-233 *(review R5, M7)*.

The **length** of each follower sound is the leader's new length if `durations` is synced; otherwise it is the follower's old length for mapped events (cut at the next onset if that onset is now earlier; the rest of the time an implicit rest) and the leader's length for new events. Follower attachments in categories that are **not** synced stay on their events (events keep their IDs) or, if their event disappeared, follow the deletion policies. The correspondence map is updated in the same transaction: new pairs for new events, removed pairs for deleted ones. *(0.4, A-XREF-1; SPEC-141-R-105, §20.3 item 18, review R10 M4.)* Whenever propagation (here or by R-181) removes a sounding follower note or replaces it by a rest or another note, the command's notice MUST say so with a count per follower, every time (whether or not those staves are shown in the current layout), and the undo step's details MUST list the places (bar and beat, R-012); pitch changes made by a non-`independent` relation are reported as "changed", not "removed".

**SPEC-021-R-180** **Pitch of a new follower note** (independent pitch relation). A follower note created because the leader has a **new** sounding event MUST get its pitch by **parallel diatonic motion**: take the nearest earlier sounding leader event p in the passage that has a corresponding follower event fp; the new follower pitch is fp's pitch moved by the same number of **diatonic steps** as the leader moved from p to the new event, with the alteration of the key in force at the follower (chromatic deviations of the leader note from its key copied, as in R-132); if there is no earlier pair, use the nearest later pair (moving backwards); if the passage has no pair at all, the follower gets a **rest** instead and the step report says so. Every pitch made this way is **marked as guessed** (R-173 (b)) and listed in the step report ("3 notes in Trumpet 3 were given pitches by following Trumpet 1's motion; please check them"). `[owner]` Q-21-13 whether the owner prefers this, a repeat of the previous follower pitch, or a refusal. *Reasoning:* section writing (the REQ example: four trumpets) mostly moves in parallel; following the leader's diatonic motion is the guess most often right, and flagging it keeps it honest (E6).

**SPEC-021-R-181** **Durations only.** If `durations` changed (and `rhythm` did not), each changed leader sound's new length MUST be applied to the corresponding follower event (overwrite within the follower span: lengthening overwrites the follower's following rest; if it would overwrite a follower **sound** that the leader did not have, the follower is skipped for this change as in R-185).

**SPEC-021-R-182** **Attachments and spanners** (`articulations`, `dynamics`, `markings`). For each created, deleted or changed leader item of a synced category:
- **event-level** items: applied to the corresponding follower event (created with a fresh ID; deleted or changed: the follower item of the **same kind** on the corresponding event, unless it is own-marked);
- **staff-position** items (dynamics, expression, breath marks): applied at the same relative Position in the follower passage (voice scope mapped with the voice set);
- **spanners**: created between the follower elements corresponding to the leader's anchors (note anchors map by note order from the top of the corresponding chord, clamped); a spanner whose anchors have no correspondence in the follower is skipped and counted in the report; time-anchored spanners map by relative time;
- **ties**: a leader tie created or removed between two notes maps to the follower notes in the same order from the top, only if the follower notes satisfy M INV-026 (equal pitch); otherwise skipped silently is **not** allowed: it is counted in the report.

**SPEC-021-R-183** **Pitch relations other than independent.** If the follower's pitch relation is `transpose by spelled interval i`, *(0.4, SPEC-141-R-11, R-12, §20.3 item 17)* `transpose by written interval` (applied through SPEC-141-R-12: the concert interval is the written interval adjusted by both instruments' transpositions at that time), or `diatonic shift by n steps`, then (a) pitch changes in the leader MUST be propagated: each follower note corresponding to a changed leader note (same order from the top) gets the leader's new concert pitch transposed by i (exact, M R-004) or moved by n diatonic steps in the follower's key (R-132), (b) R-180 uses the same rule instead of parallel motion, so nothing is guessed, and (c) grace notes are propagated as notes are (under `rhythm`).

**SPEC-021-R-184** **Correspondence maintenance.** Every command that creates, deletes, splits or merges events inside a passage (leader or follower) MUST keep the correspondence map consistent with M INV-047 in the same transaction: keys only for live leader events inside the leader passage, values only for live follower events inside the follower passage; split events map fragment to fragment; merged events keep the first pair; pairs whose follower event was deleted by a direct follower edit are removed (that span is own, R-186).

**SPEC-021-R-185** **Own edits win.** If the follower change span for `rhythm` or `durations` contains any **own-marked** event or note, that follower MUST be **skipped for this change** as a whole for those categories (other categories still apply per item), and the step report says so ("Trumpet 3 kept your own notes in bar 5 and didn't follow this rhythm change"). For attachment categories, own-marked follower items are left unchanged individually. *Reasoning:* REQ "Changes … should not unexpectedly overwrite independent musical differences"; applying half a rhythm change around a hand-edited note would produce a rhythm neither the leader nor the user wrote.

### 19.5 Own edits, Re-sync, Unlink and options
**SPEC-021-R-186** **Direct edits in a follower.** ~~Pending the owner's answer to Q-21-12 (SPEC-001 Q-05),~~ *(0.6, R16)* As the owner decided on 9 Dec 2026 (OD-901: SPEC-001 Q-05, edits in a follower passage stay local; the first half of Q-21-12), a command whose core changes elements inside a linked follower passage MUST NOT propagate them, and MUST add to the follower's own-edit marks: every follower event, note and attachment the core created or changed, and every rest left where it deleted a sound (FB AF "hand-changed target notes are marked as the user's own and skipped by syncing"). Pitch edits on a follower with the `independent` relation are **not** own edits (pitches are the follower's own anyway), except on guessed notes, where they clear the guessed mark.

**SPEC-021-R-187** **Re-sync** (`link.resync(follower, optional range)`) MUST, in one transaction, for the follower (or the part of it inside the range): remove own-edit marks; rewrite the follower's synced categories from the leader as if every leader element had just been created (rhythm by R-179 with the current correspondence, new pitches by R-180 or R-183; attachments of synced categories made identical to the leader's, the follower's own items of those categories deleted); and rebuild the correspondence map. Pitches of events that keep a correspondence are kept. *(0.4, A-XREF-1; SPEC-141-R-38, R-39, §20.3 item 16.)* When a Re-sync would remove or change the follower's own **music** (not only markings), it SHOULD first state what it will replace, with Cancel as the default (re-sync of a single own-mark dot does not ask) `[owner]` SPEC-141 Q-141-09. In a group whose rhythm sync is suspended (R-191), Re-sync MUST still apply the attachment categories and MUST refuse `rhythm` and `durations` with the suspended-state message and the "Make the same length" action.

**SPEC-021-R-188** **Unlink** (`link.unlink(follower)`) MUST remove the follower's link record (its follower object) from the group *(0.4, SPEC-141-R-07, R-40, §20.3 item 10; v0.3 said "set the follower to unlinked and remove it from the group's propagation"; SPEC-001 v0.3 R-131 stores no unlinked state)* (M R-131), keeping its music unchanged and discarding its own-edit marks and guessed-pitch marks (the notice gives the number of unchecked guessed pitches and offers "Select them", SPEC-141-R-36); the other followers stay linked (REQ "unlink individual passages without affecting the remaining"). **Unlinking the leader** (or deleting the leader passage by deleting its bars or by cutting it) MUST promote the **first remaining linked follower in score order** to leader (FB AG), discard its own marks and its guessed-pitch marks (*0.4, SPEC-141-R-15 item 1, §20.3 item 15:* the step report gives the number of unchecked guessed pitches and offers "Select them"), and rebuild the correspondence map from the new leader to every other follower by R-176 (differences become own marks: nothing changes in the music). A group left with no linked follower is deleted (M INV-047). `link.delete` removes the whole group; the music stays.

**SPEC-021-R-189** **Changing categories or pitch relation** after linking (FB AG "the sync options can be changed after linking") MUST NOT change any music; it is a `Set` on the group or follower. Switching a follower to a transposing or diatonic relation MUST NOT re-pitch it until Re-sync; differences in pitch at that moment are marked own for the pitch category.

### 19.6 Refusals
**SPEC-021-R-190** A leader command MUST fail **as a whole** with `X-LINK-REFUSED` (E6; FB AG "refused with a message, never guessed"), naming the follower and the place and suggesting Unlink or an edit of the follower, when a follower cannot follow a synced change:
- the follower change span contains a tuplet, tremolo or grace group that has no counterpart in the leader's old content (the structures differ), and the change touches it;
- the follower span would make an atomic block cross a barline (possible when δ is not a whole number of bars, or the follower's bars differ);
- the follower's instrument is not active at that time (M INV-006), or its staff kind cannot hold the mapped content (pitched onto percussion with a non-independent relation);
- the change would need a voice beyond the follower staff's usable maximum.

*(0.4, A-XREF-1; SPEC-141-R-12, §20.3 item 14.)* A leader command MUST also fail as a whole, with `X-RANGE-LIMIT` (R-011) rather than `X-LINK-REFUSED`, when a follower's non-`independent` pitch relation would give a follower note a pitch that M INV-025 does not allow (outside C−1…G9, or an alteration beyond ±3), naming the follower and the place.

Own-mark conflicts are **not** refusals (R-185). A refused command leaves the document unchanged (M R-179).

**SPEC-021-R-233** *(added in review R5, M7; FB AG "a rhythm change involving tuplets or grace notes in a linked passage is refused with a message, never guessed", behaviour verified by the owner, FB F)* For a linked follower with the `independent` pitch relation that syncs `rhythm`, a leader command whose change span creates, removes or changes a **tuplet** or a **grace group** MUST be refused with `X-LINK-REFUSED` ("Trumpet 3 can't follow this change: it has its own pitches, and the triplet in bar 5 would need notes Jubelle would have to guess. Unlink Trumpet 3 or change it first."), **unless** every follower note that the change needs already exists with a correspondence (for example a tuplet removed where the follower's members map one to one, or a tuplet whose members are all existing corresponding events), so that no pitch is guessed. Followers with a `transpose` or `diatonic shift` relation follow such changes (R-183), since nothing is guessed. Whether to keep this delivered behaviour or to allow guessed, flagged pitches as R-180 does for ordinary new notes is owner question Q-21-25.

### 19.7 Bars and linked passages
**SPEC-021-R-191** Bar operations MUST treat passages as time ranges (M R-132, R-161, R-212):
- bars inserted **before** a passage move it (anchors on bar IDs); bars inserted **inside** a passage extend it (FB AF); when all passages of a group contain the insertion point (the common case: the same bars in several instruments), they all grow equally and stay linked; the new bars hold no correspondences until edited;
- when bar insertion or deletion leaves the passages of a group with **unequal durations** (passages at different places in the music), `rhythm` and `durations` propagation for that group is **suspended** (R-173 (c)): attachment categories continue through the correspondence map, and SPEC-141 shows the suspension with a one-step fix "Make the linked passages the same length" (insert or delete the same bars in the other passages, as one transaction) `[owner]` Q-21-12; *(0.4, A-XREF-1; SPEC-141-R-51, R-104, §20.3 items 7 and 18, review R10 M2)* the fix offers two methods, neither preselected pending SPEC-141 Q-141-10: inserting or deleting the same bars (a whole-score operation, R-110) or changing the link ranges instead ("Link the following bars too" / "Stop linking the extra bars", which changes no music); when the first method would **delete** bars, it MUST state how many notes the deletion removes in the whole score, naming the staves, and need an explicit confirmation with Cancel as the default, and if the bars to delete hold any note outside the group's passages that method MUST NOT be preselected and "Stop linking the extra bars" MUST be listed first (the model is R-114's `discard` pattern);
- deleted bars **clip** passages; a passage deleted entirely is removed from its group (FB AF "deleting the whole passage removes the link"), with leader promotion by R-188;
- moving bars moves passages wholly inside them (M R-212 (c)); cut and paste follow R-106.

### 19.8 Scope
**SPEC-021-R-192** Linked passages MUST work in every voice set (not only voice 1) and from every layout (full score, parts, custom layouts), since edits in any layout change the shared music (M R-114), lifting the limits accepted in the legacy version (FB AG "voice 1 only; full score only"). An edit made on a condensed staff resolves to the real notes first (R-004) and then propagates normally.

**SPEC-021-R-193** If the owner decides that edits in a follower **should** propagate (Q-21-12), the algorithm of §19.4 applies with the edited follower acting as leader for that one command (its own δ and correspondence inverted), the other passages as followers, the real leader included; no cascade. The model already stores roles so either behaviour is possible (M R-133). Until then, R-186 holds.

**SPEC-021-R-234** *(added in 0.4, A-XREF-1; SPEC-141 §20.3 items 1–9, C-141-02)* **Refinements adopted from SPEC-141.** SPEC-141 (Reviewed (agent)) refines this section; the following SPEC-141 rules apply as part of it, and where they add to a requirement here, the SPEC-141 rule governs:
1. SPEC-141-R-19: writes into follower passages by link commands (`initialContent`, Re-sync, make-same-length) are not direct follower edits (no own marks except as stated) and do not propagate (refines R-177, R-186);
2. SPEC-141-R-14: deleting a synced attachment or spanner directly in a follower adds its category to the own mark of its host event or position, so the leader's next change does not bring it back (refines R-182, R-186);
3. SPEC-141-R-20 item 1: which leader voices are taken when several voices hold music (refines R-175's "default voice 1");
4. SPEC-141-R-30: passage-boundary rules for change regions (refines R-178);
5. SPEC-141-R-43: re-ticking a category own-marks the differences that arose while it was off (refines R-189);
6. SPEC-141-R-49: bars moved into a passage, and bars rearranged inside a leader only (refines R-116, R-191);
7. SPEC-141-R-51: the second make-same-length method (stated in R-191);
8. SPEC-141-R-54: contained passages leave their group before a Cut's core (stated in R-005 step 0);
9. SPEC-141-R-15 item 3: the report when a promoted leader's followers had relations other than `independent` (refines R-188) `[owner]` SPEC-141 Q-141-06.
Owner questions Q-21-12, Q-21-13 and Q-21-25 (DN-18, DN-31, DN-29) stay open with their defaults; SPEC-141 does not decide them.

---

## 20. Players, instruments, staves, flows and setup operations
*Inventory: NOT-019, NOT-020, NOT-050, NOT-076 (flow tacet), NOT-043; CND-054 (condensing commands, engine side); PLY-070 (playback passage creation, engine side). Interfaces with New Score and templates: SPEC-090, SPEC-099.*

### 20.1 Players, instruments and staves
**SPEC-021-R-194** The edit layer MUST provide, as music-class transactions:
- **add player** (with one or more instruments from the catalogue; creates its part layout, M R-112, and adds it to the full score and flows); **remove player** (deletes its instruments, staves, cells, playback setup and part layout; refused without the UI's confirmation parameter when it holds notes, and reports how many bars of music go); **reorder players** and **group players** (M R-014, `Move`);
- **add instrument to a player** (a doubling); **remove instrument** (refused while it has instrument changes pointing at it unless they are removed in the same transaction, M R-161 `forbid`);
- **change instrument type** (e.g. B♭ trumpet → C trumpet; alto sax → soprano sax): keeps concert pitches (R-133) and the music, re-derives written pitches, removes invalid written overrides (M R-055) and string assignments (R-170), keeps the player's name unless it was the default name `[confirm]`;
- **add/remove staff** of an instrument (e.g. a second staff for a harp; removing a staff with music asks first), and the mirror staves of §18;
- **flows**: add, delete (with confirmation), reorder, set the players taking part (a player removed from a flow is tacet there; its cells in that flow are deleted, M INV-008), set flow title and number.

### 20.2 Instrument changes (doublings)
**SPEC-021-R-195** "**Change instrument here**" (NOT-019) for a player at Position p (a bar start or an event position of the outgoing instrument's voice 1, M R-018) to instrument J MUST, in one transaction:
1. create the instrument-change record (M R-016);
2. **move the music** that lies after p, up to the player's next instrument change (or the flow end), from the outgoing instrument's staves to J's corresponding staves (staff i to staff i; extra staves of the outgoing instrument: refuse if they hold notes there), keeping concert pitches and IDs (`Move`; partial bars split at p with `notate`, tuplets crossing p refused with `X-SPLITS-ATOMIC`): "from here on, this music is played on the flute";
3. warn (not refuse) when the outgoing instrument still sounds within the doubling warning time before p, a check owned by proofreading (ARR-071).
"**Remove instrument change**" moves the music back to the previous instrument by the same rule. *Reasoning:* M R-016 makes music belong to the instrument that plays it; moving the music, rather than leaving notes on an inactive instrument (M INV-006), is what the user means by "switch to flute here".

### 20.3 Score-wide and flow-wide settings
**SPEC-021-R-196** Edits of tempo maps, swing assignments (with R-159), articulation-playback levels, repeat playback switches, recorded-tempo takes (one transaction per take, FB Q), playback setup and mixer state, drum-kit definitions (a component in use cannot be deleted without remapping or deleting its notes, M R-161 `forbid`), tablature tunings (R-171), chord-symbol conventions, style values, engraving rules and presets (FB AA), metadata (title, composer and so on; the printed-title edit offered at project rename, SPEC-010) MUST each be ordinary transactions through this command layer, so that each is one undo step with a plain name. Their semantics belong to the specifications that own the data (SPEC-06x, SPEC-03x, SPEC-080); this section only requires that they go through the same pipeline (§5.2).

### 20.4 Playback passages and condensing changes
**SPEC-021-R-197** "Create playback passage" on a range MUST create **one playback passage per instrument** in the selection (FB Z; M R-136) covering the range, with an empty override block (the UI then sets values, each value change a `Set` merged per Properties field, R-015 (b)). Overlaps are allowed (M R-136 precedence).

**SPEC-021-R-198** Condensing commands (CR "Editing": *Show players separately (from here)*, *Condense here*, *Reset to automatic*) MUST be **layout-class** transactions (R-006) that create, change or delete condensing changes (M R-128) in the active layout, anchored to the Position of the selection start (and end, for a range), never touching the music. Edits on condensed staves follow R-004 and SPEC-083 (an a2 note edit asks once per session whether to change both players, CR).

---

## 21. How commands decompose into primitives (interface with SPEC-001 and SPEC-020)

### 21.1 The transaction a command produces
**SPEC-021-R-199** Every command's proposal (§4) MUST be turned into exactly one SPEC-001 transaction (M R-170) through SPEC-020's history (SPEC-020-R-02), carrying the items SPEC-020 needs (its interface I-6, `[confirm]`):
- **name**: a message key and parameters (SPEC-020-R-15), with user content (typed text, lyrics, titles) marked as content (SPEC-020-R-16); e.g. `add-articulation{kind=staccato, count=128}`, `paste{staves=4, bars=8}`, `link-propagate` is never a separate name: propagation is named after the user's command (SPEC-020-R-17);
- **selection before and after** in M R-166 form (R-013);
- **origin**: user command, script (with its name), recording, generator, or recovery (SPEC-020-R-04 item 5);
- optionally a **merge key** and an **editing-session token** (SPEC-020-R-21), only for the coalescible families of R-015 (b): text-box typing (key = text item ID, session = the box's editing session), lyric syllable (key = syllable host and line), chord symbol (key = Position and staff), Properties field changes (key = (element IDs, property)), arrow-key nudges of layout offsets on the same selection within 1 s (key = (selection, "nudge")), drags (one commit at release, so no merging is needed). Note input, pitch changes and every other command never carry a merge key (SPEC-020-R-23).

**SPEC-021-R-200** Commands MUST allocate all IDs they need with one `AllocateIds` at the start of the transaction (M R-156), in a deterministic order (the order in which the core creates objects), so that the same inputs give the same IDs (R-002). Commands computed **off the editing thread** (the large-edit path, ARCH-R-58) MUST use provisional IDs remapped by the writer (M R-175), and declare whether they are rebasable (default: not rebasable; the computation is re-run on the new snapshot if the user edited meanwhile).

### 21.2 Decomposition table
**SPEC-021-R-201** Each command family MUST use only the primitives listed for it below (plus `AllocateIds`); a test checks the primitive kinds each command emits. The pattern "ReplaceItems per cell" means one `ReplaceItems` per (staff, bar, voice) whose items change (M R-168, R-209), never one per event.

| Command family | Primitives (in order) |
|---|---|
| Enter note/rest/chord (overwrite), set duration, dots, halve/double, tuplet create/remove/change, grace add/remove/convert, split/join tied notes, regroup rhythms | `ReplaceItems` per touched cell (IDs kept per R-007); `Set` ties (`tie forward`) across cells; `Create` a cell when a cell was absent (or `ReplaceItems` on its implicit voice 1, if the model exposes absent cells that way `[confirm]`); `Delete` a cell when it returns to "voice 1 bar rest only" |
| Insert-mode entry, insert time, delete time | `Move` for every kept event that changes cell (R-231); `ReplaceItems` on every cell from the insertion point to the ripple boundary in the ripple scope; `Set` anchors of moved attachments and spanners (M R-038); `Create` appended bars (§9.3) |
| Pitch, accidental, respell, transpose, repitch | `Set` on note pitches and written overrides; `Set` chord-symbol roots/bass; `Set`/`Create`/`Delete` key changes for keys (R-128); `ReplaceItems` only when the note count of a chord changes (repitch) |
| Delete (notes, events, range), cut, clear bars | `ReplaceItems` (events → rests); `Delete` attachments and spanners; deletion-policy primitives (M R-161) |
| Move to voice, exchange voices, explode-to-voices, implode | `Move` for whole events and notes keeping IDs (M R-209 (d)); `ReplaceItems` for the rests left behind and the fill of new voices; `Create`/`Delete` cells |
| Paste, repeat selection, explode, realise chord symbols, fill with slashes | `Create` (attachments, spanners, cells) and `ReplaceItems` (voices) with fresh IDs; `Set` ties at the edges |
| Add marking, toggle marking, dynamics, text, chord symbol, lyric, tempo mark, rehearsal mark, timeline marker | `Create` / `Delete` / `Set` on attachments and markers |
| Lines and spanners | `Create` / `Delete` / `Set` (anchors and properties) on spanners |
| Insert/append bars | `Create` bars (cells absent); `Set`/`Move` flow-start objects (M R-210) and `Create` copies at the old first bar (R-108) |
| Delete bars, remove empty trailing bars | `Delete` cells, hosted attachments and structure; `Set` clipped ranges and moved anchors (M R-162, R-211); `Set` ties; `Delete` bars |
| Split, join, set bar duration, pickups | `Set` bar duration, `irregular`, numbering; `Create`/`Delete` bars; `Move` for kept events that change cell (R-231); `ReplaceItems` on affected cells; `Set` anchors |
| Time-signature change | `Create`/`Set`/`Delete` meter change; `Set` bar durations; `Create`/`Delete` bars; `Move` for kept events that change cell (R-231); `ReplaceItems` on every cell of the scope; `Set` re-anchored anchors (R-120) |
| Move bars | `Move` bars (M R-163); `Create`/`Set`/`Delete` state-carrying objects; `Set` ties (M R-212) |
| Structure, repeats, unroll repeats | `Set` bar flags; `Create`/`Delete` voltas, markers, jumps; (unroll) `Create` bars and cell copies, `Delete` structure |
| Instrument change here | `Create` instrument-change record; `Move` items from the outgoing staves' cells to the incoming staves' cells; `ReplaceItems` where bars are split at p |
| Players, instruments, staves, flows | `Create`/`Delete`/`Move` players, instruments, staves, layouts, flows; `Set` properties |
| Linked passages: create, options, re-sync, unlink | `Create`/`Delete`/`Set` on the group, passages, correspondence map and own-edit marks; (re-sync) the rhythm and attachment primitives above on the follower |
| Linked-passage propagation | the same primitive kinds as the leader's command, on follower cells and items, plus `Set` on the correspondence map and own/guessed marks |
| Layout-class commands (breaks, locks, spacers, overrides, condensing changes, staff visibility; *(0.8)* bars-per-system and keep-together ranges, width factors, staff visibility ranges, system visibility overrides, M R-117, R-120) | `Create`/`Delete`/`Set` on layout objects only (R-006) |

**SPEC-021-R-202** A command MUST NOT emit two primitives that cancel each other (a `Create` then `Delete` of the same object, or two `Set`s of one property where the first is overwritten) in its final transaction: the pipeline MUST compact them before commit, so that change summaries (M R-176) and journal records (SPEC-020-R-46) stay proportional to the real change. *Reasoning:* the pipeline stages (core, tidy, repair, propagation) may revisit an object; compaction keeps the result minimal and makes "no-op" detection (R-003) exact.

**SPEC-021-R-231** *(added in review R5, B1)* **Moving kept objects between cells.** An event, tuplet container or note that a command keeps (same ID, R-007) but that ends up in a different cell, voice or chord (time-shifting, re-barring, splitting, joining and resizing bars, pickups, halve/double and set duration across barlines, voice moves, instrument changes) MUST be relocated with a `Move` primitive (M R-168) applied **before** the `ReplaceItems` of the cells involved; the source cell's `ReplaceItems` then no longer lists it, and the destination cell's `ReplaceItems` lists it in both its old and new items, as M R-209 (a) and (d) require. `ReplaceItems` MUST be used only for objects created or deleted inside one cell. An ID MUST never be deleted and re-created in one transaction (M R-156, R-209 (c)), so no deletion policy fires for a kept object. *Reasoning:* SPEC-001-R-209 (d) forbids moving an object into or out of a voice through `ReplaceItems`; without this rule, the commands that promise to keep IDs across barlines would either fail validation or delete the object and lose its ties, lyrics, spanner anchors and link correspondence.

### 21.3 Large edits
**SPEC-021-R-203** A command whose estimated primitive count exceeds **10,000** (whole-score transposition, large pastes, Find-and-Select bulk edits, re-barring a long scope, explode over many bars, unroll repeats) MUST run on the **large-edit path** (ARCH-R-58): core computed on a worker from a snapshot with progress and Cancel; applied on the editing thread with a revision check; if the document changed meanwhile, re-run (or ask, if the re-run would exceed 2 s). Its result MUST be identical to running it on the editing thread (determinism, R-002), which a test checks.

---

## 22. Performance and quality targets
Measured on the reference machines of ~~ARCHITECTURE §9.2 (`[owner]`)~~ SPEC-900 §5.1 *(0.6, R16 A-03)*, release build, on the reference documents RD-1 (orchestral, ≈ 60 000 events; **not** ORCH-40×300) and RD-2 (big band, generated as SPEC-900's BB-18×200) of SPEC-001-R-189 *(0.4, A-XREF-1; SPEC-900 v0.2 R-16, R-18, review R8 §3.3 item 3; v0.3 said "RD-1 (orchestral, ≈ ORCH-40×300) and RD-2 (big band, ≈ BB-18×200) of SPEC-001-R-189 and `BENCHMARKS-AND-TESTING.md` §2")*. ARCHITECTURE's end-to-end budgets on ORCH-40×300 are SPEC-900's. "Command time" is the edit layer only: core, tidy, repair, propagation, validation and commit (M R-191 is the model's share), **excluding** layout and repaint, whose budgets are ARCHITECTURE §9.2's end-to-end figures (e.g. note entry keypress → note visible ≤ 16 ms p95 on BB-18×200), which these targets are sized to leave room for.

| ID | Operation | Document | Target |
|---|---|---|---|
| **SPEC-021-R-204** | enabled predicate of any command (R-001) | RD-1 | ≤ 50 µs p99 |
| **SPEC-021-R-205** | step-time entry of one note or chord, overwrite (B-NOTE) | RD-2, RD-1 | ≤ 1 ms p95, ≤ 2 ms p99 |
| **SPEC-021-R-206** | the same with one linked follower; with three followers (4-bar passages) | RD-2 | ≤ +0.5 ms per follower p95 |
| **SPEC-021-R-207** | single-note pitch change (B-EDIT-1); add one articulation | RD-1 | ≤ 1 ms p95 |
| **SPEC-021-R-208** | `notate` of one bar of one voice (≤ 32 segments) | — | ≤ 20 µs median |
| **SPEC-021-R-209** | insert one bar at bar 10, all staves (B-EDIT-2) | RD-1 | ≤ 5 ms (cf. M R-192) |
| **SPEC-021-R-210** | paste 8 bars × 18 staves (dense) | RD-2 | ≤ 30 ms p95 |
| **SPEC-021-R-211** | add staccato to every eighth found by Find and Select (B-EDIT-3, ≈ 20 000 hosts, large-edit path) | RD-1 | ≤ 300 ms to commit; editing thread blocked ≤ 100 ms (ARCH-R-58 item 4) |
| **SPEC-021-R-212** | transpose the whole score by a major second | RD-1 | ≤ 500 ms (M R-192), editing thread blocked ≤ 100 ms |
| **SPEC-021-R-213** | time-signature change with re-barring of 300 bars × 40 staves | RD-1 | ≤ 1 s, large-edit path |
| **SPEC-021-R-214** | range enumeration of 16 bars × 40 staves; selection remap after a commit | RD-1 | ≤ 2 ms; ≤ 0.2 ms |
| **SPEC-021-R-215** | Find and Select over the whole score with three criteria, count only | RD-1 | ≤ 100 ms |
| **SPEC-021-R-216** | Respell automatically, 1 000 notes; MIDI step-time spelling of one chord | — | ≤ 10 ms; ≤ 50 µs |
| **SPEC-021-R-217** | commit of one chord symbol, lyric syllable or text box (end of session) | RD-2 | ≤ 1 ms p95 |
| **SPEC-021-R-218** | Explode 32 bars of four-note chords to 4 staves; Realise 64 chord symbols | RD-2 | ≤ 50 ms; ≤ 50 ms |

**SPEC-021-R-219** Command cost MUST be proportional to the region the command touches (plus its followers), not to the score size (E10): the B-NOTE time on RD-3 (100 staves × 1 000 bars) MUST be within 20% of the time on RD-2. *(0.4, A-XREF-1; SPEC-900 review R8 finding 2.)* This command-layer rule stays as written (commands do not touch whole systems); the end-to-end locality and near-linearity rules are SPEC-900-R-68a and R-69a, which compare documents that differ only in length (BB-18×2000 against BB-18×200; PAGES-1000 against PAGES-500). RD-2 and RD-3 are generated as SPEC-900's BB-18×200 and STRESS-100×1000 (SPEC-900-R-18). These targets MUST be in the automated benchmark suite (B-NOTE, B-EDIT-1..3, new B-PASTE, B-REBAR, B-LINK), gated as ARCH-R-44 requires.

**SPEC-021-R-220** **Quality targets.** (a) Zero lost notes: in the property tests (§23.2) no command may change sounding content outside its declared region (SPEC-021-INV-03), measured as 0 failures in 10⁶ nightly cases. (b) Rhythm notation: on the rhythm golden set (R-226), 100% agreement with the expected notation. (c) Automatic spelling: on a spelling corpus of public-domain common-practice and jazz melodies built by us from editions whose spelling we choose as reference (≥ 20 000 notes `[confirm]` source), ≥ 98% of notes spelled as the reference for MIDI step-time entry; the misses are reviewed and reported, not silently tuned. (d) Messages: 100% of failure paths covered by a message test (no IDs, plain language, location given).

---

## 23. Invariants and test obligations

### 23.1 Invariants
Every committed command result MUST satisfy SPEC-001's invariants (M §7) and these editing invariants; each is checked by the property tests of §23.2.
- **SPEC-021-INV-01 One action, one step.** Every user command commits exactly one transaction (one history step, or a merge into the current step for coalescible families) or commits nothing and leaves document, selection and input state unchanged.
- **SPEC-021-INV-02 Bars stay full.** After every command, every voice of every touched cell sums to its bar (M INV-014) and voice 1 of every cell is filled with notes and rests only, unless it was not before the command.
- **SPEC-021-INV-03 Locality.** Overwrite-class commands change sounding content only inside their declared span and voices; time-shifting commands only inside their ripple scope up to the ripple boundary; bar operations only as §11 says; propagation only inside follower change spans (R-178). The change summary's dirty regions (M R-176) contain every change (M R-178).
- **SPEC-021-INV-04 Identity.** Objects that a command does not delete keep their IDs (R-007); in particular, changing a note's pitch or duration never changes its ID or its event's ID.
- **SPEC-021-INV-05 Sounding equivalence of notation.** `notate` and every purely notational command (Regroup rhythms, join tied notes, split note, re-barring of unchanged content) produce a voice stream sounding-equivalent (R-067) to their input.
- **SPEC-021-INV-06 Determinism.** The same command on the same snapshot, selection, input state, parameters and preferences produces canonically equal results, including IDs (R-002; M R-208).
- **SPEC-021-INV-07 No cascade; link consistency.** Propagation is computed only from the leader's change; a follower change never triggers propagation. For every linked follower and synced category: if, before a command, the follower agreed with the leader outside its own-marked elements (for rhythm: the same onsets and rest/sound pattern in the corresponding span; for markings: the same kinds on corresponding hosts), it still agrees after the command, unless the command was refused or the follower was skipped and the report says so (R-185).
- **SPEC-021-INV-08 Exact pitch arithmetic.** Transposing by a spelled interval i and then by −i restores every spelled pitch that was not respelled to avoid triple accidentals (R-129); respelling never changes a semitone pitch.
- **SPEC-021-INV-09 Concert truth.** Commands store concert pitches; written pitches are stored only as overrides satisfying M INV-023.
- **SPEC-021-INV-10 Selection validity.** After every commit, undo and redo, the selection refers only to live objects and live bars (R-024).
- **SPEC-021-INV-11 No silent loss.** A command that removes notes the user did not select for removal (overwrite by entry or paste is a selection for removal) either fails, or reports the count; in particular no music is ever dropped at the end of the flow or beyond the last staff without a report (R-029, R-099).
- **SPEC-021-INV-12 Profiles do not change meaning.** For every workflow profile, the same command ID with the same parameters gives the same result; profiles differ only in bindings and in the input preferences of R-060.

### 23.2 Test obligations
**SPEC-021-R-221** **Golden command tests.** For every command ID, at least one hand-built document with the expected result as a canonical dump (M R-208), covering: the normal case; each failure reason code it can produce (§5.5); its selection after; its undo label; and its behaviour in a transposed layout. Required families include: entry in every input mode and preference value (R-060); every R-029 step (partial overwrite, barline crossing, end of flow, new voice); tuplets nested 4 deep; grace before/after and their conversions; ties across barlines, voices and into endings (R-048); every delete form; insert and delete time with both ripple-boundary preferences; voice move and exchange; every paste-special parameter; paste across meters, into tuplets (refusal), across instruments (sounding and written), onto percussion (partial); every bar operation including pickups and the flow start (M R-210); re-barring with every structure refusal; key and clef changes in transposed layouts; every transposition kind with chord symbols and overrides; respelling cycles; explode for k < n, k = n, k > n with each `fewerNotes` option; implode both forms; slash commands; chord-symbol parsing (R-224); lyric entry key sequences including melismas and elisions; copy lyrics both modes; spanner creation from each selection kind; tablature entry and string repair; instrument change with music moved; every linked-passage command and refusal.

**SPEC-021-R-222** **Property-based tests** (Claessen and Hughes), with random valid documents (SPEC-001-R-201 generators, extended with linked passages, multiple voices, tuplets and transposing instruments) and random command sequences drawn from **every** command ID of this specification (a coverage check fails the build if a command kind is missing, as SPEC-020-R-102 requires), with shrinking, ≥ 10 000 cases per CI run and ≥ 10⁶ nightly `[confirm]`. After each command: SPEC-001 full validator; SPEC-021-INV-01 to INV-12; undo restores the previous document and selection exactly; no transaction deletes and re-creates the same ID, and every object kept across cells was moved with `Move` (R-231); redo restores the next; failed commands leave everything unchanged.

**SPEC-021-R-223** **Metamorphic tests**, each on random inputs: transpose by i then −i (INV-08); respell n times around a cycle returns the original; cut then paste at the same place gives a sounding- and marking-equivalent document (IDs differ); copy then paste in place onto itself is a no-op apart from IDs; insert time d then delete the same d is the identity (where nothing crossed the ripple boundary); regroup rhythms twice equals once (idempotence); exchange voices twice is the identity; explode with k = n followed by implode restores the chords; re-barring to a meter and back with equal total duration restores the music (sounding equivalence); unroll repeats preserves the playback order's sounding content (compared with SPEC-060's unrolled performance once it exists).

**SPEC-021-R-224** **Parser tests**: the chord-symbol grammar (R-144) against a table of ≥ 300 typed strings with expected semantics, including every token of the grammar, ambiguous cases ("C6/9" vs "C/9" refused as a bass, "Cm(maj7)", "C7#9b13", "Bb/D", "N.C.", "D|C"), unparseable text (R-145), and round-trip: semantic form → rendered text with each convention → parse → the same semantic form. Dynamic (R-157) and tempo (R-158) text parsers likewise with ≥ 100 strings each.

**SPEC-021-R-225** **Linked-passage tests**: for random leader edits on groups with 1–4 followers, different pitch relations, δ = 0 and δ ≠ 0, own marks at random places: INV-07 holds; correspondence maps satisfy M INV-047; guessed pitches are marked and follow R-180; own regions are never changed by propagation; refusals (R-190) leave the document unchanged; Re-sync makes followers agree fully; unlinking the leader promotes the first follower without changing music; bar insertion and deletion inside and outside passages behave as R-191; the owner's example (REQ: four trumpets, change the rhythm in trumpet 1) is a golden test.

**SPEC-021-R-226** **Rhythm golden set**: a table of ≥ 500 (meter, onset, length, kind) cases with the expected notated values, constructed by the implementers from the rules of §8 and checked by hand against the conventions in Gould, Stone and Read (cited, not copied), covering simple, compound, additive and irregular bars, pickups, tuplet interiors, every `notate` option, and rests versus sounds. Each case is reviewed by the owner on a printed sheet before the specification is approved `[owner]` (Q-21-09).

**SPEC-021-R-227** **Spelling tests**: the corpus of R-220 (c); unit tests for every rule of R-136 (key windows for all 30 standard keys, chromatic lines both ways, the B♯/C♭/E♯/F♭ rule, chords); MIDI step-time sequences.

**SPEC-021-R-228** **Profile tests** (INV-12): the full golden suite run under each workflow profile's preference set with bindings replaced by command IDs yields only differences explained by the input preferences.

**SPEC-021-R-229** **Message tests**: every reason code and partial-completion report rendered in the reference language contains a location in displayed bar and beat numbers, no IDs (M R-158), no technical terms from a deny-list (transaction, primitive, ID, voice stream, fragment, segment…), and a suggestion where §5.5 gives one. *(0.4, A-XREF-1; SPEC-901 review R7 F-07.)* The deny-list is **SPEC-901's shared forbidden-term list**, where these terms are entered with the scope "editing reason codes and reports" given by this requirement, matched as whole words regardless of case, with SPEC-901's reviewed allowlist of musical and interface uses; the terms and scope are unchanged.

**SPEC-021-R-230** **Benchmarks** for every target of §22, and the large-edit-path equality test of R-203. **Traceability**: each requirement and invariant of this specification linked to at least one test ID in the implementation repository's test register (as M R-207).

---

## 24. Open questions

### 24.1 For the owner `[owner]`
Each question has a proposed answer that the specification uses meanwhile; nothing here is decided until the owner says so.
- **Q-21-01** When you type a note over **part** of a longer note, should the rest of the long note become a rest (proposed, R-029 step 3), or stay as a shorter note?
- **Q-21-02** When a note you type would run past the end of the score, should Jubelle shorten it and tell you (proposed), add bars automatically, or ask each time (R-029 step 5, preference `appendBarsAtEnd`)?
- **Q-21-03** In **Insert** mode, should typing push later music along in **this voice only** (proposed), in all voices of the staff, or in all selected staves (R-032)?
- **Q-21-04** Should accidentals typed during note entry apply to the **next** note you type (proposed for the Jubelle profile) or to the **last** one (as in the Finale-style profile) (R-035)?
- **Q-21-05** When you type a letter, should it take an accidental already written on that note earlier in the bar (e.g. F after an F♯ becomes F♯), or always follow the key signature (proposed) (R-033)?
- **Q-21-06** "Remove tuplet": keep the tuplet's first note held for the whole length (proposed), or leave a rest (R-052)?
- **Q-21-07** If you delete a note that has grace notes before it, should the grace notes move to the next note (proposed) or be deleted (R-055)?
- **Q-21-08** When inserting or deleting time inside one instrument's phrase, should the shift stop at the next **whole bar of rest** (proposed), or push everything up to the end of the score (R-083)?
- **Q-21-09** Rhythm writing conventions (§8): should a half note on beat 2 of 4/4 (quarter–half–quarter) be written as one note (proposed) or as two tied quarters? Should dotted rests be allowed (proposed: only in compound time and as a whole bar in 3/4)? Should a dotted quarter (or dotted half) starting on beat 2 of 4/4 be written as one note across the middle of the bar, as many jazz and pop charts do, or tied so the middle of the bar shows (proposed, preference `allowDottedAcrossHalfBar`, R-070)? (Quarter–half in 3/4 and eighth–quarter in 6/8 are written without ties, as is standard.) A printed sheet of the cases will be prepared for you (R-226).
- **Q-21-10** When a new time signature doesn't divide the music evenly, should the last bar be filled with rests (proposed) or left as a short bar (R-119)?
- **Q-21-11** Explode: when a chord has fewer notes than the staves you explode it to, should the lowest note be doubled (proposed), the top note doubled, or the extra staves get rests (R-138)?
- **Q-21-12** Linked passages (also SPEC-001 Q-05): ~~if you edit a **follower** directly (e.g. Trumpet 3), should the edit stay there and be marked as your own (proposed, R-186), or go back to the leader and the other followers (R-193)?~~ *(0.6, R16: this half is answered by the owner, OD-901: the edit stays in the follower and is marked as your own, R-186; R-193 is not used.)* The rest of the question stays open: And if bars are inserted inside only one of several passages that are at different places in the score, should the others grow too? (Proposed: they don't; rhythm syncing pauses for that group and Jubelle offers a one-step fix, R-191.)
- **Q-21-13** Linked passages with their own pitches: when the leader gets a **new** note that the follower has no counterpart for (for example a note added where the leader had a rest; a leader note simply split in two is no problem, since the follower's note is split the same way), what pitch should the follower's new note get? Proposed: the pitch that moves in parallel with the leader (by the same number of scale steps), visibly marked as "guessed" so you check it (R-180). Alternatives: repeat the follower's previous pitch, or refuse the change. Note: the linked passages you tested in the current Jubelle never guessed: they refused changes they could not follow. The proposal here guesses (and marks the guess) for ordinary new notes only; see Q-21-25 for tuplets and grace notes.
- **Q-21-14** Which markings should **never** be copied between linked passages? Proposed: lyrics, chord symbols, fingerings, octave lines, noteheads, beams and staff text; grace notes only when the follower's pitches follow the leader (R-174).
- **Q-21-15** When pasting between instruments in different keys (e.g. trumpet music onto an alto sax staff), should the music keep its **sounding** pitch (proposed, R-099), with "keep the written notes" as a Paste special option?
- **Q-21-16** Chord-symbol entry: should Space move to the next **beat**, the next **note**, or whichever comes first (proposed, R-143)?
- **Q-21-17** Lyrics: is one undo step **per syllable** right (proposed, matching SPEC-020 Q-03)?
- **Q-21-18** "Fill with slashes": skip bars that already have notes (proposed, with a report), or replace them (R-140)?
- **Q-21-19** "Realise chord symbols": are close position voicings, one chord per symbol, with the top note near the top of the treble staff the right defaults (R-149)?
- **Q-21-20** Automatic spelling of chromatic notes in C major for MIDI entry: A♭, E♭, B♭, F♯ and C♯ (proposed, R-136), with chromatic lines spelled sharps going up and flats going down?
- **Q-21-21** "Respell" in a transposed part: change only what the player reads (proposed, R-134), or also the concert spelling in the score?
- **Q-21-22** Which articulations should **replace** each other when added (proposed: staccato/staccatissimo/portato; accent/marcato; tenuto/portato; up-bow/down-bow; fermata kinds; fall/doit), and which combine (R-094)?
- **Q-21-23** Should Copy and Paste ever carry **time signatures, key signatures, repeats or bars** with the music (proposed: never; use bar commands for that, R-096)?
- **Q-21-24** Moving chord symbols diatonically (transpose by scale steps): keep the chord quality (proposed: C becomes D, not Dm), or adapt it to the key (R-132)?
- **Q-21-25** *(added in review R5)* Linked passages with their own pitches: when the leading passage gets a new **triplet (or other tuplet) or grace notes** that the follower has no notes for, should Jubelle refuse the change with a message, as the linked passages you tested did (proposed, R-233), or add them to the follower with guessed pitches marked for you to check?

### 24.2 Items to confirm with other specifications `[confirm]`
- **C-21-01** SPEC-020 (v0.3) interface items I-6 and I-7, answered by §5.8 and §21.1; SPEC-020 should add a Properties-field row to SPEC-020-R-23 (R-015 (b), review R5 M9): the step data a command supplies (R-199), the coalescible families and their merge keys (R-015 (b), R-199), the selection before and after (R-013), the 1-second nudge window (SPEC-020-R-23).
- **C-21-02** SPEC-010 (v0.3): the subtree encoder and fragment package exist (SPEC-010-R-30, R-31, R-37); SPEC-010-R-31 should name the `editing` member of `fragment/provenance.json` defined by R-107 (review R5 M8). *(0.4: resolved by SPEC-010 v0.4 R-31.)*
- **C-21-03** SPEC-141: the commands of R-173 (a); a stored **"pitch guessed"** mark (R-173 (b), R-180), which needs a SPEC-001 addition to R-131; the derived "rhythm sync suspended" state (R-191); the rule that an element belongs to at most one passage (R-175); the link payload of cut fragments (R-106). *(0.4: answered by SPEC-141 v0.2 §20.1 and adopted here (R-106, R-173, R-188, R-191, R-234); the stored guessed mark is in SPEC-001 v0.3 R-131. The partial-cut rule of R-106 stays `[confirm]`, as SPEC-141-R-57 also marks it.)*
- **C-21-04** SPEC-023 and SPEC-096: build the selection, clipboard and Find and Select UI on §6 and §10 rather than redefine them.
- **C-21-05** SPEC-001: whether absent cells are created by `Create` or addressed by `ReplaceItems` on an implicit voice 1 (R-201); the extender repair of R-153, which replaces `nullify` for extender ends (M R-161).
- **C-21-06** SPEC-001 Q-15 and SPEC-060: the tie-into-ending rule of R-048 and its playback.
- **C-21-07** SPEC-083: editing on condensed staves (R-004, R-192, R-198).
- **C-21-08** Numbering of the interface specifications cited in §1.2 (SPEC-090 to SPEC-099 and SPEC-141 per `ROADMAP.md`; the note-input UI is SPEC-093).
- **C-21-09** SPEC-041: slash staves store slash notes only (R-142); tablature string choice rules (R-170).
- **C-21-10** SPEC-093: the tablature digit window (R-167) and the other timing preferences.
- **C-21-11** SPEC-039: the fretboard shape catalogue and the "no longer matching" indicator (R-150).
- **C-21-12** SPEC-040 (spelling and courtesy accidentals): derived written spelling must agree with §12.6's key windows, so that a note entered in step time looks the same as the derived spelling of the same pitch; and the courtesy-accidental rules must treat an accidental display override reset by R-232 as `auto`.
- **C-21-13** SPEC-142 (Big Band Harmony): may reuse §12.6 for its spelling, extended by BBH §2.10's phrase-level respelling and priority list (ARR-052, ARR-053).
- **C-21-14** SPEC-012 and SPEC-013: whether MusicXML and MIDI import reuse `notate` (§8) and §12.6, and the MusicXML clipboard flavour (R-105).
- **C-21-15** *(review R5, M10)* SPEC-001: state in R-048 / R-209 that an event's variant (chord, rest, space) may change under a kept ID (a modification, not a delete and create), as R-065 and R-066 assume. *(0.4: resolved by SPEC-001 v0.3 R-048 and R-209 (a).)*
- **C-21-16** *(0.4, A-XREF-1)* SPEC-141 Q-141-09 (owner): whether Re-sync asks before replacing own music (R-187's 0.4 SHOULD follows SPEC-141's proposed answer); Q-141-10: which make-same-length method is offered first (R-191).
- **C-21-18** *(0.6, R16; SPEC-013 review R13 m5, SPEC-013 C-13-08)* SPEC-013: (a) the real-time recording revision of R-059 should adopt SPEC-013 §5.7's transcription engine (cost-based voices, one voice by default for winds, hand-following split) instead of R-059's simpler rules (overlaps with different onsets to voice 2; a split point), which disagree with it; R-059 is left as written until that revision, so the conflict is recorded here and not decided; (b) SPEC-013-R-128's compound-time tuplet ratios 2 : 3 and 4 : 6 against this specification's tuplet conventions (§8); (c) SPEC-013-R-66's atomic tuplet blocks passed to `notate`.
- **C-21-17** *(0.5, A-XREF-2)* SPEC-023 (C-04; review R9 m20): R-099 item 1 takes the **anchor element** of a list of several events as "the selected event" (SPEC-023-R-118 row 3). The rule is SPEC-023's proposal and stays `[confirm]`; review R9 names "the earliest selected event" (what a musician sees as the start) as an alternative the owner may prefer. SPEC-023-R-118 rows 5 to 10 (C-04) are not adopted here.

---

## 25. Change log

| Version | Date | Author | Change |
|---|---|---|---|
| 0.1 | 1 Dec 2026 | Fresh specification agent (session `2026-12-01-A-SPEC-020-editing-operations.prompt.md`, renumbered SPEC-021 per D-009) | First draft of §0 to §7.13 (requirements R-001 to R-063). Interrupted at a usage limit inside §7.13. |
| 0.2 | 4 Dec 2026 | Second fresh specification agent (session `2026-12-04-A-SPEC-021b-editing-operations-completion.prompt.md`) | **Completed the document from §7.13**: R-064 to R-230 and §8 (rhythm notation engine) to §25, the invariants SPEC-021-INV-01 to INV-12, the performance targets, test obligations, open questions Q-21-01 to Q-21-24 and C-21-01 to C-21-14, and Appendix A. Corrections to v0.1 text: SPEC-001 cited as v0.2 (its numbering is unchanged; M R-209 and R-211 now cited in R-005, and M R-209 in R-007); SPEC-020 and SPEC-010 added to the inputs; MusicXML and MIDI renumbered SPEC-012 and SPEC-013 (D-009); the placeholder "R-12x" in R-012 replaced by R-101; header inventory list extended. No v0.1 requirement was renumbered or changed in meaning. |
| 0.3 | 4 Dec 2026 | Reviewer R5 (fresh agent, session `2026-12-04-R5-review-SPEC-021.prompt.md`) | **Review applied** (`reviews/SPEC-021-review-R5.md`): Blocker B1 (kept objects moving between cells use `Move`: new R-231; R-201 rows and R-222 amended). Major: M1 (repitch identity, R-062 and R-066), M2 (R-033 octave rule rewritten), M3 (rhythm rules R-070 rewritten: quarter–half in 3/4, eighth–quarter in compound time, dotted values across the half-bar; new option in R-073; Q-21-09), M4 (R-090 example), M5 (R-149 eleventh chords), M6 (new R-232, accidental overrides reset on pitch change; NOT-060 added), M7 (new R-233, linked tuplet and grace changes refused for independent followers as delivered; R-174, R-179, Q-21-13 amended; new Q-21-25), M8 (R-016, R-107 aligned with SPEC-010 v0.3), M9 (SPEC-020 v0.3 interface: R-015, R-024, C-21-01), M10 (R-065; new C-21-15), M11 (R-029 step 3, tie chains). Minor findings m1 to m20 are open. Status set to Reviewed (agent). No requirement renumbered. |
| 0.4 | 5 Dec 2026 | Consistency revision, session A-XREF-1 (fresh agent) | Changes requested of this spec by other reviews, nothing else. **Linked passages (SPEC-141 v0.2 §20.3 items 1–18; review R10 M2–M5):** R-005 new step 0 (link pre-step of a Cut, SPEC-141-R-54); R-106 "restore once" decided from document data (no live group with that ID or `restoredFrom`; SPEC-141-R-56, R10 M3), payload under `editing.link`; R-173 cites SPEC-141 v0.2 and SPEC-001 v0.3's guessed-notes field; R-175 "Add bars and link" (SPEC-141-R-25); R-176 adds `copyLeader` and the confirmation safeguard of SPEC-141-R-103 for writing start options; R-179 removed follower notes reported every time (SPEC-141-R-105); R-183 adds the written-interval relation; R-187 confirmation before replacing own music (SHOULD, owner Q-141-09) and refusal of rhythm/durations while suspended; R-188 unlinking removes the follower record and discards own and guessed marks with a report (also on promotion); R-190 `X-RANGE-LIMIT` refusal for pitch relations; R-191 two make-same-length methods and the deletion safeguard of SPEC-141-R-104; new **R-234** adopts SPEC-141's refinements 1–9 by reference. **Reference documents (SPEC-900 review R8 §3.3 item 3):** §22 preamble no longer says RD-1 ≈ ORCH-40×300; R-219 cross-refers to SPEC-900-R-68a/R-69a. **Messages (SPEC-901 review R7 F-07):** R-229 cites SPEC-901's shared forbidden-term list. **Cross-references:** R-107 and C-21-02 (SPEC-010 v0.4 R-31 names `editing`); C-21-03 answered; C-21-15 resolved (SPEC-001 v0.3); new C-21-16 (SPEC-141 owner questions Q-141-09, Q-141-10). Owner questions Q-21-12, Q-21-13, Q-21-25 unchanged. No targets changed; numbering unchanged apart from the new R-234. Status stays **Reviewed (agent)**: all changes are confined to the cross-reference items assigned to A-XREF-1. |
| 0.5 | 6 Dec 2026 | Consistency revision, session A-XREF-2 (fresh agent) | Three changes requested by review R9 of SPEC-023 (§3), nothing else: R-020's default filter leaves out the opt-in categories breaks and layout spacers, playback passages and linked-passage markers (SPEC-023-R-165; R9 M5, SPEC-023 C-03), resolving R-020's conflict with R-019, applied as the default of owner question DN-38, which stays open; R-099 item 5 cites R-102 (`pitch = written`), not R-103 (R9 m9); R-099 item 1 takes the list's anchor element as the selected event for a list of several events, following SPEC-023-R-118 row 3, `[confirm]` (new C-21-17; R9 m20). Old wording struck. No targets changed; numbering unchanged. Status stays **Reviewed (agent)**: the changes are confined to the cross-reference items assigned to A-XREF-2. |
| 0.6 | 9 Dec 2026 | Combined re-review R16 (fresh agent; OD-904; `reviews/CONSISTENCY-review-R16.md`) | Part A corrections: §22 cites SPEC-900 §5.1 for the reference machines (A-03); R-106 adds SPEC-141-R-56's rule that with `times = n` or Repeat selection only the first copy restores a link (A-05). Follow-ups: R-005 step 0 also covers a range Delete with the linked-passage filter category on (SPEC-141-R-107 (b), §20.3 item 19; leftover of 6 Dec), which passages it takes in staying `[confirm]` C-141-08 (a); R-186 and Q-21-12: the owner's decision OD-901 (SPEC-001 Q-05, follower edits stay local) applied, the rest of Q-21-12 still open; §7 local meter cites OD-901 for Q-02; new `[confirm]` C-21-18 (SPEC-013: recording engine, compound-time tuplet ratios, atomic tuplet blocks; R13 m5). Numbering unchanged apart from C-21-18. Status stays **Reviewed (agent)**: changes confined to Part A corrections and listed follow-ups. |
| 0.7 | 10 Dec 2026 | Review R24, combined engraving consistency pass (fresh agent; `reviews/CONSISTENCY-review-R24.md`) | follow-ups of SPEC-040 review R20 only. R-009 converts by SPEC-040-R-33's inverse derivation, keeping its override clause (C-040-01, R20 M2); R-136's steps 1 to 5 superseded by a reference to SPEC-040 §5.2, step 2's chromatic rule replaced by SPEC-040-R-11 step 3 (C-040-02, R20 M1, m9); the old steps kept struck through. R-232 unchanged (R20). Q-21-20 unchanged (owner question). Status stays **Reviewed (agent)**. |
| 0.8 | 12 Dec 2026 | Consistency revision, session A-XREF-3 (fresh agent; OD-912) | Follow-ups from review R25 of SPEC-001 v0.5 (§4, m8), nothing else: R-120: names the new bar-ID records (bars-per-system, keep-together and staff visibility ranges, system visibility overrides) and resolves the INV-052 conflict on surplus bars (the record already on the target bar wins; overlapping bars-per-system ranges repaired as M R-119) (m8); R-116: bar moves repair overlapping bars-per-system ranges per M R-119 (Q-27); one-line pointers only: R-006 and §21.2 table (Measures per system, keep-together, Stretch, visibility records, M R-117, R-120; command definitions left `[confirm]`), R-093 (guitar bend, tapping, M R-221), R-161 table (hammer-on, pull-off with the glissando rule, `[confirm]`); header: depends on SPEC-001 v0.5. Consistency with SPEC-001 v0.5 (OD-912); confined to cross-reference items, status unchanged. |

---

## Appendix A: Traceability

### A.1 Inventory items (`FEATURE_INVENTORY.md`) → this specification

| Inventory item | Where |
|---|---|
| NOT-002 Note entry, note-input preferences | §7 (R-026 to R-066), R-060 |
| NOT-003 Note editing (pitch, duration, insert, delete, voices) | §7.5, §9.1 to §9.4 |
| NOT-004 Durations, dots | R-035 (M), §7.2, §8, R-078, R-079 |
| NOT-005 Ties | §7.8, §9.6, R-100, R-165 |
| NOT-006 Tuplets | §7.9, §9.7, R-069 item 3 |
| NOT-007 Beaming (commands) | §9.9 (R-092); beat structure R-068 |
| NOT-008 Articulations (adding) | §9.10 (R-093 to R-095) |
| NOT-009 Clefs | R-123 |
| NOT-010 Key signatures | R-122, R-128 |
| NOT-011 Time signatures | §11.6 (R-117 to R-121) |
| NOT-012 Transpose; written and concert pitch | §12 (R-127 to R-133), R-009 |
| NOT-013 Chord symbols | §14 (R-143 to R-148) |
| NOT-014 Chord identification (applying results) | R-147 |
| NOT-015 Lyrics, Copy lyrics | §15 (R-151 to R-154) |
| NOT-016 Text | §16.1 (R-155) |
| NOT-017 Dynamics and hairpins | R-157, R-161 |
| NOT-018 Expression and playing techniques | R-155, R-156 |
| NOT-019 Instrument changes | R-195 |
| NOT-020 Transposing instruments (editing) | R-009, R-133, R-146, R-194 |
| NOT-021 Voices; exchange and move | R-043, R-044, §9.4 |
| NOT-022 Repeats, voltas, jumps (editing) | R-124, R-125 |
| NOT-024 Drum-kit notation (entry and editing) | R-063, R-064, R-101 |
| NOT-025 Tablature and chord diagrams | §18, R-150 |
| NOT-028 Selection, copy, paste (undo: SPEC-020) | §6, §10 |
| NOT-030, ARR-059 to ARR-061, ARR-065, ARR-067 Linked passages (engine) | §19 (R-173 to R-193), R-106, R-109, R-110 |
| ARR-062 to ARR-064, ARR-066 Linked passages (interface) | served by R-173; defined in SPEC-141 |
| NOT-036 Grace notes | R-054, R-055, R-091 |
| NOT-037 to NOT-041 Ornaments, tremolos, jazz articulations, fermatas, breath marks, ottavas, pedal | R-093, R-094, §17 |
| NOT-042 Cross-staff notes | R-088 |
| NOT-043 Cue notes (creation) | R-004, R-162 |
| NOT-044 Slash notation | §13.3 (R-140 to R-142) |
| NOT-046 Fingering, string numbers | R-093 |
| NOT-047 Pickups, irregular bars | R-114, R-115, R-108 |
| NOT-048 Explode and Implode | §13.1, §13.2 |
| NOT-049, NOT-067 to NOT-070 Find and Select, select similar, selection filter (engine) | §6 (R-017 to R-025) |
| NOT-050 Add, remove, reorder instruments | R-194 |
| NOT-051 Microtonal accidentals (entry) | R-035 |
| NOT-054 Arpeggios | R-093, R-161 |
| NOT-056 Enharmonic respelling | §12.5 (R-134, R-135) |
| NOT-060 Courtesy accidentals updated when notes are edited (editing side) | R-232 |
| NOT-062 Regroup rhythms | R-077 |
| NOT-065 Measures: insert, append, delete, remove empty trailing | R-108 to R-111 |
| NOT-066 Rehearsal marks, resequence | R-126 |
| NOT-073 Ossia (creation) | R-162 |
| NOT-079 Realise chord symbols | R-149 |
| NOT-080 Unroll repeats | R-125 |
| NOT-083 Editing operations with undo for every operation | §5, §21, SPEC-021-INV-01 |
| NOT-084 Local meters (editing side) | R-117 |
| NOT-086 On-screen keyboard and fretboard (engine side) | R-058, R-168 |
| APP-026 (engine side) | R-026 to R-028 |
| APP-042 Status-bar data | R-025 |
| APP-084, APP-086, APP-088 Timeline markers (commands) | R-160 |
| PLY-009 MIDI note input (engine side) | R-056, R-057, R-059, R-136, R-137 |
| PLY-070 Playback passages (creation) | R-197 |
| CND-054 Condensing commands (engine side) | R-198 |
| WFP-004, WFP-005, WFP-009 Note-input preferences of profiles | R-060, SPEC-021-INV-12 |

### A.2 Features named in the original commission → this specification

| Feature (commission) | Where |
|---|---|
| Command model; decomposition into SPEC-001 primitives in one transaction | §5, §21 |
| Selection model: single, list, range; selection filter | §6 |
| Note input: step-time, re-pitch, insert, real-time (later) | §7.1 to §7.3, §7.11, §7.13 |
| Duration, accidental, interval and voice commands | §7.4 to §7.7, §9.1 |
| Chords | §7.6, §9.5 |
| Rests | R-061, R-065, §8.5 |
| Ties | §7.8, §9.6, R-029 step 3 |
| Tuplets | §7.9, §9.7 |
| Grace notes | §7.10, §9.8 |
| Copy, cut, paste (partial, multi-staff, paste special) | §10 |
| Delete and time-shifting semantics | §9.2, §9.3 |
| Measure operations; time-signature changes and rewriting | §11 |
| Transposition (chromatic, diatonic, spelling); enharmonic respelling | §12 |
| Voice operations (exchange, move) | §9.4 |
| Explode and implode; slash notation | §13 |
| Chord-symbol entry and realisation | §14 |
| Lyric entry (syllables, extenders, verses) | §15 |
| Text entry | §16 |
| Lines and spanners | §17 |
| Linked staves (standard and tablature) | §18 |
| Linked passages | §19 |
| Performance targets; test obligations; open questions | §22, §23, §24 |

