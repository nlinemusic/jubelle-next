# Implementation tasks (ENV-I)

Assigned by the coordinator (Claude, ENV-C2). From 10 Dec 2026 the implementation agents are **fresh Claude implementation agents** (owner decision OD-910: "continue without Copilot"); GitHub Copilot (OD-907) is on hold. Each agent starts with no prior context and works in its own separate checkout of this repository. Each task file is stored here **before** the task starts and is the task's complete instructions (SPEC-906 §5.4).

## Rules for every task (read before starting)
1. **Sources you may use:** this repository only: `specs/approved/` (the approved specifications), the files the task names, and public standards and public documentation of the libraries the task names. **Never** open, search, clone or cite the legacy repository named in `CLEANROOM.md`, or any other repository; never use MuseScore's or any other notation program's source code, test files or internal names, from the web or from memory. If code you are about to write reproduces someone else's code from memory, discard it and write the code from the specification.
2. **Branch:** work only on the branch the task names, created from the base the task names. Never push to `main`. Never force-push. Touch only the files and directories the task says it owns; if you need to change anything else, stop and say so in your report.
3. **Specification first:** implement what the cited requirement IDs say. Where a spec is unclear or contradicts another, don't guess: implement the safest reading, mark it `// [confirm] SPEC-xxx-R-nn: …` and list it in your report.
4. **Tests:** every requirement you implement has at least one test naming its ID (e.g. `TEST_CASE("SPEC-001-R-012 …")`). Run them. Never weaken or skip a test to make it pass (SPEC-901 §5.1).
5. **Provenance:** each unit (directory) you create gets a `PROVENANCE.json` as SPEC-906 §5.2–5.3 describe (specs implemented, with version and the SHA-256 recorded in `PROVENANCE.md`; session = the task ID; environment `ENV-I`; dependencies by register ID). Every commit message ends with:
   ```
   Jubelle-Session: <task ID>
   Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>
   ```
6. **Before every commit:** `python3 tools/cleanroom_guard.py` must print `clean`.
7. **Dependencies:** only those the task names, fetched by URL with a pinned SHA-256 (ARCHITECTURE §12.2 / D-xx in the specs' `DEPENDENCIES.md`). No package managers, no new dependencies without asking.
8. **No merging (owner decisions OD-902, OD-908).** Nothing is merged into `main` or any shared branch until the first required similarity scan has passed. Branches are **stacked**: a dependent task starts from the reviewed commit of the task it builds on, named in its task file and in `tasks/REVIEWED.md`. Never merge other branches into yours unless the task says so.
9. **Report** (in your final reply to the coordinator, ≤ 40 lines; no pull request): what you implemented (requirement IDs), tests and their results (the command you ran and the counts; "passed" only if you ran it), every `[confirm]`, files changed, anything you were unsure of, and any web page you used.

## Status
Bases are the **reviewed commits** listed in `tasks/REVIEWED.md`, not moving branch tips.
| Task | Title | Base | Branch | State |
|---|---|---|---|---|
| T-M01-00 | Build system, CI and test harness | `main` | `impl/m01-t00-build` | **reviewed and accepted 10 Dec** (5a730c8) |
| T-M01-01 | Core: exact time, IDs, results | 5a730c8 | `impl/m01-t01-core-values` | **reviewed and accepted 10 Dec** (0e1e151) |
| T-M01-02 | Core: persistent containers and hashing | 0e1e151 | `impl/m01-t02-core-persistent` | **reviewed and accepted 10 Dec** (94d5a22) |
| T-M01-03 | Provenance checks (PV-01..PV-18) and notices | 94d5a22 (top of the reviewed stack) | `impl/m01-t03-provenance` | **reviewed and accepted 10 Dec** (eebb7d7) |
| T-M01-04 | The similarity scanner (our own) | eebb7d7 (top of the reviewed stack) | `impl/m01-t04-simscan` | **reviewed and accepted 10 Dec** (1b9abc5); calibration open |
| T-M01-04b | Independent re-implementations, calibration re-run | 1b9abc5 | `impl/m01-t04b-reimpl` | **reviewed and accepted 10 Dec** (484761b); calibration still fails |
| T-M01-04c | Scanner calibration fix | 484761b | `impl/m01-t04c-calfix` | **reviewed 11 Dec** (ae01f97); T-CAL-6 open; owner chose option (b), OD-912 |
| T-M01-04d | General programming-pattern exclusions, re-calibration | ae01f97 | `impl/m01-t04d-boilerplate` | **reviewed 12 Dec** (c17faeb), not accepted as a base; stopped and reported |
| T-M01-05 | (withdrawn: outside contribution quarantined, OD-914) | | `impl/m01-t05-platform` | not used |
| T-M01-06 | (withdrawn: outside contribution quarantined, OD-914) | | `impl/m01-t06-model-structure` | not used |
| T-M01-05b | Platform basics (fresh) | ae01f97 | `impl/m01-t05b-platform` | **reviewed and accepted 15 Dec** (3c07c33) |
| T-M01-06b | Model A1: value types, root, metadata, flows, players, instruments, staves | 3c07c33 | `impl/m01-t06b-model-org` | **reviewed and accepted 15 Dec** (3209dd0) |
| T-M01-06c | Model A2: time, voices, events, notes | 3209dd0 | `impl/m01-t06c-model-time` | **reviewed and accepted 15 Dec** (03f5366) |
| T-M01-07a | Runtime A1: logging (SPEC-002 §5.10), **by Astra (GPT)** | 3c07c33 + coordinator commit | `impl/m01-t07a-runtime-log` | **reviewed and accepted 17 Dec** (d1f772c) |
| T-M01-07b..07e | Astra's further runtime tasks (scheduler, snapshots, audio boundary, I/O lanes) | 3c07c33 | `impl/m01-t07b..07e-*` | **authorised (OD-918); reviewed and accepted 17 Dec** (a203ec5, 0a59099, c772618, d67acbf) |
| T-M01-07f | Settings schema (ARCH-R-43), **by Astra** | 3c07c33 + coordinator commit | `impl/m01-t07f-settings` | **authorised 17 Dec** (OD-920) |
| T-M01-09 | Windows CI configuration | 2b4b3ea | `impl/m01-t09-windows-ci` | **authorised 17 Dec** (OD-917/OD-919) |
| T-M01-04e | Calibration corpus part 1 (foreign code, descriptions) | ae01f97 | `impl/m01-t04e-cal-corpus` | **reviewed and accepted 23 Dec** (53a1011) |
| T-M01-04f | Calibration controls part 2: re-implementations s3 (R-145 D2) | 53a1011 | `impl/m01-t04f-reimpl-s3` | **reviewed and accepted 23 Dec** (cad0509) |
| T-M01-04g | Plant configuration (R-145 D3) and calibration run; R-110 record | cad0509 | `impl/m01-t04g-calibration` | **reviewed 23 Dec** (ab6e8ad); hard cap reached, owner decision needed |
| T-M01-04h | Split-canary localisation defect; CAL-002 | ab6e8ad | `impl/m01-t04h-split-canary` | **reviewed 23 Dec** (a9c3c99) |
| T-M01-10 | M01 candidate branch: join reviewed M01 work | 7c2aaca | `cand/m01` | **reviewed and accepted 24 Dec** (ef076ae; all platforms green) |
| T-M01-11 | Score generator (ORCH-40×300, BB-18×200), 10⁶ sequences, M01 benchmarks | ef076ae | `impl/m01-t11-generator-bench` | **reviewed and accepted 24 Dec** (8989b04) |
| T-M01-12 | Model performance: compact storage (memory budget), allocation-free snapshot acquire, ReplaceItems skips unchanged objects, scoped validation for cell-creating edits | c4cfcbd | `impl/m01-t12-model-perf` | **reviewed and accepted 28 Dec** (3c29579) |
| T-M01-13 | Model memory to budget (typed object access, per-kind storage, slimmer data); TSan/single-thread CI fix | 3c29579 | `impl/m01-t13-model-memory` | **accepted 29 Dec (Linux); Win/mac pending** |
| T-M01-14 | Integration into the M01 candidate; Windows, Debug-CI, grace-undo and voice.move fixes | bef4a39 + cand/m01 ef076ae | `impl/m01-t14-integrate` | **accepted 30 Dec, all platforms** (f9084a2; now cand/m01) |
| T-M01-15 | Model commit cost: scoped validation for deletions, bar map per snapshot, cache bug hunt | 3363895 | `impl/m01-t15-commit-cost` | **accepted on condition 31 Dec** (2e92385; fresh-map test pending) |
| T-M01-04i | Filter standards, R-143, span/type-1; CAL-003 | a9c3c99 | `impl/m01-t04i-tooling` | **reviewed and accepted 23 Dec** (845c6b1) |
| T-M01-04j | Split-file edited recall (seed 4, 75 % vs 90 %) | 845c6b1 | `impl/m01-t04j-split-recall` | **reviewed and accepted 23 Dec** (0ec7911) |
| T-M01-04k | Report validator leak (T-VAL) and seed-7 localisation; CAL-005 | 0ec7911 | `impl/m01-t04k-validator` | **reviewed and accepted 23 Dec** (10cb6fd) |
| T-M01-04l | GPT control set (CONTROLS-GPT-001), committed as received | 10cb6fd | `impl/m01-t04l-gpt-controls` | committed 23 Dec (1c306aa) |
| T-M01-04m | Calibration with GPT controls and new plants; CAL-006 | 1c306aa | `impl/m01-t04m-cal-gpt` | **reviewed and accepted 23 Dec** (f7d6f2a) |
| T-M01-04n | Split-canary insertion check vs 4g region growth; CAL-007 | f7d6f2a | `impl/m01-t04n-canary-4g` | **reviewed and accepted 23 Dec** (3a143be) |
| T-M01-04o | v0.7 blind set BS-001 and sealed regression set | 3a143be | `impl/m01-t04o-blind-set` | **reviewed and accepted 24 Dec** (efc83a6) |
| T-M01-04p | v0.8 blind set BS-002 with REF-001 | efc83a6 | `impl/m01-t04p-blind-set-v08` | **accepted 29 Dec** |
| T-M01-04q | v0.9 blind set BS-003 with REF-002 | 38cfef6 | `impl/m01-t04q-blind-set-v09` | **accepted 30 Dec** (f4e4ea1) |
| T-M01-04r | Calibration record CAL-008, D2/D3 check, ceiling facts, D4 dry-run kit | f4e4ea1 | `impl/m01-t04r-cal008` | **accepted 30 Dec** (50d2bb4) |
| T-M01-04s | New GPT controls into the calibration; CAL-009; dry-run kit moved | 50d2bb4 + gpt2 controls | `impl/m01-t04s-d2-dryrun` | **accepted 30 Dec** (608b706) |
| T-M01-04t | Fix D4 rehearsal findings P1–P17; mini blind set BS-004m for the 7 new candidates | 608b706 + rehearsal records | `impl/m01-t04t-d4-fixes` | **accepted 31 Dec** (bbf7ce4) |
| T-M02-01 | Editing engine A1: undo/redo history, command pipeline | cand/m01 3ca6395 | `impl/m02-t01-history` | **reviewed and accepted 23 Dec** (cf0a9b4) |
| T-M02-02 | Editing engine A2: the rhythm notation engine (SPEC-021 §8) | cf0a9b4 | `impl/m02-t02-rhythm` | **reviewed and accepted 24 Dec** (4c8bd3c) |
| T-M02-03 | Editing engine A3: note input (SPEC-021 §7) | 4c8bd3c | `impl/m02-t03-note-input` | **reviewed and accepted 24 Dec** (82c1b27) |
| T-M02-04 | Incremental model validation (edit latency ≤ 2 ms) | 82c1b27 | `impl/m02-t04-incremental-validation` | **reviewed and accepted 27 Dec** (c4cfcbd) |
| T-M02-05 | Editing engine A4: editing existing music (SPEC-021 §9) | 2ed5cfb | `impl/m02-t05-edit-existing` | **accepted 29 Dec (Linux)** (bef4a39) |
| T-M02-06 | Editing engine A5: copy, cut and paste (SPEC-021 §10) | cand/m01 f9084a2 | `impl/m02-t06-copy-paste` | **accepted 30 Dec (Linux)** (3363895) |
| T-M02-07 | Integrate Astra's and Dot's selection, M03 and test branches; adapt to the current model | 3363895 + six outside branches | `integ/m02-m03-outside` | **authorised 31 Dec** (OD-948) |
| T-M02-03-selection | Selection and Find & Select (SPEC-023), **by Astra** | cf0a9b4 | `impl/m02-t03-selection` | **reviewed and accepted 27 Dec** (9e8496e; OD-929) |
| T-M01-06d | Model A3: attachments and spanners | 03f5366 | `impl/m01-t06d-model-attach` | **reviewed and accepted 16 Dec** (2829483) |
| T-M01-06e | Model A4: structure, navigation, tempo, swing, keys | 2829483 | `impl/m01-t06e-model-structure` | **reviewed and accepted 16 Dec** (6291300) |
| T-M01-06f | Model A5: layouts and condensing data | 6291300 | `impl/m01-t06f-model-layouts` | **reviewed and accepted 17 Dec** (2b4b3ea) |
| T-M01-06g | Model A6: Jubelle-specific data; R-064 layout sets | 2b4b3ea | `impl/m01-t06g-model-jubelle` | **authorised 17 Dec** (OD-917) |
| later | logging, scheduler, settings (SPEC-002); the model (SPEC-001) in several tasks; invariant checker; snapshots; score generator | — | — | written after phase 1 is reviewed |


## Outside agents' work (OD-946, OD-947, OD-948)
| Requirement | Agent | Branch | Base | Status |
|---|---|---|---|---|
| SPEC-010-R-63, R-67 (backup naming/location; storage warning) | Dot | `impl/m03-dot-backup-organization` 29a86f3 | `ed705ba` (Astra's T-M03-13) | done by Dot; awaiting review/integration (T-M02-07) |
| M03 T01–T14 native format, archives, verification, backups, save hardening | Astra | `impl/m03-t14-recovery-collisions` a88ee6a | `55ad6fa` | awaiting review/integration (T-M02-07) |
| SPEC-023 selection: navigation, chord position, pitch class, ranges, tuplets, beats/ties, jazz markings, seeds | Astra | `impl/m02-selection-seeds` b3996ca | 9e8496e (accepted, OD-929) | awaiting review/integration (T-M02-07) |
| SPEC-023 simple filters (noteheads, parentheses, visibility, grace, strings, percussion) | Dot | `impl/m02-dot-selection-filters` 59f1d3b | — | awaiting review/integration (T-M02-07) |
| Independent regression tests (chord position; jazz turn and shake) | Dot | `test/m02-dot-chord-selection` abdfac7, `test/m02-dot-jazz-markings` 603eea2 | — | awaiting review/integration (T-M02-07) |
| Owner-set ownership | Astra: complex/multi-movement selection, query parsing/serialisation, displayed-pitch search, selection restoration, background search, advanced navigation, Jazz Turn and Shake planning. Dot: simple filters, independent selection tests, backups R-63/R-67, marking/ornament/tremolo/spanner/text selection. | | | coordinator plans no agent of its own in these areas |

Claude keeps review, integration and scan responsibility. (Correction, OD-948: the `impl/m03-t01`..`t14` chain is Astra's, not Dot's.) No other M03 task is reassigned until coordinated.

## Team responsibilities (OD-949, 31 Dec 2026)
Astra: scanner engineering (`WP-SCANNER-COMPLETION-001`), complex implementation, fixes. Dot: selection features and tests, M06 accidentals, isolated packages. Claude: independent review, scanner acceptance, integration, milestones, specifications. No one certifies their own work. Handoffs are in `jubelle-next-specs/handoff/astra/` and `handoff/dot/`.

| Package | Agent | Branch | Status |
|---|---|---|---|
| WP-SCANNER-COMPLETION-001 | Astra | `impl/m01-t04u-gate-tooling` from `bbf7ce4` | issued 31 Dec |
| FIX-2026-12-31 A1, A2 (selection) | Astra | `impl/m02-selection-beat-extension` | issued 31 Dec; **A1 critical** |
| FIX-2026-12-31 A3 to A6 (fonts) | Astra | `impl/m05-astra-fonts` 544c115 | corrections needed |
| FIX-2026-12-31 A7, A8 (saving) | Astra | `impl/m03-astra-review-fixes` from `a88ee6a` | issued 31 Dec |
| FIX-2026-12-31 D1, D2 (backups) | Dot | `impl/m03-dot-review-fixes` from `29a86f3` | issued 31 Dec |
| WP-M06-ACCIDENTALS-001 | Dot | `impl/m06-dot-accidentals` | issued 31 Dec |
| Selection filters and musical markings | Dot | 59f1d3b, 5a1a2c6 | accepted for integration; 5a1a2c6 follows T-M02-07 |
| T-FS-00 first sound: interfaces and folders | Claude agent | `impl/m09-fs0-interfaces` from `0212896` | authorised 31 Dec (OD-919, OD-949) |
