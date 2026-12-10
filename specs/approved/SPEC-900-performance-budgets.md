# SPEC-900: Performance budgets and benchmark protocol

| Field | Value |
|---|---|
| ID | SPEC-900 |
| Title | Performance budgets and benchmark protocol: reference machines, reference documents and their generator parameters, measurement methods, statistics, budgets for every user-visible operation, regression detection in CI, and the recording of results |
| Status | **Reviewed (agent)** (not yet approved by the owner) |
| Version | 0.6 |
| Date | 4 Dec 2026 (0.1); 5 Dec 2026 (0.2, 0.3); 6 Dec 2026 (0.4); 9 Dec 2026 (0.5, combined re-review R16); 10 Dec 2026 (0.6, combined engraving consistency pass R24) |
| Authoring session | `sessions/2026-12-01-A-SPEC-900-performance-budgets.prompt.md` (prompt of 1 Dec, first used 4 Dec, with the coordinator's launch note of 4 Dec), fresh specification agent, environment ENV-A |
| Reviewers | R8 (`sessions/2026-12-04-R8-review-SPEC-900.prompt.md`), fresh agent; review in `reviews/SPEC-900-review-R8.md`. Its Blocker and 11 Major findings are applied in 0.2; Minor findings partly open (§12) |
| Inventory items covered | **Primary (this spec defines the measurable targets and how they are measured):** APP-031 (responsiveness; faster loading, saving, editing, engraving, scrolling, playback), APP-032 (large orchestral and big-band scores, many systems and pages), APP-033 (repeatable, equivalent benchmarks), APP-051 (start-up targets, cold and warm), APP-110 (the owner's baseline timings, as comparison inputs), APP-146 (fast after start-up), APP-147 (what is profiled), APP-148 (performance test scores), APP-151 (editing ahead of background work; no accuracy traded for speed), APP-152 (only affected systems recomputed: measured as locality), APP-153 (open, save, part switching, undo/redo, frame times, memory and leaks, playback start, re-preparation, CPU, plug-in loading, drop-outs), BUG-032 (edit cost on a 39-staff score), FIL-018 (the performance side of the corpus), CND-009 (condensing cost), ENG-109 (joint-layout cost). **Budgets only (the behaviour is specified elsewhere):** APP-149 (start-up preparation), APP-150 (adaptive profiles: which profile budgets apply to), APP-008 (scroll and zoom), APP-013 (several documents), APP-114 (diagnostic counters as a measurement source), NOT-002 and NOT-003 (note entry and note editing latency), NOT-057 (undo and redo), FIL-005 and FIL-006 (MusicXML import and export), FIL-008 (MIDI export), FIL-009 and ENG-015 (PDF export), ENG-038 (printing), FIL-001, FIL-010 and FIL-036 (audio export), FIL-015 (autosave), FIL-016 (recovery), FIL-024 (the cost of crash-safe saving), PLY-008 and PLY-145 (plug-in playback), PLY-009 (MIDI input latency), PLY-019 and PLY-112 (video export time), PLY-061 and PLY-077 (stem export time), PLY-137 (hybrid audio), ENG-013 (part switching). |
| Companion documents | `architecture/ARCHITECTURE.md` (ARCH-001 v0.3, §8.7, §9.2), `architecture/BENCHMARKS-AND-TESTING.md` (BENCH-T v0.3), `ROADMAP.md` (v0.3; SPEC-900 is needed by M01 and finalised at M21), SPEC-901 (test strategy, corpus and golden formats; v0.1 Draft under review R7: tier names and time budgets `[confirm]`, R-75a, R-106a) |

This specification **refines** ARCH-001 §8.7 and §9.2 and BENCH-T §1–§3.7. Where it is stricter or more exact, it says so; where it found a conflict between documents, it proposes a resolution and marks it `[confirm]` (§10). It does not weaken any budget in ARCH-001 (ARCH-R-44; BT-R-07).

---

## 0. Summary for the owner (plain language)

You asked for Jubelle Next to be faster than the current Jubelle, and for every speed claim to be fair (the same music, the same job, the same computer). This document turns that into numbers and rules:

1. **Which computers count.** Your own Windows PC is the main yardstick. A recent Apple-silicon Mac is the second. We need you to tell us what your PC is (question Q-01). Until then we use a stated stand-in.
2. **Which music we time.** A program we write generates test scores from a fixed recipe, so the same score can be rebuilt identically at any time: a very busy 40-staff orchestral score of 300 bars (the one the architecture's speed limits were set on), a more typical 40-staff, 300-bar orchestral score, your 39-staff 285-bar size, an 18-piece big band chart of 200 and 300 bars, a very long 1,000-page score, a 100-staff stress score, and a few small ones. Your own scores are added on your machine only and never leave it.
3. **How fast each thing must be.** For example: a typed note appears within 16 thousandths of a second on the big band chart (25 on the orchestral score) in 95 out of 100 keystrokes; the orchestral score opens with its first page showing in under 0.8 s; saving never freezes the window; Play starts sound within 0.15 s; and **no clicks or drop-outs** while playing a full orchestra and editing at the same time.
4. **How we measure.** Each measurement is repeated many times; we report the typical value and the slow cases (the "95th percentile"), never just the best run. Measurements that were disturbed are thrown away and repeated, and the throw-away is recorded.
5. **How we catch slow-downs.** Every change to the program is checked automatically. A change that makes a measured job more than 5% slower is stopped before it is merged, unless a recorded decision allows it. Every night the full set runs on a real machine against the budgets. Slow-downs that creep in 1% at a time are caught too, by comparing with the last milestone.
6. **What you decide.** Your PC's details, whether a Mac is available, whether to buy or set up a dedicated test machine, and a few targets that are a matter of taste (start-up time, video export speed). They are listed in §11.

---

## 1. Scope and non-goals

### 1.1 Scope
- The **reference machines** and the conditions under which measurements count (§5.1, §5.2).
- The **reference documents** used for performance, with the exact parameters of the deterministic generator that builds them, and their relation to SPEC-001's RD-1 to RD-4 and BENCH-T's corpus names (§5.3, Appendix A).
- **Measurement methods**: start and end points of every timed interval, warm and cold states, how input latency, frame times, sound start, drop-outs and memory are measured (§5.4).
- **Statistics**: repetitions, percentiles, confidence intervals, validity of runs (§5.5).
- **Budgets** for every user-visible operation named in BR §8, FB §M and §R, and the inventory items above: note entry, editing, incremental and full layout, undo and redo, scrolling and zooming, opening, saving, autosave and the journal, recovery, import and export (PDF, MIDI, MusicXML, audio, stems, video, print), playback start and re-preparation, audio drop-outs and audio CPU, MIDI input, memory (per bar and staff, per event, totals, leaks, long sessions), start-up, large transactions, and scaling with score size (§5.6).
- **Budget decomposition** across layers, so that each specification knows its share of an end-to-end budget (§5.7).
- The consolidated **benchmark catalogue** (§5.8), extending BENCH-T §1.3.
- **Regression detection** in CI: tiers, thresholds, noise handling, baselines, confirmation runs (§5.9).
- **Recording and reporting** of results, and the budget register (§5.10).
- Refinements to the **comparison protocol** with current Jubelle (§5.11), and how budgets may change (§5.12).

### 1.2 Non-goals (and where they go)
| Not here | Where |
|---|---|
| Correctness tests, golden formats, property tests, fuzzing, fault injection, the general corpus rules and manifest format | SPEC-901 (test strategy, corpus and golden formats) and BENCH-T §2–§3 |
| The runtime's own micro-targets (snapshot publication, scheduling, cancellation, logging) | SPEC-002 §8; cited here, not restated |
| Model-only, file-only, history-only and command-only targets | SPEC-001 §10.2, SPEC-010 §8, SPEC-020 §10, SPEC-021 §22; cited and placed in the decomposition (§5.7); every target is listed with its treatment in Appendix C (0.2) |
| How layout, rendering, playback and audio achieve their budgets | SPEC-03x, SPEC-05x, SPEC-06x, SPEC-07x |
| Musical quality of playback (swing feel, onset accuracy) | SPEC-061 and others; those are accuracy targets, not speed targets |
| Engraving quality | SPEC-03x; this spec only requires that speed is never bought with quality (BENCH-T E7; APP-151) |
| Licensing of measurement tools | `DEPENDENCIES.md`; every tool this spec names as a candidate is `[confirm]` there |

### 1.3 Inventory coverage by section
| Section | Inventory items |
|---|---|
| §5.1 Reference machines | APP-033, APP-110 |
| §5.3 Reference documents | APP-032, APP-148, FIL-018 |
| §5.4, §5.5 Methods and statistics | APP-033, APP-147, APP-153 |
| §5.6.1 Interaction | APP-031, APP-008, APP-151, APP-152, BUG-032, NOT-002, NOT-003, NOT-057 |
| §5.6.2 Layout | APP-031, APP-152, CND-009, ENG-109, ENG-013 |
| §5.6.3 Files | APP-031, FIL-005, FIL-015, FIL-016, FIL-024 |
| §5.6.4 Playback and audio | APP-153, PLY-008, PLY-009, PLY-137, PLY-145 |
| §5.6.5 Exports | FIL-001, FIL-006, FIL-008, FIL-009, FIL-010, FIL-036, ENG-015, ENG-038, PLY-019, PLY-061, PLY-077, PLY-112 |
| §5.6.6 Memory | APP-032, APP-153 |
| §5.6.7 Start-up and documents | APP-051, APP-146, APP-149, APP-013 |
| §5.6.8 Large edits and stress | APP-032, APP-151 |
| §5.6.9 Profiles | APP-150 |
| §5.9 Regression detection | APP-033, BUG-032 (never again), COM-045 (tests never weakened) |
| §5.11 Comparisons | APP-033, APP-110 |

---

## 2. Inputs used

**Owner (verbatim, `inputs/user/`):**
- `2026-12-01 Jubelle Next - Begin the Independent Development Process.md` (BR): §4 (performance), §7 (testable milestones), §8 (benchmarks: opening, saving, note entry, editing, undo and redo, engraving and layout, rendering, playback start-up, memory, large orchestral, large big band, many systems and pages; "do not claim performance improvements using comparisons that are not equivalent"; regression suite and corpus).
- `2026-11-14 Requirements (authoritative).md` (REQ), "Performance, stability, and reliability": faster loading, saving, editing, engraving, scrolling and playback; large complex scores; fewer recalculations; memory and background processing; no freezes.
- `2026-12-01 Owner messages (verbatim).md` (OM): ultimate goal and autonomy rules (no financial decisions without approval: relevant to test machines and CI minutes).

**Screened (`inputs/screened/`):**
- `feature-brief.md` (FB): §M (owner timings; performance initiative; priorities; adaptive profiles; hybrid audio; "no loss of accuracy, stability or compatibility for benchmark gains"), §R (performance plan: frame times, peak memory and leaks, time to first sound, preparation after an edit, CPU, plug-in loading, drop-outs under load), §J (repeated exports identical; limiter), §AA (joint layout ≤ ~10% on 39 staves), §AE (one note on a 39-staff score in < 100 ms; legacy ~73 ms), §AL (large scores and long sessions), §U (tests never weakened), §V (CI budget).
- `condensing-requirements.md` (CR): goal 6 (≤ 2 ms per edit; ≤ 10% on a 39-staff full layout).
- `big-band-harmony-requirements.md` (BBH): the big band instrumentation and test material.

**Registers and specifications:** `DECISIONS.md` (D-004, D-005, D-009; DN-05, DN-13, DN-16, DN-20); `FEATURE_INVENTORY.md` (Draft 1); `ROADMAP.md` v0.3 (M01, M21; §8 items 9 and 13); `architecture/ARCHITECTURE.md` v0.3 (§5.3, §5.6, §5.9, §6, §8.7, §9.2; ARCH-R-17, -24, -25, -30, -34, -35, -44, -58, -64); `architecture/BENCHMARKS-AND-TESTING.md` v0.3 (BT-R-01 to BT-R-07; §1.3, §2.3, §3.7); SPEC-001 v0.2 (Reviewed (agent)), SPEC-010 v0.3 (Reviewed (agent)), SPEC-020 v0.3 (Reviewed (agent)); SPEC-002 v0.1 (**Draft**, under review R6 while this was written) and SPEC-021 v0.2 (**Draft**, under review R5): dependencies on these two are marked `[confirm]` *(0.2, R8 m3: both are now Reviewed (agent), SPEC-002 v0.2 and SPEC-021 v0.3; `[confirm]` marks on them remain only where the item is still open there)*; SPEC-901 v0.1 (Draft, review R7); `reviews/SPEC-010-review-R3.md` (finding 12); `reviews/SPEC-001-review-R1.md` (finding m11), `reviews/SPEC-021-review-R5.md` (finding m20).

**Public literature (cited by title; facts restated in our own words):**
- R. B. Miller, "Response time in man-computer conversational transactions" (AFIPS Fall Joint Computer Conference, 1968), and S. K. Card, T. P. Moran, A. Newell, *The Psychology of Human-Computer Interaction* (1983): the classic thresholds of about 0.1 s for a response to feel immediate and about 1 s for the flow of thought to stay uninterrupted. Used to sanity-check the open and layout budgets, not to derive them.
- D. Wessel and M. Wright, "Problems and prospects for intimate musical control of computers" (*Computer Music Journal* 26(3), 2002): musicians notice latency from a gesture to sound of around 10 ms, with low variation more important than the mean. Used for the MIDI-monitoring budget.
- T. Mytkowicz, A. Diwan, M. Hauswirth, P. F. Sweeney, "Producing wrong data without doing anything obviously wrong!" (ASPLOS 2009): the measurement set-up (environment size, link order) can bias results by more than the effect being measured. Used for the validity and A/A rules.
- A. Georges, D. Buytaert, L. Eeckhout, "Statistically rigorous Java performance evaluation" (OOPSLA 2007), and T. Kalibera, R. Jones, "Rigorous benchmarking in reasonable time" (ISMM 2013): repeated runs at several levels (process, iteration), confidence intervals rather than single numbers, and how many repetitions each level needs. Used for §5.5.
- B. Efron, R. J. Tibshirani, *An Introduction to the Bootstrap* (1993): the percentile bootstrap. Used for confidence intervals.
- R. J. Hyndman, Y. Fan, "Sample quantiles in statistical packages" (*The American Statistician*, 1996): the different percentile definitions. Used to fix one.
- D. S. Matteson, N. A. James, "A nonparametric approach for multiple change point analysis of multivariate data" (*JASA*, 2014), and D. Daly et al., "The use of change point detection to identify software performance regressions in a continuous integration system" (ICPE 2020): change-point detection over a series of nightly results. Used for creeping regressions (§5.9.4).
- G. L. Steele, D. Lea, C. H. Flood, "Fast splittable pseudorandom number generators" (OOPSLA 2014): SplitMix64, already chosen by SPEC-002-R-121 for seeded randomness. Used by the generator.
- Ross Bencina, "Real-time audio programming 101: time waits for nothing" (2011): why the audio callback must never wait; used for the audio CPU and drop-out rules (as in ARCH-R-34).
- Elaine Gould, *Behind Bars* (2011): typical instrumentation and page formats of orchestral scores and parts; used only for realistic generator parameters.

**Black-box observations (labelled where used):** the owner's timings of current Jubelle in FB §M and §AE (comparison context only; never a speed-up claim; ARCH §9.2 note).

**Not used:** no source code, internal documentation or benchmark suite of any notation program. The generator, the measurement design and the budgets are designed here from the requirements and the literature above.

---

## 3. Design principles (the reasoning behind this protocol)

**P1. Budgets are for what the user perceives; layer targets are shares of them.** The owner experiences "I pressed a key and the note appeared", not "the model committed in 0.2 ms". So every budget in §5.6 is end-to-end, from an input to a perceivable result, and §5.7 splits it into layer shares that the layer specifications (SPEC-001, -002, -010, -020, -021 and the future engraving, rendering and audio specs) already own or must adopt. A layer may beat its share; the end-to-end budget is what gates a milestone.

**P2. One name, one document.** Several documents in this repository describe "the orchestral reference score" with different sizes (§10, items X-01 to X-03). A benchmark result is meaningless if two people mean different music by the same name. So every reference document is defined here by a generator version, a seed and a parameter table, and its exact counts are frozen in the corpus manifest (BT-R-03) on first generation.

**P3. Measure the distribution, not the best case.** Responsiveness problems are felt in the slow cases: one note in twenty that hangs is what a composer notices. So interaction budgets are on the 95th and 99th percentiles of many samples, scenario budgets on the median *and* on a high percentile, and nothing is ever reported as the fastest run.

**P4. Two kinds of gate, for two kinds of question.** "Did this change make the program slower?" needs a precise, low-noise relative measure on every change; "Is the program fast enough for the owner?" needs absolute wall-clock times on real machines. Instruction and allocation counts in the deterministic single-threaded engine mode (ARCH-R-64) answer the first with noise far below 1%; nightly wall-clock runs on a reference machine answer the second. Neither replaces the other (BENCH-T §3.7 already distinguishes them; this spec makes the rules exact).

**P5. Noise is measured, not assumed.** Every night the same build is measured against itself (an A/A run). If the machine cannot tell a build from itself within the tolerance, that night's relative results are declared inconclusive instead of producing false alarms or, worse, hiding real regressions (Mytkowicz et al.).

**P6. Faster by doing less is not faster.** Every benchmark run records a digest of its output (display-list dump, file bytes, audio samples, page count). A speed change that comes with an unapproved output change is invalid (BENCH-T E7; FB §M "no loss of accuracy"; APP-151).

**P7. Locality is a budget in its own right.** The owner's complaint about the current program (BUG-032) is that edits get slower on big scores. A design that is fast on the reference scores but does work proportional to the whole score will fail on the owner's next, bigger score. So every edit budget has a companion **scaling budget**: the same edit on a score ten times larger may cost at most 20% more (§5.6.9), the rule SPEC-021-R-219 already sets for commands.

**P8. Privacy and clean room apply to measurements too.** Result records never contain titles, file names, paths or musical content (ARCH-R-42; BT-R-04), and no benchmark material comes from another notation program's distribution (BT-R-02).

---

## 4. Concepts and definitions

| Term | Definition |
|---|---|
| **Budget** | A normative limit on a measured quantity for a named operation, document and machine class, stated with its statistic (median, p95, p99, maximum). A budget at MUST level gates milestones; at SHOULD level a miss is reported and needs a recorded explanation but does not block. |
| **Target** | A layer-level limit owned by another specification (e.g. SPEC-001-R-191). Targets are shares of budgets (§5.7). |
| **Budget register** | The machine-readable list of every budget and target (§5.10.3). The single source of the numbers that tests check. |
| **Benchmark** | A scripted, repeatable procedure with an ID (`B-…`), a document, a start state, an operation, an end condition, the metrics recorded and the output digest checked. |
| **Run** | One execution of a benchmark from its start state to its end condition. A run may produce one sample (e.g. open) or many (e.g. 64 note-entry latencies). |
| **Sample** | One measured value. |
| **Run set** | All runs of one benchmark on one build, machine and configuration in one session. |
| **Reference machine** | A machine on which absolute budgets are judged: RM-W, RM-M (§5.1). |
| **Gate machine** | A CI runner or self-hosted machine used for relative gates only (§5.9). |
| **States** | **HOT:** the operation is repeated in the same process after one discarded warm-up run; the document is open and laid out. **WARM:** a new process; the OS file cache holds the file; Jubelle's persistent caches (font cache, plug-in scan cache, library index) exist. **COLD:** after a reboot (or a verified purge of the OS file cache); persistent caches exist. **FIRST:** after installation, with no persistent caches. |
| **T_in** | The OS timestamp of an input event (keyboard, mouse, MIDI), taken from the event itself. |
| **T_submit** | The moment the application hands the OS compositor (or swap chain) the first frame that shows the result. Identified by the revision tag every frame carries (§5.4.2). |
| **T_present** | The moment the OS reports that frame as presented (on screen at the next refresh). |
| **T_photon** | The moment the pixels change on the physical display (external measurement only). |
| **T_ready** *(0.2, R8 finding 3)* | The later of T_submit and the moment the GPU has completed that frame's work (a GPU timestamp or fence signalled at the end of the frame), on the monotonic clock (R-33a). Equals T_submit for frames drawn entirely on the CPU. |
| **Processing latency** | T_submit − T_in in 0.1; **T_ready − T_in from 0.2** (R-33a). What interaction budgets limit (§5.4.2 explains why). |
| **End-to-end latency** | T_photon − T_in. Reported at milestones; not budgeted directly, because it includes the display's refresh wait and panel response, which the program does not control. |
| **First sound** | The first output sample whose absolute value exceeds −60 dBFS at the audio device output after Play is pressed. |
| **Drop-out** | Any of: an under-run reported by the OS audio API; an audio callback that returned after its deadline; a buffer in which a plug-in host's block was missing (counted per plug-in, SPEC-002-R-62); or a discontinuity detected by the phase probe (§5.4.5). |
| **Footprint** | The memory a process holds that the OS cannot reclaim without paging it out: on Windows the process's private commit, on macOS its physical footprint as reported by the kernel's task information `[confirm]` (§5.4.6). |
| **Accounted memory** | The bytes that the engine itself attributes to each category (model, history, layout caches, tiles, display lists, audio blocks, sample data, runtime) through the memory governor (SPEC-002-R-133) `[confirm]` SPEC-002 Draft. |
| **Staff-bar** | One staff in one bar; the unit in which score size is counted. An **active** staff-bar holds at least one event other than the implicit bar rest (SPEC-001-R-045). |
| **Locality ratio** | The cost of an operation on a large document divided by its cost on a reference document, for the same local edit. |
| **Instruction count** | The number of machine instructions retired by the measured code path, counted by hardware performance counters or an instrumenting tool (§5.9.2). |
| **Output digest** | A hash of the benchmark's output: the canonical display-list dump of the pages produced (BENCH-T §3.3), the bytes of an exported file (minus fields required to vary), the audio samples, or the canonical model dump (SPEC-001-R-208). |
| **A/A run** | Two run sets of the same build, interleaved, used to measure the noise floor of a machine. |
| **Generator** | The deterministic program that builds the synthetic reference documents (BENCH-T §2.3), version **JG1** as specified in §5.3 and Appendix A. |

## 5. Normative requirements

Requirement numbers are `SPEC-900-R-xx`. Individual budgets are rows `PB-xxx` in the tables of §5.6; each table is made normative by the requirement that introduces it. References "ARCH" are to ARCH-001 v0.3, "BENCH-T" to BENCHMARKS-AND-TESTING v0.3.

### 5.1 Reference machines
*Covers APP-033, APP-110. Refines ARCH §9.2 and BENCH-T §1.2; answers SPEC-001 Q-18 and SPEC-002 C-16.*

**SPEC-900-R-01** Absolute budgets MUST be judged on two reference machines:

| ID | Machine | Status |
|---|---|---|
| **RM-W** | The owner's own Windows PC. Its specification (processor model, cores and threads, memory, storage type, graphics, display resolution, refresh rate and scaling, OS edition and build, audio interface and driver) MUST be recorded in the machine register (R-05) | `[owner]` Q-01 |
| **RM-M** | An Apple-silicon Mac with an M1-generation processor or later, 16 GB memory, internal SSD, built-in display at 2× scaling, macOS 13 or later (ARCH §9.2) | `[owner]` Q-01: which machine, and whether one is available |

*Reasoning:* the owner's verdict decides (FB §U), so the machine the owner works on is the one that matters; a Mac is needed because both platforms are built and tested at every milestone (ROADMAP §1 principle 3).

**SPEC-900-R-02** Until RM-W is recorded, the stand-in profile **RM-W0** MUST be used for absolute budgets on Windows: an x86-64 laptop or desktop processor from 2021 or later with 4 physical cores and 8 hardware threads, base clock ≥ 2.4 GHz, 16 GB memory, an NVMe SSD, integrated graphics, Windows 11 (or Windows 10 22H2, DN-13), a 1920 × 1080 display at 60 Hz used at 100% and at 150% scaling. This matches SPEC-001 §10.2's provisional machine. When RM-W is recorded, results on RM-W0 remain in the history, labelled as such; they are never presented as RM-W results.

**SPEC-900-R-03** A **floor machine RM-F** SHOULD be used before each release to check that Jubelle Next stays usable at the minimum supported specification: x86-64, 4 hardware threads, 8 GB memory, SATA SSD, Windows 10 22H2, 1920 × 1080 at 100%. On RM-F every time budget of §5.6 SHOULD be met within **2×** its value, memory budgets within **1×** (memory does not scale with processor speed), and the audio drop-out budget MUST be met at a 512-frame buffer. Whether RM-F matters to the owner is `[owner]` Q-05.

**SPEC-900-R-04** **Gate machines** (CI runners, a self-hosted nightly machine) MUST be used only for relative gates (§5.9) and for absolute budgets *only* when the gate machine is itself registered as a reference machine. Results from gate machines MUST NOT be reported to the owner as reference results. Whether a dedicated self-hosted machine is bought or set up is a cost decision, `[owner]` Q-02 (DN-16).

**SPEC-900-R-05** Every machine that produces recorded results MUST have an entry in a **machine register** (in the implementation repository's benchmark folder; *0.3:* SPEC-901 §10 agrees that the register is this specification's, so the former `[confirm]` is closed): an ID, its role (reference, floor, gate), its hardware and OS description, its audio device and driver mode, and a **fingerprint** computed from the processor model, core count, memory size, storage model and OS build. A run whose fingerprint differs from its machine's registered fingerprint MUST be rejected as invalid (an OS update or hardware change starts a new machine version, with a new baseline, R-86).

**SPEC-900-R-06** Each registered machine MUST run the **calibration benchmark B-CAL** at the start of every run set: a fixed single-threaded integer and floating-point kernel (the JG1 generation of ORCH-40×300 in memory, single-threaded), a memory-bandwidth kernel (copying 256 MB), and a storage kernel (writing and flushing 64 files of 4 MB). B-CAL's results MUST be recorded with the run set; a B-CAL result more than 5% slower than the machine's rolling median of its last 10 calibrations marks the run set **suspect** (thermal throttling, background activity, a failing disk), and its relative comparisons MUST be repeated before they count (R-58).

**SPEC-900-R-07** Budgets MUST NOT be rescaled automatically from one machine to another. If the owner's RM-W proves much slower or faster than RM-W0 (B-CAL differs by more than 30%), the budgets stay as written until a decision record (§5.12) says otherwise `[owner]` Q-03.

### 5.2 Measurement conditions
*Covers APP-033, APP-150.*

**SPEC-900-R-08** A run counts only under these conditions, which the harness MUST check and record before and after each run set (where the OS allows):
1. on mains power, in the OS's highest-performance power mode (Windows "Best performance"; macOS low-power mode off);
2. no other user applications running; background OS services left as installed, but OS updates, indexing of the benchmark folders and antivirus scans of them paused or excluded where the owner's set-up allows, and the state recorded (BENCH-T E4);
3. the display configuration of R-02 or of the registered machine, with the application window maximised on the primary display;
4. the audio device and buffer configuration of §5.6.4 (default: 48 kHz, 256 frames, shared mode on Windows `[confirm]` ARCH §5.9 and DN-05);
5. Jubelle Next's adaptive performance profile set to **Automatic** (APP-150), unless the benchmark names another profile (§5.6.9);
6. a release build (SPEC-002-R-97 build flavours `[confirm]`) with always-on counters enabled as shipped, never a build with extra instrumentation, unless the benchmark is an instruction-count gate (§5.9.2);
7. the default workflow profile and the default workspace, with no scripts and no third-party plug-ins loaded unless the benchmark names them;
8. bundled fonts only (SPEC-002-R-128).

**SPEC-900-R-08a** *(0.2, R8 finding 8)* **Audio condition, as the OS actually grants it.** In Windows shared mode the application does not normally choose its own buffer period: the OS audio engine runs at its own period (typically about 10 ms), and smaller periods exist only where the driver supports a low-latency shared mode `[confirm]` SPEC-070. Item 4 of R-08 is therefore replaced by two named configurations, and every result record states which one was used and the period actually granted (read back from the device, never assumed):
- **AC-S (default experience):** Windows shared mode and the macOS default device at the period the OS grants (on macOS the 256-frame request is normally honoured `[confirm]`), 48 kHz. This is the condition of PB-070 to PB-078, PB-080 and PB-081.
- **AC-256 / AC-128 (low latency):** 256 (or 128) frames at 48 kHz, in Windows exclusive mode or a low-latency shared mode where the device offers it, and on macOS at that request. This is the condition of PB-079 and of PB-083's SHOULD. Where the device cannot provide it, those rows are "not measured" on that machine, never measured silently at another buffer.

**SPEC-900-R-09** During each run the harness MUST sample, at least every 250 ms, the total processor use of other processes, the processor's reported clock or thermal state where available, and free memory. A run in which other processes used more than **5%** of the machine's processor capacity on average, or the OS reported thermal throttling, or free memory fell below 1 GB, MUST be marked **invalid**, recorded with its reason, and repeated (R-57).

**SPEC-900-R-10** The **document folder** for runs MUST be on the machine's internal SSD, in a folder that is not synchronised by a cloud client. A separate benchmark B-SAVE-CLOUD MAY measure saving into a synchronised folder; it is report-only (cloud clients are outside Jubelle's control; SPEC-010 §5.5.5).

**SPEC-900-R-11** Each benchmark MUST declare its **start state** (HOT, WARM, COLD or FIRST, §4) and the harness MUST establish it reproducibly:
- **COLD** by a reboot followed by a fixed 120 s settling wait, or, where the OS offers a documented way to purge the file cache for the benchmark files, by that purge followed by a check that a first read of the file takes at least 3× as long as a cached read `[confirm]` (verification of the cold state, test T-13);
- **WARM** by reading the document file once (not with Jubelle) before launching Jubelle;
- **HOT** by one discarded warm-up run in the same process;
- **FIRST** by deleting Jubelle's persistent caches (not user settings), as an uninstall-and-reinstall would.

**SPEC-900-R-12** A benchmark that drives the application MUST drive it the way a user does: through OS-level synthetic input (keyboard and mouse events injected into the OS input queue) for latency benchmarks, and through the command layer (ARCH §5.10, command registry) for scenario benchmarks whose metric does not include input handling. The harness MUST NOT call engine internals to shortcut any part of a measured interval.

**SPEC-900-R-13** Engine-only benchmarks (no window) MUST run through the headless command-line harness (ARCH-R-03 `jubelle-cli`; ROADMAP §1 principle 2) and MUST state that they exclude rendering and presentation. They are valid from M01, long before the application exists, and are the basis of the per-change gates (§5.9.2).

**SPEC-900-R-14** Every benchmark run MUST start from a document whose SHA-256 matches its manifest entry (BT-R-03), with the corpus version and generator version recorded, so that a result is always tied to exact music (BT-R-06).

**SPEC-900-R-15** Several documents open (APP-013): unless a benchmark says otherwise, exactly one document is open. Benchmark B-MULTI (§5.8) measures the active document's budgets with 20 documents open (SPEC-002-R-138).

### 5.3 Reference documents
*Covers APP-032, APP-148, FIL-018. Refines BENCH-T §2.3 and SPEC-001-R-189; resolves review R1's finding m11 and SPEC-010 v0.3's note on RD-1 (§10, X-01 to X-03).*

#### 5.3.1 The documents
**SPEC-900-R-16** The performance corpus MUST contain the following generated documents (tier C2 of BENCH-T §2.2). Each is defined by generator version JG1 (§5.3.2, Appendix A), its seed and its parameter set. "Expected size" is computed from the parameters (Appendix A.5); the first generation's exact counts are frozen in the manifest (R-21).

| Document ID | Alias in other specs | Content (summary; exact parameters in Appendix A) | Expected size |
|---|---|---|---|
| **ORCH-40×300** *(0.2, R8 finding 1)* | ORCH-40×300 of ARCH §8.7 and §9.2, BENCH-T §2.3 and SPEC-010-P-22/P-23 (the "~150 k events" document). **Not** RD-1 | the ORCH-40 ensemble (**40 staves, 37 players**, Appendix A.2), 300 bars, the plans of A.3, at **dense** texture: every staff plays every bar (activity 1.0), with the strings' rhythm table on every family | ≈ 150 000 events, ≈ 175 000 notes, ≈ 95 000 attachments, ≈ 15 000 spanners; 12 000 staff-bars, all active |
| **RD-1** *(0.2, R8 finding 1; parameters of 0.1's "ORCH-40×300")* | **RD-1** (SPEC-001-R-189; the layer targets of SPEC-001, SPEC-010-P-02 to P-21, SPEC-020, SPEC-021 stated on RD-1) | the same ensemble and plans at **realistic** texture: per-family activity and rhythm tables of A.4; 6 meter changes, 5 key changes; rehearsal marks every 12 bars; one repeat with endings and one D.S. al Coda | ≈ 58 000 events, ≈ 76 000 notes, ≈ 39 000 attachments, ≈ 7 900 spanners; 12 000 staff-bars, ≈ 7 700 active |
| **ORCH-39×285** | the owner's 39-staff, 285-bar size (FB §M, §AA; CR goal 6) | RD-1's texture without the glockenspiel staff; 285 bars; plans truncated | ≈ 53 500 events |
| ~~ORCH-40×300-H~~ | *withdrawn in 0.2 (R8 finding 1): its parameters are now ORCH-40×300's. The name MUST NOT be reused.* | — | — |
| **BB-18×200** | **RD-2** | big band: Alto 1, Alto 2, Tenor 1, Tenor 2, Baritone; Trumpets 1–4; Trombones 1–3, Bass Trombone; Piano (2 staves), Guitar, Bass, Drums: **18 staves, 17 players** (FB §X; BBH); 200 bars, 4/4 with one 2/4 bar; swing feel Medium; chord symbols every 2 beats; slash regions; jazz articulations; drum kit | ≈ 23 000 events, ≈ 26 000 notes, ≈ 16 000 attachments |
| **BB-18×300** | the "300-bar big band chart" of the commission | as BB-18×200, 300 bars, one more key change | ≈ 35 000 events |
| **BB-18×40** | the owner's 40-bar big band size (FB §M) | as BB-18×200, 40 bars | ≈ 4 600 events |
| **BB-18×2000** *(0.2, R8 finding 2)* | length-locality partner of BB-18×200 (R-68a, R-69a) | as BB-18×300 (same seed, prefix-stable by R-23), continued to 2 000 bars: bars 201–2 000 through-composed, a key change every 100 bars (B♭, F, C, G, D, A, E, B, F♯, D♭, A♭, E♭, B♭ cycling), forced tutti in the last 16 bars of every 100 | ≈ 230 000 events |
| **SQ-4×64** | "small score" (APP-148) | string quartet, 64 bars, 3/4 | ≈ 1 300 events |
| **PAGES-1000** | the 1,000-page stress score of the commission | violin and piano (3 staves), **40 flows × 400 bars** (16 000 bars) `[confirm]` page count after M06 (R-20) | ≈ 220 000 events; target 1 000–1 050 pages |
| **PAGES-500** | BENCH-T PAGES-500 | the first 20 flows of PAGES-1000 | ≈ 110 000 events; 500–525 pages |
| **STRESS-100×1000** | **RD-3** | 100 staves: ORCH-40's instrument list twice plus 20 string desks; 1 000 bars of 4/4; the brass rhythm table on every staff | ≈ 350 000 events |
| **RD-4** | RD-4 (SPEC-001) | pathological rhythms: nested tuplets to 4 levels, ratios to 13:8, every note value, grace groups | small; defined by SPEC-901 (SPEC-901-R-159, *0.3*) |
| **PLUG-18** | "several plug-ins with playback" (APP-148) | BB-18×200 with every instrument assigned to the reference test plug-in JT-LOAD (§5.3.4) | as BB-18×200 |

**SPEC-900-R-17** The feature-coverage documents of BENCH-T §2.3 (BB-DENSE, PIANO-DENSE, VOCAL-LYRICS, COND-STRESS, SWING-SET) are specified in SPEC-901 (*0.3, A-XREF-1; SPEC-901 review R7 F-09:* SPEC-901-R-159 defines them and RD-4; this specification accepts that, and keeps the sizes and seeds of the performance documents of R-16). This spec uses BB-DENSE (the "articulation- and dynamics-heavy" score of APP-148) and COND-STRESS in its budgets; until SPEC-901 defines them, BB-DENSE MUST be BB-18×200 generated with the "dense" options of Appendix A.4 and COND-STRESS is not used. *(0.5, R16 A-08: SPEC-901-R-159 now defines them; this fallback applies only until R-159's generator parameter files are committed.)*

**SPEC-900-R-18** **Alias rule** *(rewritten in 0.2, R8 finding 1)*. **RD-1 and ORCH-40×300 are different documents**: RD-1 is the realistic ≈ 58 000-event orchestral score generated here under the name RD-1, and ORCH-40×300 is the dense ≈ 150 000-event score on which ARCH §8.7 and §9.2 state their budgets. A target stated "on RD-1" is never evidence for a budget stated "on ORCH-40×300", and no budget may be moved from one to the other except by a decision record (R-101; ARCH-R-44). The names RD-2 and RD-3 in SPEC-001, SPEC-002, SPEC-010, SPEC-020 and SPEC-021 MUST denote BB-18×200 and STRESS-100×1000 as generated here ~~`[confirm]` SPEC-001 and SPEC-901 (SPEC-901-R-119 currently lists them as distinct items)~~ *(0.5, R16 A-06: confirmed; SPEC-001 v0.3 §10.1 (now v0.4, approved) and SPEC-901 v0.3 R-119 record them as aliases)*. *Reasoning:* ARCH's 120 MB on ≈ 150 000 events and SPEC-001-R-190's 48 MB on ≈ 60 000 events are both 800 bytes per event, so the two documents were always meant to differ; making them one document would make every ARCH budget on ORCH-40×300 apply to about 39% of its music, which R-101 forbids. The 0.1 text of this requirement (RD-1 ≡ ORCH-40×300) is withdrawn.

**SPEC-900-R-19** **Owner documents (tier C1).** The owner's own scores SHOULD be added as reference documents on the owner's machine only, under BT-R-04 (never committed, never uploaded, results without titles), once they can be imported (M04). At least the owner's 39-staff, 285-bar orchestral score and an 18-staff big band chart SHOULD be included, because they are the documents of the owner's existing measurements (APP-110; FB §M). Whether they may be used in automated nightly runs on the owner's machine is `[owner]` Q-04 (BENCH-T §6 question 4).

**SPEC-900-R-20** **Page counts.** Page counts depend on the engraving engine, so they are recorded per engine version, at the reference styles of Appendix A.6, in each document's manifest entry. For PAGES-1000 the number of flows MUST be adjusted once, at the first layout-capable milestone (M06), so that the full score has 1 000–1 050 pages; the adjusted flow count then becomes part of the generator's parameter set (a new corpus version, BT-R-06). A later engraving change that moves a reference document's page count by more than 5% MUST be noted in the benchmark history, and budgets that depend on "all pages" are then compared only with results at the same page count (BENCH-T E3).

**SPEC-900-R-21** **Frozen counts.** On first generation, the manifest entry of each document MUST record: players, staves, bars, staff-bars, active staff-bars, events, notes, attachments, spanners, tuplets, lyrics syllables, chord symbols, pages per layout (once layout exists), the file size of the native file and of its MusicXML export, and the canonical dump's SHA-256 (SPEC-001-R-208). If a count differs from the expected size of R-16 by more than 15%, the generator's implementation MUST be checked against Appendix A before the document is accepted; a confirmed difference is recorded as a correction to Appendix A's expected sizes, not hidden.

#### 5.3.2 The generator (JG1)
**SPEC-900-R-22** The generator MUST be deterministic: the same generator version, parameters and seed MUST produce documents equal by SPEC-001-R-208 (canonical equality, including IDs) on every platform and thread count, and byte-identical native files (SPEC-002 determinism class D1 `[confirm]`). It MUST use SplitMix64 (Steele, Lea and Flood 2014; SPEC-002-R-121) as its only source of randomness.

**SPEC-900-R-23** The generator MUST derive an independent random stream for each (purpose, staff index, bar index) by seeding SplitMix64 with `mix(seed, purpose, staff, bar)`, where `mix` applies the SplitMix64 finaliser to each argument in turn and combines them with exclusive-or. *Reasoning:* a staff's music in a bar then does not depend on how much was generated before it, so documents of different lengths share their common prefix (BB-18×40 is the first 40 bars of BB-18×200 apart from the ending, and PAGES-500 is a prefix of PAGES-1000), and changing one family's parameters does not reshuffle the others.

**SPEC-900-R-24** The generator MUST build documents only through the public model operations (SPEC-001 primitives and, once they exist, SPEC-021 commands), so that every generated document passes the full validator (SPEC-001-R-181). It MUST NOT write native files directly.

**SPEC-900-R-25** The generator's algorithm is specified in Appendix A and is summarised here:
1. **Plans** (global, per flow): bar count; meter plan; key plan; tempo plan; rehearsal marks; repeat and jump structure.
2. **Activity** (per staff): a two-state chain (playing, resting) whose phrase lengths are drawn uniformly from per-family ranges, so that each family plays its stated fraction of bars on average, with forced tutti at stated places.
3. **Rhythm** (per active staff-bar, per voice): each beat is filled with a beat pattern drawn from the family's weighted table; a pattern spanning several beats consumes them; at a stated rate an event becomes a rest; ties join some notes across beats and bars.
4. **Pitch**: a bounded random walk within the instrument's comfortable range, mostly diatonic to the current key, with stated step, skip and leap probabilities, and stated chord-size distributions for chordal instruments.
5. **Markings**: articulations, dynamics, hairpins, slurs, text, lyrics, chord symbols and pedal lines at stated rates.
6. **Layouts**: the full score plus one part per player, at the reference styles of Appendix A.6.

**SPEC-900-R-26** The generator MUST be **versioned**. Any change that alters its output for an existing parameter set MUST create a new generator version (JG2…), a new corpus version, and new baselines (BT-R-06); old results stay labelled with their version. Appendix A defines JG1.

**SPEC-900-R-27** The generator MUST be written independently for Jubelle Next (BENCH-T §2.3; CLEANROOM §1 item 6). Its musical parameters come from general orchestration knowledge and Gould's descriptions of typical scores, chosen here; they make no claim to musical quality beyond exercising realistic layout and playback work.

#### 5.3.3 Generation cost
**SPEC-900-R-28** Generating ORCH-40×300 in memory MUST take ≤ 5 s on a reference machine, single-threaded, so that CI can regenerate documents instead of storing them (BENCH-T §2.2 C2), and its generated native file and its SHA-256 MAY be cached between CI jobs.

#### 5.3.4 Reference sound sources
**SPEC-900-R-29** Playback, audio and memory benchmarks need sound sources that are identical on every machine and legally redistributable within the project. The project MUST generate its own:
- **JT-SF**, a SoundFont 2 file produced by a deterministic script from synthesised waveforms (no recorded samples): one preset per General MIDI program used by the reference documents, multi-sampled every minor third over each instrument's range, with three velocity layers, 48 kHz 16-bit mono samples, looped sustain, for a total sample size of about **256 MB** `[confirm]` so that memory and streaming are exercised realistically. It has no musical quality goals.
- **JT-LOAD**, a minimal VST3 instrument built by the project with the VST3 SDK, pinned at version 3.8 or later, which `DEPENDENCIES.md` **D-12** records as MIT-licensed from 3.8.0 (ARCH §12.7; the licence file of the pinned version is verified before use, policy item 1; JT-LOAD is a development artefact, never shipped, and does not use the VST name or logo outside the project, LR-09; on macOS it is at least ad-hoc signed) *(0.2, R8 m10)*: a deterministic polyphonic sine synthesiser whose processor time per sample per voice is set by a parameter (a calibrated busy loop), so that plug-in benchmarks can impose an exact, repeatable processing load.

*Reasoning:* third-party libraries differ in size, licence and behaviour (FB §AC; ARCH §5.9 "default sound set" is open); comparisons need "the same sound sources" in both programs (BENCH-T E8), and a SoundFont generated by our own script can be loaded by current Jubelle and by Jubelle Next alike.

**SPEC-900-R-30** Benchmarks with the default bundled sound set (once the owner chooses it, ARCH Q3) MUST be run in addition to the JT-SF ones before each release, report-only, so that the owner's real experience is visible; budgets are judged on JT-SF.

### 5.4 Measurement methods
*Covers APP-033, APP-147, APP-153.*

#### 5.4.1 Clocks and timestamps
**SPEC-900-R-31** All intervals MUST be measured with the OS's monotonic high-resolution clock (Windows performance counter; macOS continuous or absolute machine time), converted to nanoseconds once, never with wall-clock or calendar time. Timestamps from different sources (input events, presentation reports, audio device positions) MUST be converted to this clock using the conversion the OS documents for each source; a source whose clock cannot be related to it MUST NOT be used for a budgeted interval.

**SPEC-900-R-32** Each measured operation MUST carry a **measurement ID** from its start event to its end event: the input event's sequence number is attached to the command it triggers, the command's transaction produces a revision, and every frame records the revision it shows (R-34). The harness pairs start and end by these IDs, never by "the next frame after the input". *Reasoning:* pairing by time misattributes frames when work is coalesced (ARCH §7: several commits in one frame interval produce one layout request) or when an unrelated animation presents a frame.

#### 5.4.2 Input-to-screen latency
**SPEC-900-R-33** Interaction budgets (§5.6.1) MUST be stated and measured as **processing latency**, T_submit − T_in (§4). End-to-end latency (T_photon − T_in) MUST be measured at each milestone on the reference machines by an external method (R-36) and reported beside the processing latency, but it is not itself budgeted.

*Reasoning (refines ARCH §9.2, `[confirm]` X-05):* on a 60 Hz display a finished frame waits for the next refresh before it is shown. If input arrives at a random moment, that wait is spread evenly between 0 and 16.7 ms, so its own 95th percentile is about 15.8 ms. A budget of "keypress → note visible ≤ 16 ms p95", read as light leaving the screen, could therefore not be met even by a program that took no time at all. Read as processing latency, the same 16 ms means "the note is ready for the very next refresh in 19 cases out of 20", which is what the architecture intends ("within one frame") and is fully under the program's control. End-to-end latency is then processing latency plus the refresh wait plus the display's own delay, typically one to two refresh intervals more.

**SPEC-900-R-33a** *(0.2, R8 finding 3)* **End point includes GPU work.** Processing latency MUST be measured as **T_ready − T_in** (§4), where T_ready is the later of T_submit and the frame's GPU-completion time, so that work moved from the CPU to the GPU is still counted. The renderer MUST also record whether each frame was **late**: its T_present was not at the first display refresh after T_ready. Late frames are reported per run; more than 1% late frames in a run makes that run's processing-latency result invalid until explained (R-57). The per-platform mechanism (GPU timestamp queries or fences; presentation reports) is `[confirm]` SPEC-050.

**SPEC-900-R-34** The renderer MUST tag every frame it submits with the document revision and layout revision it shows and the measurement IDs completed in it, and MUST record T_submit for that frame and, where the platform reports it, T_present (Windows: the presentation statistics of the swap chain; macOS: the presented-time callback of the display layer `[confirm]` with the rendering spec SPEC-050 and the UI toolkit, DN-01). These records go to an in-memory ring readable by the harness and by the hidden developer overlay (ARCH §8.5); they MUST cost ≤ 1% of frame time (SPEC-002-R-170).

**SPEC-900-R-35** T_in MUST be the timestamp the OS put on the input event (for injected input, the injection time recorded by the harness immediately before injection is acceptable only if it is within 0.1 ms of the OS event timestamp in the validation test T-04). For MIDI input it MUST be the arrival timestamp of the MIDI message (ARCH §6 "MIDI input is timestamped at arrival").

**SPEC-900-R-35a** *(0.2, R8 finding 4; refines R-35 and R-109)* The time attached by Windows to keyboard window messages has, as far as is known, only the resolution of the system tick (typically 10–16 ms) `[confirm]` SPEC-090, which cannot support a 16 ms p95 budget. Therefore, for every budgeted latency run, **T_in MUST be the harness's monotonic-clock reading taken immediately before it injects the event**. The validation of T-04 then checks the **injection-to-arrival delay** (from that reading to the application's first monotonic-clock reading when it receives the event): its p99 MUST be ≤ 1 ms, else the run set is invalid. OS event timestamps MAY be used instead only where the platform documents them as high-resolution monotonic times (recorded per platform and input type in the machine register, R-05). Input from a real user outside the harness is never used for budget verdicts.

**SPEC-900-R-36** **External validation.** At each milestone that has a user interface (M12 onwards), the internal measurement MUST be validated against an external one on each reference machine: a camera of at least 240 frames per second, or a light sensor on the screen, records the screen while the harness injects input and lights an on-screen marker (or a key's LED) at T_in; at least 100 note-entry samples are compared. The internal processing latency plus the measured display delay MUST agree with the external end-to-end measurement within one refresh interval at the median. A larger disagreement makes the internal method invalid until explained (test T-04). Screen-capture APIs MAY be used instead of a camera if their capture timestamps are documented to be presentation times `[confirm]`. *(0.2, R8 finding 7)* A camera or light sensor that the owner does not already have is a purchase and needs the owner's approval (R-113, Q-11); until one is available, this requirement is met by the screen-capture method where it qualifies, and otherwise the milestone report states "end-to-end latency not externally validated" for that machine. That statement never counts as a pass of R-36.

#### 5.4.3 Frame times while scrolling and zooming
**SPEC-900-R-37** Scroll and zoom benchmarks (B-RENDER-1) MUST record, for each frame: its CPU time on the UI thread (start of frame work to T_submit), the interval since the previous presented frame, and whether it was **dropped**: a refresh interval in which the scripted motion should have advanced the view but no new frame was presented. The scripted motion is a constant-speed scroll through every page (1 page height per second) and a zoom sweep 50% → 400% → 50% in 2 s steps, at 100% and 200% zoom, at the two display configurations of R-02 (and RM-M's built-in display).

**SPEC-900-R-38** "Frame time p95" in a budget means the 95th percentile of the interval between consecutive presented frames during scripted motion; at 60 Hz a value at or below 16.7 ms means no refresh was missed in 95% of intervals. A visible **hitch** is three or more consecutive dropped frames; hitches are counted separately.

#### 5.4.4 Sound start, re-preparation and MIDI monitoring
**SPEC-900-R-39** Time to first sound MUST be measured from T_in of the Play command (key press, or the command-layer invocation for scenario runs) to the first output sample above −60 dBFS, located by **loopback capture**: the device's output is recorded either by an OS-level loopback of the output stream or through a physical cable from the output to an input of the same audio interface; the capture is aligned to the monotonic clock through the device's documented position-and-time reports. The device's reported output latency MUST be recorded alongside; the budget includes it.

**SPEC-900-R-40** Re-preparation after an edit (ARCH-R-30) MUST be measured from the commit of the edit's transaction to the moment the playback engine has prepared event blocks covering the edited time range (an internal event, recorded by the playback preparer with the revision number). "Edit audible" (from T_in to the changed sound at the output) MUST be measured by loopback on SWING-SET or BB-18×200 with an edit placed 2 s ahead of the playhead.

**SPEC-900-R-41** MIDI monitoring latency MUST be measured from the arrival of a MIDI note-on to the first output sample above −60 dBFS of that note, with a hardware MIDI loop or a virtual MIDI port that timestamps on send `[confirm]`, playing the built-in sampler with JT-SF.

#### 5.4.5 Drop-outs and audio processor load
**SPEC-900-R-42** Drop-outs MUST be counted from three independent sources during every playback benchmark, and the budget applies to the sum:
1. the OS audio API's under-run or overload reports, where the API offers them (`[confirm]` per back-end in SPEC-070);
2. the engine's own deadline accounting: for each callback, the time from callback entry to return, compared with the buffer period (SPEC-002-R-62);
3. a **phase probe**: in benchmark mode only, the engine adds a 997 Hz sine of constant amplitude, generated by a phase accumulator inside the audio callback, to a dedicated output channel of the loopback capture (or, where only two channels exist, replaces the right channel in benchmark mode). The harness checks that the captured probe's phase advances by exactly one sample's increment between consecutive samples (tolerance 10⁻³ radian after removing the capture's resampling, if any); any jump is a drop-out at that sample.

*Reasoning:* each source alone can miss a drop-out (an under-run the API does not report, a late callback the device absorbed, a glitch in the output path after the callback); the phase probe detects any interruption of the stream regardless of cause, with sample accuracy, and needs no reference recording. The probe frequency is prime-related to common buffer sizes so that a buffer repeated or skipped always shows as a phase jump.

**SPEC-900-R-43** Audio processor load MUST be measured per callback as the callback's duration divided by the buffer period, recorded through a real-time-safe lock-free ring (ARCH-R-34) and summarised as p50, p99, p99.9 and maximum per run.

#### 5.4.6 Memory
**SPEC-900-R-44** Memory MUST be measured with two metrics:
- **footprint** (§4), read from the OS every 100 ms during a run and at defined points (after open; after all pages are laid out; after 10 s idle; after close and 10 s idle). Its peak and its steady-state value (after 10 s idle, once reclamation has run, SPEC-002-R-28) are recorded. On Windows the private commit and the working set are both recorded and the private commit is the budgeted value; on macOS the physical footprint is budgeted `[confirm]` that these two are the comparable figures.
- **accounted memory** (§4), per category, from the engine's governor, at the same points.

**SPEC-900-R-45** The harness MUST validate the footprint metric on each machine (test T-06): a test build that allocates and touches a known 100 MB block MUST show a footprint increase of 100 MB ± 2%.

**SPEC-900-R-46** **Memory per bar and staff** MUST be measured by the scaling benchmark B-MEM-SCALE: the ORCH profile (RD-1's realistic parameters, *0.2*) is generated at 75, 150, 300 and 600 bars and the BB profile at 50, 100, 200 and 400 bars (same parameters, prefix-stable by R-23); for each, accounted memory of the model, of the history after 1 000 single-note edits, and of the layout caches with all pages laid out is recorded; a least-squares fit `bytes = a + b · events + c · staff-bars` is computed per category. The budgets of §5.6.6 apply to the fitted slopes and to linearity (the largest document's bytes per event at most 1.1× the smallest's).

#### 5.4.7 Exports and saves
**SPEC-900-R-47** Export and save times MUST be measured from T_in of the command (or the command-layer invocation) to the moment the output file is complete under its final name (ARCH-R-22: written atomically, then renamed), observed by the harness through the export job's completion event and confirmed by the file's existence and size. For saves, the end is the completion event of SPEC-010-R-41's final step (the durable replace, SPEC-010-R-117). The **UI-thread time** of a save or export is the sum of the time slices the UI thread spent on that command (instrumented by command ID), not the wall time.

**SPEC-900-R-48** Every export benchmark MUST verify its output (page count and PDF validity; MIDI event count; audio format, rate, depth, channels and digest; video duration, frame rate, resolution and audio alignment as BENCH-T §3.4 requires) and record the output digest. An unverifiable output invalidates the run.

#### 5.4.8 Instruction and allocation counts
**SPEC-900-R-49** For the per-change gates (§5.9.2), engine benchmarks MUST also be run in the single-threaded engine mode (ARCH-R-64) under an instruction counter, recording: instructions retired in the measured interval, the number of heap allocations and bytes allocated (from the engine's allocator hooks), and peak accounted memory. The counter is either the processor's hardware performance counters read around the interval (user-mode instructions only) or an instrumenting tool run as a separate process; the tool chosen and its licence MUST be recorded in `DEPENDENCIES.md` as a development tool, never linked into or shipped with the product `[confirm]` (D-005: tools under copyleft licences may be acceptable for use, not for distribution; to be confirmed in the register).

#### 5.4.9 Instrumentation overhead
**SPEC-900-R-50** The measurement hooks of this section (frame tags, callback timing, measurement IDs, governor accounting) MUST be present in release builds so that what is measured is what ships, and together with SPEC-002's always-on counters MUST cost ≤ 1% of processor time on B-EDIT-1 and B-LAYOUT (SPEC-002-R-170), checked once per milestone against a build where they are compiled out.

### 5.5 Statistics
*Covers APP-033. Refines BENCH-T E6 and ARCH §9.2 ("median of 10 runs; p95 also reported").*

**SPEC-900-R-51** **Repetitions.** Unless a benchmark row says otherwise:

| Kind of benchmark | Runs per run set | Samples |
|---|---|---|
| Micro-benchmark (engine-only, sub-millisecond operations) | 5 processes | ≥ 10 000 operations per process (SPEC-002 §8) |
| Scenario, HOT or WARM (open, save, layout, export, playback start) | **20** | 1 per run |
| Scenario, COLD | **5** (BENCH-T E6) | 1 per run |
| Interaction latency (note entry, edit, undo, selection) | **16** | ≥ 64 per run, so ≥ 1 024 pooled |
| Frame times (scroll, zoom) | 5 | every frame of the scripted motion |
| Playback drop-outs and audio load | as the benchmark states (5 min to 1 h) | every callback |
| Memory | 5 | per defined point |

*Reasoning:* a "p95 of 10 runs" is in practice the slowest of the ten and says little; ARCH's "median of 10 runs" is kept as the *minimum* for medians, raised to 20 where a budget also states a p95 of whole runs (SPEC-010-P-02), and per-operation p95 and p99 budgets are judged on pooled samples large enough for those percentiles (≥ 1 000 samples give about 10 samples beyond p99).

**SPEC-900-R-52** **Percentile definition.** The q-th percentile of n samples MUST be the **nearest-rank** value: the ⌈q·n⌉-th smallest sample (Hyndman and Fan's definition 1). *Reasoning:* it is always an observed value, is simple to reproduce in any tool, and never interpolates below an observed slow case.

**SPEC-900-R-53** **Pooling.** Samples from the runs of one run set MAY be pooled for percentiles only if every run has the same number of samples (so no run is over-weighted).

**SPEC-900-R-54** **Confidence intervals.** Every reported statistic MUST carry a 95% confidence interval computed by the percentile bootstrap (Efron and Tibshirani) with 10 000 resamples, seeded deterministically (SplitMix64, seed = hash of the run set ID) so that re-analysis gives the same interval. For pooled samples the bootstrap MUST resample **runs**, then samples within each resampled run (a two-level bootstrap), because samples within a run are not independent (Kalibera and Jones).

**SPEC-900-R-55** *(0.2: the three definitions are superseded by R-55a; the milestone rule stays)* **Budget verdicts.** For each budget on each machine:
- **Met** when the point estimate (the statistic named by the budget) is at or below the budget **and** the upper end of its 95% interval is at or below 1.1× the budget;
- **At risk** when the point estimate is at or below the budget but either the upper end of the interval exceeds 1.1× the budget or the point estimate exceeds 90% of the budget;
- **Missed** otherwise.

A milestone requires **Met** or **At risk** for every MUST budget in its scope on every reference machine available (BENCH-T §4 item 2); every **At risk** is listed in the milestone report with a plan.

**SPEC-900-R-55a** *(0.2, R8 finding 12; supersedes the three definitions of R-55, keeps its milestone rule)* Verdicts MUST be decided in this order, the first that applies:
1. **Missed:** the point estimate exceeds the budget.
2. **Inconclusive:** the point estimate is within the budget but the upper end of its 95% interval exceeds **1.25×** the budget. The run set is repeated once with twice the runs; if still inconclusive, the budget counts as **not met** for the milestone and the report says why (too much variation).
3. **At risk:** the upper end of the interval is above 1.1× and at most 1.25× the budget, or the point estimate exceeds 0.9× the budget.
4. **Met:** otherwise.

**SPEC-900-R-56** **No outlier removal.** Samples MUST NOT be discarded for being slow. Only whole runs may be discarded, and only for the validity reasons of R-09 and R-57, each recorded with its reason. The raw samples of every run, valid or not, MUST be kept (BENCH-T E6, "every raw number is kept").

**SPEC-900-R-57** **Invalid runs.** An invalid run (R-09; a crash; an output-verification failure, R-48; a fingerprint mismatch, R-05) MUST be repeated. If more than 3 runs of a run set are invalid, or 3 in a row, the run set is **inconclusive** and is reported as such; an inconclusive result never counts as a pass. A crash or output failure is additionally a defect report.

**SPEC-900-R-58** **Comparisons between two builds** (regression checks, §5.9) MUST interleave the two builds' runs (A, B, A, B, …, with the first build chosen by the seed) on the same machine in the same session, and MUST compare medians by the bootstrap interval of the **ratio** B/A. A difference is **significant** when that interval excludes 1.0. *Reasoning:* interleaving cancels slow drifts in machine state (temperature, background activity) that sequential A-then-B runs turn into false differences (Mytkowicz et al.; Georges et al.).

**SPEC-900-R-59** **Comparisons with other programs** (§5.11) keep BENCH-T E6's stricter rule: a difference is claimed only if the two 95% intervals do not overlap **and** the difference is at least 5%.

**SPEC-900-R-60** **Reporting precision.** Times MUST be reported with three significant figures and their unit, percentages with one decimal, and counts exactly. Raw samples are stored in nanoseconds (times), bytes (memory) and counts.

### 5.6 Budgets

**SPEC-900-R-61** The budgets in the tables of §5.6.1 to §5.6.9 are normative on each reference machine (R-01) under the conditions of §5.2, measured as §5.4 and judged as §5.5. "MUST" budgets gate milestones from the milestone that delivers the operation (ROADMAP) and are certified in M21; "SHOULD" budgets are reported, and a miss needs a written explanation in the milestone report. Columns: **State** (§4); **Statistic** (median of runs, or p95/p99 of pooled samples, R-51); **Source**: "ARCH" (ARCH §9.2 or §8.7, unchanged), "ARCH*" (ARCH value, measurement refined here), a specification ID (target adopted as an end-to-end budget), or "new" (introduced here; every "new" value is `[confirm]` until the first measurement on a reference machine, and may then be tightened but not loosened without a decision, §5.12).

#### 5.6.1 Interaction: note entry, editing, undo, selection, scrolling
*Covers APP-031, APP-008, APP-151, APP-152, BUG-032, NOT-002, NOT-003, NOT-057.*

| ID | Operation | Document | State | Statistic | MUST | SHOULD | Benchmark | Source |
|---|---|---|---|---|---|---|---|---|
| PB-001 | Note entry (step-time, overwrite, computer keyboard): key press → note shown (processing latency, R-33) | BB-18×200 | HOT | p95 / p99 | ≤ 16 ms / ≤ 33 ms | ≤ 10 ms / ≤ 16 ms | B-NOTE | ARCH* (p95); new (p99) |
| PB-002 | as PB-001 | ORCH-40×300 | HOT | p95 / p99 | ≤ 25 ms / ≤ 50 ms | ≤ 16 ms / ≤ 33 ms | B-NOTE | ARCH* |
| PB-003 | as PB-001 | ORCH-39×285 | HOT | p95 | ≤ 25 ms | ≤ 16 ms | B-NOTE | new; context only: FB §AE asks < 100 ms and observed ~73 ms in current Jubelle (black-box, a different measurement) |
| PB-004 | Note entry by MIDI keyboard (step-time): MIDI note-on arrival → note shown | BB-18×200 | HOT | p95 | PB-001 + 2 ms | — | B-NOTE-MIDI | new |
| PB-005 | Change one note's pitch (B-EDIT-1); add one articulation; change a property in Properties: input → shown | ORCH-40×300 | HOT | p95 | ≤ 25 ms | ≤ 16 ms | B-EDIT-1 | ARCH* |
| PB-006 | Edit that reflows the rest of the score (insert one bar at bar 10, all staves; B-EDIT-2): input → visible area shown | ORCH-40×300 | HOT | p95 | ≤ 33 ms | ≤ 25 ms | B-EDIT-2 | ARCH* |
| PB-007 | as PB-006: input → every page laid out again (background) | ORCH-40×300 | HOT | median | ≤ 1.0 s | ≤ 0.5 s | B-EDIT-2 | ARCH |
| PB-008 | Undo or redo of one step (after B-EDIT-1, B-NOTE): input → shown | ORCH-40×300 | HOT | p95 | ≤ 25 ms | ≤ 16 ms | B-UNDO | ARCH; SPEC-020-R-87 |
| PB-009 | Undo or redo of a reflowing step (after B-EDIT-2) | ORCH-40×300 | HOT | p95 | as PB-006 and PB-007 | — | B-UNDO | new (follows ARCH) |
| PB-010 | Jump back across 1 000 single-note steps in the history | RD-1 *(0.2: the source's document)*; reported on ORCH-40×300 | HOT | median | ≤ 300 ms | — | B-UNDO-JUMP | SPEC-020-R-88 |
| PB-011 | Click a note → selection highlight shown | ORCH-40×300 | HOT | p95 | ≤ 16 ms | ≤ 10 ms | B-SELECT | new |
| PB-012 | Extend a selection to 16 bars × 40 staves (shift-click) → highlight shown | ORCH-40×300 | HOT | p95 | ≤ 33 ms | ≤ 16 ms | B-SELECT | new |
| PB-013 | Selection change → Properties panel updated | ORCH-40×300 | HOT | p95 | ≤ 50 ms | ≤ 33 ms | B-SELECT | new |
| PB-014 | Drag an item (a dynamic) with the mouse: frame time of the live preview | ORCH-40×300 | HOT | p95 | ≤ 16.7 ms | — | B-DRAG | new |
| PB-015 | Typing burst: 20 notes per second for 30 s | ORCH-40×300 | HOT | — | no input lost; PB-002 met; input queue empty ≤ 100 ms after the burst | — | B-BURST | new |
| PB-016 | Scroll and zoom (R-37): frame interval | ORCH-40×300, PAGES-1000 | HOT | p95 / p99 | ≤ 16.7 ms / ≤ 33.4 ms; dropped frames ≤ 1%; hitches ≤ 1 per 5 min | 120 Hz displays: ≤ 8.4 ms p95 | B-RENDER-1 | ARCH (p95); new (p99, drops, hitches) |
| PB-017 | Go to bar (bar 1 → bar 280; page not yet rasterised) → target page fully shown | ORCH-40×300 | HOT | p95 | ≤ 100 ms | ≤ 50 ms | B-GOTO | new |
| PB-018 | UI-thread stalls in every interactive benchmark (SPEC-002-R-148 detector) | all | HOT | maximum; count | no stall > 100 ms; stalls > 16.7 ms ≤ 1 per minute, outside the progress state of a large edit (§5.6.8) | 0 stalls > 50 ms | all interactive | new (consistent with SPEC-002-R-171) |

**SPEC-900-R-62** PB-001 to PB-018 MUST also be met while each of these runs in the background on the same document: a save (B-SAVE-1), a journal checkpoint (SPEC-020-R-93), background layout of all parts, and playback (B-PLAY-2). This is benchmark **B-UNDERLOAD**: the interactive benchmarks repeated with the background activity started 1 s before the first input. *Reasoning:* "editing always ahead of background work" (FB §M; APP-151) is only proven when the background is busy.

#### 5.6.2 Layout
*Covers APP-031, APP-152, CND-009, ENG-109, ENG-013.*

| ID | Operation | Document | State | Statistic | MUST | SHOULD | Benchmark | Source |
|---|---|---|---|---|---|---|---|---|
| PB-020 | Full layout from scratch, full score (style change: staff size +5%): command → **first visible page** shown | ORCH-40×300 | HOT | median | ≤ 300 ms | ≤ 150 ms | B-LAYOUT | new (from ARCH-R-25, visible first) |
| PB-021 | as PB-020 → **all pages** laid out | ORCH-40×300 | HOT | median / p95 | ≤ 1.5 s / ≤ 2.0 s | ≤ 1.0 s | B-LAYOUT | new; derived from ARCH "open → all pages ≤ 2.0 s" minus the file share (SPEC-010-P-23) |
| PB-022 | as PB-021 | BB-18×200 | HOT | median | ≤ 0.6 s | ≤ 0.3 s | B-LAYOUT | new |
| PB-023 | *withdrawn in 0.2 (R8 finding 1): its document is now ORCH-40×300, covered by PB-021* | — | — | — | — | — | — | — |
| PB-024 | as PB-020 / PB-021 | PAGES-1000 | HOT | median | first page ≤ 500 ms; all pages ≤ 20 s | all pages ≤ 10 s | B-LAYOUT | new |
| PB-025 | as PB-020 / PB-021 | STRESS-100×1000 | HOT | median | first page ≤ 1 s; all pages ≤ 30 s | — | B-LAYOUT | new |
| PB-026 | Parallel speed-up of PB-021 (default workers vs single-threaded mode, ARCH-R-64) on 8 hardware threads | ORCH-40×300 | HOT | ratio of medians | — | ≥ 2.5× | B-LAYOUT-ST | new |
| PB-027 | Single-threaded mode, all pages | ORCH-40×300 | HOT | median | — | ≤ 6 s | B-LAYOUT-ST | new (keeps the web build plausible, FB §AK) |
| PB-028 | Condensing on vs off: added time per edit (B-EDIT-1 and B-NOTE, processing latency) | ORCH-39×285 (COND-STRESS once defined) | HOT | difference of p95 | ≤ 2 ms | ≤ 1 ms | B-COND | CR goal 6; CND-009 |
| PB-028a *(0.2, R8 finding 11)* | as PB-028 | ORCH-40×300 and BB-18×200 (ARCH §9.2's document; BENCH-T B-COND's documents) | HOT | difference of p95 | ≤ 2 ms | ≤ 1 ms | B-COND | ARCH §9.2 "condensing extra per edit"; CR goal 6 |
| PB-029 | Condensing on vs off: added time to PB-021 | ORCH-39×285 | HOT | ratio of medians | ≤ 1.10 | ≤ 1.05 | B-COND | CR goal 6; CND-009 |
| PB-030 | Joint layout (magnetic rows and collision avoidance) on vs off: added time to PB-021 | ORCH-39×285 | HOT | ratio of medians | ≤ 1.10 | ≤ 1.05 | B-JOINT | FB §AA; ENG-109 |
| PB-031 | Joint layout on vs off: added time per edit | ORCH-39×285 | HOT | difference of p95 | ≤ 2 ms | — | B-JOINT | new (by analogy with CR goal 6) |
| PB-032 | Open a part view → its first page shown (each of the 17 parts in turn) | BB-18×200 | HOT, part not yet laid out | p95 over parts | ≤ 300 ms | ≤ 150 ms | B-PARTS | new (APP-153 "part switching") |
| PB-033 | as PB-032 → all pages of the part laid out | BB-18×200 | HOT | median | ≤ 1.0 s | — | B-PARTS | new |
| PB-034 | Switch back to a view already laid out | BB-18×200 | HOT | p95 | ≤ 100 ms | ≤ 50 ms | B-PARTS | new |

**SPEC-900-R-63** The line-breaking method chosen by the owner (DN-20; ARCH §5.6 Q18) changes how much is recomputed after an edit. PB-006, PB-007 and PB-021 MUST be met by the chosen method; SPEC-034 MUST report both candidate methods' results on B-EDIT-2 and B-LAYOUT when it presents the comparison PDFs to the owner, so the owner can see any speed difference alongside the visual one.

#### 5.6.3 Files: open, save, autosave, recovery, import, library
*Covers APP-031, FIL-005, FIL-015, FIL-016, FIL-024.*

| ID | Operation | Document | State | Statistic | MUST | SHOULD | Benchmark | Source |
|---|---|---|---|---|---|---|---|---|
| PB-040 | Open from a running app → first page fully shown | ORCH-40×300 | WARM file, HOT app | median / p95 | ≤ 0.8 s / ≤ 1.0 s | ≤ 0.5 s | B-OPEN-1 | ARCH (median); new (p95) |
| PB-041 | as PB-040 → all pages laid out | ORCH-40×300 | as PB-040 | median | ≤ 2.0 s | ≤ 1.2 s | B-OPEN-1 | ARCH |
| PB-042 | as PB-040 / PB-041 | BB-18×200 | as PB-040 | median | first page ≤ 0.4 s; all ≤ 0.8 s | first page ≤ 0.25 s | B-OPEN-1 | new |
| PB-043 | *withdrawn in 0.2 (R8 finding 1): its document is now ORCH-40×300, covered by PB-040* | — | — | — | — | — | — | — |
| PB-044 | as PB-040 / PB-041 | PAGES-1000 | as PB-040 | median | first page ≤ 1.5 s; all ≤ 25 s | first page ≤ 1.0 s | B-OPEN-1 | new |
| PB-045 | as PB-040 | STRESS-100×1000 | as PB-040 | median | ≤ 5 s | ≤ 3 s | B-OPEN-1 | new (SPEC-010-P-10 gives 4 s to the model) |
| PB-046 | Launch with a file after a reboot → first page shown | ORCH-40×300 | COLD | median | ≤ 4 s | ≤ 3 s | B-OPEN-2 | new (ARCH has no budget) |
| PB-047 | Save: UI-thread time attributable to the save (R-47) | any reference document | HOT | p95 | ≤ 16 ms in total; engine share ≤ 2 ms | — | B-SAVE-1 | ARCH; SPEC-010-P-01 |
| PB-048 | Save complete, durable (R-47), without plug-in state (*0.2*) | ORCH-40×300 (and RD-1, SPEC-010-P-02, same limits) | HOT | median / p95 | ≤ 400 ms / ≤ 800 ms | ≤ 250 ms | B-SAVE-1 | ARCH; SPEC-010-P-22 (ORCH-40×300), P-02 (RD-1) |
| PB-049 | as PB-048 | BB-18×200 / STRESS-100×1000 / PAGES-1000 | HOT | median | ≤ 150 ms / ≤ 3 s / ≤ 2 s | — | B-SAVE-1 | SPEC-010-P-03, P-04; new (PAGES) |
| PB-150 *(0.2, R8 finding 10)* | Save complete, durable, including the save-time plug-in state request (SPEC-010-R-52) | PLUG-18 | HOT | median | ≤ 650 ms (PB-049's 150 ms + SPEC-010-P-21's 500 ms); UI thread as PB-047 | — | B-SAVE-1 | SPEC-010-P-03, P-21 |
| PB-050 | Autosave journal: UI-thread cost per commit | ORCH-40×300 | HOT | p99 | single-note ≤ 50 µs; any commit ≤ 1 ms | — | B-SAVE-2 | SPEC-020-R-85; ARCH |
| PB-051 | Journal record written / durable after commit | any | HOT | p99 | ≤ 50 ms / ≤ 1 s (≤ 300 ms when idle) | — | B-SAVE-2 | SPEC-020-R-89, R-90; ARCH-R-17 |
| PB-052 | Sustained journal load (100 single-note commits per second for 60 s) | BB-18×200 | HOT | — | as SPEC-020-R-91 | — | B-JOURNAL-LOAD | SPEC-020-R-91 |
| PB-053 | Recovery checkpoint (base snapshot) written in the background | ORCH-40×300 and RD-1 | HOT | median | ≤ 400 ms | — | B-SAVE-2 | SPEC-020-R-93 (RD-1 and, since SPEC-020 v0.4, ORCH-40×300; *0.5, R16 A-07: the former `[confirm]` SPEC-020 is closed*) |
| PB-054 | Recovery: start after a kill with 5 000 journalled edits → document open, first page shown | ORCH-40×300 | WARM | median | ≤ 3 s | ≤ 2 s | B-RECOVER | ARCH; SPEC-020-R-96 |
| PB-055 | MusicXML import into a new document → first page shown | ORCH-40×300's MusicXML export | WARM | median | ≤ 3 s; UI thread never blocked > 100 ms | ≤ 2 s | B-IMPORT | new `[confirm]` SPEC-012; ARCH-R-58 |
| PB-056 | as PB-055 | BB-18×200's MusicXML export | WARM | median | ≤ 1 s | — | B-IMPORT | new |
| PB-057 | Library scan, 1 000 projects in 10 categories: cold / with a warm index, first library view | generated library | COLD / WARM | median | ≤ 3 s / ≤ 300 ms | — | B-LIB | SPEC-010-P-14 |
| PB-058 | Create a project (folders and first save) | BB-18×200-sized template | HOT | median | ≤ 1 s | — | B-LIB | SPEC-010-P-16 |
| PB-151 *(0.2, R8 finding 10)* | Start-up recovery scan with no candidates / with 10 candidates (part of PB-130 and PB-131) | — | WARM | median | ≤ 20 ms / ≤ 100 ms | — | B-START-2 | SPEC-020-R-95 |
| PB-152 *(0.2, R8 finding 10)* | History rebuild from 10 000 retained steps | RD-1 | HOT | median | ≤ 500 ms | — | B-UNDO-JUMP | SPEC-020-R-97 |
| PB-161 *(0.5, R16; SPEC-012 review R12, C-12-08)* | `.mxl` (compressed MusicXML) export | ORCH-40×300 | HOT | median | ≤ PB-095 + 1 s | — | B-MXL-EXPORT | SPEC-012-P-06 |
| PB-162 *(0.5, R16; C-12-08)* | MusicXML read from the clipboard into a fragment, 8 bars × 18 staves, off E | BB-18×200 | HOT | median | ≤ 200 ms | — | B-CLIP | SPEC-012-P-08 |
| PB-163 *(0.5, R16; C-12-08, C-13-10)* | Refusal of an import file that breaks a limit visible before parsing (file size, header, declared ZIP sizes): time and memory above idle | C6 limit files (MusicXML, `.mxl`, SMF) | HOT | max | ≤ 100 ms; ≤ 16 MB | — | B-IMPORT, B-MIDI-IMPORT | SPEC-012-P-09, SPEC-013-P-11 |
| PB-164 *(0.5, R16; C-12-08, C-13-10)* | Refusal of an import file that breaks a limit found while parsing or decoding | C6 limit files | HOT | max | ≤ parse (decode) time of the bytes read so far + 50 ms; memory within the reader's limit (SPEC-012 and SPEC-013 L12) | — | B-IMPORT, B-MIDI-IMPORT | SPEC-012-P-10, SPEC-013-P-12 |
| PB-165 *(0.5, R16; C-12-08, C-13-10)* | Cancel an import → the user sees it stopped | ORCH-40×300's MusicXML and notated MIDI exports; a MusicXML file near L1 | HOT | p95 | ≤ 100 ms | — | B-IMPORT, B-MIDI-IMPORT | SPEC-012-P-11, SPEC-013-P-13 |
| PB-166 *(0.5, R16; C-13-10)* | MIDI import: open the file and show the import dialog with proposals (S0–S4); UI thread never blocked > 100 ms | ORCH-40×300's notated MIDI export | WARM | median | ≤ 1 s | — | B-MIDI-IMPORT | SPEC-013-P-04 |
| PB-167 *(0.5, R16; C-13-10)* | MIDI import dialog: preview updated after an option change | ORCH-40×300's notated MIDI export; MP-BB | HOT | p95 | ≤ 300 ms | — | B-MIDI-IMPORT | SPEC-013-P-05 |
| PB-168 *(0.5, R16; C-13-10)* | MIDI import of a performed file (full transcription) → first page shown | MP-BB (SPEC-013 T-13-10) | WARM | median | ≤ 2 s | — | B-MIDI-IMPORT | SPEC-013-P-08 |

#### 5.6.4 Playback and audio
*Covers APP-153, PLY-008, PLY-009, PLY-137, PLY-145.*

Default audio configuration for these budgets: 48 kHz, 256-frame buffer (5.33 ms), stereo output, Windows shared mode (WASAPI) and macOS Core Audio default device, built-in sampler with JT-SF (§5.3.4), unless the row says otherwise. ASIO is not assumed (DN-05). *(0.2, R8 finding 8)* The buffer is as **R-08a** defines it: configuration **AC-S** (the period the OS grants in shared mode, recorded) for every row except PB-079 and PB-083's SHOULD, which need **AC-128** (exclusive or low-latency mode); "256 frames" in the rows below means AC-S where shared mode cannot provide 256 frames.

| ID | Operation | Document | State | Statistic | MUST | SHOULD | Benchmark | Source |
|---|---|---|---|---|---|---|---|---|
| PB-070 | Press Play → first sound at the output (R-39), from bar 1 and from bar 200, sounds already loaded | ORCH-40×300 | HOT | median / p95 | ≤ 150 ms / ≤ 200 ms | ≤ 100 ms | B-PLAY-1 | ARCH (median); new (p95) |
| PB-071 | as PB-070, plug-ins already loaded (JT-LOAD, light load, out of process) | PLUG-18 | HOT | median | ≤ 300 ms | ≤ 200 ms | B-PLAY-1 | ARCH |
| PB-072 | First Play after opening, before the sound set has finished loading (start-up preparation raised to Interactive, SPEC-002-R-142) | ORCH-40×300 | WARM | median | ≤ 2 s, with a visible "preparing sounds" status from 200 ms | ≤ 1 s | B-PLAY-FIRST | new `[confirm]` |
| PB-073 | Re-preparation after an edit (R-40) | any reference document | HOT, playing | p95 | ≤ 50 ms | ≤ 25 ms | B-PLAY-3 | ARCH-R-30 |
| PB-074 | Edit during playback, ≥ 500 ms ahead of the playhead → changed sound at the output | BB-18×200 | HOT, playing | p95 | PB-073 + 2 buffer periods + reported output latency | — | B-PLAY-3 | new |
| PB-075 | Click a bar during playback → sound from that bar | ORCH-40×300 | HOT, playing | median | ≤ 150 ms | — | B-PLAY-LOCATE | new |
| PB-076 | Stop → every note released | any | HOT, playing | maximum | ≤ 2 buffer periods | — | B-PLAY-LOCATE | new |
| PB-077 | **Drop-outs** (R-42) during 5 min of tutti playback while editing at 1 edit per second, with background layout of all parts running | ORCH-40×300 | HOT | count | **0** | — | B-PLAY-2 | FB §R; SPEC-002-R-167 |
| PB-078 | **Drop-outs** in the 1-hour soak under load (SPEC-002 §8 "under load"), RT-trap build | ORCH-40×300 | HOT | count | **0**; 0 RT-trap violations | — | B-RT-SOAK | SPEC-002-R-167; BENCH-T §3.7 |
| PB-079 | Drop-outs at a 128-frame buffer, B-PLAY-2 procedure | BB-18×200 | HOT | count | — | 0 | B-PLAY-2-128 | new |
| PB-080 | Plug-in host misses (out of process), B-PLAY-2 procedure with JT-LOAD set so that plug-in processing uses 50% of one core per host process | PLUG-18 | HOT | count | 0 | — | B-PLAY-PLUG | new; ARCH-R-35 |
| PB-081 | Audio callback load (R-43) during B-PLAY-2 | ORCH-40×300 | HOT | p99.9 / maximum | ≤ 50% / ≤ 80% of the buffer period | p99.9 ≤ 30% | B-PLAY-2 | SPEC-002-R-167 (p99.9 reading `[confirm]`); new (maximum) |
| PB-082 | Whole-process processor use while playing (main process plus plug-in hosts), as a share of the machine's total capacity | ORCH-40×300 | HOT | mean | — | ≤ 25% on RM-W0 | B-PLAY-2 | new (FB §R "CPU with large ensembles") |
| PB-083 | MIDI monitoring: MIDI note-on → its sound at the output (R-41) | any | HOT | p99 | ≤ one buffer period + 2 ms + reported output latency | total ≤ 10 ms at a 128-frame buffer (Wessel and Wright), needing AC-128, i.e. exclusive or low-latency mode (R-08a; DN-05) | B-MIDI-MON | new |
| PB-084 | Load one plug-in instance (JT-LOAD) into a host process until ready to play | — | HOT | median | ≤ 300 ms of Jubelle's own overhead | — | B-PLUG-LOAD | new; third-party plug-ins report-only (their own load time is outside our control) |
| PB-085 | Scan 100 test plug-ins (copies of JT-LOAD with distinct IDs, two of which crash on load) | — | FIRST | — | the UI thread never blocks > 16.7 ms; crashing ones are listed with a reason | ≤ 30 s total | B-PLUG-SCAN | new; FB §E, §R |

**SPEC-900-R-64** **Hybrid audio (PLY-137).** When cached offline renders are used for heavy plug-in sets, PB-073 to PB-075 and PB-077 MUST hold with the cache enabled, and a dedicated run MUST confirm that the cache never plays stale audio after an edit (the phase probe and a reference comparison with a cache-disabled render, both on PLUG-18 with JT-LOAD). Speed gained by playing stale audio is invalid (P6).

**SPEC-900-R-65** Swing and onset *accuracy* (FB §C, §R) are not budgets of this specification; SPEC-061 sets them. This specification requires only that the onset tests of SPEC-061 run in the same nightly job as PB-077, so that an accuracy regression and a performance regression are seen together.

#### 5.6.5 Exports and printing
*Covers FIL-001, FIL-006, FIL-008, FIL-009, FIL-010, FIL-036, ENG-015, ENG-038, PLY-019, PLY-061, PLY-077, PLY-112.*

All exports run as background jobs (ARCH-R-22): for every row, the UI thread MUST NOT be blocked more than 16.7 ms at a time while the export runs, and PB-001/PB-002 MUST still be met (checked by B-UNDERLOAD, R-62).

| ID | Operation | Document | State | Statistic | MUST | SHOULD | Benchmark | Source |
|---|---|---|---|---|---|---|---|---|
| PB-090 | PDF export, full score, layout already complete → file complete and verified | ORCH-40×300 | HOT | median | ≤ 3 s | ≤ 1.5 s | B-RENDER-2 | ARCH |
| PB-091 | PDF export right after opening (includes finishing layout) | ORCH-40×300 | WARM | median | ≤ 5 s | ≤ 3 s | B-RENDER-2-OPEN | new |
| PB-092 | PDF export, full score and all 17 parts | BB-18×200 | HOT | median | ≤ 5 s | ≤ 3 s | B-RENDER-2 | new |
| PB-093 | PDF export, full score | PAGES-1000 | HOT | median | ≤ 30 s | ≤ 15 s | B-RENDER-2 | new |
| PB-094 | MIDI export | ORCH-40×300 | HOT | median | ≤ 0.5 s | ≤ 0.2 s | B-MIDI | ARCH |
| PB-095 | MusicXML export | ORCH-40×300 | HOT | median | ≤ 2 s | ≤ 1 s | B-MXL-EXPORT | new `[confirm]` SPEC-012 |
| PB-096 | Audio export, WAV 44.1 kHz 24-bit stereo (BENCH-T B-AUDIO's format, independent of the default-format question OD-02), built-in sampler, JT-SF: speed relative to the music's duration | BB-18×200 (≈ 5 min at 160 bpm) / ORCH-40×300 | HOT | median | ≥ 10× / ≥ 4× real time | ≥ 20× / ≥ 8× | B-AUDIO | new `[confirm]` SPEC-073 |
| PB-097 | as PB-096, to FLAC, Ogg Vorbis or Opus | BB-18×200 | HOT | median | ≤ 1.2× PB-096's time | — | B-AUDIO | new |
| PB-098 | Drum-component stems (6 groups, PLY-077) | BB-18×200 | HOT | median | ≤ 1.5× PB-096's time | — | B-STEMS | new |
| PB-099 | Each instrument as its own audio file (17 files, PLY-031) | BB-18×200 | HOT | median | ≤ 3× PB-096's time | — | B-STEMS | new |
| PB-100 | Video export (MP4, 1920 × 1080, 30 frames per second, platform encoder, ARCH §5.4), whole score | BB-18×200 | HOT | median | ≤ 0.5× the music's duration | ≤ 0.25× | B-VIDEO | new `[confirm]` SPEC-053; `[owner]` Q-09 |
| PB-101 | as PB-100 at 3840 × 2160 | BB-18×200 | HOT | median | ≤ 1.0× the duration | ≤ 0.5× | B-VIDEO | new |
| PB-102 | Print to a virtual PDF or XPS printer (B-PRINT) | ORCH-40×300 | HOT | median | ≤ 2× PB-090's time | — | B-PRINT | new `[confirm]` SPEC-052 |
| PB-103 | Librarian export (numbered part files, instrumentation list, folder index; FIL-034) | BB-18×200 | HOT | median | ≤ PB-092 + 1 s | — | B-LIBRARIAN | new |

**SPEC-900-R-66** Exports are judged together with their output requirements (R-48; BENCH-T E3, E7): the PDF's page count equals the layout's; audio is bit-identical between repeated exports (FB §J; SPEC-002 class D2); the video's sound is sample-aligned with the WAV export (FB §AE). A faster export whose output fails these checks is a failure, not a speed-up.

#### 5.6.6 Memory
*Covers APP-032, APP-153. Refines ARCH §8.7; reconciles SPEC-001-R-190, SPEC-020-R-94, SPEC-002-R-135 and SPEC-010-P-12 (§10, X-07).*

| ID | Quantity | Document | Metric (R-44) | MUST | SHOULD | Benchmark | Source |
|---|---|---|---|---|---|---|---|
| PB-110 | Application idle, no document, after start-up preparation | — | footprint | ≤ 250 MB (excluding sample data) | ≤ 180 MB | B-MEM-1 | ARCH |
| PB-111 | Model of the document | RD-1 *(0.2: the source's document)* | accounted (model) | ≤ 48 MB | ≤ 32 MB | B-MEM-1 | SPEC-001-R-190 |
| PB-112 | Undo history, 1 000 typical single-element steps | RD-1 *(0.2)* | accounted (history) | ≤ 8 MB | — | B-MEM-1 | SPEC-020-R-94 |
| PB-113 | Model + history (1 000 steps) + derived indexes | ORCH-40×300 *(0.2: the ≈ 150 000-event document; the "-H" column withdrawn)* | accounted | ≤ 120 MB | ≤ 80 MB | B-MEM-1 | ARCH §8.7 (X-07: 800 bytes per event, as SPEC-001-R-190); SHOULD new |
| PB-114 | Layout caches, all pages of the full score | ORCH-40×300 | accounted (layout) | ≤ 200 MB | ≤ 120 MB | B-MEM-1 | ARCH |
| PB-115 | Tile cache | any | accounted (tiles) | ≤ 256 MB (LRU) | — | B-MEM-1 | ARCH |
| PB-116 | Document open, all pages laid out, sound disabled, steady state | ORCH-40×300 | footprint | ≤ 750 MB | ≤ 500 MB | B-MEM-1 | new `[confirm]` *(0.2, R8 m12: derivation recomputed for the ≈ 150 000-event document)* PB-110 (250) + PB-113 (120) + PB-114 (200) + the runtime's 17 MB (SPEC-002-R-135) ≈ 587 MB, plus the tiles of one screen at 100% zoom, ≤ 128 MB, ≈ 715 MB, rounded up; the tile cache's full 256 MB is reached only after scrolling at several zooms. (0.1 gave ≤ 700 MB derived from RD-1's model figures.) |
| PB-117 | as PB-116, playing with JT-SF for 30 s | ORCH-40×300 | footprint minus accounted sample data and streaming buffers | ≤ 900 MB | — | B-MEM-1 | ARCH |
| PB-118 | Sample data and streaming buffers for JT-SF | ORCH-40×300 | accounted (audio) | ≤ 1.1 × the sample data actually loaded + 64 MB | — | B-MEM-1 | new |
| PB-119 | **Slopes** (R-46): model bytes per event (all-inclusive: notes, attachments, spanners, indexes); per bar; per empty staff-bar | ORCH and BB profiles | accounted (model), fitted | ≤ 800 B per event; ≤ 512 B per bar; ≤ 8 B per empty staff-bar | ≤ 530 B per event | B-MEM-SCALE | SPEC-001-R-190 restated per event (48 MB / ≈ 60 000 events); SPEC-001-R-045 (empty cells cost nothing) |
| PB-120 | **Slopes**: layout-cache bytes per laid-out staff-bar (all pages) | ORCH and BB profiles | accounted (layout), fitted | ≤ 16 KB | ≤ 8 KB | B-MEM-SCALE | ARCH (200 MB / 12 000 staff-bars) |
| PB-121 | **Linearity**: bytes per event of the largest document of each B-MEM-SCALE series ÷ bytes per event of the smallest | ORCH and BB profiles | accounted, each category | ≤ 1.10 | — | B-MEM-SCALE | new |
| PB-122 | Extra peak during save | RD-1 *(0.2: the source's document)*; reported on ORCH-40×300 | footprint peak − steady | ≤ 64 MB | — | B-SAVE-1 | SPEC-010-P-12 |
| PB-123 | Extra peak during PDF export (PB-090) | ORCH-40×300 | footprint peak − steady | ≤ 128 MB | — | B-RENDER-2 | new |
| PB-124 | Peak during MusicXML import (PB-055) | ORCH-40×300 | footprint peak − idle | ≤ 3× the final model's accounted size (*0.2*: measured on the imported document, not PB-111's RD-1 figure) + 100 MB | — | B-IMPORT | new |
| PB-125 | **Leaks**: 50 open/close cycles with layout, playback and an export each time | ORCH-40×300 | footprint after the last close − after the first close | ≤ 1 MB; OS handle and thread counts back to baseline | — | B-MEM-2 | ARCH; SPEC-002-R-169 |
| PB-126 | **Long session**: 8 hours of scripted editing at 1 edit per second, with saves, exports and playback (SPEC-002 R-T10) | BB-18×200 | footprint at 8 h − at 1 h | ≤ 5% (bounded caches and history only) | — | B-LONG | SPEC-002-R-137; new (5%) |
| PB-127 | Open, all pages laid out (the governor evicts what it must) | PAGES-1000 / STRESS-100×1000 | footprint, steady | ≤ 2 GB / ≤ 3 GB | ≤ 1.5 GB / ≤ 2 GB | B-MEM-1 | new `[confirm]` |
| PB-128 | Twenty documents open (B-MULTI) | 20 × BB-18×200 | footprint | ≤ 2.5 GB | — | B-MULTI | new `[confirm]` (SPEC-002-R-138) |

**SPEC-900-R-67** Under OS memory pressure (simulated as SPEC-002-R-134 describes), Jubelle MUST evict down to the governor's target without crashing and MUST still meet PB-001/PB-002 within 2× and PB-070 within 2× until the pressure ends (benchmark B-MEMPRESS). Eviction may slow later operations; it must never change their results (SPEC-002-R-123).

#### 5.6.7 Start-up, documents and shutdown
*Covers APP-051, APP-146, APP-149, APP-013.*

| ID | Operation | State | Statistic | MUST | SHOULD | Benchmark | Source |
|---|---|---|---|---|---|---|---|
| PB-130 | Launch → start window accepts input | COLD | median | ≤ 3 s | ≤ 2 s | B-START-1 | ARCH; owner accepts a longer launch (FB §M; APP-146); ROADMAP §8 item 9 `[owner]` Q-06 |
| PB-131 | as PB-130 | WARM | median | ≤ 1.5 s | ≤ 1 s | B-START-2 | new (APP-051 asks warm and cold) |
| PB-132 | as PB-130 | FIRST | median | — | ≤ 10 s | B-START-3 | new |
| PB-133 | Background start-up preparation (sound set, plug-in list from cache, font caches) complete, while the user can already work | WARM | median | ≤ 10 s; editing budgets PB-001/PB-002 met during it | ≤ 5 s | B-START-2 | new `[confirm]` (APP-149) |
| PB-134 | Runtime initialisation | WARM | median | ≤ 50 ms | — | B-START-2 | SPEC-002-R-173 |
| PB-135 | Quit with nothing to save | HOT | median / maximum | ≤ 2 s / ≤ 10 s hard deadline | — | B-QUIT | SPEC-002-R-173, R-145 |
| PB-136 | Close a document → window responsive; its memory reclaimed | HOT | maximum / median | UI-thread ≤ 16.7 ms / reclaimed ≤ 5 s | — | B-MEM-2 | SPEC-002-R-144, R-162 |
| PB-137 | Switch the active document among 20 open (B-MULTI) → its visible page shown | HOT | p95 | ≤ 100 ms | ≤ 50 ms | B-MULTI | new; SPEC-002-R-138 |

#### 5.6.8 Large edits and stress
*Covers APP-032, APP-151; ARCH-R-58.*

A **large edit** may show a progress state ("working…", SPEC-020-R-117 `[confirm]`); during it, the UI thread MUST stay responsive (PB-018), and Cancel MUST take effect within 100 ms.

| ID | Operation | Document | Statistic | MUST | SHOULD | Benchmark | Source |
|---|---|---|---|---|---|---|---|
| PB-140 | Transpose the whole score by a major second: complete; longest UI-thread block | RD-1 *(0.2, R8 finding 1: PB-140 to PB-143 and PB-148 adopt targets stated on RD-1, so they name RD-1; each is also run and reported on ORCH-40×300, report-only)* | median; maximum | ≤ 500 ms; ≤ 100 ms | — | B-BULK | SPEC-001-R-192; SPEC-021-R-212 |
| PB-141 | Add staccato to every eighth found by Find and Select (≈ 20 000 hosts): committed; visible area shown after commit; all pages | RD-1 | median | ≤ 300 ms; + ≤ 33 ms; + ≤ 1 s | — | B-EDIT-3 | SPEC-021-R-211; ARCH |
| PB-142 | Time-signature change with re-barring of 300 bars × 40 staves | RD-1 | median | ≤ 1 s to commit | — | B-REBAR | SPEC-021-R-213 |
| PB-143 | Apply, undo or redo one step of 100 000 primitives: UI-thread block | RD-1 and ORCH-40×300 (a UI-block limit does not depend on size) | maximum | ≤ 100 ms | — | B-UNDO-LARGE | ARCH-R-58; SPEC-020-R-126 `[confirm]` |
| PB-144 | Paste 8 bars × 18 staves (dense) → shown | BB-18×200 | p95 | ≤ 50 ms | ≤ 33 ms | B-PASTE | new; SPEC-021-R-210 is its command share |
| PB-145 | Note entry in a linked passage with 3 followers → all shown | BB-18×200 | p95 | PB-001 + 2 ms | — | B-LINK | new; SPEC-021-R-206 is its command share |
| PB-146 | Big Band Harmony: 32 bars of melody with chord symbols → preview ready; apply | BB-18×200 | median; maximum UI block | ≤ 2 s; ≤ 100 ms | ≤ 1 s | B-BBH | new `[confirm]` SPEC-142 |
| PB-147 | Apply Part Layout to all 17 parts | BB-18×200 | median | ≤ 1 s, then PB-033 for each part in the background | — | B-PARTLAYOUT | new |
| PB-148 | Find and Select over the whole score, three criteria, count only | RD-1 | median | ≤ 100 ms | — | B-FIND | SPEC-021-R-215 |
| PB-149 | Chord identification over the whole score | BB-18×200 | median | ≤ 1 s; UI block ≤ 100 ms | — | B-CHORDID | new `[confirm]` SPEC-140 |
| PB-153 *(0.3)* | `link.create` (start option `keep`), 8-bar passage, 3 followers: command time | BB-18×200 (RD-2) | p95 | ≤ 10 ms | — | B-LINK | SPEC-141-R-87 (command share; layer target) |
| PB-154 *(0.3)* | `link.create` (start option `copyLeader`), 64-bar passage, 7 followers: command time | BB-18×200 (RD-2) | p95 | ≤ 60 ms | — | B-LINK | SPEC-141-R-88 (command share; layer target) |
| PB-155 *(0.3)* | Re-sync of one 64-bar follower: command time | BB-18×200 (RD-2) | p95 | ≤ 30 ms | — | B-LINK | SPEC-141-R-89 (command share; layer target) |
| PB-156 *(0.3)* | Any command touching no passage: link overhead added to its command time | RD-1+L1000×3×16 (SPEC-901-R-163; *0.5, R16 A-01: was cited as R-162, a duplicated ID*); RD-1 with no links | p95 | ≤ 20 µs with 1 000 groups; ≤ 5 µs with none | — | B-LINK | SPEC-141-R-90 (layer target); the overlay's follower count and length are `[confirm]` SPEC-141 |
| PB-157 *(0.3)* | Insert one bar at bar 10, all staves, with 500 groups | RD-1+L500×3×16 against RD-1 | median | within 10% of the time on RD-1 without links | — | B-LINK | SPEC-141-R-91 (layer target) |
| PB-158 *(0.3)* | Open a score with 500 groups × 3 followers × 16 bars: time and memory added by the links | RD-1+L500×3×16 against RD-1 | median; peak memory | ≤ 100 ms added to open; ≤ 8 MB added memory | — | B-OPEN-1, B-MEM-SCALE | SPEC-141-R-92; statistic not stated in SPEC-141, median used `[confirm]` SPEC-141 |
| PB-159 *(0.3)* | Draw the link markers for a page with 50 visible passages | BB-18×200 (RD-2) with a 50-passage overlay | p95 of frame time added | ≤ 1 ms per frame added; toggling "Show linked passages" starts no layout job | — | B-RENDER-1 | SPEC-141-R-93; the 50-passage overlay is SPEC-901-R-163's BB-18×200 variant `[confirm]` |
| PB-160 *(0.3)* | Open the Linked Passages panel with 500 groups | RD-1+L500×3×16 | median | ≤ 100 ms | — | B-LINK | SPEC-141-R-94; statistic not stated in SPEC-141, median used `[confirm]` SPEC-141 |

#### 5.6.9 Scaling (locality) and performance profiles
*Covers APP-152, APP-032, APP-150, BUG-032.*

**SPEC-900-R-68** *(0.2: comparison documents superseded by R-68a; R-69's by R-69a)* **Locality.** For each of PB-001, PB-005, PB-008, PB-011, PB-047 (engine share), PB-050 and PB-073, the **locality ratio** (§4) of the same edit at the same musical position type (a middle bar of a middle staff) MUST be ≤ **1.2** between BB-18×200 and each of STRESS-100×1000 and PAGES-1000, comparing p95 values. This extends SPEC-021-R-219 (command time) to the end-to-end budgets. *Reasoning:* it is the measurable form of "recomputed only on the systems an edit touches" (APP-152) and the guard against BUG-032 recurring on the owner's next, larger score.

**SPEC-900-R-69** **Near-linear global operations.** For open (model share), save, full layout, PDF export, MIDI export and the full validator, time per event on STRESS-100×1000 MUST be ≤ **1.3×** the time per event on ORCH-40×300 (medians). A larger ratio indicates a super-linear algorithm and is a defect even if the absolute budgets are met.

**SPEC-900-R-68a** *(0.2, R8 finding 2; supersedes R-68's comparison documents, keeps its list of budgets)* After an edit, layout works at least on the whole affected **system**, which spans every staff, so end-to-end cost legitimately grows with the number of staves; R-68's comparison of an 18-staff score with a 100-staff and a 3-staff score therefore tests width, not the length-independence that APP-152 and BUG-032 ask for. Locality MUST be judged between documents that differ **only in length** (same ensemble and parameters, prefix-stable by R-23): for each budget R-68 lists, the p95 on **BB-18×2000** MUST be ≤ **1.2×** the p95 on BB-18×200, and on **PAGES-1000** ≤ 1.2× that on PAGES-500, for the same edit at the same musical position type. **Width:** the ratio of STRESS-100×1000 to BB-18×200 MUST be ≤ 1.2 × (100 / 18) ≈ 6.7 (cost no worse than linear in the staves of a system) and is reported. SPEC-021-R-219 (command layer, which does not touch systems) is unaffected.

**SPEC-900-R-69a** *(0.2, R8 finding 2; supersedes R-69's document pair)* Near-linearity of global operations MUST be judged per event between BB-18×200 and BB-18×2000 and between PAGES-500 and PAGES-1000 (ratio ≤ **1.3×**, medians). The STRESS-100×1000 to ORCH-40×300 ratio of R-69 is report-only, because the two documents differ in texture (STRESS uses the brass rhythm table on every staff), not only in size.

**SPEC-900-R-70** **Profiles (APP-150).** Budgets apply to the **Automatic** profile. With **High Performance** they MUST also be met. With **Balanced**, time budgets SHOULD be met within 1.5×; with **Low Resource**, within 2×, and accounted cache memory (layout and tiles) MUST be at most 50% of the Automatic values (for layout caches: SPEC-032-R-48's Low Resource budget, 128 MB and never more than 50 % of PB-114/PB-120 for the documents open, i.e. 100 MB on ORCH-40×300; *0.6, R24, SPEC-032 review R19 m2*). In every profile PB-077 (no drop-outs) and PB-018 (no long stalls) remain MUST, because no profile may reduce Interactive or real-time work (SPEC-002-R-139). On battery power with Automatic, the interaction and audio budgets remain MUST (report-only run B-BATTERY on a laptop reference machine).

### 5.7 Budget decomposition (shares for each layer)
*Covers APP-031, APP-152. Places SPEC-001, SPEC-002, SPEC-010, SPEC-020 and SPEC-021 targets inside the end-to-end budgets.*

**SPEC-900-R-71** Each end-to-end interaction budget is divided into **layer shares**. A layer specification MUST set its own target at or below its share, and the shares of one chain MUST add up to at most the budget, leaving a stated reserve for measurement and scheduling variation. Specifications not yet written (engraving SPEC-032, rendering SPEC-050, playback SPEC-060, audio SPEC-070) MUST adopt the shares below or propose a re-division through §5.12. The shares are p95 values on the budget's document.

**Chain 1: note entry, PB-002 (ORCH-40×300, ≤ 25 ms p95):**

| Step | Owner | Share (p95) | Existing target |
|---|---|---|---|
| OS input event → command dispatched on the UI thread | application (SPEC-090, SPEC-093) | ≤ 1 ms | — |
| Command: core, rhythm tidy, repair, propagation, validation, commit | SPEC-021 | ≤ 1 ms | SPEC-021-R-205 (≤ 1 ms p95); SPEC-001-R-191 (model ≤ 1 ms p99) |
| History node, journal enqueue, publication, notifications | SPEC-020, SPEC-002 | ≤ 0.3 ms | SPEC-020-R-85 (≤ 50 µs p99); SPEC-002-R-165 (≤ 200 µs p99) |
| Layout of the affected region (S0–S7 for the touched bars and systems; if a system's breaks do not change, only that system) | SPEC-032 | ≤ 10 ms | new |
| Display-list update and re-rasterisation of the changed tiles | SPEC-050 | ≤ 6 ms | new |
| Composition of the frame and submission | SPEC-091 | ≤ 3 ms | new |
| Reserve | — | ≈ 3.7 ms | — |

**Chain 2: note entry, PB-001 (BB-18×200, ≤ 16 ms p95):** dispatch ≤ 1 ms; command ≤ 1 ms; history and publication ≤ 0.3 ms; layout ≤ 6 ms; display list and rasterisation ≤ 4 ms; composition ≤ 2 ms; reserve ≈ 1.7 ms.

**Chain 3: reflowing edit, PB-006 (≤ 33 ms visible) and PB-007 (≤ 1 s all pages):** command ≤ 5 ms (SPEC-021-R-209); history and publication ≤ 0.5 ms; layout of the **visible** systems and pages first (ARCH-R-25) ≤ 15 ms; rasterisation ≤ 8 ms; composition ≤ 3 ms; reserve ≈ 1.5 ms. The remaining pages are laid out at Background priority within PB-007, cancellable by newer edits (ARCH-R-33).

**Chain 4: open, PB-040 (ORCH-40×300, ≤ 0.8 s to first page):** file read, decompress, decode, model build ready for first-page layout ≤ 300 ms (SPEC-010-P-23 on ORCH-40×300; P-08 is the same limit on RD-1). *(0.2, R8 finding 1)* SPEC-001-R-197's "model build ≤ 150 ms" is stated on RD-1 (≈ 58 000 events, ≈ 2.6 µs per event); scaled to ORCH-40×300's ≈ 150 000 events it would exceed P-23 on its own, so the whole of reading, decoding and building ORCH-40×300 must average about 2 µs per event. This is SPEC-001's and SPEC-010's to resolve at the M03 encoding gate `[confirm]` SPEC-001, SPEC-010; first-page layout ≤ 300 ms (S0–S2 for all bars, because line breaking needs the widths up to the first page's systems at least, then S3–S7 for the first page; SPEC-032 MUST show that its line breaking can finish the first page without waiting for the whole score `[confirm]`, or re-divide); rasterisation and first frame ≤ 100 ms; reserve 100 ms. Validation of the rest may continue in the background (SPEC-010-P-08).

**Chain 5: playback start, PB-070 (≤ 150 ms median):** command dispatch ≤ 2 ms; performance preparation of the first 2 s from the playback position (repeat unrolling, tempo map, swing, articulations, dynamics, device mapping; SPEC-060) ≤ 60 ms, the rest prepared ahead of the playhead in the background; event blocks handed to the real-time thread at the next buffer boundary ≤ 1 buffer period (5.3 ms); voice start in the sampler (samples already resident, or their attack portions pre-loaded) ≤ 1 buffer period; device output latency as reported (typically 10–30 ms in shared mode `[confirm]` per back-end); reserve the remainder.

**Chain 6: save, PB-048 (≤ 400 ms median):** UI-thread snapshot and enqueue ≤ 2 ms (SPEC-010-P-01); validation (≤ 200 ms full validator on RD-1, SPEC-001-R-196; on ORCH-40×300 SPEC-001 gives no figure `[confirm]` SPEC-001, run on the snapshot in parallel with serialisation where SPEC-010 allows `[confirm]`); serialisation ≤ 100 ms (SPEC-001-R-197); compression and write; flush; read-back level-1 verification; durable replace (SPEC-010-R-117). SPEC-010 owns the internal division; this spec only budgets the total.

**SPEC-900-R-72** Every layer's share MUST be measured separately by the internal timestamps of R-32 and R-34 in every interactive benchmark, so that when an end-to-end budget is missed the report says which layer used the time. The milestone report MUST show the decomposition for PB-001, PB-002, PB-006, PB-040 and PB-070.

### 5.8 Benchmark catalogue
*Covers APP-033, APP-147, APP-153. Extends BENCH-T §1.3; reconciles benchmark names used in SPEC-002, SPEC-010, SPEC-020 and SPEC-021.*

**SPEC-900-R-73** Every benchmark MUST have an entry in the catalogue (the budget register, §5.10.3) with: ID; documents; start state; procedure; end condition; metrics; output digest; budgets (PB rows) or "report only"; the earliest milestone at which it can run; and whether it can run headless (engine-only). The catalogue below is normative for IDs and procedures; the step-by-step scripts live in the implementation repository's benchmark folder `[confirm]` SPEC-901.

| ID | Procedure (summary) | Documents | Budgets | From | Headless |
|---|---|---|---|---|---|
| B-CAL | machine calibration (R-06) | ORCH-40×300 generation | — | M01 | yes |
| B-GEN | generate every reference document; check counts (R-21) and determinism (R-22) | all | R-28 | M01 | yes |
| B-MODEL | SPEC-001 §10.2 micro-benchmarks | RD-1 to RD-4 | SPEC-001-R-190 to R-197 | M01 | yes |
| B-RT-PUBLISH, -ACQUIRE, -RECLAIM, -CANCEL, -SCHED, -LOG, -LOAD | SPEC-002 runtime benchmarks | RD-1 to RD-3 | SPEC-002-R-159 to R-174 | M01 | yes |
| B-RT-SOAK | 1-hour real-time soak under load, RT-trap build | ORCH-40×300 | PB-078 | M10 | yes (audio to a null or loopback device) |
| B-NOTE | type a fixed 64-note sequence (Appendix A.7) at bar 100 of Trumpet 1 (BB) or of Violin I (ORCH); *(0.2, R8 finding 11)* on ORCH-40×300 also at Trumpet 1 (BENCH-T's procedure), the budget applying to both; 16 times, undoing between repetitions | BB-18×200, BB-18×2000, ORCH-40×300, ORCH-39×285, STRESS, PAGES-500, PAGES-1000 | PB-001 to PB-003, R-68a | M02 headless (command share); M13 end-to-end | partly |
| B-NOTE-MIDI | as B-NOTE with MIDI note-on messages through a virtual or hardware port | BB-18×200 | PB-004 | M13 | no |
| B-EDIT-1 | change one note's pitch in bar 150 (and add an articulation; change a property) | ORCH-40×300 | PB-005 | M02 / M13 | partly |
| B-EDIT-2 | insert one bar at bar 10 in all staves | ORCH-40×300 | PB-006, PB-007 | M02 / M13 | partly |
| B-EDIT-3 | Find and Select every eighth; add staccato | ORCH-40×300 | PB-141 | M02 / M13 | partly |
| B-UNDO | undo, then redo, each step of B-NOTE, B-EDIT-1, B-EDIT-2 | ORCH-40×300 | PB-008, PB-009 | M02 / M13 | partly |
| B-UNDO-JUMP | jump across 1 000 steps; rebuild history from 10 000 steps | RD-1, ORCH-40×300 | PB-010, PB-152 | M02 | partly |
| B-UNDO-LARGE | apply, undo, redo a 100 000-primitive step | ORCH-40×300 | PB-143 | M02 | yes |
| B-SELECT | click a note; shift-click to extend; watch Properties; *(0.4, A-XREF-2; SPEC-023-R-163)* engine part: the selection operations of SPEC-023 §5.6 and remapping, as layer targets | ORCH-40×300; RD-1 and RD-3 for the layer targets | PB-011 to PB-013; layer targets SPEC-021-R-214, SPEC-023-R-150 to R-152 and R-161 (Appendix C) | M02 headless (layer targets); M13 end to end | partly |
| B-DRAG | drag a dynamic 2 spaces right and back, 50 times | ORCH-40×300 | PB-014 | M13 | no |
| B-BURST | typing burst (PB-015) | ORCH-40×300 | PB-015 | M13 | no |
| B-GOTO | go to bar 280 from bar 1, 20 times, tile cache cleared each time | ORCH-40×300 | PB-017 | M12 | no |
| B-RENDER-1 (alias **B-SCROLL** in SPEC-002-R-171) | scripted scroll and zoom (R-37) | ORCH-40×300, PAGES-1000 | PB-016 | M12 | no |
| B-UNDERLOAD | the interactive benchmarks with a save, a checkpoint, background part layout and playback running (R-62) | ORCH-40×300 | R-62 | M14 | no |
| B-LAYOUT | full layout from scratch by a style change; the harness MUST clear the layout caches before the change (keeping font caches warm), because quanta are relative to the staff space and a staff-size change alone leaves S0 and most S1 results valid (SPEC-032 §8 note, C-032-08; *0.6, R24*) | all reference documents | PB-020 to PB-025 | M06 | yes (all pages); M12 (first visible page) |
| B-LAYOUT-ST | as B-LAYOUT in single-threaded mode | ORCH-40×300 | PB-026, PB-027 | M06 | yes |
| B-COND | condensing on vs off: B-LAYOUT, B-EDIT-1, B-NOTE | ORCH-39×285; *(0.2, R8 finding 11)* ORCH-40×300 and BB-18×200 (BENCH-T's documents) | PB-028, PB-028a, PB-029 | M16 | partly |
| B-JOINT | joint layout on vs off: B-LAYOUT, B-EDIT-1 | ORCH-39×285 | PB-030, PB-031 | M07 | partly |
| B-PARTS | open each part view in turn; switch back | BB-18×200 | PB-032 to PB-034 | M08 / M12 | partly |
| B-OPEN-1 | open from a running app | all | PB-040 to PB-045 | M03 (model ready); M06 (all pages); M12 (first page shown) | partly |
| B-OPEN-2 | launch with the file after a reboot | ORCH-40×300 | PB-046 | M12 | no |
| B-IMPORT | MusicXML import into a new document; *(0.5, R16)* limit refusals and cancellation | ORCH-40×300, BB-18×200 exports; C6 limit files | PB-055, PB-056, PB-124; PB-163 to PB-165; layer shares SPEC-012-P-03 (Appendix C) | M04 | yes |
| B-MIDI-IMPORT *(0.5, R16; SPEC-013 T-13-30, C-13-10)* | Standard MIDI File import: S0–S4 and the dialog, preview after an option change, full import of an exact and of a performed file, limit refusals and cancellation, with layer timestamps | ORCH-40×300's and BB-18×200's notated MIDI exports; MP-BB; C6 limit files | PB-163 to PB-168; SPEC-013-P-06, P-07 under PB-055, PB-056's limits; P-09 layer shares; P-10 under PB-124's limit (Appendix C) | M04 | yes |
| B-SAVE-1 | save after one edit | all | PB-047 to PB-049, PB-122 | M03 | yes (engine share) |
| B-SAVE-2 | 200 scripted edits with the journal and checkpoints | ORCH-40×300 | PB-050, PB-051, PB-053 | M03 | yes |
| B-JOURNAL-LOAD | SPEC-020-R-91 | BB-18×200 | PB-052 | M03 | yes |
| B-RECOVER | kill after 5 000 journalled edits; restart | ORCH-40×300 | PB-054 | M03 (model); M12 (first page shown) | partly |
| B-LIB | library scan; project creation | generated library of 1 000 projects | PB-057, PB-058 | M03 | yes |
| B-PLAY-1 | Play at bar 1 and at bar 200 | ORCH-40×300, BB-18×200 (*0.2*, BENCH-T's document; PB-070's limits apply), PLUG-18 | PB-070, PB-071 | M10 (built-in); M11 (plug-ins) | yes (with a loopback or null device and the internal first-sample event) |
| B-PLAY-FIRST | first Play right after open | ORCH-40×300 | PB-072 | M14 | no |
| B-PLAY-2 | 5 min of playback while editing (1 edit per second) with background layout | ORCH-40×300 | PB-077, PB-081, PB-082 | M10 / M14 | partly |
| B-PLAY-2-128 | as B-PLAY-2 at 128 frames | BB-18×200 | PB-079 | M10 | partly |
| B-PLAY-PLUG | as B-PLAY-2 with JT-LOAD instruments | PLUG-18 | PB-080 | M11 | partly |
| B-PLAY-3 | edit during playback | BB-18×200, any | PB-073, PB-074 | M09 (preparation); M14 (audible) | partly |
| B-PLAY-LOCATE | locate and stop during playback | ORCH-40×300 | PB-075, PB-076 | M14 | no |
| B-MIDI-MON | MIDI note-on → sound | any | PB-083 | M10 | yes |
| B-PLUG-LOAD, B-PLUG-SCAN | load one JT-LOAD instance; scan 100 test plug-ins | — | PB-084, PB-085 | M11 | yes |
| B-RENDER-2 | PDF export (score; score and parts) | ORCH-40×300, BB-18×200, PAGES-1000 | PB-090, PB-092, PB-093, PB-123 | M05 (rendering); M06 (layout) | yes |
| B-RENDER-2-OPEN | open then export PDF immediately | ORCH-40×300 | PB-091 | M06 | yes |
| B-DL *(0.5, R16; SPEC-050 T-050-23, C-050-09)* | display-list micro-benchmark: emission, assembly, damage, hit test, reference raster per page | ORCH-40×300, BB-18×200 | SPEC-050 T-01, T-02, T-09, T-10, T-13 (layer targets, Appendix C) | M05 | yes |
| B-MIDI | MIDI export | all reference documents (*0.2*, BENCH-T "all sets"); budget on ORCH-40×300 | PB-094, R-69a | M04 (from the model); M09 (from performance events) | yes |
| B-MXL-EXPORT | MusicXML export; *(0.5)* `.mxl` export | ORCH-40×300 | PB-095, PB-161 | M04 | yes |
| B-AUDIO | audio export WAV and compressed formats | BB-18×200, ORCH-40×300 | PB-096, PB-097 | M10 | yes |
| B-STEMS | drum stems; per-instrument files | BB-18×200 | PB-098, PB-099 | M10 | yes |
| B-VIDEO | video export | BB-18×200 | PB-100, PB-101 | M15 | yes |
| B-PRINT | print to a virtual printer | ORCH-40×300 | PB-102 | M12 | no |
| B-LIBRARIAN | librarian export | BB-18×200 | PB-103 | M15 | yes |
| B-MEM-1 | memory at defined points (R-44) | all | PB-110 to PB-118, PB-127 | M01 (model) onwards | partly |
| B-MEM-SCALE | memory slopes and linearity (R-46) | ORCH and BB series | PB-119 to PB-121 | M01 (model); M06 (layout) | yes |
| B-MEM-2 | 50 open/close cycles | ORCH-40×300 | PB-125, PB-136 | M03 / M12 | partly |
| B-MEMPRESS | simulated memory pressure | ORCH-40×300 | R-67 | M12 | no |
| B-LONG | 8-hour session | BB-18×200 | PB-126 | M14 (pre-release) | no |
| B-MULTI | 20 documents open; switch | 20 × BB-18×200 | PB-128, PB-137 | M12 | no |
| B-START-1, -2, -3 | launch cold, warm, first | — | PB-130 to PB-134 | M12 | no |
| B-QUIT | quit with nothing to save | ORCH-40×300 open | PB-135 | M12 | no |
| B-BULK | MusicXML import, whole-score transpose, BBH apply (BENCH-T B-BULK) | ORCH-40×300 (BENCH-T), RD-1 (PB-140's budget, *0.2*), BB-18×200 | PB-140, PB-146 | M02 / M18 | partly |
| B-REBAR, B-PASTE, B-LINK, B-FIND | SPEC-021's command benchmarks, end to end; *(0.4, A-XREF-2; SPEC-023-R-163)* B-FIND also runs select similar, a five-criterion query with its live count, and query parsing as layer targets | RD-1, RD-2 | PB-142, PB-144, PB-145, PB-148; B-FIND layer targets SPEC-023-R-153, R-154, R-159 (Appendix C) | M02 / M13 | partly |
| B-CLIP *(0.4, A-XREF-2; SPEC-023-R-163)* | copy 8 bars × 18 staves and publish the private and plain-text flavours; produce the MusicXML flavour on request; read, verify and decode the private flavour of another instance; memory of a 100 000-ID list selection and of the clipboard slot for 100 bars × 40 staves; the Paste enabled predicate over the clipboard summary; all against SPEC-901's fake clipboard (SPEC-023-R-03) | RD-2, RD-1; RD-3 for the R-161 comparison | layer targets SPEC-023-R-155 to R-158, R-160 and the R-155 half of R-161 (Appendix C); *(0.5)* PB-162 (MusicXML read, from M04) | M02 | yes |
| B-BBH, B-CHORDID, B-PARTLAYOUT | arranging tools | BB-18×200 | PB-146, PB-149, PB-147 | M17, M18 | partly |
| B-BATTERY | B-NOTE and B-PLAY-2 on battery power, Automatic profile | BB-18×200 | R-70 (report only) | M21 | no |
| B-PROFILE | B-NOTE, B-LAYOUT, B-PLAY-2 under each adaptive profile | ORCH-40×300 | R-70 | M21 | partly |
| B-SAVE-CLOUD | save into a cloud-synchronised folder | BB-18×200 | report only (R-10) | M12 | no |
| B-COMPARE | the comparison set of §5.11 with current Jubelle | ORCH-39×285, BB-18×40, BB-18×200, owner set | R-96 to R-100 | M21 (and milestones from M12, report only) | no |

**SPEC-900-R-74** BENCH-T's IDs are kept unchanged; the IDs added by SPEC-002 (B-RT-*), SPEC-010 (the library scan, here B-LIB), SPEC-020 (B-JOURNAL-LOAD, B-UNDO-LARGE) and SPEC-021 (B-PASTE, B-REBAR, B-LINK) are adopted; *(0.4, A-XREF-2)* so is SPEC-023's **B-CLIP** (SPEC-023-R-163). SPEC-023's selection and Find and Select targets are layer targets of the existing **B-SELECT** and **B-FIND** with the content stated in the catalogue, not new benchmarks of the same names (SPEC-023 review R9 M14). **B-SCROLL** (SPEC-002-R-171) MUST be read as B-RENDER-1, and SPEC-002's "B-EDIT" as B-EDIT-1 to B-EDIT-3 `[confirm]` with SPEC-002 (under review R6). *(0.2, R8 m2: resolved; SPEC-002 v0.2 already uses B-EDIT-1 and B-RENDER-1 in R-170 and R-171.)* *(0.2)* Benchmarks that run on "all reference documents" include RD-1 as well as ORCH-40×300.

### 5.9 Regression detection in CI
*Covers APP-033, BUG-032 (never again), COM-045. Refines BENCH-T §3.7; reconciles SPEC-001-R-198 (10%) with BENCH-T §3.7 (5%) (§10, X-04).*

#### 5.9.1 Tiers
**SPEC-900-R-75** Performance MUST be checked in four tiers:

| Tier | When | Where | What | Measure | Verdict |
|---|---|---|---|---|---|
| **T0 per change** | every proposed change (pull request) and every merge to the main branch | CI runners (both OSes) | the headless gate set (R-76) | instruction counts, allocation counts and bytes, peak accounted memory, in single-threaded mode (R-49) | relative to the main branch's last result (R-77) |
| **T1 nightly** | once a night on the main branch | the self-hosted nightly machine if one exists, else a reference machine overnight `[owner]` Q-02 | every benchmark available at the current milestone, except T3's long ones | wall clock, frames, audio, memory (§5.4) | absolute budgets (R-61) and relative to history (R-79 to R-82) |
| **T2 milestone** | at each milestone's "built and tested" gate (BENCH-T §4) | RM-W and RM-M | the full protocol: WARM and COLD states, external latency validation (R-36), decomposition (R-72), comparisons (§5.11) | §5.4, §5.5 | budget verdicts (R-55) |
| **T3 release** | before each release and beta | RM-W and RM-M (and RM-F, R-03) | 1-hour RT soak (PB-078), 8-hour session (PB-126), 50-cycle leak test (PB-125), B-PROFILE, B-BATTERY | as above | budget verdicts |

**SPEC-900-R-75a** *(0.2, R8 finding 9)* **Tier names shared with SPEC-901.** T0 is SPEC-901's **PR** tier, T1 its **NIGHTLY**, T2 its **MILESTONE** and T3 its **RELEASE** tier (SPEC-901-R-133). Results from SPEC-901's LOCAL and OWNER runs are never gate results; owner-machine runs count as T2 or T3 only when the run set meets this specification's conditions (§5.2). `[confirm]` SPEC-901 (review R7).

#### 5.9.2 Tier T0: per-change gates
**SPEC-900-R-76** The T0 gate set MUST contain at least: B-MODEL (all SPEC-001 targets), the SPEC-002 micro-benchmarks, B-NOTE, B-EDIT-1, B-EDIT-2 and B-UNDO (engine share: command, commit and, once it exists, incremental layout of the affected region), B-SAVE-1 and B-OPEN-1 (engine share), B-LAYOUT (all pages, from M06), B-RENDER-2 (from M05), *(0.5, R16; SPEC-050 C-050-09)* B-DL (from M05), B-MIDI, B-IMPORT, *(0.5, R16; SPEC-013 C-13-10)* B-MIDI-IMPORT, B-MEM-SCALE (model and layout slopes), each on RD-1 and RD-2, and B-NOTE on RD-3 (locality). The whole set MUST complete within **15 minutes** per OS on a CI runner `[confirm]` (CI budget, FB §V); benchmarks that do not fit move to T1, which the catalogue records. *(0.2, R8 finding 7)* CI minutes are spent only within the hosting service's free allowance or on machines the owner provides or approves (SPEC-901-R-134; R-113).

**SPEC-900-R-76a** *(0.2, R8 finding 6)* **Where counts can be taken.** Hosted Windows and macOS CI runners are virtual machines that, as far as is known, usually do not give user code access to the processor's performance counters, and the usual instrumenting counters do not run on Windows or on Apple-silicon macOS `[confirm]`. The T0 count gate (R-77, R-78) MUST therefore run on **one** platform where counting works: a Linux CI runner with an instrumenting counter, using the engine's Linux build (ARCH-R-02 "SHOULD also build on Linux for CI") in single-threaded mode (ARCH-R-64), or a self-hosted machine with counter access if the owner provides one (Q-02). On Windows and macOS, T0 runs the gate set once as a **smoke run**: every benchmark must complete and verify its output digest (R-84), and its CPU time is recorded report-only. The counting tool is recorded in `DEPENDENCIES.md` as "not shipped" before first use (policy items 3 and 4; R-49). Until the Linux build or a counting machine exists, T0's count gate is reported "not run", never "passed" (SPEC-901-R-88).

**SPEC-900-R-77** **Thresholds.** For each T0 benchmark and metric, compared with the result of the main branch at the change's base:
- an increase of more than **5%** in instruction count, allocation count, bytes allocated or peak accounted memory **fails** the change (BENCH-T §3.7);
- an increase of more than **2%** produces a **warning** that the change's description must acknowledge;
- the geometric mean of instruction counts over the whole gate set rising by more than **2%** also fails the change (several small regressions that each pass the 5% rule).

A change that fails MAY be merged only with an approved **budget note** (§5.12) naming the benchmark, the size of the regression and the reason.

**SPEC-900-R-78** **Determinism of the gate.** Each T0 benchmark MUST be run twice per gate; if the two instruction counts differ by more than **0.5%**, the benchmark is **nondeterministic**: it is reported as a defect, and the gate for that benchmark uses the larger value until the defect is fixed. Nondeterminism is never silenced by widening the threshold (BT-R-07). *Reasoning:* in single-threaded mode with fixed inputs and seeded randomness (SPEC-002 §5.11), instruction counts should be reproducible to well under 0.1%; a larger spread means hidden time dependence, address-dependent behaviour or unordered iteration, which are themselves violations of SPEC-002-R-116.

#### 5.9.3 Tier T1: nightly
**SPEC-900-R-79** **Absolute check.** Every nightly result MUST be judged against its budgets (R-55). A **Missed** MUST budget opens a blocking issue (BENCH-T §3.7) that names the benchmark, the budget, the measured value with its interval, the decomposition (R-72) and the first nightly result that missed.

**SPEC-900-R-80** *(0.2: the "noisy" criterion is superseded by R-80a)* **Noise floor (A/A).** Each night, before the candidate runs, the harness MUST run an A/A comparison of the previous night's build against itself (10 interleaved runs each) on B-OPEN-1, B-LAYOUT, B-NOTE and B-PLAY-1. If any of these shows a ratio of medians outside **[0.97, 1.03]** or a significant difference (R-58), the night is **noisy**: its relative comparisons (R-81) are recorded as **inconclusive** and repeated the next night; its absolute budget misses are still reported, labelled "noisy machine". Three noisy nights in a row open an issue about the machine.

**SPEC-900-R-80a** *(0.2, R8 finding 5; supersedes R-80's "or a significant difference")* With four A/A comparisons each tested at the 95% level, about one quiet night in five would be declared noisy by chance alone (1 − 0.95⁴ ≈ 19%). A night MUST therefore be declared **noisy** only when an A/A ratio of medians lies outside **[0.97, 1.03]**. The A/A significance results are recorded; where they are used in an analysis, they are judged with Holm's correction across the A/A set (S. Holm, "A simple sequentially rejective multiple test procedure", *Scandinavian Journal of Statistics*, 1979). The share of noisy nights is reported per machine; more than 10% over 30 nights opens an issue about the machine.

**SPEC-900-R-81** **Relative check.** For each benchmark and metric, the night's median MUST be compared with the **rolling baseline**, the median of the medians of the last 7 valid nights. A **regression** is flagged when the night's median is more than **10%** worse than the rolling baseline (SPEC-001-R-198's threshold) **and** an immediate confirmation run, interleaving the night's build with the baseline's build (R-58, 10 runs each), shows a significant difference in the same direction. A confirmed regression opens an issue; an unconfirmed one is recorded as "not reproduced".

**SPEC-900-R-82** **Creeping regressions.** Each night, every benchmark's median MUST also be compared with the **milestone baseline**: its median at the last milestone the owner accepted. A cumulative regression of more than **10%** against the milestone baseline fails the nightly check even if no single night exceeded R-81's threshold. In addition, a change-point analysis (the E-divisive method of Matteson and James, as used for performance series by Daly et al.) MUST be run weekly over the last 60 nights of each benchmark, and each detected change point that worsens a metric by more than 3% MUST be attributed to the range of changes merged between the two nights and reported.

**SPEC-900-R-83** **Improvements** larger than **10%** MUST also be flagged and checked for output equivalence (R-84) before the new value becomes the baseline. *Reasoning:* an unexpected large speed-up is as often a skipped step as a real improvement (BENCH-T E7).

#### 5.9.4 Output equivalence and validity
**SPEC-900-R-84** Every benchmark run MUST record its output digest (§4). Within a nightly or T0 comparison, a benchmark whose digest changed between baseline and candidate MUST be checked against the approved golden changes (BENCH-T §3.3 review workflow): if the change is approved, the comparison stands, labelled "output changed (approved)"; if not, the speed comparison is **invalid** and the unapproved output change is reported as a defect. A speed change can never be accepted on an unexplained output change.

**SPEC-900-R-85** **No retries that hide failures.** A failed or missed benchmark MAY be re-run only as a confirmation (R-81) or because the run was invalid (R-57); both results are kept. Benchmarks MUST NOT be marked "flaky" and skipped; a benchmark that cannot produce a stable result is a defect to fix, and until it is fixed its last valid result is shown with its age.

#### 5.9.5 Baselines
**SPEC-900-R-86** Baselines are per machine version (R-05), per OS, per benchmark and per metric. They MUST be updated only by: a new nightly result (rolling baseline, automatically); an owner-accepted milestone (milestone baseline); a new machine version or corpus version (a fresh baseline from 7 nights, during which only absolute budgets are judged); or a budget note (§5.12). No one may edit a baseline by hand.

### 5.10 Recording results and reporting
*Covers APP-033, APP-153.*

#### 5.10.1 Result records
**SPEC-900-R-87** Every run MUST produce one **result record**, appended to a JSON Lines file (one record per line, UTF-8, schema-versioned). A record MUST contain:
- `schema` (the result schema version), `run_set` (ID), `run` (index), `benchmark` (ID and version of its script), `tier` (T0–T3);
- `build`: product version, source commit, build flavour, compiler and its version, the SPEC versions the module provenance records cite (ARCH-R-59);
- `machine`: the **machine-register ID** and machine version (R-05) *(0.3, A-XREF-1; SPEC-901 review R7 m14: this is the "machine identifier" of SPEC-901-R-03's result record, so a benchmark result record is a SPEC-901 result record with the fields of this requirement added)*, fingerprint (R-05), OS build, power state, display configuration, audio device class and driver mode (names replaced by tokens, SPEC-002 Q-05), the B-CAL results of the run set;
- `document`: corpus version, document ID, generator version, manifest SHA-256 (R-14); for owner documents, only the manifest ID (BT-R-04);
- `config`: start state, adaptive profile, worker count, audio rate and buffer, layout options (condensing on or off, joint layout on or off), sound source (JT-SF, JT-LOAD, built-in set, owner plug-ins: tokens only);
- `validity`: valid, invalid with reason, or inconclusive; the environment samples summary (R-09);
- `samples`: every raw sample with its unit (or, for very long sample series such as per-callback load, a reference to a compressed side file and its SHA-256);
- `summary`: the statistics required by the budget (median, p95, p99, maximum, counts) with their 95% intervals (R-54);
- `decomposition`: the layer shares where measured (R-72);
- `output_digest`, `page_count` and other verification results (R-48, R-84);
- `verdicts`: for each budget row, Met, At risk or Missed (R-55), and for relative checks, the comparison result (R-77, R-81, R-82).

**SPEC-900-R-88** **Privacy.** Result records, reports and side files MUST NOT contain score titles, composer names, lyrics or any musical content, file names, folder names, user names, device names or full paths (ARCH-R-42; BT-R-04). The privacy canary test of SPEC-002 (R-T13) MUST include the result files (test T-11).

**SPEC-900-R-89** **Storage.** Result files MUST be kept for the life of the project: T0 results as CI artefacts plus a summary per merge appended to a history file in the implementation repository's benchmark folder; T1, T2 and T3 results in full in that folder, partitioned by machine and month `[confirm]` (repository size: side files above 10 MB go to the release-artefact store with their SHA-256 recorded). Results produced on the owner's machine with owner documents MUST stay on the owner's machine; only their summaries, without document identities beyond manifest IDs, may be committed.

**SPEC-900-R-90** Results MUST be re-analysable: the analysis tool MUST compute every summary and verdict from the raw samples, deterministically (R-54's seeded bootstrap), so that a stored summary can be checked against its samples (test T-08).

#### 5.10.2 Reports
**SPEC-900-R-91** The nightly job MUST publish a machine-readable summary and a short human-readable page: budget verdicts (missed and at-risk first), confirmed regressions with their suspected change range, improvements flagged under R-83, noisy-night status, and a trend chart per benchmark over the last 60 nights with the budget line drawn.

**SPEC-900-R-92** Each milestone MUST produce a **performance report for the owner** in plain language (FB §U), in this order: (1) a one-paragraph summary ("all budgets met", or which are not and what is being done); (2) a table per area with the operation in musical words ("typing a note in the orchestral score"), the budget, the result on RM-W and RM-M, and a pass mark; (3) the comparisons with current Jubelle that meet the equivalence rules (§5.11), in BENCH-T §1.4's form; (4) the "not comparable" table; (5) at-risk items and plans. Technical detail (decompositions, intervals, raw data) goes in an appendix. Numbers in the owner's summary are rounded to two significant figures.

**SPEC-900-R-93** The owner's hands-on checklist (BENCH-T §5) for each milestone MUST include the perceptible budgets in the owner's terms (for example "the first page appears in under a second"; "no clicks while you play and edit"), each tied to its PB row, so that the owner's own impression is recorded beside the measurements.

#### 5.10.3 The budget register
**SPEC-900-R-94** The budgets and targets of this specification and of every other specification MUST be held in one machine-readable **budget register** in the implementation repository: per row, the ID (PB-xxx or the owning specification's requirement ID), operation, document, state, metric, statistic, MUST and SHOULD limits, unit, owning specification and its version, benchmark ID, earliest milestone, and status (active, superseded with a reference to the decision). Benchmarks MUST read their limits from the register; limits MUST NOT be written into benchmark code.

**SPEC-900-R-95** CI MUST check that: every budget row names an existing benchmark; every benchmark has at least one budget row or is marked "report only" with a reason; every `SPEC-900-R-xx` is linked to a test or benchmark (BENCH-T §3.1 traceability); and the register's values equal those in the approved specification versions it cites (a register edit without a matching specification change or decision record fails, §5.12).

### 5.11 Comparisons with current Jubelle
*Covers APP-033, APP-110. Refines BENCH-T §1.1 (BT-R-01) without weakening it.*

**SPEC-900-R-96** Every comparison with current Jubelle (or any other program) MUST follow BT-R-01 (equivalence rules E1 to E8) and R-59. This specification adds the following.

**SPEC-900-R-97** **Documents for comparison.** The comparison set MUST be: ORCH-39×285 and BB-18×40 (the sizes of the owner's existing measurements, APP-110), BB-18×200, ORCH-40×300, and the owner set (C1) on the owner's machine. Path E1a (both programs import the same MusicXML file) MUST be used for the generated documents; path E1b only for the owner's native files.

**SPEC-900-R-98** **Operations for comparison.** The comparison set MUST cover the BR §8 list: open (B-OPEN-1 and B-OPEN-2, first page and all pages), save (B-SAVE-1), note entry (B-NOTE), editing (B-EDIT-1, B-EDIT-2), undo and redo (B-UNDO), layout (B-LAYOUT, with page counts per program), rendering (B-RENDER-1 frame times; B-RENDER-2 PDF), playback start (B-PLAY-1 with JT-SF loaded in both programs, E8), memory (B-MEM-1 with sound disabled and with JT-SF), and the large orchestral, large big band and many-pages cases through the documents above. The owner's three historical operations ("open + PDF", "open + MIDI", "open + save"; FB §M) MUST also be repeated with both programs on the same machine, as composite operations defined step by step, because they are the measurements the owner already knows.

**SPEC-900-R-99** **External measurement for both.** Comparison runs MUST use the external methods of BENCH-T E5 for both programs: input injection with pixel-change detection by screen capture or camera (R-36) for latencies; the process start event and first-paint detection for opening; file completion times for exports; loopback capture for sound start. Jubelle Next's internal measurements (R-33) MUST NOT be compared with the other program's external ones.

**SPEC-900-R-100** **Reporting.** A comparison row MUST state the path (E1a or E1b), the page counts of both programs (E3), the sound sources (E8), the two medians with intervals and the run counts, and is a claimed difference only under R-59. The owner's historical numbers (FB §M) MAY be shown only as context, labelled "earlier measurement by the owner, different conditions".

### 5.12 Changing budgets
*Covers COM-045 (tests never weakened); ARCH-R-44.*

**SPEC-900-R-101** A MUST budget MUST NOT be loosened, and a benchmark MUST NOT be weakened (fewer runs, a smaller document, a different statistic, an excluded step), except by a **decision record** in `DECISIONS.md` that states the old and new values, the measurements that motivate the change, and who approved it. Loosening a budget that comes from ARCH §9.2 or §8.7, or one that the owner can perceive (PB-001, PB-002, PB-040, PB-046, PB-070, PB-077, PB-090, PB-130), needs the owner's approval; others need the coordinator's decision under the owner's authorisation, reported to the owner at the next milestone.

**SPEC-900-R-102** A **budget note** (R-77) is a narrower instrument: it accepts a measured T0 regression for one change, with a reason, without changing any budget. Budget notes are listed in the milestone report; more than three budget notes against the same benchmark between two milestones MUST trigger a review of that benchmark's budget by the next milestone.

**SPEC-900-R-103** Budgets marked "new" in §5.6 MAY be **tightened** after the first measurement on a reference machine without a decision record if the measured median is below 50% of the budget: the new value is then at most 2× the measured median and at least the measured p95, recorded in the register with the measurement that justified it. *Reasoning:* a budget far above what the program achieves no longer protects against regressions; tightening locks in a gain without asking the owner for anything.

---

## 6. Invariants

This specification defines data only for its records (result records, the budget register, the machine register and the corpus manifest entries it adds to). For those:

| ID | Invariant |
|---|---|
| **SPEC-900-INV-01** | Every result record refers to an existing machine version (R-05), corpus version and generator version (R-14), benchmark script version, and budget-register version. |
| **SPEC-900-INV-02** | Every summary and verdict in a result record is reproducible from the record's raw samples by the analysis tool (R-90). |
| **SPEC-900-INV-03** | For each (budget ID, document, machine class) the register holds exactly one active MUST value and at most one active SHOULD value; superseded values are kept with the decision that superseded them (R-94, R-101). |
| **SPEC-900-INV-04** | Document IDs are unique within a corpus version, and the alias table (R-18 as of 0.2: RD-2 ↔ BB-18×200, RD-3 ↔ STRESS-100×1000; RD-1 and ORCH-40×300 are **distinct** documents) is one-to-one. A withdrawn name (ORCH-40×300-H) is never reused. |
| **SPEC-900-INV-05** | No result record, report or side file contains a title, a musical text, a file or folder name, a user or device name or a full path (R-88). |
| **SPEC-900-INV-06** | A baseline changes only through the events of R-86. |
| **SPEC-900-INV-07** | A run marked valid satisfies every condition of R-08 and R-09 that the harness could check, and its output verification passed (R-48). |

---

## 7. Operations and behaviours (summary, including errors)

**Run-set life cycle:** (1) check the machine fingerprint against the register (R-05), else stop with "machine changed"; (2) run B-CAL (R-06); (3) check the conditions of R-08; (4) for each run: establish the start state (R-11), run with environment sampling (R-09), verify the output (R-48), record; (5) compute summaries and intervals (R-52 to R-54); (6) give verdicts (R-55) and relative checks (§5.9); (7) write the records (R-87) and reports (§5.10.2).

| Situation | Behaviour |
|---|---|
| Fingerprint mismatch | run set refused; the machine must be re-registered as a new version (R-05) |
| B-CAL more than 5% slow | run set marked suspect; relative comparisons repeated before they count (R-06) |
| Disturbed run (other load, throttling, low memory) | run invalid, reason recorded, repeated (R-09, R-57) |
| More than 3 invalid runs, or 3 in a row | run set inconclusive; never a pass (R-57) |
| Crash or failed output verification | run invalid; a defect is reported (R-57) |
| Noisy night (A/A outside tolerance) | relative results inconclusive; absolute misses still reported (R-80) |
| Nondeterministic T0 benchmark | defect reported; the gate uses the larger value (R-78) |
| Output digest changed without an approved golden change | speed comparison invalid; defect reported (R-84) |
| Regression above threshold, not reproduced by the confirmation run | recorded as "not reproduced" (R-81) |
| A reference machine is not available (for example no RM-M) | the milestone report says which budgets were not measured on which platform; this is an `[owner]` item, never a silent pass |
| A benchmark's operation does not exist yet at the current milestone | the benchmark is reported "not yet applicable" with its first milestone (R-73) |

---

## 8. Performance and quality targets (of the measurement system itself)

| ID | Target |
|---|---|
| **SPEC-900-R-104** | Instrumentation overhead in release builds ≤ 1% (R-50; SPEC-002-R-170). |
| **SPEC-900-R-105** | T0 gate set ≤ 15 min per OS on a CI runner `[confirm]` (R-76). |
| **SPEC-900-R-106** | *(superseded by R-106a in 0.2)* T1 nightly set ≤ 8 h on one machine `[confirm]`; benchmarks that do not fit rotate over nights, each at least twice a week, and the report says which ran. |
| **SPEC-900-R-106a** | *(0.2, R8 finding 9; supersedes R-106)* Wall-clock benchmarks need the machine to themselves (R-08, R-09), and SPEC-901's NIGHTLY tier has about 10 hours for everything (SPEC-901-R-135). T1 benchmarks MUST therefore run in an **exclusive window of at most 4 hours** within NIGHTLY, with no other job on the machine; benchmarks that do not fit rotate over nights, each at least twice a week, and the report says which ran. A longer window needs SPEC-901's agreement or a second machine (`[owner]` Q-02). `[confirm]` SPEC-901. |
| **SPEC-900-R-107** | Analysis of a nightly result set (summaries, bootstrap intervals, verdicts, reports) ≤ 5 min. |
| **SPEC-900-R-108** | Generation of ORCH-40×300 ≤ 5 s (R-28); of STRESS-100×1000 ≤ 60 s. |
| **SPEC-900-R-109** | Input timestamp accuracy ≤ 0.1 ms (R-35); internal against external latency within one refresh interval at the median (R-36). |
| **SPEC-900-R-110** | Drop-out detection: 100% of injected single-buffer gaps, repeats and skips detected; 0 false detections in a 1-hour clean capture (T-05). |
| **SPEC-900-R-111** | Footprint measurement within ± 2% of a known allocation (R-45). |
| **SPEC-900-R-112** | A/A false-alarm rate of the T1 relative check (R-81, including its confirmation run) ≤ 1 per 100 benchmark-nights, measured over the first 30 nights on each machine (T-07). |
| **SPEC-900-R-113** | *(0.2, R8 finding 7)* **No spending without the owner.** No equipment (camera or light sensor, audio interface or cable, MIDI hardware, a Mac, a floor machine, a laptop, a high-refresh display, a test machine), paid CI minutes, paid storage or paid service MAY be bought or used for this specification without the owner's recorded approval (OM; FB §V; DN-16). Each such item has a zero-cost fallback (Q-11), and results obtained with a fallback are labelled as such and never presented as reference results. |

---

## 9. Test obligations

Each requirement maps to at least one test or benchmark in the implementation repository's register (BENCH-T §3.1); the IDs below are this specification's.

- **T-01 Generator determinism** [R-22, R-23, R-26]: every reference document is generated on Windows and macOS, single- and multi-threaded, twice each; canonical dumps (SPEC-001-R-208) and native file bytes are identical. Prefix stability (R-23): the cell contents of bars 1–32 of BB-18×40 equal those of BB-18×200 (later bars differ because the structure and ending rules of Appendix A.3 differ), and PAGES-500 equals the first 20 flows of PAGES-1000.
- **T-02 Generator conformance** [R-16, R-21, R-24, R-25, Appendix A]: frozen counts are within 15% of Appendix A.5's expected sizes; every generated document passes the full validator; per-family activity fractions, events per beat, chord sizes and marking rates measured on the generated ORCH-40×300 and BB-18×200 are within 5% of the parameters (a statistical check of the implementation against Appendix A).
- **T-03 Harness overhead** [R-50, R-104]: once per milestone, B-EDIT-1 and B-LAYOUT on a build with the hooks compiled out versus the release build.
- **T-04 Latency measurement validation** [R-33 to R-36, R-109]: injected input timestamps against OS timestamps; at each UI milestone, 100 note-entry samples against the external camera or light-sensor measurement on each reference machine.
- **T-05 Drop-out detector validation** [R-42, R-110]: a test build injects a missed buffer, a repeated buffer and a skipped buffer at random times (at least 100 of each over 10 min) and runs 1 h clean; detection rate 100%, false detections 0.
- **T-06 Memory metric validation** [R-44, R-45, R-111]: the 100 MB allocation check on each machine; accounted memory against footprint for a document whose accounted total is known (difference explained within 10%).
- **T-07 Regression-gate validation** [R-77, R-78, R-80, R-81, R-112]: a test change that adds 6% instructions to B-NOTE's command path fails T0; 3% warns; 1% passes. On T1, a build with an injected 15% slowdown in layout is flagged and confirmed; an A/A pair is not flagged; the false-alarm rate is measured over 30 nights.
- **T-08 Statistics** [R-52 to R-55, R-90]: the percentile and bootstrap implementations against known distributions and published worked examples; the same raw samples always give the same summary and verdict; a stored summary re-derived from its samples matches.
- **T-09 Budget register consistency** [R-73, R-94, R-95]: the CI check of R-95 itself is tested with a register that lacks a benchmark, a benchmark that lacks a budget, and a value that differs from the specification.
- **T-10 Traceability** [all]: every `SPEC-900-R-xx` and `SPEC-900-INV-xx` is linked to at least one test or benchmark ID; CI fails if one is missing (ARCH-R-59).
- **T-11 Privacy of results** [R-88, INV-05]: SPEC-002's canary corpus (R-T13) is run through T0, T1 and a comparison run; no canary appears in any result record, side file or report.
- **T-12 Output equivalence** [R-48, R-66, R-84]: a test change that skips the last page of a PDF export, or halves an audio export's sample rate, is detected as an output change, not reported as a speed-up.
- **T-13 Start states** [R-11]: COLD runs show a first-read time at least 3× a cached read; HOT runs show the discarded warm-up; a run whose state cannot be verified is invalid.
- **T-14 Locality** [R-68, R-69, R-68a, R-69a]: *(0.2)* B-NOTE, B-EDIT-1 and B-UNDO on BB-18×200 against BB-18×2000 and on PAGES-500 against PAGES-1000 (length locality), and on STRESS-100×1000 (width bound); per-event costs of global operations on the same length pairs, and report-only on ORCH-40×300 against STRESS-100×1000.
- **T-18 Latency end points** *(0.2, R8 findings 3 and 4)* [R-33a, R-35a]: a test build that moves a fixed amount of work from the CPU to the GPU after submission shows unchanged processing latency; injection-to-arrival delay p99 ≤ 1 ms on each reference machine; late frames are counted.
- **T-19 Audio configuration** *(0.2, R8 finding 8)* [R-08a]: the granted device period is read back and recorded in every playback result record; a run whose granted period differs from its configuration's is invalid.
- **T-15 Under load** [R-62, R-67]: B-UNDERLOAD and B-MEMPRESS.
- **T-16 Reference sound sources** [R-29]: JT-SF is regenerated bit-identically from its script; JT-LOAD's processing load per voice matches its parameter within 5% on each reference machine; both load in current Jubelle for comparison runs (E8) `[confirm]` that current Jubelle accepts the generated SoundFont.
- **T-17 Benchmarks** [R-61 to R-70, §5.6]: every PB row is measured by its benchmark at the milestones of §5.8 and certified at M21 (ROADMAP M21 exit criteria).

---

## 10. Reconciliation with other documents

The coordinator asked for the targets of the architecture and of the existing specifications to be reconciled with these budgets. Each item says what was found, what this specification does, and what must be confirmed. Specifications in **Draft** (SPEC-002 v0.1, under review R6; SPEC-021 v0.2, under review R5) may still change; every item touching them is `[confirm]`. *(0.2, R8)* Both are now Reviewed (agent) (SPEC-002 v0.2, SPEC-021 v0.3). X-01, X-07, X-09 and X-10 are revised below; the reviewer's verdict on every item and the exact list of other documents to change are in `reviews/SPEC-900-review-R8.md` §3.3–3.4.

| # | Documents | Finding | Resolution in this spec | Status |
|---|---|---|---|---|
| **X-01** | SPEC-001-R-189 (RD-1 ≈ 60 000 events); BENCH-T §2.3 and ARCH §8.7 (ORCH-40×300 ≈ 150 000 events); SPEC-010 v0.3 §8 ("RD-1 and ORCH-40×300 are different documents", P-22, P-23); SPEC-020 §10 and SPEC-021 §22 ("RD-1 corresponds to / ≈ ORCH-40×300") | Four documents disagree on whether the orchestral reference is one document or two, and on its size. | *0.1 made them one document (withdrawn).* **0.2 (R8 finding 1): two documents** (R-18). ORCH-40×300 is the ≈ 150 000-event document on which ARCH §8.7 and §9.2 set their budgets (dense texture; 0.1's "-H" parameters); RD-1 is the ≈ 58 000-event realistic score of SPEC-001. Evidence: ARCH's 120 MB / 150 000 events and SPEC-001's 48 MB / 60 000 events are both 800 bytes per event; merging them would apply ARCH's budgets to 39% of their music, a weakening R-101 forbids. The name ORCH-40×300-H is withdrawn; PB-023 and PB-043 withdrawn; SPEC-010-P-22/P-23 stay distinct from P-02/P-08. Whether the architecture's budgets should instead be re-based on a lighter score is the owner's decision (Q-12). | `[confirm]` SPEC-020 §10 and SPEC-021 §22 preambles (drop "corresponds to / ≈ ORCH-40×300"); SPEC-001 (RD-2/RD-3 aliases, X-02); SPEC-901-R-119 (RD-2/RD-3 aliases); BENCH-T §2.3 **unchanged** for ORCH-40×300 |
| **X-02** | SPEC-001-R-189 RD-1: "40 staves (34 players incl. piano and harp with 2 staves each)"; review R1 m11 | 34 players with two 2-staff instruments make 36 staves, not 40. | Exact ensemble in Appendix A.2: 40 staves, 37 players (piano, harp and celesta with 2 staves each; a 2-staff choir). | ~~`[confirm]` SPEC-001 (correct R-189's text)~~ done in SPEC-001 v0.3 *(0.5, R16 A-06)* |
| **X-03** | SPEC-001-R-189 RD-2 (≈ 45 000 notes, ≈ 20 000 attachments); RD-3 (≈ 400 000 events) | With one staff per horn player (FB §X template; BBH), a realistic big band chart has about 1.1–1.2 notes per event, so ≈ 23 000 events give ≈ 26 000 notes, not 45 000. JG1's STRESS gives ≈ 350 000 events. | JG1's expected sizes (Appendix A.5); frozen counts recorded on first generation (R-21). Budgets that scale with size refer to the generated documents, not to the approximate counts. | `[confirm]` SPEC-001 (update RD-2's and RD-3's approximate counts, or ask for denser parameters) |
| **X-04** | SPEC-001-R-198 (fail at > 10% regression); BENCH-T §3.7 (fail at > 5%) | Two thresholds for "the benchmark job". | Both, for different measures: **5%** on deterministic instruction, allocation and memory counts per change (T0, R-77); **10%** on nightly wall-clock medians, with a confirmation run (T1, R-81); plus a 10% cumulative limit against the milestone baseline (R-82). | `[confirm]` SPEC-001 (R-198 refers to SPEC-900 §5.9) |
| **X-05** | ARCH §9.2 "Note entry: keypress → note visible ≤ 16 ms p95"; BENCH-T B-NOTE metric "keypress → note visible" | Read as light leaving the screen, a 16 ms p95 is impossible on a 60 Hz display (the refresh wait alone has a p95 of about 15.8 ms). | Budgets are on **processing latency** (input event → frame submitted, R-33); end-to-end latency is measured externally and reported (R-36). The numbers of ARCH are kept. | `[confirm]` ARCH §9.2 and BENCH-T §1.3 wording |
| **X-06** | ARCH §9.2 "Save (UI-thread blocking time) ≤ 16 ms"; SPEC-010-P-01 "≤ 2 ms (ARCH budget 16 ms)" | Not a conflict; two levels of the same budget. | PB-047 states both: ≤ 16 ms UI-thread time in total, of which the engine's share ≤ 2 ms. | resolved |
| **X-07** | ARCH §8.7 "model … ≤ 120 MB including undo for 1 000 steps"; SPEC-001-R-190 (model ≤ 48 MB, SHOULD 32 MB); SPEC-020-R-94 (history ≤ 8 MB) | *(0.2)* Not a conflict once X-01 is corrected: both are 800 bytes per event, on different documents. | PB-111 and PB-112 (SPEC-001, SPEC-020) are MUST on RD-1; PB-113 (ARCH's 120 MB) is MUST on ORCH-40×300. | resolved; ARCH §8.7 unchanged |
| **X-08** | ARCH §9.2 "median of 10 runs; p95 also reported"; SPEC-010-P-02 "≤ 800 ms p95" | A p95 over 10 runs is in effect the slowest run. | 20 runs where a whole-run p95 is budgeted; pooled ≥ 1 024 samples for per-operation p95/p99 (R-51). | `[confirm]` ARCH §9.2 |
| **X-09** | SPEC-002-R-171 names **B-SCROLL** and "B-EDIT"; BENCH-T has B-RENDER-1 and B-EDIT-1..3 | Benchmark names differ. | B-SCROLL ≡ B-RENDER-1; "B-EDIT" ≡ B-EDIT-1..3 (R-74). | resolved (*0.2*: SPEC-002 v0.2 already uses BENCH-T's names) |
| **X-10** | ARCH §9.2 rows "condensing extra on full layout" and "magnetic + collision" on "39-staff"; other rows on ORCH-40×300 | Two orchestral sizes. | ORCH-39×285 is generated for exactly these rows and for comparisons with the owner's measurements (PB-028 to PB-031; R-97). *(0.2, R8 finding 11)* Correction: ARCH's "condensing extra per edit" row is on ORCH-40×300, not on the 39-staff score; PB-028a adds it on ORCH-40×300 and BB-18×200 (BENCH-T B-COND's documents). | resolved |
| **X-11** | SPEC-001 §10.2 provisional machine ("4-core laptop 2021+, 16 GB"); ARCH §9.2 (RM-W = owner's PC, RM-M = M1 Mac 16 GB) | Two machine descriptions. | RM-W and RM-M as ARCH says; RM-W0 (= SPEC-001's provisional machine) until the owner's PC is recorded (R-01, R-02). Answers SPEC-001 Q-18 and SPEC-002 C-16. | `[owner]` Q-01 |
| **X-12** | SPEC-002-R-167: "RT callback CPU ≤ 50% of the buffer period"; no statistic given | Without a statistic the limit is either trivially or impossibly strict. | Read as p99.9 ≤ 50% with a maximum ≤ 80% (PB-081). | `[confirm]` SPEC-002 (Draft, R6) |
| **X-13** | SPEC-002 R-T18 (starvation: bulk and background work finish within 3× their unloaded time under continuous typing); SPEC-002 C-16 asks SPEC-900 to accept it | — | Accepted as stated; measured within B-UNDERLOAD (R-62). | resolved, pending SPEC-002's review |
| **X-14** | SPEC-021-R-219 (command time on RD-3 within 20% of RD-2) | Locality was stated for the command layer only. | Extended to end-to-end interaction budgets and to PAGES-1000 (R-68), plus near-linearity of global operations (R-69). | `[confirm]` SPEC-021 (Draft, R5) |
| **X-15** | SPEC-021 §22 and review R5 m20: SPEC-021 cites "reference machines of ARCHITECTURE §9.2 (`[owner]`)" | The reference machine belongs to SPEC-900 (SPEC-001 Q-18). | SPEC-021 (and SPEC-001, SPEC-002, SPEC-010, SPEC-020) should cite SPEC-900 §5.1. | `[confirm]` with each |
| **X-16** | ARCH §5.9 "default buffer is 256 frames `[confirm]`"; SPEC-002-R-167 (256 frames, 48 kHz) | The drop-out budget depends on the default buffer. | PB-077 and PB-078 at 256 frames, 48 kHz; PB-079 at 128 frames as SHOULD; RM-F at 512 frames (R-03). *(0.2, R8 finding 8)* Windows shared mode may not offer 256 frames: R-08a defines AC-S (the granted shared-mode period, recorded) for PB-077/PB-078 and AC-256/AC-128 where the device allows them. | `[owner]` Q-07; `[confirm]` SPEC-070 |
| **X-17** | ROADMAP §8 item 9 (start-up: owner accepts a longer launch, APP-146; baseline APP-051 asks for targets) | Tension, not a conflict. | ARCH's ≤ 3 s cold kept (PB-130); ≤ 1.5 s warm added (PB-131); start-up preparation budget PB-133. | `[owner]` Q-06 |
| **X-18** | BENCH-T B-AUDIO (WAV 44.1 kHz/24-bit) and the open audio-export defaults (OD-02; ROADMAP §8 item 1) | The benchmark's format must not depend on the open default. | B-AUDIO keeps BENCH-T's fixed format regardless of the default (PB-096). | resolved |
| **X-19** | BENCH-T E8 ("the same SoundFont file loaded in both") with no SoundFont chosen; ARCH Q3 (default sound set open) | Comparisons need a sound source both programs can load and that the project may redistribute. | JT-SF, generated by the project's own script (R-29). | `[confirm]` T-16 (current Jubelle loads it) |
| **X-20** | ARCH §9.2 "Open → first page ≤ 0.8 s" and the line-breaking question (DN-20) | Total-fit line breaking may need the widths of a whole break segment before the first page's systems are final. | Chain 4 (§5.7) gives first-page layout 300 ms and asks SPEC-032 to show it can finish the first page without laying out the whole score, or to re-divide. | *Answered (0.6, R24):* SPEC-032-R-66 finishes page 1 first, with `totalFit` by survivor-path merging (page 1 final once every surviving path agrees on its breaks; SPEC-035-R-84 adds one system of look-ahead); target PT-032-05 ≤ 240 ms within chain 4's 300 ms; to be measured at M06 (SPEC-032 C-032-13) |
| **X-21** | SPEC-020-R-98 (work lost after a crash) and its review R4 m3 | A correctness bound, not a performance budget. | Not restated here; fault injection is SPEC-901's and BENCH-T §3.6's. | — |

---

## 11. Open questions

### 11.1 For the owner `[owner]`
- **Q-01** What is your Windows PC (processor, memory, storage, graphics, display and its scaling, audio interface)? Do you have, or want, an Apple-silicon Mac for testing? *(Proposed: your PC is the main yardstick; until you tell us, a typical 2021 4-core laptop with 16 GB stands in.)*
- **Q-02** Nightly speed tests need a computer that runs them every night. Should we (a) use your PC overnight, (b) set up a dedicated test computer (a cost), or (c) pay for hosted test machines (a cost)? *(Proposed: (a) until you decide; per-change checks run on the free CI machines.)* Relates to DN-16.
- **Q-03** If your PC turns out much faster or slower than the stand-in, should the time limits stay as written (proposed), or be scaled to your machine?
- **Q-04** May your own scores be used in automatic nightly tests on your computer (they never leave it), or only when you test by hand? *(BENCH-T §6 question 4.)*
- **Q-05** Should Jubelle Next be checked on an older, slower computer too (proposed: yes, with relaxed limits), and what is the oldest kind you care about?
- **Q-06** Start-up: is "under 3 s from a cold start, under 1.5 s otherwise" right, given that you said a longer launch is acceptable if work is fast afterwards?
- **Q-07** Sound buffer: 256 samples at 48 kHz (about 5 ms) is the proposed default. Do you play parts in from a MIDI keyboard and want lower delay (a smaller buffer, which costs more processing), or is this fine?
- **Q-08** High-refresh displays (120 Hz): should smooth scrolling at 120 frames per second be a requirement (proposed: a goal, not a requirement)?
- **Q-09** Video export: is "the video is ready in half the time the music lasts" (a 5-minute chart in 2.5 minutes, at 1080p) acceptable?
- **Q-10** When the line-breaking choice (DN-20) is presented to you, do you want the speed difference shown beside the visual difference (proposed: yes, R-63)?
- **Q-11** *(0.2, R8 finding 7)* Test equipment. Some measurements are better with equipment: a camera that films at 240 frames per second or more (many phones have a slow-motion mode) or a light sensor, to check typing-to-screen delay; an audio interface and a cable, to record the program's own sound; a MIDI loop; a Mac; an older, slower PC; a laptop (battery tests); a 120 Hz display. **We will use only what you already have unless you approve a purchase** (R-113). Without them we use free methods (screen capture, the operating system's own sound loopback, a virtual MIDI port) and label those results. Which of these do you already have?
- **Q-12** *(0.2, R8 finding 1)* The architecture set its speed limits on a very busy 40-staff, 300-bar orchestral score (about 150,000 notes and rests). A more typical score of the same size has about 58,000. We propose to **keep the limits on the busy score** (stricter, and what the architecture wrote) and to measure the typical one as well. Moving the limits to the typical score would make them easier to meet and needs your approval.

### 11.2 Items to confirm with other specifications and registers `[confirm]`
- **C-01** X-01 to X-03, X-07: SPEC-001, SPEC-010, SPEC-020, SPEC-021 and BENCH-T adopt the alias rule and JG1's counts. *(0.2)* As revised: RD-1 ≠ ORCH-40×300; RD-2 ≡ BB-18×200 and RD-3 ≡ STRESS-100×1000 (*0.5:* confirmed by SPEC-001 and SPEC-901, R16 A-06); BENCH-T keeps ≈ 150 000 events for ORCH-40×300.
- **C-15** *(0.2, R8)* SPEC-901 (review R7): tier mapping (R-75a), the 4-hour exclusive benchmark window inside NIGHTLY (R-106a), the Linux count gate (R-76a), and the new corpus names BB-18×2000 and the withdrawal of ORCH-40×300-H.
- **C-16** *(0.2, R8)* SPEC-050 and SPEC-090: GPU-completion timestamps (R-33a) and input timestamp sources per platform (R-35a). SPEC-070: granted device periods in shared mode (R-08a).
- **C-02** X-05, X-08: ARCH §9.2 and BENCH-T §1.3 adopt "processing latency" and the run counts.
- **C-03** X-09, X-12, X-13: SPEC-002 (in review R6).
- **C-04** X-14, X-15: SPEC-021 (in review R5).
- **C-05** SPEC-901: the corpus manifest format, BB-DENSE, PIANO-DENSE, VOCAL-LYRICS, COND-STRESS, SWING-SET and RD-4 definitions; the location of the benchmark folder, the machine register and the budget register (R-05, R-73, R-89, R-94).
- **C-06** SPEC-032 (layout pipeline): chain 1, 2, 3 and 4 shares (§5.7); first page without whole-score layout (X-20); the two line-breaking methods' benchmark results (R-63).
- **C-07** SPEC-050 and SPEC-091 (rendering and canvas): frame tagging and presentation timestamps (R-34) for both platforms and the chosen UI toolkit (DN-01).
- **C-08** SPEC-060 and SPEC-070 (playback and audio): chain 5 shares; OS under-run reporting per back-end (R-42); the phase probe as a benchmark-mode feature; device output-latency reporting.
- **C-09** SPEC-012 (MusicXML): PB-055, PB-056, PB-095. SPEC-052 (printing): PB-102. SPEC-053 (video): PB-100, PB-101. SPEC-073 (audio export): PB-096 to PB-099. SPEC-142 (Big Band Harmony): PB-146; SPEC-140 (chord identification): PB-149.
- **C-10** `DEPENDENCIES.md`: the instruction-counting tool (R-49), screen-capture or camera tooling (R-36), any loopback audio driver on macOS (R-39), and the VST3 SDK for JT-LOAD (already MIT, ARCH §12.7), each as a development tool not shipped with the product.
- **C-11** Footprint metrics (R-44): that private commit (Windows) and physical footprint (macOS) are the comparable figures; to be confirmed by T-06 on both platforms.
- **C-12** COLD start state on each OS (R-11): whether a documented, non-administrative way to purge the file cache exists; otherwise reboots are used.
- **C-13** JT-SF size (R-29, about 256 MB) and whether current Jubelle loads a generated SoundFont (T-16).
- **C-14** Every budget marked "new" in §5.6 until its first measurement on a reference machine (R-61, R-103).
- **C-17** *(0.3, A-XREF-1)* SPEC-141: the statistic of R-91, R-92 and R-94 (median used in PB-157, PB-158, PB-160), the follower count and length of R-90's 1 000-group document (3 × 16 bars proposed, PB-156), and the 50-passage overlay of R-93 (PB-159).
- **C-20** *(0.6, R24; SPEC-035 C-035-15, review R23)* SPEC-035's arithmetic (§8 note, Appendix B) shows that at a 5 mm staff no acceptable distance floors fit 40 staves on an 11 × 17 in page, while 4 mm fits. Either A.6's ORCH staff height becomes 4 mm (page counts and the PB rows that depend on them are then re-recorded) or ORCH full scores are accepted to overflow at 5 mm (W-035 warnings in every benchmark run). A choice no review made; proposed: 4 mm.
- **C-19** *(0.5, R16)* SPEC-012, SPEC-013, SPEC-032 and SPEC-050: the import layer shares (SPEC-012-P-03, SPEC-013-P-09) and the first-page layout share they leave; SPEC-013's parser ceiling L12 against PB-124 (R13 m9); whether display documents of layouts not shown in any view are evictable or accounted under PB-114 (SPEC-050 review R14 m16); the T0 run time (R-105) with B-DL and B-MIDI-IMPORT added; the MP-BB document, generated by SPEC-013 T-13-10's generator as a C2 extension of SPEC-901 (SPEC-013 C-13-14).
- **C-18** *(0.4, A-XREF-2)* SPEC-023: its selection targets (R-150 to R-152) are stated on RD-1 while PB-011 to PB-013 are stated on ORCH-40×300, so by R-18 they cannot be read as the engine share of those budgets, as SPEC-023-R-163 words it; the engine shares of PB-011 to PB-013 on ORCH-40×300 are not yet set (a §5.7 chain for selection is not defined). Also: where SPEC-023-R-157 (decoding a pasted fragment) sits relative to PB-144. Neither is decided here.

*Status in 0.3 (A-XREF-1):* C-01 is applied in SPEC-001 v0.3 (RD-1's ensemble and the RD-2/RD-3 counts and aliases), SPEC-010 v0.4 (§8 checked, unchanged), SPEC-020 v0.4 and SPEC-021 v0.4 ("RD-1 ≈ ORCH-40×300" removed), SPEC-901 v0.3 (aliases accepted in R-119) and BENCH-T v0.4 (ORCH-40×300 kept at ≈ 150 000 events). C-02 is applied in ARCH v0.4 §9.2 and BENCH-T v0.4. C-05: the feature-coverage documents and RD-4 are SPEC-901-R-159's; the machine register stays here (R-05).

---

## 12. Change log

| Version | Date | Author | Change |
|---|---|---|---|
| 0.1 | 4 Dec 2026 | Session A-SPEC-900 (fresh specification agent, ENV-A) | First draft. Reference machines (RM-W, RM-M, stand-in RM-W0, floor RM-F, gate machines); measurement conditions; reference documents with generator JG1 (Appendix A), including ORCH-40×300 ≡ RD-1, ORCH-39×285, ORCH-40×300-H, BB-18×200 ≡ RD-2, BB-18×300, BB-18×40, SQ-4×64, PAGES-1000, PAGES-500, STRESS-100×1000 ≡ RD-3, PLUG-18, and the project's own sound sources JT-SF and JT-LOAD; measurement methods (processing latency, frame times, loopback sound start, phase-probe drop-out detection, footprint and accounted memory, instruction counts); statistics; 119 budget rows PB-001 to PB-149; layer decomposition; benchmark catalogue; four-tier regression detection; result records, reports and the budget register; comparison refinements; budget-change rules; reconciliation items X-01 to X-21; owner questions Q-01 to Q-10. |
| 0.2 | 5 Dec 2026 | Review R8 (fresh agent, not the author; `reviews/SPEC-900-review-R8.md`) | Review findings: 1 Blocker, 11 Major, 18 Minor. **Blocker applied (finding 1):** ORCH-40×300 is again the ≈ 150 000-event document of ARCH and BENCH-T (0.1's "-H" parameters); RD-1 is a distinct ≈ 58 000-event document (0.1's ORCH-40×300 parameters); ORCH-40×300-H withdrawn; R-18, INV-04, X-01, X-07, Appendix A.1/A.3/A.5/A.6 rewritten; PB-023 and PB-043 withdrawn; PB-010, PB-111, PB-112, PB-122, PB-140 to PB-143, PB-148, PB-152 on RD-1; PB-048, PB-053, PB-113, PB-116 and chain 4 adjusted; Q-12 added. **Major applied:** length-only locality and linearity with new document BB-18×2000 (2: R-68a, R-69a); T_ready including GPU completion (3: R-33a); harness injection time as T_in (4: R-35a); A/A noise rule without multiple-comparison false alarms (5: R-80a); count gate on one platform where counters work (6: R-76a); no spending without the owner, equipment fallbacks (7: R-113, R-36 amended, Q-11); audio configurations AC-S and AC-256/128 (8: R-08a); tier mapping and a 4-hour exclusive nightly window (9: R-75a, R-106a); target concordance (10: Appendix C; PB-150 to PB-152); BENCH-T benchmarks restored (11: PB-028a, B-COND, B-PLAY-1, B-MIDI, B-NOTE); verdict order (12: R-55a). **Minor applied:** m2, m3, m7, m10, m11, m12. New tests T-18, T-19; new items C-15, C-16. Numbering stable: superseded requirements kept and marked. Status set to Reviewed (agent) (no Blocker remains). |
| 0.3 | 5 Dec 2026 | Consistency revision, session A-XREF-1 (fresh agent) | Changes requested of this spec by other reviews, nothing else: new rows **PB-153 to PB-160** for SPEC-141-R-87 to R-94 (SPEC-141 §20.6 and R-95; SPEC-141 review R10 m4), each a command share or link overhead stated by SPEC-141, with Appendix C rows; new `[confirm]` C-17 for the statistics and documents SPEC-141 does not state. R-87: result records cite the machine-register ID, which is SPEC-901-R-03's machine identifier (SPEC-901 review R7 m14). R-05: the register's home agreed with SPEC-901. R-17 and the RD-4 row: SPEC-901-R-159 defines the feature-coverage documents and RD-4 (R7 F-09). §11.2: status of C-01, C-02, C-05 after the other documents' revisions. No budget changed; numbering unchanged apart from the new rows. Status stays **Reviewed (agent)**: all changes are confined to the cross-reference items assigned to A-XREF-1. |
| 0.4 | 6 Dec 2026 | Consistency revision, session A-XREF-2 (fresh agent) | Changes requested by review R9 of SPEC-023 (M14; §3; SPEC-023 C-16), nothing else: SPEC-023's performance targets R-150 to R-161 taken in as **layer targets**, as SPEC-021-R-214 and R-215 already are: R-150 to R-152 and R-161 under the existing **B-SELECT** (catalogue row extended: headless from M02), R-153, R-154 and R-159 under the existing **B-FIND** (with PB-148), and R-155 to R-158 and R-160 under a **new benchmark B-CLIP** (catalogue row added; R-74 adopts it). The names B-SELECT and B-FIND keep this specification's meaning, with SPEC-023's content added as layer targets (R9 M14 withdrew SPEC-023's "new" benchmarks of the same names). Appendix C rows added for SPEC-023-R-150 to R-163 (R-162 is quality, SPEC-901's). New `[confirm]` C-18 (RD-1 targets are not the engine share of PB-011 to PB-013 on ORCH-40×300, R-18; R-157 and PB-144). R9 added no new performance target (R-164 to R-167 are behavioural; R-167 is read by R-160). No budget changed; no PB row added; numbering unchanged apart from C-18. Status stays **Reviewed (agent)**: the changes are confined to the cross-reference items assigned to A-XREF-2. |
| 0.5 | 9 Dec 2026 | Combined re-review R16 (fresh agent; OD-904; `reviews/CONSISTENCY-review-R16.md`) | Part A corrections: overlay documents cited as SPEC-901-R-163 (A-01: SPEC-901 had two R-162s); R-17 fallback marked as applying only until SPEC-901-R-159's files exist (A-08); R-18, X-02 and C-01 `[confirm]` closed (SPEC-001 and SPEC-901 adopted the aliases, A-06); PB-053's `[confirm]` SPEC-020 closed (A-07). Part B follow-ups: new rows **PB-161 to PB-165** for SPEC-012-P-06, P-08 to P-11 (C-12-08; R12 §4.4), shared with SPEC-013-P-11 to P-13, and **PB-166 to PB-168** for SPEC-013-P-04, P-05, P-08; new benchmark **B-MIDI-IMPORT** (SPEC-013 C-13-10) and micro-benchmark **B-DL** (SPEC-050 C-050-09), both in the T0 set (R-76); B-IMPORT, B-MXL-EXPORT and B-CLIP rows extended; Appendix C rows for SPEC-012 §8, SPEC-013 §8 and SPEC-050 §8 (with the DPR and non-visible-layout notes of SPEC-050 review R14 m16); new `[confirm]` C-19. No existing budget changed; numbering unchanged apart from the new rows, benchmarks and C-19. Status stays **Reviewed (agent)**: changes confined to Part A corrections and listed follow-ups. |
| 0.6 | 10 Dec 2026 | Review R24, combined engraving consistency pass (fresh agent; `reviews/CONSISTENCY-review-R24.md`) | Follow-ups of reviews R18, R19 and R23 only: A.6's `[confirm]` answered by SPEC-030-R-90; A.6 names the staff distances of the reference styles (SPEC-035 Appendix A, Appendix B for big band) and opens C-20 on ORCH's 5 mm staff; X-20 answered by SPEC-032-R-66; B-LAYOUT clears layout caches (C-032-08); R-70 cites SPEC-032-R-48's Low Resource layout budget (R19 m2). No budget value changed. Status stays **Reviewed (agent)**. |

### 12.1 Review R8: open items
Minor findings m1, m4, m5, m6, m8, m9 and m13 to m18 of `reviews/SPEC-900-review-R8.md` are open (statistics refinements, stall measurement below 100 ms, phase-probe edge case, per-OS loopback tools, per-machine tightening, COLD runs on the owner's PC, invalid-run threshold, tolerance wording, plain-language wording, STRESS page size). Other documents to change are listed in that review, §3.3.
---

## Appendix A: Generator JG1 (normative parameters)

All parameters below are part of JG1's definition (R-25, R-26). Pitches are **concert** pitches in scientific notation (C4 = middle C). Durations: Q quarter, E eighth, S sixteenth, H half, W whole.

### A.1 Random streams
- Algorithm: SplitMix64 (Steele, Lea and Flood 2014). `mix(a, b)` = SplitMix64 finaliser of (a XOR finaliser(b)); a stream for (seed, purpose, staff, bar) is seeded with `mix(mix(mix(seed, purpose), staff), bar)` (R-23). Staff and bar are 0-based indexes in the document's score order and in the flow; for multi-flow documents, `bar` is replaced by `flow × 2^20 + bar`.
- Purpose constants: 1 activity, 2 rhythm, 3 rest, 4 tie, 5 pitch, 6 chord, 7 articulation, 8 dynamic, 9 hairpin, 10 slur, 11 text, 12 lyric, 13 chord symbol, 14 pedal and lines, 15 drums, 16 other.
- A uniform choice from a weighted table uses the stream's next 64-bit value divided by 2^64, compared with the cumulative weights in the table's written order.
- Seeds *(0.2, R8 finding 1: the seeds stay with their parameter sets; only the names change)*: RD-1 (0.1's "ORCH-40×300") `0x4A47314F52434801`; ORCH-39×285 `…02`; ORCH-40×300 (0.1's "ORCH-40×300-H") `…03`; BB-18×200, BB-18×300, BB-18×40 and BB-18×2000 `0x4A47314242313801` (one seed, so they share prefixes); SQ-4×64 `0x4A47315351340001`; PAGES-1000 and PAGES-500 `0x4A47315041474501`; STRESS-100×1000 `0x4A47315354520001`; BB-DENSE `0x4A47314242313802`.

### A.2 Ensembles

**ORCH-40 (40 staves, 37 players)**, in score order. Family codes: WW woodwind, BR brass, PC percussion, KB keyboard and harp, CH choir, ST strings.

| # | Player | Staves | Family | Comfortable range (concert) | Notes |
|---|---|---|---|---|---|
| 1 | Piccolo | 1 | WW | D5–A6 | sounds an octave above written |
| 2–3 | Flute 1, 2 | 1 each | WW | D4–G6 | |
| 4–5 | Oboe 1, 2 | 1 each | WW | D4–C6 | |
| 6 | Cor anglais | 1 | WW | F3–C5 | in F |
| 7–8 | Clarinet 1, 2 | 1 each | WW | F3–F5 | in B♭ |
| 9 | Bass clarinet | 1 | WW | D2–C4 | in B♭ |
| 10–11 | Bassoon 1, 2 | 1 each | WW | C2–C4 | |
| 12 | Contrabassoon | 1 | WW | C1–C3 | sounds an octave below written |
| 13–16 | Horn 1–4 | 1 each | BR | F3–C5 (1, 3); C3–G4 (2, 4) | in F |
| 17–19 | Trumpet 1–3 | 1 each | BR | D4–A5 | in B♭ |
| 20–21 | Trombone 1, 2 | 1 each | BR | A2–F4 | |
| 22 | Bass trombone | 1 | BR | E2–B♭3 | |
| 23 | Tuba | 1 | BR | F1–C3 | |
| 24 | Timpani | 1 | PC | D2–A3 | pitched, 1 note per event |
| 25 | Percussion 1 | 1 (5-line percussion) | PC | snare drum, bass drum | unpitched |
| 26 | Percussion 2 | 1 (5-line percussion) | PC | cymbals, triangle, tam-tam | unpitched |
| 27 | Glockenspiel | 1 | PC | G5–C8 | sounds two octaves above written; omitted in ORCH-39 |
| 28 | Harp | 2 | KB | C2–G6, split at C4 | |
| 29 | Piano | 2 | KB | C2–C7, split at C4 | |
| 30 | Celesta | 2 | KB | C4–C7, split at C5 | sounds an octave above written |
| 31 | Choir: Sopranos and Altos | 1 (2 voices) | CH | S C4–G5; A G3–D5 | lyrics |
| 32 | Choir: Tenors and Basses | 1 (2 voices) | CH | T C3–G4; B F2–D4 | lyrics |
| 33 | Violins I | 1 | ST | G3–A6 | |
| 34 | Violins II | 1 | ST | G3–E6 | |
| 35 | Violas | 1 | ST | C3–C6 | |
| 36 | Cellos | 1 | ST | C2–A4 | |
| 37 | Double basses | 1 | ST | E1–D3 | sounds an octave below written |

Staves: 12 + 11 + 4 + 6 + 2 + 5 = **40**; players 37 (harp, piano and celesta each one player with 2 staves).

**BB-18 (18 staves, 17 players)** (FB §X; BBH): Alto Sax 1, Alto Sax 2 (E♭; concert F3–E5); Tenor Sax 1, Tenor Sax 2 (B♭; concert C3–A4); Baritone Sax (E♭; concert F2–D4); Trumpets 1–4 (B♭; concert D4–A5, Trumpet 1 to C6); Trombones 1–3 (A2–F4); Bass Trombone (E2–B♭3); Piano (2 staves, C2–C7); Guitar (concert G2–C5; sounds an octave below written); Bass (concert E1–C3; sounds an octave below written); Drums (drum set on a 5-line staff with a drum-kit map: kick, snare, closed and open hi-hat, hi-hat pedal, ride, crash, high, mid and floor toms). Families: saxes, trumpets and trombones are "horns" (HN); piano KB-comp; guitar GT; bass BS; drums DR.

**SQ-4:** Violin 1, Violin 2, Viola, Cello (ranges as ORCH-40's strings), family ST but with the WW rhythm table (A.4) and activity 0.85.

**PAGES (3 staves):** Violin (ST range; WW rhythm table; activity 0.85) and Piano (2 staves; brass rhythm table; activity 0.9; chord sizes of KB).

**STRESS-100 (100 staves):** ORCH-40 twice (staves 1–80, players 1–74, the second copy's names suffixed "II"), then 20 string desks (4 each of Violins I, Violins II, Violas, Cellos, Double basses, named "desk 3" to "desk 6"). Every staff uses the **brass** rhythm table with its own family's activity, chord sizes and markings.

### A.3 Plans

| Document | Bars | Meters (bar: meter) | Keys (bar: key) | Tempo | Rehearsal marks | Structure | Forced tutti |
|---|---|---|---|---|---|---|---|
| RD-1 *(0.2; 0.1's "ORCH-40×300")* | 300 | 1: 4/4; 61: 3/4; 97: 4/4; 151: 6/8; 187: 4/4; 241: 2/4; 253: 4/4 | 1: C; 51: E♭; 101: G; 151: B♭; 201: D; 251: F (all major) | 1: ♩=96; 61: ♩=120; 151: ♩.=72; 187: ♩=108; rit. 236–240; 241: ♩=96; rit. 296–299; fermata on bar 300's last event | every 12 bars from bar 13 (A, B, …) | repeat bars 25–37 with a 1st ending on bar 36 and a 2nd ending on bar 37; Segno at 201, To Coda at 240, "D.S. al Coda" at the end of bar 288, Coda 289–300 | bars 289–300, every staff |
| ORCH-39×285 | 285 | as RD-1, truncated | as RD-1 | as RD-1 to bar 285; rit. 281–284 | as above | repeat as above; Segno 201, To Coda 240, D.S. al Coda at end of bar 276, Coda 277–285 | bars 277–285 |
| ORCH-40×300 *(0.2; 0.1's "ORCH-40×300-H")* | 300 | as RD-1 | as RD-1 | as RD-1 | as above | as RD-1 | every bar, every staff (activity 1.0); every family uses the ST rhythm table |
| BB-18×200 | 200 | 4/4 throughout except bar 120: 2/4 | 1: B♭; 97: E♭ (major) | ♩=160, swing feel "Medium" (SPEC-001 §5.11.3) | every 8 bars from bar 9 | intro 1–8; repeat bars 9–41 with a 1st ending on bar 40 and a 2nd on bar 41; Segno 121, To Coda 168, "D.S. al Coda" at the end of bar 184, Coda 185–200 | bars 169–184 (shout chorus): all horns |
| BB-18×300 | 300 | as BB-18×200 | as BB-18×200, plus 201: F | as BB-18×200 | as above | as BB-18×200; bars 201–300 through-composed, final bar fermata | bars 169–184 and 281–296 |
| BB-18×40 | 40 | 4/4 | B♭ | as BB-18×200 | bars 9, 17, 25, 33 | none; final barline at 40 | bars 33–40 |
| BB-18×2000 *(0.2)* | 2 000 | as BB-18×300 | as BB-18×300 to bar 300; then a change every 100 bars, cycling F, C, G, D, A, E, B, F♯, D♭, A♭, E♭, B♭ | as BB-18×200 | every 8 bars | as BB-18×300; bars 301–2 000 through-composed; final bar fermata | bars 169–184, and the last 16 bars of every 100 from bar 281 |
| SQ-4×64 | 64 | 3/4 | G major | ♩=120 | every 16 bars | none | bars 57–64 |
| PAGES-1000 | 40 flows × 400 | odd flows 4/4, even flows 3/4 | flow k: the k-th of C, G, D, F, B♭, A minor, E minor, D minor (cycling) | flow k: ♩ = 80 + 10 × (k mod 7) | every 16 bars, per flow | none | last 8 bars of each flow |
| PAGES-500 | first 20 flows of PAGES-1000 | | | | | | |
| STRESS-100×1000 | 1 000 | 4/4 | C, changing every 100 bars around the circle of fifths (G, D, A, E, B, F♯, D♭, A♭, E♭) | ♩=100 | every 10 bars | none | none |

### A.4 Family parameters

**Activity** (two-state chain; phrase lengths in bars drawn uniformly, inclusive; the first state of each staff is drawn with probability equal to the family's activity fraction):

| Family | Playing phrase | Resting phrase | Activity (expected) |
|---|---|---|---|
| ST (strings) | 12–28 | 1–3 | 0.91 |
| WW | 6–14 | 2–6 | 0.71 |
| BR | 4–8 | 2–6 | 0.60 |
| PC | 2–6 | 4–8 | 0.40 |
| KB (harp, piano, celesta) | 6–12 | 4–8 | 0.60 |
| CH (choir) | 8–16 | 8–16 | 0.50 |
| HN (big band horns): saxes / trumpets / trombones | 8–24 / 6–12 / 6–14 | 2–6 / 4–8 / 4–8 | 0.80 / 0.60 / 0.65 |
| KB-comp (big band piano) | 16–32 | 1–3 | 0.90 |
| GT (guitar) | 12–24 | 1–5 | 0.85 |
| BS (bass) | 24–48 | 1–3 | 0.95 |
| DR (drums) | always | — | 1.00 |

**Rhythm tables** (beat patterns for simple meters; weights in the order drawn). Patterns: Q (1 beat, 1 event); E2 (1 beat, 2 eighths); S4 (1 beat, 4 sixteenths); ES2 (1 beat, eighth + 2 sixteenths); T3 (1 beat, eighth-note triplet, tuplet 3:2); X6 (1 beat, sixteenth sextuplet, tuplet 6:4); H (2 beats, 1 event); DQE (2 beats, dotted quarter + eighth); W (4 beats, 1 event). A pattern longer than the beats left in the bar is redrawn from the 1-beat patterns of the same table.

| Table | Patterns and weights | Events per beat (expected) |
|---|---|---|
| ST | S4 0.55, E2 0.20, ES2 0.15, X6 0.05, Q 0.05 | 3.40 |
| WW | Q 0.20, E2 0.40, S4 0.20, H 0.10, T3 0.10 | 2.00 |
| BR | Q 0.30, E2 0.35, H 0.15, T3 0.15, W 0.05 | 1.27 |
| PC | S4 0.35, E2 0.30, Q 0.20, H 0.15 | 2.04 |
| KB | S4 0.40, E2 0.35, Q 0.15, H 0.10 | 2.32 |
| CH (per voice) | Q 0.50, H 0.30, E2 0.20 | 0.92 |
| HN (big band horns) | E2 0.45, S4 0.25, T3 0.10, Q 0.15, H 0.05 | 2.29 |
| KB-comp (each piano staff) | E2 0.50, Q 0.30, S4 0.10, H 0.10 | 1.64 |
| GT | in a slash region (60% of active bars, chosen per 4-bar group): one rhythm slash per beat; otherwise E2 0.50, Q 0.50 | 1.20 |
| BS (walking) | Q 0.80, E2 0.20 | 1.20 |
| DR voice 1 (cymbals and hi-hat) / voice 2 (kick and snare) | E2 0.70, T3 0.20, Q 0.10 / Q 0.50, E2 0.30, H 0.20 | 2.10 / 1.08 |
| Compound meters (6/8), all families | three eighths 0.50, Q + E 0.30, dotted quarter 0.20 (per dotted-quarter beat) | 2.10 (ST, WW, KB, PC); BR and CH: three eighths 0.20, Q + E 0.40, dotted quarter 0.40 → 1.80 |

**Within patterns:** each event becomes a rest with probability 0.05 (0.10 for BR and PC); a note ties into the next event of its voice with probability 0.05 (the next event then repeats its pitch).

**Pitch walk:** the first note of each phrase is drawn uniformly from the middle third of the comfortable range; each next note moves by a step (±1 scale degree) with probability 0.60, a skip (±2 to ±3 degrees) 0.30, or a leap (±4 to ±7 degrees) 0.10; up or down with probability 0.5, reflected at the range edges; scale degrees from the current key's major or natural-minor scale; with probability 0.10 a note is raised (spelled with a sharp or natural) or lowered (flat or natural) by a semitone. Drums: voice 1 alternates ride (0.7) and closed hi-hat (0.3), with a crash on the first beat of each rehearsal section; voice 2 draws kick (0.5) or snare (0.5), and the last bar of each 8-bar group is a fill on the toms (S4 patterns).

**Chord sizes** (notes per non-rest event): ST except double basses: 1 (0.70), 2 (0.30, a third or sixth below); KB upper staff: 1 (0.10), 2 (0.20), 3 (0.35), 4 (0.35), built downwards in thirds within range; KB lower staff and KB-comp left hand: 1 (0.50), 2 (0.50, octave or fifth); KB-comp right hand: 3 (0.30), 4 (0.50), 5 (0.20); GT outside slash regions: 1 (0.70), 3 (0.30); DR voice 2: 1 (0.85), 2 (0.15, kick and snare together); others: 1.

**Markings:**

| Marking | Rate |
|---|---|
| Articulations on non-rest events (ST, WW, BR, CH) | first articulation 0.60 (staccato 0.35, accent 0.25, tenuto 0.20, marcato 0.10, staccatissimo 0.10); a second one 0.15 |
| Articulations (HN) | first 0.75 (accent 0.25, staccato 0.20, marcato 0.15, tenuto 0.10, fall 0.10, doit 0.05, scoop 0.05, plop 0.05, short fall 0.05); a second one 0.15 |
| Articulations (KB, PC, KB-comp, GT, DR) | first 0.20 |
| Dynamics | on the first event of each playing phrase, and on the first event of every 4th bar within a phrase with probability 0.5 (≈ 0.3 per active staff-bar); HN and big band rhythm section ≈ 0.5 per active staff-bar (every other bar) |
| Hairpins | 0.45 per active staff-bar (crescendo or diminuendo, 1–4 beats, not crossing a phrase end) |
| Slurs | 0.60 per active staff-bar for ST, WW, BR, CH and HN; 0.50 for KB and KB-comp; length 2–8 events within the voice, may cross one barline |
| Text expressions | 0.05 per active staff-bar ("espr.", "dolce", "sub. p", "solo", "tutti"; "fill" over drum fills) |
| Lyrics (CH) | one syllable per non-rest event from a fixed list of 64 neutral syllables; 60% single-syllable words, 40% words of 2–3 syllables (begin, middle, end) |
| Chord symbols (KB-comp, GT; BB documents only) | every 2 beats in active bars, from the cycle Cmaj7, Am7, Dm7, G7, Em7, A7, Dm7, G7, Fmaj7, Fm6, Em7, A7♭9, Dm7, G7sus4, C6, C6, transposed to the current key |
| Pedal lines (piano) | one per 2 active bars |
| Octave lines (KB, ST) | 0.02 per active staff-bar |
| Trill lines (ST, WW) | 0.01 per active staff-bar |
| Glissando lines (ST, BR, harp) | 0.005 per active staff-bar |
| Rehearsal marks, tempo marks | as A.3 (system attachments) |

**BB-DENSE options** (R-17): HN table S4 0.50, E2 0.30, T3 0.20; HN first articulation 1.00 (with falls, doits, scoops and plops making 30% of them) and a second 0.40; dynamics on every active staff-bar; hairpins 0.80 per active staff-bar; drums fills every 4 bars.

### A.5 Expected sizes (computed from A.2–A.4; first generation freezes the real counts, R-21)

Events ≈ Σ over staves (activity × events per beat × voices) × beats in the document; notes ≈ events × 0.95 × mean chord size; markings from the rates above.

| Document | Beats (quarter or compound beats) | Events | Notes | Attachments | Spanners |
|---|---|---|---|---|---|
| RD-1 *(0.2 name)* | 1 068 | ≈ 58 000 | ≈ 76 000 | ≈ 39 000 | ≈ 7 900 |
| ORCH-39×285 | 1 008 | ≈ 53 500 | ≈ 70 000 | ≈ 36 000 | ≈ 7 300 |
| ORCH-40×300 *(0.2 name; 0.1's "-H")* | 1 068 | ≈ 150 000 | ≈ 175 000 | ≈ 95 000 | ≈ 15 000 |
| BB-18×200 | 798 | ≈ 23 000 | ≈ 26 000 | ≈ 16 000 | ≈ 3 500 |
| BB-18×300 | 1 198 | ≈ 35 000 | ≈ 39 000 | ≈ 24 000 | ≈ 5 300 |
| BB-18×40 | 160 | ≈ 4 600 | ≈ 5 200 | ≈ 3 200 | ≈ 700 |
| BB-18×2000 *(0.2)* | 7 998 | ≈ 230 000 | ≈ 260 000 | ≈ 160 000 | ≈ 35 000 |
| SQ-4×64 | 192 | ≈ 1 300 | ≈ 1 500 | ≈ 900 | ≈ 250 |
| PAGES-1000 | 56 000 | ≈ 220 000 | ≈ 330 000 | ≈ 80 000 | ≈ 25 000 |
| PAGES-500 | 28 000 | ≈ 110 000 | ≈ 165 000 | ≈ 40 000 | ≈ 12 500 |
| STRESS-100×1000 | 4 000 | ≈ 350 000 | ≈ 420 000 | ≈ 210 000 | ≈ 50 000 |

These figures are estimates by hand from the parameters and are themselves `[confirm]` until the first generation (R-21: a difference above 15% triggers a check of the implementation against this appendix, and the confirmed counts replace these).

### A.6 Reference styles (for page counts)

| Document | Layout | Page | Staff height | Other |
|---|---|---|---|---|
| ORCH-40×300, RD-1, ORCH-39×285 | full score | 11 × 17 in, portrait | 5 mm | empty staves shown (not hidden), so page counts do not depend on activity |
| BB-18×200, BB-18×300, BB-18×40, BB-18×2000, BB-DENSE, PLUG-18 | full score | 11 × 17 in, landscape (FB §X) | 5.5 mm | empty staves shown |
| all orchestral and big band documents | parts | Letter, portrait (ENG-096) | 7 mm | multi-bar rests on |
| SQ-4×64, PAGES-1000, PAGES-500 | full score | A4, portrait | 7 mm | — |
| STRESS-100×1000 | full score | A0, portrait | 4 mm | parts at A4, 7 mm |

All: margins 12.7 mm; the default bundled music font (DN-07; Bravura during development); the engraving defaults of SPEC-030 at the engine version measured; condensing off and joint layout on unless a benchmark says otherwise, as SPEC-030-R-90 states (registry defaults, this table, the item's own style; collision and magnetic switches on, condensing off) *(0.6, R24: answers the former `[confirm]` SPEC-030; the owner's Q-030-03 on the magnetic-layout default for real scores is unaffected)*. *(0.6, R24; SPEC-035 review R23.)* Staff and system distances: SPEC-035 Appendix A defaults (v0.2) for every document; for the big-band full scores, SPEC-035 Appendix B's proposed big-band values. The ORCH full-score staff height of 5 mm is `[confirm]` C-20.

### A.7 The B-NOTE input sequence

Entered in step-time overwrite mode at the start of the given bar and staff, as eight groups of eight notes, by **commands** (duration, pitch by letter name, accidental, octave, tie, chord note, tuplet), so that the sequence is the same in every workflow profile; each profile's key map turns the commands into keystrokes for the latency run.

| Group | Duration | Pitches (letter names; ↑/↓ = octave change; ♯/♭ = accidental command after the note) |
|---|---|---|
| 1 | E | C D E F G A B C↑ |
| 2 | S | B A G F E D C B↓ |
| 3 | Q | C E G C↑ G E C G↓ |
| 4 | E | D F♯ A D↑ (tie) D C B A |
| 5 | triplet E (tuplet command before the group) | E F G A B C↑ D E |
| 6 | S | F E♭ D C B♭ A G F |
| 7 | dotted E then S, alternating | G A B C↑ D E F♯ G |
| 8 | Q, with a chord note a third above each (chord-note command) | C D E F G A B C↑ |

On ORCH-40×300 the entry starts at bar 100 of Violins I; on BB-18×200, ORCH-39×285, PAGES-1000 (bar 100 of flow 21) and STRESS-100×1000 (bar 500 of the 50th staff) at the stated bar of Trumpet 1 or the stated staff. The sequence is undone (64 single undo steps, measured by B-UNDO) between repetitions so that every repetition starts from the same document.

---

## Appendix B: Traceability of the commission

| Item named in the commission | Where |
|---|---|
| Reference machines; assumptions; `[owner]` for the owner's hardware | §5.1 (R-01 to R-07); Q-01 to Q-03, Q-05 |
| Reference scores as synthetic generators with exact parameters: 39-staff orchestral, 300-bar big band, 1 000-page stress | §5.3; Appendix A (ORCH-39×285, BB-18×300, PAGES-1000; also ORCH-40×300, BB-18×200, STRESS-100×1000 and others) |
| Input-to-screen latency for note entry | PB-001 to PB-004; R-33 to R-36; chains 1 and 2 (§5.7) |
| Incremental relayout after an edit | PB-005 to PB-009, PB-028, PB-031; chain 3; R-68 |
| Full layout | PB-020 to PB-027, PB-029, PB-030 |
| Open | PB-040 to PB-046; chain 4 |
| Save | PB-047 to PB-049, PB-122; chain 6 |
| Autosave | PB-050 to PB-053 |
| Undo | PB-008 to PB-010, PB-143 |
| Playback start | PB-070 to PB-072; chain 5 |
| Audio drop-outs (none at a stated buffer size) | PB-077 to PB-081; R-42 |
| Memory per bar and staff | PB-119 to PB-121; R-46 |
| Export times: PDF, audio, video | PB-090 to PB-103 |
| Warm and cold, percentiles, repetitions | §4 (states); R-11; §5.5 |
| Regression detection in CI: thresholds and noise | §5.9 |
| How results are recorded | §5.10 |
| Reconcile with BENCHMARKS-AND-TESTING (cite, refine, flag conflicts) | throughout; §10 |
| Reconcile with SPEC-010's P-22 and P-23 and the other specifications' targets (coordinator's note of 4 Dec) | §10 X-01, X-06, X-08, X-09, X-12 to X-15; §5.7 |
| Inventory IDs per section | header; §1.3; the "Covers" line of each §5 subsection |

---

## Appendix C: Target concordance *(added in 0.2, R8 finding 10)*

Every performance target in the architecture and the reviewed specifications, and how this specification treats it. "Layer target" means: held in the budget register (R-94) under the owning specification's ID, measured by the named benchmark, and placed inside an end-to-end budget by §5.7 where one applies; it is not restated as a PB row. Document names follow R-18 as of 0.2.

| Source | Target(s) | Treatment |
|---|---|---|
| ARCH §9.2 | open → first page; open → all pages (ORCH-40×300) | adopted: PB-040, PB-041 |
| ARCH §9.2 | save UI-thread ≤ 16 ms; save complete ≤ 400 ms | adopted: PB-047, PB-048 (X-06) |
| ARCH §9.2 | note entry BB-18×200 ≤ 16 ms p95; ORCH-40×300 ≤ 25 / 50 ms | adopted, refined as processing latency: PB-001, PB-002 (X-05; R-33a) |
| ARCH §9.2 | property edit; reflowing edit; undo/redo (ORCH-40×300) | adopted: PB-005, PB-006, PB-007, PB-008 |
| ARCH §9.2 | condensing per edit (ORCH-40×300); condensing and magnetic layout on full layout (39-staff) | adopted: PB-028a, PB-028 (ORCH-39×285); PB-029, PB-030 |
| ARCH §9.2 | scroll and zoom ≤ 16.7 ms p95 | adopted: PB-016 |
| ARCH §9.2 | PDF ≤ 3 s; MIDI ≤ 0.5 s | adopted: PB-090, PB-094 |
| ARCH §9.2 | playback start ≤ 150 ms; with plug-ins ≤ 300 ms; re-preparation ≤ 50 ms | adopted: PB-070, PB-071, PB-073 (ARCH-R-30) |
| ARCH §9.2 | journal cost per transaction ≤ 1 ms; recovery ≤ 3 s; cold start ≤ 3 s | adopted: PB-050, PB-054, PB-130 |
| ARCH §8.7 | idle ≤ 250 MB; model + undo ≤ 120 MB; layout ≤ 200 MB; tiles ≤ 256 MB; total ≤ 900 MB; leaks ≤ 1 MB | adopted: PB-110, PB-113, PB-114, PB-115, PB-117, PB-125 (X-07) |
| ARCH-R-58 | large transactions do not block the UI thread | adopted: PB-140, PB-141, PB-143, PB-055 |
| SPEC-001-R-189 | reference documents RD-1 to RD-4 | §5.3, R-18 (X-01 to X-03) |
| SPEC-001-R-190 | model of RD-1 ≤ 48 MB (SHOULD 32); ≤ 200 B per note SHOULD; empty cells 0 B | adopted: PB-111, PB-119 |
| SPEC-001-R-191 | single-note transaction ≤ 1 ms p99 | layer target (chain 1, B-MODEL) |
| SPEC-001-R-192 | transpose RD-1 ≤ 500 ms; insert 10 bars ≤ 5 ms | transpose adopted end to end: PB-140; insert: layer target (B-MODEL; chain 3) |
| SPEC-001-R-193 | undo/redo model part ≤ 1 ms p99; transposition ≤ 500 ms | layer target (B-MODEL; inside PB-008, PB-143) |
| SPEC-001-R-194, R-195 | snapshot acquisition and memory; position conversion, enumeration, setting resolution | layer targets (B-MODEL) |
| SPEC-001-R-196 | validator RD-1 ≤ 200 ms, RD-3 ≤ 2 s | layer target (chain 6; R-69 report) |
| SPEC-001-R-197 | build RD-1 ≤ 150 ms; serialise ≤ 100 ms | layer target (chains 4 and 6); scaling to ORCH-40×300 `[confirm]` (chain 4) |
| SPEC-001-R-198 | fail at > 10% regression | refined by §5.9 (X-04) |
| SPEC-002-R-159 to R-166 | publication, acquisition, retirement, reclamation, cancellation, scheduling, notification, logging | layer targets (B-RT-*); R-165 inside chain 1 |
| SPEC-002-R-167 | 0 RT-trap violations; 0 drop-outs; callback ≤ 50% | adopted: PB-077, PB-078, PB-081 (X-12; R-08a) |
| SPEC-002-R-168 | journal targets held under bulk I/O | adopted through R-62 (B-UNDERLOAD) and PB-051 |
| SPEC-002-R-169 | runtime memory; 50 cycles; 8-hour session | adopted: PB-125, PB-126 |
| SPEC-002-R-170 | instrumentation ≤ 1% | adopted: R-50, R-104 |
| SPEC-002-R-171 | no runtime stall > 16 ms | adopted within PB-018 (Minor m6 of the review) |
| SPEC-002-R-172 | single-threaded continuation ≤ 10 ms p99 | layer target (B-RT-SCHED); PB-027 related |
| SPEC-002-R-173, R-145 | runtime start ≤ 50 ms; shutdown ≤ 2 s, hard 10 s | adopted: PB-134, PB-135 |
| SPEC-002-R-174 | containment ≤ 5 ms | layer target (B-RT-LOAD) |
| SPEC-002-R-135, R-137, R-138 | runtime overhead; long sessions; 20 documents | adopted: PB-116 derivation, PB-126, PB-128, PB-137 |
| SPEC-002 R-T18 | starvation ≤ 3× | adopted (X-13; B-UNDERLOAD) |
| SPEC-010-P-01 | save UI share ≤ 2 ms | adopted: PB-047 |
| SPEC-010-P-02, P-22 | save complete RD-1 / ORCH-40×300 | adopted: PB-048 |
| SPEC-010-P-03, P-04 | save RD-2, RD-3 | adopted: PB-049 |
| SPEC-010-P-05, P-06 | full verification extra; backup copy | layer targets (B-SAVE-1; chain 6) |
| SPEC-010-P-07, P-09, P-10 | open to validated model RD-1, RD-2, RD-3 | layer targets (B-OPEN-1 from M03); P-10 cited in PB-045 |
| SPEC-010-P-08, P-23 | open to model ready for first page, RD-1 / ORCH-40×300 | layer target in chain 4 |
| SPEC-010-P-11 | file size RD-1 / RD-2 | recorded in the manifest (R-21); layer target |
| SPEC-010-P-12 | save peak ≤ 64 MB | adopted: PB-122 |
| SPEC-010-P-13, P-15, P-18 | content digest; rename/move; external-change check | layer targets (B-SAVE-1, B-LIB) |
| SPEC-010-P-14, P-16 | library scan; project creation | adopted: PB-057, PB-058 |
| SPEC-010-P-17 | data at risk | correctness, not a speed budget (X-21) |
| SPEC-010-P-19, P-20 | subtree encoding; copy package | layer targets (B-SAVE-2; B-PASTE) |
| SPEC-010-P-21 | plug-in state at save ≤ 500 ms | adopted: PB-150 |
| SPEC-020-R-85 | history/journal cost per commit | adopted: PB-050; chain 1 |
| SPEC-020-R-86 | undo model part | as SPEC-001-R-193 (layer target) |
| SPEC-020-R-87 | undo → repainted ≤ 25 ms p95 | adopted: PB-008 (on ORCH-40×300, ARCH's document) |
| SPEC-020-R-88 | jump 1 000 steps ≤ 300 ms | adopted: PB-010 |
| SPEC-020-R-89, R-90 | record written; durable | adopted: PB-051 |
| SPEC-020-R-91 | sustained journal load | adopted: PB-052 |
| SPEC-020-R-92 | single-note record ≤ 512 B | layer target (B-SAVE-2) |
| SPEC-020-R-93 | base snapshot ≤ 400 ms | adopted: PB-053 |
| SPEC-020-R-94 | history ≤ 8 MB | adopted: PB-112 |
| SPEC-020-R-95 | start-up scan | adopted: PB-151 |
| SPEC-020-R-96 | recovery ≤ 3 s | adopted: PB-054 |
| SPEC-020-R-97 | history rebuild ≤ 500 ms | adopted: PB-152 |
| SPEC-020-R-98 | work lost | correctness (X-21) |
| SPEC-020-R-126 | 100 000-primitive step ≤ 100 ms | adopted: PB-143 |
| SPEC-021-R-204, R-208, R-214, R-216 | enabled predicate; notate; range enumeration and remap; respelling | layer targets (B-NOTE, B-SELECT, B-MODEL) |
| SPEC-021-R-205, R-206, R-207 | note entry; linked followers; pitch change | layer targets in chains 1 and 2; PB-145 |
| SPEC-021-R-209 | insert bar ≤ 5 ms | layer target in chain 3 |
| SPEC-021-R-210 | paste ≤ 30 ms p95 | layer target in PB-144 |
| SPEC-021-R-211, R-212, R-213, R-215 | staccato on 20 000 hosts; transpose; re-bar; find | adopted: PB-141, PB-140, PB-142, PB-148 |
| SPEC-021-R-217, R-218 | text-type commits; explode and realise | layer targets (B-EDIT-1, B-BULK) |
| SPEC-021-R-219 | command locality | extended by R-68a (X-14) |
| SPEC-141-R-86 | note entry with followers | adopted: PB-145 (end to end); command share as SPEC-021-R-206 |
| SPEC-141-R-87 to R-94 *(0.3)* | link creation, Re-sync, overhead, bar insertion, open, markers, panel | rows PB-153 to PB-160 (command shares and link overheads; the documents "RD-1 + links" are SPEC-901-R-163's, *0.5: was cited as R-162*) |
| SPEC-021-R-220 | quality targets | not performance; SPEC-901 |
| SPEC-023-R-150, R-151, R-152 *(0.4, A-XREF-2)* | remap of a 20 000-ID list; extend, shrink, staff extension, navigation, select bar; select all, select all in a staff, range → list of the whole of RD-1 (RD-1) | layer targets (B-SELECT). They are stated on RD-1, so by R-18 they are not the engine share of PB-011 to PB-013 on ORCH-40×300 `[confirm]` C-18 |
| SPEC-023-R-153, R-154, R-159 *(0.4)* | select similar, whole score; five-criterion query to the new selection and live count; parse and validate a query text (RD-1) | layer targets (B-FIND, with PB-148) |
| SPEC-023-R-155 to R-158, R-160 *(0.4)* | Copy and flavours published on E; MusicXML flavour on request; decode another instance's private flavour; memory of a list selection and of the clipboard slot; Paste enabled predicate (RD-2, RD-1) | layer targets (**B-CLIP**, new); R-157 precedes SPEC-021-R-210's paste and so lies outside PB-144's command share `[confirm]` C-18 |
| SPEC-023-R-161 *(0.4)* | R-151 and R-155 on RD-3 (STRESS-100×1000) within 20% of RD-1 and RD-2 | layer target: the R-151 half in B-SELECT, the R-155 half in B-CLIP; a command-layer rule like SPEC-021-R-219, end-to-end locality being R-68a's |
| SPEC-023-R-162 *(0.4)* | quality targets (selection property tests, query golden set, clipboard round trip) | not performance; SPEC-901 |
| SPEC-023-R-163 *(0.4)* | the gating rule for R-150 to R-161 | applied by this table and the catalogue (B-SELECT, B-FIND, B-CLIP) |
| SPEC-012-P-01, P-02, P-04, P-05 *(0.5, R16)* | MusicXML import → first page (ORCH-40×300, BB-18×200); peak import memory; MusicXML export | adopted: PB-055, PB-056, PB-124, PB-095 (already) |
| SPEC-012-P-03 *(0.5)* | layer shares of P-01: S0–S2 ≤ 0.5 s; S3–S5 ≤ 0.8 s; S6–S7 ≤ 0.6 s; ≥ 1.1 s left for first-page layout and reserve | layer targets (B-IMPORT, layer timestamps) inside PB-055 by R-71; the layout share is SPEC-032's `[confirm]` C-19 |
| SPEC-012-P-06, P-08 to P-11 *(0.5)* | `.mxl` export; clipboard MusicXML read; limit refusals; cancellation | adopted: PB-161, PB-162, PB-163, PB-164, PB-165 |
| SPEC-012-P-07 *(0.5)* | clipboard MusicXML flavour, 8 bars × 18 staves, ≤ 200 ms off E | layer target with SPEC-023-R-156 (B-CLIP); SPEC-012 names BB-18×200 and SPEC-023 RD-2, which are one document (R-18) |
| SPEC-012-P-12 to P-14 *(0.5)* | determinism, fuzzing, round-trip pass rate | not performance; SPEC-901 (R-31, R-86, R-34) |
| SPEC-013-P-01 to P-03 *(0.5)* | MIDI export (notated, performed), near-linearity | adopted: PB-094 (P-02's preparation share `[confirm]` SPEC-060), R-69a |
| SPEC-013-P-04, P-05, P-08 *(0.5)* | MIDI import dialog; preview update; performed-file import | adopted: PB-166, PB-167, PB-168 (B-MIDI-IMPORT, new) |
| SPEC-013-P-06, P-07, P-10 *(0.5)* | exact-file import → first page; peak import memory | held under PB-055, PB-056 and PB-124's limits, measured by B-MIDI-IMPORT on the notated MIDI exports |
| SPEC-013-P-09 *(0.5)* | layer shares of P-06 | layer targets (B-MIDI-IMPORT) by R-71 `[confirm]` C-19 |
| SPEC-013-P-11 to P-13 *(0.5)* | limit refusals; cancellation | adopted: PB-163, PB-164, PB-165 (shared with SPEC-012) |
| SPEC-013-P-14, P-15 *(0.5)* | determinism, fuzzing | not performance; SPEC-901 |
| SPEC-013 L12 *(0.5; SPEC-013 review R13 m9)* | parser memory ceiling (≈ 1.3 GB above the input at the limits) | not a budget; to be checked against PB-124's measurement on the largest C6 file `[confirm]` C-19 |
| SPEC-050 T-01 to T-14, T-18 *(0.5, R16; SPEC-050 C-050-09)* | display-list emission, damage, tile rendering, hit tests, memory, fallback | layer targets of chains 1 to 4 (R-71; §5.7 "display-list update and re-rasterisation"), measured by B-DL (new, T0 from M05) and the end-to-end benchmarks SPEC-050 T-050-23 names. Targets stated per DPR are held at DPR 1 on RM-W0 and at DPR 2 on RM-M, as SPEC-050 §8's preamble states (SPEC-050 review R14 m16) |
| SPEC-050 T-11 *(0.5)* | display document of the full score ≤ 64 MB | layer target inside PB-114 / PB-120 (layout). Display documents of layouts not shown in any view (part layouts laid out in the background) are either evictable caches or accounted under PB-114 `[confirm]` C-19 (R14 m16) |
| SPEC-050 T-15 to T-17 *(0.5)* | timing-hook overhead; glyph and position accuracy | T-15 under R-50; T-16 and T-17 are quality targets (SPEC-901) |
