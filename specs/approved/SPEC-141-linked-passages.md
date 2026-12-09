# SPEC-141: Linked passages

| Field | Value |
|---|---|
| ID | SPEC-141 |
| Title | Linked passages |
| Status | **Reviewed (agent)** |
| Version | 0.4 |
| Date | 5 Dec 2026 (0.3: 6 Dec 2026; 0.4: 9 Dec 2026) |
| Authoring session | `sessions/2026-12-01-A-SPEC-141-linked-passages.prompt.md` (prompt of 1 Dec, first used 5 Dec 2026, session 2, with the coordinator's launch note), fresh specification agent |
| Reviewers | R10 (fresh agent, 5 Dec 2026): `reviews/SPEC-141-review-R10.md` |
| Inventory items covered | **Primary:** NOT-030, ARR-059, ARR-060, ARR-061, ARR-062, ARR-063, ARR-064, ARR-065, ARR-066, ARR-067. **Shared:** BUG-035 (no technical text, through ARR-066); ENG-055 (linked-passage markers take no part in magnetic layout: the rule stated here, the layout engine is SPEC-03x); NOT-028 (cut, copy and paste of linked music: the link rules only; the paste semantics stay in SPEC-021 §10). **Interfaces only:** ENG-013 (parts: what a linked passage looks like and does in a part). |
| Depends on | SPEC-001 v0.2 (Reviewed (agent)) *(0.4, R16 A-09: now v0.4, Approved (owner), OD-901, which includes this specification's model requests of §20.2)*: §5.15.1, §6, §7, §8; SPEC-021 v0.3 (Reviewed (agent)): §5.2, §10.6, §11, §19 (the editing side, which this specification builds on); SPEC-023 v0.1 (**Draft**): R-31, R-112, R-127, `[confirm]` *(0.3, A-XREF-2: now SPEC-023 v0.3, Reviewed (agent); also R-08, R-165, Table 5 C24, `S-ONE-FLOW`)*; SPEC-020 v0.3 (Reviewed (agent)): R-15 to R-17 (step labels); SPEC-010 v0.3 (Reviewed (agent)): flow file, fragment package; SPEC-900 v0.2 and SPEC-901 v0.2 (Reviewed (agent)): PB-145, B-LINK and the test levels; the new cases of §18 and §19 `[confirm]` *(0.2, R10 m3)*; not yet written: SPEC-083 (condensed editing), SPEC-094 and SPEC-096 (Properties and selection UI), SPEC-03x (layout), SPEC-140 (Big Band Harmony), `[confirm]` wherever used. |

## 0. Summary for the owner (plain language)

A **linked passage** lets you write a passage once in one instrument (the **leading** passage) and have chosen kinds of edits follow automatically in one or more other instruments (the **following** passages), while each following instrument keeps its own pitches. Your REQ example is the reference case: four bars of Trumpet 1, linked to Trumpets 2, 3 and 4; change the rhythm in Trumpet 1 and the other three take the new rhythm with their own notes.

What this specification decides, and why:
1. **A link is stored with the music, anchored to the bars themselves, not to bar numbers.** Inserting bars before a link moves it; inserting bars inside it makes it longer; deleting bars shrinks it. Links survive save, close and reopen, and so do your "own" notes.
2. **Linking changes nothing at first** (as in the version you tested). If a following staff is empty, the Link dialog asks whether to fill it with the leading staff's notes so that you can then change the pitches. This saves the most time in section writing.
3. **You choose what follows**, per link and per following staff: rhythm and positions, durations, articulations, dynamics and expressions, slurs, ties and other markings. Pitches follow only if you ask for it ("same notes an octave lower", "same written notes", "moved by scale steps"); by default each instrument keeps its own pitches.
4. **Every following edit happens in the same undo step** as your edit. One Undo removes both.
5. **Notes you change by hand in a following staff become "your own"** (a small magenta dot on screen) and are never overwritten until you choose Re-sync.
6. **Nothing is guessed silently.** A change that a following staff can't take is refused with a message saying where and why (tuplets and grace notes, as in the version you tested). Where the program does supply a pitch for a new note (proposed, your decision DN-31), the note is marked "please check" on screen.
7. **What you see on screen is never printed:** a thin bracket with a link icon and the leading staff's name, the "own" dots and the "please check" marks never appear in PDF, print, images, video or exports.
8. **The old limits are lifted:** links work in any voice, not only voice 1, and from the full score, a part or a custom layout.
9. **Unlinking never removes notes.** Unlink and Remove link only delete the link itself; every note stays exactly as it is. The few commands that do write music (filling a staff from the leading staff, Re-sync, "Make the same length") tell you first how many notes they will replace, and the notice after an edit always says when following staves lost notes, even staves you can't see. *(0.2, review R10)*

Three decisions stay yours (section 21): whether edits made in a *following* staff go back to the leader (DN-18 / SPEC-001 Q-05, proposed: no, they stay "your own"; *0.4: you decided this on 9 Dec, OD-901: they stay local*); what to do with new triplets and grace notes in the leader (DN-29, proposed: refuse, as tested); and whether a new note in a following staff gets a guessed pitch marked for checking (DN-31, proposed: yes, marked). This specification adds a few smaller questions.

---

## 1. Scope and non-goals

### 1.1 Scope
- The **stored model** of linked passages on SPEC-001 entities: groups, passages, followers, pitch relations, correspondence, "own" marks and "pitch guessed" marks; ownership, IDs, references, on-delete policies, invariants (§6).
- **Creating** a link: which selections are accepted, picking targets, the follower start, initial content, refusals (§7).
- **What follows** and how each option is applied, as a refinement of SPEC-021 §19.2 to §19.4 (§8).
- **Own notes, guessed pitches, Re-sync**, accepting guesses (§9).
- **Unlink, delete, change options, add followers, change the linked bars**, leader promotion (§10).
- **Bars**: insertion, deletion, moving, re-barring (§11).
- **Copy, cut and paste** of linked music (§12).
- **Voices, parts, custom layouts and condensed staves**: lifting the earlier limits (§13).
- **Refusals and messages** (§14).
- **What is drawn on screen and never printed**: brackets, icons, labels, dots, the Linked Passages panel, the Properties section, Show (§15).
- **Persistence, interchange, journal and recovery** (§16).
- Invariants, performance targets, test obligations, answers to SPEC-021's `[confirm]` items, open questions (§17 to §21).

### 1.2 Non-goals (and where they go)
- The propagation algorithm itself (change regions, rhythm rewriting, attachment mapping, correspondence maintenance) is **SPEC-021 §19.4**; this specification uses it and only refines it where marked.
- Visual styling details (exact colours, icon artwork, panel layout): SPEC-094 (Properties), SPEC-096 (selection UI), SPEC-09x (application shell). This specification fixes what is shown and the rules, not pixels.
- Linked **parts** (a part as a view of the full score) are not linked passages; they follow from SPEC-001 P1 (one music, many views) and SPEC-001 §5.13.
- **Mirror staves** (tablature linked to standard notation) are SPEC-021 §18; **cues** are SPEC-001-R-089. Both are derived displays of the same music, unlike linked passages, which keep separate music per instrument.
- Big Band Harmony (SPEC-140) and condensing (SPEC-08x) only interact with linked passages through the rules of §13 and §20.
- Links **between flows** and **between documents** are not supported in this version (Q-141-07).

---

## 2. Inputs used
- **Owner, verbatim:** `inputs/user/2026-11-14 Requirements (authoritative).md`, "Defined Linked Musical Passages" [REQ Linked] (every bullet and the trumpet example); `inputs/user/2026-12-01 Jubelle Next - Begin the Independent Development Process.md` (clean-room process; "Part extraction and linked parts"); `inputs/user/2026-12-01 Owner messages (verbatim).md` (process).
- **Screened black-box material:** `inputs/screened/feature-brief.md` [FB]: §F (engine verified by the owner; interface owner-untested; decision D5: on-score bracket, right-click "Link to…", Properties section, "your own" markers); §T (Properties row "Linked-passage marker: what it follows or leads, what is copied, Re-sync, Unlink"); §U (standing rule "do not invent my decisions"); §Y (owner's interface fixes: no technical text; bracket with link icon and leading staff's name, never printed; Link to… with targets picked in the score; Properties; dots); §AA (linked-passage markers take no part in magnetic layout); §AE (RB3: magenta dot on screen only; Re-sync clears it; "All linked passages…"); §AF (the full design as stated to the owner: Link to…, tick what to sync, same undo step, targets keep their pitches and octave, own notes skipped and brought back by Re-sync, bracket and icon never printed, Linked Passages panel, bar insertion and deletion rules); §AG (behaviour as delivered: linking changes nothing; options changeable later; unlinking one leaves the others, unlinking the leader makes the next staff lead; links move with inserted bars, shrink with deleted bars, move with cut-and-paste; a pasted copy is not a second link; own notes remembered across save and reopen; tuplet and grace-note rhythm changes refused with a message; never printed; limits voice 1 only and full score only, to be lifted where feasible); §AL (in a part the dialog explained that links are set up in the full score; "Show" highlights a linked staff's bars). `BACKLOG_CURRENT_JUBELLE.md` BL-027.
- **Register and plan:** `FEATURE_INVENTORY.md` (NOT-030, ARR-059 to ARR-067, ENG-055, BUG-035); `ROADMAP.md` (M02 engine, M13 UI; D-009 numbering); `DECISIONS.md` (DN-18, DN-29, DN-31).
- **Specifications:** SPEC-001 v0.2 [M]; SPEC-021 v0.3 [E]; SPEC-023 v0.1 [S] (Draft); SPEC-020 v0.3; SPEC-010 v0.3; SPEC-900 and SPEC-901 (Draft); `architecture/ARCHITECTURE.md` [ARCH] (§5.2 linked passages as an edit-layer rule in the same transaction; ARCH-R-28 never-printed layers; ARCH-R-37 no re-entrant observers, propagation excepted); `architecture/BENCHMARKS-AND-TESTING.md` [BT] (§3 property "follower edits respect the enabled categories and keep your own differences").
- **Public literature and general knowledge:** Elaine Gould, *Behind Bars* (Faber Music, 2011), on section parts written as separate staves with shared rhythm and articulation and on the convention that editorial annotations not meant for players are kept out of the printed page (cited for practice, not copied); interval search structures (Cormen, Leiserson, Rivest and Stein, *Introduction to Algorithms*, augmented interval trees) for the passage index; the MusicXML 4.0 specification (W3C Music Notation Community Group), which has no element for "this passage follows that one", for the export rule of §16. No other notation program's source, internals or documentation was used. Statements about the current Jubelle are black-box observations from the screened brief and are phrased as such.

---

## 3. Design principles (the reasoning behind the design)

**L1. A link is a promise about future edits, not a copy.** The followers hold their own real music (their own pitches, their own notes in the file); the link only says which later edits of the leader they receive. *Reasoning:* REQ asks that linked passages "can have different pitches, octaves, transpositions, and instrument assignments"; a derived display (like a cue, M R-089) could not hold different pitches. So linked passages are separate music plus a rule, applied by the edit layer inside the same transaction (ARCH §5.2).

**L2. Anchor to bars, not to bar numbers or absolute time.** Passages use SPEC-001 Positions (bar ID, offset), so bar edits elsewhere need no work at all and the "inserted, deleted or rearranged" bullet of REQ is met by construction (M P3). The end of a passage that finishes at a barline is an **end-of-bar anchor** on its last bar (M R-038), never the start of the next bar, so that bars inserted *after* a passage never fall inside it (§6.3).

**L3. Never overwrite the user's own choices without being asked.** REQ: "Changes to one passage should not unexpectedly overwrite independent musical differences in another passage." Every difference that exists when a link is made, and every hand edit afterwards, is recorded as "own" and protected until Re-sync (E R-176, R-185, R-186).

**L4. Never guess silently.** FB AG and FB U. A change a follower cannot take is refused as a whole with a plain message (E R-190, R-233); anything inferred is visibly marked (DN-31).

**L5. One user action, one undo step.** Propagation runs inside the originating transaction (E R-005 step 4; SPEC-020-R-17), so Undo, the journal and crash recovery treat a linked edit as one thing.

**L6. One element, one passage; no chains.** An element of the music belongs to at most one passage of any group. *Reasoning:* if a note could be in two passages, or a follower could lead another group, one edit could reach the same note twice or loop (A follows B follows A). One leader with many followers covers the REQ example ("one or more other instruments") without chains, and makes propagation a single, finite step (E INV-07).

**L7. On screen only, outside the printed page and outside layout.** The markers are a never-printed display layer (ARCH-R-28) drawn over the laid-out page; they never move music (FB AA, ENG-055) and never reach print, PDF, images, video or interchange files.

**L8. Plain words.** No IDs, codes or internal terms appear on screen (M R-158; FB Y; ARR-066; BUG-035). Every message names the instrument by its staff name and the place by bar number and beat as displayed.

---

## 4. Concepts and definitions

| Term | Definition |
|---|---|
| **Link group** (on screen: "linked passage") | SPEC-001's linked-passage group (M R-131): one leading passage and one or more following passages in one flow, with sync options. |
| **Passage** | A time range on one staff and an ordered **voice list** of that staff: (staff, voices, start Position, end Position), half-open [start, end) in flow time (M R-084, R-131). |
| **Leader** (on screen: "leading staff", "leads") | The passage whose edits are copied. |
| **Follower** (on screen: "follows") | A passage that receives the leader's edits in the categories it syncs. |
| **Offset δ** | Follower start minus leader start, in flow time (a rational, M R-002). δ = 0 for the usual case "the same bars in other instruments"; δ ≠ 0 links music at different places of the flow (e.g. a recapitulation). |
| **Sync categories** | `rhythm` (note positions and rhythms), `durations`, `articulations`, `dynamics` (dynamics and expression markings), `markings` (slurs, ties and other markings) [REQ; E R-174]. "All" = the five. |
| **Pitch relation** | How a follower's pitches relate to the leader's (§6.4): `own` (independent; the default), `sounding interval`, `written interval`, `scale steps`. |
| **Correspondence** | For each follower, the pairing of leader events with follower events (M R-131; E R-176, R-184). |
| **Own mark** (on screen: "your own") | A per-follower record that an element differs from the leader by the user's choice, with the categories it protects (§6.5). Shown as a small magenta dot [FB AE]. |
| **Pitch-guessed mark** (on screen: "please check") | A per-follower record that a note's pitch was supplied by the program (E R-180), shown on screen until the user edits or accepts it (§9.3). |
| **Rhythm paused** (derived) | The state of a group whose passages no longer have equal durations: rhythm and durations do not propagate (E R-191) (§11.4). |
| **Marker** | Everything drawn on screen for a link: bracket, link icon, label, dots, "please check" marks, highlights (§15). Never printed. |
| **Step report** | The plain-language report attached to a command's undo step (E R-012), listing what followers skipped, what was guessed, and counts. |

---

## 5. Division of work with other specifications

**SPEC-141-R-01** This specification MUST be read together with SPEC-021 §19, under this split:

| Topic | Owner |
|---|---|
| Stored data, IDs, ownership, on-delete and copy policies, invariants of links | **SPEC-141** §6 (refining SPEC-001-R-131 to R-133 and INV-047; changes requested from SPEC-001 are listed in §20.2, `[confirm]`) |
| Classifying a command's changes into categories; computing follower primitives; correspondence maintenance; own-wins rule; refusals inside propagation | **SPEC-021** §19.2 to §19.6 (E R-174 to R-190, R-233), used unchanged except where §8 and §20.3 of this specification record a proposed refinement `[confirm]` |
| The pipeline position of propagation (after repair, before validation, no cascade) | **SPEC-021-R-005**, used unchanged |
| The link commands' parameters, accepted selections, initial content, adding followers, changing ranges, pause | **SPEC-141** §7, §10 (extending E R-173 (a)) |
| Bar operations and passages | **SPEC-021** §11 and R-191, refined by **SPEC-141** §11 |
| Clipboard and links | **SPEC-021-R-106**, refined by **SPEC-141** §12 |
| What is drawn, panels, Properties, messages, wording | **SPEC-141** §14, §15; layout of panels and dialogs: SPEC-094, SPEC-096, SPEC-09x `[confirm]` |
| Selection kinds and the "Linked-passage markers" filter category | **SPEC-023** R-31 (category 15), R-127; accepted selections defined here (§7.1) |
| Serialisation | **SPEC-010** (flow file, fragment package); members named in §16 `[confirm]` |
| Undo step labels and history | **SPEC-020** R-15 to R-17 |

**SPEC-141-R-02** Where this specification and SPEC-021 v0.3 differ, SPEC-021 governs until the difference is resolved by review; every proposed difference is listed in §20.3 and marked `[confirm]`. This specification MUST NOT be read as silently changing SPEC-021.

---

## 6. The model
*Inventory: NOT-030, ARR-059, ARR-060, ARR-061, ARR-065, ARR-067 (data). Refines SPEC-001-R-131 to R-133 and INV-047; the additions are requested from SPEC-001 in §20.2 `[confirm]`.*

### 6.1 Objects and ownership
**SPEC-141-R-03** A **link group** (SPEC-001 "linked-passage group", an object with an ID, M R-155) MUST be owned by the flow's ordered list of linked-passage groups (M §4.1 "LinkedPassageGroups[]") and MUST hold:
- `leader`: one **passage** object (owned);
- `followers`: an ordered list of one or more **follower** objects (owned), in the order they were added; propagation order is **score order** of the follower staves (E R-177), derived, not this list's order;
- `categories`: the group's default set of sync categories (any subset of the five; at creation, the set chosen in the dialog, default all five, E R-175);
- `restoredFrom`: optional; the ID of the group that a Cut removed and this group restores (§12, R-56);
- an extension store (M R-167).

**SPEC-141-R-04** A **passage** (object) MUST hold:
- `staffId`: a reference to one staff (M R-159);
- `voices`: an ordered, non-empty list of distinct voice numbers 1 to 8 (M INV-022);
- `start` and `end`: SPEC-001 Positions (M R-038) in normal form (§6.3).

**SPEC-141-R-05** A **follower** (object) MUST hold:
- `passage`: one passage object (owned), whose `voices` list has the same length as the leader's; leader voice `voices[i]` maps to follower voice `voices[i]` (so a leader in voice 1 MAY have a follower in voice 2 of another staff, or of the same staff, §13.1);
- `categories`: either `inherit` (use the group's set; the default) or an explicit subset of the five (M R-131 "overridable per follower");
- `pitchRelation` (§6.4);
- `correspondence`: a list of entries (leader event ID → ordered list of one or more follower event IDs) (M R-131; E R-176, R-184);
- `ownMarks`: a list of (element ID, set of protected categories) (§6.5);
- `guessedNotes`: a set of note IDs whose pitch the program supplied (§9.3; answers E R-173 (b));
- `paused`: a boolean, default false, only if the optional pause of §10.6 is adopted (Q-141-04);
- an extension store.

**SPEC-141-R-06** Passages MUST be owned by their group (the leader directly, each follower passage by its follower) and MUST NOT also appear in the flow's spanner list. They use time anchors with the meaning of M R-084 (half-open interval of flow time) but are not spanners. *Reasoning:* SPEC-001 lists "linked passage" both as a spanner kind (M R-085) and as a flow collection (M §4.1, R-131); review R1 left this open (finding m7). A passage cannot live without its group, and group repair (§6.6) must see all of a group's passages together, so ownership by the group is the simpler single home. `[confirm]` SPEC-001 should drop the "linked passage" row from R-085 or mark it "range semantics only" (§20.2).

**SPEC-141-R-07** **Unlinking removes the link record, never the music.** *(reworded in 0.2, R10 m1)* Unlinking a follower (§10.1) MUST delete the follower **object** (the link record: its passage range, options, correspondence and marks) from its group, with an exact inverse for undo; the follower's notes, rests and markings are not touched (R-40, R-106, INV-08). No "unlinked" record is kept. SPEC-001-R-131's per-follower "linked or unlinked state" MUST be read as the `paused` flag of R-05 if pause is adopted, and otherwise is not stored `[confirm]` (§20.2). *Reasoning:* an unlinked follower that stays in the file would still occupy its bars under the one-passage rule (R-10), would need its own drawing rules and would have nothing to do; the owner's Undo already restores a link removed by mistake.

### 6.2 References, on-delete and copy policies
**SPEC-141-R-08** The reference fields MUST declare these SPEC-001 policies (M R-161, R-164):

| Field | On delete of the target | On copy |
|---|---|---|
| passage `staffId` | `cascade` the passage, then **group repair** (§6.6) | `drop` (the cut payload of §12.2 excepted) |
| passage `start`, `end` (bar references) | `clip` (M R-161, R-162 item 2); a passage wholly in deleted bars is deleted, then group repair | `drop` |
| correspondence leader event ID | `cascade` the entry | `drop` |
| correspondence follower event ID | `nullify` (remove the ID from the entry's list); an entry left with an empty list is deleted | `drop` |
| own mark element ID | `cascade` the mark | `drop` |
| guessed note ID | `cascade` the ID | `drop` |

Kept objects that move between cells keep their IDs (E R-231), so correspondence, own marks and guessed marks follow them without any policy firing.

### 6.3 Anchoring and normal form
**SPEC-141-R-09** Passage anchors MUST be stored in this **normal form**, which every command that creates or changes a passage MUST produce:
- `start` has grace slot 0 and is never an end-of-bar anchor: a start that falls on a barline is (next bar, offset 0);
- `end` has grace slot 0 and, when it falls on a barline, is the **end-of-bar anchor** of the bar before it (bar, offset = bar's actual duration, M R-038), never (next bar, offset 0);
- start precedes end (start < end in flow time).

*Reasoning:* with an end at "the start of the next bar", inserting bars between the passage's last bar and the next would silently make the passage longer; with an end-of-bar anchor, bars inserted after the passage stay outside it and bars inserted inside it (between its first and last bar) make it longer, which is the FB AF rule ("inserting or deleting bars outside a link shifts it; inserting inside extends it"). The start at offset 0 of its first bar likewise keeps bars inserted *before* the passage outside it. Mid-bar starts and ends (a passage starting on beat 3) keep their offset in their bar. Re-barring re-anchors by flow time (E R-008), then normalises.

### 6.4 One passage per element; pitch relations
**SPEC-141-R-10** **One element, one passage.** No two passages of any groups in a flow MAY overlap in (staff, voice, time): for every staff and voice, the time ranges of the passages that include that voice on that staff MUST be disjoint (L6). This answers SPEC-021-R-175's `[confirm]`: an element belongs to at most one passage, leader or follower. Consequences: no chains (a follower cannot lead another group), and a staff MAY hold several passages at different times, or in different voices at the same time.

**SPEC-141-R-11** A follower's `pitchRelation` MUST be one of:

| Kind | Stored value | Meaning (applied by E R-183 and §8.3) | On screen |
|---|---|---|---|
| `own` | none | the follower keeps its own pitches; only the chosen categories follow (M R-131 `independent`) | "Own pitches" (default) |
| `soundingInterval` | a spelled interval (M R-004), signed, at most four octaves | follower concert pitch = leader concert pitch + interval | "Same notes, moved by…" (e.g. "an octave lower") |
| `writtenInterval` | a spelled interval, signed | follower **written** pitch = leader written pitch + interval, so the concert interval is `interval + T(leader) − T(follower)`, where T is each instrument's written-from-concert transposition at that time (M R-055) | "Same written notes" (interval = unison) or "Written notes moved by…" |
| `scaleSteps` | an integer n, −21 ≤ n ≤ 21, non-zero | follower pitch = leader pitch moved by n diatonic steps in the key in force at the follower note, keeping the leader note's chromatic deviation (E R-183, R-132) | "Moved by scale steps…" (e.g. "a third below in the key") |

Percussion and rhythm-slash followers MUST have `own` (E R-175). *Reasoning:* SPEC-001 names three relations; `writtenInterval` is added because arrangers think in written notes for transposing sections (a tenor sax doubling a trumpet line "an octave lower as written for each player"), and storing the written interval keeps it right if the instrument is later changed (e.g. B♭ to C trumpet), which a stored concert interval would not. `[confirm]` SPEC-001 (§20.2).

**SPEC-141-R-12** A pitch relation MUST be applied in **concert pitch** with exact spelled-interval arithmetic (M R-004, R-056); the result MUST satisfy M INV-025, otherwise the leader command is refused for that follower (`X-RANGE-LIMIT`, E R-011). Written-pitch overrides of follower notes created by propagation MUST NOT be created, except that `writtenInterval` MAY store the override needed to show the leader's written spelling moved by the interval (E R-009).

### 6.5 Own marks
**SPEC-141-R-13** An own mark MUST be a pair (element ID, protected categories), where the element is one of: a follower **event** (chord, rest or space) protecting `rhythm` and/or `durations` and, for event-level markings, `articulations` and/or `markings`; a follower **note** protecting `pitch` (meaningful for non-`own` relations, and for chord membership, E R-174 *pitch* row); a follower **attachment or spanner** protecting its own category. An element appears in at most one own mark (the categories are merged).

**SPEC-141-R-14** **Deleted items leave a mark on their host.** When a direct follower edit deletes a follower attachment or spanner of a synced category (e.g. the user removes the accent that the leader gave Trumpet 3), the command MUST add the category to the own mark of the follower **event** that hosted it (event-level items), or of the follower event sounding at the deleted item's position, or starting there (staff-position items and time-anchored spanners). Propagation of that category to that event or position MUST then skip it. *Reasoning:* without this, the leader's next change of that marking would bring back a marking the user deliberately removed, which REQ forbids ("should not unexpectedly overwrite independent musical differences"). This refines E R-186 `[confirm]` (§20.3).

### 6.6 Group repair
**SPEC-141-R-15** After the on-delete policies of a transaction have run (E R-005 step 3, and again in step 5), the edit layer MUST repair every group touched, in the same transaction:
1. a group whose **leader passage** was deleted MUST promote the **first remaining follower in score order** to leader (FB AG "unlinking the leading staff makes the next staff lead"; E R-188): its passage becomes the leader passage, its own marks and guessed marks are discarded (the step report gives the number of unchecked guessed pitches and offers "Select them", as R-36; *0.2, R10 m2*), and the correspondence of every other follower is rebuilt against the new leader by the link-time rule (E R-176, differences become own marks), so **no music changes**;
2. a group left with **no follower** MUST be deleted (M INV-047), and the step report says "The link in bars 5–8 was removed because no linked staff is left";
3. a promoted leader whose pitch relation was not `own` keeps its music; the relations of the other followers, which were defined against the old leader, MUST be kept as stored and listed in the step report ("Trumpet 3 now follows Trumpet 2; check its pitch setting") `[confirm]` (Q-141-06).

### 6.7 Derived data
**SPEC-141-R-16** The following MUST be derived, never stored (M P4, §9):
- **rhythm paused**: true for a group when its passages do not all have the same duration (§11.4; E R-173 (c), R-191);
- the **note-level correspondence** inside paired chords (by order from the top, E R-182);
- the **passage index**: for each flow and staff, an interval structure (an augmented interval tree or an equivalent sorted structure, Cormen et al.) from time ranges to passages, maintained incrementally from change summaries, answering "which passages intersect this region" in O(log n + k) for n passages and k results. It serves propagation (E R-177), the one-passage check (R-10), hit testing of markers (§15) and the Linked Passages panel;
- everything drawn on screen (§15).

**SPEC-141-R-17** The model's query API (ARCH-R-10) MUST answer, from a snapshot and without a transaction: the groups of a flow; the passages intersecting a (staff, voices, time range); for any event, note, attachment or spanner, its **link role** (leader of group g, follower f of group g, or none), and whether it is own-marked (with categories) or pitch-guessed; and the rhythm-paused state of a group. These queries serve propagation, the markers (§15), Find and Select (SPEC-023 filter category 15 and criterion C9; *(0.3, A-XREF-2)* the link role, own and pitch-guessed answers serve SPEC-023's criterion **C24**) and scripts.

### 6.8 Model invariants
These refine SPEC-001-INV-047 (which stays valid) and are checked by the full and incremental validators (M R-180, R-181).
- **SPEC-141-INV-01** Every group has exactly one leader and at least one follower; all its passages are in the owning flow, on staves of players taking part in the flow (M INV-008).
- **SPEC-141-INV-02** Every passage is in normal form (R-09), its voices are distinct numbers 1–8, and every follower's voice list has the leader's length.
- **SPEC-141-INV-03** One element, one passage (R-10).
- **SPEC-141-INV-04** Correspondence keys are live leader events whose onset lies in the leader passage, in one of its voices; values are live follower events whose onset lies in the follower passage, in the voice at the same list index; no follower event appears in two entries; no key appears twice. Grace events MAY appear as keys and values only if their principal events are paired.
- **SPEC-141-INV-05** Own marks refer to live elements whose host event, or start position, lies in the follower passage; guessed IDs refer to live pitched notes in the follower passage; no note is both guessed and own for `pitch`.
- **SPEC-141-INV-06** Pitch relations satisfy R-11 (kind allowed for the staff kind; values within range).
- **SPEC-141-INV-07** A group with `rhythm paused` (R-16) still satisfies INV-01 to INV-06; its correspondence may be partial.

---

## 7. Creating a link
*Inventory: ARR-059, ARR-063 (engine and interaction), ARR-060 (choosing categories at creation).*

### 7.1 Commands
**SPEC-141-R-18** The link commands MUST be (answering E R-173 (a); all are music-class commands, E R-001, so they work from any layout, are journalled and are undone as one step each):

| Command | Parameters | Undo label (SPEC-020-R-15 key) |
|---|---|---|
| `link.create` | leader range (staff, voices, start, end); targets (staff, voices, follower start) ×n; categories; pitch relation per target; `initialContent` (§7.4) | "Link passages" |
| `link.createAndMatch` | as `link.create`, with `initialContent = matchRhythm` (kept as a named command for E R-176) | "Link passages" |
| `link.addFollowers` | an existing group; targets as above | "Add to link" |
| `link.setCategories` | group (default set) or follower (`inherit` or a set) | "Change what follows" |
| `link.setPitchRelation` | follower; relation | "Change linked pitches" |
| `link.resync` | follower, or all followers of a group; optional range; optional element list (§9.4) | "Re-sync" |
| `link.acceptGuesses` | follower, group or selection (§9.3) | "Accept pitches" |
| `link.unlink` | follower, or the leader (§10.1, §10.2) | "Unlink" |
| `link.delete` | group | "Remove link" |
| `link.makeSameLength` | group; method (§11.4) | "Make linked passages the same length" |
| `link.setRange` *(MAY)* | group; new start and end for the leader (all passages change equally) | "Change linked bars" |
| `link.pause`, `link.resume` *(MAY, Q-141-04)* | follower | "Pause following", "Resume following" |

**SPEC-141-R-19** Link commands change link data, and (only where stated: `initialContent`, Re-sync, make-same-length) follower music. Their writes into follower passages MUST NOT be treated as direct follower edits (they create no own marks except as stated) and MUST NOT trigger propagation (E R-177 applies to changes of leader music by other commands). *Reasoning:* E R-186 would otherwise mark as "own" the very notes that Re-sync or initial matching has just made equal to the leader. `[confirm]` (§20.3).

### 7.2 Accepted selections
**SPEC-141-R-20** "Link to…" MUST accept (answering S R-127 and S C-13 `[confirm]`, since SPEC-023 is Draft; *(0.3, A-XREF-2)* SPEC-023 v0.3 R-127 now cites this requirement for the accepted selections, and the voice set below is the one SPEC-023-R-127 hands over, so the two agree):
1. **A range on one staff in one flow** (the main case, ARR-059). Leader = that staff and range. Leader voices: *(0.3, A-XREF-2; SPEC-023 review R9 m15, SPEC-023-R-127; 0.2 said "if the selection filter names particular voices, those; otherwise…", without saying whether a named voice without music counts)* they are chosen from the **voice set handed over by SPEC-023-R-127**: the voices allowed by the range's filter that hold events in the range, in ascending order (an empty set is an empty range, refused below). If the selection filter names particular voices, the leader voices are that whole set; otherwise, if only voice 1 has notes or rests other than bar rests in the range, voice 1; otherwise the dialog lists the voices of the set that have content, preselecting all of them, with voice 1 alone as an alternative. *(E R-175 says "default voice 1"; this refines it when several voices have music, `[confirm]` §20.3.)*
2. **A range on several staves in one flow** (SHOULD, Q-141-08): "Link these staves": the **top staff in score order** leads and the others follow at δ = 0, with the same voices; the dialog shows which staff leads and lets the user choose another. *Reasoning:* the REQ example (four trumpets, the same bars) becomes one selection and one command.
3. **A list or single selection** whose elements are all on one staff: converted to the smallest range covering them on that staff (E R-022), shown in the dialog as bars and beats before confirming. *(0.3, A-XREF-2; SPEC-023-R-127)* The voice set handed over is the voices of the listed elements' events, in ascending order, and the leader voices are that set. Elements on several staves: refused (§14, `L-NOT-PASSAGE`).
4. A selection **equal to an existing leader passage**: the command becomes `link.addFollowers` for that group. A selection equal to an existing **follower** passage: the dialog offers "Add to the same link (follows Trumpet 1)", which adds the targets to that group.

It MUST refuse, with the messages of §14: a compound range across flows (S R-08); a range that partly overlaps an existing passage in the same staff and voices (R-10); an empty range.

### 7.3 Picking targets
**SPEC-141-R-21** After "Link to…" (menu, right-click, or shortcut), the application MUST enter a **target-picking mode** (FB Y "target staves picked in the score"):
- clicking a staff in the score adds or removes it as a target; the follower start defaults to δ = 0 (same bars);
- clicking a **bar** of a staff outside the leader's bars sets that follower's start at that bar, at the leader's offset within its first bar (or at offset 0 if that offset does not exist in the clicked bar), giving δ ≠ 0;
- every proposed follower passage is previewed on screen (a scratch transaction, E R-015 (c)) with its bars outlined, and a target that would be refused is shown as refused with its reason before confirmation;
- the same choice MUST be possible from a **list of staves** (by full staff name, with a bar field for the start) for keyboard users, screen readers, and staves not visible in the current view or layout (§13.2);
- Return or "Link" confirms; Esc cancels and leaves nothing changed.

**SPEC-141-R-22** The **Link dialog** (or panel) shown during picking MUST offer: the targets chosen; "What follows" (the five categories as ticks, all ticked by default, E R-175, with the plain names of R-27); "Pitches" per target (default "Own pitches", R-11); the leader's voices (R-20) and, per target, its voices (default: the same numbers); and "Start with" (§7.4).

### 7.4 Initial content
**SPEC-141-R-23** `initialContent` MUST be one of:
- `keep` (**default**; "Leave the music as it is"): **linking changes nothing in the music** (FB AG). Correspondence is built and differences become own marks by E R-176;
- `matchRhythm` ("Take the leading staff's rhythm and markings now, keep own pitches"): `link.create` then `link.resync` on every new follower in the same transaction (E R-176 `link.createAndMatch`); new notes get pitches by §9.2;
- `copyLeader` ("Fill with the leading staff's notes"): the follower span is overwritten (E R-029 rules) with the leader's music in the follower voices, pitches by the chosen relation, or, for `own`, by an interval chosen in the dialog ("same sounding notes" by default, or "same written notes", or an interval). Every follower event then corresponds to its leader event; nothing is own and **nothing is guessed** (the user asked for these pitches). The relation stays as chosen, so with "Own pitches" the user then changes the follower pitches freely (E R-186: pitch edits on an `own` follower are not own edits).

**SPEC-141-R-24** When a target's voices hold **no notes** in its span (only rests or empty bars), the dialog MUST say so ("Trumpet 2 has no notes in bars 1–4") and offer `copyLeader` next to `keep`. The preselected choice stays `keep` pending Q-141-02. For a target that **has** notes, R-103 applies. *Reasoning:* with `keep`, an empty follower differs from the leader everywhere, so every rest is own and nothing would ever follow, which is rarely what an arranger wants; but FB AG records that linking changed nothing in the tested version, so the default is not changed without the owner.

### 7.5 Checks at creation
**SPEC-141-R-103** *(added in 0.2, R10 M1)* **Start options that write music ask first.** When `copyLeader` or `matchRhythm` would remove or change any note that a target already has in its span, the dialog MUST state, per target, how many notes would be replaced ("This replaces 14 notes of Trumpet 2 in bars 5–8 with Trumpet 1's"); that option MUST NOT be preselected for that target; and the command MUST need an explicit confirmation whose default button is Cancel. The step report repeats the counts. A target with no notes in its span (R-24) needs no confirmation. *Reasoning:* the tested behaviour is that linking changes nothing (FB AG), and REQ forbids unexpected overwriting of independent differences; Undo is a remedy, not a warning.

**SPEC-141-R-25** `link.create` and `link.addFollowers` MUST refuse as a whole, creating nothing (M R-179), with the messages of §14 when:
- a follower span would run past the end of the flow (E R-175), offering "Add bars and link" (which appends the bars needed, as E R-099 does for paste, in the same transaction);
- a follower would overlap any passage in its staff and voices, including the leader (R-10);
- a non-`own` relation is chosen for a percussion or rhythm-slash follower (R-11);
- the follower's instrument is not active somewhere in its span (M INV-006), naming the bar;
- a follower's voice exceeds the staff's usable maximum (E R-011 `X-VOICE-LIMIT`);
- for `matchRhythm` or `copyLeader`: any reason E R-190 or R-233 gives for a propagation, applied to the initial copy.

**SPEC-141-R-26** When δ ≠ 0 and a follower's bars do not line up with the leader's (different meters, or barlines at different offsets from the passage start), the dialog SHOULD say before confirming: "Trumpet 3's bars have a different time signature here. Rhythm changes will be written to fit its bars; a change that can't fit (a triplet across its barline) will be refused." This is a notice, not a refusal.

---

## 8. What follows, and how each option is applied
*Inventory: ARR-060, ARR-061. The algorithm is E §19.4; this section fixes names, combinations and boundary rules.*

**SPEC-141-R-27** The categories MUST be shown with these names, never with internal names (ARR-066): "Rhythm and note positions" (`rhythm`), "Note lengths" (`durations`), "Articulations" (`articulations`), "Dynamics and expressions" (`dynamics`), "Slurs, ties and other markings" (`markings`), plus "Everything" as a tick that sets or clears all five (REQ "all changes … or only selected types"). Pitch is not a tick; it is the "Pitches" choice (R-11). What is never copied (E R-174 *never synced*, pending E Q-21-14) MUST be stated in one line under the ticks ("Never copied: lyrics, chord symbols, fingerings, octave lines, noteheads, beaming, staff text").

**SPEC-141-R-28** How each option is applied (summary of SPEC-021; the cited requirement governs):

| Option | Effect on each linked follower that has it ticked | Governing rule |
|---|---|---|
| Rhythm and note positions | the follower's onsets and rest/sound pattern in the change span become the leader's; existing follower notes keep their pitches; new notes get pitches by §9.2 | E R-178, R-179, R-185 |
| Note lengths | changed lengths copied for notes whose onset is unchanged; without "Rhythm", only this | E R-179 (lengths), R-181 |
| Articulations | event-level articulations, jazz articulations, ornaments, fermatas, tremolo strokes, arpeggios added, removed or changed on the corresponding follower event | E R-182 |
| Dynamics and expressions | dynamics, hairpins, expression text and playing techniques at the same relative position | E R-182 |
| Slurs, ties and other markings | slurs, glissandos, trill lines, breath marks, caesuras, generic staff lines between corresponding elements; ties only where the follower notes have equal pitches, otherwise counted in the report | E R-182 |
| Pitches (relation not `own`) | the leader's pitch changes copied through the relation; grace notes and tuplets follow too, since nothing is guessed | E R-183, R-12 |

Any combination is allowed (E R-175). Every follower edit is added to the **same transaction** as the leader edit (E R-005 step 4; L5); the step's undo label is the user's command (SPEC-020-R-17), and the step report lists per follower what was copied, skipped or refused.

**SPEC-141-R-29** **Targets keep their own pitches and octave.** With the default relation `own`, no propagation MUST ever change the spelled pitch of an existing follower note that keeps a correspondence (E R-179 "same note IDs, same pitches"), whatever the leader does to its own pitches. Octave differences, voicings and spellings of followers are therefore preserved (REQ example).

**SPEC-141-R-30** **Passage boundaries.** Propagation MUST consider only the leader's content whose onset lies inside the leader passage, and MUST change nothing outside the follower passage (refining E R-178):
- a leader note that starts inside and is tied or sounds past the passage end is treated as ending at the passage end for `rhythm` and `durations`; its tie out of the passage is not propagated, and the follower's own tie state at its boundary is kept;
- a leader spanner with one end outside the passage is not propagated, and the step report counts it ("1 slur that leaves the linked bars was not copied");
- a follower event that crosses the follower passage's start or end is own-marked for `rhythm` and `durations` at link time and whenever an edit creates such a crossing, so propagation never cuts it;
- if a change span would need to extend past the follower passage's boundary to reach an event boundary (E R-178), that follower is **skipped** for that category and the report says so (own-style, not a refusal).

*Reasoning:* the link covers what the user selected; editing music outside it, even to complete a note, would change music the user did not link. `[confirm]` (§20.3).

**SPEC-141-R-31** **Policies pending the owner.** The implementation MUST provide both alternatives of DN-29 (refuse new tuplets and grace notes for `own` followers, E R-233, **default**; or add them with guessed pitches, marked) and both alternatives of DN-31 (guessed and marked, E R-180, **default**; or never guessed, i.e. refuse a leader change that needs a new follower pitch) as a single build-time or document-independent policy switch, so that the owner's answer changes behaviour without redesign. The switch MUST NOT be presented to the user unless the owner asks for a preference. *Reasoning:* both questions are open in `DECISIONS.md`; the defaults shown there are used meanwhile.

**SPEC-141-R-32** **Edits made in a follower** MUST stay in that follower and become own (E R-186), ~~pending DN-18 / SPEC-001 Q-05 / E Q-21-12. If the owner decides that they should flow back, E R-193 applies (the edited follower acts as leader for that one command, no cascade); the model needs no change (M R-133).~~ *(0.4, R16)* as the owner decided on 9 Dec 2026 (OD-901, SPEC-001 Q-05).

---

## 9. Own notes, guessed pitches and Re-sync
*Inventory: ARR-061, ARR-065.*

### 9.1 What becomes "your own"
**SPEC-141-R-33** These MUST create or extend own marks (§6.5), in the same transaction as the edit:
- differences found when a link is made with `keep` (E R-176), and when a follower is promoted or resumed (R-15, §10.6);
- every **direct edit** in a follower passage by any music command (note entry, delete, paste into a follower, Explode or Implode writing into it, Realise chord symbols, Big Band Harmony apply, MIDI input, scripts), as E R-186 lists, including the host marks of R-14;
- follower events crossing a passage boundary (R-30).

Not own: pitch and spelling edits on an `own` follower (E R-186), except that they clear a guessed mark; and the writes of link commands (R-19).

**SPEC-141-R-34** The step report of a command that created own marks in a follower by a direct edit SHOULD say so once per command ("Your change to Trumpet 3 in bar 6 is kept as your own; Trumpet 1's later changes won't overwrite it"), and SHOULD be silent for single-note edits after the first time per session per follower, to avoid repetition.

### 9.2 Pitches of new follower notes
**SPEC-141-R-35** A follower note created by propagation where the leader has a new sounding event MUST get its pitch:
- for `soundingInterval`, `writtenInterval` and `scaleSteps`: by the relation (E R-183): exact, never guessed;
- for `own`: by E R-180 (parallel diatonic motion from the nearest pair, marked guessed; a rest if the passage has no pair) under the DN-31 default, or by refusal under the alternative (R-31).

### 9.3 Guessed pitches
**SPEC-141-R-36** Every note pitched by E R-180 MUST be added to the follower's `guessedNotes` (R-05) in the same transaction and shown with the "please check" mark (§15.3). The mark MUST be cleared when: the user changes or respells that note's pitch (E R-186); the user chooses **Accept pitches** (`link.acceptGuesses`) for the note, a selection, the follower or the group; Re-sync recomputes the note (it is re-marked if it is guessed again); or the note is deleted. Unlinking a follower with guessed notes MUST say how many are still unchecked ("Trumpet 3 has 3 notes with pitches to check. They stay as they are.") and MUST offer "Select them", which selects those notes after the step (as SPEC-021-R-173 (b)) *(0.2, R10 m2)*. Find and Select SHOULD offer "pitch to check" as a criterion (S criteria, `[confirm]` §20.5).

### 9.4 Re-sync
**SPEC-141-R-37** **Re-sync** (E R-187) MUST be available for: one follower (whole passage); a range inside a follower (the selection); single own-marked elements ("Re-sync this note", from the right-click menu on a dot); and all followers of a group. It runs in one transaction, removes the own marks in its scope, rewrites the follower's synced categories from the leader, keeps the pitches of events that keep a correspondence (`own` relation), pitches new notes by §9.2, and rebuilds the correspondence. Clearing a dot is therefore always one command (FB AE "Re-sync clears it").

**SPEC-141-R-38** When a Re-sync would remove or change **own** music (not only markings), the command SHOULD first show what it will replace ("This replaces your own rhythm in Trumpet 3, bars 6–7 (5 notes), with Trumpet 1's. Continue?"), with Cancel as the default button; "Don't ask again for this score" MAY be offered. Re-sync of a single dot does not ask. (Q-141-09.)

**SPEC-141-R-39** In a group whose rhythm is paused (§11.4), Re-sync MUST still apply the attachment categories and MUST refuse `rhythm` and `durations` with the paused-state message and the "Make the same length" action (§14).

---

## 10. Unlink, remove, options and changes to a link
*Inventory: ARR-061, ARR-064 (engine side).*

### 10.1 Unlink a follower
**SPEC-141-R-40** `link.unlink(follower)` MUST remove the follower's link record from its group (R-07), keep its music unchanged (every note, rest and marking; INV-08, INV-15), discard its own and guessed marks (reporting unchecked guesses, R-36), and leave every other follower linked (REQ "without affecting the remaining linked passages"; E R-188). If it was the last follower, the group is removed (R-15 item 2).

### 10.2 Unlink the leader
**SPEC-141-R-41** `link.unlink(leader)` MUST promote the first follower in score order (R-15 item 1), changing no music, and report the new leader ("Trumpet 2 now leads Trumpets 3 and 4").

### 10.3 Remove a link
**SPEC-141-R-42** `link.delete(group)` MUST remove the group and the link records of all its passages, changing no music (INV-08) *(wording, 0.2, R10 m1)*.

**SPEC-141-R-106** *(added in 0.2, R10 m1)* **No link command loses music.** Only these link commands MAY remove or change notes, rests or markings, and each only under its safeguard: `link.create`/`link.addFollowers` with `copyLeader` or `matchRhythm` (R-103), `link.createAndMatch` (R-103), `link.resync` (R-38), `link.makeSameLength` (R-104), and "Add bars and link" (which only appends empty bars, R-25). Every other link command (`keep` creation, `setCategories`, `setPitchRelation`, `unlink`, `delete`, `acceptGuesses`, `setRange`, `pause`, `resume`) MUST leave all music unchanged (INV-08, INV-15).

### 10.4 Changing what follows and the pitch relation
**SPEC-141-R-43** Changing categories or the pitch relation after linking (FB AG) MUST change no music (E R-189). Ticking a category back on MUST NOT copy anything by itself; differences in that category that arose while it was off MUST be own-marked in the same transaction (the link-time rule of E R-176, restricted to that category), so the next leader change does not overwrite them; the Properties section then shows "Re-sync to copy Trumpet 1's articulations now". *Reasoning:* consistent with "linking changes nothing" and L3. `[confirm]` (§20.3). Consecutive changes in one Properties editing session MAY merge into one undo step (E R-015 (b)).

### 10.5 Adding followers, changing the linked bars
**SPEC-141-R-44** `link.addFollowers` MUST follow §7 for each new follower; existing followers are unchanged.

**SPEC-141-R-45** `link.setRange` (MAY) MUST move the start and end of every passage of the group by the same amounts, keeping equal durations; it MUST refuse if any passage would overlap another passage (R-10), run outside the flow, or become empty. Music in newly covered bars is not changed; differences there become own (E R-176). Music in uncovered bars is unchanged and simply no longer linked.

### 10.6 Pause (optional)
**SPEC-141-R-46** If the owner adopts pause (Q-141-04), `link.pause(follower)` MUST stop propagation to that follower without removing it (its marker drawn dimmed, §15), and `link.resume` MUST rebuild its correspondence and own marks by the link-time rule (E R-176), so that nothing changes on resume; the resume notice offers Re-sync. Until then, pause is not offered; unticking every category has the same effect on propagation.

---

## 11. Bars: insertion, deletion, moving, re-barring
*Inventory: ARR-067. Refines E R-109, R-110, R-116, R-191; uses M R-161, R-162, R-212.*

### 11.1 Inserting bars
**SPEC-141-R-47** With the normal form of R-09, bar insertion MUST behave as follows, with no command-specific work except the paused-state check:

| Where bars are inserted | Effect on a passage |
|---|---|
| before its first bar (including directly before it) | moves later; unchanged length (FB AG) |
| between its first and last bar | grows by the inserted bars (FB AF) |
| after its last bar (including directly after it) | unchanged |
| a passage starting mid-bar: before the bar holding its start | moves later |

When every passage of a group contains the insertion point (the usual δ = 0 case), all grow equally and stay fully linked; the new bars are empty (M R-045) in leader and followers alike, so they agree. Otherwise the group's rhythm becomes paused (§11.4).

### 11.2 Deleting bars
**SPEC-141-R-48** Bar deletion MUST clip passages (M R-161 `clip`, R-162 item 2) and then normalise (R-09): a deleted first bar moves the start to offset 0 of the first surviving bar of the passage; a deleted last bar moves the end to the end-of-bar anchor of the last surviving bar of the passage. Bars deleted wholly **before** a passage move it earlier, unchanged in length, and bars deleted wholly after it leave it unchanged (FB AF "deleting bars outside a link shifts it"; by construction of R-09) *(0.2, R10 m10)*. A passage wholly in the deleted bars is deleted and the group repaired (R-15; FB AF "deleting the whole passage removes the link"); its link record goes, as with any deletion of the music itself. Correspondence entries and marks of deleted elements go by R-08. If the passages end up with unequal durations, the rhythm becomes paused (§11.4).

### 11.3 Moving bars
**SPEC-141-R-49** Moving whole bars (E R-116; REQ "rearranged") MUST keep passages attached to bar IDs (M R-163, R-212 (c)):
- a passage wholly inside the moved bars moves with them;
- a passage partly inside the moved bars is clipped to the part that stays in place, as E R-116 says `[confirm]`, and the report names it;
- bars moved **into the middle** of a passage from elsewhere become part of it (the passage contains the bars between its start and end bars in the new order, M R-212 (c)), exactly as inserted bars would; differences there become own marks for every follower whose passage did not receive the same bars;
- bars **rearranged inside** a leader passage, when a follower passage's bars were not rearranged in the same way (δ ≠ 0), MUST be treated as a `rhythm` change of the leader over the rearranged span and propagated by E R-179 (follower notes move with their corresponding leader notes and keep their pitches), subject to own marks and refusals; if the follower does not sync `rhythm`, the follower's rearranged span is own-marked instead. Rearranging bars inside a **follower** only is a direct follower edit (R-33). *Reasoning:* otherwise the follower would silently stop agreeing with the leader (E INV-07). `[confirm]` (§20.3).

### 11.4 Rhythm paused and "Make the same length"
**SPEC-141-R-50** A group whose passages have unequal durations MUST be in the derived **rhythm paused** state (R-16; E R-191): `rhythm` and `durations` are not propagated; attachment categories continue through the correspondence. The markers show it (§15.2) and the Properties section explains it in plain words ("Trumpet 1's linked bars are now 2 bars longer than Trumpet 3's, so rhythm changes aren't copied. [Make the same length]").

**SPEC-141-R-51** `link.makeSameLength` MUST offer two methods, each one transaction:
- **"Insert the same bars in the other passages"** (E R-191): inserts (or deletes) bars at the corresponding relative positions in every other passage's region. The dialog MUST warn that bars are inserted or deleted in **every staff** at those places ("This adds 2 bars after bar 36 in the whole score");
- **"Link the following bars too"** (or "Stop linking the extra bars"): extends (or shortens) the shorter (or longer) passages' end anchors so all durations are equal, without inserting bars; newly covered music is own-marked as at link time. Refused if the extension would overlap another passage or pass the end of the flow.

`[owner]` Q-21-12 (E) and Q-141-10 decide which is offered first; until then both are offered and neither is preselected, except as R-104 requires.

**SPEC-141-R-104** *(added in 0.2, R10 M2)* **Make the same length never deletes music silently.** When the first method would **delete** bars, the dialog MUST state how many notes (rests excepted) the deletion removes in the whole score, naming the staves (up to three, then "and n more": "This deletes bars 37–38 in the whole score, removing 23 notes in Piano, Bass and Drum Set"), and MUST need an explicit confirmation whose default button is Cancel. If the bars to delete hold any note outside the group's own passages, that method MUST NOT be preselected and "Stop linking the extra bars" MUST be listed first. *Reasoning:* bar deletion is a whole-score operation (E R-110) that also removes the music of instruments that have nothing to do with the link. SPEC-021-R-191 should carry the same safeguard (§20.3 item 18).

### 11.5 Re-barring, meter changes, split and join, pickups, time-shifting
**SPEC-141-R-52** Commands that re-bar music without changing what sounds (time-signature changes, split and join bars, pickups, Regroup rhythms) MUST re-anchor passages by flow time (E R-008) and normalise them (R-09). Because sync categories are defined by sounding onsets and lengths (E R-174), a re-notation that changes no onset or length is **not** a rhythm change and propagates nothing. Commands that remove time inside a passage (pickup creation, bar shortening) clip it as R-48. Time-shifting edits inside a leader voice (insert or delete time, E §9.3) are rhythm changes, propagated within the passage only (R-30).

---

## 12. Copy, cut and paste
*Inventory: ARR-067, NOT-028 (links only). Refines E R-106.*

**SPEC-141-R-53** **Copy never copies a link.** A copied fragment MUST NOT carry link membership (M R-164 `drop`; FB AG "a pasted copy is not a second link"). Pasting into a **leader** passage is a leader edit and propagates; pasting into a **follower** passage is a direct follower edit and becomes own (R-33).

**SPEC-141-R-54** **A passage contained in a cut.** A passage is *contained* in a Cut when the cut's staves include its staff, the cut's voice filter includes all its voices, its time range lies inside the cut's span, and the filter includes notes and rests. Every contained passage MUST be removed from its group **before** the Cut's delete core runs, in the same transaction (with group repair, R-15), so that the rests the Cut leaves are not propagated from it and do not become own marks. Passages not contained are untouched by this rule; music cut from inside them is an ordinary edit (a leader edit propagates; a follower edit is own).

**SPEC-141-R-55** **Links move with cut and paste** (FB AG). When **every** passage of a group is contained in a Cut, the fragment MUST carry the group (E R-106): its categories; for each passage the fragment staff index, voices, and start and end relative to the fragment start; for each follower its categories, pitch relation, correspondence, own marks and guessed notes, expressed with fragment object IDs; and the cut group's ID as the **origin**. The payload is stored in SPEC-010's fragment package as part of SPEC-021's `editing` member, under `link` (E R-107) `[confirm]` (§20.4).

**SPEC-141-R-56** Pasting a fragment that carries a group MUST recreate the group on the pasted music, with fresh IDs (M R-164), when all of these hold; otherwise it pastes ordinary music and the report says why:
- the destination is the **same document** (decided as M R-217 requires, not by the identifier alone);
- **no live group** in the document has `restoredFrom` **or ID** equal to the payload's origin (the recreated group stores `restoredFrom`, R-03, §20.2 `[confirm]`); so the first paste restores the link, a second paste is ordinary music, undoing the first paste makes the next paste restore it again, and **undoing the Cut itself** (which brings the original group back under its own ID) makes every later paste ordinary music, so a pasted copy never becomes a second link *(ID condition added in 0.2, R10 M3; FB AG)*;
- the recreated passages satisfy R-10 and R-11 at the destination (e.g. no existing passage in those bars and voices).

For `times = n` and Repeat selection, only the first copy can restore the link. *Reasoning:* deciding "already pasted" from document data makes the rule deterministic, journal-safe and correct under undo, where a flag in the clipboard would not be (the clipboard is application state, SPEC-023).

**SPEC-141-R-57** A Cut that contains **some but not all** passages of a group MUST remove the contained ones (R-54, with leader promotion if needed) and carry no link (E R-106 `[confirm]`), and the report says so ("Trumpet 1's bars 5–8 were cut out of the link; Trumpet 2 now leads"). Cutting or moving **whole bars** with "Move bars" is not a clipboard operation and follows R-49.

**SPEC-141-R-58** Links are never carried between documents, into MusicXML or into images (§16).

---

## 13. Voices, parts, layouts and other features (lifting the earlier limits)
*Inventory: NOT-030, ARR-059; ENG-013 (interface). FB AG: "voice 1 only; full score only", to be lifted where feasible.*

### 13.1 Any voice
**SPEC-141-R-59** Links MUST work in any voices 1 to 8 (E R-192), with any ordered voice list (R-04, R-05): a voice-2 line may lead or follow; two passages may share a staff in different voices (e.g. Horn 2 in voice 2 following Horn 1 in voice 1 on a shared staff). Voices of a staff that are not in a passage's list are never read or changed by its link; when a command adds music in such a voice inside the passage's bars, nothing propagates, and the Properties section of the passage MAY note "Voice 3 in these bars isn't part of the link". *Feasibility:* the model already anchors passages to a voice set (M R-131) and propagation is per voice stream (E R-179), so no restriction remains.

### 13.2 Any layout
**SPEC-141-R-60** Linked music MUST behave the same whatever layout the edit is made in (full score, a part, a custom or combined part), because every layout shows the same shared music (M P1, R-114; E R-192). An edit in Trumpet 1's part propagates to Trumpets 2–4 even though they are not shown; the step report MUST mention followers outside the current layout the first time per session ("Also changed in Trumpets 2–4, which are linked"), and **every time** where R-105 applies *(0.2, R10 M4)*.

**SPEC-141-R-61** **Creating and managing links from a part** MUST be possible (lifting "full score only"): "Link to…" in a part picks targets on the staves shown by clicking, and any other staff from the list of R-21; Show (§15.5) for a staff not in the layout offers "Show in the full score". The legacy behaviour (a dialog explaining that links are set up in the full score, FB AL) is replaced, pending Q-141-03. *Feasibility:* links are music data, not layout data, so nothing ties creation to one layout; the only obstacle in a part is that other staves are not visible, which the list picker solves.

**SPEC-141-R-62** Markers MUST be drawn in every layout on the passages of the staves it shows (§15), naming the leading staff even when that staff is not in the layout. Layout-hidden staves keep their links; their markers are not drawn, and the Linked Passages panel still lists them.

### 13.3 Concert and transposed views
**SPEC-141-R-63** The view's pitch setting MUST NOT change any link behaviour (relations work on concert pitch, R-12). Descriptions of relations MUST use the words of R-11 in both views; `writtenInterval` is described in written terms in both.

### 13.4 Condensed staves
**SPEC-141-R-64** An edit on a condensed staff resolves to the real notes first (E R-004, R-192) and then propagates as usual. On a condensed staff the markers of both players' passages are drawn, each label naming its player ("Tpt 2 follows Tpt 1") `[confirm]` with SPEC-083. Condensing never creates, changes or reads links.

### 13.5 Instruments, players and staves
**SPEC-141-R-65** A follower whose player changes instrument inside its span (doubling) is refused at creation and in propagation where the instrument is inactive (R-25; E R-190). Changing a follower's instrument type keeps the link: `soundingInterval` and `scaleSteps` are unchanged; `writtenInterval` is recomputed from the new transposition at the next propagation (R-11). Deleting a staff, instrument or player deletes its passages and repairs the groups (R-08, R-15). Reordering players changes propagation order and nothing else.

### 13.6 Other commands writing music
**SPEC-141-R-66** Commands that write into several staves at once (Explode, Big Band Harmony apply, Realise chord symbols, paste across staves, scripts) MUST follow the ordinary rules: their writes into a leader passage propagate, their writes into a follower passage are direct edits (own). Where one command writes into both the leader and its followers, the follower writes are the command's own (own-marked) and propagation from the leader skips own elements (E R-185), so the command's result in the followers is what the command wrote. Big Band Harmony's preview SHOULD show the effect on linked followers `[confirm]` with SPEC-140.

### 13.7 Playback and scripts
**SPEC-141-R-67** Links MUST have no effect on playback: follower notes play as written. Link commands MUST be available to scripts (ARCH §8.3) with the same parameters and refusals; script edits propagate like any command.

---

## 14. Refusals and messages
*Inventory: ARR-066, BUG-035; E R-011, R-190, R-233.*

**SPEC-141-R-68** Every refusal MUST leave the document, selection and input state unchanged (M R-179; E INV-01), and MUST be shown as a plain-language message naming the staff by its displayed name, the place by bar number and beat as displayed, the reason, and what the user can do, with at most two action buttons. No IDs, internal names, codes, "δ", "correspondence" or category identifiers may appear (M R-158; ARR-066; L8). The codes below are internal (logs, tests, Report a Bug diagnostics).

**SPEC-141-R-69** The messages MUST be defined as message keys (SPEC-020-R-15) with at least these meanings; the wording is proposed and MAY be polished by the UI specification, keeping the content:

| Code | When | Proposed message | Actions |
|---|---|---|---|
| `L-NOT-PASSAGE` | Link to… with no range, or elements on several staves when R-20 item 2 is not adopted | "Select a passage in one instrument first (a range of bars or beats)." | — |
| `L-SEVERAL-FLOWS` | compound range (S R-08) | "This works on one flow at a time. Select music within one flow." *(0.3, A-XREF-2; review R10 m6: the message of SPEC-023's `S-ONE-FLOW`, R-08, so that every single-flow command refuses a compound range with one wording; 0.2 said "Links work within one flow. Select music within one flow."; final wording SPEC-094 `[confirm]`)* | — |
| `L-OVERLAP` | R-10 at creation, add, set range, make same length, restore on paste | "Trumpet 2 is already linked in bars 5–8. Unlink it there first, or choose other bars." | Show; Unlink |
| `L-PAST-END` | a follower would run past the end of the flow | "Trumpet 3 would run past the last bar. Add bars, or start the link earlier." | Add bars and link |
| `L-PITCH-KIND` | non-own relation on percussion or slash staff | "Drum Set can only follow the rhythm and markings, not pitches." | — |
| `X-INACTIVE-INSTRUMENT` | follower instrument not active (E R-011) | "In bar 30 Trumpet 2's player is holding the Flugelhorn, so its Trumpet staff can't be linked there." | Show |
| `X-VOICE-LIMIT` | (E R-011) | "Trumpet 2 already uses 4 voices in bar 6." | — |
| `X-LINK-REFUSED` (tuplet or grace note, own pitches; DN-29 default; E R-233) | new, changed or removed tuplet or grace group that would need guessed pitches | "Trumpet 3 can't follow this change: it has its own pitches, and the triplet in bar 5 would need notes Jubelle would have to guess. The change was not made. Unlink Trumpet 3, or change it first." | Unlink Trumpet 3; Show |
| `X-LINK-REFUSED` (structure; E R-190) | the follower has a tuplet, tremolo or grace group where the leader's old content did not | "Trumpet 3 can't follow this change: its bar 5 has a triplet where Trumpet 1 doesn't. The change was not made." | Unlink Trumpet 3; Show |
| `X-LINK-REFUSED` (barline; E R-190) | an atomic block would cross a follower barline | "Trumpet 3 can't follow this change: the triplet would cross its barline at bar 21." | Unlink Trumpet 3; Show |
| `X-LINK-REFUSED` (no guess; DN-31 alternative only) | a new follower note would need a pitch | "Trumpet 3 can't follow this change: the new note in bar 6 would need a pitch Jubelle would have to guess." | Unlink Trumpet 3; Show |
| `X-RANGE-LIMIT` | a relation pushes a pitch out of range (R-12) | "Trombone 2 can't follow: the note in bar 9 would be below the lowest possible pitch." | Change pitch setting |
| `L-PAUSED` | rhythm Re-sync while paused (R-39) | "Rhythm can't be copied while the linked passages have different lengths." | Make the same length |

**SPEC-141-R-70** Non-blocking **reports** (shown as a brief notice and kept in the undo step's details, E R-012) MUST cover at least: a follower skipped because of own notes (E R-185: "Trumpet 3 kept your own notes in bar 5 and didn't follow this rhythm change"); guessed pitches (E R-180: "3 notes in Trumpet 3 were given pitches by following Trumpet 1's motion; please check them"); spanners, ties or markings not copied (counts, E R-182, R-30); leader promoted (R-15); link removed (R-15); rhythm paused (R-50); link not restored on paste (R-56); followers outside the layout changed (R-60). A command MUST NOT show more than one notice; several items are combined ("Trumpet 3: kept your own notes in bar 5; 1 slur not copied").

**SPEC-141-R-105** *(added in 0.2, R10 M4)* **Removed follower notes are always reported.** Whenever propagation removes a sounding follower note or replaces it by a rest or by another note (SPEC-021-R-179, R-181; R-49), the command's notice MUST say so with a count per follower ("Also removed 3 notes in Trumpet 2 and 3 in Trumpet 4, which follow Trumpet 1"), every time, whether or not those staves are shown in the current layout, and the undo step's details MUST list the places (bar and beat). Pitch changes by a non-`own` relation are reported as "changed", not "removed". *Reasoning:* this is how the feature is meant to work, but music the owner cannot see must not disappear without a word.

---

## 15. What is drawn on screen (and never printed)
*Inventory: ARR-062, ARR-063, ARR-064, ARR-065, ARR-066; ENG-055. FB F (D5), FB Y, FB AE, FB AF, FB AL.*

### 15.1 Never printed, never in layout
**SPEC-141-R-71** Every marker (brackets, icons, labels, dots, "please check" marks, highlights, previews) MUST be emitted only on a **never-printed layer** of the display list (ARCH §5.7, ARCH-R-28) and MUST therefore be absent from printing, print preview, PDF, SVG, PNG, Copy as image (S R-112), video export and every interchange format (FB AG "never printed"; ARR-062).

**SPEC-141-R-72** Markers MUST NOT take part in layout: they are drawn over the laid-out page, are not obstacles for collision avoidance or magnetic layout (FB AA; ENG-055), and showing, hiding, creating or removing links MUST NOT change any position of any printed item. Link commands produce change summaries with no dirty layout scope for the printed layers (M R-176).

### 15.2 Brackets and labels
**SPEC-141-R-73** For every passage on a staff shown in the current view, the application MUST draw, when "Show linked passages" is on:
- a thin **bracket** above the staff spanning the passage's horizontal extent, broken at system and page ends with an open end and continued on the next system;
- a **link icon** at its start (FB Y);
- a short **label**: on a follower, the leading staff's short name ("follows Tpt 1"); on the leader, the followers ("leads Tpt 2, 3, 4", abbreviated as "leads 3 staves" when longer than about 24 characters) `[owner]` Q-141-01; the voices when the passage is not simply the staff's voice 1 ("voice 2");
- one **colour per group**, chosen from a small palette so that neighbouring groups differ, plus a difference in line style (solid for the leader, a lighter line for followers) so that colour is not the only cue;
- for a group with **rhythm paused**, a dashed bracket and a pause symbol on every passage; for a paused follower (if adopted), a dimmed bracket.

Labels MUST NOT overlap music on screen to the point of hiding it; they MAY be drawn semi-transparently over it and are shown in full on hover. They MUST use the score's interface font, not the music font, and MUST NOT scale with the music when the user zooms beyond the readable range (a minimum on-screen size of about 9 px).

### 15.3 Dots and "please check" marks
**SPEC-141-R-74** Each own-marked element MUST show a small **magenta dot** next to it in editing views (FB AE, ARR-065): beside the notehead (or rest) for events and notes, beside the marking for attachments, at the start for spanners. Each guessed note MUST show a distinct **"please check" mark** (proposed: a small magenta ring around the dot position, i.e. a ring rather than a filled dot, so it differs by shape) `[owner]` Q-141-05. Both are hidden with "Show linked passages" off, and both MAY be hidden separately ("Show your own notes" and "Show pitches to check", default on).

### 15.4 Selecting, hovering, Properties and right-click
**SPEC-141-R-75** Hovering a bracket MUST highlight the other passages of its group in the view. Clicking a bracket MUST select the passage as a single selection of a link marker (S filter category 15); Delete with a follower's marker selected MUST unlink that follower (one undo step), and with the leader's marker selected MUST ask "Remove the whole link?" `[confirm]` with SPEC-023 (§20.5). *(0.3, A-XREF-2)* SPEC-023 v0.3 R-165 cites this rule for single and list selections of a marker (which the filter never removes, SPEC-023-R-33); a **range** Delete is R-107's.

**SPEC-141-R-107** *(added in 0.3, A-XREF-2; SPEC-023 review R9 M5 and §2.9 item 2, SPEC-023-R-165, SPEC-023 C-13)* **A range Delete and links.** Linked-passage markers are an **opt-in** category of the selection filter (SPEC-023-R-165, category 15). With the default filter ("All music"), a range Delete removes music only: every passage in the range stays linked, and the deletion is an ordinary edit of linked music (in a leader it propagates, with R-105's report; in a follower it is a direct follower edit, R-33). Only when the user has turned category 15 on, a range Delete MUST also remove from their groups the passages the range takes in, in the same transaction, followed by group repair (R-15: a removed leader passage promotes the next follower; a group left with no follower is removed), and the step report names each link changed. Only link records are removed by this rule: the music is deleted exactly as far as the Delete itself deletes it (R-106, INV-15). The default filter is the default of owner question DN-38 (SPEC-023 Q-23-16), which stays open. `[confirm]` (C-141-08): (a) which passages a range takes in: proposed, those *contained* in it as R-54 defines for a Cut (staff, all voices and whole time range inside the selection); (b) whether they leave their groups **before** the Delete core runs, as R-54 does for a Cut, so that the rests left behind are neither propagated nor marked own (proposed); this needs SPEC-021-R-005's step 0, which names only the Cut, to name a range Delete with category 15 on as well (§20.3 item 19).

**SPEC-141-R-76** The **Properties section** "Linked passage" (ARR-064; FB T "what it follows or leads, what is copied, Re-sync, Unlink") MUST appear when a link marker, or any element inside a passage, is selected, showing:
- "Follows Trumpet 1, bars 5–8" or "Leads Trumpets 2, 3 and 4, bars 5–8" (in a part, the same text);
- "What follows": the ticks of R-27 for this follower, with "Same as the link" (inherit) as the first choice; on the leader, the group's ticks;
- "Pitches": the relation (R-11);
- counts with actions: "Your own: 6 notes, 1 marking [Re-sync]", "Pitches to check: 3 [Accept]";
- the paused explanation and "Make the same length" when the rhythm is paused;
- buttons Re-sync, Unlink, Show, and on the leader "Remove link".
No internal text (ARR-066).

**SPEC-141-R-77** The **right-click menu** MUST offer: on a selection, "Link to…" (FB F, ARR-063); on a marker or an element inside a passage, Re-sync, Unlink, Show linked passages, and on a dot "Re-sync this note" or on a guessed note "Accept this pitch".

### 15.5 Show and the Linked Passages panel
**SPEC-141-R-78** **Show** (FB AL) MUST tint the bars of every passage of the group in the current view for a short time (until the next click or Esc), scroll to the leader, and, if a passage is not in the current layout, offer "Show in the full score".

**SPEC-141-R-79** The **Linked Passages panel** ("All linked passages…", FB AE, AF) MUST list every group of the document by flow and position: the leader (staff, bars, voices), each follower (staff, bars, what follows, pitches, own count, pitches to check, paused), and the rhythm-paused state; with Show, Re-sync, Unlink and Remove link for each row, a filter by instrument, and live updates after each commit. It MUST open in ≤ 100 ms with 500 groups (§18). Menu placement: with the arranging tools (FB T: "Linked passages" among the arranging commands) `[confirm]` with the menu specification.

### 15.6 View setting and accessibility
**SPEC-141-R-80** "Show linked passages" MUST be a view setting (View menu), on by default, remembered per user (not stored in the score, since it is not music) `[confirm]`.

**SPEC-141-R-81** Accessibility: the accessible description of an element inside a passage MUST include its role ("linked, follows Trumpet 1"), "your own" and "pitch to check" where they apply; every marker action MUST be reachable from the keyboard (the Properties section and the panel suffice); markers MUST NOT rely on colour alone (R-73, R-74).

---

## 16. Saving, reopening, recovery and interchange
*Inventory: ARR-067 ("links remain intact when saving, closing, and reopening").*

**SPEC-141-R-82** Groups, passages, followers, correspondence, own marks, guessed notes and `restoredFrom` MUST be saved in the flow's file part (SPEC-010 `score/flows/<flowId>/flow.json`, "linked-passage groups") as SPEC-010-R-19 objects, with reference members named by SPEC-010-R-21 (`staffId`, `leaderEventId`, `followerEventIds`, `elementId`, `noteIds`). Proposed schema kind names: `linkGroup`, `linkPassage`, `linkFollower` `[confirm]` with SPEC-010 (§20.4).

**SPEC-141-R-83** Save then reopen MUST reproduce every link exactly (canonical equality, M R-208), including own and guessed marks (FB AG "hand-edited target notes are remembered across save and reopen") and IDs (M R-216).

**SPEC-141-R-84** Link changes and propagated edits are ordinary primitives in the transaction, so the journal and crash recovery restore them with the edit (SPEC-020); nothing link-specific is journalled.

**SPEC-141-R-85** Export to MusicXML, MIDI, audio, PDF and images MUST write the music only; links are not exported (MusicXML has no element for them) and imports create none. A score created from a template keeps the template's links (they are document data).

---

## 17. Editing-level invariants
In addition to SPEC-141-INV-01 to INV-07 (§6.8), SPEC-001's invariants and SPEC-021-INV-01 to INV-12, every committed transaction MUST satisfy:
- **SPEC-141-INV-08 Linking changes no music.** `link.create` with `keep`, `link.addFollowers` with `keep`, `link.setCategories`, `link.setPitchRelation`, `link.unlink`, `link.delete`, `link.acceptGuesses`, `link.pause`, `link.resume` and `link.setRange` leave the canonical dump of all music (everything except link data) unchanged.
- **SPEC-141-INV-09 One step.** Every propagated change is in the transaction of the command that caused it (E INV-01, L5).
- **SPEC-141-INV-10 Own is safe.** No propagation changes an element in its own-marked categories, or a category recorded on its host by R-14 (E R-185).
- **SPEC-141-INV-11 Own pitches stay.** With `own`, no propagation changes the pitch of a follower note that existed before the command and keeps a correspondence (R-29).
- **SPEC-141-INV-12 Never printed.** No display-list item on a printing or export back-end comes from the link layer (R-71).
- **SPEC-141-INV-13 Layout-neutral.** For any document, the layout of printed layers with "Show linked passages" on equals the layout with it off, and equals the layout of the same music with all link data removed (R-72).
- **SPEC-141-INV-14 Agreement.** SPEC-021-INV-07 (link consistency) holds, with the boundary rules of R-30.
- **SPEC-141-INV-15 No silent loss.** *(0.2, R10)* A committed transaction of a link command not listed in R-106 as writing music removes or changes no note, rest or marking; and every committed transaction whose propagation removed or replaced a sounding follower note carries the report of R-105 with the right counts.

---

## 18. Performance and quality targets
Measured as SPEC-021 §22 measures (reference machines of ARCHITECTURE §9.2 `[owner]`, release build, RD-1 and RD-2 of SPEC-001-R-189); "command time" excludes layout and repaint.

| ID | Operation | Document | Target |
|---|---|---|---|
| **SPEC-141-R-86** | note entry in a 4-bar leader with 1 and with 3 followers (B-LINK) | RD-2 (command share); BB-18×200 (end to end, as PB-145) *(0.2, R10 m4)* | command share ≤ +0.5 ms per follower p95 (E R-206); end to end ≤ PB-001 + 2 ms p95 (SPEC-900 PB-145) |
| **SPEC-141-R-87** | `link.create` (`keep`), 8-bar passage, 3 followers | RD-2 | ≤ 10 ms p95 |
| **SPEC-141-R-88** | `link.create` (`copyLeader`), 64-bar passage, 7 followers | RD-2 | ≤ 60 ms p95 |
| **SPEC-141-R-89** | Re-sync of one 64-bar follower | RD-2 | ≤ 30 ms p95 |
| **SPEC-141-R-90** | any command touching no passage, in a document with 1 000 groups | RD-1 + links | link overhead ≤ 20 µs p95; with no links ≤ 5 µs |
| **SPEC-141-R-91** | insert one bar at bar 10, all staves, with 500 groups | RD-1 + links | within 10% of the time without links (anchors need no work, R-47) |
| **SPEC-141-R-92** | open a score with 500 groups × 3 followers × 16 bars | RD-1 + links | ≤ 100 ms added to open; ≤ 8 MB added memory |
| **SPEC-141-R-93** | draw markers for a page with 50 visible passages | RD-2 | ≤ 1 ms per frame added; toggling "Show linked passages" triggers no layout job |
| **SPEC-141-R-94** | open the Linked Passages panel with 500 groups | RD-1 + links | ≤ 100 ms |

**SPEC-141-R-95** These targets MUST be in the automated benchmark suite (B-LINK, extended with the cases above), gated as ARCH-R-44 requires; R-87 to R-94 are new rows for SPEC-900 v0.2 `[confirm]`.

---

## 19. Test obligations
Levels as SPEC-901 v0.2 (its R-225 row covers the trumpet example; the other cases are to be placed `[confirm]`). Every requirement and invariant of this specification MUST be linked to at least one test in the implementation repository's register (as M R-207).

**SPEC-141-R-96** **Golden tests** (canonical dumps, M R-208), at least:
1. **The owner's example** (REQ): four bars of Trumpet 1 with Trumpets 2–4 holding their own pitches and octaves; link with all categories; change the rhythm of Trumpet 1 (split a quarter into two eighths, join two eighths, turn a note into a rest, add a new note where a rest was); expected followers keep pitches and octaves, take the rhythm, and the guessed pitch (DN-31 default) is marked; one undo step restores all four staves exactly. *(0.2, R10 m11)* Run under each of the four combinations of the DN-29 and DN-31 switch (R-31), with the expected result for each (refusal message, or guessed and marked pitches).
2. Each command of R-18 with each parameter value, including `initialContent` = `keep`, `matchRhythm`, `copyLeader` on empty and non-empty followers.
3. Each pitch relation, including `writtenInterval` between B♭ trumpet and E♭ alto and after changing the follower's instrument type; out-of-range refusal.
4. Each refusal of §14 (document unchanged, message text, no IDs) and each report of R-70.
5. The bar-operation matrix of §11: insertion before, at the start, inside, at the end and after a passage, for δ = 0 and δ ≠ 0, mid-bar starts; deletion of first, last, inner and all bars of leader and follower, and of bars before and after a passage (*0.2, R10 m10*); moves of whole passages, partial passages, bars into a passage, bars rearranged inside a leader only; time-signature change across a passage; pickups; paused state and both make-same-length methods.
6. Cut and paste: copy-paste (ordinary music), cut of a whole group pasted once (restored), pasted twice (second ordinary), paste undone then pasted again (restored), cut of part of a group (promotion, no payload), restore refused by overlap, paste into leader (propagates) and follower (own); *(0.2, R10 M3)* cut of a whole group, Undo of the cut, then paste (ordinary music, no second link), and the same after redo and after recovery from the journal.
11. *(0.2, R10)* Safeguards: `copyLeader` and `matchRhythm` on a target with notes (R-103: counts, Cancel default, nothing changed on Cancel); make-same-length deleting bars that hold notes in unrelated staves (R-104); a leader deletion in a part propagating to followers not shown (R-105: counts every time, not only the first time per session); unlink and remove link leave every note (R-106, INV-15).
7. Voices: leader in voice 2; two passages sharing a staff in voices 1 and 2; music in an unlinked voice inside the bars.
8. Layouts: edits in a part propagating to staves not in it; link created from a part with the list picker; markers in a part naming a leader outside it; hidden staves.
9. Boundary rules of R-30 (ties and slurs leaving the passage, crossing follower events).
10. Group repair: leader deleted by bar deletion, by staff deletion, by cut; last follower removed.

**SPEC-141-R-97** **Property-based tests** (as E R-222 and R-225, Claessen and Hughes), on random documents with 1–4 groups of 1–4 followers, random relations, δ = 0 and δ ≠ 0, random voices, random own marks, and random command sequences from every command of SPEC-021 and R-18, under each setting of the R-31 switch *(0.2, R10 m11)*: after each command, SPEC-141-INV-01 to INV-15 and SPEC-021-INV-07 hold; undo and redo are exact; refused commands change nothing; save and reload give canonical equality (R-83); the passage index equals one rebuilt from scratch (R-16).

**SPEC-141-R-98** **Metamorphic tests:** link then unlink leaves the music identical (INV-08); link with `keep` then Re-sync equals `createAndMatch`; inserting n bars before every passage of a group then deleting them restores the document; the same edit in a part and in the full score gives the same document.

**SPEC-141-R-99** **Rendering tests:** for random linked documents, the PDF and print display lists contain no item from the link layer (INV-12), and the printed-layer display list is identical with markers on, off, and with link data removed (INV-13); Copy as image contains no marker.

**SPEC-141-R-100** **Message lint:** every message key of §14 rendered with sample parameters contains no digit sequences that are IDs, no internal codes or category identifiers (ARR-066, BUG-035), in every shipped interface language.

**SPEC-141-R-101** **Benchmarks** for §18 (R-95).

**SPEC-141-R-102** **Owner hands-on checklist** (FB AL format: where to find it, what to do, what you should see, what would be wrong, pass/fail, notes), at least: the trumpet example; Link to… by clicking staves and with a multi-staff selection; ticking and unticking categories later; a hand edit in Trumpet 3 showing the dot, then Re-sync; a guessed pitch mark and Accept; the tuplet refusal message; inserting and deleting bars around and inside a link; cut and paste of a linked passage; save, close and reopen; print and PDF showing no markers; working in a part.

---

## 20. Answers to other specifications' `[confirm]` items, and changes requested

### 20.1 Answers to SPEC-021 (C-21-03) and SPEC-023 (C-13)
| Item | Answer |
|---|---|
| E R-173 (a) commands | R-18 (adds `addFollowers`, `acceptGuesses`, `makeSameLength`, optional `setRange`, `pause`, `resume`; parameter `initialContent`) |
| E R-173 (b) "pitch guessed" mark | yes: a stored per-follower set of note IDs, `guessedNotes` (R-05), with the rules of R-36; requested from SPEC-001 (§20.2) |
| E R-173 (c) "rhythm sync suspended" | agreed: derived, not stored (R-16, R-50); shown as "rhythm paused" |
| E R-175 one element, one passage | agreed: R-10 and INV-03 |
| E R-106 link payload of cut fragments | R-54 to R-57, with the `restoredFrom` rule for "pasted once" |
| E R-116 passages partly inside moved bars | agreed (clip), R-49; with the additions of R-49 for bars moved into or rearranged inside passages |
| S R-127 / C-13 accepted selections | R-20; *(0.3, A-XREF-2)* the voice set handed over by S R-127 (R-20 items 1 and 3); a range Delete with filter category 15 on: R-107; criterion C24's terms: §20.5; the several-flows refusal uses S `S-ONE-FLOW` (R-69) |

### 20.2 Requested of SPEC-001 `[confirm]`
1. R-131: passages hold an **ordered voice list** (not a set) so voices map by index; follower `categories` may be `inherit`; add `guessedNotes`; own marks carry **protected categories**; add the optional `restoredFrom` on groups and the optional `paused` on followers (Q-141-04); replace the per-follower "linked/unlinked" state by removal (R-07).
2. R-131 pitch relations: add `writtenInterval` (R-11); rename `independent` to `own` or keep `independent` as the stored name (naming only).
3. R-085: drop the "linked passage" spanner row, or mark it as range semantics only (R-06; review R1 m7).
4. INV-047: add SPEC-141-INV-01 to INV-07, or cite them.
5. R-161 table: add the policies of R-08 for the link fields.
6. R-132 and Q-05 unchanged (owner).

### 20.3 Proposed refinements of SPEC-021 `[confirm]`
1. R-19: writes by link commands are not direct follower edits and do not propagate (E R-186, R-177).
2. R-14: deleting a synced marking in a follower records the category on its host (E R-186, R-182).
3. R-20 item 1: leader voices when several voices hold music (E R-175 "default voice 1").
4. R-30: passage-boundary rules (E R-178).
5. R-43: re-ticking a category own-marks the differences that arose meanwhile (E R-189).
6. R-49: bars moved into a passage, and bars rearranged inside a leader only (E R-116, R-191).
7. R-51: a second make-same-length method that changes link ranges instead of inserting bars (E R-191).
8. R-54: contained passages leave their group before the Cut's delete core (E R-106).
9. R-15 item 3: the report when a promoted leader's followers had non-`own` relations (E R-188).

*Added in 0.2 by review R10 (M5); each `[confirm]`; "change" says which side should change:*

10. R-07, R-40: unlinking removes the follower's link record instead of setting it "unlinked" (E R-188); music kept in both. Change: SPEC-021-R-188 wording.
11. R-23 `copyLeader`: a third start option (E R-176 has `keep` and `createAndMatch` only), with the safeguard of R-103. Change: SPEC-021-R-176 adds it, or SPEC-141 drops it if SPEC-021's reviewers object.
12. R-25 "Add bars and link" where E R-175 refuses a follower past the end of the flow (the refusal stays when the action is declined). Change: SPEC-021-R-175.
13. R-56 "restore once" decided from document data (`restoredFrom` or ID); after the restored group is removed, or the first paste undone, a later paste restores again, whereas E R-106 says every later paste is ordinary music. Change: SPEC-021-R-106 adopts SPEC-141's rule (deterministic and journal-safe).
14. R-12 refusal `X-RANGE-LIMIT` when a pitch relation pushes a note out of range (E R-183 silent). Change: SPEC-021-R-190 lists it.
15. R-15 item 1 also discards the promoted follower's guessed marks, with a report (E R-188 names own marks only). Change: SPEC-021-R-188.
16. R-38 confirmation before a Re-sync replaces own music; R-39 Re-sync refuses `rhythm`/`durations` while rhythm is paused (E R-187 silent on both). Change: SPEC-021-R-187.
17. R-11 `writtenInterval`, a fourth pitch relation (E R-183 knows transpose and diatonic shift). Change: SPEC-021-R-183 applies it through SPEC-141-R-12.
18. R-104: the deleting variant of "Make the same length" asks with counts (E R-191 has no safeguard); R-105: removed follower notes reported every time (E R-179 has no such report); R-54's removal of contained passages is a pre-step before E R-005 step 1. Change: SPEC-021-R-191, R-179 (or R-012) and R-005.

*Added in 0.3 (A-XREF-2); `[confirm]`:*

19. R-107 (b): with filter category 15 on, the passages a range Delete takes in leave their groups before the delete core, as R-54's Cut pre-step. Change: SPEC-021-R-005 step 0 names this case too. *(0.4, R16: done in SPEC-021 v0.6; part (a), which passages, stays open.)*

### 20.4 Requested of SPEC-010 `[confirm]`
Schema kind names `linkGroup`, `linkPassage`, `linkFollower` and their members (R-82); the `link` sub-member of SPEC-021's `editing` member of `fragment/provenance.json` (R-55; E C-21-02).

### 20.5 Requested of SPEC-023 `[confirm]` (Draft)
Filter category 15 covers link markers as defined here; criterion C9 "under spanner … linked passage" also accepts "leader / follower"; new Find and Select criteria "your own" and "pitch to check" (R-36); Delete on a selected marker unlinks (R-75).

*Status in 0.3 (A-XREF-2; review R10 m7):* SPEC-023 v0.2 (Reviewed (agent)) already has these criteria as **C24** ("in a linked leader", "in a linked follower", "marked 'your own'", "marked 'please check'"; text-form keywords `leader`, `follower`, `your own`, `please check`), answered by R-17; so no new criterion is asked, and C9 keeps "linked passage" as a spanner kind only. The terms are this specification's: "your own" for an own mark and "please check" for a pitch-guessed mark (§4); the Find and Select dialog shows them with the on-screen words of R-76 ("Leads", "Follows", "Your own", "Pitches to check"), SPEC-023 v0.3 C24. Filter category 15 is opt-in (SPEC-023-R-165); a range Delete with it on: R-107; Delete on a selected marker: R-75, cited by SPEC-023-R-165. The several-flows refusal is SPEC-023's `S-ONE-FLOW` (R-69).

### 20.6 SPEC-900, SPEC-901, UI specifications `[confirm]`
SPEC-900 adopts R-86 to R-94 (PB-145 already matches R-86); SPEC-901 places R-96 to R-102 in its levels; SPEC-094 and SPEC-096 lay out the Properties section, the Link dialog and the panel from §15; SPEC-083 confirms R-64; SPEC-140 confirms R-66.

---

## 21. Open questions

### 21.1 For the owner `[owner]`
Each has a proposed answer used meanwhile; nothing here is decided until the owner says so.
- **DN-18 / SPEC-001 Q-05 / E Q-21-12** ~~(kept open)~~ *(0.4, R16: the first question is answered by the owner, OD-901: an edit in a following staff stays there and is marked as your own, R-32; the bar-insertion part of E Q-21-12 stays open)*: should an edit made directly in a **following** staff go back to the leader and the others? Proposed: no; it stays in that staff and is marked as your own (R-32). Also: when bars are inserted inside only one of several linked passages at different places, should the others grow too? Proposed: no; rhythm copying pauses and Jubelle offers a one-step fix (R-50, R-51).
- **DN-29 / E Q-21-25** (kept open): a new **triplet or grace notes** in the leader, when a following staff has its own pitches: refuse with a message, as in the version you tested (proposed default), or add them with guessed pitches marked for checking (R-31).
- **DN-31 / E Q-21-13** (kept open): a **new note** in the leader where a following staff has no note: give it a guessed pitch that moves with the leader, marked "please check" (proposed default), or refuse the change as the tested version did (R-31, R-35).
- **Q-141-01** The bracket label on the **leading** passage: "leads Tpt 2, 3, 4" (proposed), only the link icon, or the leader's own name? (R-73)
- **Q-141-02** When a following staff is **empty** in the linked bars, should the Link dialog preselect "Fill with the leading staff's notes" instead of "Leave the music as it is"? Proposed: ask, but keep "Leave as it is" preselected as in the tested version (R-24).
- **Q-141-03** Linking **from a part**: allow it, with a list of staves to pick from (proposed, R-61), or keep the tested behaviour (a message that links are made in the full score)?
- **Q-141-04** Do you want **"Pause following"** for a staff (stop copying for a while without unlinking)? Proposed: not offered unless you want it; unticking everything has the same effect (R-46).
- **Q-141-05** The look of the **"please check"** mark for guessed pitches: a small magenta ring (proposed), a different colour, or a question mark? (R-74)
- **Q-141-06** When the leading staff is unlinked and the next staff becomes the leader, other staves that followed "an octave lower" (for example) keep that setting, now relative to the new leader. Keep it (proposed, with a notice) or reset them to "own pitches"? (R-15)
- **Q-141-07** Do you need links **between movements (flows)** or between different scores? Proposed: not in this version.
- **Q-141-08** **"Link these staves"**: selecting the same bars in several staves and linking them in one step, the top staff leading (proposed, R-20 item 2). Wanted?
- **Q-141-09** Should **Re-sync** ask before replacing your own notes (proposed: yes, except for a single dot) (R-38)?
- **Q-141-10** "Make the same length": insert the same bars in the other passages (changes the whole score at that place) or extend the link over the following bars (changes only the link)? Proposed: offer both, neither preselected (R-51).

### 21.2 Items to confirm with other specifications `[confirm]`
- **C-141-01** SPEC-001: §20.2.
- **C-141-02** SPEC-021: §20.3; and that SPEC-021 R-173's "SPEC-141 (not yet written)" references are updated to this document.
- **C-141-03** SPEC-010: §20.4.
- **C-141-04** SPEC-023 (Draft): §20.5, and R-20 as the answer to its C-13. *(0.3, A-XREF-2: SPEC-023 is Reviewed (agent), v0.3, and agrees on R-20, C24 and the several-flows message; what stays open is C-141-08.)*
- **C-141-05** SPEC-900 and SPEC-901 (Draft): §20.6.
- **C-141-06** SPEC-083 (condensed staves, R-64), SPEC-140 (Big Band Harmony preview, R-66), SPEC-094 and SPEC-096 (UI layout of §15), the menu specification (panel placement, R-79), the accessibility specification (R-81).
- **C-141-07** R-80: whether "Show linked passages" is a per-user view setting or per window.
- **C-141-08** *(0.3, A-XREF-2; 0.4, R16: part (b) adopted by SPEC-021 v0.6 R-005 step 0; part (a) open)* R-107: (a) which passages a range Delete with filter category 15 on takes in (proposed: those contained, as R-54); (b) their removal before the delete core, which needs SPEC-021-R-005 step 0 to cover this case (§20.3 item 19).

---

## 22. Change log
| Version | Date | Author | Change |
|---|---|---|---|
| 0.1 | 5 Dec 2026 | Fresh specification agent (session `2026-12-01-A-SPEC-141-linked-passages.prompt.md`, launched 5 Dec with the coordinator's note on SPEC-021 v0.3) | First draft. Builds on SPEC-021 §19 without changing it; proposed refinements listed in §20.3. Owner questions DN-18 (Q-05), DN-29 and DN-31 kept open with their defaults. |
| 0.2 | 5 Dec 2026 | Review R10 (fresh agent, `reviews/SPEC-141-review-R10.md`) | Applied all Majors: M1 new R-103 (start options that overwrite a follower's notes ask first, with counts); M2 new R-104 (make-same-length never deletes bars with music without counts and confirmation); M3 R-56 (no restore when the cut group is live again: a pasted copy is never a second link); M4 new R-105 (follower notes removed by propagation reported every time), R-60 amended; M5 §20.3 items 10–18. Applied Minors m1 (R-07, R-40, R-42 wording; new R-106 and INV-15; §0 item 9), m2 (guessed marks: "Select them" on unlink and promotion), m3 (header: SPEC-900/901 v0.2), m4 (R-86 documents), m10 (R-48 deletion outside a passage), m11 (tests under every DN-29/DN-31 setting). Open Minors m5–m9, m12–m14 (see the review). DN-18, DN-29, DN-31 still open with their defaults. Status: Reviewed (agent). |
| 0.3 | 6 Dec 2026 | Consistency revision, session A-XREF-2 (fresh agent) | Agreement with SPEC-023 v0.2/v0.3 requested by review R9 of SPEC-023 (§2.9, §3; SPEC-023 C-13) and review R10 (m6, m7), nothing else: R-20 items 1 and 3 choose the leader voices from the voice set SPEC-023-R-127 hands over (filter-allowed voices holding events; for a list, its events' voices; R9 m15); new **R-107**: a range Delete leaves links alone unless filter category 15 is on, and then removes the passages it takes in from their groups with group repair, music deleted only as the Delete deletes it (R9 M5; default of DN-38, which stays open), with `[confirm]` C-141-08 and §20.3 item 19 for which passages and the pre-step in SPEC-021-R-005; R-69 `L-SEVERAL-FLOWS` uses SPEC-023's `S-ONE-FLOW` message (R10 m6); R-17 and §20.5 cite SPEC-023's criterion C24 and its terms ("leader", "follower", "your own", "please check"), so no new criterion is requested (R10 m7); R-75 notes that SPEC-023-R-165 cites it; header and §20.1 updated. Old wording kept in the notes. Numbering unchanged apart from the new R-107 and C-141-08. Status stays **Reviewed (agent)**: the changes are confined to the cross-reference items assigned to A-XREF-2. |
| 0.4 | 9 Dec 2026 | Combined re-review R16 (fresh agent; OD-904; `reviews/CONSISTENCY-review-R16.md`) | Follow-ups only: the owner's decision OD-901 applied (SPEC-001 Q-05: edits in a follower stay local) in §0, R-32 (pending wording struck) and §21; §20.3 item 19 and C-141-08 (b) marked done in SPEC-021 v0.6 R-005 step 0, (a) still open; header: SPEC-001 is v0.4, Approved (owner) (R16 A-09). Numbering unchanged. Status stays **Reviewed (agent)**. |

---

## Appendix A: Traceability

### A.1 Inventory items → this specification
| Item | Where |
|---|---|
| NOT-030 Linked musical passages | whole document |
| ARR-059 select a passage and link it; different pitches, octaves, transpositions, instruments | §6.4 (R-11), §7, §13 |
| ARR-060 edits propagate by chosen types; all or selected | §8 (R-27, R-28), §10.4; algorithm E §19.4 |
| ARR-061 unlink individually; never overwrite independent differences | §6.5, §9, §10.1, INV-10, INV-11 |
| ARR-062 bracket with link icon and leading staff's name, never printed | §15.1, §15.2, INV-12 |
| ARR-063 right-click Link to…, targets picked in the score; Re-sync, Unlink | §7.2, §7.3, R-77 |
| ARR-064 Properties section | R-76 |
| ARR-065 "your own" dots | R-33, R-74 |
| ARR-066 no technical text | R-68, R-69, R-100, L8 |
| ARR-067 survive save/reopen and inserted, deleted, rearranged bars | §6.3, §11, §12, §16 |
| BUG-035 | as ARR-066 |
| ENG-055 markers take no part in magnetic layout | R-72, INV-13 |
| NOT-028 (links in cut, copy, paste) | §12 |
| ENG-013 (parts, interface) | §13.2 |

### A.2 Owner requirements (REQ Linked) → this specification
| REQ bullet | Where |
|---|---|
| select a passage in one instrument and link it to one or more others | §7 |
| different pitches, octaves, transpositions, instrument assignments | R-11, R-29, §13.5 |
| edits propagate | §8; E §19.4 |
| define which types synchronise; all or only selected | R-27, R-28, R-43 |
| unlink individual passages | §10.1, §10.2 |
| no unexpected overwrite of independent differences | §6.5, §9, INV-10, INV-11 |
| visually identifiable | §15 |
| intact after save, close, reopen | §16 |
| measures inserted, deleted or rearranged | §6.3, §11 |
| the trumpet example | R-96 item 1, R-102 |

### A.3 Screened behaviour (FB AF, AG, AL) → this specification
| Behaviour | Where |
|---|---|
| Link to… → pick targets → tick what to sync | §7 |
| copied in the same undo step; targets keep pitches and octave | R-28, R-29, INV-09 |
| own notes skipped by syncing; Re-sync brings them back | §9 |
| bracket and icon never printed; Linked Passages panel | §15 |
| insert outside shifts, inside extends; delete whole passage removes the link | §11 |
| linking changes nothing at first | R-23, INV-08 |
| options changeable after linking | R-43 |
| unlinking one leaves the others; unlinking the leader makes the next staff lead | R-40, R-41, R-15 |
| shrink with deleted bars; move with cut-and-paste; pasted copy is not a second link | R-48, §12 |
| own notes remembered across save and reopen | R-83 |
| tuplet and grace-note changes refused with a message | R-31, R-69 |
| never printed | R-71, INV-12 |
| limits voice 1 only and full score only, lifted where feasible | §13.1, §13.2 |
| in a part, the dialog explained that links are made in the full score | R-61 (replaced, Q-141-03) |
| Show highlights a linked staff's bars | R-78 |

