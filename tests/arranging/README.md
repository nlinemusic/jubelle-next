# Arrangement previews

Run `sh tests/arranging/run.sh`. This standalone planning layer consumes
validated, normalised model values from a single flow. Each call covers
one segment. No changes to score, selection or undo history. The caller
owns interval choice, rhythm segmentation, tied-note handling, markings,
voice limits, passage durations, destination validation and committing an
edit. The helpers reject incompatible tuplet contexts when exploding.
Identical spelled pitches on one destination are collapsed. Enharmonic
pitches remain distinct. Cross-staff ties, full respelling policy and
linked editing commands still require integration.
