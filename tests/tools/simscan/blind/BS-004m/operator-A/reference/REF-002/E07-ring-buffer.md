# REF-001 / E07: Ring buffers (circular queues)

## Summary
A fixed-capacity queue stored in an array whose ends wrap round: a read position and a write position advance through the array and return to the start after the last slot. Writing stores at the write position and advances it; reading takes from the read position and advances it. Because "full" and "empty" both make the two positions equal if nothing else is kept, an implementation must distinguish them by one of several devices.

## Defining operations (X2)
- **E07-D1** An array of fixed capacity, a read (head) and a write (tail) position, and advancement of a position that wraps to the first slot after the last (wrapping as such; the method of wrapping is E07-O4). Knuth vol. 1 §2.2.2; CLRS §10.1. Status: `citable` (REF-002).
- **E07-D2** Enqueue stores then advances the write position; dequeue reads then advances the read position (each store or read needs the current position: order dependency). Status: `citable` (REF-002).
- **E07-D3** Some device that distinguishes full from empty (one of E07-O3); having one is defining, which one is optional. Status: `citable` (REF-002).

## Optional choices (always counted)
- **E07-O1** Names (`head`, `tail`, `read`, `write`, `rd`, `wr`, `front`, `back`, `RingBuffer`, `CircularQueue`, `Fifo`).
- **E07-O2** Which position points at what (next to write versus last written; next to read versus last read).
- **E07-O3** Full/empty device: one slot always left empty; a separate count; a full flag; free-running unsigned counters masked on access (power-of-two capacity).
- **E07-O4** Wrap method (remainder, mask, branch) and whether the capacity must be a power of two; capacity value and how it is fixed (template parameter, constructor, constant).
- **E07-O5** Overflow policy: reject, overwrite oldest, block, return a bool, assert, throw; underflow policy likewise.
- **E07-O6** Bulk read/write helpers, peek, size, clear; single-producer single-consumer atomics and their memory orders.
- **E07-O7** Storage layout (inline array, heap allocation, `std::array`, `std::vector`).

## Citations
- D. E. Knuth, *The Art of Computer Programming*, vol. 1, *Fundamental Algorithms*, 3rd ed., Addison-Wesley, 1997, §2.2.2 (sequential allocation; queues in a circular array). [verify citation] paid-only (OD-930: not relied on)
- T. H. Cormen et al., *Introduction to Algorithms*, 3rd ed., MIT Press, 2009, §10.1 (stacks and queues; queue in an array with wraparound). [verify citation] paid-only (OD-930: not relied on)
- The Linux Kernel documentation, "Circular Buffers" (Core API documentation; prose description of power-of-two ring buffers and head/tail conventions). https://docs.kernel.org/core-api/circular-buffers.html *(verified by R-REFSET-001)* [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) for E07-D1, E07-D2, E07-D3 (A-REFSET-002, 29 Dec 2026, page as served; see VERIFY-1)
- *(added by R-REFSET-001, OD-930)* Open Data Structures (Java edition), P. Morin, open textbook (CC BY), https://opendatastructures.org/ods-java/: §2.3 "ArrayQueue: An Array-Based Queue" (circular array, head index and element count, modular wraparound). Checked by R-REFSET-001. (A-REFSET-002: opened; it resizes rather than having a fixed capacity, so it is not relied on for E07-D1; see VERIFY-1)
