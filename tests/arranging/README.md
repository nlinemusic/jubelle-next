# Arrangement previews

Run `sh tests/arranging/run.sh`. This standalone planning layer consumes
validated, normalised model values from a single flow. Each call covers
one segment or a batch of contiguous rows. No changes to score, selection or undo history. The caller
owns interval choice, rhythm segmentation, tied-note handling, markings,
voice limits, passage durations, destination validation and committing an
edit. The helpers reject incompatible tuplet contexts when exploding.
Identical spelled pitches on one destination are collapsed. Enharmonic
pitches remain distinct. Cross-staff ties, full respelling policy and
linked editing commands still require integration.

planRows checks continuity per source. Supply explicit rests for gaps.
The zero-based failure row identifies the first incompatible segment.
Only identical adjacent concert-pitch inputs reuse distribution, with
fresh tuplet and time information. Implosion groups within each row.
Persistent voice assignment across unequal row boundaries is separate.
