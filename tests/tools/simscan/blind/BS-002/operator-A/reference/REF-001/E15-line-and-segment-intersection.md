# REF-001 / E15: Line and segment intersection

## Summary
Two segments intersect if and only if each segment's end points lie on opposite sides of (or on) the line through the other, tested with the orientation predicate (E12), with special handling when an end point is collinear: then it intersects only if it lies within the other segment's bounding box. The intersection point of two lines, or of two segments known to meet, is found by writing each as a start point plus a parameter times a direction and solving the 2×2 linear system for the parameters (Cramer's rule): the denominator is the cross product of the two directions; zero means parallel.

## Defining operations (X2)
- **E15-D1 Segment test:** the four orientation tests (each segment's ends against the other's line), the straddle condition (opposite signs on both), and the collinear-endpoint case resolved by an on-segment (bounding-box) test. CLRS §33.1; O'Rourke §1.5 and §7.2.
- **E15-D2 Intersection point:** the parametric form, the denominator as the cross product of the directions, the parameters as cross products of the offset between start points with each direction divided by the denominator, and the point as start plus parameter times direction. For segments, testing both parameters against the unit interval; whether its end points are included is E15-O1 *(narrowed by R-REFSET-001)*. Computing the parameters needs the denominator (order dependency).
- **E15-D3** A zero denominator signals parallel lines; whether parallel-collinear overlap is reported is a counted choice (E15-O2) unless the quoted text says.

## Optional choices (always counted)
- **E15-O1** Inclusive or exclusive end points (touching counts or not) and comparison operators.
- **E15-O2** Treatment of parallel and collinear overlapping segments (no intersection, overlap segment, first point, flag).
- **E15-O3** Tolerances (for parallel test, for parameter bounds) and their values; exact arithmetic.
- **E15-O4** Avoiding division (comparing signed numerators with the denominator) versus computing parameters.
- **E15-O5** Result form: bool, optional point, struct with parameters, enumeration of cases with enumerator names; out parameters.
- **E15-O6** Line representation (two points, point and direction, implicit ax + by = c) and helper boundaries.
- **E15-O7** Names (`intersect`, `segIntersect`, `denom`, `t`, `u`, `s`, `onSegment`).
- **E15-O8** Order of the four orientation tests and early exits (bounding-box rejection first).

## Citations
- T. H. Cormen et al., *Introduction to Algorithms*, 3rd ed., MIT Press, 2009, §33.1 (line-segment properties: determining whether two segments intersect; ON-SEGMENT). [verify citation] paid-only (OD-930: not relied on)
- J. O'Rourke, *Computational Geometry in C*, 2nd ed., 1998, §1.5 "Segment Intersection" and §7.2 "Segment-Segment Intersection". Section titles checked: https://www.science.smith.edu/~jorourke/books/cgc-dtoc.html
- R. Goldman, "Intersection of two lines in three-space", in A. S. Glassner (ed.), *Graphics Gems*, Academic Press, 1990, p. 304. [verify citation] paid-only (OD-930: not relied on)
- *(added by R-REFSET-001, OD-930)* cp-algorithms, "Check if two segments intersect", https://cp-algorithms.com/geometry/check-segments-intersection.html (orientation-sign tests of each segment's ends against the other; collinear case by overlap of projections), for E15-D1. Checked by R-REFSET-001.
- *(added by R-REFSET-001, OD-930)* P. Bourke, "Points, lines, and planes" (intersection point of two line segments in two dimensions; parametric form, zero denominator for parallel lines), public web page, https://paulbourke.net/geometry/pointlineplane/ , for E15-D2 and E15-D3 [verify citation]
