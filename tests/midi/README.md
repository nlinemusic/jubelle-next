# Export calculations

Run `sh tests/midi/run.sh`. The fixtures contain only synthetic events.
The function encode produces an in-memory SMF format 1 subset using one
fixed General MIDI program per player. The caller supplies absolute ticks,
the selected tempo events, title, instruments and mixer values. File overlap
restrikes follow SPEC-013-R-112. The live shared-channel held-note policy
is separate. No music library, host switches or instrument-specific mappings
are embedded.

Unsupported inputs return no value, including shared channels, exact
simultaneous same-key attacks and deltas exceeding four bytes. Full export
still requires score traversal, meters, key signatures, tempo sampling,
ports and sharing, reporting, pitch curves with channel isolation and RPN,
safe file output and external interoperability checks. Only VLQ decoding
is provided for import. PDF, SVG and PNG calculations accept physical
dimensions plus the layout's own page quanta. No actual graphics writers.
