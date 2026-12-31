# SPEC-060: Performance model and repeats

| Field | Value |
|---|---|
| ID | SPEC-060 |
| Title | Performance model and repeats: playback order, tempo map, sounding notes, basic lengths and loudness, performance intent records, the playback plan for built-in sounds, incremental re-preparation, the performance dump |
| Status | **Reviewed (agent)** (R-PLAY-001, 31 Dec 2026; not approved by the owner) |
| Version | 0.2 |
| Date | 31 Dec 2026 |
| Authoring session | A-PLAY-001 (`sessions/2026-12-31-A-PLAY-001.prompt.md`), fresh specification agent, environment ENV-A |
| Reviewers | R-PLAY-001 (`reviews/SPEC-060-070-review-R-PLAY-001.md`); changes marked *(0.2, finding number)* |
| Inventory items covered | **Primary:** PLY-011 (written tempo marks, gradual changes, fermatas), PLY-017, PLY-050 (rule), PLY-051, PLY-069, PLY-143 (interpretation half). **First version here, completed elsewhere:** PLY-012, PLY-015 (SPEC-063), PLY-013, PLY-041, PLY-043 (SPEC-062), PLY-033 (grace notes here, the rest SPEC-062), PLY-150, PLY-151 (with SPEC-064). **Engine side only:** PLY-067, PLY-068 (interface M13, M14) |
| Requirement sources | REQ §5 (repeat and playback controls), REQ ArtPlay and Swing ("playback only"), FB AB as cited by the inventory and SPEC-001; ARCH §5.8, ARCH-R-29, ARCH-R-30; ROADMAP M09 |
| Slice | The requirements marked **[FS]** form the first-sound slice (`architecture/FIRST-SOUND-PLAN.md`) |

## 0. Summary for the owner (plain language)
This specification says how Jubelle turns your written score into a **performance**: exactly which note starts when, how long it sounds and how loud it is.

1. **It works out the order of the bars.** Repeats, first and second endings, D.C., D.S., Coda and Fine are followed. If you switch a repeat off for playback, the printed sign stays and playback goes on without repeating.
2. **It works out the time.** Tempo marks, ritardandos, "a tempo" and fermatas decide when each moment of the music happens, in seconds.
3. **It works out the notes.** Tied notes sound as one. Triplets land where they should. Grace notes take their time from a neighbouring note. A B♭ trumpet sounds at its real pitch whichever way you view the score.
4. **It gives notes a basic length and loudness** from dynamics, hairpins, staccatos and accents. Finer jazz phrasing comes in later specifications, which plug into this one.

The result is the same every time and on every computer. It never changes a note of your score. It knows nothing about plug-ins: the articulation profiles you asked for (SPEC-064) read this same performance later, so none of this work is repeated.

**Three questions for you** are in §10.1: what happens to first and second endings when a repeat is switched off, where grace notes fall by default, and whether a repeated Coda is repeated after a D.S.

---

## 1. Scope and non-goals

### 1.1 Scope
- The **playback order**: which bars are played, in which order and pass (§5.2).
- The **tempo map** from tempo marks, gradual changes, fermatas and pauses (§5.3).
- **Sounding notes**: ties, chords, tuplets, grace notes, pitch, transposing instruments, percussion (§5.4).
- **Basic** note lengths (§5.5) and loudness (§5.6).
- The **attack record**, the carrier of performance intent that SPEC-062, SPEC-063 and SPEC-064 fill and read (§5.7).
- The **playback plan** for built-in sounds, in SPEC-064's order (§5.8).
- Start positions, incremental re-preparation and the dump (§5.9 to §5.11).

### 1.2 Non-goals: the boundary with the neighbouring specifications
| Topic | Where | What this specification provides |
|---|---|---|
| Swing feels, role timing, humanisation; **recorded tempo**; tuning sync to audio; the owner's swing requirements | SPEC-061 | the timing-offset field of the attack record (R-41); the tempo-source interface (R-22); until SPEC-061 is implemented, playback is straight and follows the printed tempo |
| The technique vocabulary, the full articulation table, jazz articulations, jazz turn, glissandos, trills, mordents, turns, arpeggios, tremolos, tempo-dependent lengths, two articulations on one note (DN-25) | SPEC-062 | a stage that may replace or add attacks and curves (R-05); provisional lengths for the common marks (R-46) |
| The final dynamic table per instrument family, expression, sustained-note shapes, pedal | SPEC-063 | the loudness fields and a provisional table (R-50) |
| Profiles, key switches, controllers, plug-in routes, chase of switch state | SPEC-064 | attack records and the plan's shape and order |
| Making sound, transport, devices, WAV | SPEC-070, SPEC-073 | the plan |
| MIDI files | SPEC-013 | the performance and tempo map it exports (its C-13-05 is answered in R-64) |
| Chord-symbol and slash playback, audio tracks | later M09 work, SPEC-065 | not played yet |

## 2. Inputs used
- **Owner:** `inputs/user/2026-11-14 Requirements (authoritative).md`: "Repeat and playback controls", "Advanced articulation playback", "Advanced swing and rhythmic feel engine" (playback never alters notation); the 30 Dec articulation request, through SPEC-064.
- **Project documents:** `CLEANROOM.md`; `DECISIONS.md` (DN-25, OD-919, OD-933 to OD-949); `ROADMAP.md` M09 to M14; `FEATURE_INVENTORY.md` (PLY rows); `architecture/ARCHITECTURE.md` §5.8, §6; `architecture/ARTMAP-EARLY-DECISIONS.md` ED-01, ED-03, ED-07, ED-10, ED-16; SPEC-001 v0.6; SPEC-002; SPEC-013; SPEC-021-R-048; SPEC-064 v0.3; SPEC-900; SPEC-901.
- **General music notation practice** (common practice for repeats, endings, D.C. and D.S.; appoggiatura length as taught in 18th-century treatises, for example C. P. E. Bach's *Essay on the True Art of Playing Keyboard Instruments*), known by title and restated, not consulted for this session `[confirm]` at review.
- **General computer science:** exact rational and fixed-point arithmetic, prefix sums, persistent chunked data.
- **Not used:** any program's source code, manual or observed behaviour. No web source was opened.

## 3. Design principles
- **PP1. The score is read, never changed.** Input is an immutable snapshot (SPEC-001-R-186); output is derived data.
- **PP2. Exact where music is exact.** Score time stays rational. Seconds are integers of one fixed small unit, so no rounding depends on machine, thread count or order of work.
- **PP3. Stages with declared fields.** Each later specification adds or replaces one stage and writes only its own fields. That is what lets swing, jazz articulations and instrument profiles arrive without redoing this work.
- **PP4. Musical time and performed time are kept apart.** Every attack keeps its written position and its nominal time beside its performed time, so the beat can always be found again (SPEC-064 AP6).
- **PP5. State follows the written position.** Tempo, dynamics and techniques in force at a bar are those written before it on the page, whichever way playback reached it. A bar therefore sounds the same after a repeat or a D.S. unless something says otherwise, and an edit affects a predictable range.

## 4. Concepts and definitions
| Term | Meaning |
|---|---|
| **Performance** | The complete derived result for one playback scope: playback order, tempo map, attack records. |
| **Visit** | One playing of one bar, or of part of it: (flow, bar ID, from offset, to offset, pass, occurrence). |
| **Pass** | Which time through the innermost repeat section this visit is: the ending number that applies (1 outside repeats). |
| **Occurrence** | How many times this bar has been visited so far in the flow, counting from 1. |
| **Repeat section** | A start point, a body, and either an end repeat or a volta group (R-11). |
| **Volta group** | A run of voltas, each starting where the previous one ends. |
| **Playing position** | (visit index, offset): one instant of the performance, even in a bar that is played several times. |
| **Plan unit** | 1/705 600 000 of a second (R-17). |
| **Attack** | One start of one sounding note, with its whole tie chain. |
| **Attack ID** | (ID of the first sounding note, ID of the bar being played, occurrence of that bar, generated index) (R-40). |
| **Nominal time** | The time the tempo map gives to a written position. |
| **Performed time** | Nominal time plus the grace shift (R-35) plus the timing offsets written by S4. |
| **Millibel (mB)** | 1/100 dB; loudness is held in whole millibels relative to mf. |

---

## 5. Normative requirements
MUST, SHOULD and MAY are used as in RFC 2119. `[confirm]` = to be confirmed with another specification, by measurement or by listening; `[owner]` = the owner's decision. **[FS]** = needed in the first-sound slice; **[M09]** = needed later in M09.

### 5.1 The shape of the interpretation
**SPEC-060-R-01** **Pure function.** `perform` MUST compute a performance as a pure function of (snapshot, playback settings, scope, options, seed) (ARCH-R-29). It MUST run on W or on the calling non-RT context, MUST be cancellable (SPEC-002-R-125), and MUST NOT read a clock, a device, a plug-in or a file. *This answers SPEC-002 C-17.* [FS]

**SPEC-060-R-02** **Notation untouched.** No stage MAY change the score or its appearance (PLY-050; SPEC-001-R-138). [FS]

**SPEC-060-R-03** **Determinism.** The performance and the plan MUST be D1 outputs (SPEC-002-R-115; SPEC-064-R-19). Floating point MUST NOT be used in any stage of this specification except as R-20 allows. [FS]

**SPEC-060-R-04** **Scope and options.** The scope MUST be: all flows (default), one flow, or a range between two playing positions; and all instruments (default) or a chosen set. Options MUST include leaving out the playback-passage level (SPEC-013-R-115). An instrument left out MUST NOT change the time or content of the others. [FS: all flows, one flow, all instruments]

**SPEC-060-R-05** **Stages.** The interpretation MUST be built from these stages, in this order. Each stage MUST read only earlier results and the snapshot, and write only the fields named.

| Stage | Writes | Owner |
|---|---|---|
| S1 Order | visits | this specification |
| S2 Tempo | tempo map, holds, pauses | this specification; recorded tempo SPEC-061 |
| S3 Notes | attacks with nominal start and end, pitch, source IDs, grace timing | this specification |
| S4 Feel | timing offsets of start and end | SPEC-061 (until then: zero) |
| S5 Techniques, articulation and ornament | techniques, length, loudness additions, pitch curves; MAY replace one attack by several or add attacks | basic lengths and accents here; SPEC-062 |
| S6 Dynamics | loudness at the attack, loudness curve | basic form here; SPEC-063 |
| S7 Mapping | plan events per route | built-in sounds here; SPEC-064 for profiles |
| S8 Order and blocks | the ordered plan | SPEC-064-R-17, applied here |

A later specification MAY refine a stage; it MUST NOT need another stage's code to change. [FS, with S4 as the identity]

### 5.2 Playback order
**SPEC-060-R-06** **Result.** S1 MUST produce, per flow, the ordered list of visits. Without partial bars this is SPEC-001-R-096's sequence of (bar, pass). Flows MUST follow each other in score order, with a gap of 2 s between them `[confirm]`; no gap is added after the last flow. [FS]

**SPEC-060-R-07** **Partial bars.** A visit MUST carry the range [from, to) of the bar that is played. It is the whole bar except where a jump, marker or Fine lies inside it. Position rules:
1. An **exit point** (a jump, a To Coda, a Fine) ends the visit at its offset. At offset 0 it is obeyed when playback would enter that bar, from whichever bar it comes; nothing of the bar is played and no empty visit is recorded. *(0.2, M3: "the end of the previous bar" meant the first ending when the sign stood at the start of the second.)*
2. A **landing point** (a Segno, a Coda, a start) begins the visit at its offset. At the end of a bar it means the start of the next bar, if there is one.

*Reasoning: Fine in the middle of a bar is normal in pieces that begin with a pickup.* [FS]

**SPEC-060-R-08** **Bars in between.** Bars with no structure are visited once, in order. Irregular bars and pickups last their actual duration (SPEC-001-R-028, R-030): Jubelle MUST NOT add silence to complete them. A section start's playback pause (SPEC-001-R-031) MUST be a pause in the tempo map (R-24) at the start of every visit of that bar. [FS]

**SPEC-060-R-09** **Which start belongs to an end repeat.** Scanning a flow from left to right, an end repeat that is not in a volta group closes a section whose start is the latest of: the flow start; a section start; the bar after the previous section's end; an explicit start repeat, at or before the end repeat. A volta group closes one section, whose start is found in the same way from the group's first bar. Sections therefore never overlap, and they nest only as the next sentence says. *(0.2, M2)* A start repeat and an end repeat after it that both lie in one volta form an **inner section**, played by R-10 each time that volta is played; its end repeat does not count as the volta's own, even at the volta's end. An end repeat inside a volta that is neither at the volta's end nor part of an inner section has no effect. A start repeat that no section uses has no effect. Both are listed as notes (R-16). "The section that contains" a sign means the innermost. [FS]

**SPEC-060-R-10** **Passes of a section without endings.** The section MUST be played as many times as its play count says (SPEC-001-R-090), or once if its `playRepeat` switch is off. [FS]

**SPEC-060-R-11** **Passes of a section with endings.** Let the group's voltas carry ending numbers. Let m be the largest number and q the smallest positive number that no volta lists. If q < m (a gap), n = q. Otherwise n = m + 1 if the volta carrying m ends with an end repeat of its own (R-09), and n = m if not. *(0.2, M1: with a gap, passes after q could never be reached, so "the last performed pass" never came.)*
1. On pass p (1 … n), when playback reaches the group, it MUST play the volta that lists p and skip the others. If no volta lists p (only possible for p = n), it MUST skip the group and go on after it.
2. The volta played for a pass other than the last performed one leads back to the section's start, whether or not an end repeat is written at its end. After the last performed pass, playback goes on after the group.
3. Play counts on end repeats inside a volta group are ignored, because the ending numbers decide; a disagreement is reported (R-16).

*Example: with endings [1.] and [2.] and an end repeat only after the first, n = 2. With an end repeat after both, n = 3: the third pass skips both endings, which is what the signs say. With endings [1.] and [3.], n = 2: the second pass skips the group, and ending 3 is listed as never played.* [FS]

**SPEC-060-R-12** **Switched-off endings and repeats.** The **performed passes** P are the passes 1 … n without: every pass whose volta has `play` off; and every pass whose volta ends with an end repeat that has `playRepeat` off. Remaining passes keep their numbers. If P is empty, the body before the group MUST be played once and the group skipped. *With endings [1.] and [2.], switching the repeat off gives the body and the second ending. The reasoning: "going straight on" from a first ending into the second would play two endings in a row, which no player does.* `[owner]` Q-60-01 [FS]

**SPEC-060-R-13** **Jumps.** A jump whose `play` switch is on MUST be taken when playback reaches its position on the last performed pass of the section that contains it (or, in a volta, the last performed pass that plays that volta), or at once when it is in no section. Each jump is taken **at most once** per flow; when reached again it has no effect. On taking it:
1. playback goes to the jump's target: the flow start for D.C., the referenced marker otherwise;
2. the jump's **play-until** and **continue-at** markers become active and replace those of any earlier jump;
3. if the jump's "play repeats after the jump" is off (the default), every section reached from then on **that was visited before in this flow** is played once, on the last element of its P. A section not visited before, such as a repeated Coda, is played with all its performed passes. *(0.2, M5: the rule spares the listener a second hearing; it is no reason to drop a repeat never heard.)* `[owner]` Q-60-03. If the switch is on, all sections are played with all their performed passes.

A jump whose switch is off MUST have no effect at all, including on its markers. [FS]

**SPEC-060-R-14** **Leaving at To Coda and Fine.** An active play-until marker MUST be obeyed when reached on the last performed pass of the section that contains it (or, in a volta, the last performed pass that plays that volta). To Coda continues at the active continue-at marker, with the play-until marker no longer active. Fine ends the flow. A To Coda or Fine that no taken jump refers to has no effect, so the first time through the music plays on past it. [FS]

**SPEC-060-R-15** **Landing inside a section.** When a jump or a To Coda lands inside a repeat section, that section MUST be treated as entered at the landing point. If R-13 item 3 plays the section once, it is on the last performed pass; otherwise it is on the first performed pass, and later passes begin at the section's start. *(0.2, M4)* When the landing point lies in a volta, only the performed passes that play that volta are considered, so the pass and the ending agree. If there is none, the volta is played from the landing point on its lowest number and playback goes on after the group. [FS]

**SPEC-060-R-16** **Always finite, always explained.** S1 MUST end for every valid document: sections have finitely many passes and each jump is taken once. The number of visits per flow MUST be limited to 200 000 `[confirm]`; beyond it `perform` returns `E-PERF-TOO-LONG` with a plain message naming the repeat with the largest play count. Structure that S1 had to interpret (a play count ignored under R-11, an unused start repeat, a pass that no ending serves) MUST be listed as playback notes for proofreading and the Repeats list (PLY-067), never as errors. [FS: finiteness and limit; M09: notes]

### 5.3 The tempo map
**SPEC-060-R-17** **The unit of time.** Plan times and durations MUST be 64-bit integers counting **plan units** of 1/705 600 000 s. Time 0 is the start of the first visit of the scope; times MAY be negative (a grace note before the first beat, R-35). *Reasoning: the unit is 25 times finer than the least common multiple of the audio rates 44.1, 48, 88.2, 96, 176.4 and 192 kHz (28 224 000), so one sample is a whole number of units at each of them; one unit is about 1.4 ns; the range is over 400 years.* This satisfies SPEC-064-R-18: a plan time in seconds is this integer divided by 705 600 000. [FS]

**SPEC-060-R-18** **Conversion to samples and seconds.** At a sample rate r, time t MUST become sample ⌊(t × r + 352 800 000) / 705 600 000⌋, computed exactly (rounding half up; monotone). Dumps MUST write seconds as the binary64 nearest to the exact quotient. *This confirms the open point of SPEC-064-R-18.* [FS]

**SPEC-060-R-19** **Segments.** The tempo map MUST be a list of segments over the performance, each with a start playing position, a start time and one constant tempo. A new segment MUST begin at every visit, every tempo mark, every step of a gradual change and after every hold or pause. Within a segment, the time of a position at score distance d (whole notes, exact) from its start MUST be

  start time + round-half-up( d × 60 × 705 600 000 / (BPM × beat unit) ),

evaluated in exact arithmetic with intermediates wide enough not to overflow (64 bits are not enough here, nor for R-18's product in very long scores). A segment's end time, computed by the same formula, is the next segment's start time. *Reasoning: rounding error is at most half a unit per segment, does not depend on how the work is divided, and times inside a visit depend only on that visit's start time (R-60).* [FS]

**SPEC-060-R-20** **Gradual tempo changes** (SPEC-001-R-098) MUST be played as steps of 1/64 of a whole note counted from the spanner's start, the last step being shorter if needed. Each step has the constant tempo that the curve gives at the step's middle:
1. with u the middle's fraction of the spanner (0 to 1), v₀ and v₁ the start and target tempo: tempo = v₀ + (v₁ − v₀) × f(u), where f(u) is u (linear), u² (ease-in), 1 − (1 − u)² (ease-out) or u^p (power exponent p > 0);
2. both tempi are first expressed for the same beat unit; a whole-number p is evaluated exactly; any other p by Jubelle's own function (SPEC-002-R-118); the resulting tempo is rounded to 1/1 048 576 BPM;
3. the spanner is evaluated in written score time, so a gradual change that a jump leaves or enters part-way is played in part.

*Accuracy: for a change from 120 to 60 over one 4/4 bar, the steps take 2.772558 s; the continuous curve would take 2.772589 s, a difference of 0.03 ms.* [FS]

**SPEC-060-R-21** **Which tempo is in force.**
1. The tempo at a position MUST be that of the latest tempo mark at or before it in written order in the same flow, changed by any gradual change that has begun since (PP5). SPEC-001-INV-038 guarantees a mark at the flow start; hidden marks count.
2. After a gradual change ends with no new mark, its target tempo stays in force.
3. "A tempo" and "Tempo I" MUST take the tempo of the mark they refer to, or the tempo in force just before the last gradual change. A metric modulation MUST set the tempo so that the new beat unit lasts as long as the old one did.
4. A target of "until the next tempo mark" MUST use the next mark's tempo when it lies in the direction of the change (slower for rit., rall. and allarg.; faster for accel.). Otherwise, and when there is no next mark, the target is 75 % of the starting tempo for slowing and 133⅓ % for accelerating `[confirm]` by listening.
5. Tempo **text** without a stored tempo MUST have no effect.

[FS: items 1 to 3 for constant marks; items 2 and 4 with gradual changes]

**SPEC-060-R-22** **Tempo source.** S2 MUST obtain tempo through an interface that answers "the tempo segments of this written bar range". The printed tempo map is its first implementation; SPEC-061's recorded tempo is another, used where SPEC-001-R-102 says so. Nothing after S2 MAY depend on which source was used. [FS: the interface]

**SPEC-060-R-23** **Fermatas.** A fermata MUST make the whole ensemble wait (one hold in the tempo map):
1. The hold is placed at the end of the fermata's event. Its length is (hold factor − 1) × the event's duration in plan units as the tempo map gives it in this visit without holds, rounded half up, or the stored absolute time (SPEC-001-R-099). Default factors: short 1.5, normal 2, long 3, very long 4 `[confirm]` by listening.
2. Fermatas whose events overlap in time (also through a chain of overlaps) form **one** hold: at the latest of their ends, with the longest of their lengths.
3. Every note sounding at the hold, or ending exactly there, MUST sound through it. Then the fermata's "pause after", if stored, follows as silence.
4. A fermata on a rest holds in the same way. A fermata on a grace note is ignored `[confirm]` SPEC-062.

[FS]

**SPEC-060-R-24** **Pauses.** A pause MUST add time in which nothing new starts and sounding notes ending there do not extend. Sources: a section start (R-08); a caesura, by its stored pause or 0.5 s by default `[confirm]`; a breath mark only when it stores a pause; a fermata's "pause after" (R-23), which follows the hold. Several pauses at one position count once, the longest. A breath mark without a stored pause adds no time: it MUST end the staff's sounding notes early by the lesser of 150 ms and a quarter of their length `[confirm]` SPEC-062. [FS]

**SPEC-060-R-25** **Conversions.** The tempo map MUST offer, in O(log n): playing position → time; time → playing position (inside a hold: the held position); written position → its playing positions in order. *(0.2, M7)* A position with a hold or pause has **two times**: its **arrival** (before the hold) and its **departure** (after hold and pause). A nominal start MUST use the departure. A nominal end MUST use the arrival, or the end of the hold for the notes of R-23 item 3. A note that lasts across the position simply contains the added time. Position → time gives the departure unless the arrival is asked for. [FS]

### 5.4 Sounding notes
**SPEC-060-R-26** **What sounds.** S3 MUST take every note of every voice on every staff of the active instruments (SPEC-001-R-016, R-017), except: notes with the playback-skip flag; slash notes; cue, ossia and mirror-staff content; the bars a bar-repeat sign covers (which play the resolved source bars, SPEC-001-R-094). A note that is hidden in print but not marked playback-skip MUST sound. [FS]

**SPEC-060-R-27** **Time of a note.** A note starts at its event's position in the visit and lasts its event's **logical duration** (SPEC-001-R-036), which already accounts for dots, tuplets at every nesting level and irregular durations. S3 MUST NOT recompute tuplet ratios. Notes outside the visit's played range do not sound; a note that starts inside it and passes its end is cut there, unless a tie carries it on (R-29). [FS]

**SPEC-060-R-28** **Pitch.** The sounding pitch MUST be the note's stored **concert** pitch (SPEC-001-R-056) plus its tuning offset. Instrument transposition, the concert-pitch view, written spellings, clefs and octave lines MUST NOT change it. It is held as a key (nearest semitone, halves rounded up, 0–127) and an offset in 1/100 cent. A note outside 0–127 does not sound and is reported. A library's own playback transposition is SPEC-064-R-44's, applied later in mapping. *Example: a B♭ trumpet part showing D5 sounds C5, key 72, in both views.* [FS]

**SPEC-060-R-29** **Ties.** Notes joined by ties MUST give **one** attack: it starts with the first note and ends with the last, and carries all their IDs. A tie continues only where the performance goes directly from the source note's end to the target note. At every other place:
1. if playback leaves before the target (a jump, another ending), the note ends at the source note's written end;
2. if playback arrives at the target without having played the source, the target starts a new attack;
3. a note flagged **tie-from-elsewhere** continues the sounding note of equal pitch on the same instrument that ends at that instant and has a forward tie; if there is none, it starts a new attack (SPEC-021-R-048; SPEC-001 Q-15);
4. a laissez-vibrer tie gives the note its written length and a mark for SPEC-062.

[FS]

**SPEC-060-R-66** *(0.2, B1)* **Bars under a bar-repeat sign.** A covered bar MUST play the notes of its resolved source bar at the covered bar's own times. Its attacks carry the covered bar's ID in their attack ID and its position as written position, and the source notes' IDs as note IDs. Tempo, dynamics, hairpins, playback passages and the active instrument are those in force at the **covered** bar; marks on the source's notes and events are played again `[confirm]` SPEC-063. A tie between two source bars is played again where both are repeated in turn; every other tie into a covered bar starts a new attack. [FS]

**SPEC-060-R-30** **Independent notes.** Two notes of the same pitch sounding together in different voices, staves or instruments MUST stay two attacks. Joining or separating them for a shared MIDI channel is the mapping's or exporter's task (SPEC-064-R-53, SPEC-013-R-112). [FS]

**SPEC-060-R-31** **Chords.** All notes of a chord MUST start at the same nominal time, each as its own attack with the same event ID, so SPEC-064-R-13 can recognise them. [FS]

**SPEC-060-R-32** **Percussion.** An unpitched note MUST carry its component, its variant and the playback key of the kit definition (SPEC-001-R-025, R-026), with no pitch offset. A component without a key does not sound and is reported once. [FS]

**SPEC-060-R-33** **Instrument changes.** Each attack MUST belong to the instrument active at its written position. A note still sounding when its player changes instrument ends no later than the change. [FS]

**SPEC-060-R-34** **Grace notes: placement.** The stored playback placement MUST be followed (SPEC-001-R-052). `Automatic` means: slashed (acciaccatura) **before the beat**; unslashed (appoggiatura) **on the beat**; groups after a note at the end of that note. `[owner]` Q-60-02 [FS]

**SPEC-060-R-35** **Grace notes: length.** With no stored duration:
1. **Before the beat:** each grace note lasts 1/32 of a whole note at the tempo in force, but at least 40 ms and at most 90 ms `[confirm]` by listening. The group ends at the principal's start. It MUST NOT take more than half of the time since the previous attack in the same voice; if it would, all its notes shorten equally. The previous note in that voice ends no later than the group's start. A group before the first beat of the scope has negative times.
2. **On the beat:** the group starts at the principal's nominal start. It takes the sum of its notated values, but at most half of the principal attack's **nominal** duration (two thirds if the principal event is dotted), shortened proportionally if needed. The principal starts when the group ends, and its end does not move.
3. **After:** as item 1, but the group ends at the principal's end and takes its time from the principal.
4. A stored duration is the whole group's and replaces these lengths, within the same limits, divided in proportion to the notated values.

Lengths in this requirement are computed in plan units and divided with the remainder given to the last note of the group. The beat itself never moves.

*(0.2, M6)* S3 MUST write these results in two fields of their own: the **grace shift** (from the nominal start of the principal: negative or positive for grace notes, positive for a principal that waits) and the **end limit** (the latest sounding end of a note that gives time away). Performed start = nominal start + grace shift + S4's start offset, a grace note taking its principal's S4 offset. Whatever length S5 gives, the sounding end MUST NOT pass the end limit moved by the offset of the group that set it. Swing therefore moves a grace group with its main note and never overwrites it. [FS]

**SPEC-060-R-36** **Marks not yet interpreted.** Until SPEC-062 is implemented, these MUST play their written main notes only: trills and other ornaments, tremolos (a two-note tremolo plays its two chords in turn, half the time each), arpeggios, glissandos, jazz articulations. Each such mark MUST still be recorded on its attack, so that the dump shows what is not yet performed. *It is better to hear a plain note than a wrong ornament.* [FS]

### 5.5 Basic note lengths
**SPEC-060-R-37** **Written end and sounding end.** Each attack MUST keep both its nominal end (written) and its sounding end. Lengths MUST change only the sounding end, except as R-23 and R-35 say. Every attack MUST sound for at least 10 ms `[confirm]`. [FS]

**SPEC-060-R-38** **Ordinary notes.** A note with no length mark and no slur to the next note MUST end before its nominal end by 5 % of its length, at most 30 ms. A note slurred to the next note MUST sound for its full length. No overlap is created: a library that needs one declares it (SPEC-064-R-51). `[confirm]` SPEC-062 [FS]

**SPEC-060-R-39** **Notes with length marks.** The length percentage MUST be the one the model resolves through the levels element → passage → instrument → score → built-in default (SPEC-001-R-134 to R-137), with its source kept for explanation. This specification supplies only the built-in defaults of R-46. The percentage applies to the attack's nominal length. A note held by a fermata keeps its full length. [FS: built-in defaults and element, instrument and score levels; M09: passages]

### 5.6 The attack record, articulation defaults and loudness
**SPEC-060-R-40** **Identity.** Every attack MUST have an attack ID: the ID of its first sounding note, the ID of the bar in which it is played (which differs from the note's own bar only under a bar-repeat sign, R-66), the occurrence of that played bar, and a generated index (0 for the written note; 1, 2, … for attacks that a stage adds). It MUST NOT depend on the visit index, so an edit elsewhere leaves it unchanged; the audio engine uses it to recognise a sounding note after an edit (SPEC-070-R-27). [FS]

**SPEC-060-R-41** **Fields.** An attack record MUST be able to hold everything below. Fields marked * stay empty or zero until the named specification fills them.

| Group | Fields |
|---|---|
| Source | attack ID; note IDs of the tie chain; event, voice, staff, instrument; written position; visit, pass |
| Time | nominal start and end; grace shift and end limit (R-35); start and end offsets* (SPEC-061); sounding end; **anchors** for SPEC-064-R-12: attack position, sounding end, span starts and ends |
| Pitch | key, offset; pitch curve* (SPEC-062); percussion component and variant |
| Marks | every playback-relevant mark in force, as model kinds with element IDs |
| Techniques* | technique IDs with class and source (SPEC-062; SPEC-064-R-06 to R-09) |
| Connections | slurred from, slurred to (SPEC-064-R-09, R-51); laissez-vibrer |
| Loudness | level at the start; loudness curve; accent addition kept **separately** (so that a sampled accent is not added twice, SPEC-064-R-32) |
| Length | percentage and its source level |
| Seed* | value for humanisation (SPEC-061) |

Together these are the **performance intent** of SPEC-064-R-09. The record MUST NOT contain anything about a plug-in, profile, route, channel or built-in sound (SPEC-064-R-14). [FS]

**SPEC-060-R-42** **No invented technique IDs.** Until SPEC-062 publishes the vocabulary, the technique list MUST stay empty and the marks field alone carries the information. *Reasoning: a published ID can never change meaning (SPEC-064-R-06), so none may be published by accident.* [FS]

**SPEC-060-R-43** **Order.** Attacks MUST be held per instrument in the order (nominal start, key, offset, attack ID). [FS]

**SPEC-060-R-44** **Slurs.** A slur MUST mark each attack in its span, on its voices, as connected to the next one; the last note under the slur is not connected onward. [FS]

**SPEC-060-R-45** **Two marks on one note.** Until DN-25 is decided in SPEC-062: the shortest resolved length and the largest resolved loudness addition apply; additions are not summed. A mark whose length is "as unmarked" takes no part in choosing the length, so tenuto with accent is 100 % *(0.2, M9)*. The addition of an accented dynamic (R-51) counts as one of the additions. `[confirm]` SPEC-062 [FS]

**SPEC-060-R-46** **Provisional articulation defaults.** `[confirm]` SPEC-062, by the owner's listening:

| Mark | Length | Loudness |
|---|---|---|
| staccato | 50 % | 0 dB |
| staccatissimo | 30 % | +1 dB |
| tenuto | 100 % | 0 dB |
| portato | 75 % | 0 dB |
| accent | as unmarked | +4 dB |
| marcato (rooftop) | 75 % | +6 dB |
| soft accent | as unmarked | +2 dB |
| stress | 100 % | +2 dB |
| unstress | as unmarked | −2 dB |

These are starting values chosen for this specification, not taken from any program. [FS]

**SPEC-060-R-47** **Loudness is relative.** All loudness MUST be whole millibels relative to the instrument's mf. How loud mf is belongs to the sound source and mixer (SPEC-070-R-34, SPEC-071). [FS]

**SPEC-060-R-48** **Which dynamic applies.** The dynamic in force for a note MUST be the latest at or before its written position that applies to its staff and voice (SPEC-001-R-065). On an instrument with several staves, a dynamic on another staff of the same instrument applies too, unless the note's own staff has one at the same or a later position `[confirm]` SPEC-063. Before any dynamic: mf. [FS]

**SPEC-060-R-49** **Value.** A dynamic's own playback level override wins, then the score's dynamic level table (SPEC-001-R-139), then R-50. A note's playback velocity override (SPEC-001-R-054) replaces level and accent together, converted through R-54's table. [FS]

**SPEC-060-R-50** **Provisional dynamic table** in dB relative to mf `[confirm]` SPEC-063: ppppp −30, pppp −25, ppp −20, pp −15, p −10, mp −4, mf 0, f +4, ff +8, fff +11, ffff +13, fffff +15; n (niente) −60. [FS]

**SPEC-060-R-51** **Accented dynamics.** sf, sfz, fz, rf and rfz MUST add 6 dB (sffz 8 dB) to the note they stand on and leave the level in force unchanged. fp, sfp and sfpp MUST start the note at the first level (sf counting as the level in force + 6 dB), fall to the second level between 100 and 250 ms after the start, and leave the second level in force `[confirm]` SPEC-063. [FS]

**SPEC-060-R-52** **Hairpins.** Within a hairpin the level MUST change linearly in dB over written score time, from the level in force at its start to its target: the stored target; else the first dynamic that applies at its end or within one bar (the actual duration of the bar in which it ends) after it, **if it lies in the hairpin's direction** (louder for a crescendo, softer for a diminuendo); else the next level of the row pppp … ffff that is strictly louder or softer than the start, or the start level if there is none. *(0.2, M8: a crescendo into a sudden p must rise, not fall.)* A niente circle means −60 dB at that end. After the hairpin the target stays in force until the next dynamic. *The one-bar reach is SPEC-013-R-110's; that rule does not look at the direction yet* `[confirm]` SPEC-013, SPEC-063. [FS]

**SPEC-060-R-53** **Loudness inside a note.** When the level changes while a note sounds, its record MUST carry a loudness curve: points (time offset from the start, millibels), straight lines between them. A hairpin gives a point at each of its ends within the note, and at each tempo segment boundary, hold start and hold end between them where the level differs by more than 25 mB from the straight line in seconds between those two end points. [FS]

**SPEC-060-R-54** **Velocity equivalence.** Where a MIDI-style velocity is needed (performance MIDI, a velocity override, a route whose profile uses velocity), the provisional conversion MUST be linear between these pairs: ppp 16, pp 33, p 49, mp 64, mf 80, f 96, ff 112, fff 127, each at R-50's level; below 16 linear to velocity 1 at −30 dB; softer than that 1; above fff 127. Results are rounded half up to a whole velocity or millibel. A loudness addition stored as a velocity delta (SPEC-001-R-135) is added on the velocity scale to the note's level and converted back. *The velocities are SPEC-013-R-110's.* `[confirm]` SPEC-063 [FS: for overrides]

### 5.7 The plan for built-in sounds
**SPEC-060-R-55** **One plan model.** Built-in sounds MUST be driven by the same playback plan as plug-ins: events with a plan time, totally ordered by SPEC-064-R-17's key and phases. There MUST NOT be a second, simpler event path to be replaced later (ED-16). [FS]

**SPEC-060-R-56** **Built-in route.** Each instrument that uses a built-in sound MUST have one route of its own (bus 0, channel 0). In the order key, built-in routes come first, in score order of players and instruments; plug-in instances follow in their list order `[confirm]` SPEC-064. [FS]

**SPEC-060-R-57** **Built-in events.** For each attack the built-in mapping MUST create, in SPEC-064's phases:

| Phase | Event | Content |
|---|---|---|
| 0 | note-off | attack ID, at the sounding end |
| 4 | note-on | attack ID, key, pitch offset, loudness at the start (level + accent), **sounding end** *(0.2, M10)*, percussion component where there is one |
| 5 | loudness point, pitch point | attack ID, start value, target value, time to reach it |

Events name the **attack**, not a channel and key, so equal pitches never disturb each other. Techniques are realised as `synthesised` (length and loudness already applied), or `unavailable` with a reason where R-36 applies (SPEC-064-R-31). Phases 1 to 3 and 6 are unused by this mapping. The end in the note-on lets a voice finish correctly when a later block is missing (SPEC-070-R-23); it always equals the note-off's time. [FS]

**SPEC-060-R-58** **Curves are events.** A long curve MUST be delivered as separate events, each valid without looking back, so a plan can be cut into time windows (SPEC-070-R-24). [FS]

**SPEC-060-R-59** **State at a position.** For any time t the plan MUST be able to give the list of attacks sounding at t, each with its current loudness and pitch and its remaining events. For routes with profiles, SPEC-064-R-58's target state is added to it. Playback that starts at t MUST play the attacks whose performed start is at or after t, plus grace notes belonging to an attack at or after t; notes already sounding at t are not started `[confirm]` SPEC-098. [FS]

### 5.8 After an edit
**SPEC-060-R-60** **Chunks.** The performance MUST be stored in chunks per (visit, instrument), with times relative to the visit's start and a separate table of visit start times. An edit that only moves later music in time (a tempo change, an inserted bar) then changes the table, not the later chunks. A note belongs to the chunk in which it starts. [M09; the storage form [FS]]

**SPEC-060-R-61** **What is recomputed.** From the change summary (SPEC-001-R-186's snapshot pair and SPEC-002's change sets), `perform` MUST recompute at least: every visit of a changed bar; the attack before and after it in each affected voice (ties, slurs, grace notes); for a dynamic, hairpin, tempo or technique change, every bar until the written point where the state in force is again equal; *(0.2)* every attack that starts earlier but sounds into a changed span or a span whose timing changed; and any earlier gradual change or hairpin whose target the change decides (R-21 item 4, R-52). A change to repeats, endings, jumps, markers or bar order recomputes S1. When in doubt it MUST recompute more. The plan is then spliced by SPEC-064-R-20. [M09]

**SPEC-060-R-62** **Same as from scratch.** The result after any sequence of edits MUST be equal, in its dump, to a full computation from the final snapshot (SPEC-002-R-94). In the slice, full recomputation is allowed after every edit. [FS: by recomputation; M09]

### 5.9 Output for tests and other users
**SPEC-060-R-63** **Dump.** `jubelle-cli` MUST write the G5 dump (SPEC-901-R-59) of a score: the visits with pass and occurrence, the tempo segments, holds and pauses, then the events in plan order. Each note line gives nominal and performed start and end, written position, key and offset, level and accent, marks, length percentage with source level, and element IDs. `[confirm]` SPEC-901: the visits section, phase and attack ID columns. [FS]

**SPEC-060-R-64** **For MIDI export.** `perform` MUST offer SPEC-013 the events with times, velocities (R-54), pitch and loudness curves, the tempo map with its holds and pauses, and the option of R-04 to leave out the passage level. This answers SPEC-013 C-13-05 except pedal and chord symbols, which come with SPEC-063 and later M09 work. [M09]

**SPEC-060-R-65** **Why does it sound like this?** For any attack, the source of its length, level and accent MUST be available as (value, source level, element ID) (SPEC-001-R-137; SPEC-064-R-89). [FS: in the dump; interface M13, M14]

---

## 6. Invariants
- **SPEC-060-INV-01** Equal inputs give byte-equal dumps, on every platform and thread count.
- **SPEC-060-INV-02** The snapshot is canonically equal before and after `perform`.
- **SPEC-060-INV-03** Each visit's range lies in its bar, and consecutive visits in one flow either join in written order or are linked by a repeat, an ending, a jump or a To Coda.
- **SPEC-060-INV-04** The tempo map is strictly increasing in time over score time; holds and pauses only add time.
- **SPEC-060-INV-05** Every attack has sounding end > performed start, exactly one note-on and exactly one note-off in the plan.
- **SPEC-060-INV-06** Every sounding note (R-26) of every visit belongs to exactly one attack, or is listed as not sounding with a reason.
- **SPEC-060-INV-07** The performance contains no plug-in, profile, route or device data.
- **SPEC-060-INV-08** Changing layouts, concert-pitch view, spelling, clefs, octave lines or engraving leaves the dump unchanged.

## 7. Operations and behaviours (summary, including errors)
| Operation | Behaviour | Errors and their handling |
|---|---|---|
| Prepare a performance | S1 to S8 on W | cancelled: no result; `E-PERF-TOO-LONG` (R-16); `E-OVERFLOW` (SPEC-001-R-002) names the bar |
| Prepare the first window only | S1 and S2 for the flow, then S3 to S8 for the window (chain 5, SPEC-900) | as above |
| Re-prepare after an edit | R-61, spliced | falls back to a full computation if the change summary is missing |
| Empty score, or only rests | a performance with visits, tempo map and no attacks | none; playback runs silently |
| Note that cannot sound (key out of range, component without key) | skipped, listed once per kind | playback note, not an error |
| Dump | G5 text | file errors as `jubelle-cli` reports them |

## 8. Performance and quality targets
Measured as SPEC-900 measures (reference machines, HOT). All `[confirm]` with SPEC-900.

| ID | Quantity | Document | Target |
|---|---|---|---|
| SPEC-060-P-01 | S1 and S2 for a whole score | ORCH-40×300 | median ≤ 5 ms |
| SPEC-060-P-02 | First 2 s from any position, S1 to S8 | ORCH-40×300 | p95 ≤ 50 ms (inside chain 5's 60 ms, leaving 5 ms for SPEC-064-P-03 and 5 ms reserve) |
| SPEC-060-P-03 | Whole performance and built-in plan | ORCH-40×300 | median ≤ 400 ms on all workers |
| SPEC-060-P-04 | Re-preparation after a one-note edit | BB-18×200, ORCH-40×300 | p95 ≤ 20 ms (PB-073's 50 ms: 20 here, 5 SPEC-064-P-02, 10 SPEC-070-P-04, 15 reserve) |
| SPEC-060-P-05 | Memory of the performance and built-in plan | ORCH-40×300 | ≤ 256 bytes per attack on average |
| SPEC-060-P-06 | Growth with length | BB-18×200 to BB-18×2000 | P-03 linear within 1.2×; P-04 independent of length within 1.2× |

## 9. Test obligations
All tests run headless on both platforms and compare exact values. "♩ = 120" and 4/4 unless stated, so one bar lasts 2 s.

| ID | Case | Expected result | Covers |
|---|---|---|---|
| T-01 | Bars 1 2 with a repeat round them, then 3 | order 1 2 1 2 3; play count 3 gives three times; switch off gives 1 2 3 | R-06, R-09, R-10 |
| T-02 | Body 1 2, ending [1.] bar 3 with end repeat, ending [2.] bar 4, then 5 | 1 2 3 1 2 4 5; passes 1 1 1 2 2 2 1 | R-11 |
| T-03 | T-02 with the repeat switched off; with ending 1 off; with ending 2 off; with both off | 1 2 4 5; 1 2 4 5; 1 2 3 5; 1 2 5 | R-12 |
| T-04 | Endings [1, 2] and [3]; end repeats after both endings; endings [1.] and [3.] with a D.C. in the body | 3 passes; an extra pass that skips the endings; 2 passes, the second skips the group and takes the D.C. | R-11, R-13, R-16 |
| T-05 | D.S. al Coda: bars 1–8, Segno at 3, To Coda after 4, jump after 6, Coda at 7 | 1 2 3 4 5 6 3 4 7 8 | R-13, R-14 |
| T-06 | D.C. al Fine: repeat round 1 2, Fine after 2, jump after 4 | 1 2 1 2 3 4 1 2; with "play repeats" on: 1 2 1 2 3 4 1 2 1 2; jump switched off: 1 2 1 2 3 4 | R-13, R-14 |
| T-07 | Pickup of one quarter, Fine on beat 3 of a 4/4 bar, D.C. on beat 3 of the last bar | partial visits; no added silence | R-07, R-08 |
| T-08 | Jump inside a first and a second ending; Segno inside a repeat; two jumps in one flow | each jump taken once; as R-13, R-15 | R-13, R-15 |
| T-09 | Random valid structures against a simple independent simulator that follows the signs one bar at a time | equal order; always ends | R-06 to R-16, INV-03 |
| T-10 | ♩ = 120, then ♩ = 90 at bar 3 | bar 3 at 4.000 s, bar 4 at 6.666… s (exact plan units) | R-17 to R-21 |
| T-11 | Linear rit. 120 → 60 over one bar | bar length within 0.05 ms of 2.772589 s; exact golden units; "a tempo" restores 120 | R-20, R-21 |
| T-12 | Each curve shape; targets by BPM, percentage, next mark, no next mark; metric modulation ♩ = ♩.; tempo in dotted quarters | goldens in plan units | R-20, R-21 |
| T-13 | Fermata on a half note in one part over quarters in another; on a rest; overlapping fermatas; stored absolute time and pause after | one hold; notes at the hold sound through; next bar delayed by the hold | R-23 |
| T-14 | Caesura, breath mark, section pause | time added or note shortened as stated | R-24 |
| T-15 | Position → time → position for random positions and maps | round trip exact; monotone | R-25, INV-04 |
| T-16 | Conversion to samples at 44.1, 48, 88.2, 96, 176.4 and 192 kHz | against exact rational arithmetic; order kept | R-18 |
| T-17 | Ties over a barline, over a repeat, into two endings with tie-from-elsewhere, cut by a jump, landing on a target | one attack or a new one as R-29 | R-29 |
| T-18 | Triplets, quintuplets, tuplets nested 4 deep (RD-4) | starts exact; bar totals exact | R-27 |
| T-19 | B♭ trumpet, alto sax, piccolo, guitar, bass; concert view on and off; octave lines; respelling | concert keys; dump unchanged by view | R-28, INV-08 |
| T-20 | Grace notes: slashed, unslashed, after; one and four; before the first beat; with a very short previous note; stored duration | starts and ends as R-35; principal's beat unmoved for "before" | R-34, R-35 |
| T-21 | Chords, unisons in two voices, percussion with and without key, instrument change under a tie | as R-30 to R-33 | R-30 to R-33 |
| T-22 | Each mark of R-46 alone and in pairs; overrides at element, instrument and score level | length and loudness with the right source | R-37 to R-39, R-45, R-46 |
| T-23 | Dynamics row; sfz; fp on a held note; hairpin with stored target, following dynamic, none; niente; two staves | levels and curves in millibels | R-47 to R-54 |
| T-24 | Slurred, unslurred and repeated notes | connections and gaps | R-38, R-44 |
| T-25 | Plan of a chart with simultaneous ends and starts | SPEC-064-R-17 order; each attack one on, one off | R-55 to R-58, INV-05 |
| T-26 | State at random times against a replay from the start | equal | R-59 |
| T-27 | Random documents and edits: incremental against full | equal dumps | R-60 to R-62 |
| T-28 | BB-18×200 and RD-1 with 1 to 64 workers on both platforms | byte-equal dumps | R-01, R-03, INV-01 |
| T-29 | Random documents: snapshot before and after; every note accounted for | INV-02, INV-06 hold | R-02, R-26 |
| T-30 | Trill, gliss, fall, tremolo, arpeggio | plain main notes; the mark appears in the dump; technique list empty | R-36, R-42 |
| T-31 | Build check: the performance types mention no plug-in, profile, route or device type | passes | R-41, INV-07 |
| T-32 | Play count of 10⁹ | `E-PERF-TOO-LONG`, plain message, no long wait or memory growth | R-16 |
| T-33 | *(0.2)* D.S. al Coda as T-05, with a repeat round the Coda bars 7 8 | 1 2 3 4 5 6 3 4 7 8 7 8 | R-13 |
| T-34 | *(0.2)* Body 1, ending [1.] bar 2 with end repeat, ending [2.] bars 3 4 with its own start repeat at 3 and end repeat at 4, then 5 | 1 2 1 3 4 3 4 5 | R-09, R-11 |
| T-35 | *(0.2)* Body 1, ending [1.] bar 2 with end repeat, ending [2.] bar 3 with To Coda at its **start**, D.C. al Coda after 4, Coda at 5 | 1 2 1 3 4 1 5 | R-07, R-14 |
| T-36 | *(0.2)* A jump landing in a first ending, in a second ending, and in an ending that is switched off | pass and ending agree; always ends | R-15 |
| T-37 | *(0.2)* Bar 1 with notes, bars 2 to 4 under a one-bar repeat sign, a crescendo over 2 to 4, the whole repeated | 8 visits, all attack IDs different; loudness follows the covered bars | R-40, R-66 |
| T-38 | *(0.2)* p, crescendo, then a sudden p at the hairpin's end; the same followed by f | rises one step (to mp), then p; rises to f | R-52 |
| T-39 | *(0.2)* S4 replaced by a test stage that delays every note by 30 ms, with grace notes before, on and after the beat | groups move with their main notes, their inner timing unchanged | R-05, R-35 |

## 10. Open questions

### 10.1 For the owner `[owner]`
- **Q-60-01 A repeat with first and second endings, switched off for playback.** Your rule is "playback goes straight on". With endings, should Jubelle play the music once and take the **second** ending? *Recommended: yes.* The other reading would play the first ending and then the second, one after the other.
- **Q-60-02 Where grace notes fall when nothing else is said.** *Recommended:* small notes with a slash are played quickly **just before the beat**; small notes without a slash are played **on the beat** and take time from the main note. You will be able to change any single one.
- **Q-60-03 A repeat sign inside the Coda** *(0.2)*. After a D.S. or D.C., repeats already heard are not taken again. If the Coda has its own repeat, which has not been heard yet, should it be played? *Recommended: yes*, as players do with a repeated vamp in a Coda.

### 10.2 To confirm with other specifications `[confirm]`
- **C-60-01** SPEC-062: R-24 (breath), R-29 item 4, R-38, R-45, R-46; DN-25.
- **C-60-02** SPEC-063: R-48 to R-54.
- **C-60-03** SPEC-064: built-in routes before plug-in instances in the order key (R-56).
- **C-60-04** SPEC-901: G5 additions (R-63); SPEC-900: P-01 to P-06.
- **C-60-05** SPEC-001: that "until the next tempo mark" means R-21 item 4.
- **C-60-06** SPEC-098: starting in the middle of a held note (R-59); gap between flows (R-06).
- **C-60-07** SPEC-013: R-110's velocity table and R-54 stay in step; the hairpin direction rule (R-52).

### 10.3 Uncertainties stated plainly
All default lengths, levels, grace-note times and fermata factors are starting points. They are written down so that the first sound is reproducible, and they are expected to change after the owner listens.

## 11. Change log
| Version | Date | Author | Change |
|---|---|---|---|
| 0.1 | 31 Dec 2026 | Session A-PLAY-001 (fresh specification agent, ENV-A) | First draft |
| 0.2 | 31 Dec 2026 | Review R-PLAY-001 (fresh agent, not the author) | Findings of `reviews/SPEC-060-070-review-R-PLAY-001.md` applied: attack IDs under bar-repeat signs (B1: R-40, new R-66); ending gaps, repeats inside endings, signs at the start of an ending, landing in an ending, repeats first heard after a jump (M1 to M5: R-07, R-09, R-11, R-13 to R-15); grace timing fields (M6: R-35, R-41); two times at a hold (M7: R-25); hairpin direction (M8: R-52); marks without a length (M9: R-45); end in the note-on (M10: R-57); Minor findings (R-19, R-20, R-23, R-24, R-53, R-54, R-61). New tests T-33 to T-39, new question Q-60-03. Status set to Reviewed (agent) |
