# WP-M05-FONTS-001 · provisional headless foundation

Only src/fonts and tests/fonts belong to this package. The coordinator
can add their subdirectories after core and inside tests respectively.
No UI, drawing, platform font scan, installed font or real glyph samples.

## Build inputs and rights

The optional offline generator uses only the public SMuFL 1.4 metadata.
Source for each filename in generate.py (SHA-256 and retrieval date there)
is https://github.com/w3c/smufl/tree/753f551ca6f96bf24ba38aa2d8a317e706238c51/metadata .
Set JUBELLE_SMUFL14_DIR to an independently supplied metadata directory
to produce standard14.h. Pass standard14().symbols to Registry. Verify
with tests/fonts/tables.cpp. Range IDs double as machine names. No
descriptions are emitted. No standard data or generated tables committed.
D-10/LR-06 review precedes distribution. [owner] DN-07 real music face,
text faces and shipping permissions remain open.

## Boundaries

- Reference is the score-facing value. FaceKey is a resolved identity.
  File hashing, catalogue matching, persistence and last-resolved records
  stay with their callers. No score model or ABI change.
- read_metadata accepts bounded bytes supplied by a trusted file layer.
  Values must be exactly representable by core::Rational. Unsupported
  values are omitted. [confirm] 16 MiB, 16 levels, 4096 decoded bytes,
  65536 object entries, 524288 total nodes and up to 1024 issue labels.
  Duplicate keys are refused. Family equality is byte exact until shared
  Unicode processing. Version differences are refused pending outline
  consistency validation. [confirm] Permit the two digit-leading tab clef
  names present in 1.4. Code point zero is reserved for missing.
- Registry takes prevalidated cmap data. The caller supplies equivalences,
  fallback and reference faces. Missing returns a marker request, with no
  document edits. resolve_metrics takes outline and default measurements
  from the caller. All incoming geometry uses y-up staff spaces. Convert
  once with Point::page_offset. No shaping, rasterization or file parsing
  of binary fonts. TextMeasurer uses points. Its synthetic test double
  uses deterministic advances, with no platform calls.
- [confirm] Performance qualification on reference machines, platform
  measurement, catalogue diagnostics and actual font acceptance goldens
  remain future work. Synthetic faces are generated directly in memory.

## Standalone Linux checks from the repository root

    g++ -std=c++20 -Isrc/fonts/include -Isrc/core/include src/fonts/*.cpp src/core/rational.cpp src/core/result.cpp tests/fonts/test.cpp -o /tmp/jubelle-fonts
    /tmp/jubelle-fonts
    python3 src/fonts/generate.py "$JUBELLE_SMUFL14_DIR" /tmp/standard14.h
    g++ -std=c++20 -I/tmp -Isrc/fonts/include -Isrc/core/include tests/fonts/tables.cpp -o /tmp/jubelle-tables
    /tmp/jubelle-tables
