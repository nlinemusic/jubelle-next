# REF-001 / E01: Comparison sorts (insertion, selection, merge, quick, heap)

## Summary
Five classic in-memory sorts that order a sequence by comparing pairs of elements.
- **Insertion sort** keeps a sorted prefix and grows it one element at a time: the next element is moved left past every larger element of the prefix and dropped into the gap.
- **Selection sort** repeatedly finds the smallest element of the unsorted remainder and exchanges it into the first unsorted position.
- **Merge sort** divides the sequence into two parts, sorts each, and combines the two sorted parts by repeatedly taking the smaller front element.
- **Quicksort** picks a pivot, rearranges the sequence so that elements not greater than the pivot precede elements not smaller than it (partition), and sorts the two sides.
- **Heapsort** arranges the sequence as a binary max-heap, then repeatedly exchanges the root (the maximum) with the last element of the heap, shrinks the heap by one and restores the heap property from the root downward.

## Defining operations (X2)
- **E01-D1 Insertion:** a sorted prefix; for each next element, comparison with prefix elements from the right end and shifting (or exchanging) larger ones one place right until its place is found. Knuth §5.2.1; CLRS §2.1. Status: `citable` (REF-002).
- **E01-D2 Selection:** finding the minimum (or maximum) of the unsorted part and exchanging it into place, repeated over the shrinking part. Knuth §5.2.3. Status: `citable` (REF-002).
- **E01-D3 Merge sort:** split into two subsequences, sort both, then a two-way merge that compares the front elements and outputs the smaller, then appends the remainder of whichever input is not exhausted. The merge needs both sorted halves (order dependency). Knuth §5.2.4; CLRS §2.3.1. Status: `citable` (REF-002).
- **E01-D4 Quicksort:** a partition step around a pivot, followed by sorting each side; the partition must precede the recursive sorts (order dependency). Hoare 1962; CLRS ch. 7. Status: `citable` (REF-002).
- **E01-D5 Heapsort:** a build-heap phase followed by a repeated extract phase (exchange root with last, reduce heap size, sift down from the root). Building must precede extraction. Williams 1964; Floyd 1964; CLRS §6.4; Knuth §5.2.3. Status: `citable` (REF-002).
- *(E01-D6 moved to E01-O14 by A-REFSET-002: no free source opened states the tie mechanism; see VERIFY-1.)*
- **E01-D7 Standard library:** calls to the language's sorting facilities (in C++, `std::sort`, `std::stable_sort`, `std::partial_sort`, `std::make_heap`/`std::sort_heap`) with their required arguments are X1 (ISO/IEC 14882 [alg.sorting]), not X2. Status: `citable` (REF-002).

## Optional choices (always counted)
- **E01-O1** Names of the sort, its helpers and variables (for example `merge`, `partition`, `heapify`, `siftDown`, `aux`, `lo`, `hi`, `mid`).
- **E01-O2** Helper boundaries: whether the merge, partition or sift-down is a separate function, what it takes (array and indices, iterators, spans) and what it returns (pivot index, a pair of bounds, nothing).
- **E01-O3** Tie handling and comparison operator (`<` versus `<=`) when stability is not required; comparator parameter or fixed `operator<`.
- **E01-O4** Pivot rule: first, last (as CLRS §7.1 shows), middle, median of three, random, ninther.
- **E01-O5** Partition scheme: Lomuto (CLRS §7.1), Hoare (CLRS Problem 7-1), three-way (Bentley and McIlroy 1993; Sedgewick and Wayne §2.3); where the pivot ends up; how equal keys are distributed.
- **E01-O6** Small-array cutoff and its value (for example switching to insertion sort below 8, 10, 16 or 32 elements); introsort-style depth limits and their formula.
- **E01-O7** Recursion structure: top-down or bottom-up merge sort; recursion on the smaller side with a loop on the larger; explicit stack.
- **E01-O8** Merge buffer policy: one buffer allocated once, per call, or in place; copying back versus alternating roles; **sentinel values** at the ends of the halves (CLRS §2.3.1 shows them; they are not part of the method).
- **E01-O9** Split point (floor or ceiling of the midpoint; how it is computed).
- **E01-O10** Heap indexing (0-based children 2i+1, 2i+2, or 1-based 2i, 2i+1 as CLRS shows); iterative or recursive sift-down; build by sift-down from the last parent (Floyd) or by repeated insertion.
- **E01-O11** Insertion by shifting versus by exchanging; sentinel at position 0; binary insertion.
- **E01-O12** Edge-case handling: empty or one-element input, null pointers, early exit when already sorted, error reporting.
- **E01-O13** Loop direction and bounds other than those listed as defining (for example scanning the prefix from the left).
- **E01-O14** *(was E01-D6; moved by A-REFSET-002, REF-002)* The tie rule that gives stability in insertion and merge sort (not moving an element past an equal one; in a merge, taking from the left input on ties), even when the quoted text requires a stable sort. The free sources opened say which sorts are stable and what stability means, but not how the tie is handled, and one free textbook's merge takes from the right input on ties; the tie rule is counted.

## Citations
- D. E. Knuth, *The Art of Computer Programming*, vol. 3, *Sorting and Searching*, 2nd ed., Addison-Wesley, 1998: §5.2.1 (sorting by insertion), §5.2.2 (sorting by exchanging; quicksort), §5.2.3 (sorting by selection; heapsort), §5.2.4 (sorting by merging). [verify citation] paid-only (OD-930: not relied on)
- T. H. Cormen, C. E. Leiserson, R. L. Rivest, C. Stein, *Introduction to Algorithms*, 3rd ed., MIT Press, 2009: §2.1 (insertion sort), §2.3.1 (merge procedure), ch. 6 (§6.2 maintaining the heap property, §6.3 building a heap, §6.4 heapsort), ch. 7 (§7.1 description and partition, Problem 7-1 Hoare partition, §7.3 randomized version). [verify citation] paid-only (OD-930: not relied on)
- R. Sedgewick, K. Wayne, *Algorithms*, 4th ed., Addison-Wesley, 2011: §2.1 elementary sorts, §2.2 mergesort, §2.3 quicksort, §2.4 heapsort. Public site: https://algs4.cs.princeton.edu/ *(§2.1, §2.3, §2.4 content checked by R-REFSET-001 at the public site; §2.2 merge details checked via ODS instead)* [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) §2.1 for E01-D1, E01-D2; §2.3 for E01-D4 (A-REFSET-002, 29 Dec 2026, public site; see VERIFY-1). §2.2 and §2.4 not relied on: their prose does not state the whole of D3 or D5.
- C. A. R. Hoare, "Quicksort", *The Computer Journal* 5(1):10–16, 1962.
- J. W. J. Williams, "Algorithm 232: Heapsort", *Communications of the ACM* 7(6):347–348, 1964.
- R. W. Floyd, "Algorithm 245: Treesort 3", *Communications of the ACM* 7(12):701, 1964.
- J. L. Bentley, M. D. McIlroy, "Engineering a sort function", *Software—Practice and Experience* 23(11):1249–1265, 1993.
- ISO/IEC 14882:2020, *Programming languages — C++*, [alg.sorting]. Public draft: https://eel.is/c++draft/alg.sorting [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) for E01-D7 (A-REFSET-002, 29 Dec 2026, working draft at commit 52a6c452; see VERIFY-1)
- *(added by R-REFSET-001, OD-930)* Open Data Structures (Java edition), P. Morin, open textbook (CC BY), https://opendatastructures.org/ods-java/: §11.1.1 "Merge-Sort" (merge takes the smaller front element and copies the rest of the other list when one is empty), §11.1.2 "Quicksort", §11.1.3 "Heap-sort". Checked by R-REFSET-001. [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) §11.1.1 for E01-D3, §11.1.3 for E01-D5 (A-REFSET-002, 29 Dec 2026; see VERIFY-1)
- *(added by R-REFSET-001)* ISO/IEC 14882 working draft, [algorithm.stable] "Requirements for stable algorithms" (stability as preserving the relative order of equivalent elements), for E01-D6; stable name checked against the public draft source, https://github.com/cplusplus/draft . (A-REFSET-002: opened at https://eel.is/c++draft/algorithm.stable; it defines stability but not the tie mechanism of D6, so it supports no item; D6 is now E01-O14.)
