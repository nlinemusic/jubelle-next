# REF-001 / E14: Polygon area and centroid (shoelace formula)

## Summary
For a simple polygon with vertices listed in order, the signed area is half the sum, over every edge from a vertex to the next (wrapping from the last to the first), of the cross product x_i·y_{i+1} − x_{i+1}·y_i. The sign is positive for counter-clockwise order. The centroid of the region is the sum over the same edges of (x_i + x_{i+1}) times that cross product for x (and likewise with y for y), divided by six times the signed area.

## Defining operations (X2)
- **E14-D1** One pass over all edges including the closing edge, accumulating x_i·y_{i+1} − x_{i+1}·y_i (or an algebraically identical form, for example (x_{i+1} − x_i)(y_{i+1} + y_i) with the opposite sign); halving the total. O'Rourke §1.3.
- **E14-D2 Centroid:** accumulating (x_i + x_{i+1}) and (y_i + y_{i+1}) each weighted by the same cross product, then dividing by 6A (or 3 × twice-area). The division needs the area (order dependency). Bourke 1988.
- **E14-D3** Signed area positive for counter-clockwise vertices in a y-up system (X3, with E12-D2).

## Optional choices (always counted)
- **E14-O1** Whether the absolute value is taken, and when; reporting orientation from the sign.
- **E14-O2** Translating vertices relative to the first vertex (or the mean) before summing, for accuracy.
- **E14-O3** Degenerate polygons (fewer than three vertices, zero area): returned value, fallback centroid (vertex mean, first vertex), tolerance and its value, error mechanism.
- **E14-O4** Edge iteration form (trailing index, modulo index, closed storage with repeated first vertex).
- **E14-O5** Computing area and centroid in one function or two; return type (struct, pair, out parameters).
- **E14-O6** Names (`area2`, `signedArea`, `shoelace`, `cx`, `cy`, `a`, `factor`).
- **E14-O7** Centroid of the vertices or of the boundary instead of the region, when the quoted text says only "centre".

## Citations
- J. O'Rourke, *Computational Geometry in C*, 2nd ed., 1998, §1.3 "Area of Polygon". Section title checked: https://www.science.smith.edu/~jorourke/books/cgc-dtoc.html ; formula propositions [verify citation]
- P. Bourke, "Calculating the area and centroid of a polygon", July 1988, public web page. https://paulbourke.net/geometry/polygonmesh/ [verify citation]
- B. R. Braden, "The Surveyor's Area Formula", *The College Mathematics Journal* 17(4):326–337, 1986.
