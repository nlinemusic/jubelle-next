# SPEC-050: Display list and rendering

| Field | Value |
|---|---|
| ID | SPEC-050 |
| Title | Display list and rendering: the drawing primitives, units and numeric precision, page and block structure, printed and never-printed layers, item identity and hit-testing information, z-order, incremental update and publication, the toolkit-independent renderer interface and its screen back-ends (tiles, caching, anti-aliasing, high DPI, zoom, colour management), determinism classes and the canonical dump, debug serialisation, performance targets and test obligations |
| Status | **Reviewed (agent)** |
| Version | 0.4 |
| Date | 9 Dec 2026 (0.2 and 0.3); 10 Dec 2026 (0.4) |
| Authoring session | `sessions/2026-12-08-A-SPEC-050-display-list-rendering.prompt.md` (fresh specification agent) |
| Reviewers | R14, fresh agent (`reviews/SPEC-050-review-R14.md`): 0 Blocker, 9 Major (applied in 0.2), 22 Minor (open) |
| Depends on | SPEC-001 v0.4, SPEC-002 v0.2, SPEC-010, SPEC-020, SPEC-021, SPEC-023 v0.3, SPEC-141 v0.3, SPEC-900 v0.4, SPEC-901 v0.3, SPEC-906 (all Reviewed (agent)); `architecture/ARCHITECTURE.md` (ARCH) §5.6, §5.7, §6, §9, §12.3, §12.4; `architecture/BENCHMARKS-AND-TESTING.md` (BENCH-T) §3.3. **Written at the same time:** SPEC-031 (music fonts, SMuFL and text): every interface this spec needs from it is marked `[confirm]` and collected in §10.2. **Not yet written:** SPEC-032 (pipeline and the layout quantum), SPEC-051 (PDF, SVG, PNG output), SPEC-052 (printing), SPEC-053 (video), SPEC-083 (condensed presentation), SPEC-091 (score canvas), SPEC-902 (accessibility) |
| Inventory items covered | **Primary:** ENG-041 (independent rendering engine, rendering part), ENG-001 and BUG-002 (symbols drawn at the size and proportions their font defines, on screen and in print: rendering side), APP-008 (score canvas: page and continuous views, zoom, scroll: rendering side; the canvas UI is SPEC-091), APP-040 (high-DPI: the score canvas at 100–200 % scaling), ARR-062 and ENG-055 (never-printed link markers that take no part in layout: the layer mechanism), PLY-045 (grey, never-printed playback passages when invisibles are shown: the layer mechanism), PLY-090 (on-screen glissando timing bar, never printed: the layer mechanism), APP-088 and SPEC-001-R-141 (custom timeline markers never printed: rendering side). **Shared (this spec gives the display-list side, the named spec the rest):** ENG-015, ENG-037, ENG-113 (PDF, PNG and SVG export: SPEC-051), ENG-038 (printing and print preview: SPEC-052), PLY-101 and CND-057 (video and exports show the layout as printed: SPEC-053, SPEC-083), ENG-016, ENG-111 (SMuFL glyphs: SPEC-031), NOT-016 (images in frames: drawing only), APP-038 and APP-136 (light and dark themes: colour tokens of on-screen layers), APP-049 (out-of-range colouring: the on-screen recolour mechanism; whether it prints is `[confirm]`), APP-050 (Proofread findings shown on the score: layer only), ENG-010, ENG-052 (drag preview overlays). **Test and measurement side:** ENG-102, ENG-112 (reference pictures and display-list goldens), APP-033, APP-147, APP-153 (frame times, rendering cost), APP-152 (only affected systems redrawn). |
| Companion documents | SPEC-031, SPEC-051, SPEC-052, SPEC-091 (to be written) |

---

## 0. Summary for the owner (plain language)

When Jubelle Next has worked out where every note, line and word goes on the page, it writes that down as a **display list**: a plain, exact list of "draw this symbol here, this line there, this curve with these points". The display list knows nothing about Windows, macOS, the screen or the printer. The **same list** is then handed to whichever output needs it: the score window, the PDF writer, the SVG and PNG exporters, the printer, the video exporter and the automatic tests.

Why it is built this way:
1. **What you see is what prints.** The screen and the PDF are drawn from the very same list, so they cannot disagree about where something is. Only the "paintbrush" differs.
2. **Your symbols keep their shape.** Music symbols are drawn from the font's own outlines at the font's own proportions, with no "hinting" (the trick that bends letters to fit the pixel grid). That is the guard against the "squished symbols" you saw in the 19 Nov release, and the tests measure it at five zoom levels on both computers.
3. **On-screen helpers never print.** Selection colours, the linked-passage brackets and dots, "please check" marks, grey hidden items, playback lines and similar helpers live on separate **never-printed layers**. The PDF, print, image and video exporters are not even able to receive them. Showing or hiding them never moves any music.
4. **Fast redrawing.** The page is drawn in small square **tiles** that are kept in memory. After an edit, only the tiles the edit touched are drawn again; everything else is reused. Scrolling just slides the ready tiles. Selecting notes does not redraw the music at all: the selection colour is painted on top.
5. **Sharp on any screen.** The canvas draws at your screen's real pixel density, including in-between Windows scaling such as 125 % or 150 %, and on Retina Macs, and Jubelle tells Windows not to stretch its window (stretching is what makes many programs look blurry at 125 % or 150 %). On a Mac set to a "scaled" resolution, macOS itself resamples the whole screen after Jubelle has drawn it; Jubelle cannot prevent that, and the tests check how it looks there too.
6. **Exact tests.** Every page can be written out as a text listing ("glyph noteheadBlack at x, y for note #1234"). The tests compare these listings exactly on both Windows and Mac, and compare pictures within carefully measured tolerances.

What you are asked to decide is collected in §10.1: for example, whether "100 % zoom" should mean the real paper size on your screen, whether the page should stay white in the dark theme, and whether exported PNG pictures should snap staff lines to whole pixels for crispness.

---

## Outline
1. Scope and non-goals
2. Inputs used
3. Design principles (the reasoning)
4. Concepts and definitions
5. Normative requirements
   - 5.1 Units, coordinate system and numeric precision
   - 5.2 The primitive set
   - 5.3 Paint: colour, opacity, strokes, fills, dashes
   - 5.4 Structure: display documents, pages, blocks
   - 5.5 Layers and z-order
   - 5.6 Item identity and hit-testing information
   - 5.7 Production (emission) and its contract with layout
   - 5.8 Incremental update, publication and damage
   - 5.9 The renderer interface (toolkit-independent)
   - 5.10 Screen rendering: tiles, caching, zoom, high DPI, anti-aliasing, glyphs
   - 5.11 View overlays (selection, hover, previews, playhead)
   - 5.12 Colour management, themes and paper
   - 5.13 Export, print and video consumers
   - 5.14 Determinism and comparison
   - 5.15 The canonical dump and debug serialisation
   - 5.16 Frame records and measurement hooks
   - 5.17 Errors and degraded operation
6. Invariants
7. Operations and behaviours (summary, including errors)
8. Performance and quality targets
9. Test obligations
10. Open questions
11. Change log
- Appendix A: Traceability to the architecture and other specifications
- Appendix B: Candidate back-ends

---

## 1. Scope and non-goals

### 1.1 Scope
This specification defines:
- the **display list**: the data structure, owned by the L5 `render` module (ARCH §4.1), that describes what to draw on each page of a laid-out layout (SPEC-001-R-112), independent of any GUI toolkit, operating system or output format;
- its **primitives**, **units**, **coordinate system** and **numeric precision**;
- its **structure** (display documents, pages, blocks), its **layers** (printed and never-printed), **z-order**, and the **identity and hit-testing information** that maps every drawn item back to SPEC-001 element IDs (SPEC-001-R-155) and derived keys (SPEC-001-R-213);
- the **contract with layout**: what the emission step must produce, and what it must never do (§5.7);
- **incremental update**: stable item identity across revisions, damage computation, publication of display lists across threads like snapshots (SPEC-002 §5.2, R-30);
- the **renderer interface**, independent of the UI toolkit (DN-01 is open), and the **screen back-end** requirements: tiling, tile caching, zoom, high DPI and fractional scaling, anti-aliasing, glyph rendering without hinting, colour management, view overlays;
- the rules all **export consumers** (SPEC-051 PDF/SVG/PNG, SPEC-052 printing, SPEC-053 video, SPEC-023-R-112 Copy as image, the SPEC-010 thumbnail) must follow when they read a display list;
- **determinism classes** of display lists and raster outputs (SPEC-002-R-115), the **canonical dump** (SPEC-901 G3) and a **debug serialisation**;
- **performance targets** (the SPEC-050 shares of SPEC-900 §5.7) and **test obligations** (with SPEC-901).

### 1.2 Non-goals (and where they go)

| Topic | Where |
|---|---|
| What each notation element looks like and where it goes (glyph choice, spacing, curve shapes, collision) | SPEC-030 to SPEC-041 (engraving); this spec only receives the result |
| Font loading, SMuFL metadata, glyph tables, text shaping, font fallback, missing-font notices | SPEC-031 (interfaces used here are `[confirm]`) |
| The emission stage's place in the layout pipeline, the layout quantum's final value, layout caching | SPEC-032 (this spec proposes, §5.1, §5.7) |
| PDF structure, font embedding and subsetting, PDF metadata, PDF/A, SVG and PNG file details, export dialogs | SPEC-051 |
| Printer dialogs, imposition (booklets), two-sided printing | SPEC-052 |
| Video encoding and page sequencing | SPEC-053 |
| The score canvas as a UI component: scrolling behaviour, zoom gestures and commands, page arrangement on the desk, rulers, the status bar, input handling, the theme's actual colour values | SPEC-091, SPEC-105, the application specifications |
| Which element a click *means* on a condensed staff (presentation alias resolution) | SPEC-083, SPEC-023-R-26 to R-28; this spec supplies the alias key (§5.6) |
| Accessibility tree of the canvas | SPEC-902; this spec supplies item identity and geometry it can use |
| The selection value and its remapping | SPEC-023 |
| Choosing the 2D library | an owner decision with DN-01 (§10.1 Q-050-01); this spec lists candidates (Appendix B) and states the properties any choice must have |

---

## 2. Inputs used

**Owner's requirements (verbatim inputs):**
- `inputs/user/2026-11-14 Requirements (authoritative).md` (REQ): "Performance, stability, and reliability" (faster scrolling, engraving; "Reduce unnecessary engraving recalculations"; large scores); "Composition Timeline" (custom markers "must never appear in the printed score or exported sheet music"); "Native score-video export" ("Render static score pages"); "Defined Linked Musical Passages".
- `inputs/user/2026-12-01 Jubelle Next - Begin the Independent Development Process.md` (BR): §3 ("Professional PDF and print output", "Score canvas and navigation", "Rendering"), §7 (testable milestones), §8 (benchmarks including rendering).
- `inputs/user/2026-12-01 Owner messages (verbatim).md` (OM) 17:31 and 17:36: "The display for musical symbols font ia messed up, all the symbols on the staff are all squished", in the last released build.

**Screened black-box material:** `inputs/screened/feature-brief.md` (FB): §B and §X (fonts; font compatibility test; reference pictures), §H and §Y (Jubelle theme colours #25252B, #E600A9, #A855F7; light theme readable; no technical text on screen; bracket with link icon never printed), §J and §R (video shows printed-looking white pages; frame times while scrolling and zooming; profiling GPU), §M (performance priorities), §Z (playback passages shown grey when invisibles are shown), §AA (linked-passage markers take no part in layout), §AE (score window: "a charcoal desk behind the page in the dark theme"; magenta dot for hand-changed notes, on screen only). Black-box statements about the current Jubelle are labelled as such where used.

**Repository documents:** `FEATURE_INVENTORY.md` (items in the header); `ROADMAP.md` (M05 scope and exit criteria: display list, Skia back-ends, never-printed layers, hit-testing index, glyph-metric tests "within 1/100 space, at 5 zoom levels, screen and PDF, both OSes", "display-list identity between the screen and PDF paths"; catalogue row 15); `DECISIONS.md` (D-004, D-009, DN-01, DN-07); `DEPENDENCIES.md` (D-07 FreeType, D-08 HarfBuzz, D-21 UI framework, D-22 and D-31 Skia); `LEGAL_RISKS.md` (LR-06, LR-07); `architecture/ARCHITECTURE.md` v0.3 (P4, P6, P7; §4.1 L5 `render`; §5.6 stages S0–S7, ARCH-R-24 to R-27; §5.7 and ARCH-R-28, ARCH-R-61; §6 and ARCH-R-31 to R-33; §7 `LayoutReady`; §8.7; §9; §12.3 ARCH-R-57; §12.4; Q16); `architecture/BENCHMARKS-AND-TESTING.md` §3.2 ("incremental = from scratch … display-list equality"), §3.3 (golden display lists and PNGs), B-RENDER-1, B-RENDER-2.

**Specifications:** SPEC-001 v0.4 (R-005 colour; R-064 attachment visibility and layout scope; R-112 to R-125 layouts, overrides, frames, page templates; R-141 timeline markers; R-155 to R-158 IDs; R-166 selection addressing; R-176 to R-178 change summaries; R-208 equality; R-213 derived keys); SPEC-002 v0.2 (contexts R-01 to R-12; publication R-13 to R-22, R-179; reclamation R-25 to R-30; jobs R-34 to R-43; determinism R-115 to R-128, R-185; memory governor R-133); SPEC-010 (thumbnail part, SPEC-010-R-01, §5.2.6); SPEC-020 (undo and redo repaint budgets through SPEC-900 PB-008); SPEC-021 (commands produce selections and live previews; R-002 purity); SPEC-023 v0.3 (R-09, R-29 `SelectionChanged`; R-107 and R-112 Copy as image; R-26 to R-28 presentation aliases); SPEC-141 v0.3 (R-71 to R-81, R-93, R-99, INV-12, INV-13); SPEC-900 v0.4 (R-33, R-33a, R-34, R-37, R-38, R-50, R-70 to R-72; PB-005 to PB-018, PB-090 to PB-093, PB-102, PB-114 to PB-116, PB-123, PB-159; chain shares §5.7); SPEC-901 v0.3 (R-50, R-54 to R-58, R-68, R-71 to R-74, R-100); SPEC-906 (R-43, R-46: provenance of generated goldens and assets).

**Public standards and literature** (cited by title; no text copied; section numbers that could not be re-checked during this session are marked `[confirm]`, because web access needs the owner's approval and was not used):
- ISO 32000-2:2020, *Document management — Portable document format — Part 2: PDF 2.0*: §8.3 "Coordinate systems" (default user space: origin at the lower left, y upwards, unit 1/72 inch); §8.4 "Graphics state" (line width, line cap, line join, miter limit, dash pattern); §8.5 "Path construction and painting" (move, line, cubic Bézier, close; nonzero and even-odd fill rules); §8.9 "Images"; §9 "Text"; §11 "Transparency" (constant alpha, transparency groups) `[confirm]` section numbers.
- W3C, *Scalable Vector Graphics (SVG) 2* (Candidate Recommendation): "Coordinate Systems, Transformations and Units" (initial user space with y downwards), "Paths", "Painting: Filling, Stroking and Marker Symbols" (`fill-rule`, `stroke-linecap`, `stroke-linejoin`, `stroke-miterlimit`, `stroke-dasharray`, `stroke-dashoffset`) `[confirm]` chapter numbering.
- W3C, *Compositing and Blending Level 1*: the source-over operator, group opacity.
- T. Porter, T. Duff, "Compositing Digital Images", *SIGGRAPH* 1984: premultiplied alpha and the "over" operator.
- IEC 61966-2-1:1999, *Default RGB colour space — sRGB*; ICC.1:2022 (ICC profile format) for tagging output.
- W3C, *PNG (Portable Network Graphics) Specification*, third edition: the `sRGB` chunk.
- W3C/Unicode, *Standard Music Font Layout (SMuFL)* 1.4: one em equals the height of the five-line staff, i.e. four staff spaces; glyph bounding boxes and anchors in staff spaces; glyph names (LR-06).
- A. R. Smith, "A Pixel Is Not a Little Square" (Microsoft Technical Memo 6, 1995): sampling view of rasterisation, used for the reasoning on coverage anti-aliasing.
- M. J. Kilgard, J. Bolz, "GPU-accelerated Path Rendering", *ACM Trans. Graphics* 31(6), 2012: stencil-then-cover; conflation artifacts of coverage-based anti-aliasing.
- C. Loop, J. Blinn, "Resolution Independent Curve Rendering using Programmable Graphics Hardware", *SIGGRAPH* 2005.
- D. Nehab, H. Hoppe, "Random-Access Rendering of General Vector Graphics", *ACM Trans. Graphics* 27(5), 2008; F. Ganacim, R. S. Lima, L. H. de Figueiredo, D. Nehab, "Massively-Parallel Vector Graphics", *ACM Trans. Graphics* 33(6), 2014: GPU vector rendering, used only to characterise candidate back-ends.
- A. Guttman, "R-trees: A Dynamic Index Structure for Spatial Searching", *SIGMOD* 1984; S. T. Leutenegger, M. A. Lopez, J. Edgington, "STR: A Simple and Efficient Algorithm for R-Tree Packing", *ICDE* 1997.
- G. Farin, *Curves and Surfaces for CAGD* (5th ed., 2002): Bézier curves, de Casteljau subdivision, convex-hull property (used for exact bounding boxes and hit tests).
- D. Goldberg, "What Every Computer Scientist Should Know About Floating-Point Arithmetic", *ACM Computing Surveys* 23(1), 1991: precision of float32 at large magnitudes.
- FIPS 180-4, *Secure Hash Standard*: SHA-256 for content hashes in dumps.
- The FreeType project documentation, "Glyph Hinting" and "Anti-aliasing" (public, black-box use): what hinting does to outlines at small sizes, used for the "no hinting" reasoning.
- Platform documentation, public (black-box, for the candidate back-ends and frame timing only): Microsoft DXGI presentation statistics and Direct3D timestamp queries; Apple Core Animation / Metal drawable presented-time callbacks and command-buffer GPU times; Windows per-monitor DPI awareness; macOS backing scale factor `[confirm]` exact API names in SPEC-091.

---

## 3. Design principles (the reasoning)

**DP1. One list, many back-ends (WYSIWYG by construction).** ARCH-R-28 already requires one display list for every output. This spec makes that structural: the display list is a complete, closed description of the drawing, so no back-end needs the model, the layout or the fonts' shaping engine to draw it. Only glyph *outlines* are looked up (from the same bundled font files, SPEC-002-R-128). *Reasoning:* any decision a back-end could make (where a glyph goes, how a curve bends) is a place where screen and print could disagree; removing such decisions removes the disagreement.

**DP2. Integers for geometry, so the list is identical everywhere.** Layout decisions are quantised (ARCH-R-26, SPEC-002-R-119). The display list stores every coordinate as an integer number of quanta. A display list is then plain integer data plus hashes, so its canonical form is bit-identical on Windows and macOS (D1), and its dump is exact. Floating point appears only *inside* back-ends, after the list is fixed.

**DP3. Paint is described, not baked.** Strokes keep their width, caps, joins and dashes instead of being converted to outlines, and glyphs stay glyph references instead of outlines. *Reasoning:* PDF and SVG have native strokes and text; keeping them makes exported files small, searchable (text) and editable in other programs, and keeps hairlines crisp in printers that render strokes at device resolution. Filled shapes are used where the *shape itself* is the notation (slurs and ties of varying thickness, beams, hairpins drawn as filled wedges if a style asks for it).

**DP4. Never-printed things are separated by type, not by a filter that someone might forget.** The display list is split into a *printed part* and an *annotation part*; the export interfaces accept only the printed part (§5.5, §5.13). *Reasoning:* SPEC-141-R-71 and SPEC-001-R-141 require that markers never print. A type boundary makes "an exporter forgot to filter" impossible to write, rather than merely tested for.

**DP5. Layout never reads what annotations draw.** Annotations are emitted after the printed part is final, from it and from the model, so they cannot move music (SPEC-141-R-72; ENG-055).

**DP6. Blocks are the unit of change.** A page is a list of positioned **blocks** (a system, a frame, the page furniture). An ordinary edit changes one system; moving systems between pages only changes block positions. Blocks are immutable and shared by handle between revisions (SPEC-002-R-22, R-30), so a new display list costs O(changed blocks), not O(score). This matches ARCH-R-24's cache scopes (per system for S4–S6, per page for S7).

**DP7. View state is not document drawing.** Selection, hover, drag previews and the playhead depend on the view, change at interaction speed, and must not re-rasterise music (ARCH §5.7). They are drawn as **overlays** per frame, from item identities and geometry already in the display list.

**DP8. The screen may be faster, never different.** The screen back-end may cache, tile, use the GPU and snap some lines to pixels for legibility; but where it places things is fixed by the list, and its output must match the reference raster within calibrated tolerances (SPEC-901-R-72 to R-74).

**DP9. Music glyphs are drawn exactly as the font defines them.** No hinting, no grid fitting, no synthetic emboldening, no subpixel colour anti-aliasing for music glyphs. *Reasoning:* hinting moves outline points to pixel boundaries at each size, which changes proportions from size to size; that is precisely the kind of distortion the owner reported as "squished" (OM 17:31; BUG-002). Whatever its cause in the current Jubelle (unknown here; black-box only), the requirement is that our glyph shapes equal the font's outlines scaled uniformly, and the glyph-metric goldens (SPEC-901-R-58) check it.

---

## 4. Concepts and definitions

| Term | Definition |
|---|---|
| **Display list (DL)** | The complete, immutable drawing description of one layout of one document at one layout revision: a *display document* (below). |
| **Display document** | Per (document, layout, layout revision): page geometry, the ordered list of pages, and per page the list of placed blocks. Published as a whole like a snapshot (§5.8). |
| **Page** | One sheet of the layout (page view), or the single unbounded canvas of the continuous view (§5.4). Has a size in quanta and a page key. |
| **Block** | An immutable group of items in block-local coordinates, with a block key, a bounding box and a content hash. Kinds: `system` (or `segment` of a continuous-view system), `frame`, `furniture` (headers, footers, page numbers), `page-annotation`. |
| **Placement** | A block reference plus a translation on the page (and nothing else: no scaling or rotation of whole blocks). |
| **Item** | One drawing primitive inside a block: glyph run, path, rectangle, image, or a group begin/end (§5.2). |
| **Primitive** | The kind of an item (§5.2). |
| **Quantum (q)** | The unit of all display-list geometry: 1/1024 of the layout's **reference staff space** (§5.1; ARCH Q16 `[confirm]` SPEC-032). |
| **Reference staff space** | The staff space of the layout's default staff size (SPEC-001-R-112 page setup "staff size"), as an exact rational number of millimetres. Staves with a size factor (SPEC-001-R-120) and cue sizes are drawn with scaled glyphs, in the same quanta. |
| **Layer** | A closed classification of items into printed and never-printed categories (§5.5). |
| **Printed part** | The items on printed layers; the only part export back-ends receive. |
| **Annotation part** | Document-derived items on never-printed layers (link markers, greyed invisibles, playback passages, layout aids, proofread marks…), shown on screen when the view enables them. |
| **Overlay** | View-derived drawing (selection, hover, preview, playhead, find results), never stored in a display document (§5.11). |
| **Source key** | The identity of what an item draws: an element ID (SPEC-001-R-155) or a derived key (SPEC-001-R-213), plus a *part role* and *ordinal* (§5.6). |
| **Item key** | (block key, source key, part role, ordinal): stable across revisions while the element and its role exist (§5.6). |
| **Damage** | The set of page regions whose pixels may differ between two display documents (§5.8). |
| **Back-end** | A consumer that turns a display list (or its printed part) into an output: screen raster, reference raster, PDF, SVG, PNG, printer, video frames, recorder (§5.9). |
| **Reference raster back-end** | The CPU rasteriser that produces PNG export, the G4 goldens and the reference against which the screen is checked (§5.9, §5.14). |
| **Tile** | A square of device pixels of one page at one raster scale, for one layer group, cached by the screen back-end (§5.10). |
| **Raster scale** | Device pixels per quantum used to render tiles: zoom × device pixel ratio × logical pixels per quantum (§5.10.1). |
| **Device pixel ratio (DPR)** | Physical pixels per logical pixel of the window's current monitor (1.0, 1.25, 1.5, 2.0, …). |
| **Colour token** | A named colour (e.g. `selection`, `link-group-3`, `invisible`) resolved by the screen back-end from the current theme; used only on annotation layers and overlays (§5.12). |
| **Frame record** | The per-frame timing record SPEC-900-R-34 requires (§5.16). |


---

## 5. Normative requirements

Requirement IDs are `SPEC-050-R-nn`. "The layout specifications" means SPEC-030 to SPEC-041 collectively; "E", "W", "IO" are SPEC-002's execution contexts (SPEC-002 §4).

### 5.1 Units, coordinate system and numeric precision
*Covers ENG-001, BUG-002 (exact sizes), ENG-041; ARCH-R-26, ARCH Q16; SPEC-002-R-118, R-119; SPEC-901-R-54.*

**SPEC-050-R-01 Quantum.** All display-list geometry (positions, lengths, control points, stroke widths, dash lengths, rectangles, bounding boxes, glyph em sizes) MUST be expressed as **signed integers in quanta**, where one quantum is **1/1024 of the layout's reference staff space** (§4) `[confirm]` SPEC-032 (ARCH Q16; SPEC-901 C-901-05). Each display document MUST record its reference staff space as an exact rational number of millimetres, from which the exact rational **points per quantum** = (staff space in mm × 72 / 25.4) / 1024 follows.
*Reasoning:* the quantum equals the layout's decision quantum (ARCH-R-26), so emission adds no rounding of its own beyond the one quantisation SPEC-002-R-119 allows. At a typical 1.75 mm staff space a quantum is about 1.7 µm (≈ 0.005 pt), far below anything visible or printable (a 2400 dpi printer dot is about 10.6 µm), and at the glyph-metric test's 200 pixels per staff space it is about 0.2 pixel, five times finer than the 1/100-space tolerance (SPEC-901-R-58). A unit tied to the staff space (rather than to points) keeps the dump readable in the engraver's own unit ("moved 256 q = 0.25 space") and makes a staff-size change a single scale factor.

**SPEC-050-R-02 Range.** Coordinates MUST lie in [−2^30, 2^30] quanta, so that the sum or difference of any two stays within a signed 32-bit integer. *Reasoning:* 2^30 quanta is about one million staff spaces (≈ 1.8 km at 1.75 mm), enough for a continuous-view system of tens of thousands of bars (§5.10.7), while page coordinates are small (an A3 page at 1.75 mm staff space is ≈ 246 000 q tall). Values outside the range are an emission error (§5.17).

**SPEC-050-R-03 Axes and origin.** Page coordinates MUST have their origin at the **top-left corner of the page**, x increasing to the right and **y increasing downwards**. *Reasoning:* this is the convention of SVG's initial user space, of screen raster memory, and of SPEC-901's G3 header; the PDF back-end performs the one flip to PDF's lower-left, y-up default user space (ISO 32000-2 §8.3 `[confirm]`) exactly once, in its own code (§5.13).

**SPEC-050-R-04 Block-local coordinates.** Items MUST be stored in their block's local coordinates; a block's placement on a page is an integer translation in quanta (§5.4). The page coordinate of an item is its local coordinate plus the placement offset, computed in 32-bit integers (R-02 guarantees no overflow).

**SPEC-050-R-05 Transforms.** Where a transform other than translation is needed (rotated text, a glyph run rotated for a sideways marking, an image's orientation), it MUST be an affine transform whose linear part is four signed 32-bit integers in units of 1/65 536 (fixed point with 16 fraction bits) and whose translation is in quanta. Transform values that come from trigonometry MUST be computed by the layout specifications with the engine's own deterministic functions and quantised once (SPEC-002-R-118, R-119); back-ends MUST NOT recompute them. Transforms MUST be invertible (determinant ≠ 0).

**SPEC-050-R-06 Glyph size.** A glyph run's size MUST be stored as its **em size in quanta**. Following SMuFL (one em = the height of a five-line staff = four staff spaces), a music glyph on a staff of the reference size has em size 4 096 q; a staff with size factor f (SPEC-001-R-120) or a cue size uses round(4 096 × f) q, the rounding being the one quantisation allowed for that value. Text runs use the text's point size converted to quanta (rounded once). *(0.3, R16; SPEC-031 review R15, X-031-11.)* The em size MUST be the value `E` that SPEC-031-R-126 computes for the run (`round(4096 × f)` for a music glyph, `round(S × 1024 / D)` for a text or music-symbol run, from exact rationals, with SPEC-031-R-100's rounding), so that the metrics layout uses and the ink drawn come from one scale; the renderer never recomputes it.

**SPEC-050-R-07 Back-end arithmetic.** Back-ends MUST convert quanta to device units in IEEE 754 binary64, as device = (page coordinate × points per quantum − view origin) × device units per point, and MUST subtract the tile's, block's or view's origin **before** any conversion to binary32 (e.g. for a GPU vertex buffer). *Reasoning:* binary32 has a 24-bit significand (Goldberg 1991); a continuous-view coordinate of 40 million quanta converted directly would carry an error of several quanta, and after zoom a visible fraction of a pixel; subtracting the local origin first keeps every binary32 value small. The resulting placement error of any vertex MUST be at most 1/64 device pixel before anti-aliasing. *(0.2, R14 M1)* In the **reference raster** back-end the origin subtracted before any reduced-precision step is the **page** origin, never a tile's or region's origin (R-142a); subtracting tile or view origins first is for the screen and GPU paths, which are not required to be tile-invariant.

**SPEC-050-R-08 No other numbers.** A display document MUST NOT contain floating-point values. Colours (§5.3) are 8-bit integers; opacity is an 8-bit integer; ratios (miter limit, transform coefficients) are fixed point as stated. *Reasoning:* this makes the canonical form (§5.15) independent of any formatting of floating-point numbers and makes D1 (§5.14) a property of integer data.

### 5.2 The primitive set
*Covers ENG-041, ENG-016 (drawing side), NOT-016 (images), ARCH §5.7.*

**SPEC-050-R-10 Closed set.** The display list MUST use exactly the following item kinds, and no others: **glyph run** (G), **path** (P), **rectangle** (R), **image** (I), **group begin** (C) and **group end** (E). A new kind needs a change to this specification and to every back-end. *Reasoning:* each kind maps one-to-one onto PDF operators (text objects, path construction and painting, the `re` operator, image XObjects, `q`/`Q` with clipping and transparency groups; ISO 32000-2 §8–§11 `[confirm]`) and onto SVG elements (`text`, `path`, `rect`, `image`, `g` with `clip-path`, `transform` and `opacity`), so no back-end has to approximate anything; and everything engraving needs can be expressed with them.

**SPEC-050-R-11 Glyph run (G).** A glyph run MUST hold:
1. a **font reference** (SPEC-031's **face key**, *0.3, R16*): the font file's SHA-256, the face index within the file, and the named variation instance if any (SPEC-031 `[confirm]`) *(0.3, R16; SPEC-031-R-129 item 3, X-031-11: whether this field carries explicit variation-axis values, or display lists are limited to named instances, is not decided by either review and stays `[confirm]` C-050-14)*; never a font *name*, so that two fonts with one name cannot be confused (SPEC-002-R-128);
2. the em size in quanta (R-06);
3. an ordered array of **positioned glyphs**: glyph index (as in the font file) and pen position (x, y) in block-local quanta, each position already final (shaping, kerning, SMuFL anchors and optical adjustments are applied before emission by SPEC-031 and the layout specifications `[confirm]`);
4. an optional transform (R-05), applied about the run's first glyph origin;
5. a fill colour (§5.3); glyphs are filled with the nonzero rule, as font outlines require; a glyph run has no stroke;
6. a **run kind**: `music` (SMuFL glyphs) or `text`;
7. for `text` runs: the source text (UTF-8, exactly as stored, SPEC-901-R-50) and a **cluster map** from glyph indices to byte ranges of that text, and an optional language tag, so that PDF and SVG output stay searchable and copyable and accessibility can read the text (SPEC-051, SPEC-902 `[confirm]`);
8. for `music` runs: nothing more; the SMuFL name of each glyph is derived from the font's tables when needed (dumps, diagnostics), never stored per glyph `[confirm]` SPEC-031.
A glyph run MUST NOT exceed 4 096 glyphs; longer text is split into several runs.

**SPEC-050-R-11a Music glyphs keep their proportions** *(0.2, R14 M5)*. For a glyph run of kind `music`, the linear part of its effective transform (its own transform combined with every enclosing group transform, R-15) MUST be a **similarity**: a uniform scale times a rotation, optionally with a reflection (in the 16.16 values of R-05: |a| = |d| and |b| = |c|, with the signs of a rotation or a reflection, each equality within one unit of rounding). Non-uniform scaling and shear of music glyphs MUST NOT occur, except for glyphs on a closed **stretchable-glyph list** owned by SPEC-031 (R-76). *(0.4, R24; replaces "(proposed: the SMuFL brace glyphs only, stretched vertically to a system's height) `[confirm]` SPEC-031 (R-76), SPEC-030".)* Under SPEC-030-R-22 the list is empty: braces are drawn from the font's alternates (`braceSmall`, `braceLarge`, `braceLarger`) scaled uniformly, as SMuFL recommends; `brace` is on the list only in SPEC-030-R-22's fallback for a font without suitable alternates, and that use is reported as a layout warning. The validator (§6) checks this on every emitted block; a violation is an invalid item (R-170). *Reasoning:* a non-uniformly scaled music glyph is exactly a "squished" symbol (BUG-002); it would come from layout, not from the renderer, so rendering tests that draw glyphs alone cannot see it. The display list is the one place every drawn glyph passes through, so the rule is enforced here, in agreement with SPEC-031-R-76.

**SPEC-050-R-12 Path (P).** A path MUST hold an ordered list of subpaths, each a **move-to** followed by any number of **line-to** and **cubic Bézier curve-to** segments and an optional **close**, all in quanta; plus a paint (§5.3): fill, stroke, or fill then stroke. Quadratic curves, elliptical arcs and other segment types MUST NOT appear: the layout specifications convert them to cubic segments before quantisation (a quadratic is exactly a cubic by degree elevation, Farin ch. 5; arcs are approximated by cubics with the error bounded by the layout specification). *Reasoning:* PDF paths have only lines and cubics; restricting the list to that set means PDF, SVG and raster draw the same curve, not three approximations of an arc. A path MUST NOT contain a **zero-length subpath** (a move-to followed only by segments that return to the same point with zero extent): PDF and SVG treat caps on such subpaths in ways that renderers implement differently; dots are drawn as glyphs or as closed, filled shapes. A path MUST have at most 65 535 segments.

**SPEC-050-R-13 Rectangle (R).** An axis-aligned rectangle (x, y, width > 0, height > 0, in quanta) with a **fill only**, plus an optional **screen hint** (§5.10.5). Staff lines, ledger lines, stems, bar lines, brackets' straight parts and similar straight strokes of constant width SHOULD be emitted as rectangles. *Reasoning:* a filled rectangle has one unambiguous rasterisation in every back-end (no cap or join rules), it is the fastest primitive on every rasteriser, and it is the only primitive to which pixel snapping can be applied safely on screen (§5.10.5).

**SPEC-050-R-14 Image (I).** An image MUST hold: the SHA-256 of the image asset's encoded bytes as stored in the document (SPEC-001-R-124 image frame items `[confirm]` asset storage in SPEC-010), the destination rectangle in quanta, an optional transform (R-05), an opacity (§5.3), and a sampling mode (`smooth` or `nearest`). The bytes are fetched by hash from the snapshot's asset store; the display list does not copy them. Accepted encodings for drawing: PNG and JPEG `[confirm]` (NOT-016 "images"; vector images such as SVG or PDF logos in title frames are `[owner]` Q-050-07). Decoding MUST happen off E (W), and decoded pixels are an evictable cache registered with the memory governor (SPEC-002-R-133).

**SPEC-050-R-15 Groups (C … E).** A group begin MUST carry any combination of: a **clip** (a rectangle, or a path with the nonzero rule, in the coordinates in force at the group begin); a **transform** (R-05); an **opacity** below 255. Every group begin MUST be matched by a group end in the same block; nesting depth MUST NOT exceed 16. A group with opacity below 255 is composited as one **isolated transparency group** (the group's items are drawn together, then the result is blended once with the group's opacity), as PDF transparency groups and SVG group `opacity` define (ISO 32000-2 §11 `[confirm]`; W3C Compositing and Blending Level 1). *Reasoning:* overlapping items drawn with individual alpha would show darker overlaps (e.g. a semi-transparent label over its own outline); group opacity is the only model that both PDF and SVG define identically.

**SPEC-050-R-16 Not supported.** The display list MUST NOT use gradients, patterns, blend modes other than source-over, soft masks, filters, shadows, text-on-path or stroked glyphs. If a later feature needs one, it is added by changing this specification (R-10). *Reasoning:* notation needs none of these; each one has known differences between PDF viewers, browsers and rasterisers, which would break DP1 and DP8.

### 5.3 Paint: colour, opacity, strokes, fills, dashes
*Covers SPEC-001-R-005, APP-038 (tokens), ENG-041.*

**SPEC-050-R-20 Colour.** A colour MUST be either a **literal** — four 8-bit integers R, G, B, A in the sRGB colour space (IEC 61966-2-1), alpha not premultiplied, exactly as SPEC-001-R-005 stores element colours — or, on annotation layers and overlays only, a **colour token** (§5.12). Items on printed layers MUST use literal colours only. The one exception is the reserved paint `paper` for erasure masks (R-46a, *0.2, R14 M9*). The default colour of printed notation is opaque black (0, 0, 0, 255) unless the element carries a colour (SPEC-001-R-005) or the layout specifications define another (e.g. a style colour for a frame background).

**SPEC-050-R-21 Opacity and compositing.** An item's effective alpha is its colour's alpha times the opacities of its enclosing groups (§5.2 R-15). All compositing MUST be the Porter–Duff **source-over** operator on premultiplied values (Porter and Duff 1984). The colour space in which blending happens is fixed in §5.10.4 (R-105).

**SPEC-050-R-22 Fill rules.** A filled path MUST name its fill rule: **nonzero** or **even-odd** (ISO 32000-2 §8.5.3.3 `[confirm]`; SVG `fill-rule`). Layout specifications SHOULD emit closed outlines that do not self-intersect, with nonzero, unless a hole is intended (e.g. a hollow notehead drawn as a path), in which case even-odd or opposite winding is used deliberately.

**SPEC-050-R-23 Strokes.** A stroked path MUST carry: a width in quanta (> 0); a **line cap**: butt, round or square; a **line join**: miter, round or bevel; a **miter limit** (fixed point, 16 fraction bits, ≥ 1), always stated explicitly (the PDF and SVG defaults differ: 10 and 4); and optionally a **dash pattern** (R-24). Stroke geometry MUST be as ISO 32000-2 §8.4.3 `[confirm]` and SVG 2's stroking rules define them, which agree for this subset. Every back-end MUST stroke natively (PDF stroke operators, SVG `stroke-*` properties, the rasteriser's stroker); the display list does not contain pre-expanded stroke outlines. When a path is both filled and stroked, the fill is painted first, then the stroke (PDF `B`; SVG's default `paint-order`).

**SPEC-050-R-24 Dashes.** A dash pattern MUST be an array of 2, 4, 6 or 8 positive lengths in quanta (dash, gap, dash, gap, …) and a phase in quanta (0 ≤ phase < the pattern's total). The pattern MUST restart at the beginning of each subpath. `[confirm]` that ISO 32000-2 and SVG 2 both restart at each subpath; if they differ, the layout specifications MUST emit each dashed subpath as its own path item so that the question cannot arise. Dashed lines in notation (e.g. dashed slurs, dashed barlines, "cresc." continuation lines, ottava lines) SHOULD instead be emitted as explicit dash segments by the layout specification when the dashes must start and end in a musically defined way (Gould, *Behind Bars*, on dashed lines `[confirm]` page), which also makes them identical in all outputs.

**SPEC-050-R-25 Ink overlap at joins.** Where printed shapes are meant to join seamlessly (a stem meeting a beam or a notehead; a flag on a stem; segments of a broken bracket), the layout specifications SHOULD make them **overlap by at least 1/32 staff space (32 q)** rather than abut exactly `[confirm]` SPEC-03x. *Reasoning:* coverage-based anti-aliasing blends two shapes that share an edge independently, leaving a faint seam ("conflation artifacts", Kilgard and Bolz 2012); an overlap removes the seam in every rasteriser at no cost in print.

### 5.4 Structure: display documents, pages, blocks
*Covers APP-008 (page and continuous views), APP-152 (only affected parts redrawn), ARCH §5.7, ARCH-R-24.*

**SPEC-050-R-30 Display document.** One display document MUST exist per (document, layout, layout revision) that has been laid out. It MUST record: the document's internal identifier (never shown, SPEC-001-R-158), the layout ID (SPEC-001-R-112), the **layout revision** and the **model revision** (snapshot) it derives from, the style hash and the font-set hash used (ARCH-R-24), the reference staff space (R-01), the **view kind** (`page` or `continuous`), and the ordered list of pages. Each page MUST record its own **page revision** (the layout revision at which its content was produced) and whether it is **complete** for the display document's revision or still **pending** (§5.8 R-67).

**SPEC-050-R-31 Page.** A page MUST record: its index in the layout (0-based), its size in quanta, its displayed page number and side (odd or even) as page layout decided, and an ordered list of **placements** (block, integer offset). In the continuous view there is one page whose height is that of the system and whose width is the whole flow (§5.10.7).

**SPEC-050-R-32 Blocks and their kinds.** A block MUST be one of:
- `system`: one system of the page view, emitted from its S4–S6 results and placed by S7 (ARCH §5.6);
- `segment`: a piece of the continuous view's one long system, covering a run of whole bars of at most 16 bars or 2 048 staff spaces wide, whichever is shorter `[confirm]` SPEC-032, so that an edit in a long continuous view re-emits one segment, not the flow;
- `frame`: one frame of SPEC-001-R-124 (title, text, image frames);
- `furniture`: the headers, footers and page number of one page (SPEC-001-R-125);
- `page-annotation`: never-printed items that belong to the page rather than to a system (page margin guides, page-turn indicators; §5.5).
A block MUST hold two item lists: its **printed items** and its **annotation items** (either may be empty), its **block key** (R-33), a conservative **bounding box** of each list, and a **content hash** of each list (R-35). A block is immutable once published.

**SPEC-050-R-32a Content-defined segments** *(0.2, R14 M8)*. In the continuous view, segment boundaries MUST be a function of the snapshot only and MUST be stable under local edits. They are **content-defined** from bar IDs, as in content-defined chunking (Muthitacharoen, Chen and Mazières, "A Low-bandwidth Network File System", *SOSP* 2001; the rolling-checksum boundaries of rsync, A. Tridgell, PhD thesis, 1999): walking the flow's bars in order, a bar starts a new segment if (a) at least 4 bars have passed since the last boundary and a fixed, specified 64-bit hash of its ID (SPEC-001-R-155) is 0 modulo k (proposed k = 8), or (b) adding it would exceed R-32's maximum (16 bars or 2 048 staff spaces); the first bar of a flow always starts a segment `[confirm]` k, minimum and hash at M06 (SPEC-032). *Reasoning:* greedy cuts from the start of the flow would shift every later boundary after one inserted bar, re-emitting and damaging the whole continuous view; boundaries anchored to edit history would break R-69. Content-defined boundaries depend only on the bars themselves, so an insertion changes the segment that contains it and, rarely, its neighbour, and a from-scratch emission gives the same segments.

**SPEC-050-R-33 Block keys.** Block keys MUST be stable across revisions whenever the block's identity persists, and unique within a page:
- `system` and `segment`: (flow ID, ID of the first bar of the system or segment, SPEC-001-R-155);
- `frame`: the frame's ID;
- `furniture`: (page template ID, page index);
- `page-annotation`: (page index, annotation kind).
*Reasoning:* a system that still starts at the same bar after an edit elsewhere is "the same system"; if its content is unchanged too, it is reused without redrawing, even if it moved to another page (DP6).

**SPEC-050-R-34 Placement order.** The order of placements on a page is the paint order of blocks. It MUST be deterministic and defined by the page layout specification (SPEC-035) `[confirm]`; until then: `furniture`, then `frame` blocks, then `system` blocks in reading order, then `page-annotation` blocks. Within a block, items are in paint order (§5.5 R-45).

**SPEC-050-R-35 Content hash.** Each item list's content hash MUST be computed over the list's canonical bytes (every field of every item in order, integers little-endian), with a fixed, specified 128-bit non-cryptographic hash `[confirm]` algorithm choice at implementation (e.g. a published, dependency-free algorithm under a permissive licence, registered in `DEPENDENCIES.md` if third-party). Equal hashes MUST be confirmed by comparing the bytes before an unchanged block is assumed (R-64). *Reasoning:* the hash is a fast inequality test; the byte comparison removes any risk that a collision makes the screen keep stale drawing. The canonical dump uses SHA-256 instead (§5.15), because it must be stable across implementations.

**SPEC-050-R-36 Bounding boxes.** Every item and every item list MUST carry a **conservative bounding box** in quanta: it MUST contain all ink of the item, including stroke width, miter extensions (bounded by the miter limit × half the width), round caps and dash ends; for glyphs it MUST be derived from the glyph's outline bounds in the font (SPEC-031 `[confirm]`), transformed and rounded outward; for curves it MUST be computed from the curve's exact extrema (the roots of the derivative, Farin) rounded outward, or from the control polygon (always conservative by the convex-hull property) if the exact computation is not used. A bounding box MAY be larger than the ink by at most 1/8 staff space (128 q) per side. *Reasoning:* damage (§5.8), tile culling and hit-index pruning are correct only if boxes never under-cover ink; tightness keeps damage small.

### 5.5 Layers and z-order
*Covers ARR-062, ENG-055, PLY-045, PLY-090, APP-088, APP-049, APP-050, SPEC-141-R-71, R-72, INV-12, INV-13; SPEC-001-R-141; ARCH-R-28.*

**SPEC-050-R-40 Layer list.** Every item MUST carry exactly one layer from this closed list:

| Group | Layer | Content | Printed |
|---|---|---|---|
| **P** printed | `music` | everything engraved for the score: staves, notes, rests, markings, lines, text attached to music, chord symbols, lyrics, condensing labels that print (a2, 1., 2.) | yes |
| | `frame` | frame contents: titles, text frames, images (SPEC-001-R-124) | yes |
| | `furniture` | headers, footers, page numbers (SPEC-001-R-125) | yes |
| **A** annotation (document-derived, never printed) | `invisibles` | items that exist but are not printed in this layout (SPEC-001-R-064 visibility off, SPEC-001-R-121 per-layout hidden, hidden tempo marks SPEC-001-R-097, layout-only hidden items), drawn when "Show invisible items" is on | no |
| | `playback` | playback passages (PLY-045, "Playback: stacc. 25%"), the glissando timing bar (PLY-090), recorded-tempo points if shown on the score (PLY-059 `[confirm]` SPEC-091) | no |
| | `links` | linked-passage brackets, icons, labels, "your own" dots, "please check" marks (SPEC-141 §15) | no |
| | `layout-aids` | frame outlines, margin guides, break, lock and spacer symbols, "keep my position" lock symbols, page-turn break symbols, condensing-change indicators that do not print | no |
| | `proofread` | marks at Proofread findings (APP-050) `[confirm]` SPEC-091 | no |
| | `range-check` | out-of-range recolouring (APP-049, §5.11 R-91) `[confirm]` whether the current Jubelle prints it (black-box check) | no |
| | `markers` | custom timeline markers where shown on the score (APP-088; SPEC-001-R-141) `[confirm]` SPEC-091 | no |
| | `diagnostics` | developer-only drawings (block bounds, collision outlines, envelopes); never shown in a release build unless the hidden developer overlay is on (ARCH §8.5) | no |

Overlays (selection, hover, previews, cursor, playhead, find results, the link "Show" tint) are not layers of the display list: they are drawn per view (§5.11).

**SPEC-050-R-41 Printed and annotation parts are separated by type.** The implementation MUST make the printed part of a display document available as a distinct read-only view type (the **printed view**) that has no way to reach annotation items or overlays, and every export, print, video, Copy-as-image and thumbnail interface (§5.13) MUST accept only that type. *Reasoning:* DP4: "never printed" (SPEC-141-R-71; SPEC-001-R-141; REQ Timeline) then holds by construction for every present and future exporter; the tests (§9) still check it.

**SPEC-050-R-42 Annotations never affect layout or printed drawing.** Annotation items MUST be emitted **after** the block's printed items are final, by a step that reads the finished printed items, the layout results and the snapshot, and has **no write access** to layout results, layout caches or printed items. Creating, changing, removing, showing or hiding any annotation MUST NOT change any printed item (SPEC-141-R-72; ENG-055) and MUST NOT start a layout job (SPEC-141-R-93). Model changes that affect only annotation data (e.g. a link created, a proofread finding dismissed, a timeline marker renamed) MUST produce damage on the annotation group only (§5.8 R-66).

**SPEC-050-R-42a Annotation emission without layout** *(0.2, R14 M6)*. Annotation lists MUST be produced by an **annotation emission** step that is separate from layout and from printed emission: a job on W (Interactive for visible pages, Background otherwise, SPEC-002-R-36), keyed by (block key, the content hash of the block's published printed list, and the revisions of the annotation data in the block's scope: links and their marks, proofread findings, timeline markers, playback passages, visibility of hidden items, range settings) `[confirm]` SPEC-032 for the scope bookkeeping. It reads the published printed list, the layout results and the snapshot, and produces a new block that **shares the printed list by handle** (with its part of the hit index) and carries the new annotation list. A model change whose change summary (SPEC-001-R-176) dirties only annotation data MUST be handled by annotation emission alone, never by a layout job (SPEC-141-R-72, R-93) and without widening any layout cache key. The printed list's hash and bytes are unchanged, so the reuse test (R-64) and damage (R-66) give no P-group damage. *Reasoning:* both lists live in one immutable block (R-32); without this step an annotation-only change would either never reach the screen or need a layout run, which SPEC-141 forbids.

**SPEC-050-R-43 Layer visibility is a view setting.** Which annotation layers are drawn is a per-view setting (e.g. "Show invisible items", "Show linked passages" SPEC-141-R-80, "Show playback passages"), applied at render time as a **layer mask**. Changing the mask MUST NOT re-emit, re-layout or re-rasterise printed tiles; it MAY re-composite or re-rasterise annotation tiles (§5.10.6).

**SPEC-050-R-44 Group order.** On screen, the groups MUST be painted in this order: paper (by the compositor, §5.12), **P** (printed part), **A** (annotation layers, in the order of the table in R-40), then overlays (§5.11). Annotations and overlays are therefore always on top of the music. *Reasoning:* markers and selection must be visible over notes; drawing them on top also means they never need the printed tiles to be redrawn.

**SPEC-050-R-45 Z-order inside a block.** Within each item list, items MUST be in **paint order**: later items are painted over earlier ones. The layout specifications MUST assign each printed item a **z-band** from the closed table of SPEC-030-R-19 *(0.4, R24; replaces 0.3's proposed band list)*: erasure masks lie **above** the staff lines, lines and curves they hide and directly below the text they protect, and a mask never hides the ink of bands 2 to 4 (barlines, brackets and braces; noteheads, stems, beams, rests, clefs, signatures; accidentals, dots, articulations), and emission MUST sort by (z-band, then emission order), stably. Paint order is a D1 output (SPEC-901-R-54).

**SPEC-050-R-46 Erasure masks.** Where engraving asks for a white "knock-out" behind an item (e.g. text over staff lines, a rehearsal mark box, a figured-bass or lyric collision rule), it MUST be emitted as an explicit opaque item in the paper colour (white, or the layout's page colour) on the `music` layer below the item, not as a special blend mode (R-16). Such items carry the source key of the item they belong to and are not hit-testable (§5.6).

**SPEC-050-R-46a The `paper` paint** *(0.2, R14 M9)*. Erasure masks (R-46) MUST NOT use a literal colour: they MUST use the reserved paint **`paper`**, the only non-literal paint allowed on printed layers (an exception to R-20). Each back-end resolves `paper` to the paper of its output: white for PDF, printing, video and white-background PNG; the screen's page colour (R-121) on screen. For transparent-background outputs (PNG export, Copy as image, SPEC-023-R-112; SVG without a background), the consumer either resolves `paper` to white and says so in its options, or the layout specification emits the knock-out as a **clip-out** group around the items beneath (R-15's path clip, the hole drawn with opposite winding) instead of a mask `[confirm]` SPEC-030, SPEC-051. The canonical dump writes `@paper`. *Reasoning:* a mask in a literal page colour would print a screen-only colour (contrary to R-121) and show as white boxes on transparent or coloured backgrounds.

### 5.6 Item identity and hit-testing information
*Covers SPEC-001-R-155, R-213; SPEC-023-R-26 to R-28, R-112; SPEC-141-R-75; ARCH §5.7 (hit testing); SPEC-901-R-56.*

**SPEC-050-R-50 Source key.** Every item MUST carry a **source key**: either
- an **element key**: the ID (SPEC-001-R-155) of the stored object it draws; or
- a **derived key** (SPEC-001-R-213): (ID of the stored object it derives from, role, ordinal), for items with no stored object of their own (bar numbers, multi-bar rests and their counts, courtesy clefs and keys, staff lines of a staff in a system, automatic instrument labels); or
- `none`, for items that draw nothing a user can address (erasure masks may instead carry their owner's key, R-46).
Items on annotation layers carry the key of the object they annotate (e.g. a link passage's ID; a note's ID for a "please check" mark).

**SPEC-050-R-51 Part role and ordinal.** Every item MUST also carry a **part role** (from a closed list owned by the layout specifications: e.g. notehead, stem, flag, accidental, dot, ledger line, beam, tie segment, slur segment, hairpin segment, text, number, line, bracket, marker label…) `[confirm]` SPEC-030, and an **ordinal** distinguishing several items of the same role for the same source (e.g. the second system segment of a slur; the third dot). The **item key** is (block key, source key, part role, ordinal) and MUST be unique within a display document (SPEC-050-INV-10). *Reasoning:* the same key is what SPEC-901-R-56's diff tool matches on; what overlays use to repaint a selected element's parts (§5.11); and what makes "the stem of note #1234 moved 0.25 space" reportable.

**SPEC-050-R-52 Alias key.** Items that draw a **presentation alias** (a condensed note standing for one or two players' notes, a tablature fret standing for a source note, a cue note standing for its source; SPEC-023 §4) MUST also carry an **alias key** naming the presentation object, so that hit testing can return it and SPEC-083's mapping can resolve it to real elements (SPEC-023-R-26 to R-28) `[confirm]` SPEC-083.

**SPEC-050-R-53 Hit attributes.** Every item MUST carry a **hittable** flag and a **hit priority** (0–255, higher wins). The defaults are set by the layout specifications per part role, from a table owned by SPEC-091 `[confirm]` (proposed: noteheads and rests highest; then accidentals, articulations, text; then stems, beams, lines, curves; staff lines lowest; erasure masks and page furniture not hittable unless the furniture is being edited). Items with source key `none` MUST NOT be hittable.

**SPEC-050-R-54 Hit geometry.** Hit testing MUST use the item's **exact geometry**, not only its bounding box: the glyph outline's filled area (nonzero) for glyphs; the fill area and/or the stroke area (width, caps, joins, dashes as drawn) for paths; the rectangle; the image rectangle. A query carries a **slop** radius (proposed default 3 logical pixels, converted to quanta at the view's zoom `[confirm]` SPEC-091); a point hits an item when its distance to the item's ink is at most the slop.

**SPEC-050-R-55 Queries.** The hit-testing service MUST answer, for one page of a display document:
1. **point**: the ordered list of hittable items within slop of a point;
2. **rectangle**: the items whose ink intersects a rectangle, or (by option) lies wholly inside it (for rubber-band selection);
3. **source lookup**: for a source key or alias key, every item (page, block, item index) drawn for it, with its bounding box (for overlays, "scroll to element", the timeline's navigation REQ "scroll to bring that location into view", and accessibility);
4. **page lookup**: for a source key, the pages it appears on.
Point results MUST be ordered by: visible annotation layers before printed layers (so that a link bracket can be clicked, SPEC-141-R-75); then hit priority (descending); then paint order (topmost first); then distance to ink (ascending); then item key (a fixed tie-break, D1). Hidden annotation layers (R-43) MUST NOT produce hits. The service returns items; deciding what the user meant (an element, a range, an alias resolution) is SPEC-091's and SPEC-023's.

**SPEC-050-R-56 Hit index.** The service MUST use a spatial index per **block** (built once per immutable block and shared across revisions with it) and a small per-page index over placements. The per-block index SHOULD be an R-tree packed with the Sort-Tile-Recursive method (Leutenegger, Lopez and Edgington 1997; Guttman 1984) over item bounding boxes, with exact geometry tested only for candidates; a uniform grid MAY be used if measurements show it is faster on the reference documents. The source lookup MUST use a per-block map from source keys to item indices, merged per page on demand. Indexes are built on W: Interactive priority for the visible pages, Background otherwise (SPEC-002-R-36), and are evictable caches (SPEC-002-R-133).
*Reasoning:* blocks are immutable, so an index built for a block never needs updating; after an edit only the re-emitted block's index is rebuilt, which keeps hit testing correct immediately after the edit at almost no cost.

### 5.7 Production (emission) and its contract with layout
*Covers ENG-041, APP-152; ARCH-R-24, ARCH-R-26, ARCH-R-27; SPEC-002-R-35, R-116 to R-119, R-123.*

**SPEC-050-R-60 Emission is a pipeline step after layout.** Display-list blocks MUST be produced by an **emission step** that runs after the layout stages have finished the block's content (S4–S6 for systems and segments; S7 for page furniture and frames; ARCH §5.6). Its place in the pipeline, its caching and its scheduling are SPEC-032's; this specification fixes its output (§5.1 to §5.6) and the rules below. *(0.4, R24; replaces 0.3's proposal "emission per system … with the same cache key as ARCH-R-24", superseded by SPEC-032-R-10.)* Emission runs per **block** as SPEC-032-R-10's E row states: its trace records the finished S4–S6 (or S7) result parts it read with their changed-at stamps (SPEC-032-R-14), so a block whose inputs are unchanged is reused. Emission work per edit is counted in this specification's chain-1 and chain-2 shares (T-01, T-02 of §8), not in SPEC-032's PT-032-01 (SPEC-032 §8; C-032-19).

**SPEC-050-R-61 Emission is pure and local.** Emission of a block MUST be a deterministic function of: the block's finished layout results, the snapshot (for annotation data), the style and font set, and the layout's settings; and of nothing else (no view state, no zoom, no device, no theme, no selection, no clock, no thread). It MUST run on W (SPEC-002-R-02), MUST follow SPEC-002-R-35 (immutable inputs, no shared mutable state), and MUST quantise every value at most once (SPEC-002-R-119). It MUST compute bounding boxes (R-36), content hashes (R-35) and the per-block hit index lazily or eagerly (R-56) without changing any output.

**SPEC-050-R-62 Glyphs come shaped.** Emission MUST NOT shape text or choose glyphs itself: it receives positioned glyphs from SPEC-031's shaping service and the layout specifications' glyph decisions `[confirm]` SPEC-031, so that the same text produces the same glyphs in layout (for measuring) and in the display list (for drawing). *Reasoning:* measuring with one shaping and drawing with another is a classic source of text that does not fit the space measured for it.

### 5.8 Incremental update, publication and damage
*Covers APP-152, APP-031, APP-151; ARCH-R-24, ARCH-R-25, ARCH-R-33, ARCH §7; SPEC-002-R-13 to R-24, R-30, R-40 to R-42; SPEC-900 chains 1–4; BENCH-T §3.2 "incremental = from scratch".*

**SPEC-050-R-63 Assembly shares unchanged blocks.** After layout publishes results for a new layout revision (ARCH §7 `LayoutReady`), the new display document MUST be **assembled** from the previous one by replacing only the placements and blocks that changed: unchanged blocks MUST be shared by handle (SPEC-002-R-22, R-30), never copied. Assembly cost MUST be proportional to the number of changed blocks plus the number of pages whose placement lists changed, not to the size of the score.

**SPEC-050-R-64 Reuse test.** A re-emitted block whose block key, both content hashes and bytes equal those of the previous revision's block MUST be replaced by the previous block (so it keeps its hit index and causes no damage). A cache hit at the layout level (R-60) avoids re-emission altogether.

**SPEC-050-R-65 Publication like a snapshot.** Each (document, layout) MUST have a **display publication cell** with the properties of SPEC-002-R-13 to R-17 and R-179: written only by E, as an O(1) wait-free swap, read lock-free by any non-RT context, with retired display documents reclaimed off E (SPEC-002-R-26, R-30). Assembly runs on W; its result is posted to E (SPEC-002-R-04, R-05), which publishes it and notifies the views. At most one display document per (document, layout) SHOULD be published per `frameTick` (SPEC-002-R-24); a newer one supersedes a queued older one (SPEC-002-R-40).

**SPEC-050-R-66 Damage.** Publication MUST be accompanied by the **damage** between the previous and the new display document, per page and per layer group (P and A separately):
1. a page that is new, removed or resized is damaged entirely;
2. for each placement: same block and same offset → no damage; same block, different offset → the old and the new box of the block; a block added or removed → its box;
3. for a block re-emitted with the same key but different content: the union, over items matched by item key (R-51), of the old and new bounding boxes of every item that was added, removed or changed (any field), plus every item whose paint order changed relative to an overlapping item; if this union covers more than half the block's box, the block's box MAY be used instead;
4. every damaged rectangle MUST be enlarged by the anti-aliasing margin of §5.10.4 (R-104) before tiles are invalidated;
5. a page's damage MAY be coalesced into at most 32 rectangles (merging greedily by least added area), but MUST NOT be reduced: the result must cover every pixel that can differ.
Damage is a D1 function of the two display documents (§5.14). *Reasoning:* the change summary of SPEC-001-R-176 to R-178 already over-approximates at the model level; damage is the same principle at the pixel level, and it is what lets the screen redraw only the few tiles under an edited note.

**SPEC-050-R-67 Visible first; pending pages.** When layout delivers visible pages first (ARCH-R-25), a display document MAY be published in which some pages are **pending**: they still hold the previous revision's blocks, each page marked with its own page revision (R-30). A pending page MUST be internally consistent (all its blocks from one page revision), MUST be replaced as soon as its new content is ready, and MUST NOT be passed to any export, print, video, Copy-as-image or thumbnail consumer: those consumers MUST wait for (or request, at Bulk priority) a display document with no pending pages for the revision they were asked to export (SPEC-002-R-42). The screen MAY show a pending page as it is; whether it shows a subtle "updating" cue is SPEC-091's `[confirm]`.

**SPEC-050-R-67a Pending pages, keys and lookups** *(0.2, R14 M7)*. While a display document has pending pages, a block (same key) may appear both on a complete page (new revision) and on a pending page (old revision). Therefore: (1) item-key uniqueness (INV-10) is required among the **complete** pages of a display document, and within each page; (2) a source lookup (R-55 item 3) MUST return items from complete pages, and from a pending page only for keys that occur on no complete page, each such result flagged "pending"; (3) every hit-test and lookup result MUST carry the page revision it came from, and the caller (SPEC-091, SPEC-023) MUST validate element IDs against the snapshot it acts on (SPEC-023's remapping) before using them, because a pending page may show elements the current snapshot no longer contains.

**SPEC-050-R-68 One revision per page on screen.** A presented frame MUST NOT show, within one page, content from two different page revisions: the screen back-end MUST present the tiles of a page's new revision that intersect the visible area **together**, once all of them are ready, keeping the old tiles until then (§5.10.6 R-108). *Reasoning:* half of a note old and half new, or a slur drawn against bars that have moved, is worse than one frame of delay.

**SPEC-050-R-69 Incremental equals from scratch.** For every snapshot, the display document obtained incrementally (through any sequence of edits, undos, redos and cancelled jobs), once it has **no pending pages** (and, before that, each of its complete pages) *(0.2, R14 M7)*, MUST be equal, in canonical form (§5.15), to the one obtained by laying out and emitting that snapshot from scratch (BENCH-T §3.2; SPEC-002-R-123, R-125).

**SPEC-050-R-70 Undo, redo and previews.** Undo and redo produce new revisions like any edit (SPEC-020); no special path is allowed. A **live drag preview** (ARCH §5.10 "drag editing with live preview against a scratch transaction"; ENG-010, ENG-052) MUST NOT be published as a revision: the preview's re-emitted blocks are handed to the view as a **block substitution** overlay (the view draws them in place of the committed blocks with the same keys, §5.11 R-93), and are discarded when the drag ends or is cancelled; the committed edit then follows the ordinary path.

### 5.9 The renderer interface (toolkit-independent)
*Covers ARCH-R-28, ARCH-R-57, ARCH-R-61, P6, P7; DN-01 (kept open); M05 exit criterion "display-list identity between the screen and PDF paths".*

**SPEC-050-R-80 No toolkit types.** The `render` module and every back-end interface MUST be free of UI-toolkit types and headers (ARCH-R-57; D-004). Platform graphics APIs (Direct3D, Direct2D, Metal, Core Graphics) MAY be used only inside back-end implementations that live in the `platform` layer or in clearly separated `render-<backend>` modules (ARCH P6).

**SPEC-050-R-81 One traversal.** The interpretation of a display list (paint order, placement offsets, group begin/end semantics, transform and clip stacking, group opacity, layer masks) MUST be implemented **once**, as a shared traversal that every back-end uses, delivering a stream of fully resolved drawing calls (item, accumulated transform, clip, opacity). *Reasoning:* six back-ends that each interpret groups and offsets would sooner or later disagree; one traversal makes "the screen path and the PDF path receive the same list" a testable statement (R-83).

**SPEC-050-R-82 Back-end kinds.** The renderer MUST provide these back-end interfaces:
1. **Raster** (CPU): renders a rectangle of a page (printed view, or printed plus a layer mask) at a given raster scale into an 8-bit RGBA premultiplied sRGB buffer. Its **reference** implementation is the one used for PNG export, the G4 goldens, video frames, Copy as image and the thumbnail (§5.13, §5.14).
2. **Screen**: renders and caches tiles (§5.10), composites them with overlays, and presents frames to a **surface host** (R-84). It MAY rasterise on the CPU (using the raster back-end) or on the GPU.
3. **Vector**: receives the printed view page by page, for SPEC-051 (PDF, SVG) and SPEC-052 (printing).
4. **Recorder**: records the resolved call stream (R-81) as text; used by the tests.
5. **Hit testing** (§5.6), which uses the same geometry definitions but draws nothing.

**SPEC-050-R-83 Same input to every path.** For any display document, the resolved call stream for the printed view MUST be identical whether the traversal feeds the screen back-end, the raster back-end or a vector back-end, given the same page and layer mask; the recorder back-end MUST make this checkable (§9, T-050-08) (ROADMAP M05 exit criterion).

**SPEC-050-R-84 Surface host.** The application layer (toolkit-specific, `app-ui-<toolkit>`) MUST supply a **surface host** that the screen back-end uses, with at least: the current device pixel ratio and its change notification; the viewport size in device pixels; the `frameTick` of SPEC-002-R-04; and one of two presentation modes:
- **mode G (GPU surface)**: a native surface the renderer draws into directly (on Windows a swap chain bound to a child window; on macOS a Metal-backed layer) `[confirm]` SPEC-091 and DN-01;
- **mode C (CPU frame)**: the renderer hands a finished RGBA frame (or the changed rectangles of it) to the host, which copies it to the window with the toolkit's own image drawing.
Both modes MUST be implemented. Mode C is the fallback when no suitable GPU is available or the GPU fails (§5.17), and the mode used by the headless test harness. *Reasoning:* DN-01 is open; every candidate toolkit can show a bitmap (mode C), and most can host a native child surface (mode G), so the renderer works with any choice and can be adopted before the toolkit is chosen.

**SPEC-050-R-85 Threads.** Tile rasterisation, overlay tile building and hit-index building MUST run on W (SPEC-002-R-36 classes: Interactive for the visible area, Preparation for prefetch, Background otherwise). Frame composition and presentation run where the surface host requires (normally E, within SPEC-091's ≤ 3 ms share, SPEC-900 §5.7). If a platform GPU API requires a dedicated presentation thread, that thread is a new execution context to be added to SPEC-002 (R-01) `[confirm]` SPEC-002, SPEC-091. GPU command encoding for tiles MAY run on W if the API allows multithreaded encoding. No rendering work may run on RT.

**SPEC-050-R-86 Back-end choice.** The 2D library used for rasterisation, the GPU path and the vector outputs is **not chosen** by this specification. ARCH §12.4 recommends Skia (D-31, BSD-3-Clause), which covers CPU raster, GPU raster and PDF and SVG output; Appendix B lists the alternatives and the properties a choice must have. Whatever is chosen MUST be registered in `DEPENDENCIES.md` with its pinned version, and any library not already in the register needs the owner's decision `[owner]` Q-050-01.

### 5.10 Screen rendering: zoom, high DPI, glyphs, anti-aliasing, tiles
*Covers APP-008, APP-040, ENG-001, BUG-002, APP-031, APP-153; ARCH §5.7 (tiles), §9.1; SPEC-900 PB-011, PB-012, PB-016, PB-017, PB-115; SPEC-002-R-36, R-133.*

#### 5.10.1 Zoom and raster scale
**SPEC-050-R-100 Raster scale.** The screen back-end MUST render each tile at the exact **raster scale** s = zoom × DPR × L × p, in device pixels per quantum, where p is the display document's points per quantum (R-01) and L is the number of **logical pixels per point at 100 % zoom**. This specification proposes L = 96/72 (100 % zoom shows 96 logical pixels per inch of paper, the convention of Windows and of CSS) on both platforms `[owner]` Q-050-02 (alternative: 100 % = the paper's true physical size, using the monitor's reported size, with a calibration setting). The renderer MUST support zoom factors from 10 % to 1 600 % at least; the zoom steps, fit-to-width and fit-page commands are SPEC-091's.

#### 5.10.2 High DPI and fractional scaling
**SPEC-050-R-101 Device pixels, always.** Tiles MUST be rendered in **device pixels** at the window's current DPR, including fractional DPRs (Windows 125 %, 150 %, 175 %), and MUST NOT be rendered at a logical resolution and then resampled (which blurs every edge). When the view is at rest, every tile MUST be drawn at an integer device-pixel position, which the canvas achieves by rounding the page's on-screen origin to whole device pixels (a screen-only offset of at most half a device pixel; the display list is unchanged). When the window moves to a monitor with another DPR, the screen back-end MUST re-render the visible tiles at the new scale, showing the old tiles scaled until the new ones are ready (R-111). *Reasoning:* APP-040 asks for 100–200 % scaling; a staff line drawn at a fractional scale and resampled loses its sharpness; rendering at the device resolution keeps the rasteriser's own anti-aliasing as the only smoothing. *(0.2, R14 M3: v0.1 listed "macOS scaled modes" as fractional DPRs; see R-101b.)*

**SPEC-050-R-101a No stretching by the toolkit or the OS** *(0.2, R14 M3)*. The surface host (R-84) MUST present the canvas at **1:1 device pixels**: neither the toolkit nor the operating system may rescale the canvas's frames, and the host MUST report the canvas's exact device-pixel origin and size. On Windows, the application MUST declare **Per-Monitor (V2) DPI awareness** and re-render on the DPI-change notification: Microsoft documents that Windows stretches the bitmap of DPI-unaware applications ("This results in the application appearing blurry") and bitmap-scales system-DPI-aware applications moved to a monitor with another scale factor, while Per-Monitor V2 gives "the application never being bitmap scaled by Windows" (Microsoft Learn, *High DPI Desktop Application Development on Windows*, sections "DPI Unaware", "System DPI Awareness", "Per-Monitor and Per-Monitor (V2) DPI Awareness"). Where the toolkit is set up is SPEC-091's and `app-ui-<toolkit>`'s (ARCH-R-57) `[confirm]` SPEC-091, DN-01.

**SPEC-050-R-101b macOS scale factors** *(0.2, R14 M3)*. On macOS the DPR is the window's backing scale factor, which Apple documents as "always a whole number", "either 1.0 or 2.0, depending on the resolution of the underlying device" (Apple, *High Resolution Guidelines for OS X*, "High Resolution Explained"). In the "scaled" display settings the system renders at 2× and resamples the whole framebuffer to the panel's native pixels after the canvas has drawn `[confirm]` (not stated on the page consulted). In those settings "device pixel" means backing pixel, screen hints (R-106) snap to backing pixels, and the final resampling is outside Jubelle's control; T-050-14 and T-050-25 still run there, against the backing-pixel rendering.

#### 5.10.3 Glyph rendering
**SPEC-050-R-102 Music glyphs exactly as designed.** Music glyphs (run kind `music`) MUST be rendered from the font's outlines (supplied by SPEC-031 from the bundled font files, `[confirm]` SPEC-031), scaled uniformly by the em size and transformed by the run's transform, with:
1. **no hinting** of any kind (no bytecode, no automatic hinter, no grid fitting of outline points);
2. **no synthetic emboldening, stem darkening or gamma tricks** applied to glyphs only *(0.3, R16; R14 §3 item 4)* by the renderer on its own; a synthetic style that SPEC-031-R-71 allows for a text style reaches the renderer already applied to the outline or as a glyph-run property drawn identically by every back-end `[confirm]` C-050-15;
3. **greyscale** anti-aliasing only: **no subpixel (LCD, "ClearType"-style) colour anti-aliasing**;
4. **unrounded positions**: the pen position is not rounded to whole pixels (subject only to R-103's bounded quantisation on screen).
Text runs (run kind `text`) in the printed layers MUST follow the same rules, so that score text looks the same on screen as in the PDF. Interface text drawn on annotation layers and overlays (e.g. link labels, SPEC-141-R-73) MAY follow the platform's conventions for interface text `[confirm]` SPEC-031, SPEC-091.
*Reasoning:* DP9. Hinting moves outline points to the pixel grid differently at each size, so a notehead's width-to-height ratio changes with the zoom; subpixel colour anti-aliasing assumes a fixed horizontal stripe layout and an opaque background, and breaks when tiles are scaled during zoom gestures or composited with transparency. The glyph-metric goldens (SPEC-901-R-58: each edge within 1/100 staff space, aspect ratio within 2 %, at five zoom levels, through the screen and PDF paths) verify the size and proportions at large sizes; because they render at ≥ 200 pixels per staff space, where hinting and similar distortions are negligible, the **small-size** fidelity test of R-102a is what fails if a "squished" rendering (BUG-002) recurs at the sizes actually seen on screen, and R-11a catches a squish produced by layout *(0.2, R14 M4)*.

**SPEC-050-R-102a Small-size glyph fidelity** *(0.2, R14 M4)*. The screen path (mode C and, on gate machines, mode G) MUST render music glyphs at the raster scales the user sees as faithfully as the reference raster back-end. For every glyph of SPEC-031's tier-1 set, rendered alone at the raster scales of 50 %, 75 %, 100 %, 150 % and 200 % zoom × DPR 1, 1.25, 1.5 and 2 (at 1.75 mm staff space, about 3 to 40 device pixels per staff space), at four sub-pixel phases, compared with the reference raster back-end's rendering of the same outline at the same scale and phase: total ink (sum of coverage) within **3 %**; coverage-weighted centroid within **1/8 device pixel**; ratio of the coverage-weighted second moments (horizontal over vertical spread) within **3 %**; per-pixel differences within SPEC-901-R-72's fringe rule. All thresholds `[confirm]` by calibration (SPEC-901-R-74), with a glyph scaled to 95 % width (which changes the second-moment ratio by about 10 %) and a hinted rendering as injected defects. *Reasoning:* these measures stay meaningful at a few pixels per staff space, where edge positions do not; comparing with our own unhinted reference isolates exactly what a hinting or "font smoothing" path would change.

**SPEC-050-R-103 Glyph cache (screen only).** The screen back-end MAY cache rasterised glyph coverage masks keyed by (font reference, glyph index, em size in device pixels quantised to 1/64 pixel, transform's linear part, subpixel offset quantised to at most 1/4 pixel in x and in y). The quantisation MUST NOT move any glyph by more than 1/8 device pixel from its exact position. Glyphs whose rendered em size exceeds 256 device pixels MUST be drawn as outlines, not cached masks. The reference raster back-end (§5.14) MUST NOT use quantised positions or masks: it renders every outline at its exact position.

#### 5.10.4 Anti-aliasing and blending
**SPEC-050-R-104 Anti-aliasing.** The reference raster back-end MUST compute, for every pixel, the **fraction of the pixel's square covered** by the shape (exact area coverage for a box filter, or a sampling with at least 256 samples per pixel), with at least 8 bits of coverage precision, for both fill rules (Smith 1995 discusses why a box filter is a choice and not a law; it is chosen here because it is what PDF viewers and the candidate libraries use, so exports and screen agree). The screen back-end MAY use another method (analytic coverage, multisampling with at least 16 samples, GPU path rendering such as stencil-then-cover, Kilgard and Bolz 2012, or curve-in-shader rendering, Loop and Blinn 2005) provided its output stays within the tolerances of R-113. The **anti-aliasing margin** used to enlarge damage (R-66) is **2 device pixels** (1 for the filter, 1 for screen hints, R-106).

**SPEC-050-R-105 Blending space.** Blending (source-over, R-21) MUST be performed on **sRGB-encoded** 8-bit values (premultiplied), not on linear-light values, in the reference raster back-end and on screen. *Reasoning:* this is how common PDF viewers and web browsers composite PDF and SVG content (SVG's default `color-interpolation` is sRGB), so a PNG export and the screen look like the PDF the owner will open in a viewer. Linear-light blending makes thin black lines on white look lighter and thinner than in those viewers. This choice is `[confirm]` by the owner's visual check at M05 (symbol sheets), because it affects how heavy staff lines and stems look at small zooms.

#### 5.10.5 Screen hints
**SPEC-050-R-106 Hints for legibility at small sizes.** A rectangle item MAY carry hint flags set by the layout specifications: `snap-x` (snap its left and right edges), `snap-y` (snap its top and bottom edges), and `floor` (minimum thickness). The **screen** back-end MUST apply them as follows, and only them:
1. `snap-x` / `snap-y`: each named edge is rounded to the nearest device-pixel boundary, keeping at least one device pixel of thickness; no edge moves more than half a device pixel;
2. `floor`: if the rectangle is thinner than one device pixel in its thin direction, it is drawn one device pixel thick with its alpha multiplied by its true thickness in device pixels, so the amount of ink is preserved (a faint but even line instead of an uneven blur).
Defaults, set by SPEC-030-R-20 *(0.4, R24; replaces the proposal "bar lines and stems `snap-x` and `floor`", `[confirm]` SPEC-030)*: staff lines and ledger lines `snap-y` and `floor`; barlines and the straight parts of brackets `snap-x` and `floor`; stems `floor` only (a stem snapped in x while its notehead is not could move away from the notehead). Hints MUST NOT be applied by vector back-ends, MUST NOT be applied by the reference raster back-end when it produces goldens, and are applied to PNG export only if the owner wants it `[owner]` Q-050-03. Hints MUST NOT affect hit testing (R-54 uses exact geometry). *Reasoning:* at 50–100 % zoom a staff line is about one device pixel thick; drawn exactly, it straddles two pixel rows and looks grey and uneven from line to line. Snapping only edges of straight rectangles changes no shape and moves nothing by more than half a pixel, which is why it is allowed on screen (DP8) and nowhere else.

**SPEC-050-R-106a Consistent thickness** *(0.2, R14 M2)*. When the screen back-end applies `snap-x` or `snap-y`, it MUST compute the rectangle's device thickness from its true thickness alone (rounded half to even to whole device pixels, at least 1; below 1 device pixel the `floor` rule of R-106 item 2 applies) and round only its **position** (its top or left edge to the nearest device-pixel boundary). Rectangles of equal true thickness MUST therefore render equally thick everywhere on a page at one raster scale. This refines R-106 item 1 (which rounded each edge independently and could draw equal staff lines 1 or 2 pixels thick).

**SPEC-050-R-106b Snap groups** *(0.2, R14 M2)*. The layout specifications MAY give the lines of one staff (and its ledger lines) a common **snap-group** number. The screen back-end MUST then compute **one** vertical offset for the group (the offset that snaps the group's first line) and apply it to every member, and SHOULD apply the same offset to the music glyphs drawn on that staff (which glyphs: the items of SPEC-030-R-20's **staff-anchored** snap class, which carry the staff's snap-group number; *0.4, R24*, answering this requirement's former `[confirm]` SPEC-030), so that noteheads stay centred on their lines; the remaining misalignment comes only from rounding the line spacing and MUST NOT exceed half a device pixel. The misalignment is measured by T-050-17 and judged by the owner on the M05 symbol sheets (T-050-24). Hints MAY be disabled above a raster-scale threshold if measurement at M05 shows no benefit (e.g. at DPR ≥ 2) `[confirm]`. Hints and snap groups never affect the display list, hit testing or any export.

#### 5.10.6 Tiles and the tile cache
**SPEC-050-R-107 Tiles.** The screen back-end MUST render pages in square **tiles** of 256 × 256 device pixels `[confirm]` after measurement at M05 (allowed range 128–512), aligned to the page's device-pixel origin (R-101), for two layer groups:
- **P tiles**: the printed part, painted on the paper colour (opaque tiles, §5.12);
- **A tiles**: the annotation layers enabled by the view's layer mask, on a transparent background, created only for tiles where enabled annotation items exist.
Overlays are drawn per frame (§5.11). The compositor draws, per frame: the desk, page shadows (SPEC-091), P tiles, A tiles, overlays.

**SPEC-050-R-108 Stale tiles and atomic replacement.** On publication of a new display document, tiles intersecting the damage (R-66, enlarged by R-104's margin) MUST be marked **stale**, not discarded. A stale tile MUST remain on screen until its replacement is ready, and the replacements of all stale tiles of a page that intersect the visible area MUST be presented in the same frame (R-68). Replacement of visible stale tiles MUST be scheduled at Interactive priority (SPEC-002-R-36). Stale tiles outside the visible area MAY be re-rendered later or discarded.

**SPEC-050-R-109 Cache key and eviction.** A tile MUST be identified by (document, layout, page index, layer group, raster scale, tile column and row, hint flags), and for A tiles also (layer mask, theme). Each tile records the display-document version it was rendered from. The tile cache MUST be registered with the memory governor (SPEC-002-R-133) and accounted as "tiles" (SPEC-900 PB-115: ≤ 256 MB, least recently used first; halved under the Low Resource profile, SPEC-900-R-70); tiles currently visible MUST NOT be evicted. Tiles of a raster scale not in use for more than 30 s SHOULD be evicted first `[confirm]`.

**SPEC-050-R-110 Prefetch.** While the view scrolls, the screen back-end MUST predict the next viewport from the scroll velocity and render, at Preparation priority, the tiles within one viewport ahead in the direction of motion; and at Background priority the remaining tiles of the visible pages. On "go to bar" (SPEC-900 PB-017) the target viewport's tiles are rendered at Interactive priority before the view jumps, unless that takes longer than the budget, in which case the view jumps and shows paper colour where tiles are missing, never a checkerboard or a previous page's content.

**SPEC-050-R-111 Zoom gestures.** During a continuous zoom (pinch, Ctrl+wheel, animated zoom steps), the screen back-end MUST draw the nearest cached tiles scaled to the current zoom (bilinear), so every frame meets SPEC-900 PB-016, and MUST re-render the visible tiles at the exact raster scale once the zoom has been still for 100 ms `[confirm]`, presenting them per page atomically (R-108). The temporarily scaled tiles are the only resampled pixels the canvas ever shows.

#### 5.10.7 Continuous view and very large documents
**SPEC-050-R-112 Continuous view.** In the continuous view (APP-008), the display document has one page whose width is the flow's whole system and whose blocks are segments (R-32). Tiles, damage and hit testing work unchanged, with R-07's local-origin rule guaranteeing precision. For documents with many pages (SPEC-900 PAGES-1000), only the pages near the viewport have tiles and hit indexes; the display document itself holds all pages (blocks are shared and compact, §8 T-11).

#### 5.10.8 GPU and CPU screen paths
**SPEC-050-R-113 Equivalence with the reference.** Whatever path the screen back-end uses, a screen rendering of a page with hints off MUST match the reference raster back-end's rendering of the same page at the same raster scale within the image tolerances of SPEC-901-R-72 as calibrated by SPEC-901-R-74 (fringe, area, defect and SSIM rules), on every reference and gate machine. *Reasoning:* DP8; this is the "screen matches print" promise made measurable.

**SPEC-050-R-114 Fallback.** If the GPU path fails (device lost, driver reset, a GPU error, or a GPU on a block list `[confirm]` SPEC-091), the screen back-end MUST switch to the CPU path (mode C, R-84) without losing the document, the view state or any edit, re-render the visible tiles within 1 s, log the event (no score content, SPEC-002 §5.10) and show it in Diagnostics. A user setting MUST allow forcing the CPU path `[confirm]` SPEC-091.

### 5.11 View overlays (selection, hover, previews, playhead)
*Covers ARCH §5.7 ("selection and hover overlays are drawn separately"); SPEC-023-R-09, R-29; SPEC-141-R-75, R-78; APP-049; ENG-010, ENG-052; SPEC-900 PB-011, PB-012, PB-014.*

**SPEC-050-R-90 Overlays are not in the display document.** Selection highlight, hover highlight, drag and insertion previews, the note-input caret, the playhead, Find results and the link "Show" tint (SPEC-141-R-78) MUST be drawn as **overlays**, built per view from view state (the selection value of SPEC-023, the pointer, the playback position) and from the display document's geometry (source lookup, R-55). Overlays MUST NOT be stored in display documents, MUST NOT reach any export consumer (R-41), MUST NOT affect layout, and changing them MUST NOT invalidate P or A tiles.

**SPEC-050-R-91 Recolour by over-painting.** An overlay that shows elements "in a colour" (the selection colour, the out-of-range colour of APP-049, the hover colour) MUST be drawn by re-painting the element's items (found by source lookup) **on top**, in the overlay's colour token, with the same geometry. *Reasoning:* re-painting the same outline exactly covers the original ink, so no music tile needs to be re-rendered when the selection changes, and the music itself is never rebuilt in another colour. (Out-of-range colouring is document-derived, so it is the `range-check` annotation layer using the same technique, R-40.)

**SPEC-050-R-92 Range highlights.** A range selection (SPEC-001-R-166) MUST be shown as translucent rectangles over the selected staves and bars per system (one rectangle per system and contiguous staff group), computed from the blocks' staff and bar geometry that the layout specifications expose with each system block `[confirm]` SPEC-030 (proposed: per system, the vertical extent of each staff and the horizontal extent of each bar, as metadata of the system block, not as drawn items), plus the recolour of R-91 for the elements the selection filter selects.

**SPEC-050-R-93 Block substitution for previews.** A drag preview (R-70) MUST be drawn by replacing, for this view only, the committed blocks with the preview's blocks of the same keys: the canvas masks the committed P tiles under the union of old and new block boxes and draws the preview blocks directly (vector, per frame) on top of the paper colour in that area. When the drag ends, the substitution is removed in the same frame in which the committed revision's tiles are presented (R-108).

**SPEC-050-R-94 Overlay cost.** Overlays with few items (hover, caret, playhead, a single selection) MUST be drawn directly each frame. Overlays with many items (a range selection over many systems, Find results) SHOULD be rendered into their own **overlay tiles** (a third tile group, built on W at Interactive priority when the selection changes and cached until it changes again). Per-frame overlay drawing MUST fit the targets of §8 (T-07).

**SPEC-050-R-95 Playhead.** The playhead position is read per frame from the playback position (ARCH §7 `PlaybackPosition`) and mapped to page geometry through the system's bar geometry (R-92); drawing it MUST NOT allocate memory per frame and MUST NOT cause any tile re-render.

### 5.12 Colour management, themes and paper
*Covers APP-038, APP-136, APP-020 (contrast, with SPEC-902), SPEC-001-R-005, FB §Y, §AE; IEC 61966-2-1; ICC.1:2022.*

**SPEC-050-R-120 sRGB throughout.** Every literal colour in a display list is sRGB (R-20). Screen and raster back-ends MUST treat their buffers as sRGB. The screen back-end MUST tag its surface as sRGB where the platform supports it, so that the operating system's colour management maps it to the display (on macOS, the layer's colour space; on Windows, the swap chain's colour space, with the platform's automatic colour management where present `[confirm]` SPEC-091). High-dynamic-range and wide-gamut output are not used: the canvas renders standard-range sRGB on every display. Raster exports MUST be tagged as sRGB (PNG `sRGB` chunk; SPEC-051).

**SPEC-050-R-121 Paper.** The page is drawn as **white paper** (sRGB 255, 255, 255) in both the light and the dark theme, on a desk colour taken from the theme (the current Jubelle shows "a charcoal desk behind the page in the dark theme", FB §AE, black-box). A darkened or inverted page for night work is not provided by this version `[owner]` Q-050-04. A layout MAY define a page colour other than white as a style value (e.g. for a cream-paper look on screen only) `[confirm]` SPEC-030; it is never printed (paper is the printer's).

**SPEC-050-R-122 Colour tokens.** Annotation layers and overlays MUST use **colour tokens** for every colour that depends on the theme (selection, hover, invisible items, playback passages, link groups, "your own" dots, "please check" marks, layout aids, proofread marks, range check, playhead). Tokens are resolved by the screen back-end from the current theme's palette (values owned by the theme specification, SPEC-105 or SPEC-091 `[confirm]`); a theme change re-renders A tiles and overlay tiles only. Every token MUST have, against white paper, a contrast ratio of at least 3:1 (WCAG 2.x non-text contrast) `[confirm]` SPEC-902, and no on-screen distinction may rely on colour alone (SPEC-141-R-81; R-73, R-74 of SPEC-141).

**SPEC-050-R-123 Black for print.** Opaque pure black (0, 0, 0, 255) on printed layers MUST be identifiable by vector back-ends so that SPEC-051 can write it as single-ink black (e.g. a grey-scale black in PDF) rather than a mixture of colour inks `[confirm]` SPEC-051. *Reasoning:* music printed by a print shop or office printer should use black ink only; an sRGB black converted to four inks prints as "rich black", with registration fringes on thin lines.

### 5.13 Export, print and video consumers
*Covers ENG-015, ENG-037, ENG-113, ENG-038, PLY-101, CND-057, SPEC-023-R-112, SPEC-010 thumbnail; ARCH-R-28, ARCH-R-61.*

**SPEC-050-R-130 Printed view only, complete only.** Every consumer below MUST receive the **printed view** (R-41) of a display document with **no pending pages** (R-67), for the revision it was asked to render, held by handle for the duration of the job (SPEC-002-R-18, R-19). Consumers MUST NOT receive hints (R-106), overlays or annotation items.

| Consumer | Back-end | Notes |
|---|---|---|
| PDF export | vector | SPEC-051: one PDF page per page; points as unit with the exact factor of R-01; the y-axis flip of R-03; glyph runs as text with embedded subset fonts and the cluster map for text extraction; paths, rectangles, images, groups as in R-10 |
| SVG export | vector | SPEC-051: y down, no flip; glyph runs as text or as outlines `[confirm]` SPEC-051 |
| PNG export | reference raster | SPEC-051: chosen resolution; white or transparent background |
| Printing and print preview | vector (preferred) | SPEC-052; never a screen raster (ARCH-R-61); preview shows the same printed view |
| Video export | reference raster | SPEC-053: printed pages on white paper, filling the frame (PLY-101) |
| Copy as image | reference raster or vector | SPEC-023-R-112: the printed view clipped to the region it names |
| Thumbnail in the project file | reference raster | SPEC-010 `META/thumbnail.png` of the first page |

**SPEC-050-R-131 Regions and ranges.** The printed view MUST support restriction to a page range and to a clip rectangle in page coordinates (for Copy as image), implemented by the shared traversal (R-81), so that a region renders exactly as the same area of the whole page (tile invariance, R-142).

**SPEC-050-R-132 Exports never wait on E.** Export consumers run as Bulk jobs (SPEC-002-R-36) and MUST NOT block E; the PDF and print budgets are SPEC-900's PB-090 to PB-093, PB-102 and PB-123.

### 5.14 Determinism and comparison
*Covers SPEC-002-R-115 to R-128, R-185; SPEC-901-R-42, R-54, R-57, R-58, R-71 to R-74, R-100; ARCH P4, ARCH-R-26; BENCH-T §3.3.*

**SPEC-050-R-140 Determinism classes.** The outputs of this specification MUST meet these classes of SPEC-002-R-115:

| Output | Class | Comparison |
|---|---|---|
| Display document in canonical form (§5.15): items, geometry, keys, layers, paint order, block structure, page geometry | **D1** | exact, one golden for all platforms (SPEC-901-R-42) |
| Hit-test results for a given display document and query; source lookups | **D1** | exact |
| Damage between two given display documents | **D1** | exact |
| The resolved call stream of the shared traversal (R-81) as recorded | **D1** | exact |
| Reference raster output (PNG export, G4 goldens, video frames before encoding, thumbnail, Copy as image raster) | **D2** | exact per platform; across platforms SPEC-901-R-72 as calibrated by R-74 |
| Screen tiles drawn on the CPU path | D2 on one machine; compared with the reference by R-113 | |
| Screen frames drawn on the GPU path | **D3** (driver-dependent); compared with the reference by R-113 | |
| SVG export bytes | proposed **D1** (written by our own code from integer data with locale-independent number formatting, SPEC-002-R-120) `[confirm]` SPEC-051 | exact |
| PDF export bytes | D2 (SPEC-002-R-115), apart from the metadata SPEC-051 allows to vary | |
| Frame timings, cache hit rates | D3 | not compared |

**SPEC-050-R-141 Rules.** Display-list production MUST follow SPEC-002-R-116 to R-128: no dependence on job order, thread count, addresses, hash-table order, clocks, locale, screen resolution or zoom; platform mathematics functions never feed geometry (curve and transform values come quantised from layout, R-05); fonts only from bundled files for D1 (SPEC-002-R-128). Back-ends MUST be built without value-changing floating-point optimisations (SPEC-002-R-118).

**SPEC-050-R-142 Tile invariance of the reference raster.** The reference raster back-end MUST produce **bit-identical pixels** for a page region whether it renders the whole page in one buffer, in tiles of any size, or in parallel on any number of threads. *Reasoning:* G4 goldens, PNG export, video frames and Copy as image may be produced in different pieces; any dependence of pixels on the tiling would make D2 fail. A rasteriser meets this if each pixel's coverage depends only on the global geometry (no tile-dependent curve flattening, no tile-local accumulation order), which is a requirement on the library choice (Appendix B).

**SPEC-050-R-142a How the reference rasteriser stays tile-invariant** *(0.2, R14 M1)*. The reference raster back-end MUST convert every vertex once, in IEEE 754 binary64, from page quanta to device space **relative to the page origin** at the requested raster scale, and round it once (half to even) to a fixed-point device grid of 1/256 pixel held in 64-bit integers. Region and tile origins MUST be whole device pixels and are subtracted from those integers exactly. Curve flattening, if the rasteriser flattens, MUST be done in that page-relative fixed-point space with a tolerance that does not depend on the region or tile; coverage MUST be computed from those values only. If the chosen library cannot be shown to meet this (Appendix B property 1), the reference back-end MUST render whole pages and crop regions from them, which is tile-invariant by construction (cost bounded by T-13). *Reasoning:* rounding a vertex after subtracting a tile's origin rounds 57.3 instead of 12 345.3, which changes low bits and hence some pixels' coverage; fixing the single rounding point makes R-142 achievable rather than a matter of luck.

**SPEC-050-R-143 Calibration of tolerances.** The cross-platform image tolerances used for G4 and R-113 MUST be calibrated and defect-checked as SPEC-901-R-74 requires, including its injected defects (a removed staccato dot, a notehead moved by 0.1 staff space, a glyph squished to 95 % width, a slur 10 % higher, a substituted font) and two more owned by this spec: a **missing never-printed check** (an annotation item injected into the printed part MUST be detected) and a **hint leak** (an export rendered with screen hints on MUST be detected at 150 dpi).

### 5.15 The canonical dump and debug serialisation
*Covers SPEC-901-R-50, R-54, R-56; BENCH-T §3.3; SPEC-906-R-43, R-46.*

**SPEC-050-R-150 G3 is this specification's canonical form.** The canonical dump of a display document MUST be SPEC-901's **G3** format (SPEC-901-R-54), made concrete as follows `[confirm]` SPEC-901 for the additions marked (+):
1. header `jubelle-display-list <version> layout="<layout name>" page=<n> width=<w> height=<h> unit=q/1024sp staffspace=<mm as n/d>`; one file per page;
2. (+) one `B` line per placement before its items: block kind, block key, offset, and the first 16 hex digits of the SHA-256 (FIPS 180-4) of each item list's canonical bytes;
3. items in paint order (printed list, then annotation list), coordinates converted to **page** coordinates (local + offset, R-04), as integers in quanta;
4. `G`, `P`, `T`, `I`, `C`/`E` lines as SPEC-901-R-54 lists them, where `G` is a glyph run of kind `music` (one line per glyph, glyph by SMuFL name where it has one, *(0.3, R16)* found by SPEC-031-R-129's reverse name lookup, else `gid:<n>`), `T` a glyph run of kind `text`, and `C` lines carry clip, transform and opacity;
5. (+) `R` lines for rectangles: x, y, width, height, colour, hint flags, layer, keys (SPEC-901-R-54 has no `R`; until it is added a rectangle MAY be written as a `P` line with segment summary `rect`);
6. every line ends with the item's layer, source key (element ID `#n`, derived key `#n/role/ordinal`, or `-`), part role and ordinal, and alias key if any; colours are written only when not opaque black, as `#RRGGBBAA` or `@token`;
7. path summaries as SPEC-901-R-54 says (segment counts by kind, bounding box, SHA-256 of the quantised control points), plus fill rule, stroke width, cap, join, miter limit and dash pattern written out in full;
8. two variants: **full** (printed and annotation layers) and **printed-only** (exactly what export consumers receive), the latter used for SPEC-141-R-99's "identical with markers on, off and with link data removed" and for G9 checks.
All numbers are integers or rationals in lowest terms (SPEC-901-R-50); the dump is a D1 output.

**SPEC-050-R-151 Matching for diffs.** The G3 diff tool MUST match items by item key (R-51), as SPEC-901-R-56 requires, reporting moves in staff spaces (quanta / 1024) and naming the musical location through the source key (SPEC-901-R-44).

**SPEC-050-R-152 Debug serialisation.** For debugging and test tools only, a **lossless** serialisation `jubelle-display-list-full <version>` MUST exist: UTF-8 JSON Lines, one display document per file set, every field of every item (all control points, all glyph positions, the cluster maps, all keys), so that `parse(print(d)) = d` (tested, SPEC-901-R-50). It is not a user file format: it is never offered in the user interface, never written into a project folder, never read by the product (only by test tools and the developer **display-list viewer**, a `jubelle-cli` command that renders a dump to PNG with layer toggles and item-key labels), and carries no compatibility promise beyond its version line.

**SPEC-050-R-153 Privacy of dumps.** Dumps contain score text (titles, lyrics). Dumps of the owner's scores MUST follow SPEC-901's owner-privacy rules (SPEC-901 §5.25; BENCH-T BT-R-04): produced and kept on the owner's machine only, never committed, never attached to bug reports automatically, and never written to logs (SPEC-002 §5.10.2).

**SPEC-050-R-154 Provenance.** The dump printers, the parser and the viewer are generator tools in SPEC-906's sense (SPEC-906-R-42); goldens produced with them carry SPEC-901's golden metadata as their provenance record (SPEC-906-R-46).

### 5.16 Frame records and measurement hooks
*Covers SPEC-900-R-32, R-33, R-33a, R-34, R-37, R-38, R-50, C-07, C-16; APP-147, APP-153.*

**SPEC-050-R-160 Frame records.** The screen back-end MUST record, for every presented frame: a frame number; the document revision, layout revision and display-document version shown (per visible page, if they differ, R-67); the measurement IDs completed in it (SPEC-900-R-32); the CPU time of frame work on the presenting thread; **T_submit**; **T_ready** (the later of T_submit and the GPU-completion time of the frame's work, from a GPU timestamp or fence where the GPU path is used; equal to T_submit in mode C); **T_present** where the platform reports it; the **late** flag of SPEC-900-R-33a; the number of tiles rendered for the frame and their total W time; tile-cache hits and misses; overlay time. Records go to an in-memory ring of at least 4 096 frames, readable by the benchmark harness and the hidden developer overlay. Platform mechanisms (proposed, black-box from public documentation): Windows, DXGI presentation statistics and Direct3D timestamp queries or fences; macOS, the Metal drawable's presented-time callback and the command buffer's GPU end time `[confirm]` SPEC-091, DN-01 (SPEC-900 C-07, C-16).

**SPEC-050-R-161 Cost.** Frame records, together with the engine's other always-on counters, MUST cost at most 1 % of frame time (SPEC-900-R-34, R-50) and MUST be present in release builds.

**SPEC-050-R-162 Layer timings.** Emission, assembly, damage, tile rendering and overlay building MUST each report their time per revision with the revision's measurement IDs, so that SPEC-900-R-72's per-layer decomposition can attribute time to this specification's share (§8).

### 5.17 Errors and degraded operation
*Covers ARCH §8.2; SPEC-002 §5.8; FB §X (missing fonts never silently replaced, through SPEC-031).*

**SPEC-050-R-170 Invalid items.** An item that violates §5.1 to §5.3 (out-of-range coordinates, zero-length subpath, unmatched group, unknown font reference, invalid transform) MUST be rejected at emission: in Debug and Test builds as a contract violation (SPEC-002 §5.9); in Release builds by dropping the item, logging its source key, kind and reason (no score content), counting it in Diagnostics, and drawing, on screen only, a small `diagnostics`-layer placeholder at its intended position when the developer overlay is on. The rest of the block MUST still be drawn.

**SPEC-050-R-171 Missing fonts and glyphs.** A glyph run whose font is not available (SPEC-031's missing-font case) MUST be drawn on screen with SPEC-031's fallback and notice `[confirm]` SPEC-031, never silently with another font in exports: an export of a document with a missing font MUST stop with a plain-language message naming the font and the place, unless the user accepts the substitution for that export `[confirm]` SPEC-051 (FB §X; ENG-104).

**SPEC-050-R-172 Images.** An image that cannot be decoded MUST be drawn as a light grey rectangle with a diagonal cross on screen; an export MUST draw the same placeholder and report "An image in the title frame could not be read" (wording SPEC-051).

**SPEC-050-R-173 Resource exhaustion.** If a tile cannot be allocated, the screen back-end MUST evict (R-109) and retry; if it still cannot, it MUST draw the affected area from a lower raster scale (scaled up) rather than fail, and report it in Diagnostics. Rendering jobs MUST be contained per job (SPEC-002 §5.8.3): a failure in rendering one tile never closes the document or loses an edit.

**SPEC-050-R-174 GPU failure.** As R-114.

---

## 6. Invariants

| ID | Invariant | Checked by |
|---|---|---|
| **SPEC-050-INV-01** | Every geometric value is an integer in quanta within [−2^30, 2^30]; no floating-point value is stored (R-01, R-02, R-08). | validator (T-050-01) |
| **SPEC-050-INV-02** | The printed view contains no item of an annotation layer and no overlay (R-41). | T-050-05, T-050-06 |
| **SPEC-050-INV-03** | Every item has exactly one layer from R-40. | validator |
| **SPEC-050-INV-04** | The printed part of a display document is identical (canonical form) whatever the annotation data, annotation settings, view settings, selection, theme, zoom or device (R-42, R-61; SPEC-141-INV-13). | T-050-06 |
| **SPEC-050-INV-05** | Incremental display document = from-scratch display document for the same snapshot (R-69). | T-050-10 |
| **SPEC-050-INV-06** | Published blocks and display documents are never mutated (R-32, R-65). | type system; T-050-11 |
| **SPEC-050-INV-07** | Each page of a published display document is from one page revision; a document with pending pages never reaches an export consumer (R-67, R-130). | T-050-12 |
| **SPEC-050-INV-08** | Paint order is total and deterministic (R-34, R-45). | T-050-02 |
| **SPEC-050-INV-09** | Every bounding box contains all ink of its item or list, and exceeds it by at most 128 q per side (R-36). | T-050-03 |
| **SPEC-050-INV-10** | Item keys are unique among the complete pages of a display document, and within each page (R-51, R-67a). | validator |
| **SPEC-050-INV-11** | Every hittable item has a source key other than `none` (R-53). | validator |
| **SPEC-050-INV-12** | No path has a zero-length subpath; every group begin is matched in its block; nesting ≤ 16 (R-12, R-15). | validator |
| **SPEC-050-INV-13** | Damage covers every pixel that can differ between two display documents (R-66). | T-050-13 |
| **SPEC-050-INV-14** | Hints are applied only by the screen back-end (and PNG export if the owner chooses) and never move an edge by more than half a device pixel (R-106). | T-050-17 |

The **validator** is a function over a display document that checks INV-01, -03, -08, -10, -11 and -12, the rules of §5.1–§5.3 and the uniform-scale rule for music glyphs (R-11a). It MUST run on every emitted block in Debug and Test builds and on every golden (SPEC-002 §5.9).

---

## 7. Operations and behaviours (summary, including errors)

| Operation | Who, where | Result | Errors |
|---|---|---|---|
| Emit a block | layout pipeline, W (R-60, R-61) | immutable block with printed and annotation lists, boxes, hashes | invalid item → R-170 |
| Assemble and publish a display document | W, then E swap (R-63, R-65) | new display document sharing unchanged blocks; damage per page and group | superseded by a newer revision → cancelled (SPEC-002-R-40) |
| Mark and re-render tiles | screen back-end, W (R-108 to R-110) | stale tiles replaced atomically per page | tile allocation failure → R-173; GPU failure → R-114 |
| Present a frame | surface host, normally E (R-84, R-85) | composited frame; frame record (R-160) | — |
| Annotation-only model change (link, proofread finding, marker, passage) | annotation emission, W (R-42a) | new block sharing the printed list; A-group damage only | — |
| Toggle an annotation layer | view setting (R-43) | A tiles re-composited or rendered; no layout, no emission | — |
| Change selection, hover, playhead | view (R-90 to R-95) | overlay redrawn; no P or A tile changes | — |
| Theme change | application (R-122) | A and overlay tiles re-rendered with new tokens | — |
| Zoom, DPR change | view (R-100, R-101, R-111) | scaled tiles, then exact re-render | — |
| Hit test | view on E or W (R-55, R-56) | ordered item list | page index not built yet → built at Interactive priority; the query waits only on W, never on E (E uses the previous page index or answers "nothing yet") `[confirm]` SPEC-091 |
| Export, print, video, Copy as image, thumbnail | Bulk job (R-130 to R-132) | output from the complete printed view | pending pages → waits for completion; missing font → R-171; image → R-172 |
| Dump (G3), full serialisation, viewer | test tools, `jubelle-cli` (R-150 to R-152) | text files | — |

---

## 8. Performance and quality targets

Reference machines, documents, statistics and states are SPEC-900's (RM-W, RM-W0, RM-M; ORCH-40×300, BB-18×200, PAGES-1000; nearest-rank percentiles, SPEC-900-R-52). Display at 1920 × 1080, DPR 1 (RM-W0) and the built-in Retina display at DPR 2 (RM-M) unless stated. These are this specification's **layer targets**; they sit inside SPEC-900's end-to-end budgets and shares (SPEC-900-R-71) and are `[confirm]` after the first measurement at M05 (rendering) and M06 (with real layout).

| ID | What | Document | Statistic | Target | SPEC-900 budget or share it serves |
|---|---|---|---|---|---|
| **T-01** | Emission of one changed system (printed + annotation lists, boxes, hashes) | ORCH-40×300 / BB-18×200 | p95 | ≤ 1.0 ms / ≤ 0.6 ms | chain 1 and 2 share "display-list update and re-rasterisation" (≤ 6 ms / ≤ 4 ms) |
| **T-02** | Assembly, damage and the E-side publication for one changed system | any | p95 | ≤ 0.3 ms on W; ≤ 50 µs on E | same shares |
| **T-03** | Re-render and present-ready the damaged visible tiles after a one-note edit at 100 % zoom | ORCH-40×300 / BB-18×200 | p95 | ≤ 4.0 ms / ≤ 2.5 ms (so T-01 + T-02 + T-03 ≤ 5.3 ms / ≤ 3.4 ms, within the 6 / 4 ms shares) | PB-001, PB-002, PB-005, PB-008 |
| **T-04** | Re-render of the whole visible area after a reflowing edit (all visible systems changed), 100 % zoom | ORCH-40×300 | p95 | ≤ 8 ms on 4 workers | chain 3 rasterisation share (≤ 8 ms); PB-006 |
| **T-05** | First frame of a page never rasterised before (go to bar; open) at 100 % / at 200 % zoom or DPR 2 | ORCH-40×300 | p95 | ≤ 60 ms / ≤ 90 ms for the full viewport | PB-017 (≤ 100 ms); chain 4 "rasterisation and first frame ≤ 100 ms" |
| **T-06** | Scrolling at 1 page height per second (SPEC-900-R-37): tile-cache hit rate for visible tiles | ORCH-40×300, PAGES-1000 | over the run | ≥ 99 % (no visible tile missing at present time) | PB-016 (≤ 16.7 ms p95, ≤ 1 % dropped) |
| **T-07** | Overlay drawing per frame: one selected element / hover; a range of 16 bars × 40 staves (first frame after the change, including overlay tiles) | ORCH-40×300 | p95 | ≤ 0.5 ms; ≤ 4 ms | PB-011 (≤ 16 ms), PB-012 (≤ 33 ms) |
| **T-08** | Link markers on a page with 50 visible passages (A tiles), per frame added | BB-18×200 + 50 passages | p95 | ≤ 1 ms; toggling starts no layout job | PB-159, SPEC-141-R-93 |
| **T-09** | Hit test: point query; rectangle query returning 5 000 items; per-block index build per 1 000 items | ORCH-40×300 | p99 / p95 / p95 | ≤ 50 µs / ≤ 2 ms / ≤ 0.2 ms | PB-011, PB-012 (hit share) |
| **T-10** | Emission of every page of the full score from complete layout results (cold display cache), 4 workers | ORCH-40×300 | median | ≤ 400 ms | PB-091 (≤ 5 s), PB-007 (≤ 1 s background reflow) |
| **T-11** | Accounted memory of the full score's display document (both parts, all pages) plus all page hit indexes | ORCH-40×300 | steady | ≤ 64 MB (≤ 5.5 KB per staff-bar) | inside PB-114 / PB-120 (layout ≤ 200 MB, ≤ 16 KB per staff-bar) `[confirm]` SPEC-900 that display documents are accounted as "layout" |
| **T-12** | Tile cache | any | accounted | ≤ 256 MB LRU; ≤ 128 MB under Low Resource | PB-115; SPEC-900-R-70 |
| **T-13** | Reference raster of one page at 150 dpi, one thread | ORCH-40×300 densest page | median | ≤ 150 ms | G4 suite run time; PNG export |
| **T-14** | Drag preview frame (block substitution) | ORCH-40×300 | p95 | ≤ 4 ms of the frame for the renderer's part | PB-014 (≤ 16.7 ms) |
| **T-15** | Frame-record and timing hooks overhead | B-RENDER-1, B-EDIT-1 | — | ≤ 1 % of frame time | SPEC-900-R-34, R-50 |
| **T-16** | Glyph accuracy through the screen and PDF paths, 5 zoom levels, both OSes | every bundled music font | every glyph | each ink edge within 1/100 staff space; aspect ratio within 2 % | SPEC-901-R-58; ROADMAP M05 exit |
| **T-17** | Position accuracy: rendered vertex vs exact geometry, reference raster / screen with hints | any | max | ≤ 1/64 px before AA (R-07) / ≤ 1/2 px with hints (R-106) | DP8 |
| **T-18** | GPU fallback: CPU path showing the visible area after a device loss | any | max | ≤ 1 s | R-114 |

*Reasoning for T-03:* a one-note edit damages about 2–4 tiles at 100 % zoom (a note, its accidental and beam lie within a few staff spaces); at 256 × 256 pixels each, re-rendering four tiles of a dense orchestral page on four workers in parallel is one tile's time per worker, which the candidate CPU rasterisers achieve in well under 2 ms for a few thousand glyphs `[confirm]` by measurement at M05. If measurement shows otherwise, this specification proposes a re-division through SPEC-900 §5.12 rather than a weaker budget.

---

## 9. Test obligations

All tests run on Windows x86-64 and macOS arm64 (SPEC-901-R-100), through `jubelle-cli` and the headless renderer in mode C where no window is needed (ARCH-R-03). Goldens follow SPEC-901 §5.9 (kinds, storage, review, bless). IDs `T-050-nn`.

| ID | Verifies | Method |
|---|---|---|
| **T-050-01** | R-01 to R-08, R-10 to R-16, R-20 to R-24, INV-01, -03, -10, -11, -12 | **Validator** on every emitted block in Test builds; unit tests with hand-made invalid items for each rule (out of range, zero-length subpath, unmatched group, depth 17, non-invertible transform, float leakage impossible by type, a music glyph run with a non-uniform or sheared transform (R-11a), and a brace on the stretchable list that passes) |
| **T-050-02** | R-34, R-45, R-140 (D1 display list), INV-08 | **G3 goldens** (`verified` for hand-built scenes, `characterisation` for corpus pages) compared exactly on both platforms; a cross-platform job compares Windows and macOS dumps byte for byte (SPEC-901-R-31, R-42) |
| **T-050-03** | R-36, INV-09 | Property test: for random paths (cubics, all caps and joins, miter limits, dashes), glyph runs and transforms, rasterise at 64 px per staff space and check that no inked pixel lies outside the box and that the box exceeds the ink by ≤ 128 q |
| **T-050-04** | R-11, R-102, R-103, R-104, T-16 | **G4g glyph-metric goldens** (SPEC-901-R-58) for every bundled music font, at five zoom levels, through the screen path (mode C and, on the gate machines, mode G) and the PDF path, both OSes |
| **T-050-05** | R-41, R-130, INV-02 | Compile-time: an export interface cannot be called with a full display document (a negative compilation test); run time: for random documents with every annotation layer populated, the printed view and every export (PDF rasterised by the test PDF rasteriser, SVG, PNG, print to a virtual printer, a video frame, Copy as image, thumbnail) contain no annotation item (G9 check of SPEC-901-R-68) |
| **T-050-06** | R-42, R-43, INV-04; SPEC-141-R-99, INV-13 | Metamorphic: the printed-only G3 dump is identical with all annotation layers on, all off, with link, proofread and timeline-marker data removed from the snapshot, in both themes, at three zooms and two DPRs; toggling any annotation layer submits no layout job (job log) |
| **T-050-07** | R-50 to R-56 | Hit-test goldens: for hand-built pages, point and rectangle queries at listed coordinates return the listed item keys in order; property test: for random items, a point query at a point inside the exact ink always returns the item, and at a point farther than slop from all ink never does; source lookup returns exactly the items emitted for a key |
| **T-050-08** | R-81, R-83 (M05 exit "display-list identity between the screen and PDF paths") | Recorder back-end: the recorded call stream for the printed view is identical when fed through the screen, raster and vector entry points, for every page of the C3 corpus |
| **T-050-09** | R-113, R-142, R-143 | Image comparison: screen (mode C and G) against reference raster at 50 %, 100 %, 200 %, 400 % zoom and DPR 1, 1.25, 1.5, 2, hints off, within the calibrated tolerances; tile invariance: reference raster of whole pages vs tiles of 64, 256, 511 pixels and 1–16 threads, bit-identical; defect injection including the two defects of R-143 |
| **T-050-10** | R-69, INV-05 | Property test "incremental = from scratch" (BENCH-T §3.2; SPEC-901 §5.6): random edit, undo and redo sequences on C2 documents with cancellation injected at random checkpoints; after each step the published display document equals a from-scratch one (G3 full dump) |
| **T-050-11** | R-63, R-64, R-65, INV-06 | Concurrency test (SPEC-002-R-T01 style): readers on W render and hit-test while E publishes new display documents; no torn reads; retired documents reclaimed within SPEC-002-R-28's bounds; sanitiser builds |
| **T-050-12** | R-67, R-68, INV-07 | Deterministic-executor test (SPEC-901 §5.4.3): force visible-first publication with pending pages; check that frames never show two page revisions within a page, and that an export requested during that time waits and contains only the final revision |
| **T-050-13** | R-66, INV-13 | Property test: for random pairs of display documents (from random edits), render both with the reference raster at three scales; every differing pixel lies inside the damage; and the damage area is no more than 4 × the differing area plus margins on the corpus median (efficiency report, not a gate) |
| **T-050-14** | R-100, R-101, R-111 | Scripted zoom and DPR changes in mode C: settled tiles are rendered at the exact raster scale (checked from tile metadata); after a DPR change the visible tiles are re-rendered; frames during zoom use scaled tiles only. *(0.2, R14 M3)* On Windows at 100, 125, 150, 175 and 200 % the presented canvas pixels equal the rendered frame byte for byte (no stretching, R-101a); a monitor change re-renders on the DPI notification; on macOS the DPR reported is 1 or 2 (R-101b) |
| **T-050-15** | R-105 | Golden PNGs of a blending test page (thin lines, translucent groups, overlapping glyphs) compared with values computed by hand for sRGB-encoded blending |
| **T-050-16** | R-15, R-21 | Group opacity test page: overlapping items in a group at 50 % show no darker overlap, in raster, PDF (rasterised) and SVG (rasterised by the test rasteriser) |
| **T-050-17** | R-106, INV-14 | Hints: on screen, snapped edges lie on pixel boundaries and move ≤ 0.5 px; reference raster and vector outputs unchanged by hint flags (dump and pixels identical with and without flags). *(0.2, R14 M2)* Equal rectangles render equally thick at every position (R-106a); members of a snap group move by one offset; notehead-to-line misalignment ≤ 0.5 device pixel at 50–200 % zoom and DPR 1–2 (R-106b) |
| **T-050-18** | R-90 to R-95 | Selection, hover and playhead changes re-render no P or A tile (tile-render counter = 0); recolour overlays cover the original ink exactly (overlay in a contrasting colour leaves no original-colour pixel at the item's ink, within the fringe rule) |
| **T-050-19** | R-120 to R-123 | PNG export carries an sRGB chunk; theme switch re-renders only A and overlay tiles; contrast of every token against white ≥ 3:1 in both themes; pure black is reported as such to the vector back-end |
| **T-050-20** | R-150 to R-152 | Printer and parser round trip for G3 and the full serialisation (`parse(print(x)) = x`) on random display documents; the full serialisation renders, through the viewer, identically to the original |
| **T-050-21** | R-160 to R-162, T-15 | Frame records present and complete in release builds; overhead measured against a build with hooks compiled out (SPEC-900-R-50) |
| **T-050-22** | R-170 to R-174 | Fault injection (SPEC-901 §5.12): invalid items, missing font, undecodable image, tile allocation failure, simulated GPU device loss; the document stays open, no edit is lost, messages are plain language |
| **T-050-23** | §8 T-01 to T-14, T-18 | Benchmarks B-RENDER-1, B-RENDER-2, B-NOTE, B-EDIT-1, B-EDIT-2, B-SELECT, B-GOTO, B-DRAG, B-LINK and B-MEM-1 report this specification's layer shares (SPEC-900-R-72); a new micro-benchmark **B-DL** (emission, assembly, damage, hit test, reference raster per page) joins the T0 gate set from M05 `[confirm]` SPEC-900 catalogue |
| **T-050-25** | R-102a, R-101b *(0.2, R14 M4)* | Small-size glyph fidelity: every tier-1 glyph of every bundled music font, screen path (mode C; mode G on gate machines) vs the reference raster at 50–200 % zoom × DPR 1, 1.25, 1.5, 2 and four sub-pixel phases, both OSes; ink, centroid, second-moment ratio and fringe rules; injected defects: 95 % width squish, hinted rendering |
| **T-050-24** | M05 owner check | A **symbol sheet PDF** per bundled music font, plus the same sheet on screen at 50 %, 100 % and 200 % zoom, for the owner to confirm that symbols look right (ROADMAP M05; DN-07); the owner also judges R-105's blending and Q-050-03's PNG hinting on these sheets |

---

## 10. Open questions

### 10.1 For the owner `[owner]`
- **Q-050-01 Drawing library (with DN-01).** ARCH recommends Skia (BSD-3-Clause, D-31) for screen, PNG, PDF and SVG. Alternatives (Appendix B) include the platform's own 2D systems (Direct2D on Windows, Core Graphics on macOS: no new licence, but the two platforms would draw slightly differently, which weakens "identical on both"), Blend2D (zlib licence, a fast CPU rasteriser; would need our own PDF writer) and ThorVG (MIT). Any library not yet in the register needs your approval. Recommendation: keep ARCH's Skia proposal; no decision is needed before M05 starts, but one is needed before its back-ends are built.
- **Q-050-02 What "100 % zoom" means.** Proposed: 96 screen pixels per inch of paper on both systems (as Windows and web pages define it). Alternative: true paper size on your monitor, with a one-time calibration (hold a ruler to the screen). Which do you prefer?
- **Q-050-03 Crisp staff lines in exported PNG pictures.** On screen, staff lines, stems and bar lines are lined up with whole pixels so they look crisp at small sizes. Should PNG exports (and Copy as image) do the same (crisper, but positions can shift by up to half a pixel), or stay exactly like the PDF (proposed default)?
- **Q-050-04 Page colour in the dark theme.** Proposed: the page stays white paper on a charcoal desk, as in the current Jubelle. Would you also like an optional "dim page" for night work (screen only, never printed)?
- **Q-050-05 Out-of-range colouring.** Should notes outside an instrument's range be coloured on screen only (proposed, as a never-printed layer), or also in print? (Black-box check of the current Jubelle needed.)
- **Q-050-06 Coloured elements in print.** Elements you colour (SPEC-001-R-005) print in colour. Should PDF export offer "print all colours as black"? (SPEC-051.)
- **Q-050-07 Vector images in title frames.** Do you need SVG or PDF logos in title pages and frames, or are PNG and JPEG pictures enough for now?

### 10.2 Items to confirm with other specifications `[confirm]`
- **C-050-01 SPEC-031** (written at the same time; *0.2, R14*: also the uniform-scale rule and stretchable-glyph list, R-11a and SPEC-031-R-76; "no hinting" as a MUST, R-102, replacing SPEC-031 FP4's "may hint"): font reference (file SHA-256, face index, instance); outline provider (glyph index → outline in font units, units per em, outline bounds); SMuFL name ↔ glyph index tables for dumps; shaping output (positioned glyph indices, cluster map, language); missing-font fallback and notice; whether interface text on annotation layers follows platform text rendering (R-11, R-36, R-62, R-102, R-171).
- **C-050-02 SPEC-032**: the quantum (1/1024 reference staff space; ARCH Q16; SPEC-901 C-901-05); the emission step's place in the pipeline and its cache key; segment size in the continuous view (R-01, R-32, R-60).
- **C-050-03 SPEC-030 and the layout specifications**: z-band table, part roles, hit priorities, hint defaults, ink-overlap rule, erasure masks, per-system staff and bar geometry for range highlights, page colour style value (R-25, R-45, R-46, R-51, R-53, R-92, R-106, R-121).
- **C-050-04 SPEC-035**: placement order of blocks on a page (R-34).
- **C-050-05 SPEC-051**: PDF and SVG mapping, SVG as D1, single-ink black, missing-font behaviour at export, image placeholder wording, metadata allowed to vary (R-123, R-130, R-140, R-171, R-172).
- **C-050-06 SPEC-052, SPEC-053**: consume the printed view only; video frames from the reference raster (R-130).
- **C-050-07 SPEC-091**: surface host modes G and C; presentation thread or E; slop and hit priorities; "updating" cue for pending pages; token palette; forcing the CPU path; platform frame-timing mechanisms (SPEC-900 C-07, C-16) (R-53, R-54, R-67, R-84, R-85, R-114, R-122, R-160).
- **C-050-08 SPEC-002**: a presentation thread as a new context if a platform needs one (R-85); display documents and tiles are SPEC-002-R-30 objects.
- **C-050-09 SPEC-900**: display documents accounted under "layout" (T-11); new benchmark B-DL in the T0 set; the layer targets of §8 as SPEC-050's adoption of the chain shares (SPEC-900-R-71).
- **C-050-10 SPEC-901**: the `B` and `R` line kinds, the printed-only variant of G3 and `@paper` (R-150, R-46a); the two extra injected defects of R-143; *(0.2, R14)* the small-size glyph fidelity test (R-102a, T-050-25) as part of G4g; "selection" removed from SPEC-901-R-54's layer tags (it is an overlay, R-90).
- **C-050-11 SPEC-083**: alias keys on condensed notes (R-52).
- **C-050-12 SPEC-010**: storage of image assets addressed by SHA-256 (R-14).
- **C-050-14** *(0.3, R16; SPEC-031 X-031-11)* SPEC-031: explicit variation-axis values in a glyph run's font reference (face key) versus named instances only (R-11 item 1; SPEC-031-R-129 item 3). Glyph **outlines** for boxes and hit tests (R-36) and the **reverse name lookup** used by the G3 dump's glyph names (R-150 item 4) are taken from SPEC-031-R-129 items 1 and 2, which are D1.
- **C-050-15** *(0.3, R16; R14 §3 items 4 and 5)* SPEC-031: how SPEC-031-R-71's synthetic styles reach the display list (R-102 item 2); a layer for user-visible warnings such as SPEC-031-R-39's missing-glyph markers (R14 m8; R-40's closed list); whether SPEC-031-R-119's export notice and R-171's export stop are one mechanism.
- **C-050-16** *(0.4, R24; SPEC-032 C-032-19, review R19 m7)* SPEC-050 and SPEC-091: what the continuous view does when a flow's placements would exceed R-02's ±2³⁰ q (about 1 048 576 sp, roughly 26 000 bars at 40 sp; SPEC-032-R-63). No review chose a behaviour; options include splitting the canvas into several coordinate origins, or refusing the continuous view for that flow with a message. Far beyond any of the owner's scores; needed only for robustness.
- **C-050-13** Public-standard section numbers (ISO 32000-2, SVG 2) and the dash-restart rule (R-24), to be re-checked when web access is approved.

### 10.3 Uncertainties stated plainly
- The tile-rendering targets (T-03 to T-05, T-13) are estimates from the nature of the work, not measurements; they are to be confirmed at M05 on RM-W0 and RM-M.
- Whether sRGB-encoded blending (R-105) or linear blending looks better to the owner at small zooms is a matter of judgement; the choice follows common PDF viewers so that screen and PDF agree.
- How the current Jubelle produced "squished" symbols is not known here (black-box only); this specification guards against the symptom (distorted glyph proportions) wherever it could arise in rendering.

---

## 11. Change log

| Version | Date | Author | Changes |
|---|---|---|---|
| 0.1 | 8 Dec 2026 | fresh specification agent (`sessions/2026-12-08-A-SPEC-050-display-list-rendering.prompt.md`) | First Draft. Web sources were not fetched (owner approval needed); public-standard section numbers are marked `[confirm]`. |
| 0.2 | 9 Dec 2026 | review R14 (fresh agent, not the author; `reviews/SPEC-050-review-R14.md`) | 0 Blocker, 9 Major, 22 Minor. **Majors applied** (new IDs only, no renumbering): M1 reference-raster arithmetic for tile invariance (R-07 note, R-142a, Appendix B); M2 consistent-thickness snapping and snap groups (R-106a, R-106b, T-050-17); M3 no OS or toolkit stretching, Per-Monitor V2 on Windows, macOS scale factors 1 or 2 (R-101 wording, R-101a, R-101b, T-050-14, §0); M4 small-size glyph fidelity (R-102 reasoning, R-102a, T-050-25, C-050-10); M5 uniform scale for music glyphs (R-11a, validator, T-050-01); M6 annotation emission without layout (R-42a, §7); M7 pending pages, keys and lookups (R-67a, INV-10, R-69); M8 content-defined continuous-view segments (R-32a); M9 the `paper` paint for erasure masks (R-46a, R-20). **Minors m1–m22 open** (see the review). Status set to Reviewed (agent): no Blocker. |
| 0.3 | 9 Dec 2026 | Combined re-review R16 (fresh agent; OD-904; `reviews/CONSISTENCY-review-R16.md`) | Follow-ups from SPEC-031 review R15 (X-031-11), nothing else: R-06 takes the em size from SPEC-031-R-126 (one scale for metrics and drawing); R-11 item 1 names the font reference as SPEC-031's face key, with explicit axis values versus named instances left `[confirm]` (new C-050-14); R-150 item 4's glyph names come from SPEC-031-R-129's reverse lookup, and outlines for R-36 from R-129 item 1. Also, from R14 §3 item 4 (SPEC-031 kept R-71): R-102 item 2 forbids emboldening *by the renderer on its own*, the synthetic-style mechanism `[confirm]` (new C-050-15, with the warnings layer of R14 m8 and the export-notice question). Numbering unchanged apart from C-050-14 and C-050-15. Status stays **Reviewed (agent)**. |
| 0.4 | 10 Dec 2026 | Review R24, combined engraving consistency pass (fresh agent; `reviews/CONSISTENCY-review-R24.md`) | Follow-ups from reviews R18 §4 and R19 §5 only: R-11a stretchable-glyph list per SPEC-030-R-22 (empty; `brace` only in the reported no-alternates fallback); R-45 z-bands are SPEC-030-R-19's (masks above staff lines and below their text, never hiding bands 2 to 4); R-106 defaults per SPEC-030-R-20 (stems `floor` only); R-106b's "which glyphs" answered by SPEC-030-R-20; R-60 emission per block as SPEC-032-R-10's E row, per-edit emission counted in this specification's chain shares (C-032-19); new C-050-16 (continuous-view placements beyond ±2³⁰ q, `[confirm]`). Requirement numbering unchanged; status stays **Reviewed (agent)**. |

---

## Appendix A: Traceability to the architecture and other specifications

| Source | Where refined here |
|---|---|
| ARCH §5.7 display list (glyph runs, paths, text runs, images, clip and group markers; model ID and layer tag per primitive) | §5.2 (text runs are glyph runs of kind `text`; rectangles added), §5.5, §5.6 |
| ARCH-R-28 same display list for all outputs; never-printed layers dropped | DP1, DP4, R-41, R-81, R-83, R-130 |
| ARCH §5.7 tiles per zoom level on workers; selection overlays drawn separately | §5.10.6, §5.11 |
| ARCH §5.7 hit testing (R-tree or grid, exact outlines, condensed resolution) | R-52 to R-56 |
| ARCH-R-61 printing as a fifth back-end, never a screen raster | R-130 |
| ARCH-R-24 to R-27 caching, determinism, quantisation | R-01, R-60, R-61, R-141 |
| ARCH-R-57 toolkit confined to `app-ui-*`; canvas draws through our renderer | R-80, R-84 |
| ARCH §12.4 Skia recommended | R-86, Appendix B |
| BENCH-T §3.2, §3.3 | R-69, R-150, T-050-02, T-050-10 |
| SPEC-002-R-30 display lists and tiles as shared immutable objects | R-63, R-65, R-109 |
| SPEC-002-R-115 D1 for the canonical display-list dump; D2 for PNG | R-140 |
| SPEC-900-R-33a, R-34 frame tagging, GPU completion | R-160 |
| SPEC-900 §5.7 shares (chains 1–4) | §8 T-01 to T-05 |
| SPEC-901-R-54 to R-58, R-68, R-72 to R-74 | R-150, R-151, R-113, R-143, T-050-04, T-050-05, T-050-09 |
| SPEC-141-R-71, R-72, R-93, R-99, INV-12, INV-13 | R-40 to R-43, T-050-06, T-08 |
| SPEC-023-R-112 Copy as image | R-130, R-131 |
| SPEC-001-R-005, R-141, R-155, R-213 | R-20, R-40, R-50 |

## Appendix B: Candidate back-ends (informative; not a choice)

Properties any choice MUST have: (1) a CPU rasteriser with exact area coverage (R-104) that is **tile-invariant** (R-142, computed as R-142a describes, or used in whole-page mode) and deterministic per platform (D2); (2) native strokes with butt, round, square caps, miter, round, bevel joins and dashes (R-23, R-24); (3) glyph outlines from our own font data, drawn unhinted (R-102); (4) group opacity and clipping (R-15); (5) for the vector path, PDF output with embedded font subsets, or a design where we write PDF ourselves; (6) a licence on the register's allowed list, or the owner's approval (DEPENDENCIES policy); (7) builds on Windows x86-64 and macOS arm64 and x86-64 with pinned versions.

| Candidate | Licence (as published, to be verified for the pinned version) | Covers | Notes |
|---|---|---|---|
| **Skia** (D-31, D-22) | BSD-3-Clause | CPU raster, GPU raster (Direct3D, Metal, Vulkan), PDF, SVG | ARCH's recommendation; one engine for every output; large build (ARCH §12.4); tile invariance of its CPU path to be verified at M05 `[confirm]` |
| Platform 2D: Direct2D + DirectWrite (Windows), Core Graphics + Core Text / Metal (macOS) | part of the OS | screen raster; PDF on macOS | no new licence; **two different rasterisers** (cross-platform D2 tolerances become harder to meet); glyphs must still be drawn from our outlines unhinted; a separate PDF writer needed on Windows |
| Blend2D | zlib | CPU raster (JIT-compiled pipelines) | fast CPU raster; no GPU, PDF or SVG output: needs our own vector writers; **not in the register** `[owner]` |
| ThorVG | MIT | CPU raster, some GPU back-ends, SVG input | lightweight; PDF output not provided; **not in the register** `[owner]` |
| Own CPU rasteriser + own PDF and SVG writers | — | everything | full control and determinism; substantial work (anti-aliasing, stroking, dashing are well described in public literature) |

*Reasoning:* the display list's closed, PDF-shaped primitive set (R-10) makes any of these feasible; the choice is about effort, speed and licence, which is why it belongs to the owner with DN-01.
