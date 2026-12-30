# REF-001 / E27: Path normalisation (dot segments, separators)

## Summary
Normalising a path removes redundant parts without consulting the file system: repeated separators collapse to one, `.` segments are dropped, and each `..` segment removes the preceding normal segment (or is kept when there is none to remove in a relative path, and dropped at the root of an absolute path). RFC 3986 gives an exact procedure for URI paths ("remove dot segments"); POSIX defines how the system resolves paths; C++ `std::filesystem::path::lexically_normal` defines a normal form for its paths.

## Defining operations and standard-fixed content
- **E27-D1 (X1, URI paths):** the RFC 3986 §5.2.4 procedure and its rules, when the quoted text requires URI normalisation. Status: `citable` (REF-002).
- **E27-D2 (X1, C++):** use of `lexically_normal`, and its normal form as [fs.path.generic] states, when the code calls it. Status: `citable` (REF-002).
- *(E27-D3 moved to E27-O7 by A-REFSET-002, REF-002: no free source cited states the generic stack method; see VERIFY-1.)*

## Optional choices (always counted)
- **E27-O1** Separator set (only `/`, or `/` and `\`), conversion of separators, drive letters and UNC prefixes on Windows.
- **E27-O2** Trailing separator kept or removed; result for an empty path (`.` or empty).
- **E27-O3** `..` above the root of an absolute path (dropped, kept, error); leading `..` in relative paths.
- **E27-O4** Case folding, Unicode normalisation, symlink resolution (which is not lexical and changes behaviour).
- **E27-O5** Technique (stack of strings, in-place two-pointer rewrite, string_view tokens) and helper boundaries.
- **E27-O6** Names (`normalize`, `cleanPath`, `segments`, `parts`), return type, error policy.
- **E27-O7** *(was E27-D3; moved by A-REFSET-002, REF-002)* Generic lexical normalisation: splitting on the separator, a stack of output segments, skipping empty and `.` segments, popping for `..` when the top is a normal segment, and joining with one separator (what is done with an unmatched `..` stays E27-O3). Counted: POSIX §4.13 resolves names against directories, not by this method.

## Citations
- T. Berners-Lee, R. Fielding, L. Masinter, RFC 3986, *Uniform Resource Identifier (URI): Generic Syntax*, IETF, January 2005 (STD 66), §5.2.4 "Remove Dot Segments", §6.2.2.3 "Path Segment Normalization". https://www.rfc-editor.org/rfc/rfc3986 [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) §5.2.4 for E27-D1; §6.2.2.3 not reached in the copy read (A-REFSET-002, 29–30 Dec 2026; see VERIFY-1)
- IEEE Std 1003.1-2017 (POSIX.1-2017), Base Definitions volume, §4.13 "Pathname Resolution". https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/V1_chap04.html [verify citation] (A-REFSET-002: opened; §4.13 found, but it states no lexical method; supports no item)
- ISO/IEC 14882:2020, [fs.path.generic] (normal form) and [fs.path.gen] (`lexically_normal`). https://eel.is/c++draft/fs.path.generic [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) working draft at commit 52a6c452, 31.12.6.2 and 31.12.6.5.11, for E27-D2 (A-REFSET-002, 29–30 Dec 2026; see VERIFY-1) *(stable names checked by R-REFSET-001 against the public draft source, https://github.com/cplusplus/draft)*
