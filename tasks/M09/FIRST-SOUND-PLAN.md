# First-sound plan: the shortest safe route to hearing a Jubelle score

| Field | Value |
|---|---|
| Status | **Reviewed (agent)** (R-PLAY-001, 31 Dec 2026; not approved by the owner) |
| Version, date | 0.2, 31 Dec 2026 |
| Authoring session | A-PLAY-001 (`sessions/2026-12-31-A-PLAY-001.prompt.md`), fresh specification agent, ENV-A |
| Specifications | SPEC-060 v0.2, SPEC-070 v0.2 (requirements marked **[FS]**); order and intent model of SPEC-064 v0.3; routing rule of SPEC-077 v0.2 |
| Place in the roadmap | A slice **inside** M09 and M10. No milestone is moved, split or declared done by it |

## 1. For the owner, in plain language
You don't have to wait for the pages or the program window to hear Jubelle. After the slice, a command-line tool can do two things:

1. **Milestone A: a file.** It turns a score into a WAV file you can play in any player.
2. **Milestone B: live.** It plays the same score through your speakers.

The sounds are simple tones made by Jubelle itself, not real instruments. What you can judge is whether the right notes come at the right time: repeats, endings, D.S. and Coda, tempo, ties, triplets, grace notes, loud and soft, short and long. Swing is not in it yet, so a swing chart will sound straight.

Nothing here is throw-away. The sampler, your VST3 instruments, swing and the articulation profiles later connect to the same parts.

**Decisions:** milestone A needs none from you beyond the usual approvals. Milestone B needs one: which free component talks to the sound card. The questions are in §8.

## 2. Before the slice starts
| Needed | Why | State to be checked by the coordinator |
|---|---|---|
| An independent review of SPEC-060 and SPEC-070 | implementation starts from "Reviewed (agent)" or better (CLEANROOM §4) | done: R-PLAY-001, both Reviewed (agent) |
| M01: rational time, IDs, the score model with flows, bars, events, ties, tuplets, repeats, tempo marks and playback setup; read-only snapshots; the executor; `jubelle-cli` | S1 to S3 read them | whether every object SPEC-060 §5.2 to §5.6 reads is on the integration branch |
| M01: the score generator (JG1) | large test scores | same |
| The similarity scan and its review rules | nothing merges into `main` without them (OD-915, OD-940) | as OD-949 leaves it |

**Not needed:** M02 (a read-only model is enough, as ROADMAP M09 says), M03, M05 to M08, M11, M12. The SPEC-001 v0.6 additions (buses, sends, plug-in instances) are not needed either: the slice uses only each instrument's own channel.

## 3. The steps
"Separate agent" says whether the step can be given to an outside agent working alone from the approved specifications. Who gets it is the coordinator's decision under OD-948 and OD-949. Sizes are relative: S, M, L.

| Step | What is built | Needs | Requirements | Alongside | Separate agent? | Size |
|---|---|---|---|---|---|---|
| **FS-1** Order and time | playback order (repeats, endings, jumps, switches); tempo map; conversion to seconds and samples | M01 model | SPEC-060-R-01 to R-25 | FS-4, FS-5 | **Yes, very well.** Pure functions with exact expected results | M |
| **FS-2** Notes | ties, chords, tuplets, pitch, percussion, grace notes, basic lengths and loudness; the attack record | FS-1's interface (its visit and tempo types; not its completion) | SPEC-060-R-26 to R-54, R-66 | FS-4 to FS-6 | **Yes**, one agent, after FS-1's types are fixed | L |
| **FS-3** Plan and dump | events for built-in sounds in SPEC-064's order; state at a position; chunk storage; the G5 text dump in `jubelle-cli` | FS-2 | SPEC-060-R-55 to R-60, R-62, R-63, R-65; SPEC-064-R-16 to R-19 | FS-6, FS-7 | Best with FS-2's author | M |
| **FS-4** Real-time base | rings, block hand-over and return, the real-time trap, the `AudioDevice` interface, fake and null devices, counters | M01 `core`, `platform` | SPEC-070-R-01 to R-04, R-51, R-52, R-56, R-63; SPEC-002-R-51 to R-58, R-183, R-184 | FS-1, FS-2, FS-5 | **Yes, for an agent strong in concurrency.** No musical knowledge needed | M |
| **FS-5** Tones | the source interface, voices, the tone generator with percussion | FS-0's block event types | SPEC-070-R-34, R-36 to R-45 | FS-1 to FS-4 | **Yes, very well.** Small and self-contained | M |
| **FS-6** Mixer | quantum processing, instrument channels, main mix, graph builder with the routing check, limiter | FS-4's types, FS-5's interface | SPEC-070-R-05 to R-09, R-11, R-12, R-13 item 1, R-15 to R-20, R-35, R-46, R-47, R-50 | FS-2, FS-3 | **Yes**; the limiter can be its own task | M |
| **FS-7** To a file | event blocks from the plan, offline rendering, the WAV writer, `jubelle-cli render` | FS-3, FS-5, FS-6 | SPEC-070-R-22 to R-24, R-31, R-32 item 4, R-57, R-59 to R-62, R-66 (offline) | FS-8 may begin | Better kept with one integrator | M |
| **Milestone A** | *A score becomes a WAV file* | | | | | |
| **FS-8** Transport | play, stop, range, position; the feeder; edits during playback; live = offline on the fake device | FS-7 | SPEC-070-R-25 to R-27, R-29 to R-33, R-58, R-66, R-67 | FS-9 | **Yes**, for FS-4's agent | M |
| **FS-9** Sound card | one adapter for Windows and macOS behind `AudioDevice`; `jubelle-cli play` | FS-4; the owner's answer to question 1; for sound, FS-8 | SPEC-070-R-53 to R-55 | FS-5 to FS-8 | **Yes**, for an agent with a Windows and a Mac machine to test on | S |
| **Milestone B** | *The tool plays the score live* | | | | | |

```mermaid
flowchart LR
  M01[M01 model, core] --> FS0[FS-0 interfaces] --> FS1[FS-1 order, time] --> FS2[FS-2 notes] --> FS3[FS-3 plan, dump] --> FS7[FS-7 WAV]
  FS0 --> FS5
  FS0 --> FS4[FS-4 real-time base] --> FS6[FS-6 mixer, limiter] --> FS7
  FS5[FS-5 tones] --> FS6
  FS7 --> A((A: file)) --> FS8[FS-8 transport] --> B((B: live))
  FS4 --> FS9[FS-9 sound card] --> B
  Q{{Owner: audio component}} --> FS9
```

**Longest chain:** FS-1 → FS-2 → FS-3 → FS-7 → A → FS-8 → B. FS-4, FS-5 and FS-6 fit beside its first half, and FS-9 beside FS-8.

**Keeping agents out of each other's way.** Three small interfaces are fixed first, in one short task that the coordinator reviews before the rest starts (**FS-0**, size S): the visit, tempo and attack types (SPEC-060 §4, R-41); the event and block types (SPEC-060-R-57, SPEC-070-R-24); the source and device interfaces (SPEC-070-R-36, R-51). *(0.2, M15)* The event and block types, with the attack ID, are plain value types in `audio` or `core`, never in `perform`, because `audio` may not include `perform` (SPEC-070-R-02); FS-7's builder converts. FS-0 also creates every step's directory with its build entry and provenance record, and gives `jubelle-cli` one file and an empty entry per command (`perform`, `render`, `play`), so FS-3, FS-7, FS-8 and FS-9 do not edit the same files. After that each step owns its own directory; a change to an FS-0 interface goes through the coordinator. With two agents, one takes FS-1, FS-2 and FS-3 and the other FS-5, FS-4 and FS-6. This must not delay the owner's current assignments (OD-948, OD-949).

**Checking.** The author of a step does not certify it (OD-949). For each step another agent writes at least the independent check named here:
- FS-1: the simple playback-order simulator (SPEC-060 T-09);
- FS-2: the hand-computed cases T-17 to T-24;
- FS-6: the reference graph check and the order of graph blocks (SPEC-070 T-04, T-05, T-28);
- FS-7 and FS-8: the independent WAV reader and the live-against-offline comparison (T-02, T-20, T-25).

## 4. The commands
```
jubelle-cli perform <score> --dump <file.txt>
jubelle-cli render  <score> --out <file.wav> [--rate 48000] [--flow N]
jubelle-cli play    <score> [--flow N] [--device NAME]
```
`<score>` is, in the slice, a named test score built through the model or a generated score. The Jubelle file format can be used as soon as M03's reader is integrated. Your own charts arrive with MusicXML import (question 2).

## 5. When it is done
**Milestone A**
1. SPEC-060 T-01 to T-26 and T-28 to T-39 pass for the [FS] requirements, and SPEC-070 T-01, T-03 to T-05, T-07, T-13 to T-18, T-20, T-21, T-23, T-27 and T-28. *(0.2, M16: T-02 needs the transport of FS-8 and belongs to milestone B.)*
2. Eight short demonstration scores render on Windows and macOS: repeats with endings; D.S. al Coda; a ritardando with a fermata; ties and nested triplets; grace notes; a dynamics and hairpin study; articulations; an 18-part big band excerpt with drums and transposing instruments. All are written for the project, with no third-party music.
3. Rendering twice gives the same file.
4. **Owner check:** you receive the eight WAV files with one line for each saying what to listen for, and you say what sounds wrong.

**Milestone B**
1. SPEC-070 T-02, T-08 to T-11, T-19, T-22, T-25 and T-26 pass for the [FS] requirements.
2. ORCH-40×300 plays with 0 drop-outs (SPEC-070-P-03) on a machine of each platform.
3. **Owner check:** the tool plays the big band excerpt on your computer.

Neither milestone closes M09 or M10. Their exit criteria stand unchanged.

## 6. Deliberately missing
| Missing | Comes with |
|---|---|
| Swing, Basie feel, recorded tempo, humanisation | SPEC-061 |
| Falls, doits, scoops, jazz turn, glissandos, trills, tremolos, arpeggios; playback passages | SPEC-062 |
| Final dynamic levels, pedal, expression | SPEC-063 |
| Key switches, instrument profiles, VST3 | SPEC-064 (M09, M11), SPEC-074, SPEC-075 |
| Real instrument sounds, SoundFonts, SFZ | SPEC-071 |
| Chord-symbol and slash playback, metronome | M09, SPEC-098 |
| Buses, sends, effects, full solo logic, smooth routing swaps, loop, locate while playing, moving to another device | rest of SPEC-070, SPEC-076, SPEC-077 |
| MIDI in and out | SPEC-072; performance MIDI export SPEC-013 |
| FLAC, MP3, dither, stems, export dialog | SPEC-073 |
| Fast partial re-preparation after an edit | SPEC-060-R-61 (M09) |
| Any window, button or moving cursor | M12 to M14 |

## 7. Risks
| Risk | Answer |
|---|---|
| The simple tones are taken as Jubelle's sound | every file and message says "test tones"; the owner check asks about notes and timing, not about beauty |
| The slice grows | a requirement without [FS] is not built in it |
| Default lengths and levels are wrong | they are data in one table, marked provisional; the owner's remarks feed SPEC-062 and SPEC-063 |
| SPEC-064's event order changes in review | the order lives in one function (S8), and only the dumps would change |
| The audio component disappoints | it stays behind one adapter; milestone A does not depend on it |

## 8. New dependencies and questions `[owner]`
**One new dependency in all.** Steps FS-0 to FS-8 use nothing beyond the C++ standard library and what M01 already has: tone generator, limiter and WAV writer are our own.

These are the slice's questions, collected. Details are in the places named.

| # | Question | Recommended |
|---|---|---|
| 1 | **Which free component should talk to the sound card?** (Q-70-01, D-14) miniaudio, RtAudio, PortAudio, or our own. Needed for milestone B only | **miniaudio**: public domain or MIT No Attribution, no cost, no duty to publish code; replaceable later |
| 2 | **Hear your own charts sooner?** (Q-FS-01) A first part of the MusicXML import planned for M04 (notes, rests, ties, tuplets, repeats, tempo, dynamics, articulations) could be built beside the slice. It would be the beginning of M04's real importer, not a copy. It probably needs the XML component pugixml (MIT licence, D-05) | **Yes**, if an agent is free after FS-1; the slice does not wait for it |
| 3 | **A repeat with first and second endings, switched off:** play once and take the second ending? (Q-60-01) | **Yes** |
| 4 | **Grace notes by default** (Q-60-02): with a slash, quickly before the beat; without a slash, on the beat | **Yes**, changeable for each note |
| 4a | **A repeat sign inside the Coda** (Q-60-03, added by the review): play it after a D.S., although repeats already heard are skipped? | **Yes** |
| 5 | **Keep the simple built-in tones in the finished product** as a fallback? (Q-70-02) | **Yes**, labelled as simple tones |

## 9. Change log
| Version | Date | Author | Change |
|---|---|---|---|
| 0.1 | 31 Dec 2026 | Session A-PLAY-001 (fresh specification agent, ENV-A) | First version |
| 0.2 | 31 Dec 2026 | Review R-PLAY-001 (fresh agent, not the author) | `reviews/SPEC-060-070-review-R-PLAY-001.md`: home of the shared types and one file per command in FS-0 (M15); T-02 moved to milestone B, missing T-05 and SPEC-060-R-65 assigned (M16); new requirements, tests and Q-60-03 entered; FS-0 in the diagram. Status set to Reviewed (agent) |
