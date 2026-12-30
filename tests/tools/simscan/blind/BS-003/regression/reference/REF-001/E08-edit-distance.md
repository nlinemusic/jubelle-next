# REF-001 / E08: Edit distance (Levenshtein, Damerau, Wagner–Fischer)

## Summary
The edit distance between two strings is the least number (or least total cost) of single-symbol insertions, deletions and substitutions turning one into the other; the Damerau variant also allows exchanging two adjacent symbols. The Wagner–Fischer method fills a table whose cell (i, j) holds the distance between the first i symbols of one string and the first j of the other: the first row and column are 0, 1, 2, …; each other cell is the minimum of the cell above plus a deletion, the cell to the left plus an insertion, and the diagonal cell plus a substitution cost (zero when the symbols are equal). The answer is the last cell.

## Defining operations (X2)
- **E08-D1** A table of prefix distances with boundary row and column equal to the prefix lengths (times the insertion or deletion cost).
- **E08-D2** The recurrence: minimum of three neighbours plus their operation costs, with zero substitution cost for equal symbols. Each cell needs its three neighbours (order dependency: rows or columns in increasing order).
- **E08-D3** Result in the cell for the two full lengths.
- **E08-D4 Damerau (only when the quoted text asks for transpositions):** a fourth candidate from the cell two back on both axes plus a transposition cost when the two adjacent symbols are exchanged. The restricted form ("optimal string alignment") and the unrestricted form (Lowrance and Wagner 1975) are different methods; which one is used is X2 only if the quoted text names it.
- **E08-D5** Unit costs only when the quoted text asks for Levenshtein distance; other weights are counted values.

## Optional choices (always counted)
- **E08-O1** Names (`dp`, `d`, `prev`, `cur`, `row`, `cost`, `levenshtein`, `editDistance`).
- **E08-O2** Space policy: full table, two rows, one row with a saved diagonal; which string is placed along the rows (for example the shorter one, to save space).
- **E08-O3** Early exit: when one string is empty; when the strings are equal; a maximum-distance cutoff (Ukkonen band) and its value.
- **E08-O4** Stripping common prefixes or suffixes before filling the table.
- **E08-O5** Symbol unit (bytes, code points, grapheme clusters), case folding, normalisation.
- **E08-O6** Traceback to produce the edit script, and its tie-breaking order among the three operations.
- **E08-O7** Order of the three terms in the `min` expression and nesting of `min` calls (the result does not depend on it).
- **E08-O8** Return type, overflow handling, helper decomposition.

## Citations
- R. A. Wagner, M. J. Fischer, "The string-to-string correction problem", *Journal of the ACM* 21(1):168–173, 1974.
- V. I. Levenshtein, "Binary codes capable of correcting deletions, insertions, and reversals", *Soviet Physics Doklady* 10(8):707–710, 1966.
- F. J. Damerau, "A technique for computer detection and correction of spelling errors", *Communications of the ACM* 7(3):171–176, 1964.
- R. Lowrance, R. A. Wagner, "An extension of the string-to-string correction problem", *Journal of the ACM* 22(2):177–183, 1975.
- T. H. Cormen et al., *Introduction to Algorithms*, 3rd ed., MIT Press, 2009, Problem 15-5 (edit distance) and §15.4 (longest common subsequence, the same table form). [verify citation] paid-only (OD-930: not relied on)
- E. Ukkonen, "Algorithms for approximate string matching", *Information and Control* 64(1–3):100–118, 1985.
- *(added by R-REFSET-001, OD-930)* J. Erickson, *Algorithms*, 1st ed., 2019, free online at https://jeffe.cs.illinois.edu/teaching/algorithms/ , ch. 3, §3.7 "Edit Distance" (prefix table, boundary values equal to prefix lengths, minimum of insertion, deletion and substitution with zero cost for equal symbols). Checked by R-REFSET-001.
