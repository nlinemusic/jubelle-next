# REF-001 / E32: C++ naming conventions (C++ Core Guidelines and the standard library)

## Summary
The C++ Core Guidelines ask for a consistent naming style, reserve ALL_CAPS for macros, prefer underscore_style names (as the standard library uses), and discourage encoding types in names. Many projects instead use CamelCase for types and camelCase for functions, prefixes such as `k` for constants or `m_` for members. These are **styles**, not names.

## What this entry excludes (X3) — narrowly
- **E32-C1** A shared **style** that the cited Guidelines establish (underscore_style names, NL.10; ALL_CAPS reserved for macros, NL.9) is not by itself counted as a shared choice. This item excludes only the shared style, never any shared name. *(Narrowed by R-REFSET-001: other styles, such as CamelCase types, camelCase functions, a `k` prefix for constants or an `m_` prefix for members, have no cited convention ("common practice" is not a source under SPEC-906 X3) and are E32-O5.)* Status: `citable` (REF-002).
- **E32-C2** Standard-library spellings required by a facility are X1 under E29-C2, not here. Status: not an exclusion of its own (it points to E29-C2, which is `citable`).

## Optional choices (always counted)
- **E32-O1** **Every identifier itself.** Two sides choosing the same function, type, member, enumerator or constant name are counted (CT-3 (b)), whatever the style, even when the name is ordinary English for the concept (SPEC-906 X1: a term of art explains the term, not the name chosen for it).
- **E32-O2** Abbreviations and their spellings (`idx`, `cnt`, `num`, `pos`), prefixes and suffixes applied to particular names, plural versus singular.
- **E32-O3** Namespace names, file names, macro names, include-guard spellings beyond the R-76 (c) boilerplate list.
- **E32-O4** Mixing of styles, or a style that departs from both the Guidelines and the surrounding code.
- **E32-O5** *(added by R-REFSET-001)* A shared naming style not established by NL.9 or NL.10: CamelCase or camelCase, `k`, `m_`, `s_` or `g_` prefixes, trailing underscores for members.

## Citations
- B. Stroustrup, H. Sutter (eds.), *C++ Core Guidelines*, section NL (naming and layout): NL.5 "Avoid encoding type information in names", NL.8 "Use a consistent naming style", NL.9 "Use ALL_CAPS for macro names only", NL.10 "Prefer underscore_style names". https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#S-naming [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) NL.9 and NL.10 for E32-C1, read in the source file https://raw.githubusercontent.com/isocpp/CppCoreGuidelines/master/CppCoreGuidelines.md (stored copy of 26 Oct 2026); NL.5, NL.8 not read (A-REFSET-002, 30 Dec 2026; see VERIFY-1)
- *(R-REFSET-001: an ISO/IEC 14882 [library] citation stood here for a lower-case-with-underscores naming rule; the public draft's [library] clause states no such rule, so it is withdrawn. NL.10 itself gives the standard library's use of underscore_style as its reason.)*
