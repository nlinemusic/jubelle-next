# REF-001 / E03: Binary search and its conventions

## Summary
Binary search finds a key, or the place where it would go, in a sequence already sorted by the same order. It keeps an interval of candidate positions, compares the key with the element in the middle of the interval, and discards the half that cannot contain the answer, until the interval is empty or a single position. Variants differ in what they return: any matching position, the first position whose element is not less than the key (**lower bound**), the first position whose element is greater than the key (**upper bound**), or both (**equal range**).

## Defining operations (X2)
- **E03-D1** An interval of candidate positions on a sorted sequence; computing a middle position inside it; one comparison (or a three-way comparison) of the key with the middle element; replacing the interval with the half that can still hold the answer; stopping when the interval is empty or a single position. Knuth §6.2.1 (Algorithm B); CLRS Exercise 2.3-5; Bentley Column 4. Status: `citable` (REF-002).
- **E03-D2** The comparison must precede the choice of half (order dependency); the midpoint must lie inside the current interval. Status: `citable` (REF-002).

## Established conventions (X3)
- **E03-C1** In C++, a range given as first and one-past-last (half-open, `[first, last)`), as the standard library does; see E29. ISO/IEC 14882 [iterator.requirements.general], [alg.binary.search]. Status: `citable` (REF-002).
- **E03-C2** In C++, the meanings of `lower_bound`, `upper_bound`, `equal_range` and `binary_search` are those of [alg.binary.search]; calling them is X1. Code that reimplements one of them, under the standard name, has the meaning fixed but every other choice (E03-O) still counted; the name of the reimplementing function is the code's own choice, not required by the standard, and is counted under E03-O1 *(narrowed by R-REFSET-001)*. Status: `citable` (REF-002).
- *(E03-C3 moved to E03-O11 by R-REFSET-001.)*

## Optional choices (always counted)
- **E03-O1** Names (`lo`, `hi`, `mid`, `first`, `count`, `step`, `findIndex`, `search`).
- **E03-O2** Interval convention when not tied to the C++ standard library: inclusive upper bound (`[lo, hi]`, as Knuth and CLRS show), half-open (`[lo, hi)`), or position plus count (`first`, `count`, `step`). The inclusive form appearing in a textbook does not make it defining.
- **E03-O3** Which variant is computed (any match, lower bound, upper bound, last not greater, insertion point) when the quoted text does not say.
- **E03-O4** Failure result: −1, the insertion point, `-(insertion point) - 1`, `last`, an empty optional, a bool with an out parameter, an exception.
- **E03-O5** Returning a pair, a struct, or an index; helper decomposition (a `bound` helper shared by two public functions).
- **E03-O6** Two-way versus three-way comparison per step; early exit on equality.
- **E03-O7** Loop condition form (`lo < hi`, `lo <= hi`, `count > 0`), and recursive versus iterative form.
- **E03-O8** Comparator parameter, projection, and tolerance for floating-point keys (any tolerance value is a counted literal).
- **E03-O9** Linear fallback for short ranges and its cutoff value; interpolation search; exponential (galloping) search front-end.
- **E03-O10** Handling of empty input, unsorted input, duplicates beyond what the variant implies.
- **E03-O11** *(was E03-C3; moved by R-REFSET-001)* The midpoint expression: `low + (high - low) / 2`, an unsigned shift of the sum, `(low + high) / 2`, or a step-halving form. Bloch 2006 recommends overflow-safe forms as a fix and offers more than one, so the source leaves the expression open; computing some midpoint inside the interval is E03-D1, the expression chosen is counted.

## Citations
- D. E. Knuth, *The Art of Computer Programming*, vol. 3, 2nd ed., Addison-Wesley, 1998, §6.2.1 (searching an ordered table; Algorithm B, binary search). [verify citation] paid-only (OD-930: not relied on)
- T. H. Cormen et al., *Introduction to Algorithms*, 3rd ed., MIT Press, 2009, Exercise 2.3-5 (binary search). [verify citation] paid-only (OD-930: not relied on)
- J. Bentley, *Programming Pearls*, 2nd ed., Addison-Wesley, 2000, Column 4 (writing correct programs: binary search) and Column 9 (code tuning: binary search). [verify citation] paid-only (OD-930: not relied on)
- J. Bloch, "Extra, Extra – Read All About It: Nearly All Binary Searches and Mergesorts are Broken", Google Research blog, 2 June 2006. https://research.google/blog/extra-extra-read-all-about-it-nearly-all-binary-searches-and-mergesorts-are-broken/ [verify citation] (A-REFSET-002: opened; it gives overflow-safe midpoint forms (E03-O11) and states the method only as code, not in prose; supports no D or C item)
- ISO/IEC 14882:2020, [alg.binary.search] and [iterator.requirements.general]. https://eel.is/c++draft/alg.binary.search [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) working draft at commit 52a6c452, [alg.binary.search] (26.8.4) and [iterator.requirements.general] (24.3.1) for E03-C1 and E03-C2 (A-REFSET-002, 29 Dec 2026; see VERIFY-1)
- *(added by R-REFSET-001, OD-930)* R. Sedgewick, K. Wayne, *Algorithms*, 4th ed., public site §1.1 "Programming Model" (binary search as the running example), https://algs4.cs.princeton.edu/11model/ (section title checked on the site's contents page). [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) for E03-D1 and E03-D2 (A-REFSET-002, 29 Dec 2026, public site; see VERIFY-1)
