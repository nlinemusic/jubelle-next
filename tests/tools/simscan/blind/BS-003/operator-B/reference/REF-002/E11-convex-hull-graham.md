# REF-001 / E11: Convex hull by Graham's scan

## Summary
Choose a point certain to be on the hull (for example the one with least y, then least x). Sort the other points by the angle they make with it around that point, then scan them in that order with a stack, removing the top of the stack while the top two stack points and the next point fail to make a left turn (E12), and pushing the next point. The stack then holds the hull.

## Defining operations (X2)
- **E11-D1** An anchor point that is an extreme point of the set (lowest, with a tie rule). Status: `citable` (REF-002).
- **E11-D2** Sorting the other points by polar angle about the anchor (comparison by the orientation test is the usual equivalent of comparing angles). The scan needs this order (order dependency). Status: `citable` (REF-002).
- **E11-D3** The stack scan: popping while the last two kept points and the new point do not turn in the rotational direction of the angular order, then pushing. Which direction that is (left turns for a counter-clockwise order, right turns for a clockwise order) is E11-O8, and whether a collinear turn pops (strict or non-strict comparison) is E11-O3 *(narrowed by R-REFSET-001 and by A-REFSET-002, REF-002)*. Status: `citable` (REF-002).

## Optional choices (always counted)
- **E11-O1** Anchor rule details (lowest y then lowest x, or lowest x then lowest y, or rightmost lowest as O'Rourke §3.5 shows) and the tie rule.
- **E11-O2** Angle comparison method (orientation test, `atan2`, slope) and the tie rule for equal angles (nearer first, farther first, removing nearer points).
- **E11-O3** Collinear handling, tolerance and its value; treatment of duplicate points.
- **E11-O4** Output orientation, starting point and closing point.
- **E11-O5** Names and helper boundaries (`graham`, `polarLess`, `stack`, `top`, `nextToTop`).
- **E11-O6** Handling of fewer than three points and of all-collinear input; error policy.
- **E11-O7** Data layout (indices versus points; vector used as stack versus `std::stack`).
- **E11-O8** *(added by A-REFSET-002, REF-002)* The rotational direction of the angular order and so of the turn test (counter-clockwise order with left turns, or clockwise order with right turns): the free source opened sorts clockwise and keeps clockwise turns, so the direction is counted.

## Citations
- R. L. Graham, "An efficient algorithm for determining the convex hull of a finite planar set", *Information Processing Letters* 1(4):132–133, 1972.
- T. H. Cormen et al., *Introduction to Algorithms*, 3rd ed., MIT Press, 2009, §33.3 (finding the convex hull: Graham's scan). [verify citation] paid-only (OD-930: not relied on)
- J. O'Rourke, *Computational Geometry in C*, 2nd ed., 1998, §3.5 "Graham's Algorithm" (§3.5.5 implementation). Section titles checked: https://www.science.smith.edu/~jorourke/books/cgc-dtoc.html
- *(added by R-REFSET-001, OD-930)* cp-algorithms, "Convex Hull construction" (Graham's scan and the monotone chain algorithm), open educational site (CC BY-SA), https://cp-algorithms.com/geometry/convex-hull.html [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) page as last updated 19 Sep 2026, Graham's scan Algorithm, for E11-D1, E11-D2 and the narrowed E11-D3 (A-REFSET-002, 29 Dec 2026; see VERIFY-1)
