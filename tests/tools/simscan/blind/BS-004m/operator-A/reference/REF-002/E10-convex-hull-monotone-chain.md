# REF-001 / E10: Convex hull by monotone chain (Andrew's method)

## Summary
Sort the points by x, breaking ties by y. Build one chain by scanning the sorted points in order and, for each point, removing the last chain point while the last two chain points and the new point fail to make the required turn (E12); then append the point. Build the other chain the same way scanning in reverse. Joining the two chains, without repeating their shared end points, gives the hull.

## Defining operations (X2)
- **E10-D1** Lexicographic sort of the points by (x, y) before building chains (each chain needs sorted order: order dependency). Andrew 1979; de Berg et al. §1.1. Status: `citable` (REF-002).
- **E10-D2** For each chain: a stack scan that pops while the turn test (E12) of the last two kept points and the new point fails to turn in the chain's direction, then pushes the point. Whether the failing test is strict or not (collinear points kept or dropped) is E10-O2 *(narrowed by R-REFSET-001)*. Status: `citable` (REF-002).
- **E10-D3** Two chains (upper and lower) joined at the extreme points with duplicates of the end points removed. How the chains are produced (a forward and a reverse scan, or one pass feeding both) is E10-O8 *(narrowed by A-REFSET-002, REF-002)*. Status: `citable` (REF-002).

## Optional choices (always counted)
- **E10-O1** Which chain is built first (lower then upper, or upper then lower as de Berg et al. §1.1 shows); building both in one array or two.
- **E10-O2** Whether collinear points on the hull are kept (pop on `<= 0` versus `< 0`), and any tolerance and its value.
- **E10-O3** Output orientation (counter-clockwise or clockwise) and starting point, when the quoted text does not fix them.
- **E10-O4** Handling of fewer than three points, duplicate points (removed before or during the scan), all-collinear input.
- **E10-O5** Names (`hull`, `lower`, `upper`, `pts`, `k`, `monotoneChain`, `convexHull`) and helpers (`cross`, a deduplication helper, a "drop nearly collinear" helper).
- **E10-O6** Sort method and comparator form; sorting a copy or in place; index-based versus pointer-based stack.
- **E10-O7** Return type (vector of points, indices, a polygon type), and whether the closing point is repeated.
- **E10-O8** *(added by A-REFSET-002, REF-002)* Building the two chains by a forward scan and a reverse scan, or by one forward pass that updates both: the free source opened uses one pass, so the choice is counted.

## Citations
- A. M. Andrew, "Another efficient algorithm for convex hulls in two dimensions", *Information Processing Letters* 9(5):216–219, 1979.
- M. de Berg, O. Cheong, M. van Kreveld, M. Overmars, *Computational Geometry: Algorithms and Applications*, 3rd ed., Springer, 2008, §1.1 (an incremental algorithm computing the upper and lower hulls of points sorted by x). [verify citation] paid-only (OD-930: not relied on)
- J. O'Rourke, *Computational Geometry in C*, 2nd ed., 1998, ch. 3 "Convex Hulls in Two Dimensions". Chapter title checked: https://www.science.smith.edu/~jorourke/books/toc.html
- *(added by R-REFSET-001, OD-930)* cp-algorithms, "Convex Hull construction" (Graham's scan and the monotone chain algorithm), open educational site (CC BY-SA), https://cp-algorithms.com/geometry/convex-hull.html [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) page as last updated 19 Sep 2026, Monotone chain Algorithm, for E10-D1, E10-D2 and the narrowed E10-D3 (A-REFSET-002, 29 Dec 2026; see VERIFY-1)
