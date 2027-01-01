# Standalone layout calculations

Run `sh tests/geometry/run.sh` from the repository root. Synthetic metrics
only. This prototype is separate from the application and uses provisional
SPEC-033, SPEC-034 and SPEC-035 pins. No font or borrowed score assets.

The caller supplies validated, scaled anchor metrics, visible voice roles,
beam and tuplet boundaries, contour ranges, and admissible break candidates.
Stem and desired beam calculations use the default reference staff scale.
The beam helper returns the requested slant before collision constraints.
Rest extents are nominal staff steps, and margins are in micrometres.
Positions stay in quanta except the explicitly doubled tuplet coordinates.

Horizontal justification covers k=1. The duration function accepts positive
32-bit fractions and returns no value for unsupported width or style inputs.
The page break helper expects a feasible prefix respecting all mandatory breaks.
It does not perform pagination by itself. Font lookup, multi-voice head sharing,
accidental trimming, final beam search, grouped rests, text shaping, final
articulation placement, total-fit breaking and page emission still need their
respective stages. No drawing, model mutation or shared interface changes.
