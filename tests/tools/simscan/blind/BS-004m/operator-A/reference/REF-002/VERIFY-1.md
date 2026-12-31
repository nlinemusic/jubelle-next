# REF-002 citation check, pass 1 (A-REFSET-002)

Checker: session A-REFSET-002, fresh specification agent (ENV-A), not the writer of REF-001 or of R-REFSET-001's check; 29 Dec 2026. Under SPEC-906 v0.9 R-140 item 3 and OD-930 (free sources only).

Method: for each citation supporting a `Dn` or `Cn` item that was marked `[verify citation]`, "title/section/stable name checked" only, "checked by R-REFSET-001" (REF-001's marks were not written to the v0.9 definition), or unmarked, a free public copy was opened with WebFetch and the cited part read for the proposition the item relies on. Paid sources were not opened. Reasons are in the checker's own words. A citation confirmed here is marked `[verified-1]` in the entry; it counts as `verified` only after pass 2 confirms it. "Copy" gives the edition or the date the copy was opened (29 Dec 2026 unless stated).

Columns: entry/item | source | edition / copy | URL opened | section found | confirmed | reason.

## E01 Comparison sorts
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E01-D1 | Sedgewick–Wayne, *Algorithms* 4e, public site | site as served 28–29 Dec 2026 | https://algs4.cs.princeton.edu/21elementary/ | 2.1 Elementary Sorts | yes | Insertion sort grows a sorted left part, moving larger items one place right to make room (so scanning from the right end); counts exchanges too. |
| E01-D2 | same | same | same | 2.1 | yes | Selection sort finds the smallest remaining item and exchanges it into the next position, repeated. |
| E01-D3 | Sedgewick–Wayne | same | https://algs4.cs.princeton.edu/22mergesort/ | 2.2 Mergesort | no (partial) | Split, sort halves, merge is stated; front-element comparison and remainder copy not stated in prose. Not relied on. |
| E01-D3 | Open Data Structures (Java ed.), Morin | online edition as served 29 Dec 2026 | https://opendatastructures.org/ods-java/11_1_Comparison_Based_Sorti.html | 11.1.1 Merge-Sort | yes | Splits into halves, sorts each recursively, merge takes the smaller front element and copies the rest once one side is empty. |
| E01-D4 | Sedgewick–Wayne | site | https://algs4.cs.princeton.edu/23quicksort/ | 2.3 Quicksort | yes | Partition around an item placed in final position, then sort both sides recursively; partition comes first. |
| E01-D5 | Sedgewick–Wayne | site | https://algs4.cs.princeton.edu/24pq/ | 2.4 Priority Queues (heapsort) | no (partial) | Construction then sortdown is stated; exchange-with-last wording only implied. Not relied on. |
| E01-D5 | Open Data Structures | as above | as above | 11.1.3 Heap-sort | yes | Builds the heap first, then repeatedly swaps root with last heap element, shrinks the heap and trickles down from the root. |
| E01-D6 | Sedgewick–Wayne | site | https://algs4.cs.princeton.edu/25applications/ | 2.5 Sorting Applications (stability) | no | Says insertion sort and mergesort are stable, but not the tie mechanism the item names. |
| E01-D6 | C++ working draft [algorithm.stable] (second source tried) | eel.is draft, commit 52a6c452 | https://eel.is/c++draft/algorithm.stable | 16.4.6.8 Requirements for stable algorithms | no | Defines stability as keeping equivalent elements' order; nothing on how insertion or merge do it. Also ODS 11.1.1's merge takes from the right input on ties. Item moved to E01-O14. |
| E01-D7 | C++ working draft [alg.sorting] | eel.is draft, commit 52a6c452 | https://eel.is/c++draft/alg.sorting | 26.8 Sorting and related operations | yes | Specifies sort, stable_sort, partial_sort, make_heap, sort_heap in their own subclauses. (ISO/IEC 14882:2020 itself is paid; the draft is the free copy.) |
| — | Hoare 1962 (Computer Journal); Williams 1964, Floyd 1964 (CACM); Bentley–McIlroy 1993 (SP&E) | — | not opened | — | — | Unmarked journal articles, treated as paid (no free copy recorded); every D item they back is covered above or moved. Status: unverified. |
| — | Knuth TAOCP 3; CLRS 3e | — | not opened | — | — | paid-only. |

## E02 Counting and radix sort
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E02-D1 | Open Data Structures (Java ed.) | online, 29 Dec 2026 | https://opendatastructures.org/ods-java/11_2_Counting_Sort_Radix_So.html | 11.2.1 Counting Sort | yes | Counts each key, prefix sum gives positions, placement pass puts each element at its key's position and moves that position on. |
| E02-D2 | same | same | same | 11.2.2 Radix-Sort | yes | Counting-sort passes from least to most significant digit; says correctness depends on counting sort being stable. |
| E02-D3 | Sedgewick–Wayne public site | 29 Dec 2026 | https://algs4.cs.princeton.edu/51radix/ | 5.1 String Sorts | no | Page names MSD.java but does not describe the steps in prose. |
| E02-D3 | Wikipedia "Radix sort" (second source, added) | as served 29 Dec 2026 (stored copy 30 Nov 2026) | https://en.wikipedia.org/wiki/Radix_sort | passage comparing LSD and MSD (no heading shown in the copy read) | yes | MSD distributes by the most significant digit and each bucket is sorted again by the next digit, recursively. Pass 2 should confirm the heading. |
| — | CLRS 3e; Knuth TAOCP 3 | — | not opened | — | — | paid-only. |

## E03 Binary search
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E03-D1 | Sedgewick–Wayne public site | 29 Dec 2026 | https://algs4.cs.princeton.edu/11model/ | 1.1 Programming Model (binary search example) | yes | Keeps lo..hi bounds on a sorted array, tests the middle entry, keeps the half the comparison selects, stops when found or interval empty. |
| E03-D2 | same | same | same | same | yes | The comparison with the middle entry decides which half is kept; the middle is taken inside the current bounds. |
| E03-D1/D2 | Bloch 2006, Google Research blog | post of 2 Jun 2006, update 17 Feb 2008 | https://research.google/blog/extra-extra-read-all-about-it-nearly-all-binary-searches-and-mergesorts-are-broken/ | whole post | no | Shows the method only as code and gives several overflow-safe midpoint forms (supports E03-O11 being open). Not relied on. |
| E03-C1 | C++ working draft | eel.is, commit 52a6c452 | https://eel.is/c++draft/iterator.requirements.general ; https://eel.is/c++draft/alg.binary.search | 24.3.1 [iterator.requirements.general]; 26.8.4 [alg.binary.search] | yes | Ranges are half-open [i, s) with a past-the-end value; the binary-search algorithms take first and last. |
| E03-C2 | C++ working draft | same | https://eel.is/c++draft/alg.binary.search | 26.8.4.2–26.8.4.5 | yes | Fixes the results of lower_bound, upper_bound, equal_range and binary_search. |
| — | Knuth; CLRS; Bentley | — | not opened | — | — | paid-only. |

## E04 Interval merging
No `Dn` or `Cn` item (all moved to `On` by R-REFSET-001). Klee 1977 and CLRS: paid-only, not opened.

## E05 Union–find
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E05-D2, D3 | Sedgewick–Wayne public site | site, stored copy 23 Dec 2026 | https://algs4.cs.princeton.edu/15uf/ | 1.5 Case Study: Union-Find (quick-union) | yes | Find follows links to a self-linked root; union finds both roots and links one to the other. |
| E05-D1 | same | same | same | same | no | Roots are self-linked, but initialisation of every element as its own root is not stated in words. |
| E05-D4 | same | same | same | weighted quick-union; path compression | no (partial) | Union by size and path compression in main text; union by rank (height) only as an exercise. |
| E05-D1 to D4 | Wikipedia "Disjoint-set data structure" (second source, added) | as served 29 Dec 2026 (stored copy 14 Dec 2026) | https://en.wikipedia.org/wiki/Disjoint-set_data_structure | prose on making sets, find, union, union by rank/size, path compression (headings not visible in the copy read) | yes | New element is its own parent; find walks to the root; union links differing roots; rank with increment on ties, or size added; path nodes re-pointed to the root. Pass 2 should confirm headings. |
| — | Tarjan 1975, Tarjan–van Leeuwen 1984 (JACM); Galler–Fischer 1964 (CACM) | — | not opened | — | — | Unmarked journal articles, no free copy recorded: unverified. |
| — | CLRS 3e | — | not opened | — | — | paid-only. |

## E06 Heaps and priority queues
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E06-D1 to D4 | Sedgewick–Wayne public site | stored copy 29 Dec 2026 | https://algs4.cs.princeton.edu/24pq/ | 2.4 Priority Queues | yes | Array-stored complete tree with index arithmetic; swim and sink with the larger child; insert appends then swims; delete-max moves last to top, shrinks, sinks. |
| E06-D1 to D4 | Open Data Structures (Java ed.) | online, 29 Dec 2026 | https://opendatastructures.org/ods-java/10_1_BinaryHeap_Implicit_Bi.html | 10.1 BinaryHeap: An Implicit Binary Tree | yes | Same operations for a min-heap with 0-based children 2i+1, 2i+2. |
| E06-D5 | Sedgewick–Wayne | as above | as above | 2.4, index priority queue and Exercise 5 | partial | An inverse array maps indices to heap positions and only the exchange changes; no change-key procedure is described. Item narrowed to the position map; change-key moved to E06-O9 (no second source tried: narrowing is stricter). |
| E06-D6 | C++ working draft | eel.is, commit 52a6c452 | https://eel.is/c++draft/alg.heap.operations ; https://eel.is/c++draft/priority.queue | 26.8.8 Heap operations; 23.6.4 priority_queue | yes | Heap defined so no parent compares less than a child (max-heap under less); priority_queue keeps its container with make_heap/push_heap/pop_heap, top is front. |
| — | CLRS 3e; Knuth TAOCP 3 | — | not opened | — | — | paid-only. |

## E07 Ring buffer
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E07-D1, D2, D3 | Linux kernel docs, "Circular Buffers" (Howells, McKenney) | as served 29 Dec 2026 | https://docs.kernel.org/core-api/circular-buffers.html | whole page | yes | Fixed-size buffer, head advanced by the producer after inserting, tail by the consumer after removing, both wrap to 0; empty when equal, full kept one slot short. |
| E07-D1 | Open Data Structures 2.3 | online, 29 Dec 2026 | https://opendatastructures.org/ods-java/2_3_ArrayQueue_Array_Based_.html | 2.3 ArrayQueue | partial | Circular array with head and count and modular wrap, but it resizes, so not fixed capacity. Not relied on. |
| — | Knuth TAOCP 1; CLRS 3e | — | not opened | — | — | paid-only. |

## E08 Edit distance
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E08-D1, D2, D3, D5 | Erickson, *Algorithms* 1st ed. (2019), ch. 3 | chapter PDF as served (stored copy 28 Dec 2026; the PDF itself shows no edition) | https://jeffe.cs.illinois.edu/teaching/algorithms/book/03-dynprog.pdf | §3.7 Edit Distance | yes | Prefix table with boundaries i and j, minimum of the three neighbours plus 1 with zero for equal letters, filled row by row, answer in the last cell; defines the distance by unit-cost edits and notes the name Levenshtein. |
| E08-D4 | Wikipedia "Damerau–Levenshtein distance" (added; no free source was cited) | as served 29 Dec 2026 (stored copy 2 Nov 2026) | https://en.wikipedia.org/wiki/Damerau%E2%80%93Levenshtein_distance | algorithm passages (OSA, then unrestricted); headings not visible in the copy read | yes | OSA adds one term from two cells back on both axes plus a cost when adjacent letters are swapped; the unrestricted (Lowrance–Wagner) distance is a different computation giving different results. |
| — | Wagner–Fischer 1974, Lowrance–Wagner 1975 (JACM); Damerau 1964 (CACM); Levenshtein 1966; Ukkonen 1985 | — | not opened | — | — | Unmarked journal articles, no free copy recorded: unverified. |
| — | CLRS 3e | — | not opened | — | — | paid-only. |

## E09 Wildcard matching
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E09-D1 | POSIX.1-2017 / Open Group Base Specifications Issue 7, 2018 ed., XCU ch. 2 | online edition as served 29 Dec 2026 | https://pubs.opengroup.org/onlinepubs/9699919799/utilities/V3_chap02.html | 2.13 Pattern Matching Notation (2.13.1–2.13.3) | yes | `?` one character, `*` any string including empty, bracket expressions with `!` for negation, backslash escapes. The `fnmatch()` page was not opened. |
| E09-D3 | Krauss, "Matching Wildcards: An Algorithm", Dr. Dobb's | page as served 29 Dec 2026 (no date shown on the copy) | https://www.drdobbs.com/cpp/matching-wildcards-an-algorithm/210200888 | the article (revised algorithm) | yes (content) | Keeps the place after the last star and the text place; on mismatch goes back there with the text place advanced by one; at end of text skips stars and matches only if the pattern is done. Date Aug 2008 not shown on the copy: still to check. |
| E09-D2 | no free source cited; tried Wikipedia "Matching wildcards" | stored copy 12 Oct 2026 | https://en.wikipedia.org/wiki/Matching_wildcards | recursive definition passage | no | The definition's formula did not survive in the copy read; base cases not stated. Item moved to E09-O8. |

## E10 Monotone-chain convex hull
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E10-D1, D2 | cp-algorithms "Convex Hull construction" (CC BY-SA) | page last updated 19 Sep 2026 | https://cp-algorithms.com/geometry/convex-hull.html | Monotone chain Algorithm | yes | Sorts by x then y; each chain is a stack that pops while the turn is not in the chain's direction. |
| E10-D3 | same | same | same | same | partial | Upper and lower chains are joined at the extreme points without repeating them, but both are built in one forward pass, not a forward and a reverse scan. Item narrowed; scan arrangement is new E10-O8. |
| — | Andrew 1979 (IPL) | — | not opened | — | — | Elsevier journal, treated as paid: unverified. |
| — | O'Rourke, *Computational Geometry in C* | — | not opened | — | — | Book, no free copy: title-only (contents page). |
| — | de Berg et al. | — | not opened | — | — | paid-only. |

## E11 Graham's scan
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E11-D1, D2 | cp-algorithms "Convex Hull construction" | page last updated 19 Sep 2026 | https://cp-algorithms.com/geometry/convex-hull.html | Graham's scan Algorithm | yes | Anchor is the bottom-most point (smaller x on ties); others sorted by angle about it using the orientation test. |
| E11-D3 | same | same | same | same | partial | Stack scan pops while the turn is not in the sort's direction, but the page sorts clockwise and keeps clockwise turns, not left turns. Item narrowed; direction is new E11-O8. |
| — | Graham 1972 (IPL) | — | not opened | — | — | Elsevier journal, treated as paid: unverified. |
| — | O'Rourke | — | not opened | — | — | title-only. |
| — | CLRS 3e | — | not opened | — | — | paid-only. |

## E12 Orientation predicate
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E12-D1 | cp-algorithms "Oriented area of a triangle" | page last updated 8 Jun 2022 | https://cp-algorithms.com/geometry/oriented-triangle-area.html | whole page | yes | Twice the signed area is a cross product of two edge vectors, equal to the item's expression; its sign is the turn test. |
| E12-D2 | same | same | same | same | yes | Positive for counter-clockwise, negative for clockwise. The page does not state an axis direction; the item already limits the convention to y-up and counts the y-down sense. |
| — | O'Rourke | — | not opened | — | — | title-only. |
| — | Shewchuk 1997 (DCG, Springer) | — | not opened | — | — | treated as paid: unverified. |
| — | CLRS; de Berg | — | not opened | — | — | paid-only. |

## E15 Line and segment intersection
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E15-D1 | cp-algorithms "Check if two segments intersect" | page last updated 12 Aug 2026 | https://cp-algorithms.com/geometry/check-segments-intersection.html | whole page | yes | Checks each segment's ends lie on different sides of the other's line by cross-product signs; collinear case by overlap of projections on both axes. |
| E15-D2 | Bourke, "Points, lines, and planes" | page as served 29 Dec 2026; section dated April 1989 | https://paulbourke.net/geometry/pointlineplane/ | Intersection point of two line segments in 2 dimensions | partial | Parametric lines, common denominator for both parameters, point = start + parameter × direction, segments need both parameters in [0,1]. The expressions are images and could not be read. Item narrowed; expressions are new E15-O9. |
| E15-D2 | Wikipedia "Line–line intersection" (second source) | stored copy 4 Sep 2026 | https://en.wikipedia.org/wiki/Line%E2%80%93line_intersection | segment (t, u) passage, no heading visible | no | Unit-interval test and zero denominator stated, but the t and u formulas were not in the copy read. |
| E15-D3 | Bourke | as above | as above | same section | yes | A zero denominator means parallel lines (coincident if numerators are also zero). |
| — | O'Rourke | — | not opened | — | — | title-only. |
| — | CLRS; Goldman | — | not opened | — | — | paid-only. |

## E13 Point in polygon
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E13-D1 | Franklin, "PNPOLY – Point Inclusion in Polygon Test" | page as served 29 Dec 2026 | https://wrfranklin.org/Research/Short_Notes/pnpoly.html | whole page | yes | Visits every edge (first paired with last), checks the edge straddles the point's horizontal line, checks the crossing is on the ray, flips a parity flag. |
| E13-D2 | ISO 32000-1:2008, Adobe free copy | PDF 32000-1:2008 as published by Adobe | https://opensource.adobe.com/dc-acrobat-sdk-docs/pdfstandards/PDF32000_2008.pdf | 8.5.3.3.2 Nonzero Winding Number Rule | partial | Ray count goes up for crossings one way and down the other; non-zero is inside. It does not state the per-edge "point left of an upward edge" test. Item narrowed; that test is new E13-O8. |
| E13-D3 | same | same | same | 8.5.3.3 Filling (8.5.3.3.2, 8.5.3.3.3) | yes | Defines both fill rules. Title in REF-001 ("Winding Number Rules") corrected to "Filling". |
| — | Haines 1994 | — | not opened | — | — | paid-only. |
| — | Hormann–Agathos 2001 (Elsevier) | — | not opened | — | — | treated as paid: unverified. |
| — | O'Rourke | — | not opened | — | — | title-only. |

## E14 Polygon area and centroid
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E14-D1 | Bourke, polygon area and centroid | page as served 29 Dec 2026; section July 1988 | https://paulbourke.net/geometry/polygonmesh/ | Calculating the area and centroid of a polygon | no | Closing vertex and sign rule in text, but the formula is an image. |
| E14-D1 | Wikipedia "Shoelace formula" (second source, added) | stored copy 21 Dec 2026 | https://en.wikipedia.org/wiki/Shoelace_formula | triangle form (no heading visible) | yes | Sums one signed 2×2 determinant per edge and halves it; formulas themselves not in the copy read, but the per-edge determinant is the item's term. Pass 2 should look at the rendered formula. |
| E14-D2 | Bourke | as above | as above | same | no | Centroid formula is an image. |
| E14-D2 | Wikipedia "Centroid" (second source) | stored copy 16 Nov 2026 | https://en.wikipedia.org/wiki/Centroid | polygon passage | no | Formula stripped from the copy read. Item moved to E14-O8. |
| E14-D3 | Bourke | as above | as above | same | yes | Sign of the unsigned-off area gives order: positive counter-clockwise. (Shoelace page says the same.) |
| — | O'Rourke | — | not opened | — | — | title-only. |
| — | Braden 1986 (T&F) | — | not opened | — | — | treated as paid: unverified. |

## E16 Least squares
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E16-D1 | NIST/SEMATECH e-Handbook | stored copy 18 Dec 2026 | https://www.itl.nist.gov/div898/handbook/pmd/section1/pmd141.htm | 4.1.4.1 Linear Least Squares Regression | no | Minimising squared deviations, but no closed-form slope or intercept. |
| E16-D1 | Wikipedia "Simple linear regression" (second source) | stored copy 21 Sep 2026 | https://en.wikipedia.org/wiki/Simple_linear_regression | Formulation and computation (inferred) | no | Formulas stripped from the copy read; intercept-from-slope only implied. Item moved to E16-O7. |
| E16-D2 | NIST 4.1.4.1 | as above | as above | 4.1.4.1 | no | No design matrix or solver named. |
| E16-D2 | Wikipedia "Linear least squares" (second source, added) | stored copy 30 Nov 2026 | https://en.wikipedia.org/wiki/Linear_least_squares | body (headings not visible) | yes | Builds the design matrix from the observations; solves by the normal equations or orthogonal decomposition methods. QR and SVD not named by name: pass 2 to judge. |
| E16-D3 | NIST e-Handbook | stored copy 14 Nov 2026 | https://www.itl.nist.gov/div898/handbook/pmd/section1/pmd143.htm | 4.1.4.3 Weighted Least Squares Regression | partial | A weight per data point in the fitting criterion; squared-residual form not written. |
| E16-D3 | Wikipedia "Linear least squares" (second source) | as above | as above | WLS passage | yes | Weighted least squares minimises a weighted sum of squared residuals. |
| — | Numerical Recipes 3e; Golub–Van Loan 4e | — | not opened | — | — | paid-only. |
| — | Welford 1962 (Technometrics) | — | not opened | — | — | treated as paid: unverified. |

## E17 Bézier flattening
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E17-D1 | Sederberg, *Computer Aided Geometric Design*, BYU course notes, 2012 | PDF from BYU ScholarsArchive (stored copy 12 Dec 2026) | https://scholarsarchive.byu.edu/cgi/viewcontent.cgi?article=1000&context=facpub | 2.3 The de Casteljau Algorithm | yes | Repeated linear interpolation of neighbouring points gives the curve point; the same table gives the control points of the two halves. Cited "ch. 2" corrected to §2.3. |
| E17-D2 | same | same | same | 15.4 Tessellation of Bézier Curves and Surfaces | yes | Samples evenly in the parameter domain and joins the points into a polyline. |
| E17-D3 | same | same | same | 2.3 and 15.4 | no | Only repeated subdivision until polygons converge, and even sampling; no flatness test. No other free source cited; item moved to E17-O9. |
| E17-D4 | ISO 32000-1:2008, Adobe free copy | as published by Adobe | https://opensource.adobe.com/dc-acrobat-sdk-docs/pdfstandards/PDF32000_2008.pdf | 10.6.2 Flatness Tolerance | yes | The tolerance is the largest allowed device-pixel distance between the curve and its approximating segments, set by `i` or FL. §8.5.2.2 Cubic Bézier Curves also opened: defines the curve, no subdivision method. |
| — | Farin 5e; Wang 1984 | — | not opened | — | — | paid-only. |

## E18 Base64 (E18-O1 not changed, OD-932)
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E18-D1 | RFC 4648 | October 2006 (RFC Editor copy, 29 Dec 2026) | https://www.rfc-editor.org/rfc/rfc4648 | 3.2 Padding of Encoded Data; 4 Base 64 Encoding (Table 1); 5 URL and Filename Safe Alphabet (Table 2) | yes | Fixes both alphabets, `=` padding and its rules, and the left-to-right 6-bit split of each 24-bit group. |
| E18-D2 | same | same | same | 4 | partial | Encoding steps (24-bit groups, four 6-bit indices, final one or two octets give two or three characters plus padding) stated; decoding steps not described. Decoding moved to new O. |
| E18-D2 (decoding) | RFC 2045 (second source) | November 1996 | https://www.rfc-editor.org/rfc/rfc2045 | 6.8 Base64 Content-Transfer-Encoding | no | Also encoding only; says decoders ignore characters outside the alphabet. |

## E19 Hex / base16 (E19-O2 not changed, OD-932)
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E19-D1 | RFC 4648 | October 2006 | https://www.rfc-editor.org/rfc/rfc4648#section-8 | 8 Base 16 Encoding (Table 5) | yes | Upper-case alphabet; each octet treated as two concatenated 4-bit groups taken left to right, so high half first. The library-call sentence rests on other standards; moved to E19-O6 (one citation must carry the whole item). |
| E19-O6 (formerly in D1) | C++ working draft [charconv] | eel.is, commit 52a6c452 | https://eel.is/c++draft/charconv | 28.2 Primitive numeric conversions | yes (for from_chars/to_chars only) | Both take a base; to_chars writes lower-case digits. `%02x`, `std::hex`, `strtol` not checked. |
| E19-D2 | RFC 4648 | as above | as above | 8 | partial | Splitting an octet into two 4-bit halves, high first, each to one digit. Shift-and-mask, digit ranges and ×16 accumulation rest only on Knuth (paid): moved to E19-O7. |
| — | Knuth TAOCP 2 | — | not opened | — | — | paid-only. |

## E20 Run-length encoding
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E20-D1 | Wikipedia "Run-length encoding" (added; only a paid source was cited) | stored copy 4 Sep 2026 | https://en.wikipedia.org/wiki/Run-length_encoding | opening description | yes | A run of consecutive equal values is kept as one value and its count; decoding repeats each value its count, in order. |
| E20-D2 | TIFF Revision 6.0 Final, 3 June 1992 (ITU-hosted copy; publisher shown as Aldus Corporation) | PDF as served 29 Dec 2026 | https://www.itu.int/itudoc/itu-t/com16/tiff-fx/docs/tiff6.pdf | Section 9 PackBits Compression, p. 42 | yes | n 0..127 copies n+1 literal bytes; −1..−127 repeats the next byte 1−n times; −128 is a no-op. |
| E20-D3 | same | same | same | same | yes | Encoder makes literal and replicate runs; runs over 128 bytes are split. Its advice on two-byte repeats confirms E20-O2 is a choice. |
| — | Apple TN1023 | — | not opened | — | — | No URL recorded and the items are covered: unverified. |
| — | Golomb 1966 (IEEE) | — | not opened | — | — | paid-only. |

## E21 CRC-16
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E21-D1 | Cook, CRC RevEng catalogue, 16-bit | page last updated 11 Dec 2024, opened 29 Dec 2026 | https://reveng.sourceforge.io/crc-catalogue/16.htm | entries CRC-16/ARC, /IBM-3740, /XMODEM, /KERMIT, /MODBUS, /IBM-SDLC | yes | Width, poly, init, refin, refout, xorout and the aliases named in the item (CCITT-FALSE, X-25) all match. |
| E21-D2 | Williams, "A Painless Guide to CRC Error Detection Algorithms", v3, 19 Aug 1993 | zlib.net mirror | https://zlib.net/crc_v3.txt | §8 simple, §9 table, §10 direct table, §11 reflected | partial | Bitwise shift with XOR of the poly when a one leaves the top; table indexed by top byte XOR input byte; reflected form shifts right with a reflected table. Computing table entries from the bitwise loop not confirmed: moved to E21-O7. Section range corrected to §§8–11. |
| E21-D3 | same | same | same | §15 parameterised model | yes | INIT is the register's starting value; XOROUT is applied to the final value after any output reflection. |
| — | Sarwate 1988 (CACM) | — | not opened | — | — | Unmarked journal article, no free copy recorded: unverified. |
| — | ITU-T V.41 | — | not opened | — | — | Supports no item on its own after D1 was checked against RevEng: unverified. |

## E22 UTF-8
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E22-D1 | RFC 3629 (STD 63), Nov 2003 | RFC Editor copy, 29 Dec 2026 | https://www.rfc-editor.org/rfc/rfc3629 | 3 UTF-8 definition; 4 Syntax of UTF-8 Byte Sequences | yes | Range table with byte counts, lead prefixes and 10xxxxxx continuation; value bits placed with the lowest bit in the last octet working back, which puts the high bits first; surrogates, overlongs and values above 10FFFF excluded. |
| E22-D2 | same | same | same | 3 | yes | Encoding: choose the octet count by range, set the prefix bits, fill the value bits. Decoding: the lead octet fixes the count, value bits are taken from each octet's x positions (six per continuation octet), and invalid sequences must be rejected (§3 examples, §4 grammar). Pass 2 should judge whether "six bits at a time" is stated closely enough. |
| — | Unicode 15.1.0, ch. 3 §3.9 | — | not opened | — | — | Free PDF, but both items are carried by RFC 3629; not checked: unverified. |

## E23 Roman numerals
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E23-D1 | Unicode 15.1.0, ch. 22 §22.3 | — | https://www.unicode.org/versions/Unicode15.1.0/ch22.pdf | — | not opened | The site refuses automated fetching of the chapter PDF (robots). |
| E23-D1 | Unicode Character Database 15.1.0, UnicodeData.txt (the "character database" the item names; added as its own citation) | file as served 30 Dec 2026 | https://www.unicode.org/Public/15.1.0/ucd/UnicodeData.txt | entries U+2160, 2164, 2169, 216C–216F | yes | Numeric values 1, 5, 10, 50, 100, 500, 1000, each a compatibility character for I, V, X, L, C, D, M. |
| — | Chicago Manual 17e; Knuth TAOCP 2 | — | not opened | — | — | paid-only. |

## E24 Gregorian calendar
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E24-D1 | Hinnant, "chrono-Compatible Low-Level Date Algorithms" | stored copy 29 Dec 2026 | https://howardhinnant.github.io/date_algorithms.html | is_leap; month-length tables; days_from_civil (eras) | yes | Leap rule with 4, 100, 400; common and leap month lengths; 400-year eras of 146 097 days. |
| E24-D2 | same | same | same | days_from_civil | yes | Year shifted to start in March; era and year-of-era; day-of-year from the shifted month by a floor-division linear formula. |
| E24-D3 | same | same | same | days_from_civil discussion | no | No summing form with y/4 − y/100 + y/400 over whole years; RFC 3339 opened too and has none. Moved to E24-O9. |
| E24-D1 | RFC 3339 | July 2002 | https://www.rfc-editor.org/rfc/rfc3339 | Appendix C; §5.7 | partial | Leap rule and month lengths, no cycle. Not relied on. |
| — | Reingold–Dershowitz 4e; ISO 8601-1:2019 | — | not opened | — | — | paid-only. |
| — | Fliegel–Van Flandern 1968 (CACM) | — | not opened | — | — | Unmarked, no free copy recorded: unverified. |

## E25 Day of week
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E25-D1 | RFC 3339 | July 2002 | https://www.rfc-editor.org/rfc/rfc3339 | Appendix B Day of the Week | partial | Zeller-style: month shifted so February is last (year decremented), century and year terms, sum modulo 7. The day-count arm of the item is not in this source; narrowed, day-count form is E25-O7. |
| E25-D2 | WG14 N2310 (C17 draft, 6 Nov 2018) | PDF as served 29 Dec 2026 | https://www.open-std.org/jtc1/sc22/wg14/www/docs/n2310.pdf | 7.27.1 Components of time | yes | `tm_wday` is days since Sunday, range [0, 6]. |
| — | Zeller 1887 | — | not opened | — | — | No free copy recorded: unverified. |
| — | ISO/IEC 9899:2018; ISO 8601-1; Reingold–Dershowitz | — | not opened | — | — | paid-only (the draft above is the free copy). |

## E26 ISO 8601 parsing
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E26-D1 | RFC 3339 | July 2002 | https://www.rfc-editor.org/rfc/rfc3339 | 5.6 Internet Date/Time Format; 5.7 Restrictions | yes | Grammar fixes field order, widths, separators, fraction after a period, Z or ±hh:mm; §5.7 gives day-by-month and leap limits, hour 00–23, second up to 60. |
| E26-D2 | same | same | same | 5.6 | no | A grammar only; no reading procedure. No other free source cited. Moved to E26-O8. |
| — | ISO 8601-1:2019 | — | not opened | — | — | paid-only. |

## E27 Path normalisation
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E27-D1 | RFC 3986 (STD 66) | January 2005 | https://www.rfc-editor.org/rfc/rfc3986 | 5.2.4 Remove Dot Segments | yes | Input and output buffers with rules A–E. §6.2.2.3 not reached in the copy read (section exists under 6.2.2 in the RFC; pass 2 may check). |
| E27-D2 | C++ working draft | eel.is, commit 52a6c452 | https://eel.is/c++draft/fs.path.generic ; https://eel.is/c++draft/fs.path.gen | 31.12.6.2 Generic pathname format; 31.12.6.5.11 Generation | yes | Normal-form steps; lexically_normal returns a path in normal form. |
| E27-D3 | POSIX.1-2017 Base Definitions | 2018 ed. online | https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/V1_chap04.html | 4.13 Pathname Resolution | no | Resolves each name against its predecessor directory; no lexical stack method. No other free source cited. Moved to E27-O7. |

## E28 Variable-length quantities
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E28-D1, D2 | SMF 1.0 (RP-001) | — | https://midi.org/standard-midi-files-specification | — | not opened | The PDF is offered only behind a members' download: not a free public copy. |
| E28-D1 | Wikipedia "Variable-length quantity" (second source, added) | stored copy 21 Dec 2026 | https://en.wikipedia.org/wiki/Variable-length_quantity | general description (no headings) | partial | Seven value bits, top-bit continuation on all but the last, most significant group first. No four-byte limit stated: narrowed, limit is E28-O6. |
| E28-D2 | same | same | same | worked example for 137 | partial | Groups taken from the low end and written with the lowest last, flag on the others. No decoding steps: narrowed, decoding is E28-O7. |
| E28-D3 | Google, Protocol Buffers "Encoding" | stored copy 30 Dec 2026 | https://protobuf.dev/programming-guides/encoding/ | Base 128 Varints; More Integer Types › Signed Integers | yes | Low group first with continuation bit; int32/int64 negatives in two's complement over ten bytes; sint32/sint64 ZigZag. The LEB128 arm rests on DWARF 5 (not opened): moved to E28-O8 (one citation per item). |
| — | DWARF 5 §7.6 | — | not opened | — | — | unverified. |

## E29 C++ ranges and iterators
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E29-C1 | C++ working draft | eel.is, commit 52a6c452 | https://eel.is/c++draft/iterator.requirements.general | 24.3.1 | yes | Ranges given as a beginning and an end iterator, half-open with a past-the-end value. |
| E29-C2 | same | same | https://eel.is/c++draft/stmt.ranged ; /range.access ; /iterator.traits ; /container.requirements.general | 8.6.5; 25.3 (begin, end, cbegin, cend, size, empty, data); 24.3.2.3; 23.2.2.2 [container.reqmts] | yes | Range-for and ranges::begin/end look up members begin/end, else free functions by ADL; iterator_traits uses the member types; container requirements name value_type, iterator, const_iterator, difference_type and begin, end, cbegin, cend, size, empty (data is in [range.access]). |
| E29-C3 | same | same | https://eel.is/c++draft/stmt.ranged | 8.6.5 | yes | Range-for is defined as the loop `for (; begin != end; ++begin)`, so both forms are the language's own. |
| — | Stroustrup TC++PL 4e | — | not opened | — | — | paid-only. |

## E30 C++ error styles
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E30-C1 | C++ working draft | eel.is, commit 52a6c452 | https://eel.is/c++draft/optional ; /expected ; /syserr ; /std.exceptions | 22.5; 22.8; 19.5 (19.5.4 error_code, errc in 19.5.2); 19.2 | yes | All the named types and members are specified there; the nine standard exception classes are in 19.2. |
| E30-C2 | (no citation) | — | — | — | — | The item cites nothing: it rests on the quoted text alone. Not moved here (nothing to verify); flagged for the coordinator, see report. |
| — | C++ Core Guidelines (I.10, E.2, E.3, F.20, F.21, E.25–E.28) | — | not opened | — | — | Back only `On` items: not checked. |

## E31 C++ RAII
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E31-C1 | C++ Core Guidelines (source file) | stored copy 26 Oct 2026 | https://raw.githubusercontent.com/isocpp/CppCoreGuidelines/master/CppCoreGuidelines.md (published at https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines) | R.1 Manage resources automatically using resource handles and RAII | yes | Says to acquire the resource in the constructor and release it in the destructor. E.6, C.20, C.21 not read. |
| E31-C2 | C++ working draft | eel.is, commit 52a6c452 | https://eel.is/c++draft/class.copy.ctor ; /class.copy.assign ; /class.dtor ; /thread.lock.guard | 11.4.5.3; 11.4.6 (added stable name); 11.4.7; 32.6.5.2 | yes | Copy/move constructor and assignment forms, destructor takes no parameters; lock_guard calls lock() and unlock() and requires Cpp17BasicLockable. |
| — | Stroustrup TC++PL 4e | — | not opened | — | — | paid-only. |

## E32 C++ naming conventions
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E32-C1 | C++ Core Guidelines (source file) | stored copy 26 Oct 2026 | as E31 | NL.9 Use ALL_CAPS for macro names only; NL.10 Prefer underscore_style names | yes | NL.9 keeps ALL_CAPS for macros; NL.10 recommends underscore_style as the original C and C++ and standard-library style, as a default when there is a choice. NL.5, NL.8 not read. |
| E32-C2 | (refers to E29-C2) | — | — | — | — | No own citation; it points to E29-C2, checked above. |

## E33 Sequential search
| Item | Source | Copy | URL | Section found | Confirmed | Reason |
|---|---|---|---|---|---|---|
| E33-D1 | Miller–Ranum, *Problem Solving with Algorithms and Data Structures using Python*, Runestone | page as served 30 Dec 2026 | https://runestone.academy/ns/books/published/pythonds/SortSearch/TheSequentialSearch.html | 6.3 The Sequential Search | yes | Starts at the first item, moves item to item until the target is found or items run out, then reports absent. |
| E33-D2 | C++ working draft | eel.is, commit 52a6c452 | https://eel.is/c++draft/alg.find ; https://eel.is/c++draft/alg.any.of | 26.6.6 Find; 26.6.2 Any of (added stable name) | yes | find/find_if/find_if_not return the first match in [first, last) or last; any_of is in [alg.any.of]. |
| — | Knuth TAOCP 3 | — | not opened | — | — | paid-only. |

## Summary of pass 1 (A-REFSET-002, 30 Dec 2026)
- Citations marked `[verified-1]`: 53 (across E01–E33; several back more than one item). Of these, 8 are free sources this pass added because the cited one failed (Wikipedia pages, the Unicode Character Database).
- Checks that failed (source opened but did not state the proposition, or could not be opened: Unicode ch. 22 PDF refused robots; SMF 1.0 needs a members' download): 23 rows above. A further 14 rows were partial and led to narrowing.
- Paid-only or unmarked journal/book citations not opened: 48 rows (paid-only books and standards; journal articles with no free copy recorded, left unverified).
- Items moved whole to the always-counted list: 8. Items narrowed with a part moved to a new `On` line: 13. New `On` lines: 21. Nothing widened; no exclusion added. E18-O1, E19-O2 untouched.
- For pass 2: headings of the Wikipedia passages were not visible in the copies read (E02, E05, E08, E14, E16, E28); E14-D1 rests on the per-edge determinant being the item's term; E22-D2's "six bits at a time" is RFC 3629's x-bit filling in other words; E16-D2's QR/SVD are named in the source only as orthogonal decomposition methods.
