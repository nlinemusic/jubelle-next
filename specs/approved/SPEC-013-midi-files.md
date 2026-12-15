# SPEC-013: Standard MIDI File import and export

| Field | Value |
|---|---|
| ID | SPEC-013 |
| Title | Standard MIDI File import and export: reading, transcription to notation (quantisation, voices, staves, spelling), import report, export from the notation and from the performance, robustness, round trip |
| Status | **Reviewed (agent)** (not yet approved by the owner) |
| Version | 0.5 |
| Date | 8 Dec 2026 (started 6 Dec 2026; 0.2 after review R13, 8 Dec 2026; 0.3 combined re-review R16, 9 Dec 2026; 0.4 combined engraving consistency pass R24, 10 Dec 2026; 0.5 consistency revision A-XREF-3, 12 Dec 2026) |
| Authoring session | `sessions/2026-12-06-A-SPEC-013-midi-files.prompt.md`, fresh specification agent, environment ENV-A |
| Reviewers | R13 (`sessions/2026-12-08-R13-review-SPEC-013.prompt.md`), fresh agent; review in `reviews/SPEC-013-review-R13.md`. 0 Blocker, 9 Major (all applied in 0.2), 20 Minor (m1, m2, m3, m4, m6, m7, m8, m10, m11, m13 applied; the rest open, listed in the review) |
| Roadmap | order 13; milestone **M04** (ROADMAP §M04: "Standard MIDI File import (quantisation options) and export (from M09 once available; notated-rhythm export first)"); performance-mode export completes in **M09** |
| Depends on | SPEC-001 v0.5 (model, by requirement ID; Approved (owner), OD-912; 0.5: was v0.4); SPEC-002 (untrusted input R-87, R-130, R-131; result values R-76; no silent failure R-80; new documents built off E R-50; determinism D1 R-115); SPEC-010 (format registry and importer/exporter shapes R-113 to R-116; fingerprints R-97; export destinations R-105, R-106); SPEC-020 (one step, large edits, an import starts an empty history, R-17, R-117); SPEC-021 (rhythm notation engine §8, R-067 to R-077; automatic spelling §12.6, R-136, R-137; real-time recording contract R-059); SPEC-023 (only through SPEC-021's paste rules; no MIDI clipboard flavour, §1.2); SPEC-141 (links are not exported, R-85); SPEC-900 (PB-094, R-48, R-69a, R-71); SPEC-901 (R-31, R-35, R-61, R-70, R-83 to R-87, R-114 to R-117); SPEC-012 v0.1 Draft (shared outcome model, report shape and limit style, `[confirm]` throughout) |
| Inventory items covered | **Primary:** FIL-007 (MIDI import), FIL-008 (MIDI export), FIL-053 (Standard MIDI File import and export, types 0 and 1, with tempo, key and time maps; this spec also reads type 2). **Shared:** FIL-028 (import report and duplicate detection; SPEC-010 §5.16, SPEC-012 §5.4), FIL-018 (real-world compatibility; SPEC-901 R-36), APP-025 (import and export interface: the dialog's content here, its presentation in SPEC-09x), CND-057 (MIDI export writes the players' music, never the condensed presentation), PLY-139 and OD-18 (articulation passage overrides in MIDI export: an option here, the decision is the owner's), PLY-009 and PLY-029 (the transcription engine of §5.7 is shared with real-time MIDI recording, SPEC-021-R-059; devices are SPEC-072), APP-110 (the owner's "open + MIDI" baseline, context only, ARCH §9.2). **Mapping only (the data is SPEC-001's):** the notation items SPEC-001 covers where a MIDI file can carry them (pitches, durations, meters, keys, tempo, instruments, drum kits, lyrics, pedal, rehearsal marks and timeline markers). **Explicit non-goals:** PLY-010 (MIDI output to devices) and PLY-144 (MIDI 2.0 device I/O): SPEC-072; MIDI 2.0 Clip Files: `[confirm]` C-13-02. |

## 0. Summary for the owner (plain language)

A MIDI file holds **what was played**, not **what was written**: which key went down when, how hard, and when it came up, measured in clock ticks. It has no stems, no beams, no voices, no sharps-or-flats choice, and usually no idea whether a note was a triplet or a slightly late eighth. So reading a MIDI file into notation is really **transcription**: Jubelle has to decide the notation a good copyist would write. Writing a MIDI file is the reverse: Jubelle plays the score into the file.

The main choices, and why:
1. **Two kinds of MIDI file, recognised automatically.** Files exported from notation programs (including Jubelle's own) usually have every note **start** exactly on a rhythmic grid; those notes are never moved, and only note lengths that were shortened for playback are tidied (R-130). Files recorded from a keyboard are **performances**; those go through the quantiser, which you control in the import dialog. Swung exports (even at exactly 2 : 1) are still written as straight eighths (R-129).
2. **A dialog with a live preview and sensible defaults.** You see each track, the instrument Jubelle proposes, one or two staves, and how the first bars will look. The defaults are meant to be right for most files, so one click on Import is usually enough.
3. **Swing stays a playback feel.** If a file is played with swing, Jubelle writes **straight eighths** and sets a swing feel for playback, as you require for your own scores ("written eighth notes should remain unchanged").
4. **Spelling follows the key.** MIDI has no G♯ or A♭, only key number 68. Jubelle spells notes from the key and the line, with the same rules as MIDI keyboard entry (SPEC-021 §12.6), so imported and typed music look alike.
5. **Piano music is split into two staves** by following the hands, not by a fixed line at middle C, and you can change the split.
6. **Every guess is reported.** The import report tells you, in musical terms, what Jubelle decided ("Swing detected, about 2.2 : 1; eighths written straight", "Key: none in the file, B♭ major chosen from the notes", "Bar 37, Piano: 3 notes moved by more than a third of a sixteenth"), with the places to check first.
7. **Export plays the score.** By default the MIDI file sounds like Jubelle's playback: repeats played out, swing, articulation lengths, dynamics as loudness, tempo changes. A **"notated rhythm"** option writes the music exactly as written instead (useful for other notation programs). Until the playback engine exists (milestone M09) only the notated-rhythm export is available.
8. **Nothing is lost silently.** After an export, Jubelle lists what a MIDI file cannot hold (layout, linked-passage links, chord symbols, text, and so on).
9. **A broken or hostile file can never crash Jubelle.** Damaged files are read as far as they make sense, and you are told where the damage starts.
10. **Your "export, then re-import" check.** The guaranteed round trip (same notes, bars, meters, keys and tempo marks) is for a MIDI file exported with **"Notated rhythm"** and repeats **"as written"**. A playback-style export (the default once playback exists) re-imports with the same note starts for straight music, but articulation lengths, swing and repeats played out are, by nature, part of that file.

Questions for you are in §10.1. The most important: whether a performance's many small tempo changes should become **recorded tempo** (hidden, like your tapped tempo) rather than dozens of printed tempo marks (Q-13-01); and whether Jubelle should suggest **dynamics** from how hard notes were played (Q-13-03).

## 1. Scope and non-goals

### 1.1 Scope
- **Reading** Standard MIDI Files (SMF) of formats 0, 1 and 2, with PPQN or SMPTE time division, every channel message, running status, every meta event and system-exclusive event (used, ignored or reported, never fatal), and an optional RIFF "RMID" wrapper (§5.1).
- **Robustness:** limits, damaged and hostile files, partial recovery (§5.3).
- **Interpreting** the file's timing, tempo, meter, key and text (§5.4, §5.5) and mapping tracks and channels to players, instruments, staves and drum kits (§5.6).
- **Transcription:** the shared engine that turns timed notes into notation: rhythm-kind detection, quantisation (grid, swing, tuplets, minimum value, overlaps, legato and staccato), chords, voice separation, staff splitting, pitch spelling (§5.7). The same engine serves real-time MIDI recording (SPEC-021-R-059) through a common interface; recording itself is specified later.
- **Controllers, pitch bend, program changes, sysex:** what each becomes (§5.8).
- **The import dialog** (content, defaults, preview) and the **import report** and outcome (§5.9, §5.10).
- **Building the document** in one transaction (§5.11).
- **Export** of type 1 files in two modes, from the notation (notated rhythm) and from the performance model (performance), with a stated channel-assignment rule, percussion maps and an export summary (§5.12 to §5.15).
- **Round trips:** what is guaranteed (§5.16, Appendix A).

### 1.2 Non-goals (and where they go)
| Topic | Where |
|---|---|
| MIDI device input and output, hot-plug, MIDI through, latency | SPEC-072 |
| MIDI step-time entry | SPEC-021 §7.11 |
| Real-time recording UI, count-in, takes | SPEC-021 later revision, using §5.7 here |
| How a score is performed (repeats, tempo, swing, articulations, dynamics, humanisation) | SPEC-060 to SPEC-063 (this spec consumes `perform`'s events) |
| Sound generation, General-MIDI sound set, plug-in key switches | SPEC-070, SPEC-071, SPEC-075 |
| MIDI 2.0, Universal MIDI Packets, MIDI Clip Files ("SMF2") | not in this version; C-13-02 |
| A MIDI clipboard flavour (copying notes as MIDI to a DAW) | not in this version `[confirm]` (Q-13-11) |
| Import of a MIDI file **into** an open score (as new players or into a selection) | not in this version, as SPEC-012 §7.2; C-13-12 |
| Karaoke display, lyrics highlighting | not in scope; `.kar` text is only read as lyrics (Appendix C) |
| The dialog's visual design | SPEC-09x (APP-025) |
| Final pitch-spelling and courtesy-accidental rules | SPEC-040 (later owner of spelling); this spec calls the shared spelling service |

## 2. Inputs used

**Owner's requirements and screened material**
- `inputs/user/2026-12-01 Jubelle Next - Begin the Independent Development Process.md`: "MIDI import and export" and "MIDI input and output" in the feature list; black-box comparison of MIDI outputs allowed.
- `inputs/user/2026-11-14 Requirements (authoritative).md` [REQ]: swing is playback-only, "The actual written eighth notes should remain unchanged"; articulation playback "must not alter the written notation"; repeat playback toggles (§5); timeline custom markers "must never appear in the printed score or exported sheet music"; performance ("faster score loading, saving…").
- `inputs/screened/feature-brief.md` [FB]: §M (owner timings "open + MIDI" 39.0 → 37.3 s on a 39-staff, 285-bar score); §Z ("MIDI export: the overrides are not applied for now. Audio export and the saved score keep them"); §AH (the same, "carried forward as an owner question, not as a rule"); §AI (the owner's kind of test: "PDF, MusicXML and MIDI export, then re-import"); §Q, §V, §W (recorded tempo: tapped points, hidden in print, one undo); §AB, §Y (swing feels and scopes; a plain "Swing" text must never change the feel); §AC (built-in General-MIDI-style sounds of the legacy product are not reused).
- `FEATURE_INVENTORY.md`: FIL-007, FIL-008, FIL-053, FIL-028, PLY-009, PLY-029, PLY-139, PLY-144, CND-057, APP-025, APP-110; `DECISIONS.md` DN-35 (third-party files: stays open), OD-18 (via PLY-139).
- `ROADMAP.md` M04, M09; D-009 numbering. `architecture/ARCHITECTURE.md` §13.2 (MIDI), ARCH-R-03 (`jubelle-cli`), ARCH-R-58 (large edits), §9.2 (MIDI export ≤ 0.5 s). `architecture/BENCHMARKS-AND-TESTING.md` (B-MIDI, corpus C6). `DEPENDENCIES.md` D-15 (libremidi, Candidate) and the dependency policy. `LEGAL_RISKS.md` (no MIDI-specific risk; LR-03 applies to the implementation).

**Public standards** (the only sources of the format)
- The MIDI Association (formerly MMA, with AMEI), *MIDI 1.0 Detailed Specification* (document version 4.2.1 as published) [MIDI1]: channel voice and mode messages, running status, system-exclusive framing, registered parameter numbers (RPN 0: pitch-bend sensitivity), controller numbers (0/32 bank select, 1, 6/38 data entry, 7, 10, 11, 64, 66, 67, 100/101, 120 to 127).
- *Standard MIDI Files 1.0* (published as part of, and with, the Detailed Specification) [SMF]: chunk structure, header (`format`, `ntrks`, `division`), variable-length quantities, delta times, track events, running status in files, meta events 0x00 to 0x09, 0x20, 0x2F, 0x51, 0x54, 0x58, 0x59, 0x7F, sysex `F0` and escape `F7` events.
- MIDI Association Recommended Practices, as published: *SMF Lyric Meta Event Definition* (RP-017) `[confirm]` number; *SMF Device Name and Program Name Meta Events* (RP-019) `[confirm]`; *SMF Language and Display Extensions* (RP-026) `[confirm]`; the RIFF-based MIDI file ("RMID", RP-029) `[confirm]`. The MIDI Port meta event (0x21) is widely written but its standing in the published documents is `[confirm]` (C-13-01).
- *General MIDI System Level 1* (1991) [GM1]: the 128 program names and families, the percussion key map on channel 10, "GM System On" sysex; *General MIDI 2* [GM2] only for bank-select conventions of rhythm channels `[confirm]`.
- *MIDI 2.0* and *MIDI Clip File* specifications: named only for the later question C-13-02.

Web fetches were not made for this draft (they need the owner's approval and were not available in the session); the format facts above are restated from the public specifications as the author knows them, and every detail the author is not certain of is marked `[confirm]` (C-13-01).

**Literature** (cited by title; ideas restated in our own words; no code used)
- Peter Desain and Henkjan Honing, "The quantization of musical time: a connectionist approach", *Computer Music Journal* 13(3), 1989 [Desain–Honing]: quantisation as finding the simplest rhythm consistent with performed intervals; why rounding to a fixed grid fails.
- Ali Taylan Cemgil, Peter Desain and Bert Kappen, "Rhythm quantization for transcription", *Computer Music Journal* 24(2), 2000 [Cemgil]: quantisation as a trade-off between timing error and rhythmic complexity (a likelihood times a prior favouring simple grids); the basis of the cost in §5.7.4.
- H. Christopher Longuet-Higgins, *Mental Processes* (MIT Press, 1987), and Longuet-Higgins and C. S. Lee, "The perception of musical rhythms", *Perception* 11, 1982 [Longuet-Higgins]: metrical interpretation of onsets; beats as nested subdivisions.
- Fred Lerdahl and Ray Jackendoff, *A Generative Theory of Tonal Music* (MIT Press, 1983) [GTTM]: the metrical hierarchy (also used by SPEC-021 §8.2).
- David Temperley, *The Cognition of Basic Musical Structures* (MIT Press, 2001) [Temperley]: metre finding, contrapuntal-structure (stream) analysis, the line of fifths for spelling, and key finding.
- Carol L. Krumhansl, *Cognitive Foundations of Musical Pitch* (Oxford University Press, 1990) [Krumhansl]: key profiles and the correlation method of key finding (Krumhansl–Schmuckler), used for key detection (§5.5.2).
- Emilios Cambouropoulos, "Voice and stream: perceptual and computational modeling of voice separation", *Music Perception* 26(1), 2008 [Cambouropoulos 2008]; David Huron, "Tone and voice: a derivation of the rules of voice-leading from perceptual principles", *Music Perception* 19(1), 2001 [Huron]; Albert S. Bregman, *Auditory Scene Analysis* (MIT Press, 1990) [Bregman]: pitch proximity and temporal continuity as the principles of voice separation.
- Elaine Chew and Xiaodan Wu, "Separating voices in polyphonic music: a contig mapping approach" (Computer Music Modeling and Retrieval, 2004; LNCS 3310, 2005) [Chew–Wu]; Jürgen Kilian and Holger H. Hoos, "Voice separation: a local optimisation approach", *Proceedings of ISMIR 2002* [Kilian–Hoos]: voice separation as local cost minimisation; Kilian–Hoos also assign staves jointly, the idea behind §5.7.8.
- Emilios Cambouropoulos, "Pitch spelling: a computational model", *Music Perception* 20(4), 2003; David Meredith, "The ps13 pitch spelling algorithm", *Journal of New Music Research* 35(2), 2006; Elaine Chew and Yun-Ching Chen, "Real-time pitch spelling using the spiral array", *Computer Music Journal* 29(2), 2005: background for spelling (SPEC-021 §12.6 is the rule used).
- Simon Dixon, "Automatic extraction of tempo and beat from expressive performances", *Journal of New Music Research* 30(1), 2001 [Dixon]: beat tracking, for the later option of §5.4.4.
- Anders Friberg and Andreas Sundström, "Swing ratios and ensemble timing in jazz performance: evidence for a common rhythmic pattern", *Music Perception* 19(3), 2002 [Friberg–Sundström]: swing ratios vary with tempo (about 3.5 : 1 slow to about 1 : 1 fast); the range for swing detection (§5.7.5). (Cited in FB §Y as research input.)
- Elaine Gould, *Behind Bars* (Faber Music, 2011) [Gould]: notation conventions for keyboard staves, voices and rests.

**Black-box knowledge** used: none of any program's internals. That notation programs and sequencers commonly offer quantisation grids, triplet options, and piano split points in their MIDI import dialogs is general user-level knowledge; nothing here is designed from any program's behaviour.

## 3. Design principles (the reasoning behind this specification)

**MP1. The file is untrusted.** A MIDI file is binary data from anywhere (SPEC-002-R-87). Its declared lengths, counts and delta times are claims, never allocation sizes. Every structure is bounded before it is allocated (SPEC-002-R-130), parsing is a single forward pass with no recursion (SPEC-002-R-131), and every problem is an expected failure with a report entry, never an assertion.

**MP2. Our own reader and writer.** The SMF format is small (two chunk types, a dozen meta events, the channel messages of MIDI 1.0). Writing our own reader and writer from [SMF] and [MIDI1] costs little, puts every limit and recovery rule under our control, and adds no dependency. libremidi (D-15) remains the candidate for device I/O (SPEC-072); this specification does not use it for files `[confirm]` (C-13-11). Choosing any file library would be an `[owner]` question under the dependency policy.

**MP3. Three stages: decode, interpret, transcribe.** Stage 1 turns bytes into **timed events** per track and checks only framing. Stage 2 interprets events into a **performance description** (notes with exact tick times, a tempo map, meters, keys, texts, controller streams), repairing and reporting. Stage 3 **transcribes** the description into a SPEC-001 staging score, which is then built in one transaction. *Reasoning:* each stage fails differently (refuse the file; drop a damaged event; choose a notation), and stage 3 is the only one that makes musical guesses; isolating it makes the guesses testable on synthetic data and reusable by real-time recording.

**MP4. Exact when the file is exact.** A file whose notes lie on a simple grid (most notation-program exports, every Jubelle export in notated-rhythm mode) is transcribed **without moving any note** (rhythm kind "exact", §5.7.2). Quantisation applies only to performances. *Reasoning:* the owner's kind of test is "export, then re-import" (FB §AI); a quantiser that moves notes in a file that was already exact would fail it for no reason.

**MP5. Notation is a decision, not a measurement (Desain–Honing; Cemgil).** For performances, rounding each onset to the nearest grid point produces unreadable rhythms (a slightly early downbeat becomes a 64th rest). The quantiser instead chooses, **per beat**, the simplest subdivision that explains the onsets well enough, trading timing error against rhythmic complexity. Swing is recognised and written straight (REQ: swing is playback-only).

**MP6. One notation engine.** Once onsets and durations are chosen, durations are written into notated values **only** by SPEC-021's rhythm notation engine (`notate`, §8), and pitches are spelled **only** by the shared spelling service (SPEC-021 §12.6, later SPEC-040). *Reasoning:* imported, pasted, typed and recorded music then follow identical conventions; there is no second rhythm writer to keep consistent (answers SPEC-021 C-21-14 for MIDI).

**MP7. Store intent, not the performance.** Velocities, controller curves and micro-timing describe one performance; the score stores notation (SPEC-001 P4/P5). By default they are **not** kept as per-note overrides; the report says what was dropped, and options (§5.8) keep or convert specific kinds where the owner wants them.

**MP8. Export plays the score through the one performance model.** Performance-mode export uses `perform`'s events (ARCH §13.2), so the file sounds like Jubelle's playback (repeats, swing, articulation lengths, dynamics, tempo) and cannot drift from it. The tempo map is written so that **bars stay aligned** with the file's tick grid (R-116), which keeps the file usable in sequencers.

**MP9. Nothing is lost silently; determinism.** Every skipped or approximated item appears in the import report or export summary (SPEC-002-R-80). The same file and options give the same document; the same snapshot and options give the same bytes (SPEC-002 D1).

**MP10. The standards are the only source of the format.** Every event and field used is traceable to [SMF], [MIDI1], the cited recommended practices or [GM1]. Tolerances for files that break the standard are limited to Appendix C, each with a defined interpretation and a test. No knowledge of how any program reads or writes MIDI files internally is used (CLEANROOM §2).

## 4. Concepts and definitions

| Term | Definition |
|---|---|
| **SMF** | Standard MIDI File: a sequence of chunks, each a 4-byte type, a 4-byte big-endian length and data. `MThd` (header) is first; `MTrk` chunks hold tracks; other types are "alien" chunks and are skipped. |
| **Format** | The header's `format` field: 0 (one track holding all channels), 1 (several tracks played together; by convention the first is the conductor track), 2 (several independent single-track patterns). |
| **Division** | The header's `division` field: if bit 15 is 0, **PPQN** (ticks per quarter note, 1 to 32767); if bit 15 is 1, **SMPTE** timing (a negative frame rate −24, −25, −29 (29.97 drop-frame), −30 in the high byte and ticks per frame in the low byte). |
| **VLQ** | Variable-length quantity: 7 bits per byte, most significant first, continuation flag in bit 7; at most 4 bytes (values up to 0x0FFFFFFF) in SMF. |
| **Delta time** | The VLQ before each event: ticks since the previous event of the same track. |
| **Running status** | Omitting a channel message's status byte when it equals the previous channel message's status in the same track. Meta and sysex events cancel running status in a file [SMF]. |
| **Timed event** | Stage-1 output: (track index, absolute tick, event bytes decoded into a kind and fields, byte offset in the file for the report). |
| **Channel key** | The pair (port, channel) that identifies one MIDI channel stream. Port is 0 unless set by a port meta event (Appendix C, C-11). |
| **Source stream** | One (track, channel key) pair with at least one note; the unit offered in the import dialog (§5.6). |
| **Performance description** | Stage-2 output: per source stream, a list of **note records** (onset tick, offset tick, key 0–127, on-velocity, off-velocity, file offset), controller and pitch-bend streams, program changes; plus the global tempo map (tick ↔ seconds), meter map, key map, texts. Private to the importer. |
| **Rhythm kind** | Per source stream and globally: **exact** (onsets and offsets lie on a simple grid, §5.7.2), **onsets exact** (onsets lie on such a grid, some offsets do not, R-130) or **performed**. |
| **Beat window** | A span of one beat (or a beat group for tuplets spanning beats) over which the quantiser chooses one subdivision (§5.7.4). |
| **Subdivision** | A division of a beat window into *n* equal parts. Candidate sets are relative to the beat's natural division (R-128): for an undotted beat 1, 2, 4, 8, … natural and 3, 6 (5, 7 if enabled) as tuplets; for a dotted beat 1, 3, 6, 12, … natural and 2, 4 as tuplets (duplets, quadruplets). |
| **Grid unit** | The shortest value the user allows (the "smallest note" option), e.g. a sixteenth. |
| **IOI** | Inter-onset interval: the time from a note's onset to the next onset in the same voice. |
| **Transcription engine** | §5.7: rhythm-kind detection, quantisation, swing and tuplet detection, chords, voice separation, staff split, spelling, and the hand-over to `notate`. Shared with real-time recording. |
| **Staging score** | Stage-3 output: SPEC-001 terms (players, bars, cells, voice streams of segments, attachments, spanners), private to the importer, as SPEC-012 §4 `[confirm]`. |
| **Import transaction** | The single SPEC-001 transaction creating the imported document (SPEC-020-R-117). |
| **Import report, outcome** | SPEC-010-R-114's report, with SPEC-012-R-28's outcomes (S1, S2, P, F2, F3) `[confirm]` C-13-03. Codes here start with `MI-`. |
| **Notated-rhythm export** | Export from the notation: written durations exactly, tempo marks and gradual changes, no swing, no articulation lengths, no humanisation (§5.13). |
| **Performance export** | Export from `perform`'s events: what playback plays (§5.14). |
| **Conductor track** | Track 0 of an exported file: title, copyright, tempo, meter, key and marker events, no notes. |
| **Export summary** | The list, after export, of the score's data a MIDI file cannot hold (§5.15; the mechanism of SPEC-012-R-104). |
| **MIDI-expressible subset** | Appendix A: the data for which round trips are guaranteed. |

## 5. Normative requirements

Conventions: MUST, SHOULD, MAY as in RFC 2119. "M R-nnn" means SPEC-001-R-nnn; "M INV-nnn" means SPEC-001-INV-nnn. Event names follow [SMF] and [MIDI1]; hexadecimal values are written `0xNN` or as status bytes `9n` (n = channel 0–15; channel "10" in user language is n = 9).

### 5.1 Formats read and written
*Covers FIL-007, FIL-008, FIL-053.*

**SPEC-013-R-01** **Read.** The importer MUST read SMF formats 0, 1 and 2 with either PPQN or SMPTE division, recognised by content (the bytes `MThd` at offset 0, SPEC-010-R-113) whatever the file's extension (`.mid`, `.midi`, `.smf`, `.kar`, `.rmi`, none).

**SPEC-013-R-02** **RMID wrapper.** A file beginning `RIFF` whose form type is `RMID` SHOULD be accepted by reading its `data` sub-chunk as an SMF (RIFF chunk walking bounded by R-10's limits; RIFF chunk sizes are **little-endian**, unlike SMF's, and each RIFF chunk is padded to an even length; other sub-chunks ignored with an `info` entry; *0.2, R13 m2*) `[confirm]` against the published RMID recommended practice (C-13-01). The format registry (SPEC-010-R-113) MUST recognise it by content.

**SPEC-013-R-03** **Unknown formats.** A header `format` value other than 0, 1 or 2 MUST be read as format 1 if the file contains more than one `MTrk` chunk and as format 0 otherwise, with a `repaired` entry (`MI-FORMAT-UNKNOWN`). *Reasoning:* the track layout, not the number, decides how to read the file; refusing would lose music that is otherwise readable.

**SPEC-013-R-04** **Write.** The exporter MUST write SMF **format 1** with PPQN division (R-109), as a `.mid` file. It MUST NOT write formats 0 or 2, SMPTE division, or RMID in this version (Q-13-12: format 0 as an option).

**SPEC-013-R-05** **MIDI 2.0.** MIDI Clip Files and Universal MIDI Packet data are not read or written in this version. A file that is recognisably a MIDI Clip File (its published header signature, `[confirm]` C-13-02) MUST be refused with "This is a MIDI 2.0 clip file. Jubelle can read MIDI 1.0 files (.mid) only for now." (outcome F2).

**SPEC-013-R-06** **The standards are the only source.** Every chunk, event, field and default used by the reader and writer MUST be traceable to [SMF], [MIDI1], the cited recommended practices or [GM1] (cited by section in the implementation's mapping tables). Behaviour for files that break the standard is limited to Appendix C (MP10; CLEANROOM §2; the SPEC-906 scan applies to the implementation).

### 5.2 The reader pipeline
*Covers FIL-007, FIL-028; ARCH §13.2; ARCH-R-58; SPEC-002-R-50.*

**SPEC-013-R-07** The importer MUST run these stages, each a pure function of its input plus options, on worker and IO contexts (never on the editing context E, SPEC-002-R-50):

| Stage | Input → output | Fails how |
|---|---|---|
| S0 Recognise | bytes → SMF / RMID / MIDI Clip File / not MIDI | not MIDI → SPEC-010 D4 message; clip file → R-05 |
| S1 Chunk scan | bytes → header + list of chunk spans | no usable header or no track → F2; damaged chunk framing → repaired (R-15) |
| S2 Decode | each `MTrk` span → timed events | per track: damage ends the track early with `repaired` (R-16), never fatal for the file |
| S3 Interpret | timed events → performance description (§5.4 to §5.6, §5.8) | per event: repairs and skips |
| S4 Analyse | performance description + options → **proposals** (rhythm kind, meter, key, swing, instrument and staff proposals) for the dialog (§5.9) | never fails |
| S5 Transcribe | performance description + chosen options → staging score (§5.7) | per bar and staff: repairs; an unwritable bar is left as a rest (R-20) |
| S6 Build | staging score → one SPEC-001 transaction on a new, unpublished document | invariant failure → R-21 |
| S7 Validate and adopt | full validator (M R-181); adoption by E in O(1) (SPEC-002-R-50) | — |

S0 to S4 run once when the file is chosen; S5 (for the preview, on a window of bars) reruns whenever the user changes an option (§5.9); S5 to S7 run for the whole file on **Import**.

**SPEC-013-R-08** **One transaction, one step.** The document MUST be created by one transaction (S6); a new document MUST start with an empty history rooted at the imported state and a journal whose first base is that state (SPEC-020-R-117). It receives a new document UUID (M R-217; SPEC-010-R-114). The importer MUST NOT write any file (SPEC-010-R-114).

**SPEC-013-R-09** **Cancellation and progress.** S1 to S6 MUST check the job's cancellation token (SPEC-002 §5.4) at least once per 1 MiB of input decoded, once per 10 000 note records interpreted or transcribed, and once per non-empty cell transcribed (R-134); a cancelled import leaves nothing behind and shows no report. Progress MUST be reported as the fraction of bytes decoded (S2) and of bars transcribed (S5) for the "working…" state of SPEC-020-R-117.

### 5.3 Robustness: limits, damaged and hostile files, recovery
*Covers FIL-007; SPEC-002-R-87, R-130, R-131; SPEC-901 §5.13; aligned with SPEC-012 §5.3 `[confirm]` C-13-03.*

#### 5.3.1 Limits
**SPEC-013-R-10** The reader MUST enforce these limits, checked **before** the corresponding allocation (SPEC-002-R-130), each producing outcome F2 with a plain message naming the limit (code `MI-F-LIMIT`: "This MIDI file is too large or too complex for Jubelle to import safely (more than 20 million events).") and never a crash, hang or unbounded allocation, unless the row says otherwise. Values are proposals `[confirm]` (C-13-04) and MUST be at least 4× the largest figure measured on the C2 reference documents' MIDI exports (performance mode, repeats unrolled), the rule SPEC-010-R-08 and SPEC-012-R-18 use:

| # | Limit | Value | When exceeded | Coordinated with |
|---|---|---|---|---|
| L1 | file size | 256 MiB | F2 before reading | SPEC-012 L1 (1 GiB of XML; SMF is ≈ 10× denser) |
| L2 | chunks (all types) | 65 536 | F2 | `ntrks` is 16-bit |
| L3 | events in the file (all tracks, all kinds) | 20 000 000 | F2 | ≈ 4× an estimate for STRESS-100×1000 performed with repeats |
| L4 | note records (paired notes) | 5 000 000 | F2 | — |
| L5 | absolute time of any event | ≤ 2³² ticks **and** ≤ 100 000 bars at the meter map in force **and** ≤ 24 hours by the tempo map | events beyond are dropped, the track ends there, `MI-TIME-BEYOND-LIMIT` (`skipped`); the file is still imported | SPEC-012 L9 (measures per part) |
| L6 | length of one meta event's data | 1 MiB (text meta events: 64 KiB used, the rest dropped with `repaired`) | the event is skipped (`skipped`), decoding continues after it | SPEC-012 L5 |
| L7 | length of one sysex event | 1 MiB; total sysex data 16 MiB | the event is skipped; after the total, all further sysex events are skipped with one entry | — |
| L8 | tempo events | 1 000 000 | further tempo events ignored, `approximated` | — |
| L9 | source streams (track × channel key) with notes | 1 000 | F2 | SPEC-012 L7 (parts) |
| L10 | simultaneously sounding notes per channel key | 128 (one per key, R-53) | — (structural) | [MIDI1] |
| L11 | players created | 1 000; staves per player 4 | F2 / clipped with `approximated` | SPEC-012 L7, L8 |
| L12 | importer memory | ≤ 48 bytes × events + 64 bytes × note records + 64 MiB, above the input bytes `[confirm]` once implemented | an internal check; exceeding it is a defect (fuzz finding) | SPEC-002-R-130 (c) |
| L13 | flows (format 2 patterns) | 1 000 | F2 | — |

**SPEC-013-R-11** **Declared lengths are claims.** No allocation MAY be sized from a chunk length, `ntrks`, a VLQ data length or any other count read from the file without first clipping it to the bytes remaining in the file and to the limits above. Growth of event and note arrays MUST be amortised and checked against L3, L4 and L12 at every growth step.

**SPEC-013-R-12** **Arithmetic.** Absolute ticks MUST be accumulated in unsigned 64-bit integers and checked against L5 after every delta. All conversions of ticks to rational whole-note positions (tick / (4 × PPQN), exact) and of ticks to seconds MUST use SPEC-001's checked arithmetic (M R-002) or checked 64-bit integer arithmetic; an overflow drops the event with `skipped`, never the file.

**SPEC-013-R-13** **No recursion, bounded loops.** Every stage MUST be iterative (SPEC-002-R-131). Every loop over input MUST advance by at least one byte or one event per iteration, so a file cannot cause an infinite loop (in particular: a VLQ of more than 4 bytes, a zero-length chunk, a running-status data byte stream, a meta event of length 0).

**SPEC-013-R-14** **Time bound.** For any input within L1, S0 to S3 MUST complete in time linear in the input size (no step may be worse than O(n log n) in events), so that the hang oracle of SPEC-901-R-85 (1 s per MB of input) holds with a margin of 4. The later stages S4 to S7 are bounded by R-134.

**SPEC-013-R-134** *(0.2, R13 M6)* **Transcription bound.** S4 to S7 MUST complete in time O(*n* log *n*) in the number *n* of note records, plus O(bars + non-empty cells), for every input within the limits and every option setting, so that SPEC-901-R-85's hang oracle (including its 10 s total) holds for the whole import. In particular: the staff-split DP of R-72 MUST consider at most 24 sounding notes per slice and at most 26 states per slice (a slice with more sounding notes uses a fixed split at its median pitch, `MI-SPLIT-FALLBACK`, counted); R-59's collision count MUST be computed after sorting, not by pairs; swing, tuplet and key analyses MUST be single passes over windows; S5 MUST visit only cells that receive notes, pedal spanners or lyrics (every other cell stays missing, i.e. a bar rest, M R-045); and no per-bar or per-cell work may be proportional to the number of staves times bars when most cells are empty.

#### 5.3.2 Damaged framing and recovery
**SPEC-013-R-15** **Chunks.** The chunk scan MUST apply, in order:
1. `MThd` with length < 6 → F2 (`MI-F-HEADER`). Length > 6: the first 6 bytes are read, the rest skipped (`info`, Appendix C, C-01).
2. A chunk whose declared length runs past the end of the file: an `MTrk` is read up to the end of the file (`repaired`, "The file is cut short in track *n*; Jubelle read it as far as it goes."); an alien chunk ends the scan.
3. After the header, bytes that do not form a 4-character chunk type of printable ASCII: the scanner MUST search forward for the next `MTrk` signature, at most 64 KiB ahead, and resume there with a `repaired` entry; if none is found the scan ends (C-02).
4. `ntrks` disagreeing with the number of `MTrk` chunks found: the chunks found are used (`info`), up to L2.
5. No `MTrk` chunk at all, or only empty ones → F2 (`MI-F-NO-TRACKS`, "This MIDI file contains no music.").

**SPEC-013-R-16** **Track decoding.** Within one `MTrk`, decoding MUST stop the track (keeping every event decoded so far) with a `repaired` entry naming the track and the musical position of the last good event, when: a delta-time VLQ exceeds 4 bytes or runs past the chunk end; a data byte (< 0x80) appears where a status is needed and no running status is in effect; a status byte 0xF1–0xF6 or 0xF8–0xFE (system common and real-time bytes, which are not file events) appears as an event status (C-03 tolerates 0xF8–0xFE in one case); a meta or sysex length VLQ is malformed or runs past the chunk end. *Reasoning:* inside a track, a framing error leaves no reliable way to find the next event, so the prefix is the most that can be trusted; the other tracks are unaffected.

**SPEC-013-R-17** **End of track.** Events after an End-of-Track meta event (0x2F) in the same chunk MUST be ignored (`info`, C-04). A track without End of Track ends at its chunk end (`info`). The End of Track's own time MAY extend the music (trailing silence) only up to the end of the bar containing it; an End of Track lying **exactly on a bar line** belongs to the bar that **ends** there, never to the next one (*0.2, R13 M5*; R-133).

**SPEC-013-R-18** **Running status.** Running status MUST be honoured for channel messages (status 0x80–0xEF) and MUST be cancelled by any meta (0xFF) or sysex (0xF0, 0xF7) event [SMF]. A data byte after a meta or sysex event with a previous channel status still remembered MUST be read with that status, with one `repaired` entry per file (C-05), because files with this deviation exist and the intended meaning is unambiguous.

**SPEC-013-R-19** **Values out of range.** Every field MUST be range-checked after decoding: a data byte with bit 7 set inside a channel message ends the track (R-16); a key signature `sf` outside −7…+7 or `mi` outside 0…1, a time signature with numerator 0 or denominator exponent > 6, a tempo of 0 µs per quarter: the event is skipped (`repaired`) and the previous value stays in force. A PPQN division of 0 → F2 (`MI-F-HEADER`).

**SPEC-013-R-20** **Transcription failures.** If transcription (S5) of one bar of one staff fails (arithmetic overflow, an inconsistency no rule repairs, `notate` failing with `X-NOT-NOTATABLE`), that cell MUST be written as a voice-1 bar rest (M R-045) and one `skipped` entry recorded ("Bar 37, Piano: this bar couldn't be written as notation and was left empty."); S5 continues with the next bar. This MUST never happen for exact-kind input (R-55) whose grid is expressible in the bar (T-13-22).

**SPEC-013-R-21** **Build failures.** If S6 or S7 fails an invariant (a defect in S3 to S5), the importer MUST retry once with every attachment and spanner of the failing bar range removed and reported (`MI-INTERNAL-REPAIR`, `skipped`), and if that fails abandon the import with outcome F3, logging the error code and location without content (SPEC-002-R-80). Every F3 is a defect (fuzz oracle, SPEC-901-R-85). *Same rule as SPEC-012-R-26* `[confirm]` C-13-03.

**SPEC-013-R-22** **No contract violations from input.** Every check in S0 to S5 MUST be an expected failure (result value, SPEC-002-R-76), never an assertion (SPEC-002-R-87).

**SPEC-013-R-23** **Partial files.** When R-15 or R-16 cut a track short, the importer MUST still import the readable music without asking (unlike SPEC-012-R-24, which asks, because a truncated XML file is usually useless past the cut while a MIDI file's tracks are independent), and the report MUST begin with the truncation entry, so the outcome is **P** (partial) `[confirm]` C-13-03. *Reasoning:* in a type 1 file a damaged track rarely affects the others; refusing or asking adds a step for no benefit, but the user must see the damage first.

### 5.4 Timing, tempo and meter
*Covers FIL-053 ("tempo, key and time maps"); M R-028 to R-034, R-097 to R-103.*

#### 5.4.1 Ticks and positions
**SPEC-013-R-24** **PPQN files.** A tick *t* MUST map to the exact musical time *t* / (4 × PPQN) whole notes from the start of the track (or flow, for format 2). Musical time in a PPQN file is independent of the tempo map; tempo events only set the speed [SMF].

**SPEC-013-R-25** **SMPTE files.** A file with SMPTE division has time in seconds only (frames × ticks per frame; 29 means 29.97 frames per second, treated as 30000/1001 for timing `[confirm]`). The importer MUST convert seconds to musical time with a **constant tempo**: the file's first tempo event if any (some files carry one), else 120 quarters per minute [SMF's default tempo `[confirm]`], and MUST mark every source stream as rhythm kind **performed** (§5.7.2), with an `approximated` entry ("This file is timed in seconds, not in beats; Jubelle assumed a steady tempo of ♩ = 120. Choose the tempo in the dialog if the bars don't line up."). The dialog MUST let the user set this tempo and the position of the first downbeat (§5.9). Beat tracking (Dixon) MAY be added later as an option; it is not required in this version.

#### 5.4.2 Tempo map
**SPEC-013-R-26** **Tempo events.** Set Tempo (0x51, 3 bytes: microseconds per quarter note *u*) MUST give the tempo 60 000 000 / *u* quarters per minute, an exact rational, from its tick on. Before the first tempo event the tempo is 120 quarters per minute [SMF] `[confirm]`. In format 1, tempo events MUST be taken from **all** tracks (the standard places them in the first track; files that place them elsewhere are tolerated, C-06); two at the same tick from different tracks → the one in the lower-numbered track wins (`repaired`). In format 2, each track has its own tempo map.

**SPEC-013-R-27** **Tempo marks or recorded tempo.** The importer MUST classify the tempo map into **printed tempo marks** and, optionally, a **recorded tempo take** (M R-101), by the option "Tempo changes" with values:
- `marks` — every tempo change becomes a tempo mark (M R-097) at its position (quantised to the grid of §5.7);
- `recorded` — the first tempo becomes a printed tempo mark; changes are kept as one recorded-tempo take covering the flow (M R-101: tempo points at the quantised positions, transition `step`; take input source ~~recorded as "MIDI file" `[confirm]` C-13-06, since M R-101 lists key, mouse, MIDI note, sustain pedal~~ *(0.5, A-XREF-3)* `imported` (M R-101)), and the recorded track is enabled;
- `auto` (default `[owner]` Q-13-01) — tempo events are grouped into **stable sections** (consecutive events whose tempo stays within ±3 % of the section's first tempo for at least two bars); each stable section's start becomes a printed tempo mark with the section's median tempo rounded to the nearest whole BPM (or to 0.5 BPM if within 0.25 of a half value); if the remaining fluctuations within sections differ from the printed tempo by more than 1 %, they are kept as a recorded take (as `recorded`) so that playback still follows the original timing. A file with at most one tempo event per 4 bars on average is treated as `marks`.

*Reasoning:* a performance recorded to a click has one tempo; a rubato performance or a sequenced ritardando has hundreds of tempo events. Printing hundreds of marks makes the score unreadable, and dropping them loses the music's timing. Jubelle already has a place for hidden, editable tempo detail (the recorded tempo the owner taps, FB §V, §W), so the importer uses it. Printed marks are never changed by the recorded take (M R-102).

**SPEC-013-R-28** **Gradual changes.** The importer SHOULD recognise a run of ≥ 4 tempo events moving monotonically by ≥ 5 % in total within ≤ 8 bars, and, in `auto` and `marks`, write it as a gradual tempo change (M R-098; "rit." or "accel.", target the run's final tempo as absolute BPM, curve linear) instead of separate marks, with an `info` entry. The recorded take (if any) still holds the exact values.

**SPEC-013-R-29** **Tempo text.** Tempo marks created by import MUST show the metronome mark only (beat unit: the meter's beat, e.g. dotted quarter in 6/8, with BPM converted accordingly) and no text, unless a marker or text event at the same tick reads as a tempo word (Appendix C, C-09: a small fixed list such as "Allegro", "Swing", "Ballad"), which then becomes the mark's text. A text that names swing MUST NOT set a swing feel (M R-107); swing is only ever set by R-64.

#### 5.4.3 Meters and bars
**SPEC-013-R-30** **Time signatures.** Time Signature (0x58: `nn`, `dd`, `cc`, `bb`) MUST give the meter `nn` / 2^`dd` (M R-032, one group). `cc` (MIDI clocks per metronome click) MUST be used only as a hint for the beat grouping of ambiguous meters, counting 24 clocks per quarter note [MIDI1]: for 6/4 and 6/2, a click of a dotted half (`cc` = 72) or a dotted whole (`cc` = 144) selects compound grouping (two dotted beats), any other value the meter's default; for every other meter the default beat grouping of M R-032 applies (compound meters such as 6/8 already beat in dotted quarters) and `cc` is ignored. `bb` (notated 32nd notes per MIDI quarter) other than 8 MUST be ignored with an `info` entry `[confirm]` its intended meaning (C-13-01). Taken from all tracks as R-26.

**SPEC-013-R-31** **Bars.** Bars MUST be laid out from the meter map: a bar starts at tick 0 and each bar's length is the nominal duration of the meter in force. A time signature event that falls **inside** a bar MUST end that bar early as an irregular bar (M R-028, `irregular = true`) and start the new meter at the event, with a `repaired` entry ("Bar 12: the time signature changed in the middle of the bar; the bar was shortened."). Files without any time signature MUST use 4/4 [SMF default `[confirm]`] with an `info` entry, and the dialog offers a meter choice (§5.9).

**SPEC-013-R-32** **Pickup.** If the first note of the whole file starts after the first bar line by less than one bar, and the time before it is silent in every track, the importer MUST propose (dialog, default **on** when every stream is exact or onsets exact (R-55, R-130) and the leading silence is a whole number of the smallest grid unit used by the file, as Jubelle's own exports write a pickup (R-132); for performed files, default **on** only when the first note lies on a beat of the last half of the bar and the second bar line is the first strong onset `[confirm]` T-13-12) to make the first bar a **pickup** (M R-030) containing only the notes before the first full bar, shifting nothing: the bar lines stay where the meter map put them, and the leading silence becomes the pickup's missing first part. The user can also set "first downbeat at" a position in the dialog for files whose bars were not aligned when recorded.

**SPEC-013-R-33** **End.** The last bar MUST be the bar containing the last note offset (or End-of-Track per R-17); it is completed with rests to its full length (not made irregular), because a final irregular bar is a notational choice the file does not express (R-133 reads the forms that Jubelle's export writes).

**SPEC-013-R-133** *(0.2, R13 M5)* **Irregular bars from the file.** The importer MUST read: (a) a Time Signature that lasts exactly one bar, between two Time Signatures equal to each other, whose bar is shorter or longer than that meter's bar, as an **irregular bar** (M R-028 `irregular = true`, actual duration = the one-bar meter's duration) of the surrounding meter, not as two meter changes (`MI-IRREGULAR-BAR`, `info`); (b) leading silence as a pickup by R-32; (c) the conductor track's End of Track as the end of the last bar by R-17. These are the forms R-132 writes; a file using them otherwise is read the same way.

#### 5.4.4 Later option: tempo and meter detection
**SPEC-013-R-34** A performance recorded without a click (one tempo event, bars not aligned to the music) cannot be barred correctly from the file alone. In this version the dialog MUST let the user set the tempo, meter and first downbeat by hand (§5.9) and the report MUST say when the alignment looks wrong (`MI-BARS-UNALIGNED`, `approximated`: fewer than 40 % of onsets within ±10 % of a beat of any grid, a test the analysis computes). Automatic beat tracking (Dixon; Temperley's metre model) MAY be specified in a later revision `[owner]` Q-13-10.

### 5.5 Keys, text and markers
*Covers FIL-053; M R-007, R-074, R-075, R-108 to R-111, R-141.*

#### 5.5.1 Key signatures from the file
**SPEC-013-R-35** **Key events.** Key Signature (0x59: `sf` −7…+7, `mi` 0 major / 1 minor) MUST give a standard key (M R-108) with mode major or minor, in **concert pitch** (MIDI keys are sounding pitches). Taken from all tracks as R-26; key events in different tracks at the same tick that disagree → the lower track wins (`repaired`). A key event inside a bar MUST be moved to the start of the **next** bar if it is in the second half of the bar, else to the start of its own bar, with an `info` entry (M R-109 requires bar-start keys; mid-bar keys are optional and not produced by import).

**SPEC-013-R-36** **Per-track keys.** In format 1, a key event in a track other than the one supplying the global key, and different from the global key at that time, MUST be ignored with an `info` entry; local keys (M R-110) are not created by import `[confirm]`, because MIDI files rarely mean "this instrument has a different key signature".

#### 5.5.2 Key detection
**SPEC-013-R-37** **When there are no key events** (or the option "Key" is set to `detect`), the importer MUST detect one key per flow by the Krumhansl–Schmuckler method: the duration-weighted pitch-class distribution of all pitched notes (percussion excluded) is correlated with the 24 rotated major and minor key profiles (the probe-tone profiles of Krumhansl and Kessler, "Tracing the dynamic changes in perceived tonal organization in a spatial representation of musical keys", *Psychological Review* 89(4), 1982, as presented in [Krumhansl]; Temperley's revised profiles [Temperley, ch. 7] are the alternative to evaluate, `[confirm]` T-13-13), and the best-correlating key is chosen; ties are broken towards fewer accidentals, then major. If the best correlation is below 0.5 `[confirm]` T-13-13, the result is "open / atonal" (M R-108 "no key signature"), and the spelling window is C major's (SPEC-021-R-136 step 1). The chosen key is shown in the dialog, can be changed there, and is reported (`MI-KEY-DETECTED`, `approximated`).

**SPEC-013-R-38** **Key changes** SHOULD be detected only when the option "Detect key changes" is on (default **off**): the same correlation over windows of 8 bars with a hop of 2 bars; a change is accepted only where a different key wins in ≥ 3 consecutive windows with a margin of ≥ 0.1 in correlation, and is placed at the start of the first bar of the first winning window whose first strong onset is in the new key's scale `[confirm]`. *Reasoning:* a wrong key change is more harmful to readability than a missing one; the conservative default leaves modulations to the user, and spelling still follows context (§5.7.9).

**SPEC-013-R-39** **Written key.** For transposing instruments the written key is derived from the concert key by M R-111; import creates no written-key overrides.

#### 5.5.3 Text, lyrics and markers
**SPEC-013-R-40** **Text encoding.** SMF text is bytes without a declared encoding (except where RP-026's conventions apply, `[confirm]` C-13-01). Each text MUST be decoded as UTF-8 if it is valid UTF-8 (a byte-order mark is removed), else as windows-1252 (which also covers ISO-8859-1 printable characters), then normalised to NFC; control characters other than those R-43 uses are removed. One `info` entry per file records a windows-1252 fallback. *Reasoning:* modern tools write UTF-8; older Western files are mostly Latin-1-family; a deterministic rule beats guessing per string.

**SPEC-013-R-41** **Names and metadata.** Meta events MUST be used as follows:

| Meta event | Use |
|---|---|
| 0x03 Sequence/Track Name in the first track of format 0 or 1 | score title (M R-007) if the file has more than one track with notes, or if it differs from every other track name; otherwise also that track's player name |
| 0x03 Track Name in other tracks; 0x04 Instrument Name | player name (0x03 first, else 0x04) for that track's source streams (§5.6); an Instrument Name preceded by a Channel Prefix (0x20) applies to that channel's stream only |
| 0x02 Copyright Notice | metadata copyright (first one; others appended with "; ") |
| 0x01 Text Event | lyrics if R-43 applies; a tempo word (R-29); otherwise kept only with option "Keep text events as staff text" (default **off**); counted in the report |
| 0x05 Lyric | lyrics (R-42) |
| 0x06 Marker, 0x07 Cue Point | R-44 |
| 0x08 Program Name, 0x09 Device Name (RP-019 `[confirm]`) | a hint for instrument matching (0x08 only); otherwise ignored (`info`) |
| 0x00 Sequence Number | format 2: flow number hint; otherwise ignored |
| 0x20 Channel Prefix | associates the following meta and system-exclusive events in the track with a channel (as [SMF]) until the next channel event or the next Channel Prefix |
| 0x21 MIDI Port | sets the port of the track's channel key (C-11) `[confirm]` |
| 0x54 SMPTE Offset | ignored (`info`); start time is the file's tick 0 |
| 0x0A to 0x0F (reserved by [SMF] for further text types) | read as 0x01 Text Event (*0.2, R13 m1*) |
| 0x7F Sequencer-Specific; any other meta type | ignored (`info`, one per type, counted) |

**SPEC-013-R-42** **Lyrics.** Lyric events (0x05) MUST become lyric syllables (M R-075), verse 1, attached to the event in the **same track** whose onset is the latest at or before the lyric's tick, within one grid unit (or, if the lyric's track has no notes, in the source stream whose onsets match the lyric ticks best: the stream with the largest number of lyric ticks that coincide with its onsets within one grid unit, ties to the lower track). Syllabic type MUST be derived from hyphens: a syllable ending in "-" is `begin` or `middle` (the hyphen is removed); one following such a syllable is `middle` or `end`; otherwise `single`. Several lyrics on one event within one verse are joined (`repaired`). A lyric with no event near it is dropped (`skipped`, grouped). Extenders are not created (the file does not state melismas) `[confirm]`.

**SPEC-013-R-43** **Karaoke text.** If a file has no Lyric events and its Text events follow the widely used karaoke text conventions (Appendix C, C-10: syllables in Text events, "/" or "\" starting a new line, "@"-prefixed header texts), the importer SHOULD read those Text events as lyrics by R-42, with an `info` entry; "@" texts are ignored except that "@T" texts MAY fill an empty title `[confirm]` (C-13-01: this convention is not a MIDI Association standard).

**SPEC-013-R-44** **Markers and cue points.** By the option "Markers become" (default `timeline markers` `[owner]` Q-13-04):
- `timeline markers` — each Marker or Cue Point becomes a timeline custom marker (M R-141) with the text as name, at the quantised position; they never print [REQ Timeline];
- `rehearsal marks` — each becomes a rehearsal mark (M R-074) with an explicit label (the text, trimmed to 16 characters), moved to the nearest bar start;
- `ignore`.
A marker whose text reads as a tempo word is handled by R-29 as well. Markers at the same position with the same text are merged.

### 5.6 Tracks and channels to players, instruments and staves
*Covers FIL-007; M R-013 to R-027, R-060.*

**SPEC-013-R-45** **Source streams.** The importer MUST form one **source stream** per (track, channel key) pair that has at least one note record (format 1); in format 0 the single track is split by channel key; in format 2 each track is a separate flow (R-49) and is split by channel key within it. Tracks without notes contribute only global data (tempo, meter, key, text). Streams are listed in file order (track, then channel).

**SPEC-013-R-46** **Default mapping, one stream → one player.** Each source stream MUST by default become one player with one instrument (M R-013, R-015). The dialog lets the user (a) exclude a stream, (b) merge streams into one instrument (e.g. a piano split over two tracks: one staff per stream, or all streams into one staff set), (c) change the instrument type, (d) choose one or two staves and the split (R-72). Merging is proposed automatically when two adjacent streams with the same or no program have names that pair as left and right hand (Appendix C, C-12: "RH"/"LH", "Right"/"Left", "Treble"/"Bass", "Upper"/"Lower", with the instrument's name otherwise equal) `[confirm]`.

**SPEC-013-R-47** **Instrument matching.** The instrument type MUST be chosen, in this order, mirroring SPEC-012-R-38 `[confirm]` C-13-03: (1) the stream's name (Track Name, else Instrument Name, else Program Name) matched against the catalogue's names and abbreviations (case- and accent-insensitive); (2) the stream's **first** program change (and bank select, if any) through a table from General MIDI program numbers to catalogue types (owned by the instrument catalogue, `[confirm]` C-13-07), choosing the catalogue's default type of that family (e.g. GM 57 "Trumpet" → B♭ trumpet; GM 66 "Alto Sax" → E♭ alto saxophone; GM 1 "Acoustic Grand Piano" → piano); (3) a generic instrument by the stream's pitch range (a treble or bass "Instrument" with no transposition), with `approximated`. Every match below (1) yields a grouped `info` entry ("Track 3: matched to Alto Saxophone from its General MIDI sound."). *Reasoning:* names are what the user wrote and are the strongest evidence; GM programs are only a sound choice and many files leave every track on program 1, so they are a hint only (as the task states).

**SPEC-013-R-48** **Percussion.** A stream on channel 10 (n = 9) MUST be treated as unpitched percussion, unless its bank select or name clearly indicates a melodic instrument (GM2 melodic bank on channel 10, `[confirm]` C-13-01), and a stream on another channel MUST be treated as percussion when its bank select indicates a GM2 rhythm bank (CC 0 = 120) `[confirm]`, or the user marks it so. For a percussion stream, the importer MUST create a **drum kit** instrument (catalogue "Drum set" when the keys span kit components, otherwise the catalogue's single percussion instrument matching the only key, e.g. GM key 54 → tambourine) with a drum-kit definition (M R-025) of **one component per distinct key used**: name from the GM1 percussion map (or "Percussion key *k*" outside it), playback key = *k*, stem-export category from the instrument catalogue's table (C-13-07; SPEC-012-R-94 cites the same table since SPEC-012 v0.3, review R13 m3) (35/36 → kick, 37/38/40 → snare, 42 → closed hi-hat, 46 → open hi-hat, 44 → hi-hat pedal, 48/50 → high tom, 45/47 → mid tom, 41/43 → floor tom, 51/53/59 → ride, 49/57 → crash, 54 → tambourine, else other percussion), and staff position, notehead and stem direction from the catalogue's kit layout for that key `[confirm]` C-13-07 (default: a five-line kit staff with conventional drum-set positions per the catalogue). Notes become unpitched notes (M R-060). Variants are not created (MIDI has no notehead information).

**SPEC-013-R-49** **Format 2.** Each track with notes MUST become its own **flow** (M R-010) with its own tempo, meter and key map from that track; the players are the union of all flows' streams matched by name and instrument (streams with the same name and type in different flows are the same player; a player not in a flow is tacet there). Format 2 files are rare; this mapping keeps "independent patterns" independent.

**SPEC-013-R-50** **Player order and groups.** Players MUST be ordered by the catalogue's score order when every stream matched by (1) or (2) of R-47 `[confirm]` (so a big band file comes in saxes, trumpets, trombones, rhythm), otherwise in file order; the dialog shows the order and lets the user change it. Player groups (M R-014) are created from the catalogue's family groups only when the score order is used.

**SPEC-013-R-51** **Numbered players.** Players with equal names after matching ("Trumpet", "Trumpet") MUST be numbered (M R-013 numbering) in their order; names ending in numbers are handled as SPEC-012-R-37 `[confirm]`.

**SPEC-013-R-52** **Program changes later in a stream.** A later program change in a pitched stream that maps (R-47 (2)) to a **different** catalogue type MUST create an **instrument change** (M R-016) for that player at the start of the run of rests before the first note after it (or at that note if there is none), with an `info` entry, if the option "Program changes become instrument changes" is on (default **on** `[confirm]`); otherwise, and for changes within the same type, the change is ignored (counted in the report). Program changes in percussion streams are ignored (kit changes are not modelled).

### 5.7 The transcription engine
*Covers FIL-007, FIL-053 (quantisation options, ROADMAP M04); PLY-029 and SPEC-021-R-059 (shared with real-time recording); SPEC-021 §8 and §12.6 reused.*

The engine takes, per source stream (or merged instrument), a list of note records with times in **musical time** (rational whole notes, from R-24 or R-25), plus the bar map, meter map, key map and options, and produces per staff and bar the voice streams that `notate` writes. Every step is deterministic: the same input and options give the same output on every platform (SPEC-002 D1). Times below are musical unless stated; where a tolerance is given in milliseconds it is converted to musical time with the tempo in force.

#### 5.7.1 Note records
**SPEC-013-R-53** **Pairing.** A Note On with velocity > 0 starts a note; a Note Off, or a Note On with velocity 0, ends one [MIDI1]. For each channel key and key number, a note-off MUST end the **earliest** still-open note of that key (first in, first out), so that every onset is kept. A note-on for a key that is already sounding on the same channel key MUST be kept as a new note (the earlier one stays open until a note-off, by the FIFO rule); if two notes of the same key on the same channel key then overlap, the earlier one is ended at the later one's onset (`info`, grouped, C-07). A note-off with no open note is ignored (`info`, grouped). Notes still open at the end of their track end at the track's last event time (`repaired`, grouped: "12 notes had no end in the file; they were ended at the end of the track."). A note of zero length (on and off at the same tick) is kept with length 0 and treated by R-71's grace rule or dropped (`skipped`, grouped) if that option is off.

*Reasoning:* the overlapping same-key case cannot sound as two notes on one MIDI channel anyway; ending the earlier note at the re-strike reproduces what a listener hears and keeps every attack.

**SPEC-013-R-54** **Velocity and off-velocity** are carried in the note record for analysis (R-87) and are not stored in the document unless an option of §5.8 says so.

#### 5.7.2 Rhythm kind: exact or performed
**SPEC-013-R-55** For each source stream the engine MUST test whether it is **exact**: there is a grid *g* in the set {a quarter divided by 1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64, 96} (in PPQN files, only grids that divide the PPQN-tick grid exactly) such that **every** onset and offset of the stream lies on *g* (exactly, in rational time), and the finest such *g* is no finer than a 1/96 of a quarter. The stream's **rhythm kind** is then `exact` with grid *g*; otherwise `performed`. A file is reported as "already quantised" when every stream is exact. The dialog MAY let the user force `performed` (to simplify an over-detailed exact file) or force `exact` (to keep a performed file's ticks; durations that `notate` cannot express are then handled by R-20). *Reasoning:* exports of written rhythm put every event on such a grid; performances essentially never do (one onset off the grid breaks it). The test is cheap and exact, so it cannot misclassify an exact file (MP4). That other notation programs' exports have this shape is an expectation, not an observation: many shorten notes for playback, which R-130 handles, and the claim MUST be checked by black-box observation of files we produce (current Jubelle and Jubelle Next exports) `[confirm]` (*0.2, R13 M3*). A stream that is not exact is next tested for **onsets exact** (R-130).

**SPEC-013-R-56** For `exact` streams, R-57 to R-71 MUST NOT move any onset or offset, except the exact swing re-mapping of R-129: tuplet detection still runs (R-65) to decide which onsets are written as tuplets, but only from the exact positions (an onset at 1/3 of a beat is a triplet). Legato filling (R-68), staccato marking (R-69) and minimum-value rules (R-71) do not apply, except the optional grace rule of R-131; overlaps are handled by voice separation (§5.7.8); unpitched streams follow R-136.

**SPEC-013-R-130** *(0.2, R13 M3)* **Onsets exact.** A stream that is not `exact` but whose **onsets** all lie on a grid *g* of R-55's set (same conditions) MUST be of rhythm kind `onsets exact` with grid *g*. For it: onsets MUST NOT be moved (except by R-129's swing re-mapping), R-57 to R-66 do not run except tuplet detection from the exact positions (as R-56) and swing analysis (R-129); offsets are quantised by R-67 to the grid *g* (or the subdivision R-65 chose for the beat), and R-68 to R-71 (performed rules) then apply to durations only. The dialog shows such a file as "exact (note lengths tidied)". *Reasoning:* files written from notation but played with shortened notes (articulation lengths, a playback gate; Jubelle's own performance-mode export) have exact starts; treating them as performances would put their correct starts at risk and lose MP4's promise for no gain.

#### 5.7.3 Chord onsets
**SPEC-013-R-57** In `performed` streams, before quantisation, onsets of notes that start within the **chord tolerance** of each other (default 35 ms, option 0 to 100 ms; Appendix of options §5.9) MUST be clustered into one **onset cluster** (single-linkage, earliest-first: a note joins the cluster if its onset is within the tolerance of the cluster's first onset), and the cluster's onset is the median of its members' onsets (lower median for even counts). *Reasoning:* a pianist's chord is spread over 10–40 ms; quantising each note separately could put one note of a chord on a different grid point. Intentional rolled chords (arpeggios) longer than the tolerance are kept as separate onsets; the report MAY suggest an arpeggio sign later (not in this version).

#### 5.7.4 Onset quantisation
**SPEC-013-R-58** **Options.** The quantiser MUST accept: **smallest note** (grid unit: eighth, sixteenth (default), thirty-second; or `auto` = the coarsest of these for which ≥ 95 % of clusters lie within 20 % of a grid unit of a grid point after subdivision choice `[confirm]`); **tuplets** (`off`, `triplets` (default), `triplets and sextuplets`, `all` adding quintuplets and septuplets); **swing** (`auto` (default), `straight`, `swung eighths`, `swung sixteenths`, §5.7.5); **strength** (100 % default: onsets move fully to the chosen grid; lower values are not offered, because notation needs exact positions; the option exists only for recording, SPEC-021-R-059 `[confirm]`).

**SPEC-013-R-128** *(0.2, R13 M1)* **Subdivisions relative to the beat.** Candidate subdivisions and their complexities MUST be defined relative to the **natural division** of the beat window's beat (M R-032 beat grouping): for an **undotted** beat (simple meters, and the half-note beat of 2/2) the natural subdivisions are 1, 2, 4, 8, 16, 32 and the tuplet subdivisions are 3, 6, 12 (and 5, 7 if allowed); for a **dotted** beat (compound meters: 6/8, 9/8, 12/8, 6/4 with compound grouping) the natural subdivisions are 1, 3, 6, 12, 24 and the tuplet subdivisions are 2 and 4 (duplets and quadruplets). Complexity c(*s*) MUST be the subdivision's rank in its own class: natural 1, 2, 3, 4, 5, 6 in increasing order; tuplets as R-59's tuplet values (3 → 3.5, 6 → 5, 5 and 7 → 6, 12 → 7) for undotted beats, and 2 → 3.5, 4 → 5 for dotted beats. "The grid unit" (R-58) limits natural subdivisions to the smallest note; tuplet subdivisions are never finer than the grid unit's tuplet equivalent. Tuplet ratios (R-65) MUST be: in undotted beats *s* : (the natural subdivision with the next lower power of two); in dotted beats 2 : 3 for duplets and 4 : 6 for quadruplets (Gould's usual compound-time forms `[confirm]` with SPEC-021's tuplet conventions). *Reasoning:* the beat's natural division is what a musician reads as "plain": eighths in 6/8 are threes of the dotted-quarter beat, and treating 2 as the simplest division there would write ordinary 6/8 eighths as duplets.

**SPEC-013-R-59** **Per-beat subdivision choice** (after Cemgil; Desain–Honing). For each beat window *w* of each stream (a beat of the meter's beat grouping, M R-032; for tuplets spanning beats, see R-62), let *O* be the onset clusters in *w* (an onset within half a grid unit before the window's start belongs to the window whose start it is nearest). For each candidate subdivision *s* allowed by the options and by R-128 (natural subdivisions up to the grid unit; tuplet subdivisions never finer than the grid unit's tuplet equivalent), compute

  cost(*s*) = Σ over *o* ∈ *O* of (d(*o*, *s*) / *u*)² + λ · c(*s*) + μ · collisions(*s*)

where d is the distance from *o* to the nearest point of *s* (in seconds, via the tempo map), *u* is the **timing scale** (default 25 ms, `[confirm]` T-13-10), c(*s*) the **complexity** of *s* (for undotted beats: 1 for 1, 2 for 2, 3 for 4, 4 for 8, 5 for 16, 6 for 32; 3.5 for 3, 5 for 6, 6 for 5 and 7, 7 for 12; for dotted beats as R-128), λ the **simplicity weight** (default 1.0 `[confirm]`), and collisions(*s*) the number of pairs of distinct clusters that would land on the same point of *s* (μ = 100, so a grid that merges two distinct onsets is chosen only when nothing else fits). The subdivision with the least cost MUST be chosen; ties go to the lower complexity, then to the natural subdivision. collisions(*s*) MUST be counted after sorting the clusters' nearest points (linear after the sort, R-134). Each onset then moves to its nearest point of the chosen subdivision; a cluster exactly half-way between two points moves to the earlier one.

*Reasoning:* the squared error is the log-likelihood of a Gaussian timing deviation; the complexity term is a prior that prefers the rhythms musicians write most (Cemgil's formulation, simplified to a per-beat decision so that it is fast, local and explainable in the report). The collision term keeps distinct attacks distinct. Choosing per beat instead of a fixed grid avoids the classic failures of fixed-grid quantisation (a triplet forced to sixteenths, or a late downbeat producing a 32nd rest).

**SPEC-013-R-60** **Beat-window anchoring.** An onset within half a grid unit **before** a beat MUST be eligible to move forward onto that beat (it belongs to that beat's window), so that early downbeats are not written as notes in the previous beat. An onset may never move by more than half the window's length.

**SPEC-013-R-61** **Quantisation report.** For each stream the engine MUST record: the number of onsets moved by more than one third of the chosen subdivision step (each such place is a "check here" location), the largest movement (in ms and as a fraction of a beat), and the number of beats written with each tuplet subdivision; the report shows these grouped per player (§5.10).

#### 5.7.5 Swing detection
**SPEC-013-R-62** **Detection.** With swing `auto`, the engine MUST, per flow, examine every **quarter-note span** (a span of one quarter note starting on a quarter-note position of the bar) that is a natural division of the beat (R-128: undotted beats only, so 4/4, 2/4, 3/4, 2/2 and 3/2 qualify and compound meters do not), **per source stream** (percussion included; windows are not pooled across streams, and the counts are summed per flow; *0.2, R13 m4*), containing exactly two onset clusters of which the first is on the span's start (within 0.1 of the span) and compute the second's position *p* as a fraction of the span (0 to 1). If at least 24 such spans exist and at least 60 % of them have *p* in [0.55, 0.78], the flow is **swung eighths** with **swing ratio** r = *p̃* / (1 − *p̃*) where *p̃* is the median of those *p* (so *p̃* = 0.667 gives 2 : 1). The same test on **eighth-note spans** (sixteenth pairs) detects **swung sixteenths**. The bounds correspond to ratios of about 1.22 : 1 to 3.5 : 1, the range Friberg–Sundström report across tempi; `[confirm]` T-13-11. Swing is **applied automatically** only when *p̃* ≤ 0.72 (about 2.6 : 1); a median in (0.72, 0.78] is ambiguous with notated dotted-eighth–sixteenth rhythms and is shown in the dialog as a choice ("heavy swing" or "dotted rhythms") with the default **dotted rhythms (no swing)** `[owner]` Q-13-15 (*0.2, R13 M2*). Exact and onsets-exact streams follow R-129. A detection may also be **local**: if the swung test passes in some sections of ≥ 8 bars and fails clearly (≥ 60 % of *p* in [0.45, 0.55]) in others, the result is a list of sections.

**SPEC-013-R-63** **Effect on notation.** In a swung section, the quantiser MUST treat the swung offbeat as the straight eighth (or sixteenth) offbeat (for exact and onsets-exact streams, by R-129's exact re-mapping): the candidate subdivision 2 (or 4) is evaluated with its offbeat point moved to *p̃*, and onsets near *p̃* are written on the straight offbeat; triplet subdivisions remain candidates for real triplets. **Written eighths stay straight** [REQ "The actual written eighth notes should remain unchanged"; "All swing processing should affect playback only"]. A long note ending at the swung offbeat is likewise ended at the straight offbeat.

**SPEC-013-R-64** **Effect on playback.** When swing is detected (or chosen), the importer MUST create the swing assignment so that playback swings: the score default feel (M R-105 scope 1) for a whole-flow detection when the document has one flow, else a positional swing change (scope 2) at the flow's start (*0.2, R13 m4*), and positional swing changes (scope 2) for local sections, each restricted to nothing (all players). The feel MUST be, by option (default `[owner]` Q-13-02): (a) a **custom fixed-ratio feel** named "Swing from MIDI file (r : 1)" (M R-104, a fixed ratio, subdivision eighth or sixteenth) — proposed default, because it reproduces the file; or (b) the built-in feel whose ratio at the detected tempo is nearest to *r* (requires SPEC-061's feel values, not yet specified). The automatic swing marking (M R-214) then behaves as for any swing assignment. The report states the detected ratio and where swing applies.

**SPEC-013-R-129** *(0.2, R13 M2)* **Swing in exact and onsets-exact streams.** Swing analysis (R-62) MUST also run on `exact` and `onsets exact` streams. Such a stream counts as swung only when (a) at least 60 % of its eligible spans have their second onset at **one** exact position *p** in [0.55, 0.78], and (b) the stream has no onset that only a genuine tuplet or dotted reading explains: for *p** = 2/3, no onset at 1/3 of any quarter-note span; for *p** = 3/4, no onset at 1/4 or 1/2 of a span that also has an onset at 3/4; for other *p**, no onset at any other non-zero position of a span (conditions `[confirm]` T-13-11). When the flow is swung by this test, every onset (and offset) at *p** of a span MUST be re-mapped **exactly** to the straight offbeat (1/2 of the span), and the swing feel is created as R-64 with r = *p** / (1 − *p**); the report says "Swing detected in an exact file (2 : 1); eighths written straight" (`MI-SWING-DETECTED`). Otherwise the exact positions stay, so written triplets and dotted rhythms are kept. The dialog MUST offer to turn the re-mapping off. *Reasoning:* a file swung at exactly 2 : 1 or 3 : 1 (Jubelle's own built-in 2:1 and 3:1 feels with humanisation off; a sequencer's triplet swing) is on an exact grid, yet the owner requires its eighths written straight [REQ]; condition (b) separates it from music that really is written in triplets or dotted rhythms, which never needs the re-mapping.

#### 5.7.6 Tuplets
**SPEC-013-R-65** **Within one beat**, tuplet subdivisions (R-128) are candidates of R-59 and win only by cost; a beat window that chooses one becomes a **tuplet** (M R-041) with R-128's ratio (e.g. 3 : 2, 6 : 4, 5 : 4, 7 : 4 in undotted beats; 2 : 3, 4 : 6 in dotted beats) and the unit value of one subdivision step. **Across beats**, the engine MUST also evaluate, for each pair of consecutive beats forming one beat group (level 1 of SPEC-021-R-068, e.g. a half of 4/4) or a whole 2/4 or 3/4 bar `[confirm]`, the candidate "3 in the time of 2 beats" (quarter-note triplets in 4/4); it wins only if its cost is lower than the sum of the two beats' best costs by a margin of λ (so the simpler beat-wise reading is preferred at equal fit). Tuplets never cross a bar line (M R-043). Nested tuplets are not produced by import.

**SPEC-013-R-66** **Tuplet output.** A window written as a tuplet MUST be passed to `notate` as an **atomic block** (SPEC-021-R-067): a tuplet container whose content is computed by applying `notate`'s rules inside the tuplet's own hierarchy (SPEC-021-R-069 step 3) to the window's segments in tuplet-internal time. A note sounding beyond the tuplet window is split at the window's end and tied (`notate` cannot tie into or out of an atomic block otherwise) `[confirm]` C-13-08 with SPEC-021.

#### 5.7.7 Durations: offsets, legato, staccato, overlaps, short notes
**SPEC-013-R-67** **Offsets.** In `performed` streams, each note's offset MUST be quantised to the grid of the window containing it (the subdivision chosen by R-59 for that window, or the grid unit where the window has no onsets), with the half-way rule of R-59; an offset never moves before its own quantised onset plus one grid unit (a note never vanishes).

**SPEC-013-R-68** **Legato fill.** With the option **legato fill** on (default **on**), if the gap between a note's quantised offset and the next onset **in the same voice** (after §5.7.8) is shorter than or equal to the **fill threshold** — the larger of one grid unit and 25 % of the note's IOI `[confirm]` T-13-14 — but not longer than a quarter of the IOI plus one grid unit, the note MUST be extended to the next onset (no rest is written). Longer gaps become rests. *Reasoning:* players release keys before the next note; notation writes the full value unless a rest is meant. A fixed fraction of the IOI scales with tempo and note length, while the grid-unit floor protects short notes.

**SPEC-013-R-69** **Staccato.** With the option **"Mark short notes staccato"** (default **off** `[owner]` Q-13-05), a note whose performed length (unquantised) is at most 45 % of its written value after the legato fill, and whose IOI is at most a quarter at the tempo in force or 400 ms, MUST be written at its full value with a staccato articulation (M R-066), instead of a shorter value plus a rest. With the option off, R-68 decides between filling and a rest.

**SPEC-013-R-70** **Overlaps.** If a note's quantised offset is later than the next onset in its voice (legato overlap), it MUST be ended at that onset when the overlap is at most the larger of one grid unit and 25 % of the note's length; a larger overlap means the notes are simultaneous lines, and voice separation (§5.7.8) places them in different voices or ties as R-75 says.

**SPEC-013-R-71** **Minimum value and grace notes.** Notes whose quantised length would be 0 (performed length below half a grid unit and ending before the next grid point) MUST be: with the option **"Very short notes become grace notes"** (default **on** for `performed` streams `[confirm]`), written as an acciaccatura grace note (M R-052) before the next event of the same voice if that event starts within one grid unit after it, otherwise lengthened to one grid unit; with the option off, lengthened to one grid unit, possibly taking the time from the following note's onset only if the next onset is on a later grid point (never moving another note). Each grace or lengthened note is counted in the report. **Exact streams:** replaced by R-131 in 0.2 (review R13 M4); no note of an exact stream is changed by this requirement.

**SPEC-013-R-131** *(0.2, R13 M4)* **Reading grace notes back from exact files.** With the option **"Read Jubelle's grace notes back"** (default **off**), in `exact` and `onsets exact` streams, a note of at most a 32nd note MUST become an acciaccatura grace note of the following note when, and only when: it ends exactly at the onset of a note of the same stream (its principal), its **only** overlap is with the note immediately before it in the same pitch line (the nearest note in pitch sounding at its onset), and that note ends exactly where the short note ends (the shape R-111 writes); consecutive such notes form one grace group. Each grace note made is counted (`MI-GRACE-MADE`, `approximated`). With the option off, such notes are ordinary notes. *Reasoning:* a MIDI file cannot mark grace notes, and a timing rule cannot tell them from ordinary short notes in every case (a thirty-second-note run over a held note looks the same); the option keeps exact files exact by default (MP4) and lets the owner re-read Jubelle's own exports when wanted. Grace notes are therefore outside the round-trip guarantee (Appendix A item 6).

#### 5.7.8 Staves, chords and voices
**SPEC-013-R-72** **Staff split.** For an instrument with two staves (catalogue keyboard instruments, harp; or any instrument the user sets to two staves), notes of the merged source streams MUST be assigned to the upper or lower staff by the option **split**:
- `by hand` (default): a minimum-cost assignment computed by dynamic programming over the sequence of onset slices (the set of notes sounding from each distinct quantised onset). In each slice, every candidate **split pitch** between adjacent sounding notes (plus "all up" and "all down") is a state; the cost of a state is (a) the distance in semitones of the split from middle C, weighted 0.05; (b) a **hand span** penalty of 10 per hand whose notes in the slice span more than 14 semitones (a major ninth plus a whole tone `[confirm]`); (c) a **continuity** penalty of 2 for every note that was assigned to the other staff in the previous slice while still sounding; (d) a **leap** penalty of 0.2 per semitone by which each hand's lowest (upper hand) or highest (lower hand) note moves from the previous slice. Ties go to the split nearest middle C, then the higher split. *Reasoning:* a fixed split at middle C sends a melody that dips below C4 to the bass staff and back; following the hands (Kilian–Hoos assign staves together with voices for the same reason) keeps lines on one staff.
  The DP is bounded by R-134 (at most 24 sounding notes considered per slice; above that, the slice uses a fixed split at its median pitch, counted in the report as `MI-SPLIT-FALLBACK`).
- `fixed at` a pitch (default middle C, C4 = key 60): notes at or above it go to the upper staff.
- `by stream`: each source stream to one staff (for files that keep the hands on separate tracks).
Once assigned, a staff's notes are separated into voices independently; cross-staff notation (M R-048 staff shift) is not produced by import.

**SPEC-013-R-73** **Chords.** Within a staff, notes whose quantised onsets **and** quantised offsets are equal MUST be grouped into one chord. Notes with equal onsets but different offsets are not grouped; they are separated into voices by R-74, or, when only one voice is allowed, the longer ones are tied (R-75).

**SPEC-013-R-74** **Voice separation** (after Cambouropoulos 2008, Huron, Chew–Wu, Kilian–Hoos). Each staff MUST have a maximum voice count *V* (option: 1 to 4; default 1 for single-line instruments (winds, brass, voice), 2 for keyboard staves, guitar and harp; unpitched percussion staves follow R-136 `[confirm]`). Chords (R-73) are assigned to voices in onset order by a minimum-cost greedy assignment with one-slice lookahead, where at each onset the chords starting there are matched to voices that are free (their previous chord has ended, allowing the overlap tolerance of R-70) and the cost of assigning a chord to a voice is: (a) the pitch distance in semitones between the chord's top note and the voice's previous chord's top note (pitch proximity; Huron; Bregman), weight 1; (b) 24 for opening a voice that has not been used in the bar when an already open voice is free (prefer fewer voices); (c) 12 for each **voice crossing** created (a higher voice's note below a lower voice's note at the same time); (d) 6 if voice 1 would not be the highest sounding voice at that onset (top line in voice 1, Gould). If no voice is free, R-75 applies. Within a bar, a voice that is silent between its notes is filled with rests in voice 1 and with spaces or rests in voices ≥ 2 per SPEC-021's `secondaryVoiceFill` (SPEC-021-R-075 item 4). *Reasoning:* the cost terms encode the perceptual principles the cited literature establishes (pitch proximity, avoidance of crossing, few streams); a greedy assignment with short lookahead is deterministic, linear in the number of notes and easy to explain; full global optimisation (contig mapping) is not needed for the default of two voices and may be added later.

**SPEC-013-R-75** **More lines than voices.** When a chord starts while all *V* voices are still sounding, the engine MUST end the voice whose current chord would end soonest at the new onset and tie nothing (the earlier note is shortened: "approximated, notes shortened to fit two voices", grouped per bar), except that for *V* = 1 and equal onsets with different offsets (R-73), the chord is written with the **shortest** offset and the notes that sound longer are continued as tied notes in the next chord(s) where they are still sounding, if those chords exist; otherwise they are shortened. Every shortening is counted in the report with its locations. *Reasoning:* notation with a fixed number of voices cannot show every overlap of a pedalled performance; shortening loses only sustain that the pedal marking (R-82) usually restores in playback, and it never loses an attack.

**SPEC-013-R-136** *(0.2, R13 M9)* **Unpitched percussion.** For unpitched streams (R-48), the engine MUST: (a) assign voices from the kit components' **default voices** (M R-025; at most 2; a component without a default voice follows its default stem direction: up → voice 1, down → voice 2), instead of R-74's cost-based separation, unless the user chooses "one voice" in the dialog; (b) ignore the file's note lengths (a drum note's length in a MIDI file carries no musical information) and give each chord the duration up to the next onset in its voice, capped at the end of the beat group containing its onset (level 1 of SPEC-021-R-068), with rests only for the remainder; (c) not apply R-68 to R-71's legato, staccato and minimum-value rules, except that notes closer together than the grid unit are written per R-59 as usual. Onsets are quantised (performed) or kept (exact, onsets exact) as for pitched streams. *Reasoning:* conventional drum-set notation writes hands and feet in two voices and fills each value to the next hit (Gould, *Behind Bars*, the chapter on percussion; the cap `[confirm]` with SPEC-040's later percussion conventions); writing the file's arbitrary lengths would put rests after nearly every hit.

#### 5.7.9 Pitch spelling
**SPEC-013-R-76** Pitched notes MUST be spelled by the shared automatic spelling service of SPEC-021 §12.6 (SPEC-021-R-136, line of fifths after Temperley), in its "imports" mode (SPEC-021-R-137: the whole staff as context, processed left to right), using the key map from §5.5 (file, detected or chosen key) and the staff's chords and lines. The concert spelled pitch is stored (M R-056); written spellings derive from it (M R-111); no written-spelling overrides are created. When SPEC-040 (spelling and courtesy accidentals) supersedes SPEC-021 §12.6 as owner of the spelling rules, import MUST use SPEC-040's service unchanged; this specification defines no spelling rule of its own `[confirm]` C-13-09. *(0.4, R24; SPEC-040 review R20 M1.)* SPEC-040 now owns the rules (SPEC-040-R-10; SPEC-021 v0.7 R-136 refers to it): import MUST call SPEC-040's spelling service (§5.2, R-11) in the **concert key domain**, with concert pitches and the concert key map, since the concert spelling is what is stored.

#### 5.7.10 Writing notation
**SPEC-013-R-77** For each staff and voice, the engine MUST build a **voice stream** (SPEC-021-R-067) per bar: sound segments (chords with their notes, ties out of the segment where a note continues into the next bar or chord), rest segments, space segments, and atomic tuplet blocks (R-66); and pass it to `notate` (SPEC-021 §8) with the score's rhythm options (SPEC-021-R-073), splitting at bar lines and writing ties. The importer MUST NOT write notated values by any other means (MP6). Rests created here are **implicit** for `notate` (SPEC-021-R-075) so that the rhythm tidy groups them by the conventions.

**SPEC-013-R-78** For `exact` streams, values that `notate` cannot express in the bar's context (e.g. a 1/5 of a whole note outside a quintuplet) MUST first be offered to R-65's tuplet detection from the exact positions; if still not expressible, the event MAY carry an explicit logical duration with `irregularNotation` (M R-037) and be reported (`approximated`), rather than moving the note.

#### 5.7.11 Shared with real-time recording
**SPEC-013-R-79** The transcription engine (§5.7.1 to §5.7.10) MUST be one module with an interface independent of files: input = note records with musical times (or with seconds plus a tempo map), the bar map, meter and key maps, the options of §5.9, an optional time range and target staves; output = staging voice streams plus the quantisation report. SMF import and real-time MIDI recording (SPEC-021-R-059) MUST both use it, so that the same notes and options give the same notation in both paths (a test, T-13-27). *Reasoning:* the owner gets one quantiser to learn, and every improvement or fix applies to both.

### 5.8 Controllers, pitch bend, program changes, velocities and system-exclusive data
*Covers FIL-007; M R-054, R-085 (pedal), R-152 (playback setup); MP7.*

**SPEC-013-R-80** **What each kind becomes.** The importer MUST treat channel data as follows, and the report MUST give, per player, the count of each kind that was dropped:

| Data [MIDI1] | Becomes | Default |
|---|---|---|
| Note On/Off velocity | analysis only (R-54); optionally per-note velocity overrides (R-86) or suggested dynamics (R-87) | dropped |
| CC 64 sustain pedal | pedal spanners (R-82) | kept for keyboard instruments and harp; dropped for others |
| CC 66 sostenuto, CC 67 soft pedal | pedal spanners of kind sostenuto / una corda (R-82) | as CC 64 |
| CC 7 channel volume, CC 10 pan | the player's mixer channel state (M R-152): the last value at or before the first note of the stream, mapped to volume and pan by R-81; later changes dropped | initial value kept |
| CC 0 / CC 32 bank select | instrument matching hint (R-47, R-48) | used, not stored |
| Program change | instrument matching (R-47) and instrument changes (R-52) | used, not stored as a number |
| CC 1 modulation, CC 11 expression, CC 2 breath, other controllers, channel pressure, polyphonic key pressure | dropped | dropped |
| Pitch bend | dropped (R-83) | dropped |
| RPN/NRPN sequences (CC 98–101, 6, 38, 96, 97) | dropped; RPN 0 (pitch-bend sensitivity) read for R-83's report | dropped |
| Channel mode messages (CC 120–127) | dropped | dropped |
| System-exclusive (`F0`, `F7`) | dropped, counted (R-85) | dropped |

**SPEC-013-R-81** **Volume and pan.** CC 7 value *v* MUST set the instrument's mixer volume to 40 · log10(*v* / 127) dB (the curve the General MIDI recommendations give for volume `[confirm]` C-13-01; *v* = 0 → muted at −∞ is stored as the mixer's minimum, not as mute), clamped to the mixer's range; CC 10 value *p* MUST set pan to (*p* − 64) / 63 clamped to −1…+1. *Reasoning:* the initial mix of a file is part of its arrangement (a quiet pad, a panned guitar), while changing volumes during the music are performance automation that the score has no place for.

**SPEC-013-R-82** **Pedal.** For streams on instruments with pedal (catalogue: keyboards and harp, or any stream when the user ticks "Keep pedal"), sustain values ≥ 64 MUST be "down" and < 64 "up" [MIDI1 on/off convention for switch controllers]; each down-to-up span becomes one pedal spanner (M R-085, kind sustain, style per the score default) on the **lower staff** of a two-staff instrument (else the only staff), with its start and end quantised to the grid of §5.7.4; an up-and-down within one grid unit inside a span becomes a **pedal change** point of that spanner rather than two spanners. Spans shorter than one grid unit are dropped (counted). Half-pedalling values are treated by the threshold only (`info` if the stream has many values other than 0 and 127). Sostenuto and soft pedals map likewise to their kinds.

**SPEC-013-R-83** **Pitch bend.** Pitch-bend messages MUST NOT change pitches or create glissandos, falls or bends in this version; they are dropped with a count per player ("Piano: 214 pitch-bend messages were not imported."). *Reasoning:* turning a bend curve into a jazz articulation or glissando needs recognition rules that the file cannot confirm; a wrong "fall" is worse than none. A later revision MAY recognise falls and scoops from bend shapes `[owner]` Q-13-09.

**SPEC-013-R-84** **Program changes** are used only as R-47 and R-52 say; the program number is not stored (the instrument's sound comes from the playback setup of its catalogue type, SPEC-071).

**SPEC-013-R-85** **System-exclusive** messages MUST be skipped and counted; a General MIDI, GS or XG reset message MAY be named in the `info` entry ("The file asks for a General MIDI device; this doesn't change the import.") `[confirm]` the published byte patterns (C-13-01).

**SPEC-013-R-86** **Keep velocities** (option, default **off**): each note's on-velocity MUST be stored as its playback velocity override (M R-054). The report says that playback will use the file's velocities instead of the dynamics. *Reasoning:* useful for a performance the owner wants to hear as played; off by default because overrides on every note stop dynamics markings from working (MP7).

**SPEC-013-R-87** **Suggest dynamics** (option, default **off** `[owner]` Q-13-03): per staff, the engine MUST compute the mean on-velocity of each bar (bars without notes carry the previous level), smooth it with a moving median over 3 bars, map it to the nearest dynamic of the table pp ≈ 33, p ≈ 49, mp ≈ 64, mf ≈ 80, f ≈ 96, ff ≈ 112 (the reverse of R-110's export table), and place a dynamic (M R-071) at the first note of a bar where the mapped level differs from the current one and stays different for at least 2 bars, plus one at the first note of the staff. Hairpins are not created. Each dynamic created is tagged as imported (`approximated` entry, grouped). *Reasoning:* velocity is the only loudness information a MIDI file has; a coarse, stable mapping gives a starting point without cluttering the score.

### 5.9 The import dialog: choices, defaults and preview
*Covers APP-025 (content; the presentation is SPEC-09x), FIL-007.*

**SPEC-013-R-88** **When it appears.** After S0 to S4 (R-07), the importer MUST show the import dialog with every choice pre-set to the proposals of S4. **Import** with the defaults MUST be one click (or Enter). The dialog MUST NOT appear when importing several files at once with "Use the same choices for all" (SPEC-010-R-97 multi-file import), or from the command-line harness (ARCH-R-03), which take options as parameters. A preference "Remember my last choices" (default on) MUST restore the user's last **global** choices (grid, tuplets, swing mode, legato, staccato, grace notes, markers, tempo changes, keep velocities, suggest dynamics), never per-file proposals (instruments, key, meter) `[confirm]` SPEC-09x.

**SPEC-013-R-89** **Content.** The dialog MUST show:
1. **File summary:** format, number of tracks, length (bars and minutes), whether the file is "exact" (from a notation program) or "played" (rhythm kind, R-55), detected tempo range, meter, key and swing (with ratio).
2. **Tracks list:** one row per source stream: include (checkbox), name (editable), proposed instrument (editable, with the reason: "from the track name", "from the General MIDI sound", "guessed from the range"), staves (1 or 2, with the split option of R-72 for two), voices (1 to 4), percussion (yes/no), note count, and a merge control (R-46).
3. **Rhythm:** smallest note (R-58), tuplets, swing (auto / straight / eighths / sixteenths with ratio; for exact files, the exact re-mapping of R-129 on or off; for ambiguous long–short pairs, "heavy swing" or "dotted rhythms", R-62), legato fill, short notes as grace notes, "Read Jubelle's grace notes back" (R-131), drums in one voice or two (R-136), staccato marks, chord tolerance (under "More"), timing scale and simplicity (under "More", with plain names: "Timing precision" and "Prefer simpler rhythms").
4. **Bars and keys:** meter (from file / choose), first downbeat (for SMPTE and unaligned files), pickup (R-32), key (from file / detect / choose), detect key changes, tempo changes (marks / recorded / auto, R-27).
5. **Other:** markers become (R-44), keep text events as staff text, keep pedal, program changes become instrument changes, keep velocities, suggest dynamics.

**SPEC-013-R-90** **Preview.** The dialog MUST show a preview of the selected track (default: the first included stream) over a window of 8 bars (scrollable through the file), recomputed off E whenever an option changes (S5 on that window only, then a temporary layout of those bars). Before the layout engine exists (M06), the preview MAY be a **text summary** of the window (per bar: notes, rests, tuplets, voices, moved onsets) `[confirm]` ROADMAP M04/M06. The preview MUST also mark, in the window, the onsets moved by more than one third of a step (R-61). A preview computation superseded by a newer option change MUST be cancelled. The preview MUST equal the imported result for the same bars and options (T-13-26).

**SPEC-013-R-91** **Defaults.** The defaults MUST be: smallest note `auto` (between eighth and thirty-second); tuplets `triplets`; swing `auto`; legato fill on; very short notes as grace notes on; "Read Jubelle's grace notes back" off (R-131); exact swing re-mapping on when R-129 detects swing; ambiguous long–short pairs → dotted rhythms (R-62, Q-13-15); drums in two voices (R-136); staccato marks off; chord tolerance 35 ms; key `from file` if the file has key events, else `detect`; detect key changes off; tempo changes `auto`; markers → timeline markers; text events dropped; pedal kept for keyboards and harp; program changes → instrument changes on; keep velocities off; suggest dynamics off; voices per R-74; staves: two for keyboard and harp instruments, else one; split `by hand`. For `exact` files the rhythm options are shown but disabled with "This file is already exact; notes will not be moved" and a "Treat as played" switch (R-55); for `onsets exact` files, only the note-length options are enabled (R-130). Default values marked `[confirm]` or `[owner]` elsewhere in §5 stay so.

**SPEC-013-R-92** **Validation in the dialog.** Choices that cannot work MUST be prevented, not reported after import: merging a percussion stream with a pitched one; more than 4 staves per instrument; a split pitch outside 0–127.

**SPEC-013-R-93** **Duplicate import.** Before S1, the importer MUST compute the file fingerprint (SPEC-010-R-97: SHA-256 of the bytes) and, if the library already holds a project imported from it, the dialog MUST say so and offer to open the existing project (SPEC-010-R-116; FB §G), as SPEC-012-R-34.

### 5.10 Import outcome and report
*Covers FIL-028; SPEC-010-R-114; SPEC-901-R-70; aligned with SPEC-012 §5.4 `[confirm]` C-13-03.*

**SPEC-013-R-94** **Outcomes.** Every import MUST end in exactly one outcome, with the meanings of SPEC-012-R-28: **S1 Clean** (no entry above `info`), **S2 With notes** (any `approximated`, `repaired` or `skipped` entry), **P Partial** (a track was cut short, R-23), **F2 Refused** (not a MIDI file, clip file, limits, no tracks, bad header), **F3 Failed** (internal failure, R-21). The quantisation of a `performed` file is always at least S2, because moving notes is an approximation the user should check.

**SPEC-013-R-95** **Entries.** Each entry MUST use SPEC-010-R-114's record: a stable code from Appendix B, a severity, a location as the user sees it (player name, staff number when the instrument has several, displayed bar number, beat; for file-level entries "Track *n*" with its name), and a plain-language message from the message catalogue (SPEC-901-R-24), without byte offsets or event names unless the user opens "technical details" (which may show the track number, tick and byte offset). Entries with the same code and parameters except location MUST be grouped with their locations listed on expansion, as SPEC-012-R-29.

**SPEC-013-R-96** **Summary first.** The report MUST begin with a **transcription summary** in plain language, before the grouped entries:
1. "Rhythm: exact (from a notation program), no notes moved" or "Rhythm: played; quantised to sixteenths with triplets; *k* notes moved by more than a third of a step (largest: 48 ms)";
2. swing ("Swing detected, about 2.2 : 1, bars 1–64; eighths written straight"), tempo ("Tempo ♩ = 132; 318 small tempo changes kept as recorded tempo"), meter and key ("Key: none in the file; B♭ major chosen from the notes");
3. per player: instrument and why, staves and voices used, notes shortened to fit the voices, grace notes made;
4. what was not imported, with counts (controllers, pitch bend, sysex, text events);
5. the "what to check" list: every `approximated` and `skipped` group ordered by first musical location (as SPEC-012-R-30).

**SPEC-013-R-97** **Persistence and dump.** The report MUST be kept with the imported document and openable later, with locations by bar ID and staff ID so they follow later edits (as SPEC-012-R-31, storage SPEC-010's `[confirm]`), and MUST have a canonical text dump (SPEC-901-R-70; entries sorted by flow, bar index, staff order, beat, then code) for golden tests.

**SPEC-013-R-98** **Bounded info.** Routine `info` entries (instrument matched, running status used, End of Track missing) MUST be grouped to at most one entry per code, so that a clean import of an exact file has a short report (≤ 5 `info` groups for a canonical file, T-13-23).

**SPEC-013-R-99** **Errors** (plain messages, reference language):

| Code | Outcome | Message |
|---|---|---|
| `MI-F-NOT-MIDI` | F2 | "This file isn't a MIDI file." |
| `MI-F-CLIP-FILE` | F2 | R-05's message |
| `MI-F-HEADER` | F2 | "This MIDI file is damaged at the start and can't be read." |
| `MI-F-NO-TRACKS` | F2 | "This MIDI file contains no music." |
| `MI-F-LIMIT` | F2 | "This MIDI file is too large or too complex for Jubelle to import safely ({limit})." |
| `MI-F-INTERNAL` | F3 | "Jubelle couldn't import this file. It has been noted for Report a Bug." |

### 5.11 Building the document
*Covers SPEC-020-R-117; SPEC-002-R-50; M R-170, R-181.*

**SPEC-013-R-100** **Content of the new document.** The import transaction MUST create: metadata (title from R-41, else the file name without extension; composition name as SPEC-010-R-114; copyright); one flow per format-2 track, else one flow; the players, instruments, staves, drum kits and playback setup values of §5.6 and R-81; the bar map, meter map, key map, tempo marks, gradual tempo changes and recorded tempo take of §5.4 and §5.5; the cells, events, notes, tuplets, grace groups, ties, lyrics and pedal spanners of §5.7 and §5.8; swing assignments (R-64); timeline markers or rehearsal marks (R-44); and the default layouts of a new score (full score and one part per player, M R-112ff) with no breaks. Style is the application's default style for new scores `[confirm]` SPEC-09x (templates are not applied to imports in this version).

**SPEC-013-R-101** **No generation tags, but provenance.** Imported events carry no generation tag (M R-149); ~~the document's metadata MUST record the import source kind ("MIDI file") and the import options used, as a custom field or in the report's persistence `[confirm]` C-13-06, never the source file's path (SPEC-010 privacy rules).~~ *(0.5, A-XREF-3)* the import MUST record its provenance in an **import record** (M R-220): source kind `midi-file`, the import options used, the application version and the date; no custom metadata field is used, and the source file's path or name is never recorded (SPEC-010 privacy rules).

**SPEC-013-R-102** **Validity.** The staging score MUST satisfy every SPEC-001 invariant before S6 (S5 produces only valid cells: each voice sums exactly to its bar, INV-014), and S7 MUST run the full validator (M R-181); a failure is handled by R-21.

### 5.12 Export: shape, modes and file structure
*Covers FIL-008, FIL-053; SPEC-010-R-105, R-106, R-115; ARCH §13.2; CND-057; SPEC-141-R-85.*

**SPEC-013-R-103** **Shape and scope.** The exporter has SPEC-010-R-115's shape: `export(snapshot, scope, options) → bytes`, run as a background job off E, reading only the snapshot (M R-186). Scope: the whole score (default), or the players of one layout (a part or custom layout), or a chosen set of players; all flows in order (flows are concatenated in time, each starting at a new bar; option "one file per flow", default off). The file is written to the project's **Other Exports** folder (SPEC-010-R-105 table) through the safe-write path (SPEC-010-R-106), named `<composition name>.mid` (with the layout name appended for a part). Condensing never affects the export: the players' music is written (CND-057). Linked passages are exported as their music; links are not exported (SPEC-141-R-85).

**SPEC-013-R-104** **Two modes.**
- **Performance** (default once SPEC-060 is implemented, M09 `[owner]` Q-13-08): the file reproduces Jubelle's playback (§5.14).
- **Notated rhythm**: the file reproduces the written notation (§5.13), for other notation programs and for exact round trips.
Until `perform` exists, only notated rhythm MUST be offered, and the export dialog says "Playback-style MIDI export arrives with the playback engine." (ROADMAP M04: "notated-rhythm export first").

**SPEC-013-R-105** **Options** (with defaults): mode (R-104); repeats `play out` (default) or `as written` (each bar once, in bar order, R-111); channel limit `16 channels` (default) or `use more ports` (R-107); "one track per staff" for multi-staff instruments (default off); include lyrics (on); markers from rehearsal marks (on) and from timeline custom markers (**off** `[owner]` Q-13-07); "General MIDI reset at the start" (off `[confirm]` C-13-01; GM System On sysex); articulation passage overrides (performance mode; R-114; default per OD-18 `[owner]`).

**SPEC-013-R-106** **File structure.** The file MUST be format 1 with:
- **track 0, the conductor track:** Sequence/Track Name = the score title (or composition name); Copyright Notice = metadata copyright if set; Time Signature, Key Signature and Set Tempo events (R-114, R-116); Marker events (R-113); End of Track at the last event of the file;
- **one track per player instrument staff set**: by default one track per player (all its instruments and staves; instrument changes as R-107 says), or one per staff with "one track per staff"; in score order (players' order in the score, M R-013); Track Name = the player's full name (with the staff number appended in per-staff tracks), Instrument Name = the current instrument's name; at tick 0: bank select (if not 0) and program change for each channel the track uses, RPN 0 pitch-bend range where R-118 needs it, CC 7 volume and CC 10 pan from the mixer (inverse of R-81, rounded to the nearest value), then the notes;
- no other chunks; no sequencer-specific events; no SMPTE offset.

**SPEC-013-R-107** **Channel-assignment rule.** Channels MUST be assigned deterministically, before writing, as follows:
1. **Percussion:** every unpitched-percussion instrument uses channel 10 (n = 9). Several percussion instruments share it; their components are distinguished by key (R-108).
2. **Pitched instruments** are taken in score order (each instrument of each player, in the order of first use); each gets the next free channel of 1–9, 11–16 (15 channels).
3. **More than 15 pitched instruments**, with channel limit `16 channels`: instruments are grouped by their General MIDI program and bank (from the catalogue type's playback default, SPEC-071); groups in order of their first member; if the number of groups is at most 15, each **group** shares one channel (e.g. Trumpets 1–4 on one channel), taking the mixer volume and pan of its first member; if still more than 15, the groups beyond the 15th share the channel of the earlier group of the same instrument family nearest in score order, else the 15th channel. Every sharing is listed in the export summary ("Trumpets 2–4 share Trumpet 1's channel; their own volume and pan settings aren't in the file").
4. With `use more ports`, instead of 3., each further block of 15 pitched instruments uses the next port (written as a MIDI Port meta event (0x21) at the start of each track `[confirm]` C-13-01, C-11), with channel 10 of every port reserved for percussion. The summary warns that many players ignore ports.
5. **Instrument changes:** a player whose instrument changes is written on the new instrument's channel (assigned as above: each instrument is assigned separately), within the same track; if the new instrument's program equals the old one's and the channel is not shared, the same channel is reused.
6. **Conflicts on shared channels:** per-note pitch bend cannot be applied (R-118); unisons are handled by R-112.

*Reasoning:* one channel per instrument keeps each instrument's volume, pan and pitch bend independent, which is what a listener expects; channel 10 is the GM drum channel every General MIDI player honours; sharing by identical sound is the least audible compromise when 15 channels are not enough (an orchestra's 16 first violins share one sound anyway), and ports are opt-in because many GM players ignore them.

**SPEC-013-R-108** **Percussion maps.** Each unpitched note MUST be written with the playback key of its (component, variant) (M R-025, R-026: the playback key stored in the drum-kit definition, a 0-based MIDI note number, *(0.5)* was "the General-MIDI-style key"); the sound-library-specific mapping held in the playback setup is **not** used, because the file is meant for General MIDI players `[confirm]` Q-13-13 (an option "use the instrument's sound-library key map" MAY be added). Notes of components without a key are omitted and counted in the export summary. No program change is written on channel 10 (General MIDI level 1 has one kit) `[confirm]`.

**SPEC-013-R-109** **Resolution.** The exporter MUST choose the PPQN as the smallest *k* × 960 (*k* = 1 … 34, so PPQN ≤ 32 640 < 32 768) for which every exported score position (onsets, offsets, tempo and meter changes, before performance offsets) is an integral number of ticks; if none exists (e.g. deeply nested unusual tuplets), PPQN = 960 and every **absolute** position is rounded to the nearest tick (half-way rounds up), so that rounding never accumulates; the export summary then says "Some tuplet rhythms were rounded to the file's resolution." *Reasoning:* 960 = 2⁶ × 3 × 5 already holds 64th notes, triplets, quintuplets and sextuplets exactly; small multiples add sevens and nested ratios. Rounding absolute rather than relative positions keeps bar lines exact.

**SPEC-013-R-132** *(0.2, R13 M5)* **Pickups, irregular bars and the end.** In both modes the exporter MUST: (a) write a **pickup** (M R-030) as leading silence: every tick of the flow is shifted by the pickup's missing duration (nominal minus actual), so the file's first bar is the pickup's bar and every later bar line falls where the meter puts it; (b) write any other **irregular bar** as a Time Signature event at its start whose duration equals the bar's actual duration (numerator over the smallest power-of-two denominator that expresses it exactly; if none within `dd` ≤ 6, the nearest such duration, with a summary entry), followed at the next bar by a Time Signature of the meter in force; (c) end the conductor track with End of Track at the **final bar line** of the exported music, so trailing bars without notes are kept. With "one file per flow" off, each flow after the first starts at a bar line of the file, and a later flow's pickup is written as (a), its leading silence counted from the bar line where that flow starts. R-133 reads these forms back. *Reasoning:* sequencers and other notation programs count bars from the file's meter map; a pickup written at tick 0 would displace every bar line, and the round trip of R-123 needs bars back as they were.

### 5.13 Notated-rhythm export
*Covers FIL-008; SPEC-901-R-35.*

**SPEC-013-R-110** **Velocities.** Each note's velocity MUST be derived from the dynamic in force on its staff and voice (M R-065, R-071): fff 127, ff 112, f 96, mf 80, mp 64, p 49, pp 33, ppp 16 (beyond: fffff 127, ffff 127, pppp 8, ppppp 1; n (niente) 1); sf, sfz, sffz, fz, rf, rfz: the note's level + 16 (max 127) on the marked note only, then the previous level; fp, sfp, sfpp: the first level on the marked note, the second after it; mf (80) before any dynamic. Within a hairpin with a target dynamic (or the next dynamic within 1 bar of its end), velocities are interpolated linearly in score time between the start and target levels at each note's onset. An accent or marcato adds 16 (max 127); a note's playback velocity override (M R-054) replaces the result. This table is this export's own; performance mode uses SPEC-063's levels.

**SPEC-013-R-111** **Timing.** Each sounding tie chain MUST be written as one note from the onset of its first event to the end of its last (score time, at the file's PPQN), with no articulation shortening, swing or humanisation. Rests write nothing. Each pitched note's key is its **concert** semitone (M R-056; octave lines change only the display, M R-086); tuning offsets are not written in this mode; slash notes (M R-059) and other notes without a pitch or playback key are not written (*0.2, R13 m6*). Grace notes MUST be written **before** their principal (or after, for *after* groups), each lasting a 32nd note and ending exactly at the next grace note or the principal's onset (overlapping the previous note if needed), so that R-131's option can re-read them as grace notes. Single-note tremolos are written as repeated notes at the stroke value; two-note tremolos as alternation at the stroke value; arpeggios, glissandos, ornaments and jazz articulations as their main notes only. Notes with the playback-skip flag (M R-054) and mirror, cue and ossia content are not written. With repeats `play out`, the derived playback order (M R-096) is followed, honouring the playback switches (M R-090, R-091, R-093); with `as written`, each bar is written once in bar-map order.

**SPEC-013-R-112** **Unisons on one channel.** If two notes of the same key would overlap on the same channel (two voices in unison, or instruments sharing a channel, R-107), the exporter MUST write, for each overlap, a note-off of the earlier note immediately followed by the note-on of the later one at the later onset (a re-strike), and a single note-off at the later of the two ends; the export summary counts such merges. *Reasoning:* a MIDI channel holds one note per key; this rule keeps every attack and the longest sound, matching R-53's reading.

**SPEC-013-R-113** **Meta events.** The conductor track MUST carry: a Time Signature at every meter change in exported order (`nn` = the meter's first group's numerator sum, `dd` = log₂ of its denominator, `cc` = 24 × the beat unit in quarters for the meter's beat grouping (e.g. 36 for 6/8), `bb` = 8; additive and interchangeable meters: the sounding group's sum, `info` in the summary); a Key Signature at tick 0 (the initial key) and at every global key change (concert key; mode minor if the key's mode is minor, else major; open and custom keys are written as `sf` 0, `mi` 0 with a summary entry; *0.2, R13 m11*); tempo events per R-114 (notated) or R-116 (performance); a Marker event at each rehearsal mark (its displayed label) if the option is on, and at each timeline custom marker only if that option is on. Lyrics MUST be written as Lyric meta events (0x05) on the track of their staff, one per syllable at the event's onset, verse 1 on the first pass and verse *n* on pass *n* where it exists (else verse 1), with "-" appended to `begin` and `middle` syllables; text is UTF-8 `[confirm]` (RP-026, C-13-01). Track and instrument names are UTF-8. No other text is written.

**SPEC-013-R-114** **Tempo in notated mode.** The exporter MUST write a Set Tempo event at each tempo mark (converting the beat unit to quarters: µs per quarter = round(60 000 000 / (BPM × beat unit in quarters))), and for each gradual tempo change one event at every 16th-note position inside it (and at its end) following its curve (M R-098), written only where the tempo differs from the previous event by at least 0.05 BPM. Fermata holds, pauses and recorded tempo are **not** written in this mode (they are performance). A tempo below 3.58 quarters per minute (above the 24-bit maximum of 16 777 215 µs) is clamped with a summary entry.

### 5.14 Performance export
*Covers FIL-008; ARCH §13.2; SPEC-060 to SPEC-063 (consumed, not specified here); FB §Z, §AH; PLY-139, OD-18.*

**SPEC-013-R-115** **Source.** Performance-mode export MUST be produced from the performance events of `perform` (ARCH-R-29; the events SPEC-901-R-59 dumps) for the exported scope, so that the file contains exactly what playback plays: repeats and jumps unrolled with their switches, recorded tempo, swing, articulation lengths and levels (element, instrument, score levels), jazz articulations and ornaments as performed, dynamics, humanisation if the score has it on (seeded, so deterministic). **Articulation passage overrides** (playback passages, M R-136) MUST be applied or not by the option of R-105, whose default follows the owner's answer to OD-18 / PLY-139; until the owner answers, the default is **not applied**, recording the legacy behaviour the owner was told about [FB §Z "MIDI export: the overrides are not applied for now"], `[owner]` Q-13-06. This requires `perform` to be able to omit the passage level `[confirm]` C-13-05.

**SPEC-013-R-116** **Bar-aligned tempo map** (MP8). The exported tick of a **score position** *x* (in unrolled playback order) MUST be its score time at the file's PPQN (R-109), plus the pickup offset of R-132, so that bar lines fall on the same ticks as in notated mode. The conductor track's tempo events MUST be chosen so that the exported tempo map takes each score position to the time in seconds that `perform`'s tempo map gives it: one Set Tempo event at every segment boundary of `perform`'s tempo map, gradual segments sampled at every 16th-note position as R-114, and fermata holds and pauses (which add seconds without score time) written as a slower tempo over the score span they follow (the hold over the fermata note's span; a pause over the last 16th note before it), clamped as R-114. Each **performed event** (note-on, note-off, controller) is then placed at the tick T⁻¹(*s*) where *s* is its time in seconds from `perform` and T is the exported tempo map, rounded to the nearest tick (half-way up). *Reasoning:* the file then plays at perform's timing (to within one tick) and still has bars that line up in a sequencer, with swing and articulation timing visible as offsets from the grid, which is what a user who edits the file expects.

**SPEC-013-R-117** **Loudness.** Note velocities MUST be `perform`'s per-note velocities. Continuous loudness that `perform` expresses within a sustained note (hairpins on held notes, swells) MUST be written as Expression (CC 11) on the note's channel, sampled at every 16th note or 50 ms, whichever is longer, written only when the value changes by at least 2, and reset to 127 at the next note-on without a curve, but only when no other note is sounding on that channel; otherwise the value moves to that note's level (*0.2, R13 m7*) `[confirm]` SPEC-063 (whether perform exposes such curves; otherwise velocity only). Volume (CC 7) is written only at the start (R-106).

**SPEC-013-R-118** **Pitch curves.** Per-note pitch curves from `perform` (glissandos, falls, doits, scoops, bends, tuning offsets in cents) MUST be written as Pitch Bend on the note's channel when the note is the only note sounding on that channel during the curve, with RPN 0 (pitch-bend sensitivity) set at tick 0 of the track to the smallest whole number of semitones (minimum 2, maximum 24) that covers every curve on that channel; bend reset to centre at the curve's note-off. Where another note sounds on the channel during the curve (chords, shared channels), the curve MUST be omitted (the note keeps its main pitch) and counted in the export summary ("14 falls and glissandos couldn't be written because other notes play on the same channel."). Multiple-channel or MPE techniques are not used in this version `[confirm]` Q-13-14.

**SPEC-013-R-119** **Sound-library data.** Key switches, expression-map messages and plug-in-specific controllers that `perform` generates for a particular sound library MUST NOT be written; the file uses General MIDI programs (from the catalogue type, R-106) and General-MIDI-style percussion keys (R-108). *Reasoning:* the file is for other programs and devices, where a library's key switches would play wrong notes.

### 5.15 What is lost, and how the user is told
*Covers FIL-008; the mechanism of SPEC-012-R-104 and R-105 `[confirm]` C-13-03.*

**SPEC-013-R-120** **The list.** The following SPEC-001 data MUST NOT be written to a MIDI file (beyond what §5.13 and §5.14 say), and import creates none of it except where §5.4 to §5.8 say:

| Data (M R-…) | In the file | Why |
|---|---|---|
| Spelling (sharps or flats), written pitches, written-spelling and written-key overrides (R-003, R-055, R-111) | key numbers only | MIDI has no spelling |
| Notated values, dots, ties, beams, tuplet brackets, voices, stems, rests (R-035 to R-051) | sounding times only | no element |
| Clefs, staff types, octave lines (as display), slash regions (R-021 to R-024, R-086) | — | no element |
| Articulations, ornaments, jazz articulations (R-066 to R-068) | as performed (performance mode) or not at all (notated) | no element |
| Dynamics and hairpins as markings (R-071, R-085) | as velocities (and CC 11) | no marking |
| Text, chord symbols, fretboards, fingerings, playing techniques (R-072 to R-082, R-215) | — | no element (chord symbols are not played into the file in this version `[confirm]`) |
| Slurs, lines, pedal markings as markings (R-085) | pedal: not written as CC 64 in notated mode; in performance mode as perform's pedal events if any `[confirm]` SPEC-062 | — |
| Repeat structure, voltas, jumps, markers' kinds (R-090 to R-094) | unrolled (or bars once) | no element |
| Rehearsal marks; timeline custom markers (R-074, R-141) | Marker text by option (R-113) | no element |
| Swing feels and assignments; automatic swing marking (R-104 to R-107, R-214) | as performed timing (performance mode); not in notated mode | no element |
| Recorded tempo (R-101) | in the tempo map (performance mode only) | no separate element |
| Linked passages, playback passages, articulation-playback levels (R-131 to R-137) | linked music written; links and passages not | no element |
| Instrument types, transpositions, ranges, player groups, drum-kit layouts, stem-export setup (R-013 to R-027, R-153) | names, GM program, percussion keys | no element |
| Playback setup, plug-in state, mixer beyond initial volume and pan, dynamic level table (R-139, R-152) | — | privacy, program-specific |
| Layouts, style, engraving rules, condensing, breaks, page setup (R-112 to R-130, R-143 to R-148) | — | presentation |
| Metadata other than title and copyright; flows' titles (R-007 to R-011) | — | only two text slots |
| Big Band Harmony records, proofread dismissals, IDs, extension stores (R-142, R-149 to R-151, R-155, R-167) | — | — |

**SPEC-013-R-121** **Export summary.** After every export, the exporter MUST produce a summary listing each row of R-120 that the exported scope **actually uses**, with a count and one plain sentence, followed by the export's own approximations (channel sharing R-107, rounded tuplets R-109, unison merges R-112, clamped tempi R-114, omitted pitch curves R-118, percussion notes without a key R-108); shown once per export with "Don't show this again for this score", as SPEC-012-R-104 `[confirm]`. Export MUST NOT ask questions about lost data before exporting (SPEC-012-R-105). Rows that are inherent to MIDI (the first two of R-120) are stated in one line: "MIDI files hold the sound of the music, not its notation: spellings, note values, articulations and text are not included."

**SPEC-013-R-122** **Privacy.** The writer MUST NOT write file paths, the operating-system user name, the machine name, the document UUID, element IDs or any content of the playback setup other than initial volume and pan (as SPEC-012-R-103).

### 5.16 Round trips
*Covers FIL-053; SPEC-901-R-35; FB §AI ("export, then re-import"); Appendix A.*

**SPEC-013-R-123** **Jubelle → MIDI (notated rhythm) → Jubelle.** For a document within the MIDI-expressible subset (Appendix A), exported in notated-rhythm mode with repeats `as written` and imported with default options, the imported document MUST equal the original under the comparison of Appendix A: for every staff, the same **sounding content** (SPEC-021's sounding equivalence of voice streams, merged across voices: the same set of (onset, duration, concert semitone pitch) for pitched notes, and (onset, playback key) for unpitched notes, whose lengths follow R-136 (*0.2*), exactly, in rational time); the same bars (count and actual durations), meters, global keys (standard keys with mode), tempo marks (BPM within 0.01, beat unit normalised to quarters); the same players in order, with the same names and instrument types where the type's General MIDI program and name identify it uniquely in the catalogue; pickups and irregular bars (R-132, R-133); verse-1 lyrics; rehearsal marks as timeline markers or rehearsal marks per the import option. **Not guaranteed:** grace notes (read back only with R-131's option, *0.2, R13 M4*); spellings (re-derived by §12.6; equal when the original spelling is the automatic one), notated values and their split into ties (re-derived by `notate`; equal when the original follows `notate`'s conventions), voice numbers and stem directions, articulations, dynamics (unless R-87 is on, and then only approximately), everything in R-120. *Reasoning:* this is exactly what a MIDI file can carry; promising more would be false, promising less would let the importer drift.

**SPEC-013-R-124** **MIDI → Jubelle → MIDI.** For a MIDI file in **canonical form** (Appendix A.3: format 1, PPQN, every stream exact, one channel per track, no overlapping same-key notes, every note-on velocity 80 (R-110's level with no dynamic) unless the import option "keep velocities" (R-86) is used, no controllers other than initial program, volume and pan), importing with default options and exporting in notated-rhythm mode with repeats `as written` MUST give the same set of (channel's track name, key, on tick, off tick) notes after scaling ticks to a common PPQN (on ticks only for channel 10, R-136), the same time signature, key signature and tempo events (tempo within one microsecond per quarter), and the same track names.

**SPEC-013-R-125** **Idempotence.** For any document D within Appendix A, let D₁ = import(export(D)) (notated rhythm, repeats `as written`, default options). Then export(import(export(D₁))) MUST be byte-identical to export(D₁); and export(D₁) MUST be byte-identical to export(D) when D has no dynamics, hairpins, accents or velocity overrides (otherwise only velocities differ, because import drops them by default, R-80) and no rehearsal marks, or the import option of R-44 is `rehearsal marks` (by default a rehearsal mark is exported as a Marker, imported as a timeline marker, and timeline markers are not exported, R-105; *0.2, R13 M8*). *Reasoning:* after one trip the score is in its "MIDI normal form"; further trips must change nothing (the analogue of SPEC-012's idempotence test).

**SPEC-013-R-126** **Performance mode** has no round-trip guarantee beyond determinism: its bytes are D1 goldens (SPEC-901-R-61) and its content is compared with `perform`'s G5 event dump (SPEC-901-R-35): every note-on and note-off at the tick of R-116 within one tick, every velocity equal.

**SPEC-013-R-127** **Determinism.** The same snapshot and options MUST give byte-identical exports on Windows and macOS, in every build flavour and with 1 to 64 workers (SPEC-002 D1, SPEC-901-R-31); the same file and options MUST give a canonically equal imported document (M R-201 item 5 for IDs). Event order at equal ticks within a track MUST be: meta events; then note-offs (ascending key); then bank select (CC 0, then CC 32) and program changes; then RPN and NRPN groups, each written as one ordered sequence (R-135); then other controllers (ascending controller number) and pitch bend; then note-ons (ascending key); ties broken by channel (*0.2, R13 M7*: ascending controller numbers alone would put Data Entry before the parameter it sets). Running status is **not** used in written files `[confirm]` (it is valid, but omitting it costs little and avoids reader bugs in other programs). Every track ends with End of Track at its last event's tick (the conductor track at the final bar line of the exported music, R-132).

**SPEC-013-R-135** *(0.2, R13 M7)* **Parameter groups and reset.** Every RPN or NRPN setting MUST be written as one group, in this order on one channel at one tick: CC 101 (or 99) parameter MSB, CC 100 (or 98) parameter LSB, CC 6 Data Entry MSB, CC 38 Data Entry LSB when used, then the null parameter (CC 101 = 127, CC 100 = 127) [MIDI1; the null value `[confirm]` C-13-01]. When "General MIDI reset at the start" is on, the GM System On system-exclusive message MUST be the first event of the conductor track at tick 0, and no channel event of any track MAY be earlier than a fixed delay after it (the delay `[confirm]` against [GM1]'s recommendation; until confirmed, one quarter note at the first tempo or 200 ms, whichever is longer, by moving the music's start with leading silence and stating it in the export summary).

## 6. Invariants

This specification defines no stored data of its own (the imported document is ordinary SPEC-001 data; the persisted report belongs to SPEC-010). It defines these invariants of its operations:

- **SPEC-013-INV-01 Valid or nothing.** An import either produces a document that passes the full validator (M R-181) or produces no document (F2, F3). No partial or invalid document is ever adopted.
- **SPEC-013-INV-02 Bounded resources.** For every input and option setting, the importer's memory stays within L12 and its running time within R-14's and R-134's bounds; no input causes a crash, hang, assertion, recursion beyond SPEC-002-R-131's limit, or any file-system or network access other than reading the chosen file.
- **SPEC-013-INV-03 Every note accounted for.** For every imported stream, the number of note records equals the number of notes written (pitched or unpitched, including grace notes) plus the notes counted as dropped (zero-length, outside L5, unwritable bars) in the report. No note disappears without a count.
- **SPEC-013-INV-04 Exact files are not moved.** For a stream of rhythm kind `exact`, every written note's onset equals its record's onset and every written tie chain's sounding length equals its record's length, except notes shortened by R-75 (reported), grace notes made by R-131's option, swung offbeats re-mapped exactly by R-129 (reported), and unpitched notes, whose lengths follow R-136. For `onsets exact` streams the same holds for onsets (R-130).
- **SPEC-013-INV-05 Notation only through the shared engines.** Every notated value written by import comes from `notate` (SPEC-021 §8), every spelling from the shared spelling service (SPEC-021 §12.6 / SPEC-040).
- **SPEC-013-INV-06 Written files are valid SMF.** Every exported file parses under [SMF] with no deviation from Appendix C needed: correct chunk lengths, End of Track last in every track, VLQs of at most 4 bytes, status byte on every event, every note-on matched by a note-off on the same channel and key, and no data byte ≥ 0x80.
- **SPEC-013-INV-07 Nothing private in files.** Exports contain none of the items of R-122.
- **SPEC-013-INV-08 Swing never rewrites notation.** A swing detection never produces written triplet-eighth or dotted rhythms for the swung pairs it detected, in performed and in exact files (R-63, R-129), and a text never sets a swing feel (R-29).

## 7. Operations and behaviours

### 7.1 Import (File › Open or File › Import)
1. The user picks a file (open, double-click, drag, or "Bring into Projects"). The format registry recognises it by content (SPEC-010-R-113); `.mid`, `.midi`, `.kar`, `.rmi` and wrong extensions all work.
2. The duplicate check (R-93) runs.
3. S0 to S4 run off E (a short "Reading…" state with Cancel); on F2 a plain message is shown and nothing else happens.
4. The import dialog (§5.9) opens with the proposals; the preview updates as options change.
5. **Import**: S5 to S7 run as a large edit (ARCH-R-58; SPEC-020-R-117) with progress (R-09) and Cancel. Other documents stay usable.
6. The new document opens unsaved, named from the title or file name (SPEC-010-R-114), with the report window for outcomes S2 and P (summary first, R-96), or a quiet "Imported. Nothing needed changing." for S1.

**Errors:** R-99's table.

### 7.2 Import of several files
Import… with several files (SPEC-010-R-97) MUST import each into its own document; the dialog is shown for the first file with a "Use these choices for all files" switch (per-file proposals such as instruments and key are still each file's own); one summary at the end lists each file's outcome.

### 7.3 Export (File › Export › MIDI)
1. The user chooses scope, mode and options (R-103 to R-105).
2. The export runs as a background job (SPEC-010-R-115) from the snapshot taken at the command; editing continues.
3. The file is written to Other Exports by the safe-write path; on failure SPEC-010's messages apply and no partial file remains.
4. The export summary (R-121) is shown if anything was not exported or was approximated.

### 7.4 Command-line harness
`jubelle-cli` (ARCH-R-03) MUST expose `import-midi <file> [options]` (writing the native file and the report dump) and `export-midi <file> [mode, scope, options]` with the same options as the dialogs, for tests and benchmarks.

### 7.5 Not in this version
Import into an open score (C-13-12); copying notes to the clipboard as MIDI (Q-13-11); export of format 0 (Q-13-12); MIDI 2.0 clip files (C-13-02).

## 8. Performance and quality targets

Absolute targets are judged on SPEC-900's reference machines (RM-W/RM-W0, RM-M) under its protocol, on its C2 documents. New rows are proposals to add to SPEC-900 through its §5.12 `[confirm]` (C-13-10).

| ID | Target | Document | Value | Source |
|---|---|---|---|---|
| **SPEC-013-P-01** | MIDI export, notated rhythm (from the model) | ORCH-40×300 | median ≤ 0.5 s (stretch ≤ 0.2 s), off E | PB-094; ARCH §9.2 |
| **SPEC-013-P-02** | MIDI export, performance (excluding `perform`'s own preparation if already cached; including it otherwise, reported separately) | ORCH-40×300 | median ≤ 0.5 s after preparation; total ≤ the playback-preparation budget + 0.5 s | PB-094 `[confirm]` SPEC-060 |
| **SPEC-013-P-03** | near-linearity of export | BB-18×200 vs BB-18×2000; PAGES-500 vs PAGES-1000 | per-event ratio ≤ 1.3 | SPEC-900-R-69a |
| **SPEC-013-P-04** | open the file and show the import dialog with proposals (S0–S4) | notated export of ORCH-40×300 | median ≤ 1 s; UI never blocked > 100 ms | new |
| **SPEC-013-P-05** | preview update after an option change (S5 on 8 bars × all included streams, plus layout of those bars once M06 exists) | notated export of ORCH-40×300; performed BB-18×200 (MP-BB, T-13-10) | p95 ≤ 300 ms | new |
| **SPEC-013-P-06** | import → first page shown, exact file | notated export of ORCH-40×300 | median ≤ 3 s (stretch ≤ 2 s) | as PB-055 |
| **SPEC-013-P-07** | as P-06 | notated export of BB-18×200 | median ≤ 1 s | as PB-056 |
| **SPEC-013-P-08** | import → first page shown, performed file (full transcription) | MP-BB (performed BB-18×200, T-13-10) | median ≤ 2 s | new |
| **SPEC-013-P-09** | layer shares of P-06: S0–S3 ≤ 0.3 s; S4 ≤ 0.3 s; S5 ≤ 0.8 s; S6–S7 ≤ 0.6 s; reserve and first-page layout ≥ 1.0 s `[confirm]` | ORCH-40×300 | as stated | SPEC-900-R-71 |
| **SPEC-013-P-10** | peak memory during import, above idle | ORCH-40×300 | ≤ 3 × the imported model's accounted size + 100 MB; parser within L12 | as PB-124 |
| **SPEC-013-P-11** | rejection of input breaking a limit visible in the header or file size | C6 | ≤ 100 ms; ≤ 16 MB above idle | as SPEC-012-P-09 |
| **SPEC-013-P-12** | rejection of input breaking a limit found while decoding | C6 | ≤ decode time of the bytes read + 50 ms; memory ≤ L12 | R-10 |
| **SPEC-013-P-13** | cancellation latency | ORCH-40×300 | ≤ 100 ms | R-09 |
| **SPEC-013-P-14** | determinism | C2, C3, C4 | byte-identical exports and canonically equal imports on Windows and macOS, 1 to 64 workers | R-127; SPEC-901-R-31 |
| **SPEC-013-P-15** | fuzzing | the SMF target | 24 h with no finding at M04 and before each release | SPEC-901-R-86 |

**Quality targets** (on synthetic performances we generate, T-13-10; values `[confirm]` after the first measurements, and reported to the owner rather than tuned silently):
- **Q-1 Onsets:** with timing jitter of standard deviation 15 ms (Gaussian, seeded) at ♩ = 100 to 160, on SPEC-900's BB-18×200 and PIANO-DENSE material rendered with straight feel, ≥ 98 % of notes are written at their original notated onset; with 25 ms jitter, ≥ 95 %.
- **Q-2 Tuplets:** on C4 tuplet sets (triplet eighths and quarters mixed with straight eighths and sixteenths), with 15 ms jitter, ≥ 97 % of beats get the original subdivision.
- **Q-3 Swing:** on SWING-SET renders at fixed ratios 1.5 : 1, 2 : 1, 2.5 : 1 and 3 : 1, at 100 to 240 BPM with 10 ms jitter, swing is detected in 100 % of flows of ≥ 32 bars, the ratio is within ±0.2 of the true value, and ≥ 98 % of swung offbeats are written as straight eighths; on straight renders, swing is never detected.
- **Q-4 Voices:** on two-voice keyboard textures from C4 and PIANO-DENSE, ≥ 90 % of notes are assigned to the original voice (up to a consistent renumbering) and ≥ 97 % to the original staff with split `by hand`; on C4 drum-kit grooves, 100 % of notes in the voice of their component's default voice (R-136).
- **Q-5 Spelling:** SPEC-021-R-220 (c)'s target applies to imported music with key events present.
- **Q-6 Exact files:** 100 % of notes of exact-kind files unchanged (INV-04); the R-123 round trip passes on 100 % of in-subset documents.
- **Q-7 Re-import of our own performance exports** *(0.2, R13 M3)*: Jubelle Next's performance-mode export (from M09) of straight C4 material, re-imported with default options, gives the original onsets for 100 % of notes (onsets exact, R-130) and the original written values for ≥ 98 %; of swung C4 material at the built-in 2:1 and 3:1 feels, ≥ 98 % of swung offbeats are written as straight eighths (R-129).

## 9. Test obligations

All tests follow SPEC-901 (levels, result records, corpus rules R-114 to R-117). Every MIDI file used is **authored or generated by us** (C2, C4, C6, C7): hand-written byte files from a small test-side SMF writer, our own exports, and synthetic performances rendered from our own documents. **No third-party MIDI files are used**: DN-35 (other people's free files for import-robustness tests) **stays open**, and no file from any notation program's or sequencer's distribution or sample set is admitted (SPEC-901-R-116).

- **T-13-01 Formats** [R-01 to R-06]: one C4 file each for format 0, 1, 2; PPQN 1, 96, 480, 960, 32767; SMPTE −24/−25/−29/−30 with 4, 40, 80 ticks per frame; RMID wrapper; unknown format values; wrong extension; a MIDI Clip File signature (R-05); a `MThd` of length 10.
- **T-13-02 Event coverage** [R-18, R-26, R-30, R-35, R-41, R-80]: one C4 file per channel message kind, running status within and across meta/sysex events (C-05), every meta type 0x00–0x09, 0x20, 0x21, 0x2F, 0x51, 0x54, 0x58, 0x59, 0x7F and an unknown type, sysex `F0` and `F7` (single and multi-packet), each with its expected G1 dump and report dump (G11).
- **T-13-03 Note pairing** [R-53]: note-on velocity 0 as note-off; FIFO pairing of re-struck keys; note-off without note-on; notes open at the end of track; zero-length notes; the same key on two channels.
- **T-13-04 Damaged framing** [R-15 to R-19, R-23]: chunk length past the end of the file; garbage between chunks (resync within 64 KiB and beyond); missing End of Track; events after End of Track; VLQ of 5 bytes; data byte without running status; system real-time bytes inside a track; meta length past chunk end; out-of-range key and time signatures; tempo 0; PPQN 0; `ntrks` larger and smaller than the tracks present. Expected: the stated outcome, prefixes kept, report entries in order.
- **T-13-05 Hostile inputs and limits** [R-10 to R-14, INV-02; C6]: a 4 GiB declared chunk length in a 1 KB file; 65 537 chunks; 2×10⁷ + 1 events (streamed generator, not stored); 5×10⁶ + 1 notes; a delta time of 0x0FFFFFFF repeated to pass 2³² ticks; a tempo of 1 µs with a file 25 hours long; a meta event of 1 MiB + 1; 17 MiB of sysex; a track of one running-status data stream just under L1 (endless running status; expected: L3 refuses it); 1 001 channel streams (16 channels × 63 tracks); millions of note-ons with no note-offs; every byte offset truncation of a C4 file (all lengths); *(0.2, R13 M6)* a small file with dense sustained clusters (100+ notes sounding per slice on a two-staff instrument, for R-72's bound), 10⁵ onsets inside one beat (R-59's collision count), and 100 000 bars × 1 000 players with notes in one cell (S5 visits only non-empty cells). Each: no crash, no hang (SPEC-901-R-85), the expected outcome, P-11/P-12 met, memory within L12, and no file-system or network access beyond the input (harness monitor, as SPEC-012 T-12-17).
- **T-13-06 Fuzzing** [R-22, INV-01, INV-02; SPEC-901-R-83 to R-87]: the "Standard MIDI Files" target of SPEC-901-R-83 with a structure-aware mutator at chunk level (insert, drop, duplicate, reorder chunks; corrupt lengths) and event level (mutate statuses, data bytes, VLQs, meta types and lengths; splice events between files), seeded from C4 and our C2 exports; oracles: no crash or sanitizer report; the hang and memory limits; every loaded document passes the full validator; for every loaded document, SPEC-901-R-85's native round-trip oracle (save → load gives a canonically equal document); and, **only for loaded documents that pass the Appendix A predicate** (a test-side function implementing A.1), export (notated, repeats `as written`) → import → export is byte-stable (R-125). *(0.2, R13 M8: documents outside Appendix A need not survive a MIDI round trip, so applying R-125 to them would report false findings.)* Durations per SPEC-901-R-86 (24 h at M04 and at each release). The importer's options are part of the fuzz input (a byte selects a preset), so the transcription engine is fuzzed too.
- **T-13-07 Tempo** [R-24 to R-29]: constant tempo; tempo events in non-first tracks; equal-tick conflicts; dense rubato maps for `marks`, `recorded` and `auto` (expected marks and recorded take points); ritardando runs → gradual changes; SMPTE files with and without a tempo event; tempo words in markers.
- **T-13-08 Meters, bars and pickups** [R-30 to R-34]: every meter 1/1 to 15/16 that SPEC-001 supports as one group; compound meters with `cc` hints; 6/4 with `cc` = 72; mid-bar time signatures; no time signature; pickups of every beat length; an unaligned performance (expected `MI-BARS-UNALIGNED`); *(0.2)* exported pickups, mid-flow irregular bars and trailing empty bars read back (R-132, R-133); End of Track exactly on a bar line; compound-meter (6/8, 9/8, 12/8) and cut-time performances quantised with the natural subdivisions of R-128 (no duplets for plain eighths).
- **T-13-09 Keys** [R-35 to R-39]: all 30 standard keys with both modes; mid-bar keys; per-track conflicting keys; key detection on C4 tonal pieces in 24 keys (expected key, golden); atonal material (expected "open"); key-change detection on and off on a modulating C4 piece.
- **T-13-10 Synthetic performances (MP corpus, C2-derived)**: a generator renders C2 and C4 documents (BB-18×200 as **MP-BB**, PIANO-DENSE, SWING-SET, C4 tuplet sets) through the notated-rhythm exporter, then applies seeded perturbations: Gaussian onset jitter (σ = 0, 10, 15, 25 ms), durations shortened to 50–95 % (legato and détaché profiles), chord spread up to 40 ms, swing at given ratios, tempo drift ±5 %; the ground truth is the source document. Measures Q-1 to Q-4 and records them per build (L6 quality results; regressions reported).
- **T-13-11 Swing** [R-62 to R-64, INV-08; Q-3]: as T-13-10 with ratios and tempos listed in Q-3; local swing sections; straight material (no detection); a file with a "Swing" text and straight timing (no feel created); the feel created per option (a)/(b) once SPEC-061 exists; *(0.2, R13 M1, M2)* exact files swung at exactly 2 : 1 and 3 : 1 (expected: straight eighths, R-129), exact files with written quarter–eighth triplets and with dotted-eighth–sixteenth rhythms (expected: kept), performed straight material with dotted rhythms (expected: no automatic swing; the dialog's choice offered when the median exceeds 0.72), cut-time swing (expected: swung eighths, not sixteenths), per-stream windows with bass on the beat and horns on the offbeat.
- **T-13-12 Pickup proposal** [R-32]: the default-on rule against C4 cases (upbeat on beat 4, on the "and" of 4, after a long silence, in 6/8).
- **T-13-13 Key-detection threshold** [R-37]: the 0.5 correlation threshold against tonal and atonal C4 sets; result recorded for `[confirm]`.
- **T-13-14 Durations** [R-67 to R-71]: legato fill at the threshold boundaries; staccato option; overlap truncation versus polyphony; minimum value and grace-note creation in performed streams; R-131's option with R-111's export (on: grace notes back; off: unchanged); *(0.2, R13 M4)* a thirty-second-note run over a held note in an exact piano stream (expected: unchanged with the option off and on); onsets-exact streams with gated lengths (R-130).
- **T-13-15 Quantisation unit tests** [R-57 to R-61, R-65, R-66]: the cost function on hand-computed cases (each subdivision winning; ties; collisions); onsets before the beat; tuplets across beats (quarter triplets) and the λ margin; tuplets as atomic blocks through `notate`.
- **T-13-16 Staves and voices** [R-72 to R-75]: split by hand on melodies crossing middle C, wide chords, hand crossings; fixed and by-stream splits; voice separation with 1 to 4 voices; more lines than voices (expected shortenings and counts); equal onsets with different ends with *V* = 1.
- **T-13-17 Instruments and percussion** [R-45 to R-52]: matching by name, by GM program, by range; the left/right-hand merge proposal; channel 10 kits with every GM1 key; GM2 rhythm banks; *(0.2, R13 M9)* drum grooves with arbitrary note lengths (expected: two voices from the components, values filled to the next hit, R-136); format 2 flows and tacet players; score order for big band and orchestra files; numbered players; program changes as instrument changes.
- **T-13-18 Lyrics, text and markers** [R-40 to R-44]: UTF-8, windows-1252 and invalid bytes; hyphenated syllables; lyrics in a note-less track; karaoke text conventions; markers to timeline markers, rehearsal marks or nothing; copyright and title rules.
- **T-13-19 Controllers** [R-80 to R-87]: pedal spans and changes on piano (two staves) and harp; sostenuto and soft pedal; volume and pan mapping; counts of dropped data; keep-velocities and suggest-dynamics options (expected dynamics on C4 crescendo material).
- **T-13-20 Export structure** [R-103 to R-109, R-113, INV-06]: conductor track contents; one track per player and per staff; channel assignment for 1, 15, 16, 30 and 40 pitched instruments with both channel limits; RPN groups in the order of R-135 and the GM reset first with its delay; instrument changes; percussion keys; PPQN choice for every tuplet ratio of RD-4 (exact or rounded with summary); every export parsed by an **independent test-side SMF reader** written from [SMF] by a different implementer than the product reader `[confirm]`, checking INV-06.
- **T-13-21 Notated-rhythm export** [R-110 to R-114]: velocity table and hairpin interpolation; ties merged; grace notes; tremolos; repeats played out and as written with every playback switch (shares SPEC-060's repeat cases once they exist); unison merges; meter, key, marker and lyric events; tempo marks, gradual changes and clamping.
- **T-13-22 Exact files** [R-55, R-56, R-78, INV-04; Q-6]: our notated exports of C2, C3, C4 are classified `exact` and imported with no note moved; R-20 never fires on them.
- **T-13-23 Round trips** [R-123 to R-125; Appendix A; SPEC-901-R-35]: J→M→J on C3, C4 and ≥ 10 000 random documents per CI run (≥ 1 000 000 nightly) from SPEC-901's generator restricted to Appendix A; M→J→M on canonical C4 files; idempotence on all of them; failures shrunk into C7. The report of a canonical file's import has ≤ 5 `info` groups (R-98).
- **T-13-24 Performance export** [R-115 to R-119, R-126] (from M09): golden G5 comparison on SWING-SET, the articulation and jazz-articulation C4 sets, recorded-tempo and fermata cases; bar alignment of ticks; CC 11 curves; pitch bends alone and on shared channels; passage overrides with the option on and off; no key switches in the file.
- **T-13-25 Export summary and privacy** [R-120 to R-122, INV-07]: a document using every R-120 row lists each with its count; canary strings in the user name, paths, UUID and plug-in state never appear in the bytes.
- **T-13-26 Dialog and preview** [R-88 to R-92]: defaults per R-91; remembered choices; preview equals the imported result for the same bars and options (G1 comparison of the preview window's staging output with the imported bars); superseded previews cancelled; invalid choices prevented.
- **T-13-27 Shared engine with recording** [R-79]: the same note records fed through the file path and the recording interface give identical staging output (runs once SPEC-021's recording revision exists; the interface test runs from M04).
- **T-13-28 Report** [R-94 to R-99]: canonical dump; grouping; summary order; outcomes S1, S2, P, F2, F3; locations follow later edits; no event names in messages (SPEC-901-R-24 message test).
- **T-13-29 Determinism** [R-127, P-14]: exports of C2, C3, C4 byte-identical on Windows and macOS, in Release and Test flavours, with 1, 2, 4, 8, 64 workers; imports canonically equal.
- **T-13-30 Performance** [P-01 to P-13]: benchmark B-MIDI (export) and a new **B-MIDI-IMPORT** (S0–S4, preview, full import on exact and performed files) in SPEC-900, with layer timestamps for P-09.
- **T-13-31 Owner checks**: at M04, the owner imports two or three MIDI files of their own choosing (for example, files exported from current Jubelle or recorded from their keyboard) and reads the report; results recorded as counts by code only (SPEC-901-R-36, DN-33). At M09, the owner listens to performance-mode exports of their swing charts in their usual player (ROADMAP M09 owner check; FB §AI "open in the owner's usual player").
- **T-13-32 Duplicate import and multi-file import** [R-93; §7.2].

Traceability: every requirement and invariant of this specification MUST map to at least one test above in the implementation's test register (SPEC-001-R-207 practice).

## 10. Open questions

### 10.1 For the owner `[owner]`
- **Q-13-01** When a MIDI file has many small tempo changes (a performance played without a click, or a sequenced ritardando), should Jubelle print only the main tempo marks and keep the detail as **recorded tempo** (hidden, editable, like your tapped tempo), as proposed (R-27 `auto`)? Or print every change, or keep only the main marks?
- **Q-13-02** When swing is detected, should Jubelle create a **custom swing feel with the file's ratio** (proposed; it reproduces the file exactly) or pick the **nearest built-in feel** (Light, Medium, Heavy, Basie…)? Either way the eighths are written straight.
- **Q-13-03** Should Jubelle **suggest dynamics** (pp to ff) from how hard notes were played? Proposed: available, but off by default (R-87).
- **Q-13-04** MIDI **markers** (section names such as "Verse", "Chorus", "A"): import them as **Timeline markers** (proposed; they don't print) or as **rehearsal marks** (they print)?
- **Q-13-05** Should notes played very short be written as **staccato** notes (full value with a dot) rather than short notes followed by rests? Proposed: available, off by default (R-69).
- **Q-13-06** (= **OD-18**, PLY-139) Should **articulation playback passages** (your per-passage staccato length and so on) be applied in MIDI export? Your earlier decision was "not for now" for MIDI, while audio export uses them. Proposed: an option, off until you decide (R-115).
- **Q-13-07** May **Timeline custom markers** be written into MIDI files as marker events? You said they must never appear in exported **sheet music**; a MIDI file is not sheet music, but the proposal is **off** by default to be safe (R-105, R-113).
- **Q-13-08** Default **MIDI export mode** once playback exists: **sounds like Jubelle's playback** (proposed) or **exactly as written** (better for other notation programs)?
- **Q-13-09** Should a later version try to recognise **falls, scoops and glissandos** from pitch bends in imported files (R-83)? Proposed: later, only if you need it.
- **Q-13-10** Should a later version **find the beat by itself** in recordings made without a click (R-34)? Proposed: later; for now you set the tempo and first downbeat in the dialog.
- **Q-13-11** Do you need to **copy notes to other programs as MIDI** (e.g. drag a passage into a DAW)? Not in this version.
- **Q-13-12** Do you need **format 0** MIDI files (one track) for any device or program you use? Not in this version.
- **Q-13-13** Should exported drum notes use **General MIDI drum keys** (proposed; every GM player understands them) or your **sound library's own key map** (only that library understands it)?
- **Q-13-14** For falls and glissandos in chords or on shared channels, should export use **extra channels** so each note can bend (larger files, not understood by some players)? Proposed: no, they are listed as omitted (R-118).
- **Q-13-15** *(added by review R13)* When a file's long–short note pairs sit between heavy swing and a dotted rhythm (the second note at about three quarters of the beat, a swing of about 3 : 1, which slow swing ballads can reach), should Jubelle assume **dotted rhythms** (proposed default: the notes are written as played, dotted eighth and sixteenth, and nothing is swung) or **heavy swing** (straight eighths with a 3 : 1 feel)? The dialog shows the choice either way (R-62). **Answered by the owner, 9 Dec 2026 (OD-906; DN-43): dotted rhythms** by default; the import dialog keeps the option to choose swing; clear swing is still detected automatically. R-62 and R-91 stand as written.
- **DN-35** (unchanged, **stays open**): whether other people's free score files may be used for import-robustness tests. Until you answer, none are used; this specification's tests use only files we make (§9).

### 10.2 To confirm with other specifications or sources `[confirm]`
- **C-13-01 Format details** *(0.2: partly confirmed by review R13 against a public reproduction of the SMF 1.0 text: the default tempo 120 and meter 4/4; running status cancelled by meta and sysex events; the meaning of `cc` and `bb`; the tempo map "must" be in the first track of a format 1 file; Channel Prefix scope over meta and sysex events until the next channel event or prefix; meta types 0x01–0x0F reserved for text; −29 is "30 drop frame"; format 2 default sequence numbers. Still to confirm against the MIDI Association's own documents:)* the RP numbers and content of the Lyric meta event, Program/Device Name meta events, Language and Display Extensions (text encodings) and RMID; the standing of the MIDI Port meta event (0x21) and of Channel Prefix scope; the GM volume curve (R-81); GS/XG/GM reset byte patterns (GS and XG are manufacturers' documents, not MIDI Association ones, review R13 m12); the RPN null value and the delay after GM System On (R-135); GM2 bank conventions for rhythm channels; 29.97 drop-frame timing; the karaoke text convention (not a MIDI Association document; Appendix C, C-10).
- **C-13-02 MIDI 2.0 / MIDI Clip File (SMF2):** the published header signature for R-05's recognition, and whether and when to support reading and writing clip files (PLY-144 covers MIDI 2.0 devices only). Later.
- **C-13-03 SPEC-012 alignment** *(0.3, R16: SPEC-012 v0.3 R-28 now defines outcome P generically, which R-23 cites, and R-94 shares the percussion table; the rest stays open)* (both Draft): the shared outcome model (S1, S2, P, F2, F3), report entry record, grouping, summary, persistence and canonical dump (R-94 to R-98); the build-failure retry (R-21); MIDI's partial import without asking (R-23) versus MusicXML's offer (SPEC-012-R-24); the export summary mechanism and "Don't show again" (R-121); instrument-matching order (R-47 vs SPEC-012-R-38); percussion key → stem-export category table shared with SPEC-012-R-94; the limit-table style (R-10 vs SPEC-012-R-18). Proposal: one shared "import report and outcome" section in SPEC-010 §5.16 that both cite.
- **C-13-04 Limits** (R-10, L1–L13): measure the C2 documents' performance-mode exports (with repeats) and check the 4× rule; confirm L12 once implemented.
- **C-13-05 SPEC-060 (`perform`):** an export interface giving per-note events with seconds, velocities, per-note pitch curves and continuous loudness curves, and the tempo-map segments including fermata holds and pauses; the ability to omit the playback-passage level (R-115); pedal events (R-120); chord-symbol playback in exports.
- ~~**C-13-06 SPEC-001 gaps:** a recorded-tempo input source "MIDI file" (R-27; M R-101 lists key, mouse, MIDI note, sustain pedal); where the import options and source kind are recorded (R-101); whether `irregularNotation` events (R-78) are acceptable from import (M R-037's `[confirm]`).~~ *(0.5, A-XREF-3)* **C-13-06 closed** by SPEC-001 v0.5: take input source `imported` (M R-101; R-27); import record (M R-220; R-101); importers MAY create `irregularNotation` events with a report entry (M R-037; R-78).
- **C-13-07 Instrument catalogue (SPEC-09x):** the table from General MIDI programs (and GM2 banks) to catalogue types and back (R-47, R-106); default staves, voices and pedal capability per type; drum-kit layout (staff positions, noteheads, stems) per GM percussion key (R-48); score order for R-50.
- **C-13-08 SPEC-021:** tuplet atomic blocks computed by the importer and passed to `notate` (R-66); `secondaryVoiceFill` (R-74); the real-time recording revision adopting R-79's engine (answers C-21-14 for MIDI together with R-76, R-77).
- **C-13-09 SPEC-040:** takes over the spelling rules; import calls its service unchanged (R-76). *Answered (0.4, R24): SPEC-040-R-10, R-11; called in the concert key domain.*
- **C-13-10 SPEC-900:** new rows P-04 to P-13 and benchmark B-MIDI-IMPORT; the MP-BB synthetic performance document; layer shares (P-09).
- **C-13-11 DEPENDENCIES:** this specification proposes **no new dependency**; the SMF reader and writer are our own (MP2). libremidi (D-15) stays a candidate for device I/O only.
- **C-13-12 SPEC-020 / SPEC-012:** whether "import into an open score" (as new players, or replacing a selection) is needed; SPEC-020-R-117 lists it as a large edit; not defined here or in SPEC-012 §7.2.
- **C-13-13 SPEC-09x:** dialog presentation, "Remember my last choices", the report window, and the export summary's "Don't show again" storage.
- **C-13-14 SPEC-901:** add Appendix A as the MIDI "not representable" list and normalisation for SPEC-901-R-35; the MP synthetic-performance generator as a C2 extension; the independent test-side SMF reader of T-13-20.

### 10.3 Uncertainties stated plainly
- The numeric parameters of the quantiser (timing scale 25 ms, simplicity weight 1.0, complexity values, legato and staccato thresholds, chord tolerance 35 ms) and of the staff split and voice separation costs are reasoned starting points, **not** measured values; T-13-10 measures them on synthetic performances, and they will need adjusting. Synthetic jitter is not real playing: the owner's own recordings (C1, with permission, T-13-31) are the real test.
- The author has not observed any program's MIDI output for this draft; Appendix C is built from the specification's own permissiveness and generally known file deviations, and must grow only by black-box observation of files we or the owner produce.
- Swing detection uses a simple pair-position histogram; it will not detect swing in passages without eighth pairs (all quarters or dense sixteenths) and may need the owner's listening check on real charts.

## 11. Change log

| Version | Date | Author | Change |
|---|---|---|---|
| 0.1 | 8 Dec 2026 | Fresh specification agent (`sessions/2026-12-06-A-SPEC-013-midi-files.prompt.md`) | First draft (outline 6 Dec; written 8 Dec after a pause). |
| 0.2 | 8 Dec 2026 | Review R13 (fresh agent, not the author; `reviews/SPEC-013-review-R13.md`) | 0 Blocker, 9 Major, 20 Minor. **Majors applied:** M1 subdivisions relative to the beat's natural division, compound meters and cut-time swing (new R-128; R-59, R-62, R-65 amended); M2 swing in exact files and the dotted-rhythm ambiguity (new R-129; R-62, R-63, INV-04, INV-08 amended; new Q-13-15); M3 rhythm kind "onsets exact" (new R-130; R-55 reasoning relabelled as an expectation `[confirm]`; §0 items 1 and 10; Q-7); M4 exact-file grace rule replaced by an option, default off (new R-131; R-71, R-111, R-123, Appendix A item 6 amended); M5 pickups, irregular bars and the final bar line in export and import (new R-132, R-133; R-17, R-32, R-116, R-127 amended; Appendix A item 14); M6 a time bound for S4–S7 (new R-134; R-09, R-14, R-72, R-59, INV-02 amended); M7 RPN group order and GM reset (new R-135; R-127 amended); M8 R-125's conditions and the fuzz oracle (R-125, T-13-06); M9 unpitched percussion voices and durations (new R-136; R-74 amended; Q-4). **Minors applied:** m1 (R-41 Channel Prefix and text types; C-13-01 rewritten), m2 (RMID byte order; `.rmi`), m3 (percussion table keys 35, 37; catalogue table), m4 (swing per stream; score default only with one flow), m6 (concert keys, slash notes), m7 (CC 11 reset), m8 (L10 reference; T-13-05), m10 (key profiles cited), m11 (initial Key Signature), m13 (§0 item 10). Tests T-13-05, -06, -08, -11, -14, -17, -20 extended. Status set to **Reviewed (agent)**. |
| 0.3 | 9 Dec 2026 | Combined re-review R16 (fresh agent; OD-904; `reviews/CONSISTENCY-review-R16.md`) | Follow-ups only: Q-13-15 marked answered by the owner (OD-906: dotted rhythms by default), R-62 and R-91 unchanged; R-48 and C-13-03 note that SPEC-012 v0.3 shares the percussion table (R-94) and defines outcome P generically (R-28). Numbering unchanged. Status stays **Reviewed (agent)**. |
| 0.4 | 10 Dec 2026 | Review R24, combined engraving consistency pass (fresh agent; `reviews/CONSISTENCY-review-R24.md`) | R-76 calls SPEC-040 §5.2 in the concert key domain (SPEC-040 review R20 M1). Nothing else changed; status stays **Reviewed (agent)**. |
| 0.5 | 12 Dec 2026 | Consistency revision, session A-XREF-3 (fresh agent; OD-912) | Follow-ups from review R25 of SPEC-001 v0.5 (§4), nothing else: R-27: take input source `imported` (SPEC-001-R-101), `[confirm]` removed; R-101: provenance in an import record (SPEC-001-R-220), no custom field, `[confirm]` removed; R-108: the drum-kit playback key is a 0-based MIDI note number (SPEC-001-R-025); R-78 relies on SPEC-001-R-037, whose `[confirm]` is gone; C-13-06 closed; header: depends on SPEC-001 v0.5. Consistency with SPEC-001 v0.5 (OD-912); confined to cross-reference items, status unchanged. |

## Appendix A: The MIDI-expressible subset and the round-trip comparison (normative)

**A.1 The subset.** A document is within the MIDI-expressible subset when:
1. it has one flow (or each flow is compared separately with "one file per flow");
2. it has no repeat structure that plays bars more than once, or the comparison is against the document with repeats as written (R-111 `as written`);
3. every staff's sounding content can be written with the export's PPQN exactly (R-109 chose an exact PPQN);
4. no two notes of the same concert semitone pitch overlap on instruments that share a channel or within one staff (R-112);
5. it has no tremolos, arpeggios, glissandos, ornaments or jazz articulations whose main notes would differ from the written notes; no playback-skip notes; no mirror, cue or ossia content with notes;
6. it has no grace notes (*0.2, R13 M4*: a MIDI file cannot mark them; R-131's option may read Jubelle's own back, outside the guarantee);
7. no tuplet spans more than one beat group, and none is nested (import does not create them, R-65);
8. pitched notes have integral semitone pitches (no quarter tones or tuning offsets);
9. every unpitched note's component has a playback key, and no two components of one kit share a key;
10. keys are standard keys (no custom keys), global only; meters are single-group meters;
11. lyrics are verse 1 only, one syllable per event;
12. players have one instrument each, or their instrument changes map to distinct General MIDI programs;
13. the number of pitched instruments is at most 15 (no channel sharing);
14. *(0.2, R13 M5)* every irregular bar is either a pickup or has an actual duration expressible as a time signature with `dd` ≤ 6 (R-132).

**A.2 Projection and comparison.** Before comparing, both documents are projected by: merging tie chains into sounding segments and comparing per staff the multiset of (onset, duration, pitch) for pitched notes and (onset, key) for unpitched notes; ignoring spellings, notated values, voices, stems, beams, rests and spaces, articulations, dynamics, all attachments except lyrics (verse 1) and rehearsal marks/timeline markers, all spanners except pedal (performance mode only), layout and style data, and every row of R-120; normalising tempo marks to quarter-note BPM rounded to 0.01; normalising player names by removing the numbering added by R-51 where the original had none. Bars are compared by count and actual durations; meters by numerator and denominator; keys by fifths and mode.

**A.3 Canonical MIDI files** (for R-124): format 1, PPQN 960 × *k*; a conductor track holding only name, copyright, tempo, meter, key and marker events; one track per channel with Track Name, one program change at tick 0, optionally CC 7 and CC 10 at tick 0, notes, End of Track; every note's onset and offset on the grid of R-55 and expressible by `notate` in its bar; no overlapping same-key notes; velocities 80; no running status; event order as R-127.

## Appendix B: Import report codes (initial catalogue)

Severity in brackets. Messages are in the message catalogue; the wording here is indicative.

| Code | Severity | When |
|---|---|---|
| `MI-FORMAT-UNKNOWN` | repaired | R-03 |
| `MI-RMID` | info | R-02 wrapper read |
| `MI-HEADER-LONG` | info | C-01 |
| `MI-CHUNK-TRUNCATED` | repaired | R-15 item 2 (heads the report: outcome P) |
| `MI-CHUNK-RESYNC` | repaired | R-15 item 3 |
| `MI-NTRKS-MISMATCH` | info | R-15 item 4 |
| `MI-ALIEN-CHUNK` | info | unknown chunk type skipped |
| `MI-TRACK-DAMAGED` | repaired | R-16 (heads the report: outcome P) |
| `MI-AFTER-EOT` | info | R-17, C-04 |
| `MI-NO-EOT` | info | R-17 |
| `MI-RUNNING-STATUS-ACROSS-META` | repaired | R-18, C-05 |
| `MI-VALUE-OUT-OF-RANGE` | repaired | R-19 |
| `MI-TIME-BEYOND-LIMIT` | skipped | L5 |
| `MI-META-TOO-LONG`, `MI-SYSEX-TOO-LONG` | skipped | L6, L7 |
| `MI-TEMPO-LIMIT` | approximated | L8 |
| `MI-SMPTE-TIMING` | approximated | R-25 |
| `MI-TEMPO-CONFLICT`, `MI-METER-CONFLICT`, `MI-KEY-CONFLICT` | repaired | R-26, R-30, R-35 |
| `MI-TEMPO-RECORDED` | info | R-27 recorded take created |
| `MI-TEMPO-GRADUAL` | info | R-28 |
| `MI-METER-MIDBAR` | repaired | R-31 |
| `MI-METER-DEFAULT` | info | R-31 no time signature |
| `MI-PICKUP` | info | R-32 |
| `MI-BARS-UNALIGNED` | approximated | R-34 |
| `MI-KEY-MOVED` | info | R-35 |
| `MI-KEY-LOCAL-IGNORED` | info | R-36 |
| `MI-KEY-DETECTED`, `MI-KEY-CHANGE-DETECTED` | approximated | R-37, R-38 |
| `MI-TEXT-ENCODING` | info | R-40 windows-1252 fallback |
| `MI-TEXT-DROPPED` | info | R-41 text events not kept (count) |
| `MI-LYRIC-JOINED`, `MI-LYRIC-UNATTACHED` | repaired, skipped | R-42 |
| `MI-KARAOKE-TEXT` | info | R-43 |
| `MI-MARKERS` | info | R-44 (where they went) |
| `MI-META-IGNORED` | info | R-41 other meta types (count per type) |
| `MI-INSTRUMENT-MATCH` | info / approximated | R-47 (by GM program / by range) |
| `MI-STREAMS-MERGED` | info | R-46 |
| `MI-PERCUSSION` | info | R-48 |
| `MI-INSTRUMENT-CHANGE` | info | R-52 |
| `MI-PROGRAM-IGNORED` | info | R-52 (count) |
| `MI-NOTE-RESTRUCK`, `MI-NOTE-OFF-UNMATCHED` | info | R-53 |
| `MI-NOTE-UNENDED` | repaired | R-53 |
| `MI-NOTE-ZERO-LENGTH` | skipped | R-53 with grace option off |
| `MI-RHYTHM-EXACT` | info | R-55 |
| `MI-QUANTISED` | approximated | R-61 (per player; the "check here" places) |
| `MI-SWING-DETECTED` | approximated | R-62 to R-64 |
| `MI-TUPLETS` | info | R-65 (counts) |
| `MI-STACCATO` | info | R-69 |
| `MI-GRACE-MADE`, `MI-NOTE-LENGTHENED` | approximated | R-71 |
| `MI-NOTES-SHORTENED` | approximated | R-75 |
| `MI-IRREGULAR-DURATION` | approximated | R-78 |
| `MI-BAR-UNWRITABLE` | skipped | R-20 |
| `MI-RHYTHM-ONSETS-EXACT` | info | R-130 (0.2) |
| `MI-SWING-AMBIGUOUS` | approximated | R-62 median in (0.72, 0.78] (0.2) |
| `MI-SPLIT-FALLBACK` | approximated | R-72, R-134 (0.2) |
| `MI-IRREGULAR-BAR` | info | R-133 (0.2) |
| `MI-PERCUSSION-DURATIONS` | info | R-136 (0.2; durations filled, count) |
| `MI-PEDAL` | info | R-82 (spans made, spans dropped) |
| `MI-MIXER-SET` | info | R-81 |
| `MI-CONTROLLERS-DROPPED`, `MI-PITCHBEND-DROPPED`, `MI-SYSEX-DROPPED` | info | R-80, R-83, R-85 (counts per player) |
| `MI-VELOCITIES-KEPT` | info | R-86 |
| `MI-DYNAMICS-SUGGESTED` | approximated | R-87 |
| `MI-INTERNAL-REPAIR` | skipped | R-21 |
| `MI-F-…` | outcome | R-99 |

## Appendix C: Tolerated deviations (initial catalogue)

Each deviation is outside the letter of [SMF] or [MIDI1] but has one obvious meaning; each MUST have a C4 reproduction file and a test (T-13-02, T-13-04). The list grows only from observations of files we or the owner produce (§10.3).

| # | Deviation | Interpretation |
|---|---|---|
| C-01 | `MThd` length greater than 6 | read the first 6 bytes, skip the rest (`info`) |
| C-02 | garbage bytes between chunks | resync to the next `MTrk` within 64 KiB (R-15 item 3) |
| C-03 | a lone 0xF8–0xFE byte where a status is expected, followed by a valid delta-time and event | skip the byte (`repaired`, once per track); any other occurrence ends the track (R-16) `[confirm]` whether to keep this tolerance at all |
| C-04 | events after End of Track in the same chunk | ignored (`info`) |
| C-05 | running status continued after a meta or sysex event | read with the remembered status (`repaired`, once per file, R-18) |
| C-06 | tempo, meter or key events in tracks other than the first (format 1) | merged into the global maps (R-26) |
| C-07 | overlapping notes of the same key on one channel | FIFO pairing, earlier note ended at the re-strike (R-53) |
| C-08 | note-on velocity 0 used for every note-off | standard [MIDI1]; listed for completeness |
| C-09 | tempo words in Marker or Text events | tempo-mark text (R-29), from a fixed list `[confirm]` with SPEC-021's tempo-text parser (SPEC-021-R-157/158) |
| C-10 | karaoke-style lyrics in Text events ("/" and "\" line breaks, "@" headers) | lyrics (R-43) |
| C-11 | MIDI Port meta event (0x21) and, where seen, the older Device Name usage to separate more than 16 channels | the port number of the track's channel key `[confirm]` C-13-01 |
| C-12 | one instrument split over two tracks named for the hands | merge proposal (R-46) |
| C-13 | `ntrks` disagreeing with the tracks present | use the tracks found (R-15 item 4) |
| C-14 | Track Name in the first track used as the title | title rule of R-41 |
