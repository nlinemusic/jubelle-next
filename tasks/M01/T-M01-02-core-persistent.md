# T-M01-02 Core: persistent containers and hashing
**Branch:** `copilot/m01-t02-core-persistent` from `copilot/m01-t00-build`. **Owns:** `src/core/persistent/`, `src/core/hash*`, `tests/core/persistent/`. Read `tasks/README.md` first.

**Specs:** SPEC-001 §8.7 (snapshots and concurrency) and its §2 literature list (persistent data structures: Driscoll et al. 1989; Okasaki 1998; Bagwell 2001), SPEC-002 §5.2–5.3 (publishing snapshots, reclamation: the containers must be safe to share read-only across threads), §5.11 (deterministic iteration order), SPEC-900 (snapshot cost O(change), ROADMAP M01 exit: ≤ 50 µs for a single-note edit on ORCH-40×300: provide a micro-benchmark).

**Do:** an immutable persistent vector and a persistent hash map (hash array mapped trie) with structural sharing; a deterministic, seedless hash for keys (identical on Windows and macOS); iteration order deterministic.

**Acceptance:** tests per requirement; property tests comparing against `std::vector`/`std::map` over ≥ 10⁵ random operation sequences; a benchmark reporting update cost at 10³–10⁶ elements; sanitizers and ThreadSanitizer (concurrent readers) clean; guard clean.
