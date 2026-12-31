# Independent Jazz Turn and Shake selection validation

Owner-authorized test-only branch from 8134f367b90c3271ca2e67ab5368c3fd3ae85553.
ENV-I GPT-authored, SPEC-023 v0.4 R-65 C7, R-71, R-81/R-87/R-89 and
SPEC-001 v0.5 R-067. See pinned requirements and test provenance.
Plan: owner-provided PLAN-jazz-turn-shake.md at 280ce7a5ec59f10ebe39662cc4f27e1f3617bb4e.

New synthetic two-instrument two-bar score, 16 events, 18 notes, two
simultaneous voices, chord and single-note cases. Both kinds on one event;
classical turn, trill, valve trill, single tremolo, vibrato expression text
are negative controls. Exact ordering, separate event/chord/note results,
OR, AND, negation, player/bar/voice/current-selection scope, articulation
combination, forward/backward navigation including edges, repeated evaluation
and canonical document preservation verified.

GNU C++20 Linux strict warning build: **485 checks passed**.
No production defect reproduced in these cases. Vibrato has no dedicated
stored articulation in this pin; text expression is a negative control,
not a test of a future dedicated vibrato kind. Engraving, palette, playback,
native persistence, parser and other platform tests remain outside this
test assignment. Review/integration/scan: Claude; production feature: Astra.
