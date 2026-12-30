# REF-001 / E02: Counting sort and radix sort

## Summary
**Counting sort** orders items whose keys are small integers in a known range: it counts how many items have each key, turns the counts into starting positions by a running sum, and places each item at the position for its key. **Radix sort** sorts by keys made of digits (or bytes) by applying a stable sort, usually counting sort, one digit at a time; least-significant-digit first needs a stable pass per digit, most-significant-digit first recurses on buckets.

## Defining operations (X2)
- **E02-D1** A count per key value, a prefix sum turning counts into positions (inclusive or exclusive), and a placement pass that writes each item to its key's position and advances that position. Placement needs the prefix sums (order dependency). CLRS §8.2. Status: `citable` (REF-002).
- **E02-D2 LSD radix:** successive stable passes from the least significant digit to the most significant; the stability of each pass is required for correctness. CLRS §8.3. Status: `citable` (REF-002).
- **E02-D3 MSD radix:** distribute by the most significant digit into buckets, then sort each bucket by the remaining digits. Sedgewick and Wayne §5.1. Status: `citable` (REF-002).

## Optional choices (always counted)
- **E02-O1** Names of arrays, helpers and variables (`count`, `bucket`, `histogram`, `offset`).
- **E02-O2** Exclusive versus inclusive prefix sum; whether placement runs forward with exclusive sums or backward with inclusive sums (CLRS §8.2 shows the backward form).
- **E02-O3** Digit size (1, 4, 8, 11 or 16 bits) and radix value (10, 16, 256, 65536); number of passes; handling of signed keys or floating-point keys (bit flips).
- **E02-O4** Buffer policy (ping-pong buffers, copy back, in place); skipping passes where all items share the digit.
- **E02-O5** Key range determination (given, or computed min and max), and handling of out-of-range keys.
- **E02-O6** Cutoff to another sort for small buckets and its value.
- **E02-O7** Helper boundaries and error handling.

## Citations
- T. H. Cormen et al., *Introduction to Algorithms*, 3rd ed., MIT Press, 2009: §8.2 (counting sort), §8.3 (radix sort). [verify citation] paid-only (OD-930: not relied on)
- R. Sedgewick, K. Wayne, *Algorithms*, 4th ed., Addison-Wesley, 2011: §5.1 (string sorts: key-indexed counting, LSD and MSD string sorts). https://algs4.cs.princeton.edu/51radix/ [verify citation] (A-REFSET-002: the public page names the programs but does not describe the MSD steps; not verified, see VERIFY-1)
- D. E. Knuth, *The Art of Computer Programming*, vol. 3, 2nd ed., 1998: §5.2 (distribution counting, Algorithm D), §5.2.5 (sorting by distribution). [verify citation] paid-only (OD-930: not relied on)
- *(added by R-REFSET-001, OD-930)* Open Data Structures (Java edition), P. Morin, open textbook (CC BY), https://opendatastructures.org/ods-java/: §11.2.1 "Counting Sort" (counts, running sum, placement) and §11.2.2 "Radix-Sort" (stable counting-sort passes from the least significant block; relies on stability), for E02-D1 and E02-D2. Checked by R-REFSET-001. [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) §11.2.1 for E02-D1, §11.2.2 for E02-D2 (A-REFSET-002, 29 Dec 2026; see VERIFY-1).
- *(added by A-REFSET-002, REF-002)* Wikipedia, "Radix sort", public web page, copy as served 29 Dec 2026 (stored copy of 30 Nov 2026), https://en.wikipedia.org/wiki/Radix_sort , passage comparing LSD and MSD (each bucket made by an MSD step is sorted again by the next most significant digit), for E02-D3. [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) (A-REFSET-002; see VERIFY-1)
