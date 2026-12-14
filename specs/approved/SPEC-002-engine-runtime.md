# SPEC-002: Engine runtime

| Field | Value |
|---|---|
| ID | SPEC-002 |
| Title | Engine runtime: execution contexts and threads, snapshot publication and reading, memory reclamation, task scheduling and cancellation, the real-time audio boundary, error handling, invariant checking, logging, determinism, resource limits, and the single-threaded (WebAssembly-capable) mode |
| Status | **Reviewed (agent)** (not yet approved by the owner) |
| Version | 0.4 |
| Date | 4 Dec 2026 (0.1 and 0.2); 9 Dec 2026 (0.3, combined re-review R16); 10 Dec 2026 (0.4, combined engraving consistency pass R24) |
| Authoring session | `sessions/2026-12-04-A-SPEC-002-engine-runtime-restart.prompt.md` (fresh specification agent, environment ENV-A). The first attempt (`sessions/2026-12-01-A-SPEC-002-engine-runtime.prompt.md`) wrote nothing. |
| Depends on | SPEC-001 v0.2 (Reviewed (agent)); ARCHITECTURE v0.3 and BENCHMARKS-AND-TESTING v0.3 (Reviewed (agent)); SPEC-020 v0.3 (Reviewed (agent), after review R4); SPEC-010 v0.3 (Reviewed (agent), after review R3); SPEC-021 v0.3 (Reviewed (agent), after review R5). *(0.2: v0.1 was written against SPEC-010 and SPEC-021 v0.2 Drafts; the requirements cited from them are unchanged in substance in v0.3.)* `[confirm]` marks remain where this spec asks another spec to agree to something it does not yet say (§10.2) |
| Reviewers | R6 (`sessions/2026-12-04-R6-review-SPEC-002.prompt.md`), fresh agent; review in `reviews/SPEC-002-review-R6.md`. No Blockers; its 13 Major findings and five small Minor findings (m1, m2, m4, m17, m21) are applied in 0.2; the other Minor findings are open (§10.4) |
| Inventory items covered | **Primary:** APP-031 and BUG-032 (responsiveness: editing never waits for background work), APP-146 (fast after start-up), APP-149 (background start-up preparation), APP-150 (adaptive performance profiles: the runtime settings they change), APP-151 (editing always ahead of background work; no loss of accuracy for speed), APP-152 (runtime side: only stale work is cancelled, nothing global is redone), APP-032 (large scores: memory and scheduling), APP-034 (web version stays possible: single-threaded mode), APP-030 (offline: the runtime never needs a network), PLY-137 (hybrid audio: the real-time hand-over and invalidation rules), PLY-146 (runtime side of plug-in isolation: no wait on a host process), FIL-015, FIL-016, FIL-024 (runtime side: the journal and save writers' threads and their priority; the file-side rules stay in SPEC-010 and SPEC-020), COM-031 and COM-032 (the log lines that crash reports may carry, and their cleaning), APP-114 (diagnostics: runtime counters), NOT-082 and NOT-083 (runtime side of the model: snapshots across threads), CND-062 and ENG-051 (determinism and bounded passes, runtime side), PLY-023 (seeded randomness), COM-045 (tests never weakened). **Supporting:** APP-033, APP-147, APP-153 (the counters and test hooks that benchmarks use); *(0.2, review R6 m21)* COM-029 (signing keys and secrets never in logs, R-102), COM-008 and COM-030 (the runtime side of the crash path, R-86), PLY-112 (video and other exports rendered in the background, R-36 Bulk). |
| Companion documents | `architecture/ARCHITECTURE.md` §4.1 (`core`, `platform`), §6, §7, §8.2, §8.4, §8.7, §9; `architecture/BENCHMARKS-AND-TESTING.md` §3 |

---

## 0. Summary for the owner (plain language)

This document describes the **engine room** of Jubelle Next: how the program splits its work between the parts of your computer's processor, so that typing a note never waits for page layout, playback never stutters because something else is busy, and nothing you do is ever lost or garbled because two parts of the program looked at the score at the same moment.

The main choices, and why:
1. **One place edits, everyone else reads frozen copies.** Only one part of the program (the "editing thread", which is the one that also runs the windows) ever changes a score. Every edit produces a new frozen copy of the score, cheaply, sharing everything that did not change (SPEC-001 calls these *snapshots*). Layout, playback preparation, autosave and export each read whichever frozen copy they were given. Nobody waits for anybody.
2. **The sound never waits.** The part that feeds your speakers runs under strict rules: it never waits, never asks for memory and never touches files. It never even looks at the score: it plays small, ready-made blocks of notes that other parts prepare for it in advance.
3. **Old copies are cleaned up quietly, in the background.** When nobody needs an old frozen copy any more, its memory is given back by a background helper, never by the editing thread or the sound.
4. **Background work is ranked and can be called off.** What you see on screen is laid out first; the rest of the score follows; exports come last. If you edit while the program is still working on the previous version, that out-of-date work is stopped and restarted on the new version.
5. **Errors are handled, not hidden.** If something inside Jubelle goes wrong, the edit is undone, your score stays as it was, the problem is written to a log, and you are offered Report a Bug. Your work outranks everything else: for example, if a save fails while you are closing a score, the score stays open with your changes (question Q-07). Very large edits (a whole-score transposition, a big import) never freeze the window: the score shows "working…" while the change is applied in small pieces.
6. **Logs never contain your music.** The program's log files record what the program did, never titles, file names, lyrics, notes or your name.
7. **Same input, same result.** Laying out, playing or exporting the same score gives the same result every time, however many processor cores your computer has, and the engraving decisions are the same on Windows and macOS.
8. **A one-lane version exists for a future web companion.** The engine can also run everything in one lane (no parallel threads), which a future browser version would need. It is slower, but gives the same results.

Questions for you are in §10.

---

## 1. Scope and non-goals

### 1.1 Scope
This specification defines, for the engine libraries (ARCHITECTURE §4.1 layers L0 to L5, `arrange`, `analysis` and the toolkit-free `scripting` core) and for the hosting application's obligations towards them:
- the **execution contexts** (threads and thread-like roles) and what work may run in each (§5.1);
- how SPEC-001's immutable **snapshots are published** by the writer and **acquired and held** by readers on other threads (§5.2);
- **memory reclamation** of superseded snapshots and of other shared immutable objects (§5.3);
- the **task scheduler**: priorities, dependencies, cancellation of stale work, starvation and priority-inversion rules, thread counts (§5.4);
- the **real-time audio boundary**: what the audio thread may do, how prepared data reaches it and how retired data leaves it (§5.5);
- I/O contexts, callbacks from the operating system and third-party code, and waits on other processes (§5.6);
- **synchronisation rules**: which locks may exist, where, and in what order (§5.7);
- the **error-handling policy**: result values, the exception rule, containment boundaries, out-of-memory and fatal errors (§5.8);
- **invariant and contract checking** in debug, test and release builds, and the build flavours (§5.9);
- **logging**: levels, records, local files and rotation, privacy, the real-time log path (§5.10);
- **determinism**: what must be identical across runs, thread counts and platforms, and the coding rules that guarantee it (§5.11);
- **resource limits** and the memory governor (§5.12);
- the runtime side of **start-up, document open and close, and shutdown** (§5.13);
- the **single-threaded mode** and how a WebAssembly-capable build degrades (§5.14).

### 1.2 Non-goals (and where they go)
| Not here | Where |
|---|---|
| The score model, its snapshots' *contents*, transactions, change sets, invariants | SPEC-001 (this spec only says how snapshots move between threads) |
| Undo history, the journal's file format, checkpoints, recovery procedure | SPEC-020 `[confirm]` (this spec gives the journal writer its thread, priority and queue rules) |
| Save pipeline, container, backups, file-system operations | SPEC-010 `[confirm]` |
| Editing commands and the large-edit path's musical content | SPEC-021 `[confirm]` (this spec gives the path its scheduling and revision-check mechanics) |
| Layout stages, caches and the layout quantum | SPEC-032, SPEC-034 (not yet written); this spec defines only how layout *jobs* are scheduled and cancelled |
| Audio graph, sampler, device handling, plug-in host protocol | SPEC-070, SPEC-071, SPEC-075 (not yet written); this spec defines only the real-time rules and the hand-over mechanisms they must use |
| Crash handler process, crash-report contents and sending; Report a Bug | ARCHITECTURE §10.5, §10.6; SPEC-101, SPEC-123 (this spec defines the log data they may include) |
| Script sandbox and its API | ARCHITECTURE §8.3; SPEC-110 (this spec defines only its scheduling and limits) |
| Performance budgets per user operation and the benchmark protocol | ARCHITECTURE §9.2; SPEC-900 (this spec sets targets for the runtime's own mechanisms) |
| The UI toolkit and its event loop | DN-01, SPEC-090 (this spec is toolkit-independent; §5.1 states what any event loop must provide) |
| Any concrete library choice | `DEPENDENCIES.md`. This spec needs **no new dependency**: everything here is implementable with the C++20 standard library and the `platform` layer (ARCH §12.1, D-004). |

### 1.3 Inventory coverage by section
| Section | Inventory items |
|---|---|
| §5.1 Execution contexts | APP-031, APP-151, BUG-032, APP-034 |
| §5.2 Snapshots across threads | NOT-082, NOT-083, APP-151 |
| §5.3 Reclamation | APP-032, APP-153 (leaks across open and close) |
| §5.4 Scheduling and cancellation | APP-031, APP-146, APP-149, APP-150, APP-151, APP-152, ENG-051 |
| §5.5 Real-time audio boundary | PLY-137, PLY-146, APP-153 (drop-outs) |
| §5.6 I/O and foreign callbacks | FIL-015, FIL-016, FIL-024, PLY-146 |
| §5.8 Errors | FIL-024 (never lose the last valid version), COM-045 |
| §5.9 Checking | NOT-082, COM-045 |
| §5.10 Logging | COM-031, COM-032, APP-114, APP-030 |
| §5.11 Determinism | ENG-051, CND-062, PLY-023, NOT-031 (deterministic arranging), APP-151 ("no loss of accuracy") |
| §5.12 Resource limits | APP-032, APP-150, APP-153 |
| §5.13 Lifecycle | APP-146, APP-149, FIL-016 |
| §5.14 Single-threaded mode | APP-034 |

---

## 2. Inputs used

**Owner:**
- `inputs/user/2026-11-14 Requirements (authoritative).md` (REQ), "Performance, stability, and reliability": "Improve memory management and background processing", "Fix existing crashes, freezes, and performance problems", "Ensure saving never corrupts the last valid version of a score".
- `inputs/user/2026-12-01 Jubelle Next - Begin the Independent Development Process.md` (BR) §7 (independent engine; testable milestones), §8 (performance and repeatable benchmarks), §9 (provenance).
- `inputs/user/2026-12-01 Owner messages (verbatim).md` (OM), 17:47 (independently implemented systems), 18:18 (clean-room separation).

**Screened:**
- `inputs/screened/feature-brief.md` (FB): §M (performance initiative: "editing always ahead of background work", hybrid audio "invalidated automatically on any change", adaptive profiles, "no loss of accuracy, stability or compatibility for benchmark gains"); §I and §O (crash reports and Report a Bug: local, cleaned of personal data); §U (standing rules: offline; never weaken tests; signing keys never in logs); §Y (crash-report contents, "cleaned last log lines"; "no random timing"); §AK (the notation core "buildable without the GUI toolkit and without threads"; file-access and audio-output abstractions; no native plug-ins on the web).
- `inputs/screened/condensing-requirements.md` (CR): bounded layout passes and convergence ("must never loop").

**Specifications and architecture in this repository:**
- `specs/SPEC-001-score-data-model.md` v0.2: §3 P8; §8.2 (R-170 to R-175, R-208); §8.4 (R-176 to R-178); §8.5 (R-179); §8.6 (R-180, R-181); §8.7 (R-182 to R-186); §10 (R-189 to R-198); §11 (R-201, R-203).
- `architecture/ARCHITECTURE.md` v0.3: P3, P4, P5, P6, P7; §4.1 (ARCH-R-01, R-02, R-64); §5.1 (ARCH-R-07 to R-10); §5.2 (ARCH-R-12, R-15, R-58); §5.3 (ARCH-R-16 to R-21); §5.4 (ARCH-R-22); §5.6 (ARCH-R-24 to R-27); §5.8 (ARCH-R-29, R-30); §5.9; §6 (ARCH-R-31 to R-35); §7 (ARCH-R-36, R-37); §8.2 (ARCH-R-38 to R-40); §8.3 (ARCH-R-41); §8.4 (ARCH-R-42); §8.6; §8.7; §9.2 (ARCH-R-44).
- `architecture/BENCHMARKS-AND-TESTING.md` v0.3 (BENCH-T): §3.1 (BT-R-07), §3.2, §3.3, §3.4, §3.6, §3.7.
- `ROADMAP.md` v0.3: M01 scope and exit criteria; spec catalogue (SPEC-002 needed by M01); `DECISIONS.md` D-004 (C++20), D-009 (numbering).
- `specs/SPEC-010-native-project-format.md` v0.3 (Reviewed (agent)): §5.1 (R-02), §5.5 (R-41, R-48, R-49, R-50, R-52), §5.8 (R-72), §6 (INV-08), R-15. *(0.2: v0.1 cited v0.2.)*
- `specs/SPEC-020-undo-journal-recovery.md` v0.3 (Reviewed (agent); its v0.3 changes to segments, base retention and the dirty test do not affect the requirements cited here): §5.11 (R-117, R-118), §6.4 (R-51 to R-54), §6.5 (R-55), §10 (R-85 to R-98, R-126).
- `specs/SPEC-021-editing-operations.md` v0.3 (Reviewed (agent)): R-002, R-005, R-203. *(0.2: v0.1 cited v0.2.)*
- *(0.2, review R6)* WG21 paper P0233R0, M. M. Michael, M. Wong et al., "Hazard Pointers" (the store-load fence between announcing a hazard and re-validating); Boost.Atomic documentation, "Usage examples: reference counting" (release decrement, acquire fence before deletion); the C and C++ floating-point environment (`<cfenv>`), which is per thread.
- `FEATURE_INVENTORY.md` (Draft 1).

**Public literature and standards (concepts only, restated in our own words):**
- ISO/IEC 14882:2020 (C++20): the memory model (atomics, happens-before, `memory_order`), `std::atomic`, `std::jthread` and `std::stop_token`.
- M. M. Michael, "Hazard Pointers: Safe Memory Reclamation for Lock-Free Objects", *IEEE Transactions on Parallel and Distributed Systems* 15(6), 2004.
- K. Fraser, *Practical Lock-Freedom*, PhD thesis, University of Cambridge, 2004 (epoch-based reclamation).
- T. E. Hart, P. E. McKenney, A. D. Brown, J. Walpole, "Performance of memory reclamation for lockless synchronization", *Journal of Parallel and Distributed Computing* 67(12), 2007 (comparison of reclamation schemes).
- P. E. McKenney, J. D. Slingwine, "Read-Copy Update: Using Execution History to Solve Concurrency Problems", 1998 (grace periods).
- R. D. Blumofe, C. E. Leiserson, "Scheduling Multithreaded Computations by Work Stealing", *Journal of the ACM* 46(5), 1999.
- D. Chase, Y. Lev, "Dynamic Circular Work-Stealing Deque", SPAA 2005.
- L. Lamport, "Specifying Concurrent Program Modules", *ACM TOPLAS* 5(2), 1983 (single-producer single-consumer ring buffers).
- M. Herlihy, N. Shavit, *The Art of Multiprocessor Programming* (2nd ed., 2020): progress conditions (wait-free, lock-free), queues.
- L. Sha, R. Rajkumar, J. P. Lehoczky, "Priority Inheritance Protocols: An Approach to Real-Time Synchronization", *IEEE Transactions on Computers* 39(9), 1990 (priority inversion).
- R. Bencina, "Real-time audio programming 101: time waits for nothing" (2011).
- C. Okasaki, *Purely Functional Data Structures* (1998) (persistent structures, as cited by SPEC-001).
- G. L. Steele Jr., D. Lea, C. H. Flood, "Fast Splittable Pseudorandom Number Generators", OOPSLA 2014 (SplitMix64).
- IEEE 754-2019 (floating-point arithmetic: which operations are correctly rounded and therefore reproducible).
- D. Monniaux, "The pitfalls of verifying floating-point computations", *ACM TOPLAS* 30(3), 2008 (sources of cross-platform floating-point differences).
- RFC 5424 (The Syslog Protocol): severity levels, used only as a reference for level names; no syslog transport is used.
- JSON Lines (jsonlines.org), for the log file format.
- WebAssembly Core Specification 2.0 (W3C), and the W3C Web Audio API (AudioWorklet), for the constraints of §5.14 (concepts only).

**Black-box knowledge:** none of other notation programs is used. Where the current Jubelle is mentioned, it is through FB, as observations.

No source code of any notation program was consulted, and no internal design of any notation program is described here.

---

## 3. Design principles (the reasoning behind the runtime)

**RP1. One writer, many readers, no shared mutable music.** SPEC-001 already chooses immutable snapshots with structural sharing (SPEC-001-R-182, R-183) and a single writer context (SPEC-001-R-174; ARCH-R-31). The runtime's job is to make that choice *safe and cheap* across threads: publication must be a constant-time hand-off, acquisition must not block the writer, and reclamation must not land on a thread that cannot afford it. Every other design decision below follows from keeping musical data immutable once shared.

**RP2. Responsiveness is a scheduling property, not a hope.** "Editing always ahead of background work" (FB §M; APP-151) cannot be guaranteed by making background work fast. It needs (a) an editing thread that never waits on background work, (b) priorities, (c) work split into pieces small enough that a higher-priority piece can start soon, and (d) cancellation of work that a newer edit has made useless. §5.4 specifies all four.

**RP3. The audio thread lives in a separate world.** Real-time audio must deliver every buffer on time (Bencina 2011). The safest way to guarantee that it never waits, allocates or frees is for it to **never touch the shared model or any reference-counted structure whose release could free memory**. It sees only pre-built blocks and fixed-size messages. This is stricter than ARCH-R-34 requires literally, and it is chosen because it makes the rule checkable by construction rather than by inspection.

**RP4. Never lose work outranks fail-fast.** ARCH-R-40 settles this for user documents. The runtime therefore defines *containment boundaries* (a transaction, a job, a document, a helper process) at which a programming error is caught, the affected unit is abandoned, and the rest continues. Debug and test builds still stop at the first violation, so that bugs are found.

**RP5. Privacy by construction in logs.** A rule that says "don't log personal data" is broken by the first careless line. The logging interface therefore accepts only *typed* parameters, and anything that could carry user text has a type that the logger always redacts (§5.10). A canary test proves it.

**RP6. Determinism is designed in, not tested in.** Same input, same output (ARCH P4) is achieved by rules that remove every source of variation (scheduling order, unordered containers, floating-point contraction, platform maths libraries, locale, clocks, unseeded randomness), and then confirmed by tests that vary exactly those sources (thread count, scheduling order, platform).

**RP7. One engine, two execution modes.** The same engine code runs on a thread pool (desktop) or in one cooperative loop (tests and a future WebAssembly build; FB §AK; ARCH-R-64). Engine code therefore never creates threads or waits on them directly: it submits jobs to an *executor* and receives results as continuations. The single-threaded mode then costs nothing in the desktop build.

---

## 4. Concepts and definitions

| Term | Definition |
|---|---|
| **Execution context** | A role in which code runs, with its own rules: E, W, IO, RT, F, LOG (§5.1). In the threaded mode each context maps to one or more OS threads; in the single-threaded mode all non-RT contexts map onto one loop. |
| **E (editing context)** | The single context that owns all open documents' writable state: it runs transactions, commits, publishes snapshots and delivers change notifications. On the desktop it is the UI thread (ARCH §8.1); in `jubelle-cli` and tests it is the harness's main loop. Also called the *writer* or *owner thread*. *(0.2, review R6 m2)* The other specifications' names for it are synonyms: SPEC-001's **writer context**, SPEC-020's **editing thread**, SPEC-010's and ARCHITECTURE's **UI thread**. |
| **W (worker context)** | Threads of the worker pool that run jobs (§5.4). |
| **IO (I/O context)** | Threads that perform blocking file operations for the journal, saves, checkpoints and exports (§5.6). |
| **RT (real-time context)** | The audio device callback thread (and, in offline rendering, the render loop that runs the same code; §5.5). |
| **F (foreign callback context)** | Any thread created by the operating system or by third-party code that calls into Jubelle: MIDI input, device change notifications, file-watcher callbacks, power notifications. |
| **LOG** | The log writer thread (§5.10). |
| **Snapshot** | An immutable view of one committed revision of one document (SPEC-001-R-182). |
| **Publication cell** | Per document, the single place from which readers obtain the latest published snapshot (§5.2). |
| **Snapshot handle** | A counted, owning reference to a snapshot held by a reader. While any handle exists, the snapshot and everything it shares remain valid. |
| **Retire / reclaim** | To *retire* an object is to declare that no new reference to it can be created. To *reclaim* it is to free its memory once no existing reference remains. |
| **Grace period** | An interval after which every reader that could have seen a retired object has provably finished with it (McKenney and Slingwine). |
| **Job** | A unit of work submitted to the scheduler: a function, its inputs (always immutable or owned), a priority class, a cancellation token, optional dependencies, and a result destination (§5.4). |
| **Supersession key** | A value naming *what* a job computes (e.g. "layout of layout L, region R, document D"). A newer job with the same key and a newer revision makes the older one stale. |
| **Stale** | A job or result computed from a revision older than the one its consumer now needs. |
| **Cancellation token** | A flag shared between the scheduler and a job, set when the job becomes stale or its document closes; the job checks it at *checkpoints*. |
| **Checkpoint (cancellation)** | A point in a job's code where it checks its token and may yield; not to be confused with SPEC-020's journal checkpoints, which this spec calls **journal checkpoints**. |
| **Executor** | The interface through which engine code submits jobs and continuations; implemented by the thread pool, the single-threaded loop and the deterministic test executor (§5.4.7). |
| **Containment boundary** | A unit at which an internal error is caught and contained: transaction, job, document, helper process (§5.8.3). |
| **Prepared block** | An immutable, self-contained block of data built off RT for RT's use: performance events for a time range, a graph configuration, a sample-region map (§5.5). |
| **RT epoch** | A counter that RT increments once per audio callback; used to know when RT can no longer be using a retired prepared block (§5.5.3). |
| **Build flavour** | One of: Release, Release-checked, Debug, Test, and the sanitizer and RT-trap test builds (§5.9.1). |
| **Memory governor** | The runtime component that accounts for evictable memory (caches) and evicts it under pressure (§5.12.2). |
| **Single-threaded mode** | The engine running with one OS thread for all non-RT contexts, cooperatively (§5.14). |

---

## 5. Normative requirements

Requirement keywords MUST, SHOULD and MAY are used as in RFC 2119. Requirements from other documents are cited, not repeated, except where this spec refines them.


### 5.1 Execution contexts and what may run where
*Covers APP-031, APP-151, BUG-032, APP-034.*

**SPEC-002-R-01** The runtime MUST provide exactly these execution contexts: **E**, **W**, **IO**, **RT**, **F** and **LOG** (§4). Every engine function that has a context restriction MUST declare it in its interface documentation as one of: *E only*, *not RT*, *any non-RT*, *RT-safe* (callable from RT and every other context), or *F-safe* (callable from a foreign callback). A function without a declaration is *any non-RT*.

**SPEC-002-R-02** The following table is normative. "Yes" means permitted; "no" means forbidden; a number refers to a requirement that sets the limit.

| Activity | E | W | IO | RT | F | LOG |
|---|---|---|---|---|---|---|
| Mutate a document (transactions, commit, publish) | yes (only here; SPEC-001-R-174) | no | no | no | no | no |
| Read a snapshot | yes | yes | yes | **no** (R-55) | no | no |
| Allocate or free heap memory | yes, within budgets (R-07) | yes | yes | **no** | no (R-66) | yes |
| Blocking file or network I/O | **no** (R-06) | no, except through IO (R-63) | yes | no | no | yes (its own files) |
| Wait on a lock | leaf locks only (R-71) | yes (R-70) | yes | **no** | no | yes |
| Wait for a job or another thread | **no** (R-05) | only by helping (R-44) | yes, bounded | no | no | no |
| Wait for another process | **no** | bounded, with deadline (R-68) | bounded | no | no | no |
| Log | yes (non-blocking) | yes | yes | RT path only (R-109) | yes (non-blocking) | — |
| Call the UI toolkit | yes (via the app layer only) | no | no | no | no | no |
| Run scripts | no (R-46) | yes | no | no | no | no |

**SPEC-002-R-03** **One E per process.** All documents of a process MUST share one E context. *Reasoning: commands, menus, the clipboard and cross-document operations (SPEC-020-R-82) are naturally serialised in one place; editing work per commit is small (SPEC-001-R-191: ≤ 1 ms p99), so one context is not a bottleneck; and a single owner removes every write-write race (ARCH-R-31).*

**SPEC-002-R-04** **E dispatcher interface.** The engine MUST NOT depend on any UI toolkit's event loop (ARCH-R-01, P7). It MUST define an abstract **E dispatcher** with these operations, which the application implements on its toolkit's event loop and `jubelle-cli` implements on its own loop:
1. `post(continuation)`: enqueue a continuation to run on E, in FIFO order with respect to other posts from the same thread; callable from any non-RT context and from F;
2. `isE()`: whether the calling thread is E;
3. `requestIdleCallback(continuation)`: run once E has had no input event for a given time (used for journal idle flushes, SPEC-020-R-52, and low-priority E work);
4. `frameTick` notification: called by the host once per display frame (or every 16 ms when there is no display), used for coalescing (§5.2.4).
Posted continuations MUST run in a bounded time per continuation (R-07) and MUST NOT re-enter the event loop (no nested event loops inside engine code).

**SPEC-002-R-05** **E never waits on background work.** Code running on E MUST NOT block waiting for a job, a worker, IO, LOG, the audio device, a plug-in host or any other process. Results reach E only as posted continuations. The only waits allowed on E are: leaf locks (R-71); the bounded, user-visible waits defined elsewhere (closing or quitting while a save is in progress, SPEC-010-R-50, which MUST run a *nested progress state*, not a blocking wait, so that the window repaints). *(0.2, review R6 m17)* A "progress state" is a UI state driven by continuations (R-178), never a nested event loop (R-04). *Reasoning: APP-151 and BUG-032; one blocked E freezes every window.*

**SPEC-002-R-06** **No blocking I/O on E.** E MUST NOT open, read, write, flush, stat or enumerate files, nor resolve network names. Configuration values needed on E are read at start-up by IO and handed over (§5.13). Exceptions: none in release builds. Debug builds MUST detect file-system calls on E through the `platform` file interface and report them as contract violations (§5.9).

**SPEC-002-R-07** **E work budget.** A single continuation or command executed on E MUST complete within **16 ms** at p99 on the reference machines (one frame at 60 Hz), and within **50 ms** in every case covered by the ARCHITECTURE §9.2 budgets; work that cannot meet this MUST use the large-edit path (ARCH-R-58; SPEC-021-R-203) or be split into a job. *(0.2, review R6 M1)* A transaction too long for this budget (applying a large edit, or undoing, redoing or jumping across a large step: ARCH-R-58 item 4, SPEC-001-R-192, R-193, SPEC-020-R-118, R-126) MUST be applied in slices under R-176; the budget then applies to each slice. A **stall detector** (R-148) records every E continuation longer than 100 ms.

**SPEC-002-R-08** **Worker contexts are interchangeable.** Jobs MUST NOT assume which worker runs them, nor keep state in thread-local storage between jobs, except per-thread caches that are semantically invisible (scratch buffers, allocator caches) and that are cleared or reused without affecting results (§5.11).

**SPEC-002-R-09** **Engine code never creates threads.** Engine modules MUST obtain concurrency only from the executor (§5.4.7) and IO lanes (§5.6). Only the runtime (`core` with `platform`) creates OS threads. Third-party libraries that create their own threads MUST be listed in `DEPENDENCIES.md` with that fact, and their threads are F contexts for the purposes of this spec. *Reasoning: RP7; thread counts must be controllable for adaptive profiles (APP-150) and for the single-threaded mode.*

**SPEC-002-R-10** **Thread naming and identity.** Every thread the runtime creates MUST carry a name that states its context and index (e.g. `jn-W3`, `jn-IO-journal`), visible to OS debuggers and profilers, and a runtime **context tag** readable by the logger and by the debug checks of §5.9.

**SPEC-002-R-11** **OS thread priorities.** Through the `platform` layer:
- RT MUST run at the highest priority class the OS offers for audio (on Windows, the multimedia class scheduler's audio task category; on macOS, the real-time thread policy, joined to the audio device's workgroup where the OS provides one) `[confirm]` in SPEC-070;
- E MUST run at the normal interactive priority the OS gives a foreground UI thread;
- W threads MUST run at normal priority or one step below it, never above E;
- the journal IO lane MUST run at normal priority (its 1 s durability target, SPEC-020-R-52, must hold while W is saturated); the bulk IO lane and LOG MAY run below normal;
- on macOS, quality-of-service classes MUST be mapped consistently: E user-interactive, W user-initiated, bulk IO and LOG utility.
No engine code other than the `platform` layer MAY change thread priorities.

**SPEC-002-R-12** **Thread-affinity assertions.** Functions declared *E only* or *not RT* (R-01) MUST check their context in Debug and Test builds and report a contract violation when called elsewhere (§5.9). The check MUST compile to nothing in Release builds.

### 5.2 Publishing and reading snapshots
*Covers NOT-082, NOT-083, APP-151. Refines SPEC-001-R-182 to R-186 and ARCH-R-32.*

#### 5.2.1 The publication cell
**SPEC-002-R-13** Every open document MUST have one **publication cell** holding a snapshot handle to its latest committed revision. Only E MAY write the cell. Publication MUST happen as the last step of a commit (SPEC-001-R-170), before change notifications are delivered (SPEC-001-R-177), so that every notification refers to a snapshot that any reader can already acquire.

**SPEC-002-R-14** **Publication cost.** Publishing MUST be **wait-free** for E (it completes in a bounded number of its own steps whatever readers do) and MUST cost **O(1)**, independent of document size and of the number of readers. It MUST NOT free memory on E (R-26).

**SPEC-002-R-15** **Acquisition.** Any non-RT context MUST be able to acquire a handle to the latest published snapshot of a document. Acquisition MUST be **lock-free** (some thread always makes progress) and MUST NOT block or delay E's publication. Acquisition MUST return either the snapshot published before it began or one published during it; it MUST never return a snapshot that has been reclaimed, nor a partially constructed one.

**SPEC-002-R-16** **Memory ordering.** Publication MUST establish a *happens-before* relation (ISO/IEC 14882:2020 [intro.races]) between every write that built the snapshot (including lazily filled per-snapshot fields that existed at publication) and every read by a thread that acquires it: a release operation on publication and an acquire operation on acquisition, or stronger. Relaxed orderings MAY be used only for statistics counters that no decision depends on, and for the reference-count increments that R-179 allows. *(0.2, review R6 M4)* Release/acquire is enough for publication itself but **not** for the reclamation protocol: R-179 states the stronger ordering that the protocol needs.

**SPEC-002-R-17** **Recommended mechanism (informative design, normative properties).** The properties of R-13 to R-16 and of §5.3 MAY be met by any mechanism that passes the tests of §9. The recommended design, chosen from the public literature for its simple proof of safety, is:
1. The cell holds an atomic pointer to the latest snapshot root, and the cell itself owns one counted reference to it.
2. A reader acquires by (a) loading the pointer, (b) announcing it in a per-thread **hazard slot** (Michael 2004), (c) re-loading the pointer and retrying from (a) if it changed, then (d) incrementing the snapshot's reference count and clearing its hazard slot. The hazard slot is held only for these few instructions.
3. E publishes by swapping in the new pointer (one atomic exchange) and placing the old pointer, with the cell's reference, on E's **retire list**. E never decrements that reference itself.
4. The reclaimer (§5.3) releases the cell's reference to a retired root only once no hazard slot holds it; from then on the root lives exactly as long as readers' counted handles.
*Reasoning:* a plain atomic reference-counted pointer has a known race (a reader loads the pointer, the writer releases the last reference and frees the object, the reader then increments a freed count). The two standard remedies are hazard pointers and epoch-based reclamation (Fraser 2004; compared by Hart et al. 2007). Hazard slots are chosen because (i) the window they protect is a few instructions, so a reader that is descheduled cannot hold up reclamation of anything but one root; (ii) epochs would let one slow reader delay *all* reclamation; (iii) the number of readers is small and known (W, IO and E threads), so scanning their slots is cheap. Using a mutex around the cell was rejected because a reader preempted while holding it would make E wait (R-05). The standard library's atomic shared pointer was rejected as the *required* mechanism because the standard does not guarantee that it is lock-free; an implementation MAY still use it if the target libraries' implementation is shown lock-free by test R-T05.

**SPEC-002-R-179** *(added in 0.2, review R6 M4)* **Ordering for safe reclamation.** Whatever reclamation mechanism is used, these orderings MUST hold (ISO/IEC 14882:2020 [atomics.order]):
1. **Hazard announce and validation:** the store that announces a pointer in a hazard slot and the following re-load of the publication cell MUST be sequentially consistent operations, or MUST be separated by a sequentially consistent fence (store-load ordering). Release/acquire alone permits the re-load to be satisfied before the announcement is visible, on x86-64 as well as on arm64, which opens a use-after-free window (Michael 2004; WG21 P0233R0 places a sequentially consistent fence exactly there).
2. **Retirement and scan:** the exchange that replaces the cell's pointer MUST be sequentially consistent, and the reclaimer's reads of the hazard slots MUST be sequentially consistent (or preceded by a sequentially consistent fence) and MUST happen after it has acquired the retired pointer from E's retire list.
3. **Reference counts:** an increment MAY be relaxed when the incrementing thread already holds a counted reference or a validated hazard on the object; a decrement MUST be a release operation, and the thread that brings the count to zero MUST execute an acquire fence before reclaiming or queueing the object (the standard pattern; Boost.Atomic documentation, "reference counting").
4. **Once-cells** (R-21): the value is published with release and read with acquire; the "computing" marker, if any, follows the same rule.
The concurrency tests R-T01, R-T02 and R-T05 MUST run on arm64 hardware (the macOS CI machines) as well as on x86-64, because x86-64's stronger ordering hides some missing fences.

**SPEC-002-R-18** **Handles are owned and movable.** A snapshot handle MUST be movable between threads (e.g. captured into a job) without touching the cell. Copying a handle MUST be a reference-count increment; dropping one MUST be a decrement whose release work is deferred under R-26 when it reaches zero on E.

**SPEC-002-R-19** **Readers pin, they never block.** A reader MAY hold a handle as long as it likes (SPEC-001-R-182). Holding an old handle MUST NOT block E or any other reader; its only cost is memory (the paths not shared with newer revisions). A handle held for more than **10 minutes** MUST be reported once in the log at Info level with its holder's job kind (not its content), to make leaks visible.

**SPEC-002-R-20** **Readers never see the working state.** No API MUST give a non-E context access to the transaction's private working state (SPEC-001-R-170, R-186). E itself MAY read its working state only inside the open transaction.

#### 5.2.2 Per-snapshot derived data
**SPEC-002-R-21** Derived data computed lazily per snapshot (SPEC-001-R-184) MUST be stored in **once-cells** attached to the snapshot. A once-cell MUST guarantee that (a) every reader sees either "not yet computed" or a completely built value, never a partial one (release/acquire as in R-16); (b) the computation is a pure function of the snapshot (§5.11), so that if two threads compute it at the same time, the results are equal and either may be kept. A once-cell MUST NOT make E wait for another thread's computation: if E finds a computation in progress elsewhere, it MUST either compute the value itself (duplicating work) or use a path that does not need it. Non-E readers MAY wait for an in-progress computation, with helping (R-44).

**SPEC-002-R-22** A once-cell's value is reclaimed with its snapshot. Values that can be reused by the next snapshot (because the change summary shows they are unaffected; SPEC-001-R-176) MUST be shared by handle, not copied, and MUST NOT be reused when the change summary does not prove them unaffected (SPEC-001-R-178 permits over-approximation only).

#### 5.2.3 Several documents and snapshots of different documents
**SPEC-002-R-23** Snapshots of different documents are independent. A job that needs two documents (e.g. paste between documents, applying an engraving preset to several scores) MUST hold one handle per document and MUST NOT assume any ordering between their revisions. Revision numbers MUST only be compared within one document.

#### 5.2.4 Notifications and coalescing (runtime side)
**SPEC-002-R-24** After each publish, E MUST deliver the change notification of SPEC-001-R-177 and ARCH-R-36 synchronously to subscribers in their registered order; a subscriber MUST only record what it needs and post or submit work (SPEC-001-R-177: "enqueuing"), and MUST return within **50 µs** p99 per subscriber. Subscribers that drive background work (layout scheduler, playback preparer, analysis) MUST coalesce: all commits within one `frameTick` interval (R-04) produce at most one submission per supersession key, covering the union of the dirty regions, against the latest snapshot (ARCH §7). Coalescing MUST NOT drop a region (the union is taken, never the last region only).

### 5.3 Memory reclamation
*Covers APP-032, APP-153. Refines SPEC-001-R-185 and ARCH-R-32.*

**SPEC-002-R-25** **Reference counting for snapshot structure.** Nodes of the persistent structures that make up snapshots MUST be reclaimed by reference counting (or a scheme with the same observable behaviour): a node is freed when no snapshot root and no handle reaches it. Reference counts on shared nodes MUST be atomic. Cycles MUST NOT exist among counted nodes (persistent structures built by path copying are acyclic; references between model objects are IDs, SPEC-001-R-159, not pointers).

**SPEC-002-R-26** **No reclamation work on E or RT.** When a count reaches zero on E (e.g. the cell's old reference via R-17, a history step discarded by pruning, SPEC-020 §5.7, or a dropped handle), E MUST NOT free the subtree; it MUST push the root onto a **reclamation queue** in O(1). RT never holds counted handles (R-55), so it never reaches zero. Readers on W and IO MAY free directly, but SHOULD also use the queue when the subtree's size is not known to be small (more than 1,000 nodes), so that a worker running an interactive job is not stalled.

**SPEC-002-R-27** **The reclaimer.** Reclamation MUST be performed by a reclaimer that runs as a **housekeeping job** on W (§5.4.2), in batches of at most **1 ms** of work (or 10,000 nodes) per batch, decrementing children and freeing nodes iteratively (never by recursion, so deep trees cannot overflow the stack). It MUST also scan hazard slots (R-17) to release retired cell references. It MUST be scheduled whenever the queue is non-empty, and MUST NOT be starved: if the queue holds more than **64 MB** of estimated memory, or has been non-empty for more than **2 s**, the reclaimer's priority MUST be raised to Preparation (§5.4.2) until it falls below half of that.

**SPEC-002-R-28** **Bounded delay.** In the absence of readers holding handles, the memory of a superseded revision MUST be reclaimed within **2 s** of the last reference being dropped (p99), with the machine otherwise idle; and within **10 s** under full background load.

**SPEC-002-R-29** **Document close.** When a document closes, the runtime MUST: cancel all its jobs (R-41), drop the cell's reference and E's history references, and let the reclaimer free its memory. Closing MUST NOT wait on E for reclamation. The memory of a closed document MUST be fully reclaimed within **5 s** of its last handle being dropped, which the leak test (R-T09) checks.

**SPEC-002-R-30** **Other shared immutable objects.** The same rules (counted handles, deferred release from E, reclaimer) MUST apply to every other immutable object shared across contexts and potentially large: layout results per stage (ARCH-R-24), display lists, tile rasters, performance-event streams, analysis results, font and SMuFL metadata, and prepared-block *sources* (the RT side has its own scheme, §5.5.3). *(0.3, R16; SPEC-050 review R14 m12, C-050-08.)* For the **tile cache** (SPEC-050): a cache entry is immutable once published; E reads the cache only through a lock-free or leaf-locked index (R-71), never waiting for a tile being rendered (R-05); when E drops the last handle of a tile that owns a GPU resource, the release is deferred (R-26) to the reclaimer or, where the graphics device requires release on the thread that owns it, to the context that presents frames. Whether a platform needs that presentation context as a new context of §5.1 is `[confirm]` C-23.

**SPEC-002-R-31** **Allocator.** The engine MUST work correctly with the platform's default allocator. A different general-purpose allocator MAY be adopted only through `DEPENDENCIES.md` and with benchmark evidence. Persistent-structure nodes SHOULD come from size-class pools per document so that a whole document's nodes can be accounted (R-133) and so that freeing is cheap; pools MUST NOT change any result (§5.11).

**SPEC-002-R-32** **Accounting.** The runtime MUST track, per document: the number of live revisions held by any handle; the oldest such revision's age; the estimated bytes of nodes reachable only from superseded revisions; and the reclamation queue length and bytes. These counters MUST be available to Diagnostics (ARCH §8.5; APP-114) and to benchmarks.

**SPEC-002-R-33** **Undo history and snapshots** `[confirm]` with SPEC-020. This spec assumes that the undo history stores **primitive operations with inverses** (SPEC-020 §5.1, SPEC-001-R-171), not snapshots, so history length does not pin old revisions in memory. If SPEC-020 chooses to retain snapshots for fast jumps, each retained snapshot MUST count against the history budget (SPEC-020 §5.7) at its *unshared* size, as measured by R-32.

### 5.4 Task scheduling and cancellation
*Covers APP-031, APP-146, APP-149, APP-150, APP-151, APP-152, ENG-051. Refines ARCH-R-25, ARCH-R-33.*

#### 5.4.1 Jobs
**SPEC-002-R-34** A **job** MUST carry: a job kind (from a closed, registered list, used for logging and counters); a priority class (R-36); a document ID and the revision of the snapshot it reads (or "none"); a supersession key (optional); a cancellation token; optional dependencies on other jobs; and a result destination, which is either a continuation posted to E, a continuation run on W, or a dependent job.

**SPEC-002-R-35** A job's inputs MUST be immutable (snapshot handles and other immutable objects held by handle) or exclusively owned by the job (moved into it). A job MUST NOT read or write mutable state shared with another job or context, except through: its result destination; atomic statistics counters; the memory governor (§5.12.2); caches that follow R-22 and R-30 (immutable entries published by handle); and the logger. *Reasoning: this makes every job a function of its inputs, which gives determinism (§5.11) and makes cancellation side-effect-free (R-43).*

#### 5.4.2 Priority classes
**SPEC-002-R-36** The scheduler MUST provide these priority classes, from highest to lowest:

| Class | Typical jobs | Latency target from submission to start (pool busy with lower classes) |
|---|---|---|
| **Interactive** | layout of the visible pages and of pages adjacent to them (ARCH-R-25); tile rasterisation for the visible area; hit-test index for the visible page; playback re-preparation of the range about to be heard while playing (ARCH-R-30) | ≤ 1 ms p99 |
| **Preparation** | playback preparation ahead of the play-head; layout of the rest of the current layout; save serialisation (SPEC-010-R-41 step 3) | ≤ 5 ms p99 |
| **Background** | layout of other layouts (parts); analysis (proofread, chord identification, range checks); search-index building; journal checkpoint serialisation (SPEC-020-R-55); pre-computation at start-up (APP-149) | best effort, no starvation (R-37) |
| **Bulk** | exports (ARCH-R-22); the compute phase of large edits (ARCH-R-58) unless the user is waiting for it (then Preparation); Big Band Harmony generation; offline rendering | best effort, no starvation (R-37) |
| **Housekeeping** | the reclaimer (R-27), cache trimming (R-134), log maintenance tasks that run on W | raised automatically when needed (R-27, R-134) |

A job's class MAY be changed after submission (e.g. a part's layout becomes Interactive when the user switches to that part; a large edit becomes Preparation while its progress dialog is in front). Raising a job's class MUST raise the classes of the jobs it depends on (priority inheritance; Sha, Rajkumar and Lehoczky 1990).

**SPEC-002-R-37** **No starvation.** Within a class, jobs MUST start in submission order per document, and documents MUST be served round-robin. Across classes, higher classes win, except that: (a) a job waiting more than **200 ms** in Background, or **1 s** in Bulk, MUST be treated as one class higher until it starts (ageing); (b) when the pool has more than one worker, at least one worker MUST be allowed to pick a Background or Bulk job whenever no Interactive job has been waiting for more than 1 ms, so that exports and full-score layout make progress during continuous editing.

#### 5.4.3 Granularity and checkpoints
**SPEC-002-R-38** Jobs MUST be split, or MUST check their cancellation token and offer to yield at **checkpoints**, so that the time between two checkpoints is at most **1 ms** of CPU on the reference machines for Background, Bulk and Housekeeping jobs, and at most **2 ms** for Interactive and Preparation jobs. *Reasoning: OS threads cannot be pre-empted by the scheduler, so an Interactive job's start latency (R-36) is bounded by the longest stretch between checkpoints of the jobs already running.* Long loops (layout of a long segment, serialisation of a large part, audio rendering of a long export) MUST insert checkpoints accordingly.

**SPEC-002-R-39** At a checkpoint, a job MAY be **suspended in favour of a higher-priority job** only if it can do so without blocking a worker: either by returning a continuation job that resumes its work (preferred), or by the scheduler running the waiting higher-priority job inline on the same worker before resuming (only if the job holds no lock, R-70; *0.2: v0.1 cited R-73*).

#### 5.4.4 Staleness and cancellation
**SPEC-002-R-40** **Supersession.** When a job is submitted with a supersession key and a revision *r*, every queued or running job with the same key and a revision older than *r* MUST have its cancellation token set. Queued stale jobs MUST be removed without running. *Example:* a layout job for (document D, layout "Full score", break segment S) at revision 41 is cancelled when one for revision 42 with the same key is submitted.

**SPEC-002-R-41** **Document close and shutdown** MUST set the cancellation tokens of all jobs reading that document (or all jobs), except journal and save jobs, which run to completion under SPEC-010-R-50 and SPEC-020-R-62 `[confirm]`.

**SPEC-002-R-42** **Results are stamped.** Every result MUST carry the revision it was computed from. A consumer MUST NOT combine results of different revisions of one document into one output that claims to be of a single revision (e.g. a page made of systems laid out from two revisions), and MUST NOT present a stale result as current. A consumer MAY keep *displaying* the last complete result of an older revision until the newer one is ready (the screen shows the previous state for a moment), provided the ARCHITECTURE §9.2 budgets for the new state are met. *(0.4, R24; SPEC-032 C-032-07.)* A result whose complete trace of inputs is checked valid against a newer revision is, by purity (R-115, R-116), the result for that revision and MAY be adopted and stamped with it (SPEC-032-R-59); this is not a combination of revisions. Where a result also depends on the document's **environment epoch** (font resolution that changes without a commit, SPEC-032-R-21), its stamp is the pair (revision, environment epoch), and the rules of this requirement apply to that pair.

**SPEC-002-R-43** **Cancellation is clean.** A cancelled job MUST release its handles and owned resources, MUST deliver either nothing or an explicit "cancelled" result (never a partial result presented as complete), and MUST leave no side effect: no partial file (IO jobs write to temporary files that are removed, ARCH-R-22), no partially filled once-cell (R-21), no cache entry for an incomplete computation. Cancellation MUST be observed within the checkpoint interval of R-38 (target R-163).

#### 5.4.5 Dependencies and waiting inside jobs
**SPEC-002-R-44** **Waiting by helping.** A job MUST NOT block its worker waiting for another job. It MUST express the wait as a dependency (the scheduler runs the continuation when the dependency finishes) or, for fork-join parallelism inside a stage (e.g. S0 to S2 per measure in parallel, ARCHITECTURE §9.1), it MAY *join* its children, during which the worker runs other runnable jobs (work stealing, Blumofe and Leiserson 1999; Chase and Lev 2005) of the same or higher class. A join MUST NOT run *other* jobs of a lower class, to avoid a high-priority join being delayed by a long low-priority job; its own children are governed by R-181. *(0.2, review R6 M6)* *Reasoning: blocking workers on each other is the classic cause of thread-pool deadlock when the pool is small (and it is size 1 in the single-threaded mode).*

**SPEC-002-R-181** *(added in 0.2, review R6 M6)* **Joins cannot deadlock or starve.** (1) Children submitted for a join MUST be given the joiner's class, and MUST be raised whenever the joiner is raised (R-36). (2) A joining worker MAY always run its own unstarted children, whatever their class. (3) When every remaining child has started on another worker, the joiner has nothing of its own to run: it MAY then run other jobs under R-44, or **park** until a child finishes; parking on a *started* child cannot deadlock, because the started child depends only on jobs that precede it in the acyclic dependency graph (R-45) and holds no lock across a join (R-70). (4) In single-threaded mode the joiner runs its children inline (R-152). *Reasoning: without (1) and (2), a join could wait for children it is forbidden to run while the pool serves higher classes; with one worker that wait never ends.* R-44's "MUST NOT block" is to be read with (3).

**SPEC-002-R-45** **Dependency cycles are forbidden**; the scheduler MUST detect a cycle at submission in Debug and Test builds (contract violation) and MUST fail the submission with an error result in Release builds.

**SPEC-002-R-46** **Scripts** (ARCH §8.3) MUST run as Background jobs on W (Interactive while the user waits on a script command), never on E or RT. Their edits reach the document only as transactions submitted to E (SPEC-001-R-174, R-175). Their CPU time and memory limits (ARCH-R-41) are enforced by the script engine's own instruction-count and allocation hooks, checked at least every 1 ms of execution (consistent with R-38) `[confirm]` in the scripting SPEC.

#### 5.4.6 Thread counts and adaptive profiles
**SPEC-002-R-47** The worker pool size MUST default to **max(1, logical processors − 1)**, capped at **16** `[confirm]` after measurement, leaving one processor for E (ARCHITECTURE §6). RT, IO and LOG threads are additional. The adaptive performance profiles (FB §M; APP-150; ARCH §8.6) MUST set, at least: the worker count (Low Resource: max(1, ⌊processors / 4⌋); Balanced: max(1, ⌊processors / 2⌋); High Performance and Automatic: the default) `[owner]` Q-02 for the exact values; whether Background and Bulk jobs run while the machine is on battery power (Automatic: they run at reduced worker count); and the cache budgets of §5.12. Changing the profile MUST take effect without restarting, by resizing the pool at job boundaries.

#### 5.4.7 The executor interface and its implementations
**SPEC-002-R-48** The scheduler MUST be reachable only through an **executor interface** (submit, cancel, change class, depend, join-with-help, post to E through the E dispatcher). It MUST have three implementations with identical semantics except for timing:
1. **Pool executor** (desktop): the work-stealing pool of R-36 to R-47.
2. **Single-threaded executor** (ARCH-R-64; §5.14): every job runs on the calling thread's cooperative loop, in priority order, one checkpoint slice at a time.
3. **Deterministic test executor:** runs jobs on one thread in an order chosen by a **seeded pseudo-random** permutation that respects only the guarantees of this spec (priorities, dependencies, per-document FIFO within a class), and optionally sets cancellation tokens at random checkpoints. A failing seed reproduces the same interleaving exactly. *(0.2, review R6 M11)* Its full contract is R-186.
*Reasoning: (3) lets property tests explore many legal schedules and reproduce a failure, which a real thread pool cannot do; if results differ between seeds, a job depends on scheduling and violates R-35.*

**SPEC-002-R-186** *(added in 0.2, review R6 M11)* **The seeded test executor.** The deterministic test executor (R-48 item 3) MUST:
1. draw every choice from **SplitMix64** (R-121) seeded by the test, never from the standard library's distributions (whose results are implementation-defined), so that a seed gives the same choices on Windows and macOS and with every standard library;
2. at every job boundary and every checkpoint (R-38), choose among the legal next events: run the next slice of a runnable job (any job the guarantees of §5.4 allow: classes, dependencies, per-document submission order, R-181), deliver a pending E continuation, apply the test's next scripted **commit** on E (which publishes, notifies, and applies supersession, R-40), set a job's cancellation token, or advance a simulated clock for deadlines and ageing (R-37, R-68); the probabilities are test parameters;
3. record, for a failing run, the seed, the build identifier and the list of choices made, so that the failure is replayed exactly from that list (without the seed) and can be **shrunk** by removing choices, as the property tests of SPEC-001-R-201 shrink their inputs;
4. state its limits in the test register: it runs on one thread, so it explores *orderings of events at job, checkpoint and continuation granularity* and finds results that depend on schedule (R-35, R-116), stale-result mixing (R-42) and cancellation leaks (R-43, R-125); it does **not** detect data races or memory-ordering errors, which are the job of R-T01 to R-T03 on real threads.
Seeds reproduce only for the same build, since a different build may submit different jobs; the recorded choice list is the durable reproduction.

#### 5.4.8 The large-edit path (runtime mechanics)
**SPEC-002-R-49** The large-edit path (ARCH-R-58; SPEC-020-R-117, SPEC-021-R-203, both `[confirm]`) MUST be run as: (1) on E, take a snapshot handle at revision *r*, put the document into the "working…" state of SPEC-020-R-117, and submit a compute job (Bulk, or Preparation when the user is waiting in front of it) with a supersession key per document; (2) the job computes the primitive list with provisional IDs (SPEC-001-R-175) and posts it to E; (3) on E, if the document's revision is still *r*, apply it as one transaction (SPEC-001-R-170), sliced under R-176 when it is long; otherwise follow SPEC-021-R-203 (re-run or ask). Progress MUST be reported at least every 250 ms through the job's progress channel (ARCH §7 `JobProgress`), and Cancel MUST set the job's token.

**SPEC-002-R-50** **New documents built off E.** A document created by import or by opening a file MUST be built entirely on W/IO as an unpublished document and adopted by E in O(1) (one handle transfer and cell initialisation; ARCH-R-58 item 3). Until adoption, no other context MAY see it.

**SPEC-002-R-176** *(added in 0.2, review R6 M1)* **Long transactions on E, applied in slices.** A transaction whose estimated apply time exceeds the per-continuation budget of R-07 (the threshold is a primitive count measured on the reference machines; initially **10,000** primitives, the same as SPEC-021-R-203's large-edit threshold, `[confirm]` after measurement) MUST be applied as follows:
1. E puts the document into the "working…" state of SPEC-020-R-117 (edits, Undo and Redo of that document unavailable; Cancel offered; other documents fully usable). The transaction is opened on the latest revision (SPEC-001-R-170) and stays open; because no other transaction of that document can begin meanwhile, SPEC-001-R-174 holds.
2. E applies the primitives to the private working state in **slices** of at most **8 ms** each (as continuations posted to itself), returning to the event loop between slices so that windows repaint and other documents are edited. Progress is reported per slice (ARCH §7 `JobProgress`).
3. Validation (SPEC-001-R-170, R-180) MAY run on W over an O(1) frozen, immutable view of the completed working state (the working state is a persistent structure, SPEC-001-R-183); its result is posted to E. No context other than E and that validation job sees the working state (R-20).
4. On success, E commits and publishes in O(1) (R-13, R-14) and the step enters the history as one step (SPEC-020-R-117); the journal receives it as usual (SPEC-020-R-51). On failure or Cancel, E discards the working state; nothing is committed, and the document is unchanged (SPEC-001-R-179).
Undo, redo and history jumps across large steps (SPEC-020-R-09, R-118) MUST use the same mechanism. A single slice MUST meet R-07; the whole operation is measured by the B-BULK benchmark ("longest E block"; BENCH-T §1.3). *Reasoning: SPEC-001 makes a transaction one unit on the writer, and ARCHITECTURE and SPEC-020 promise a "working…" state instead of a frozen window; keeping the transaction open across event-loop turns, with the document closed to other edits, delivers both without a second writer and without changing SPEC-001.*

### 5.5 The real-time audio boundary
*Covers PLY-137, PLY-146, APP-153. Refines ARCH-R-34, ARCH-R-35.*

#### 5.5.1 What RT may do
**SPEC-002-R-51** Code running on RT MUST NOT, directly or through anything it calls: allocate or free heap memory; acquire a mutex, read-write lock, semaphore or condition variable, or wait in any form (including spinning on another thread for more than a bounded, documented number of iterations, which MUST be zero unless SPEC-070 justifies an exception `[confirm]`); perform file, network, console or inter-process I/O except through pre-established shared-memory rings (R-60); log except through the RT log path (R-109); call the UI toolkit; throw or catch exceptions; call into the operating system other than the audio API's own callback contract and reading the time; touch a snapshot handle or any reference-counted object whose release could free memory (R-55); grow a container. (Bencina 2011; ARCH-R-34.)

**SPEC-002-R-52** Every function reachable from RT MUST be declared *RT-safe* (R-01). RT-safe code MAY call only RT-safe code. Third-party code (DSP, codecs, the sampler's decoders) MAY be called from RT only if listed as RT-safe in `DEPENDENCIES.md` with the evidence of the RT-trap test (R-T07); otherwise it MUST run off RT with prepared output, or in the plug-in host process (ARCHITECTURE §6, "Third-party DSP").

**SPEC-002-R-53** **Communication.** RT MUST communicate with other contexts only through: (a) **wait-free single-producer single-consumer ring buffers** of fixed capacity, allocated before RT starts using them (Lamport 1983); (b) **atomic scalars** (play-head position, meter peaks, counters, the RT epoch); (c) atomic pointer exchange of a prepared block (R-54), where the old pointer is retired under R-57 and R-183 (*0.2: v0.1 cited R-56*). Multi-producer queues MUST NOT be read or written by RT unless they are wait-free for RT's side and that is tested.

#### 5.5.2 Prepared blocks
**SPEC-002-R-54** Everything RT needs that is derived from the score or from settings MUST reach it as an **immutable prepared block**, built on W (by the playback preparer, the graph builder or the sample loader) with all memory it will need pre-allocated: performance events for a time window, tempo-map segments, graph topology and parameter tables, sample-region maps, audio-file streaming buffers (ARCH-R-63). Blocks MUST be self-contained: they MUST NOT point into snapshots, layout results or any other structure that could be reclaimed while RT uses the block.

**SPEC-002-R-55** **RT never reads the model.** RT MUST NOT acquire or hold snapshot handles, call model or layout queries, or follow any pointer into a snapshot. *Reasoning: RP3. A snapshot's last reference could otherwise be dropped on RT, freeing memory there; and model queries are not written to be RT-safe.*

**SPEC-002-R-56** **Swapping blocks in.** New blocks MUST be handed to RT by the SPSC queue or atomic exchange of R-53 and MUST take effect only at a buffer boundary (ARCH-R-30). Events already sounding MUST be handled by the rule that SPEC-060/SPEC-070 define (e.g. notes started from the old block are ended by note-offs copied into RT's own state at the swap, or by an explicit release; or the old block is RT-owned, R-183) `[confirm]`; this spec requires only that a swap never produces a stuck note or a click caused by the swap itself (test R-T08).

#### 5.5.3 Retiring blocks: the RT epoch
**SPEC-002-R-57** RT MUST increment an atomic **RT epoch** counter once per callback, after it has finished using every block it read during that callback. A block that has been replaced is **retired** by the non-RT side, tagged with the RT epoch at the moment of retirement; it MAY be freed (on a non-RT context) only once the RT epoch has advanced by at least **2** past that tag, or once the audio stream is known to be stopped. Blocks that RT itself drops (e.g. a finished one-shot) MUST be passed back through a **return ring** to a non-RT context for freeing. *Reasoning: with a single reader thread whose callbacks are serialised, an epoch counter is the simplest correct grace-period detector (McKenney and Slingwine; Fraser 2004), and it is wait-free for RT. "+2" covers a callback that began just before the swap.*

**SPEC-002-R-183** *(added in 0.2, review R6 M8)* **Two block lifetimes.** Every prepared block handed to RT MUST be, from the moment it is handed over, in exactly one of two lifetimes, fixed by its kind and stated in SPEC-070:
1. **Borrowed:** RT reads it only during callbacks; it MUST NOT keep any pointer into it from one callback to the next once the block has been replaced. The non-RT side frees it by the epoch rule of R-57.
2. **RT-owned:** RT may keep using it across callbacks after it has been replaced (for example to play out the note-offs of notes it started). It MUST NOT be freed by the epoch rule; RT MUST pass it back through the **return ring** when it has finished with it, and a non-RT context frees it.
Anything RT needs after a swap from a *borrowed* block (pending note-offs, voice state, envelope positions) MUST be copied, at the swap, into RT's own pre-allocated state. The non-RT side MUST hand RT at most as many RT-owned blocks as the return ring has free slots (credit-based flow control: a credit is taken when a block is handed over and given back when it is returned), so the return ring can never overflow and RT never drops a returned block. When the audio stream is stopped, all blocks of both lifetimes are freed by the non-RT side. *Reasoning: v0.1's example in R-56 ("ended by the old block's note-offs") had RT keep reading a block that R-57 allowed to be freed two callbacks later; and dropping return-ring messages either leaked RT-owned blocks or, combined with the epoch rule, freed blocks still in use.*

**SPEC-002-R-58** **Fixed capacities.** Every ring used by RT MUST have a capacity chosen at stream start from the buffer size and the documented maximum message rate. A full ring MUST NOT make RT wait: the producer side (non-RT) retries later; RT's own outbound messages (meters, log records) that do not fit are **dropped and counted**, and the count is reported. *(0.2, review R6 M8)* The **return ring is never full** for RT: R-183 sizes it by credits, so a returned block is never dropped (v0.1 allowed dropping return-ring messages and then freeing by the epoch rule, which could free a block RT still owned).

#### 5.5.4 Numerics, plug-ins, offline rendering, drop-outs
**SPEC-002-R-59** RT and offline rendering MUST set the **same floating-point environment** at the start of each callback or render call: round-to-nearest; flush-to-zero and denormals-are-zero enabled where the processor supports them (to avoid denormal slow-downs). The setting MUST be the same in real-time playback and offline export, so that offline renders are reproducible (§5.11). Code running in this environment MUST NOT depend on denormal results. *(0.2, review R6 M9)* The environment MUST be set and restored as R-184 requires.

**SPEC-002-R-184** *(added in 0.2, review R6 M9)* **The floating-point environment does not leak.** The floating-point environment (rounding mode, flush-to-zero, denormals-are-zero) is per thread and persists between calls. Therefore: (1) R-59's audio environment MUST be set by a scoped guard that restores the thread's previous environment at the end of every callback or render call, including when the call ends by a contained failure; (2) every job and every E continuation MUST start in the **default environment** (round to nearest, no flush-to-zero, no denormals-are-zero), which the job runner and the E dispatcher binding MUST assert in Debug and Test builds and MAY restore in Release builds; (3) code that produces D1 outputs MUST NOT change the environment. *Reasoning: offline rendering runs on W (R-61); without (1) the next job on that worker, for example a layout job, would run with flush-to-zero on, and a D1 result could then depend on which worker ran it (R-115, R-116).*

**SPEC-002-R-60** **Plug-in hosts.** RT MUST NOT wait for a plug-in host process (ARCH-R-35): it signals the host and uses the block the host completed for the previous buffer, through shared-memory rings established before the stream starts; a missed deadline yields silence for that plug-in and a counted drop-out. Cross-process wake-up MUST use a primitive that is non-blocking for the signalling side `[confirm]` in SPEC-075.

**SPEC-002-R-61** **Offline rendering** (audio export, stems, cached hybrid regions; ARCHITECTURE §5.9) MUST run the same RT-safe graph code on a W or Bulk job, driven by a render clock instead of the device; it MAY allocate *between* render calls, never inside them, so that the code path is the one tested under the RT trap.

**SPEC-002-R-62** **Drop-outs and over-runs** MUST be counted per stream (device under-runs reported by the OS, callbacks that exceeded their deadline, plug-in host misses, dropped RT messages), exposed to Diagnostics (APP-114, APP-153) and logged at Warning level by a non-RT context at most once per second with counts. **Hybrid audio** (PLY-137): a cached offline-rendered region MAY replace real-time rendering only if its cache key (snapshot region, instrument setup, plug-in states; ARCHITECTURE §5.9) is unaffected by every change summary since it was rendered; otherwise the real-time path MUST be used (never "probably unchanged").

### 5.6 I/O, foreign callbacks and other processes
*Covers FIL-015, FIL-016, FIL-024, PLY-146.*

**SPEC-002-R-63** **IO lanes.** Blocking file operations of the engine MUST run on IO threads, in at least two **lanes**:
- the **journal lane**: journal appends and flushes for all documents (SPEC-020-R-51 to R-54 `[confirm]`); nothing else, so that a large save, export or checkpoint never delays a journal flush beyond SPEC-020-R-52's 1 s;
- the **bulk lane**: saves (from the moment serialised bytes are ready), journal checkpoint base files, export output files, backups and project-folder operations (SPEC-010 `[confirm]`).
CPU-heavy steps (serialisation, compression, hashing, verification by decoding) SHOULD run on W as Preparation or Background jobs, handing bytes to the bulk lane, so that IO threads mostly wait on the device. Reading files for open and import MAY use the bulk lane or W jobs that call the `platform` file interface. A lane MAY have more than one thread; work within one lane for one file MUST stay in submission order.

**SPEC-002-R-64** **Order and durability across lanes.** Where SPEC-010 and SPEC-020 require an order between a journal record and a file operation (e.g. `SaveIntent` durable before the atomic replace, SPEC-010-R-41 step 8a), the bulk lane MUST wait for the journal lane's acknowledgement with the deadline that the owning spec states (2 s `[confirm]`), never the other way round, and never on E.

**SPEC-002-R-177** *(added in 0.2, review R6 M2)* **Contexts of the save and journal interface.** The calls between SPEC-010 and SPEC-020 (SPEC-010-R-72) and the related steps MUST run in these contexts:

| Call or step | Context | Rule |
|---|---|---|
| plug-in state request before a save (SPEC-010-R-52) | E sends; replies arrive as F events posted to E | E never waits: the save's step 1 is a continuation that runs when every reply has arrived or the 500 ms deadline has passed (R-68) |
| commit of pulled plug-in states (SPEC-020-R-116) | E | an ordinary commit, before the snapshot |
| `onSaveSnapshot`, taking the save snapshot (SPEC-010-R-41 step 1) | E | O(1); then the save job is submitted |
| validation, serialisation, `serialize`, `encodeSubtree`, digests (SPEC-010-R-41 steps 2–3) | W (save job, Preparation) | reads only the snapshot (SPEC-001-R-186) |
| external-change check, backup, temporary file, flush, verification (steps 4–8) | bulk IO lane, with CPU-heavy parts on W | — |
| `beforeReplace` (step 8a) | called from the save job; executed on the journal lane | the replace step depends on the journal lane's acknowledgement, with the deadline of R-64; neither lane blocks the other's other work (§10.4 m6) |
| replace, durable replace, confirmation (steps 9–11) | bulk IO lane | — |
| `onSaved`, `onSaveFailed`, `onPathChanged`, `onExternalChange`, `onClosed` | **posted to E** | delivered in the order the save job or file monitor produced them; they change the history, the saved node and the dirty state, which are E-owned (SPEC-020-R-27, R-132) |
| adopting the save stamps (SPEC-010-R-41 step 12; SPEC-020-R-115) | E | applied as a commit that creates no history step (SPEC-020-R-115, R-134), published and journaled like any commit, before `onDirtyChanged` is raised |
| `isDirty`, `onDirtyChanged` (SPEC-020-R-132) | E only | — |
| journal records (`SaveIntent`, `Saved`, `PathChange`, `Close`…) | serialised and written on the journal lane | E only enqueues (SPEC-020-R-51) |
| checkpoint base from saved bytes (SPEC-020-R-56) | bulk IO lane, after `onSaved` has run on E | the `Checkpoint` and `Begin` records are then appended by the journal lane (SPEC-020-R-128, R-133) |
| `load` for open, import and recovery (SPEC-010-R-58; SPEC-020-R-67) | W and bulk IO lane | the result is adopted by E in O(1) (R-50) |
| `recoveryCandidates` scan (SPEC-020-R-63) | Preparation job (R-141 step 6) | — |

*Reasoning: the save pipeline runs off E, but the history, the saved node and the document itself may only change on E (R-02, SPEC-001-R-174). Posting the notifications keeps one writer without making any lane wait for E.* `[confirm]` SPEC-010 should say "posted to the editing context" in SPEC-010-R-41 step 12 and R-72 (wording only).

**SPEC-002-R-65** **File I/O only through `platform`.** Engine code MUST perform file access only through the `platform` file interface (ARCH-R-64), so that it can be redirected (tests, fault injection, browser storage). The interface MUST report every failure as a result value (§5.8), never by exception, with the OS error mapped to a portable code.

**SPEC-002-R-66** **Foreign callbacks (F).** A callback from the OS or third-party code (MIDI input, audio device changes, file-system change notifications, power and session notifications, plug-in host messages) MUST do no more than: read the event, timestamp it with the monotonic clock, write it into a pre-allocated ring or post it to E (R-04), and return. It MUST NOT allocate when it is a time-critical callback (MIDI input, audio device), MUST NOT take engine locks, and MUST NOT call engine functions other than *F-safe* ones. MIDI input for live monitoring reaches RT through its own SPSC ring (ARCHITECTURE §6).

**SPEC-002-R-67** **Clocks.** The runtime MUST provide, through `platform`: a **monotonic clock** (for scheduling, timeouts, latency measurement and log ordering); the **audio clock** (sample time of the device stream, for playback position); and a **wall clock** in UTC (for display and for log timestamps only). No engine decision that affects a document, a layout, a performance or an export MAY depend on the wall clock or the monotonic clock (§5.11), except where a spec explicitly stores a time (e.g. save stamps, SPEC-020-R-115 `[confirm]`; recorded tempo is captured from timestamps but stored as data).

**SPEC-002-R-68** **Other processes.** Any wait on another process (plug-in host, crash handler, platform encoders, the OS print system) MUST have a deadline, MUST run off E and RT, and on expiry MUST produce a result value (`E-TIMEOUT`) and leave the waiting job able to continue or fail cleanly. Deadlines are set by the owning specs (e.g. plug-in state at save: 500 ms, SPEC-010-R-52 `[confirm]`).

### 5.7 Synchronisation rules
*Supports APP-151 and the absence of freezes (REQ "Fix existing crashes, freezes").*

**SPEC-002-R-69** **Preference order.** Shared data MUST be handled, in order of preference: (1) immutable and shared by handle; (2) owned by one context and passed by message; (3) atomics; (4) locks. A lock MUST be justified in the code by a comment stating why (1) to (3) do not fit.

**SPEC-002-R-70** **Locks on W and IO** MAY be held only for bounded critical sections (target ≤ 100 µs), MUST NOT be held across a checkpoint (R-38), a join (R-44), a call into another module, a log call that could block, an I/O operation, a wait on another process, or a callback to user-supplied code (scripts, plug-ins).

**SPEC-002-R-71** **Locks on E** are limited to **leaf locks**: locks under which no other lock is taken and that no context holds for more than **10 µs**. E MUST NOT take any lock that a W job holds while doing O(n) work. Debug builds MUST measure hold times of leaf locks and report violations. *(0.2, review R6 M5)* A leaf lock that E takes MUST also meet R-180.

**SPEC-002-R-180** *(added in 0.2, review R6 M5)* **No priority inversion through E's locks.** A short hold time does not bound E's wait if the holder is preempted while holding the lock: a below-normal thread (W, bulk IO, LOG; R-11) can be descheduled for a whole scheduler quantum or longer on a busy machine (Sha, Rajkumar and Lehoczky 1990). Therefore every lock that E may take MUST either (a) be taken only by threads whose OS priority is at least E's, or (b) be a primitive that provides priority inheritance on that platform (the `platform` layer states which of its primitives do; on macOS the unfair lock donates priority; Windows' slim reader/writer locks and critical sections do not), in which case the holder's raised priority must be at least E's. Data shared between E and lower-priority threads that meets neither condition MUST be exchanged by atomics or messages (R-69). The producer side of the log queue (R-110) MUST be lock-free for E. Debug builds MUST record which contexts take each lock that E takes, and report a contract violation when a lower-priority context takes a lock of kind (a).

**SPEC-002-R-72** **Lock ranking.** Every lock MUST have a rank; a thread MAY acquire a lock only if its rank is higher than every lock it already holds. Debug and Test builds MUST check ranks at every acquisition and report a contract violation on an inversion (a standard deadlock-avoidance discipline). There MUST be no recursive locks.

**SPEC-002-R-73** **No user code under a lock.** No lock MAY be held while calling a plug-in, a script, a foreign library callback or any function that might call back into the engine.

**SPEC-002-R-74** **Waiting primitives.** Waits on condition variables MUST be in a loop over a predicate (spurious wake-ups) and, outside of idle worker parking, MUST have a timeout. Spin-waiting is permitted only in the reclaimer's hazard-slot protocol (bounded retries) and in idle-worker parking before falling back to an OS wait (bounded to 50 µs).

### 5.8 Error handling
*Covers FIL-024, COM-045. Refines ARCH-R-38 to ARCH-R-40 and SPEC-001-R-179.*

#### 5.8.1 Three kinds of failure
**SPEC-002-R-75** The engine MUST distinguish three kinds of failure, each with its own mechanism:

| Kind | Examples | Mechanism |
|---|---|---|
| **Expected failure** (environment or input) | file not found, permission denied, disk full, a malformed MusicXML element, a device that disappeared, a plug-in that failed to load, a stale transaction (`E-STALE`), a timeout | a **result value** (R-76), handled by the caller |
| **Contract violation** (programming error) | an invariant failure inside a transaction (`E-INVARIANT`), a precondition of an internal function broken, a context rule broken (R-12), a lock-rank inversion (R-72), an impossible state | **contract-failure handler** (R-81): fail-fast in Debug and Test builds; contained in Release builds (R-82) |
| **Fatal condition** | memory corruption detected, a contract violation on RT, failure inside the contract-failure handler itself, stack overflow, an unrecoverable OS error | **terminate** through the crash path (R-86) |

#### 5.8.2 Result values and error descriptions
**SPEC-002-R-76** Every engine function that can fail in an expected way MUST return a **result value** that holds either its value or an **error description**. The result type MUST be a C++20 type of our own whose interface is compatible with C++23 `std::expected`, so that a later switch is mechanical (ARCH-R-38). A result MUST be marked so that ignoring it produces a compiler warning (`[[nodiscard]]`), and warnings of that kind MUST be errors in CI.

**SPEC-002-R-77** An **error description** MUST contain:
- a **code**: a stable, namespaced identifier (e.g. `model.E-STALE`, `file.E-DISK-FULL`, `io.E-TIMEOUT`), from a registry generated at build time; codes MUST never be reused with another meaning;
- a **severity for the user** (information, warning, error);
- a **message key** with typed **parameters** for the plain-language message (FB §U "plain language"; ARCHITECTURE P10), rendered only by the application layer in the user's language (ARCH §8.10). Parameters that hold user data (titles, file names, paths, lyrics) MUST be of the sensitive types of R-103, so that they appear in the user's message but are redacted if the error is logged;
- a **context** chain: what the engine was doing (job kind, command name, document ID, object ID, file *token*, R-104), outermost last, added as the error propagates;
- optionally, the **underlying cause** (OS error number, a third-party library's code).
Error descriptions MUST be cheap to create (no stack capture in Release builds; a stack MAY be captured in Debug builds) and MUST NOT allocate on RT (RT never produces them; it counts).

**SPEC-002-R-78** **Exceptions.** Engine code MUST NOT let any exception cross a module boundary (ARCH-R-39), MUST NOT throw on RT, and MUST NOT throw from destructors. Engine code MUST NOT use exceptions for expected failures. Where third-party code or the standard library can throw, the engine MUST catch at the call site or the module boundary and convert to a result value (expected failures) or to a contract failure (anything unexpected). Every public function of an engine module MUST be declared `noexcept` and MUST report allocation failure and contained contract failures as result values, by the boundary rule of R-182 *(0.2, review R6 M7: v0.1 also allowed "documented as may report allocation failure", which let an exception cross the module boundary or terminate a `noexcept` caller)*; a public function whose signature cannot carry an error result MUST NOT contain code that can raise either failure, or such a failure in it is fatal. A build check MUST verify that public headers of engine modules follow this rule `[confirm]` (tooling choice in SPEC-901). *Builds keep exceptions enabled*, because the standard library reports allocation failure with them and because the UI toolkit (DN-01) may require them `[confirm]`.

**SPEC-002-R-79** **Allocation failure** (out of memory) outside RT MUST be handled as follows: the allocation failure is caught at the nearest containment boundary (R-82); the transaction or job is abandoned (rolled back or cancelled); the memory governor is asked to release all evictable memory (R-134); the user is told in plain words that Jubelle is short of memory and that their work is safe; the journal continues. If allocation fails again while handling this, the condition is fatal (R-86). *Reasoning: modern desktop OSes rarely report allocation failure (they overcommit or page), but very large scores (RD-3) on machines with little memory, or a constrained address space in a future WebAssembly build (§5.14), can; the policy keeps the "never lose work" promise where it is possible.*

**SPEC-002-R-80** **No silent failure.** An error MUST NOT be discarded without either being handled (the caller takes an alternative path that it documents), reported to the user, or logged. Importers report every skipped item in the import report (ARCHITECTURE §8.2). Background jobs that fail MUST deliver their error to their result destination; a consumer that cannot show it MUST log it.

#### 5.8.3 Contract violations and containment
**SPEC-002-R-81** A **contract-failure handler** MUST be installed for every build flavour. In Debug and Test builds it MUST log the violation with its location and a stack trace, flush the log, and stop the process (or the test) immediately, so that bugs are found at their first occurrence. In Release and Release-checked builds it MUST log the violation (code, location as module and source line, context chain; never content) and return control to the nearest containment boundary (R-82), by the mechanism of R-182.

**SPEC-002-R-182** *(added in 0.2, review R6 M7)* **How a contract failure reaches its boundary.** In Release and Release-checked builds, after logging, the contract-failure handler MUST raise the engine's **single internal unwinding failure** (one exception type defined by `core`, carrying no content). That type and the standard library's allocation failure are the **only** exceptions engine code may let propagate, and only **within one module**: every public function of an engine module MUST catch both at its boundary and return them as error results (`internal.E-CONTRACT`, `memory.E-NOMEM`), so that no exception crosses a module boundary (ARCH-R-39, R-78). The calling module propagates these results like any other error to the runtime's containment boundaries (R-82: the transaction runner, the job runner, the document). Code from which unwinding is not permitted MUST treat a contract failure as fatal (R-83, R-86): destructors, RT code, the reclaimer, the hazard-slot protocol, the scheduler, the logger, callbacks invoked by C libraries or the operating system, and `noexcept` functions that cannot return an error. Containment MUST also release everything through scope-bound ownership (R-84). *Reasoning: result values cannot carry a failure out of a function that returns no result, and an exception thrown through a `noexcept` function terminates the process; converting at each module boundary gives containment without exceptions crossing modules. Debug and Test builds still stop at the first violation (R-81).*

**SPEC-002-R-82** **Containment boundaries in Release builds**, from smallest to largest:
1. **Transaction** (E): the transaction is rolled back; the document stays at its last valid revision (SPEC-001-R-170, R-179); the user sees "Jubelle couldn't complete *Add slur* because of an internal problem. Your score is unchanged." with Report a Bug (ARCH-R-40). The step does not enter the history.
2. **Job** (W, IO): the job is abandoned and delivers an `E-INTERNAL` error to its destination; its partial outputs are discarded (R-43). The consumer shows a placeholder where it must (e.g. a page whose layout failed is shown with a plain notice rather than not at all) and MAY retry once on the next revision. If the same job kind fails **3 times** in a row for the same document and supersession key, it MUST stop retrying for that key until the next change summary that touches its region (a circuit breaker), and the user MUST be told once.
3. **Document**: if a contract violation shows that a document's published state itself is invalid (the full validator fails on a published snapshot, which SPEC-001 makes impossible unless there is a bug), the document MUST be switched to **protected read-only** mode: no further edits, saving to the original file disabled (SPEC-010-R-48 already writes an "unverified copy" instead of replacing), "Save a copy" and export still available, the journal kept for recovery, and Report a Bug offered.
4. **Helper process**: plug-in hosts and the crash handler are separate processes (ARCHITECTURE §8.1); their failure is an expected failure for the main process (ARCH-R-35).
A containment boundary MUST NOT be used to continue after a **fatal** condition (R-86).

**SPEC-002-R-83** **What may not be contained.** A contract violation detected on **RT** MUST NOT run the handler on RT (it would allocate and log): RT MUST set an atomic flag and output silence for the rest of that callback; a non-RT context MUST notice the flag, stop the audio stream, log the violation and offer to restart audio. A contract violation inside the reclaimer, the hazard-slot protocol, the scheduler itself or the logger MUST be treated as fatal (their state cannot be trusted afterwards).

**SPEC-002-R-84** **Releasing resources on failure.** Every resource (handle, file, lock, temporary file) MUST be owned by an object whose destructor releases it (scope-bound resource management), so that the early returns of result-value code and the unwinding of contained failures release everything.

**SPEC-002-R-85** **User messages.** Every error that reaches the user MUST have a plain-language message (ARCHITECTURE P10) that says what happened, whether their work is safe, and what they can do, and MUST NOT show codes, stack traces or internal names on screen (SPEC-001-R-158; FB §Y "no technical text on screen"). The code MAY be available behind a "Details" or "Copy details" control for Report a Bug.

**SPEC-002-R-86** **Fatal conditions** MUST: write a final log record if the logger is still usable (without allocating, using a pre-reserved buffer); hand over to the crash path (ARCHITECTURE §10.5: the crash-handler process writes a report cleaned under COM-032); and terminate. They MUST NOT attempt to save or serialise documents in the dying process: the journal, already durable within 1 s (SPEC-020-R-52), is the recovery path. *Reasoning: writing from a process whose memory may be corrupt risks writing corrupt data over good data; the journal's design makes it unnecessary.*

**SPEC-002-R-87** **Assertions about inputs are not contracts.** Data from files, devices, plug-ins, scripts and the clipboard is untrusted: its problems MUST be expected failures, never contract violations, so that a malformed file can never stop a Debug build or trigger containment. Fuzzing (BENCH-T §3.5) MUST run in a build flavour where any contract violation reached from a reader is a test failure.

**SPEC-002-R-88** **Error codes registry.** The registry of error codes (R-77) MUST record for each code: module, meaning, the user message key, and whether it may appear in logs with which parameters. It MUST be checked at build time for duplicates and for message keys missing from the English string table.

**SPEC-002-R-89** **Timeouts and retries** MUST be expressed as data owned by the requiring spec (e.g. SPEC-010-R-44's retry schedule) and implemented by a shared runtime helper (delayed re-submission of a job), not by sleeping a thread.

**SPEC-002-R-90** **Failure injection points.** The runtime MUST provide named failure-injection points, compiled only into Test builds, at least at: every `platform` file call; allocation in pools (R-31); job start; IO lane write and flush; hand-over to RT; process waits. Tests use them for the fault injection of BENCH-T §3.6 and for the containment tests of §9.

### 5.9 Invariant and contract checking; build flavours
*Covers NOT-082, COM-045. Refines ARCH-R-09 and SPEC-001-R-180, R-181.*

#### 5.9.1 Build flavours
**SPEC-002-R-91** The engine MUST be buildable in these flavours, each tested in CI on Windows and macOS (Linux allowed in addition, ARCH-R-02):

| Flavour | Optimisation | Contract checks (R-92) | Validators | Purpose |
|---|---|---|---|---|
| **Release** | full | level 0 | incremental validator in every transaction (SPEC-001-R-170); full validator on load and before save (SPEC-001-R-181) | shipped |
| **Release-checked** | full | levels 0–1 | as Release, plus full validator on every journal checkpoint | beta channel and owner hands-on builds `[owner]` Q-03 |
| **Debug** | none | levels 0–2 | full validator after every transaction | development |
| **Test** | moderate | levels 0–3 | full validator after every transaction; incremental-equals-from-scratch checks (R-94) | the automated suite |
| **Sanitizer** variants of Test | moderate | as Test | as Test | address and undefined-behaviour sanitizers together; thread sanitizer separately (R-T03) |
| **RT-trap** variant of Release | full | level 0 plus RT trap (R-95) | as Release | RT soak (BENCH-T §3.7) |
| **Single-threaded** variant of Test | moderate | as Test | as Test | ARCH-R-64; §5.14 |

**SPEC-002-R-92** **Check levels.** Contract checks MUST be classified by cost:
- **Level 0** (always on, also in Release): O(1) checks whose failure would otherwise corrupt memory or data: bounds on indexes into persistent structures, null handles, publication from a non-E thread, result values used without checking, the RT flag of R-83;
- **Level 1**: O(1) or O(k) checks on hot paths (k = size of the change): preconditions of internal functions, lock hold-time limits (R-71), context assertions (R-12);
- **Level 2**: checks up to O(n) per operation: lock ranking (R-72), cancellation-token observation intervals (R-38), full validation after every transaction;
- **Level 3**: expensive cross-checks: recomputation from scratch compared with incremental results (R-94), double computation of once-cells to compare, hazard-slot and reclamation audits (every freed node is unreachable).
The cost of level-0 checks MUST be included in the performance budgets (they are not optional).

#### 5.9.2 What is checked where
**SPEC-002-R-93** The full validator (SPEC-001-R-181) MUST run, in Release builds, on W (never on E) for load and before save, as part of the save job (SPEC-010-R-41 step 2 `[confirm]`); a failure is handled by SPEC-010-R-48 and R-82 item 3.

**SPEC-002-R-94** In Test builds, every incremental mechanism MUST be cross-checked against a from-scratch computation on a sample of operations (at least every 100th operation in the property tests, and every operation in dedicated runs): change summaries against recomputed dirty regions (SPEC-001-R-202), incremental layout against full layout (BENCH-T §3.2), incremental playback preparation against full preparation, cached once-cell values against fresh computation. A difference is a contract violation.

**SPEC-002-R-95** **RT trap.** The RT-trap build MUST mark RT threads and, while a thread is marked, intercept and report as a violation: every call of the global allocation and deallocation functions; every lock and wait primitive provided by the runtime and the standard library's mutexes where interposition is possible; every `platform` file and process call; and every log call that is not the RT path. The trap MUST record the first violation's stack (off RT, from a pre-allocated buffer) and continue counting.

**SPEC-002-R-96** **Context and lock checks** (R-12, R-71, R-72) MUST be active in Debug and Test builds, and their violation is a contract violation.

**SPEC-002-R-97** **Checks must not change results.** Enabling or disabling any check level MUST NOT change any output of the engine (documents, layouts, display lists, performances, exports, IDs). The Test build's goldens MUST equal the Release build's (R-T11).

**SPEC-002-R-98** **Diagnostics counters** (ARCHITECTURE §8.5) MUST be available in every flavour: per job kind, counts, total and p50/p95/p99 durations; per priority class, queue waiting times; cancellations; contained failures; drop-outs; reclamation queue size; journal lane latency; E stall count. They MUST be cheap enough to be always on (≤ 1% overhead, R-170).

### 5.10 Logging
*Covers COM-031, COM-032, APP-114, APP-030. Refines ARCHITECTURE §8.4 and ARCH-R-42.*

#### 5.10.1 Levels and records
**SPEC-002-R-99** Log records MUST have one of these levels (names after RFC 5424's severities, simplified): **Fatal**, **Error**, **Warning**, **Info**, **Debug**, **Trace**. Their meaning:
- *Fatal*: the process is about to terminate (R-86);
- *Error*: an operation failed and the user was or will be told, or a contract violation was contained;
- *Warning*: something unexpected happened that was handled without the user's involvement (a retry, a drop-out, a circuit breaker, a slow operation over budget);
- *Info*: lifecycle events (start-up phases, document open and close as tokens, save completed, profile changed), at most a few per user action;
- *Debug*: details useful for diagnosing a reported problem;
- *Trace*: very detailed per-operation records, for development only.

**SPEC-002-R-100** **Default levels.** Release builds MUST write **Info and above** to the log file by default and keep **Debug and above** in the in-memory ring (R-106). The user MAY switch on **detailed logging** (Debug to file) from Diagnostics for the current session; it MUST switch itself off at the next start `[owner]` Q-04. Trace MUST be available only in Debug and Test builds.

**SPEC-002-R-101** **Record structure.** Each record MUST contain: a monotonic timestamp (R-67) and a UTC wall-clock timestamp with millisecond precision; the level; the context tag and thread name (R-10); the module; a **message key** from a registry (R-108); **typed parameters**; optionally an error code and context chain (R-77). Free text MUST NOT be a parameter type, except compile-time string literals written in the source code.

#### 5.10.2 Privacy by construction
**SPEC-002-R-102** Logs MUST NOT contain, by default or at any level, in any build distributed to anyone other than developers: score content (notes, lyrics, text items, chord symbols, titles, composer and other metadata, instrument names chosen by the user, layout names), file and folder names, full paths, the user's account name or home folder, e-mail addresses, licence keys, tokens, passwords, plug-in state blobs, or the content of the clipboard (ARCH-R-42; FB §I, §O; COM-032; FB §U: signing keys never in logs).

**SPEC-002-R-103** **Allowed parameter types** MUST be limited to: integers, booleans and enumerations defined in the code; durations and sizes; internal object IDs and revision numbers (they reveal nothing about content; SPEC-001-R-155); error codes; job kinds and command IDs (registered names, not user text); **path tokens** (R-104); version strings of Jubelle, the OS and components; plug-in vendor and product names and versions as the plug-in reports them (`[confirm]` with the owner, Q-05); and the **sensitive wrapper** types (titles, names, paths, free text, user strings), which the logger MUST always render as a redaction marker of the form `‹redacted:kind›`, never as their content. **Audio and MIDI device names** MUST be treated as sensitive, because users and operating systems often name devices after their owner (e.g. a headset called after its owner's first name); the device's *kind* (USB, Bluetooth, built-in) and channel and sample-rate figures MAY be logged. There MUST be no way, in Release builds, to convert a sensitive value to an allowed type inside the logging call.

**SPEC-002-R-104** **Path tokens.** Paths MUST be logged only as tokens: a symbolic root (`<app-data>`, `<projects>`, `<documents>`, `<temp>`, `<install>`, `<other>`) followed by `…/` and a per-session counter for the file (`<projects>/…/<file#3>`) and its extension if it is one of Jubelle's own or a known interchange format. The mapping from tokens to real paths MUST NOT be written anywhere. The same tokeniser MUST serve crash reports and Report a Bug (ARCH-R-42; COM-032).

**SPEC-002-R-105** **Third-party messages.** Messages produced by third-party libraries (codecs, font libraries, the UI toolkit, plug-in hosts reporting a plug-in's own text) MUST be passed through the same redaction as user strings unless their content is a known fixed set, because they may echo file names or content.

#### 5.10.3 Destinations, files and rotation
**SPEC-002-R-106** **In-memory ring.** The process MUST keep the last **5,000** records (ARCHITECTURE §8.4) in a fixed-size ring, already rendered with redaction, for crash reports (COM-031: "cleaned last log lines") and Report a Bug (APP-114). Only the last **200** records MAY be put into a crash report by default `[confirm]` with SPEC-12x; Report a Bug shows the user what it includes (FB §O).

**SPEC-002-R-107** **Files.** Records at the file level (R-100) MUST be written by LOG to local files in the user's application-data folder (`<app-data>/Logs/`), never in project folders, never to the network (APP-030). Format: **JSON Lines** (one JSON object per line, UTF-8), so that each line is self-contained and a truncated last line is detectable. One file per process session, named with the start time (UTC) and process ID. Rotation: a file is closed when it reaches **5 MB** and a new one is started; Jubelle keeps at most **10** files and at most **14 days** of logs `[owner]` Q-04, deleting the oldest first, at start-up and at every rotation; total size MUST NOT exceed **50 MB**. The folder MUST be readable and writable only by the user's account. Writes are buffered; LOG flushes at least every **1 s**, immediately for Error and Fatal records, and at shutdown.

**SPEC-002-R-108** **Message registry.** Message keys MUST come from a registry (module, key, level, parameter names and types, English template for developers). The registry MUST be checked at build time so that every parameter's type is an allowed type (R-103). The registry MAY be used to render records as readable text in the Diagnostics viewer.

**SPEC-002-R-109** **The RT log path.** RT MUST log only by writing a fixed-size record (message key ID, up to four integer or floating-point parameters, the RT epoch) into a pre-allocated SPSC ring that LOG (or a W housekeeping job) drains. If the ring is full, the record is dropped and a counter increments; the next drained record reports the number dropped. RT MUST NOT format text.

**SPEC-002-R-110** **Non-blocking producers.** Logging from E, W, IO and F MUST NOT block: records go into a bounded multi-producer queue to LOG (target cost R-166). When the queue is full: Trace and Debug records are dropped first, then Info; Warning and above MUST be kept by evicting lower-level records, and if the queue holds only Warning and above, the producer drops its record and increments a counter (never waits). Fatal records are written synchronously by the dying thread (R-86).

**SPEC-002-R-111** **Rate limiting.** A message key logged more than **20 times per second** MUST be collapsed: further records with that key in that second are counted and reported once ("repeated 312 times").

**SPEC-002-R-112** **Log write failures** (disk full, folder removed) MUST NOT affect the program beyond logging: LOG keeps the in-memory ring, retries opening a file every 30 s, and records the gap.

**SPEC-002-R-113** **Diagnostics view.** Diagnostics (ARCHITECTURE §8.5) MAY show the current session's log, rendered from the registry, and MUST offer "Open logs folder". Report a Bug MUST include logs only as described by its own spec, with the user's review (FB §O).

**SPEC-002-R-114** **Developer builds.** Debug and Test builds MAY add a developer-only sink (console, debugger output) and MAY render sensitive values in clear **only** when an explicit developer setting is on and the build is not distributable; Release and Release-checked builds MUST NOT contain the code path that does so.

### 5.11 Determinism
*Covers ENG-051, CND-062, PLY-023, NOT-031, APP-151. Refines ARCHITECTURE P4, ARCH-R-26, ARCH-R-29; SPEC-001-R-201 property 5.*

#### 5.11.1 What must be identical, and where
**SPEC-002-R-115** The engine's outputs MUST meet these **determinism classes**:

| Class | Requirement | Outputs |
|---|---|---|
| **D1: identical everywhere** | bit-identical (or equal by canonical comparison) for the same inputs and the same Jubelle version, across runs, processes, thread counts (1 to 64), executor implementations (R-48), build flavours (R-97) and platforms (Windows x86-64, macOS arm64 and x86-64) | model operations and their IDs (SPEC-001-R-201 item 5); editing command results (SPEC-021-R-002 `[confirm]`); canonical dumps; native serialisation: the content parts and the content digest (SPEC-010-INV-08, SPEC-010-R-14; *0.2: v0.1 said "native serialisation bytes"*); journal records in their canonical comparison form (R-185); layout **decisions** (breaks, system and page membership, ordering, quantised positions; ARCH-R-26) and therefore the canonical display-list dump (BENCH-T §3.3); condensing decisions; analysis results (chord identification, proofread findings); arranging generator output (BBH; NOT-031); performance events (ARCH-R-29); MIDI export bytes; MusicXML export bytes |
| **D2: identical on one platform** | bit-identical across runs, processes, thread counts, executor implementations and build flavours, on the same platform and processor architecture; across platforms, within a stated tolerance | offline audio renders with the built-in sampler and built-in effects (BENCH-T §3.4; FB §J "repeated exports identical"); PNG raster output (BENCH-T §3.3 perceptual tolerance across OSes); PDF bytes apart from metadata the PDF spec requires to vary (SPEC-051 `[confirm]`). Cross-platform audio tolerance `[confirm]` in SPEC-073 (proposed: peak difference ≤ −90 dBFS) |
| **D3: not required** | may vary | real-time playback timing; anything involving third-party plug-ins (documented per plug-in; ARCHITECTURE §5.9); wall-clock times; performance counters; log timestamps; the order in which background results *arrive* (but not what they contain) |

"The same inputs" means: the same snapshot (equal by SPEC-001-R-208), the same settings and style values, the same bundled fonts and font files, the same seeds (R-121), and the same options of the operation. *Reasoning:* D1 is what the golden tests compare across both CI platforms and what makes "laying out twice changes nothing" (ENG-051) and convergence (CND-062) testable; D2 is the most that can be promised for audio, where SIMD code paths and compiler differences make bit-identity across processor architectures impractical without giving up speed.

**SPEC-002-R-185** *(added in 0.2, review R6 M10)* **Canonical comparison form.** D1 and D2 are judged on each output's **canonical comparison form**, which is the output with a declared, closed list of **variable fields** removed or replaced by a placeholder. The list is: wall-clock times (R-67), including the times in journal records (SPEC-020-R-04 item 3, R-46) and log timestamps; journal session IDs, temporary file names and other identifiers drawn from OS randomness (R-121; SPEC-020-R-41); save stamps (SPEC-020-R-115; SPEC-010 §5.3.3); the native package's thumbnail part, which is present only if a layout of that revision was complete when the file was written and whose pixels are raster output (SPEC-010-R-15, SPEC-010-INV-08); and PDF metadata that the PDF specification requires to vary (SPEC-051 `[confirm]`); *(0.3, R16; SPEC-031 review R15 F-13, X-031-03)* and the native file's **last-resolved font records** (SPEC-031-R-116), which describe the fonts installed on the machine that saved the file. Nothing else MAY be excluded. Each output's comparison form MUST be defined by the specification that owns the output and implemented once, for the golden tests (R-T11) and for the schedule exploration (R-T04). *Reasoning: v0.1 claimed D1 for journal records and native file bytes, which carry clocks, random identifiers and a timing-dependent thumbnail; R-116 forbids exactly that dependence, so the claim had to be narrowed to what can hold.*

#### 5.11.2 Rules that make it so
**SPEC-002-R-116** **Order independence.** No D1 or D2 output MAY depend on: the order in which jobs ran or finished; the number of workers; memory addresses (pointer comparison, pointer hashing, address-based sort); iteration order of unordered (hash) containers; the order of entries in a directory listing; or the timing of cancellation. Parallel results MUST be combined in an order defined by the data (e.g. by measure index, staff index, ID), never by completion order.

**SPEC-002-R-117** **Reductions.** Floating-point sums, minima with ties and other reductions over parallel pieces MUST use a fixed reduction tree defined by the data (e.g. pairwise by index), so that the grouping of operations is the same for every thread count. Integer and rational arithmetic is exact and order-independent (SPEC-001 §5.1).

**SPEC-002-R-118** **Floating point.** All engine code MUST be compiled with value-changing optimisations disabled: no "fast math", no reassociation, no contraction of multiply-add into fused operations (ARCH-R-26), and with the same IEEE 754 binary64 and binary32 semantics on every platform (no extended-precision intermediates). Only operations that IEEE 754 requires to be correctly rounded (+, −, ×, ÷, square root, conversions, fused multiply-add when written *explicitly* and available on every target) MAY feed D1 outputs. Platform mathematics-library functions (sin, cos, tan, exp, log, pow, atan2, cbrt, hypot…) MUST NOT feed D1 outputs; where such a function is needed (e.g. curve shapes), the engine MUST use its own implementation written from public numerical methods, with the same operations on every platform, or exact arithmetic, and the result MUST be quantised (ARCH-R-26) before it influences any decision (Monniaux 2008 describes the failure modes avoided here). SIMD code MAY be used for D1 outputs only if it performs the same IEEE operations in the same order as the scalar definition.

**SPEC-002-R-119** **Quantised decisions.** Every comparison that decides a D1 outcome (a break, a collision move, a choice between candidates) MUST compare quantised values (the layout quantum of ARCH-R-26, fixed in SPEC-032 `[confirm]`) or exact values, and ties MUST be broken by a fixed rule (e.g. lowest index, then lowest ID). Values MUST be quantised once, at a defined point, not repeatedly.

**SPEC-002-R-120** **Locale and environment independence.** Number formatting and parsing for files, logs and dumps MUST be locale-independent (shortest round-trip formatting; C++17 `to_chars`/`from_chars` semantics). D1 outputs MUST NOT depend on the user's locale, time zone, language, OS version, screen resolution, environment variables, or the current directory. Text sorting that affects D1 outputs MUST use a fixed comparison (e.g. Unicode code-point order after a defined normalisation), not the OS collation; collation for *display* (e.g. lists in dialogs) MAY follow the user's locale.

**SPEC-002-R-121** **Randomness.** Engine code MUST NOT use unseeded or OS randomness for anything that influences a D1 or D2 output. Where randomness is wanted (humanisation, PLY-023, off by default; dither for 16-bit export; generator variety in BBH if any; the corpus generator, BENCH-T §2.3), the engine MUST use a **specified pseudo-random algorithm** (SplitMix64, Steele, Lea and Flood 2014, recommended; its definition is public and a few lines long) seeded from stable inputs: a seed stored in the document or the operation's options, combined with a purpose constant and the IDs or indexes of the items concerned, so that a value for one item does not depend on how many other items were processed or in what order. OS randomness MAY be used only for identifiers that are not outputs (journal session IDs, temporary file names, document UUIDs at creation; SPEC-020-R-41, SPEC-010 `[confirm]`).

**SPEC-002-R-122** **Clocks and identity.** D1 outputs MUST NOT depend on clocks (R-67), process IDs, thread IDs, or counters other than those stored in the document (e.g. the ID allocator, SPEC-001-R-156).

**SPEC-002-R-123** **Caches must not change results.** A result computed with any cache (layout stage caches, once-cells, tile caches, hybrid audio caches) MUST equal the result computed without it (R-94). Cache keys MUST include every input that affects the result (ARCH-R-24: revisions of the scope, style hash, font hash).

**SPEC-002-R-124** **Bounded iteration.** Every iterative computation (collision passes, condensing-layout interaction, spacing refinement) MUST have a fixed maximum number of passes and a deterministic result when the maximum is reached (ARCH-R-27; CR "must never loop"). The maximum MUST NOT depend on time or on load.

**SPEC-002-R-125** **Cancellation does not leak into results.** A job that is cancelled and re-run on the same inputs MUST produce the same result as an uncancelled run (no state carried from the cancelled attempt; R-43).

**SPEC-002-R-126** **Versions.** D1 holds for the same Jubelle version. A version that changes a D1 output (e.g. an engraving improvement) MUST do so only through reviewed golden changes (BENCH-T §3.3; BT-R-07), and the change MUST be listed in the release notes in plain language where it can move music on existing scores `[confirm]` with the owner's release process.

**SPEC-002-R-127** **Compiler and library versions** used for release builds MUST be pinned per release (ARCHITECTURE §12.2), and the cross-platform D1 tests (R-T11) MUST run on the pinned toolchains.

**SPEC-002-R-128** **Fonts.** Layout and rendering MUST use the bundled font files' metrics and shaping (ARCHITECTURE §5.7), never system font metrics, for D1 outputs. A document that uses a system font not bundled MUST be marked in Diagnostics as "layout depends on a system font" and is excluded from the cross-platform D1 guarantee for the affected text (its *placement decisions* still follow R-119).

### 5.12 Resource limits
*Covers APP-032, APP-150, APP-153.*

#### 5.12.1 Limits
**SPEC-002-R-129** Every queue, cache and buffer in the runtime MUST have a stated bound. The defaults are:

| Resource | Bound (default) | Behaviour at the bound | Source |
|---|---|---|---|
| Worker pool | R-47 | — | ARCH §6 |
| Queued jobs per document per class | 10,000 | submission returns `E-BUSY`; the submitter coalesces (R-24) | this spec |
| Journal queue | 64 MB per process | SPEC-020-R-53 notice; editing continues | SPEC-020 `[confirm]` |
| Log queue | 8 MB | R-110 dropping order | this spec |
| Log in-memory ring | 5,000 records | oldest overwritten | ARCH §8.4 |
| Log files | 10 × 5 MB, 14 days, 50 MB total | oldest deleted | ARCH §8.4 |
| RT rings | sized at stream start (R-58) | R-58 | ARCH-R-34 |
| Undo history | 256 MB per document, global budget per SPEC-020 | pruning | ARCH-R-15; SPEC-020 §5.7 `[confirm]` |
| Layout caches | 200 MB for ORCH-40×300, evictable | governor (R-134) | ARCH §8.7 |
| Tile cache | 256 MB, LRU | governor | ARCH §8.7 |
| Reclamation queue | no hard bound; priority raised at 64 MB | R-27 | this spec |
| Worker thread stack | 2 MB `[confirm]` | — (no unbounded recursion, R-131) | this spec |
| Script CPU and memory | per ARCH-R-41 | script stopped, transaction rolled back | ARCH §8.3 `[confirm]` |

**SPEC-002-R-130** **Untrusted input limits.** Readers of files and clipboard data MUST enforce limits before allocating: maximum decompressed size per container part and in total, maximum element count, maximum nesting depth, maximum string length. The values belong to SPEC-010, SPEC-012 and SPEC-013 `[confirm]`; this spec requires that (a) each reader has them, (b) exceeding one is an expected failure with a plain message, never a crash or a hang, and (c) a reader's memory use is bounded by a stated multiple of the limits.

**SPEC-002-R-131** **No unbounded recursion.** Engine code MUST NOT recurse to a depth that depends on input size or on untrusted input, except with an explicit depth limit that fits within the worker stack (R-129) with a safety factor of 4. Tree walks over persistent structures and reclamation (R-27) MUST be iterative or bounded by the structure's guaranteed height.

**SPEC-002-R-132** **File handles and other OS resources** (threads, file descriptors, shared-memory segments, audio streams) MUST be released deterministically by ownership (R-84). The runtime MUST NOT keep more than **64** files open at once for one document's operations `[confirm]`.

#### 5.12.2 The memory governor
**SPEC-002-R-133** The runtime MUST provide a **memory governor** to which every evictable cache (layout stage caches, tile cache, once-cell values that can be recomputed, decoded sample caches, hybrid audio caches, analysis caches) registers with: its current size (estimated bytes), an eviction priority (cheap to recompute first), and an eviction function that is safe to call from a Housekeeping job. Non-evictable memory (model snapshots, history, journal queue, RT blocks) MUST be *accounted* (R-32) but not evicted.

**SPEC-002-R-134** The governor MUST evict, lowest priority first, when (a) a cache exceeds its own budget (R-129); (b) the total of evictable memory exceeds the adaptive profile's budget (APP-150); or (c) the `platform` layer reports memory pressure from the OS (on Windows, the low-memory resource notification; on macOS, the memory-pressure dispatch source). Under OS memory pressure it MUST evict down to **50%** of the evictable budget and raise the reclaimer's priority (R-27). Eviction MUST NOT affect results (R-123), only speed; caches needed for the visible page MUST be evicted last.

**SPEC-002-R-135** **Memory budgets** of ARCHITECTURE §8.7 apply; this spec adds the runtime's own overhead: runtime structures excluding caches and queues ≤ **16 MB** per process, and per open document ≤ **1 MB** plus the model.

#### 5.12.3 Large documents
**SPEC-002-R-136** The runtime MUST remain within the targets of §8 for the stress document RD-3 (SPEC-001-R-189: 100 staves × 1,000 bars) for every target that does not scale with document size (publication, acquisition, scheduling latency, cancellation latency, logging cost, E-side reclamation cost). Targets that scale (full layout, full save) are SPEC-900's.

**SPEC-002-R-137** **Long sessions.** A session of **8 hours** with continuous editing (scripted, 1 edit per second on RD-2) MUST show no growth of runtime-owned memory beyond the bounded caches and the history budget, and no growth in the number of threads or OS handles (test R-T10).

**SPEC-002-R-138** **Many documents.** With **20** documents open (each RD-2), switching between them MUST meet the ARCHITECTURE §9.2 budgets for the active document; background work for inactive documents MUST run at Background class or lower, and their caches are evicted first under pressure.

**SPEC-002-R-139** **Power and thermal.** On battery power with the Automatic profile, and when the OS reports a low-power mode, the runtime SHOULD reduce Background and Bulk concurrency (R-47) and MUST NOT reduce Interactive work or RT priority.

**SPEC-002-R-140** **Disk space.** Before starting a Bulk export job or a journal checkpoint, IO MUST check free space against an estimate of the output size and report a plain-language expected failure if it is insufficient, rather than failing halfway (the atomic-write rules still apply, ARCH-R-22).

### 5.13 Start-up, document lifecycle and shutdown (runtime side)
*Covers APP-146, APP-149, FIL-016.*

**SPEC-002-R-141** **Start-up order.** The runtime MUST start in this order: (1) `platform` initialisation and the in-memory log ring; (2) LOG and the log files (log rotation and deletion of old files is queued, not waited for); (3) the IO lanes; (4) the executor (worker pool); (5) the E dispatcher binding supplied by the host; (6) the journal scan for recovery (SPEC-020 §7.1, SPEC-020-R-63), as a Preparation job whose result is posted to E; *(0.2, review R6)* opening any document, including documents passed on the command line or by the OS, MUST depend on that result (SPEC-020-R-63 requires the scan before any document opens); (7) the audio device, **lazily**, when first needed or as a Background job after the first window is shown (APP-149: not loading every plug-in or library at start-up). Settings and profile files MUST be read by IO, not E (R-06).

**SPEC-002-R-142** **Background start-up preparation** (APP-149) MUST run as Background jobs with a visible status that the application can show (job progress, R-49), and MUST be cancellable and re-prioritised to Interactive when the user asks for the thing being prepared (e.g. pressing Play before the sound set has loaded raises the sound-loading job).

**SPEC-002-R-143** **Opening a document** MUST follow R-50 (built off E, adopted in O(1)), then submit Interactive layout for the first visible page (ARCHITECTURE §9.2 "Open → first page visible").

**SPEC-002-R-144** **Closing a document** MUST, on E: stop accepting new jobs for it; cancel its jobs (R-41); let a save in progress finish (SPEC-010-R-50); hand the journal's `Close` to the journal lane (SPEC-020-R-62); release the cell; and return to the event loop. *(0.2, review R6 M3)* These steps MUST happen in the order and with the conditions of R-178; in particular `Close` MUST NOT be handed over before the outcome of a save in progress is known. Reclamation follows R-29. E MUST NOT wait for running jobs of that document to observe cancellation; they finish on their own and their results are discarded.

**SPEC-002-R-178** *(added in 0.2, review R6 M3)* **Close as a continuation chain.** Closing a document (after the application's Save / Don't Save / Cancel choice, SPEC-010-R-50) MUST proceed on E as a chain of continuations, never as a blocking wait:
1. the document enters a **closing** state: no new edits, no new jobs except the ones below; Background, Bulk and Interactive jobs of the document are cancelled (R-41); the window MAY show a progress state (R-05);
2. if a save of the document is in progress or was requested by the user's choice, E waits for its outcome **as a dependency** (`onSaved` or `onSaveFailed`, posted to E, R-177);
3. if the save **failed**, the close MUST be **abandoned**: the document leaves the closing state and stays open and dirty, its journal untouched, and SPEC-010's failure message is shown; when the close was part of quitting, quitting stops at this document `[owner]` Q-07;
4. only after a successful save, or when the user chose Don't Save, or when the document was clean, E hands `Close` to the journal lane; the journal lane appends and flushes it, and only after that flush is durable does SPEC-020's journal removal (SPEC-020-R-62) proceed, off E;
5. E releases the publication cell and history references; reclamation follows R-29.
A failure to write `Close` leaves the journal in place, which at the next start is an interrupted session that SPEC-020 handles (safe). *Reasoning: v0.1 listed these steps without an order; handing over `Close` while a save was still running could delete the only copy of unsaved work if that save then failed.*

**SPEC-002-R-145** **Shutdown.** Quitting MUST: close every document as in R-144 and R-178 (after the Save / Don't Save choices that the application handles; a failed save stops the quit at that document, R-178 item 3); stop the audio stream (RT first, then the graph is released on a non-RT context); cancel Background, Bulk and Housekeeping jobs; wait, **off E** (a shutdown progress state on E, R-05), for save jobs and the journal lane's final flush and `Close` records with a deadline of **10 s** `[confirm]` (after which the remaining journals stay on disk and are found as interrupted sessions at the next start, which is safe); stop the workers; flush and close LOG last. The process MUST NOT free every object before exiting if that costs more than 200 ms: once all files are flushed and closed, it MAY exit without reclaiming memory.

**SPEC-002-R-146** **OS session end** (log-off, shutdown, sleep notifications from the OS) MUST trigger an immediate journal flush (SPEC-020-R-52) and, for log-off and shutdown, the shutdown of R-145 within the time the OS allows; work is safe because of the journal even if the OS terminates the process early.

**SPEC-002-R-147** **Second instance and several processes.** The runtime MUST NOT share memory or locks between Jubelle processes, except through files and the OS locks that SPEC-020-R-42 defines `[confirm]`.

**SPEC-002-R-148** **E stall detector.** A watchdog on a non-E thread MUST observe E's progress (a heartbeat counter incremented by the event loop binding) and, when E has not returned to its event loop for **100 ms**, record the duration and the current command ID or job kind at Warning level when it ends (and at **2 s**, while it continues, a Warning with the same data, plus a stack sample in Debug and Release-checked builds). Stalls MUST be counted for Diagnostics and benchmarks. The detector MUST NOT interrupt or terminate E.

### 5.14 Single-threaded mode and the WebAssembly-capable build
*Covers APP-034. Refines ARCH-R-64 and FB §AK.*

**SPEC-002-R-149** **One code base, two modes.** The engine MUST be buildable and testable in a **single-threaded mode** in which E, W, IO and LOG run on one OS thread: the single-threaded executor (R-48 item 2) runs jobs from the host's loop, IO operations run as jobs that call the `platform` file interface, and LOG is a Housekeeping job. No engine module MAY have a separate code path for this mode other than the runtime itself and `platform` implementations. *Reasoning:* FB §AK asks for a core "buildable without the GUI toolkit and without threads"; ARCH-R-64 makes the single-threaded mode a tested deliverable of M01. A separate code path would be a second implementation and would rot (FB §U "no duplicate implementation").

**SPEC-002-R-150** **Same results.** In single-threaded mode every D1 and D2 output MUST be identical to the threaded mode's (R-115). The engine test suite MUST run in this mode in CI (ARCH-R-64; R-T12).

**SPEC-002-R-151** **Cooperative loop.** The single-threaded executor MUST expose `runSlice(budget)`: run runnable jobs in priority order until the budget (default **8 ms**) is used, stopping at the next checkpoint (R-38) after the budget expires, then return to the host. The host calls it from its loop (on the desktop test harness, in a loop; in a browser, from a scheduled callback). E continuations posted through the dispatcher and jobs share the loop; E continuations MUST run before W jobs of every class except Interactive. With checkpoints at most 1–2 ms apart (R-38), the loop keeps input latency within one frame plus one checkpoint interval.

**SPEC-002-R-152** **No waiting at all.** In single-threaded mode, nothing MAY block: join-with-help (R-44) runs the joined jobs inline; waits with deadlines (R-64, R-68) become dependency continuations; IO completion is a continuation from the `platform` interface (which MAY be asynchronous, as browser storage is). Engine code that is correct under R-05, R-44 and R-89 needs no change for this; the single-threaded test build verifies it.

**SPEC-002-R-153** **Snapshots and reclamation** in single-threaded mode MUST use the same mechanisms (handles, retire list, reclaimer job); atomics are then uncontended. The hazard-slot scan has one slot.

**SPEC-002-R-154** **Audio without an RT thread.** In single-threaded mode, real-time playback MUST be supplied by a `platform` audio-output abstraction (FB §AK) in one of two forms, chosen by the platform implementation: (a) a **separate audio context** provided by the environment that can receive pre-rendered or prepared blocks only by message (e.g. a browser's audio worklet, which runs elsewhere but shares no memory with a non-threaded WebAssembly module) — then RT's code runs in that context with prepared blocks sent by copy, and all RT rules (R-51 to R-62) apply to it; or (b) **render-ahead**: the cooperative loop renders audio in advance into a buffer of at least **200 ms** `[confirm]` that the environment plays, accepting that edits during playback are heard after that delay and that heavy slices can cause a drop-out, which is counted. Either way, offline rendering (R-61) is unchanged and D2-identical. The desktop product never uses (b).

**SPEC-002-R-155** **What a WebAssembly-capable build leaves out** (FB §AK; ARCH-R-64): plug-in hosting (no processes; ARCHITECTURE §12.7), printing (PDF download instead; ARCH-R-61), MIDI device I/O unless the platform offers it, OS memory-pressure notifications (the governor then uses its fixed budgets only), OS thread priorities, the crash-handler process (fatal errors are reported to the host), and secure credential storage. Each MUST already be an optional component behind a `platform` interface, so that the engine links without it.

**SPEC-002-R-156** **Files and journal.** In a WebAssembly-capable build, the `platform` file interface maps to the environment's storage; atomic replace and flush semantics MUST be provided by that implementation or the corresponding SPEC-010 and SPEC-020 guarantees MUST be reported as unavailable to the user ("This browser can't keep a safety copy") rather than silently weakened `[confirm]` in a future web SPEC.

**SPEC-002-R-157** **Logging** in single-threaded mode MUST keep the in-memory ring and MAY write to a host-provided sink instead of files; the privacy rules (§5.10.2) apply unchanged.

**SPEC-002-R-158** **Scope of this spec for the web.** This spec makes a WebAssembly build *possible*; it does not commit to one (ARCHITECTURE §1.2; APP-034 "research only"). The deliverable in M01 is the single-threaded mode on the desktop CI platforms (R-T12). An actual WebAssembly compilation check MAY be added to CI as an informative job `[owner]` Q-06.

---

## 6. Invariants

These are properties of the running system (not of documents). Each MUST hold at every observable point and is checked as stated.

| ID | Invariant | Checked by |
|---|---|---|
| **SPEC-002-RINV-01** | Only E writes a publication cell; a cell always holds a fully published, valid snapshot of its document. | context assertion (R-12); R-T01 |
| **SPEC-002-RINV-02** | No reclaimed object is reachable from any snapshot handle, hazard slot, once-cell, cache entry, job input or RT prepared block. | level-3 reclamation audit (R-92); address sanitizer runs (R-T02) |
| **SPEC-002-RINV-03** | RT holds no snapshot handle and no counted reference whose release could free memory. | RT trap (R-95); code review rule (R-52, R-55) |
| **SPEC-002-RINV-04** | Every job result carries the revision it was computed from; no output combines results of two revisions of one document as if they were one (R-42). | R-T06; level-2 assertion in consumers |
| **SPEC-002-RINV-05** | No thread holds locks in a non-increasing rank order; no lock is held across a checkpoint, join, I/O, process wait or call to user code. | lock-rank checker (R-72, R-96) |
| **SPEC-002-RINV-06** | Every queue, ring and cache is within its bound (R-129). | assertions at enqueue (level 1); R-T19 |
| **SPEC-002-RINV-07** | No log record contains a value of a sensitive type rendered in clear, or a free-text parameter (R-101 to R-105). | build-time registry check (R-108); canary test (R-T13) |
| **SPEC-002-RINV-08** | The job dependency graph is acyclic. | R-45 |
| **SPEC-002-RINV-09** | A D1 output is identical across thread counts, executors, flavours and platforms (R-115). | R-T04, R-T11, R-T12 |
| **SPEC-002-RINV-10** | E never blocks on another context except leaf locks (R-05, R-71). | stall detector (R-148); debug wait instrumentation (R-T22) |

---

## 7. Operations and behaviours (summary, including errors)

| Operation | Context | Behaviour | Errors and outcomes |
|---|---|---|---|
| `publish(doc, snapshot)` | E only | O(1) swap; old root retired (R-13, R-14, R-17) | none (cannot fail); contract violation if not on E |
| `acquire(doc)` → handle | any non-RT | lock-free; latest or newer snapshot (R-15) | `E-CLOSED` if the document has closed and its cell is gone |
| drop a handle | any non-RT | decrement; zero on E → reclamation queue (R-18, R-26) | none |
| `onceCell.get(compute)` | any non-RT | compute once, publish by release (R-21) | the compute function's own result error is stored and returned to every caller for that snapshot |
| `submit(job)` | E, W, IO, F (F only to post) | queued by class; supersession applied (R-34 to R-40) | `E-BUSY` at the bound (R-129); `E-CYCLE` on a dependency cycle (Release; R-45); `E-SHUTDOWN` after shutdown started |
| `cancel(job or key)` | any non-RT | token set; queued job removed (R-40, R-43) | none; idempotent |
| `raise(job, class)` | any non-RT | class raised, dependencies inherit (R-36) | none |
| `join(children)` | W | helps by running same-or-higher class jobs (R-44) | children's errors aggregated in a fixed order (by child index; R-116) |
| `post(continuation)` | any non-RT, F | FIFO on E (R-04) | `E-SHUTDOWN` after the dispatcher stopped |
| hand a prepared block to RT | non-RT | SPSC or atomic exchange; effective at buffer boundary (R-53 to R-56) | ring full: producer retries later (never RT waits) |
| retire an RT block | non-RT | freed after RT epoch +2 or stream stop (R-57) | none |
| `log(level, key, params)` | any (RT via RT path) | non-blocking enqueue (R-109, R-110) | dropped and counted at the bound |
| report an expected failure | any non-RT | result value with code, message key, context (R-76, R-77) | — |
| contract failure | any | Debug/Test: stop; Release: contain at nearest boundary (R-81, R-82); on RT: flag and silence (R-83) | fatal if inside runtime core (R-83) |
| fatal condition | any | final record, crash path, terminate (R-86) | — |
| memory pressure | governor (Housekeeping) | evict to 50% of evictable budget; raise reclaimer (R-134) | none |
| `runSlice(budget)` | single-threaded host loop | runs jobs and continuations in priority order until budget (R-151) | none |
| shutdown | E initiates; waits off E | R-145 order; 10 s deadline for saves and journal | remaining journals left for recovery (safe) |

---

## 8. Performance and quality targets

Reference machines: RM-W and RM-M (ARCHITECTURE §9.2; to be fixed in SPEC-900 `[confirm]`). Release build unless stated. Medians and percentiles over at least 10,000 operations for micro-benchmarks, 10 runs for scenario benchmarks. "Under load" means: the worker pool saturated with Background layout of RD-1's parts and an RD-1 PDF export (Bulk), the journal receiving 100 commits/s, and playback running with built-in sounds.

| ID | Target | Budget |
|---|---|---|
| **SPEC-002-R-159** | Publish a snapshot (E) | ≤ 1 µs p99, allocation-free on E, independent of document size (RD-1 to RD-3) |
| **SPEC-002-R-160** | Acquire a handle | ≤ 1 µs p99 uncontended (SPEC-001-R-194); ≤ 5 µs p99 with 16 threads acquiring continuously while E publishes 1,000 times per second; never blocks E (measured E publish latency unchanged within 10%) |
| **SPEC-002-R-161** | E-side cost of retiring a revision (cell swap, history pruning, dropped handles) | ≤ 2 µs per retired root, O(1) |
| **SPEC-002-R-162** | Reclamation | a superseded revision after a single-note edit on RD-1 reclaimed within R-28's 2 s (idle) / 10 s (under load); the whole of a closed RD-1 reclaimed within 5 s (R-29) using ≤ 300 ms of worker CPU |
| **SPEC-002-R-163** | Cancellation latency (token set → job has released its resources) | ≤ 2 ms p99 for Background, Bulk, Housekeeping; ≤ 3 ms p99 for Interactive and Preparation |
| **SPEC-002-R-164** | Scheduling | Interactive start latency ≤ 1 ms p99 under load (R-36); Preparation ≤ 5 ms p99; submission cost on E ≤ 2 µs median, ≤ 10 µs p99 |
| **SPEC-002-R-165** | Notification on E | ≤ 50 µs p99 per subscriber (R-24); publication plus all notifications for a single-note edit ≤ 200 µs p99 (within SPEC-020-R-85's and ARCHITECTURE §9.2's per-edit budgets `[confirm]`) |
| **SPEC-002-R-166** | Logging cost on the producer | non-RT: ≤ 1 µs median, ≤ 5 µs p99, no allocation on E for records whose parameters are scalars; RT path: ≤ 200 ns, allocation-free |
| **SPEC-002-R-167** | Real-time safety | 0 RT-trap violations in the 1-hour soak (BENCH-T §3.7); 0 drop-outs caused by load in the soak run *under load* at a 256-frame buffer, 48 kHz (ARCHITECTURE §5.9 default `[confirm]`); RT callback CPU ≤ 50% of the buffer period at the soak's instrument count `[confirm]` SPEC-070 |
| **SPEC-002-R-168** | Journal lane isolation | SPEC-020-R-89 and R-90 (written ≤ 50 ms p99, durable ≤ 1 s p99) still met while a save of RD-1 and a PDF export run on the bulk lane `[confirm]` |
| **SPEC-002-R-169** | Memory | runtime overhead within R-135; zero growth across 50 open/close cycles of RD-1 (ARCHITECTURE §8.7, ± 1 MB allocator noise); 8-hour session within R-137 |
| **SPEC-002-R-170** | Always-on instrumentation (counters, level-0 checks, stall detector) | ≤ 1% of CPU time on the B-EDIT-1 and B-LAYOUT benchmarks (*0.2: v0.1 said "B-EDIT", which BENCH-T §1.3 does not define*), compared with a build where they are compiled out (measured once per milestone) |
| **SPEC-002-R-171** | E stalls attributable to the runtime (journal, logging, reclamation, scheduling) | 0 stalls > 16 ms in the B-EDIT-1 to B-EDIT-3, B-UNDO and B-RENDER-1 benchmarks, including under load (*0.2: v0.1 named "B-EDIT" and "B-SCROLL"*); in B-BULK, no E block longer than one slice of R-176 |
| **SPEC-002-R-172** | Single-threaded mode | an E continuation posted while Background work is runnable starts within 10 ms p99 (R-151 with 8 ms slices); D1 outputs identical to threaded mode (R-150) |
| **SPEC-002-R-173** | Start-up and shutdown | runtime initialisation (R-141 steps 1–5) ≤ 50 ms; shutdown with no save pending ≤ 2 s; hard deadline 10 s (R-145) |
| **SPEC-002-R-174** | Containment | a contained job failure or transaction rollback adds ≤ 5 ms to the operation; no memory or handle leak per contained failure (R-T15) |

**SPEC-002-R-175** These targets MUST be in the automated benchmark suite (new micro-benchmarks B-RT-PUBLISH, B-RT-ACQUIRE, B-RT-RECLAIM, B-RT-CANCEL, B-RT-SCHED, B-RT-LOG; scenario benchmarks B-RT-LOAD and B-RT-SOAK), gated as ARCH-R-44 and BENCH-T §3.7 require. A miss is changed only by a recorded decision, never by weakening the test (BT-R-07; COM-045).

---

## 9. Test obligations

Every requirement maps to at least one test in the implementation repository's register (BENCH-T §3.1). The following tests are required; the requirement IDs they cover are in brackets.

- **R-T01 Snapshot concurrency** [R-13 to R-20, RINV-01]: SPEC-001-R-203's test (readers continuously traverse snapshots and compute checksums while E applies random transactions; each checksum equals the single-threaded checksum of that revision), run with 1, 2, 8 and 32 reader threads, under the thread sanitizer and without it. Readers also hold handles across thousands of later commits and verify them at the end.
- **R-T02 Reclamation safety** [R-17, R-25 to R-30, RINV-02]: a stress test that publishes at the maximum rate while readers acquire, hold for random times, and drop handles; run under the address sanitizer (no use-after-free) and with the level-3 audit (every freed node unreachable). Readers are paused by a test hook at every step of the acquisition protocol (between load, announce and re-load) to prove that E and the reclaimer still make progress and that the paused reader's snapshot survives. *(0.2, review R6 M4)* Runs on arm64 (macOS CI) as well as x86-64, and includes a variant built with the orderings of R-179 deliberately weakened in a test-only configuration, which the test must detect (so the test is known to be able to fail).
- **R-T03 Thread-sanitizer suite** [§5.2 to §5.7]: the engine's unit, property and concurrency tests, the scheduler tests and a scripted editing session with layout and playback preparation, under the thread sanitizer, with zero reports (suppressions only for third-party code, each justified in the register).
- **R-T04 Schedule exploration** [R-35, R-40, R-42, R-43, R-48, R-116, R-117, R-125, R-185, R-186, RINV-09]: with the deterministic test executor as R-186 specifies it (SplitMix64 choices; jobs, E continuations, scripted commits and cancellations interleaved; failures recorded as replayable, shrinkable choice lists), ≥ 1,000 seeds per CI run and ≥ 100,000 nightly `[confirm]` (CI budget, FB §V), each with random cancellations: layout, condensing, playback preparation, analysis, BBH generation and serialisation of C2 documents give outputs identical to the reference schedule. A difference reports the seed and the choice list, which reproduce it; a test also checks that the same seed gives the same choice list on Windows and macOS. Outputs are compared in their canonical comparison form (R-185).
- **R-T05 Progress guarantees** [R-14, R-15, R-17, R-179]: on x86-64 and arm64; E's publication completes while every reader thread is suspended at an arbitrary point (test hooks); acquisition completes while E is suspended; if the implementation uses the standard library's atomic shared pointer, a test confirms it is lock-free on every target (`is_lock_free`) and the build fails otherwise.
- **R-T06 Scheduling, staleness and cancellation** [R-34 to R-45, R-163, R-164, RINV-04]: priority order and ageing (R-37) with synthetic jobs; supersession removes queued stale jobs and cancels running ones; cancelled jobs leave no partial file, once-cell value or cache entry; a cancelled-then-rerun job equals an uncancelled run; consumers never mix revisions (a fault-injected slow job for revision *r* finishing after revision *r+1*'s must be discarded); dependency cycles are rejected; priority inheritance raises dependencies; joins never run lower-class jobs.
- **R-T07 RT safety soak** [R-51 to R-58, R-95, R-167, RINV-03]: the RT-trap build plays the soak set for 1 hour under load (§8) with zero violations and zero load-caused drop-outs; each third-party DSP component listed as RT-safe (R-52) is included; the trap itself is tested by deliberately allocating, locking and doing file I/O on RT in a dedicated test, which must be caught.
- **R-T08 Block hand-over** [R-54, R-56, R-57, R-59, R-61]: during playback, 10,000 random edits cause block swaps; the output (captured offline from the same graph with the same swap schedule) has no stuck notes and no discontinuity attributable to a swap (sample-to-sample jump above a threshold that SPEC-070 sets `[confirm]`); retired blocks are freed only after the epoch rule; stopping the stream frees all retired blocks; real-time and offline rendering of the same events with the same swap points are bit-identical (D2).
- **R-T09 Leaks** [R-29, R-32, R-169]: 50 open/close cycles of RD-1 with layout, playback and an export each time: memory returns to baseline (± 1 MB) and the closed document's memory is reclaimed within 5 s; OS handle and thread counts return to baseline. Runs under the leak checker of the address sanitizer as well.
- **R-T10 Long session** [R-137, R-138]: 8 hours of scripted editing at 1 edit per second on RD-2, with periodic saves, exports and playback, and 20 open documents for the last hour: runtime memory bounded, no growth in threads or handles, no E stall > 100 ms attributable to the runtime. Run before each release (not per change).
- **R-T11 Determinism across platforms, flavours and thread counts** [R-97, R-115 to R-128, RINV-09]: D1 golden outputs (canonical dumps, display-list dumps, performance-event dumps, MIDI and MusicXML exports, native file bytes) of the C2, C3 and C4 corpora generated on Windows and macOS, in Release and Test flavours, with worker counts 1, 2, 4, 8 and 64, must be identical; D2 audio goldens identical across runs and thread counts on each platform, and within the tolerance of R-115 across platforms. Locale and time-zone variation (at least three locales with different decimal separators and two time zones) must not change any D1 output.
- **R-T12 Single-threaded mode** [R-48, R-149 to R-157, R-172]: the complete engine test suite runs in the single-threaded build on both CI platforms (ARCH-R-64), and its D1 outputs are compared with the threaded build's; a test asserts that no thread other than the main thread exists in this build after start-up (except threads of the test harness itself).
- **R-T13 Log privacy canary** [R-101 to R-105, R-114, RINV-07]: a corpus of documents and a test user profile whose titles, composer names, lyrics, text items, layout names, file names, folder names, user account name, device names and clipboard contents contain distinctive canary strings; the full test suite, the fault-injection runs and the containment tests are run with detailed logging on; then every log file, the in-memory ring, crash reports, the diagnostics export and the Report a Bug package (without the optional score) are searched for every canary, in UTF-8, UTF-16 and common escaped forms. Any hit fails the build. *(0.2, review R6 M12)* The canary scenario set (open, edit, save, export, playback with a test plug-in and test devices, an injected contained failure, an injected stall, a recovery) MUST also run on the **Release** and **Release-checked** binaries with detailed logging on, because R-114's developer path exists only in Debug and Test builds; and the Test-flavour run MUST have the developer setting off. The search MUST also cover: the "Copy details" text of R-85 and every error description rendered for the user; messages of standard-library and third-party exceptions that embed paths (e.g. file-system errors) after R-105's redaction; the stall detector's records (R-148); and the canaries in Unicode NFC and NFD forms, JSON `\u` escapes, and their first 8 characters (to catch truncated leaks).
- **R-T14 Log mechanics** [R-99, R-100, R-106 to R-112]: rotation at 5 MB, 10 files, 14 days and 50 MB; JSON Lines validity and detection of a truncated last line; queue-full dropping order; rate limiting; disk-full and folder-removed behaviour; flush within 1 s; RT path drop counting.
- **R-T15 Containment and fatal paths** [R-79, R-81 to R-87, R-90, R-174]: using failure injection (R-90): a contract violation inside a transaction rolls back and leaves the document unchanged (SPEC-001-R-179 equality, including the allocator counter); a failing job delivers `E-INTERNAL`, the circuit breaker stops after 3 failures and resets after a touching change; a corrupt published snapshot (injected) puts the document into protected read-only mode with "Save a copy" still working; an RT contract violation silences audio and is reported by a non-RT context; an allocation failure injected in a job and in a transaction is contained as R-79 says; a fatal condition produces a crash report through the crash path and leaves the journal recoverable (with BENCH-T §3.6). Debug and Test builds stop at the first violation (verified in a subprocess).
- **R-T16 Build checks** [R-09, R-76, R-78, R-88, R-108, R-118, R-121]: CI checks that fail the build when: an engine module creates a thread or changes a priority outside the runtime; a result value is ignored; a public engine function is neither `noexcept` nor documented as reporting allocation failure; an error code or message key is duplicated or missing; a log parameter type is not allowed; fast-math or contraction flags are enabled for engine targets; an engine module calls a platform transcendental function, the C library's `rand`, or an OS random source outside an allowlist (tooling in SPEC-901 `[confirm]`).
- **R-T17 Context and lock discipline** [R-05, R-06, R-12, R-70 to R-74, R-96, R-180, RINV-05, RINV-10]: Debug and Test builds run the full suite with context assertions, lock ranking and hold-time measurement on; dedicated tests provoke each violation and expect the contract failure (including a below-normal thread taking a lock that E takes, R-180; and, on each OS, a measurement that E's wait on its leaf locks stays below 100 µs p99.9 while W threads are preempted by a CPU-bound load at normal priority); a test confirms that no `platform` file call happens on E during a scripted editing session.
- **R-T18 Starvation and fairness** [R-37, R-47, R-138, R-139]: with a continuous stream of Interactive jobs (simulated typing at 20 notes per second), a Bulk export and Background part layout still complete within 3× their unloaded times `[confirm]`; with 20 documents, the active one meets its budgets; resizing the pool on a profile change takes effect at job boundaries without losing or duplicating jobs.
- **R-T19 Resource bounds and memory governor** [R-129 to R-136, RINV-06]: each queue and cache is filled past its bound and behaves as R-129 says; simulated OS memory pressure evicts to 50% and raises the reclaimer; results with caches evicted at random points equal results without eviction (R-123); readers given files exceeding each limit of R-130 fail with an expected error within bounded memory; no recursion exceeds the depth limit with the RD-4 pathological document and with fuzzed inputs.
- **R-T20 IO lanes** [R-63, R-64, R-168]: the journal targets hold while the bulk lane saves RD-1 and exports a PDF; the `SaveIntent`-before-replace order holds under fault injection (with SPEC-010 and SPEC-020 tests `[confirm]`).
- **R-T21 Lifecycle** [R-141 to R-147, R-178]: start-up order (log available before any other component logs); lazy audio start; shutdown under load completes within the deadlines and leaves recoverable journals when a save is artificially blocked past 10 s; OS session-end notifications trigger the flush; closing a document never blocks E. *(0.2, review R6 M3)* A save made to fail (fault injection) during close or quit cancels the close, keeps the document open and dirty and its journal intact; `Close` is never written before a save's outcome is known; a document passed on the command line opens only after the recovery scan's result.
- **R-T22 Stall detector** [R-07, R-148]: an injected 150 ms and a 3 s E stall are recorded with the right command ID; Diagnostics shows the counts; the detector never interrupts E.
- **R-T23 Benchmarks** [R-159 to R-175]: the benchmarks named in R-175, run per change (relative, instruction counts) and nightly (absolute, wall clock), as BENCH-T §3.7 requires.
- **R-T24 Traceability** [all]: every `SPEC-002-R-xx` and `SPEC-002-RINV-xx` is linked to at least one test ID; CI fails if one is missing (ARCH-R-59; BENCH-T §3.1).
- **R-T25 Contexts, dispatcher and threads** *(added in 0.2, review R6 M13)* [R-01 to R-04, R-08, R-10, R-11, R-177]: a test host implements the E dispatcher; `post` keeps FIFO order per posting thread under concurrent posting from W, IO and F; `isE` is true only on E; idle callbacks fire only after the idle interval; a job that writes thread-local state between jobs is detected by running the suite with per-job thread-local scrubbing and comparing outputs (R-08); every runtime thread carries its name and context tag; the OS priority and quality-of-service class of each context are read back through `platform` on both OSes (R-11); every SPEC-010/SPEC-020 interface call of R-177 asserts its context in Debug and Test builds, and a scripted save, Save As, external change and close exercises each one.
- **R-T26 Snapshots, notifications and caches** *(added in 0.2)* [R-19, R-21 to R-24, R-31, R-33]: a handle held for more than the reporting age produces exactly one Info record with the job kind and no content (simulated clock); once-cells computed concurrently by several threads yield equal values and E never waits (R-21); a derived value reused across snapshots only when the change summary proves it unaffected (R-22), checked against recomputation; two-document jobs never compare revisions across documents (R-23); subscribers' time on E is measured and coalescing within one frame tick never drops a region (the union of regions equals the union of the commits' summaries; R-24); pool allocation changes no output (R-31, compared with the default allocator); the history budget accounts retained snapshots, if any, at their unshared size (R-33).
- **R-T27 Large edits, scripts and long transactions** *(added in 0.2)* [R-46, R-49, R-50, R-176, R-181]: a large edit computed off E applies as one step with revision check; an edit made meanwhile in another document is unaffected; a transaction of 100,000 primitives is applied in slices with no E block longer than one slice, the "working…" state is shown and Cancel leaves the document unchanged; undo and redo of that step use the same mechanism; a new document from import is adopted in O(1) and is invisible before adoption; a script runs on W at Background (Interactive while waited for), its limits are checked at least every 1 ms of execution, and a runaway script is stopped with its transaction rolled back; joins whose children are of a lower class complete with one worker under continuous Interactive load (R-181).
- **R-T28 Audio boundary, plug-in hosts, I/O and processes** *(added in 0.2)* [R-60, R-62, R-65 to R-68, R-89, R-140, R-183, R-184]: a plug-in host that misses deadlines yields silence for that plug-in only and a counted drop-out, and RT never waits (simulated host); a hybrid-audio cached region is used only when no change summary since its rendering touches its key, and every touching edit falls back to real time (R-62); file failures from `platform` arrive as result values with portable codes (R-65); F callbacks do no more than R-66 allows (instrumented callbacks in the RT-trap build for time-critical ones); no D1 output changes when the wall clock and monotonic clock are offset or run at different speeds (R-67); process waits time out with `E-TIMEOUT` and the job continues or fails cleanly (R-68); retries use delayed re-submission and never a sleeping thread (R-89, checked by thread-state sampling); an export or checkpoint with insufficient free space fails before writing (R-140); block lifetimes and return-ring credits (R-183) hold under 10,000 random swaps with RT-owned blocks, and the ring never overflows; after an offline render job, the next job on the same worker starts in the default floating-point environment (R-184).
- **R-T29 Errors, flavours, checks and logging registry** *(added in 0.2)* [R-69, R-75, R-77, R-80, R-91 to R-94, R-98, R-113, R-158, R-182]: each code path that holds a lock carries the justification comment (R-69; review checklist and a lint); each failure kind of R-75 is produced by fault injection and handled by its mechanism; error descriptions carry code, severity, message key, typed parameters and context chain, and sensitive parameters are redacted when logged (R-77); a sweep of injected failures shows every error handled, reported or logged, never discarded (R-80); every build flavour of R-91 is built and tested in CI on both OSes with the check levels of R-92; the full validator runs on W for load and save (R-93); the incremental-equals-from-scratch cross-checks of R-94 run at the stated sampling and their deliberate breakage is detected; every counter of R-98 exists in every flavour; the Diagnostics view renders the session log and opens the logs folder (R-113, application test); the single-threaded build is produced in CI and an optional WebAssembly compile job exists only if Q-06 is answered yes (R-158); a contract failure raised deep inside a module reaches the job or transaction boundary as `internal.E-CONTRACT`, and one raised in a destructor or on RT is fatal (R-182).

---

## 10. Open questions

### 10.1 For the owner `[owner]`
- **Q-01** When Jubelle catches an internal problem and undoes the edit (R-82), should it show the message with a "Report a Bug" button every time (proposed), or only the first time in a session, to avoid repeated pop-ups if the same problem recurs?
- **Q-02** Adaptive performance profiles (APP-150): are the proposed worker counts acceptable (Low Resource: a quarter of the processor cores; Balanced: half; High Performance and Automatic: all but one), and should Automatic slow background work when your laptop is on battery (proposed: yes, never slowing editing or sound)?
- **Q-03** Builds you test by hand: should they be "Release-checked" builds (R-91), which run extra internal checks and are a few per cent slower but catch problems earlier (proposed: yes for hands-on and beta builds, no for public releases)?
- **Q-04** Logs: keep at most 14 days and 50 MB of logs on your computer (proposed)? And should "detailed logging" (switched on from Diagnostics when you are chasing a problem) switch itself off at the next start (proposed), or stay on until you switch it off?
- **Q-05** May logs name the plug-ins in use (vendor, product and version, e.g. "Vendor X, Instrument Y 2.1")? This helps diagnose plug-in problems; it is not your music, but it does show which products you own. Proposed: yes. (Audio and MIDI device names are always hidden, because they can contain people's names.)
- **Q-06** Should the automated builds include an informative check that the engine still compiles for WebAssembly (costs CI time; the web version stays research-only)? Proposed: not until a web track is started; the single-threaded mode test (R-T12) already keeps it possible.
- **Q-07** *(added in 0.2, review R6 M3)* If saving fails while you are closing a score or quitting (for example the disk is full), should Jubelle cancel the close, keep the score open with your changes and show the save problem (proposed: yes, R-178)? The alternative, closing anyway, would leave your changes only in the recovery data.

### 10.2 Items to confirm with other specifications `[confirm]`
- **C-01** ~~SPEC-020: the undo history stores primitive operations with inverses, not snapshots (R-33).~~ *Closed in 0.2 (review R6): SPEC-020-R-04 stores inverse data and "MUST NOT store a full copy of the document".*
- **C-02** SPEC-020 and SPEC-010: a separate journal IO lane (R-63); the bulk lane waits up to 2 s for the journal's `SaveIntent` flush (R-64; SPEC-010-R-41 step 8a); the journal queue bound of 64 MB (SPEC-020-R-53); journal and save jobs are not cancelled at document close (R-41, R-144). *0.2: the 2 s wait is stated by SPEC-010-R-41 step 8a and SPEC-020-R-60 step 3 (both still `[confirm]` there); the contexts of every interface call are now R-177, and the close order R-178; SPEC-010 should adopt the wording "posted to the editing context" (R-177) and "a failed save cancels the close" (R-178).*
- **C-03** SPEC-010: ~~the full validator runs on W as part of the save job (R-93)~~ (*closed in 0.2: SPEC-010-R-02 and R-41 step 2*); the reader limits of R-130 (decompressed sizes, element counts, nesting depth).
- **C-04** SPEC-021: determinism of command cores (SPEC-021-R-002) is a D1 output (R-115); the large-edit path mechanics (R-49) match SPEC-021-R-203 and SPEC-020-R-117.
- **C-05** SPEC-032: the layout quantum (ARCH-R-26 proposes 1/1024 staff space) used by R-119.
- **C-06** SPEC-070: OS real-time priority mechanisms and audio workgroups (R-11); whether any bounded spin on RT is ever needed (R-51); the RT CPU target and buffer default (R-167); how sounding notes are handled at a block swap (R-56); the click threshold of R-T08.
- **C-07** SPEC-075: the non-blocking cross-process wake-up primitive (R-60) and the plug-in host's deadlines.
- **C-08** SPEC-073 and SPEC-051: the cross-platform tolerance for audio (proposed: peak difference ≤ −90 dBFS) and which PDF bytes may vary (R-115).
- **C-09** DN-01 (UI toolkit): that its event loop can provide `post`, idle callbacks and a frame tick (R-04), and whether it requires exceptions to be enabled (R-78).
- **C-10** SPEC-901: the tools for the build checks of R-T16 (public-header `noexcept` rule, banned-function lists, unordered-iteration lint).
- **C-11** Measurement: the worker-pool cap of 16 (R-47) and the worker stack size of 2 MB (R-129); the cap of 64 open files per document (R-132).
- **C-12** The shutdown deadline of 10 s (R-145), against the OS's own limits at log-off.
- **C-13** SPEC-12x (crash reporting): at most the last 200 cleaned log records in a crash report (R-106).
- **C-14** The scripting SPEC: instruction-count checks at least every 1 ms (R-46).
- **C-15** A future web SPEC: the render-ahead size (R-154) and how browser storage meets SPEC-010 and SPEC-020's durability promises (R-156).
- **C-16** SPEC-900: the reference machines for §8, and whether the starvation bound "3× unloaded time" (R-T18) is acceptable.
- **C-17** SPEC-060 and SPEC-061: that `perform` is pure (ARCH-R-29) so that playback preparation can be cancelled and re-run freely (R-125).
- **C-18** R-T04 and R-T11 run counts against the CI budget (FB §V).
- **C-19** *(added in 0.2)* SPEC-070: which prepared-block kinds are borrowed and which RT-owned (R-183), and the return-ring credits.
- **C-20** *(added in 0.2)* SPEC-900 and measurement: the slicing threshold of R-176 (initially 10,000 primitives) and the slice length (8 ms).
- **C-21** *(added in 0.2)* `platform`: which locking primitives provide priority inheritance on each OS (R-180).
- **C-22** *(added in 0.2)* SPEC-020: compute `Digest` records (SPEC-020-R-59) in a Background job rather than on the journal I/O thread (review R6 m9). *(0.3: resolved; SPEC-020 v0.4 R-59 adopts it.)*
- **C-23** *(added in 0.3, R16; SPEC-050 C-050-08, review R14 m12)* SPEC-050 and SPEC-091: whether a platform needs a **presentation context** (a thread that owns the graphics device and presents frames) as a new execution context, with its priority and its place in R-05's and R-26's rules; display documents and tiles are R-30 objects.

### 10.3 Uncertainties stated plainly
- The recommended reclamation design (R-17) is a well-studied technique, but its implementation is subtle. The specification therefore fixes the *properties* and the *tests* (R-T01, R-T02, R-T05) and leaves the mechanism replaceable. If measurement shows that per-node atomic reference counting costs too much on commit (SPEC-001-R-191), an epoch-based scheme for interior nodes with hazard slots only for roots is an acceptable alternative under the same tests.
- Whether the standard library's atomic shared pointer is lock-free on the target toolchains is not known to this author; R-T05 settles it by test, not by assumption.
- Bit-identical audio *across* processor architectures (D2 tolerance) is deliberately not promised; it could be achieved later at a speed cost if the owner wanted it.
- The behaviour of a browser's audio context (R-154) is described from the public Web Audio specification only; no web build has been tried.
- *(0.2, review R6)* Whether a given locking primitive gives priority inheritance (R-180) is stated from the reviewer's knowledge of the platforms' public documentation and is to be confirmed by the `platform` layer's own tests (C-21).

### 10.4 Open Minor findings of review R6 *(added in 0.2)*
The following Minor findings of `reviews/SPEC-002-review-R6.md` are not yet applied; the next revision should address them: m3 (threading table, foreign-callback allocation), m5 (depth bound for inline execution, R-39), m6 (the bulk lane's wait for the journal as a dependency, R-64), m7 (non-blocking journal flush requests for SPEC-020-R-52's triggers), m8 (the first journal base at Preparation), m9 (`Digest` records off the journal lane), m10 (stall detection in single-threaded mode), m11 (waiting on once-cells), m12 (handle-age tracking cost), m13 (starvation rule with one worker), m14 (hazard-slot registration on pool resize), m15 (revision check against commits that are not steps), m16 (deterministic provisional-ID remapping), m18 (floating-point formatting and own mathematics functions: dependencies), m19 (build-time tools in the register), m20 (patent note), m22 (worker cap in tests), m23 (module-plus-offset stack samples), m24 (wait-free exchange depends on the processor).

---

## 11. Change log

| Version | Date | Change |
|---|---|---|
| 0.1 | 4 Dec 2026 | First draft (session A-SPEC-002r, restart of the interrupted 1 Dec session). Written against SPEC-001 v0.2, ARCHITECTURE v0.3, BENCHMARKS-AND-TESTING v0.3, ROADMAP v0.3, SPEC-020 v0.3 (Reviewed (agent); the session started against v0.2, and every SPEC-020 requirement cited was re-checked against v0.3), and the Drafts SPEC-010 v0.2 and SPEC-021 v0.2 (dependencies on the Drafts marked `[confirm]`). |
| 0.2 | 4 Dec 2026 | Review R6 (fresh agent, not the author; `reviews/SPEC-002-review-R6.md`): 0 Blocker, 13 Major, 24 Minor. **All Major findings applied:** long transactions applied in slices on E (M1: R-07, R-49 amended; new R-176); contexts of every SPEC-010/SPEC-020 interface call and of save-stamp adoption (M2: new R-177); close and quit as a continuation chain in which a failed save cancels the close (M3: R-144, R-145 amended; new R-178; Q-07); orderings for safe reclamation (M4: R-16 amended; new R-179); no priority inversion through E's locks (M5: R-71 amended; new R-180); joins cannot deadlock or starve (M6: R-44 amended; new R-181); contract failures reach their boundary without exceptions crossing modules (M7: R-78, R-81 amended; new R-182); borrowed and RT-owned prepared blocks, return ring by credits (M8: R-53, R-56, R-58 amended; new R-183); floating-point environment restored after audio (M9: R-59 amended; new R-184); canonical comparison form for D1/D2 (M10: R-115 amended; new R-185); the seeded test executor's contract (M11: R-48 amended; new R-186; R-T04 amended); the log-privacy canary on Release binaries and more exits (M12: R-T13 amended); tests for every requirement (M13: new R-T25 to R-T29; R-T02, R-T05, R-T17, R-T21 amended). **Minor findings applied:** m1 (versions of SPEC-010 and SPEC-021 in the header and §2), m2 (synonyms of E), m4 (cross-references: R-39, R-53, SPEC-123, SPEC-110, benchmark names in R-170 and R-171), m17 ("progress state" is not a nested loop), m21 (supporting inventory items). Other Minor findings open (§10.4). C-01 closed, C-03 partly closed; C-19 to C-22 added. Requirement numbering unchanged; new IDs R-176 to R-186 and R-T25 to R-T29. Status set to Reviewed (agent). |
| 0.3 | 9 Dec 2026 | Combined re-review R16 (fresh agent; OD-904; `reviews/CONSISTENCY-review-R16.md`): follow-ups only. R-185: last-resolved font records (SPEC-031-R-116) added to the closed list of variable fields (SPEC-031 review R15 F-13, X-031-03); R-30: tile-cache entries immutable, read by E through a lock-free or leaf-locked index, GPU releases deferred to the reclaimer or the presenting context (SPEC-050 review R14 m12); new `[confirm]` C-23 (a presentation context, SPEC-050 C-050-08); C-22 marked resolved (SPEC-020 v0.4). Numbering unchanged apart from C-23. Status stays **Reviewed (agent)**. |
| 0.4 | 10 Dec 2026 | Review R24, combined engraving consistency pass (`reviews/CONSISTENCY-review-R24.md`): R-42 reads a result with an unchanged full trace as the result for the newer revision, stamped per (revision, environment epoch) (SPEC-032 C-032-07, review R19 M5). Nothing else changed; status stays **Reviewed (agent)**. |

---

## Appendix A: Traceability to the architecture

| Architecture requirement | Refined by |
|---|---|
| ARCH-R-01, R-02 (no toolkit in the engine) | R-04 (E dispatcher interface), R-09 |
| ARCH-R-08 (immutable snapshots) | §5.2, §5.3 |
| ARCH-R-09 (invariant checker) | §5.9 (R-91 to R-94) |
| ARCH-R-12, R-31 (single writer) | R-02, R-03, R-13 |
| ARCH-R-17 (journal on a background I/O thread) | R-63, R-64 |
| ARCH-R-22 (exports are jobs) | R-36 (Bulk), R-43, R-140 |
| ARCH-R-24 (cache keys) | R-22, R-123 |
| ARCH-R-25 (visible pages first, cancel stale work) | R-36, R-40 to R-43 |
| ARCH-R-26 (determinism) | §5.11 |
| ARCH-R-27 (convergence) | R-124 |
| ARCH-R-29 (pure performance) | R-115, R-125 |
| ARCH-R-30 (block-boundary swaps) | R-56 |
| ARCH-R-32 (publication and deferred reclamation) | R-13 to R-18, R-25 to R-30 |
| ARCH-R-33 (priority pool, cancellation tokens) | §5.4 |
| ARCH-R-34 (RT rules) | §5.5, R-95 |
| ARCH-R-35 (plug-in hosts never waited for) | R-60, R-68 |
| ARCH-R-36, R-37 (notifications) | R-24 |
| ARCH-R-38 to R-40 (errors) | §5.8; R-182 (how contained failures cross modules without exceptions, ARCH-R-39) |
| ARCH-R-41 (script limits) | R-46 |
| ARCH-R-42 (log privacy) | §5.10.2 |
| ARCH-R-44 (budgets gated) | R-175 |
| ARCH-R-58 (large transactions) | R-49, R-50, R-176 (item 4: applying without freezing) |
| ARCH-R-64 (single-threaded mode) | §5.14 |
| ARCHITECTURE §8.4 (logging) | §5.10 |
| ARCHITECTURE §8.7 (memory) | §5.12 |
