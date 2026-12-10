# T-M01-01 Core: exact time, IDs, results
**Branch:** `impl/m01-t01-core-values` from the reviewed T-M01-00 commit `5a730c8` (branch `impl/m01-t00-build`). **Owns:** `src/core/rational*`, `src/core/time*`, `src/core/id*`, `src/core/result*`, `tests/core/values/`. Read `tasks/README.md` first.

**Specs:** SPEC-001 §5.1 (fundamental value types), §5.6.3–5.6.4 (durations and positions), §6.1 (IDs), §8.5 (errors); SPEC-002 §5.8 (error handling: results, no exceptions across module boundaries) and §5.11 (determinism).

**Do:** exact rational durations and positions (normalised, overflow detected and reported as an error result, never wrapped or rounded); the ID type and its allocator as §6.1 specifies; a result type for errors per SPEC-002 §5.8. No floating point anywhere in these types.

**Acceptance:** a test per requirement ID; property tests (your own small seeded generator; record the seed on failure) for arithmetic laws and normalisation over ≥ 10⁵ random cases; ASan/UBSan clean; guard clean.
