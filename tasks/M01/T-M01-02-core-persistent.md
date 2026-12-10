# T-M01-02 Core: persistent containers and hashing
**Branch:** `impl/m01-t02-core-persistent` from the reviewed T-M01-01 commit `0e1e151` (branch `impl/m01-t01-core-values`, which builds on T-M01-00). Also update `src/core/PROVENANCE.json` (U-mod-core) so it describes the real `jubelle_core` unit: the requirements T-M01-01 implemented (SPEC-001-R-001, R-002, R-035, R-036, R-038, R-040, R-155, R-156, R-216; SPEC-002-R-76, R-77, R-78, R-80, R-88, R-120, R-122; SPEC-001-R-179 codes) with T-M01-01's commit `ed1d517`, plus your own. **Owns:** `src/core/persistent/`, `src/core/hash*`, `tests/core/persistent/`. Read `tasks/README.md` first.

**Specs:** SPEC-001 §8.7 (snapshots and concurrency) and its §2 literature list (persistent data structures: Driscoll et al. 1989; Okasaki 1998; Bagwell 2001), SPEC-002 §5.2–5.3 (publishing snapshots, reclamation: the containers must be safe to share read-only across threads), §5.11 (deterministic iteration order), SPEC-900 (snapshot cost O(change), ROADMAP M01 exit: ≤ 50 µs for a single-note edit on ORCH-40×300: provide a micro-benchmark).

**Do:** an immutable persistent vector and a persistent hash map (hash array mapped trie) with structural sharing; a deterministic, seedless hash for keys (identical on Windows and macOS); iteration order deterministic.

**Acceptance:** tests per requirement; property tests comparing against `std::vector`/`std::map` over ≥ 10⁵ random operation sequences; a benchmark reporting update cost at 10³–10⁶ elements; sanitizers and ThreadSanitizer (concurrent readers) clean; guard clean.
