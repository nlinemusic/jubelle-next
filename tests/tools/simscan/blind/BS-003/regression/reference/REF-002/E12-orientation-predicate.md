# REF-001 / E12: Orientation (turn) test of three points

## Summary
Whether point c lies to the left of, to the right of, or on the directed line from a to b is given by the sign of the cross product of (b − a) and (c − a), which equals twice the signed area of triangle a, b, c: positive for a counter-clockwise (left) turn, negative for clockwise, zero for collinear.

## Defining operations (X2)
- **E12-D1** Computing (b.x − a.x)(c.y − a.y) − (b.y − a.y)(c.x − a.x), or an algebraically identical determinant, and using its sign. O'Rourke §1.3 (area of a triangle) and §1.5; CLRS §33.1; de Berg et al. §1.1. Status: `citable` (REF-002).
- **E12-D2** Convention: positive means counter-clockwise in a coordinate system whose y axis points up (X3). In a y-down screen system the visual sense reverses; which sense the code calls "left" is then a counted choice unless the quoted text fixes it. Status: `citable` (REF-002).

## Optional choices (always counted)
- **E12-O1** Names (`cross`, `orient`, `ccw`, `turn`, `area2`, `side`).
- **E12-O2** Return form: the raw value, its sign as −1/0/1, an enumeration and its enumerator names, a bool.
- **E12-O3** Tolerance for "collinear" and its value (any epsilon), absolute or relative; exact or adaptive arithmetic.
- **E12-O4** Operand order and grouping of the expression beyond D1 (for example a − c and b − c differences), when results are equal in exact arithmetic.
- **E12-O5** Point type layout and helper boundaries (a vector subtraction helper, a 2D cross helper).

## Citations
- J. O'Rourke, *Computational Geometry in C*, 2nd ed., Cambridge University Press, 1998, §1.3 "Area of Polygon" (triangle area as a determinant) and §1.5 "Segment Intersection" (Left/LeftOn/Collinear predicates). Section titles checked against the author's detailed table of contents: https://www.science.smith.edu/~jorourke/books/cgc-dtoc.html ; propositions [verify citation]
- T. H. Cormen et al., *Introduction to Algorithms*, 3rd ed., MIT Press, 2009, §33.1 (line-segment properties: cross products, turn direction). [verify citation] paid-only (OD-930: not relied on)
- M. de Berg, O. Cheong, M. van Kreveld, M. Overmars, *Computational Geometry: Algorithms and Applications*, 3rd ed., Springer, 2008, §1.1 (the right-turn test in the convex hull algorithm). [verify citation] paid-only (OD-930: not relied on)
- J. R. Shewchuk, "Adaptive Precision Floating-Point Arithmetic and Fast Robust Geometric Predicates", *Discrete & Computational Geometry* 18(3):305–363, 1997.
- *(added by R-REFSET-001, OD-930)* cp-algorithms, "Oriented area of a triangle", https://cp-algorithms.com/geometry/oriented-triangle-area.html (signed area as the cross product of two edge vectors; positive for counter-clockwise; its sign used as the turn test). Checked by R-REFSET-001. [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) page as last updated 8 Jun 2022, for E12-D1 and E12-D2 (A-REFSET-002, 29 Dec 2026; see VERIFY-1)
