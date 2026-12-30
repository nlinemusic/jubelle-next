# REF-001 / E14: Polygon area and centroid (shoelace formula)

## Summary
For a simple polygon with vertices listed in order, the signed area is half the sum, over every edge from a vertex to the next (wrapping from the last to the first), of the cross product x_i·y_{i+1} − x_{i+1}·y_i. The sign is positive for counter-clockwise order. The centroid of the region is the sum over the same edges of (x_i + x_{i+1}) times that cross product for x (and likewise with y for y), divided by six times the signed area.

## Defining operations (X2)
- *(E14-D1 moved to E14-O9 by R-REFSET-002-check2, REF-002 pass 2: in the free copies opened the area formula is an image or stripped mathematics, so no readable source states it; see VERIFY-2.)*
- *(E14-D2 moved to E14-O8 by A-REFSET-002, REF-002: the free copies opened give the centroid formula only as an image or not at all; see VERIFY-1.)*
- **E14-D3** Signed area positive for counter-clockwise vertices in a y-up system (X3, with E12-D2). Status: `citable` (REF-002).

## Optional choices (always counted)
- **E14-O1** Whether the absolute value is taken, and when; reporting orientation from the sign.
- **E14-O2** Translating vertices relative to the first vertex (or the mean) before summing, for accuracy.
- **E14-O3** Degenerate polygons (fewer than three vertices, zero area): returned value, fallback centroid (vertex mean, first vertex), tolerance and its value, error mechanism.
- **E14-O4** Edge iteration form (trailing index, modulo index, closed storage with repeated first vertex).
- **E14-O5** Computing area and centroid in one function or two; return type (struct, pair, out parameters).
- **E14-O6** Names (`area2`, `signedArea`, `shoelace`, `cx`, `cy`, `a`, `factor`).
- **E14-O7** Centroid of the vertices or of the boundary instead of the region, when the quoted text says only "centre".
- **E14-O8** *(was E14-D2; moved by A-REFSET-002, REF-002)* Centroid: accumulating (x_i + x_{i+1}) and (y_i + y_{i+1}) each weighted by the same cross product, then dividing by 6A (or 3 × twice-area). Counted: no verified free source.
- **E14-O9** *(was E14-D1; moved by R-REFSET-002-check2, REF-002 pass 2)* Area: one pass over all edges including the closing edge, accumulating x_i·y_{i+1} − x_{i+1}·y_i (or an algebraically identical form, for example (x_{i+1} − x_i)(y_{i+1} + y_i) with the opposite sign), then halving the total. Counted: the free copies opened do not show the formula or the closing-edge convention in readable text.

## Citations
- J. O'Rourke, *Computational Geometry in C*, 2nd ed., 1998, §1.3 "Area of Polygon". Section title checked: https://www.science.smith.edu/~jorourke/books/cgc-dtoc.html ; formula propositions [verify citation]
- P. Bourke, "Calculating the area and centroid of a polygon", July 1988, public web page. https://paulbourke.net/geometry/polygonmesh/ [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) for E14-D3 only (positive area for counter-clockwise order; the formulas are images and were not read) (A-REFSET-002, 29 Dec 2026; see VERIFY-1)
- B. R. Braden, "The Surveyor's Area Formula", *The College Mathematics Journal* 17(4):326–337, 1986.
- *(added by A-REFSET-002, REF-002)* Wikipedia, "Shoelace formula", public web page, copy as served 29 Dec 2026 (stored copy of 21 Dec 2026), https://en.wikipedia.org/wiki/Shoelace_formula , triangle form (one signed 2×2 determinant per edge, halved) and orientation (counter-clockwise positive). [verified] for E14-D3 only (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2); [verify-failed-2] for E14-D1: the copy served shows the formula as stripped mathematics, not readable text (pass 1: A-REFSET-002, 29 Dec 2026; see VERIFY-1)
