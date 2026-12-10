# SPEC-031: Music fonts, SMuFL and text

| Field | Value |
|---|---|
| ID | SPEC-031 |
| Title | Music fonts, SMuFL and text: the font catalogue (bundled, system and user-installed fonts), font identity, SMuFL glyph names and code points, SMuFL font metadata, glyph lookup with alternates, stylistic sets, optional glyphs and ligatures, fallback rules, font validation and the font acceptance test, candidate fonts to ship and their licences, font sets ("looks"), font matching and substitution, fonts in exported files (PDF embedding and subsetting with licence flags), the text model the engraver needs, shaping, bidirectional text, line breaking in text frames, measurement units and quantisation, metric and shaping caches, determinism, what a score file records about fonts, and reporting missing fonts |
| Status | **Reviewed (agent)** |
| Version | 0.4 |
| Date | 9 Dec 2026 (0.2 and 0.3); 10 Dec 2026 (0.4) |
| Authoring session | `sessions/2026-12-08-A-SPEC-031-music-fonts-smufl-text.prompt.md`, fresh specification agent, environment ENV-A |
| Reviewers | R15 (fresh agent; `reviews/SPEC-031-review-R15.md`): 0 Blocker, 8 Major (applied), 17 Minor (open) |
| Roadmap | order 14; milestone **M05** (ROADMAP §M05 "Fonts, text and rendering"; D-009 numbering) |
| Depends on | SPEC-001 **v0.4** (Reviewed (agent)); SPEC-002 v0.2; SPEC-010 v0.4; SPEC-012 v0.2; SPEC-020; SPEC-021; SPEC-023; SPEC-141; SPEC-900; SPEC-901; SPEC-906 (all Reviewed (agent)); SPEC-013 (Draft; one point only, §5.13.1); ARCHITECTURE v0.4; BENCHMARKS-AND-TESTING (BENCH-T) v0.3 |
| Feeds | SPEC-030 (style model), SPEC-032 (layout quantum), SPEC-033 to SPEC-035 (glyph metrics in layout), SPEC-037 (text placement), SPEC-039 (lyrics, chord symbols), SPEC-050 (display list), SPEC-051 (PDF, SVG, PNG output), SPEC-090s (font picker, About › Fonts) |
| Inventory items covered | **Primary:** ENG-001, ENG-016, ENG-078, ENG-079, ENG-081, ENG-102, ENG-104, ENG-105 (as candidates), ENG-106 (as candidates), ENG-111, ENG-114 (candidates only; the choice is the owner's, DN-07), BUG-002, NOT-081, BUG-014 and PLY-085 (size of the swing marking's text and equation; *0.2, R15 F-03*). **Font and text side only:** ENG-033 (font sets; the "look" command is SPEC-021/SPEC-09x), ENG-034 (text-style data the renderer needs), ENG-080 and ENG-103 (the data and the sample rendering behind the font picker; the dialog is SPEC-09x, M15), ENG-113 (font embedding and subsetting; the PDF writer is SPEC-051), ENG-112 (per-font goldens; the engraving goldens are SPEC-03x), NOT-013 and NOT-055 (chord-symbol glyphs and text; layout is SPEC-039), NOT-015 and ENG-032 (lyric text metrics; layout is SPEC-039), NOT-016 (text rendering of every text kind), PLY-037 (the swing marking's rhythmic equation in the music font), COM-023 (the font-licence data for About › Fonts), BUG-008 (partly: symbol issues beyond BUG-002 that are font issues), APP-043 (shaping and fallback readiness for localised text). Section-level coverage is listed in §1.3. |

## 0. Summary for the owner (plain language)

This document defines **how Jubelle Next draws music symbols and text**: which fonts it uses, how it finds each symbol in a font, what happens when a font is missing or incomplete, how text is set, and how fonts go into a PDF.

The main choices, and why:
1. **Every music symbol is found by its standard name.** Music fonts made to the public SMuFL standard (Bravura, Petaluma, Leland and many others) give every symbol a standard name and position, plus a measurement file that says exactly how big each symbol is and where stems attach. Jubelle uses those measurements, at the size the staff calls for, on screen and in print. That is what prevents the "squished symbols" you saw in the 19 Nov release.
2. **Every font is tested before Jubelle uses it.** A font that is damaged, incomplete or whose measurement file doesn't match its drawings is caught by an automatic check, not by your eyes. For each font we ship, Jubelle produces a symbol sheet PDF for you to look at (ROADMAP M05 owner check).
3. **A missing font is never silently replaced in your score.** If you open a score that asks for a font this computer doesn't have, Jubelle shows the score with a stand-in, tells you which font is missing, and keeps asking for the original font when it saves. On a computer that has the font, the score looks as you made it.
4. **When a font lacks one symbol** (for example a jazz turn), Jubelle borrows that one symbol from a back-up music font at the right size, and lists it in the font report, rather than leaving a gap.
5. **Text is set by a proper typesetting library**, so accents, ligatures, foreign scripts and chord-symbol superscripts come out right, and the same text measures the same on Windows and on a Mac.
6. **Fonts we ship are open-licensed** (the SIL Open Font License). Which ones, and which is the default, is **your decision**: this document lists the candidates and what each costs or risks (§5.8). Fonts that can't be shipped, such as the Finale fonts, are used if you have installed them yourself.
7. **PDFs carry the fonts they need**, cut down to the symbols used, but only when the font's licence allows it. If a font forbids embedding, Jubelle tells you before exporting.

Questions for you are in §10 (marked `[owner]`).

---

## 1. Scope and non-goals

### 1.1 Scope
This specification defines:
- the **font catalogue**: where fonts come from (bundled with Jubelle, installed on the computer, in the user's SMuFL metadata folders), how they are found, identified and cached (§5.1, §5.2);
- **SMuFL** support: glyph names and code points, the generated glyph tables (LR-06), reading the font-specific metadata file (engraving defaults, bounding boxes, advance widths, anchors, alternates, ligatures, optional glyphs, stylistic sets), and the lookup of a glyph for a request (§5.3 to §5.5);
- **fallback rules** for missing glyphs, missing metadata and missing anchors (§5.6);
- **validation** of a font before use and the **font acceptance test** (§5.7);
- the **candidate fonts** to ship, with licences and trade-offs, checked against `DEPENDENCIES.md` and `LEGAL_RISKS.md`, without choosing (§5.8);
- **font sets** ("Jazz handwritten look", "Standard engraved look") as data (§5.9);
- **system and user-installed fonts**, font matching, **substitution** of missing fonts and what the user sees (§5.10, §5.11);
- **fonts in exported files**: PDF embedding and subsetting, respecting each font's licence flags; SVG and MusicXML font references (§5.12; the writers belong to SPEC-051 and SPEC-012);
- the **text model** the engraver needs on top of SPEC-001's runs: text styles, rich-text runs, music symbols in text, field tokens, enclosures (§5.13), and the text-specific rules for tempo marks, the swing marking, chord symbols, lyrics and rehearsal marks (§5.14);
- **shaping**, script itemisation, per-character font fallback, and **bidirectional text** (§5.15);
- **line breaking** in text frames and multi-line text items (§5.16);
- **measurement**: units (staff spaces, points, the font's em, font units), conversion, quantisation (§5.17), and the **metrics interface** that layout uses (§5.18);
- **caching** of fonts, metrics and shaped runs (§5.19); **determinism** across Windows and macOS (§5.20);
- what a **score file records about fonts** and how missing fonts are **reported on open** (§5.21);
- **robustness** of font loading against damaged or hostile font files (§5.22); the **libraries** involved (§5.23);
- performance targets (§8) and test obligations (§9).

### 1.2 Non-goals (and where they go)
| Not here | Where |
|---|---|
| Where symbols are placed on the staff (stems, beams, accidentals, articulations, collision avoidance) | SPEC-033 to SPEC-038; this spec only supplies metrics and anchors |
| Placement of text items, magnetic rows, lyric and chord-symbol layout and spacing | SPEC-037, SPEC-038, SPEC-039 |
| Chord-symbol spelling conventions (which suffix for which quality), chord-symbol parsing | SPEC-039 (presentation), SPEC-021-R-144 (parsing) |
| The display list format, rasterisation, tiles | SPEC-050 |
| The PDF, SVG and PNG writers, PDF metadata, PDF/A | SPEC-051 (this spec states the font rules the writer must follow, `[confirm]` there) |
| Printing | SPEC-052 |
| The font picker dialog, Style dialog, About › Fonts page, notices' visual design | SPEC-09x (M13, M15) |
| The "Jazz handwritten look" command as an edit (one undo step) | SPEC-021 / SPEC-09x; this spec defines the font-set data it applies |
| Interface (UI toolkit) fonts and the UI's own text rendering | the UI toolkit (DN-01) and SPEC-09x; the canvas overlays that draw score-related labels (e.g. linked-passage labels, SPEC-141-R-73, which use the interface font) use this spec's shaping only where our own renderer draws them |
| Text editing (cursor movement, selection inside text, input methods) | SPEC-021 (SPEC-021-R-155 editing sessions) and SPEC-09x; this spec supplies caret positions and hit testing inside shaped text (§5.18) |
| Choosing which fonts ship and the default music font | the owner (DN-07; §10 Q-031-01, Q-031-02) |

### 1.3 Inventory coverage by section
| Section | Inventory items |
|---|---|
| §5.1 to §5.2 Catalogue, identity | ENG-016, ENG-081, ENG-105 |
| §5.3 to §5.5 SMuFL names, metadata, lookup | ENG-016, ENG-111, ENG-001 |
| §5.6 Fallback | NOT-081, ENG-111, BUG-008 |
| §5.7 Validation, acceptance test | ENG-102, BUG-002, ENG-112, ENG-079 |
| §5.8 Candidate fonts | ENG-106, ENG-079, ENG-105, ENG-114, COM-023 |
| §5.9 Font sets | ENG-033, ENG-078, ENG-080, ENG-103 |
| §5.10 to §5.11 System fonts, substitution | ENG-081, ENG-104 |
| §5.12 Fonts in exports | ENG-113 |
| §5.13 to §5.14 Text model and special texts | NOT-016, ENG-034, NOT-013, NOT-055, NOT-015, ENG-032, PLY-037 |
| §5.15 to §5.16 Shaping, bidi, line breaking | NOT-016, APP-043 |
| §5.17 to §5.20 Measurement, caching, determinism | ENG-001, BUG-002 |
| §5.21 Storage and reporting | ENG-104, ENG-078 |

---

## 2. Inputs used

**Owner's requirements and decisions (verbatim files in `inputs/user/`):**
- `2026-12-01 Jubelle Next - Begin the Independent Development Process.md` [BR] §3 (engraving and layout: "Text and symbol positioning", "Music fonts and SMuFL support", "Professional PDF and print output"; notation: "Chords, lyrics, text, dynamics, and expression markings"), §5 ("Symbol-related issues"), §9 and §12 (licensing constraints, as reflected in `DEPENDENCIES.md`).
- `2026-12-01 Owner messages (verbatim).md` [OM] 17:31 ("The display for musical symbols font ia messed up, all the symbols on the staff are all squished") and 17:36 (it was the last released build).
- `2026-11-14 Requirements (authoritative).md` [REQ]: templates and New Score setup (the fonts belong to the house styles through FB §X); "Automatic swing marking" (text plus rhythmic equation).

**Screened inputs (`inputs/screened/feature-brief.md`) [FB]:** §B Fonts (Leland default in current Jubelle; MuseJazz option; fonts changeable without rebuilding; bundled Sebastian, Eugene, Leipzig after a coverage test; chooser with samples; About › Fonts; Finale fonts not bundled but used when installed; the F1 wish list; the "squished" bug); §C (jazz-turn fallback font); §X Fonts (music font as a style setting, switching back restores the look; "Jazz handwritten" look = music font + text font + handwritten chord symbols; font picker with real excerpts and filters; a missing font gives a clear notice and is never silently replaced in the saved score; the compatibility test: loads, coverage score, no overlaps, reference picture; About › Fonts lists licences; the list of fonts in current Jubelle); §X house styles (each sets "text styles; music and text fonts"); §AB / §Y (the swing marking: text, text plus equation in the music font, custom); RB2 (the looks are one undo step and never change notes). Black-box statements about current Jubelle are labelled as such.

**Project documents:** `FEATURE_INVENTORY.md` (IDs above), `BACKLOG_CURRENT_JUBELLE.md` BL-002 and BL-029, `ROADMAP.md` §M05 (scope, exit criteria, owner check) and §8 item 10 (Leland vs Bravura), `DECISIONS.md` (DN-07, DN-17, DN-24, D-005, D-009), `DEPENDENCIES.md` (policy; D-07 FreeType, D-08 HarfBuzz, D-09 music fonts, D-10 SMuFL metadata, D-31 Skia, R-02), `LEGAL_RISKS.md` (LR-06, LR-07, LR-03), `architecture/ARCHITECTURE.md` (§4 layer L4 `text`, §5.6 ARCH-R-24 and ARCH-R-26, §5.7 rendering and "Fonts", §8.10 localisation, §12.4), `architecture/BENCHMARKS-AND-TESTING.md` §3.3 and §3.5.

**Specifications (cited by requirement ID):** SPEC-001 v0.4 (R-005, R-006, R-064, R-066, R-072, R-073, R-074, R-075, R-077, R-097, R-107, R-113, R-115, R-121, R-143, R-144, R-161, R-167, R-213, R-214); SPEC-002 (R-30, R-115, R-116, R-118, R-119, R-120, R-128, R-130, R-185, R-105); SPEC-010 (R-28, R-36 to R-40, R-62, T-38); SPEC-012 (R-81, R-97, R-98, R-101); SPEC-013 (R-40, text decoding only); SPEC-020 (R-47, R-68, R-123: replay never needs fonts); SPEC-021 (SPEC-021-R-155, R-158, R-144); SPEC-023 (R-63 and its use of NFC); SPEC-141 (labels use the interface font); SPEC-900 (R-08 item 8, PB-020, PB-021, PB-090 to PB-093, PB-110, PB-123, PB-133); SPEC-901 (R-31, R-54, R-58, R-68, R-72, R-83 to R-86, the defect-injection check); SPEC-906 (R-42, R-43, R-38, R-47; generated SMuFL tables as a unit).

**Public standards (used under their own terms; recorded in `LEGAL_RISKS.md`):**
- W3C Music Notation Community Group, *Standard Music Font Layout (SMuFL)*, version 1.4: the sections on glyph registration and the staff-space/em relation ("Glyph registration", "Scaling"), the metadata files `glyphnames.json`, `classes.json`, `ranges.json`, and the **font-specific metadata** file (engraving defaults, glyph bounding boxes, advance widths, anchors, alternates, ligatures, optional glyphs, stylistic sets), the recommended Private Use Area allocation, the "Text-based applications" guidance, and the recommended locations of metadata for installed fonts. **The web copy could not be re-read during drafting (the fetch was not approved in time); every structural detail of the metadata format is from the author's knowledge of the public specification and is marked `[confirm]` (C-031-01).**
- ISO/IEC 14496-22 *Open Font Format* / Microsoft *OpenType specification* 1.9: tables `cmap`, `head` (unitsPerEm), `hhea`, `hmtx`, `maxp`, `name` (name IDs 1, 2, 4, 6, 16, 17), `OS/2` (usWeightClass, fsSelection, fsType embedding bits, sTypoAscender/Descender/LineGap, sxHeight, sCapHeight, superscript and subscript offsets), `post` (underline position and thickness), `glyf`/`loca`, `CFF`/`CFF2`, `GSUB` (ligatures, `ssNN` stylistic sets), `GPOS` (kerning, mark positioning), `fvar` (variations).
- *The Unicode Standard* 16.0: UAX #9 (Unicode Bidirectional Algorithm), UAX #14 (Unicode Line Breaking Algorithm), UAX #15 (Normalization Forms), UAX #24 (Script property), UAX #29 (grapheme clusters), the Private Use Area chapter.
- ISO 32000-2 (PDF 2.0) and ISO 32000-1 (PDF 1.7): embedded font programs (Type 0/CIDFontType2 and CIDFontType0, FontFile2/FontFile3), subset tags (six upper-case letters and "+"), `ToUnicode` CMaps; ISO 19005 (PDF/A) font embedding requirements, for SPEC-051 `[confirm]`.
- W3C *CSS Fonts Module Level 4*, §5 "Font matching algorithm" (weight and style distance), used as the public model for matching a requested style to the faces of a family.
- SIL *Open Font License* 1.1 and its FAQ (bundling, embedding in documents, Reserved Font Names, "Modified Versions").

**Published engraving literature (facts restated in our own words):**
- Elaine Gould, *Behind Bars* (Faber Music, 2011): Part I "General conventions" chapter on text (fonts and type sizes for performance directions, tempo marks and metronome marks, rehearsal marks and their enclosures), Part II chapter on vocal music (lyric setting, hyphens and extenders), Part III chapter on chord symbols (layout of suffixes and alterations).
- Ted Ross, *Teach Yourself the Art of Music Engraving and Processing* (Hansen, 1970): chapters on music type sizes ("rastral" staff sizes) and on lettering in scores.
- Robert Bringhurst, *The Elements of Typographic Style* (4th ed., Hartley & Marks, 2012): ch. 2 "Rhythm & Proportion" (measure, leading) and ch. 3 "Harmony & Counterpoint" (small capitals, superscripts, ligatures), for the text-frame rules.
- D. E. Knuth and M. F. Plass, "Breaking Paragraphs into Lines", *Software: Practice and Experience* 11 (1981), for the optional total-fit text breaking.

**Library documentation (public; candidates only):** HarfBuzz manual ("Shaping and shaping plans", "Fonts and faces": integer scale and positions in font units), FreeType 2 API reference (`FT_Load_Glyph` with `FT_LOAD_NO_HINTING` and `FT_LOAD_NO_SCALE`, outline decomposition), Skia documentation (PDF back-end, font manager), read from memory of their public manuals, not re-fetched `[confirm]`.

**Not used:** any notation program's source code, internal names or algorithms. Statements about other programs are black-box observations from the screened brief.

---

## 3. Design principles and the reasoning behind the main choices

**FP1. The font's own data is the authority for size and shape.** BUG-002 ("all the symbols on the staff are all squished") is a symptom of drawing glyphs at a scale or aspect ratio that the font did not define. The cure is structural: every music glyph is scaled from **font units to staff spaces by one fixed relation** (SMuFL: 1 em = 4 staff spaces), the same factor horizontally and vertically, and every placement number (bounding box, anchor, line thickness) comes from the font's SMuFL metadata or, when absent, from the outlines themselves. No code path may apply a separate horizontal and vertical scale to a music glyph (R-76). The relation is checked automatically for every font (§5.7, SPEC-901-R-58).

**FP2. Names, not code points, are identity.** SPEC-001 refers to symbols by SMuFL glyph name. Code points are a property of a font (optional glyphs and stylistic alternates live at font-specific code points), so lookups go name → font-specific code point → glyph index, never code point straight into the model. This keeps the score independent of the font and makes "change the font without rebuilding" (ENG-078) a pure re-lookup.

**FP3. Validate once, trust after.** Font files are untrusted input (a user can install anything). A font is parsed and checked once per file content (by hash); the result is cached. Layout never handles a malformed font: either the font passed validation, or it is not offered.

**FP4. Layout metrics never depend on the screen.** Hinting, pixel grids and the OS's text engines change metrics with size and platform. Layout uses **unhinted design metrics in integer font units**, converted to the layout quantum by exact integer arithmetic (§5.17). Rasterisation for the screen ~~may hint (or not), but it~~ *(0.3, R16; SPEC-050 review R14 §3 item 1)* follows SPEC-050, which owns rendering: music glyphs and printed text are drawn unhinted (SPEC-050-R-102; R-101 here), with only SPEC-050-R-106's bounded snapping of lines and rectangles on screen; rasterisation never feeds back into layout. This gives the cross-platform D1 guarantee (SPEC-002-R-115) for layout decisions and is also what makes the screen match print (ARCH-R-28).

**FP5. Never silently replace; always say what was used.** Owner rule (FB §X; SPEC-001-R-144; SPEC-010-R-62). Every substitution, fallback glyph, missing character and embedding refusal ends up in one **font report** per document, shown as one plain-language notice on open and before export, never as silent behaviour.

**FP6. Deterministic choice everywhere a choice is made.** Font matching, per-character fallback, glyph-set fallback, alternates and line breaks are decided by fixed, documented rules with fixed tie-breaks (SPEC-002-R-116, SPEC-002-R-119, R-120). The OS's own font-fallback machinery is never asked to choose, because it differs between Windows and macOS and between OS versions.

**FP7. Ship only what the policy allows; decide nothing for the owner.** `DEPENDENCIES.md` pre-approves the SIL OFL 1.1 for fonts. Any font under another licence, any font whose provenance touches a notation program's distribution, and the choice of default, are owner decisions (§5.8; DN-07).

**FP8. One text engine for all score text.** Titles, tempo marks, chord symbols, lyrics and the swing marking are all text runs shaped by the same engine, with music symbols inside text as first-class runs. Special texts add rules on top (§5.14), not separate engines. This keeps the metrics consistent and the code small.

---

## 4. Concepts and definitions

| Term | Definition |
|---|---|
| **Font file** | One file on disk (`.otf`, `.ttf`, `.otc`/`.ttc` collection). A collection holds several faces. |
| **Face** | One font inside a file: one family, one style (e.g. "Bravura Regular", "Source Serif 4 Bold Italic"). The unit of matching and rendering. |
| **Face key** | `(content hash, face index, variation instance)`: the identity of a face's exact bytes and instance (§5.2). The content hash is SHA-256 of the whole file. |
| **Font reference** | What a document stores to ask for a font: family name, optional style request (weight, italic), role, class hint (§5.2, §5.21). Never a file path. |
| **Font catalogue** | The in-memory, immutable index of all faces available to this process: bundled, system and SMuFL-folder fonts, with validation results (§5.1). |
| **Bundled font** | A font file shipped inside the Jubelle installation, read-only, listed in a signed manifest with its SHA-256 (§5.1). |
| **System font** | A font installed in the operating system's font folders (for all users or the current user). |
| **Music font** | A face that has a SMuFL font-specific metadata file and passes the music-font checks of §5.7. |
| **Music text font** | A SMuFL-conformant font designed for music symbols inside text (the SMuFL "text-based applications" convention; e.g. "Bravura Text", "Petaluma Text"), whose glyphs sit on a text baseline at text size `[confirm]` C-031-01. |
| **Text font** | Any other face used for text. |
| **SMuFL glyph name** | The canonical name of a symbol in SMuFL (e.g. `noteheadBlack`, `accidentalFlat`, `brassJazzTurn` `[confirm]`), or a font-specific optional glyph name declared in the font's metadata. |
| **Standard code point** | The code point SMuFL assigns to a glyph name in its recommended range of the Unicode Private Use Area (U+E000 to U+F3FF), plus, for some glyphs, an "alternate" code point in the Unicode Musical Symbols block (U+1D100 to U+1D1FF) or elsewhere. Optional and alternate glyphs of a particular font use code points from U+F400 to U+F8FF, which are font-specific `[confirm]` C-031-01. |
| **Glyph tables** | Jubelle's compiled tables generated from SMuFL's `glyphnames.json`, `classes.json` and `ranges.json` of one pinned SMuFL version (§5.3; LR-06). |
| **Font metadata** | The font-specific SMuFL metadata file (JSON) of a music font (§5.4). |
| **Staff space (sp)** | The distance between two adjacent lines of a five-line staff at the size of the staff being drawn. The unit of music layout (SPEC-032). |
| **Em** | The font's design size: `unitsPerEm` font units (OpenType `head` table). For a SMuFL music font, **1 em = 4 staff spaces** (the height of a five-line staff). |
| **Font unit (fu)** | The integer coordinate unit of a font's outlines and metrics. |
| **Point (pt)** | The typographic point, exactly 1/72 inch = 0.3527̅ mm (25.4/72 mm). Text sizes are in points. |
| **Layout quantum (q)** | The fixed-point unit in which layout decisions compare positions: **1/1024 sp** of the layout's default staff space (ARCH-R-26; SPEC-032-R-01; SPEC-901-R-54). *(0.4, R24; SPEC-032 C-032-17.)* "Default staff space" in this specification is the same quantity that SPEC-030-R-30, SPEC-032-R-01 and SPEC-050-R-01 call the layout's **reference staff space**. |
| **Text style** | A named set of text properties in the score's library (SPEC-001-R-073): font references, size, weight, style, enclosure, alignment and others (§5.13.2). |
| **Run** | A piece of text content with one set of properties (SPEC-001-R-073): plain text, a music symbol, or a field token. |
| **Shaped run** | The output of shaping a run: a sequence of (glyph index, cluster, advance, offset) in font units, with its face key and direction (§5.15). |
| **Font report** | The per-document list of font facts the user should know: missing fonts and their stand-ins, glyphs taken from a fallback font, characters no font could draw, faces whose version differs from the one recorded, embedding refusals (§5.11, §5.21). |
| **Font set** | A named combination of a music font, a music text font, text fonts by role and an optional chord-symbol convention, applied together (§5.9; ENG-033). |
| **Acceptance test** | The automatic check a font must pass before Jubelle offers it (§5.7; ENG-102). |
| **Required glyph set** | The closed, versioned list of SMuFL glyph names Jubelle's engraver may request, in tiers (Appendix B). |

---

## 5. Normative requirements

### 5.1 Font sources and the font catalogue
*Covers ENG-016, ENG-081, ENG-105. Refines ARCHITECTURE §4 (L0 `platform` "fonts on the system"; L4 `text` "font manager").*

**SPEC-031-R-01 Sources.** The font catalogue MUST be built from exactly these sources, each face tagged with its source:
1. **bundled**: the font files in Jubelle's installation, listed in the bundled-font manifest (R-02);
2. **system**: fonts installed for all users or for the current user, enumerated through the `platform` layer (Windows: the system and per-user font folders as the OS reports them; macOS: the font folders the OS reports, `[confirm]` the enumeration API in the platform spec);
3. **SMuFL folders**: the SMuFL-recommended locations for metadata of installed music fonts (the specification names an all-users and a per-user folder on each OS, each holding `<font name>/<font name>.json`, `[confirm]` exact paths against SMuFL 1.4, C-031-01). These provide metadata for **system** music fonts; they are not a source of font files.

Jubelle MUST NOT read fonts from any other place: not from a score's folder, not from a notation program's installation folder, not from a path stored in a score. *Reasoning:* a closed list of sources makes the catalogue reproducible and keeps foreign program data (DEPENDENCIES R-02) out by construction. A "Jubelle user fonts folder" is not proposed: installing a font in the OS is the normal, licence-respecting way for a user to add a font, and it makes the font available to other programs too `[owner]` Q-031-07.

**SPEC-031-R-02 Bundled-font manifest.** The installation MUST contain a manifest listing every bundled font file: file name, SHA-256, family and style names, PostScript name, version string, licence identifier (SPDX, e.g. `OFL-1.1`), licence file name, copyright line, Reserved Font Names, the `DEPENDENCIES.md` row (D-09 sub-entry), the source URL and retrieval date (SPEC-906-R-38), the SMuFL metadata file name and its SHA-256 for music fonts, and the font's **category tags** for the picker filters (engraved, handwritten, jazz; ENG-103). The manifest is generated at build time from the dependency register (SPEC-906-R-42) and covered by the installation's code signature. Each bundled file's SHA-256 MUST be verified when the face is first loaded in a process (not at start-up, to keep start-up fast, P-031-01); a bundled file whose SHA-256 differs from the manifest MUST NOT be used; it is reported in Diagnostics as "a bundled font is damaged; please reinstall Jubelle", and the font report treats the font as missing.

**SPEC-031-R-03 Catalogue contents.** For every face, the catalogue MUST hold: face key (R-07); source; file path (process-local, never stored in documents or logs, SPEC-002-R-102); family names from the `name` table (typographic family, name ID 16, else name ID 1) and subfamily (name ID 17, else 2) in every language the table carries, with the English (US) or language-neutral entry as the **primary** name; PostScript name (name ID 6); full name (name ID 4); version (name ID 5); weight (`OS/2` usWeightClass), italic or oblique (fsSelection), width class; variation axes and named instances (if `fvar` is present); `fsType` embedding flags (§5.12); whether the face is a music font, a music text font or a text font (§5.7); the validation result and the acceptance result (§5.7); the category tags (bundled fonts: from the manifest; others: none).

**SPEC-031-R-04 Catalogue as an immutable object.** The catalogue MUST be an immutable object published by handle (SPEC-002-R-30). A rescan builds a new catalogue on a worker or I/O context and publishes it; documents keep using the catalogue they resolved against until they re-resolve (R-56). *Reasoning:* layout jobs read the catalogue concurrently; replacing it atomically avoids locks and keeps each layout run consistent.

**SPEC-031-R-05 Persistent catalogue cache.** The catalogue SHOULD be cached between runs, keyed per file by (path, size, modification time); an entry whose key matches is reused without re-reading the file's tables, otherwise the file is re-read and its content hash recomputed. Validation results (§5.7) MUST be cached by **content hash**, so a font moved or copied is not re-validated. The cache is a rebuildable cache, never a source of truth: a damaged cache MUST be discarded silently and rebuilt (one Diagnostics line). *Reasoning:* scanning hundreds of system fonts at each start would cost seconds (PB-133, §8).

**SPEC-031-R-06 When the catalogue is built and refreshed.** The bundled part of the catalogue MUST be available before the first document is laid out. The system part MUST be built in the background during start-up preparation (SPEC-900 PB-133) and MUST NOT delay the start window. A document opened before the system part is ready MUST lay out with the fonts it can resolve and re-resolve when the system part is published (R-56), with no notice until resolution is complete (so the user is not shown a "missing font" that is merely still loading). The catalogue SHOULD be refreshed when the OS reports a font installation or removal (where the OS offers such a notification `[confirm]` platform spec) and MUST be refreshable on demand (a "Rescan fonts" command, SPEC-09x).

### 5.2 Font identity and font references
*Covers ENG-104 (precondition), ENG-078.*

**SPEC-031-R-07 Face key.** A face MUST be identified inside the process by its **face key** = (SHA-256 of the file, face index in a collection, variation instance). The variation instance is either "default" or a named instance's index or an explicit list of axis values in 16.16 fixed point. Two faces with equal keys are the same face wherever they are installed. Every cache (§5.19) and every display-list primitive (SPEC-901-R-54: "font ID and the font file's SHA-256") MUST use the face key, never a path or an OS handle.

**SPEC-031-R-08 Font reference (stored).** A document MUST ask for a font only by a **font reference**: (family name, optional weight 1–1000, optional italic flag, optional width, optional named instance name), plus, kept alongside it, the **last-resolved record** of §5.21 (R-116). It MUST NOT store a path or an OS-specific identifier. Family names MUST be stored exactly as the user chose them (the catalogue's primary family name at the time), compared by the rule of R-09.

**SPEC-031-R-09 Name comparison.** Family and PostScript names MUST be compared after Unicode NFC normalisation and default case folding (Unicode Standard §3.13), with leading and trailing white space removed and internal runs of white space collapsed to one U+0020 SPACE. A reference matches a face when its normalised family name equals **any** of the face's normalised family names (name IDs 16 and 1, in every language the `name` table carries, R-03); ties among matching faces are resolved by R-57. *(0.2, R15 F-04: 0.1 required every localised name to match, which would have made fonts with localised names permanently "missing".)* *Reasoning:* the same font is named "Source Serif 4" in one place and "source serif 4" in a file written by another program; Windows and macOS sometimes expose different localised names. The same normalisation and folding is used by SPEC-023-R-63 for instrument names, so users see one rule.

**SPEC-031-R-10 Font roles.** Every font use in a document MUST have a **role**: `music` (the score's music font), `music-fallback` (R-38), `music-text` (music symbols in text, §5.13.3), or `text` with the text style or run that uses it. The role decides the substitution rule (§5.11) and the report wording.

### 5.3 SMuFL glyph names, code points and the generated tables
*Covers ENG-016, ENG-111. LR-06, D-10.*

**SPEC-031-R-11 Pinned SMuFL version.** Jubelle MUST pin one SMuFL version (proposed **1.4**, the version SPEC-001 and SPEC-012 cite) for its glyph tables. Moving to a later version is a dependency change recorded in `DEPENDENCIES.md` and in the provenance of the generated tables (SPEC-906-R-43).

**SPEC-031-R-12 Generated tables.** The glyph tables MUST be generated at build time by a generator unit (SPEC-906 kind `generated`, proposed ID `U-gen-smufl-tables`) from the pinned version's `glyphnames.json`, `classes.json` and `ranges.json`, recorded with their URLs, retrieval dates and SHA-256 (SPEC-906-R-43 item 2). The generated tables MUST hold:
1. glyph name → standard code point, alternate code point (if any), range ID, list of classes;
2. code point → glyph name (inverse; unique for standard code points);
3. range ID → name and the ordered glyph names (used by the coverage report and the symbol sheet, §5.7);
4. class → glyph names (e.g. the classes of noteheads, accidentals, articulations that SPEC-033 and SPEC-037 query) `[confirm]` the class list against SMuFL 1.4.
The descriptions in `glyphnames.json` MAY be carried for developer tools and Diagnostics; they MUST NOT be shown in the product's user interface unless LR-06 confirms redistribution, and user-facing symbol names (palettes, search) MUST be Jubelle's own wording (SPEC-094) `[confirm]` LR-06. *Reasoning:* LR-06 prefers generated tables to redistributing the JSON files; names and code points are facts needed for interoperability, while descriptive prose is the part most likely to be someone's expression.

**SPEC-031-R-13 Glyph name syntax.** A glyph name MUST be treated as an opaque ASCII identifier (letters and digits, starting with a lower-case letter, as SMuFL's names are `[confirm]`), compared exactly (case-sensitive). The model (SPEC-001) MAY store names the pinned tables don't know (a newer SMuFL version, a font's optional glyph); such names MUST be preserved unchanged and resolved through the font's metadata (R-27), never rejected by the validator. *Reasoning:* forward compatibility of documents (SPEC-010-R-38) and font-specific optional glyphs.

**SPEC-031-R-14 Unicode Musical Symbols.** When text (not a music-symbol run) contains characters of the Unicode Musical Symbols block (U+1D100–U+1D1FF) or the Miscellaneous Symbols musical characters (U+2669–U+266F, ♩♪♫♬♭♮♯), they MUST be shaped as ordinary text with the text font and the per-character fallback of §5.15.3. They MUST NOT be converted to SMuFL runs automatically. *Reasoning:* a user typing "B♭" in a title expects the title font's flat (if it has one), not a music-font glyph at a different size; conversion of chord-symbol text into proper glyphs is a chord-symbol rule (§5.14.3), not a general one.

### 5.4 SMuFL font metadata
*Covers ENG-111, ENG-001.*

#### 5.4.1 Finding the metadata
**SPEC-031-R-15 Where metadata comes from.** For a candidate music face, the metadata file MUST be looked up in this order, the first found being used:
1. for a **bundled** font: the metadata file named in the bundled-font manifest (R-02), verified by its SHA-256;
2. for a **system** font: the per-user SMuFL folder, then the all-users SMuFL folder, under the face's **family name** as SMuFL prescribes (folder and file name derived from the font name, `[confirm]` whether SMuFL 1.4 uses the family name in lower case with spaces kept, C-031-01). The lookup MUST enumerate the folder's entries and match the folder name and then the `.json` file name to the family name by R-09, rather than build a path from the name, so that either naming convention and case-sensitive volumes work; if several entries match, the one whose name equals the family name byte for byte wins, then the first in code-point order (*0.2, R15 F-16*);
3. none: the face is not a music font (it may still be a text font or a music text font, R-36).

Jubelle MUST NOT ship or install metadata for a font it does not bundle, and MUST NOT take metadata files from another notation program's installation (DEPENDENCIES R-02). *(A user who installs a music font from its publisher normally gets the metadata from the same publisher, in the SMuFL folder.)*

**SPEC-031-R-16 Metadata belongs to one font version.** After loading, the metadata's `fontName` MUST match the face's family name (R-09) and, when the metadata carries `fontVersion`, it SHOULD match the face's version (name ID 5) to the precision the metadata gives. A mismatch of name MUST reject the metadata for that face (the face is not a music font; the font report says why). A mismatch of version MUST be accepted only if the consistency checks of R-33 pass, and MUST be listed in the font report ("the measurement file of *Font* is for version X; the font is version Y"). *Reasoning:* metadata from a different font version is a plausible cause of wrongly sized symbols (BUG-002's cause is unknown, BL-002), and the consistency check catches the harmful cases.

#### 5.4.2 Reading
**SPEC-031-R-17 Parser and limits.** The metadata MUST be parsed by a strict JSON parser (RFC 8259) with the limits of SPEC-002-R-130: maximum file size 16 MB, maximum nesting depth 16, maximum string length 4 096 bytes, maximum number of entries per object 65 536 `[confirm]` values. Exceeding a limit, or any syntax error, rejects the metadata (R-15 item 3 applies). Unknown top-level keys and unknown keys inside known objects MUST be ignored (forward compatibility). Numbers MUST be parsed with locale-independent, correctly rounded conversion (SPEC-002-R-120) into **rational or fixed-point values** (R-19).

**SPEC-031-R-18 What is read.** The reader MUST read at least the following keys of the font-specific metadata (structure from SMuFL 1.4, `[confirm]` C-031-01; Appendix A lists them in full):
1. `fontName`, `fontVersion`;
2. `engravingDefaults`: every numeric key (staff-line, stem, beam, leger-line, barline, bracket, slur and tie end and mid thickness, hairpin, octave and pedal line, repeat-ending, tuplet bracket, lyric line, text enclosure, arrow shaft, `hBarThickness`), the separations (`barlineSeparation`, `thinThickBarlineSeparation`, `repeatBarlineDotSeparation`, `beamSpacing`, `legerLineExtension`, dashed-barline dash and gap), and `textFontFamily` (a list of family names suggested for text with this music font);
3. `glyphBBoxes`: per glyph name, `bBoxNE` and `bBoxSW` (pairs of numbers);
4. `glyphAdvanceWidths`: per glyph name, a number;
5. `glyphsWithAnchors`: per glyph name, named anchors (pairs), including at least `stemUpSE`, `stemDownNW`, `stemUpNW`, `stemDownSW`, `splitStemUpSE`, `splitStemUpSW`, `splitStemDownNE`, `splitStemDownNW`, `nominalWidth`, `numeralTop`, `numeralBottom`, `cutOutNE`, `cutOutSE`, `cutOutSW`, `cutOutNW`, `graceNoteSlashSW`, `graceNoteSlashNE`, `graceNoteSlashNW`, `graceNoteSlashSE`, `repeatOffset`, `noteheadOrigin`, `opticalCenter`; unknown anchor names MUST be kept (by name) for future use;
6. `glyphsWithAlternates`: per glyph name, a list of alternates (code point, name);
7. `ligatures`: per ligature glyph name, its code point and the ordered list of component glyph names;
8. `optionalGlyphs`: per optional glyph name, its code point and classes;
9. `sets`: per stylistic set tag (`ss01` … `ss20`), its type (e.g. optical variants for small staves, short flags, straight flags, large time signatures, large noteheads `[confirm]` type names), a description, and its glyphs (code point, name, the glyph it is an alternate for).

**SPEC-031-R-19 Units and coordinates.** Metadata values are in **staff spaces**, with x to the right and y **upwards**, relative to the glyph's origin (the point at the left end of its baseline), as SMuFL defines. The reader MUST store every value as an exact rational (or as a fixed-point integer in 1/1024 sp **only if** the value converts exactly; otherwise as a rational) and MUST convert to Jubelle's page coordinates (y downwards, SPEC-901-R-54) in one documented place (the metrics interface, §5.18), never in callers. *Reasoning:* mixing y-up font data and y-down page data at call sites is a classic source of mirrored or shifted symbols; one conversion point removes the class of bug.

**SPEC-031-R-20 Per-value sanity.** Each numeric value MUST be finite and inside a plausible range, else that single value MUST be treated as absent (and the fallback of §5.6 applies) and listed in the validation report: thicknesses and separations 0 < v ≤ 2 sp (`hBarThickness` ≤ 2 sp); `legerLineExtension` 0 ≤ v ≤ 2 sp; bounding-box coordinates and anchors |v| ≤ 64 sp with `bBoxSW` ≤ `bBoxNE` component-wise; advance widths 0 ≤ v ≤ 64 sp; code points inside U+E000–U+F8FF or, for alternates, any valid Unicode scalar value. `[confirm]` the bounds with SPEC-030 (some ornaments and brackets may be large).

### 5.5 Glyph lookup
*Covers ENG-016, ENG-111, ENG-078.*

**SPEC-031-R-21 The lookup request.** Every request for a music glyph MUST be a tuple (glyph name, music font face, **variant options**), where variant options are style values (SPEC-001-R-143) that select alternates, such as: optical variant for small staves (cue, grace and small-staff sizes); straight or short flags; large time signatures; large noteheads; and any other set type the font declares; the list is SPEC-030-R-45's `glyphs.*` settings *(0.4, R24: was `[confirm]` the list in SPEC-030)*. The result is a **glyph handle**: (face key, glyph index, the name actually drawn, the source of each metric used, R-31) or "not found".

**SPEC-031-R-22 Resolution order.** For a request (n, F, options), the code point MUST be resolved in this order; the first step that yields a code point that **F's `cmap` maps to a glyph** wins:
1. if an enabled variant option names a stylistic set type, and F's metadata `sets` has a set of that type containing an entry whose `alternateFor` is n: that entry's code point (if several sets qualify, the one with the lowest `ssNN` number);
2. if n is a ligature name in F's metadata: its code point;
3. if n is an optional glyph name in F's metadata: its code point;
4. if n is in the pinned glyph tables: its standard code point;
5. if n is in the pinned glyph tables and has an alternate code point (e.g. in the Unicode Musical Symbols block): that code point;
then the glyph index is F's `cmap` mapping. If no step yields a glyph, the request goes to fallback (§5.6). *Reasoning:* sets first because the user asked for that look; then font-specific names; then the standard; the Unicode alternate last, because Unicode musical symbols in a music font are sometimes drawn at text rather than staff scale `[confirm]` per font by the acceptance test (R-35).

**SPEC-031-R-23 Explicit alternates.** A request MAY name an alternate explicitly (SPEC-001 stores an explicit SMuFL name such as an alternate notehead or accidental, e.g. `accidentalFlatSmall` `[confirm]`): that name is looked up by R-22 as written. Variant options MUST NOT override an explicitly named glyph.

**SPEC-031-R-24 Ligatures are explicit.** Jubelle MUST NOT form SMuFL ligatures implicitly in music layout (e.g. by running music glyph sequences through the font's `GSUB` `liga` feature). A ligature glyph is drawn only when the engraver requests the ligature's name (e.g. a stacked articulation, a figured-bass combination `[confirm]` which SMuFL ligatures Jubelle uses). When a requested ligature is missing in F, the request MUST fall back to drawing the components (from the metadata `ligatures` entry of the fallback font or Jubelle's own component table), placed by their advance widths, before going to another font. *Reasoning:* music layout places each glyph itself; letting the shaper merge glyphs would hide them from collision and hit testing.

**SPEC-031-R-25 Music glyphs are not shaped.** Music glyphs drawn by the engraver MUST be addressed by glyph index directly (one glyph per request), not passed through the text shaper. Music symbols **inside text** are runs and are shaped (§5.13.3), so that `GPOS` kerning and the text font's positioning apply.

**SPEC-031-R-26 Lookup cost.** Name → glyph handle MUST be O(1) expected (a hash table per face built at load) and MUST be cached per (face key, options); the cache is immutable per face (R-107).

**SPEC-031-R-27 Unknown names.** A name not in the pinned tables and not in F's metadata MUST go straight to fallback (§5.6), which looks it up in the fallback fonts' metadata; if no font knows it, the item is drawn as the missing-glyph marker (R-39) and listed in the font report with the name.

### 5.6 Fallback rules
*Covers NOT-081 ("When the music font has no jazz-turn glyph, the symbol is drawn from a fallback font"), ENG-111, BUG-008.*

#### 5.6.1 Missing glyphs
**SPEC-031-R-28 Fallback chain for a music glyph.** When R-22 finds no glyph for (n, F, options) in the score's music font F, the request MUST be retried, in order, with:
1. F with the variant options removed (the default glyph of the same font is preferable to another font's variant);
2. Jubelle's **glyph equivalence table** (R-29) applied within F;
3. the score's **music fallback font** (style setting, R-30), first with the options, then without, then with R-29;
4. the **reference music font** (the bundled font that passes the acceptance test with the most complete coverage of the required glyph set, chosen at build time and named in the bundled-font manifest; provisionally Bravura, DN-07 `[owner]`), in the same three ways;
5. the **missing-glyph marker** (R-39).
The step that succeeded MUST be recorded in the glyph handle (R-31) and every use of steps 3 to 5 MUST appear in the font report (R-118), grouped by glyph name with a count and the first few musical locations.

**SPEC-031-R-29 Glyph equivalence table.** Jubelle MUST keep its own, versioned table of **equivalences** where one SMuFL glyph can stand for another without changing the musical meaning, for example: a glyph whose name has a `Small`/`Large` optical variant to its base glyph; a stylistic alternate to its base; a component sequence for a ligature (R-24). The table MUST NOT map a symbol to a symbol with a different musical meaning (e.g. a jazz turn MUST NOT become an ordinary turn; a smear MUST NOT become a glissando). The table is authored from the SMuFL specification's glyph descriptions and from the engraving literature, as Jubelle's own data, and reviewed with the specification of the element that uses it (SPEC-033, SPEC-037) `[confirm]`. *Reasoning:* the owner's rule for the jazz turn (NOT-081) is to borrow the right symbol from another font, not to show a different symbol.

**SPEC-031-R-30 The music fallback font setting.** The score's style MUST hold a **music fallback font** reference (SPEC-001-R-143; the registry setting `fonts.musicFallback`, SPEC-030-R-46, which needs no SPEC-001 change; *0.4, R24*), defaulting to the reference music font (R-28 item 4). The fallback glyph MUST be scaled by the same staff space as the score's music font (1 em = 4 sp in each font) and positioned by the fallback font's own metadata (its bounding box and anchors), never by F's. *Reasoning:* each SMuFL font is self-consistent at 4 sp per em; mixing in one glyph from another SMuFL font is therefore size-correct by definition, though its stroke weight may differ (the reason it is reported).

**SPEC-031-R-31 Metric provenance.** Every glyph handle MUST say, for its bounding box, advance width and each anchor used, whether the value came from (a) the drawing font's metadata, (b) the outline (R-32), or (c) Jubelle's defaults (R-34). Diagnostics and the symbol sheet (R-41) MUST be able to show this. *Reasoning:* a mis-placed symbol can then be traced to its data in one step.

#### 5.6.2 Missing metadata values
**SPEC-031-R-32 Bounding box and advance from the outline.** When the metadata lacks a glyph's bounding box or advance width (or the value failed R-20), the value MUST be computed from the font itself: the bounding box as the **outline box** of the unhinted outline in font units, and the advance from `hmtx`. The **outline box** is the tight box of the curve (not the control box): for line segments and on-curve points, exact; for quadratic (TrueType) segments, the extremum at the root of the linear derivative, computed in exact rationals; for cubic (CFF/CFF2) segments, whose derivative roots are in general irrational, each root in (0, 1) is located by **deterministic integer bisection** on the derivative's sign to a parameter interval whose image spans at most 1/64 font unit, and the curve's value over that interval is bounded by its convex hull. Every extreme is rounded **outward** to whole font units. Both values are converted to quanta by R-126. *Reasoning:* outlines are integers and every step above is integer or rational arithmetic with a fixed stopping rule, so the box is identical on every platform and conservative by at most 1 fu. A control box would exceed the ink wherever off-curve points lie beyond the curve, which would trip the metadata checks of R-41 and disagree with the ink measured by SPEC-901-R-58. *(0.2, R15 F-06: 0.1 used the control box and wrongly called the tight box of cubic segments computable "exactly in rationals".)*

**SPEC-031-R-33 Anchors when absent.** When a glyph that the engraver needs an anchor for has none in the metadata, Jubelle MUST use a **derived anchor** from the bounding box, by a fixed rule defined per anchor, for example:
- `stemUpSE` = (bBoxNE.x, 0) and `stemDownNW` = (bBoxSW.x, 0) for noteheads (stem on the notehead's right edge going up and left edge going down, at the notehead's vertical centre, which is on the baseline by SMuFL registration); SPEC-033 then applies the stem thickness inside the edge;
- `cutOutNE`, `cutOutSE`, `cutOutSW`, `cutOutNW` absent = no cut-out (the bounding box is solid);
- `graceNoteSlash*` absent = a slash through the stem and flag computed by SPEC-033;
- `repeatOffset` absent = the glyph's advance width;
- `opticalCenter` absent = the bounding box's horizontal centre;
- `numeralTop`/`numeralBottom` absent = the bounding box's top and bottom.
The full table belongs to SPEC-033 and SPEC-037, which own the elements; this spec requires that every derived rule be **listed, deterministic and flagged** (R-31) `[confirm]` SPEC-033.

**SPEC-031-R-34 Engraving defaults when absent.** When `engravingDefaults` lacks a key (or a value failed R-20), the value MUST come from Jubelle's **built-in engraving defaults** held in the style model (SPEC-030), not from another font. Provisional values, from common engraving practice (Gould, *Behind Bars*, Part I on staff and line weights; Ross, ch. on line weights) and subject to SPEC-030 `[confirm]`: staff line 0.13 sp; stem 0.12 sp; beam 0.50 sp; beam spacing 0.25 sp; leger line 0.16 sp; leger-line extension 0.40 sp; thin barline 0.16 sp; thick barline 0.50 sp; barline separation 0.40 sp; thin–thick separation 0.40 sp; repeat-dot separation 0.16 sp; bracket 0.50 sp; sub-bracket 0.16 sp; slur end 0.10 sp and middle 0.22 sp; tie end 0.10 sp and middle 0.22 sp; hairpin, octave-line, pedal-line, repeat-ending, tuplet-bracket, lyric-line, text-enclosure and arrow-shaft lines 0.16 sp; dashed barline dash 0.50 sp and gap 0.25 sp; `hBarThickness` 1.00 sp. When the user's style **overrides** a value (SPEC-001-R-115 levels), the override wins over the font's value. *(0.4, R24; review R18.)* The values listed here are **fallback table 1** of SPEC-030-R-76 (`engraving.fallbackTable`); a later change to them is a new table version there, never an edit of table 1. *Reasoning:* a font's defaults are tuned to its own stroke weights, so they rank above Jubelle's generic values; but values from a *different* font would mix two designs.

**SPEC-031-R-35 Precedence of an engraving value.** The effective value of an engraving-default setting (e.g. stem thickness) MUST resolve, highest first: (1) the layout's or score's explicit style override set by the user (SPEC-001-R-115 levels 1–5, where the style holds "use font value" as the default meaning "not set"); (2) the music font's `engravingDefaults`; (3) Jubelle's built-in default (R-34). The model MUST expose the winning level (SPEC-001-R-115 "where does this value come from"). *Reasoning:* follows P6 of SPEC-001; changing the music font changes line weights to match the font unless the user has set them, which is what "switching back restores the original look" (ENG-078) needs.

**SPEC-031-R-36 No metadata at all.** A face with SMuFL-range glyphs but no metadata file MUST NOT be offered as a score's **music font** by default: the font picker MAY list it under "Fonts without a SMuFL measurement file" only after the user switches on "Show incomplete music fonts" `[owner]` Q-031-08, and when used, every metric comes from R-32 to R-34 with the face flagged in the font report. *Reasoning:* without anchors and engraving defaults, placement is approximate; the owner's rule is to catch font problems by test, not by eye.

#### 5.6.3 Music symbols inside text, display-only rule, and the missing-glyph marker
**SPEC-031-R-37 Fallback for music symbols inside text.** A music-symbol run (§5.13.3) MUST be resolved, in order: (1) the text style's **music text font** (R-77), by R-22; (2) the score's music font, drawn by the in-text scaling rule of R-78; (3) the music fallback font and the reference music font, likewise; (4) the missing-glyph marker (R-39). Each step's use is recorded as in R-28.

**SPEC-031-R-38 Fallback is display-only.** Fallback MUST NOT change the document: no stored glyph name, font reference or style value is altered by a fallback. Saving a score whose rendering used fallbacks MUST write the same style and names as before (SPEC-010-R-62 analogue for glyphs).

**SPEC-031-R-39 Missing-glyph marker.** When no font can draw a glyph, the item MUST be drawn on screen as a **missing-glyph marker**: an outlined box 1 sp × 1 sp centred on the item's anchor point, in the "warning" colour, on a never-printed layer (ARCH-R-28; *0.3, R16:* an annotation layer for user-visible warnings, which SPEC-050-R-40's closed list does not yet have, SPEC-050 review R14 m8 `[confirm]` C-031-11), with the hover text "The symbol *name* isn't in any available music font." On export (PDF, SVG, PNG, print) the item MUST be omitted from the printed layers, and the export MUST be preceded by the export notice (R-119). The item still takes part in layout with the marker's size (so that adding a font later does not move unrelated items more than necessary). *Reasoning:* printing a box in a part would reach musicians; omitting it silently would hide a symbol; telling the user before export is the owner's rule (FP5).

### 5.7 Font validation and the font acceptance test
*Covers ENG-102 ("it loads; a coverage score shows no missing symbols; no overlaps; a reference picture is kept"), BUG-002, ENG-112, ENG-079.*

**SPEC-031-R-40 Validation levels.** Before a face is used, it MUST pass, in order (results cached by face key, R-05):
- **V0 Structure.** The file is parsed by the font library within the resource limits of §5.22: a valid sfnt header; the required tables (`cmap`, `head`, `hhea`, `hmtx`, `maxp`, `name`, `OS/2`, `post`, and `glyf`+`loca` or `CFF` or `CFF2`); `unitsPerEm` in 16…16 384; table offsets and lengths inside the file; `numGlyphs` ≤ 65 535; every glyph referenced by `cmap` loads without error. Failure: the face is **rejected** (not in the catalogue for use; listed in Diagnostics with a plain reason, e.g. "this font file is damaged").
- **V1 Text-font usability.** The face has a Unicode `cmap` subtable (platform 0, or platform 3 encoding 1 or 10); `hhea`/`OS/2` vertical metrics are present and ascender > descender. Failure: rejected as a text font.
- **V2 Music-font metadata** (music fonts only): metadata found (R-15), parsed (R-17), name matched (R-16).
- **V3 Music-font consistency** (music fonts only), R-41.
- **V4 Coverage** (music fonts only), R-42.
A face that passes V0–V1 is a usable text font; a face that also passes V2–V4 at the "accepted" level is a music font.

**SPEC-031-R-41 V3 consistency checks (the "squished symbols" guard).** For a music face, Jubelle MUST check, using unhinted outlines in font units converted by R-98:
1. **Scale:** if `staff5Lines` is present, the **distance between the centre lines of its outer lines**, i.e. the outline-box height of `staff5Lines` minus one line thickness *t*, equals 4 sp within 0.05 sp, where *t* is the outline-box height of `staff1Line` if present, else the font's `staffLineThickness`, else 0.13 sp, and *t* lies in (0, 0.3] sp; and the outline height of `noteheadBlack` is between 0.8 and 1.3 sp `[confirm]` bounds. If `staff5Lines` is absent, only the notehead test applies and the omission is listed. *(0.2, R15 F-01: 0.1 compared the whole box height with 4 sp, which includes one line thickness and would have rejected every conforming font.)* failure means the font does not follow the SMuFL em convention: **rejected** as a music font with the reason "symbols in this font are not drawn at the standard size".
2. **Metadata agreement:** for every glyph that has both a metadata bounding box and an outline, each edge agrees within **0.05 sp** (warning listed in the report) and within **0.25 sp** (beyond: the metadata box is replaced by the outline box for that glyph, R-31 marks it, and the report lists it); if more than 5 % of the boxes of the required glyph set (Appendix B tier 1) disagree beyond 0.25 sp, the metadata is judged to belong to another font or version: **rejected** as a music font with the reason "the measurement file doesn't match this font" `[confirm]` thresholds by running the check on every candidate font in M05.
3. **Aspect:** for each glyph of tier 1, the width-to-height ratio of the outline box and of the metadata box agree within 2 % (the same criterion as SPEC-901-R-58 item 4; a check on data, before any rendering).
4. **Anchors inside reason:** each anchor lies within the glyph's bounding box expanded by 1 sp `[confirm]`; outliers are listed (not rejected).
*Reasoning:* the cause of BUG-002 is unknown (BL-002). Plausible causes are a wrong em assumption, metadata from a different font or version, separate x and y scale factors, or hinted metrics at small sizes. Items 1–3 detect the first two on the data; R-76, R-101 and SPEC-901-R-58 detect the others in rendering.

**SPEC-031-R-42 V4 coverage.** Jubelle MUST compute, for each music face, the coverage of the **required glyph set** (Appendix B), in three tiers: **tier 1** (core notation: clefs, noteheads, accidentals, flags, rests, time-signature digits, dynamics letters, common articulations, barline and repeat glyphs; anything the engraver needs to draw an ordinary score), **tier 2** (the rest of what Jubelle's model can produce: ornaments, jazz articulations including the jazz turn, percussion noteheads, tablature, chord-symbol glyphs `csym*`, metronome-mark glyphs `met*`, text-based note glyphs for the swing marking), **tier 3** (optional and rarely used symbols). Result classes:
- **accepted**: tier 1 complete (after R-28 step 1–2 within the font);
- **accepted with gaps**: tier 1 complete, tier 2 incomplete; the gaps are listed and served by fallback (R-28);
- **not accepted as a main music font**: a tier-1 glyph missing; the face MAY still serve as a music fallback or text-symbol source `[owner]` Q-031-08.
The coverage report MUST be available to the user in plain language ("*Font* has 2 410 of the 2 486 symbols Jubelle uses; 12 will be borrowed from *Fallback*: jazz turn, …").

**SPEC-031-R-43 The acceptance test for bundled fonts (build and CI).** Every bundled font MUST pass, at build time and in the NIGHTLY and RELEASE gates (SPEC-901 §5.22):
1. V0–V4 with result "accepted" or "accepted with gaps" (any gap is recorded in the manifest and shown in the font picker);
2. the **glyph-metric goldens** G4g (SPEC-901-R-58) for every tier-1 and tier-2 glyph it has, at five zoom levels, through the screen and PDF paths, on both platforms;
3. the **coverage score**: a generated score (C4-style unit score, SPEC-901 corpus tier C4) that uses every tier-1 and tier-2 symbol in a musical context (on a staff, with stems, beams, accidentals, articulations, ornaments, dynamics, text with music symbols, chord symbols, tempo marks with note glyphs, the swing marking with its equation); its layout MUST report zero missing glyphs for tier 1;
4. **no overlaps**: the collision checker (BENCH-T §3.3; SPEC-901) reports no unintended overlap on the coverage score;
5. **reference pictures**: the coverage score's G3 dumps and G4 images are stored as goldens of kind `owner-reviewed` after the owner's symbol-sheet check (ROADMAP M05 owner check), and `characterisation` until then (SPEC-901 P5);
6. the **symbol sheet** PDF (R-44).
A bundled font that fails MUST NOT ship (the build fails). *Reasoning:* turns the owner's acceptance test (FB §X) into gates with numbers, adding the metric checks that the legacy test lacked (BL-002: "a font compatibility test existed … and did not catch it").

**SPEC-031-R-44 Symbol sheet.** `jubelle-cli` MUST produce, for any music font, a **symbol sheet** PDF: every glyph of the required set by SMuFL range, each drawn on a five-line staff at a stated staff size (e.g. 7 mm), with its glyph name, its bounding box drawn as a thin outline, its anchors as small crosses, the source of each metric (R-31), and, for glyphs from fallback, the font they came from; plus a page of musical examples from the coverage score. This sheet is the owner's M05 check ("the symbols look right") and the reference for choosing the default font (DN-07).

**SPEC-031-R-45 First use of a system music font.** When a system face qualifies for V2 (metadata found), V3 and V4 MUST run in the background before the face is listed as a music font in the picker; while they run, the face is listed as "checking…". When a document already uses that font (on open), it MUST be laid out with the font only after V3 passes; until then it uses the substitution of §5.11 with the notice wording "checking the font *Name*…" (no "missing" wording). The check MUST complete within the target of §8 (P-031-07). *Reasoning:* the owner's rule is that every font is tested before use (FB §X); a user font gets the same data checks as a bundled one (V0–V4), without the rendering goldens, which need a reviewed reference.

**SPEC-031-R-46 Re-validation.** Validation results MUST be invalidated when the face key changes (the file changed) or when the validator's version changes (a new Jubelle version may check more), and MUST NOT otherwise be repeated.

### 5.8 Fonts to ship: candidates, licences and trade-offs (no choice made)
*Covers ENG-106, ENG-079, ENG-105, ENG-114, COM-023. `DEPENDENCIES.md` D-09; `LEGAL_RISKS.md` LR-07, LR-06; DN-07; ROADMAP §8 item 10.*

This section lists candidates. **It decides nothing.** Which fonts ship, which is the default music font and which text fonts are bundled are owner decisions (DN-07; Q-031-01 to Q-031-04). The licence facts below are the author's knowledge of what each font's publisher states, **not verified against a pinned release** (the web was not available during drafting); each is `[confirm]` and must be checked against the licence file of the exact release before the font is registered as "Adopted" (DEPENDENCIES policy 1). Nothing here is legal advice (LR-07).

**SPEC-031-R-47 Shipping policy.** A font MAY be bundled only if: (1) its licence is the SIL OFL 1.1 (pre-approved) or another licence the owner has approved in `DECISIONS.md`; (2) the licence file of the exact release has been checked and recorded in `DEPENDENCIES.md` with the release's URL, version and SHA-256; (3) it was obtained from its publisher's own release (a publisher's download page or the publisher's own repository of that font), **never from a notation program's installation, source tree or package** (DEPENDENCIES R-02, SPEC-901-R-58's rule for test fonts); (4) for a music font, it passes the acceptance test (R-43); (5) the owner has approved bundling it (Q-031-01). A font whose only available source is a notation program's source repository MUST be raised with the owner before use, as a provenance question under LR-07 and CLEANROOM §2 `[owner]` Q-031-03.

**SPEC-031-R-48 Unmodified fonts.** Bundled font files MUST be shipped **unmodified**, with their licence files, and MUST NOT be sold separately (OFL 1.1 conditions 1 and 2, as LR-07's mitigation states). Jubelle MUST NOT add, remove or redraw glyphs, rename, subset or re-encode a bundled font **for installation**; missing symbols are served by fallback (§5.6), not by editing a font. *Reasoning:* under the OFL a modified font is a "Modified Version" and may not use a Reserved Font Name; fallback avoids the question entirely. Subsetting **inside an exported document** is a different act, treated in §5.12 (the OFL FAQ treats embedding in documents as permitted, `[confirm]` LR-07).

**SPEC-031-R-49 Font licence data for About › Fonts.** For every bundled font, About › Fonts (COM-023; SPEC-09x) MUST be able to show: family name, publisher and copyright line, licence name with the full licence text, Reserved Font Names, version, and source URL, all from the bundled-font manifest (R-02). For a system font used in an open document, the same page MAY show the name, version, copyright and licence description strings from the font's own `name` table (name IDs 0, 13, 14), labelled "as stated by the font".

**SPEC-031-R-50 Fonts that can't be shipped.** A font that can't be bundled under its licence (FB §B: "Finale fonts can't be bundled under their licence"; ENG-081, ENG-105) MUST be usable when the user has installed it in the OS, with its metadata in a SMuFL folder (R-15), subject to the same validation (R-40 to R-42, R-45). Jubelle MUST NOT download, install or copy such fonts. Help text MAY tell the user where the publisher offers them (wording reviewed for trademarks, LR-09).

**Candidate music fonts.** Black-box note: the list of fonts in current Jubelle is ENG-106 (FB §X): Leland (its default), Bravura, Petaluma, MuseJazz, Finale Maestro, Finale Broadway, Gootville, MScore/Emmentaler, Sebastian, Eugene, Leipzig.

| Font | Publisher (as stated) | Look | Licence (as published, `[confirm]` each) | Coverage expectation | Provenance and risk notes | Status in this spec |
|---|---|---|---|---|---|---|
| **Bravura** (+ Bravura Text) | Steinberg Media Technologies | engraved, traditional European | SIL OFL 1.1 | the SMuFL reference font: expected to cover the whole SMuFL range | publisher's own repository; the provisional development default (DN-07) and proposed reference font for fallback (R-28 item 4) | candidate |
| **Petaluma** (+ Petaluma Text, Petaluma Script) | Steinberg | handwritten, jazz "Real Book" style | SIL OFL 1.1 | broad, close to Bravura's `[confirm]` | publisher's own repository; a natural "Jazz handwritten look" set with its text and script fonts | candidate |
| **Leland** (+ Leland Text) | MuseScore Ltd | engraved, modern | SIL OFL 1.1 | broad `[confirm]` | current Jubelle's default (FB §B), so it gives the owner continuity of look. Published by the company that publishes MuseScore; bundling an OFL font is not using MuseScore code (DEPENDENCIES D-09), but its release, and especially its SMuFL metadata file, must come from a standalone publication of the font, not from MuseScore's source tree (R-47 item 3; DEPENDENCIES R-02 rejects "fonts' metadata extracted from MuseScore"); a reputational and provenance question for the owner (LR-07, Q-031-03) | candidate, **owner-flagged** |
| **MuseJazz** (+ MuseJazz Text) | MuseScore Ltd `[confirm]` | handwritten jazz | `[confirm]` licence | `[confirm]`; SMuFL conformance of current releases `[confirm]` | same provenance questions as Leland, more so if it is only available inside MuseScore's distribution | **owner-flagged**; not recommended until a standalone OFL release is confirmed |
| **Leipzig** | developed for the Verovio project (RISM and contributors) `[confirm]` | engraved, compact | SIL OFL 1.1 `[confirm]` | narrower than Bravura (aimed at early and common-practice music) `[confirm]` | bundled with a notation program (Verovio, LGPL) as data; take the font only from its standalone release; CLEANROOM bars Verovio *code*, not its OFL font, but record it (LR-07) | candidate (FB §B: bundled in current Jubelle after a coverage test) |
| **Sebastian** | `[confirm]` publisher | engraved | SIL OFL (FB §B) `[confirm]` version | `[confirm]` | `[confirm]` source | candidate (FB §B) |
| **Eugene** | `[confirm]` publisher | `[confirm]` | SIL OFL (FB §B) `[confirm]` | `[confirm]` | `[confirm]` source | candidate (FB §B; F1 "optionally … only if it passes the compatibility test") |
| **Gootville** | adapted from Simon Tatham's "Gonville", to the reviewer's knowledge by the MuseScore project and distributed with MuseScore `[confirm]` | engraved, LilyPond-like | `[confirm]` (Gonville's own licence is permissive `[confirm]`) | `[confirm]` | if the adaptation (glyphs or SMuFL metadata) comes from the MuseScore project, the same provenance question as Leland and possibly `DEPENDENCIES.md` R-02 ("MuseScore-derived material"); an alternative is Gonville itself from its author's own release, `[confirm]` its licence and SMuFL conformance (*0.2, R15 F-05*) | candidate, **owner-flagged** (Q-031-03) |
| **Finale Maestro**, **Finale Broadway** | MakeMusic | engraved; Broadway copyist hand | `[confirm]`: reported to have been released under the SIL OFL; but FB §B records that "Finale fonts can't be bundled under their licence" — **a conflict to resolve** (C-031-04) | `[confirm]` | trademarks in the name (LR-09) | owner question Q-031-04 |
| **Finale Jazz, Finale Ash, Finale Engraver, Finale Legacy** (the F1 wish list) | MakeMusic | jazz, copyist, engraved | per FB §B, not bundleable | — | — | **user-installed only** (R-50; ENG-081, ENG-105) |
| **Emmentaler / MScore** | LilyPond project / MuseScore | engraved | GNU GPL with a font exception, or OFL, depending on release `[confirm]`; MScore is a MuseScore derivative | — | GPL-family licences are not allowed in anything shipped (DEPENDENCIES policy 3) unless the owner and a lawyer accept the font exception; MScore is MuseScore-derived material (R-02) | **not recommended** |

**Candidate text fonts** (all expected to be SIL OFL 1.1, `[confirm]` each):

| Role | Candidates | Notes |
|---|---|---|
| serif (titles, tempo text, expression) | Source Serif 4 (Adobe), EB Garamond, Libre Baskerville, Crimson Pro, Noto Serif (Google) | engraved scores traditionally use a serif with an italic for expressions (Gould, Part I, text) |
| sans (headers, instrument names in some house styles) | Source Sans 3 (Adobe), Inter, Noto Sans | |
| handwritten (jazz look: text and chord symbols) | Petaluma Script (Steinberg) | pairs with Petaluma (R-53) |
| music text (symbols inside text) | Bravura Text, Petaluma Text, Leland Text (owner-flagged as Leland) | §5.13.3 |
| broad script coverage (lyrics in other writing systems) | Noto Sans and Noto Serif families per script | large (CJK families tens of MB each); **not proposed for bundling** by default; the OS's own fonts serve as fallback (R-92 step 6) `[owner]` Q-031-05 |
| fonts tied to a notation program (e.g. Academico, Edwin, MuseJazz Text) | — | provenance questions as for Leland; some are under licences outside the pre-approved list (e.g. the GUST Font License of the TeX Gyre fonts some are based on, `[confirm]`) |

**Trade-offs for the owner (the default music font, DN-07).**
- *Bravura:* the most complete coverage, so the fewest fallbacks and the simplest "reference font" story; it is the font of another commercial notation program's default look (Dorico, black-box), which some users recognise.
- *Leland:* continuity with the scores you made in current Jubelle; the provenance question above; coverage to be measured.
- *Petaluma:* the jazz look many big-band charts use; as a default for an all-purpose program it is unusual, but as the default of the big-band house style it may suit your charts (`[owner]` Q-031-02: one default per house style is possible, since the music font is a style setting, ENG-082).
- *Install size:* each music font is roughly 0.5–1.5 MB plus a metadata file of 1–3 MB `[confirm]`; ten fonts add about 20–40 MB to the installer.

**SPEC-031-R-51 Fonts for tests.** Fonts used only by tests (golden fonts, fuzz seeds) follow the same source rule (R-47 item 3) and are registered with the kind `not shipped` (DEPENDENCIES policy 4).

### 5.9 Font sets ("looks")
*Covers ENG-033, ENG-078, and the data behind ENG-080 and ENG-103.*

**SPEC-031-R-52 Font set data.** A **font set** MUST hold: a stable ID; a display name; category tags (engraved, handwritten, jazz); the music font reference; the music text font reference; text font references per **role** (title, subtitle, composer/arranger, tempo, expression, technique, staff and system text, rehearsal marks, chord symbols, lyrics, page furniture `[confirm]` the role list with SPEC-030's text styles); the chord-symbol convention ID to apply with it (optional); and the engraving-default policy ("use the music font's defaults", which resets user overrides of the line weights, or "keep my line weights") `[confirm]` with the owner which is expected (Q-031-06). Font sets are **application library** items (bundled and user-created), not score data; applying one changes the score's style values (SPEC-001-R-143) as one undoable edit (RB2: "each one undo step and never change notes").

**SPEC-031-R-53 Bundled font sets.** Jubelle MUST bundle at least the two looks of FB §X: **"Standard engraved look"** and **"Jazz handwritten look"**, composed of bundled fonts once the owner has chosen them (Q-031-01, Q-031-02). Proposed, for the owner's decision: engraved = the default music font + its text font + a serif text font; jazz handwritten = Petaluma + Petaluma Text + Petaluma Script for text and chord symbols + a jazz chord-symbol convention (SPEC-039) `[owner]`.

**SPEC-031-R-54 Switching back restores the look.** Applying font set A, then B, then A again MUST give a style identical to the style after the first A, provided the user changed nothing else in between, and therefore an identical layout (G3 dumps equal; SPEC-901-R-54). Applying a font set MUST NOT change notes, attachments, element overrides or layout-specific breaks (RB2; ENG-078). *Reasoning:* ENG-078 "switching back restores the original look". A font change can move items (different glyph widths); manual offsets are stored relative to computed positions (SPEC-001-R-121), so they follow; nothing is rebuilt.

**SPEC-031-R-55 Picker samples.** For each music font and each font set, the renderer MUST be able to produce **sample images** of real musical excerpts (ENG-103: "real musical excerpts"), from a fixed set of short excerpt documents shipped with Jubelle (authored for Jubelle, SPEC-906-R-47), rendered through the normal layout and display list at the picker's size, cached per (face key, excerpt version, renderer version). The excerpts MUST include, for the jazz filter, chord symbols, slashes, a fall and a doit, and a swing marking. The dialog itself is SPEC-09x (M15).

### 5.10 System fonts, resolution and matching
*Covers ENG-081, ENG-104 (precondition). SPEC-002-R-128.*

**SPEC-031-R-56 Resolution.** Each document MUST hold a **font resolution**: for every font reference it uses (R-10 roles), the face chosen by R-57, or "missing". The resolution is derived data, computed against a catalogue (R-04) and the document's style, never stored as document data (it is recorded only in the last-resolved records at save, R-116). It MUST be recomputed when the style's font settings change, when a new catalogue is published, or when a font finishes validation (R-45); a change of resolution invalidates the affected layout caches through the font hash (ARCH-R-24) and updates the font report. *(0.4, R24; SPEC-032 C-032-17.)* A recomputation that is not part of a committed transaction (a new catalogue, a font finishing validation, the system part of the catalogue arriving after open) MUST advance the document's **environment epoch** and notify the layout driver (SPEC-032-R-21), because layout otherwise sees only committed change summaries.

**SPEC-031-R-57 Matching a reference to a face.** Given a reference (family, weight w, italic flag, width, instance), the face MUST be chosen as follows:
1. candidates = the catalogue's usable faces (R-40) whose family name matches (R-09) — first among **bundled** faces; only if none, among **system** faces;
2. among the candidates, apply the style-matching steps of CSS Fonts Level 4 §5 (font-stretch, then font-style, then font-weight distance), with the request's values; for a variable face, the requested weight or width MAY be met by an instance within its axis range (R-58);
3. ties MUST be broken by: source (bundled before system), then the face's version (higher first, compared numerically on the "Version x.yyy" form, else by string), then PostScript name in Unicode code-point order, then content hash;
4. if the reference names a weight or italic the family lacks, the nearest face by step 2 is used **without synthesis**, and the font report lists "*Family* has no bold; the regular is used" — unless the text style allows synthesis (R-71).
*Reasoning:* a public, well-tested matching algorithm instead of the OS's (which differs between platforms), and a fixed tie order (SPEC-002-R-116). Bundled first: when the same family is both bundled and installed in a different version, the bundled one gives the cross-platform guarantee (SPEC-002-R-128).

**SPEC-031-R-58 Variable fonts.** A variable face (OpenType `fvar`) MAY be used; its instance MUST be fixed by the reference (named instance, or explicit axis values from the style) and becomes part of the face key (R-07). Axis values MUST be stored as 16.16 fixed-point integers. Bundled variable fonts MUST pass the acceptance test at each instance the bundled font sets use `[confirm]` whether any candidate music font is variable (none known to the author).

**SPEC-031-R-59 System fonts and determinism.** A document whose resolution uses any **system** face MUST be marked in Diagnostics as "layout depends on a system font", naming the fonts (SPEC-002-R-128). Layout with a system face MUST follow every rule of this spec (unhinted design metrics, R-101; exact conversion, R-98, R-99), so that two machines with **byte-identical** font files produce identical layout decisions (D1 given equal face keys); with different files (another font version), decisions may differ, and the font report (R-118) says so when the content hash differs from the last-resolved record (R-116). *Reasoning:* the owner's charts will use fonts such as Finale Jazz that can only be system fonts; refusing them would contradict ENG-081, while pretending they are deterministic across machines would be false.

### 5.11 Missing fonts and substitution
*Covers ENG-104 ("A missing font gives a clear notice and is never silently replaced in the saved score"); SPEC-001-R-144; SPEC-010-R-62.*

**SPEC-031-R-60 Substitute choice.** When a reference resolves to "missing", a **stand-in** face MUST be chosen for display and layout, by role:
- `music`: if the reference's last-resolved record (R-116) names a category (engraved, handwritten) and a bundled music font of that category exists, the default bundled font of that category (`[owner]` Q-031-02); else the score's music fallback font (R-30); else the reference music font;
- `music-text`: the bundled music text font paired with the stand-in music font (R-52), else the reference music font's text companion, else the in-text rule (R-78) with the stand-in music font;
- `text`: by the reference's **class hint** (R-116: serif, sans, script/handwritten, monospace, symbol) the bundled text font of that class in the active font set; else by the music font's `textFontFamily` suggestion if that family is available; else the bundled default serif `[owner]` Q-031-01. The requested weight and italic are matched within the stand-in family by R-57.
The stand-in choice MUST be deterministic (it depends only on the reference, its last-resolved record, the catalogue and the style).

**SPEC-031-R-61 The stored reference never changes.** While a stand-in is used, the document's font references, style values and runs' font overrides MUST stay as they were: saving writes the original names (SPEC-010-R-62; T-38 byte check). Only an explicit user command changes them (R-64). Recovery and journal replay never need fonts (SPEC-020-R-47, SPEC-020-R-68), so a missing font cannot affect recovery.

**SPEC-031-R-62 What the user sees on open.** When a document's resolution contains any missing font (after the catalogue is complete, R-06), Jubelle MUST show **one** notice per document (not one per font), in plain language, for example: "This score uses fonts that aren't on this computer: *Finale Jazz* (music) and *Garamond Premier* (titles). Jubelle is showing *Petaluma* and *EB Garamond* instead. Your score still asks for the original fonts, so it will look right where they are installed." with the actions **Show details** (the font report), **Choose replacements…** (R-64) and **OK**. The notice MUST NOT block opening, editing, playback or saving (SPEC-010-R-62: not damage). The notice MUST NOT use technical words (SPEC-901-R-24 deny-list; "glyph", "metadata", "SMuFL" are replaced by "symbol", "measurement file", and nothing, respectively) `[confirm]` the deny-list scope. *(SPEC-090 owns the notice's visual form.)*

**SPEC-031-R-63 Where the user sees it afterwards.** While a stand-in is active: (1) the status bar MUST show a small "Font substituted" indicator for the document, opening the font report; (2) the font settings in Style and in Properties MUST show the requested name with a "missing — showing *X*" marker; (3) exports MUST be preceded by the export notice (R-119).

**SPEC-031-R-64 Choose replacements.** The command **Choose replacements…** MUST let the user map each missing family to an available one, for this score, as **one undoable edit** that changes the style values and any run-level overrides naming that family (SPEC-001-R-073). It MUST offer "Remember for other scores" (an application preference: a substitution table consulted by R-60 before its own rules, `[owner]` Q-031-09) — a remembered mapping is still a display-only substitution for other scores; only the explicit command edits a score.

**SPEC-031-R-65 Missing music font and fallback interplay.** When the music font itself is missing, the stand-in music font is used with its own metadata, so all symbols are size-correct; the music fallback font (R-30) and glyph fallback (§5.6) apply to the stand-in as usual.

### 5.12 Fonts in exported files
*Covers ENG-113 (font side). The PDF, SVG and PNG writers are SPEC-051 (not yet written): every requirement here is `[confirm]` SPEC-051. SPEC-901-R-68 (G9) already requires "every font embedded (and subset)".*

**SPEC-031-R-66 Licence flags decide embedding.** Before embedding a face in an exported file, the writer MUST read the face's `OS/2.fsType` and apply (OpenType specification, `OS/2` table, fsType):
| fsType (bits 0–3 value, and bits 8–9) | Meaning | Rule |
|---|---|---|
| 0 | installable embedding | embed (subset unless bit 8) |
| 2 (bit 1) | restricted licence embedding | **MUST NOT** embed, and MUST NOT convert the text to outlines as a workaround `[confirm]` LR-07; see R-68 |
| 4 (bit 2) | preview and print embedding | embed (a PDF is a read-only document) |
| 8 (bit 3) | editable embedding | embed |
| bit 8 set | no subsetting | embed the **whole** font |
| bit 9 set | bitmap embedding only | treat as restricted for vector PDF and SVG (R-68) |
If more than one of bits 1–3 is set (invalid by the specification, but seen in practice), the **least restrictive** set bit applies, as the OpenType specification directs for version 3+ `OS/2` tables `[confirm]`. For a bundled font, the bundled-font manifest's licence (OFL) is also recorded; the OFL permits embedding in documents (OFL FAQ `[confirm]` LR-07), and Jubelle MUST still respect the file's fsType if it is more restrictive (it would be a publisher's mistake, reported in the acceptance test).

**SPEC-031-R-67 Subsetting.** Embedded faces MUST be **subset** to the glyphs used (plus `.notdef`) unless fsType bit 8 forbids it. The subset MUST keep the glyphs' outlines and advance widths unchanged; the PDF font name MUST carry the six-letter subset tag of ISO 32000 ("ABCDEF+PostScriptName"), with the tag **derived deterministically** from the SHA-256 of the face key and the sorted list of glyph indices (first 6 base-26 letters), so that two exports of the same snapshot give the same tags (D2, SPEC-002-R-115; SPEC-901-R-68). Subsetting a bundled OFL font inside an exported PDF does not create an installable Modified Version (R-48) `[confirm]` LR-07.

**SPEC-031-R-68 When embedding is not allowed.** If a used face may not be embedded (R-66), the export MUST stop before writing and show: "The font *Name* doesn't allow itself to be included in a PDF. You can export with *Stand-in* in its place for this file, or cancel." Choosing the stand-in makes this export (only) use the substitute of R-60 for that face, re-laid-out for the export, and lists it in the export's font report. Jubelle MUST NOT write a PDF that references a non-embedded font by name, unless the user explicitly chooses "Don't embed (the PDF will only look right on computers with this font)" in the export options `[owner]` Q-031-10. *Reasoning:* a PDF that silently depends on fonts at the reader's end breaks at the print shop; ISO 19005 (PDF/A) requires every font embedded.

**SPEC-031-R-69 Text extraction.** For text runs, the PDF MUST include a `ToUnicode` mapping from glyphs to the run's original characters (cluster-based, so ligatures map to all their characters), so that searching and copying text from the PDF works and PDF/A-2u-style conformance is possible `[confirm]` SPEC-051. For music glyphs, the mapping SHOULD map each glyph to its SMuFL code point (Private Use Area), which is harmless and lets tools identify symbols `[confirm]` SPEC-051 (an alternative is no mapping; PDF/A-2u requires one for every glyph `[confirm]`).

**SPEC-031-R-70 SVG and PNG.** SVG output MUST draw music glyphs and text as **paths** (outlines), not as `<text>` with font references, unless the user chooses "SVG with live text" (then the font family names are referenced and the font report lists them) `[confirm]` SPEC-051. Outline conversion is subject to the same fsType rule as embedding (R-66: restricted faces are not converted). PNG output is raster and uses the same faces. MusicXML export writes font **names** only (SPEC-012-R-98), never font data.

**SPEC-031-R-71 Synthetic styles.** Synthetic bold or oblique (for a family that lacks the requested style) MUST be off by default and MAY be enabled per text style ("Allow simulated bold/italic"); when enabled, it MUST use fixed, platform-independent transforms applied to the unhinted outline: oblique = shear of 12° (tan 12° as the exact rational 0.2126 `[confirm]`, applied as an affine transform with that rational), emboldening = outline offset by 2 % of the em `[confirm]`, with the advance increased by the same amount; synthesis is recorded in the font report. *(0.3, R16; SPEC-050 review R14 §3 item 4.)* Every back-end MUST draw a synthesised style identically: the shear and the outline offset are applied either to the outline before the glyph run reaches the display list, or as a glyph-run property that every back-end implements in the same way; which of the two is `[confirm]` C-031-11 with SPEC-050 (whose R-102 item 2 forbids emboldening by the renderer on its own). *Reasoning:* the OS's synthesis differs per platform; a fixed transform keeps D1.

### 5.13 The text model the engraver needs
*Covers NOT-016, ENG-034. Builds on SPEC-001-R-072 (text kinds), R-073 (runs), R-074 (rehearsal marks), R-075 (lyrics), R-077 (chord symbols), R-097 (tempo marks), SPEC-001-R-107 and SPEC-001-R-214 (swing marking). SPEC-001 owns the stored data; where this section needs a stored field SPEC-001 does not yet name, it is listed as a cross-spec item (§11) and marked `[confirm]`.*

#### 5.13.1 Runs
**SPEC-031-R-72 Run kinds.** Rendering MUST support exactly the run kinds of SPEC-001-R-073: (a) **text** (a Unicode string); (b) **music symbol** (one SMuFL glyph name, or a short sequence of names drawn as one unit, e.g. a metronome note with its dot); (c) **field token** (resolved to text at layout time, R-75). Each run's properties (bold, italic, underline, font-family override, size override, superscript/subscript, SPEC-001-R-073) override its text style's values for that run only.

**SPEC-031-R-73 Character content.** Text content MUST be handled as Unicode scalar values; unpaired surrogates and non-characters MUST NOT reach the shaper (the editing layer rejects them, SPEC-021 `[confirm]`; the reader of any file replaces them with U+FFFD and reports it; text decoded from Standard MIDI Files follows SPEC-013-R-40 first). Line breaks inside a text item MUST be stored as U+000A LINE FEED and are **mandatory breaks** (§5.16); U+2028 and U+2029 typed or imported MUST be converted to U+000A by the importer or the editing layer `[confirm]` SPEC-021, SPEC-012. Each U+000A-separated line is a bidi paragraph (UAX #9 rule P1). Stored text SHOULD be in NFC (SPEC-023 compares in NFC; `[confirm]` SPEC-021 normalises at commit); the shaper MUST NOT depend on it (HarfBuzz composes and decomposes as the font needs).

#### 5.13.2 Text styles
**SPEC-031-R-74 Text-style properties.** A text style (SPEC-001-R-073 "text styles (object)") MUST be able to hold, for rendering (each `[confirm]` SPEC-001 and SPEC-030 for the stored form):
1. **font**: a family reference (R-08) with weight and italic; an ordered **fallback family list** (R-92);
2. **size** in points (exact decimal, at least 1/100 pt resolution), and **scales with staff size** (on: the size is multiplied by the size factor of the staff the item attaches to, SPEC-001-R-120; off: absolute, e.g. title-page text);
3. **underline**; **letter spacing** (in 1/1000 em, default 0); **line spacing** (a factor of the font's line height, R-90, default 1.0);
4. **OpenType features** (a short list of four-letter tags with on/off, e.g. `liga` on, `kern` on, `smcp` off, `onum` off, `ss01`…); **language** (a BCP 47 tag, used by the shaper for localised forms; default "und");
5. **music text font** reference (R-77) and **music symbol scale** (R-78);
6. **superscript and subscript** method: "font" (use the font's `sups`/`subs` features where the font has them) or "synthetic" (scale and shift, R-79);
7. **enclosure**: none, rectangle, rounded rectangle, circle, ellipse; padding (sp or em); line thickness (default: the music font's `textEnclosureThickness`, R-35); fixed size option (all enclosures of this style share the largest size in a system, for rehearsal marks, Gould, Part I, rehearsal marks) `[confirm]` SPEC-037;
8. **alignment** in frames (left, centre, right, justified) and **paragraph direction** (auto, left-to-right, right-to-left, R-91);
9. **synthetic styles allowed** (R-71); **colour** (SPEC-001-R-005).

**SPEC-031-R-75 Field tokens.** Field tokens (SPEC-001-R-009, R-073: `{title}`, `{composer}`, `{page}`, `{part.name}`, …) MUST be resolved to text before shaping, per layout and per page, with the token's own run properties. A resolved field that is empty produces no glyphs (and an empty line in a frame collapses if it contains only empty fields `[confirm]` SPEC-035). Page-number fields are resolved after page layout; their width MUST NOT feed back into music layout (frames containing them are laid out per page in S7, ARCH §5.6) `[confirm]` SPEC-035.

**SPEC-031-R-76 Uniform scale for music glyphs.** The transform from a music glyph's font units to the page MUST be a **uniform** scale (the same factor horizontally and vertically), followed only by translation and, where an element requires it, rotation by a quantised angle or reflection (e.g. a mirrored glyph that SMuFL does not provide, if SPEC-033 requires one `[confirm]`). No code path may scale a music glyph non-uniformly. *(0.3, R16; SPEC-050 review R14 §3 item 2, SPEC-050-R-11a.)* The only exception is the closed **stretchable-glyph list**, which this specification owns. *(0.4, R24; replaces 0.3's "proposed, the SMuFL brace glyphs only, stretched vertically to a system's height `[confirm]` SPEC-030".)* Following SPEC-030-R-22 and SMuFL's recommendation that a brace be scaled proportionally, with the font's alternates `braceSmall`, `braceLarge` and `braceLarger` for large heights (SMuFL 1.3, "Staff brackets and dividers"), the list is **empty**: braces are drawn by choosing the alternate nearest in height and scaling it uniformly. The one exception is SPEC-030-R-22's fallback for a font without suitable alternates whose uniformly scaled brace would be wider than `brackets.braceMaxWidth`: then `brace` alone is on the list, drawn with sx = √sy, and a layout warning names the font. Every other music glyph is scaled uniformly. The display list records the scale as the run's integer **em size in quanta** E of R-126 together with the face's `unitsPerEm`; the rational E / unitsPerEm (quanta per font unit) is what SPEC-901-R-54's `G` line dumps as "scale (rational)" (*0.2, R15 F-02*; SPEC-050-R-06). *Reasoning:* FP1; this is the rendering half of the BUG-002 guard.

#### 5.13.3 Music symbols inside text
*Used by tempo marks, metronome marks, the swing marking's equation, chord-symbol accidentals and qualities, dynamics with text, "rit." with note values, instructions such as "♩ = ♪".*

**SPEC-031-R-77 Music text font.** A music-symbol run MUST be drawn, by preference, with the text style's **music text font** (a SMuFL font designed for text use, e.g. Bravura Text, Petaluma Text), which places symbols on the text baseline at text size by its own design `[confirm]` C-031-01. The default music text font of a style is the one paired with the score's music font in the bundled-font manifest (R-02; e.g. Bravura ↔ Bravura Text); if none is paired, R-78 applies.

**SPEC-031-R-78 In-text scaling with a music (non-text) font.** When the music-symbol run is drawn with a SMuFL **music** font (no music text font available), it MUST be scaled so that the staff space used for the symbol is `s_text = k × x-height(text face)`, where `x-height` comes from the text face's `OS/2.sxHeight` (or, if absent or zero, the outline height of the letter "x"), and `k` is the style's **music symbol scale** (default **1.0** `[confirm]` by the owner's symbol-sheet check, so that a black notehead is as tall as the text's lower-case letters); and positioned vertically so that the symbol's baseline (SMuFL registration) lies at `0.5 × x-height` above the text baseline for noteheads and note glyphs `[confirm]`, at the text baseline for other symbols. *Reasoning:* a music font at text point size would draw a notehead one quarter of the em high, visibly too small next to text; anchoring to the x-height is a typographic invariant across text faces (Bringhurst, ch. 2 on x-height).

**SPEC-031-R-127 Size of symbols drawn with a music text font.** *(0.2, R15 F-03.)* A music-symbol run drawn with a **music text font** (R-77) MUST be set at the run's resolved point size (its text style's size, R-74 item 2, and any run size override, superscript or chord-symbol level) multiplied by the style's **music symbol scale** (R-74 item 5; default 1.0 `[confirm]` by the owner's symbol-sheet check), with no other scaling, and positioned vertically by the font's own design for text use (SMuFL "text-based applications" `[confirm]` C-031-01). The em size of such a run is computed by R-126 from that point size. The same rule (point size × music symbol scale) is the `S` used by R-99 for every music-symbol run, so that two runs with the same style and scale have identical glyph sizes whatever font serves them. *Reasoning:* without a stated size, text-embedded symbols (metronome marks, the swing equation) can end up at an arbitrary size; current Jubelle's swing marking is drawn too small (BUG-014, PLY-085, black-box).

**SPEC-031-R-79 Superscripts and subscripts.** With the "font" method, the shaper's `sups`/`subs` features are applied; characters the font's feature doesn't cover fall back to the synthetic method for that cluster. The synthetic method MUST scale by the font's `OS/2.ySuperscriptYSize / unitsPerEm` (default 0.65 when absent or implausible) and shift by `ySuperscriptYOffset` (default 0.35 em) for superscripts, and by the corresponding subscript fields (defaults 0.65 and −0.15 em) for subscripts `[confirm]` defaults. Chord-symbol extensions use their own levels (R-83). The scale is uniform (R-76 applies to text too).

#### 5.13.4 Enclosures and decorations
**SPEC-031-R-80 Enclosure geometry.** An enclosure MUST be computed from the **union** of the enclosed text's ink box and a box from the text baseline to the face's cap height (`OS/2.sCapHeight`, else the outline height of "H"), so that "A" and "g" in boxes of the same style have the same height; then padded by the style's padding; a circle uses the smallest circle containing the padded box, and SHOULD use the padded box's height as diameter for a single character. Line thickness is R-74 item 7. Underlines MUST use the face's `post.underlinePosition` and `underlineThickness` (defaults −0.1 em and 0.05 em when zero) `[confirm]`.

### 5.14 Special texts
*Covers NOT-013, NOT-055, NOT-015, ENG-032, PLY-037, NOT-016. These requirements define what the text engine provides; placement and spacing belong to SPEC-037 and SPEC-039.*

#### 5.14.1 Tempo and metronome marks
**SPEC-031-R-81 Tempo marks.** A tempo mark (SPEC-001-R-097) MUST be rendered as runs: the optional text (tempo-text style, typically bold, Gould Part I on tempo marks); the metronome equation as music-symbol runs for the beat unit (SMuFL metronome-mark glyphs, range "Metronome marks": note heads with stems and flags for text, `metAugmentationDot` for dots `[confirm]` names) followed by text " = " and the number; parentheses as text when the display option asks for them. Metric modulations ("𝅘𝅥 = 𝅘𝅥.") use music-symbol runs on both sides. A beat unit with no metronome-mark glyph in any font (R-37) MUST fall back to drawing the note with notehead, stem, flag and dot glyphs of the music font as a small engraved group `[confirm]` SPEC-037. The space around "=" is the text font's U+0020 advance, overridable per style.

#### 5.14.2 The swing marking
**SPEC-031-R-82 Swing equation.** The "text plus rhythmic equation" style of the swing marking (SPEC-001-R-107, SPEC-001-R-214; PLY-037; FB §AB) MUST render "two beamed eighths = a triplet quarter and eighth" with SMuFL's glyphs for **beamed note groups in text** (the range intended for building beamed groups from text glyphs, e.g. note-with-short-stem, beam continuation and tuplet number glyphs `[confirm]` names and the range in SMuFL 1.4), in the music text font, at the same size as a tempo mark (FB §AB: "the same size as a tempo marking"): its point size MUST be that of the **tempo-text style** (the text part of a tempo mark, R-81), not a smaller metronome-equation size, sized by R-127, so that its notes match the beat-unit note of a tempo mark in the same style (BUG-014, PLY-085; *0.2, R15 F-03*); if the score has no tempo mark, the tempo-text style's size still applies; if the music text font lacks them, by the engraved-group fallback of R-81. The rendered marking MUST be a normal text item for layout and collision (it is ordinary printed text, FB §AB).

#### 5.14.3 Chord symbols
**SPEC-031-R-83 Chord-symbol runs and levels.** The renderer MUST accept a chord symbol as an ordered list of **presentation tokens** produced by the chord-symbol convention (SPEC-039): root letter; root accidental; quality; extensions; alterations (with optional parentheses or stacking); "add"/"omit"/"sus" text; bass separator and bass note with its accidental; polychord separator. Each token has a **kind** (text or music symbol) and a **level** (0 = baseline, 1 = first superscript level, 2 = stacked alteration rows `[confirm]` SPEC-039), and the text engine MUST provide, per level, a scale and baseline shift from the chord-symbol text style (defaults: level 1 at 0.70 size, raised 0.40 em of the base size `[confirm]` SPEC-039; Gould Part III on chord symbols describes the raised, smaller suffix). Accidentals and the special quality symbols (diminished circle, half-diminished slashed circle, augmented plus, major-seventh triangle, minor dash) MUST use SMuFL chord-symbol glyphs (`csym*` range `[confirm]` names) from the music text font when the style says "symbols", with fallback: (1) the music text font; (2) the music font by R-78; (3) the **text** characters U+266D ♭, U+266F ♯, U+266E ♮, U+00B0 °, U+00F8 ø, U+0394 Δ (or U+25B3), U+2212 − in the chord-symbol text font, if it covers them; (4) the ASCII spelling of the convention ("b", "#", "dim", "m7b5", "maj7", "-") — each fallback step reported. The handwritten look (ENG-033) sets the chord-symbol text style's font to the handwritten text font (R-52).

**SPEC-031-R-84 Chord-symbol metrics for alignment.** For each rendered chord symbol the engine MUST report: the ink box; the logical box; the root letter's ink box and left edge (SPEC-039 aligns chord symbols on the root's left edge or centre `[confirm]`); the baseline of level 0.

#### 5.14.4 Lyrics
**SPEC-031-R-85 Syllables.** Each lyric syllable (SPEC-001-R-075) MUST be shaped as one item with its line's lyric text style (verse, chorus and translation styles may differ, e.g. translation in italic). The engine MUST report per syllable: advance width, ink box, logical box, and the **position of each grapheme cluster** (SPEC-039 may align on the first vowel or the syllable's centre `[confirm]` SPEC-039). Lyrics MUST NOT be line-broken (§5.16). An **elision** between syllables on one note MUST be drawn with the SMuFL lyric elision glyph (`lyricsElision`, with narrow and wide variants `[confirm]` names) from the music text font when present, else U+203F ‿ UNDERTIE in the lyric font, else a drawn arc `[confirm]` SPEC-039. Hyphens and extender lines are drawn by SPEC-039 (extender thickness: `lyricLineThickness`, R-35); a typed hyphen character MUST NOT be part of a syllable's text (the syllabic type expresses it, SPEC-001-R-075).

#### 5.14.5 Dynamics and other glyph-based texts
**SPEC-031-R-86 Dynamics.** Dynamic letters (p, m, f, r, s, z, n) MUST be drawn with the music font's SMuFL dynamic glyphs, not with a text font. For a combination (e.g. "sfz", "mf"), the engine MUST use the font's single combination glyph when SMuFL defines one and the font has it (R-22), else the letter glyphs in sequence spaced by their advance widths (no shaping, R-25). Prefix and suffix words ("più", "subito", "molto", SPEC-001-R-071) are text runs in the expression text style (italic by default, Gould Part I on dynamics). Custom dynamic text uses the dynamics text style `[confirm]` SPEC-030.

**SPEC-031-R-87 Glyph-only texts.** Time-signature digits, tuplet numbers, fingering digits and string numbers, figured-bass figures, rehearsal-mark letters when the style says "music font", and bar repeats' counts MUST use the music font's SMuFL glyphs for their ranges when the element's style says so, and MUST NOT be passed through the text engine; their style option "use text font" (where SPEC-033/SPEC-037 offer one) makes them ordinary text runs `[confirm]`.

### 5.15 Shaping, script and font fallback, bidirectional text
*Covers NOT-016, APP-043. ARCHITECTURE §5.7 "all music and score text is shaped with HarfBuzz".*

#### 5.15.1 The pipeline
**SPEC-031-R-88 Itemisation.** A text item (all runs of one text attachment, frame item or syllable) MUST be turned into shaped items by this fixed pipeline:
1. resolve field tokens (R-75); represent each music-symbol run in the logical text by **U+FFFC OBJECT REPLACEMENT CHARACTER** (bidi class ON, line-break class CB) so that bidi and line breaking see it as one neutral object;
2. split into **paragraphs** at U+000A (UAX #9 P1);
3. per paragraph, compute **bidi embedding levels** (R-91);
4. split into **script runs** by the Unicode Script property (UAX #24), with Common and Inherited characters taking the script of the preceding character (or the following one at the start), and paired brackets taking the script of their opening bracket;
5. split at **run-property** boundaries (font, size, features, language, level);
6. per resulting piece, choose a **face per grapheme cluster** (UAX #29 extended grapheme clusters) by the fallback list (R-92) and split where the face changes;
7. shape each piece with the shaper (R-89);
8. lay out lines (§5.16), then reorder each line visually (UAX #9 L2) by levels; music-symbol objects are placed at their U+FFFC positions.
*Reasoning:* each step is a published algorithm or a fixed rule, and the order is the one shaping engines require (direction and script must be uniform within a shaped piece).

**SPEC-031-R-89 Shaping.** Each piece MUST be shaped with HarfBuzz (D-08) with: the font's scale set to its `unitsPerEm` (so that every output advance and offset is an **integer in font units**); **no hinting**; the piece's direction, script and language; the style's features plus HarfBuzz's defaults for the script; and HarfBuzz's **own** Unicode functions and its own OpenType implementation (not a platform shaper such as DirectWrite or Core Text). HarfBuzz's own Unicode functions are required because they are pinned together with HarfBuzz and are identical on both platforms (D1); this requirement **does not decide DN-24** (ICU), which stays open with the owner (*0.2, R15 F-07*). The output for the piece is (glyph index, cluster, x advance, y advance, x offset, y offset) in font units. *Reasoning:* integer outputs in font units, from the same library version on every platform, give D1 shaping (§5.20).

**SPEC-031-R-90 Line metrics.** A face's line metrics (ascender, descender, line gap) MUST be taken from `OS/2` typographic values when `fsSelection` bit 7 (USE_TYPO_METRICS) is set, else from `hhea`, in font units; never from the OS. The line height of a line is the maximum over its pieces of (ascender − descender + line gap) × the piece's scale, times the style's line spacing.

#### 5.15.2 Bidirectional text
**SPEC-031-R-91 Bidi.** Bidirectional reordering MUST implement **UAX #9** (the Unicode Bidirectional Algorithm) at the Unicode version of the pinned shaping library's tables, including paired brackets (rule N0) and isolates, with the paragraph level taken from the style's paragraph direction (R-74 item 8; "auto" = rule P2/P3, first strong character, default left-to-right). Explicit directional formatting characters typed by the user MUST be honoured and MUST NOT be drawn. *Reasoning:* lyrics or titles in Hebrew or Arabic, or a left-to-right score with a right-to-left word, must not come out in the wrong order; HarfBuzz needs direction per piece anyway. ARCHITECTURE §8.10 says "Right-to-left is not planned" for the **interface**; for **score text**, the owner is asked whether right-to-left lyrics and text are needed and when (`[owner]` Q-031-05). Until answered, this requirement is a **SHOULD for M05** and a MUST before any release that claims support for right-to-left lyrics.

#### 5.15.3 Font fallback per character
**SPEC-031-R-92 Fallback list.** For each grapheme cluster, the face MUST be the first in this list that covers **every** code point of the cluster (default-ignorable code points and variation selectors excepted; a cluster with a variation selector prefers a face that maps the sequence in a format-14 `cmap` subtable):
1. the run's font (R-72 override, else the style's font);
2. the style's fallback family list, in order;
3. for characters of the Miscellaneous Symbols musical characters (U+2669–U+266F) and the Musical Symbols block: the style's music text font;
4. the active font set's text fonts for the same role;
5. the bundled fallback text fonts, in the bundled-font manifest's order;
6. if the preference **"Use fonts installed on this computer for characters Jubelle's fonts lack"** is on (default **on** `[owner]` Q-031-05), a **fixed list per script** of system families defined in Jubelle's data, per OS (e.g. for Han, Hiragana and Hangul: a list of common OS-supplied CJK families on Windows and on macOS `[confirm]` the lists), never the OS's own fallback mechanism;
7. none: the face of step 1 draws its `.notdef` glyph (an empty box) and the cluster is listed in the font report ("2 characters in the lyrics could not be shown").
Coverage MUST be decided from the faces' `cmap` tables only. Using step 6 marks the document as depending on a system font (R-59). *Reasoning:* a deterministic, documented list instead of the OS's fallback (FP6), with the system's fonts available for scripts Jubelle doesn't bundle.

### 5.16 Line breaking in text frames and multi-line text
*Covers NOT-016 (frame text), ENG-034.*

**SPEC-031-R-93 Where text wraps.** Text MUST wrap automatically only where the item has a **width**: frame text in a frame with a width (title pages, SPEC-001 §5.13.8), and text items whose style or override sets a maximum width ("wrap at" a number of sp or mm) `[confirm]` SPEC-001 field. All other text (staff text, expressions, tempo marks, rehearsal marks, chord symbols, lyrics, the swing marking) MUST break only at stored U+000A.

**SPEC-031-R-94 Break opportunities.** Break opportunities MUST follow **UAX #14** (default line-breaking rules, at the pinned Unicode version), with these tailorings: no break immediately before or after a music-symbol object (U+FFFC) when the neighbour is a digit or "=" (so "♩ = 120" stays together), and no break inside a field token's result if it is a page number. U+00AD SOFT HYPHEN is a break opportunity that shows a hyphen when taken. U+00A0 and U+202F are non-breaking. There is **no automatic hyphenation** (`[owner]` Q-031-11 whether title-page or instruction text ever needs it).

**SPEC-031-R-95 Algorithm.** Lines MUST be formed by **first-fit** (greedy): each line takes the longest prefix of break opportunities whose width (sum of advances in quanta, trailing white space excluded) does not exceed the available width; a single unbreakable segment wider than the width is broken at grapheme-cluster boundaries (emergency break) and the item is listed in the layout warnings ("text doesn't fit its frame"). A style MAY select **total-fit** (Knuth and Plass 1981) for justified frame text, with fixed costs defined in SPEC-037 `[confirm]`. *Reasoning:* score text is short; first-fit is predictable and stable under editing (typing at the end never moves earlier line ends), which matches the owner's preference for stability in music layout (DN-20 is about systems, not text, but the same instinct applies `[owner]` if he prefers otherwise).

**SPEC-031-R-96 Alignment and justification.** Lines are aligned left, centre, right (mirrored for right-to-left paragraphs when the alignment is "start"/"end" `[confirm]`) or justified; justification MUST stretch only inter-word spaces (U+0020, U+00A0) equally, never letter spacing, and the last line of a paragraph is aligned "start". Widths, stretches and positions are computed in quanta with remainder distribution from left to right (a fixed rule, SPEC-002-R-119).

### 5.17 Measurement: units, conversion, quantisation
*Covers ENG-001, BUG-002. Refines ARCH-R-26 and SPEC-002-R-118, SPEC-002-R-119. The layout quantum is fixed by SPEC-032 `[confirm]`; this section is written for 1/1024 sp and works for any quantum of the form 1/2ⁿ sp.*

**SPEC-031-R-97 Units.** The text and font layer MUST use these units, and no others, in its interfaces:
| Unit | Used for | Exact relation |
|---|---|---|
| font unit (fu) | everything read from a font: outlines, advances, shaping output | integers; `unitsPerEm` fu = 1 em |
| staff space (sp) | music layout; SMuFL metadata | for a SMuFL music font: 1 em = 4 sp |
| point (pt) | text sizes in styles | 1 pt = 25.4/72 mm exactly |
| millimetre (mm) | staff sizes and page geometry (SPEC-035) | — |
| quantum (q) | every value layout compares or stores in the display list | 1 q = 1/1024 sp of the layout's default (reference) staff space (SPEC-032-R-01; *0.4, R24*) |
Staff sizes and text sizes MUST be held as **exact rationals** (in practice: integers in 1/1000 mm for staff heights and 1/100 pt for text sizes, `[confirm]` SPEC-001 and SPEC-030 for the stored form), so that every conversion below is exact until the single rounding step (R-100).

**SPEC-031-R-98 Music glyph conversion.** For a music glyph drawn on a staff whose staff space is `f` times the layout's default staff space (`f` an exact rational: the staff's size factor, cue or grace scale, SPEC-001-R-120), a font-unit value `v` MUST convert to quanta by R-126 with the em size `E = round(4096 × f)`: `q(v) = round(v × E / unitsPerEm)`, computed in exact integer (or 128-bit, or rational) arithmetic, with the rounding of R-100. Metadata values in sp convert as `q(m) = round(m × E / 4)` from their exact rational (R-19). *(0.2, R15 F-02: 0.1 used the exact `f` here while SPEC-050-R-06 draws with the rounded em size, so metrics and ink used two different scales.)*

**SPEC-031-R-99 Text conversion.** For a text face at size `S` pt (after "scales with staff size", R-74 item 2, and any superscript or in-text scale, R-78, R-79, R-83) in a layout whose default staff space is `D` pt (`D` = staff height in mm ÷ 4 × 72 / 25.4, exact rational), a font-unit value `v` MUST convert by R-126 with the em size `E = round(S × 1024 / D)`: `q(v) = round(v × E / unitsPerEm)`, exactly as in R-98.

**SPEC-031-R-100 One rounding, defined.** Rounding to quanta MUST be **round half to even** of the exact rational, applied **once** per value at the point where a value leaves the text layer (SPEC-002-R-119). Positions within a shaped run MUST be accumulated in integer font units (pen position = sum of advances and offsets in fu) and each glyph's position converted from its accumulated fu value, never by summing rounded quanta. *Reasoning:* summing rounded per-glyph advances lets errors grow with run length (a 40-character title could drift by 20 q); converting the exact accumulated value bounds the error at half a quantum for every glyph.

**SPEC-031-R-101 Unhinted design metrics only.** Every metric that feeds layout (advances, bounding boxes, outlines for collision, line metrics, shaping positions) MUST be taken from the font's **unhinted** design data in font units (FreeType: load without scaling and without hinting; HarfBuzz: scale = upem, no hinting `[confirm]` the API names against the pinned versions). Hinting MUST NOT change any position or advance. Music glyphs and printed score text MUST be rasterised **unhinted** on screen and in every raster output, at every size (hinting at small sizes distorts their proportions, which looks like "squished" symbols at low zoom), as SPEC-050-R-102 also requires; interface text on annotation layers and overlays follows SPEC-050 and SPEC-091 (*0.2, R15 F-02: 0.1 said SHOULD and allowed hinted score text*). Bitmap strikes embedded in fonts (`EBDT`/`CBDT`/`sbix`) MUST NOT be used for music glyphs.

**SPEC-031-R-102 Page and display coordinates.** The metrics interface (§5.18) MUST return values in quanta in **page orientation** (x right, y down), the single place where SMuFL's y-up values are negated (R-19). Rotation of glyphs (e.g. vertical text in brackets `[confirm]` SPEC-037) MUST use quantised angles and exact or self-implemented trigonometry (SPEC-002-R-118), never the platform maths library.

**SPEC-031-R-126 One scale per glyph run.** *(0.2, R15 F-02.)* For each (face, size) used, the text and font layer MUST compute the **em size in quanta** `E` once: `E = round(4096 × f)` for a music glyph on a staff of size factor `f` (R-98; SPEC-050-R-06), and `E = round(S × 1024 / D)` for a text run or a music-symbol run of point size `S` (R-99, R-127), each by the rounding of R-100, from exact rationals. `E` MUST be the **only** scale used for that run, both for every metric this layer returns (font-unit values `q(v) = round(v × E / unitsPerEm)`; SMuFL metadata values in sp `q(m) = round(m × E / 4)`) and for the glyph run's em size in the display list (SPEC-050-R-06, R-11 item 2). No metric MAY be converted with the unrounded factor. `E` MUST be ≥ 1. *Reasoning:* the scale is the one quantity rounded once; every value derived from it is then rounded once more as a distinct value, and the box layout uses and the ink the renderer draws come from the same scale, so they agree within half a quantum per edge whatever the glyph's size. SPEC-050 (review R14) is asked to confirm that its R-06 computes `E` exactly so.

### 5.18 The metrics interface to layout
*Coordinates with SPEC-030 to SPEC-035, SPEC-037 to SPEC-039 `[confirm]` (not yet written). ARCHITECTURE §5.6 stage S1 "glyphs from SMuFL metadata … with exact outlines".*

**SPEC-031-R-103 Glyph metrics.** For a glyph handle (R-21) and a size factor `f`, the interface MUST provide, in quanta (R-98, R-102): the bounding box (metadata or outline, R-31); the advance width; every named anchor (metadata or derived, R-33) with its provenance; the cut-outs as up to four rectangles subtracted from the box; and the engraving defaults in effect for the score (R-35) in quanta.

**SPEC-031-R-104 Outlines for collision and hit testing.** For any glyph and any shaped run, the interface MUST provide the **outline** as closed paths of line, quadratic and cubic segments with integer control points in quanta (converted per point by R-98/R-99), suitable for exact-outline collision checking (FB §AA "using exact outlines"; ENG-046) and hit testing (SPEC-050). It SHOULD also provide a **skyline**: the top and bottom profile of the ink as piecewise-constant functions sampled at 1/8 sp columns (adopted by SPEC-035 for S5 and used by SPEC-034-R-30; `[confirm]` with SPEC-038), computed from the outline by an exact, documented rasterisation of the profile (not by the screen rasteriser). *(0.4, R24; review R18 m3.)* Each column's value MUST be the **extreme** of the ink over the whole column (the highest top and the lowest bottom anywhere in it), not a sample at one x, so that the skyline never lies inside the ink and spacing and stacking built on it are conservative. *Reasoning:* the skyline is the usual compact representation for spacing and vertical stacking; computing it ourselves keeps it D1.

**SPEC-031-R-105 Text metrics.** For a laid-out text item the interface MUST provide: per line, the baseline position, the line's ascent and descent (R-90), the logical box and the ink box; per item, the union boxes; the glyph positions (for the display list's `T` primitive, SPEC-901-R-54, "the SHA-256 of the shaped glyph sequence and advances"); per run, its range and boxes (so that SPEC-039 can find a chord symbol's root letter, R-84); and the face key of each shaped piece.

**SPEC-031-R-106 Carets and hit testing inside text.** For editing (SPEC-021-R-155), the interface MUST map between character offsets and visual caret positions at grapheme-cluster boundaries (UAX #29), in both directions, including the split caret at a bidi level change (UAX #9 visual ordering), and MUST map a point to the nearest cluster boundary. A music-symbol run is one cluster.

**SPEC-031-R-129 Services to the display list.** *(0.2, R15 F-08; SPEC-050 C-050-01.)* The layer MUST provide to SPEC-050:
1. the **outline** of (face key, glyph index) in **font units** (closed paths of line, quadratic and cubic segments with integer coordinates), with the face's `unitsPerEm` and the glyph's outline box (R-32), so that back-ends scale it by the run's em size (R-126) and SPEC-050-R-36 derives conservative boxes;
2. a **reverse name lookup** (face key, glyph index) → SMuFL glyph name, for dumps and Diagnostics, by a fixed rule: among the names that R-22 would resolve to this glyph in this face, the one from the lowest-numbered step of R-22 (set entry, ligature, optional glyph, standard code point, alternate code point) wins, then the one with the lowest code point, then the name first in code-point order; "none" if no name maps to it;
3. the **face key** of every glyph run, including explicit axis values of a variation instance (R-07). SPEC-050-R-11 item 1 names only a named instance: SPEC-050 is asked to carry explicit axis values, or this layer limits instances in display lists to named ones `[confirm]` SPEC-050.
All three are D1 (R-111).

### 5.19 Caching
*Covers PB-133 (font caches), ARCH-R-24 (font hash in layout cache keys); SPEC-002-R-30.*

**SPEC-031-R-107 Face objects.** A loaded face (font file mapping, parsed tables, SMuFL metadata in rational form, the name → glyph table of R-26, validation results) MUST be an **immutable object shared by handle** across documents and threads (SPEC-002-R-30), created once per face key per process, and released by the reclaimer when no catalogue and no document references it.

**SPEC-031-R-108 Shaped-run cache.** Shaping results MUST be cached under the key (face key, the piece's text as UTF-8 bytes, direction, script, language, the sorted feature list, letter spacing). Because shaping is done at `unitsPerEm` scale (R-89), the cached result is **size-independent**: one entry serves every size and zoom. Glyph metrics and outlines MUST be cached per (face key, glyph index) in font units, and converted per size on use (R-98, R-99) or cached per (face key, glyph index, `f`) in quanta.

**SPEC-031-R-109 Caches are invisible.** Every cache in this spec MUST be semantically invisible: results with a cold cache, a warm cache, a full cache under eviction and with caching disabled MUST be identical (a property test, T-031-20). Cache keys MUST contain everything the result depends on, including the shaping library's version and this layer's own algorithm version for persistent caches.

**SPEC-031-R-110 Bounded memory.** The shaped-run and per-size glyph caches MUST be bounded (LRU or CLOCK) and registered with the memory governor (SPEC-002 §5.12); the proposed budget is **32 MB** in total for text caches, within the idle footprint PB-110 `[confirm]` SPEC-900. Persistent caches (catalogue, validation results, picker sample images) live in the user's cache folder, are bounded (proposed 64 MB) and are rebuildable (R-05).

### 5.20 Determinism and cross-platform behaviour
*SPEC-002-R-115 (classes D1, D2), SPEC-002-R-116, SPEC-002-R-118 to SPEC-002-R-120, SPEC-002-R-128; SPEC-901-R-31, SPEC-901-R-72; BENCH-T §3.3.*

**SPEC-031-R-111 Classes of this spec's outputs.** For the same inputs (SPEC-002-R-115: the same snapshot, settings, **font files** and seeds):
| Output | Class |
|---|---|
| font catalogue contents and resolution (which face serves each reference), given the same set of font files | D1 |
| validation and coverage results of a face | D1 |
| glyph lookups and fallback decisions | D1 |
| metrics in quanta, outlines in quanta, skylines | D1 |
| shaping output (glyph indices, clusters, positions in fu), itemisation, bidi levels, line breaks in text | D1 |
| the text and glyph primitives of the display list (G3) | D1 |
| rasterised glyphs and text (screen tiles, PNG) | D2 (cross-platform within SPEC-901-R-72) |
| PDF font programs (subsets) and their tags | D2 (SPEC-901-R-68) `[confirm]` whether D1 is achievable, since the subsetter is our pinned library on both platforms |
The catalogue's **system** part differs by machine; D1 is stated for equal font files (SPEC-002-R-128: documents using system fonts are marked and excluded from the cross-platform golden guarantee). Goldens and benchmarks use **bundled fonts only** (SPEC-900-R-08 item 8).

**SPEC-031-R-112 Same libraries on both platforms.** The shaping library, the font-parsing library, the bidi and line-breaking implementations and the subsetter MUST be the **same pinned source versions**, built from source for Windows and macOS with the floating-point rules of SPEC-002-R-118 applied to our code (and, where they compute values that feed layout, verified by the D1 cross-platform comparison, SPEC-901-R-31). Platform text APIs (DirectWrite, Core Text, Uniscribe) MUST NOT be used for any value that feeds layout or export; they MAY be used by the UI toolkit for interface text.

**SPEC-031-R-113 No dependence on the environment.** Font resolution, fallback and shaping MUST NOT depend on the user's locale, interface language, OS version, screen resolution or the order in which the OS lists fonts (SPEC-002-R-120); the catalogue is sorted by (source, primary family name in code-point order, subfamily, PostScript name, content hash) before any choice is made.

### 5.21 What the score file records about fonts, and reporting on open
*Covers ENG-104, ENG-078; SPEC-001-R-143, SPEC-001-R-144; SPEC-010-R-28, SPEC-010-R-62, T-38; SPEC-012-R-97, SPEC-012-R-98.*

**SPEC-031-R-114 Stored font settings.** The score MUST store font choices only as font references (R-08) inside its style and text styles (SPEC-001-R-143, written in full, SPEC-010-R-28), inside run-level overrides (SPEC-001-R-073), and in the music fallback font setting (R-30). The style setting values MUST be exactly what the user chose; resolution, substitution and fallback never write to them (R-38, R-61).

**SPEC-031-R-115 No font data in the native file (for now).** The native file MUST NOT contain font files. *Reasoning:* the fonts' licences then never travel with scores the user shares; bundled fonts exist on every Jubelle installation. Embedding OFL fonts that a score uses (to open correctly on another computer) is a possible later feature `[owner]` Q-031-12, which would need a SPEC-010 part and an fsType check (R-66).

**SPEC-031-R-116 Last-resolved records.** At each save, the file MUST record, for every font reference the document uses, a **last-resolved record**: the reference's family as requested; its roles (R-10); its **class hint** (serif, sans, script or handwritten, monospace, symbol, music, music text: from the face's `OS/2` panose family class, `sFamilyClass`, the bundled manifest's tags, or the SMuFL status, by a fixed rule `[confirm]`); its **category** for music fonts (engraved, handwritten, jazz, from the manifest, else none); and, if the reference resolved to a face, that face's family and subfamily names, PostScript name, version string, the first 16 hexadecimal digits of its content hash, its source (bundled or system), and for music fonts the metadata's `fontVersion` and SMuFL coverage class. If the reference was **missing** at save time, the previous record MUST be kept unchanged (never replaced by the stand-in's details). These records MUST be treated like **save stamps**: written at save, outside the undo history, and excluded from the canonical comparison form (SPEC-002-R-185; SPEC-010 §5.3.3) `[confirm]` SPEC-010 and SPEC-002 (cross-spec item X-031-03), because they describe the computer that saved the file, not the music. *Reasoning:* the class hint lets another computer choose a sensible stand-in (R-60); the version and hash let Jubelle say "this score was laid out with a different version of *Font*" instead of leaving the user puzzled by moved systems.

**SPEC-031-R-117 Reading the records.** On open, the records MUST be used only for: choosing stand-ins (R-60), wording the font report, and detecting a version or content difference (R-118). They MUST NOT select a different face than R-57 would.

**SPEC-031-R-118 The font report.** Each open document MUST have a font report, recomputed with the resolution (R-56), listing in plain language:
1. missing fonts, their roles and the stand-ins used (R-60);
2. fonts whose installed version or content differs from the last-resolved record ("*Font* here is version 2.1; the score was last saved with version 2.0; spacing may differ slightly");
3. symbols drawn from a fallback music font or not drawn at all (R-28, R-39), with counts and musical locations (bar numbers, instrument names);
4. characters no font could draw (R-92 item 7);
5. simulated bold or italic (R-71); system fonts used for D1-sensitive layout (R-59);
6. faces used with warnings from validation (version mismatch of metadata, R-16; replaced boxes, R-41 item 2).
The report is shown by the notice of R-62 (only items 1 and, if any, 3 trigger the notice on open; the rest are visible in the report and in Diagnostics), from the status-bar indicator (R-63) and before export (R-119). The report MUST NOT contain file paths (SPEC-002-R-102 for logs; the same rule for this UI).

**SPEC-031-R-119 Export notice.** Before a PDF, SVG, PNG, print or video export, if the font report has items 1, 3 or 4, or any face cannot be embedded (R-68), Jubelle MUST show one notice summarising them with **Export anyway**, **Show details** and **Cancel**, with a "Don't ask again for this score" option that is remembered per document session only `[owner]` Q-031-10. The PDF check record (SPEC-901-R-68 G9) lists any substituted or system font used.

**SPEC-031-R-120 MusicXML.** Import and export of fonts follow SPEC-012-R-97 and SPEC-012-R-98, with these clarifications: (1) on import, a `music-font` that is not an available, accepted SMuFL music font MUST NOT become the score's music font; the import report says which font the file asked for, and the score keeps the default `[confirm]` SPEC-012 (that requirement already says this); a missing **text** font (`word-font`, `lyric-font`, credit fonts) IS stored as requested and reported, like a missing font on open (R-61, R-62); (2) on export, family names are written as stored (requested names, not stand-ins).

### 5.22 Robustness against damaged or hostile font files
*SPEC-002-R-130 (untrusted input limits), SPEC-002-R-105 (third-party messages); SPEC-901-R-83 to SPEC-901-R-86 (fuzzing).*

**SPEC-031-R-121 Limits.** Before parsing, the font layer MUST enforce: file size ≤ 128 MB for system fonts and ≤ 16 MB for metadata files `[confirm]` (large CJK collections approach 100 MB); faces per collection ≤ 256; glyphs per face ≤ 65 535 (OpenType's own limit); points per glyph ≤ 65 535; composite-glyph nesting ≤ 8; shaping input per piece ≤ 32 768 code points (longer text is split at the nearest break opportunity before shaping, never truncated); total shaping operations per piece bounded by the shaping library's own limits (enabled, not disabled). Exceeding a limit is an expected failure: the face is rejected with a plain reason, never a crash or a hang.

**SPEC-031-R-122 Isolation of first contact.** The first parse (V0) of a **system** font file not seen before (by content hash) SHOULD run in a short-lived **helper process** with the limits above, so that a crash in a font library on a hostile or damaged file cannot end the user's session; a file that crashes or exceeds a time limit (2 s `[confirm]`) MUST be **quarantined** by content hash (never loaded in the main process), listed in Diagnostics, and re-tried only when Jubelle's version changes `[confirm]` ARCHITECTURE (helper processes exist for plug-ins, ARCH §5.9). Bundled fonts are verified by hash (R-02) and need no isolation.

**SPEC-031-R-123 Library messages.** Messages from the font and shaping libraries MUST pass through the redaction of SPEC-002-R-105 before logging (they can contain font names from user files, which are user data under SPEC-002-R-102 `[confirm]`).

### 5.23 Libraries and dependencies
*`DEPENDENCIES.md` D-07, D-08, D-31, D-06, DN-24; ARCHITECTURE §12.4.*

**SPEC-031-R-124 Libraries used.** The font and text layer MUST use only registered dependencies:
| Need | Library | Register | Notes |
|---|---|---|---|
| font parsing, outlines, unhinted metrics, rasterisation | **FreeType** | D-07 (FTL chosen, which needs a credit in the documentation) | or Skia's own font back-end where it uses FreeType underneath `[confirm]` SPEC-050 |
| shaping | **HarfBuzz** | D-08 ("Old MIT") | built with its own Unicode functions; without platform shaper back-ends for layout (R-112) |
| PDF subsetting and embedding | the PDF back-end of **Skia** (D-31) or HarfBuzz's subsetter (part of D-08) `[confirm]` SPEC-051 | D-31 / D-08 | the subset tag rule (R-67) may need our own control of the tag `[confirm]` |
| JSON (SMuFL metadata, manifest) | nlohmann/json (D-06) or another registered parser | D-06 | strict mode, limits of R-17 |
| hashing (SHA-256) | the implementation's chosen registered crypto library (D-23 candidates) or our own from FIPS 180-4 | D-23 `[confirm]` | |

**SPEC-031-R-125 New candidates (owner and register).** The following needs are **not** covered by a registered dependency; each option MUST be registered by the coordinator before use, and the choice is `[owner]` Q-031-13:
| Need | Options | Licence (as published, `[confirm]`) | Remarks |
|---|---|---|---|
| UAX #9 bidi | (a) **SheenBidi**; (b) our own implementation from UAX #9; (c) FriBidi | (a) Apache-2.0 (pre-approved family); (b) ours, but the bidi property tables come from the Unicode Character Database (Unicode License v3, not pre-approved, DN-24); (c) LGPL-2.1 (owner approval, dynamic linking; not recommended) | (a) is small and conformance-tested against Unicode's test files `[confirm]` |
| UAX #14 line breaking and UAX #29 grapheme clusters | (a) **libunibreak**; (b) **libgrapheme**; (c) our own from the UAX texts | (a) zlib `[confirm]`; (b) ISC `[confirm]`; (c) tables from the Unicode Character Database (Unicode License v3, DN-24) | each library embeds tables derived from Unicode data; whether that brings the Unicode licence's notice duty with it is `[confirm]` LR (new) |
| ICU | — | Unicode License v3 | **not proposed** (DN-24: avoid unless a need is shown; the needs above are met without it) |
*Reasoning:* every option in (a) or (b) uses a licence on the pre-approved list; the Unicode data licence is permissive but not on the list, and it applies to any table generated from the Unicode Character Database, whether we generate it or a library does, so the owner should decide once (DN-24 extended).

**SPEC-031-R-128 Skia's text stack is not used.** *(0.2, R15 F-07.)* If Skia (D-31) is adopted for rendering, it MUST be used only to draw glyph outlines and paths supplied by this layer (R-129) and to write the font programs SPEC-051 embeds. Its own text-layout, shaping and Unicode modules (paragraph layout, shaper and Unicode-property modules) MUST NOT be used for score text, and MUST NOT be linked into the product unless the owner approves under DN-24 `[owner]` Q-031-13. *Reasoning:* they would be a second shaping, bidi and line-breaking path whose results could differ from this layer's (R-112), and they can bring ICU in, which DN-24 leaves for the owner.

---

## 6. Invariants

- **SPEC-031-INV-01 Stored references are the user's.** No resolution, substitution, fallback, open, save, recovery, import of fonts into the catalogue or export changes any font reference, style font setting or run-level font override in the document. Only an explicit, undoable user edit (R-64, a font set, a Style change) does (R-38, R-61, R-114).
- **SPEC-031-INV-02 Glyph primitives are resolvable.** Every glyph in a display list names a face key present in the catalogue the layout used and a glyph index below that face's `numGlyphs`.
- **SPEC-031-INV-03 Uniform scale.** Every music-glyph primitive's transform has equal horizontal and vertical scale (one rational), possibly with a quantised rotation or a reflection (R-76).
- **SPEC-031-INV-04 Nothing borrowed silently.** Every glyph drawn from a face other than the score's resolved music font (or the style's music text font, for symbols in text) appears in the font report; every missing-glyph marker and every `.notdef` cluster appears in it (R-28, R-39, R-92, R-118).
- **SPEC-031-INV-05 Functional metrics.** Every value this layer returns to layout is a function of (face keys, the text and its runs, the style values, the quantum, the pinned library versions) only (R-109, R-111, R-113).
- **SPEC-031-INV-06 Music fonts are validated.** A face used as a score's music font, music fallback font or music text font has passed V0–V3, and V4 at "accepted" or "accepted with gaps" (or, for music fonts without metadata, the user has explicitly enabled them, R-36).
- **SPEC-031-INV-07 Bundled fonts are intact.** No bundled face is used whose file hash differs from the manifest (R-02).
- **SPEC-031-INV-08 Exports carry their fonts.** A PDF export embeds every face it uses, unless the user chose "Don't embed" for that export; no face whose fsType forbids embedding is embedded or converted to outlines (R-66 to R-68, R-70).
- **SPEC-031-INV-09 Missing stays missing in the record.** For a reference that was missing at save time, the saved last-resolved record equals the one read when the file was opened (R-116).
- **SPEC-031-INV-10 Font switching is reversible.** Applying font sets A, B, A (with no other change) yields a style equal to the style after the first A (R-54).

## 7. Operations and behaviours

### 7.1 Start-up
1. The bundled-font manifest is read (signature-checked with the installation). Bundled faces are registered in the catalogue without opening the files; each file's hash is verified when the face is first loaded (R-02).
2. The persisted catalogue cache is read; the system part is rebuilt in the background (R-05, R-06); new system files get V0 in a helper process (R-122).
3. Validation of newly seen system music fonts runs in the background (R-45).
4. Documents opened meanwhile resolve against the bundled part first and re-resolve when the full catalogue is published, without a premature "missing" notice (R-06, R-56).

### 7.2 Opening a score
1. The model loads (SPEC-010); fonts are not needed to load or to recover (SPEC-020-R-68).
2. The resolution is computed (R-56, R-57); missing references get stand-ins (R-60); validation of a not-yet-checked system font is awaited for that font only (R-45).
3. Layout runs with the resolved faces. The font report is built (R-118).
4. If the report has missing fonts or borrowed/missing symbols, one notice appears (R-62) and the status-bar indicator stays (R-63).

### 7.3 Changing fonts
- **Music font in Style, or applying a font set:** one undoable edit of style values (R-52, R-54); the resolution is recomputed; layout caches keyed by the font hash are invalidated (ARCH-R-24); the first visible page is re-laid out first (ARCH-R-25; target P-031-08). Engraving defaults follow the new font unless the user set them (R-35).
- **Choose replacements…:** one undoable edit (R-64).
- **A font is installed or removed while Jubelle runs:** the catalogue is refreshed (R-06); documents re-resolve; a document whose missing font has appeared lays out with it and its notice is withdrawn; a document whose font disappeared gets a stand-in and a notice.

### 7.4 Exporting
1. The export's font set is the document's resolution (or, for faces that may not be embedded and whose substitution the user accepted, the stand-in, R-68).
2. If the font report requires it, the export notice appears (R-119).
3. The writer embeds subsets per R-66, R-67 and writes `ToUnicode` per R-69 `[confirm]` SPEC-051.

### 7.5 Messages
All messages follow SPEC-002-R-85 (plain language, no codes on screen; a code behind "Details"). Proposed wording (final wording SPEC-090):
| Code | When | Message |
|---|---|---|
| `E-FONT-MISSING` | open, missing font(s) | R-62's notice |
| `W-FONT-VERSION` | installed version differs from the record | "*Font* on this computer is a different version from the one this score was last saved with. Spacing may differ slightly." (report only) |
| `W-GLYPH-BORROWED` | fallback glyphs used | "*Font* has no *jazz turn* symbol. Jubelle is using the one from *Bravura*." (report; notice on open only if in tier 1 or 2) |
| `W-GLYPH-MISSING` | no font has a symbol | "No available music font has the symbol *name* (bar 12, Trumpet 1). It is marked on screen and left out of exports." |
| `E-FONT-DAMAGED` | V0 fails, or bundled hash mismatch | "The font *Name* is damaged and can't be used." (bundled: "… Please reinstall Jubelle.") |
| `E-FONT-NOT-SMUFL` | V2/V3 fails for a music font | "*Name* can't be used as a music font: its symbols aren't drawn at the standard size" / "its measurement file doesn't match the font" / "it has no measurement file". |
| `E-FONT-NO-EMBED` | R-68 | R-68's message |
| `W-TEXT-NOT-SHOWN` | `.notdef` clusters | "*n* characters in this score can't be shown with the available fonts." |
| `W-TEXT-OVERFLOW` | emergency break | "Some text doesn't fit its frame." |

---

## 8. Performance and quality targets

Measured under SPEC-900's conditions (reference machines RM-W and RM-M, SPEC-900-R-08, bundled fonts only unless stated). Each target is proposed as a new SPEC-900 budget row `[confirm]` SPEC-900 (cross-spec item X-031-05). "MUST" targets gate milestone M05; "SHOULD" targets are reported.

| ID | What | Document / condition | Statistic | MUST | SHOULD |
|---|---|---|---|---|---|
| P-031-01 | Bundled part of the catalogue ready (manifest read, faces registered, no file hashing) | WARM | median | ≤ 20 ms | ≤ 10 ms |
| P-031-02 | First load of a bundled music font: file mapped, hash verified, metadata parsed into rationals, name table built | WARM | median / p95 | ≤ 60 ms / ≤ 120 ms | ≤ 30 ms |
| P-031-03 | System catalogue from the persistent cache, 500 faces | WARM, background | median | ≤ 200 ms; UI thread never blocked > 16.7 ms | ≤ 100 ms |
| P-031-04 | System catalogue first scan, 500 faces, no cache (V0 in helper processes) | FIRST, background | median | ≤ 10 s; editing budgets PB-001/PB-002 met during it | ≤ 5 s |
| P-031-05 | Glyph lookup by name, warm (R-26) | micro-benchmark | median | ≤ 100 ns | ≤ 30 ns |
| P-031-06 | Shaping a 20-character Latin piece: uncached / cached | micro-benchmark | median | ≤ 20 µs / ≤ 1 µs | ≤ 10 µs / ≤ 0.5 µs |
| P-031-07 | V0–V4 for one system music font (≈ 3 000 glyphs) | HOT, background | median / maximum | ≤ 1.5 s / ≤ 3 s | ≤ 0.8 s |
| P-031-08 | Change the music font (bundled, not yet loaded) → first visible page shown | ORCH-40×300 | median | ≤ PB-020 + 60 ms (≤ 360 ms) | ≤ 200 ms |
| P-031-09 | as P-031-08 → all pages laid out | ORCH-40×300 | median | ≤ PB-021 + 100 ms | — |
| P-031-10 | Text work (itemisation, shaping, line breaking, metrics) as a share of a full layout from scratch | ORCH-40×300, BB-18×200 with their generated text density (SPEC-900 generator) | ratio | ≤ 10 % of PB-021 / PB-022 | ≤ 5 % |
| P-031-11 | Shaped-run cache hit ratio during PB-021's relayout after a style change that does not change fonts | ORCH-40×300 | ratio | ≥ 95 % | ≥ 99 % |
| P-031-12 | Font subsetting and embedding inside PB-090 (PDF export of ORCH-40×300) | HOT | median | ≤ 300 ms of PB-090's budget | ≤ 150 ms |
| P-031-13 | Memory: two bundled music fonts with metadata, two music text fonts and four text faces loaded | footprint, accounted | — | ≤ 40 MB | ≤ 25 MB |
| P-031-14 | Text caches (R-110) | accounted | maximum | ≤ 32 MB | — |
| P-031-15 | One picker sample image: cached / rendered | HOT | median | ≤ 5 ms / ≤ 150 ms | — |

**Quality targets (verified, not timed):**
| ID | Target |
|---|---|
| QT-031-01 | Every glyph of every bundled music font: rendered ink box within 1/100 sp of the metadata box × staff space, aspect within 2 %, five zooms, screen and PDF, both platforms (SPEC-901-R-58; ROADMAP M05 exit criterion). |
| QT-031-02 | Shaping, bidi, line breaking and metric dumps identical on Windows x86-64, macOS arm64 and macOS x86-64 for the text corpus TC-1 (T-031-14) with bundled and test-only fonts (D1). |
| QT-031-03 | UAX #9, #14 and #29 conformance: 100 % of the Unicode Consortium's conformance test cases at the pinned Unicode version pass (bidi: `BidiTest.txt` and `BidiCharacterTest.txt`; line breaking: `LineBreakTest.txt` with the tailorings of R-94 excluded by a listed set; grapheme clusters: `GraphemeBreakTest.txt`) `[confirm]` file names; the files are test-only data under the Unicode licence (register as not shipped). |
| QT-031-04 | Zero tier-1 glyphs missing in the coverage score for each bundled music font accepted as a main music font; every tier-2 gap listed in the manifest. |
| QT-031-05 | Fuzzing: 24 h per target with no finding at the M05 gate and at each release (SPEC-901-R-86), for the targets of T-031-17. |

---

## 9. Test obligations

Layers and tiers per SPEC-901 (L1 unit … L10 fuzzing; PR, NIGHTLY, MILESTONE, RELEASE). Every test is registered with the requirement IDs it covers (SPEC-901-R-13).

**Test fonts.** Besides the bundled fonts, tests use **generated test fonts** built by our own script (a `tool` unit, SPEC-906-R-42), never by editing a third-party font: **JT-SMUFL-1** (a small SMuFL font whose glyphs are simple rectangles and circles with exactly known boxes, anchors, cut-outs, alternates, a ligature, an optional glyph and a stylistic set, with its metadata file; used for exact, `verified` goldens); **JT-SQUISH** variants (metadata scaled by 0.9 horizontally; em convention wrong by a factor of 2; metadata from another font; anchors outside boxes) for negative tests; **JT-FSTYPE-n** (fsType 0, 2, 4, 8, bit 8, bit 9, and the invalid combination); **JT-TEXT-1** (a text face with known advances, kerning, a ligature, `sups`, and deliberately missing characters). Test-only third-party fonts (e.g. Noto families for scripts) are registered as `not shipped` (R-51).

| ID | Covers | Layer, tier | Method and pass criterion |
|---|---|---|---|
| T-031-01 | R-01 to R-06, R-113 | L1, L5; PR | catalogue built from fake platform enumerations (fixtures): sources limited to the three kinds; sorted order independent of enumeration order (shuffle property test); damaged cache discarded and rebuilt; bundled hash mismatch → face unusable, Diagnostics line |
| T-031-02 | R-07 to R-10 | L1; PR | face keys equal for byte-identical files at different paths; name comparison cases (NFC, case, spaces, localised names) |
| T-031-03 | R-11 to R-14 | L1; PR | generated tables match the pinned JSON inputs (counts, a sample of names, inverse table unique); unknown names preserved through save/load (with SPEC-010) |
| T-031-04 | R-15 to R-20 | L1, L10; PR | metadata lookup order; name/version mismatch handling; limits; each out-of-range value treated as absent; every key of Appendix A read from JT-SMUFL-1 exactly (rationals) |
| T-031-05 | R-21 to R-27 | L1; PR | resolution order on JT-SMUFL-1 for each step (set, ligature, optional, standard, alternate code point); explicit alternates win; no implicit ligatures in music layout |
| T-031-06 | R-28 to R-39 | L1, L7; PR | fallback chain step by step with fonts lacking glyphs; equivalence table never maps across meanings (table review test listing every pair); a jazz turn missing in the main font is drawn from the fallback font at the correct size (G4g-style measurement) and listed (NOT-081); derived anchors and engraving defaults with provenance; missing-glyph marker on screen layer only, absent from PDF; document unchanged (byte check after save, as SPEC-010 T-38) |
| T-031-07 | R-40 to R-42, R-45, R-46 | L1, L5; PR | V0–V4 on bundled fonts and every JT-SQUISH variant: each squish variant **rejected or flagged** as R-41 specifies; coverage classes; background validation with "checking…" state |
| T-031-08 | R-43, R-44, ENG-102, BUG-002 | L7; PR (text), NIGHTLY (images), MILESTONE | the acceptance test per bundled font: G4g glyph-metric goldens (SPEC-901-R-58), coverage score with zero tier-1 gaps, collision checker clean, G3/G4 goldens, symbol sheet produced; the **defect-injection check** of SPEC-901 (one glyph scaled to 95 % horizontally) MUST be detected |
| T-031-09 | R-47 to R-51 | L0 (process), RELEASE | provenance check: every bundled font has a register row, licence file, source URL from its publisher, SHA-256, owner approval reference; About › Fonts data generated from the manifest (COM-023) |
| T-031-10 | R-52 to R-55, INV-10 | L5, L7; PR | apply font sets A, B, A: style equal and G3 dumps identical; notes and overrides unchanged; one undo step (with SPEC-021) |
| T-031-11 | R-56 to R-59 | L1, L5; PR | matching per CSS Fonts Level 4 cases (weights, italic, width); tie-break order; bundled before system; variable instance in the face key; Diagnostics marker for system fonts |
| T-031-12 | R-60 to R-65, R-114, R-116 to R-118, INV-01, INV-09 | L5, L9; PR | open a score with missing music and text fonts: one notice; stand-ins by class hint and category; saved style byte-identical (SPEC-010 T-38); last-resolved records unchanged for missing fonts and refreshed for present ones; Choose replacements is one undoable edit; deny-list check of every message (SPEC-901-R-24) |
| T-031-13 | R-66 to R-71, R-119, INV-08 | L7; NIGHTLY | PDF export with each JT-FSTYPE font: embedding per table; restricted font stops the export with R-68's message; subsets contain exactly the used glyphs plus `.notdef`; subset tags identical across two exports and both platforms; `ToUnicode` round trip (text extracted equals the source text); SVG outlines; PDF check record (G9) lists fonts |
| T-031-14 | R-88 to R-96, R-111, R-112 | L1, L7; PR, NIGHTLY | text corpus **TC-1**: titles, tempo texts, expressions, chord symbols, lyrics in English, French, German, Italian, Spanish, Polish, Greek, Russian, Hebrew, Arabic, Hindi, Japanese, Chinese, Korean, plus emoji and combining sequences; shaping, bidi levels, line breaks and metrics dumped as text goldens; dumps identical on all three platforms (QT-031-02) |
| T-031-15 | R-91, R-94, R-106 | L1; PR | Unicode conformance suites (QT-031-03); caret mapping round trip on TC-1 (offset → caret → offset) |
| T-031-16 | R-97 to R-102, R-126, INV-03 | L1; PR | exact conversions on JT-SMUFL-1 at size factors 1, 0.75 (cue), 0.6 and odd rationals; rounding half-to-even cases; accumulated-position property (no drift over 1 000-glyph runs); no non-uniform scale in any display-list primitive (G3 scan); for every glyph run, the em size in the display list equals the `E` used for its metrics (R-126), and the metric box of every JT-SMUFL-1 glyph equals the drawn outline's box within 1 q at size factors 1, 0.75 and 0.6; R-41 item 1 accepts bundled fonts and JT-SMUFL-1 and rejects JT-SQUISH's em-by-2 variant; R-09 matches a face with localised family names by any of them; R-32 outline boxes on cubic and quadratic test glyphs equal precomputed values and are never smaller than the ink |
| T-031-17 | R-17, R-121 to R-123 | L10; PR (replay), NIGHTLY, MILESTONE, RELEASE | fuzz targets (SPEC-901-R-83 "SMuFL metadata and font loading"): (a) metadata JSON (dictionary of SMuFL keys); (b) font files (table-level mutations of JT fonts and bundled fonts: offsets, lengths, `cmap` formats, composite glyphs, `GSUB`/`GPOS` lookups, `fvar`); (c) the bundled-font manifest; (d) shaping of random Unicode strings with random features on bundled fonts; findings per SPEC-901-R-85; helper-process quarantine on a crashing input |
| T-031-18 | R-72 to R-87, R-127 | L5, L7; PR | text-model goldens: every text kind of SPEC-001-R-072 with styles, enclosures (equal heights for "A" and "g"), superscripts, field tokens per page; tempo marks with every beat unit and dots; swing marking equation (its black notehead height equals that of a tempo mark's beat-unit note in the same style within 1 q, BUG-014; music text font sized by R-127); chord symbols in "symbols" and "text" modes and each fallback step; lyric elisions; dynamics combinations from combined glyphs and from letters |
| T-031-19 | R-103 to R-105, R-129 | L1; PR | metrics interface on JT-SMUFL-1: boxes, anchors, cut-outs, outlines and skylines equal the known values exactly; R-129 outlines in font units, reverse names (including a glyph reachable from a standard and an alternate code point) and face keys with axis values |
| T-031-20 | R-107 to R-110, INV-05 | L1, L4; PR, NIGHTLY | cache invisibility property test: layouts of C4 and C2 documents with caches cold, warm, tiny (constant eviction) and disabled give identical G3 dumps; memory bounds under the governor |
| T-031-21 | R-120 | L5; PR | MusicXML import with a missing or non-SMuFL `music-font` and missing text fonts: report entries; text fonts stored as requested; export writes requested names (with SPEC-012 T-12-17) |
| T-031-22 | §8 | benchmarks (SPEC-900 §5.9) | P-031-01 to P-031-15 as benchmarks B-FONT-1 (catalogue), B-FONT-2 (load, lookup, shaping micro-benchmarks), B-FONT-3 (font switch), B-FONT-4 (validation) `[confirm]` SPEC-900 names |
| OC-031-01 | R-43, R-44, ENG-114, DN-07 | OWNER, M05 | the owner reviews the symbol sheet PDF of each candidate music font and chooses the default font(s) (ROADMAP M05 owner check) |
| OC-031-02 | R-52 to R-55, ENG-033 | OWNER, M07/M15 | the owner compares the engraved and jazz handwritten looks on one of his own charts (e.g. *I Just Might*, run on his machine, DN-33) |

---

## 10. Open questions

### 10.1 Owner questions `[owner]`
| ID | Question | Proposal meanwhile |
|---|---|---|
| Q-031-01 | **Which music and text fonts should Jubelle Next ship?** (§5.8 lists the candidates, licences and risks.) | develop with Bravura, Bravura Text and Petaluma family (all Steinberg, OFL `[confirm]`) plus one OFL serif text font; nothing is final |
| Q-031-02 | **The default music font** (DN-07): Bravura, Leland (your current default), Petaluma, or one default per house style (e.g. Petaluma for big band)? | Bravura in development (DN-07); decide after the M05 symbol sheets |
| Q-031-03 | **Fonts published by notation-software companies or projects** (Leland, MuseJazz by MuseScore Ltd; Gootville, reportedly adapted by the MuseScore project `[confirm]`; Leipzig from Verovio): bundle them if a standalone OFL release exists, or avoid them for a cleaner provenance story? | not bundled until you decide; usable if you install them yourself |
| Q-031-04 | **Finale Maestro and Finale Broadway:** your earlier notes say Finale fonts can't be bundled, but these two appear in current Jubelle's list. Do you know which licence applied? | treat as user-installed only (R-50) until the licence files are checked |
| Q-031-05 | **Other writing systems:** do you need lyrics or text in right-to-left scripts (Hebrew, Arabic) or in Chinese, Japanese or Korean, and when? And may Jubelle use fonts installed on your computer for characters its own fonts lack (R-92 step 6)? | bidi as SHOULD in M05 (R-91); system fallback on |
| Q-031-06 | When you switch looks (engraved ↔ jazz handwritten), should line thicknesses you set yourself be kept or reset to the new font's? | keep yours (R-35, R-52 "keep my line weights") |
| Q-031-07 | Is installing fonts in Windows or macOS acceptable for adding your own fonts, or do you want a "Jubelle fonts" folder? | OS installation only (R-01) |
| Q-031-08 | Should music fonts without a SMuFL measurement file, or with missing core symbols, be offered at all (behind a "show incomplete fonts" switch)? | hidden by default, available behind the switch (R-36, R-42) |
| Q-031-09 | Should a replacement you choose for a missing font be remembered for other scores? | offered as a choice (R-64) |
| Q-031-10 | PDF export: allow "don't embed" for a font that forbids embedding, and a "don't ask again" for font warnings? | neither by default; "don't ask again" per session only (R-68, R-119) |
| Q-031-11 | Automatic hyphenation of long text in frames (title pages, instructions)? | none (R-94) |
| Q-031-12 | Should a score file optionally carry the OFL fonts it uses, so it opens identically on a computer without them? | not in format 1 (R-115) |
| Q-031-13 | **New libraries** for bidirectional text and line breaking (SheenBidi, libunibreak or libgrapheme), and whether tables derived from the Unicode Character Database (Unicode License v3) may be used (extends DN-24); and, if Skia is adopted, whether its own text modules (which can bring ICU) may ever be linked (R-128: not without your approval) | none adopted; R-91 and R-94 are specified so that any option fits (R-125) |

### 10.2 Items to confirm `[confirm]`
| ID | Item | Where it is settled |
|---|---|---|
| C-031-01 | *(0.2: review R15 §2 lists the facts the reviewer is confident of — em convention, PUA ranges, top-level metadata keys, anchor and engraving-default names, the §5.14 glyph names — and those still open: folder paths and naming, set type strings, music-text-font conventions, `fontVersion` type; no web source could be read by the reviewer either.)* **SMuFL 1.4 details** re-read from the published specification (the fetch was not approved in time during drafting): metadata key names and structure (Appendix A), set type names, anchor names, code-point ranges for optional glyphs, the recommended metadata folder paths and file naming, the text-font conventions, the names of the metronome, beamed-group, chord-symbol and lyric-elision glyphs used in §5.14, the jazz-turn glyph name | the reviewer of this spec (web access) |
| C-031-02 | Thresholds of R-41 (0.05 and 0.25 sp, 5 %, notehead 0.8–1.3 sp), measured on every candidate font in M05 | M05 calibration |
| C-031-03 | Built-in engraving defaults (R-34) | SPEC-030 |
| C-031-04 | The licence of every candidate font, from the licence file of the exact release; the conflict over Finale Maestro/Broadway (§5.8) | coordinator (register), owner |
| C-031-05 | Derived-anchor rules (R-33) | SPEC-033, SPEC-037 |
| C-031-06 | In-text music-symbol scale and vertical placement (R-78), superscript defaults (R-79), chord-symbol levels (R-83) | the owner's symbol-sheet check; SPEC-039 |
| C-031-07 | PDF rules (R-66 to R-70) and whether subsets can be D1 | SPEC-051 |
| C-031-08 | Library API names in R-101 and R-89 (unhinted loading, integer scale) for the pinned versions | implementation at M05 |
| C-031-09 | Resource limits of R-17 and R-121; helper-process isolation (R-122) | ARCHITECTURE, SPEC-002 |
| C-031-11 | *(0.3, R16; SPEC-050 review R14 §3 items 2, 4, 5)* The stretchable-glyph list (R-76; *answered 0.4, R24, by SPEC-030-R-22: empty, `brace` only in the no-alternates fallback*); how a synthetic style (R-71) reaches the display list (applied to the outline, or a run property); the layer for missing-glyph markers (R-39; a `warnings` layer proposed by R14 m8); whether R-39's export notice (R-119) and SPEC-050-R-171's export stop for a missing font are one mechanism | SPEC-050, SPEC-030, SPEC-051 |
| C-031-10 | Whether the Unicode licence's notice duty applies to tables embedded in HarfBuzz and the candidate libraries | LR (new risk, for the coordinator) |

## 11. Cross-specification items
| ID | Spec | Item |
|---|---|---|
| X-031-01 | SPEC-001 | add style settings: music fallback font (R-30), music text font and music symbol scale per text style (R-74 items 5, 6), engraving-default overrides with "use font value" (R-35), text-style fields of R-74 (size as exact decimal, scales-with-staff, features, language, enclosure, direction, synthetic-styles flag, wrap width R-93); confirm SPEC-001-R-073's runs carry U+000A as line break (R-73) |
| X-031-02 | SPEC-010 | store last-resolved records (R-116) and classify them with the save stamps; T-38 extended (records unchanged for missing fonts) |
| X-031-03 | SPEC-002 | add last-resolved records to the canonical comparison form's variable fields (SPEC-002-R-185) |
| X-031-04 | SPEC-901 | register the generated test fonts (JT-SMUFL-1, JT-SQUISH, JT-FSTYPE, JT-TEXT-1) and text corpus TC-1; the fuzz target list of T-031-17; Unicode conformance files as test-only data |
| X-031-05 | SPEC-900 | add P-031-01 to P-031-15 as budget rows and benchmarks B-FONT-1 to B-FONT-4 |
| X-031-06 | SPEC-012 | SPEC-031-R-120's clarification for text fonts (store as requested and report) is consistent with SPEC-012-R-97; check wording |
| X-031-07 | SPEC-051 | §5.12 rules; PDF/A; `ToUnicode` for music glyphs; subset tags |
| X-031-08 | SPEC-021 | NFC at commit and U+2028/U+2029 conversion (R-73); "Choose replacements…" and font sets as one undoable edit each |
| X-031-09 | DEPENDENCIES, LEGAL_RISKS | rows for each candidate font (D-09 sub-entries), the new library candidates (R-125), the Unicode data licence question, and the font-tool used to generate test fonts (build-time only) |
| X-031-10 | ARCHITECTURE | the font helper process (R-122) next to the plug-in host processes; §5.7 "all music and score text is shaped" to read "all score text" (R-25) |
| X-031-11 | SPEC-050 | *(0.2, R15)* em size computed as R-126 (one scale for metrics and drawing); font reference with explicit axis values or named instances only (R-129 item 3); outline provider and reverse names (R-129); no hinting of printed score text (R-101 now agrees with SPEC-050-R-102) |

## 12. Change log
| Version | Date | Author | Changes |
|---|---|---|---|
| 0.1 | 8 Dec 2026 | session A-SPEC-031 (fresh specification agent, ENV-A) | First draft. Written without web access to the SMuFL specification (fetch not approved in time); every SMuFL structural detail is marked `[confirm]` (C-031-01). |
| 0.2 | 9 Dec 2026 | review session R15 (fresh agent, not the author) | Review `reviews/SPEC-031-review-R15.md`: 0 Blocker, 8 Major, 17 Minor. **All Major findings applied:** F-01 R-41 item 1 measures the staff's centre-line span (0.1 would have rejected every font); F-02 new **R-126** (one em size in quanta for metrics and drawing, agreeing with SPEC-050-R-06), R-76, R-98, R-99 amended, R-101 unhinted rasterisation now MUST; F-03 new **R-127** (size of music-text-font symbols), R-82 swing equation at the tempo-text size, BUG-014 and PLY-085 covered; F-04 R-09 matches any localised name; F-05 Gootville owner-flagged, Q-031-03; F-06 R-32 tight outline box with a deterministic rule for cubic segments; F-07 R-89 does not decide DN-24, new **R-128** (Skia's text modules not used), Q-031-13; F-08 new **R-129** (outline provider in font units, reverse name lookup, face keys with axis values). Also R-15 item 2 matches folder entries by R-09 (Minor F-16). Tests T-031-16, T-031-18, T-031-19 and Appendix C updated; X-031-10 extended, X-031-11 added. Minor findings F-09 to F-25 (except F-16) remain open for the author. Status set to **Reviewed (agent)** (no Blocker). |
| 0.3 | 9 Dec 2026 | Combined re-review R16 (fresh agent; OD-904; `reviews/CONSISTENCY-review-R16.md`) | Follow-ups from SPEC-050 review R14 §3, nothing else: FP4 defers to SPEC-050 for screen rasterisation ("may hint" struck; item 1); R-76 states that this specification owns the stretchable-glyph list, braces only proposed `[confirm]` (item 2); R-71: a synthetic style is drawn identically by every back-end, the mechanism `[confirm]` (item 4); R-39: the marker's layer `[confirm]` (item 5, R14 m8); new C-031-11. Items 3 (face key, em size, rounding) and 7 were already settled by R15 (R-126, R-129). Numbering unchanged apart from C-031-11. Status stays **Reviewed (agent)**. |
| 0.4 | 10 Dec 2026 | Review R24, combined engraving consistency pass (fresh agent; `reviews/CONSISTENCY-review-R24.md`) | Follow-ups from reviews R18 §4 and R19 §5 only: R-76 stretchable-glyph list empty, braces from the font's alternates scaled uniformly, stretching only in SPEC-030-R-22's reported fallback (C-031-11 first part answered); R-104 skyline columns hold the extreme of the ink (conservative), resolution adopted by SPEC-035; R-34's values are SPEC-030-R-76's fallback table 1; R-21's and R-30's `[confirm]`s answered by SPEC-030-R-45 and R-46; §4 and §5.17: "default staff space" is SPEC-030/032/050's reference staff space, quantum 1/1024 sp settled by SPEC-032-R-01; R-56: re-resolution without a commit advances the environment epoch (SPEC-032-R-21). Requirement numbering unchanged; status stays **Reviewed (agent)**. |

---

## Appendix A. SMuFL font-specific metadata keys read by Jubelle
*From the author's knowledge of SMuFL 1.4; `[confirm]` every name (C-031-01). Values in staff spaces, y up.*

| Key | Content | Used by |
|---|---|---|
| `fontName`, `fontVersion` | strings / number | R-16 |
| `engravingDefaults` | `arrowShaftThickness`, `barlineSeparation`, `beamSpacing`, `beamThickness`, `bracketThickness`, `dashedBarlineDashLength`, `dashedBarlineGapLength`, `dashedBarlineThickness`, `hairpinThickness`, `hBarThickness`, `legerLineExtension`, `legerLineThickness`, `lyricLineThickness`, `octaveLineThickness`, `pedalLineThickness`, `repeatBarlineDotSeparation`, `repeatEndingLineThickness`, `slurEndpointThickness`, `slurMidpointThickness`, `staffLineThickness`, `stemThickness`, `subBracketThickness`, `textEnclosureThickness`, `thickBarlineThickness`, `thinBarlineThickness`, `thinThickBarlineSeparation`, `tieEndpointThickness`, `tieMidpointThickness`, `tupletBracketThickness`; `textFontFamily` (list of strings) | R-34, R-35 |
| `glyphBBoxes` | name → `bBoxNE` [x, y], `bBoxSW` [x, y] | R-31, R-41 |
| `glyphAdvanceWidths` | name → number | R-103 |
| `glyphsWithAnchors` | name → anchor name → [x, y]; anchors listed in R-18 item 5 | R-33, R-103 |
| `glyphsWithAlternates` | name → `alternates`: list of {`codepoint`, `name`} | R-22, R-23 |
| `ligatures` | name → {`codepoint`, `componentGlyphs`: [names], `description`} | R-24 |
| `optionalGlyphs` | name → {`codepoint`, `classes`, `description`} | R-22 |
| `sets` | `ssNN` → {`type`, `description`, `glyphs`: list of {`codepoint`, `name`, `alternateFor`, `description`}} | R-21, R-22 |

## Appendix B. The required glyph set (outline)
The full list is generated data (a versioned file in the implementation repository), derived from SPEC-001's element kinds and the SMuFL ranges, reviewed with SPEC-033, SPEC-037 and SPEC-039 `[confirm]`. Tiers by SMuFL range (range names as in SMuFL, `[confirm]`):
- **Tier 1:** staves (`staff1Line` … `staff6Lines`), barlines and repeats, clefs (G, F, C, percussion, TAB, octave clefs), time signatures (digits, common and cut time, plus and fraction glyphs), noteheads (black, half, whole, double whole; x and slash), stems not needed (drawn), flags (8th to 1024th up and down), standard accidentals (natural, sharp, flat, double sharp, double flat, parentheses), articulations of SPEC-001-R-066, holds and pauses (fermatas), rests (maximal to 1024th, multi-bar rest components), dynamics letters and common combinations, octave signs, repeat signs (segno, coda), common ornaments (trill, mordents, turns), tremolos, tuplet digits, augmentation dot, arpeggio, breath mark and caesura.
- **Tier 2:** jazz and brass techniques (falls, doits, scoops, plops, lifts, smears, bends, flips, shakes, the jazz turn, valve trill), percussion noteheads and techniques, guitar and tablature symbols, fretboard glyphs, chord-symbol glyphs (`csym*`), metronome-mark glyphs and beamed-group glyphs for text (§5.14), lyric elision, figured bass, fingering and string numbers, harp pedals, shape-note heads, microtonal accidentals used by SPEC-001-R-054 overrides, the rest of SPEC-001's ornaments and techniques.
- **Tier 3:** everything else in the pinned SMuFL version.

## Appendix C. Requirement-to-inventory traceability
| Inventory item | Requirements |
|---|---|
| ENG-001 | R-19, R-41, R-76, R-97 to R-102, R-126 |
| ENG-016 | R-01 to R-27, R-129 |
| ENG-033 | R-52, R-53, R-83 |
| ENG-034 | R-74 to R-80 |
| ENG-078 | R-35, R-52, R-54, R-56 |
| ENG-079 | R-43, R-47, §5.8 |
| ENG-080, ENG-103 | R-02 (tags), R-55 |
| ENG-081 | R-50, R-57, R-59 |
| ENG-102 | R-40 to R-46 |
| ENG-104 | R-60 to R-65, R-114 to R-118 |
| ENG-105, ENG-106, ENG-114 | §5.8, R-47 to R-50 |
| ENG-111 | R-11 to R-36 |
| ENG-112 | R-43 |
| ENG-113 | R-66 to R-70, R-119 |
| BUG-002 | R-41, R-43, R-76, R-101, R-126; T-031-07, T-031-08, T-031-16 |
| NOT-081 | R-28 to R-30 |
| NOT-013, NOT-055 | R-83, R-84 |
| NOT-015, ENG-032 | R-85 |
| NOT-016 | R-72 to R-96 |
| PLY-037 | R-82 |
| BUG-014, PLY-085 | R-82, R-127 |
| COM-023 | R-49 |
| APP-043 | R-92, R-88 to R-91 |
