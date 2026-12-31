# REF-001 / E05: Disjoint sets (union–find)

## Summary
A structure that keeps a partition of elements into disjoint sets and answers which set an element belongs to. Each set is a tree of parent links whose root is the set's representative. **Find** follows parent links to the root; **union** links the root of one tree under the root of the other. Two heuristics keep trees shallow: **union by rank** (or by size), which hangs the smaller tree under the larger, and **path compression** (or path halving or splitting), which shortens the path walked by a find.

## Defining operations (X2)
- **E05-D1** A parent link per element, initialised so that every element is the root of its own one-element tree (make-set). How a root is marked is E05-O7 *(narrowed by R-REFSET-001)*. Status: `citable` (REF-002).
- **E05-D2** Find: follow parent links until reaching a root. Status: `citable` (REF-002).
- **E05-D3** Union: find both roots; if they differ, make one root the parent of the other. Status: `citable` (REF-002).
- **E05-D4 Only where the quoted text names the heuristic or asks for near-constant amortised time:** union by rank or by size (a rank or size per root, comparison of the two, increment of rank on equal ranks or addition of sizes); path compression (re-pointing visited elements to the root). CLRS §21.3; Tarjan 1975. Status: `citable` (REF-002).

## Optional choices (always counted)
- **E05-O1** Names (`parent`, `rank`, `size`, `find`, `unite`, `join`, `merge`, `DSU`, `UnionFind`).
- **E05-O2** Rank versus size; which root becomes the parent on a tie; whether union returns a bool, the new root, or nothing.
- **E05-O3** Compression form: full path compression (recursive or two-pass), path halving, path splitting (Tarjan and van Leeuwen 1984).
- **E05-O4** Storage layout: separate arrays, array of structs, negative sizes stored in the parent slot, map-based for non-integer keys.
- **E05-O5** Growth policy (fixed size, add-element operation), set counting, bounds checking and error policy.
- **E05-O6** Helper boundaries (a `connected`/`same` query, a `count` member).
- **E05-O7** *(added by R-REFSET-001)* How a root is marked and initialised: the element as its own parent (as CLRS and Sedgewick–Wayne show), a sentinel such as −1, or a negative size; the marker value is a counted literal.

## Citations
- T. H. Cormen et al., *Introduction to Algorithms*, 3rd ed., MIT Press, 2009, ch. 21 (§21.1 operations, §21.3 disjoint-set forests: union by rank and path compression). [verify citation] paid-only (OD-930: not relied on)
- R. Sedgewick, K. Wayne, *Algorithms*, 4th ed., 2011, §1.5 (case study: union-find; quick-find, quick-union, weighted quick-union, path compression). https://algs4.cs.princeton.edu/15uf/ *(verified by R-REFSET-001)* [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) for E05-D2 and E05-D3 only (A-REFSET-002, 29 Dec 2026, public site; it gives union by size and path compression in the main text but union by rank only as an exercise, and does not state the initialisation in words; see VERIFY-1)
- R. E. Tarjan, "Efficiency of a good but not linear set union algorithm", *Journal of the ACM* 22(2):215–225, 1975.
- R. E. Tarjan, J. van Leeuwen, "Worst-case analysis of set union algorithms", *Journal of the ACM* 31(2):245–281, 1984.
- *(added by A-REFSET-002, REF-002)* Wikipedia, "Disjoint-set data structure", public web page, copy as served 29 Dec 2026 (stored copy of 14 Dec 2026), https://en.wikipedia.org/wiki/Disjoint-set_data_structure , passages on making sets, find, union, union by rank and by size, and path compression. [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) for E05-D1, E05-D2, E05-D3, E05-D4 (A-REFSET-002; see VERIFY-1)
- B. A. Galler, M. J. Fischer, "An improved equivalence algorithm", *Communications of the ACM* 7(5):301–303, 1964.
