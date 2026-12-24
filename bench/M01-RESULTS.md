# M01 exit measurements (T-M01-11)

Measured on 24 Dec 2026 by the implementation session T-M01-11 (ENV-I), on branch `impl/m01-t11-generator-bench`, Release build (`linux-clang-release`, check level 0; local link with lld).

**Machine:** a cloud development VM: Intel Xeon processor at 2.10 GHz, 2 hardware threads, 7.8 GiB memory, Linux 6.18. This is **not a reference machine** (SPEC-900-R-01, R-02: RM-W0 needs 4 cores and 8 threads, 16 GB). It is not registered in a machine register (R-05), no B-CAL was run (R-06) and the conditions of R-08/R-09 were not checked. By SPEC-900-R-04 these numbers are evidence for the owner, not reference results. Timings varied by about 25% between runs on this shared VM (generation: 4.36 s and 5.54 s median in two runs).

**Commands:** `jubelle_m01_bench` (all of 3 and 4 below and generation cost); `jubelle_jg1_generator_tests full` (criterion 1); `ctest -R "SPEC-001-R-201 M01"` (criterion 2).

| # | Criterion (source) | Measured | Budget | Result |
|---|---|---|---|---|
| 1 | Generator: ORCH-40×300 and BB-18×200 as model documents, deterministic, full validator passes (ROADMAP M01; SPEC-900-R-21 to R-25; SPEC-001-R-208) | Both documents built through primitives only; generated twice, `Score ==` and canonical dumps equal; `validate_document` (the strongest validator) reports no violation | same seed → byte-identical canonical dump; all invariants hold | **pass** |
| 1a | Generation cost, ORCH-40×300 in memory, single-threaded (SPEC-900-R-28) | median 4.36 s (run 1), 5.54 s (run 2), n = 5 each | ≤ 5 s on a reference machine | **inconclusive**: under in one run, over in the other, on a slower-than-reference VM |
| 2 | 10⁶ random primitive-operation sequences preserving the invariants, Release (ROADMAP M01; SPEC-901 §6; SPEC-001-R-201) | **1 000 000 run** (8 shards × 125 000, seeds 1–8): 853 113 applied, 748 891 committed (full validator passed), 104 222 rejected by the validator, 146 887 failed, every one of them an intended failure (wrong old value); 0 property failures. About 30 s per shard alone | 10⁶ | **pass** |
| 3a | Single-note edit publishes a snapshot, validation **off** (task; O(change)) | median **6.2 µs**, p99 **21.2 µs**, max 95.6 µs (n = 2 000 edits, HOT). Of the median: 6.0 µs Set + apply (path copy), 0.23 µs change record + snapshot prepare + publish. Run 1: median 7.8 µs, p99 34.3 µs | ≤ 50 µs | **pass** (p99) |
| 3b | The same, validation **on** (`ModelDocument::submit`, which runs `validate_document` on the whole document) | median **3.05 s**, p99 3.72 s (n = 20; p99 = max). `validate_document` alone: median 2.67 s | ≤ 50 µs | **miss** (about 60 000×) |
| 3c | Snapshot acquisition (SPEC-001-R-194) | median 94 ns, p99 109 ns; 1 allocation in 20 000 acquisitions | ≤ 1 µs, allocate nothing | time **pass**; "allocate nothing" **not met** strictly (one allocation, cause not investigated) |
| 4 | Model memory, ORCH-40×300 (ARCH §8.7 as SPEC-900 PB-113: model + 1 000-step history + derived indexes) | **508.0 MiB** accounted (model 507.0 MiB; history of 1 000 single-note steps 0.98 MiB as primitive records); resident set 731 MiB | MUST ≤ 120 MB, SHOULD ≤ 80 MB | **miss** (4.4×) |
| 4a | Bytes per event (PB-119) | 3 564 B per event (1 179 B per object, 450 929 objects) | ≤ 800 B | **miss** |
| 4b | Holding one superseded snapshot after a single-note edit (SPEC-001-R-194) | 97.2 KiB | ≤ 64 KB | **miss** |

## Notes on the results

- **Memory (4, 4a, 4b).** `sizeof(model::Object)` is 912 bytes, because `ObjectData` is a `std::variant` sized by its largest alternative, and the persistent object table stores objects by value. Most objects (notes, events, attachments) need far less. This alone is about 392 MiB of the 507 MiB. A single-note edit copies the persistent map's path, whose nodes hold these large objects, which is why one superseded revision costs 97 KiB. Meeting PB-113 needs a model representation change (smaller per-kind storage behind the variant). That is outside this task (no `src/` changes were made).
- **Validation on (3b).** The model's transaction path validates the whole document on every commit (`validate_transaction`, `[confirm] SPEC-001-R-180: general incremental validation remains open`). The incremental validator of SPEC-001-R-180 is what would bring 3b toward 3a. Without validation, publication is O(change) and well inside 50 µs.
- **What 3a contains.** `make_set` + `apply_primitive` + a `ChangeSet` record + the snapshot domain's `prepare`/`publish`: the same calls `ModelDocument` makes, minus validation, minus its change summary and minus notification queues. Reclamation (`batch`) runs outside the timed interval.
- **History (4).** There is no undo-history module on this branch (T-M02-01 is on another branch), so the 1 000 steps are counted as their primitive records, which is what an operation history holds. If every superseded revision were also kept as a snapshot, that would add 96.3 MiB.
- **Accounted memory.** The bench replaces the global allocation functions and counts the live bytes requested (allocator overhead excluded). The resident set is printed beside it.

## JG1 frozen counts (SPEC-900-R-21), generator version JG1

| Count | ORCH-40×300 | A.5 | BB-18×200 | A.5 |
|---|---|---|---|---|
| players / staves / bars | 37 / 40 / 300 | | 17 / 18 / 200 | |
| staff-bars / active | 12 000 / 12 000 | 12 000 | 3 600 / 2 789 | |
| events (rests) | 149 179 (9 739) | ≈ 150 000 (−0.5%) | 24 320 (1 142) | ≈ 23 000 (+5.7%) |
| notes (tied notes) | 167 492 (7 990) | ≈ 175 000 (−4.3%) | 27 771 (1 191) | ≈ 26 000 (+6.8%) |
| tuplets | 2 068 | | 871 | |
| attachments (lyrics, chord symbols) | 95 842 (13 541, 0) | ≈ 95 000 (+0.9%) | 17 691 (0, 720) | ≈ 16 000 (+10.6%) |
| spanners | 11 151 | ≈ 15 000 (**−25.7%**) | 2 473 | ≈ 3 500 (**−29.3%**) |
| objects | 450 929 | | 79 250 | |
| canonical dump SHA-256 | `29074b509ee8fa82ecd53d4c9f0660a1568db7109a6d423fa6c0558175053269` | | `01720b7c4f90b911d32d98cf48abc036d63da49a181f08f1c783f925ba882ab4` | |
| canonical dump size | 337 908 783 B | | 57 333 071 B | |

The two spanner counts are more than 15% below A.5, so R-21 asks for a check against Appendix A. A.4's own rates give about 12 000 spanners for ORCH-40×300 (hairpins 0.45 × 12 000 = 5 400; slurs 0.6 on 30 staves and 0.5 on 6, over 300 bars = 6 300; pedal 150; octave, trill and glissando lines about 120) and about 2 700 for BB-18×200. A.5's 15 000 and 3 500 do not follow from A.4. The generator realises 5 442 slurs (fewer than 6 300 because slurs do not overlap and both ends must be sounding events), 5 392 hairpins, 150 pedal lines, 71 octave lines, 58 trills, 34 glissandos, 2 voltas and 2 ritardandos. These are recorded as the confirmed counts, `[confirm]` with the owner or coordinator as a correction to A.5. No native file or MusicXML size exists yet (no SPEC-010 or SPEC-012 implementation on this branch).
