# Reference set REF-002: index

**Version:** REF-002 (see `VERSION`), made from a copy of REF-001 under SPEC-906 v0.9 R-140 item 3 by the citation-verification pass. **Pass 1:** session A-REFSET-002, 29–30 Dec 2026, record in `VERIFY-1.md`. **Pass 2:** session R-REFSET-002-check2, 30 Dec 2026, record in `VERIFY-2.md`: every `[verified-1]` citation re-opened; confirmed ones are now `[verified]`. **Both passes are done.** REF-002 is complete and is frozen from its first use (SPEC-906 R-140 item 3: a committed version is not edited; corrections go in a new version).

**Changes from REF-001 made by pass 1 (narrowing only; nothing widened, no exclusion added):**
- Items moved whole to the always-counted (`On`) list, because no free source opened supports them: E01-D6 → E01-O14; E09-D2 → E09-O8; E14-D2 → E14-O8; E16-D1 → E16-O7; E17-D3 → E17-O9; E24-D3 → E24-O9; E26-D2 → E26-O8; E27-D3 → E27-O7.
- Items narrowed, the unsupported part moved to a new `On` line: E06-D5 (change-key → E06-O9); E10-D3 (scan arrangement → E10-O8); E11-D3 (turn direction → E11-O8); E13-D2 (per-edge sign test → E13-O8); E15-D2 (formula expressions → E15-O9); E18-D2 (decoding → E18-O9); E19-D1 (library calls → E19-O6); E19-D2 (shift/mask, digit mapping, accumulation → E19-O7); E21-D2 (table generation → E21-O7); E25-D1 (day-count form → E25-O7); E28-D1 (four-byte limit → E28-O6); E28-D2 (decoding → E28-O7); E28-D3 (LEB128 arm → E28-O8).
- Free sources added where the cited one failed (one per claim, each `[verified-1]`): Wikipedia pages for E02-D3, E05-D1–D4, E08-D4, E14-D1, E16-D2–D3, E20-D1, E28-D1–D2; the Unicode Character Database for E23-D1. Section titles corrected: E13 (ISO 32000-1 §8.5.3.3 "Filling"), E17 (Sederberg §2.3, §15.4), E21 (Williams §§8–11). Stable names added within the C++ draft: [class.copy.assign], [alg.any.of], [container.reqmts].
- E18-O1 and E19-O2 unchanged (OD-932). E30-C2 cites no source; left as it was and flagged.

**Changes made by pass 2 (narrowing only; nothing widened, no exclusion added; see `VERIFY-2.md`):**
- Items moved whole to the always-counted (`On`) list: E14-D1 → E14-O9 (its only free citation, Wikipedia "Shoelace formula", failed pass 2: formula not readable in the copy served); E30-C2 → E30-O8 (no citation at all).
- Items narrowed, the unsupported part moved to a new `On` line: E21-D2 (bitwise loop for reflected variants → E21-O8); E22-D2 (shift-and-mask, six-bits-at-a-time accumulation and order of checks → E22-O8); E31-C2 (choice among permitted parameter forms and the assignment return type → E31-O7).
- Citations corrected: Williams (E21) now also cites §18 for the reflected table loop; RFC 4648 (E18-D1, E19-D1/D2) section notes: bit order and high-half-first are fixed by §9/§10, not stated in §4/§8. 53 `[verified-1]` marks became `[verified]`; one citation-item pair is `[verify-failed-2]` (Shoelace for E14-D1).
- Untouched: E18-O1, E19-O2 (OD-932). E32-C2 cites nothing but excludes nothing of its own (it points to E29-C2): flagged, not moved.

**Citable items in REF-002 (each has at least one `[verified]` free citation; also stated on each item's own line):** E01-D1–D5, D7; E02-D1–D3; E03-D1, D2, C1, C2; E05-D1–D4; E06-D1–D6; E07-D1–D3; E08-D1–D5; E09-D1, D3; E10-D1–D3; E11-D1–D3; E12-D1, D2; E13-D1–D3; E14-D3; E15-D1–D3; E16-D2, D3; E17-D1, D2, D4; E18-D1, D2; E19-D1, D2; E20-D1–D3; E21-D1–D3; E22-D1, D2; E23-D1; E24-D1, D2; E25-D1, D2; E26-D1; E27-D1, D2; E28-D1–D3; E29-C1–C3; E30-C1; E31-C1, C2; E32-C1; E33-D1, D2. E04 has no `Dn`/`Cn` item. Every `On` item is counted. No other item is citable.

**Not yet in the closed status list.** Citations that support no item still carry REF-001's or pass 1's wording (`[verify citation]`, `paid-only (OD-930...)`, "title checked", or no mark) rather than R-140 item 3's `title-only` / `unverified` / `paid-only`. None of them can support an exclusion under either wording; renaming them is left to the coordinator (it would be a new version once REF-002 is in use).

The REF-001 index follows unchanged; read item numbers in it against the entry files of this folder.

---

# Reference set REF-001: index

**Version:** REF-001, 27 Dec 2026 (see `VERSION`). **Written by:** session A-REFSET-001 (fresh specification agent, ENV-A; prompt `sessions/2026-12-27-A-REFSET-001.prompt.md`). **Status:** first version; not yet checked by a second fresh agent and not yet used in a calibration, so SPEC-906 v0.8 R-140 item 1 (k) (review of any class an entry lowers) applies to every entry once v0.8 is approved. **Serves:** SPEC-906 v0.7 R-137 CT-3 counting rules X1 to X3, R-138 and R-140 item 3 (approved, OD-927); v0.8's reference-set rules when approved.

**Why:** in the first blind classification (BS-001, `reviews/scan/BS-001-operator-A-provisional-score.md`) the operator's reference set held only RFC 4648, so no textbook (X2) or convention (X3) exclusion could ever be cited. REF-001 supplies citable entries for the small standard routines that the calibration and an engine contain. It changes no rule, parameter, threshold or target (R-135): it only makes the existing exclusions citable, and every entry keeps the free choices around a method countable.

**How to cite:** read `E00-how-to-use.md` first. Cite an exclusion as `REF-001/<item>` (for example `REF-001/E03-D1`) together with the source and section that the item names. Items `Dn` are defining operations (X2) or standard-fixed content (X1, which needs the quoted text to require the standard); items `Cn` are established conventions (X3); items `On` are optional choices that stay counted. A citation marked **[verify citation]** must be checked against the copy of the source held with the set before it supports an exclusion (R-140 item 3; see E00).

| Entry | File | Subject | X-type | Main sources |
|---|---|---|---|---|
| E00 | `E00-how-to-use.md` | How to use the set; rules common to all entries | — | SPEC-906 v0.7 R-137, R-140 |
| E01 | `E01-comparison-sorts.md` | Insertion, selection, merge, quick and heap sort | X2 (X1 for std library) | Knuth TAOCP 3 §5.2; CLRS 3e ch. 2, 6, 7; Hoare 1962; Williams 1964; Floyd 1964 |
| E02 | `E02-counting-and-radix-sort.md` | Counting sort, LSD and MSD radix sort | X2 | CLRS 3e §8.2–8.3; Sedgewick–Wayne §5.1 |
| E03 | `E03-binary-search.md` | Binary search, lower/upper bound, midpoint and interval conventions | X2, X3 | Knuth TAOCP 3 §6.2.1; Bentley col. 4; Bloch 2006; C++ [alg.binary.search] |
| E04 | `E04-interval-merging.md` | Union of intervals by sort and sweep | X2, X3 | Klee 1977; CLRS 3e §14.3 |
| E05 | `E05-union-find.md` | Disjoint-set forests, union by rank/size, path compression | X2 | CLRS 3e ch. 21; Sedgewick–Wayne §1.5; Tarjan 1975 |
| E06 | `E06-heaps-and-priority-queues.md` | Binary heaps, priority queues, indexed priority queues | X2 (X1 for std library) | CLRS 3e ch. 6; Sedgewick–Wayne §2.4 |
| E07 | `E07-ring-buffer.md` | Circular queues, full/empty devices | X2 | Knuth TAOCP 1 §2.2.2; CLRS 3e §10.1 |
| E08 | `E08-edit-distance.md` | Levenshtein / Wagner–Fischer table; Damerau variants | X2 | Wagner–Fischer 1974; Levenshtein 1966; Damerau 1964 |
| E09 | `E09-wildcard-matching.md` | `?`/`*` matching: table and last-star methods | X1 (POSIX), X2 | POSIX.1-2017 XCU §2.13; Krauss 2008 |
| E10 | `E10-convex-hull-monotone-chain.md` | Monotone-chain convex hull | X2 | Andrew 1979; de Berg et al. §1.1 |
| E11 | `E11-convex-hull-graham.md` | Graham's scan | X2 | Graham 1972; CLRS 3e §33.3; O'Rourke §3.5 |
| E12 | `E12-orientation-predicate.md` | Three-point orientation (cross product sign) | X2, X3 | O'Rourke §1.3, §1.5; CLRS 3e §33.1 |
| E13 | `E13-point-in-polygon.md` | Crossing-number and winding-number tests | X2 (X1 for fill rule) | Haines 1994; O'Rourke §7.4; Hormann–Agathos 2001 |
| E14 | `E14-polygon-area-and-centroid.md` | Shoelace area and polygon centroid | X2, X3 | O'Rourke §1.3; Bourke 1988 |
| E15 | `E15-line-and-segment-intersection.md` | Segment intersection test; parametric line intersection | X2 | CLRS 3e §33.1; O'Rourke §1.5, §7.2 |
| E16 | `E16-least-squares.md` | Straight-line and general linear least squares | X2 | Numerical Recipes 3e §15.2, §15.4; Golub–Van Loan 4e §5.3 |
| E17 | `E17-bezier-flattening.md` | de Casteljau evaluation and subdivision; flattening | X2 (X1 for PDF flatness) | Farin 5e; Sederberg notes; ISO 32000-1 |
| E18 | `E18-base64.md` | Base 64 and base64url | X1 (RFC), X2 | RFC 4648 §3–5; RFC 2045 §6.8 |
| E19 | `E19-hex-base16.md` | Hex encoding and parsing | X1 (RFC), X2 | RFC 4648 §8; Knuth TAOCP 2 §4.4 |
| E20 | `E20-run-length-coding.md` | Generic RLE; PackBits | X1 (TIFF), X2 | TIFF 6.0 §9; Golomb 1966 |
| E21 | `E21-crc-16.md` | CRC-16 parameter model, named variants, bitwise and table forms | X1 (named variant), X2 | Williams 1993; RevEng catalogue; Sarwate 1988 |
| E22 | `E22-utf-8.md` | UTF-8 encoding, decoding, validation | X1, X2 | RFC 3629 §3, §4, §10; Unicode 15.1 §3.9 |
| E23 | `E23-roman-numerals.md` | Standard-form Roman numerals | X3, X2 | Chicago Manual of Style 17e §9.66; Unicode §22.3 |
| E24 | `E24-gregorian-calendar.md` | Leap years, month lengths, day numbers | X1/X3, X2 | Reingold–Dershowitz 4e ch. 2; Fliegel–Van Flandern 1968; Hinnant; RFC 3339 App. C |
| E25 | `E25-day-of-week.md` | Day of week (day count mod 7, Zeller) | X2, X3 | Zeller 1887; RFC 3339 App. B; ISO 8601-1 |
| E26 | `E26-iso-8601-parsing.md` | ISO 8601 / RFC 3339 parsing | X1, X2 | RFC 3339 §5.6–5.8; ISO 8601-1:2019 |
| E27 | `E27-path-normalisation.md` | Lexical path normalisation; URI dot segments | X1, X2 | RFC 3986 §5.2.4, §6.2.2.3; POSIX XBD §4.13; C++ [fs.path.generic] |
| E28 | `E28-vlq-standard-midi-file.md` | SMF variable-length quantities; LEB128 and protobuf contrasted | X1 (SMF), X2 | SMF 1.0 (MMA/AMEI RP-001); DWARF 5 §7.6 |
| E29 | `E29-cpp-ranges-and-iterators.md` | Half-open ranges, iterator pairs, begin/end | X3, X1 | ISO/IEC 14882:2020 [iterator.requirements.general], [stmt.ranged] |
| E30 | `E30-cpp-error-styles.md` | Exceptions, optional, expected, error codes | X1 (std types only) | ISO/IEC 14882 [optional], [expected]; Core Guidelines I.10, E.2, F.20, F.21 |
| E31 | `E31-cpp-raii.md` | RAII; rule of zero and of five | X3, X1 | Stroustrup TC++PL 4e §13.3; Core Guidelines R.1, E.6, C.20, C.21 |
| E32 | `E32-cpp-naming-conventions.md` | Naming styles (never names) | X3 (style only) | Core Guidelines NL.5, NL.8–NL.10 |
| E33 | `E33-sequential-search.md` | Linear search | X2 (X1 for std library) | Knuth TAOCP 3 §6.1; C++ [alg.find] |

## Limits of this version
- No entry makes any name a defining operation; names are excluded only under X1 by a standard facility that requires them (E29-C2, E30-C1, E31-C2).
- No entry excludes a literal value, tolerance, size, cutoff or limit unless the item names the standard that fixes it and the quoted text requires that standard (E18, E19, E21, E22, E26, E28).
- Where a choice could be read either way, it is listed as optional.
- Source access: ISO standards and most books cost money; whether copies may be held in the VE is an owner decision (SPEC-906 C-906-26, COM-050) `[owner]`. The freely available sources are the RFCs, POSIX (online edition), the Unicode Standard, the C++ working draft (not the published ISO text), the C++ Core Guidelines, the TIFF 6.0 and SMF documents as published, and the web pages cited.
- Web pages consulted in this session (for section titles only; no text copied): https://www.science.smith.edu/~jorourke/books/toc.html , https://www.science.smith.edu/~jorourke/books/cgc-dtoc.html , https://www.music.mcgill.ca/~ich/classes/mumt306/StandardMIDIfileformat.html ; publication of Krauss 2008 located by web search (https://www.drdobbs.com/cpp/matching-wildcards-an-algorithm/210200888). A fetch of the RevEng CRC catalogue was interrupted; E21's parameter values are from knowledge and marked [verify citation].
