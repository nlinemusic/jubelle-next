# REF-001 / E17: Flattening Bézier curves into line segments

## Summary
A Bézier curve is defined by control points; a point at parameter t is obtained by repeated linear interpolation between consecutive control points (de Casteljau's algorithm), which also splits the curve at t into two Bézier curves whose control points are the intermediate points. To draw or measure a curve as straight segments ("flattening"), either sample it at a fixed number of parameter values, or subdivide recursively (usually at t = ½) until each piece is flat enough by a test on its control polygon, then emit the chord of each flat piece.

## Defining operations (X2)
- **E17-D1** Evaluation or subdivision by repeated linear interpolation of consecutive control points (de Casteljau). Farin ch. on the de Casteljau algorithm; Sederberg ch. 2.
- **E17-D2 Uniform sampling:** evaluating at evenly spaced parameters from 0 to 1 inclusive and joining consecutive points.
- **E17-D3 Adaptive subdivision:** a flatness test on a piece; if it fails, split (by de Casteljau) and treat both halves, first half first so that output points stay in curve order (order dependency); if it passes, emit the end point of the piece.
- **E17-D4** The flatness tolerance is X1 only when a standard or the quoted text gives it (for example a PDF flatness tolerance given in a file is used as that standard specifies). PDF: ISO 32000-1:2008, cubic Bézier path construction and flatness tolerance.

## Optional choices (always counted)
- **E17-O1** Uniform versus adaptive method, when the quoted text does not name one; number of samples and how it is chosen (fixed constant, from curve length, from tolerance) and its value.
- **E17-O2** Flatness measure: distance of inner control points from the chord, maximum of second differences, Wang's bound, angle test; how distance is computed (squared or not).
- **E17-O3** Tolerance value, units and how it scales; maximum recursion depth and its value.
- **E17-O4** Split parameter (½ or other) and recursive versus iterative (explicit stack) form.
- **E17-O5** Whether the start point is emitted; output container; callback.
- **E17-O6** Evaluation by de Casteljau versus Bernstein polynomial versus forward differencing.
- **E17-O7** Names (`flatten`, `subdivide`, `isFlat`, `tol`, `p0`…`p3`, `ctrl`) and point type layout; helper boundaries (`lerp`, `midpoint`).
- **E17-O8** Handling of degenerate curves (all points equal, cusps).

## Citations
- G. Farin, *Curves and Surfaces for CAGD: A Practical Guide*, 5th ed., Morgan Kaufmann, 2002, chapter "The de Casteljau Algorithm" (ch. 4) and chapter on subdivision. [verify citation] paid-only (OD-930: not relied on)
- T. W. Sederberg, *Computer Aided Geometric Design* (course notes), Brigham Young University, 2012, ch. 2 "Bézier Curves" (de Casteljau, subdivision). https://scholarsarchive.byu.edu/facpub/1/ [verify citation]
- ISO 32000-1:2008, *Document management — Portable document format — Part 1: PDF 1.7*, §8.5.2.2 "Cubic Bézier Curves" and §10.6.2 "Flatness Tolerance". Adobe public copy: https://opensource.adobe.com/dc-acrobat-sdk-docs/pdfstandards/PDF32000_2008.pdf [verify citation]
- G. Wang, "The subdivision method for finding the intersection between two Bézier curves or surfaces", *Zhejiang University Journal* (special issue on computational geometry), 1984 (Wang's bound on subdivision depth). [verify citation] paid-only (OD-930: not relied on)
