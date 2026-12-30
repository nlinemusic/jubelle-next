# REF-001 / E20: Run-length coding (generic and PackBits)

## Summary
Run-length coding replaces a run of repeated symbols by the symbol and a count. A plain scheme emits (count, value) pairs. **PackBits**, used by TIFF and Apple formats, mixes runs and literals: a header byte n from 0 to 127 means "copy the next n + 1 bytes literally", n from −1 to −127 means "repeat the next byte 1 − n times", and −128 is a no-op.

## Defining operations (X2), and standard-fixed content
- **E20-D1 (X2, generic):** scanning the input, extending a run while the next symbol equals the current one, and emitting the symbol with its run length; decoding by repeating each symbol its count. Golomb 1966. Status: `citable` (REF-002).
- **E20-D2 (X1, PackBits):** the header-byte meanings, the ranges of n and the no-op value, when the quoted text or format requires PackBits (TIFF 6.0 §9). Status: `citable` (REF-002).
- **E20-D3 (X2, PackBits encoder):** grouping input into literal runs and repeat runs within the format's maximum of 128 bytes per run. Status: `citable` (REF-002).

## Optional choices (always counted)
- **E20-O1** Generic scheme's layout: count before or after value; count width; maximum run length and its value; escape symbol and its value; whether single symbols carry a count.
- **E20-O2** PackBits encoder policy: minimum repeat length that starts a repeat run (2 or 3), how literal runs are split, whether a two-byte repeat inside a literal run is kept literal. Any of these is counted; the format allows several encodings of one input.
- **E20-O3** Handling of truncated or malformed input (stop, error, pad), and of output overflow; error mechanism.
- **E20-O4** Names, buffer handling (in place, output vector, streaming callback), helper boundaries.
- **E20-O5** Lookahead method (index scanning, pointers, state machine).

## Citations
- Adobe Developers Association, *TIFF Revision 6.0*, Final, 3 June 1992, Section 9 "PackBits Compression". https://www.itu.int/itudoc/itu-t/com16/tiff-fx/docs/tiff6.pdf [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) Section 9 (p. 42) for E20-D2 and E20-D3; the copy opened names Aldus Corporation as publisher (A-REFSET-002, 29 Dec 2026; see VERIFY-1)
- Apple Computer, Technical Note TN1023, "Understanding PackBits", 1996. [verify citation]
- *(added by A-REFSET-002, REF-002)* Wikipedia, "Run-length encoding", public web page, copy as served 29 Dec 2026 (stored copy of 4 Sep 2026), https://en.wikipedia.org/wiki/Run-length_encoding , opening description (a run of equal values stored as one value and its count; decoding repeats each value its count). [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) for E20-D1 (A-REFSET-002, 29 Dec 2026; see VERIFY-1)
- S. W. Golomb, "Run-length encodings", *IEEE Transactions on Information Theory* 12(3):399–401, 1966.
