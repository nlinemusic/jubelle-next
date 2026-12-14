# SPEC-020: Undo and redo, the autosave journal, and crash recovery

| Field | Value |
|---|---|
| ID | SPEC-020 |
| Title | Undo and redo, the autosave journal, and crash recovery |
| Status | **Reviewed (agent)** (not yet approved by the owner) |
| Version | 0.7 |
| Date | 6 Dec 2026 (0.1: 1 Dec 2026; 0.2 and 0.3: 4 Dec 2026; 0.4: 5 Dec 2026; 0.5: 6 Dec 2026; 0.6: 9 Dec 2026; 0.7: 12 Dec 2026) |
| Authoring session | `sessions/2026-12-01-A-SPEC-021-undo-journal-recovery.prompt.md` (fresh specification agent). The session was commissioned as "SPEC-021"; the coordinator renumbered it to SPEC-020 during the session so that it matches `ROADMAP.md`. Version 0.2: completeness check by a fresh agent, `sessions/2026-12-04-A-SPEC-020b-completeness.prompt.md`. |
| Reviewers | R4 (`sessions/2026-12-04-R4-review-SPEC-020.prompt.md`), fresh agent; review in `reviews/SPEC-020-review-R4.md`. Its Blocker and Major findings that concern this document were applied in version 0.3; the Major findings whose fix belongs to SPEC-010 and all Minor findings are open (§12.1, §13). |
| Replaces in the roadmap | `ROADMAP.md` lists **SPEC-020** (transactions, undo and change sets) and **SPEC-022** (autosave, journal and recovery) as two entries. This one specification covers both. **SPEC-022 is not to be written separately**; the roadmap entry is replaced by this document. Transactions and change sets themselves are defined in SPEC-001 §8, and this document builds the history on top of them. |
| Related specifications | SPEC-001 **v0.2** (score model; transactions, primitives, snapshots; Reviewed (agent)), SPEC-010 **v0.2** (native project format, saving, backups, autosave hooks; Draft, under review R3), SPEC-021 (editing operations; written in parallel), SPEC-090 (windows and documents), SPEC-07x (plug-in hosting) |
| Inventory items covered | **Fully:** NOT-057 (unlimited undo; the "kept after saving" part as an option, §13), FIL-015 (autosave), FIL-016 (crash recovery). **The undo/redo mechanism for:** NOT-028 (undo and redo part), NOT-083 (undo and redo for every operation), ARR-007 (undo part), and every "one undo step" item: ENG-045, ENG-067, ENG-073, ENG-075, PLY-047, PLY-070, CND-054. **In part:** FIL-014 (reliable save: the journal side; the save itself is SPEC-010), FIL-024 (the journal never touches the saved file), FIL-049 (integrity checks of recovery data), APP-013 (history and recovery with several documents open), APP-047 (plain-language recovery messages), APP-146 and APP-151 (editing never waits for the journal), APP-033, APP-147 and APP-153 (undo, redo, autosave and recovery benchmarks), PLY-146 (a plug-in crash never loses the score), COM-030 (crash detection marker; shared with the crash reporter). **Related but not covered:** FIL-017 (backups, SPEC-010), FIL-025 (version history; see §4 note). |

---

## 0. Summary for the owner (plain language)

This document defines three things that together mean **you never lose work**:

1. **Undo and Redo.** Every change you make is one step with a name you can read ("Undo Add slur"). Undo puts the score back *exactly* as it was, including in every part. History has no fixed step count; it is limited only by memory (256 MB per score by default, which is many thousands of ordinary edits). Saving does not clear it: you can undo past a save.
2. **The safety copy (the "journal").** While you work, Jubelle quietly writes every change, as it happens, into a safety file in its own private folder on your computer, not in your project folder and never into your score file. Writing happens in the background, so typing and clicking never wait for the disk. At most about one second of work is at risk even if the power fails; if only Jubelle crashes, typically nothing is lost.
3. **Recovery.** If Jubelle, your computer or a plug-in crashes, the next time you start Jubelle it shows you, in plain words, which scores had unsaved changes and when you last changed them, and offers to restore them. A restored score comes back with its Undo history, so you can still undo the changes you made before the crash. Jubelle never overwrites your saved score on its own. If the saved score was changed or moved in the meantime, it tells you and suggests saving the restored work as a separate copy.

Choices made in this document, with the reasons:
- The safety copy records **the exact changes**, not the commands you typed. Replaying the changes needs no plug-ins, fonts, preferences or layout, so a restored score is identical to what you had, even after an update.
- The safety copy carries its own starting copy of the score, so recovery works even if the original file was deleted, renamed, or changed by a cloud-sync program.
- If you undo some steps and then make a new change, the undone steps are not destroyed. Undo and Redo behave as you expect, and the undone work stays available in the History panel. *(Your decision is needed: §13, Q-02.)*
- Typing text counts as one step per text box you edit, not one per letter. *(Q-03.)*

Questions for you are in §13.

---

## 1. Scope and non-goals

### 1.1 Scope
- The **history model** of a document: steps built from SPEC-001 transactions, step names, merging (typing, drags, fader moves), the saved ("clean") state, history limits, redo branches, history jumps, the History panel's behaviour.
- The **journal**: an append-only, checksummed, write-behind log of every committed change and history move, with starting snapshots, checkpoints and rotation on save.
- **Recovery**: detection of interrupted sessions, exact reconstruction of the document *and its history* up to the last whole record, behaviour when the original file changed or disappeared, and the user prompts.
- **Multi-document** behaviour: one history and one journal per document, several open documents, several running copies of Jubelle.
- Performance targets and test obligations for all of the above.

### 1.2 Non-goals (and where they go)
| Not defined here | Belongs to |
|---|---|
| Primitives, transactions, change sets, snapshots, validators | SPEC-001 §8 (used as defined there) |
| What each editing command does, and which primitives it produces | SPEC-021 |
| The native file format, atomic save, integrity of the saved file, backups and their retention | SPEC-010 |
| The look of the Undo menu, toolbar and History panel; window and document management | SPEC-090 to SPEC-094 (this spec fixes the behaviour and the wording rules) |
| Crash reports (minidumps, sending) | COM-008, COM-030 to COM-035; ARCHITECTURE §10.5 |
| Plug-in process isolation | SPEC-075 (this spec only guarantees the document survives) |
| The project library's own rename/move journal | SPEC-010, which also covers the former SPEC-011 (D-009; *0.4, was "SPEC-010 / SPEC-011"*) (ARCHITECTURE §11.4) |
| Version history of a score across days (FIL-025, "snapshots of a score") | Not covered; FIL-025 is a professional-baseline item awaiting the owner (OD-01). §13 Q-10 notes how this design could support it. |
| Collaborative or selective undo (undoing an old step while keeping later ones) | Not planned. Undo is strictly chronological along one path (§5.1). |

### 1.3 Inventory coverage by section *(added in 0.2)*
*Gap filled: the commission asked for the inventory IDs each section covers; 0.1 listed them only in the header.*

| Section | Inventory items |
|---|---|
| §5.1–§5.2 History model, undo, redo, jumps | NOT-028, NOT-083 (undo/redo part), NOT-057 |
| §5.3 Step names; one step per user action | ENG-045, ENG-067, ENG-073, ENG-075, PLY-047, PLY-070, CND-054, ARR-007 (undo part) |
| §5.4 Branches; §5.5 Merging | NOT-057, NOT-083 |
| §5.6 Saved state | FIL-014 (journal side), APP-013 |
| §5.7–§5.8 Limits; History panel | NOT-057, APP-033 |
| §5.9–§5.11 Failures, scope of history, large edits | NOT-083, PLY-146, APP-146, APP-151 |
| §6 Journal | FIL-015, FIL-024, FIL-049 (journal integrity), APP-146, APP-151, COM-030 (the lock and close record are the "session open" evidence; the crash reporter's own marker is COM-030) |
| §7 Recovery | FIL-016, FIL-049, APP-047, PLY-146 |
| §8 Several documents and copies | APP-013 |
| §10 Targets; §11 Tests | APP-033, APP-147, APP-153 |

---

## 2. Inputs used

**Owner requirements:**
- `inputs/user/2026-11-14 Requirements (authoritative).md` [REQ], "Performance, stability, and reliability": "Ensure saving never corrupts the last valid version of a score"; "Fix existing crashes"; "Improve memory management and background processing". Project Organization §3: the Backups folder.
- `inputs/user/2026-12-01 Jubelle Next - Begin the Independent Development Process.md` [BR]: §3 (undo and redo; "Reliable save, autosave, recovery, and backup"), §4 ("Reliable crash recovery and autosave"), §7 (engine: "Undo and redo", "Autosave and recovery"), §8 (benchmarks for undo and redo).
- The owner's project description, as quoted in the project context [PD]: work offline, be reliable, "preserve scores in the event of crashes".
- `inputs/user/2026-12-01 Owner messages (verbatim).md` [OM]: nothing specific to undo or recovery.

**Screened material:**
- `inputs/screened/feature-brief.md` [FB]: §M (editing always ahead of background work; profile save, autosave, recovery, undo and redo), §Q (one Undo removes a whole tempo recording; re-record), §R (undo/redo benchmarks), §Y (crash handler and "session open" marker; no technical text on screen), §Z (Apply Part Layout and title alignment are one undo step; one undo per articulation-playback change), §AA (rules undoable), §AB, §AF (rename can change the printed title as an undoable edit), §AG (each linked-passage edit copied in the same undo step).
- `inputs/screened/condensing-requirements.md` [CR] "Editing": condensing commands are all undoable.
- `inputs/screened/big-band-harmony-requirements.md` [BBH] §1: undo and redo integration.

**Project documents:** `specs/SPEC-001-score-data-model.md` (0.1 was written against v0.1; **0.2 re-checked every citation against v0.2, Reviewed (agent)**, including the review-R1 additions SPEC-001-R-208, R-209, R-216, R-217 and the amended R-175), `reviews/SPEC-001-review-R1.md` (minor finding m13, save stamps), `specs/SPEC-010-native-project-format.md` (**v0.2**, Draft: §5.2.5, §5.3.3–§5.3.6, §5.5, §5.7, §5.8, §10.1, §11), `architecture/ARCHITECTURE.md` (§5.2, §5.3, §6, §7, §8.2, §9.2, §11), `architecture/BENCHMARKS-AND-TESTING.md` (§1.3, §3.2, §3.5, §3.6), `FEATURE_INVENTORY.md`, `ROADMAP.md` (M02, M03).

**Public literature and standards (ideas restated in our own words):**
- J. Gray and A. Reuter, *Transaction Processing: Concepts and Techniques* (Morgan Kaufmann, 1993): write-ahead logging, group commit, checkpoints, log truncation.
- C. Mohan et al., "ARIES: A Transaction Recovery Method…", *ACM TODS* 17(1), 1992: log sequence numbers, redo from the last checkpoint, repeating history. (Only the general principles are used; we have no concurrent transactions and no in-place pages.)
- T. S. Pillai et al., "All File Systems Are Not Created Equal: On the Complexity of Crafting Crash-Consistent Applications", USENIX OSDI 2014: appends can be torn or reordered without an explicit flush; rename is atomic but needs the directory flushed; applications must checksum and flush deliberately.
- SQLite documentation, "Atomic Commit In SQLite" and "Write-Ahead Logging" (sqlite.org, public): torn-write reasoning and checksummed log frames (concepts only; SQLite is not used for the journal).
- IETF RFC 3385 (iSCSI CRC considerations) and RFC 3720 (iSCSI), which select and specify the Castagnoli CRC-32C polynomial for data integrity; we use CRC-32C for record checksums.
- FIPS 180-4 (SHA-256) for snapshot hashes.
- Operating-system public documentation, as black-box behaviour: POSIX `fsync`, `fcntl` record locks and `flock`; macOS `F_FULLFSYNC`; Windows `FlushFileBuffers`, `LockFileEx`, `MoveFileExW`/`ReplaceFileW` with write-through. Locks of these kinds are released by the OS when a process ends, including by a crash.
- E. Gamma et al., *Design Patterns* (1994): Command and Memento patterns (undo by recorded inverse).
- T. Berlage, "A Selective Undo Mechanism for Graphical User Interfaces Based on Command Objects", *ACM TOCHI* 1(3), 1994: history models (linear, branching); used to justify a chronological model.
- The Vim editor's public user documentation on "undo branches" (`:help undo-branches`): a published, user-level description of an undo *tree*, where a new change after undo keeps the undone branch reachable. Black-box, user-level knowledge of a text editor, not a notation program.
- K. Claessen and J. Hughes, "QuickCheck", ICFP 2000: property-based testing with shrinking.

**Black-box statements** about other programs are labelled "(black-box)". No source code of MuseScore or any other notation program, and no description of any program's internals, was used.

---

## 3. Design principles (reasoning)

**D1. History is a tree of document states; undo moves along it.** SPEC-001 gives every commit an exact inverse (SPEC-001-R-168, R-172). A history is therefore just a record of which committed change sets lead from which state to which. Representing it as a tree whose nodes are document states (not as two stacks) gives one simple definition of "clean" (the current node is the saved node), allows redo branches at no extra cost (the undone change sets are already in memory), and makes history jumps a path walk. For the user, keyboard Undo/Redo still behave exactly like the familiar linear model (§5.4).

**D2. Journal changes, not commands.** A command's result depends on code version, preferences, the selection and sometimes layout. A primitive's result depends only on the document. Recording primitives (with their inverse data, which SPEC-001-R-168 already requires) makes replay **pure**: no plug-ins, fonts, preferences or layout are needed, and a different program version replays it identically. The cost is larger records for bulk edits, which is acceptable (§8).

**D3. Write-ahead, write-behind.** The journal is a write-ahead log in the database sense (Gray and Reuter): the score file is only written on Save, and every committed change is logged. It is also *write-behind* from the editor's point of view: the editing thread only enqueues an immutable change set; serialisation, writing and flushing happen on the I/O thread. This satisfies "editing always ahead of background work" [FB M] and ARCH-R-17.

**D4. Self-contained recovery data.** The journal keeps its own starting snapshot. Recovery therefore never depends on the original file still existing or being unchanged; the original file is only *compared* during recovery, never trusted as the base.

**D5. Prefix semantics.** A journal is valid up to its first damaged record, and nothing after that is used. With per-record checksums and consecutive sequence numbers, the "last whole record" is unambiguous, and the recovered state is exactly a state the user really had.

**D6. Never overwrite the user's file without asking.** Recovery produces an unsaved document. The saved file, the backups and the journal stay untouched until the user decides [REQ "saving never corrupts the last valid version"].

**D7. Plain language.** Prompts say what happened, what Jubelle will do, and what the choices mean, with no technical words ("journal", "checksum", "checkpoint", "transaction", IDs) on screen [FB Y "no technical text on screen"; APP-047; SPEC-001-R-158].

---

## 4. Concepts and definitions

| Term | Definition |
|---|---|
| **Document** | As SPEC-001 §4: the in-memory state of one score. |
| **Commit** | A successful SPEC-001 transaction (SPEC-001-R-170) producing a change set (SPEC-001-R-171). |
| **History** | Per document: a rooted tree of **nodes**, a **current node**, and at most one **saved node**. |
| **Node** | A document state reachable by undo/redo. Has a **node number** (64-bit, per-document, monotonic, never reused; separate from SPEC-001 object IDs), a parent (except the root), and an ordered list of children. |
| **Step** | The edge from a node's parent to the node: the change set (primitives with inverse data) that turns the parent state into the node state, plus its name, times, selection data and size. "Undo X" undoes the step named X. |
| **Root** | The oldest retained state. At open it is the opened document; after pruning (§5.7) it moves forward. |
| **Current node** | The node equal to the document's present state. |
| **Saved node** | The node whose state equals the score file on disk, if any. |
| **Clean / dirty** | Clean iff a saved node exists and equals the current node. Dirty otherwise. |
| **Main line** | The path from the root to the current node, continued through each node's **preferred child** (the child most recently created or visited). Redo follows it. |
| **Branch** | A child of a node other than its preferred child, with everything below it: work that was undone and then replaced by a different edit. |
| **History move** | Undo, redo or jump. It changes the current node. It is carried out as a SPEC-001 transaction (SPEC-001-R-172) but does not create a step. |
| **Merge** | Folding a new commit into the current step instead of creating a new node (§5.5). |
| **Editing session** | A span declared by an editing command (SPEC-021) during which its commits may merge: editing one text box, dragging one handle, moving one fader. |
| **Journal** | Per open document: a folder in local application data holding segments and base snapshots. |
| **Record** | One framed, checksummed, sequence-numbered entry in a segment. |
| **Segment** | One append-only file of records. Each segment starts at a **base**. |
| **Base snapshot** | A complete serialisation of the document at a node, in the native encoding (SPEC-010), with its SHA-256. |
| **Checkpoint** | Starting a new segment with a fresh base snapshot to bound replay time (also called rotation). Happens on save and periodically. |
| **Durable** | Written and flushed to stable storage (`fsync`/`F_FULLFSYNC`/`FlushFileBuffers`). |
| **Interrupted session** | A journal whose owner process ended without writing a close record. |
| **Recovery candidate** | An interrupted session offered to the user. |

*Note on FIL-025 (version history):* the History is a within-session undo structure; it is not a dated version history of a score. See Q-10.

---

## 5. Normative requirements: the history

### 5.1 Model
**SPEC-020-R-01** Each document MUST have exactly one history (D1), shared by all views of that document: the full score, every part and every custom layout (SPEC-001 P1). An undo in a part view undoes the most recent step of the document, wherever it was made.

**SPEC-020-R-02** Every undoable commit (SPEC-001-R-171) that changes the document MUST either create a new node, as a child of the current node, which becomes current and becomes its parent's preferred child, or merge into the current step (§5.5). A commit with no primitives (a no-op, e.g. setting a value to the value it already has) MUST NOT create a node and MUST NOT mark the document dirty.

**SPEC-020-R-03** A failed transaction (SPEC-001-R-170, R-179) MUST NOT touch the history.

**SPEC-020-R-04** A step MUST store:
1. the change set's primitives with inverse data, in application order (SPEC-001-R-168, R-171);
2. its **name** (§5.3);
3. the time of its first commit and of its last merged commit (wall clock, display only);
4. the **selection before** and **selection after**, ~~in SPEC-001-R-166 form (element IDs or a range)~~ *(0.5, A-XREF-2; SPEC-023 review R9 m16, SPEC-023 C-07 and C-17)* in the canonical serial form of **SPEC-023-R-129** (which extends SPEC-001-R-166's element IDs or range with the anchor and active ends, the staff set and the filter, so that a restored range can be extended further), per view where the command supplied them `[confirm SPEC-021]`. A list of more than 1 024 IDs SHOULD be stored in SPEC-023-R-130's compact form (IDs sorted and delta-encoded, restored exactly), which counts towards the step's size (item 6); SPEC-023-R-130 is itself `[confirm]` there (SPEC-023 C-07). A stored selection that fails to decode is restored as none and never blocks undo, redo or recovery (SPEC-023-R-129, consistent with SPEC-020-R-66). The serial form holds no names or text from the score (SPEC-023-R-131);
5. its **origin**: user command, script (with the script's name), recording (tempo or MIDI), generator (Big Band Harmony, Chord Identifier…), or recovery;
6. its **size** in bytes, as accounted for §5.7.

It MUST NOT store a full copy of the document. *Reasoning: inverse data plus structural sharing (SPEC-001-R-183) already make each step proportional to its change.*

**SPEC-020-R-05** Undo history is **document data in memory, not score data**: it MUST NOT be written into the score file (SPEC-010). *Reasoning: a score sent to a copyist or a publisher must not contain material the composer undid. See Q-01 for keeping history between sessions.*

### 5.2 Undo, redo and jumps
**SPEC-020-R-06** **Undo** MUST: (1) end any open editing session (§5.5); (2) apply the current step's inverse as one SPEC-001 transaction (SPEC-001-R-172); (3) make the parent the current node, keeping the undone node as the parent's preferred child; (4) restore the step's *selection before* in the active view; (5) bring the changed region into view if it is not visible (using the change summary, SPEC-001-R-176). Undo MUST be unavailable at the root.

**SPEC-020-R-07** **Redo** MUST re-apply the step of the current node's preferred child (SPEC-001-R-172), make that child current, restore the step's *selection after*, and bring the changed region into view. Redo MUST be unavailable when the current node has no children.

**SPEC-020-R-08** The document after undo MUST be structurally identical to the parent node's state, and after redo to the child's state, in every object, property, ID and order (SPEC-001-R-172), in the sense of **canonical equality** (SPEC-001-R-208, added in SPEC-001 v0.2), apart from the save stamps of SPEC-020-R-115. The **ID allocator counter** MUST NOT be rolled back by undo (SPEC-001-R-156); it is the one stored value allowed to differ, and redo MUST recreate objects with the same IDs.

**SPEC-020-R-09** A **jump** to any retained node (from the History panel, or "Revert to Saved" when the saved node is retained) MUST be carried out as the undos up to the nearest common ancestor followed by the redos down to the target, applied as **one** batch: one notification to observers covering the union of the change summaries (ARCH-R-36), one journal record, and an all-or-nothing outcome (if any step fails, the document returns to the node it started from; §5.9).

**SPEC-020-R-10** History moves MUST NOT create nodes, MUST NOT be merged, and MUST be journaled (§6.2, `Move`) so that recovery restores the current node and the preferred children exactly.

**SPEC-020-R-11** Undo and redo MUST be available during playback (playback re-prepares; ARCHITECTURE §9.2 "Playback re-preparation after an edit ≤ 50 ms"), in note-input mode (the input cursor follows the restored selection), and while background jobs run (jobs work from snapshots, SPEC-001-R-186). A background producer's transaction prepared against an older revision is then rejected with `E-STALE` unless rebasable (SPEC-001-R-175); the history is unaffected.

**SPEC-020-R-12** Undo and redo MUST NOT be offered while a modal operation that owns a scratch transaction is in progress (e.g. a live drag preview, ARCHITECTURE §5.10). Pressing Escape during such an operation cancels it and creates no step.

**SPEC-020-R-13** If the change being undone or redone is not visible in the current view (for example a layout-only change made in another part, or a playback setting), Jubelle MUST NOT switch views on its own; it SHOULD show a brief, non-blocking note naming what changed and where ("Undid Move system break, in the Full Score"). `[owner]` Q-09.

### 5.3 Step names
**SPEC-020-R-14** Every step MUST have a name in plain language describing the user's action, supplied by the command (SPEC-021) as the transaction label (SPEC-001-R-171, ARCH-R-14). The Edit menu MUST show "Undo ‹name›" and "Redo ‹name›" (e.g. "Undo Add slur", "Redo Apply Part Layout"), and greyed "Undo" / "Redo" when unavailable.

**SPEC-020-R-15** A name MUST be stored as a **message key plus parameters** (e.g. `add-articulation{kind=staccato, count=128}`), not as finished text, so that: it is shown in the current interface language; the journal is language-neutral; and diagnostics (Report a Bug, ARCH-R-14) can list recent step names without including any score content.

**SPEC-020-R-16** Parameters MAY include counts, element kinds, instrument or layout names, and bar numbers for the History panel's detail line ("128 notes, Trumpets 1–4, bars 12–20"). Parameters that carry **user content** (typed text, titles, lyrics) MUST be marked as content, and MUST be omitted from diagnostics and logs (ARCH-R-42). Names MUST NOT contain IDs (SPEC-001-R-158).

**SPEC-020-R-17** A composite command that SPEC-021 or another specification defines as "one undo step" (Apply Part Layout, page turns, title-page alignment, a tempo recording, Big Band Harmony apply, a script run, linked-passage propagation, condensing commands, engraving-preset application, a real-time MIDI recording take) MUST produce exactly **one** step (SPEC-001-R-173) named after the user's action, not after its sub-steps. [FB Q, Z, AB, AG; CR "Editing"; BBH §1; inventory ENG-067, ENG-073, ENG-075, PLY-047, PLY-070, CND-054, ARR-007.]

**SPEC-020-R-18** A merged step's name MUST describe the merged result (e.g. "Edit text" for a typing session; "Move fader: Trumpet 1" for a fader drag), using the name of the first commit unless the command supplies a merged name.

### 5.4 Branches (redo after a new edit)
**SPEC-020-R-19** A new commit made when the current node already has children MUST create a new child that becomes the preferred child. The older children and their descendants MUST be **kept as branches** (subject to §5.7), not destroyed. `[owner]` Q-02.

**SPEC-020-R-20** Keyboard and menu Redo MUST follow only the preferred child. Consequently, right after a new edit Redo is unavailable, exactly as in the familiar linear model (black-box: this is how undo behaves in common notation programs and editors). Branches MUST be reachable only through the History panel (§5.8) by a jump (SPEC-020-R-09).

*Reasoning: the owner's priority is never losing work [PD; BR §4]. A composer who undoes ten steps to look at an earlier idea and then accidentally types a note loses those ten steps in a linear model. Keeping them costs only memory already held, and the keyboard behaviour stays the familiar one. The design follows the published, user-level description of undo branches in the Vim editor.*

### 5.5 Merging (typing, drags, faders)
**SPEC-020-R-21** A command MAY declare a **merge key** and an **editing session token** for its commits (SPEC-021 interface `[confirm]`). A new commit T MUST be merged into the current step S only if **all** of the following hold:
1. S's node is current and has **no children**;
2. S's node is **not the saved node** (a save ends every session; see SPEC-020-R-27);
3. T and S carry the same merge key and the same session token, and the session is still open;
4. no other commit, history move, save, or checkpoint barrier (§6.5) came between them;
5. merging is not disabled for T's origin (scripts and generators never merge).

**SPEC-020-R-22** A session MUST end when: the user leaves the text box or the edited element, presses Escape or Enter where that ends editing, uses Undo or Redo, saves, switches document, or when the command ends it. A session MUST also end after **30 seconds without a commit** in it `[confirm]`, so that a long pause starts a new step.

**SPEC-020-R-23** The default merge behaviour MUST be:

| Activity | One step per | Notes |
|---|---|---|
| Typing in a text box (text, tempo text, expression text, title-page text, rehearsal-mark text) | text box editing session | Inside the box, the text field's own Undo works character by character while editing is open `[owner]` Q-03 |
| Lyrics entry | syllable (each syllable box) | moving to the next syllable starts a new step `[owner]` Q-03 |
| Chord-symbol entry | chord symbol | |
| Dragging an element, handle or slider; nudging with arrow keys while dragging | drag (press to release) | live preview uses a scratch transaction; only the release commits (ARCHITECTURE §5.10) |
| Mixer faders, pan, plug-in controls exposed in the mixer | one continuous gesture | |
| Changes inside a plug-in's own window | plug-in window session, or 2 s of no further change | `[confirm SPEC-07x]` how plug-in state changes are detected |
| Repeated keyboard nudges of layout offsets on the same selection | consecutive presses within 1 s | `[confirm SPEC-021]` |
| *(0.4, A-XREF-1; SPEC-021-R-015 (b), R-197, R-199; SPEC-021 review R5 M9)* Editing one field in the Properties panel (consecutive changes to the same field of the same selection) | field editing session, ended as SPEC-020-R-22 | the command supplies the merge key (SPEC-020-R-21) |
| Note input, pitch changes, every other command | each commit | no merging |

**SPEC-020-R-24** A merged step's change set MUST be the concatenation of the merged commits' primitives, and MAY be **compacted** only by exact rules: consecutive `Set(id, p, a, b)` and `Set(id, p, b, c)` become `Set(id, p, a, c)`; a `Create` followed by `Delete` of the same subtree inside the step cancels out. Compaction MUST preserve SPEC-020-R-08 exactly.

**SPEC-020-R-25** If a merged step compacts to no net change (e.g. typing and deleting back to the original text), the node SHOULD be removed and its parent made current, so the document returns to its earlier clean or dirty status. This MUST be journaled as a history move.

### 5.6 Saved (clean) state
**SPEC-020-R-26** The document is **dirty** iff there is no saved node or the current node differs from it (D1). The window title, the close and quit prompts, and the project library's "unsaved" indicator MUST use exactly this test.

**SPEC-020-R-27** On a **successful** save of the snapshot taken at node N (SPEC-010 reports success), N MUST become the saved node, even if the user made further edits while the save ran in the background (the document is then still dirty). Every editing session MUST end at the moment the save snapshot is taken. A failed save MUST NOT change the saved node.

**SPEC-020-R-28** Saving MUST NOT clear or shorten the history. Undoing back to the saved node MUST make the document clean again; undoing past it, or redoing beyond it, makes it dirty.

**SPEC-020-R-29** **Save As** to a new path MUST make N the saved node for the new path; the previous file is no longer "the saved file" of this document. **Save a Copy** (if offered, SPEC-010) and every export MUST NOT change the saved node. *(0.2: settled.)* Save As gives the document a **new document UUID** (SPEC-001-R-217, SPEC-010-R-27, SPEC-010-R-47) as a save stamp (SPEC-020-R-115); the `PathChange` record carries the new UUID, and segments started afterwards carry it in their headers. The history is unaffected: the journal identifies sessions by its own session ID (SPEC-020-R-41).

**SPEC-020-R-30** If the saved node is pruned (§5.7) or lies on a pruned branch, the saved node becomes "none" and the document stays dirty until the next save.

**SPEC-020-R-31** If SPEC-010 detects that the score file on disk was changed by another program while the document is open, the saved node MUST become "none" (the document no longer matches the file), and the user is told by SPEC-010's notice. *(0.2: SPEC-010 v0.2 provides this: it checks at save, on regaining focus and periodically, compares content digests, and calls `onExternalChange`; SPEC-010-R-55, R-56, R-72.)* When the file has been moved and SPEC-010 rebinds to the new path, it calls `onPathChanged` and the saved node is kept.

**SPEC-020-R-131** *(added in 0.3; review R4 finding M5)* If SPEC-010 reports that the score file of an open document has **disappeared** (moved or deleted outside Jubelle and not found again, SPEC-010-R-56 last sentence), the saved node MUST become "none" exactly as for an external change (SPEC-020-R-31), and an `ExternalChange` record MUST be journaled. *Reasoning: otherwise a clean document whose file was deleted behind Jubelle's back could be closed without the Save prompt, and its journal deleted (SPEC-020-R-62): the score would be lost entirely, although Jubelle still held it.* `[confirm]` **SPEC-010 should change**: SPEC-010-R-56 should call `onExternalChange` (or a new `onFileMissing`) in the "moved or deleted" case when it does not rebind; today it only shows a bar.

**SPEC-020-R-132** *(added in 0.3; review R4 finding M6; C-16)* Clean and dirty are owned by this specification: SPEC-020-R-26 is the **only** test. This specification MUST provide `isDirty(document)` and a notification `onDirtyChanged(document, dirty)` (§12, I-11), raised whenever the result of SPEC-020-R-26 changes (a commit, a history move, a save, an external change, pruning of the saved node). Every other part of the program (window title, close and quit prompts, the library's "unsaved" indicator, SPEC-010's save pipeline) MUST use them and MUST NOT derive dirtiness from revision numbers. *Reasoning: undo is itself a new revision (SPEC-001-R-172), so a revision test would call a document that was undone back to its saved state "unsaved".* `[confirm]` **SPEC-010 should change**: SPEC-010-R-41 step 12 ("mark revision *r* clean") and SPEC-010-R-49 ("clean … only if the current revision is still *r*") should instead report the save (`onSaved`) and read `isDirty`.

### 5.7 History limits
**SPEC-020-R-32** History MUST NOT be limited by a step count. It MUST be limited by a **memory budget per document**, default **256 MB** (ARCH-R-15), configurable in Preferences from 32 MB to 4 GB `[owner]` Q-05. A global budget across all open documents SHOULD apply (default: the smaller of 1 GB and 25% of physical memory `[confirm]`).

**SPEC-020-R-33** A step's accounted size MUST estimate the memory held **only** by that step (inverse data not shared with the current snapshot or another retained step), within ±25% of a measured value in tests. *Reasoning: with structural sharing, a deleted subtree may still be shared with older snapshots; counting it twice would prune too early.*

**SPEC-020-R-34** When the budget is exceeded after a commit, steps MUST be discarded in this order until it is met: (1) branches, oldest last-visit first, whole leaves first; (2) main-line steps from the root forward (the root moves to the next node). The most recent **20** main-line steps behind the current node MUST always be kept, even if they alone exceed the budget `[confirm]`. Pruning MUST NOT change the document.

**SPEC-020-R-35** Pruning MUST happen off the editing path where possible (freeing memory on a background thread; ARCH-R-32) and MUST be journaled (§6.2, `Prune`). The History panel SHOULD show "Earlier steps were removed to save memory" at its start once pruning has happened. No dialog is shown.

### 5.8 History panel
**SPEC-020-R-36** The application SHOULD provide a History panel `[owner]` Q-04 (professional baseline; ARCH-R-14 mentions "the history list") listing, for the active document: the main-line steps with name, detail line and time; a marker for the current position; a "Saved" marker at the saved node; and, under the node where they branch off, collapsed entries for branches ("3 undone steps, 14:05"). Clicking an entry jumps there (SPEC-020-R-09). The panel MUST use the same names as the Edit menu.

### 5.9 Failures during undo or redo
**SPEC-020-R-37** If applying an undo, redo or jump fails (`E-PRECONDITION` or `E-INVARIANT`, which indicates a program error), Jubelle MUST: roll the whole move back so the document stays in its last valid state (SPEC-001-R-170, ARCH-R-40); keep the history from the root to the current node intact but mark the failing step and everything beyond it as unavailable; log the diagnostic; and show: "Jubelle couldn't undo ‹name›. Your score hasn't changed. Steps before this point can no longer be undone. You can report this problem from Help › Report a Bug." Debug builds MUST assert.

### 5.10 What is and is not in the history
**SPEC-020-R-38** Everything stored in the document (SPEC-001), including playback setup, mixer state, opaque plug-in state blobs (SPEC-001-R-152), condensing settings and changes, Jubelle data and metadata, MUST be changed only through undoable commits (SPEC-001-R-171). Undo of a plug-in state change MUST also send the restored state to the running plug-in `[confirm SPEC-07x]`. The only exceptions are the **save stamps** of SPEC-020-R-115 *(0.2)*.

**SPEC-020-R-39** Application and view state MUST NOT be in the history: selection (restored by SPEC-020-R-06/07 but not a step), zoom, scroll, panels, workspace, playback position, preferences, workflow profile. File-system actions (renaming or moving a project folder, exports, backups) MUST NOT be undone by Undo; where such an action also changes document data (e.g. renaming a project optionally changes the printed title [FB AF]), only the document change is a step.

**SPEC-020-R-115** *(added in 0.2; SPEC-010 C-16; SPEC-001 review R1 finding m13)* **Save stamps.** The values that SPEC-010 sets as part of a save rather than as an edit — the last-modified date and the application version that last saved (SPEC-001-R-007, SPEC-010-R-25), the composition name, user tags and category hint refreshed from the project (SPEC-001-R-008, SPEC-010-R-25, R-26), the new document UUID given by Save As (SPEC-001-R-217, SPEC-010-R-27), and *(0.7, A-XREF-3; SPEC-001 v0.5 R-007, R-219; review R25 m3)* the last-resolved font records (SPEC-001-R-219, SPEC-010-R-25, content by SPEC-031-R-116) — are **save stamps**. They MUST be set outside the history: setting them MUST NOT create a step, MUST NOT end or split an editing session beyond what SPEC-020-R-27 already does, MUST NOT make the document dirty, and MUST NOT be reverted by undo, redo or a jump. History equality (SPEC-020-R-08, SPEC-020-INV-02, the oracle of SPEC-020-R-100) MUST exclude them. Because recovery must still be exact (SPEC-020-R-66), the `Saved` and `PathChange` records MUST carry the stamp values that the save wrote, and replay MUST set them from those records. *Reasoning: a save must not appear in the Undo menu or dirty the score; but if the stamps were simply ignored by the journal, a recovered score would differ from the one the user had. This is one of the two options review R1 proposed for m13; the other (moving these values out of the document into file-level metadata) would make this requirement unnecessary and is equally acceptable to this spec* ~~`[confirm]` *C-12.*~~ *(0.7, A-XREF-3: C-12 was resolved in 0.4; SPEC-001 v0.5 R-007 keeps the stamps as document data set outside the history.)* The `Saved` and `PathChange` records therefore also carry the last-resolved font records the save wrote, so that a recovered score has the same records as the saved file; replay sets them from the record and needs no font (SPEC-020-R-68).

**SPEC-020-R-116** *(added in 0.2; SPEC-010-R-52, SPEC-010 C-21)* A plug-in state that SPEC-010 pulls from a running plug-in just before a save MUST, if it differs from the stored state, be committed through the normal edit layer **before** the save snapshot is taken, as an ordinary undoable commit with origin "plug-in": it merges into an open plug-in window session for that plug-in (SPEC-020-R-23), and otherwise creates a step named after the plug-in and instrument ("Change plug-in settings: ‹plug-in›, ‹instrument›"). The saved node is then the node after it. A state that arrives late MUST NOT be committed as part of that save. `[confirm SPEC-07x]` *Reasoning: the change was made by the user in the plug-in's window; it is real document data (SPEC-020-R-38), so it must be undoable and journaled like any other change, and committing it before the snapshot keeps "saved" meaning "equal to the file".*

### 5.11 Large edits *(added in 0.2; ARCH-R-58)*
*Gap filled: ARCHITECTURE ARCH-R-58 (added in its v0.2) leaves two points "`[confirm]` in SPEC-020": what editing does while a large edit is being computed, and the apply and undo budget for very large steps.*

**SPEC-020-R-117** A large edit (import into an open score, Big Band Harmony apply, Apply Part Layout to all parts, whole-score transposition, large pastes, bulk Find and Select edits; ARCH-R-58) computed off the editing thread MUST, when applied, produce **one** step like any other command (SPEC-020-R-17), with its record journaled by the same rules (split into continuation frames if needed, SPEC-020-R-48). While it is being computed, the document MUST be shown in a clearly marked "working…" state in which further edits **and Undo/Redo** of that document are unavailable (other documents stay fully usable), with Cancel; cancelling creates no step. *Reasoning: queueing edits behind a long computation would make the result depend on edits the user cannot see yet; disabling Undo avoids applying a result computed from a state the user has just undone (the revision check of ARCH-R-58 would reject it anyway, SPEC-001-R-175).* An import into a **new** document MUST start that document with an empty history whose root is the imported document (ARCH-R-58 item 5) and with a journal whose first base is the imported document (SPEC-020-R-44).

**SPEC-020-R-118** A single step larger than the whole history budget MUST still be kept as the most recent step (SPEC-020-R-34's protected minimum applies), and pruning MUST then discard older steps first. Undo and redo of a large step MUST meet SPEC-020-R-126; above that, the document shows the "working…" state of SPEC-020-R-117 while the move is applied, instead of freezing.

---

## 6. Normative requirements: the journal

### 6.1 Placement, ownership and privacy
**SPEC-020-R-40** For every open document, including an untitled one, Jubelle MUST keep a journal in the user's **local application data** folder, never in the project folder or a cloud-synced location (ARCH-R-16). Its folder MUST be readable and writable only by the user's account.

**SPEC-020-R-41** Each journal MUST have a random 128-bit **session ID**, its folder name. Its **header** (in every segment) MUST record: journal format version; the application version and model schema version (ARCH-R-11); the session ID; the document UUID (SPEC-001-R-006); the score file path at the time (project-relative and absolute, for display and matching), or "untitled"; the **content digest** (SPEC-010-R-14), the whole-file SHA-256 and the size of the score file as opened or last saved (or "none"); the native format version used for subtrees and bases (SPEC-010-R-30); and the segment number. *(0.2: content digest added, SPEC-010 C-15; see SPEC-020-R-119.)*

**SPEC-020-R-42** The owning process MUST hold an **exclusive OS lock** on the journal (a lock file in its folder) for as long as the document is open. A journal whose lock can be acquired by another process and that has no close record is an **interrupted session**. *Reasoning: the OS releases such locks when a process dies, however it dies, so a live session in another running copy of Jubelle is never mistaken for a crashed one.*

**SPEC-020-R-43** Journals contain the user's music. They MUST never be uploaded, attached to crash reports, or included in Report a Bug unless the user explicitly ticks an option that says so, consistent with "optionally the score (off by default)" [FB O; COM-032].

### 6.2 Contents and starting snapshot
**SPEC-020-R-44** Each segment MUST begin from a **base snapshot** of the document at a known node (D4): a full serialisation of the snapshot in the native encoding with `role: "checkpoint"` (SPEC-010-R-12, SPEC-010-R-72 `serialize`; IDs and the allocator counter written verbatim, SPEC-001-R-216, SPEC-010-R-20), stored as a separate file, written to a temporary name, flushed, renamed into place, with the folder flushed (Pillai et al.), and identified by its SHA-256 in the segment's first record. The first segment's base is the document as opened (or as created from a template or import).

**SPEC-020-R-45** The base MAY be written by copying the bytes of the score file that was just opened or saved, if and only if they are the exact bytes SPEC-010 produced from that snapshot (same whole-file SHA-256, as `onSaved` reports it, SPEC-010-R-72). It MUST NOT be a reference to the score file. *Reasoning: D4; the score file may later change or disappear.* *(0.3, review R4 finding M4:)* For a file that was **opened** (no `onSaved`), the bytes MAY be copied only if the open had outcome D0 (SPEC-010-R-59), the file is in the native format version that this build writes for bases and subtrees (SPEC-020-R-41), and no migration or repair was applied; the copied bytes MUST be re-read and checked against the recorded whole-file SHA-256 after the copy. In every other case (D1 or D2 repairs, migration from an older format version, an import, a template) the base MUST be produced by `serialize` from the snapshot. *Reasoning: after a repair or a migration the file's bytes do not describe the document in memory, so replaying records against them would fail or, worse, produce a different score.* Either role, `score` (a copied file) or `checkpoint` (SPEC-020-R-44), is valid for a base.

**SPEC-020-R-46** Journal record types MUST include:

| Type | Content |
|---|---|
| `Begin` | header fields; base snapshot hash, the node number it represents and its **base position** (SPEC-020-R-128); the complete history structure at the base position (SPEC-020-R-130) |
| `Commit` | new node number, parent node number, step name (key and parameters), origin, times, selection before/after, the primitives with inverse data (SPEC-001-R-168), the new revision number, and a flag "merged into node N" for merges; *(0.3)* or the flag "no step" for a commit that changes the document but creates no step (SPEC-020-R-134) |
| `Move` | undo, redo or jump: from node, to node, and the preferred-child changes |
| `Prune` | the nodes discarded (§5.7) |
| `RemoveEmpty` | a merged step removed by SPEC-020-R-25 |
| `SaveIntent` | node N, target path, and the content digest and whole-file SHA-256 the saved file will have (written before SPEC-010's final replace; SPEC-010 `beforeReplace`) |
| `Saved` | node N, path, content digest, whole-file SHA-256, size, time, and the save-stamp values written (SPEC-020-R-115) (after SPEC-010 reports success, `onSaved`) |
| `PathChange` | Save As, the project being renamed or moved, or a rebind after an external move (SPEC-010 `onPathChanged`): old and new path, and for Save As the new document UUID (SPEC-020-R-29) |
| `ExternalChange` | *(0.2)* SPEC-010 reported that the file changed outside Jubelle (`onExternalChange`): the saved node becomes "none" (SPEC-020-R-31) |
| `Checkpoint` | the next segment number and its base hash (last record of a segment) |
| `Digest` | optional: node N and the SHA-256 of N's canonical serialisation (§6.6) |
| `Recovered` | written by a process that adopted this journal (§7.5) |
| `Close` | clean close; the journal will be deleted |

**SPEC-020-R-47** Records MUST contain everything replay needs (D2): no record may depend on preferences, plug-ins, fonts, layout, clocks or the content of any file other than the base snapshot. Wall-clock times are for display only and MUST NOT affect replay.

**SPEC-020-R-119** *(added in 0.2; SPEC-010 C-15)* **Which fingerprint identifies a file.** Whenever this spec decides whether the user's score file is "the same" as a file it knows (the saved node at recovery, SPEC-020-R-67 item 5; the situations of SPEC-020-R-77; matching on open, SPEC-020-R-64; clean documents after a crash, SPEC-020-R-84), it MUST compare SPEC-010's **content digest** (SPEC-010-R-14), read from the file's manifest. The whole-file SHA-256 MUST be used only to check that a byte copy is exact (SPEC-020-R-45) and to identify this spec's own base files (SPEC-020-R-44). If the manifest cannot be read, the file counts as **Unreadable** (SPEC-020-R-77). *Reasoning: the content digest is SPEC-010's fingerprint for the same purposes (backup de-duplication, external-change detection); it stays equal when a file is re-saved byte-differently but with identical content, so the user is not told "changed by another program" when nothing changed, and it can be read from the manifest without hashing a large file or downloading a cloud placeholder. 0.1 used the whole-file SHA-256 everywhere.*

**SPEC-020-R-120** *(added in 0.2; SPEC-010-R-72 "assets and blobs", SPEC-010-R-104)* A `Commit` record whose primitives add or reference an asset (image) or blob (plug-in state) that is not in the segment's base snapshot or an earlier record of the valid prefix MUST carry that asset's or blob's bytes, once, identified by its digest. Asset bytes held only by retained steps count against the history budget (SPEC-020-R-33). *Reasoning: D4; the saved file may not contain them yet.*

**SPEC-020-R-121** *(added in 0.2; SPEC-001-R-175 as amended in v0.2)* A `Commit` record MUST contain the primitives **as actually applied** by the writer: for a rebased transaction, with the inverse data taken from the revision it was applied to and with provisional local IDs already replaced by allocated IDs (SPEC-001-R-175). The journal MUST NOT record what a background producer prepared. A transaction rejected with `E-STALE` writes nothing.

**SPEC-020-R-134** *(added in 0.3; review R4 finding M8)* A commit that changes stored document state but is **not undoable** and creates no step (SPEC-001-R-171: e.g. an `AllocateIds` on its own) MUST still be journaled, as a `Commit` record with the flag "no step" and no node number. Replay MUST apply it without creating a node. The marking of steps as unavailable after an undo failure (SPEC-020-R-37) MUST likewise be journaled, as a `Prune` record that lists those nodes with the reason "unavailable". *Reasoning: SPEC-020-R-66 promises an exact allocator counter and an exact history; anything that changes either and is not journaled breaks that promise.*

### 6.3 Framing and checksums
**SPEC-020-R-48** Every record MUST be framed as: a 4-byte magic value; payload length (unsigned 32-bit); record type; **sequence number** (unsigned 64-bit, consecutive across all segments of the journal, starting at 1); the payload; and a **CRC-32C** (Castagnoli polynomial, as selected for iSCSI in RFC 3385/RFC 3720) over everything from the magic to the end of the payload. All integers little-endian. A record larger than 2³² − 1 bytes MUST be split into continuation frames with a "more follows" flag; it is whole only when all its frames are valid.

**SPEC-020-R-49** The payload encoding MUST be versioned, deterministic and self-delimiting. Object subtrees inside `Create`/`Delete`/`ReplaceItems` primitives MUST use the native subtree encoding of SPEC-010 (`encodeSubtree`/`decodeSubtree`, SPEC-010-R-30; interface I-2, agreed in SPEC-010 v0.2), with the format version recorded once per segment header (SPEC-020-R-41).

**SPEC-020-R-50** A record is **whole** iff: its frame lies completely inside the file; magic, length and type are valid; the CRC matches; its sequence number is exactly one more than the previous whole record's; and its payload decodes. The **valid prefix** of a journal is the longest run of whole records from the first `Begin`. Everything after the first record that is not whole MUST be ignored, even if later bytes look valid (D5). *(0.3, review R4 finding B1:)* "The first `Begin`" means the first record of the **oldest retained segment**, which is always a `Begin` because segments are deleted only from the oldest end (SPEC-020-R-129); sequence numbers therefore start at that record's number, not necessarily at 1, and the run continues across segment files in segment-number order.

### 6.4 Write-behind
**SPEC-020-R-51** On commit or history move, the editing thread MUST only enqueue a reference to the immutable change set (or the move description) for the journal; it MUST NOT serialise, compute checksums, or perform I/O. Editing MUST never wait for the journal (ARCH-R-17, APP-151).

**SPEC-020-R-52** The journal's I/O thread MUST serialise and **write** each record to the file (a plain OS write, which survives a crash of Jubelle but not of the OS) within **50 ms** of the commit at the 99th percentile under normal load, and MUST make it **durable** (flush) within **1 s** of the commit (group commit: one flush covers all records written since the last). It MUST also flush immediately: when editing has been idle for 250 ms; when the application loses focus; before loading a plug-in or opening a plug-in window; before starting an export or a save; on the OS's suspend or shutdown notification; and when the document is closed.

**SPEC-020-R-53** The queue MUST be bounded in memory (default 64 MB per process `[confirm]`). If the queue is full or writing fails (disk full, permission lost, device removed), Jubelle MUST keep editing working, MUST keep trying in the background, and MUST show a persistent, non-blocking notice in plain words, e.g.: "Jubelle can't keep a safety copy of your changes right now because the disk is full. Your work is safe while Jubelle is open, but please save soon or free up disk space." When writing works again, Jubelle MUST start a new segment with a fresh base (SPEC-020-R-55) so that the journal is consistent again, and remove the notice.

**SPEC-020-R-54** One I/O thread MAY serve all open documents; it MUST serve them fairly so that a large record for one document does not delay another document's flush beyond the 1 s target by more than the time to write that record.

### 6.5 Checkpoints and rotation on save
**SPEC-020-R-55** A **checkpoint** MUST: take the snapshot of the current node (O(1), SPEC-001-R-182); serialise and write it as a new base on a background thread (SPEC-020-R-44); when the base is durable, append `Checkpoint` to the old segment and `Begin` to the new one. ~~Commits made while the base is being written MUST be written to the new segment after its `Begin` (they follow the base's node), while the old segment remains the durable fallback until the new base is durable.~~ *(0.3, review R4 findings B1 and M1: the struck sentence made every record wait for the base write, up to seconds on a large score, against SPEC-020-R-52's 50 ms target, and it did not cover rotation on save, where the records after the save snapshot are already written. Replaced by SPEC-020-R-128: records made while the base is written go on being appended to the old segment at once, and replay is ordered by sequence number from the base's position, whichever segment holds them.)* Merging MUST NOT cross a checkpoint barrier (SPEC-020-R-21 item 4).

**SPEC-020-R-128** *(added in 0.3; review R4 finding B1)* **Base position and replay order.** Every base MUST record its **base position**: the sequence number of the last record whose effect the base includes (for a checkpoint, the last record enqueued before its snapshot was taken; for rotation on save, the last record enqueued before `onSaveSnapshot`'s snapshot; for the first base of a journal, 0). Records are **one sequence** across all segments: a segment boundary is only a change of file. Replay from a base (SPEC-020-R-67 item 3) MUST apply, in sequence order, every replayable record whose sequence number is greater than the base position, **whichever segment holds it**, including records in the segment before the base's `Begin`. Records are appended as soon as they are serialised (SPEC-020-R-52), also while a base is being written; the `Checkpoint` and `Begin` records of a rotation are appended when the base is durable, wherever the sequence then stands. The only exception is the **first** base of a journal: records committed before it is durable are held in the queue and written after the first `Begin` (the 50 ms target of SPEC-020-R-52 and SPEC-020-R-89 applies from that `Begin` on; copying the opened file's bytes, SPEC-020-R-45, keeps this window short). *Reasoning: a base is a state at a point in the record sequence, not at a point in the file layout. Tying replay to file position (0.2) lost or failed to apply the edits made during a background save, which rotation on save (SPEC-020-R-56) makes routine.*

**SPEC-020-R-56** A checkpoint MUST happen: after every successful save (**rotation on save**, using the saved bytes per SPEC-020-R-45); and SHOULD happen when either **500 records** or **5 minutes of editing** have accumulated since the last base (ARCH-R-18 defaults, `[confirm]`), or when the replay cost estimate since the last base exceeds 1 s on the reference machine.

**SPEC-020-R-57** ~~Old **base files** MUST be deleted once a newer base is durable.~~ *(0.3, review R4 finding M2: replaced by SPEC-020-R-129, because deleting every older base left nothing for the fallback of SPEC-020-R-67 item 2, SPEC-020-R-74 and the test of SPEC-020-R-105.)* Old **segments' records** MUST be kept while any of their `Commit` records describe a step still retained in the history (they are needed to rebuild the history on recovery, §7.3) and deleted once pruning has discarded all of them, subject to SPEC-020-R-129. *Reasoning: the history is rebuilt from the step records without replaying old states, so rotation needs neither to rewrite the history nor to keep old bases.*

**SPEC-020-R-129** *(added in 0.3; review R4 findings B1 and M2)* **Retention.** The journal MUST keep the **two newest durable bases** that passed a read-back check of their SHA-256, and every segment that holds a record with a sequence number greater than the older base's position (SPEC-020-R-128), in addition to the segments SPEC-020-R-57 keeps. Older bases MAY be deleted only after a newer one is durable **and** verified. Segments MUST be deleted **only from the oldest end**: a segment is deleted only when it and every older segment are no longer needed, so that the retained records always form one unbroken run of sequence numbers. *Reasoning: deleting a middle segment (for example one whose steps were all pruned branches) would leave a gap that SPEC-020-R-50 must treat as the end of the valid prefix, discarding everything after it.*

**SPEC-020-R-130** *(added in 0.3; review R4 finding M3)* **History structure in every `Begin`.** Each `Begin` record MUST contain the complete history structure as of its base position: every retained node number with its parent, ordered children and preferred child; the current node; the saved node and its path and content digest; the pruned and unavailable nodes since the journal began; and, for each retained step, the sequence number of the `Commit` record(s) holding its data. Recovery MUST take the structure from the `Begin` of the base it replays from and then apply the records after the base position (SPEC-020-R-128); records before the base are read only for step data (SPEC-020-R-67 item 4). *Reasoning: 0.2 rebuilt the tree from all retained `Commit`, `Move`, `Prune` and `RemoveEmpty` records, but a deleted segment can hold the `Move` record that set a still-retained node's preferred child, so the rebuilt tree could differ from the user's. The structure is small (tens of bytes per node; about 1 MB for 10,000 steps when no compression is used).*

**SPEC-020-R-133** *(added in 0.3; review R4 finding M7)* **Folder flushes and ordering for power loss.** After creating a new segment file or renaming a base into place, the journal MUST flush the journal folder (macOS: `fsync` on the folder's descriptor, `F_FULLFSYNC` where supported; Windows: the file is created and renamed with write-through, `MOVEFILE_WRITE_THROUGH`, and flushed with `FlushFileBuffers`; *(0.4, A-XREF-1; SPEC-010 review R3 §4)* write-through MUST NOT be relied on alone: the journal MUST use the same tested method that SPEC-010-R-117 uses for a durable same-folder rename on Windows, including a flush of the folder, as established by SPEC-010's test T-47 `[confirm]` with SPEC-010 C-25) **before** it appends the `Checkpoint` record that refers to it and before it deletes any older base or segment. Deletions MUST happen only after that flush, and in the order: older bases first, then segments from the oldest end (SPEC-020-R-129). *Reasoning: Pillai et al. show that file-system metadata operations can be reordered or lost without an explicit directory flush; if a new segment's directory entry were lost while the deletion of the old one survived, power loss could leave no usable journal.*

**SPEC-020-R-58** Total journal disk use SHOULD therefore be bounded by roughly: the history budget (§5.7) plus two base snapshots per document. If free space on the application-data volume falls below 500 MB, Jubelle SHOULD show the notice of SPEC-020-R-53 before writing fails.

### 6.6 Integrity aids
**SPEC-020-R-59** ~~The I/O thread SHOULD, when idle, write `Digest` records with the SHA-256 of the canonical serialisation of a recent node's snapshot (computed from the immutable snapshot off the editing thread).~~ *(0.4, A-XREF-1; SPEC-002 review R6 m9)* When the journal is idle, a **background job** (SPEC-002's Background priority) SHOULD compute the SHA-256 of the canonical serialisation of a recent node's snapshot, from the immutable snapshot, and hand the result to the journal, whose I/O thread only **appends** the `Digest` record; the digest MUST NOT be computed on the journal I/O thread, so that it never delays a journal flush (SPEC-002-R-63). Recovery MUST compare the digest when it reaches that node and treat a mismatch as the end of the valid prefix (stop at the previous record; §7.3).

### 6.7 Saving and the journal (interface with SPEC-010)
**SPEC-020-R-60** Saving MUST follow this sequence. *(0.2: aligned with SPEC-010 v0.2's save pipeline, SPEC-010-R-41, whose step numbers are given in brackets; SPEC-010 owns steps 2 to 4 and the backups. 0.1 described the backup as happening together with the replace; SPEC-010 backs up the old file before writing the temporary file and rotates old backups only after success, so that a backup cannot be lost if the replace fails. This spec adopts that order; SPEC-010 C-19.)*
1. take the snapshot at the current node N and end editing sessions (`onSaveSnapshot` returns N) [R-41 step 1]; a plug-in state pulled for the save is committed before this (SPEC-020-R-116);
2. SPEC-010 validates and serialises the snapshot, computes the content digest, checks for an external change, **backs up** the file currently at the path, and writes, flushes and verifies the temporary file [steps 2–8];
3. the journal appends and flushes `SaveIntent(N, path, content digest, file SHA-256)` (`beforeReplace`) [step 8a]. SPEC-010 waits for this flush for at most 2 s `[confirm]`; if the journal cannot write, the save continues without it (the notice of SPEC-020-R-53 already covers the journal);
4. SPEC-010 atomically replaces the file, flushes the folder and confirms the content digest [steps 9–11], and reports success or failure;
5. on success (`onSaved`): append `Saved(N, …)` with the save stamps (SPEC-020-R-115), make N the saved node (SPEC-020-R-27), and checkpoint from the saved bytes (SPEC-020-R-56), whose base position is the last record before step 1's snapshot (SPEC-020-R-128; *0.3*); SPEC-010 then rotates old backups [step 12];
6. on failure (`onSaveFailed`): no `Saved` record; the saved node is unchanged; SPEC-010's message is shown.

*Reasoning: `SaveIntent` lets recovery tell whether a save interrupted between steps 3 and 5 actually completed (the file's content digest then equals the intended one). If step 3 was skipped because the journal could not write, a save that completed just before a crash is seen at recovery as "changed by another program" (SPEC-020-R-77): a safe but unnecessary warning, accepted because it needs two faults at once.*

**SPEC-020-R-122** *(added in 0.2)* **Save a Copy**, exports and the journal's own base-snapshot writes (checkpoints) MUST NOT call the save notifications and MUST NOT change the history or the saved node (SPEC-010-R-47; SPEC-020-R-29).

**SPEC-020-R-61** The journal is Jubelle's **autosave**. Jubelle MUST NOT, by default, write the user's score file automatically. SPEC-010 defines no second, timed autosave file (SPEC-010-R-70, agreed in its v0.2); `[owner]` Q-06 on an optional automatic save into the score file.

### 6.8 Closing
**SPEC-020-R-62** When a document is closed normally (after Save, or after the user chose Don't Save), Jubelle MUST append and flush `Close`, release the lock, and delete the journal folder, unless Q-07 is decided in favour of keeping discarded changes for a period. Quitting the application closes every document this way. *(0.4)* Deleting the journal after a Save is safe only because a save is reported only once it is durable (SPEC-010-R-117); a close whose save fails is cancelled and the journal kept (SPEC-010-R-50, SPEC-002-R-178).

---

## 7. Normative requirements: recovery

### 7.1 Detection
**SPEC-020-R-63** At start-up, Jubelle MUST scan the journal folder for interrupted sessions (SPEC-020-R-42) before opening any document (including documents passed on the command line or by double-clicking a file). The scan MUST NOT read whole journals; reading headers and lock state suffices.

**SPEC-020-R-64** When the user opens a file for which an interrupted session exists (matched by path, or by document UUID plus a matching last-saved content digest, SPEC-020-R-119; the document UUID alone is not enough, because copies made outside Jubelle keep it, SPEC-001-R-217), Jubelle MUST offer recovery for that file first, with the choices of SPEC-020-R-124.

**SPEC-020-R-65** A journal folder with no valid `Begin` record (the crash happened before the first base became durable) MUST be removed silently only if it also holds no records; otherwise it is a candidate whose recovery may fail (SPEC-020-R-74).

### 7.2 What "exact" means
**SPEC-020-R-66** Recovery MUST reconstruct **exactly** the state described by the valid prefix (SPEC-020-R-50): the document structurally identical (SPEC-001-R-172, including IDs, order and the ID allocator counter) to the document after the last whole record; the history tree with the same nodes, steps, names, preferred children and pruned set; the current node; and the saved node (§7.3 item 5). The selection SHOULD be the last step's *selection after*.

### 7.3 Procedure
**SPEC-020-R-67** Recovery MUST:
1. find the valid prefix across segments, in sequence order;
2. choose the **newest base** whose SHA-256 matches and which loads and passes the full validator (SPEC-001-R-181); if it fails, fall back to the previous retained base (and its following records), and so on;
3. replay every `Commit`, `Move`, `Prune` and `RemoveEmpty` record whose sequence number is greater than that base's position (SPEC-020-R-128; *0.3*), in sequence order and whichever segment holds it, **as SPEC-001 transactions** (so each is incrementally validated, SPEC-001-R-170, R-180); replay stops at the first record that fails to apply or whose `Digest` mismatches, and that point becomes the end of the valid prefix;
4. rebuild the history tree from the structure in the chosen base's `Begin` (SPEC-020-R-130; *0.3*), updated by the records replayed in item 3; the data of each retained step is read from its `Commit` record(s), including those before the chosen base (they are needed only as step data, not replayed);
5. set the saved node: the node of the last `Saved` record if the file on disk at that path has that record's content digest (SPEC-020-R-119); else, if a later `SaveIntent`'s content digest matches the file on disk, that node (the save completed); else "none". An `ExternalChange` record after the last `Saved` also gives "none" unless the file now matches again;
6. run the full validator on the result;
7. open the result as an **unsaved** document (dirty unless step 5 made the current node the saved node) whose title shows "(recovered)", with the journal adopted (§7.5).

**SPEC-020-R-68** Replay MUST be deterministic and MUST NOT need plug-ins, sound libraries or fonts. Plug-ins are loaded only afterwards, as when opening any score.

**SPEC-020-R-69** Before replay, Jubelle MUST write a "recovery in progress" marker for that journal. If Jubelle crashes during recovery, the next start MUST detect the marker and offer the safer choices of SPEC-020-R-74 instead of repeating the same recovery, so that recovery can never cause a crash loop. After two failed attempts, the full replay MUST NOT be attempted automatically again.

**SPEC-020-R-70** Recovery MUST NOT modify or delete: the score file, any backup, or the journal's files, until the user has made a choice. (Adopting the journal, §7.5, only appends.)

**SPEC-020-R-123** *(added in 0.2; SPEC-010-R-74; ARCHITECTURE §5.3 "Safe mode")* Detection and recovery MUST work offline, without a valid licence, in safe mode (plug-ins disabled, default workspace), and without any sound library, plug-in or font beyond those needed to show the score. Recovery MUST NOT be skipped because safe mode was entered after repeated crashes.

### 7.4 What the user sees
**SPEC-020-R-71** If there are recovery candidates, Jubelle MUST show one **Recover Unsaved Work** window listing every candidate (from all documents and all interrupted processes) with, for each:
- the score's title (from the metadata or composition name; "Untitled score" if none);
- where it is saved, in words ("Big Band - Jazz Band › Song Name", or "Not saved yet");
- when it was last changed (the time of the last whole record) and how many changes were made since the last save ("12 changes since you last saved at 14:05");
- the state of the saved file: unchanged; changed by another program; or can't be found (§7.6);
- the choices **Restore** (default), **Save as a Copy…**, **Discard…**, and **Decide Later**.

Closing the window MUST mean Decide Later for every candidate not yet decided. The window MUST never block starting Jubelle.

**SPEC-020-R-72** Messages MUST be plain language with no technical terms (D7). Reference wording (localisable):
- heading: "Jubelle closed unexpectedly. Your unsaved work can be restored.";
- after Restore: the document opens with a bar at the top: "Restored ‹title› up to ‹14:32›. It isn't saved yet: choose Save to keep it." with a Save button;
- if the end of the safety copy was damaged so that later changes are missing: "Jubelle restored your changes up to ‹14:31›. The last changes before Jubelle closed could not be restored.";
- Discard confirmation: "Discard your unsaved changes to ‹title›? Your saved score stays as it was. This can't be undone." Buttons: Discard / Cancel.

**SPEC-020-R-73** Restore MAY also offer **Compare** (open the restored copy and the saved score side by side as two documents); no diff view is required by this specification.

**SPEC-020-R-124** *(added in 0.2; SPEC-010-R-73 item 2, SPEC-010 C-18)* When recovery is offered on opening a file (SPEC-020-R-64), the prompt MUST be a single dialog for that score, reference wording: "There are unsaved changes to ‹title› from ‹14:32› that weren't saved before Jubelle closed." with the choices **Restore Changes** (default; as Restore), **Open Saved Version** (opens the file as saved and keeps the recovery data, i.e. Decide Later for this candidate), and **Discard Changes…** (as Discard, with its confirmation). When the saved file was changed or is missing (§7.6), the default becomes the one in SPEC-020-R-77, and **Save as a Copy…** is added. *Reasoning: the user asked to open this file, so the choices are framed around it; they are the same four actions as SPEC-020-R-71, named for the situation, which also matches the intent of SPEC-010's two-choice prompt.*

**SPEC-020-R-125** *(added in 0.2)* **Decide Later.** A candidate left undecided MUST keep its journal untouched and MUST: be offered again in the Recover Unsaved Work window at the next start of Jubelle; and stay listed, until the user decides, under **File › Recover › Unsaved work…** (the menu entry of SPEC-010-R-73 item 5), which opens the same window at any time. Jubelle MUST NOT delete an undecided journal automatically `[owner]` Q-11. Discarded changes kept under Q-07 are listed in the same window, marked "Discarded on ‹date›". *Gap filled: 0.1 offered Decide Later without saying where the work could be found later.*

**SPEC-020-R-74** If recovery fails (no usable base; a crash during recovery; the journal was written by a version this build can't replay), Jubelle MUST offer, in order of preference: "Open the last automatic safety copy" (the newest usable base, i.e. the work as of the last checkpoint), "Open the last saved version", "Open a backup…" (SPEC-010 Backups); and MUST keep the journal files for **Decide Later**, so that a later Jubelle version or a support session can try again. Message: "Jubelle couldn't restore every change to ‹title›. You can open the version from ‹14:20›, the last saved version, or a backup."

### 7.5 After restore
**SPEC-020-R-75** On Restore, the new process MUST **adopt** the interrupted journal: take its lock, append `Recovered`, and continue appending to it. The journal MUST NOT be deleted until the restored document is closed normally (§6.8). A crash during the restored session is therefore recoverable in the same way, with the same history.

**SPEC-020-R-76** A restored document MUST NOT be saved automatically. Its first Save follows §7.6.

### 7.6 When the saved file changed or disappeared
**SPEC-020-R-77** Recovery MUST compare the file at the journal's last path with the content digests it knows (SPEC-020-R-119), and act as follows:

| Situation | Detection | Behaviour |
|---|---|---|
| **Unchanged** | the file's content digest (SPEC-020-R-119) equals the last `Saved` digest (or the opened-file digest if never saved in the session) | Restore as normal; Save writes to the same file (with the usual backup, SPEC-010). |
| **Matches an earlier save** *(0.4, A-XREF-1; SPEC-010 review R3 §4)* (a backup put back outside Jubelle, or a save undone by a power cut where the flush of SPEC-010-R-117 could not take effect) | the content digest equals the digest of an **earlier** `Saved` record of the journal, not the last one | Restore as normal, with that earlier `Saved` node as the saved node (so the restored work shows as having unsaved changes since that version); the candidate is marked "The saved score is an earlier version than the one you last saved." `[confirm]` wording (SPEC-094). Save writes to the same file, with the usual backup (SPEC-010). If that earlier node was pruned from the history, the saved node is "none" (as for a changed file). |
| **Changed by another program** (another computer through cloud sync, a restored backup, another application) | the content digest differs from every digest in the journal | Mark the candidate "The saved score was changed outside Jubelle after you last saved it." Default choice becomes **Save as a Copy…** with a suggested name "‹name› (recovered ‹date› ‹time›)" in the same project folder. If the user chooses Restore and later Save, Jubelle MUST ask: "Replace the saved score with your restored work? The current saved score will be kept in Backups." (Replace / Save as a Copy / Cancel); on Replace, the changed file MUST be copied to Backups first. |
| **Moved or renamed** | not at the path, but the project library knows a score with the same document UUID whose content digest equals a known digest | Tell the user where it is now ("Song Name was moved to Concert Band"), and treat it as Unchanged at the new path. |
| **Missing** (deleted, or its drive or cloud folder is not available) | not found | "The saved score can't be found. It may have been moved, deleted, or be on a drive that isn't connected." Choices: Restore (then Save as… with the project's folder suggested, re-creating the project folder if needed, SPEC-010), Decide Later (recommended when a drive is missing), Discard… |
| **Never saved** (untitled) | no path | "Untitled score you were working on at 14:32". Restore opens it; Save goes through the normal new-project flow (SPEC-010/SPEC-090). |
| **Unreadable** (permission denied, locked by another program) | access error | Treat as Missing, with the reason in plain words. |

**SPEC-020-R-78** In every row, the restored document's history is the same; only the saved node and the default choice differ.

### 7.7 Version changes
**SPEC-020-R-79** Each release MUST be able to recover journals written by **the previous release**, at least to the newest usable base when its records can't be replayed. The updater MUST NOT install an update while unrecovered journals exist, unless the new version declares that it can replay them `[confirm]` (ARCHITECTURE §10.3). A journal written by a **newer** version MUST NOT be replayed; Jubelle MUST offer only Decide Later, with "This work was made with a newer Jubelle. Please update to restore it."

---

## 8. Normative requirements: several documents and several copies of Jubelle

**SPEC-020-R-80** Each open document MUST have its own history, saved node, budget accounting and journal. Undo and Redo apply to the **active document** (the one whose window or tab has focus); every view of that document shares its history (SPEC-020-R-01).

**SPEC-020-R-81** A file MUST be open at most once per process: opening it again MUST switch to the existing window. If another running copy of Jubelle has the file open (detected through that copy's journal lock), Jubelle MUST say so and offer to open a read-only copy `[confirm SPEC-090]`.

**SPEC-020-R-82** Operations that involve two documents (copy in A, paste in B; applying an engraving preset to several scores) MUST create steps only in the documents that change. There is no cross-document undo.

**SPEC-020-R-83** Pruning MUST first satisfy each document's own budget (§5.7). When the global budget (SPEC-020-R-32) is exceeded, the documents least recently active MUST be pruned first, never below the 20-step minimum.

**SPEC-020-R-84** After a crash, every document that had unsaved work MUST be listed (SPEC-020-R-71), whichever process or window it was in. Documents that were clean (current node = saved node, and the file unchanged) MUST NOT be listed; their journals MUST be deleted after verifying the file's content digest (SPEC-020-R-119). `[owner]` Q-08 whether Jubelle should also reopen those clean documents.

---

## 9. Invariants, operations and errors

### 9.1 Invariants

- **SPEC-020-INV-01** The history is a tree; every node except the root has exactly one parent; node numbers are unique and never reused.
- **SPEC-020-INV-02** For every retained node, applying the steps along the path from the current node to it (inverses going up, steps going down) yields a document canonically equal (SPEC-001-R-208) to that node's state, save stamps excluded (SPEC-020-R-115) (checked in tests against an oracle, §11).
- **SPEC-020-INV-03** Clean ⇔ (saved node ≠ none ∧ saved node = current node).
- **SPEC-020-INV-04** Each node's preferred child, if any, is one of its children.
- **SPEC-020-INV-05** Accounted history size ≤ budget, or only the protected minimum of SPEC-020-R-34 remains.
- **SPEC-020-INV-06** Journal sequence numbers in the valid prefix are consecutive from the first record of the oldest retained segment (*0.3*: 1 until the first segment is deleted; SPEC-020-R-50, R-129); every `Commit` record's parent node exists in the history at that point.
- **SPEC-020-INV-09** *(added in 0.3)* At every moment, the journal holds at least one durable, verified base whose position is covered by the retained records: every record with a sequence number greater than that base's position, up to the last durable record, is in a retained segment (SPEC-020-R-128, R-129, R-133).
- **SPEC-020-INV-10** *(added in 0.3)* The dirty state reported anywhere in the program equals SPEC-020-INV-03 (SPEC-020-R-132).
- **SPEC-020-INV-07** Replaying the valid prefix from any retained durable base gives the same document and history (determinism).
- **SPEC-020-INV-08** The score file is written only by an explicit save (SPEC-010), never by the journal or recovery.

### 9.2 Operations and behaviours (summary, including errors) *(added in 0.2)*
*Gap filled: SPEC-000 §2 item 7 requires this section; 0.1 had the behaviours only inside §5–§8. This table summarises them; the requirements cited are normative.*

| Operation | Normal behaviour | Errors and their handling |
|---|---|---|
| Commit (any edit) | new node or merge; enqueue journal record (R-02, R-21, R-51) | failed transaction: no history change, no record (R-03; SPEC-001-R-179); `E-STALE` from a background producer: nothing recorded (R-11, R-121) |
| Undo / Redo / Jump | one transaction per move, one notification, one `Move` record (R-06, R-07, R-09, R-10) | `E-PRECONDITION` / `E-INVARIANT`: move rolled back, later steps marked unavailable, plain message (R-37); unavailable during a scratch operation or a large edit (R-12, R-117) |
| Prune | discard branches, then oldest main-line steps; `Prune` record (R-34, R-35) | none user-visible; note in the History panel |
| Journal write and flush | background, ≤ 50 ms write, ≤ 1 s durable (R-52) | queue full, disk full, permission lost, device removed: editing continues, persistent notice, retry, new base when writing works again (R-53, R-58) |
| Checkpoint | new base, then `Checkpoint`/`Begin` (R-55, R-56) | base write fails: as journal write failure; the old segment stays the fallback (R-55) |
| Save | sequence of R-60 with SPEC-010 | save fails: saved node unchanged (R-60 step 6); `SaveIntent` cannot be written: save continues (R-60 step 3) |
| External change, move, disappearance | saved node "none"; or path rebound (R-31); file gone and not found: saved node "none" (R-131, *0.3*) | — |
| Checkpoint retention *(0.3)* | records go on being appended during a base write; two verified bases kept; segments deleted oldest-first after a folder flush (R-128, R-129, R-133) | power loss during rotation: the older base and its records remain (INV-09) |
| Close | `Close`, release lock, delete journal (R-62) | close during save waits for it (SPEC-010-R-50) |
| Start-up scan | list interrupted sessions (R-63, R-65) | unreadable journal folder: listed as a candidate whose recovery may fail (R-65, R-74) |
| Recover | valid prefix, newest good base, replay, rebuild history, open unsaved (R-67) | damaged tail: restore to last whole record with plain note (R-72); bad base: older base (R-67 item 2); crash during recovery: marker, safer choices, no loop (R-69); newer-version journal: Decide Later only (R-79); total failure: fallbacks of R-74 |
| Second copy of Jubelle | live sessions are locked and never offered (R-42) | same file open elsewhere: notice and read-only copy (R-81) |

(Requirement numbers in this table are SPEC-020-R-xx.)

---

## 10. Performance and quality targets

Reference documents RD-1 (orchestral, 40 staves × 300 bars) and RD-2 (big band) from SPEC-001-R-189~~, which correspond to ORCH-40×300 and BB-18×200 in `BENCHMARKS-AND-TESTING.md` §2~~. *(0.4, A-XREF-1; SPEC-900 v0.2 R-16, R-18; review R8 §3.3.)* RD-1 (≈ 60 000 events) is **not** ORCH-40×300 (≈ 150 000 events), the document on which ARCHITECTURE §9.2 states its budgets; RD-2 is generated as SPEC-900's BB-18×200. Where a row below restates an ARCHITECTURE budget (R-87, R-93, R-96), the same limit also applies on ORCH-40×300, where SPEC-900 holds it (PB-008, PB-053, PB-054); the RD-1 figure does not replace it. Reference machines as in ~~ARCHITECTURE §9.2 (`[owner]`)~~ SPEC-900 §5.1. Release build. Wall clock; ~~median of 10 runs~~ *(0.6, R16 A-04)* repetitions and statistics as SPEC-900-R-51 defines (a p95 over 10 runs is in effect the slowest run); p95/p99 as stated. No limit changed.

| ID | Target | Budget |
|---|---|---|
| **SPEC-020-R-85** | Editing-thread cost added by history and journal per commit (node creation, merge check, enqueue), excluding the model commit itself | ≤ 50 µs p99 for a single-note edit; ≤ 1 ms for any commit (ARCHITECTURE §9.2 "Journal cost per transaction") |
| **SPEC-020-R-86** | Undo or redo, model part | as SPEC-001-R-193 (≤ 1 ms p99 single-note; ≤ 500 ms whole-score transposition) |
| **SPEC-020-R-87** | Undo or redo → repainted, RD-1 (and ORCH-40×300, *0.4*) | ≤ 25 ms p95 (ARCHITECTURE §9.2, B-UNDO; SPEC-900 PB-008) |
| **SPEC-020-R-88** | Jump across 1,000 single-note steps, RD-1 | ≤ 300 ms, including one repaint |
| **SPEC-020-R-89** | Record written (OS write) after commit | ≤ 50 ms p99 |
| **SPEC-020-R-90** | Record durable after commit (SSD) | ≤ 1 s p99; ≤ 300 ms when idle |
| **SPEC-020-R-91** | Sustained load: 100 single-note commits/s for 60 s on RD-2 | queue never exceeds 1 MB; I/O thread ≤ 10% of one core; 0 editing-thread stalls > 1 ms attributable to the journal |
| **SPEC-020-R-92** | Size of a single-note `Commit` record | ≤ 512 bytes |
| **SPEC-020-R-93** | Base snapshot for RD-1 (and ORCH-40×300, *0.4*) written (background) | ≤ 400 ms (same as a background save, ARCHITECTURE §9.2; SPEC-900 PB-053) |
| **SPEC-020-R-94** | History memory, 1,000 typical single-element steps on RD-1 | ≤ 8 MB (within the ARCHITECTURE §8.7 total of 120 MB) |
| **SPEC-020-R-95** | Start-up scan with no candidates; with 10 candidates | ≤ 20 ms; ≤ 100 ms |
| **SPEC-020-R-96** | Recovery of RD-1 (and ORCH-40×300, *0.4*) + 5,000 journalled edits → document open, first page visible | ≤ 3 s (ARCHITECTURE §9.2, B-RECOVER; SPEC-900 PB-054) |
| **SPEC-020-R-97** | History rebuild from 10,000 retained steps | ≤ 500 ms |
| **SPEC-020-R-98** | Work lost: process crash or kill / OS crash or power loss | 0 commits older than 50 ms / 0 commits older than 1 s (BENCHMARKS-AND-TESTING §3.6) |
| **SPEC-020-R-126** *(0.2)* | Applying, undoing or redoing one step of 100,000 primitives (ARCH-R-58 item 4), editing thread | ≤ 100 ms `[confirm]` after the first measurement; above it, the "working…" state of SPEC-020-R-117 is shown |

**SPEC-020-R-99** These targets MUST be in the automated benchmark suite (B-UNDO, B-SAVE-2, B-RECOVER, new B-JOURNAL-LOAD for R-91 and new B-UNDO-LARGE for R-126), gated as ARCH-R-44 and BENCHMARKS-AND-TESTING §3.7 require.

---

## 11. Test obligations

**SPEC-020-R-100** **History oracle.** Tests MUST include a reference implementation of the history that stores a full canonical serialisation for every node (simple and obviously correct, slow). Every property test below MUST compare the real history with the oracle after every action.

**SPEC-020-R-101** **10,000-step random sequences** (property-based, Claessen and Hughes, with shrinking): generators produce random editing commands (from SPEC-001-R-201's command set and SPEC-021's commands), undo, redo, jumps to random retained nodes (including branches), merging sessions (typing, drags, faders, opened and ended at random), saves (successful and failed), Save As, checkpoints, budget changes that force pruning, and simulated crashes. Each sequence has **10,000 actions**; ≥ 100 sequences per CI run and ≥ 10,000 nightly `[confirm]` (CI budget, FB V). After every action:
1. the document equals the oracle's state for the current node, byte-identically when serialised (SPEC-020-INV-02);
2. the dirty flag equals the oracle's (SPEC-020-INV-03);
3. the full validator passes (SPEC-001-R-181);
4. invariants SPEC-020-INV-01 to INV-05 hold.

**SPEC-020-R-102** **Undo exactness.** For random documents (RD-1 to RD-4 and generated ones) and random sequences: undoing every step returns the initial document byte-identically (except the ID allocator counter, SPEC-020-R-08); redoing every step returns the final document; undo then redo of each single step is the identity; a jump to node X and back is the identity. Every command kind of SPEC-021 MUST appear in these tests; a command kind not covered fails the coverage check.

**SPEC-020-R-103** **Merge rules.** Golden tests: typing "Allegro moderato" in one text box is one step named for the edit; leaving the box and typing again makes a second step; a save in the middle splits the step; undo then typing creates a new node; typing and deleting back to the original removes the node and restores the clean state (SPEC-020-R-25); a fader drag is one step; scripts never merge; the 30 s pause splits a session.

**SPEC-020-R-104** **Journal cut at every record.** For a set of recorded journals (at least: 1,000 random commits on RD-2; one with merges, branches, pruning, saves and two checkpoints; one with records larger than 1 MB), truncate the journal at **every record boundary** and at **every byte** inside the first and last 50 records and inside every `Begin`, `Checkpoint` and `Saved` record; recovery MUST yield exactly the oracle's document and history for the last whole record before the cut.

**SPEC-020-R-105** **Random damage.** At least 100,000 trials per release: flip random bits; overwrite random byte ranges with random bytes, zeros or 0xFF; duplicate, drop or reorder records; append garbage; truncate or corrupt a base file; delete a segment. For every trial recovery MUST: never crash or hang (bounded time ≤ 2 × the B-RECOVER budget); never return a state that is not the oracle's state for some prefix of the original sequence; return exactly the longest valid prefix's state when only bytes after it were damaged; and fall back to an older base when the newest base is damaged (SPEC-020-R-67 item 2).

**SPEC-020-R-106** **Fault injection** (BENCHMARKS-AND-TESTING §3.6): kill the process at random points (≥ 10,000 trials per release) during commits, journal appends, flushes, checkpoints, saves (between every step of SPEC-020-R-60), recovery itself, and adoption; simulate power loss by discarding unflushed writes (a file-system shim that keeps only flushed data, reordering unflushed writes, after Pillai et al.). Pass criteria: SPEC-020-R-98's loss bounds; the score file is always the old or new complete version; a crash during recovery leads to SPEC-020-R-69's behaviour, never a loop.

**SPEC-020-R-107** **I/O failures:** disk full, read-only application-data folder, lost permissions, a write that hangs for 30 s, a flush that fails. Editing latency MUST stay within SPEC-020-R-85; the notice of SPEC-020-R-53 MUST appear; after the fault clears, a new base is written and a later crash recovers all work since.

**SPEC-020-R-108** **Original file scenarios** (§7.6): unchanged; changed by another program; moved within the Projects library; renamed; deleted; on a disconnected drive; unreadable; never saved; a save interrupted after `SaveIntent` (both outcomes). Each MUST produce the specified listing, default choice and saved node, and MUST leave the score file and Backups untouched until the user chooses.

**SPEC-020-R-109** **Multi-document:** three documents open with unsaved work in each, plus one clean; crash; all three listed, the clean one not; histories independent and exact. Two running copies of Jubelle: a live session is never offered for recovery; opening the same file in the second copy gives SPEC-020-R-81's behaviour; one copy crashing lets the other's next start (or the same app's restart) recover it.

**SPEC-020-R-110** **Version compatibility:** journals from the previous release (kept in the test corpus, one per release) are recovered by the current build; a newer-version journal is refused as SPEC-020-R-79 says.

**SPEC-020-R-111** **Fuzzing** of the journal reader (BENCHMARKS-AND-TESTING §3.5) for 24 h before each release; every crash found becomes a corpus item.

**SPEC-020-R-112** **Plain language:** every recovery, journal and undo-failure message is checked by a string test against a list of forbidden terms (journal, checksum, CRC, checkpoint, transaction, segment, snapshot, record, node, ID, hash) and reviewed by the owner at the M12 hands-on check (ROADMAP: "kill the app, and see the work recovered"). *(0.4, A-XREF-1; SPEC-901 review R7 F-07.)* The test uses **SPEC-901's shared forbidden-term list**: these terms are entered there with the scope "recovery, journal and undo-failure messages" given by this requirement, matched as whole words regardless of case, with SPEC-901's reviewed allowlist of musical and interface uses (for example "Record" for tempo recording). The list of terms and its scope are unchanged.

**SPEC-020-R-113** **Accounting accuracy:** measured memory of history versus accounted size within ±25% on RD-1 and RD-2 for typical and bulk steps (SPEC-020-R-33).

**SPEC-020-R-114** **Traceability:** every requirement and invariant here MUST be linked to at least one test ID in the implementation repository's test register (as SPEC-001-R-207).

**SPEC-020-R-127** *(added in 0.2)* **Further tests**, for requirements that 0.1 left without a named test and for the 0.2 additions:
1. **Undo in other states** (R-11, R-12, R-13): undo and redo during playback, in note-input mode and while a background job runs (a stale background result is rejected and leaves the history intact); undo unavailable during a live drag; Escape cancels it with no step; an undo of a change in another part shows the note and does not switch views.
2. **Names** (R-14 to R-16, R-18): every command kind produces a non-empty name key that resolves in every shipped interface language; diagnostics output for a history containing typed text, titles and lyrics contains none of that text and no IDs.
3. **History panel** (R-36, if adopted): entries, current and Saved markers, branch entries and jumps match the oracle.
4. **Undo failure** (R-37): with an injected fault in a primitive's inverse, the document stays in its last valid state, later steps become unavailable, the message is shown, and debug builds assert.
5. **Journal placement and privacy** (R-40, R-43): the journal folder is in local application data with user-only permissions on both platforms; no crash report or Report a Bug package contains journal bytes unless the score option is ticked.
6. **Close** (R-62): after Save and after Don't Save the journal folder is gone (or kept per Q-07); a crash after `Close` offers nothing.
7. **Empty journals** (R-65): a folder with no records is removed silently; a folder with records but no valid `Begin` becomes a candidate whose recovery fails gracefully (R-74).
8. **Cross-document edits** (R-82): copy in A and paste in B creates a step only in B; undo in A does not touch B.
9. **Save stamps** (R-115): a save creates no step, does not change dirty state, and is not reverted by undo; Save As's new UUID survives undo; a crash after a save recovers the stamps exactly; history equality ignores them and nothing else.
10. **Plug-in state at save** (R-116): with a fake plug-in host, a state pulled at save becomes one undoable step (or merges into an open plug-in session) before the save snapshot; a late state is not in that save.
11. **Large edits** (R-117, R-118, R-126): editing and Undo are unavailable during the computation and available after; Cancel creates no step; a single step larger than the budget is kept and older steps are pruned; an import into a new document has an empty history and a first base equal to the import.
12. **Fingerprints** (R-119): a file re-saved with byte-different but content-identical packaging is "Unchanged"; a content change is "Changed by another program"; a file whose manifest is unreadable is "Unreadable".
13. **Assets and rebasing in records** (R-120, R-121): recovery of a session that added an image and a plug-in state after the last base, with the saved file deleted, restores both; a rebased background transaction recovers with the inverse data and IDs actually applied.
14. **Save sequence** (R-60, R-122): with a recording fake of SPEC-010 (matching SPEC-010's test T-36), every save, failed save, Save As, Save a Copy and export produces exactly the notifications and records of R-60 and R-122 in order; a journal that cannot write does not block the save.
15. **Offline and safe mode** (R-123): recovery succeeds with the network disabled, with no licence, and in safe mode.
16. **On-open prompt and Decide Later** (R-124, R-125): opening a file with an interrupted session shows the prompt; Open Saved Version keeps the journal; a Decide Later candidate is offered at the next start and listed under File › Recover › Unsaved work… until decided; nothing deletes it automatically.

**SPEC-020-R-135** *(added in 0.3; review R4)* **Tests for the 0.3 additions:**
1. **Base position** (R-128): fault injection (R-106) and the cut tests (R-104) MUST include sessions where edits, undos and jumps happen **while** a periodic checkpoint base is written and **while** a background save runs (so that rotation on save starts from a base older than the last records); recovery MUST give the oracle's state for the last whole record, and the record-write latency during a base write MUST meet SPEC-020-R-89.
2. **Retention** (R-129, INV-09): after random sequences with pruning of branches and of main-line steps, the retained segments form one unbroken sequence run; two verified bases are present after the second checkpoint; damaging the newest base makes recovery fall back to the older one with no lost record (R-105's base-damage trials).
3. **History structure** (R-130): a sequence in which a `Move` record lies in a segment that is later deleted, while the node whose preferred child it set is still retained, recovers the same preferred child as the oracle.
4. **Copied bases** (R-45): opening a file that needs a repair (D2) or a migration from an older format version produces a serialised base, not a copy; a crash right after opening recovers the repaired or migrated document exactly.
5. **File disappeared** (R-131): delete the score file of a clean open document from outside Jubelle; after SPEC-010's notice the document is dirty, closing asks Save / Don't Save / Cancel, and a crash then offers recovery.
6. **Dirty ownership** (R-132, INV-10): with a recording fake of SPEC-010, undo back to the saved node and redo past it during and after a background save; the window title, close prompt and library indicator follow `isDirty` exactly, and `onDirtyChanged` fires once per change.
7. **Folder flushes** (R-133): the power-loss shim of R-106 that drops unflushed directory operations, including file creations, renames and deletions, never leaves the journal without a usable base and its following records (INV-09).
8. **Non-undoable commits** (R-134): a session that contains `AllocateIds`-only commits and an undo failure recovers with the same allocator counter and the same unavailable steps as the oracle.

### 11.1 Coverage of the requirements by tests *(added in 0.2)*
| Requirements | Tests |
|---|---|
| R-01 to R-10, R-19, R-20, R-26 to R-30, R-32, R-34 | R-100, R-101, R-102 |
| R-11 to R-18, R-36, R-37 | R-127 items 1–4; R-103 for R-17, R-18 |
| R-21 to R-25 | R-103, R-101 |
| R-31 | R-108, SPEC-010 T-35 |
| R-33, R-35 | R-113, R-101 |
| R-38, R-39 | R-102 (every command kind), R-127 items 9–10 |
| R-40 to R-43 | R-127 item 5, R-109 |
| R-44 to R-50, R-55 to R-59, R-119 to R-121 | R-104, R-105, R-111, R-127 items 12–13 |
| R-51 to R-54 | R-106, R-107, B-SAVE-2, B-JOURNAL-LOAD |
| R-60, R-61, R-122 | R-106, R-108, R-127 item 14 |
| R-62, R-65 | R-127 items 6–7 |
| R-63, R-64, R-66 to R-78, R-123 to R-125 | R-104 to R-106, R-108, R-112, R-127 items 15–16 |
| R-79 | R-110 |
| R-80 to R-84 | R-109, R-127 item 8 |
| R-85 to R-99, R-126 | the benchmarks of R-99 |
| R-115 to R-118 | R-127 items 9–11 |
| INV-01 to INV-08 | R-101 (INV-01 to INV-05), R-104 to R-106 (INV-06 to INV-08) |
| R-128 to R-135, INV-09, INV-10 *(0.3)* | R-135 items 1–8, with R-104 to R-106 |

---

## 12. Interfaces assumed from specifications written in parallel

| # | Interface | From | Status |
|---|---|---|---|
| I-1 | `serialise(snapshot) → bytes, SHA-256` and `load(bytes) → document` in the native encoding, usable for base snapshots; deterministic (ARCH-R-53) | SPEC-010 | **Agreed** in SPEC-010 v0.2: `serialize(snapshot, role)` returns the package bytes, the content digest and the whole-file SHA-256; `load` accepts `role: "checkpoint"` (SPEC-010-R-72) |
| I-2 | An encoder/decoder for object subtrees (for `Create`/`Delete`/`ReplaceItems` payloads) in the same encoding | SPEC-010 | **Agreed**: `encodeSubtree`/`decodeSubtree` (SPEC-010-R-30); asset and blob bytes carried by the journal (SPEC-020-R-120) |
| I-3 | Save steps with a hook between "temporary file written and hashed" and "atomic replace"; success/failure report with the final digests | SPEC-010 | **Agreed**: `onSaveSnapshot`, `beforeReplace` (step 8a), `onSaved`, `onSaveFailed` (SPEC-010-R-41, R-72); the 2 s wait for `SaveIntent` `[confirm]` (C-17) |
| I-4 | No separate timed autosave of the score file; Backups rotation on save; Save As / Save a Copy semantics; whether Save As renews the document UUID | SPEC-010 | **Agreed**: SPEC-010-R-70 (no second autosave), R-47 (Save As / Save a Copy), R-27 and SPEC-001-R-217 (new UUID); backup order per SPEC-010-R-41 (C-15 below) |
| I-5 | External-change detection of an open score file | SPEC-010 | **Agreed**: SPEC-010-R-55, R-56, `onExternalChange`, `onPathChanged` |
| I-6 | Each command supplies: a name (message key + parameters, content-marked), selection before/after, origin, and optionally a merge key and an editing-session token; each user action is one transaction | SPEC-021 | **Answered** *(0.4)* by SPEC-021 v0.3 §5.8 and §21.1 (R-013, R-015, R-199; C-21-01) |
| I-7 | Text, lyric and chord-symbol entry sessions and their end conditions; drags commit once on release | SPEC-021 | **Answered** *(0.4)* by SPEC-021 v0.3 §5.8 and §21.1; the Properties-field merging it asked for is the new R-23 row |
| I-8 | Detecting plug-in state changes and pushing restored state to a plug-in | SPEC-07x | `[confirm]` |
| I-9 | One document per file per process; read-only opening; the active-document notion | SPEC-090 | `[confirm]` (SPEC-010-R-57 states the same rule) |
| I-10 *(0.2)* | `onClosed(document, choice)`; `recoveryCandidates()` and `recover(sessionId, choice)` keyed by this spec's session ID | SPEC-010 | **Agreed** (SPEC-010-R-72), except the `savedFileSha256` field (C-11) |
| I-11 *(0.3)* | `isDirty(document)` and `onDirtyChanged(document, dirty)`, provided **by this spec** (SPEC-020-R-132); SPEC-010's save pipeline, the close prompt and the library indicator use them | SPEC-020 → SPEC-010, SPEC-090, SPEC-095 | `[confirm]` **SPEC-010 should change** (R-41 step 12, R-49; C-16, review R4 M6) |
| I-5 amendment *(0.3)* | a notification when an open document's file disappeared and was not found again (SPEC-020-R-131) | SPEC-010 | `[confirm]` **SPEC-010 should change** (R-56; review R4 M5) |

### 12.1 Check against SPEC-010 v0.2 and SPEC-001 v0.2 *(added in 0.2)*
SPEC-010 v0.2 records five disagreements with this spec's 0.1 (its C-15 to C-19, SPEC-010 §10.1 and §11). Their resolution here, and further points found in this check:

| Here | SPEC-010 | Point | Resolution |
|---|---|---|---|
| C-11 | C-15 | which fingerprint identifies the saved file | **Changed here**: the content digest (SPEC-020-R-119; R-41, R-46, R-60, R-64, R-67, R-77, R-84 updated). `[confirm]` **SPEC-010 should change**: `recoveryCandidates()` returns `savedFileSha256` (SPEC-010-R-72); it should return the content digest, and SPEC-010-R-72's `fileSha256(path)` row should say it is used only to verify byte copies. |
| C-12 | C-16 | save stamps changed outside undo vs SPEC-020-R-38 | **Changed here**: save stamps are exempt (SPEC-020-R-115), journaled in `Saved`/`PathChange`. `[confirm]` jointly with SPEC-001 review R1 finding m13 (SPEC-001 v0.2 still lists these fields as ordinary document data, SPEC-001-R-007, R-008; if m13 moves them to file-level metadata, R-115 becomes unnecessary). |
| C-13 | C-17 | recovery keyed by session ID | Agreement: SPEC-010 v0.2 follows this spec (SPEC-010-R-57, R-72). No change. |
| C-14 | C-18 | recovery prompt wording and choices | This spec owns them (SPEC-020-R-71 to R-74, R-124, R-125). `[confirm]` **SPEC-010 should change**: SPEC-010-R-73 items 1 and 2 still show "[Open restored copy] [Compare] [Discard]" and "[Open with the changes] [Open the saved version]"; they should refer to SPEC-020-R-71 and R-124. ARCH-R-19 should be aligned by the coordinator. The menu entry "File › Recover › Unsaved work…" (SPEC-010-R-73 item 5) is adopted here (R-125, Q-07). |
| C-15 | C-19 | order of backup and `SaveIntent` | **Changed here**: SPEC-020-R-60 now follows SPEC-010-R-41 (backup before the temporary file; `SaveIntent` after verification; rotation after success). Resolved. |
| C-16 | — | dirty test | **Disagreement, new in 0.2.** SPEC-010-R-41 step 12 "mark revision *r* clean" and SPEC-010-R-49 "clean … only if the current revision is still *r*" use revision numbers. Undo is itself a new revision (SPEC-001-R-172), so that test would leave a document dirty after the user undoes back to the saved state, contradicting SPEC-020-R-26 and R-28. `[confirm]` **SPEC-010 should change**: clean/dirty is decided only by SPEC-020-R-26 (saved node = current node); SPEC-010 reports the save and SPEC-020 sets the saved node. |
| C-17 | (C-23) | `SaveIntent` wait and the save continuing without it | Accepted (R-60 step 3); the 2 s value stays `[confirm]`. |
| C-18 | C-21 | plug-in state pulled at save | **Proposed here** (SPEC-020-R-116): an ordinary undoable commit before the snapshot. `[confirm]` with SPEC-07x and SPEC-010-R-52. |
| C-19 | R-72 last row | asset and blob bytes in records | Agreement (SPEC-020-R-120). |

*Added in 0.3 by review R4 (details in `reviews/SPEC-020-review-R4.md`), each to be settled on the SPEC-010 side:*

| Here | SPEC-010 | Point | Resolution |
|---|---|---|---|
| C-20 | R-56 | a file that disappears while open does not change the saved node | **Changed here** (SPEC-020-R-131). `[confirm]` **SPEC-010 should change**: call `onExternalChange` (or a new `onFileMissing`) when the file is not found again. |
| C-21 | R-41 step 12, R-49 | dirty test by revision (C-16) | **Changed here**: SPEC-020-R-132 and interface I-11. `[confirm]` **SPEC-010 should change** to use `isDirty`. |
| C-22 | R-14, R-57, R-72 (`fileSha256` row, `recoveryCandidates`), R-73 item 2 | SPEC-010 still describes recovery matching by a "saved-file hash" or "base digest" and says the content digest is used for "the journal's base-file check" | `[confirm]` **SPEC-010 should change** to the split of SPEC-020-R-119: content digest for matching files, whole-file SHA-256 only for byte copies and base files (extends C-11). |

**SPEC-001 v0.2:** every SPEC-001 requirement this spec cites exists in v0.2 with the same number and meaning (R1 added requirements but renumbered none). 0.2 adds citations of SPEC-001-R-208 (canonical equality: R-08, INV-02), R-216 (IDs and counter verbatim in bases: R-44), R-217 (new UUID: R-29, R-64, R-115) and the amended R-175 (rebasing: R-121). No disagreement with SPEC-001 except C-12 (m13), which SPEC-001 itself leaves open.

---

## 13. Open questions

**For the owner `[owner]`:**
- **Q-01** Should Undo history survive **closing and reopening** a score (inventory NOT-057, OD-28; SPEC-001 Q-01; ARCHITECTURE Q7)? Proposal: an option, off by default. When on, the history is kept in Jubelle's private folder on this computer (never inside the score file, so undone material is never shared), and used only if the file is reopened unchanged.
- **Q-02** After you undo some steps and then make a new change, should the undone steps stay available in the History panel (proposed), or be thrown away as in most programs? Undo/Redo keys behave the same either way.
- **Q-03** Typing: is **one undo step per text box** (and per lyric syllable, per chord symbol) right for you? Or would you prefer one step per word?
- **Q-04** Do you want a **History panel** (a list of your steps that you can click to go back to)? It is not in your written requirements; it is a common professional feature.
- **Q-05** Is a memory limit of **256 MB per score** for Undo history acceptable (in practice many thousands of steps)? Do you want any fixed step limit? (Proposed: no.)
- **Q-06** Should Jubelle ever **save into your score file automatically** (e.g. every 10 minutes)? Proposed: no; the safety copy protects your work without changing the saved score behind your back.
- **Q-07** When you close a score and choose **Don't Save**, should Jubelle keep those discarded changes for a few days (e.g. 7) so you can get them back from File › Recover › Unsaved work…? Proposed: yes, 7 days, can be turned off. (It uses some disk space and keeps material you chose to discard.)
- **Q-08** After a crash, should Jubelle also **reopen the scores that had no unsaved changes**, so you are back where you were?
- **Q-09** When Undo changes something you can't see in the current view (another part, a mixer setting), is a short note enough, or should Jubelle switch to where the change is?
- **Q-10** FIL-025 (version history of a score) is not covered here. If you want it, it could be built on the same safety-copy mechanism (named versions kept beside the project). Do you want it?
- **Q-11** *(0.2)* If you choose **Decide Later** for unsaved work after a crash, how long should Jubelle keep it? Proposed: until you decide, with a reminder at each start (SPEC-020-R-125). Alternative: delete after a period (e.g. 30 days) with a warning first.

**To confirm `[confirm]`:**
- **C-01** Numbering: this file is SPEC-020 and replaces the roadmap's SPEC-022. `ARCHITECTURE.md` §5.2 still calls the editing operations library "SPEC-021" (consistent with the new numbering) but its §5.3 and the roadmap M03 still list "SPEC-022 autosave, journal and recovery"; the coordinator should update them.
- **C-02** Interfaces I-1 to I-9 (§12).
- **C-03** Checkpoint defaults (500 records or 5 minutes) and flush deadline (1 s) inherited from ARCH-R-17/18.
- **C-04** Global history budget (1 GB or 25% of memory) and the protected minimum of 20 steps.
- **C-05** The 30 s session timeout and the 1 s nudge-merge window.
- **C-06** The updater rule of SPEC-020-R-79 (ARCHITECTURE §10.3).
- **C-07** The `Digest` records (SPEC-020-R-59) cost one canonical serialisation per digest on a background thread; confirm the frequency (proposed: at most once a minute when idle) once SPEC-010's serialiser is benchmarked.
- **C-08** SPEC-001 is under review; this spec cites SPEC-001-R-152, R-156, R-158, R-166, R-168 to R-176, R-179 to R-186, R-189, R-193, R-201, R-207, and P1. If R1 renumbers them, this spec must be updated. *(0.2: checked against SPEC-001 v0.2; nothing was renumbered; new citations listed in §12.1. Closed.)*
- **C-09** The ±25% accounting accuracy (SPEC-020-R-33) may be hard to reach with structural sharing; the reviewer should check feasibility.
- **C-10** Inventory: NOT-028 is "Inherited? [confirm]" for current Jubelle; this spec makes undo and redo a Jubelle Next requirement regardless.

*Added in 0.2 (details in §12.1):*
- **C-11** Fingerprint: this spec now uses SPEC-010's content digest (SPEC-020-R-119); SPEC-010-R-72's `recoveryCandidates()` field should follow (SPEC-010 C-15).
- **C-12** Save stamps outside the history (SPEC-020-R-115), to be decided jointly with SPEC-001 review finding m13 (SPEC-010 C-16). *(0.4: resolved; SPEC-001 v0.3 R-007 and R-171 adopt this requirement's option, consistent with SPEC-010-R-25.)*
- **C-13** Recovery keyed by session ID: agreed with SPEC-010 v0.2 (SPEC-010 C-17); for the reviewer to confirm.
- **C-14** Recovery prompts: SPEC-010-R-73 items 1–2 and ARCH-R-19 should be aligned with SPEC-020-R-71 and R-124 (SPEC-010 C-18).
- **C-15** Save order: SPEC-020-R-60 now follows SPEC-010-R-41 (SPEC-010 C-19); resolved, for the reviewer to confirm.
- **C-16** Clean/dirty test: SPEC-010-R-41 step 12 and R-49 decide "clean" by revision number, which disagrees with SPEC-020-R-26/R-28 after undo back to the saved state; SPEC-010 should defer to SPEC-020-R-26.
- **C-17** The 2 s wait for `SaveIntent` (SPEC-010-R-41 step 8a) and the save continuing without it.
- **C-18** Plug-in state pulled at save as an undoable commit (SPEC-020-R-116), with SPEC-07x (SPEC-010 C-21).
- **C-19** The "working…" state and the 100 ms apply budget for large steps (SPEC-020-R-117, R-126), answering ARCH-R-58's two `[confirm]` items for this spec; to confirm after measurement.

*Added in 0.3 (review R4):*
- **C-20** A file that disappears while open makes the document dirty (SPEC-020-R-131); SPEC-010-R-56 should notify this spec.
- **C-21** This spec owns the dirty test and provides `isDirty` / `onDirtyChanged` (SPEC-020-R-132, I-11); SPEC-010-R-41 step 12 and R-49 should use them (replaces the open part of C-16).
- **C-22** SPEC-010's remaining "saved-file hash" wording (R-14, R-57, R-72, R-73 item 2) should follow SPEC-020-R-119.
- **C-23** The review's Minor findings m1 to m29 are open (see `reviews/SPEC-020-review-R4.md`); among them, two points for the owner: whether NOT-057's "optionally kept after saving" means across a save (this spec keeps history across a save always, SPEC-020-R-28) or across closing and reopening (Q-01); and whether the Recover Unsaved Work window comes before the crash-report offer (COM-030) when both are due at the same start.

*Added in 0.4 (A-XREF-1):*
- **C-24** The new "Matches an earlier save" row of R-77 (the behaviour is review R3's proposal): its wording, whether the user should be told more than the candidate's mark (SPEC-094), and the fallback added here when that earlier node has been pruned (saved node "none", as for a changed file).
- **C-25** R-133's Windows rename durability follows SPEC-010-R-117 and its test T-47 (SPEC-010 C-25).

*Added in 0.5 (A-XREF-2):*
- **C-26** Step data item 4 now cites SPEC-023-R-129 (answering SPEC-023 C-17 and the serial-form half of C-07). The compaction of large list selections (SPEC-023-R-130) stays `[confirm]` in SPEC-023 (C-07); the 1 024-ID threshold and its effect on the step-size accounting (SPEC-020-R-33) are to be checked against the undo memory budget when measured.

---

## 14. Change log

| Version | Date | Author | Change |
|---|---|---|---|
| 0.1 | 1 Dec 2026 | fresh specification agent (session prompt `2026-12-01-A-SPEC-021-undo-journal-recovery`) | First draft. Renumbered from SPEC-021 to SPEC-020 on the coordinator's instruction during the session; covers the roadmap's SPEC-020 and SPEC-022. |
| 0.2 | 4 Dec 2026 | fresh specification agent (session prompt `2026-12-04-A-SPEC-020b-completeness`), completeness check | **Checked:** (1) every topic of the original commission (history model, step names and merging, saved state, limits, redo branches, journal, recovery, several documents, the named tests: journal cut at every record and at random bytes, 10,000-step random sequences, undo exactness) is covered by numbered requirements; (2) no section is empty, truncated or ends mid-sentence; (3) requirement numbers R-01 to R-114 were unique and sequential; (4) every cross-reference to SPEC-001, ARCHITECTURE, BENCHMARKS-AND-TESTING and the inventory resolves; (5) every SPEC-001 citation against v0.2; (6) the interface with SPEC-010 v0.2 (§5.2.5, §5.3.3–§5.3.6, §5.5, §5.7, §5.8, §10.1, §11). **Fixed:** internal references to the open questions (§11 → §13), the record types (§6.4 → §6.2) and the oracle (§10 → §11); SPEC-001 v0.2 citations added (R-208, R-216, R-217, R-175); `[confirm]` markers now answered by SPEC-010 v0.2 replaced by references (R-29, R-31, R-49, R-61; §12 I-1 to I-5). **Changed to resolve SPEC-010's C-15, C-16, C-19:** content digest as the file fingerprint (R-41, R-46, R-60, R-64, R-67, R-77, R-84); `Saved`/`SaveIntent`/`PathChange` record contents; R-60 rewritten to SPEC-010-R-41's order. **Added:** §1.3 inventory coverage by section; R-115 save stamps; R-116 plug-in state at save; §5.11 large edits (R-117, R-118); R-119 fingerprints; R-120 asset and blob bytes in records; R-121 records as applied after rebasing; R-122 Save a Copy and exports; `ExternalChange` record type; R-123 recovery offline, without licence, in safe mode; R-124 the on-open recovery prompt; R-125 Decide Later; §9.2 operations and errors summary (SPEC-000 §2 item 7); R-126 large-step target; R-127 further tests and §11.1 coverage table; §12 I-10 and §12.1; Q-11; C-11 to C-19. New requirements are numbered from R-115 and placed in their sections, marked "added in 0.2", so that 0.1's numbers stay stable. Status stays **Draft**. |
| 0.3 | 4 Dec 2026 | reviewer R4 (fresh agent, session prompt `2026-12-04-R4-review-SPEC-020`) | **Review applied** (`reviews/SPEC-020-review-R4.md`). **Blocker B1** (replay from a base was tied to file layout, so rotation on save lost or failed to apply the edits made during a background save; a deleted middle segment broke the sequence): new R-128 (base position; replay by sequence number across segments), R-129 (retention, oldest-first segment deletion); R-50, R-55, R-67 item 3 and INV-06 amended. **Major findings applied:** M1 (records no longer wait for a base write; R-55 sentence struck, R-128); M2 (two verified bases kept; R-57 sentence struck, R-129); M3 (complete history structure in every `Begin`, R-130; R-46 `Begin` row and R-67 item 4 amended); M4 (copied bases only from D0, current-format, unrepaired, unmigrated files; R-45 amended); M5 (file disappeared while open → dirty, R-131); M6 (this spec owns the dirty test, `isDirty`/`onDirtyChanged`, R-132, I-11); M7 (folder flushes and deletion order for power loss, R-133); M8 (non-undoable commits and undo-failure markings journaled, R-134; R-46 `Commit` row amended). Tests R-135; INV-09, INV-10; §9.2, §11.1, §12, §12.1 (C-20 to C-22) and §13 (C-20 to C-23) updated. **Open:** M9 (SPEC-010's interface text still says "saved-file hash"; the fix belongs to SPEC-010, recorded as C-22) and every Minor finding. No requirement was renumbered; struck text is kept visible with its replacement named. No Blocker remains: status set to **Reviewed (agent)**. |
| 0.4 | 5 Dec 2026 | Consistency revision, session A-XREF-1 (fresh agent) | Changes requested of this spec by other reviews, nothing else: §1.2 no longer names SPEC-011 (D-009; SPEC-010 review R3 §4). R-23: new row, one step per Properties-field editing session (SPEC-021 review R5 M9); §12 I-6 and I-7 marked answered by SPEC-021 v0.3 §5.8 and §21.1. R-59: digests computed by a background job, only appended by the journal I/O thread (SPEC-002 review R6 m9; old text struck). R-62 cites SPEC-010-R-117 and the cancelled close (R3 §4; SPEC-002-R-178). R-77: new row for a file matching an earlier save (R3 §4), wording `[confirm]` C-24. R-133: Windows durability does not rely on write-through alone; follows SPEC-010-R-117 / T-47 (`[confirm]` C-25). §10 preamble: "RD-1/RD-2 correspond to ORCH-40×300/BB-18×200" struck; RD-1 is not ORCH-40×300; R-87, R-93, R-96 also name ORCH-40×300 (SPEC-900 PB-008, PB-053, PB-054); reference machines → SPEC-900 §5.1 (SPEC-900 review R8 §3.3 item 2). R-112 cites SPEC-901's shared forbidden-term list, terms and scope unchanged (SPEC-901 review R7 F-07). C-12 resolved (SPEC-001 v0.3). No targets loosened; numbering unchanged. Status stays **Reviewed (agent)**: all changes are confined to the cross-reference items assigned to A-XREF-1. |
| 0.5 | 6 Dec 2026 | Consistency revision, session A-XREF-2 (fresh agent) | One change requested by review R9 of SPEC-023 (§3, m16; SPEC-023 C-07, C-17), nothing else: R-04 item 4 stores the selection before and after in SPEC-023-R-129's serial form (old SPEC-001-R-166 wording struck), with SPEC-023-R-130's compaction of lists over 1 024 IDs (SHOULD, `[confirm]` in SPEC-023), the decode-failure rule and the no-content rule of SPEC-023-R-131 cited. New `[confirm]` C-26. No targets changed; numbering unchanged. Status stays **Reviewed (agent)**: the changes are confined to the cross-reference items assigned to A-XREF-2. |
| 0.6 | 9 Dec 2026 | Combined re-review R16 (fresh agent; OD-904; `reviews/CONSISTENCY-review-R16.md`) | Part A correction only: §10's preamble takes its repetitions and statistics from SPEC-900-R-51, as ARCHITECTURE §9.2 and SPEC-010 §8 already do (old "median of 10 runs" struck; R16 A-04). No limit changed; numbering unchanged. Status stays **Reviewed (agent)**. |
| 0.7 | 12 Dec 2026 | Consistency revision, session A-XREF-3 (fresh agent; OD-912) | Follow-up from review R25 of SPEC-001 v0.5 (m3), nothing else: R-115: the last-resolved font records (SPEC-001-R-219) are save stamps, carried by `Saved` and `PathChange` records and set by replay without fonts; R-115's stale `[confirm]` C-12 struck (resolved in 0.4). Consistency with SPEC-001 v0.5 (OD-912); confined to cross-reference items, status unchanged. |
