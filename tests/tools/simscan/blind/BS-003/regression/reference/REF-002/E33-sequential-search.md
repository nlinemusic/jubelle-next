# REF-001 / E33: Sequential (linear) search

## Summary
Examine the elements of a sequence one after another, from the first, until one satisfies the test or the sequence ends.

## Defining operations (X2)
- **E33-D1** A single pass over the sequence in order, applying the test to each element, stopping at the first success, and reporting failure after the last element. Knuth §6.1 (Algorithm S). Status: `citable` (REF-002).
- **E33-D2** In C++, calls to `std::find`, `std::find_if`, `std::any_of` and similar are X1 ([alg.find]). Status: `citable` (REF-002).

## Optional choices (always counted)
- **E33-O1** Names; helper boundaries.
- **E33-O2** Direction (from the end), sentinel technique (Knuth §6.1 Algorithm Q), loop form (index, iterator, range-for).
- **E33-O3** Result on failure (−1, `end`, empty optional, null, exception) and on success (index, iterator, pointer, reference, copy).
- **E33-O4** Whether all matches, the last match or a count are returned when the quoted text asks only for a match.
- **E33-O5** Move-to-front or transposition heuristics; early-exit conditions beyond the test.

## Citations
- D. E. Knuth, *The Art of Computer Programming*, vol. 3, 2nd ed., 1998, §6.1 (sequential searching; Algorithms S and Q). [verify citation] paid-only (OD-930: not relied on)
- ISO/IEC 14882:2020, [alg.find]. https://eel.is/c++draft/alg.find [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) working draft at commit 52a6c452: [alg.find] 26.6.6 and [alg.any.of] 26.6.2 (added: `any_of` is there, not in [alg.find]) for E33-D2 (A-REFSET-002, 30 Dec 2026; see VERIFY-1)
- *(added by R-REFSET-001, OD-930)* B. N. Miller, D. L. Ranum, *Problem Solving with Algorithms and Data Structures using Python*, open textbook on Runestone Academy, §"The Sequential Search", https://runestone.academy/ns/books/published/pythonds/SortSearch/TheSequentialSearch.html [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) §6.3 "The Sequential Search" for E33-D1 (A-REFSET-002, 30 Dec 2026; see VERIFY-1)
