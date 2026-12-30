# REF-001 / E06: Binary heaps, priority queues and indexed priority queues

## Summary
A binary heap stores a complete binary tree in an array so that every parent is ordered before its children (for a min-heap, not greater). Inserting appends at the end and moves the new element up while it is ordered before its parent (**sift up**); removing the top moves the last element to the root and moves it down, exchanging with the child that is ordered first, until neither child is ordered before it (**sift down**). An **indexed priority queue** also keeps, for each item identifier, its position in the heap, so that an item's key can be decreased (or changed) and the item moved up or down in logarithmic time.

## Defining operations (X2)
- **E06-D1** Array storage of a complete binary tree with parent and child positions computed arithmetically from an index. Status: `citable` (REF-002).
- **E06-D2** Sift up: compare with parent, exchange while out of order. Status: `citable` (REF-002).
- **E06-D3** Sift down: choose the child that is ordered first, compare, exchange while out of order. Status: `citable` (REF-002).
- **E06-D4** Insert = append then sift up; extract top = move last to root, shrink, sift down. Each sift needs the preceding placement (order dependency). Status: `citable` (REF-002).
- **E06-D5 Indexed:** a position map from item identifier to heap index (the inverse of the heap array), updated on every exchange. Sedgewick and Wayne §2.4 (index priority queue, Exercise 5). *(Narrowed by A-REFSET-002, REF-002: the change-key procedure is E06-O9.)* Status: `citable` (REF-002).
- **E06-D6** In C++, `std::priority_queue`, `std::push_heap`, `std::pop_heap`, `std::make_heap` used as specified are X1 ([alg.heap.operations], [priority.queue]); the standard library's heap is a max-heap under `operator<`. Status: `citable` (REF-002).

## Optional choices (always counted)
- **E06-O1** Names (`heap`, `pq`, `pos`, `qp`, `siftUp`, `swim`, `sink`, `bubbleDown`, `decreaseKey`).
- **E06-O2** 0-based (children 2i+1, 2i+2) or 1-based (2i, 2i+1, as CLRS and Sedgewick–Wayne show) indexing; d-ary heaps and the value of d.
- **E06-O3** Min versus max orientation when the quoted text does not say; comparator parameter.
- **E06-O4** Exchange-based versus hole-based (move-only) sifting; iterative versus recursive.
- **E06-O5** Indexed variant layout: separate `keys`, `pq` and `qp` arrays versus heap of (key, id) pairs; the sentinel for "not in queue" (−1 or other) is a counted literal.
- **E06-O6** Tie-breaking between equal keys (by id, by insertion order, none).
- **E06-O7** Behaviour on empty extract, duplicate insert, increase-key on a decrease-key operation, capacity limits; error mechanism.
- **E06-O8** Lazy deletion instead of an index map; build by Floyd's method versus repeated insertion.
- **E06-O9** *(was part of E06-D5; moved by A-REFSET-002, REF-002)* The change-key procedure of an indexed heap (update the key, then sift up or down from the item's position): the free source opened describes the position map but not a change-key procedure, so it is counted.

## Citations
- T. H. Cormen et al., *Introduction to Algorithms*, 3rd ed., MIT Press, 2009, ch. 6 (§6.1 heaps, §6.2 maintaining the heap property, §6.3 building a heap, §6.5 priority queues). [verify citation] paid-only (OD-930: not relied on)
- R. Sedgewick, K. Wayne, *Algorithms*, 4th ed., 2011, §2.4 (priority queues: heap-based, index priority queue). https://algs4.cs.princeton.edu/24pq/ *(verified by R-REFSET-001)* [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) for E06-D1 to E06-D4 and the narrowed E06-D5 (A-REFSET-002, 29 Dec 2026, public site; see VERIFY-1)
- D. E. Knuth, *The Art of Computer Programming*, vol. 3, 2nd ed., 1998, §5.2.3 (heaps in heapsort). [verify citation] paid-only (OD-930: not relied on)
- ISO/IEC 14882:2020, [alg.heap.operations], [priority.queue]. https://eel.is/c++draft/alg.heap.operations [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) working draft at commit 52a6c452, 26.8.8 and 23.6.4, for E06-D6 (A-REFSET-002, 29 Dec 2026; see VERIFY-1)
- *(added by R-REFSET-001, OD-930)* Open Data Structures (Java edition), P. Morin, open textbook (CC BY), https://opendatastructures.org/ods-java/: §10.1 "BinaryHeap: An Implicit Binary Tree" (array-stored complete tree, children at 2i+1 and 2i+2, add then bubble up, remove by moving the last element to the root then trickling down past the smaller child). Checked by R-REFSET-001. [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) for E06-D1 to E06-D4 (A-REFSET-002, 29 Dec 2026; see VERIFY-1)
