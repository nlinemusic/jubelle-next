# M01 exit checklist (coordinator; updated 17 Dec 2026)
Source: `ROADMAP.md` v0.3 M01 scope and exit criteria. Status: **done** = reviewed and recorded in `REVIEWED.md` with green Linux CI; **in progress**; **todo** (authorised, not started); **blocked** (needs an owner action). Nothing is merged (OD-908); "done" means accepted on a stacked branch.

## Scope items
| Item | Status | Evidence / owner |
|---|---|---|
| core: rationals, time, IDs, results | done | T-M01-01 `0e1e151` |
| core: persistent containers, hashing | done | T-M01-02 `94d5a22` |
| core: logging | done | T-M01-07a `d1f772c` (Astra); RT worst-case latency unverified |
| core: task scheduler | done | T-M01-07b `a203ec5` (Astra) |
| core: settings schema | done | T-M01-07f `a2eb348` (Astra) |
| platform basics | done | T-M01-05b `3c07c33` |
| model §5.1–5.5 organisation | done | T-M01-06b `3209dd0` |
| model §5.6–5.7 time, events, notes | done | T-M01-06c `03f5366` |
| model §5.8–5.9 attachments, spanners | done | T-M01-06d `2829483` |
| model §5.10–5.12 structure, tempo, keys | done | T-M01-06e `6291300` |
| model §5.13–5.14 layouts, condensing | done | T-M01-06f `2b4b3ea` |
| model §5.15 Jubelle data | done | T-M01-06g `2dffefe` |
| model §8.2 transactions, §8.4 notifications, §8.7 model snapshots | done | T-M01-06h `7c2aaca` (GPT, OD-921); one validator entry point still open |
| invariant checker (single entry point) | in progress | three levels exist (`validate_all`, `validate_complete`, `validate_document`); unify in 06h |
| snapshot publication and reclamation (runtime) | done | T-M01-07c `0a59099` (Astra) |
| audio boundary, I/O lanes (runtime) | done | T-M01-07d `c772618`, 07e `d67acbf` (Astra; 07e still receiving pushes) |
| `jubelle-cli` skeleton | done | T-M01-00 |
| build with pinned dependencies (SHA-256) | done | T-M01-00 |
| sanitizer builds, single-thread mode | done | every CI run (ASan+UBSan, TSan, single-thread) |
| provenance scaffolding | done | T-M01-03; PV checks pass on every branch |
| similarity-scan tool | blocked | tool exists (T-M01-04..04c); SPEC-906 v0.5 approved (OD-920); preconditions D1–D4 outstanding; no isolated scan environment (owner) |
| deterministic score generator | done (T-M01-11) | T-M01-08a `259a9aa` plans rhythms, pitches, chords (tests/jg1); building real scores still open |

## Exit criteria
| Criterion | Status | Note |
|---|---|---|
| every SPEC-001 invariant has a test | in progress | INV-001..052 covered for §5.1–5.14 objects; §5.15 and §8 remain |
| 10⁶ random primitive-operation sequences preserve invariants | **done** (T-M01-11, 0 failures) | each task runs 10⁵; a 10⁶ run is part of T-M01-08 |
| snapshot cost ≤ 50 µs for a single-note edit on ORCH-40×300 | **done** for the snapshot itself (6 µs median, p99 21–34 µs); whole-document validation on commit is 3 s (T-M02-04) | needs 06h + generator |
| generator produces ORCH-40×300 and BB-18×200 deterministically | **done** (T-M01-11) | T-M01-08 |
| model memory within budget (ARCH §8.7) | **miss**: 414 MiB vs 120 MB after T-M01-12 (snapshots and acquire now within budget); T-M01-13 in progress | T-M01-08 |
| both platforms green | **done**: `cand/m01` ef076ae green on Linux, Windows and macOS in every flavour incl. ASan (runs 51477539258, 51477543219) | run 50147596578 (06f branch): **macOS debug and release green**; Windows failed at configure (no Visual Studio 2022 on the windows-2025 image); fix in T-M01-09 |
| owner check: plain-language model summary | todo | after 06g |
| similarity scan validated before engine code is merged | **blocked** | spec approved (OD-920); D2 and D3 met; first R-110 record CAL-001 (T-M01-04g) **reaches the R-136 hard cap** and misses the split canary on 2 of 4 seeds: gates blocked until investigation and owner decision; then blind classification (operator) and dry run D4; owner's isolated scan project (OD-903) |

**Critical path (22 Dec):** most remaining exit criteria (benchmarks on ORCH-40×300, both platforms green on the whole code, 10⁶ sequences) need the separate branches combined. OD-915 item 2 requires a similarity scan before streams are joined, so the scan (R-145 D1–D4, T-M01-04e/04f, and the owner's isolated scan project) is on the critical path unless the owner allows a joined candidate branch before the scan.

**22 Dec, OD-922:** the owner authorised a joined candidate branch `cand/m01` before the scan, finishing M01 on it, and starting M02. Integration is T-M01-10.

**23 Dec, scanner status:** CAL-007 meets every detection target on every seed (both plant draws, split canary on all 24 runs); tooling gaps closed (04i, 04k, 04n). Remaining before a gate may rely on calibration: owner approval of SPEC-906 v0.7; the v0.7 blind set and sealed regression set (tooling, after approval); blind classification by two fresh, independent operators (fresh GPT chats); owner's ceiling decision; dry run D4.
