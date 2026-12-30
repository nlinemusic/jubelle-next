# REF-002 pass 2: independent re-check of every `[verified-1]` citation

**Checker:** session R-REFSET-002-check2 (fresh specification agent, ENV-A; second of two checkers; prompt `sessions/2026-12-30-R-REFSET-002-check2.prompt.md`). Not the writer of REF-001, not pass 1, not an operator, reviewer or re-checker, no history entry on any scanner, generator or filter unit. **Date:** 30 Dec 2026. **Rule:** SPEC-906 v0.9 R-140 item 3 (citable items and verified citations; REF-002 step (2)).

**Method.** Each free copy was found from the citation in the entry and opened with WebFetch on 30 Dec 2026 (the tool sometimes served a stored copy; its date is given where the tool reported one). The cited section was located and read for the exact proposition of the item, as narrowly as the item states it. Pass 1's record (`VERIFY-1.md`) was not opened until every row below was recorded. Reasons are in this checker's own words; no quotation exceeds 15 words. "yes" = the citation alone supports the whole of the item (as narrowed where stated); "no" = it does not.

## 1. Per citation and item

| Item | Free copy opened | Section found | Supports? | Reason |
|---|---|---|---|---|
| E01-D1 | https://algs4.cs.princeton.edu/21elementary/ | §2.1, insertion sort | yes | Prose: each item placed among the sorted earlier ones, larger items moved one place right. |
| E01-D2 | same | §2.1, selection sort | yes | Prose: find the smallest remaining item, exchange it into the next place, repeat. |
| E01-D3 | https://opendatastructures.org/ods-java/11_1_Comparison_Based_Sorti.html | §11.1.1 Merge-Sort | yes | Split in halves, sort each recursively, merge by taking the smaller front; copy the rest when one side is empty. |
| E01-D4 | https://algs4.cs.princeton.edu/23quicksort/ | §2.3 | yes | Partition first, then sort the two parts recursively. |
| E01-D5 | ODS (as E01-D3) | §11.1.3 Heap-sort | yes | Build a heap, then repeatedly swap root with last, shrink, trickle down from root. ODS uses a min-heap and reverses; D5 does not state an orientation. |
| E01-D7 | https://eel.is/c++draft/alg.sorting | 26.8 [alg.sorting] (sort, stable_sort, partial_sort 26.8.2; make_heap, sort_heap 26.8.8) | yes | All named facilities are specified there. |
| E02-D1 | https://opendatastructures.org/ods-java/11_2_Counting_Sort_Radix_So.html | §11.2.1 | yes | Counts per value, running sum to positions, placement pass. |
| E02-D2 | same | §11.2.2 | yes | Passes from least significant bits; correctness rests on stability of counting sort. |
| E02-D3 | https://en.wikipedia.org/wiki/Radix_sort (stored copy 30 Nov 2026) | MSD/LSD comparison paragraph | yes | Buckets made by the most significant digit are each sorted again by the next digit. |
| E03-C1 | https://eel.is/c++draft/iterator.requirements.general ; https://eel.is/c++draft/alg.binary.search | 24.3.1; 26.8.4 | yes | Ranges are half-open, written first then end; the binary-search algorithms take [first, last). |
| E03-C2 | https://eel.is/c++draft/alg.binary.search | 26.8.4.2–26.8.4.5 | yes | Returns clauses of lower_bound, upper_bound, equal_range, binary_search fix their meanings. |
| E03-D1 | https://algs4.cs.princeton.edu/11model/ (stored copy 27 Dec 2026) | §1.1, binary search paragraph | yes | Prose: keep lo..hi holding the key if present, test the middle, halve, stop when found or empty. |
| E03-D2 | same | same | yes | The middle entry tested lies in the interval and the test decides which half survives. |
| E05-D1 | https://en.wikipedia.org/wiki/Disjoint-set_data_structure (stored copy 14 Dec 2026) | representation; MakeSet | yes | A new element becomes its own parent, a one-element tree. |
| E05-D2 | algs4 §1.5 https://algs4.cs.princeton.edu/15uf/ ; Wikipedia (as E05-D1) | quick-union; Find | yes | Find follows parent links until a root. |
| E05-D3 | same two | quick-union; Union | yes | Find both roots; Wikipedia: do nothing if equal, else link one root under the other. |
| E05-D4 | Wikipedia (as E05-D1) | union by rank, by size; path compression | yes | Rank per root, increment on ties; size sums; visited nodes re-pointed to the root. |
| E06-D1 | https://algs4.cs.princeton.edu/24pq/ ; https://opendatastructures.org/ods-java/10_1_BinaryHeap_Implicit_Bi.html | §2.4; §10.1 | yes | Complete tree in an array, parent/child positions by index arithmetic. |
| E06-D2 | same | swim; bubbleUp | yes | Exchange with parent while out of order. |
| E06-D3 | same | sink; trickleDown | yes | Exchange with the child ordered first while out of order. |
| E06-D4 | same | insert; remove | yes | Append then sift up; last to root, shrink, sift down. |
| E06-D5 (narrowed) | algs4 §2.4 | Creative Problem 5 (index priority queue) | yes | qp[] holds each index's heap position, the inverse of pq[], maintained in exch(). |
| E06-D6 | https://eel.is/c++draft/alg.heap.operations ; https://eel.is/c++draft/priority.queue | 26.8.8; 23.6.4 | yes | Heap defined under comp, default less (max first); priority_queue specified via the heap algorithms. |
| E07-D1 | https://docs.kernel.org/core-api/circular-buffers.html (stored copy 30 Dec 2026) | page as served | yes | Fixed-size buffer, two indices wrapped to 0 at the end. (The page calls the producer index "head"; D1's parenthetical labels are reversed, but names are E07-O1/O2 and nothing rests on them.) |
| E07-D2 | same | same | yes | Producer inserts at head and advances it; consumer takes at tail and advances it. |
| E07-D3 | same | same | yes | Equal indices mean empty; one slot is kept empty to tell full. |
| E08-D1 | https://jeffe.cs.illinois.edu/teaching/algorithms/book/03-dynprog.pdf | §3.7 Edit Distance | yes | Prefix table; Edit(i,0) = i and Edit(0,j) = j. |
| E08-D2 | same | §3.7 | yes | Minimum of insertion, deletion and substitution (free on equal symbols); filled so neighbours come first. |
| E08-D3 | same | §3.7 | yes | Answer is Edit(m, n). |
| E08-D5 | same | §3.7 | yes | Unit costs for all three operations. |
| E08-D4 | https://en.wikipedia.org/wiki/Damerau%E2%80%93Levenshtein_distance (stored copy 2 Nov 2026) | OSA algorithm; true distance algorithm | yes | OSA adds a d[i-2, j-2] + cost candidate on an adjacent swap; the unrestricted algorithm is presented as a separate one. |
| E09-D1 | https://pubs.opengroup.org/onlinepubs/9699919799/utilities/V3_chap02.html | §2.13 Pattern Matching Notation (2.13.1–2.13.3) | yes | Defines `?`, `*` (including the null string), bracket expressions and backslash escape. |
| E09-D3 | https://www.drdobbs.com/cpp/matching-wildcards-an-algorithm/210200888 | Listing One and "Improvement from a Reader" | yes | Saves position after the last star; on mismatch resumes there; the reader's revision on the same page also saves and advances the string position; trailing stars skipped; success only at pattern end. Byline shows "Kirk" only; no date shown. |
| E10-D1 | https://cp-algorithms.com/geometry/convex-hull.html (last updated 19 Sep 2026) | Monotone chain | yes | Points sorted by x then y. |
| E10-D2 | same | same | yes | Each chain pops while the turn test fails, then pushes. |
| E10-D3 (narrowed) | same | same | yes | Upper and lower chains joined; the shared end points are output once. |
| E11-D1 | same | Graham's scan | yes | Bottom-most point, ties by smaller x. |
| E11-D2 | same | same | yes | Others sorted by polar angle about the anchor using the orientation test. |
| E11-D3 (narrowed) | same | same | yes | Pop while the last two and the new point do not turn in the order's direction, then push. |
| E12-D1 | https://cp-algorithms.com/geometry/oriented-triangle-area.html (last updated 8 Jun 2022) | page | yes | Signed area as a cross product (an algebraically identical form); its sign is the turn test. |
| E12-D2 | same | same | yes | Positive area / counter_clockwise() for counter-clockwise points. |
| E13-D1 (narrowed) | https://wrfranklin.org/Research/Short_Notes/pnpoly.html (stored copy 29 Dec 2026) | page | yes | Loop over every edge including the closing one, straddle test, crossing to the right of the point, parity. |
| E13-D2 (narrowed) | https://opensource.adobe.com/dc-acrobat-sdk-docs/pdfstandards/PDF32000_2008.pdf | 8.5.3.3.2 Nonzero Winding Number Rule | yes | Ray crossings add or subtract one by crossing direction; non-zero means inside. |
| E13-D3 | same | 8.5.3.3.2, 8.5.3.3.3 Even-Odd Rule | yes | The format's two fill rules are defined there. |
| E14-D1 | https://en.wikipedia.org/wiki/Shoelace_formula (stored copy 21 Dec 2026; the raw and export forms were refused) | triangle form | **no** | The copy served has the formulas stripped: the per-edge term and the closing-edge convention cannot be read. Bourke's formula is an image. |
| E14-D3 | Wikipedia Shoelace (as above); https://paulbourke.net/geometry/polygonmesh/ | orientation sentence; "Calculating the area and centroid of a polygon" (July 1988) | yes | Both state positive result for counter-clockwise vertices. |
| E15-D1 | https://cp-algorithms.com/geometry/check-segments-intersection.html (last updated 12 Aug 2026) | page | yes | Each segment's ends tested against the other's line by cross-product sign; collinear case by overlap of axis projections. |
| E15-D2 (narrowed) | https://paulbourke.net/geometry/pointlineplane/ | "Intersection point of two line segments in 2 dimensions" | yes | In text: parametric lines, shared denominator, point from P1 + ua(P2 − P1), segments need both parameters in [0, 1]. The ua/ub formulas are images (already E15-O9). |
| E15-D3 | same | same | yes | Zero denominator means parallel (coincident if numerators also zero). |
| E16-D2 | https://en.wikipedia.org/wiki/Linear_least_squares (stored copy 30 Nov 2026) | prose on design matrix, normal equation, numerical methods | yes | Design matrix and solving by the normal equation or "orthogonal decomposition methods" are in prose; QR and SVD are not named, so they count only as members of that class (the solver is counted anyway unless the quoted text names it). |
| E16-D3 | same | GLS / WLS paragraphs | yes | GLS minimises a weighted analogue of the sum of squared residuals with a weight per case; WLS is named as that special case. |
| E17-D1 | https://scholarsarchive.byu.edu/cgi/viewcontent.cgi?article=1000&context=facpub | §2.3 The de Casteljau Algorithm | yes | Subdivision and evaluation by repeated blending of consecutive control points. |
| E17-D2 | same | §15.4 Tessellation of Bézier Curves and Surfaces; §15.4.1 | yes | Sample evenly in the domain and join the points into a polyline. |
| E17-D4 | Adobe ISO 32000-1 copy (as E13-D2) | 10.6.2 Flatness Tolerance | yes | Maximum distance in device pixels between curve and segments, set by `i` or FL. |
| E18-D1 | https://www.rfc-editor.org/rfc/rfc4648 | §3.2, §4 (Table 1), §5 (Table 2); bit order: §9, §10 | yes (section note) | Alphabets, `=` and padding cases are in the cited sections. §4 says the three octets are concatenated left to right; "most-significant-bit first" is written only in §6, but the §9 layout and §10 vectors fix the order. |
| E18-D2 (narrowed) | same | §4 | yes | 24-bit groups as four 6-bit indices; one or two final octets give two or three characters plus padding. |
| E19-D1 | same | §8 (Table 5); §10 | yes (section note) | Upper-case base 16 alphabet in §8; §8 does not say which half comes first; the §10 vector for "fo" fixes high half first. |
| E19-D2 (narrowed) | same | §8; §10 | yes | Each octet as two 4-bit groups, each one character, high half first (by §10). |
| E20-D1 | https://en.wikipedia.org/wiki/Run-length_encoding (stored copy 4 Sep 2026) | opening; encoding and decoding steps | yes | A run kept as one value and its count; encoding counts consecutive repeats; decoding repeats each value its count. |
| E20-D2 | https://www.itu.int/itudoc/itu-t/com16/tiff-fx/docs/tiff6.pdf | Section 9 PackBits Compression, p. 42 | yes | Header n: 0..127 literal n+1 bytes; −1..−127 repeat; −128 no-op. Publisher shown is Aldus. |
| E20-D3 | same | same | yes | Literal and replicate runs; runs over 128 bytes split; the header ranges cap a run at 128. |
| E21-D1 | https://reveng.sourceforge.io/crc-catalogue/16.htm (last updated 11 Dec 2024) | 16-bit entries | yes | All six parameter sets and the aliases CCITT-FALSE and X-25 match the item. |
| E21-D2 | https://zlib.net/crc_v3.txt | §8, §9, §10, §11, §18 | **partly: narrowed** | MSB-first bitwise loop (§8) and both table loops (§10; reflected in §11 words, §18 code) are there. No section gives a bitwise loop for reflected variants, so that part moved to E21-O8. |
| E21-D3 | same | §15 A Parameterized Model For CRC Algorithms | yes | INIT is the register's starting value; XOROUT is applied to the final value. |
| E22-D1 | https://www.rfc-editor.org/rfc/rfc3629 | §3 UTF-8 definition; §4 Syntax | yes | Range table, prefixes, continuation pattern, surrogate ban, U+10FFFF limit; §4's grammar excludes overlongs. |
| E22-D2 | same | §3, §4 | **partly: narrowed** | §3 gives octet count by range and where the bits go, but fills bits from the low end and states no six-bits-at-a-time accumulation or shift-and-mask; those moved to E22-O8. |
| E23-D1 | https://www.unicode.org/Public/15.1.0/ucd/UnicodeData.txt | lines 2160, 2164, 2169, 216C–216F | yes | Numeric values 1, 5, 10, 50, 100, 500, 1000 with compatibility mappings to I V X L C D M. |
| E24-D1 | https://howardhinnant.github.io/date_algorithms.html (stored copy 29 Dec 2026) | is_leap; last_day_of_month tables; era | yes | Divisors 4/100/400, month-length tables, 400-year era of 146097 days (in code and prose). |
| E24-D2 | same | days_from_civil | yes | Jan/Feb moved to the previous year, era and year-of-era split, linear day-of-year formula with floor division. |
| E25-D1 (narrowed) | https://www.rfc-editor.org/rfc/rfc3339 | Appendix B Day of the Week | yes | Zeller-style C routine: months shifted so February is last, day, month, year and century terms mod 7. |
| E25-D2 | https://www.open-std.org/jtc1/sc22/wg14/www/docs/n2310.pdf (dated 6 Nov 2018) | 7.27.1 Components of time | yes | `tm_wday` documented as days since Sunday, 0 to 6. |
| E26-D1 | https://www.rfc-editor.org/rfc/rfc3339 | §5.6 Internet Date/Time Format; §5.7 Restrictions | yes | Grammar fixes fields, widths, separators, fraction and offset; ranges in §5.7 (minute and second ranges in §5.6 comments). |
| E27-D1 | https://www.rfc-editor.org/rfc/rfc3986 | §5.2.4 Remove Dot Segments | yes | Input and output buffers and rules A to E. |
| E27-D2 | https://eel.is/c++draft/fs.path.generic ; https://eel.is/c++draft/fs.path.gen | 31.12.6.2; 31.12.6.5.11 | yes | Normal form defined by the normalisation steps; lexically_normal returns the normal form. |
| E28-D1 (narrowed) | https://en.wikipedia.org/wiki/Variable-length_quantity (stored copy 21 Dec 2026) | general description | yes | Top bit flags another byte; seven value bits; most significant group first, as in MIDI. |
| E28-D2 (narrowed) | same | worked example (137) | yes | Groups taken from the low end, lowest written last, flag on all but the last (text, not image). |
| E28-D3 (narrowed) | https://protobuf.dev/programming-guides/encoding/ (stored copy 30 Dec 2026) | Base 128 Varints; Signed Integers | yes | Seven-bit payloads little-endian with continuation bit; intN two's complement, sintN ZigZag. |
| E29-C1 | https://eel.is/c++draft/iterator.requirements.general | 24.3.1 | yes | Range written beginning then end, up to but not including the end. |
| E29-C2 | https://eel.is/c++draft/stmt.ranged ; range.access ; iterator.traits ; container.reqmts | 8.6.5; 25.3; 24.3.2.3; 23.2.2.2 | yes | Range-for and ranges::begin/end/size/data/empty look up those member names; iterator_traits reads the member types; container requirements list the member types and functions. |
| E29-C3 | https://eel.is/c++draft/stmt.ranged | 8.6.5 | yes | Range-for is defined by an equivalent begin-to-end iterator loop (syntax only, as the item says). |
| E30-C1 | https://eel.is/c++draft/optional ; expected ; syserr ; std.exceptions | 22.5; 22.8; 19.5 (19.5.2 errc, 19.5.4 error_code); 19.2 | yes | All named types and members are specified there. |
| E31-C1 | https://raw.githubusercontent.com/isocpp/CppCoreGuidelines/master/CppCoreGuidelines.md (stored copy 26 Oct 2026) | R.1 | yes | Example: acquire in the constructor, release in the destructor. |
| E31-C2 | https://eel.is/c++draft/class.copy.ctor ; class.copy.assign ; class.dtor ; thread.lock.guard | 11.4.5.3; 11.4.6; 11.4.7; 32.6.5.2 | **partly: narrowed** | The draft says which parameter types make a copy/move constructor or assignment and fixes `~T()`; lock_guard calls lock/unlock. It permits several parameter forms and fixes `T&` return only for implicit members, so the listed signatures are not "fixed"; that part moved to E31-O7. |
| E32-C1 | Core Guidelines source (as E31-C1) | NL.9; NL.10 | yes | ALL_CAPS reserved for macros; underscore_style preferred (as a default), citing the standard library. |
| E33-D1 | https://runestone.academy/ns/books/published/pythonds/SortSearch/TheSequentialSearch.html | §6.3 The Sequential Search | yes | Start at the first item, go item by item, stop when found; absent after the last. |
| E33-D2 | https://eel.is/c++draft/alg.find ; https://eel.is/c++draft/alg.any.of | 26.6.6; 26.6.2 | yes | find/find_if/find_if_not and any_of specified there. |

## 2. Result for the items

- **Confirmed:** 53 citation marks changed from `[verified-1]` to `[verified]`; every `Dn`/`Cn` item that remains has at least one `[verified]` free citation and is marked `citable` on its own line.
- **Failed:** one citation-item pair, Wikipedia "Shoelace formula" for E14-D1 (`[verify-failed-2]` for that item; it stays `[verified]` for E14-D3). Partial support, handled by narrowing: Williams for E21-D2, RFC 3629 for E22-D2, the C++ draft for E31-C2.
- **Items moved whole to always counted:** E14-D1 → E14-O9 (no verified citation left); E30-C2 → E30-O8 (no citation at all).
- **Items narrowed, unsupported part to a new `On` line:** E21-D2 (reflected bitwise loop → E21-O8); E22-D2 (bit-moving steps and check order → E22-O8); E31-C2 (choice of parameter form and assignment return type → E31-O7).
- **Untouched by rule:** E18-O1 and E19-O2 (OD-932). Nothing widened; no `On` item moved to `Dn`/`Cn`; no exclusion added.
- **Flagged, not changed:** E32-C2 cites nothing but excludes nothing of its own (it sends readers to E29-C2, which is `citable`); it is marked so on its line. Citations outside this pass still carry pass 1's / REF-001's wording (`[verify citation]`, `paid-only (OD-930...)`, "section title checked", unmarked journal articles) rather than R-140 item 3's closed list (`title-only`, `unverified`, `paid-only`); none of them supports any item, but the vocabulary is not yet the closed list.

## 3. Comparison with pass 1 (read after section 1 and 2 were recorded)

Where this pass disagreed with `VERIFY-1.md`:
- **E14-D1 (Shoelace).** Pass 1: yes, while noting that the formulas were not in its copy and asking pass 2 to look at the rendered formula. This pass could not obtain a copy with readable formulas (the page as served has them stripped; the raw, export and REST forms were refused), so the term and the closing-edge rule are not stated in anything read. Pass 1 itself treated image or stripped formulas as unsupported for E14-D2, E15-D2 and E16-D1; the same standard applied here moves E14-D1 to E14-O9.
- **E21-D2 (CRC loops).** Pass 1: partial, narrowed only for table generation. This pass also found no bitwise loop for reflected variants anywhere in Williams (§8 and §17 shift left; the reflected form is table-driven, §11 in words, §18 in code), so that part moved to E21-O8; the section reference now includes §18.
- **E22-D2 (UTF-8 steps).** Pass 1: yes, reading "six bits at a time" as RFC 3629's x-bit filling in other words, and asked pass 2 to judge. This pass judged it not stated: the RFC fills bits from the lowest-order end and gives no accumulation loop or shift-and-mask; those steps and the order of checks moved to E22-O8 (consistent with pass 1's own narrowing of E19-D2's shift-and-mask).
- **E31-C2 (special member signatures).** Pass 1: yes. This pass: the draft defines which parameter types make a copy or move member and fixes the forms only for implicit declarations; `const T&` versus `T&` and the `T&` return type are the author's choice, so they moved to E31-O7.
- **E30-C2.** Pass 1 left it in place and flagged it (no citation). This pass moved it to E30-O8, as the pass-2 prompt directs for an item with no citation.
- **Section notes, same outcome.** E18-D1: pass 1 placed the bit order in §4; §4 states only left-to-right concatenation, the order is drawn in §9 and fixed by §10. E19-D1/D2: pass 1 read high-half-first from §8; §8 does not say which half comes first, the §10 vector for "fo" does.
- **Agreed after pass 1's open points.** E16-D2: QR and SVD are not named, but the item counts the solver anyway unless the quoted text names it, and "orthogonal decomposition methods" is in the prose: confirmed. Wikipedia passages without visible headings (E02, E05, E08, E16, E28): located by their content and confirmed.
- No case where pass 1 rejected a citation that this pass would have accepted was examined (this pass re-opened only `[verified-1]` citations).
