# REF-001 / E09: Wildcard (glob) pattern matching

## Summary
A pattern of literal characters, `?` (any one character) and `*` (any run of characters, possibly empty) is matched against a whole string. Two common methods exist. The **table method** decides, for every prefix of the pattern and every prefix of the string, whether they match: a literal or `?` advances both, and `*` either matches nothing (advance the pattern) or one more character (advance the string). The **backtracking-to-last-star method** scans both left to right; on a `*` it records the pattern position after the star and the current string position; on a mismatch it returns to the recorded star and lets it absorb one more character; it fails when there is no recorded star. Trailing stars in the pattern match the empty remainder. POSIX defines the meaning of the notation for shells and `fnmatch`, including bracket expressions.

## Defining operations (X2), per method
- **E09-D1 Semantics:** when the quoted text asks for `?`/`*` matching, or names POSIX pattern matching, the meaning of `?`, `*` and (if required) bracket expressions and escaping is X1 from POSIX XCU §2.13.
- **E09-D2 Table method:** a Boolean table over pattern and string prefixes, its base cases (empty against empty is true; a pattern prefix of stars only matches the empty string), and the per-symbol recurrence above.
- **E09-D3 Last-star method:** remember the last star's pattern position and the string position at which it began; on mismatch, resume after the star with the string position advanced by one; after the string ends, skip any remaining stars; succeed only if the pattern is then exhausted. Krauss 2008.

## Optional choices (always counted)
- **E09-O1** Names (`star`, `mark`, `backtrack`, `p`, `s`, `wildMatch`, `globMatch`).
- **E09-O2** Recursive form, table form, or last-star form, when the quoted text does not name one.
- **E09-O3** Collapsing runs of consecutive stars; fast paths for patterns without wildcards or ending with a star.
- **E09-O4** Case-insensitive matching and its folding method; treatment of path separators (whether `*` crosses `/`) and leading dots, unless the quoted text or POSIX for the named use fixes it.
- **E09-O5** Escape character and its handling; bracket-expression support beyond what is required; behaviour on malformed patterns.
- **E09-O6** Symbol unit (bytes versus code points).
- **E09-O7** Return type, helper boundaries, pointer versus index iteration, use of sentinel terminators.

## Citations
- IEEE Std 1003.1-2017 (POSIX.1-2017; The Open Group Base Specifications Issue 7, 2018 edition), Shell and Utilities volume, §2.13 "Pattern Matching Notation"; System Interfaces volume, `fnmatch()`. https://pubs.opengroup.org/onlinepubs/9699919799/utilities/V3_chap02.html#tag_18_13 [verify citation]
- K. J. Krauss, "Matching Wildcards: An Algorithm", *Dr. Dobb's Journal*, August 2008. https://www.drdobbs.com/cpp/matching-wildcards-an-algorithm/210200888 (publication located by web search in this session; content and date [verify citation])
