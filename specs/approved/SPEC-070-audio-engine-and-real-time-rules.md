# SPEC-070: Audio engine and real-time rules

| Field | Value |
|---|---|
| ID | SPEC-070 |
| Title | Audio engine and real-time rules: engine graph, channels and main mix, real-time hand-over, transport, sound sources and voices, the built-in tone generator, limiter, audio devices, offline rendering |
| Status | **Reviewed (agent)** (R-PLAY-001, 31 Dec 2026; not approved by the owner) |
| Version | 0.2 |
| Date | 31 Dec 2026 |
| Authoring session | A-PLAY-001 (`sessions/2026-12-31-A-PLAY-001.prompt.md`), fresh specification agent, environment ENV-A |
| Reviewers | R-PLAY-001 (`reviews/SPEC-060-070-review-R-PLAY-001.md`); changes marked *(0.2, finding number)* |
| Inventory items covered | **Primary:** PLY-003, PLY-030 (engine side), PLY-035 (built-in sounds), PLY-114, PLY-143 (audio half), FIL-044 (limiter). **Engine side, shared:** PLY-004, PLY-052, PLY-053 (with SPEC-071), PLY-137, PLY-158 and PLY-160 (as SPEC-064 allocates them), PLY-179 and PLY-183 (as SPEC-077 allocates them), FIL-010, FIL-047 |
| Requirement sources | OR-F and OR-T through SPEC-077 and SPEC-064; FB D, FB J, FB M as cited by ARCH §5.9 and the inventory; ARCH-R-34, ARCH-R-35, ARCH-R-64; ROADMAP M10 |
| Slice | The requirements marked **[FS]** form the first-sound slice (`architecture/FIRST-SOUND-PLAN.md`) |

## 0. Summary for the owner (plain language)
This specification describes the part of Jubelle that makes sound.

- **Instruments feed channels, channels feed the main mix, the main mix feeds your speakers or a file.** That is the mixer you know. Group buses, sends and the loop protection you asked for are built into its foundations.
- **Playback should not crackle.** The part that talks to the sound card runs under strict rules: it never waits for anything. Everything it needs is prepared beforehand by other parts of the program.
- **What you export is what you hear.** The same engine makes the audio file and the live sound. Started from the same place, they are the same, sample for sample, when Jubelle's own sounds play.
- **Editing while it plays is safe.** A changed note is replaced without a click and no note gets stuck.
- **A simple tone generator is built in.** It is plain, not realistic. It needs no sound library, so Jubelle can always make a sound. The real sound set and your plug-ins connect at the same place later.
- **A safety limiter** keeps the output below −1 dBFS and leaves quiet music untouched.

**Two questions for you** are in §10.1: which free component talks to the sound card, and whether the simple tones stay in the finished product.

---

## 1. Scope and non-goals

### 1.1 Scope
Engine contexts and real-time rules (§5.1), the graph and its publication (§5.2), channel processing (§5.3), event blocks and edits during playback (§5.4), transport (§5.5), sound sources and voices (§5.6), the tone generator (§5.7), levels and limiter (§5.8), latency (§5.9), devices (§5.10), offline rendering (§5.11), diagnostics (§5.12).

### 1.2 Non-goals
| Topic | Where |
|---|---|
| What is played, when and how loud | SPEC-060 to SPEC-064 |
| Sampler, SoundFont, SFZ, default sound set, per-instrument gain table | SPEC-071 |
| MIDI devices and monitoring | SPEC-072 |
| Export formats, codecs, dither, stems, export dialog, verification | SPEC-073 (a minimal WAV writer is here, R-62) |
| VST3 hosting and the host process | SPEC-074, SPEC-075 |
| Reverb, EQ, compressor, sidechain inputs of inserts | SPEC-076 |
| The loop rule itself, its messages and repair | SPEC-077 (§5.2 here carries out its engine part) |
| Transport and mixer interface, metronome, device preferences | SPEC-098 |
| General runtime rules | SPEC-002 (refined here, never relaxed) |

## 2. Inputs used
- **Owner:** `inputs/user/2026-12-30 Owner request - Mixer feedback prevention.md`, `… Third-party instrument integration.md`, `… Articulation keyswitch mapping.md`; `inputs/user/2026-11-14 Requirements (authoritative).md`.
- **Project documents:** `CLEANROOM.md`; `DECISIONS.md` (DN-05, OD-919, OD-933 to OD-949); `DEPENDENCIES.md` (audio rows D-13, D-14); `ROADMAP.md` M09 to M14; `FEATURE_INVENTORY.md`; `architecture/ARCHITECTURE.md` §5.9, §6, §12.5, §12.7; `architecture/ARTMAP-EARLY-DECISIONS.md` ED-03, ED-07, ED-08, ED-10, ED-16, ED-18 to ED-23; SPEC-001 v0.6 §5.15.10 to §5.15.14; SPEC-002 §5.5, §5.11; SPEC-060 v0.2; SPEC-064 v0.3; SPEC-077 v0.2; SPEC-900 §5.4, §5.6.4; SPEC-901 §5.4.4, §5.10.8.
- **Public literature, by title and through the project documents:** Bencina, "Real-time audio programming 101" (2011); Lamport (1983) on single-producer single-consumer queues; Tarjan (1972); ITU-R BS.1770. The WAV (RIFF/WAVE) format as a public format.
- **General knowledge of signal processing:** equal-power panning, additive synthesis, look-ahead limiting, linear ramps.
- **Not used:** any program's or audio library's source code; no web source was opened. Statements about a library come from the project's own register.

## 3. Design principles
- **AE1. One engine.** Live playback, export, audition and tests run the same processing code. Only what drives it differs: a device or a loop.
- **AE2. Prepared elsewhere, played here.** The audio callback reads finished blocks. It decides nothing about music, routing or files.
- **AE3. The output does not depend on the buffer size.** Sound is made in small fixed steps counted from the start of playback, so any device period and any export give the same samples.
- **AE4. One shape for every instrument.** Tone generator, sampler and plug-in all implement one source interface. A better sound replaces a source and nothing else.
- **AE5. Quiet failure.** When something fails, the smallest possible part goes silent, the rest plays on, and the user is told.

## 4. Concepts and definitions
| Term | Meaning |
|---|---|
| **RT, W, E, IO** | Execution contexts of SPEC-002 §4. |
| **Callback** | One request of the device for a number of frames. |
| **Quantum** | The fixed processing step of 64 frames (R-05). |
| **Engine graph** | The nodes (sources, channels, main mix) and connections the engine processes. |
| **Graph block** | Immutable description of the engine graph and its processing order (SPEC-077 §4). |
| **Event block** | Immutable plan events for one time window, with the state at its start (R-24). |
| **Node state** | The changing memory of a node: ramps, delay lines, voices. |
| **Source** | Whatever turns plan events into audio: tone generator, sampler, plug-in instance (R-36). |
| **Voice** | One sounding note inside a source. |
| **Render origin** | The plan time at which rendering starts; it may lie before the chosen start (R-31). |
| **Head** | The frame number, and its plan time, of the next frame to be rendered (R-30). |

---

## 5. Normative requirements
MUST, SHOULD and MAY as in RFC 2119. `[confirm]`, `[owner]` as elsewhere. **[FS]** = first-sound slice; **[M10]**, **[M11]**, **[M14]** = later, in that milestone.

### 5.1 Real-time rules
**SPEC-070-R-01** **SPEC-002 applies in full.** All code reachable from the callback MUST obey SPEC-002-R-51 to R-62, R-183 and R-184: no allocation, lock, wait, file access, exception, log text or snapshot access. The number of permitted spin iterations is **zero**; this specification claims no exception. *Answers part of SPEC-002 C-06.* [FS]

**SPEC-070-R-02** **Modules.** `audio` MUST depend only on `core`, `platform` and registered audio components (ARCH §4.1). It MUST NOT include `model` or `perform` types: a builder outside the callback turns snapshots and plans into blocks. The builder that reads the model lives above `audio` `[confirm]` ARCH §4.1 (module name). *(0.2, M15)* The records inside a block (events, sounding state, attack ID) are therefore plain value types declared in `audio`, or in `core` where `perform` uses them too; the builder converts plan events into them. [FS]

**SPEC-070-R-03** **Block lifetimes** (SPEC-002-R-183, C-19):

| Block | Lifetime | Note |
|---|---|---|
| Event block | borrowed | what a sounding voice needs is copied into the voice at note-on and at a swap |
| Graph block, gain and parameter tables | borrowed | |
| Node state (ramps, delay lines, voice pools) | RT-owned | allocated by W, returned through the return ring with credits when its node is gone |
| Sample data (SPEC-071) | RT-owned | returned when no voice uses it |

[FS: first three]

**SPEC-070-R-04** **Callback order.** Each callback MUST: set the audio floating-point environment (SPEC-002-R-184); take transport commands; accept at most one new graph block and any new event blocks; render the quanta it needs; copy frames to the device; publish head, peaks and counters; advance the RT epoch. Its time MUST depend on frames, voices and the events in those frames only, never on score length; the number of blocks taken per callback has a fixed limit. [FS]

**SPEC-070-R-05** **Fixed quantum.** Audio MUST be processed in quanta of 64 frames counted from the render origin. A callback renders as many whole quanta as it needs; frames left over are kept for the next callback. Blocks and commands take effect between quanta, at the first quantum rendered by the callback that received them. *This meets "at a buffer boundary" (SPEC-002-R-56, SPEC-077-R-19): no quantum mixes two states. The cost is that a command can act up to 63 frames (1.3 ms at 48 kHz) later.* A loop wrap or the end of a range ends its quantum early and a new count begins there. [FS]

**SPEC-070-R-06** **Events at their sample.** Within a quantum, each event MUST take effect at its own frame (SPEC-060-R-18), in plan order when several fall on one frame. [FS]

**SPEC-070-R-07** **Number format.** Audio between nodes MUST be 32-bit float. Running sums, phases and filter state SHOULD be 64-bit. Inputs of a node MUST be added in the order the graph block lists them, and the voices of a source in the order of their note-ons in the plan, whichever slots they use *(0.2, M17: float sums depend on their order)*. Sine and similar functions MUST come from Jubelle's own tables or polynomials, so that results do not depend on a platform library. [FS]

### 5.2 The engine graph and SPEC-077
**SPEC-070-R-08** **Nodes and connections.** The engine graph MUST have exactly the nodes of SPEC-077-R-04 and R-08a, identified as SPEC-001-R-243 says, and one processing dependency per edge of the routing graph. Channels stay **one node each**: the finer division that SPEC-077-R-08 permits is not used in this version. *Answers Q-77-03.* A built-in source sits inside its instrument channel's node (SPEC-001-R-243 item 3). [FS: instrument channels and main mix; M10: buses and sends; M11: plug-in instances]

**SPEC-070-R-09** **Main mix.** In this version the main mix has no sends and no sidechained inserts, and only the main mix has a direct output to the device. The edges in question are therefore channel → main mix → device. *Answers Q-77-04 and the second half of SPEC-001 Q-37; a later version that adds either adds the edges first (SPEC-077-R-05 item 8).* [FS]

**SPEC-070-R-10** **Unconnected outputs.** Audio of a plug-in output bus with no connection MUST be discarded, and the mixer shows the bus as not connected. A channel whose output is blocked (SPEC-001-R-244) feeds nothing, while its active sends go on. *Answers SPEC-001 Q-34.* [M11; blocked outputs M10]

**SPEC-070-R-11** **Building a graph block.** The graph builder MUST run on W and follow SPEC-077-R-11 (c), R-17, R-18 and R-20: read a committed snapshot, run the shared routing guard, take the processing order from the same topological sort (ties by the score's list order), stamp the block with the revision, and never publish a graph with a loop. All node state for new nodes MUST be allocated before publication. [FS: also in the slice, though its graphs cannot loop]

**SPEC-070-R-12** **Handing it over.** Publication MUST be one atomic exchange. RT MUST accept a graph block only if its stamp is greater than that of the last one accepted (SPEC-077-R-18). *(0.2, M12)* The stamp is (document revision, build number), compared in that order; the build number rises with every block built. So a block for the same revision with another latency (R-49) or ensemble trim (R-35) is accepted, and an older routing never is. Another document's blocks are taken only in `stopped`, with a fresh start of the stamps. All connections change together between two quanta. The transport, position, sounding voices and node state of nodes present in both graphs continue. [FS]

**SPEC-070-R-13** **No click at a swap, and never two topologies.** Only the new graph is processed after a swap. To avoid a step in the signal while playing (at a start, R-66 applies instead):
1. a connection that is **new** starts at gain 0 and rises to its value over 5 ms;
2. for a connection that is **gone**, its destination keeps the last sample value it contributed, as a constant, and lowers it to 0 over 5 ms. That constant is a number held by the destination. No audio passes the removed connection.
3. A node that is gone is no longer processed; its state goes back through the return ring.

*Reasoning: in every quantum the connections that carry audio are those of one acyclic graph, as SPEC-077-R-19 demands, also when A → B is replaced by B → A. This is its first option, "short gain ramps inside the new topology only". Answers Q-77-05.* [M10; slice: item 1 and voices' own release are enough]

**SPEC-070-R-14** **Changing destinations over time.** If routing automation is added (M14), every destination it can select MUST be an edge of the graph (SPEC-077-R-05 item 7), with gain 0 where not selected. [M14]

**SPEC-070-R-15** **No other way in.** Audition, preview, solo and MIDI Learn MUST use the published graph (SPEC-077-R-21). The engine MUST NOT offer any function that adds a connection without a graph block, nor any setting that permits a loop (SPEC-077-R-02). [FS]

### 5.3 Channel processing
**SPEC-070-R-16** **Order in a channel.** Input sum (with the source and its level trim, for an instrument channel) → inserts (SPEC-076, SPEC-074) → pre-fader send tap → fader → pan → mute and solo → post-fader send tap → output. A mute or solo that silences the channel MUST also silence its pre-fader sends `[confirm]` SPEC-098. [FS: trim, fader, pan, mute, solo, output]

**SPEC-070-R-17** **Ranges.** Faders and send levels MUST be −∞ or −90 to +12 dB; trims −24 to +24 dB. A stored value outside its range is limited in the engine and left unchanged in the score. *Proposed answer to the first half of SPEC-001 Q-37.* [FS: faders and trims]

**SPEC-070-R-18** **Pan.** Channels are stereo. A mono source MUST be placed by an equal-power law, −3 dB in each side at the centre. A stereo source uses pan as balance: the side turned away from is lowered by the same curve, normalised to 0 dB at the centre `[confirm]` SPEC-098. [FS: mono]

**SPEC-070-R-19** **Smooth controls.** Changes of level, pan, mute, solo and send on/off MUST ramp linearly in gain over 10 ms and reach exactly the target value. [FS: level, pan, mute, solo]

**SPEC-070-R-20** **Solo.** When any channel is soloed, a channel is heard only if it is soloed, feeds a soloed channel, or lies on a path from a soloed channel to the main mix. The builder computes this; solo never changes the routing graph (SPEC-077-R-06). [M10; slice: soloed or not]

**SPEC-070-R-21** **Automated levels** (SPEC-064-R-72) MUST reach the engine as events in event blocks and act as R-19's ramps with their own lengths. [M14; data model in M10]

### 5.4 Event blocks and edits during playback
**SPEC-070-R-22** **Only plan events.** Sources MUST receive only events from event blocks, in the plan's order (SPEC-064-R-17, R-21; SPEC-060-R-55), and later live MIDI events (SPEC-072). [FS]

**SPEC-070-R-23** **Windows ahead.** The block feeder on W MUST divide the plan into windows of 500 ms `[confirm]` and keep at least 2 s ready ahead of the head; the first window is enough to start. When a window is missing at its time, sounding notes continue to their known ends, no new note starts, the gap is counted as a feed miss and shown in diagnostics. [FS]

**SPEC-070-R-24** **Self-contained.** An event block MUST hold: its window and plan revision; events in plan order with sample offsets; and the **state at its start**: attacks sounding there with loudness, pitch, end, and the loudness and pitch ramps in progress (SPEC-060-R-59), plus target states for routes with profiles (SPEC-064-R-58). *(0.2, M14)* It MUST also have a place for the **musical context** of its window (tempo segments, bar and meter positions), which hosted plug-ins need; it stays empty until M11. Blocks never contain the event of a sounding note without its end (SPEC-060-R-57). [FS]

**SPEC-070-R-25** **Newest wins.** Each re-preparation has a higher plan revision. RT MUST ignore blocks of a revision lower than the one it plays. Blocks of a new revision replace the remaining ones from the next quantum on. [FS]

**SPEC-070-R-26** **The changed plan starts at the head.** After an edit the feeder MUST send blocks of the new plan covering the head and what follows, soon enough for PB-073. An edit at or before the head is heard the next time that place is played. [FS: full re-preparation is allowed]

**SPEC-070-R-67** *(0.2, M11)* **When plan times shift under the head.** An edit to earlier music or to the tempo gives the same musical place another plan time, and the head moves on while the feeder works. The first block of a new plan revision MUST therefore carry a **time map**: increasing pairs (old plan time, new plan time) covering at least the next 2 s of the old plan, made from written positions (SPEC-060-R-25), straight between pairs, a constant shift after the last. A place that no longer exists maps to the next written position still played, or to the end. At the swap RT MUST take the head's new time from this map (integers, rounding half up), convert it to a frame number (SPEC-060-R-18), and count on from there. No frame is skipped or repeated in the output. The published position changes at the same quantum. [FS]

**SPEC-070-R-27** **Sounding notes at a swap.** RT MUST compare its sounding voices with the new state at the head by **attack ID**:
1. present in both with the same start and pitch: the voice continues, with the new end and loudness;
2. present in both but with a changed start or pitch, or no longer present: the voice is released with its normal release;
3. present only in the new plan: not started late; it sounds the next time it is reached.

No voice may remain without a known end. *This settles SPEC-002-R-56: voices keep copies, so event blocks are borrowed and no stuck note is possible.* Starts are compared after R-67's time map, so a mere shift of earlier music releases nothing. The new state is sorted by attack ID, so RT finds each voice without a long search. [FS]

**SPEC-070-R-28** **What counts as a click.** For SPEC-002 R-T08: a swap causes a click if, within 10 ms after it, a sample differs from the straight line through its two predecessors by more than twice the largest such difference in the 100 ms before the swap and by more than −60 dBFS. Attacks of new notes are excluded `[confirm]` by calibration. [M10]

### 5.5 Transport
**SPEC-070-R-29** **States.** `stopped`, `starting` (blocks not yet ready), `playing`, `stopping` (releases sounding), `lost` (device gone). Commands: play from a playing position; stop; locate; set or clear a loop range; play a range. They MUST go to RT through one ring. Each carries a number that RT reports back when it has taken effect. The latest play or locate wins. [FS: play, stop, play range; M10: locate while playing, loop]

**SPEC-070-R-30** **The clock is the sample count.** While playing, the head MUST be the integer frame number F(render origin) + frames rendered, where F is SPEC-060-R-18's conversion at the running rate. An event at plan time t takes effect at frame F(t), so on one grid whatever the origin. *(0.2, M13: "origin + frames ÷ rate" could place an event one frame off when the origin lies between two frames.)* The head's plan time is derived from the frame number; frames are never counted in plan units, because some device rates (384 kHz) have no whole number of units per frame. No wall clock takes part. Tempo is already in the plan. [FS]

**SPEC-070-R-31** **Starting.** Rendering MUST start at the earliest time that any event belonging to the chosen start needs: a grace note before the beat, a lead time, an attack offset or chase (SPEC-064-R-47, R-58), for lead times, offsets and chase at most 1 s before it; a grace group is never cut. These early frames are real output, so nothing is cut and the beat is not moved. For built-in sounds without grace notes the origin is the start itself. Output rises from silence over 2 ms if notes would otherwise begin mid-wave. [FS]

**SPEC-070-R-66** *(0.2, B2)* **Every start is a clean start.** Playback from `stopped` and every offline render MUST begin in the same **initial state**: all sources reset, no voice, delay lines and limiter memory empty, limiter gain 1, every level, pan, mute, solo and connection gain already **at its target** (the ramps of R-13 and R-19 act only on changes during playback), no left-over frames, quantum count 0. W MUST put the node states in order before it sends the play command, while RT does not process them; a play command given in `stopping` waits for `stopped`, or RT is given a second, already clean set of states. For locate and loop (M10) voices and sources start clean, while the limiter and effect tails go on, so R-58 does not cover the frames after a locate or wrap. *Reasoning: otherwise the second playback could differ from the file, although every test that starts with a new engine passes.* [FS]

**SPEC-070-R-32** **Stopping, locating, looping.**
1. **Stop** MUST release every voice (and every held switch, SPEC-064-R-59) in the next quantum, so within PB-076. Built-in voices, percussion included, fade out within 60 ms whatever their normal release; effect tails within 250 ms `[confirm]`.
2. **Locate** while playing: as stop, with a 5 ms fade, then start at the new place in the same stream.
3. **Loop:** the wrap falls on the exact frame of the loop's end. Notes sounding there are released; the loop's first events and state follow without a gap.
4. **End of the music:** rendering goes on until all voices and tails are below −90 dBFS, at most 10 s; then `stopped`.

[FS: 1 and 4; M10: 2 and 3]

**SPEC-070-R-33** **Position for the interface.** RT MUST publish the head, the number of the last command taken, and the state, so that a reader never sees a mixture of two moments. The position **heard** is the head minus the output latency (R-50, R-54); the playback cursor MUST use that. [FS: head and state]

### 5.6 Sound sources and voices
**SPEC-070-R-34** **What mf means.** A source MUST play a sustained note at loudness 0 mB in the middle of its range at about −20 dBFS RMS before its channel's fader (owner decision P1; PLY-053), and follow the plan's loudness from there in dB. Per-instrument measured gains belong to SPEC-071. [FS: for the tone generator]

**SPEC-070-R-35** **Many instruments.** An **ensemble trim** MUST lower the main mix by 10 × log₁₀(number of instruments with at least one sounding note in the whole score) dB, at most 14 dB (reached at 26), so that a full band does not live in the limiter `[confirm]` SPEC-071 by measurement. It depends on the score, not on the moment, the range or the chosen instruments, so solo and mute never change other instruments' levels, one flow is as loud alone as in the whole, and separately rendered instruments add up to the mix before the limiter (SPEC-901-R-65). A change during playback ramps as R-19. [FS]

**SPEC-070-R-36** **The source interface.** Every source MUST implement one interface:

| Call | Context | Meaning |
|---|---|---|
| prepare (sample rate, largest quantum, voices needed) | W | allocate everything |
| render (events of this quantum, input buses, output buses, frames, musical context) | RT | make audio; add nothing outside its buses. *(0.2, M14)* Input buses (SPEC-077-R-05 items 5, 5a) and context (R-24) are empty for built-in sources |
| release all; reset | RT; W, only while RT does not render it (R-66) | end all notes; return to the first state |
| latency, tail and release length, input and output buses, abilities | any | constant between two prepares |
| state save and load | W | opaque; empty for the tone generator |

Abilities say whether the source addresses **single attacks** (built-in sounds: loudness and pitch per note) or **channels and keys** (MIDI-style plug-ins), and whether it renders faster than real time. [FS]

**SPEC-070-R-37** **Who attaches what.** The source of an instrument channel follows SPEC-001-R-152 and R-230:
1. **built-in sound:** the tone generator now, the sampler from SPEC-071 on;
2. **SoundFont preset:** SPEC-071;
3. **plug-in, or `assignment`:** a client source for the plug-in host process (SPEC-074, SPEC-075) with the same interface. It MUST keep SPEC-002-R-60: exchange through shared memory, never wait, silence for a late block. It reports its transport delay as latency. *(0.2, M14)* It exchanges audio in blocks of a fixed number of quanta, chosen in prepare from the largest granted period, so its latency is constant although callbacks vary (R-52). Live rendering uses the block finished before; offline rendering, on W, may wait with a limit (SPEC-064-R-95).
4. **Not available** (sound missing, plug-in not installed): silence for plug-in assignments (SPEC-064's rule that nothing is guessed). A **missing built-in sound** plays the tone generator, and the interface says so.

[FS: item 1; M10: 2, 4; M11: 3]

**SPEC-070-R-38** **Enough voices.** The feeder MUST count, per source, the largest number of voices sounding or releasing at once in the plan, and provide them (plus 32 for live input and audition) before the block that needs them. During score playback no sounding note is stolen. The limit is 512 voices per source and 4 096 in all `[confirm]`. Beyond it a new note takes a voice that is already releasing, the quietest first; if there is none, the new note is not played and is counted. [FS]

**SPEC-070-R-39** **Voice life.** A voice MUST: start on its frame; follow its loudness and pitch events as straight ramps (in dB and in cents); be released at its note-off (percussion of R-44 plays its own length instead); end when its level is below −90 dBFS after its release has begun or, for tones that fall by themselves, after the attack. A voice that begins or swells from silence is not ended. Its result MUST depend only on its attack ID, events and the sample rate, never on which voice slot it uses or what else plays. [FS]

**SPEC-070-R-40** **Pitch.** Frequency MUST be 440 Hz × 2^((key + offset − 69) / 12). The reference pitch is a setting from 415 to 466 Hz, default 440 `[confirm]` SPEC-061 (tuning). [FS: 440 Hz]

### 5.7 The built-in tone generator
**SPEC-070-R-41** **Purpose.** Jubelle MUST contain a tone generator that needs no samples, files or third-party sound: the first sound source, the test source of every engine test, and the fallback of R-37 item 4 `[owner]` Q-70-02. It MUST be written from this specification and general signal-processing knowledge only. [FS]

**SPEC-070-R-42** **Pitched tones.** A voice MUST be the sum of up to 8 sine partials at whole multiples of the pitch, leaving out every partial above 0.45 × the sample rate, times an attack–decay–sustain–release envelope, times the loudness gain. The weights are normalised so that R-34 holds for the sustained tone. `[confirm]` by listening:

| Family | Partial weights 1–8 | Attack / decay / sustain / release |
|---|---|---|
| Woodwind | 1, .35, .40, .12, .10, .05, .03, .02 | 25 ms / 60 ms / −2 dB / 60 ms |
| Brass, saxophones | 1, .80, .60, .45, .30, .20, .12, .08 | 20 ms / 80 ms / −2 dB / 60 ms |
| Strings, voices, other | 1, .55, .40, .28, .20, .14, .10, .07 | 45 ms / 80 ms / −1 dB / 90 ms |
| Keyboards, plucked, pitched percussion | 1, .50, .25, .15, .08, .05, .03, .02 | 3 ms / falls 12 dB per second / none / 90 ms |

The family is SPEC-001-R-015's; saxophones are recognised by instrument type. For the falling tones, R-34 applies to the first 250 ms. *(0.2)* The attack rises linearly in gain. Decay and release fall linearly in dB; the release time is the time for 60 dB, and the fall goes on at that rate to R-39's end. [FS]

**SPEC-070-R-43** **Starting phase.** The partials' starting phase MUST be derived from the attack ID with SplitMix64 (SPEC-002-R-121), so that several players in unison do not add up as one louder wave, while every render stays the same. [FS]

**SPEC-070-R-44** **Percussion.** An unpitched attack MUST sound as a short tone, a short noise, or both, chosen by the playback key of the kit definition: bass drums (35, 36): a tone falling from 120 to 50 Hz, 180 ms; toms (41, 43, 45, 47, 48, 50): tones of 80 to 200 Hz, rising with the key, 250 ms; snare (38, 40) and side stick (37): 190 Hz with noise, 150 ms; hi-hats (42, 44: 50 ms; 46: 350 ms), cymbals (49, 51 to 53, 55, 57, 59: 900 ms): noise above 5 kHz; every other key: a click of 60 ms at 800 Hz. Noise comes from SplitMix64 seeded by the attack ID. Note length does not matter. At loudness 0 mB the loudest 50 ms have about −20 dBFS RMS `[confirm]` by listening. [FS]

**SPEC-070-R-45** **Cheap.** It MUST meet P-07, so that engine tests with full scores measure the engine and not the tones. [FS]

### 5.8 Limiter
**SPEC-070-R-46** **Never above −1 dBFS.** The last step of the main mix MUST be a look-ahead limiter that keeps every output sample at or below −1.0 dBFS (sample peak; whether true peak is required is SPEC-073's `[confirm]`). Input that is not a finite number is replaced by silence and counted. After the gain, a sample still above the ceiling through rounding is set to it. [FS]

**SPEC-070-R-47** **How.** From general signal-processing practice: both sides delayed by a look-ahead of 5 ms (rounded up to whole frames); for each frame the gain needed so that the louder side stays within the ceiling; the smallest such gain over the look-ahead; a smooth fall to it that is complete when the peak arrives; a recovery over about 100 ms `[confirm]`; the same gain for both sides. Wherever no needed gain below 1 has occurred within the look-ahead and recovery, the gain MUST be **exactly 1**, so quiet music passes unchanged, bit for bit (FIL-044; SPEC-901-R-64 item 4). [FS]

**SPEC-070-R-48** **Shown.** The engine MUST report how much the limiter reduces, so that a mix that is too loud can be seen. [M10]

### 5.9 Latency
**SPEC-070-R-49** **Alignment.** The builder MUST add up node latencies along every path and delay the faster inputs of each node, so that all sources reach the main mix aligned (SPEC-064-R-48). Delay memory is allocated by the builder; the limit is 1 s per path, and a source beyond it is reported. A change of a latency makes a new graph block. The plan is never shifted for latency (ED-07). [M10; in the slice every source has latency 0]

**SPEC-070-R-50** **Known total.** The engine MUST report its own latency in frames: alignment, limiter look-ahead. Export removes it (R-60); the cursor allows for it (R-33). [FS]

### 5.10 Audio devices
**SPEC-070-R-51** **Our own interface.** The engine MUST reach devices only through Jubelle's `AudioDevice` interface (ARCH-R-64). No type of a third-party library may appear outside its one adapter. The interface MUST offer: list devices (stable ID, name, default, channel counts, rates); open with a request; start, stop, close; and notifications of loss, of a new default device and of a format change, delivered as F callbacks. [FS]

**SPEC-070-R-52** **What was granted.** Opening MUST return what the system really gave: sample rate, period in frames and whether it can vary, channels, output latency, mode (shared, exclusive), as SPEC-900-R-08a requires. The request is 48 kHz or the device's own rate, 256 frames, stereo. The engine MUST run at the granted rate and accept any frame count in a callback, including varying ones. [FS]

**SPEC-070-R-53** **Back-ends.** Windows: WASAPI shared mode first, exclusive mode later in M10. macOS: Core Audio. ASIO only after DN-05. Which **library** serves the first two is a dependency decision `[owner]` Q-70-01 (D-14); whichever is chosen, it MUST pass the real-time trap inside the callback, start no device by itself, and be registered with its pinned version and licence file before use. On both systems the callback runs on the thread and at the priority the system's audio interface provides (SPEC-002-R-11); on macOS, further real-time threads, if ever added, join the device's workgroup `[confirm]`. [FS: one back-end per platform]

**SPEC-070-R-54** **Under-runs and latency.** Each back-end MUST state whether it can report under-runs and output latency. Where it cannot, the engine's own deadline count is used and the result says so (SPEC-900-R-42; SPEC-900 C-08). [FS: deadline count]

**SPEC-070-R-55** **Losing the device.** When the device disappears, or its format changes, the transport MUST go to `lost`, keep its position, and tell the user in plain words. It MUST NOT start sounding on another device by itself. When the user has chosen "system default" and playback was stopped, the new default is used at the next play. [M10; slice: stop with a message]

**SPEC-070-R-56** **Test devices.** Two devices MUST exist besides the real ones:
1. the **fake device** (SPEC-901-R-20; test builds only): calls the engine from the test at any sample rate with any sequence of frame counts, records the output, and can act out under-runs, a lost device, a format change and a refused opening;
2. the **null device** (also in `jubelle-cli`): runs at real pace, plays nothing, for measurements on machines without sound.

[FS]

### 5.11 Offline rendering
**SPEC-070-R-57** **The same code.** Offline rendering MUST run the engine of this specification on W with the same blocks, graph, quantum, limiter and floating-point environment (SPEC-002-R-59, R-61). There MUST be no processing step that only live playback or only export has. [FS]

**SPEC-070-R-58** **Live equals offline.** For the same snapshot, scope, start, sample rate and built-in sounds, started from `stopped` (R-66), without edits, control changes, feed misses or loss of the device during playback, the frames given to the `AudioDevice` interface (32-bit float, stereo, before any conversion by an adapter) MUST equal the offline render exactly, apart from the constant engine latency that R-60 cuts from a render, for every pattern of callback sizes. [FS]

**SPEC-070-R-59** **Repeatable.** Renders with built-in sounds MUST be D2: identical on repeat on one platform and architecture; between platforms within −90 dBFS peak difference (SPEC-901-R-73). [FS]

**SPEC-070-R-60** **Range and time.** A render MUST cover from its render origin to the end of the last tail (R-32 item 4). The engine's latency MUST be cut from the front and as many frames rendered on at the end, so that nothing of the tail is lost, so that an attack lies at its scheduled frame, counted from the render origin, ± 0 frames (SPEC-901-R-64 item 6). The result states how many frames lie before the start position. [FS]

**SPEC-070-R-61** **As fast as possible, and cancellable.** Offline rendering MUST NOT wait for a clock, MUST check for cancellation at least every 100 ms of work, MUST NOT block editing, and MUST leave no partial file under the final name. It uses its own engine instance; live playback goes on beside it. Rendering several engines at once is allowed when the result stays the same. [FS]

**SPEC-070-R-62** **Minimal WAV file.** Until SPEC-073 is implemented, `jubelle-cli` MUST write stereo RIFF/WAVE files with 24-bit integer samples, 48 kHz by default (44.1 and 96 kHz by option), little-endian, with a correct header, by a writer of our own from the public format description. Conversion: multiply by 2²³, round to nearest (halves to even), limit to the 24-bit range; no dither. Files that would pass 4 GB are refused with a message. No name, path or user data is written into the file. This is a test default, not the answer to OD-02. [FS]

### 5.12 Diagnostics and later work
**SPEC-070-R-63** **Counters.** The engine MUST count, without ever blocking: callbacks and late callbacks, system under-runs, feed misses, dropped notes, non-finite samples, dropped messages, largest and average callback time relative to its period. They go to diagnostics and logs through SPEC-002-R-62 and R-109. Benchmark mode MAY add SPEC-900-R-42's phase probe. [FS: counters]

**SPEC-070-R-64** **Cached audio** (PLY-137) MAY later replace a source for a region under SPEC-002-R-62's rule, with SPEC-064-R-96's keys. It then acts as a source (R-36), so the graph does not change. [M10]

**SPEC-070-R-65** **One callback thread.** This version processes the graph on the callback thread alone. If PB-081 cannot be met with SPEC-071's sampler, parallel processing is proposed as a revision, with the summing order of R-07 kept. [M10]

---

## 6. Invariants
- **SPEC-070-INV-01** The callback performs none of the actions forbidden by SPEC-002-R-51.
- **SPEC-070-INV-02** Rendered frames are a function of (plan, graph blocks, render origin, sample rate, commands and block swaps with the quantum at which they took effect), never of callback sizes, thread or time of day.
- **SPEC-070-INV-03** Every graph the callback processes is acyclic, and revisions never go backwards (= SPEC-077-INV-02).
- **SPEC-070-INV-04** Every sounding voice has a known end or is releasing.
- **SPEC-070-INV-05** No output sample is above −1.0 dBFS or not finite.
- **SPEC-070-INV-06** `stopped` means no voice sounds and no event block is in use by RT (the current graph block stays while the device is open).
- **SPEC-070-INV-07** The engine never changes the score, its history or its unsaved-changes state.

## 7. Operations and behaviours (summary, including errors)
| Operation | Behaviour | Errors and their handling |
|---|---|---|
| Play | prepare first window and graph, open or reuse the device, start | no device: "Jubelle can't find an audio output"; score stays usable, export works |
| Open refused (device in use) | try the device's own rate and shared mode once | plain message naming the device |
| Stop | R-32 | none; repeat is harmless |
| Edit while playing | R-25 to R-27 | feed miss counted; playback goes on |
| Routing change | R-11 to R-13 | loop: refused earlier (SPEC-077); found here: old graph stays, internal error reported |
| Source fails in prepare | that channel is silent, others play | listed in diagnostics with the reason |
| Offline render | R-57 to R-62 | disk full, no permission: message, no partial file |
| Device lost | R-55 | message; position kept |

## 8. Performance and quality targets
Conditions of SPEC-900 (R-08a). `[confirm]` with SPEC-900. The final budgets with the sampler are PB-070 to PB-083 and PB-096.

| ID | Quantity | Condition | Target |
|---|---|---|---|
| SPEC-070-P-01 | Callback time ÷ period | ORCH-40×300, tone generator, 256 frames | p99.9 ≤ 25 %, maximum ≤ 50 % |
| SPEC-070-P-02 | Play accepted by RT → first non-silent frame handed to the device, blocks ready | note at the start | ≤ 1 callback period + 64 frames + the engine latency of R-50 |
| SPEC-070-P-03 | Drop-outs in 5 min of playback with 1 edit per second; RT-trap violations | ORCH-40×300 | 0; 0 |
| SPEC-070-P-04 | Building the event blocks for the next 2 s | ORCH-40×300 | p95 ≤ 10 ms |
| SPEC-070-P-05 | Building a graph block | MIX-L (SPEC-077 §8) | p95 ≤ 10 ms |
| SPEC-070-P-06 | Offline render speed, tone generator | BB-18×200 / ORCH-40×300 | ≥ 30× / ≥ 10× real time |
| SPEC-070-P-07 | One pitched tone-generator voice | 48 kHz, RM-W0 | ≤ 0.1 % of one core |
| SPEC-070-P-08 | Engine memory without sample data | ORCH-40×300 | ≤ 64 MB |

## 9. Test obligations
Tests use the fake device unless stated, on both platforms. T-01 to T-20 need no sound card.

| ID | Case | Expected result | Covers |
|---|---|---|---|
| T-01 | Every engine test in the RT-trap build; deliberate allocation, lock and file access in the callback | 0 violations; each deliberate one is caught | R-01, INV-01 |
| T-02 | One score rendered with callbacks of 1, 63, 64, 65, 256, 441, 480, 4 096 and random frames, and offline | identical samples | R-05, R-57, R-58, INV-02 |
| T-03 | Click score with attacks at uneven sample offsets, at 44.1, 48 and 96 kHz | each attack at SPEC-060-R-18's frame exactly | R-06, R-30, R-60 |
| T-04 | Graph builder on random routings against SPEC-077's reference check | same verdicts; order respects every edge; a loop is never published | R-08 to R-11, INV-03 |
| T-05 | Delayed older graph block offered after a newer one | refused | R-12 |
| T-06 | A → B replaced by B → A during sound; connection added and removed (SPEC-077 T-26 conditions) | one topology in every quantum; no click by R-28; playback goes on | R-13 |
| T-07 | Fader, pan, mute and solo at known values with a constant tone | measured gains within 0.01 dB; centre −3.01 dB each side; ramps 10 ms | R-16 to R-20 |
| T-08 | 10 000 random edits during playback | no stuck voice, no feed miss, correct notes afterwards; blocks and state freed | R-03, R-22 to R-27, INV-04 |
| T-09 | Edits that move, lengthen, shorten, delete and re-pitch the note that is sounding | as R-27 items 1 to 3 | R-27 |
| T-10 | Late feeder | feed miss counted; no crash; sound recovers at the next window | R-23, R-63 |
| T-11 | Play, stop, play at random times; range; end of music | states and positions right; silence reached; all notes released within 2 periods | R-29 to R-33, INV-06 |
| T-12 | Loop and locate across held notes | exact wrap frame; no gap; no stuck note | R-32 |
| T-13 | Start on a grace note before the first beat | grace note heard whole; main note at its frame | R-31 |
| T-14 | Tone generator: each family, keys 21 to 108; loudness row | pitch within 0.1 cent; RMS at mf −20 ± 0.5 dBFS; levels follow the plan within 0.1 dB; no partial above 0.45 × rate | R-34, R-39 to R-43 |
| T-15 | Each percussion key 27 to 87 | sound, length and repeatability as R-44 | R-44 |
| T-16 | Eight players in unison | level at most 14 dB above one player (eight equal waves would give 18 dB); the same on every render | R-43 |
| T-17 | 600 notes at once in one source; more in all | limits as R-38; released voices reused first; count reported | R-38 |
| T-18 | Limiter: full-scale bursts, tones, silence, quiet music, NaN input | never above −1.0 dBFS; quiet music equal to a render without limiter, delayed; no step in gain | R-46, R-47, INV-05 |
| T-19 | Fake device: refused opening, lost during play, new rate, varying frame counts | R-51, R-52, R-55; position kept; message | R-51 to R-56 |
| T-20 | WAV file read back by an independent reader; silence, full scale, one frame, near 4 GB; cancelled render; disk full | header, samples and frame count right; no partial file | R-60 to R-62 |
| T-21 | Repeat renders; Windows against macOS | equal on one platform; within −90 dBFS between them | R-59 |
| T-22 | Real device on each platform, null device: 1 hour | 0 drop-outs, 0 trap violations, granted settings recorded | R-52 to R-54, P-03 |
| T-23 | Build check: library types only in the adapter; `audio` without `model` or `perform` | passes | R-02, R-51 |
| T-24 | Two test sources with latencies 0 and 512 frames | aligned at the main mix to the frame | R-49, R-50 |
| T-25 | *(0.2)* On one engine: play a loud score, stop in the middle of limiting, play it again at once, then a third time after changing a fader while stopped; an offline render of each | second and third playback equal their renders sample for sample | R-07, R-58, R-66 |
| T-26 | *(0.2)* During a held note: a bar inserted before the head; the tempo changed at the flow start, and in the bar being played; the bar being played deleted | the held note goes on where it still exists; music continues at the same written place; no frame lost or repeated; later attacks at the new plan's distances | R-27, R-67 |
| T-27 | *(0.2)* Start positions that do not fall on a whole frame, at 44.1, 48 and 384 kHz | every attack at frame F(t) | R-30 |
| T-28 | *(0.2)* Two graph blocks for one revision, in and out of order; then a block of an older revision with a higher build number | the newer build is taken; the others are refused | R-12 |

## 10. Open questions

### 10.1 For the owner `[owner]`
- **Q-70-01 The component that talks to the sound card** (D-14). Jubelle needs a small library to reach the sound systems of Windows and macOS. *Recommended:* **miniaudio**, whose licence in our register is public domain or MIT No Attribution: free, no fee, no duty to publish our code. The alternatives are RtAudio and PortAudio (also permissive), or writing it ourselves (more work and more risk). It would sit behind our own interface, so it can be exchanged later. Only live playback needs it; making audio files does not.
- **Q-70-02 The simple built-in tones.** Keep them in the finished product as a fallback, so Jubelle can always make a sound when a sound set is missing? *Recommended: yes*, clearly labelled as simple tones. They cost almost no space and no licence.

### 10.2 To confirm `[confirm]`
- **C-70-01** The chosen library: shared and exclusive WASAPI, granted period, under-run and latency reports, behaviour in the trap build, pinned licence file (R-53, R-54).
- **C-70-02** ARCH §4.1: where the block builder lives (R-02).
- **C-70-03** SPEC-071: gains, ensemble trim, voice limits (R-34, R-35, R-38).
- **C-70-04** SPEC-073: sample or true peak; SPEC-900 rows; SPEC-901 G7 for float output before conversion.
- **C-70-05** SPEC-076: reverb tails at stop (R-32). SPEC-098: pan law, solo and mute of sends.
- **C-70-06** SPEC-077 at its next revision: record the answers to Q-77-03, Q-77-04 and Q-77-05 (R-08, R-09, R-13). SPEC-001: Q-34 and Q-37 (R-09, R-10, R-17). SPEC-002: C-06, C-19 (R-01, R-03, R-27, R-28).

### 10.3 Uncertainties stated plainly
Whether Windows shared mode offers short periods on the owner's machine is unknown until measured. The tone generator's weights and envelopes have not been listened to.

## 11. Change log
| Version | Date | Author | Change |
|---|---|---|---|
| 0.1 | 31 Dec 2026 | Session A-PLAY-001 (fresh specification agent, ENV-A) | First draft |
| 0.2 | 31 Dec 2026 | Review R-PLAY-001 (fresh agent, not the author) | Findings of `reviews/SPEC-060-070-review-R-PLAY-001.md` applied: clean start (B2: new R-66, R-58); time map after an edit (M11: new R-67, R-27); graph stamps (M12: R-12); one frame grid (M13: R-30); input buses, musical context and fixed exchange blocks for plug-ins (M14: R-24, R-36, R-37); block record types (M15: R-02); order of voices (M17: R-07); Minor findings (R-04, R-31, R-32, R-35, R-39, R-42, R-44, R-46, R-47, R-60, INV-02, INV-06, P-02, T-14, T-16). New tests T-25 to T-28. Status set to Reviewed (agent) |
