# SPEC-901: Test strategy, test corpus and golden formats

| Field | Value |
|---|---|
| ID | SPEC-901 |
| Title | Test strategy, test corpus and golden formats: test layers, the test register and traceability, harnesses and test doubles, golden-file formats and comparison tolerances, golden review and update, fault injection, fuzzing, coverage, flaky tests, UI, installer and platform-parity testing, the owner's hands-on checklists and judgement sessions, CI tiers and gates, and the rule that nothing is called "passed" unless it was run |
| Status | **Reviewed (agent)** (not yet approved by the owner) |
| Version | 0.5 |
| Date | 4 Dec 2026 (0.1); 5 Dec 2026 (0.2, after review R7; 0.3, consistency revision A-XREF-1); 9 Dec 2026 (0.4, combined re-review R16); 10 Dec 2026 (0.5, combined engraving consistency pass R24) |
| Authoring session | `sessions/2026-12-01-A-SPEC-901-test-strategy.prompt.md` (prompt of 1 Dec, first used on 4 Dec with the coordinator's launch note), fresh specification agent, environment ENV-A |
| Reviewers | R7 (`sessions/2026-12-04-R7-review-SPEC-901.prompt.md`), fresh agent; review in `reviews/SPEC-901-review-R7.md`. 1 Blocker and 11 Major findings, all applied in 0.2; Minor findings m1–m6, m8, m13, m15, m17 applied; the others open (§11.3) |
| Depends on | `architecture/ARCHITECTURE.md` v0.3 and `architecture/BENCHMARKS-AND-TESTING.md` v0.3 (Reviewed (agent)); `ROADMAP.md` v0.3 (Reviewed (agent)); SPEC-001 v0.2, SPEC-010 v0.3, SPEC-020 v0.3, SPEC-021 v0.3 (Reviewed (agent)); SPEC-002 v0.2 (Reviewed (agent), after review R6; *0.2: v0.1 of this spec was written against SPEC-002 v0.1 Draft*; `[confirm]` is kept only where SPEC-002 itself keeps one); SPEC-900 v0.1 (**Draft**, under review R8: every dependency on it is `[confirm]`); SPEC-906 (provenance and similarity scan; not yet written: `[confirm]`) |
| Refines | `architecture/BENCHMARKS-AND-TESTING.md` (BENCH-T) §2, §3, §4 and §5. BENCH-T §1 (benchmark plan) and §3.7 (performance gates) are refined by SPEC-900; this specification only says how performance tests are *reported* (§5.14). Appendix B lists, item by item, what is kept, refined or changed. |
| Inventory items covered | **Primary (test obligations and rules):** FIL-018 (representative corpus and regression suite), FIL-052 (MusicXML round-trip tests, test side), FIL-048 (Noteflight exports, test side), APP-138 (no command disappears), APP-155 (proofread tests: one score per check, a clean score with zero findings), APP-148 (performance test scores, shared with SPEC-900), APP-124 and APP-125 (Big Band template judged on real music and measured), APP-040 and FIL-040 (checked at 100 %, 150 % and 200 % scaling, test side), ENG-101 (owner's visual review of printed parts), ENG-102 (font compatibility test), ENG-112 (engraving regression tests against reference images per font and per template), PLY-093 (glissando checks with whole, dotted, tied and tuplet notes, test side), PLY-110 (WAV-against-MP4 comparison), PLY-119 (no plug-in format called compatible until built and tested), PLY-128 (swing at 80–240 bpm then A/B listening), PLY-138 (the owner's listening test), ARR-073 (Big Band Harmony test material), CND-059 to CND-065 (condensing test obligations), COM-039 (no release before verification and the owner's approval, test side), COM-043 (hands-on checklist; status audit; verification in separate steps), COM-045 (honesty rules: tests never weakened), COM-015 (the "tests" part of provenance records). **Regression guards:** BUG-001 (swing), BUG-002 (squished symbols), BUG-003 and BUG-007 (templates), BUG-004 (Report a Bug), BUG-018 (no "Made with…" screen), BUG-020 (clipped export settings), BUG-024 to BUG-028 (export limiter, dither, clipping, repeatability, limiter latency). **Test side of:** FIL-044 to FIL-047, APP-064 (coexistence, verified with negative controls), COM-024 (uninstaller keeps user data), APP-033 and APP-110 (benchmarks and baselines; the protocol is SPEC-900). |
| Companion documents | `architecture/BENCHMARKS-AND-TESTING.md`; SPEC-900 (performance budgets and benchmark protocol); SPEC-906 (provenance records and similarity scan); SPEC-905 (platform parity checklist, M21) |

---

## 0. Summary for the owner (plain language)

This document says **how we prove that Jubelle Next works**, and how we report it to you honestly.

The main choices, and why:
1. **Nothing is called "passed" unless it was actually run.** Every test result is recorded with the exact build, the computer (Windows or Mac) and the date. If a test was not run, the report says "not run", never "should work". You will always see the counts: how many tests ran, passed, failed and were skipped, on each platform.
2. **Progress is reported in your four steps:** code written → our automatic tests → builds → your hands-on test. A feature is **done only when you confirm it**. An agent can never tick a box on your checklist, and a "Fail" from you can only be closed by you.
3. **Many kinds of automatic tests,** each catching a different kind of problem: small checks of each part; thousands of random edits checked against the rules of the score (and against Undo); "golden" comparisons that show exactly what moved on a page ("the stem of this note moved a quarter of a space"); picture comparisons of whole pages; sound comparisons; crash tests that kill the program in the middle of saving thousands of times; and "fuzzing", which feeds the file readers millions of damaged files to make sure a bad file can never crash Jubelle.
4. **The test music is clean.** It comes from: music we write ourselves for the tests; music our generator creates (for example a 40-staff, 300-bar orchestral score); and public-domain music that we type in ourselves from old editions. **Nothing from MuseScore or any other notation program's files, demos or test sets is ever used.** **Your own scores stay on your computer**, are never put in any repository or sent anywhere, and are used only with your permission, for the uses you name. The same applies to anything made from them (a page picture, a short excerpt that shows a problem): it stays on your computer unless you say otherwise, and if we need a test case for a problem found in your score, we write a new one from a description of the problem, without copying your music.
5. **Your checklists keep your format:** where to find the feature, what to do, what you should see, what would mean something is wrong, a Pass/Fail box and space for notes. The most important work comes first (create, save, reopen), and a test that depends on an earlier one says so. No developer commands, ever.
6. **Your ears and eyes decide** for swing, sound, Big Band Harmony and engraving. Automatic measurements help us find problems before you see them, but they never overrule your verdict.
7. **Tests are never weakened to make a change pass.** If an expected result has to change (for example because the engraving got better), the change is shown as before-and-after pictures, explained in writing, reviewed, and shown to you if it affects your music.

What we need from you is in §11.1: mainly the testing budget (a test computer, paid build minutes or other items that cost money, Q-901-01 and Q-901-12), whether your scores may be used in automatic tests on your own machine and who runs those checks (Q-901-02, Q-901-11), and how you would like listening tests run.

---

## Outline
1. Scope and non-goals
2. Inputs used
3. Design principles (the reasoning)
4. Concepts and definitions
5. Normative requirements
   - 5.1 Truthful results: nothing is "passed" unless it was run
   - 5.2 The test layers
   - 5.3 The test register and traceability
   - 5.4 Harnesses, scenario scripts and test doubles
   - 5.5 Unit, contract and invariant tests
   - 5.6 Property-based, metamorphic and oracle tests
   - 5.7 Concurrency and determinism tests
   - 5.8 Round-trip and compatibility tests
   - 5.9 Golden tests: kinds, storage, review and update
   - 5.10 Golden formats
   - 5.11 Comparison methods and tolerances
   - 5.12 Fault injection and power loss
   - 5.13 Fuzzing of file readers and parsers
   - 5.14 Performance and resource tests (reporting side)
   - 5.15 UI automation
   - 5.16 Installer, updater, licensing and coexistence tests
   - 5.17 Platform parity
   - 5.18 The owner's hands-on checklists and judgement sessions
   - 5.19 The test corpus
   - 5.20 Coverage expectations
   - 5.21 Flaky tests and quarantine
   - 5.22 CI tiers, gates and budget
   - 5.23 Build checks and static tooling
   - 5.24 Test-tool dependencies
   - 5.25 Owner privacy in practice, costs and claims (added in 0.2, review R7)
6. Invariants of the test system
7. Operations and behaviours (workflows, including errors)
8. Performance and quality targets
9. Test obligations (tests of the test system)
10. Interfaces with other specifications
11. Open questions
12. Change log
- Appendix A: the collected test obligations (one plan)
- Appendix B: reconciliation with BENCHMARKS-AND-TESTING.md
- Appendix C: conflicts and tensions found (for the coordinator and the owner)

---
## 1. Scope and non-goals

### 1.1 Scope
This specification defines, for the whole product (engine, application, commercial infrastructure):
- the **rules for reporting** test results truthfully (§5.1);
- the **test layers**, what each one proves, and where it runs (§5.2, §5.22);
- the **test register**: how every requirement of every specification is linked to tests and to results (§5.3);
- the shared **harnesses and test doubles** (command-line driver, scenario scripts, deterministic executor, file-system fault and power-loss shims, fake devices, misbehaving test plug-ins) (§5.4);
- the methods for each layer: unit and invariant tests, property-based and metamorphic tests, concurrency and determinism tests, round trips, goldens, fault injection, fuzzing, UI automation, installer tests, platform parity (§5.5 to §5.17);
- the **golden formats** (canonical model dump, command cases, display-list dump, layout-decision dump, raster images, performance-event dump, interchange outputs, audio, video and PDF check records, analysis dumps, import reports, message catalogue) and their **comparison tolerances** (§5.10, §5.11);
- the **golden review and update** procedure (§5.9);
- the **owner's hands-on checklists** in the owner's required format, and the owner's listening and visual-review sessions (§5.18);
- the **clean-room-safe test corpus**: tiers, manifest, admissible and forbidden sources, licence evidence, and the privacy of the owner's scores (§5.19);
- **coverage** expectations, the **flaky-test** policy, the **CI tiers** and the budget rules (§5.20 to §5.22);
- the **build checks** that SPEC-002 asks this specification to supply tooling for (SPEC-002 C-10) (§5.23);
- the candidate **test tools** to be registered in `DEPENDENCIES.md` (§5.24);
- one **collected plan** of the test obligations already written in ARCH-001, BENCH-T, ROADMAP and SPEC-001, -002, -010, -020, -021, without contradicting them (Appendix A), and the conflicts found (Appendix C).

### 1.2 Non-goals (and where they go)
| Not here | Where |
|---|---|
| Performance budgets, reference machines, the benchmark catalogue and the regression thresholds of performance gates | SPEC-900 (this spec only defines how a performance test result is recorded and reported, §5.14) |
| Provenance records and the similarity scan themselves | SPEC-906 (this spec only places them in the gates, §5.22, §5.23) |
| The detailed platform parity checklist for certification | SPEC-905 (M21); §5.17 sets the rules it must follow |
| The behaviour that each test checks | the owning specification (SPEC-001, -002, -010, -020, -021, and later ones). Tests here never redefine a requirement |
| The exact swing tolerances, audio cross-platform tolerance, video sync tolerance, layout quantum, MusicXML subset | SPEC-061, SPEC-073, SPEC-053, SPEC-032, SPEC-012; this spec gives provisional values marked `[confirm]` where a golden format needs a number now |
| Test plans of the legacy (current) Jubelle | out of scope (legacy remediation is separate, BR §6) |

---

## 2. Inputs used
**The owner's requirements (verbatim, `inputs/user/`):**
- *Jubelle Next: Begin the Independent Development Process* (1 Dec 2026), BR §1 (Windows and macOS support), §3 ("Compatibility testing with real-world scores"), §7 ("independently testable milestones"), §8 ("Maintain a regression test suite and a representative score corpus"; "Do not claim performance improvements using comparisons that are not equivalent"), §9 (provenance records include tests), §10 and §12 (no money spent without approval).
- *Owner messages (verbatim)*, 1 Dec 2026, 17:31–18:18 (the reported bugs; "Make a copy of it so you do not ruin my I just might score"; "Do not compromise the clean-room separation to save time").
- *Requirements (authoritative)*, 14 Nov 2026: Performance ("saving never corrupts the last valid version"), Timeline (markers survive inserted and deleted bars), Linked passages (the trumpet example), §10 ("Test both platforms throughout development").

**Screened inputs (`inputs/screened/`):**
- `feature-brief.md`: §U (standing rules: plain language; verification in separate steps; "Do not mark features complete merely because code has been written"; never weaken tests; "Do not invent my decisions"), §V (budget awareness; the non-technical checklist with each feature-complete build; status audit of every requirement), §AI (the kind of test the owner expects), §AL (the owner's hands-on checklist format; critical work first; dependencies marked; the testing register), §J and §AE (export quality findings and the RC1 video and installer check targets), §M and §R (performance plan; "No format will be called compatible until it is built and tested"), §W (proofreading tests; magnetic layout "laying out twice changes nothing"), §X (Big Band template judged on real music; font compatibility test), §Y and §AB (swing testing at 80–240 bpm, then the owner's A/B listening), §AC (the owner's listening test), §AD (exported files must have the chosen settings, checked automatically).
- `condensing-requirements.md`: "Test obligations" 1–7.
- `big-band-harmony-requirements.md` §1 (testing material; "The owner's listening decides musical quality").

**Project documents (this repository):** `CLEANROOM.md`; `architecture/ARCHITECTURE.md` v0.3 (P4 determinism, P5 testability, ARCH-R-01 to ARCH-R-03, ARCH-R-13, ARCH-R-16 to ARCH-R-29, ARCH-R-34, ARCH-R-44, ARCH-R-57 to ARCH-R-64, §12.2 build and CI, §15); `architecture/BENCHMARKS-AND-TESTING.md` v0.3 (BT-R-01 to BT-R-07, §2 to §6); `ROADMAP.md` v0.3 (milestone exit criteria and owner checks, §3 catalogue, §8 contradictions); `DECISIONS.md` (D-009 numbering; DN-16, DN-28); `DEPENDENCIES.md` (D-03, policy items 1–5); `LEGAL_RISKS.md` (LR-01, LR-03, LR-06, LR-16); `FEATURE_INVENTORY.md` Draft 1; `BACKLOG_CURRENT_JUBELLE.md`; SPEC-001 v0.2 (§7 invariants, R-168 to R-186, R-189 reference documents, R-199 to R-218 test obligations, R-208 canonical equality and dump); SPEC-002 v0.2, Reviewed (agent) (R-48, R-91 build flavours, R-94 to R-97, R-115 to R-128 determinism classes D1–D3, R-185 canonical comparison form, R-186 seeded test executor, R-T01 to R-T29, C-10, C-18); SPEC-900 v0.1 Draft (R-05 machine register, R-17, R-18 alias rule, R-77, R-81, X-04); SPEC-010 v0.3 (§8 targets, §9 T-01 to T-58, R-23, R-24); SPEC-020 v0.3 (§10 targets, §11 R-100 to R-135); SPEC-021 v0.3 (§22, §23 R-220 to R-230, INV-01 to INV-12).

**Public literature and standards (cited by title; no text copied):**
- K. Claessen and J. Hughes, "QuickCheck: a lightweight tool for random testing of Haskell programs", ICFP 2000 (property-based testing with shrinking).
- T. Y. Chen, S. C. Cheung and S. M. Yiu, "Metamorphic testing: a new approach for generating next test cases", Technical Report HKUST-CS98-01, 1998; and Chen et al., "Metamorphic Testing: A Review of Challenges and Opportunities", ACM Computing Surveys 51(1), 2018.
- T. S. Pillai et al., "All File Systems Are Not Created Equal: On the Complexity of Crafting Crash-Consistent Applications", OSDI 2014 (recording file-system operations and replaying prefixes and permitted reorderings).
- M. Zalewski's description of coverage-guided fuzzing (american fuzzy lop technical whitepaper) and the LLVM libFuzzer documentation (public), for the fuzzing method; K. Serebryany et al., "AddressSanitizer: A Fast Address Sanity Checker", USENIX ATC 2012.
- Z. Wang, A. C. Bovik, H. R. Sheikh and E. P. Simoncelli, "Image quality assessment: from error visibility to structural similarity", IEEE Transactions on Image Processing 13(4), 2004 (SSIM).
- R. C. Gonzalez and R. E. Woods, *Digital Image Processing* (morphological erosion and connected components), any recent edition.
- Recommendation ITU-R BS.1770-4/-5, *Algorithms to measure audio programme loudness and true-peak audio level* (loudness in LUFS, true peak by oversampling).
- J. P. Bello et al., "A Tutorial on Onset Detection in Music Signals", IEEE Transactions on Speech and Audio Processing 13(5), 2005.
- M. Fowler, "Eradicating Non-Determinism in Tests" (2011, public article), for the quarantine approach to flaky tests; and J. Micco, "Flaky Tests at Google and How We Mitigate Them" (Google Testing Blog, 2016), for flake statistics and retry policy.
- R. A. DeMillo, R. J. Lipton and F. G. Sayward, "Hints on Test Data Selection: Help for the Practicing Programmer", IEEE Computer 11(4), 1978 (mutation testing).
- U.S. Copyright Office Circular 15A and the general rules on duration of copyright (public guidance), for the public-domain test of corpus items, restated as a conservative rule and marked `[confirm]` for legal review.
- WCAG 2.2 (W3C Recommendation), contrast-ratio definition, for theme checks (SPEC-902 owns the accessibility level).

Black-box knowledge of other programs is not used in this specification, except that the current Jubelle may be driven through the command-line export options documented in its base program's published user handbook for comparison runs (BENCH-T §1.1; LR-16), and the existence of public, vendor-neutral facts such as "the MusicXML specification contains example files".

---

## 3. Design principles (the reasoning)

**P1. A claim is only as good as its evidence.** The owner's standing rules say "Do not mark features complete merely because code has been written" and require reporting in separate steps (FB §U). An AI-built product has a particular risk: an agent can write fluent text about tests that never ran. So the strategy makes the *result record* (what ran, where, on which build, with what outcome) the only basis for any claim, and makes "not run" a first-class, visible status (§5.1).

**P2. Determinism makes exact tests possible.** ARCH P4 and SPEC-002's determinism classes (D1 identical everywhere; D2 identical on one platform; D3 not required) mean most outputs can be compared **exactly**, not "approximately". Exact comparison finds every change and needs no tuning; tolerances are used only where the specification itself allows variation (D2 across platforms, D3, lossy codecs). This is why the primary goldens are canonical **text** dumps and the picture and sound comparisons are secondary (§5.9 to §5.11).

**P3. Test the contract at the cheapest layer that can see the fault.** A fault in rational arithmetic is found by a unit test in microseconds; the same fault found by a page-image comparison costs seconds and is hard to diagnose. So each requirement is tested at the lowest layer that can observe it, and higher layers (goldens, UI, owner checks) confirm integration rather than re-test logic (§5.2).

**P4. Random testing with exact oracles finds what hand-written cases miss.** Editing, undo, recovery and layout have enormous input spaces. Property-based tests (Claessen and Hughes) with independent oracles (a slow "obviously correct" history, a from-scratch layout, the full validator) and shrinking to a small reproducible case are the main defence; every failing case found is kept forever as a regression case (§5.6, corpus tier C7).

**P5. Goldens record decisions, and someone must check them.** A golden produced by running the code only proves that output did not change (a *characterisation* golden). It is not evidence that the output is *right*. So every golden carries its kind (characterisation, verified by rule, owner-reviewed), and correctness claims cite only verified or owner-reviewed goldens (§5.9).

**P6. Never lose work is tested by breaking things on purpose.** Saving and recovery are only trustworthy if they were attacked: killing the process at every step, cutting power at random, filling the disk, damaging files bit by bit, and replaying recorded file-system operations in every order the OS is allowed to use (Pillai et al.). These are the same attacks for SPEC-010 and SPEC-020, so they share one harness (§5.12).

**P7. Clean test data is part of the clean room.** Test files from another notation program's distribution would bring that program's encoding choices, layouts and possibly its copyrighted content into our goldens. So the corpus has a closed list of admissible sources and evidence for each file (§5.19).

**P8. The owner's private music stays private.** The owner's scores are the most realistic test material and the most sensitive. They never enter a repository, CI, an online service or a log, and are used only for uses the owner permits (§5.19.4).

**P9. The owner is the final judge, and the owner's time is precious.** The owner is a composer and arranger, not a programmer. Checklists are short, in plain language, in the owner's own format, with critical work first; automatic tests catch everything a machine can catch, so that the owner's time is spent on what only a musician can judge (§5.18).

**P10. Lean CI, heavy local.** The owner limits CI spending (FB §V). Fast exact tests run on every change; heavy suites (images, audio, fuzzing, fault injection, long soaks) run nightly on a self-hosted or local machine, and in full at milestone and release gates (§5.22).

---

## 4. Concepts and definitions
| Term | Meaning |
|---|---|
| **Test** | an executable check with a stable **test ID**, registered in the test register (§5.3), that produces a result record. A test may run many **cases** (e.g. a property test runs 10,000 random cases). |
| **Requirement ID** | any numbered requirement, invariant or test obligation of an adopted document: `SPEC-NNN-R-xx`, `SPEC-NNN-INV-xx`, `SPEC-NNN-RINV-xx`, `SPEC-010-T-xx`, `SPEC-010-P-xx`, `ARCH-R-xx`, `BT-R-xx`, and inventory IDs (`NOT-…`, `FIL-…`, `BUG-…`) for owner checks. |
| **Layer** | one of the kinds of testing of §5.2 (L1 to L18). |
| **Tier (gate)** | where and when tests run and what must pass: PR, NIGHTLY, MILESTONE, RELEASE, LOCAL, OWNER (§5.22). |
| **Run** | one execution of one or more tests on one build (commit, flavour, platform). |
| **Result record** | the stored outcome of one test in one run (§5.1, SPEC-901-R-03). |
| **Status** | `passed`, `failed`, `error`, `skipped`, `not run`, `blocked`, `quarantined-passed`, `quarantined-failed` (SPEC-901-R-01). |
| **Evidence** | the result record plus its log and artefacts (dumps, diffs, images), retrievable by run ID. |
| **Golden** | a stored expected output (§5.9, §5.10). Its **kind** is `characterisation`, `verified` or `owner-reviewed`. |
| **Bless** | the explicit, reviewed act of accepting new golden outputs (§5.9.3). |
| **Oracle** | an independent way of computing the expected result (a reference implementation, a from-scratch recomputation, a rule checker). |
| **Determinism class** | D1, D2, D3 as defined in SPEC-002-R-115, judged on each output's canonical comparison form (SPEC-002-R-185; SPEC-901-R-158). |
| **Corpus item** | one test document or file, with a manifest entry (§5.19). Tiers C1 to C7. |
| **Reference documents** | RD-1 to RD-4 (SPEC-001-R-189) and the BENCH-T generated documents (ORCH-40×300, BB-18×200, …). Each generated document has one canonical ID fixed by SPEC-900; other names are aliases in its manifest entry (*0.2, review R7 F-08*; R-119; Appendix C, X-01). |
| **Flaky test** | a test that has produced both `passed` and `failed` on the same build and inputs (§5.21). |
| **Environment-sensitive test** | a test whose outcome may depend on the machine's state (UI automation, real audio devices, installers in VMs, wall-clock timing). Only these may be retried (§5.21). |
| **Owner check** | a hands-on checklist item, a listening session or a visual review performed by the owner (§5.18). |
| **Scenario script** | the plain-text format for a sequence of commands with checkpoints (§5.4.2). |
| **C1-derived material** | anything produced from a C1 file: minimised cases, reproductions, dumps, goldens, images, diff reports, logs or messages with musical locations, excerpts (*0.2*; R-154). It is treated as C1. |
| **Musical location** | a position given as flow, bar number (as displayed), beat, staff (by instrument name) and voice; used in every failure message and diff report. |

---
## 5. Normative requirements

### 5.1 Truthful results: nothing is "passed" unless it was run
*Covers COM-043, COM-045, COM-039 (test side); FB §U, §V, §AL; BT-R-07; PLY-119 ("No format will be called compatible until it is built and tested").*

**SPEC-901-R-01 Status vocabulary.** Every result record MUST carry exactly one status:

| Status | Meaning | Counts as passed? |
|---|---|---|
| `passed` | the test ran to completion on this build and every assertion held | yes |
| `failed` | the test ran and an assertion did not hold | no |
| `error` | the test could not complete (harness crash, missing fixture, timeout, infrastructure failure) | no |
| `skipped` | the test was deliberately not run, with a recorded reason (e.g. "needs a VST3 test plug-in not available on this runner") | no |
| `not run` | the test exists in the register but no run of it is recorded for this build | no |
| `blocked` | the test cannot run because something it depends on failed (e.g. the build failed) | no |
| `quarantined-passed` / `quarantined-failed` | a quarantined test (§5.21) ran; reported separately | no |

**SPEC-901-R-02 The rule.** No test, suite, requirement, feature, file format, plug-in format, milestone or release MAY be described as "passed", "verified", "tested", "working", "compatible", "fixed", "done" or "complete" (or any equivalent wording in any language, by any agent or tool) unless result records show that **every test mapped to that claim ran on the build the claim is about, on each platform the claim names, with status `passed`**. Anything else MUST be stated as what it is: "not run", "failed", "skipped because …", "built but not tested", "tested on Windows only", "awaiting your hands-on test". In particular:
1. "It compiles", "the code is written", "it should work", "it passed last week" and "it passed on Linux" are **not** passes for a Windows or macOS claim;
2. a result on another commit does not count, except as SPEC-901-R-05 allows;
3. a test that was not built for a platform is `not run` on that platform;
4. a requirement whose only tests are skipped, quarantined or `not run` is **not verified**;
5. a feature is **done** only when the owner has confirmed it in a hands-on check (FB §U); until then its best status is "built, tested, awaiting owner" (ROADMAP §1 item 2).

**SPEC-901-R-03 Result record.** Every result record MUST contain: test ID; the requirement IDs it covers (from the register); the commit (full hash) and whether the working tree was clean; build flavour (SPEC-002-R-91); platform (OS name and build, processor architecture, machine identifier (the machine-register ID of SPEC-900-R-05 where the run is on a registered machine; *0.3, review R7 m14, agreed with SPEC-900-R-87*); "Linux" is a platform of its own); toolchain versions; corpus version and golden-set version (§5.9.2); random seeds; start time (UTC) and duration; status; number of cases executed (for property, fuzz and fault-injection tests: the actual count, not the configured one); the runner (CI job ID or local machine name and session); and a pointer to the log and artefacts. Records are append-only.

**SPEC-901-R-04 Aggregation.** A suite, a requirement or a milestone is reported with **counts per platform**: run, passed, failed, error, skipped, not run, blocked, quarantined. A summary MUST NOT say "all green" or "all tests pass" when any count other than `passed` is non-zero; it MUST list the non-passing items by name. Property, fuzz and fault-injection totals are reported as cases executed against cases required.

**SPEC-901-R-05 Reuse of earlier results.** A result from an earlier commit MAY count for a later commit only when the test's complete input hash is unchanged: the hash of the test binary (or script), every linked module, every fixture, corpus item and golden it reads, and the platform image. The record of the later run then says "reused from run …". Milestone and release gates (§5.22) MUST NOT reuse results.

**SPEC-901-R-06 Reporting steps.** Progress reports to the owner and in `PROGRESS.md` MUST give the four steps separately (FB §U; COM-043): (1) code written (commits); (2) local tests (result records of LOCAL runs, naming the machine); (3) builds and automatic tests on Windows and macOS (CI or NIGHTLY records); (4) the owner's hands-on test (the owner's checklist results). A later step is never reported as reached because an earlier one was.

**SPEC-901-R-07 Owner results belong to the owner.** Only the owner records Pass or Fail on an owner checklist. Agents and tools MUST NOT fill in, pre-tick, infer or "correct" the owner's Pass/Fail boxes, and MUST NOT close an item the owner marked Fail; it is reopened and can be closed only by a later Pass from the owner (BENCH-T §5). Unclear answers ("seems OK?") are recorded verbatim and clarified with the owner, never interpreted as a pass.

**SPEC-901-R-08 No hidden failures.** Tests MUST NOT catch and discard their own assertion failures; a test MUST NOT be disabled, deleted, excluded from a gate, or have its inputs reduced (fewer cases, fewer corpus items, shorter fuzzing, wider tolerances, fewer platforms) except through a recorded entry in the register stating the reason, the requirement coverage that remains, and the reviewer (§7.1). Deleting the last test of a requirement is forbidden while the requirement is in force.

**SPEC-901-R-09 Never weaken tests** (BT-R-07, refined). "Weakening" means any of: loosening a tolerance; lowering a case count, run time or trial count; removing an assertion; replacing an exact comparison with an approximate one; changing an expected value or golden without a root-cause explanation; moving a failing test to quarantine to obtain a green gate; or excluding a corpus item that fails. Each needs: (a) a written reason in the change; (b) for goldens, the bless procedure (§5.9.3); (c) for a tolerance, count or threshold that a specification fixes, a change to that specification (reviewed as specifications are) or a recorded owner decision; (d) for anything that changes owner-visible behaviour, notice to the owner at the next hands-on check. A budget (performance) is changed only by a recorded decision (ARCH-R-44).

**SPEC-901-R-10 Honest compatibility.** A file format, plug-in format, operating-system version or device class MUST NOT be called supported or compatible in any product text, release note or report until the tests that define that support (named in its specification) have passed on that build and platform (FB §R; PLY-119).

### 5.2 The test layers
*Covers FIL-018, ENG-112, COM-043; BENCH-T §3; ARCH §15.*

**SPEC-901-R-11** Every test MUST belong to exactly one layer of the table below, recorded in the register. The layer fixes the technique, the typical tier and the determinism class it relies on.

| Layer | What it proves | Technique | Typical tiers | Det. class |
|---|---|---|---|---|
| **L1 Unit** | each public contract of each module (value types, functions, error codes) | example-based tests with a unit framework (D-03) | PR | D1 |
| **L2 Contract and invariant** | every model and editing invariant is enforced; every invariant has a negative test; build-flavour checks fire | full and incremental validator; negative transactions; injected contract violations | PR | D1 |
| **L3 Property, metamorphic and oracle** | invariants, undo exactness, round trips, incremental = from scratch, determinism hold over random inputs | random generators with shrinking; metamorphic relations; reference oracles | PR (CI counts), NIGHTLY (nightly counts) | D1 |
| **L4 Concurrency and determinism** | snapshots, reclamation, scheduling, cancellation, cross-platform and thread-count determinism | deterministic test executor with seed exploration; sanitizers; D1 cross-platform comparison | PR (small), NIGHTLY | D1 |
| **L5 Round trip and compatibility** | native, MusicXML and MIDI round trips; older and newer format versions; older journals | save/load/compare; synthetic newer files; C5 history | PR, NIGHTLY | D1 |
| **L6 Model and command goldens** | each command's exact result; each analysis result; import reports | G1, G2, G10, G11 text goldens | PR | D1 |
| **L7 Rendering goldens** | layout decisions, display lists, page pictures, PDF output, glyph metrics | G3, G3a, G4, G9 | PR (text), NIGHTLY (images, PDF) | D1 text; D2 images |
| **L8 Playback, audio and video goldens** | performance events, MIDI bytes, offline audio, stems, video sync | G5, G6, G7, G8 | PR (events, MIDI), NIGHTLY (audio, video) | D1 events; D2 audio |
| **L9 Fault injection and power loss** | saving, backups, journal and recovery never lose saved work; bounded loss of unsaved work | kill points, fault shims, power-loss replay, real power cuts | NIGHTLY (subset), MILESTONE, RELEASE | D1 |
| **L10 Fuzzing** | no input file or text can crash, hang or exhaust memory; parse-serialise round trips hold | coverage-guided fuzzing under sanitizers; corpus replay | PR (replay), NIGHTLY, MILESTONE, RELEASE | — |
| **L11 Performance and resources** | budgets, regressions, memory, leaks | SPEC-900 benchmarks | PR (relative), NIGHTLY, MILESTONE | D3 |
| **L12 Real-time safety and soak** | no allocation, lock or I/O on the audio thread; no drop-outs; long sessions | RT-trap build; soak runs | NIGHTLY, RELEASE | D3 |
| **L13 UI automation** | commands reachable, dialogs readable at every scaling, end-to-end flows, accessibility tree | command-layer tests; OS accessibility-API driving; screenshot checks | PR (command layer), NIGHTLY | D1 command layer; D3 UI |
| **L14 Installer, updater, licensing, coexistence** | clean install, upgrade, rollback, uninstall, coexistence, tamper resistance, licence states | VM snapshots with before/after file-system and registry diffs | MILESTONE, RELEASE | D3 |
| **L15 Platform parity** | every test runs on both platforms; D1 outputs equal | parity report; cross-platform comparison | NIGHTLY, MILESTONE | D1 |
| **L16 Owner hands-on checklist** | the feature works for the owner, in the owner's workflow | checklist in the owner's format | OWNER | — |
| **L17 Owner judgement sessions** | musical quality: swing, sound, harmonisation, engraving | listening sessions and visual reviews | OWNER | — |
| **L18 Build, provenance and static checks** | layering, banned functions, flags, provenance records, register completeness, privacy of the owner's files | static analysis and scripts | PR, MILESTONE | — |

**SPEC-901-R-12 Lowest observing layer.** Each requirement MUST be verified at the lowest layer that can observe a violation of it (P3). Higher layers MAY test it again as integration, but a requirement MUST NOT be verified *only* by an owner check (L16, L17) when a machine test could observe it; owner checks verify what only the owner can judge, and confirm the whole.

### 5.3 The test register and traceability
*Covers COM-015 (tests part), COM-043 (status audit), FB §V; SPEC-001-R-207, SPEC-002 R-T24, SPEC-010 T-30, SPEC-020-R-114, SPEC-021-R-230, ARCH-R-59.*

**SPEC-901-R-13 The register.** The implementation repository MUST keep one machine-readable **test register** (text files, reviewed like code) with one entry per test: test ID; title; layer; owning module; the requirement IDs it covers; the spec obligation it implements, where a specification names one (e.g. `SPEC-010-T-12`, `SPEC-020-R-104`, `SPEC-002-R-T11`); tiers in which it runs; platforms; corpus items and goldens it uses; determinism class; status flags (active, quarantined with issue and deadline, retired with reason); and, for environment-sensitive tests, that flag.

**SPEC-901-R-14 Test IDs.** Test IDs MUST be stable and never reused (like specification numbers, SPEC-000 §1). Proposed form: `T-<module>-<nnnn>` (e.g. `T-persist-0012`), with the spec obligation as an alias. Renaming keeps the old ID as an alias.

**SPEC-901-R-15 Completeness check.** A PR-tier check MUST fail when: (a) a requirement ID of a specification in status `Reviewed (agent)` or `Approved (owner)` whose module exists in the implementation has no active test mapped to it; (b) a test cites a requirement ID that does not exist in the copy of the specification recorded in `jubelle-next/PROVENANCE.md`; (c) a spec obligation that names a test (e.g. SPEC-010's T-01 to T-58) has no register entry; (d) a test in the register does not exist in the code, or vice versa. Requirements of milestones not yet started are reported as "not yet implemented", not as failures.

**SPEC-901-R-16 Requirement status audit.** A tool MUST produce, for any build, the **status audit** that FB §V and M22 require: for every inventory ID → its requirement IDs → their tests → the latest result per platform (§5.1 statuses) → the owner's latest checklist result for that inventory ID. Its plain-language form for the owner lists each inventory item as one of: *not started*, *built, not tested*, *tested automatically (Windows / Mac)*, *awaiting your hands-on test*, *you confirmed it (date, build)*, *you reported a problem (date)*. The audit MUST follow SPEC-901-R-02: an item with any unverified requirement is never shown as "tested automatically".

### 5.4 Harnesses, scenario scripts and test doubles
*Covers ARCH-R-03, ARCH P5; BENCH-T §3; SPEC-002-R-48; SPEC-010 T-36; SPEC-020-R-100, R-127 item 14.*

#### 5.4.1 The command-line driver
**SPEC-901-R-17** `jubelle-cli` (ARCH-R-03) MUST be the driver for every L5–L8 golden test and every engine benchmark, so that each test can be re-run by one command line from the result record. Its outputs used as goldens (dumps, exports) MUST be D1 or D2 as §5.10 says. It MUST accept: a corpus item or scenario script; options (flavour-independent); seeds; and an output directory; and MUST write nothing outside it.

#### 5.4.2 Scenario scripts
**SPEC-901-R-18** Command sequences for golden tests, owner-facing walk-throughs (ROADMAP M02 owner check) and bug reproductions MUST be written as **scenario scripts**: UTF-8 text, one step per line, readable by a musician with a little help. Addresses use **musical locations** (instrument names, displayed bar numbers, beats, voices), never internal IDs, and are resolved at run time. Proposed form:

```
case: paste-across-meters-01
covers: SPEC-021-R-221
input: corpus C4/meters/four-four-then-three-four
select: bars 3-4, staff "Trumpet in B♭ 1", all voices
do: edit.copy
select: bar 9 beat 1, staff "Trumpet in B♭ 1"
do: edit.paste
expect model: golden G1 paste-across-meters-01.after
expect selection: bars 9-10, staff "Trumpet in B♭ 1"
expect undo label: "Paste"
expect messages: none
do: history.undo
expect model: same as input
```

Each `do:` names a command ID of the command registry (SPEC-021 R-001 `[confirm]` naming; SPEC-090 for application commands) with its parameters; each `expect` names a golden (§5.10) or an inline value. A random property-test failure, once shrunk, MUST be written out as a scenario script (§5.6) so that it reads as a short musical story.

#### 5.4.3 Deterministic execution and virtual time
**SPEC-901-R-19** Functional tests (all layers except L11, L12 and the timing parts of L13, L14) MUST NOT depend on wall-clock time, sleeps, real thread interleavings or the machine's load. They MUST use the runtime's **deterministic test executor** and a **virtual clock** (SPEC-002-R-48 and R-67): time advances only when the test says so, and the interleaving of jobs is chosen by a seed. A test that needs real time is environment-sensitive by definition and is labelled so.

#### 5.4.4 Test doubles
**SPEC-901-R-20** The following shared test doubles MUST exist, each with its own tests (§9), in the test tree only:

| Double | Purpose | Used by |
|---|---|---|
| In-memory file system | fast, isolated file tests | L1, L5, L6 |
| **Fault-injecting file system shim** | fails the *n*-th call of a chosen kind (open, write, flush, rename, replace, directory flush) with a chosen error (disk full, access denied, sharing violation, device removed, hang for *t*) | SPEC-010 T-14, T-16, T-48; SPEC-020-R-107 |
| **Power-loss recording shim** | records every write, flush, rename and directory operation; replays every prefix and every reordering of unflushed operations the target OS permits, then checks the result (Pillai et al.) | SPEC-010 T-13, SPEC-020-R-106, R-135 item 7 |
| **Kill harness** | runs the engine in a child process; kills it at named step boundaries (test hooks at every step of SPEC-010-R-41 and of SPEC-020's journal and recovery sequences) and at random times (external kill), then restarts and checks | BENCH-T §3.6; SPEC-010 T-12; SPEC-020-R-106 |
| Virtual clock and deterministic executor | §5.4.3 | L1–L8 |
| **Fake audio device** | drives the audio callback deterministically at a chosen buffer size and sample rate, offline, capturing output | L8, L12; SPEC-002 R-T08 |
| Fake MIDI device | plays a timestamped script of MIDI input; records output | note input, tempo tapping tests |
| **Test plug-in host and misbehaving test plug-ins** (written by us) | plug-ins that crash, hang, answer late, allocate on the audio thread, report huge latency, return corrupt state, request odd buffer sizes | ROADMAP M11 exit; SPEC-010 T-34; SPEC-020-R-127 item 10 |
| Fake network | update server, licence server, crash and bug-report endpoints: answers, delays, errors, tampered payloads | L14 |
| Fake secure store, fake screenshot source, fake clipboard | OS services | L13, L14 |
| **Recording fakes of the SPEC-010 ↔ SPEC-020 interfaces** | record the notification order of saves, renames and external changes | SPEC-010 T-36, SPEC-020-R-127 item 14 (one shared implementation) |
| **Oracles** | the history oracle (SPEC-020-R-100); the full validator (SPEC-001-R-181); from-scratch layout, condensing and playback preparation (SPEC-002-R-94); the sounding-equivalence comparator (SPEC-021-INV-05); the naive chord namer for chord identification | L3 |

**SPEC-901-R-21** Test doubles, test hooks and kill points MUST NOT be present in shipped binaries. A build check (§5.23) MUST verify that Release-flavour binaries contain none of the test-hook symbols; where a hook must exist in shipped code (e.g. a named step boundary used by the kill harness), it MUST compile to nothing in Release and Release-checked builds.

---
### 5.5 Unit, contract and invariant tests
*Covers SPEC-001-R-199, R-200, R-205; SPEC-002 R-T15, R-T17; SPEC-020-R-112; SPEC-021-R-220 (d), R-229.*

**SPEC-901-R-22** Every module MUST have L1 tests for its public contract, including every documented error code and its plain-language message. Each primitive and each value type has the exhaustive tests SPEC-001-R-199 and R-200 require.

**SPEC-901-R-23 Negative invariant tests.** For every invariant of every specification (SPEC-001-INV-xx, SPEC-010-INV-xx, SPEC-020-INV-xx, SPEC-021-INV-xx, SPEC-002-RINV-xx), at least one test MUST construct a violation and check that it is **rejected** (for invariants enforced by transactions: the transaction is refused with `E-INVARIANT` naming that invariant, SPEC-001-R-205) or **detected** with an error naming the invariant (only for invariants checked at load, by a validator or by recovery, e.g. SPEC-010 and SPEC-020 file-level invariants) (*0.2, review R7 m1*). An invariant without a negative test fails the completeness check (§5.3).

**SPEC-901-R-24 One plain-language deny-list file, with scopes** (*0.2, review R7 F-07: v0.1 applied the union of the lists to every message, which changed the owning specifications' scope and would fail correct messages such as "Record tempo"*). The forbidden terms of SPEC-020-R-112 (journal, checksum, CRC, checkpoint, transaction, segment, snapshot, record, node, ID, hash) and SPEC-021-R-229 (transaction, primitive, ID, voice stream, fragment, segment, …) MUST be kept in **one** shared list file used by one **message test** over the message catalogue (golden G12, §5.10.12). Each entry carries the **scope** its owning specification gives it (SPEC-020's terms: recovery, journal and undo-failure messages; SPEC-021's terms: editing reason codes and partial-completion reports; a term is global only where an owning specification says so, e.g. "ID" through SPEC-001-R-158 and SPEC-021-R-229). Matching is whole-word and case-insensitive; a reviewed **allowlist** keeps musical and interface words that the product must use (e.g. "Record", "recorded tempo", "re-record"). The test also checks: no internal identifiers, no file paths of the user, a musical location where the message is about music, and a suggestion where the owning specification gives one. Additions of terms are not weakening; removals, narrowed scopes and allowlist additions are (SPEC-901-R-09) and need a reviewer. Checklists (R-107) use the union of all scopes, since the owner reads them.

### 5.6 Property-based, metamorphic and oracle tests
*Covers SPEC-001-R-201, R-202, R-218; SPEC-010 T-02, T-37; SPEC-020-R-100 to R-102; SPEC-021-R-222, R-223, R-225; BENCH-T §3.2; CR obligations 2, 4, 5 (CND-060, CND-062, CND-063); ROADMAP M01, M02 exit criteria.*

**SPEC-901-R-25 Generators.** One shared library of generators MUST provide:
1. **valid documents** of every structure SPEC-001 allows (players, instruments with transpositions, staves, flows, pickups, irregular bars, meters and local meters, tuplets nested to 4 levels, grace notes, ties, spanners, repeats and jumps, linked passages, playback passages, condensing groups and changes, recorded tempo, swing scopes, layouts with breaks and overrides), with sizes controlled by parameters;
2. **command sequences** drawn from **every** command ID of SPEC-021 and the other editing specifications, plus undo, redo, jumps, saves, failed saves, crashes and checkpoints as SPEC-020-R-101 lists;
3. **shrinking** that reduces a failing case to a minimal document and sequence (Claessen and Hughes);
4. a **coverage report** per run: which command IDs, object kinds and invariants were exercised; a command or object kind not exercised fails the run (SPEC-020-R-102; SPEC-021-R-222).
Generators are deterministic functions of their seed (SPEC-002-R-121 and R-186: SplitMix64).

**SPEC-901-R-26 Seeds and replay.** Every property run MUST record its master seed and each failing case's seed; the result record gives one command line that replays the failure. A shrunk failure MUST be saved as a scenario script plus its input document into corpus tier **C7** (regression cases) and run in every later PR gate (§5.19), **unless it is C1-derived** (R-154): then it stays on the owner's machine, and a committed regression case is re-authored as R-154 says (*0.2, review R7 F-01*). Property and fuzz runs whose results may be committed are seeded only from C2 to C7.

**SPEC-901-R-27 Case counts.** The minimum case counts are those of the owning specifications, collected here (they are not changed by this spec):

| Property family | Per change (PR) | Nightly | Milestone / release | Source |
|---|---|---|---|---|
| Model invariants, undo/redo exactness, failed transactions, determinism, anchors, paste identity (SPEC-001-R-201 items 1–7) | ≥ 10,000 cases each | ≥ 1,000,000 | ≥ 1,000,000; M01 exit: 10⁶ random primitive-operation sequences | SPEC-001-R-201; ROADMAP M01 |
| Native save/load round trip after every 50 commands | ≥ 10,000 | ≥ 1,000,000 (before release) | as nightly | SPEC-010 T-02 |
| History against the oracle: sequences of 10,000 actions | ≥ 100 sequences | ≥ 10,000 sequences | as nightly | SPEC-020-R-101 |
| Editing commands with INV-01 to INV-12 | ≥ 10,000 | ≥ 1,000,000 (0 failures; SPEC-021-R-220 (a)) | as nightly | SPEC-021-R-222 |
| Schedule exploration (seeds with random cancellations) | ≥ 1,000 seeds | ≥ 100,000 | as nightly | SPEC-002 R-T04 `[confirm]` |
| Incremental = from scratch (layout, condensing, playback preparation, change summaries) | every 100th operation of the above, and ≥ 1,000 dedicated cases | ≥ 100,000 | as nightly | SPEC-002-R-94; SPEC-001-R-202; BENCH-T §3.2; CND-063 |

These counts carry the `[confirm]` their sources carry about CI cost (FB §V). If a PR-tier count does not fit the PR time budget (§8), it MUST NOT be lowered silently: the coordinator records the decision in `DECISIONS.md` (moving the count to NIGHTLY while keeping a PR smoke count of at least 1,000 cases), and the owner is told in the next progress report (SPEC-901-R-09).

**SPEC-901-R-28 Metamorphic relations.** Where an exact expected output is impractical to write by hand, tests MUST check **relations between outputs** (Chen et al.). The required catalogue is SPEC-021-R-223's list, plus:
1. laying out twice changes nothing (FB §W; ENG-051): `layout(layout(s)) = layout(s)` on G3a and G3;
2. incremental layout after any edit equals full layout of the same snapshot (ARCH-R-24; display-list equality, G3);
3. concert ↔ transposed view toggling changes no stored data (canonical equality, G1) and toggling back restores the same G3;
4. condensing on → off → on gives an identical presentation and unchanged music (CND-060);
5. switching every courtesy-accidental option off returns the display list to exactly its state before they were switched on (FB §AI);
6. switching a workflow profile changes no command result (SPEC-021-INV-12);
7. a performance (G5) is unchanged by any presentation-only edit (layout breaks, staff spacing, condensing), because `perform` does not depend on `present` (ARCH §4.1);
8. swing on a passage changes only onsets and durations of affected notes, never pitches or any G1 data (FB §J; BENCH-T §3.2);
9. Big Band Harmony apply leaves the melody, the rhythm section and protected staves byte-identical in G1 (BENCH-T §3.2; ROADMAP M18);
10. MusicXML export → import of a document inside the supported subset gives a canonically equal document under ID-agnostic comparison (§5.10.1 mode b).

**SPEC-901-R-29 Oracles.** Property tests MUST compare against an independent oracle wherever one is named: the history oracle (SPEC-020-R-100), the full validator (SPEC-001-R-181), from-scratch recomputation (SPEC-002-R-94), the sounding-equivalence comparator (SPEC-021-INV-05). An oracle MUST be written without sharing code with the implementation it checks beyond the model's read interface, and kept simple enough to be reviewed by reading. *(0.5, R24; SPEC-032 C-032-18.)* From-scratch recomputation is the one named oracle that is the same build: for layout it is SPEC-032-R-51's **reference mode** (empty caches, every reuse path disabled). It is accepted as the oracle for **incremental = from scratch** only, because what it checks is the reuse machinery (caches, traces, early and convergence cutoffs, survivor merging), which reference mode does not execute; it is not an oracle for engraving correctness, which only verified goldens and independent readers (e.g. SPEC-040 T-040-20) establish (SPEC-030-R-111).

### 5.7 Concurrency and determinism tests
*Covers SPEC-001-R-203; SPEC-002 R-T01 to R-T06, R-T11, R-T12; ARCH-R-26, ARCH-R-64; BENCH-T §3.3 ("display-list goldens must be identical across OSes").*

**SPEC-901-R-30 Sanitizers.** The L1–L6 suites MUST run nightly in the address-and-undefined-behaviour sanitizer build and, separately, in the thread-sanitizer build (SPEC-002-R-91, R-T03), with zero reports. A suppression is allowed only for third-party code, each with a reason in the register.

**SPEC-901-R-31 D1 cross-platform comparison** (SPEC-002 R-T11; *0.2, review R7 F-04, F-05*). Runs MUST produce the **D1 artefact set** — G1 dumps, G3 and G3a dumps, G5 dumps, G6 MIDI and MusicXML bytes, the **native content parts and content digest in their canonical comparison form** (SPEC-002-R-115, R-185; SPEC-010 T-03; R-158) and G10 analysis dumps — on Windows x86-64, macOS arm64 and macOS x86-64 (§5.17), and a comparison job MUST check that they are identical in their comparison forms (R-158). Any difference fails the run and is reported with the first differing line and its musical location.
1. **Corpus.** The **full** C2, C3 and C4 D1 set (as SPEC-002 R-T11 names it) runs at every MILESTONE and RELEASE gate and at least **weekly**. A NIGHTLY run MAY use a smaller set (all of C4, C2's small documents, RD-4, and a rotating C3 sample covering all of C3 within the week) only once that reduction is recorded as a decision under R-27's mechanism; until then it is recorded as pending (`[confirm]` with SPEC-002 C-18; Appendix C, X-09).
2. **Matrix.** The configurations form a **covering design**, not a full product: every platform × flavour pair (Release and Test) runs; each worker count of 1, 2, 4, 8 and 64 appears at least once per platform; each of at least three locales (with different decimal separators) and two time zones appears at least once per platform; the pairing rotates night by night. Every D1 output of every configuration is compared with every other.

**SPEC-901-R-32 Single-threaded mode.** The complete engine suite MUST also run in the single-threaded build (ARCH-R-64; SPEC-002 R-T12) on both CI platforms, nightly, and its D1 artefacts join the comparison of R-31.

### 5.8 Round-trip and compatibility tests
*Covers FIL-052, FIL-048, FIL-018; SPEC-010 T-01 to T-08, T-37, T-53; SPEC-020-R-110; ROADMAP M03, M04 exit criteria; FB §AI ("PDF, MusicXML and MIDI export, then re-import").*

**SPEC-901-R-33 Native.** SPEC-010 T-01 to T-08 run as written: canonical equality after save → load for every C2, C3, C4 item and RD-1 to RD-4; byte-identical re-save of the same snapshot with a fixed clock on one platform, identical content digest with different clocks, and identical content parts on Windows and macOS (SPEC-010 T-03, in its comparison form, R-158; part of R-31's comparison); every C5 file of every released format version opens and equals its stored expected model (G1); synthetic "newer" files preserve unknown data.

**SPEC-901-R-34 MusicXML.** Round trips MUST be checked in both directions on C3, C4 and random documents restricted to the MusicXML-expressible subset (BENCH-T §3.2):
1. *Jubelle → MusicXML → Jubelle*: canonical equality in ID-agnostic mode (§5.10.1), after removing data that SPEC-012 declares not representable in MusicXML (the list is SPEC-012's, `[confirm]`);
2. *MusicXML → Jubelle → MusicXML*: equality of the **normalised** MusicXML (§5.10.7), for files inside the supported subset; every element outside it MUST appear in the import report (G11).
The ROADMAP M04 target ("100 % of supported elements, every unsupported element listed") is measured by these tests, per element kind.

**SPEC-901-R-35 MIDI.** Notated-rhythm MIDI export → import MUST give the same pitches, onsets and durations (exactly, at the file's resolution) and the same instruments; performance-mode export is compared as G5 events. MIDI export bytes are D1 goldens (G6). *(0.4, R16; SPEC-013 C-13-14.)* What MIDI cannot represent, and the normalisation applied before comparing, are SPEC-013 Appendix A's list; the import side of these tests uses the independent test-side SMF reader of SPEC-013 T-13-20; the synthetic performances of SPEC-013 T-13-10 (the MP corpus, including MP-BB) are a C2 extension generated from C2 and C4 documents, with their own manifest entries naming generator, seed and perturbation parameters (R-114).

**SPEC-901-R-36 Real-world compatibility campaign** (BENCH-T §2.4): at M04 and before M22, all of C1 (on the owner's machine, with permission, §5.19.4) and C3 are imported; every import-report entry is recorded (counts by kind only for C1) and triaged as "must fix" or "accepted (documented)". The owner's Noteflight exports are part of C1 when the owner provides them (FIL-048). The owner sees the summary in plain language (ROADMAP M04 owner check).

**SPEC-901-R-37 Older journals.** One journal per released version, recorded from a scripted session, MUST be kept in corpus tier C5 and recovered by every later build (SPEC-020-R-110).

---
### 5.9 Golden tests: kinds, storage, review and update
*Covers ENG-112, BUG-002 regression guard; BT-R-06, BT-R-07; BENCH-T §3.3; SPEC-002-R-126 `[confirm]`.*

#### 5.9.1 Kinds of golden
**SPEC-901-R-38** Every golden MUST record its **kind**:
- **`characterisation`**: recorded from the implementation's output and checked only for plausibility. It detects *change*, not *error*. It MUST NOT be cited as evidence that a requirement is met.
- **`verified`**: the expected output was derived independently of the implementation (written by hand from the specification, computed by an oracle, or checked item by item against a written rule, e.g. the rhythm golden set of SPEC-021-R-226 "checked by hand against the conventions"), and the record names who checked it and against what.
- **`owner-reviewed`**: a characterisation or verified golden that the owner has looked at (as a PDF, a picture, a recording or a printed sheet) in a judgement session or checklist and accepted (§5.18). Engraving and playback goldens of the owner's kind of music aim for this kind.
A golden's kind can only be raised by the recorded act it names; any change to its content resets it to `characterisation` until checked again.

#### 5.9.2 Storage and versions
**SPEC-901-R-39** Text goldens (G1, G2, G3, G3a, G5, G6 dumps, G8 and G9 check records, G10, G11, G12) MUST be committed to the implementation repository next to the tests that use them, in their canonical text form, so that a change appears as a readable diff in review.

**SPEC-901-R-40** Binary goldens (G4 images, G6 MIDI and MusicXML byte files where large, G7 audio) MUST be stored as: a committed **record** (SHA-256 per platform, size, the producing command line, the comparison metrics of §5.11) plus the binary itself in a **golden store** (a content-addressed folder on the test machine, backed up, or Git Large File Storage if the owner approves its cost, `[owner]` Q-901-06). Comparison needs only the record when hashes match; the binary is needed for diff reports.

**SPEC-901-R-41 Golden-set version** (BT-R-06). Each golden is tied to: the golden-format version (§5.10, per format), the corpus item's version and SHA-256, and the engine commit that blessed it. The **golden-set version** is a single number in the repository that increases with every bless. Adding a corpus item or a golden MUST NOT change any existing golden; if it would, that is a separate bless.

**SPEC-901-R-42** Goldens of D1 outputs are **one file for all platforms** (any platform difference is a failure, R-31). Goldens of D2 outputs are stored **per platform** (hash records), plus one cross-platform tolerance check (§5.11).

#### 5.9.3 Review and update ("bless")
**SPEC-901-R-43** Goldens MUST NEVER be updated automatically: no CI job, test flag or script may overwrite expected outputs as part of a test run. Updating is a separate local command (`bless`) that writes **candidates** and a **diff report**; nothing changes in the repository until a human or agent commits the candidates through the review below.

**SPEC-901-R-44 Diff report.** For every changed golden the bless tool MUST produce one report (HTML or Markdown with pictures) that shows:
- for text dumps: a line diff grouped by **musical location** (page, system, bar, staff, element), with the size of each change in staff spaces or milliseconds ("the stem of the E5 in bar 12, Trumpet 1, moved 0.25 space down"; "the offbeat at bar 3 beat 2 is 6 ms later");
- for images: before, after, a difference overlay with changed pixels highlighted, and a zoom on each changed region;
- for audio: the metric table before and after, and short before/after excerpts around the largest difference;
- a summary: how many goldens changed, in which suites, and which corpus items (owner scores never appear by title).

**SPEC-901-R-45 Golden change note.** A commit that changes goldens MUST contain a **golden change note** listing each changed golden (or a group with a common cause), the cause in one or two sentences (which requirement, fix or improvement made it change), and whether the change is intended. "Regenerated", "updated goldens" or a note without a cause is rejected by the PR check.

**SPEC-901-R-46 Reviewer.** A golden change MUST be approved by a reviewer other than the author of the change (a different agent session or a human), who reads the diff report, not only the note. Changes to `verified` or `owner-reviewed` goldens additionally need the reviewer to re-check the new values against the rule (verified) or to schedule them for the owner (owner-reviewed, R-47).

**SPEC-901-R-47 Owner visibility.** Any blessed change that moves music on the owner's kind of score — engraving of C3 or BB/ORCH documents, swing or articulation timing, audio levels — MUST be listed in plain language in the next hands-on checklist's "what changed" section with a before/after picture or excerpt (BENCH-T §3.3 "shown to the owner at the next hands-on check"), and in the release notes when it can move music on existing scores (SPEC-002-R-126 `[confirm]`).

**SPEC-901-R-48 Bulk changes.** When one cause changes more than 50 goldens (or more than 10 % of a suite), the reviewer MUST inspect at least 10 of them chosen at random by the tool plus the 5 with the largest change, and the note MUST state the measured spread (largest and median change). A bulk change MUST NOT be mixed in one commit with unrelated golden changes.

**SPEC-901-R-49 No bless on red.** Goldens MUST NOT be blessed from a build in which any L1–L5 test fails, so that a broken build cannot become the new expectation.

### 5.10 Golden formats
*Covers SPEC-001-R-208 (canonical dump); BENCH-T §3.3, §3.4; ARCH-R-28; SPEC-002-R-115; SPEC-010-R-24; SPEC-021-R-221; PLY-110; FIL-044 to FIL-047; ENG-102.*

General rules for every text golden:

**SPEC-901-R-50** Text goldens MUST be UTF-8 without a byte-order mark, with LF line ends and a final LF; the first line names the format and its version (e.g. `jubelle-model-dump 1`); numbers are written locale-independently in shortest round-trip form (SPEC-002-R-120); exact rationals as `n/d` in lowest terms with a positive denominator (integers as `n`); strings as JSON string literals (quotes, backslashes and control characters escaped; every other character written as UTF-8 exactly as stored, with no Unicode normalisation, so that a normalisation bug in the product is visible); ordering rules are defined per format and never depend on hash-table order, memory addresses or completion order (SPEC-002-R-116). Each format has a **printer and a parser** in the test tree; `parse(print(x)) = x` is tested (§9).

#### 5.10.1 G1: canonical model dump
**SPEC-901-R-51** G1 is the "canonical, deterministic text dump of a document, independent of the file format" that SPEC-001-R-208 requires. Format:
- header line: `jubelle-model-dump <format version> schema=<model schema version> allocator=<counter>`;
- then the ownership tree (SPEC-001-INV-002) in **pre-order**; children in an ordered list in stored order; children in keyed slots sorted by key in Unicode code-point order;
- one object per line: two spaces of indent per depth, then `<kind> #<id>`, then its stored properties as `name=value`, sorted by property name in code-point order; derived data (SPEC-001 §9) never appears;
- values: rationals as above; spelled pitches as letter, alteration and octave (e.g. `C#4`, `Bbb3`, with microtonal alteration as a rational suffix); durations as notated value plus dots; references as `->#id` or `null`; enums as their identifier; opaque blobs as `blob:<length>:<sha256>`; extension stores as nested lines in key order.

Two **comparison modes**:
- **(a) exact**: the dump text must be identical (this is SPEC-001's canonical equality; the allocator counter is compared or ignored as SPEC-001-R-208 says for the context);
- **(b) ID-agnostic**: IDs are renumbered in order of first appearance before comparing; used where IDs legitimately differ (cut then paste, import, MusicXML round trip, SPEC-021-R-223).

*Reasoning:* G1 is written by a printer that is **independent of the native serialiser** (SPEC-010). Two independent implementations of "what is in the document" cross-check each other: a serialiser bug that loses a property shows up as a G1 difference after save → load. SPEC-010-R-24's readable dump of a *file* is a different tool (it shows the file's parts as stored); both exist.

**SPEC-901-R-52 G1m: musical listing (owner-facing view).** A second printer MUST render a document as a **musical listing** in plain musical terms, per flow, staff and bar: "Bar 12 · Trumpet in B♭ 1 · voice 1: E5 quarter (accent), rest eighth, F♯5 eighth (staccato) tied to bar 13". It is lossy, never used as a golden for comparison, and serves the ROADMAP M02 owner check ("a readable text listing of the music before and after each edit, in musical terms") and failure messages.

#### 5.10.2 G2: command case
**SPEC-901-R-53** A command case is a scenario script (§5.4.2) whose `expect` lines name G1 dumps (mode a or b), the selection after (by musical location), the undo label, the messages (by message key and parameters), and the state after `undo` and `redo`. SPEC-021-R-221's "at least one hand-built document per command ID" are G2 cases of kind `verified`, with one case per failure reason code the command can produce and a case whose `layout: transposed` line runs it in a transposed layout (*0.2, review R7 m3*).

#### 5.10.3 G3: display-list dump, and G3a: layout-decision dump
**SPEC-901-R-54 G3** is the primary rendering golden (BENCH-T §3.3), one file per page of a layout:
- header: `jubelle-display-list <ver> layout="<layout name>" page=<n> width=<w> height=<h> unit=<u>`;
- coordinates as **integers** in the layout quantum of ARCH-R-26, measured from the page's top-left corner. Provisional unit: 1/1024 of the layout's default staff space `[confirm]` SPEC-032 and SPEC-050 (ARCH Q16);
- one primitive per line, in **paint order** (paint order is itself a D1 output):
  - `G` glyph: font ID and the font file's SHA-256 (first 16 hex digits), glyph by SMuFL name where it has one (else glyph index), x, y, scale (rational), rotation (quantised), layer tag, model ID and derived key (SPEC-001-R-213) of the element it draws;
  - `P` path: number of segments by kind, bounding box (quantised), a SHA-256 of the quantised control points, stroke width, fill or stroke, layer, model ID;
  - `T` text run: font ID and hash, the text as a JSON string, the SHA-256 of the shaped glyph sequence and advances, x, y, layer, model ID;
  - `I` image: SHA-256, placement rectangle, layer, model ID;
  - `C`/`E` clip and group begin/end with their rectangles;
  - *(0.4, R16; SPEC-050-R-150, review R14 M9)* `B` block placement (block kind, block key, offset, item-list hashes) before the block's items, and `R` rectangle (x, y, width, height, colour, hint flags, layer, keys), as SPEC-050-R-150 items 2 and 5 define; colours other than opaque black written as `#RRGGBBAA` or as a reserved token, of which `@paper` (the erasure paint resolved per output, SPEC-050-R-46a) is one;
  - *(0.4)* two variants per page: **full** (printed and annotation layers) and **printed-only** (exactly what export consumers receive), SPEC-050-R-150 item 8;
- layer tags name the printed and never-printed layers (ARCH-R-28): music, page furniture, ~~selection,~~ *(0.4, R16; SPEC-050 review R14: selection is an overlay, not a display-list layer, SPEC-050-R-90)* linked-passage brackets, playback-passage lines, timeline-only items, condensing labels on screen, …

**SPEC-901-R-55 G3a** is a compact dump of **layout decisions** per layout: for each system, its first and last bar (by displayed number), page, the staves shown (hidden empty staves, condensed staff sets with their players), and the forced and chosen breaks; for each page, its systems. G3a is the first thing a reviewer reads ("which systems moved"), and it is what ENG-051 and the line-breaking comparison for the owner's decision Q18 (DN-20) are judged on.

**SPEC-901-R-56 Diff semantics.** The G3 diff tool MUST match primitives between old and new by (model ID, derived key, kind, ordinal) — not by line number — and report moves (with the distance in staff spaces), glyph changes, appearing and disappearing primitives, and paint-order changes separately.

#### 5.10.4 G4: raster images
**SPEC-901-R-57** Page images MUST be PNG, 8-bit sRGB, rendered from the display list by the product's own raster back-end (ARCH §5.7) at **150 dpi** for page goldens (BENCH-T §3.3) on a white page, printed layers only, no antialiasing settings that differ from the product's export defaults. Screen rendering (tiles at zoom levels) is tested at 100 % and 200 % zoom on representative pages.

**SPEC-901-R-58 G4g: glyph-metric goldens** (BUG-002 guard; ENG-001; ENG-102; ROADMAP M05 exit criterion). For every glyph a bundled music font provides that SMuFL metadata describes (or the subset Jubelle uses, at least), at **five zoom levels** and through both the screen and the PDF paths, on both platforms:
1. render the glyph alone at **≥ 200 pixels per staff space**;
2. measure its ink bounding box with coverage-weighted edges (sub-pixel);
3. compare with the font's SMuFL bounding box × staff space: each edge within **1/100 staff space** (ROADMAP M05);
4. compare the ink box's width-to-height ratio with the metric ratio: within **2 %** (this alone catches "squished" symbols regardless of size).
5. *(0.4, R16; SPEC-050 review R14 M4, SPEC-050-R-102a, T-050-25)* **small-size fidelity**: steps 1 to 4 run at ≥ 200 pixels per staff space, where hinting and similar distortions are negligible; G4g MUST also include SPEC-050's small-size glyph fidelity test (every tier-1 glyph through the screen path at 50 % to 200 % zoom × DPR 1 to 2, four sub-pixel phases, compared with the reference raster: total ink, centroid, second-moment ratio, per-pixel fringe), with SPEC-050's thresholds.

*(0.4, R16; SPEC-031 review R15 F-10.)* For **bundled** fonts the 1/100 staff space criterion of step 3 is a **build gate** (any box difference above it fails the build, SPEC-031-R-43); SPEC-031-R-41's looser warning thresholds apply to user fonts only. *(0.4, R16; R15; SPEC-031-R-126.)* The G3 scan that finds non-uniform scales in display-list primitives (SPEC-031 T-031-16) MUST also check, for every glyph run, that the em size written in the display list equals the `E` used for its metrics. *(0.4, R16; SPEC-050 review R14 M2, T-050-17.)* The ROADMAP M05 owner check is shown, beside the symbol sheet, the measured results of T-050-17: equal staff lines drawn equally thick, and notehead-to-line misalignment on screen at 50–200 % zoom and DPR 1 and 2.
The PDF path is checked by rasterising the exported PDF with the test PDF rasteriser (§5.24) at the same scale. These goldens are `verified` (the expected values come from the font's own metadata, not from our output). The fonts are dependencies registered in `DEPENDENCIES.md` (D-09), taken from each font's own published release, never from a notation program's distribution (R-116); they are not corpus items (*0.2, review R7 m13*).

#### 5.10.5 G5: performance-event dump
**SPEC-901-R-59** The performance events that `perform` produces (ARCH-R-29) MUST be dumped as canonical text: a tempo-map section (segments with start in score time and in seconds, tempo, curve kind), then events sorted by (onset in seconds, instrument order, channel, pitch, kind, element ID): `N` notes with onset (seconds, shortest round-trip binary64), score position (bar:offset as rational), duration, pitch (MIDI number plus cents), velocity or dynamic level, articulation and technique tags, source element ID; `C` controller points; `B` pitch-bend curves as their breakpoints; `K` key switches; repeat-pass number. D1: identical on all platforms and thread counts.

**SPEC-901-R-60 Derived playback measurements.** A measurement tool MUST compute from G5, for assertions: swing ratio per beat pair and its percentage form; onset offsets of each instrument against the ensemble grid (for role-aware feels); articulation length as a percentage of the written value; glissando start and arrival time against the next note's onset (PLY-093); fall and doit shapes. The tolerances come from the playback specifications (SPEC-061 for swing, `[confirm]`); until they exist, these measurements are recorded but not asserted, and swing is reported as "measured, not yet judged" (FB §Y: the owner's listening decides).

#### 5.10.6 G6: MIDI and MusicXML outputs
**SPEC-901-R-61** MIDI export bytes and MusicXML export bytes are D1 goldens (SPEC-002-R-115). Each has a readable companion dump for diffs: MIDI as a track and event list with delta times and absolute ticks; MusicXML as the normalised form of §5.10.7.

#### 5.10.7 Normalised MusicXML
**SPEC-901-R-62** For round-trip comparison, MusicXML MUST be normalised by: parsing to an element tree; removing the encoding date and software lines and other volatile identification fields; sorting attributes; removing insignificant whitespace; converting every duration to an exact rational of a whole note so that different `divisions` values compare equal; expanding defaults that the MusicXML 4.0 specification defines; and restricting to the element subset SPEC-012 declares supported ~~(`[confirm]` SPEC-012)~~ *(0.4, R16; SPEC-012 review R12 m26)*: the list of MusicXML elements and attributes, with the defaults to expand, MUST be **generated from the RT (round-trip) column of SPEC-012's mapping tables** (SPEC-012 Appendix A states the same subset in model terms), so that the normaliser and the importer cannot disagree; the generator is ours. Elements outside the subset are compared only as "present in the import report". The normaliser is ours, written from the public MusicXML 4.0 specification.

#### 5.10.8 G7: audio
**SPEC-901-R-63** An audio golden record MUST contain: format, sample rate, bit depth or sample format, channel count, frame count; the SHA-256 of the **PCM sample data only** (not of header metadata that may legitimately carry dates or tool names); and the **metrics** computed by our own analysis tool: sample peak (dBFS), true peak (dBTP, by 4× oversampling as ITU-R BS.1770 describes), integrated loudness (LUFS, BS.1770), clipped-sample count (samples at full scale), DC offset, energy per one-third-octave band (a coarse spectral summary that detects a darker or brighter sound), the list of detected onsets (an energy-based detector after Bello et al.), and for 16-bit files the dither check of R-66.

**SPEC-901-R-64 Analytic assertions** for every audio export test, regardless of goldens (FB §J; FIL-044 to FIL-047; BENCH-T §3.4; ARCH-R-23):
1. the file has the requested container, sample rate, depth or bit rate, and channels (read back by an independent reader, not the writer);
2. sample peak ≤ −1.0 dBFS and true peak ≤ −1.0 dBTP `[confirm]` SPEC-073 whether "never above −1 dBFS" means sample or true peak;
3. zero clipped samples;
4. the limiter leaves quiet passages untouched: on a test score with a quiet passage (peak below the limiter threshold by ≥ 6 dB), the samples of that passage equal a render with the limiter bypassed;
5. repeat exports are identical (same PCM hash) on one platform (D2; FIL-047);
6. limiter latency compensated: onsets of a click-track test score in the export are at their scheduled sample ± 1 sample (BUG-028).

**SPEC-901-R-65 Stems.** For stem and drum-component exports (REQ §6): the sum of all stems equals the full mix within −90 dBFS peak difference when the mix bus has no non-linear processing (limiter off) `[confirm]` SPEC-073; each component appears in at most one group (SPEC-001-INV-049) and every component in a group is exported in that group's stem (*0.2, review R7 m2*); file names and folders as specified.

**SPEC-901-R-66 Dither check.** A 16-bit export of a test signal at −60 dBFS MUST show (a) identical bytes on repeat (seeded dither, SPEC-002-R-121), and (b) a quantisation-error spectrum without harmonics of the test tone above the measured noise floor + 6 dB (i.e. the error is decorrelated from the signal, which is what dither is for).

#### 5.10.9 G8: video check record
**SPEC-901-R-67** For each video export test (PLY-110; FB §R, §AE; BUG-018 guard), a check record MUST contain and assert:
- container, video resolution, frame rate, audio sample rate and channels as requested;
- per page entry of the page sequence, the frame range in which it is shown; page changes only at the planned page-turn times, ± 1 frame;
- each frame of a page: at least 96 % of pixels white (RC1 target, FB §AE), and no pixels of the playback-cursor colour unless "Show playback cursor" is on;
- no title screen and no ending screen: the first frame shows the first page of the sequence; the last frame shows the last page;
- audio against the WAV export of the same sequence: offset (by cross-correlation of loudness envelopes) **|offset| ≤ 0.1 ms** `[confirm]` SPEC-053 (RC1 found 38 ms from encoder priming; the requirement is sample-accurate compensation); envelope correlation ≥ 0.99; integrated loudness difference ≤ 0.5 LU; no clipping; same sample rate and channels;
- each join in a page sequence with skips or repeats has a crossfade of 20 ms ± 2 ms and no sample-to-sample jump above the threshold SPEC-053 sets `[confirm]`.

#### 5.10.10 G9: PDF check record
**SPEC-901-R-68** For each PDF export test: page count and each page's size (to 0.01 mm); every font embedded (and subset); no font loaded from the system unless the score uses a system text font, which is then listed; **no never-printed layer present** (the PDF's drawing, rasterised, equals the raster of the display list without never-printed layers, within §5.11's image tolerance); the file passes a structural PDF check (§5.24); and two exports of the same snapshot are byte-identical apart from the metadata fields SPEC-051 allows to vary (D2 `[confirm]`). Printing (ARCH-R-61) is checked against the same record: printed page count and page geometry equal the PDF export's (ARCH §15).

#### 5.10.11 G10: analysis and derived-presentation dumps
**SPEC-901-R-69** Canonical text dumps MUST exist for: proofread findings (check ID, severity, musical location, element IDs, sorted by location then check ID) — used by the APP-155 tests ("one score per check with known problems, and a clean score with zero findings"); chord identification (per beat: the semantic chord form and its rendered text in the default convention); the condensed presentation (per system: shared staff sets, the texture class per phrase, labels such as a2, 1., 2., shared-staff accidentals) — used by the CR golden classification cases (CND-061) and the 48-bar four-trumpet case (FB §AG); page-turn plans (per part: candidate turns with scores, chosen turns, warnings); Big Band Harmony reports (the generated staves as G1 plus the plain-language report); *(0.5, R24; SPEC-033 C-033-12, SPEC-040 C-040-12)* the **resolved notation** of the notation resolver (S-030-R-06), per layout, staff and bar in score order: SPEC-033-R-03's outputs per event (stem direction with its source, beam groups with levels, breaks and hooks, rest positions, grace groups, tuplet display, tie directions) and SPEC-040's per note (displayed spelled pitch, resolved accidental as SPEC-040 §4 defines it) and per staff-bar (exit context, tie-restatement candidates) — the **resolved-accidentals dump** is its SPEC-040 part, usable alone (SPEC-033 T-033-18; SPEC-040 T-040-20, T-040-22, T-040-43).

#### 5.10.12 G11 and G12: import reports and the message catalogue
**SPEC-901-R-70** Import reports (SPEC-010 §5.16, SPEC-012, SPEC-013) MUST have a canonical dump (entries sorted by musical location then kind). The **message catalogue snapshot** (G12) lists every message key with its rendered text in the reference language for a fixed set of sample parameters; it is the input of the message test (SPEC-901-R-24) and of translators' review (SPEC-903).

### 5.11 Comparison methods and tolerances
*Covers BENCH-T §3.3, §3.4; SPEC-002-R-115.*

**SPEC-901-R-71 Exact first.** D1 goldens are compared **exactly** (text identity, or G1 mode b where stated). D2 goldens are compared exactly **on the platform that produced them** (hash identity). Tolerances apply only across platforms for D2 outputs, to lossy codecs, and to D3 measurements.

**SPEC-901-R-72 Image comparison across platforms** (G4, G9 raster checks). Two images of the same size are compared as follows (numbers provisional, `[confirm]` by the calibration of R-74):
1. for each pixel, *d* = the largest absolute difference over the R, G and B channels (0–255);
2. **fringe rule:** pixels with *d* ≤ 24 are ignored (antialiasing differences between rasteriser builds);
3. **area rule:** the number of pixels with *d* > 24 MUST be ≤ 0.05 % of the image;
4. **defect rule:** build the mask of pixels with *d* ≥ 64 and erode it once with a 3 × 3 square (Gonzalez and Woods); **no pixel may remain**. *Reasoning:* antialiasing differences form fringes one pixel wide along edges, which erosion removes; a missing, added or moved symbol of real size leaves a solid region. At 150 dpi with a 7 mm staff, a staff space is about 10 pixels and a staccato dot about 4 pixels across, so a missing dot survives one erosion and fails the test;
5. **structural similarity:** SSIM (Wang et al. 2004, 8 × 8 windows, grayscale) ≥ 0.995 over the page, as a summary that catches global changes such as a font substitution.

**SPEC-901-R-73 Audio across platforms.** The largest sample-wise difference between the platforms' renders MUST be ≤ −90 dBFS peak (SPEC-002's proposal, `[confirm]` SPEC-073), and the metrics of R-63 MUST agree within: loudness ± 0.01 LU, true peak ± 0.01 dB, band energies ± 0.05 dB, onset lists identical to the sample.

**SPEC-901-R-74 Calibration, and the guard against loose tolerances.** Before any tolerance of this section is used in a gate:
1. it MUST be calibrated: render the first 100 goldens on both platforms, measure the distribution of each metric, and set the threshold at no more than **twice the largest observed benign value**;
2. it MUST pass a **defect-injection check**: a set of synthetic defects MUST each be detected — for images: one staccato dot removed; one notehead moved by 0.1 staff space; one glyph scaled by 95 % horizontally (squish); a slur's height changed by 10 %; a font substituted; for audio: a 1 dB gain change on one instrument; a 5 ms shift of one note; a missing note; a 1 kHz band boosted by 1 dB. If calibration and defect detection conflict, the defect-injection check wins and the benign variation is treated as a bug to fix (determinism), not as a reason to loosen.
The calibrated values replace the provisional ones by a change to this specification (SPEC-901-R-09 (c)).

**SPEC-901-R-75 D3 outputs.** Outputs with plug-ins or real-time timing are not goldens. Tests on them assert only properties (no drop-outs counted, plug-in output present, no crash, latency reported), and their records say "D3: not compared".

---
### 5.12 Fault injection and power loss
*Covers FIL-024, FIL-015, FIL-016 (test side); REQ "saving never corrupts the last valid version"; BENCH-T §3.6; ARCH-R-21; SPEC-010 T-12 to T-16, T-47, T-48, T-51, T-52; SPEC-020-R-104 to R-107, R-135; SPEC-002 R-T15, R-T20, R-T21; ROADMAP M03 exit criteria.*

**SPEC-901-R-76 One harness.** The fault-injection tests of SPEC-010, SPEC-020 and SPEC-002 MUST share the kill harness, the fault-injecting shim and the power-loss recording shim of §5.4.4, so that a save, a journal append and a project rename are attacked in the same way, and so that the combined trial counts are visible in one report.

**SPEC-901-R-77 Kill points.** Every step boundary named in SPEC-010-R-41 (the save pipeline), SPEC-010's backup rotation and restore, project-creation, rename, move, duplicate, category (create, rename, delete, reorder) and main-folder-move sequences (SPEC-010 T-12), every export job (BENCH-T §3.6; SPEC-010 T-43: no partial file under the final name) (*0.2, review R7 F-06*), and SPEC-020's commit, journal append, flush, checkpoint, rotation, recovery and adoption sequences MUST have a named test hook. The MILESTONE and RELEASE gates kill at **every named boundary** and at **≥ 10,000 random points per release** across those operations (BENCH-T §3.6; SPEC-010 T-12; SPEC-020-R-106), each trial recording its seed and kill point.

**SPEC-901-R-78 Pass criteria** (the union of the owning specifications'): after restart, (1) the score file is the old or the new complete version, never damaged (SPEC-010-INV-02); (2) every save reported as successful is present; (3) recovery restores every transaction flushed before the kill, and SPEC-020-R-98's loss bounds hold (0 commits older than 50 ms after a process kill; 0 older than 1 s after an OS crash or power loss); (4) intent logs complete or reverse; no staging folders or temporary files remain after start-up cleanup; (5) backups are never deleted by recovery (ARCH-R-20); (6) every failure the user sees has a plain-language message (R-24); (7) a crash during recovery never causes a loop (SPEC-020-R-69).

**SPEC-901-R-79 Power loss.** The recording shim's replay (every prefix and every reordering of unflushed operations the OS's documented semantics allow) runs nightly on recorded sessions. The **real power-cut test** (SPEC-010 T-47: ≥ 200 cuts per platform and file system per release, including 0–5 s after reported success) runs at RELEASE and at the M03 gate, in virtual machines with the guest's write cache enabled and unflushed host writes discarded, or on a physical test machine if virtual machines prove unreliable (DN-28, `[owner]`: may cost money).

**SPEC-901-R-80 Damage trials.** The byte-level damage tests (SPEC-010 T-09: flip, truncate, delete parts, swap parts; SPEC-020-R-104: cut at every record boundary and every byte of the named records; SPEC-020-R-105: ≥ 100,000 random-damage trials per release) run as written; their pass criteria are their own (never crash or hang; never return a state that is not the oracle's for some prefix).

**SPEC-901-R-81 Environmental faults.** Disk full, read-only folder, folder deleted during save, removable drive unplugged, file held open by another process, cloud-sync locks, permission loss, a write that hangs for 30 s, a failing flush, and a crashing or hanging plug-in host (ARCH-R-21; ROADMAP M11: "a deliberately crashing test plug-in never takes the app down, and the document is untouched") are each a named test on both platforms.

**SPEC-901-R-82 Validation of the attackers.** The fault tools themselves MUST be shown to work: a deliberately unsafe save variant (writing in place without the temporary file, or replacing before flushing) built only for this test MUST be caught by the kill and power-loss suites (§9, T-901-03). A fault suite that cannot catch a known-bad implementation proves nothing.

### 5.13 Fuzzing of file readers and parsers
*Covers BENCH-T §3.5; SPEC-010 T-17, T-10; SPEC-020-R-111; SPEC-002 R-T19; ROADMAP M02 ("fuzzed command sequences") and M04 ("fuzzing of both parsers, 24 h with no crash") exit criteria; ARCH §8.11.*

**SPEC-901-R-83 Targets.** Each of the following MUST have a fuzz target (a function that takes a byte string and exercises the reader with it), owned by the module's specification:

| Target | Owner | Structure-aware generator |
|---|---|---|
| Native container (ZIP subset), manifest, every JSON part, migrations | SPEC-010 | mutations of C3/C4 files; JSON member dictionary from the SPEC-010 JSON Schema (R-23) |
| Subtrees and clipboard fragments | SPEC-010, SPEC-021 | from the subtree generator |
| `project.json`, library metadata, intent logs | SPEC-010 | JSON dictionary |
| Journal reader and recovery | SPEC-020 | record-level mutations (drop, duplicate, reorder, corrupt) |
| MusicXML (`.musicxml`, `.xml`) and compressed MusicXML (`.mxl`) | SPEC-012 | element and attribute dictionary built from the public MusicXML 4.0 schema; a grammar-based generator of valid-looking documents |
| Standard MIDI Files | SPEC-013 | chunk and event-level mutations |
| Chord-symbol, dynamic and tempo text parsers | SPEC-021 (R-144, R-157, R-158) | token dictionary from the grammar |
| **Command sequences** on a document | SPEC-021, SPEC-020 | bytes decoded into command IDs and parameters; checks the full validator after each command (ROADMAP M02) |
| SMuFL metadata and font loading (bundled and user-installed fonts) | SPEC-031 | JSON dictionary; font-table mutations |
| Preferences, workflow profiles, workspaces, engraving presets, style files, templates | SPEC-090, SPEC-092, SPEC-105, SPEC-038, SPEC-099 | JSON dictionary |
| Licence files and update manifests | SPEC-121, SPEC-122 | field-level mutations, signature edge cases |
| Report a Bug sanitizer | SPEC-101 | strings with paths, user names, tokens and canaries (checks nothing sensitive survives) |
| Script API boundary | SPEC-110 | random API call sequences from a script generator |
| Images for card pictures and score images (our handling of OS-decoded results; limits) | SPEC-010 | header mutations |

**SPEC-901-R-84 Harness convention.** Fuzz targets MUST use the common in-process entry-point convention understood by libFuzzer and AFL++ (a function receiving a pointer and a length), so that the same target runs under either engine, and under a plain **replay runner** on MSVC where an engine is unavailable `[confirm]` MSVC's fuzzing support. Targets build with the address and undefined-behaviour sanitizers. Each target sets limits from SPEC-002-R-130 (decompressed size, element counts, nesting depth) `[confirm]`.

**SPEC-901-R-85 What counts as a finding.** A crash; any sanitizer report; a hang (an input that takes longer than 1 s per MB of input, or 10 s in total `[confirm]`); memory above the target's limit; for readers with a writer, a failed **round-trip oracle** (if the input loads, then save → load MUST give a canonically equal document); and for any successfully loaded document, a full-validator failure (a reader must never produce an invalid model). *(0.4, R16; SPEC-012 review R12 m13, SPEC-013 review R13 M8.)* For the **MusicXML and `.mxl` and the Standard MIDI File targets**, "save → load" here means the **native** save → load of the imported document (SPEC-010), applied to every input that loads; a format-specific oracle (MusicXML music equivalence, SPEC-012 T-12-31; MIDI export → import idempotence, SPEC-013-R-125) MUST be applied only to documents inside that format's expressible subset. For MIDI this subset is decided by an **Appendix A predicate**: a test-side function, written in the test suite from SPEC-013 Appendix A.1 (not by calling the importer's own code), that says whether a loaded document lies inside the subset; documents outside it get the native and validator oracles only, so that they are not reported as findings.

**SPEC-901-R-86 Durations.** PR: replay of the target's whole saved corpus (seeds plus C6), no new fuzzing. NIGHTLY: rotating, at least 1 hour per target per week and 1 hour per night for targets whose code changed. MILESTONE: 24 hours per target in the milestone's scope with no finding (ROADMAP M04). RELEASE: 24 hours per target, all targets (BENCH-T §3.5; SPEC-010 T-17; SPEC-020-R-111). Continuous low-priority fuzzing where machine time allows `[confirm]` (BENCH-T §3.5).

**SPEC-901-R-87 Handling findings.** Every finding MUST be minimised, added to corpus tier C6 with a manifest entry (a finding from a C1-seeded run is C1-derived and follows R-154 instead; *0.2*), given a regression unit test, and fixed before the gate it blocks. Findings are grouped by crash signature; the result record reports the number of new and known signatures and the target's coverage, so that a target whose coverage has stopped growing is visible.

### 5.14 Performance and resource tests (reporting side)
*Covers APP-033, APP-148, APP-110 (test side); ARCH-R-44; BENCH-T §1, §3.7; SPEC-001-R-198, R-206; SPEC-002-R-175; SPEC-010 T-29, T-58; SPEC-020-R-99; SPEC-021-R-219, R-230.*

**SPEC-901-R-88** Performance budgets, the benchmark catalogue, measurement protocol, reference machines and regression thresholds are SPEC-900's (`[confirm]`, being written). This specification requires only that: benchmarks are tests with result records (§5.1); a budget is reported as met only when the benchmark ran on the named reference machine or document (a CI-runner result is a relative result, never a budget result: BENCH-T §1.2); a benchmark that did not run is "not measured", never "within budget"; comparisons with current Jubelle follow BT-R-01 in full, and rows that fail it go to the "not comparable" table; and the per-change relative gate uses instruction counts or CPU time (BENCH-T §3.7). The conflict between the 5 % threshold of BENCH-T §3.7 and the 10 % of SPEC-001-R-198 is left to SPEC-900 (Appendix C, X-02).

**SPEC-901-R-89 Memory and leaks.** Leak checking (the address sanitizer's leak checker) runs on every L1–L6 test nightly; B-MEM-2 and SPEC-002 R-T09 (50 open/close cycles return to baseline) nightly; SPEC-002 R-T10 (8-hour session) at RELEASE.

**SPEC-901-R-90 Real-time safety.** The RT-trap build plays the soak set for 1 hour **under load** (SPEC-002 §8), including every third-party DSP component listed as RT-safe, with 0 violations and 0 load-caused drop-outs (BENCH-T §3.7; SPEC-002 R-T07; *0.2, review R7 F-03*) nightly when audio code changed and at every milestone from M10; the trap's own self-test (deliberate allocation, lock and file I/O on the audio thread must be caught) runs in every NIGHTLY.

### 5.15 UI automation
*Covers APP-138, APP-040, FIL-040, BUG-020, BUG-004 (test side), APP-064; FB §H, §J, §P, §T, §AI; ROADMAP M12, M13, M19 exit criteria; ARCH-R-57, ARCH-R-62.*

The UI toolkit is not yet chosen (DN-01). The UI test design is therefore toolkit-neutral, relying on ARCH-R-57 (the application core — view models, command registry, profiles — is toolkit-neutral C++) and on the operating systems' accessibility interfaces.

**SPEC-901-R-91 Four UI test levels.**
- **U1, command layer (PR):** tests drive the command registry and view models headless. They cover every application command's enabled state, effect (through the engine) and undo label, every dialog's view-model validation, and every Properties row's "value / default / Use default" source display (FB §AD; ROADMAP M13).
- **U2, end to end (NIGHTLY):** tests drive the real application on Windows and macOS through the OS accessibility interfaces (Windows UI Automation; the macOS Accessibility API), as a user would: open, edit, save, close, reopen with the edit kept; save over an existing file; export PDF, MusicXML and MIDI and re-import; recover after a forced kill (FB §AI; ROADMAP M12); Report a Bug online and offline (ROADMAP M19). Because the same interfaces serve screen readers, U2 also checks that every control has an accessible name and role (accessibility smoke; SPEC-902 sets the level).
- **U3, visual (NIGHTLY):** every dialog and panel is opened at **100 %, 150 % and 200 %** display scaling, in the light, dark and high-contrast themes, on both platforms (FB §J, §R; APP-040; FIL-040). Checks: **no clipped or elided text** (every text element's required width and height fit its box, read from the toolkit's layout through the view-model layer or the accessibility tree); scroll areas where content can exceed the dialog; contrast of text against its background meets the level SPEC-902 sets (WCAG 2.2 ratio); and screenshots are saved for the review gallery.
- **U4, timing (NIGHTLY, environment-sensitive):** input-to-pixel latency, frame times and start-up, measured externally as SPEC-900 says.

**SPEC-901-R-92 "No command disappears"** (APP-138; FB §P, §T; ROADMAP M12, M19). A U1 test MUST compute, from the command registry and each workflow profile's menu, toolbar, palette, shortcut and command-search data, that **every command is reachable in every profile** by at least one path, has a plain-language name and a test, and that no menu has duplicate entries; U2 confirms a sample of paths in the running application on both platforms. A command reachable in no profile fails the PR gate.

**SPEC-901-R-93 Workspaces.** Workspace save, switch and restore are tested independently of the profile (ARCH-R-62).

**SPEC-901-R-94 No owner data in UI tests.** U2 and U3 run on C2, C3 and C4 documents only; the screenshot gallery never shows C1 content.

### 5.16 Installer, updater, licensing and coexistence tests
*Covers APP-064, COM-024, COM-025, COM-039 (test side); FB §AE, §Q, §U; BENCH-T §3.8; ROADMAP M12, M20 exit criteria; ARCH-R-45, ARCH-R-46.*

**SPEC-901-R-95 Clean machines.** Installer tests MUST run in virtual machines restored from clean snapshots for each supported OS version (DN-13: Windows 10 22H2 and Windows 11, 64-bit; macOS 13 and later on Apple silicon and Intel `[confirm]`), including: a standard (non-administrator) user; a user name and home path with non-ASCII characters; an offline machine; and, on Windows, an "N" edition without media components (ARCH note on video encoders) `[confirm]`.

**SPEC-901-R-96 Scenarios.** Clean install; first start; upgrade from the previous release (and the previous Testing build); rollback to the previous version ("Reinstall previous version"); uninstall **keeping** every score, project folder, backup and setting (COM-024; SPEC-010 T-45); reinstall; coexistence with the current Jubelle and with another notation program installed (APP-064).

**SPEC-901-R-97 Negative controls** (FB §AE). Each scenario MUST snapshot the file system (whole system drive, excluding volatile OS folders listed in the test), the Windows registry or macOS preference domains, file associations and start-menu or Launchpad entries **before and after**, and assert that every difference lies inside Jubelle Next's own locations (SPEC-010-R-05) and the documented OS entries; a control run that installs nothing MUST show no differences beyond the volatile list (proving the method detects nothing spurious), and a control run that deliberately writes into another program's folder MUST be caught.

**SPEC-901-R-98 Updater and release integrity** (FB §AE, §Y; COM-025; ROADMAP M20). A one-byte-damaged download, an altered checksum list, a wrong signature, a wrong host and a downgrade attempt MUST each be refused and the download deleted; a **packaging check** unpacks every installer and confirms that the updater holds the release public key and no other vendor's update addresses. Signing and notarisation checks run once certificates exist (DN-09).

**SPEC-901-R-99 Licence-state matrix** (ARCH-R-46). For each state (valid, expired within grace, expired, invalid, offline, clock rolled back), save, export and recovery MUST work; the test runs with the fake network and virtual clock.

### 5.17 Platform parity
*Covers REQ §10 ("Test both platforms throughout development"); BR §1; ARCH P6; ROADMAP §1 item 3, M21; SPEC-905 `[confirm]`.*

**SPEC-901-R-100** Every test in the register MUST run on **Windows x86-64 and macOS arm64**; tests of platform-specific code run on the platform they concern. A test that runs on only one of the two for any other reason MUST carry a recorded reason in the register, and appears in the parity report.

**SPEC-901-R-101 Parity report.** Every NIGHTLY and gate run MUST produce a per-test table: status on Windows, on macOS arm64 and (where run) on macOS x86-64 and Linux. A requirement is "verified on both platforms" only when its tests passed on both (SPEC-901-R-02). Linux results (engine and fuzzing convenience, ARCH-R-02) never stand in for Windows or macOS.

**SPEC-901-R-102 The x86-64 slice of the macOS universal build** MUST be tested: nightly under Apple's translation layer on Apple silicon `[confirm]` that this is representative for D1 and D2 outputs, and on a real Intel Mac before each release if one is available `[owner]` Q-901-09.

**SPEC-901-R-103 Cross-platform files.** Project files made on one platform MUST open on the other with everything intact (REQ §10; SPEC-010 T-23, T-55), tested in both directions in the NIGHTLY D1 comparison (R-31) and in the MILESTONE gate by copying real projects through an exFAT volume image and a synced folder.

---
### 5.18 The owner's hands-on checklists and judgement sessions
*Covers COM-043, COM-045; FB §U, §V, §AI, §AL; BENCH-T §5; ENG-101, APP-124, APP-125, PLY-016, PLY-128, PLY-138, ARR-073, CND-065; SPEC-021-R-226 (printed rhythm sheet); ROADMAP owner checks M01–M22.*

#### 5.18.1 The checklist format
**SPEC-901-R-104** Every test build given to the owner (and every milestone, including engine milestones before the application exists, ROADMAP §6) MUST come with a **hands-on checklist** in the owner's format (FB §AL; BENCH-T §5). The table has exactly these columns, in this order:

| # | Where to find it | What to do | What you should see | What would mean something is wrong | Pass / Fail | Notes |
|---|---|---|---|---|---|---|

- **#**: the item number; under it, in small text, the inventory ID(s) the item checks (e.g. "FIL-024") and, where it depends on an earlier item, "after test 3".
- **Where to find it**: the menu path, button or panel, in the words on screen.
- **What to do**: the actions in plain language, at most a few steps; naming the file to use ("your chart *Big Band 1* exported as MusicXML", or a file supplied with the build).
- **What you should see**: the expected result in musical and visual terms, with a number where one matters ("the first page appears in under a second").
- **What would mean something is wrong**: the concrete symptoms to look for.
- **Pass / Fail** and **Notes**: left empty for the owner.

**SPEC-901-R-105 Header and order.** Above the table, the checklist MUST give, in plain language: the build name and date; which files to install for Windows and Mac; what is new in this build; **what changed in things you already approved** (golden changes of SPEC-901-R-47, with before/after pictures or sound excerpts); roughly how long the checklist takes; and what to have ready. Items are ordered **critical work first** — create, save, reopen, compatibility — then the new features, then a **regression section** for earlier owner-approved features (BENCH-T §5; FB §AL).

**SPEC-901-R-106 The owner's kind of test** (FB §AI) MUST appear in every checklist where it applies: open, edit, save, close and reopen with the edit kept; save over an existing file; export (PDF, MusicXML, MIDI, audio as relevant) and re-import or open in the owner's usual player; a separate data folder; other notation programs left untouched; install and uninstall leave other programs alone (from M12).

**SPEC-901-R-107 Plain language only** (FB §U). Checklists MUST NOT ask the owner to run commands, edit files by hand, open developer tools, read logs or interpret technical output. Terms on the deny-list (R-24) are not used. If a check needs a technical step, it is done by the agents and its result shown to the owner as a picture, a PDF, a sound file or a sentence.

**SPEC-901-R-108 Size.** A checklist SHOULD take no more than about 60 minutes and hold no more than about 40 items `[owner]` Q-901-04; a larger milestone is split into themed sessions, each with its own critical-first ordering.

**SPEC-901-R-109 Only machine-verified items go to the owner.** An item MUST NOT appear on the owner's checklist until the automatic tests for the same requirements have passed on that build and platform (SPEC-901-R-02), so that the owner's time is not spent finding what a machine could find. If the owner is asked to look at something whose automatic tests did not run or did not pass, the item says so plainly ("this has not passed our automatic tests yet; we would like your first impression").

**SPEC-901-R-110 Recording results.** The owner's filled-in checklist (in whatever form it comes back: the document, a message, a screenshot) is stored verbatim in `reviews/` of the specification repository, with the build, date and platform — **except** material that shows the owner's own music (screenshots, pictures, recordings or excerpts of C1 scores): that is kept on the owner's machine or in an owner-approved private place, and only the text results (item numbers, Pass/Fail, the owner's words) are committed, unless the owner allows otherwise for that item (*0.2, review R7 F-01*). Each item's result is entered in the register's owner-result field against its inventory IDs (SPEC-901-R-16). A Fail opens an issue that cites the item. The owner's words are quoted, never paraphrased into a different meaning (SPEC-901-R-07).

**SPEC-901-R-111 Example** (illustrative; numbers follow ARCH §9.2):

| # | Where to find it | What to do | What you should see | What would mean something is wrong | Pass / Fail | Notes |
|---|---|---|---|---|---|---|
| 1<br><sub>FIL-024, FIL-016</sub> | File menu › Open… | Open your chart "Big Band 1" (the MusicXML you exported). Change the first trumpet note to a G. Choose File › Save, close the score, then open it again from File › Open Recent. | The first page appears in under a second. After reopening, the first trumpet note is a G. | A blank page for several seconds; the note is back to what it was; any message about a damaged file. | | |
| 2<br><sub>FIL-016; after test 1</sub> | (no menu) | With the score from test 1 open, add a dynamic, then close Jubelle Next with Task Manager (Windows) or Force Quit (Mac). Start Jubelle Next again. | A window offers to restore your unsaved changes to "Big Band 1"; choosing it shows the dynamic you added. | No offer appears; the dynamic is missing; the saved file has changed by itself. | | |
| 3<br><sub>ENG-001, BUG-002</sub> | View › Zoom | Zoom to 100 %, then 200 %, and print page 1 to PDF. | Noteheads, accidentals, clefs and dynamics have their normal proportions on screen and in the PDF. | Any symbol squashed, stretched, too small or too large. | | |

#### 5.18.2 Owner judgement sessions: listening and visual review
**SPEC-901-R-112** Where the inputs say "the owner's verdict decides" — swing feels (PLY-016, PLY-128; FB §Y), sound and balance (PLY-138; FB §AC), Big Band Harmony (ARR-073; BBH §1), the Big Band template on real music (APP-124, APP-125; FB §X), printed parts (ENG-101), the condensing visual review set (CND-065), the line-breaking choice (DN-20), the rhythm-notation sheet (SPEC-021-R-226) — there MUST be a **judgement session** with:
1. a material list (which scores, which excerpts, which settings), using C2, C3 or the owner's own C1 scores on the owner's machine;
2. for listening: renders of each variant as audio files, named neutrally ("Version X", "Version Y"); the owner's reference recordings are the owner's own and are never copied into any repository; an optional **blind A/B** order (randomised, revealed after the answers) `[owner]` Q-901-05;
3. for visual review: PDFs at print size, the same pages for each variant;
4. the questions in the checklist format, with an answer scale the owner can use quickly (e.g. *better / the same / worse*, plus notes) and room for free comments;
5. the machine measurements (swing ratios, onset offsets, levels, bars per system, collisions found) shown **after** the owner's verdict, never instead of it.

**SPEC-901-R-113 The verdict stands.** An owner Fail or "worse" in a judgement session MUST NOT be overruled or closed by measurements, goldens or agent opinion. It closes only by a later owner Pass on a new build. Goldens of a judged area become `owner-reviewed` only for the versions the owner accepted (R-38).

### 5.19 The test corpus
*Covers FIL-018, FIL-048, APP-148, ARR-073, CND-065; BR §3, §8; BT-R-02 to BT-R-06; BENCH-T §2; SPEC-001-R-189; LR-01, LR-06, LR-16.*

#### 5.19.1 Tiers
**SPEC-901-R-114** The corpus has these tiers (BENCH-T §2.2, extended with C7):

| Tier | Content | Where it lives | Committed? |
|---|---|---|---|
| **C1 Owner** | the owner's own scores (exported from current Jubelle as MusicXML, plus native files for equivalence path E1b), Noteflight exports | the owner's machine or an owner-controlled private location only | **never** (only manifest entries without titles) |
| **C2 Generated** | deterministic generator outputs: RD-1 to RD-4 (SPEC-001-R-189), ORCH-40×300, ORCH-39×285, BB-18×200, BB-18×40, BB-DENSE, PIANO-DENSE, PAGES-500, VOCAL-LYRICS, COND-STRESS, SWING-SET (BENCH-T §2.3), and SPEC-900's reference scores *(0.3, SPEC-900 v0.2 R-16; review R8 §3.3 item 5)*: BB-18×300, BB-18×2000, SQ-4×64, PAGES-1000, STRESS-100×1000 and PLUG-18; RD-2 and RD-3 are aliases of BB-18×200 and STRESS-100×1000 (R-119); the name ORCH-40×300-H is withdrawn and MUST NOT be used; the linked-passage overlays of R-163 (*0.4:* numbered R-162 in 0.3) | generator source and parameters committed; outputs regenerated on demand and cached by hash | generator and parameters only |
| **C3 Public domain, encoded by us** | public-domain works typeset by us (§5.19.3) | implementation repository | yes |
| **C4 Feature unit scores** | tiny hand-made scores, one feature each; one per notation item of the inventory (NOT-xxx) and per engraving rule (FB §S), proofread check (APP-155), condensing texture (CND-061) and repeat structure | implementation repository | yes |
| **C5 Format and journal history** | one native file per released format version (SPEC-010 T-06); one journal per released version (SPEC-020-R-110); synthetic "newer" files (SPEC-010 T-07) | implementation repository | yes |
| **C6 Adversarial** | malformed files, hostile packages (SPEC-010 T-10) and fuzz findings for every fuzz target | implementation repository | yes |
| **C7 Regression cases** | shrunk property-test failures and bug reproductions, as scenario scripts with their input documents | implementation repository | yes |

**SPEC-901-R-115 Every corpus item is authored by us, generated by us, or has a verified licence** (BT-R-02, BT-R-05). The admissible sources are a **closed list**:
1. scores written for the tests by the implementers or specification agents (C4, C7), recorded with the authoring session;
2. outputs of our own generator (C2);
3. public-domain works **typeset by us** from public-domain reading sources (C3, §5.19.3);
4. third-party *encodings* of public-domain works, **only if the owner approves this source class** (`[owner]` Q-901-08; until then, none): the work itself satisfies R-118; the file carries a CC0 dedication (or, only if the owner also approves it, CC-BY 4.0 with the attribution recorded); and it does not come from a forbidden source (R-116). Admitted only to the import-robustness subset of C3, never as a golden that defines engraving (*0.2, review R7 F-11*);
5. example files contained in the public MusicXML 4.0 specification, as parser inputs only, subject to LR-06 `[confirm]`;
6. the owner's own scores (C1), under §5.19.4.

**SPEC-901-R-116 Forbidden sources** (never admitted, at any tier, even temporarily or locally):
- any file from the distribution, installer, repository, demo folder, template set, style set, test suite or sample collection of **MuseScore or any other notation program** (Dorico, Sibelius, Finale, LilyPond, Verovio, Noteflight, …), including test suites published by such projects;
- any file downloaded from a notation vendor's score-sharing site;
- any corpus, collection or data set curated, sponsored or published by a notation program's vendor or project, wherever it is hosted (for example a mirror on a general code-hosting site) (*0.2, review R7 F-11*);
- any file in a notation program's native format, from any source (the owner's own native files are C1, not corpus material for other tiers);
- any PDF or image engraved by a notation program and presented as an "edition" (it is a modern edition; R-118);
- any SoundFont or sample set supplied with MuseScore or the current Jubelle (DEPENDENCIES R-07);
- any file whose licence or origin cannot be documented;
- any file generated *from* a forbidden source (e.g. a MusicXML export of a MuseScore demo score);
- the legacy Jubelle templates (FB §AJ: "every template must be authored anew").
The owner's own scores exported from the current Jubelle are **not** forbidden (they are the owner's music) but are C1 and private.

#### 5.19.2 Manifest
**SPEC-901-R-117** Every corpus item MUST have a manifest entry (BT-R-03, extended):
- **ID** (stable; e.g. `C3-0007`, `C2-ORCH-40x300`, `C2-RD-1`) and **version**;
- **origin class** (owner / generated / authored-by-us / public-domain-encoded-by-us / third-party-licensed / standard-example / fuzz-found / regression);
- **source and evidence**: the authoring session; or the generator version and seed; or, for public domain, the work, composer and dates, the reading source (edition, publisher, year) and where it can be seen, and the public-domain basis (R-118); or, for a third-party file, the URL, retrieval date, licence (SPDX identifier) and a copy of the licence text;
- **private flag** (C1: no title, no composer, no file name; only an opaque ID chosen by the owner or a hash);
- **size metrics**: players, staves, bars, events, notes, pages at the reference style;
- **feature tags** (e.g. `tuplets-nested`, `lyrics-3-verses`, `cross-staff`, `swing`, `drums`, `condensing-pairs`, `linked-passages`, `transposing`, `big-band`);
- **goldens attached** (kinds and IDs) and the determinism classes they use;
- **SHA-256** of the file (or, for C2, of the generator output);
- the corpus version in which it was added.
A PR check MUST reject a corpus item without a complete entry, or with evidence missing for its origin class.

**SPEC-901-R-118 Public-domain basis** (conservative; `[confirm]` LR review, Q-901-07). A work is admitted to C3 only if **both**: (a) it was first published in the United States, or anywhere, before 1 January 1931 (so that it is in the public domain in the United States in 2026, the owner's jurisdiction), **and** (b) its composer (and any arranger, lyricist, lyric translator or editor whose contribution is encoded, *0.2, review R7 F-11*) died before 1 January 1956 (life plus 70 years, so that it is also in the public domain in most other countries where Jubelle may be sold or tested). The **reading source** must itself be a public-domain edition (published before 1931); modern editions are not used even as reading sources, because editorial additions may carry their own rights (BT-R-05); this includes recently typeset PDFs offered as public-domain editions. Scans of pre-1931 printed editions are acceptable reading sources. Each item records the dates that satisfy (a) and (b).

**SPEC-901-R-119 Reference documents: one name, one document** (*0.2, review R7 F-08: v0.1 declared RD-1 and ORCH-40×300 distinct, while SPEC-900 v0.1 makes them one document*). The corpus does not decide sizes. Every generated reference document MUST have **one canonical ID** fixed by SPEC-900 (generator version, parameters, seed; SPEC-900-R-16, R-18, Reviewed (agent) in v0.2); every other name used for it in any document (e.g. RD-1, ORCH-40×300) is recorded as an **alias** in its manifest entry; and every result record names the canonical ID and the generator version, never an alias alone. If SPEC-900 keeps two documents (e.g. ORCH-40×300 and ORCH-40×300-H), they are two C2 items with two canonical IDs (Appendix C, X-01). *(0.3, A-XREF-1; SPEC-900 review R8 §3.3 item 5.)* As settled by SPEC-900 v0.2: **RD-1 and ORCH-40×300 are two C2 items** with two canonical IDs (≈ 60 000 and ≈ 150 000 events); **RD-2 and RD-3 are aliases** of BB-18×200 and STRESS-100×1000 and are recorded as aliases in those items' manifest entries, not as separate items; the name ORCH-40×300-H is withdrawn (its parameters are ORCH-40×300's) and MUST NOT be reused.

#### 5.19.3 Typesetting public-domain music ourselves
**SPEC-901-R-120** C3 items MUST be entered by us through our own tools (a scenario script or G1 dump written by hand, or note input in Jubelle Next once it exists), reading from the public-domain source, and checked against it bar by bar by a second reader (an agent session or the owner, if willing). The initial selection SHOULD cover (proposals, each `[confirm]` per work by the curation task, BENCH-T §6 Q3): Bach chorales (four-part vocal writing, figured bass); a Haydn or Mozart string quartet movement (chamber layout); Chopin and Schumann piano pieces (dense piano, pedal, cross-staff); a movement of a Beethoven or Brahms symphony (full orchestra, transposing instruments); Schubert songs (voice and piano, lyrics in German); Joplin rags (syncopation, early popular style); early jazz and band compositions published before 1931 (swing material in our own big-band arrangement written for the tests, which is then C4 authored-by-us, not public domain); a hymn with several verses (lyrics); a march (repeats, D.C., trio). Arrangements made by us for the tests (e.g. a big-band setting of a public-domain melody) are C4 authored-by-us.

#### 5.19.4 The owner's private scores
**SPEC-901-R-121 Private by construction** (BT-R-04, refined). C1 files:
1. are kept only on the owner's machine or a private location the owner controls;
2. are **never** committed to any repository, attached to an issue, uploaded to CI, sent to any online service (including file-sharing, issue trackers and AI services), or placed in a test artefact, screenshot gallery, log, crash report or diagnostics bundle;
3. are used only for the uses the owner has permitted **in writing**, per score or per set and per use (for example: "local benchmarks", "local automatic regression runs", "hands-on checks", "the compatibility campaign"), recorded in `DECISIONS.md` with the date; the default, until the owner says otherwise, is **hands-on checks and the compatibility campaign only** (BENCH-T §6 Q4, `[owner]` Q-901-02);
4. are opened only by Jubelle Next builds and our test tools **running on the owner's machine**, in one of the ways R-156 permits; results leave the machine only as numbers, counts and opaque IDs (timings, page counts, import-report counts by kind, pass/fail), never as music, titles, names, images or excerpts;
5. may be shown to an AI session (for example to diagnose an import problem) only if the owner explicitly allows it for that file and that session `[owner]` Q-901-03.
The owner's "*I Just Might*" chart, which the owner asked to have copied rather than changed (OM 17:31), is C1: tools only ever read a copy, and its derived template is a product asset (SPEC-099) holding no music.

**SPEC-901-R-122 Enforcement.** A PR check MUST fail when a file whose SHA-256 is on the C1 hash list (kept on the owner's machine and, as hashes only, in the repository) or a file carrying the C1-derived marker of R-154 appears in a commit; private **name** patterns (which would reveal titles) are kept **only on the owner's machine** and enforced there by a local pre-commit check of every repository clone on that machine (*0.2, review R7 F-01*); the log-privacy canary test of SPEC-002 R-T13 runs with canary scores standing in for C1, so that no music text can leak through logs.

#### 5.19.5 Corpus size targets
**SPEC-901-R-123** By the end of the milestone that implements each area: C4 holds at least one score per NOT-xxx inventory item in scope, per FB §S engraving rule, per proofread check (APP-155: one score with known problems per check, and one clean score with zero findings), per condensing texture and boundary case (CND-061), per repeat structure, and per command family of SPEC-021-R-221; C3 holds at least 20 works by M06 and 50 by M22 `[confirm]`, plus, by M02, the **spelling sub-corpus** `C3-spelling` of SPEC-021-R-220 (c) and R-227 (≥ 20,000 notes of public-domain common-practice and jazz melodies, entered by us from pre-1931 editions under R-118 and R-120; *0.2, review R7 m5*); C5 grows by one file and one journal per released version.

### 5.20 Coverage expectations
*Covers FIL-018; SPEC-020-R-102; SPEC-021-R-220 (d), R-222.*

**SPEC-901-R-124 Requirement coverage** is the primary measure: 100 % of requirement IDs in implemented areas mapped to at least one active test that ran in the gate (§5.3). It is a gate at PR (mapping) and MILESTONE (executed).

**SPEC-901-R-125 Behaviour coverage** (gates at PR): every command ID exercised by the property tests (SPEC-020-R-102, SPEC-021-R-222); every error code and failure path covered by a message test (SPEC-021-R-220 (d)); every invariant with a negative test (R-23); every fuzz target's corpus replayed.

**SPEC-901-R-126 Code coverage** is measured nightly (line and branch, source-based instrumentation) and reported per module. Expected levels (`[confirm]` after M02 measurements): engine modules `core`, `model`, `edit`, `persist`, `interchange` ≥ 90 % of lines and ≥ 80 % of branches; other engine modules ≥ 85 % lines; `app` core (toolkit-neutral) ≥ 75 % lines; toolkit adapter code measured, not gated. A drop of more than 1 percentage point in a module's line coverage fails the NIGHTLY report unless the change note explains it. Code coverage is never a target in itself: a test written only to raise coverage, with no assertion about a requirement, is not accepted.

**SPEC-901-R-127 Test strength.** Mutation testing (DeMillo, Lipton and Sayward) SHOULD be run on a sample of the `model`, `edit` and `persist` modules at each milestone: small deliberate faults are inserted in the code, and the share caught by the suite is reported (target ≥ 85 % of non-equivalent mutants killed `[confirm]`). Surviving mutants in critical code (saving, recovery, undo) are reviewed and either killed by a new test or explained.

### 5.21 Flaky tests and quarantine
*Covers COM-045 (tests never weakened); FB §U.*

**SPEC-901-R-128 Deterministic tests may not be flaky.** A test of an L1–L10 layer that is not labelled environment-sensitive MUST give the same result every time on the same build (D1/D2 and §5.4.3). If it does not, that is a **defect** (in the product or the test), handled with the priority of a failing test.

**SPEC-901-R-129 Retries.** Automatic retry is allowed **only** for environment-sensitive tests (U2–U4 UI tests, real audio devices, installers in VMs, wall-clock performance), at most **2** retries, and every attempt is recorded. A test that needed a retry is reported as "passed after retry" (counted separately), and three such results in 30 days put the test in quarantine. A non-environment-sensitive test is never retried to obtain a pass.

**SPEC-901-R-130 Quarantine.** A flaky test MAY be quarantined only with: an issue describing the observed failures, a named owner (agent role or person), and a deadline of **10 working days**. While quarantined it **still runs** in every tier and its results are reported separately (`quarantined-passed`/`quarantined-failed`); the requirements it covers are reported as **not verified** unless other active tests cover them (SPEC-901-R-02 item 4). At the deadline the test is either fixed and restored, or its requirement is re-covered by a new test, or the quarantine is extended once by a recorded decision.

**SPEC-901-R-131 Bounds.** At most 1 % of tests (and at most 20 tests) may be quarantined at once; a MILESTONE gate MUST NOT pass while any quarantined test covers one of that milestone's exit criteria.

**SPEC-901-R-132 No timing in functional assertions.** Assertions in functional tests MUST NOT depend on elapsed time, sleeps, or the order in which concurrent work completes (use the virtual clock and deterministic executor, R-19). Timeouts are allowed only as a safety net that reports `error`, set to at least 10× the expected duration.

### 5.22 CI tiers, gates and budget
*Covers FB §V (budget), §U; BENCH-T §3.7, §4; ARCH §12.2 ("CI: lean"); ARCH-R-59, ARCH-R-60; ROADMAP §1 items 2, 3, 7; DN-16, DN-28.*

**SPEC-901-R-133 Tiers.**

| Tier | When and where | Contents | Pass rule |
|---|---|---|---|
| **LOCAL** | a developer's or agent's machine, any time | any subset | informational; results labelled LOCAL with the machine (Linux results are Linux results) |
| **PR** | every change, before merge; Windows and macOS (CI); Linux optional | build of the Test flavour on both platforms (other flavours compile-checked; each flavour's own suite runs nightly, R-157); L1, L2; L3 and L4 at PR counts; L5; L6 and L7–L8 **text** goldens; fuzz corpus replay (L10); U1 (L13); L18 build, provenance and register checks; relative performance gate (instruction counts, SPEC-900) | every test `passed` on both platforms; no unexplained golden change; completeness check (R-15) green |
| **NIGHTLY** | every night with changes, on the self-hosted or owner-approved machine(s) `[owner]` Q-901-01 | everything in PR; sanitizer builds (ASan+UBSan, TSan); L3/L4 at nightly counts; D1 cross-platform comparison (R-31); single-threaded suite; image, PDF, audio and video goldens; fault-injection subset and power-loss replay; fuzzing rotation; U2, U3, U4; leak checks; RT-trap self-test (and soak when audio changed); wall-clock benchmarks against budgets (SPEC-900); coverage report; parity report | failures open issues the next morning; a budget miss opens a blocking issue (BENCH-T §3.7) |
| **MILESTONE** | at each milestone's "built and tested" point (BENCH-T §4) | everything in NIGHTLY with no result reuse (R-05); full fault-injection campaign for the milestone's operations (≥ 10,000 kills); 24 h fuzzing per in-scope target; the milestone's exit criteria (ROADMAP §2) as named tests; installer tests from M12; similarity scan (ARCH-R-60) and provenance completeness (ARCH-R-59); the owner checklist prepared (R-104) | all of BENCH-T §4 items 1–4; then the owner's checklist; "done" only after the owner confirms |
| **RELEASE** | before every Testing or Stable release | everything in MILESTONE for all areas; 24 h fuzzing of all targets; real power-cut test (R-79); ≥ 100,000 journal damage trials; long-session test (SPEC-002 R-T10); full installer and updater matrix; platform parity checklist (SPEC-905); compatibility campaign before M22 | all pass; **no release is published until the Windows build has passed verification and the owner has approved it** (COM-039; FB §U) |
| **OWNER** | when the owner has time | hands-on checklist; judgement sessions | the owner's verdict |

**SPEC-901-R-134 Budget** (FB §V; BR §10, §12; ARCH §12.2). No paid CI minutes, paid storage (e.g. Git Large File Storage beyond a free quota) or test hardware MAY be used without the owner's recorded approval. Until approved, PR runs use the free allowance of the hosting service (`[confirm]` its current terms for private repositories, including the higher rate charged for macOS minutes), and NIGHTLY, MILESTONE and RELEASE suites run on machines the owner provides or approves (DN-16 "self-hosted test machine vs paid CI"; DN-28 power-cut machine). If no Windows or macOS machine is available for a tier, its tests are reported `not run` on that platform — never replaced by Linux results.

**SPEC-901-R-135 Time budget.** The PR tier SHOULD finish within **30 minutes** of wall time per platform and NIGHTLY within **10 hours** `[confirm]` after M02 measurements; when PR grows past its budget, tests move to NIGHTLY only by the recorded decision of R-27, never by deleting them.

**SPEC-901-R-136 Morning report.** After each NIGHTLY, a short report MUST be produced: counts per tier and platform (R-04), new failures with their musical location or file, golden changes awaiting review, quarantine list, fuzz findings, budget misses. The owner receives a plain-language summary only at milestones and on request.

### 5.23 Build checks and static tooling
*Answers SPEC-002 C-10 `[confirm]`. Covers ARCH-R-01, ARCH-R-26, ARCH-R-59, ARCH-R-60; SPEC-002 R-T16, R-118, R-121; SPEC-010 T-56.*

**SPEC-901-R-137** The L18 checks MUST run at PR and fail the build when:
1. **layering** (ARCH-R-01): an engine module (L0–L5, `arrange`, `analysis`) or `scripting` includes or links the UI toolkit, or anything includes `app` from below — checked from the build graph and from include directives;
2. **banned functions in D1 code** (ARCH-R-26; SPEC-002-R-118, R-121, R-122): platform mathematics-library transcendental functions, the C library's `rand` and OS random sources, wall-clock reads, thread creation or priority changes outside the runtime — checked by symbol references in the engine's object files against an allowlist per module, plus a source-level check;
3. **iteration over unordered containers** in D1 modules: a static-analysis rule flags range iteration over hash containers; each use must be on an allowlist with a reason (e.g. the results are sorted before use) (SPEC-002-R-116);
4. **compiler flags** (ARCH-R-26; SPEC-002-R-118): no fast-math, no reassociation, floating-point contraction off on every engine target and toolchain (`[confirm]` the exact MSVC and Clang flags in SPEC-002);
5. **result values and exceptions** (SPEC-002-R-76, R-78): result types are marked so that ignoring them is a compiler error with warnings treated as errors; public engine headers' functions are `noexcept` or documented as reporting allocation failure — checked by a script over the public headers using the compiler's own front-end tooling;
6. **error codes and messages**: duplicated or missing codes or message keys; message keys missing from the G12 snapshot;
7. **test doubles in shipped binaries** (R-21);
8. **provenance and register** (ARCH-R-59; *0.4, R16; SPEC-906 review R11 C-906-16:* the provenance checks PV-01 to PV-18 of SPEC-906, which define this item in detail): a module without a provenance record, citing a specification not in `Reviewed (agent)` or `Approved (owner)` status, or linking a dependency not in `DEPENDENCIES.md`; the register completeness check (R-15);
9. **C1 privacy** (R-122);
10. **dependencies**: every linked third-party component is pinned with its SHA-256 and registered (ARCH §12.2; SPEC-010 T-56 for image codecs);
11. **log parameters** (SPEC-002 R-T16): a log call whose parameter type is not on the allowed list (*0.2, review R7 F-03*).

**SPEC-901-R-138 Similarity scan.** The similarity scan (ARCH-R-60) is owned by SPEC-906; this specification only places it in the MILESTONE and RELEASE gates. Its result is reported as "no match", "matches under review" or "not run" (*0.4, R16; R11 C-906-16:* the outcomes of SPEC-906-R-97); a milestone cannot pass with "not run", nor with "matches under review" (ARCH-R-60; BENCH-T §4 item 3; *0.2, review R7 m8*).

### 5.24 Test-tool dependencies
*Covers DEPENDENCIES.md policy items 1, 4 and 5.*

**SPEC-901-R-139** All test tools are **build-time only, not shipped**, and MUST be registered in `DEPENDENCIES.md` before use, with the licence file of the pinned version checked. Candidates (licences as published, each `[confirm]` by the coordinator against the pinned version):

| Tool | Purpose | Licence (as published) | Note |
|---|---|---|---|
| GoogleTest **or** Catch2 (D-03) | unit tests | BSD-3-Clause / BSL-1.0 | choose one |
| RapidCheck | property-based tests with shrinking | BSD-2-Clause (per ARCH §12.2, checked by R2) | or our own small generator framework |
| libFuzzer (LLVM project) | coverage-guided fuzzing | Apache-2.0 with LLVM exception | in maintenance mode upstream `[confirm]`; targets stay engine-neutral (R-84) |
| AFL++ | coverage-guided fuzzing | Apache-2.0 | alternative engine for the same targets |
| Compiler sanitizers (Clang, MSVC) | ASan, UBSan, TSan, leak checking | part of the toolchains | |
| Clang tooling (clang-tidy, clang-query, source-based coverage) | static checks of R-137; coverage | Apache-2.0 with LLVM exception | |
| A PDF rasteriser for tests: PDFium **or** the platforms' own PDF renderers (Windows.Data.Pdf, PDFKit) | G4g PDF path, G9 | PDFium: BSD-3-Clause `[confirm]`; OS components | not shipped |
| qpdf | structural PDF checks (G9) | Apache-2.0 `[confirm]` | |
| veraPDF | PDF/A validation, only if PDF/A is wanted (ROADMAP M05 `[confirm]`) | GPL-3.0+ or MPL-2.0 (dual) | MPL-2.0 needs owner approval (policy item 2); avoid unless PDF/A is required |
| Python | test scripts, report generation | PSF License | build-time |
| Virtualisation: Hyper-V (Windows), Apple's Virtualization framework (macOS) | installer and power-cut tests | OS features | **may cost money** (R-160): Hyper-V is not available on every Windows edition `[confirm]`; each Windows guest needs a licence or a time-limited evaluation image `[confirm]`; Apple's licence terms limit macOS virtual machines to Apple hardware `[confirm]` |
| OS accessibility interfaces (UI Automation; macOS Accessibility API) | U2 | OS | if Qt is chosen (DN-01), its test library falls under the Qt licence decision |

**SPEC-901-R-140 Own implementations from the literature.** The image comparator (§5.11, SSIM after Wang et al.; erosion), the loudness and true-peak meter (ITU-R BS.1770), the onset detector (Bello et al.), the MusicXML normaliser (§5.10.7), the G1–G12 printers and parsers, and the fault shims MUST be written by us from the cited public descriptions, not taken from other notation or audio programs.

### 5.25 Owner privacy in practice, costs and claims (added in 0.2, review R7)
*Covers BT-R-04 (refined), FB §U, §V; BR §10, §12; OM 17:31, 18:18; COM-043, COM-045; SPEC-002 R-T07, R-T13, R-91, R-185; SPEC-900-R-17. Added by review R7 (findings F-01 to F-05, F-09 to F-12).*

**SPEC-901-R-154 C1-derived material is C1 ("taint").** Anything produced from a C1 file — a minimised or shrunk case, a fuzz finding, a bug reproduction, a dump, a golden, an image, a diff report, a log or failure message giving musical locations, a recording, an excerpt — MUST be treated as C1 under R-121: it stays on the owner's machine (or an owner-approved private place), carries a **C1-derived marker** in its file metadata or manifest entry, and leaves only (a) as numbers, counts and opaque IDs, or (b) with the owner's written permission for that item and that use, recorded in `DECISIONS.md`. A regression case for the repository MUST be **re-authored**: a person or agent who has seen only a plain description of the fault (e.g. "a tuplet of 5 inside a tuplet of 3 across a meter change loses a tie"), not the owner's music, writes a new C4 or C7 item from scratch, and its manifest records "re-authored from a description of a C1 finding". Tools MUST NOT copy a C1 file or C1-derived material into a committed tier automatically.

**SPEC-901-R-155 C1 runs write privately and summarise separately.** A test run that opens C1 files MUST write its full outputs (records with musical locations, logs, dumps, diff reports, images) only to a private folder on the owner's machine, and MUST produce, as a separate file, a **redacted summary** containing only test IDs, opaque item IDs, statuses, counts by kind and timings. Only the redacted summary may enter a result record outside the owner's machine, a report to agents or a repository. The redaction is done by the tool, not by the reader of the output.

**SPEC-901-R-156 Who runs C1 work.** Because the owner does not run commands (FB §U; R-107), C1 work MUST run in one of two ways, the way and its scope recorded per use in `DECISIONS.md` with the date:
- **(A) owner-started:** a plain-language action in a Jubelle Next test build (e.g. "Check my scores…") that the owner starts, choosing the files; it produces the R-155 summary for the owner to pass on;
- **(B) agent-operated:** an agent session runs the tools on the owner's machine (or in a place the owner approves) only with the owner's written permission naming the files or set, the use, and whether the session may see anything beyond the redacted summary (R-121 item 5).
ROADMAP owner checks that use the owner's charts (M04 import reports; M06 and M07 PDFs of the owner's charts; M08 the Big Band score from one of the owner's charts; M09 renders of the owner's swing charts; M15 and M21 the owner's largest scores) need this permission before they are prepared `[owner]` Q-901-11. Until it is given, those items are prepared with C2–C4 material and marked "not yet run on your scores".

**SPEC-901-R-157 Every build flavour is tested** (SPEC-002-R-91, R-T29). Each flavour of SPEC-002-R-91 MUST run its assigned suite on Windows and macOS at least NIGHTLY: Test (the full suite, also at PR); the Sanitizer variants (R-30); Single-threaded (R-32); RT-trap (R-90); Debug (the L1, L2 and L6 suites); Release and Release-checked (the D1 comparison of R-31, the canary scenarios of SPEC-002 R-T13 with detailed logging on, and the L13 U2 flows). At PR, flavours other than Test are at least compiled. A flavour that did not run is `not run` for its tests.

**SPEC-901-R-158 Canonical comparison forms** (SPEC-002-R-185). Every D1 or D2 comparison (R-31, R-42, R-71, SPEC-002 R-T04 and R-T11, SPEC-010 T-03) MUST compare the outputs' **canonical comparison forms** as their owning specifications define them, using one shared implementation in the test tree. Only the fields on SPEC-002-R-185's closed list (wall-clock times, journal session IDs and other OS-random identifiers, save stamps, the native thumbnail part, PDF metadata that must vary) may be removed or replaced; a comparison that excludes anything else is a weakening (R-09). Golden text dumps (G1–G12) contain none of those fields and are compared as text.

**SPEC-901-R-159 Feature-coverage documents and RD-4 are defined here** (SPEC-900-R-17; *review R7 F-09*). The generated feature documents BB-DENSE, PIANO-DENSE, VOCAL-LYRICS, COND-STRESS and SWING-SET, and RD-4, MUST each be defined by a committed generator parameter file with at least the content of BENCH-T §2.3 and SPEC-001-R-189: BB-DENSE (sax soli in sixteenths, brass shouts with accents, falls and doits, drum fills, comping slashes); PIANO-DENSE (200 bars of dense chords, cross-staff beams, pedal); VOCAL-LYRICS (SATB, three verses); COND-STRESS (woodwind and brass pairs and quartets with every condensing texture and boundary case of CR); SWING-SET (swing charts at 80, 120, 160, 200 and 240 bpm); RD-4 (4-level nested tuplets with ratios up to 13:8, every note value, grace groups). A manifest test checks each document's feature tags against its definition. Exact parameters are written with the generator in M01 `[confirm]`. The performance-sized documents (sizes, seeds, ensembles) remain SPEC-900's.

**SPEC-901-R-163 Linked-passage overlays ("RD-1 + links")** *(added in 0.3, A-XREF-1, as "R-162", which duplicated R-162 "Claims cite runs"; renumbered R-163 in 0.4, review R16 A-01 and R11 m2; SPEC-141 review R10 m13; SPEC-141-R-90 to R-94; SPEC-900 PB-156 to PB-160).* The documents that SPEC-141's targets call "RD-1 + links" MUST be generated as **overlays**: a base document generated by SPEC-900 (unchanged, same seed), to which a deterministic list of `link.create` commands with start option `keep` (SPEC-141-R-23: linking changes no music) is applied, so that the overlay's music is canonically equal to the base's. An overlay is named **‹base›+L‹n›×‹f›×‹b›**: n groups, each with one leader and f followers, every passage b bars long. Proposed placement (to be fixed with the generator at M01 `[confirm]` with SPEC-141): slots are enumerated with the voice (1 to 8) as the outermost loop, bar windows of b bars starting at bar 9 as the middle loop (bars 1–8 stay free of passages, so that a command touching no passage can be measured, SPEC-141-R-90), and blocks of f + 1 consecutive staves from the top as the innermost loop; each slot holds one group whose leader is the block's first staff and whose followers are the others, at the same bars and voice; categories all five, pitch relation `independent` (SPEC-001-R-131's stored value, SPEC-141's "own pitches"; *0.4, R16 A-02:* 0.3 wrote `own`); if n groups do not fit, the generator fails rather than placing fewer. Overlays needed now: **RD-1+L500×3×16** (SPEC-141-R-91, R-92, R-94) and **RD-1+L1000×3×16** (SPEC-141-R-90; SPEC-141 states only the group count, so f = 3 and b = 16 are proposed `[confirm]` with SPEC-141), and, for R-93, an overlay of BB-18×200 with 50 passages that all lie on one page of the full score (its parameters and placement are chosen at M06, when page content is known `[confirm]`). Each overlay is a C2 item with its own manifest entry naming its base's canonical ID, n, f, b and the placement version; its result records name the overlay's ID (R-119).

**SPEC-901-R-160 Cost register; no spending without the owner** (BR §10, §12; FB §V; OM 18:18; *review R7 F-10*). Every test resource that may cost money or needs a sign-up MUST be listed in a **cost register** (in `DECISIONS.md` via DN-16, DN-28 and Q-901-12) and used only after the owner's recorded approval. It includes at least: hosted CI minutes beyond a free allowance (macOS minutes are charged at a multiple of Linux and Windows minutes `[confirm]`; whether self-hosted runners on private repositories incur any platform charge `[confirm]`); paid storage such as Git Large File Storage (Q-901-06); Windows licences or evaluation images for test virtual machines (R-95, R-79); a Windows edition that provides Hyper-V; a Mac to host macOS virtual machines; an Intel Mac (R-102); a physical power-cut machine (DN-28); an online cloud-sync account (R-103, SPEC-010 T-23, ROADMAP M03); code-signing certificates and Apple Developer membership (DN-09). Rules: the hosting account's spending limit stays at **zero**; when a free allowance is used up, the affected runs are reported `not run` (never paid overage, never Linux substitutes, R-134); a test that needs an unapproved resource is `skipped` with the reason "needs owner approval: <item>"; a cloud-sync test uses only C2–C4 data and an owner-approved account, otherwise a local simulation of sync-client locks, and its record says which.

**SPEC-901-R-161 No recreation of other programs' test material** (CLEANROOM §2; SPEC-000 §4; LR-03; *review R7 F-11*). C4 and C7 items, generator parameters and scenario scripts MUST be authored from the owning specifications, the inventory and public music literature. Authors MUST NOT reproduce from memory, paraphrase or mirror the files, file lists, case names or numbering of any notation program's demo scores, templates or test suites (including test suites published for MusicXML by notation projects). Corpus item IDs follow R-117's own scheme. Reviewers of corpus additions check this (R-117; T-901-10).

**SPEC-901-R-162 Claims cite runs** (R-02; COM-043; *review R7 F-12*). Any claim of the kinds R-02 lists ("passed", "verified", "tested", "working", "compatible", "fixed", "done", "complete", or equivalents) in `PROGRESS.md`, a milestone report, release notes, a checklist header or a message to the owner MUST cite the run ID(s) or the status-audit snapshot (R-16) that supports it, or else use the wording of R-02 ("not run", "built but not tested", "awaiting your hands-on test"). A PR-tier check in the implementation repository, and a coordinator check before `PROGRESS.md` is committed in the specification repository, MUST flag claim words without a run ID; the reviewer of a milestone report checks a random sample of at least five citations against the records.

---
## 6. Invariants of the test system
These hold for the test system at every merged commit; each is checked automatically (§9).

- **SPEC-901-INV-01 Traceability.** Every requirement ID of an implemented area maps to at least one active test, and every test maps to at least one existing requirement ID (R-15).
- **SPEC-901-INV-02 Evidence.** Every claim of "passed" in any generated report is backed by result records of the same build (or of a hash-identical reuse, R-05) on each platform named (R-02).
- **SPEC-901-INV-03 Golden provenance.** Every golden has a kind, a format version, the corpus item version, the blessing commit and a change note for its last change (R-38 to R-45).
- **SPEC-901-INV-04 Corpus provenance.** Every corpus item has a complete manifest entry with evidence for its origin class; no item comes from a forbidden source (R-115 to R-117).
- **SPEC-901-INV-05 Owner privacy.** No C1 file, title or musical content exists in any repository, CI artefact, log or report (R-121, R-122).
- **SPEC-901-INV-06 Shipped binaries are clean.** No test double, test hook or test-only code path is present in Release or Release-checked binaries (R-21).
- **SPEC-901-INV-07 Quarantine bounded.** At most 1 % of tests (≤ 20) are quarantined; each has an issue, an owner and a deadline (R-130, R-131).
- **SPEC-901-INV-08 Owner results untouched.** Every owner Pass/Fail in the register was entered from an owner document stored in `reviews/` (or, for material showing the owner's music, from the owner's private copy referenced there) (R-07, R-110).
- **SPEC-901-INV-09 No C1-derived material in shared places** (*0.2*). No committed file, CI artefact or report outside the owner's machine carries the C1-derived marker or C1 musical content without a recorded owner permission (R-154, R-155).
- **SPEC-901-INV-10 Claims are backed** (*0.2*). Every R-02 claim word in `PROGRESS.md` and in generated or committed reports cites a run ID or a status-audit snapshot (R-162).

## 7. Operations and behaviours (workflows, including errors)

### 7.1 Adding, changing or retiring a test
1. Add the test with its register entry (R-13); map it to requirement IDs; set its layer, tiers, platforms and corpus items.
2. Changing an assertion, a count, a tolerance or an expected value follows R-09; the PR check looks for a change note when a test file's expected values or a tolerance constant change.
3. Retiring a test needs a reason and a statement of the coverage that remains; the completeness check (R-15) still passes. **Error:** retiring the last test of a requirement in force is rejected.

### 7.2 Running and reporting
1. Every run writes result records (R-03) before any summary is produced; summaries are generated from records, never typed by hand.
2. A report quotes counts (R-04), names the non-passing tests, gives the run IDs, and uses the four-step wording (R-06).
3. **Errors:** a runner that cannot write records marks the whole run `error`; a summary generated without records for a platform says "not run on <platform>".

### 7.3 Triage of a failure
1. Reproduce from the result record (one command line: R-17, R-26).
2. Locate: the diff tool gives the first difference and its musical location.
3. Classify: product defect; test defect; nondeterminism (a defect, R-128); environment (only for environment-sensitive tests).
4. Fix the product or the test; never "fix" by blessing goldens or widening tolerances without the procedures of §5.9.3 and R-09.
5. Add the minimal case to C7 when it came from a random test.

### 7.4 Blessing goldens
`bless` → candidates and diff report (R-43, R-44) → change note (R-45) → independent review (R-46; bulk rule R-48) → commit → the golden-set version increases (R-41) → owner-visible changes queued for the next checklist (R-47). **Errors:** a bless on a build with failing L1–L5 tests is refused (R-49); a commit with changed goldens and no note is rejected.

### 7.5 Adding a corpus item
Prepare the file through an admissible source (R-115) → manifest entry with evidence (R-117; public-domain basis R-118) → second-reader check for C3 (R-120) → PR check validates the entry. **Errors:** missing evidence, a forbidden source, or a C1 hash match rejects the change.

### 7.6 Quarantining
Open the issue, set owner and deadline, mark the register (R-130); the next reports list it; the milestone gate checks R-131.

### 7.7 Preparing and recording an owner checklist
1. Select the build that passed its MILESTONE (or NIGHTLY, for interim builds) gate, and only items whose automatic tests passed (R-109).
2. Write the checklist in the owner's format (R-104 to R-108), including "what changed" (R-47) and the regression section.
3. Deliver it with the build files; record the delivery date.
4. Store the owner's answers verbatim (R-110); enter results; open issues for Fails; never alter the owner's results (R-07).

### 7.8 Running a gate
The gate runner executes the tier's contents (R-133) with no reuse (MILESTONE and RELEASE, R-05), produces the parity report (R-101), the requirement status audit (R-16) and the morning or gate report (R-136). **Error:** any `not run` item inside a gate's mandatory content makes the gate result "incomplete", which is reported as such and never as "passed".

## 8. Performance and quality targets
| ID | Target | Value |
|---|---|---|
| SPEC-901-R-141 | PR tier wall time per platform | ≤ 30 min `[confirm]` after M02 |
| SPEC-901-R-142 | NIGHTLY wall time | ≤ 10 h, with the morning report ready by a time the owner chooses in the owner's time zone (America/Chicago), proposed 07:00 `[owner]` (*0.2, review R7 m15*) |
| SPEC-901-R-143 | Flake rate of non-environment-sensitive tests | 0 (any flake is a defect, R-128) |
| SPEC-901-R-144 | Quarantine | ≤ 1 % of tests and ≤ 20 tests; each ≤ 10 working days (R-130, R-131) |
| SPEC-901-R-145 | Requirement coverage (implemented areas) | 100 % mapped (PR); 100 % executed in the gate (MILESTONE) |
| SPEC-901-R-146 | Code coverage | as R-126 `[confirm]` |
| SPEC-901-R-147 | Comparator sensitivity | 100 % of the injected defects of R-74 detected |
| SPEC-901-R-148 | Fault-suite sensitivity | the deliberately unsafe save variant is caught in 100 % of the R-82 runs |
| SPEC-901-R-149 | C4 feature coverage | one item per in-scope NOT-xxx item, FB §S rule, proofread check, condensing case and command family (R-123) |
| SPEC-901-R-150 | Time from a MILESTONE build to the owner's checklist | the same day the gate passes |
| SPEC-901-R-151 | Owner checklist size | ≤ about 60 minutes and ≤ about 40 items per session `[owner]` |
| SPEC-901-R-152 | Golden review | every changed golden has a note and an independent reviewer (100 %) |
| SPEC-901-R-153 | Reproducibility | 100 % of failing random cases replay from the recorded seed on the same build |

## 9. Test obligations (tests of the test system)
The test system is software too; these tests keep it honest. Each is an L1 or L18 test of the test tree, in the PR tier unless stated.

- **T-901-01 Golden printers and parsers** [R-50 to R-70]: for every golden format, `parse(print(x)) = x` on generated inputs; printing is byte-identical across Windows, macOS and Linux and across three locales (D1).
- **T-901-02 Comparator sensitivity** [R-72 to R-74, R-147]: the injected image and audio defects of R-74 are all detected; identical inputs compare equal; benign variation recorded at calibration passes.
- **T-901-03 Fault-tool sensitivity** [R-76 to R-82, R-148]: the deliberately unsafe save variant and a journal writer that skips its flush are caught by the kill harness and the power-loss replay; a correct implementation passes (NIGHTLY).
- **T-901-04 Fuzz harness smoke** [R-83 to R-87]: each fuzz target, built against a planted defect, finds it within 10 minutes (NIGHTLY, rotating).
- **T-901-05 Register checks** [R-13 to R-16, INV-01]: synthetic registers with a missing mapping, an unknown requirement ID, a test absent from the code and a retired last test each fail the completeness check.
- **T-901-06 Truthful summaries** [R-01 to R-06, R-162, INV-02]: summaries generated from synthetic record sets containing skipped, not-run, quarantined and other-commit results never say "passed" for the affected claims; the four-step wording is produced.
- **T-901-07 Privacy** [R-121, R-122, R-154, R-155, INV-05, INV-09]: a commit containing a file on the C1 hash list or carrying the C1-derived marker is rejected in CI; on the owner's machine, the local pre-commit check rejects a file matching a private-name pattern; a property run seeded from a canary "C1" score writes its shrunk case only to the private folder and nothing to C7; the redacted summary of a canary C1 run contains no canary string (search as SPEC-002 R-T13); the SPEC-002 R-T13 canary run passes.
- **T-901-08 Shipped-binary scan** [R-21, INV-06]: Release and Release-checked binaries contain no test-hook symbol; a planted hook is found.
- **T-901-09 Bless discipline** [R-43 to R-49, INV-03]: a test run never writes into golden locations (checked by a file-access monitor); a golden change without a note is rejected; bless on a failing build is refused.
- **T-901-10 Corpus manifest** [R-115 to R-120, R-159, R-161, INV-04]: entries with missing evidence, an unknown origin class or a forbidden-source marker are rejected; public-domain entries whose dates fail R-118 (including an editor's or translator's dates) are rejected; a third-party encoding is rejected while Q-901-08 is unanswered; feature documents of R-159 carry the tags their definitions require.
- **T-901-11 Deterministic executor** [R-19, R-132]: a functional test that sleeps or reads the wall clock is flagged by the static check; seeds reproduce interleavings.
- **T-901-12 Owner-result integrity** [R-07, R-110, INV-08]: register owner-result fields can be written only by the import tool from a document in `reviews/`; any other write fails the check.
- **T-901-13 Message deny-list** [R-24]: the message test fails on a planted message containing a deny-listed term, an internal ID or a file path.
- **T-901-14 Quarantine bounds** [R-130, R-131, INV-07]: the gate refuses when a quarantined test covers an exit criterion, or the bound is exceeded.
- **T-901-16 Build flavours** [R-157]: the nightly report lists, per flavour and platform, the suites that ran; a flavour missing from the report makes its tests `not run`.
- **T-901-17 Comparison forms** [R-158]: two saves of one snapshot at different clocks and with and without a thumbnail compare equal; a planted difference in a content part, or in any field outside SPEC-002-R-185's list, is detected.
- **T-901-18 Cost register** [R-160]: a test marked as needing an unapproved resource is reported `skipped` with its reason; a synthetic "allowance exhausted" run is reported `not run`, never `passed` from another platform.
- **T-901-19 Claims** [R-162, INV-10]: a synthetic `PROGRESS.md` line saying "tested on macOS" without a run ID is flagged; with a valid run ID whose record is `passed` on macOS it is accepted; with a run ID whose record is `skipped` it is flagged.
- **T-901-15 Traceability of this specification**: every SPEC-901-R-xx and SPEC-901-INV-xx is linked to a test or a review procedure in the register (as SPEC-001-R-207).

## 10. Interfaces with other specifications
| Specification | What this spec assumes or asks | Status |
|---|---|---|
| SPEC-001 | the canonical equality and dump of R-208 (G1 implements the dump); RD-1 to RD-4; the generators' valid-document space | Reviewed (agent) |
| SPEC-002 | build flavours (R-91), D1–D3 classes (R-115) and canonical comparison forms (R-185), deterministic executor (R-48, R-186) and virtual clock (R-67), RT trap (R-95), log-privacy canary (R-T13), the checks of R-T16 for which §5.23 supplies the tooling (C-10), run counts (C-18) | Reviewed (agent), v0.2; C-18 `[confirm]` |
| SPEC-010 | T-01 to T-58 adopted as register entries; the JSON Schema (R-23) feeds fuzz dictionaries; the file dump tool (R-24) is distinct from G1 | Reviewed (agent) |
| SPEC-020 | R-100 to R-135 adopted; the history oracle; recording fakes shared with SPEC-010 | Reviewed (agent) |
| SPEC-021 | R-220 to R-230 adopted; G2 command cases; the deny-list merged with SPEC-020's (R-24) | Reviewed (agent) |
| SPEC-900 | budgets, protocol, reference machines and machine register (R-05), canonical IDs and parameters of the performance documents (R-18; R-119 here), regression thresholds (R-77, R-81); this spec only reports (§5.14) and defines the feature-coverage documents and RD-4 (R-159) | v0.2, Reviewed (agent) *(0.3)* |
| SPEC-906 | provenance records and the similarity scan; placed in gates (§5.22, R-137 item 8, R-138) | v0.2, Reviewed (agent) *(0.4, R16; R11)* |
| SPEC-905 | platform parity checklist built on R-100 to R-103 | not written `[confirm]` |
| SPEC-012, SPEC-013 | the MusicXML supported subset and normalisation details (R-62); MIDI round-trip rules | not written `[confirm]` |
| SPEC-031, SPEC-032, SPEC-050, SPEC-051 | glyph-metric procedure (R-58); the layout quantum and display-list units (R-54); PDF metadata allowed to vary (R-68) | not written `[confirm]` |
| SPEC-053, SPEC-061, SPEC-073 | video sync tolerance (R-67); swing tolerances (R-60); audio peak definition and cross-platform tolerance (R-64, R-73) | not written `[confirm]` |
| SPEC-090, SPEC-092, SPEC-902 | command registry data for R-92; accessibility level for U2/U3 (R-91) | not written `[confirm]` |
| SPEC-101, SPEC-110, SPEC-121, SPEC-122 | fuzz targets (R-83); Report a Bug, updater and licence tests (R-98, R-99) | not written `[confirm]` |

## 11. Open questions

### 11.1 For the owner `[owner]`
- **Q-901-01 Test machines and CI money.** Heavy tests (picture and sound comparisons, crash tests, fuzzing) need many hours of Windows and Mac computer time each night. Options: (a) a dedicated test computer you own or buy (one Windows PC and one Mac, or a Mac running Windows in a virtual machine); (b) paid build minutes on GitHub (Mac minutes cost several times more than Windows minutes); (c) run them only at milestones, on your own computers, overnight. Proposed: (c) now, (a) when affordable. Nothing is spent without your approval. (Relates to DN-16 and DN-28.)
- **Q-901-02 Your scores in automatic tests.** May we run automatic tests (timing, import checks, "does the page layout stay the same after a change") on your own scores **on your computer**, in addition to your hands-on checks? Nothing would leave your computer except numbers. Proposed default until you answer: hands-on checks and the compatibility campaign only.
- **Q-901-03 Your scores and AI sessions.** If an import problem appears in one of your scores, may an AI session look at that one file to diagnose it? Proposed: only when you say yes for that file, each time.
- **Q-901-04 Checklist size.** Is about 60 minutes and 40 items per checklist session right, or would you prefer shorter, more frequent sessions? And do you prefer checklists as a document in the project, a printable PDF, or both?
- **Q-901-05 Listening tests.** For swing and sound comparisons, would you like **blind** A/B tests (you hear "Version X" and "Version Y" without knowing which is which, and we reveal it after you answer), or labelled comparisons?
- **Q-901-06 Storage of picture and sound references.** Picture and sound reference files take space. Options: keep them on a test computer with backups (free), or in GitHub's large-file storage (may cost money beyond a free quota). Proposed: the test computer.
- **Q-901-07 Public-domain rule.** We propose to use only music that is public domain both in the United States (published before 1931) and under the "composer died more than 70 years ago" rule, typed in by us from old public-domain editions. Is that acceptable (it is the most cautious option; flagged for legal review in `LEGAL_RISKS.md`)?
- **Q-901-08 Other people's free encodings.** Some public-domain music is available as files that other people encoded and dedicated to the public domain (CC0) or shared under an attribution licence (CC-BY), often made with other notation programs. Proposed: CC0 files only, used only to test that Jubelle Next *imports* real-world files robustly, never as the reference for how engraving should look, and never files published or sponsored by a notation-program company. Do you agree, and do you also want CC-BY files (they require naming the encoder)? Until you answer, none are used. *(Reworded in 0.2, review R7 F-11.)*
- **Q-901-09 An Intel Mac.** Jubelle Next will run on Intel Macs too. Do you have access to one for testing before releases? If not, we test the Intel version on an Apple-silicon Mac using Apple's translation layer, and say so in the reports.
- **Q-901-11 Running tests on your scores** *(added in 0.2, review R7 F-02)*. Several milestone checks use your own charts (import reports at M04, PDFs at M06–M08, swing renders at M09, your largest scores at M15 and M21). Somebody has to run Jubelle Next on them. Options: (A) you start a simple "Check my scores" action in a test build and send us the short summary it produces (counts only, no music); (B) an agent runs the checks on your computer, only for the files you name and with what you allow it to see. Which do you prefer, and may the agent see the PDFs or sound files it makes from your charts, or only counts?
- **Q-901-12 Things that may cost money** *(added in 0.2, review R7 F-10)*. Some tests need: Windows licences for test virtual machines; a Windows edition that includes Hyper-V; a Mac to host Mac virtual machines; an Intel Mac; an online cloud-folder account for the OneDrive test; paid build minutes. Proposed: none for now; the tests that need them are reported "not run" until you approve each item.
- **Q-901-10** (also SPEC-002 Q-03) Should your hands-on builds be "Release-checked" builds (a few per cent slower, with extra internal checks that catch problems earlier)? Proposed: yes.

### 11.2 Items to confirm `[confirm]`
- **C-901-01** ~~SPEC-002 is Draft~~ *Closed in 0.2: SPEC-002 v0.2 is Reviewed (agent); Appendix A.3 follows it.*
- **C-901-02** SPEC-900 (Draft, review R8): the regression thresholds (Appendix C, X-02, now agreed in substance), reference machines and machine register (SPEC-900-R-05; the result record should cite its ID), the canonical IDs and aliases of the reference documents (R-119; X-01).
- **C-901-03** Image tolerances (R-72) and audio cross-platform tolerance (R-73): to be calibrated (R-74); the audio value with SPEC-073.
- **C-901-04** Video audio offset ≤ 0.1 ms and the join-click threshold (R-67): SPEC-053.
- **C-901-05** Display-list coordinate unit and the layout quantum (R-54): SPEC-032 and SPEC-050 (ARCH Q16).
- **C-901-06** MusicXML normalisation and supported subset (R-34, R-62): SPEC-012.
- **C-901-07** Swing tolerances (R-60): SPEC-061, after the owner-requested research.
- **C-901-08** Whether "never above −1 dBFS" means sample peak or true peak (R-64): SPEC-073.
- **C-901-09** Property and seed counts against the PR time budget (R-27, R-135), measured after M02; with SPEC-002 C-18.
- **C-901-10** MSVC fuzzing support and the plain replay runner (R-84); the exact flags that disable floating-point contraction on MSVC and Apple Clang (R-137 item 4), with SPEC-002.
- **C-901-11** Licences of the candidate test tools at their pinned versions (R-139), including libFuzzer's maintenance status, PDFium, qpdf; Apple's terms for macOS virtual machines.
- **C-901-12** LR-06: whether example files in the MusicXML specification may be used as parser inputs (R-115 item 5).
- **C-901-13** PDF/A: whether it is wanted at all (ROADMAP M05); if not, veraPDF is not needed.
- **C-901-14** The hosting service's free CI allowance for private repositories and its macOS rate (R-134).
- **C-901-15** Whether testing the macOS x86-64 slice under translation is representative for D1 and D2 outputs (R-102).
- **C-901-16** C3 size targets (R-123) and the initial work list (R-120), by the C3 curation task.
- **C-901-17** Code-coverage and mutation targets (R-126, R-127), after M02 measurements.
- **C-901-18** Reference-document names: SPEC-900-R-18's alias rule (RD-1 ≡ ORCH-40×300) against SPEC-010 §8 ("different documents"); SPEC-020 §10 and SPEC-021 §22 (R-119; Appendix C, X-01). *(0.3: resolved. SPEC-900 v0.2 keeps RD-1 and ORCH-40×300 distinct, with RD-2/RD-3 as aliases; SPEC-001 v0.3, SPEC-020 v0.4, SPEC-021 v0.4 and BENCH-T v0.4 now agree; R-114 and R-119 updated.)*
- **C-901-19** *(0.2)* The nightly D1 corpus reduction of R-31 item 1, as a decision under R-27 (Appendix C, X-09).
- **C-901-21** *(0.3, A-XREF-1)* SPEC-141: a switch for Q-141-03 (linking from a part or the legacy dialog) so that both behaviours can be tested (L13 row in A.7); the placement and the proposed parameters of the linked-passage overlays (R-163; *0.4:* was R-162).
- **C-901-20** *(0.2)* Hosted-CI terms for private repositories (free allowance, macOS multiplier, any charge for self-hosted runners) and the virtual-machine licence terms of R-160; review R7 could not fetch the public pages (owner approval needed for web access).

### 11.3 Open Minor findings of review R7 *(added in 0.2)*
Not yet applied (see `reviews/SPEC-901-review-R7.md`): m7 (file-access monitor in R-20's doubles), m9 (SPEC-010 T-05 also L16), m10 (test signing keys only; the release key never in tests, records or artefacts, FB §U), m11 (any YouTube connection verified only by the owner's private test upload, FB §U), m12 (classify Python's PSF License; PDFium's bundled licences), ~~m14 (result records cite SPEC-900's machine-register ID)~~ (applied in 0.3, R-03), m16 (a mutation-testing tool in R-139), m18 (R-150 as a SHOULD, within one working day), m19 (BENCH-T §2.2 should refer to R-115 to R-118 for C3).

## 12. Change log
| Version | Date | Author | Change |
|---|---|---|---|
| 0.1 | 4 Dec 2026 | specification agent, session `2026-12-01-A-SPEC-901-test-strategy` (ENV-A) | First draft: R-01 to R-153, INV-01 to INV-08, T-901-01 to T-901-15; owner questions Q-901-01 to Q-901-10; confirm items C-901-01 to C-901-18; Appendices A (collected obligations), B (reconciliation with BENCH-T), C (conflicts). |
| 0.2 | 5 Dec 2026 | review session R7 (fresh agent; `reviews/SPEC-901-review-R7.md`) | Status set to **Reviewed (agent)** (Blocker F-01 applied; none remains). **Blocker F-01:** C1-derived material is C1 (new R-154, R-155; R-26, R-87, R-110, R-122 amended; INV-09; T-901-07 extended). **Major:** F-02 who runs C1 work (R-156, Q-901-11); F-03 SPEC-002 v0.2 (header, §2, §10, A.3 with R-T25 to R-T29, R-90, R-137 item 11, R-157); F-04 canonical comparison forms (R-158; R-31, R-33); F-05 full D1 corpus at gates, covering-design matrix (R-31; X-09); F-06 kill points for backups, categories, exports (R-77); F-07 deny-list with scopes and allowlist (R-24; X-05 resolved); F-08 one canonical ID per reference document, aliases (R-119; X-01); F-09 feature-coverage documents and RD-4 defined here (R-159); F-10 cost register (R-160, Q-901-12, R-139 row); F-11 corpus sources (R-115 item 4, R-116, R-118, R-161, Q-901-08); F-12 claims cite runs (R-162, INV-10, T-901-19). **Minor applied:** m1 (R-23), m2 (R-65), m3 (R-53), m4 and m5 (A.6, R-123), m6 (A.7), m8 (R-138), m13 (R-58), m15 (R-142), m17 (X-02). New tests T-901-16 to T-901-19. Open Minor findings in §11.3. Numbering kept; new IDs R-154 to R-162, INV-09, INV-10, Q-901-11, Q-901-12, C-901-19, C-901-20. |
| 0.3 | 5 Dec 2026 | Consistency revision, session A-XREF-1 (fresh agent) | Changes requested of this spec by other reviews, nothing else: R-114 C2 list adds SPEC-900's documents (BB-18×300, BB-18×2000, SQ-4×64, PAGES-1000, STRESS-100×1000, PLUG-18), the RD-2/RD-3 aliases, the withdrawal of ORCH-40×300-H and the overlays of R-162; R-119 records SPEC-900 v0.2's resolution (RD-1 ≠ ORCH-40×300; RD-2, RD-3 aliases) (SPEC-900 review R8 §3.3 item 5). New **R-162**: the "RD-1 + links" overlays for SPEC-141-R-90 to R-94 (SPEC-141 review R10 m13), with proposed placement and parameters `[confirm]`. A.7 row "Linked passages in a part": tests both behaviours under a switch while SPEC-141 Q-141-03 is open, instead of the legacy dialog only (R10 m5). R-03: the machine identifier is SPEC-900's machine-register ID (R7 m14, matching SPEC-900 v0.3 R-87). §10 SPEC-900 row, C-901-18, X-01, X-02 and the BENCH-T concordance row updated; new C-901-21. Numbering unchanged apart from the new R-162. Status stays **Reviewed (agent)**: all changes are confined to the cross-reference items assigned to A-XREF-1. |
| 0.4 | 9 Dec 2026 | Combined re-review R16 (fresh agent; OD-904; `reviews/CONSISTENCY-review-R16.md`) | Part A: the overlay requirement added in 0.3 as R-162 duplicated R-162 "Claims cite runs"; renumbered **R-163** (R-114 C2 row and C-901-21 updated; R11 m2; R16 A-01); its pitch relation written `independent`, SPEC-001's stored value (A-02). Part B follow-ups: R-137 item 8 cites SPEC-906's PV-01 to PV-18 and R-138 SPEC-906-R-97's outcomes; §10 SPEC-906 row "v0.2, Reviewed (agent)" (R11 §5); R-62's supported subset generated from SPEC-012's RT column (R12 m26); R-85: native save → load oracle for the MusicXML and MIDI targets, format oracles only inside the expressible subset, MIDI's decided by a test-side Appendix A predicate (R12 m13; R13 M8); R-35: SPEC-013 Appendix A, T-13-20's test-side reader and the MP corpus (C-13-14); R-54: `selection` removed from the layer tags, `B` and `R` lines, `@paper` and the printed-only variant (R14 §4); R-58: small-size fidelity item 5 (R14 M4), bundled-font 0.01 sp build gate and the R-126 em-size check (R15 §5), T-050-17 results shown at the M05 owner check (R14 M2). Numbering unchanged apart from R-163. Status stays **Reviewed (agent)**: changes confined to Part A corrections and listed follow-ups. |
| 0.5 | 10 Dec 2026 | Review R24, combined engraving consistency pass (fresh agent; `reviews/CONSISTENCY-review-R24.md`) | R-29 states that SPEC-032-R-51's reference mode is the from-scratch oracle for incremental = from scratch only, not for correctness (SPEC-032 C-032-18, review R19 m5); R-69 adds the resolved-notation dump and its resolved-accidentals part (SPEC-033 C-033-12, SPEC-040 C-040-12). Status stays **Reviewed (agent)**. |

---
## Appendix A: The collected test obligations (one plan)
This appendix collects the test obligations already written in the adopted documents and places each in a layer, with its harness, corpus, golden format and tier. It **adds no new obligation and changes none**; where a source is Draft, its row carries `[confirm]`. *0.2 (review R7): checked against SPEC-001 v0.2, SPEC-002 v0.2, SPEC-010 v0.3, SPEC-020 v0.3 and SPEC-021 v0.3 (51 spot checks in the review).* Layers and tiers are as in §5.2 and §5.22.

### A.1 Architecture and BENCH-T
| Obligation | Layer | Harness and fixtures | Corpus / golden | Tier |
|---|---|---|---|---|
| ARCH-R-01/02 build graph; engine builds without UI toolkit | L18 | build-graph check (R-137 item 1) | — | PR |
| ARCH-R-08 snapshot cost vs change size | L11 | SPEC-900 benchmark | C2 RD-1, ORCH-40×300 | NIGHTLY |
| ARCH-R-13 undo exactness | L3 | generators, history oracle | C2, C4; G1 | PR, NIGHTLY |
| ARCH-R-16–21 recovery under faults | L9 | kill harness, shims | C2, C5 journals | NIGHTLY, MILESTONE, RELEASE |
| ARCH-R-24–27 incremental = from scratch; cross-platform decisions; bounded passes | L3, L4, L7 | from-scratch oracle | C2, C3, C4; G3, G3a | PR, NIGHTLY |
| ARCH-R-28 screen and PDF display-list identity | L7 | `jubelle-cli` | G3 per back-end | PR |
| ARCH-R-29 onset-time goldens | L8 | `jubelle-cli` | C4, SWING-SET; G5 | PR |
| ARCH-R-34 RT allocation trap | L12 | RT-trap build, fake audio device | soak set | NIGHTLY, MILESTONE (from M10) |
| ARCH-R-45 release-pipeline check; ARCH-R-46 licence-state matrix | L14 | fake network, virtual clock | — | MILESTONE (M20), RELEASE |
| ARCH-R-47–56 save-format suite | L5, L9, L10 | SPEC-010 tests | C3–C6 | PR to RELEASE |
| ARCH-R-58 UI not blocked by large transactions; revision check | L4, L11 | deterministic executor; SPEC-900 | ORCH-40×300 import; 100,000-primitive transaction | NIGHTLY |
| ARCH-R-59 provenance records; ARCH-R-60 similarity scan | L18 | SPEC-906 `[confirm]` | — | PR (records), MILESTONE (scan) |
| ARCH-R-61 printing equals PDF | L7 | virtual PDF/XPS printer | G9 | NIGHTLY from M12 |
| ARCH-R-62 workspaces | L13 U1 | view models | — | PR from M12 |
| ARCH-R-63 audio-track sync within 1 ms | L8 | offline render | C4; G7 onsets | NIGHTLY (M23) |
| ARCH-R-64 single-threaded mode | L4 | single-threaded build | D1 artefact set | NIGHTLY |
| §9.2 budgets | L11 | SPEC-900 | C2 | PR (relative), NIGHTLY, MILESTONE |
| BT-R-01 equivalence for comparisons | L11 | SPEC-900 protocol | C1 (owner's machine), C2, C3 | MILESTONE, M21 |
| BT-R-02 to BT-R-06 corpus rules | L18 | manifest check | all tiers | PR |
| BT-R-07 tests never weakened | process | R-08, R-09, §5.9.3 | — | every change |
| BENCH-T §3.3 glyph-metric tests; template checks; collision checker on goldens | L7 | G4g; template layout check; collision checker | bundled fonts; templates filled with BB-DENSE etc.; all goldens | PR (text), NIGHTLY (raster) |
| BENCH-T §3.8 command registry completeness; UI smoke; scaling; accessibility smoke; Report a Bug end-to-end; installer tests | L13, L14 | U1–U3; VMs | C2–C4 | PR, NIGHTLY, MILESTONE |

### A.2 SPEC-001 (score model)
| Obligation | Layer | Harness and fixtures | Corpus / golden | Tier |
|---|---|---|---|---|
| R-199 value-type unit tests; R-200 primitive inverses | L1 | unit framework | — | PR |
| R-201 properties 1–7 (≥ 10,000 per CI, ≥ 10⁶ nightly) | L3 | generators with shrinking | C2, C4; G1 | PR, NIGHTLY |
| R-202 change summaries never under-approximate | L3 | from-scratch recomputation | C2 | PR, NIGHTLY |
| R-203 snapshot concurrency | L4 | readers and writer under TSan | RD-1 | NIGHTLY |
| R-204, R-218 golden documents (pickups, tuplets, ties into voltas, repeats → playback order, precedence chains, delete policies, review-R1 cases) | L6 | `jubelle-cli` | C4; G1 (`verified`), G5 for playback order | PR |
| R-205 negative invariant tests | L2 | negative transactions | C4 | PR |
| R-206 benchmarks for §10.2 on RD-1 to RD-4 | L11 | SPEC-900 | C2 RD-1..RD-4 | PR (relative), NIGHTLY |
| R-207 traceability | L18 | register check | — | PR |

### A.3 SPEC-002 (engine runtime; v0.2, Reviewed (agent); *updated in 0.2, review R7 F-03*)
| Obligation | Layer | Tier |
|---|---|---|
| R-T01 to R-T06 snapshots, reclamation, TSan suite, schedule exploration (≥ 1,000 seeds per CI, ≥ 100,000 nightly), progress, scheduling and cancellation | L4 | PR (small), NIGHTLY |
| R-T07 RT soak, 1 hour **under load**, every RT-safe third-party DSP component included, trap self-test; R-T08 block hand-over | L12, L8 | NIGHTLY, MILESTONE from M10 |
| R-T09 leaks; R-T10 8-hour session | L11 | NIGHTLY; RELEASE |
| R-T11 determinism across platforms, flavours, thread counts, locales | L4, L15 | NIGHTLY (R-31) |
| R-T12 single-threaded mode | L4 | NIGHTLY |
| R-T13 log privacy canary, on Test **and on Release and Release-checked binaries** (R-157), NFC/NFD, escaped and truncated forms | L2 | NIGHTLY, MILESTONE |
| R-T14 log mechanics; R-T21 lifecycle; R-T22 stall detector | L1, L2 | PR, NIGHTLY |
| R-T15 containment and fatal paths; R-T20 IO lanes | L9 | NIGHTLY |
| R-T16 build checks | L18 (§5.23) | PR |
| R-T17 context and lock discipline; R-T18 starvation; R-T19 resource bounds | L2, L4 | NIGHTLY |
| R-T23 benchmarks; R-T24 traceability | L11; L18 | PR, NIGHTLY |
| R-T25 contexts, dispatcher and threads (FIFO per poster, `isE`, idle callbacks, thread-local scrubbing, priorities read back, interface-call contexts) | L1, L2, L4 | PR, NIGHTLY |
| R-T26 snapshots, notifications and caches (handle age, once-cells, reuse only when the change summary proves it, coalescing, pool allocator changes no output, history accounting) | L2, L3, L4 | PR, NIGHTLY |
| R-T27 large edits, scripts and long transactions (sliced 100,000-primitive transaction, Cancel, O(1) adoption, script limits, joins under load) | L2, L4, L11 | NIGHTLY |
| R-T28 audio boundary, plug-in hosts, I/O and processes (late plug-in host, hybrid cache, portable error codes, clock offsets change no D1 output, retries without sleeping threads, free-space checks, block lifetimes, floating-point environment) | L2, L8, L9, L12 | NIGHTLY |
| R-T29 errors, flavours, checks and logging registry (every failure kind injected, every flavour built and tested, R-94 cross-checks and their deliberate breakage, counters, Diagnostics view, WebAssembly job only if SPEC-002 Q-06 is yes) | L2, L9, L13, L18 | PR, NIGHTLY (R-157) |

### A.4 SPEC-010 (native format and file handling)
| Obligations | Layer | Corpus / golden | Tier |
|---|---|---|---|
| T-01 to T-05 round trip, determinism, canonical form, owner-type checks | L5, L13 | C2–C4, RD-1..RD-4; G1; native bytes in the D1 set | PR, NIGHTLY |
| T-06 to T-08 backward, forward, old-value defaults | L5, L7 | C5; G1, G3 | PR |
| T-09 to T-11 damage, hostile packages, repair | L9, L10 | C6 | NIGHTLY, RELEASE |
| T-12 to T-16, T-47, T-48, T-51, T-52 crash safety, power loss, environment faults, replace failures | L9 | kill harness, shims, VMs or a physical machine (DN-28) | NIGHTLY (subset), MILESTONE (M03), RELEASE |
| T-17 fuzzing (24 h per release) | L10 | C6 | NIGHTLY, RELEASE |
| T-18 to T-25, T-39 to T-46, T-55 to T-57 projects, names, library, pictures, exports, interchange hooks, own-data rules | L1, L5, L13 | C4 plus name tables | PR, NIGHTLY |
| T-26 to T-28 backups and recovery; T-31 to T-38, T-49, T-50, T-53, T-54 stamps, UUIDs, licence and safe mode, plug-in states, external changes, SPEC-020 interface, subtrees, fonts, unknown assets, thumbnails | L1, L5, L9 | recording fakes; fake plug-in host | PR, NIGHTLY |
| T-29, T-58 performance (P-01 to P-23) | L11 | RD-1..RD-3, ORCH-40×300 | NIGHTLY, MILESTONE (M03) |
| T-30 traceability | L18 | — | PR |

### A.5 SPEC-020 (undo, journal, recovery)
| Obligations | Layer | Tier |
|---|---|---|
| R-100 history oracle; R-101 10,000-step sequences (≥ 100 per CI, ≥ 10,000 nightly); R-102 undo exactness with every command kind | L3 | PR, NIGHTLY |
| R-103 merge rules (goldens) | L6 (G2) | PR |
| R-104 journal cut at every record and byte; R-105 ≥ 100,000 damage trials; R-106 kills and power loss; R-107 I/O failures; R-135 items 1, 2, 7 | L9 | NIGHTLY, MILESTONE (M03), RELEASE |
| R-108 original-file scenarios; R-109 multi-document and multi-instance; R-127 items 1–16; R-135 items 3–6, 8 | L1, L5, L13 | PR, NIGHTLY |
| R-110 older journals | L5 (C5) | PR |
| R-111 journal fuzzing (24 h per release) | L10 | NIGHTLY, RELEASE |
| R-112 plain language; owner review at M12 | L2 (R-24), L16 | PR; OWNER |
| R-113 accounting accuracy; R-99 benchmarks | L11 | NIGHTLY |
| R-114 traceability | L18 | PR |

### A.6 SPEC-021 (editing operations)
| Obligations | Layer | Tier |
|---|---|---|
| R-221 golden command tests for every command ID (G2, `verified`) | L6 | PR |
| R-222 property tests over every command ID (≥ 10,000 per CI, ≥ 10⁶ nightly; 0 failures nightly per R-220 (a)) | L3 | PR, NIGHTLY |
| R-223 metamorphic tests | L3 | PR, NIGHTLY |
| R-224 parser tables (≥ 300 chord symbols, ≥ 100 dynamics and tempo strings) | L1; L10 fuzz targets | PR |
| R-225 linked-passage tests, including the owner's trumpet example | L3, L6 | PR |
| R-226 rhythm golden set (≥ 500 cases), reviewed by the owner on a printed sheet | L6 (`verified`), L17 | PR; OWNER |
| R-227 spelling tests (corpus ≥ 20,000 notes `[confirm]`, ≥ 98 %), on the sub-corpus C3-spelling (R-123, R-118) | L1, L6 | PR |
| R-228 profile tests | L3, L13 | PR |
| R-229 message tests | L2 (R-24) | PR |
| R-230 benchmarks, the large-edit-path equality test of R-203, and traceability | L11, L3, L18 | PR, NIGHTLY |

### A.7 Screened inputs
| Obligation | Layer | Corpus / golden | Tier |
|---|---|---|---|
| CR 1 no note lost (CND-059) | L3 | COND-STRESS, random; G10 condensed presentation | PR, NIGHTLY (M16) |
| CR 2 reversibility (CND-060) | L3 (R-28 item 4) | G1, G3 | PR |
| CR 3 golden classification cases (CND-061); the 48-bar four-trumpet case (FB §AG) | L6 | C4; G10 (`verified`) | PR |
| CR 4 convergence (CND-062); CR 5 incremental = from scratch (CND-063) | L3, L4 | C2 | PR, NIGHTLY |
| CR 6 round trip of settings and changes (CND-064) | L5 | C4 | PR |
| CR 7 visual review set: big band, wind ensemble, classical orchestra, film score (CND-065) | L17 | C2, C3, C4 | OWNER (M16) |
| BBH test material across every method (ARR-073); melody and protected staves unchanged; determinism | L3, L6, L17 | C4 authored-by-us; G1, G10 | PR; OWNER (M18) |
| Proofread: one score per check with known problems; a clean score with zero findings (APP-155; FB §W); jump to the problem, dismiss, mark as intentional (FB §AL) | L6, L13 U1 | C4; G10 | PR (M13, M17) |
| Magnetic layout: on/off; manual positions kept; laying out twice changes nothing (FB §W, §AL) | L3, L7 | C4; G3 | PR (M07) |
| Live tempo: steady, rit., accel., rubato; re-record a section; the five storage conditions; follow-me on real hardware later (FB §AL, §V) | L5, L6, L8, L16 | C4; G1, G5 | PR; OWNER (M14) |
| Chord Identifier on a selection and the whole score; Roman numerals; one undo (FB §AL; ≥ 500 labelled voicings, ROADMAP M17) | L6 | C4 (`verified`, constructed from public chord-theory definitions); G10 | PR (M17) |
| Linked passages in a part *(0.3, A-XREF-1; SPEC-141-R-61, Q-141-03 open; SPEC-141 review R10 m5)*: **both** behaviours, each under its setting of a switch kept until the owner answers Q-141-03 (as SPEC-141-R-96/R-97 do for the R-31 switch): linking from a part with the staff list (SPEC-141-R-61), and the legacy dialog explaining that links are set up in the full score (FB §AL); "Show" highlights (FB §AL) | L13 | C4 | PR, NIGHTLY (M13) |
| Title alignment: each command; Margins, Page, Each other; distribute; undo; refusals; within 0.1 mm on odd and even pages (FB §Z, §AL; ROADMAP M08) | L6, L7 | C4; G1, G3 | PR (M08) |
| Page turns: suggestions, review, apply; manual breaks kept (FB §W, §AL) | L6 | C4; G10 page-turn plans | PR (M08) |
| Video: page ranges; repeats, D.C., D.S., Coda; quality settings; background rendering; RC1 targets (FB §AE, §AL; PLY-110) | L8 | C4; G8 | NIGHTLY (M15) |
| Large scores: the owner's 39-staff score and larger; long sessions (FB §AL) | L11, L12 | C1 (owner's machine, with permission), ORCH-39×285, RD-3 | MILESTONE, RELEASE |
| Swing at 80/120/160/200/240 bpm, then A/B listening (PLY-128; FB §Y); a text marking never silently overrides the chosen feel | L8 (G5, R-60), L6, L17 | SWING-SET | PR; OWNER (M09) |
| Audio export quality (FB §J; FIL-044 to FIL-047; BUG-024 to BUG-028) | L8 (R-64 to R-66) | C4; G7 | NIGHTLY (M10) |
| Export dialogs at 100/150/200 % (FB §J, §R; FIL-040; BUG-020) | L13 U3 | — | NIGHTLY (M15) |
| Installer coexistence with negative controls; signature refusals; updater public key (FB §AE) | L14 | VMs | MILESTONE (M12, M20), RELEASE |
| Font compatibility before accepting any font: loads, coverage, no overlaps, reference picture (ENG-102; FB §X) | L7 (G4g, G4) | bundled fonts | PR, NIGHTLY (M05) |
| Big Band template on real music, measured (APP-124, APP-125; FB §X) | L7, L17 | BB-DENSE, BB-18×200; G3a bars per system | NIGHTLY; OWNER (M15) |
| The owner's kind of test (FB §AI) | L13 U2, L16 | C2–C4; C1 on the owner's machine | NIGHTLY; OWNER |

### A.8 Milestone exit criteria (ROADMAP §2) → gates
Every exit criterion of M01 to M22 is registered as a named test (or an owner check) with the milestone tag, so that the MILESTONE gate runs exactly those plus the regression suite. Examples: M01 "every SPEC-001 invariant has a test" → R-23 and the completeness check; "10⁶ random primitive-operation sequences" → R-27 at nightly count, run in the gate; "the generator produces ORCH-40×300 and BB-18×200 deterministically" → a D1 check of the generator's output hashes on both platforms. M03 "byte-identical re-save" → SPEC-010 T-03. M04 "24 h fuzzing with no crash" → R-86 MILESTONE. M05 glyph metrics → G4g. M06 golden layouts and cross-OS decisions → G3, G3a, R-31; the owner's Q18 comparison → L17. M10 "export bit-identical on repeat", "never above −1 dBFS", "0 dropouts at 256 frames" → R-64, L12. M11 crashing test plug-in → R-81. M12 "no command disappears", recovery after forced kill, scaling, coexistence → R-92, U2, U3, L14. M16 → CR 1–6 and budgets. M20 → R-98, R-99. M21 → SPEC-900 comparisons, SPEC-905 parity. M22 → the status audit (R-16) and the owner's release approval (COM-039).

## Appendix B: Reconciliation with BENCHMARKS-AND-TESTING.md (v0.3)
| BENCH-T section | In this specification | Status |
|---|---|---|
| §0 owner summary | §0 | kept, extended (truthful reporting; the owner decides) |
| §1 benchmark plan, BT-R-01, E1–E8 | §5.14 (reporting rules only) | kept; refined by SPEC-900 |
| §2.1 BT-R-02 no MuseScore-supplied files | R-116 | **extended** to every notation program's distribution, test suites and score-sharing sites; and files generated from them |
| §2.1 BT-R-03 manifest | R-117 | **extended** (origin class, evidence, version, goldens attached) |
| §2.1 BT-R-04 owner scores private | R-121, R-122 | **refined**: written permission per use; default uses; AI sessions; enforcement by hash check |
| §2.1 BT-R-05 public domain | R-118, R-120 | **refined** into a dated, two-condition rule `[confirm]` LR; reading sources must be public-domain editions |
| §2.1 BT-R-06 versioning | R-41 | kept; golden-set version defined |
| §2.2 tiers C1–C6 | R-114 | kept; **C7 regression cases added**; C5 extended to journals (SPEC-020-R-110) |
| §2.3 generator and documents | R-114, R-119 | kept; RD-1 and RD-4 added as distinct items, RD-2 and RD-3 as aliases of BB-18×200 and STRESS-100×1000 (*0.3*); sizes and parameters are SPEC-900's |
| §2.4 compatibility campaign | R-36 | kept |
| §3.1 unit tests, traceability, BT-R-07 | §5.3, §5.5, R-08, R-09 | kept; "weakening" defined; register specified |
| §3.2 property tests | §5.6 | kept; counts collected (R-27); metamorphic catalogue extended (R-28) |
| §3.3 display-list goldens, PNG goldens, review workflow, glyph metrics, template checks, collision checker | §5.9, §5.10.3, §5.10.4, §5.11 | kept; **refined**: G3 format and G3a decision dump defined; PNG compared exactly on the same platform and by the R-72 method across platforms (BENCH-T said "perceptual tolerance"); golden kinds added; bless procedure specified |
| §3.4 audio and playback goldens; video | §5.10.5, §5.10.8, §5.10.9 | kept; "hash-identical" made per platform (D2) with a cross-platform tolerance, following SPEC-002 `[confirm]`; analytic checks made concrete |
| §3.5 fuzzing | §5.13 | kept; target list, finding definition and durations per tier |
| §3.6 fault injection | §5.12 | kept; one harness; attacker validation added (R-82) |
| §3.7 performance gates; RT safety; memory; CI budget | §5.14, R-89, R-90, R-134 | kept; thresholds to SPEC-900 (X-02) |
| §3.8 application tests | §5.15, §5.16 | kept; toolkit-neutral U1–U4 levels; negative controls specified |
| §4 milestone gates | §5.22, Appendix A.8 | kept; MILESTONE and RELEASE tiers defined; no result reuse |
| §5 owner checklist | §5.18 | kept in the owner's format; header, size, machine-verified-first and recording rules added; judgement sessions added |
| §6 Q1 reference machines | SPEC-900 | — |
| §6 Q2 self-hosted vs paid CI | Q-901-01 | carried |
| §6 Q3 C3 sources | R-120, C-901-16 | carried, with proposals |
| §6 Q4 owner scores in automated local runs | Q-901-02 | carried, with a default |
| §6 Q5 swing tolerances | R-60, C-901-07 | carried |

## Appendix C: Conflicts and tensions found (for the coordinator and the owner)
- **X-01 RD-1 and ORCH-40×300.** SPEC-020 §10 says RD-1 and RD-2 "correspond to ORCH-40×300 and BB-18×200", and SPEC-021 §22 writes "RD-1 (orchestral, ≈ ORCH-40×300)"; SPEC-010 0.3 (R3 finding 12) says they differ (RD-1 ≈ 60,000 events; ORCH-40×300 ≈ 150,000 events per BENCH-T §2.3). *0.2 (review R7 F-08):* SPEC-900 v0.1 (Draft) resolves this with one generator and an alias rule (SPEC-900-R-18: RD-1 ≡ ORCH-40×300; a new ORCH-40×300-H at ≈ 150,000 events). This spec no longer decides sizes: one canonical ID per generated document, aliases in the manifest, results name the canonical ID (R-119). **To change:** SPEC-900 decides in review R8; then SPEC-010 §8, SPEC-020 §10, SPEC-021 §22 and BENCH-T §2.3 adopt its names `[confirm]` (C-901-18). *0.3 (A-XREF-1): resolved. SPEC-900 v0.2 (review R8 finding 1) reversed its v0.1 rule: RD-1 (≈ 60,000 events) and ORCH-40×300 (≈ 150,000) are distinct; RD-2 ≡ BB-18×200 and RD-3 ≡ STRESS-100×1000; ORCH-40×300-H withdrawn. The other documents have been aligned.*
- **X-02 Regression threshold.** BENCH-T §3.7: "> 5 % regression … fails the build" (per change, instruction counts). SPEC-001-R-198: "a regression of more than 10 % on any target MUST fail the benchmark job (thresholds reviewable in SPEC-900)". They may refer to different measurements (instruction counts per change vs wall-clock targets); SPEC-900 should state both explicitly `[confirm]`. *0.2 (review R7 m17): SPEC-900 v0.1 X-04 does exactly this — 5 % on deterministic instruction, allocation and memory counts per change (SPEC-900-R-77) and 10 % on nightly wall-clock medians against a rolling baseline with a confirmation run (SPEC-900-R-81). Agreed. **To change:** BENCH-T §3.7 and SPEC-001-R-198 should cite these two thresholds once SPEC-900 is Reviewed.* *0.3: done in BENCH-T v0.4 and SPEC-001 v0.3.*
- **X-03 Picture goldens across platforms.** BENCH-T §3.3 compares PNGs "with a perceptual tolerance"; SPEC-002 v0.2 (R-115) makes PNG raster a D2 output (identical on one platform). This spec does both: exact on one platform, R-72 across platforms. Not a contradiction, but BENCH-T's wording should be read this way `[confirm]` with SPEC-002 review R6.
- **X-04 "Owner check: none needed" (ROADMAP M03)** versus "every milestone ends with an owner hands-on check" (ROADMAP §1 item 2) and R-104. Proposed reading: M03's written explanation *is* its checklist, with one question for the owner ("does this match what you expect from saving and recovery?"), and the real recovery check comes in M12.
- **X-05 Two deny-lists** (SPEC-020-R-112 and SPEC-021-R-229) list different forbidden terms for different messages. *0.2 (review R7 F-07):* v0.1 merged them into one list applied to every message, which changed both scopes and would fail words the product needs ("Record"). Resolution: one shared list **file**, each term with the scope its owning specification gives it, whole-word matching and a reviewed allowlist (R-24). **To change:** SPEC-020 and SPEC-021 should cite the shared file in their next revisions; their term lists stay.
- **X-06 Order of work.** FB §AL records the owner's earlier process (feature-complete first, then macOS); REQ §10 and the roadmap test both platforms at every milestone (already ROADMAP §8 item 13). This spec follows REQ §10 (R-100) `[owner]` via DN-17.
- **X-07 Counts against cost.** The CI counts of SPEC-001-R-201, SPEC-010 T-02, SPEC-020-R-101, SPEC-021-R-222 and SPEC-002 R-T04 together may not fit a lean PR tier (FB §V). R-27 keeps them and defines the only allowed way to move them (a recorded decision), so that the owner's budget and the "never weaken tests" rule are both respected `[confirm]` after measurement.
- **X-09 D1 corpus against cost** *(0.2, review R7 F-05)*. SPEC-002 R-T11 names the C2, C3 and C4 corpora for the cross-platform D1 comparison; v0.1 of this spec used a sample nightly without a recorded decision. Now: the full set at MILESTONE, RELEASE and weekly; a nightly sample only as a recorded R-27 decision `[confirm]` (C-901-19; SPEC-002 C-18).
- **X-08 Power-cut hardware.** SPEC-010 T-47 may need a physical machine (DN-28, money). Until the owner decides, T-47 runs in virtual machines and its records say so; if virtual machines prove unreliable, the test is reported `not run` rather than replaced. *0.2: the machine and the VM licences are in the cost register (R-160).*
