# REF-001 check (R-REFSET-001)

Checked 2026-12-27 to 2026-12-28 by a fresh specification agent (ENV-A) that did not write REF-001, under SPEC-906 v0.8 R-140 item 3 and owner decision OD-930 (free public sources only; an item supported only by a paid source moves to `On`). Nothing was widened: no `On` item was moved to `Dn`/`Cn`, and every change removes or narrows an exclusion.

## How citations were checked
Checked this session (content paraphrased, no text copied): the C++ Core Guidelines' public source (rule titles); the C++ working draft's public LaTeX source at github.com/cplusplus/draft (stable names, December 2026); Open Data Structures (Java edition) §2.3, §10.1, §11.1.1–11.1.3, §11.2.1–11.2.2; Sedgewick–Wayne public site (contents; §1.5, §2.1, §2.3, §2.4); Linux kernel "Circular Buffers"; Erickson, *Algorithms*, §3.7; cp-algorithms pages on oriented triangle area, segment intersection, and length of a union of segments. Further fetches were stopped by server restarts and the coordinator's instruction not to make more; every citation not checked keeps `[verify citation]`. Paid sources keep the mark plus `paid-only (OD-930: not relied on)`. Journal articles without the mark were left as REF-001 wrote them; ACM journals (JACM, CACM) are cited as free under the ACM Digital Library's open access, which this session did not check. Elsevier, JSTOR, IEEE, Springer and Taylor & Francis articles (Andrew, Graham, Hormann–Agathos, Ukkonen, Golomb, Welford, Braden, Levenshtein, Shewchuk's journal version) are treated as paid and no item rests on them alone.

## Per entry
- **E01** Narrowness OK. Added ODS §11.1.1–11.1.3 and draft [algorithm.stable] (checked). Sedgewick–Wayne mark removed. Knuth, CLRS paid-only.
- **E02** Narrowness OK. Added ODS §11.2.1–11.2.2 (checked) for D1, D2. D3 (MSD) rests on the free Sedgewick–Wayne §5.1 page, still marked. CLRS, Knuth paid-only.
- **E03** C3 (midpoint expression) moved to O11: Bloch offers more than one form, so the source leaves it open. C2 narrowed: a reimplementation's name is counted (O1). Added Sedgewick–Wayne §1.1 (marked). Knuth, CLRS, Bentley paid-only; Bloch free, marked.
- **E04** D1–D3 and C1 moved to O7–O10 under OD-930: only Klee 1977 (JSTOR) and CLRS support them; the free cp-algorithms union page uses a different method. Entry now has no exclusions.
- **E05** D1/D2 narrowed: how a root is marked (self-parent, sentinel, negative size) is new O7. Sedgewick–Wayne mark removed. CLRS paid-only.
- **E06** Narrowness OK. Added ODS §10.1 (checked); Sedgewick–Wayne mark removed. CLRS, Knuth paid-only.
- **E07** Narrowness OK. Kernel doc mark removed; added ODS §2.3 (checked). Knuth, CLRS paid-only.
- **E08** Narrowness OK. Added Erickson §3.7 (checked). CLRS paid-only.
- **E09** Narrowness OK. POSIX and Krauss (free) still marked.
- **E10** D2 narrowed: strict or non-strict popping is O2. Added cp-algorithms convex hull (marked). de Berg paid-only.
- **E11** D3 narrowed: collinear popping is O3. Added cp-algorithms convex hull (marked). CLRS paid-only.
- **E12** Narrowness OK. Added cp-algorithms oriented area (checked; supports D1 and D2). CLRS, de Berg paid-only.
- **E13** D1 narrowed: ray direction, half-open rule and crossing location are O2/O4. Added Franklin PNPOLY and the Adobe free copy of ISO 32000-1 §8.5.3.3 (both marked). Haines paid-only.
- **E14** Narrowness OK. Bourke (free) still marked.
- **E15** D2 narrowed: end-point inclusion is O1. Added cp-algorithms segment intersection (checked) and Bourke (marked). CLRS, Goldman paid-only.
- **E16** Narrowness OK. Added NIST/SEMATECH e-Handbook (marked). Numerical Recipes, Golub–Van Loan paid-only.
- **E17** Narrowness OK. Sederberg and the Adobe PDF copy (free) still marked. Farin, Wang paid-only.
- **E18** No change.
- **E19** Narrowness OK; D2 rests on RFC 4648 §8. Knuth paid-only. [charconv] not found in the draft files checked; still marked.
- **E20** Narrowness OK. TIFF 6.0 and TN1023 (free) still marked.
- **E21** Narrowness OK. Williams, RevEng, V.41 (free) still marked; parameter values unchecked.
- **E22** No change; Unicode still marked.
- **E23** D2 (greedy) moved to O9 and the subtractive pairs and repeat limit moved out of D1 to O8, under OD-930 (only the Chicago Manual, paid). D1 keeps only the letters' values via Unicode (marked). D2 earlier narrowed (table contents are O1); D3 (range 1–3999) moved to O7 (no free source states the value). CMOS, Knuth paid-only.
- **E24** Narrowness OK; D1 and D3 rest on RFC 3339 App. C and §5.7, D2 on Hinnant (free, marked) and Fliegel–Van Flandern. Reingold–Dershowitz, ISO 8601 paid-only.
- **E25** ISO weekday numbering moved out of D2 to O6 (ISO 8601 paid); D2 keeps `tm_wday`, citing the free C draft N2310 (marked). Reingold–Dershowitz, ISO 8601 paid-only; Zeller still marked.
- **E26** D1 narrowed to what RFC 3339 §5.6–5.7 or the quoted text fixes. O6 narrowed: storage member order is counted (an order in which a standard lists items is not a storage convention). ISO 8601 paid-only.
- **E27** D3 narrowed: an unmatched `..` is O3. Draft [fs.path.generic]/[fs.path.gen] checked; mark removed. POSIX still marked.
- **E28** No change; SMF, DWARF, protobuf (free) still marked.
- **E29** C1 narrowed: returning `last` for "not found" is an error policy, now O7. C3 narrowed: comparison and increment forms are O4 unless the iterator category leaves one. Draft stable names checked. Stroustrup paid-only.
- **E30** Draft stable names checked. Core Guidelines titles checked; F.21 title and E.28 corrected (E.28 is about global error state, not "if you can't throw").
- **E31** C1 narrowed to acquire-in-constructor / release-in-destructor: standard handles (O2) and deleting copies (O5) were also optional, and C.21 leaves the choice open. C2: `noexcept` is not language-fixed; counted. Draft stable names checked. Stroustrup paid-only.
- **E32** C1 narrowed to the styles NL.9 and NL.10 establish; other shared styles are new O5. The [library] citation was withdrawn: the draft states no such naming rule.
- **E33** Narrowness OK. Added a Runestone open-textbook section (marked). Knuth paid-only.

## Remaining paid-only (not relied on)
Knuth TAOCP vols 1–3; CLRS 3rd ed.; Bentley, *Programming Pearls*; Klee 1977; de Berg et al.; Haines (Graphics Gems IV); Goldman (Graphics Gems); Numerical Recipes 3rd ed.; Golub–Van Loan; Farin; Wang 1984; Reingold–Dershowitz; ISO 8601-1:2019; Stroustrup, *TC++PL* 4th ed.; *Chicago Manual of Style*.

## For the coordinator
REF-001's own `VERSION` and SPEC-906 R-140 item 3 say a committed version is not edited and corrections go in a new version, but this check's prompt said to edit REF-001 and add a line to `VERSION`. The prompt was followed. Whether the result should be renamed REF-002 is for the coordinator or owner to decide.
