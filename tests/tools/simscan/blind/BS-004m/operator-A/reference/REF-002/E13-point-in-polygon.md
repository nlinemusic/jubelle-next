# REF-001 / E13: Point in polygon (crossing number and winding number)

## Summary
Two standard tests decide whether a point lies inside a closed polygon. The **crossing-number** (even–odd, ray-casting) test sends a ray from the point (usually in the +x direction) and counts how many polygon edges it crosses; an odd count means inside. Edges are counted with a half-open rule on their end points so that a ray through a vertex is counted once. The **winding-number** test adds +1 or −1 for each edge that crosses the ray upward or downward, using the orientation test (E12) to decide which side the point is on; a non-zero total means inside (non-zero rule).

## Defining operations (X2)
- **E13-D1 Crossing number:** iterate over every edge (each vertex with its successor, the last with the first); decide whether the edge straddles the ray's line under some half-open rule on its end points; if so, decide whether the crossing lies on the ray and count it; parity of the count is the result. The ray's direction, the exact half-open rule and how the crossing is located are E13-O2 and E13-O4 *(narrowed by R-REFSET-001)*. Haines 1994; O'Rourke §7.4. Status: `citable` (REF-002).
- **E13-D2 Winding number:** same iteration; each crossing of the ray adds one or subtracts one according to the direction in which the edge crosses it; non-zero total means inside. How the direction and side are tested (for example upward with the point to the left, downward with the point to the right) is E13-O8 *(narrowed by A-REFSET-002, REF-002)*. Hormann and Agathos 2001; ISO 32000-1 §8.5.3.3.2. Status: `citable` (REF-002).
- **E13-D3** Which rule (even–odd or non-zero) applies is X1 when the quoted text or a standard (for example a graphics format's fill rule) states it; otherwise it is a counted choice (E13-O1). Status: `citable` (REF-002).

## Optional choices (always counted)
- **E13-O1** Choice of test when the quoted text does not name a fill rule.
- **E13-O2** Ray direction (+x, −x, +y) and the half-open convention (which end point is "above"; `>` versus `>=`).
- **E13-O3** Whether points exactly on an edge or vertex count as inside, outside or are reported separately; any tolerance and its value.
- **E13-O4** Computing the crossing x by division versus a sign comparison without division; the expression's arrangement.
- **E13-O5** Edge iteration form (`j = i++` idiom with a trailing index, modulo index, explicit closing edge); whether the polygon is stored closed (first point repeated).
- **E13-O6** Bounding-box pre-test; early exit.
- **E13-O7** Names (`inside`, `contains`, `crossings`, `wn`, `pnpoly`) and return type (bool, int, enumeration).
- **E13-O8** *(added by A-REFSET-002, REF-002)* The per-edge test that gives a crossing its sign (upward crossing with the point to the left adds one, downward with the point to the right subtracts one, or another equivalent form): the free source opened states only signed counting by crossing direction, so the test's form is counted.

## Citations
- E. Haines, "Point in Polygon Strategies", in P. S. Heckbert (ed.), *Graphics Gems IV*, Academic Press, 1994, pp. 24–46. [verify citation] paid-only (OD-930: not relied on)
- J. O'Rourke, *Computational Geometry in C*, 2nd ed., 1998, §7.4 "Point in Polygon". Section title checked: https://www.science.smith.edu/~jorourke/books/cgc-dtoc.html
- K. Hormann, A. Agathos, "The point in polygon problem for arbitrary polygons", *Computational Geometry* 20(3):131–144, 2001.
- ISO 32000-1:2008 (PDF 1.7), §8.5.3.3 "Filling" (8.5.3.3.2 "Nonzero Winding Number Rule", 8.5.3.3.3 "Even-Odd Rule"; title corrected by A-REFSET-002), for D3. [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) in the Adobe free copy below (A-REFSET-002, 29 Dec 2026; see VERIFY-1)
- *(added by R-REFSET-001, OD-930)* W. R. Franklin, "PNPOLY – Point Inclusion in Polygon Test", public web page, https://wrfranklin.org/Research/Short_Notes/pnpoly.html (crossing-number test), for E13-D1 [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) page as served (A-REFSET-002, 29 Dec 2026; see VERIFY-1)
- *(added by R-REFSET-001, OD-930)* Free public copy of ISO 32000-1:2008 published by Adobe, https://opensource.adobe.com/dc-acrobat-sdk-docs/pdfstandards/PDF32000_2008.pdf , §8.5.3.3 "Filling", 8.5.3.3.2 and 8.5.3.3.3 (non-zero winding by signed ray crossings; even-odd by crossing parity), for the narrowed E13-D2 and E13-D3 [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) (A-REFSET-002, 29 Dec 2026; see VERIFY-1)
