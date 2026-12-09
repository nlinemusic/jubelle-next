# SPEC-051: PDF, SVG and PNG output

| Field | Value |
|---|---|
| ID | SPEC-051 |
| Title | PDF, SVG and PNG output: PDF version and conformance, page boxes, mapping of the display-list primitives, embedded subset fonts and the text layer, colour, metadata and privacy, multi-page documents, parts, combined parts and batch export; SVG subset and glyph outlines; PNG resolution, background and colour tagging; where the writers come from; errors, cancellation, progress; determinism; performance targets and test obligations |
| Status | **Reviewed (agent)** |
| Version | 0.2 |
| Date | 9 Dec 2026 |
| Authoring session | `sessions/2026-12-09-A-SPEC-051-pdf-svg-png.prompt.md` (fresh specification agent) |
| Reviewers | R17 (`reviews/SPEC-051-review-R17.md`, 9 Dec 2026): 0 Blocker, 8 Major (applied in 0.2), 20 Minor (open) |
| Roadmap | order 16; milestone **M05** (ROADMAP §M05 "Fonts, text and rendering") |
| Depends on | SPEC-050 v0.3 (display list; Reviewed (agent)); SPEC-031 v0.3 (fonts; Reviewed (agent)); SPEC-001 v0.4 (**Approved (owner)**, OD-901: cited only, no change proposed); SPEC-002 v0.2; SPEC-010; SPEC-900 v0.4; SPEC-901 v0.3/0.4; SPEC-906 (all Reviewed (agent)); `architecture/ARCHITECTURE.md` (ARCH) §4.1, §5.4 (ARCH-R-22, ARCH-R-23), §5.7 (ARCH-R-28, ARCH-R-61), §12.4 |
| Feeds | SPEC-052 (printing: the PDF writer is one of its routes, ARCH-R-61), SPEC-053 (video: none, it uses the reference raster directly), SPEC-054 (librarian export: file names), SPEC-083 (condensed and full PDFs in one step), SPEC-902 (tagged PDF, later) |
| Inventory items covered | **Primary:** ENG-015 (PDF export; printing is SPEC-052), ENG-037 (PNG and SVG export of pages), ENG-113 (vector PDF with embedded subset fonts, document metadata, archival option), FIL-009 (PDF of score and parts), FIL-020 (batch export of score, all parts and combined parts in one step: the writing side; destinations are SPEC-010-R-105). **Export side only:** ENG-104 (missing font at export, with SPEC-031), BUG-002 (the PDF path of the glyph-metric check), ARR-062, APP-088, PLY-045, PLY-059, PLY-090 (never-printed items absent from every file, by SPEC-050-R-41), CND-057 and CND-071 (exports show the layout as laid out; full and condensed PDFs in one step: the writer side), FIL-034 (librarian names: SPEC-054), APP-054 (no automatic exports, through SPEC-010-R-04), APP-110 (context for timings only), ENG-038 (the PDF that printing may hand to the OS, SPEC-052). |

---

## 0. Summary for the owner (plain language)

This document says how Jubelle Next turns a laid-out score into **PDF, SVG and PNG files**. Everything on the page is already decided by the display list (SPEC-050): these writers only translate it, so the file shows exactly what the screen shows, minus the on-screen helpers (link brackets, timeline markers, grey invisible items), which the writers cannot even receive.

What you get:
1. **PDF** that opens everywhere (version 1.7, the version print shops and every viewer accept), with the fonts **built into the file** (cut down to the symbols used), so it prints the same at a print shop as on your desk. Text such as titles, lyrics and instructions can be **searched and copied**. Black is printed with **black ink only**, never a mix of colour inks, so thin lines stay sharp at a print shop.
2. **Score, parts and combined parts in one step**, all from the same moment of the score (so a part can never be one edit behind the score), into your project's PDF Exports folders. The combined-parts PDF has a bookmark per part, and the page numbers your viewer shows match the printed page numbers of each part.
3. **SVG** (one file per page) for editing in vector programs or for the web, with symbols drawn as shapes so they look right even on a computer without the music font.
4. **PNG** pictures at a resolution you choose (300 dots per inch proposed), on white paper or with a transparent background.
5. **Nothing private in the files:** no file paths, account names, internal identifiers, timeline markers, notes to yourself or editing history. Only the title, composer and similar fields you see on the page.
6. **The same score gives the same file**, byte for byte, apart from the export date; tests can fix the date too.
7. **Safe writing:** a failed or cancelled export (disk full, you pressed Cancel) never leaves a half-written file and never damages an earlier export.

Your decisions are listed in §10.1: whether you want an **archival PDF (PDF/A)** option (it may cost money to verify), whether print shops need **CMYK** colour, whether to offer **"print all colours as black"**, the PNG default resolution and background, which score details go into the PDF's document properties, and whether combined parts should start each part on a right-hand page.

## Outline
0. Summary for the owner
1. Scope and non-goals
2. Inputs used
3. Design principles (the reasoning)
4. Concepts and definitions
5. Normative requirements
   - 5.1 Common rules for every export
   - 5.2 PDF
   - 5.3 SVG
   - 5.4 PNG
   - 5.5 Where the code comes from
   - 5.6 Errors, cancellation, progress, very large scores
   - 5.7 Determinism
6. Invariants
7. Operations and behaviours
8. Performance and quality targets
9. Test obligations
10. Open questions
11. Change log
- Appendix A: Proposed changes to other documents

---

## 1. Scope and non-goals

### 1.1 Scope
The three **file writers** that consume SPEC-050's **printed view** (SPEC-050-R-41, R-130) through the shared traversal (SPEC-050-R-81) and the vector or reference-raster back-ends (SPEC-050-R-82): what each writes, how every primitive maps, what goes into the file and what never does, how multi-document exports (parts, combined parts, batch) are assembled, how the files are made deterministic, how errors, cancellation and progress behave, and how all this is tested and measured.

### 1.2 Non-goals (and where they go)
| Topic | Where |
|---|---|
| Primitives, units, layers, the `paper` paint, never-printed layers, reference rasteriser, anti-aliasing, blending space | SPEC-050 (cited, not restated) |
| fsType rules, subsetting rules and subset tags, `ToUnicode` principle, SVG outline rule, export notice, synthetic styles | SPEC-031 §5.12, R-119 (cited; this spec applies them) |
| Export dialogs (layout of options, wording) | SPEC-09x (this spec lists the options and proposes defaults) |
| Destination folders, atomic replace, "Replace / Keep both", file-name rules across OSes | SPEC-010-R-105, R-106, §5.15 |
| Librarian file names ("03 Tenor Sax 1.pdf"), instrumentation list, set list | SPEC-054 |
| Printing, print preview, booklets, two-sided printing | SPEC-052 (it may hand this spec's PDF to the OS, ARCH-R-61) |
| Video frames | SPEC-053 (reference raster, SPEC-050-R-130) |
| Copy as image | SPEC-023-R-112 (it MAY reuse §5.3 and §5.4's encoders) |
| Tagged (accessible) PDF structure, reading order | SPEC-902 (§5.2.9 leaves room for it) |
| PDF import, OMR | not here (FIL-023, M23) |
| Encrypted or password-protected PDF, forms, hyperlinks, attachments, embedded audio | not offered (no requirement asks for them) |

---

## 2. Inputs used

**Owner's requirements:** `inputs/user/2026-12-01 Jubelle Next - Begin the Independent Development Process.md` (BR) §3 ("Professional PDF and print output", "PDF export"), §8; `inputs/user/2026-11-14 Requirements (authoritative).md` (REQ) "Project Organization" §3 (PDF Exports with Full Score, Individual Parts, Combined Parts; "exported files should NOT be generated automatically"), "Composition Timeline" ("Custom markers must never appear in the printed score or exported sheet music"). **Screened:** `inputs/screened/feature-brief.md` (FB) §J (video shows printed-looking pages), §K and §R (library work, numbered part files), §M (open + PDF timings of the current Jubelle, black-box, context only), §X (a missing font never silently replaced); `inputs/screened/condensing-requirements.md` "Parts, playback, export" (PDF shows the layout as laid out).

**Repository documents:** `FEATURE_INVENTORY.md` (header items); `ROADMAP.md` §M05 (scope "Skia back-ends (… PDF with font subsets, SVG, PNG)", exit criteria including "PDF/A validation `[confirm]` whether PDF/A is wanted") and catalogue row 16; `DECISIONS.md` (D-004, D-005, DN-01, DN-06, DN-24, DN-34; Part 3 OD-901); `DEPENDENCIES.md` (policy; D-04 zlib, D-05 pugixml, D-07 FreeType, D-08 HarfBuzz, D-22, D-31 Skia); `LEGAL_RISKS.md` (LR-07); ARCH as in the header; `reviews/SPEC-050-review-R14.md` minor findings m4, m5, m15, m19 (addressed here where they concern output files).

**Specifications:** SPEC-050 v0.3 (R-01, R-03, R-05, R-06, R-07, R-10 to R-16, R-20 to R-25, R-41, R-46a, R-81 to R-83, R-86, R-104, R-105, R-106, R-120, R-121, R-123, R-130 to R-132, R-140 to R-143, R-171, R-172; Q-050-01, Q-050-03, Q-050-06, Q-050-07); SPEC-031 v0.3 (R-39, R-60, R-66 to R-71, R-119, R-124, R-128, R-129; Q-031-10; C-031-07, C-031-11); SPEC-001 v0.4 (R-005, R-007, R-008, R-009, R-112, R-124, R-125, R-158); SPEC-002 (R-36, R-85, R-102, R-115, R-118 to R-120, R-185, §5.8.3); SPEC-010 (R-04, R-14, R-84, R-105, R-106, §5.15); SPEC-900 (PB-090 to PB-093, PB-102, PB-103, PB-123, R-101; B-RENDER-2); SPEC-901 (R-39, R-40, R-57, R-58, R-68, R-72 to R-74, §5.24); SPEC-906 (R-42, R-46).

**Public standards** (cited by section from the author's knowledge of the published texts; web re-reading was limited, so section numbers are `[confirm]` C-051-01 unless stated):
- ISO 32000-1:2008 *Document management — Portable document format — Part 1: PDF 1.7* (Adobe also publishes a free copy) and ISO 32000-2:2020 *PDF 2.0* (available at no cost through the PDF Association's sponsorship; checked on pdfa.org, 9 Dec 2026): §7.5 file structure (header, cross-reference table, trailer), §7.9.4 dates, §8.3 coordinate systems, §8.4 graphics state, §8.5 path construction and painting, §8.6 colour spaces (DeviceGray, DeviceRGB, ICCBased), §8.9 images (soft masks §11.6.5.3), §9.4 text objects, §9.7 composite fonts (Type 0, CIDFonts, Identity-H), §9.8 font descriptors, §9.9 embedded font programs, §9.10 extraction of text content (§9.10.3 ToUnicode CMaps), §11 transparency (§11.6.6 transparency group XObjects), §12.3.3 document outline, §12.4.2 page labels, §14.3 metadata (§14.3.2 metadata streams, §14.3.3 document information dictionary), §14.4 file identifiers, §14.9.4 replacement text (ActualText), §14.11.2 page boundaries.
- ISO 19005-2:2011 *PDF/A-2* (not available at no cost to the author's knowledge, `[confirm]`): conformance levels b and u.
- Adobe, *Extensible Metadata Platform (XMP)* (ISO 16684-1).
- W3C, *Scalable Vector Graphics (SVG) 1.1 (Second Edition)* and *SVG 2*: document structure (`svg`, `g`, `defs`, `use`, `title`), coordinate systems and `viewBox`, paths, basic shapes, painting, clipping (`clipPath`), embedded content (`image`).
- W3C and ISO/IEC 15948, *Portable Network Graphics (PNG) Specification* (third edition): chunk layout and CRC, `IHDR`, `IDAT`, `IEND`, `sRGB`, `gAMA`, `cHRM`, `pHYs`, `tEXt`, filter types, unassociated (non-premultiplied) alpha `[confirm]` section numbers (the W3C page could not be fetched in this session).
- IETF RFC 1950/1951 (zlib and DEFLATE); IEC 61966-2-1 (sRGB); ICC.1 (ICC profile format); Microsoft and Adobe *OpenType specification*, `OS/2.fsType` (through SPEC-031-R-66); FIPS 180-4 (SHA-256).
- Public documentation of candidate libraries (black-box): Skia API reference, `SkPDF::Metadata` (api.skia.org, read 9 Dec 2026): its PDF/A option "adds XMP metadata, a document UUID, and sRGB output intent" and is documented as making output non-reproducible, as is its optional parallel compression executor.

No notation program's source code or internal design was consulted.

---

## 3. Design principles (the reasoning)

**DP1. Translate, never decide.** Each writer is a pure function of (printed view, page range, export options, fonts by face key, image assets by hash, writer version). Nothing about layout, glyph choice, shaping or colour is decided here; any such decision would be a place where the file and the screen could disagree (SPEC-050 DP1).

**DP2. Keep the display list's exactness in the file.** Display-list geometry is integer quanta with an exact rational scale (SPEC-050-R-01). PDF and SVG both allow one scale for a whole page (PDF `cm`, SVG `viewBox`), so every coordinate can be written **as the same integer** that is in the display list, with one rational scale written once per page (R14 m5). No decimal rounding happens per coordinate, so the files are exact and byte-stable.

**DP3. Write only what the content needs, from the oldest well-supported feature set.** The primitive set is closed and small (SPEC-050-R-10, R-16), so the writers use a small, old, universally implemented subset of each format. *Reasoning:* print-shop RIPs, older viewers and vector editors differ most on new or rare features; notation needs none of them.

**DP4. Private by construction.** A writer receives the printed view and a short, closed list of metadata values (R-52). It has no access to the model, file paths or annotation data, so it cannot leak them (the same type boundary as SPEC-050 DP4).

**DP5. Same input, same bytes.** Object order, numbering, identifiers, compression and number formatting are fixed functions of the input; the only clock in a file is the export date, which is optional and fixable (§5.7).

**DP6. Fail before writing, never half-way.** Everything that can stop an export for a reason the user can act on (fonts, missing symbols) is checked before the first byte; everything that can fail during writing (disk, cancellation) leaves the destination untouched (SPEC-010-R-106).

---

## 4. Concepts and definitions

| Term | Definition |
|---|---|
| **Export job** | One user request (or one batch, R-63) run as a Bulk job (SPEC-002-R-36) on one snapshot. |
| **Output document** | One file to write: (format, ordered list of (layout, page range), options). A PDF output document may hold several layouts (combined parts); an SVG or PNG output document is one page. |
| **Pre-export check** | The single step, before writing, that gathers every condition needing the user (R-05). |
| **Exact decimal** | A number written by R-08's rule from an exact rational. |
| **Page scale** | Points per quantum, p (SPEC-050-R-01), written once per page (R-17). |
| **Face resource** | One embedded font per face key per PDF (R-30). |
| **Fixed-date mode** | An export option, for tests and `jubelle-cli`, that writes a given date instead of the clock (R-142). |
| **Canonical comparison form** | SPEC-002-R-185's form; for this spec's outputs, defined in R-143. |

---

## 5. Normative requirements

### 5.1 Common rules for every export
*Covers ENG-015, ENG-037, FIL-009, FIL-020, APP-054, ENG-104, ARR-062, APP-088, PLY-059; ARCH-R-22, ARCH-R-23, ARCH-R-28.*

**SPEC-051-R-01 Input.** A writer MUST receive only the printed view of complete display documents (SPEC-050-R-41, R-130), through the shared traversal (SPEC-050-R-81), plus: the page range, the export options of this spec, the metadata values of R-52, face access by face key (SPEC-031-R-129), and image bytes by hash (SPEC-050-R-14). It MUST NOT receive the snapshot, annotation items, overlays, screen hints (SPEC-050-R-106; PNG exception R-102), or any file path other than its own destination.

**SPEC-051-R-02 One snapshot per job.** An export job, including a batch (R-63), MUST take **one** snapshot when it starts and render every output document from display documents of that snapshot's revision (waiting for pending pages, SPEC-050-R-130). Edits made while it runs MUST NOT appear in any of its files. *Reasoning:* a batch of score and parts must never mix revisions.

**SPEC-051-R-03 Background job.** Exports MUST run as Bulk jobs off E (SPEC-050-R-132), MUST NOT block editing, playback or saving, and MUST report progress and accept cancellation (§5.6).

**SPEC-051-R-04 Never automatic.** No writer runs except on an explicit user request or a `jubelle-cli` command (SPEC-010-R-04; APP-054).

**SPEC-051-R-05 Pre-export check, one notice.** Before writing any byte, the job MUST evaluate, for all output documents of the job together: (1) SPEC-031-R-119's font-report items (missing or substituted fonts, borrowed or missing symbols); (2) faces whose fsType forbids embedding or outline conversion in the chosen format (SPEC-031-R-66, R-68, R-70); (3) images that cannot be decoded (SPEC-050-R-172). If any is present, it MUST show **one** notice that combines them (SPEC-031-R-119's actions; SPEC-031-R-68's stand-in choice for item 2), and write nothing until the user answers. This one step **is** SPEC-050-R-171's export stop and SPEC-031-R-119's export notice (answers C-031-11's last point and C-050-15's export question `[confirm]` by both specs' next revision). PNG export skips item 2 (raster output embeds no font, SPEC-031-R-70).

**SPEC-051-R-05a Pre-export check without a user** *(0.2, R17 M8)*. In `jubelle-cli` (and any other run with no one to answer), when R-05 finds items the command MUST print them (plain language, with codes) and exit with a non-zero status, writing nothing, unless the command line gives an explicit answer for each kind of item found, chosen from the dialog's own answers (export with the stand-in, export anyway, cancel). No answer is ever assumed. Tests that expect an export to stop (T-051-04) rely on this.

**SPEC-051-R-06 Destinations and safe writing.** Default folders, the "Replace / Keep both" question and the temporary-file-then-replace procedure MUST be SPEC-010-R-105 and R-106's. A missing export folder is re-created (SPEC-010-R-84). Every file of a job is written and replaced individually; no destination file is touched before its own temporary file is complete and verified (R-07).

**SPEC-051-R-07 Self-check after writing** (ARCH-R-23). Before the replace, the writer MUST verify cheaply that the temporary file is what it meant to write: PDF: re-read the trailer and cross-reference table, check every offset points at its object header, and check page count and each page's MediaBox against the request; SVG: parse the file with the XML parser (D-05) and check the root size; PNG: check signature, every chunk CRC, `IHDR` dimensions and that the decompressed `IDAT` length matches. A failed check MUST abort that file as a write error (R-132).

**SPEC-051-R-08 Number formatting.** Every number written into a PDF or SVG MUST be produced from an exact integer or rational in integer arithmetic, locale-independently (SPEC-002-R-120): integers in plain decimal; non-integers as a decimal with at most the stated number of fractional digits (default 6; per-use counts below), **rounded half to even**, trailing fractional zeros and a trailing point removed, no exponent, no leading `+`, `0` never written as `-0`. *Reasoning:* binary floating point never touches the bytes, so the same input gives the same text on every platform (D1 for SVG; supports D1 for PDF, R-141).

**SPEC-051-R-09 File names.** Default file names MUST follow SPEC-010 §5.15; proposed defaults (`[confirm]` SPEC-054 and SPEC-09x): `<Title> - Full Score.pdf`, `<Title> - <Layout name>.pdf` for a part or custom layout, `<Title> - Parts.pdf` for combined parts; SVG and PNG add ` - p<n>` with *n* zero-padded to the number of digits of the last page (`- p01` … `- p12`). Librarian names are SPEC-054's.

### 5.2 PDF
*Covers ENG-015, ENG-113, FIL-009, FIL-020, CND-071 (writer side), BUG-002 (PDF path).*

#### 5.2.1 Version and conformance
**SPEC-051-R-10 Version.** The writer MUST write files that conform to **ISO 32000-1 (PDF 1.7)**, with the header `%PDF-1.7` followed by a comment line of four bytes ≥ 128 (ISO 32000-1 §7.5.2), and MUST use only features that ISO 32000-2 (PDF 2.0) does not deprecate, apart from the document information dictionary (R-50). *Reasoning:* PDF 1.7 is what every viewer, print-shop RIP and OS print path accepts; PDF 2.0 adds nothing that notation needs, and its deprecation of the information dictionary is met by also writing XMP (R-51); PDF/A-2 is built on PDF 1.7.

**SPEC-051-R-11 Feature subset.** A file MUST NOT contain: encryption, JavaScript or actions, annotations (including links), forms, embedded files, optional content (layers), multimedia, incremental updates, object or cross-reference streams, linearisation, Type 3 fonts, non-embedded fonts (except R-34's owner option), or transparency other than constant alpha and isolated transparency groups (R-25). *Reasoning:* DP3; and never-printed items may not appear even as hidden optional content (SPEC-050-R-41; T-050-05).

**SPEC-051-R-12 Archival PDF (PDF/A).** The writer MUST be designed so that its normal output already meets every **PDF/A-2b** requirement that costs nothing to meet (all fonts embedded, no encryption, XMP metadata, a file identifier, no forbidden features, R-10 to R-11) `[confirm]` C-051-02. The one exception is `/Interpolate true` for `smooth` images, which PDF/A forbids and which is therefore written only without the PDF/A option (R-45; *0.2, R17 M5*). Offering an explicit **"Archival PDF (PDF/A-2b)"** option, which adds an `OutputIntent` with an sRGB ICC profile (R-44) and the PDF/A identification in XMP, and whether level **u** (Unicode for every glyph, R-33) is also claimed, is `[owner]` Q-051-01, because claiming conformance responsibly needs the standard's text (ISO 19005-2 is sold by ISO, `[confirm]` price) and a validator (veraPDF, whose usable licence option MPL-2.0 needs the owner's approval under the dependency policy, SPEC-901 §5.24). Until the owner decides, no file claims PDF/A conformance.

#### 5.2.2 Pages and page boxes
**SPEC-051-R-14 One PDF page per page.** Each display-document page in the requested range MUST become one PDF page, in layout order.

**SPEC-051-R-15 Boxes.** Each page MUST have a `MediaBox` of `[0 0 w h]` where w and h are the layout's page width and height in points, computed from SPEC-001-R-112's page size in millimetres as exact decimals with 4 fractional digits (R-08); and a `TrimBox` equal to the `MediaBox` (ISO 32000-1 §14.11.2). It MUST NOT have `CropBox`, `BleedBox`, `ArtBox` or `Rotate`. Orientation is expressed by the box's shape (landscape = wider than tall). Pages of different sizes MAY appear in one file (combined parts). *Reasoning:* a TrimBox is what print workflows read as the finished size; without bleed (notation has none), equal boxes are correct; `Rotate` makes viewers and printers disagree.

**SPEC-051-R-16 Page size in quanta.** The page's height in quanta H (SPEC-050-R-31) is used for the y-flip (R-17). If H × p differs from the MediaBox height (a rounding of at most half a quantum by SPEC-050, ≈ 0.0025 pt), the content is still placed from the top edge of the MediaBox `[confirm]` SPEC-050 that page size in quanta is the rounded mm size.

#### 5.2.3 Coordinates
**SPEC-051-R-17 One scale per page, integers everywhere else.** Each page content stream MUST begin with `q`, then `p 0 0 p 0 0 cm` where p (points per quantum, SPEC-050-R-01) is written as an exact decimal with **12** fractional digits, and end with `Q`. All coordinates, lengths, line widths and dash lengths in the stream MUST then be written as the display list's integer quanta. The y-flip of SPEC-050-R-03 MUST be done in integers: a page point (x, y) is written as (x, H − y); a rectangle (x, y, w, h) as (x, H − y − h, w, h); *(0.2, R17 M6)* the same rule applies to coordinates at every nesting level (local coordinates inside a transformed group or run are written as (x, H − y) too), so an affine transform T = [a b c d e f] of SPEC-050-R-05 (y down; x′ = a·x + c·y + e, y′ = b·x + d·y + f, PDF's matrix convention) MUST be written as F·T·F with F(x, y) = (x, H − y), that is **[a  −b  −c  d  e + c·H  H − d·H − f]**; nested transforms then compose correctly (F·T₁·F·F·T₂·F = F·T₁·T₂·F). The linear coefficients are written as exact decimals (at most 16 fractional digits; k/65536 always terminates), and so are e + c·H and H − d·H − f (c·H and d·H are multiples of 1/65 536). *Reasoning:* DP2; flipping in integers keeps text matrices upright (no mirrored glyph matrices for viewers' text extraction to undo). With 12 digits, the error in p is ≤ 5 × 10⁻¹³ pt per quantum, at most about 10⁻⁷ pt across a page.

#### 5.2.4 Primitive mapping
Each SPEC-050 primitive MUST be written as follows (operators per ISO 32000-1 §8.4, §8.5, §9.4):

**SPEC-051-R-20 Rectangle (R).** `x y w h re` then `f`, with the fill colour of R-40.

**SPEC-051-R-21 Path (P).** `m`, `l`, `c`, `h` for move, line, cubic and close; painted with `f` / `f*` (fill, nonzero / even-odd), `S` (stroke), `B` / `B*` (fill then stroke, SPEC-050-R-23). Stroke state written explicitly per stroked path when it differs from the current state: `w` (width), `J` (cap: 0 butt, 1 round, 2 square), `j` (join: 0 miter, 1 round, 2 bevel), `M` (miter limit, exact decimal from 16.16), `d` (dash array and phase in quanta, or `[] 0 d` for solid). The PDF defaults are never relied on (SPEC-050-R-23).

**SPEC-051-R-22 Glyph run (G).** Written as text (R-30 to R-33): `BT`, `/Fn E Tf` with E the run's em size in quanta (SPEC-050-R-06; an integer), `0 Tr`, then `a −b −c d x₀ H−y₀ Tm`, where (x₀, y₀) is the first glyph's origin in page quanta and [a b c d] the linear part of the run's transform (identity when it has none; SPEC-050-R-11 item 4 applies the transform about that origin) *(0.2, R17 M6)*; then the first glyph shown by `<gggg> Tj` (2-byte glyph code, R-31), and for each further glyph a `Td` with the integer delta (dx, −dy) in quanta from the previous glyph's position in the run's own coordinates (R-17) followed by its `Tj`; `ET`. (`Td` moves from the start of the current line, not from the advanced position, so the font's advance widths never move a glyph.) *Reasoning:* per-glyph `Td` keeps every pen position exact; `TJ` adjustments are in thousandths of the font size and would round positions that are not multiples of E/1000.

**SPEC-051-R-23 Image (I).** One image XObject per distinct image hash per file (§5.2.7), placed with `q`, a `cm` that maps the unit square to the destination rectangle (with the image's transform, flipped per R-17's formula), `Do`, `Q`. An image with opacity < 255 (SPEC-050-R-14) MUST be painted with an ExtGState setting `/ca` to opacity/255 (4 fractional digits, shared per value) inside that `q … Q`; `Do` of an image uses the non-stroking alpha *(0.2, R17 M3)*.

**SPEC-051-R-24 Groups (C … E).** A group begin MUST write `q`; then its clip, if any, as the path or `re` followed by `W n` (nonzero, SPEC-050-R-15), in the coordinates in force at the group begin; then its transform as `cm`. If it has opacity < 255, its items MUST be written into a **Form XObject** that is an isolated, non-knockout transparency group (`/Group << /S /Transparency /I true /K false >>`, ISO 32000-1 §11.6.6), painted with `gs` setting `/ca` and `/CA` to the opacity and `Do`. The group end writes `Q`. *(0.2, R17 M2)* The form MUST carry `/Subtype /Form`, a **`/BBox`** (required, ISO 32000-1 §8.10.2) given as integer quanta rounded outwards and containing every item of the group in the form's space (the clip's bounds when the group has a clip, else the items' bounds supplied by the traversal, else the whole page mapped into that space), and its own **`/Resources`** holding exactly the resources it uses (not inherited from the page, which ISO 32000-2 deprecates); no `/Matrix`: in this case the group's transform is written as `cm` at the start of the form's content stream, after the clip has been set outside it. The design relies on the rule that a transparency group XObject starts with alpha constants 1.0 and blend mode Normal (ISO 32000-1 §11.6.6 `[confirm]` section), so the group's `/ca` is not applied twice.

**SPEC-051-R-25 Item alpha.** A literal colour with alpha < 255 MUST be written with an `ExtGState` whose `/ca` (fill) or `/CA` (stroke) is alpha/255 as an exact decimal with 4 fractional digits; ExtGState resources are shared per distinct value. When any page uses alpha, an opacity group, an image with opacity < 255 or an image with a soft mask *(0.2, R17 M3)*, its page dictionary MUST carry a page group `/Group << /S /Transparency /CS cs >>` whose colour space `cs` is the one of R-41, so that viewers blend in sRGB as SPEC-050-R-105 requires `[confirm]` C-051-02 (and that common viewers honour it).

#### 5.2.5 Fonts and the text layer
*Applies SPEC-031-R-66 to R-71 (C-031-07); ENG-113.*

**SPEC-051-R-30 One font resource per face.** Each face key used anywhere in the file MUST be embedded once as a **Type 0** font with encoding `Identity-H` and one descendant CIDFont (ISO 32000-1 §9.7), shared by every page; `.notdef` included. A text run and a music run of the same face share it.

**SPEC-051-R-31 Glyph codes are glyph indices.** The 2-byte code of a glyph MUST equal its glyph index in the original face (SPEC-050-R-11 item 3), and the subset MUST **retain glyph indices** (unused glyphs emptied, not renumbered), with `CIDToGIDMap /Identity` for TrueType outlines. For CFF outlines the embedding form MUST likewise make CID = original glyph index (a CID-keyed CFF or an OpenType `FontFile3`) `[confirm]` C-051-03 (exact form in ISO 32000-1 §9.9 and the subsetter's support). *Reasoning:* content streams then do not depend on the subset; SMuFL alternates and ligatures without code points are addressed directly, as the display list does.

**SPEC-051-R-32 Font programs.** Embedding and subsetting MUST follow SPEC-031-R-66 (fsType) and R-67 (subset to used glyphs plus `.notdef`; subset tag from SHA-256 of face key and sorted glyph indices). Variable faces MUST be embedded as the static instance the face key names `[confirm]` C-051-03. The `W` array MUST give each used glyph's advance in 1/1000 em (exact decimal, 3 fractional digits) from the face's `hmtx` (or CFF) advance, and the font descriptor's flags, bounding box, ascent, descent, cap height and stem values MUST come from the face's own tables (ISO 32000-1 §9.8), or from SMuFL-neutral defaults stated in the code where a music font lacks them.

**SPEC-051-R-33 Text layer.** Every font resource MUST have a `ToUnicode` CMap (ISO 32000-1 §9.10.3): for `text` runs, each glyph maps to the characters of its cluster (SPEC-050-R-11 item 7; ligatures map to all their characters, SPEC-031-R-69); for `music` glyphs, to their SMuFL code point (SPEC-031-R-69; glyphs reached only through an alternate or ligature with no code point map to their base glyph's code point, or U+FFFD if none) `[confirm]` C-051-04 against PDF/A-2u. Because a CMap is per glyph and per font, not per occurrence, every `text` run whose text is not reproduced exactly by decoding its glyphs in order through the CMap (reordered right-to-left text, one glyph used for different characters, characters with no glyph) MUST also be wrapped in `/Span << /ActualText (…) >> BDC … EMC` carrying the run's source text in UTF-16BE with BOM (ISO 32000-1 §14.9.4). A run's text MUST be written in one `BT … ET` block. *Reasoning:* search and copy then work for titles, lyrics and instructions (ENG-113); viewers that ignore ActualText still get the per-glyph CMap.

**SPEC-051-R-34 Fonts that may not be embedded.** As SPEC-031-R-68: the pre-export check (R-05) stops, the user may export with the stand-in; a file that references a non-embedded font is written only if the owner allows the "Don't embed" option (`[owner]` Q-031-10), and then never with the PDF/A option.

#### 5.2.6 Colour
*SPEC-050-R-20, R-120, R-123; Q-050-06.*

**SPEC-051-R-40 Colour encoding.** Literal colours (sRGB, SPEC-050-R-20) MUST be written as follows: a **neutral** colour (R = G = B) as DeviceGray `v g` / `v G` with v = R/255; any other colour as DeviceRGB `r g b rg` / `RG`; components as exact decimals with 4 fractional digits (enough to recover the 8-bit value). Opaque pure black is therefore `0 g`, a single-ink black on any CMYK device (SPEC-050-R-123). The `paper` paint (SPEC-050-R-46a) MUST be written as `1 g`. *Reasoning:* print-shop RIPs convert DeviceGray to the black ink only; an RGB black or grey would become a four-ink "rich" mixture with registration fringes on staff lines. Viewers display DeviceGray v and sRGB (v, v, v) alike `[confirm]` C-051-02 (T-051-09 measures it).

**SPEC-051-R-41 Colour spaces.** Device colour spaces are interpreted as sRGB by the file's convention: with the PDF/A option (R-12) through an `OutputIntent` whose profile is sRGB (R-44); without it, by the viewer's default. The page group colour space of R-25 MUST be DeviceRGB, or the sRGB ICCBased space when the PDF/A option is on `[confirm]` C-051-02.

**SPEC-051-R-42 Colour options.** The PDF export MUST offer, as export options that never change the score: **As in the score** (default; R-40); and, subject to `[owner]` Q-051-03 (= Q-050-06), **All black**: every literal colour on printed layers written as black with its alpha kept, `paper` still white, images unchanged `[confirm]` whether images should become greyscale. CMYK output (conversion with a press profile) is **not** offered in this version; it is `[owner]` Q-051-02 because it needs a CMYK profile with a licence that allows bundling.

**SPEC-051-R-44 The sRGB profile.** Where an ICC profile is needed (PDF/A output intent, ICCBased spaces), it SHOULD be generated by our own tool from IEC 61966-2-1's published parameters in the ICC.1 format (a generator tool under SPEC-906-R-42; D1 bytes), rather than copied from a third party; a third-party profile needs a register row with its licence `[confirm]` C-051-14.

#### 5.2.7 Images
**SPEC-051-R-45 Images.** Each distinct image (by hash) MUST be written once per file. A JPEG whose decoded form is unchanged by SPEC-050's decoding rules (baseline or progressive, greyscale or YCbCr, no embedded profile other than sRGB, no orientation other than the default) MUST be passed through without re-encoding (`/DCTDecode`), keeping only the segments needed to decode it (SOI, DQT, DHT, SOF*n*, DRI, SOS with its entropy-coded data, EOI, and a JFIF `APP0` or Adobe `APP14` marker where present) and dropping every other `APP`*n* segment (Exif, XMP, IPTC, ICC) and every `COM` segment, which can carry GPS positions, names, dates and thumbnails (R-53) *(0.2, R17 M4)*; every other image MUST be written as its decoded 8-bit sRGB pixels (`/FlateDecode`, PNG predictors), with alpha, if any, as a `/SMask` image (ISO 32000-1 §11.6.5.3) — how source profiles, CMYK JPEGs and orientation are decoded is SPEC-050's (R14 m15) `[confirm]` C-051-11. `/Interpolate` MUST be `true` for sampling mode `smooth` and absent for `nearest`; with the PDF/A option it MUST be absent for every image, because PDF/A forbids `true` (ISO 19005-2 §6.2.8 `[confirm]` clause) *(0.2, R17 M5)*. An undecodable image is drawn as SPEC-050-R-172's placeholder. Vector images (logos) are `[owner]` Q-050-07 and not written by this version.

#### 5.2.8 Metadata and privacy
*ENG-113 (document metadata); SPEC-001-R-007, R-158; SPEC-002-R-102; DP4.*

**SPEC-051-R-50 Information dictionary.** The trailer's `/Info` MUST contain only: `/Title`, `/Author`, `/Subject` (each only if non-empty, R-52), `/Creator` and `/Producer` (both "Jubelle Next" and its version), and `/CreationDate` and `/ModDate` per R-142 (both equal, in the fixed-width form `D:YYYYMMDDHHmmSSZ`, UTC). Strings MUST be written in PDFDocEncoding when every character allows it, else UTF-16BE with BOM (ISO 32000-1 §7.9.2).

**SPEC-051-R-51 XMP.** The catalog MUST carry an XMP metadata stream (ISO 32000-1 §14.3.2), uncompressed, with exactly the same values: `dc:title`, `dc:creator`, `dc:description`, `dc:rights` (R-52), `xmp:CreatorTool`, `pdf:Producer`, `xmp:CreateDate`, `xmp:ModifyDate` and `xmp:MetadataDate` (fixed-width `YYYY-MM-DDTHH:MM:SSZ`), `xmpMM:DocumentID` and `xmpMM:InstanceID` as `uuid:` values derived from the file identifier (R-67), and, only with the PDF/A option, `pdfaid:part` and `pdfaid:conformance`. Packet padding MUST be a fixed number of bytes (2 048 spaces `[confirm]`).

**SPEC-051-R-52 What is written.** The values are taken from SPEC-001-R-007 and the layout, as proposed here `[owner]` Q-051-05: Title = score title, followed by " – " and the layout name for a part or custom layout ("I Just Might – Tenor Sax 1"), or " – Parts" for combined parts; Author = composer (with arranger as "composer, arr. arranger" if the owner wants it); Subject = subtitle; rights = copyright. Empty fields are omitted, never written empty.

**SPEC-051-R-53 What is never written.** A PDF (and an SVG or PNG, §5.3, §5.4) MUST NOT contain: file or folder names or paths; the user's account, machine or home-folder name; the time zone or locale; the document identifier or any internal ID (SPEC-001-R-006, R-158); project data (composition name, tags, category, picture; SPEC-001-R-008); metadata fields other than R-52's (instructions and notes, custom fields, lyricist, dedication, publisher… unless they are printed on the page by the layout); timeline markers, linked-passage data, playback passages, proofread findings, comments or anything else of the annotation layers (SPEC-050-R-41); undo history; font file paths or the list of installed fonts; any data from the clock other than R-142's date. Text that the layout prints on the page (title page, headers) is of course in the page content. *Reasoning:* DP4; FB §I and COM-032 apply the same rule to crash reports.

**SPEC-051-R-54 Document language and viewer settings.** The catalog SHOULD carry `/Lang` when the score's default text language is known `[confirm]` SPEC-031 (text language tags), and MUST set `/ViewerPreferences << /DisplayDocTitle true >>` so that viewers show the title instead of the file name.

#### 5.2.9 Multi-page documents, parts, combined parts and batch
*FIL-009, FIL-020, CND-071; REQ Project Organization §3.*

**SPEC-051-R-60 Single layout.** Exporting a layout (full score, a part, a custom layout) MUST write one PDF with its pages in the chosen range (default all).

**SPEC-051-R-61 Individual parts.** Exporting parts MUST write one PDF per selected part layout (default: all parts), each as R-60, into `PDF Exports/Individual Parts` (SPEC-010-R-105).

**SPEC-051-R-62 Combined parts.** Exporting combined parts MUST write one PDF containing the selected part layouts in score order (SPEC-001-R-112 player order), each part's pages consecutive; with a **document outline** (bookmarks, ISO 32000-1 §12.3.3) of one entry per part, titled with the layout name, pointing at its first page; and **page labels** (§12.4.2) so that a viewer's page numbers restart for each part with the part name as prefix ("Tenor Sax 1: 1", … `[confirm]` wording). Each part's pages keep their own sizes. Whether each part starts on a right-hand page (a blank page inserted after an odd-length part when the layouts are two-sided) is `[owner]` Q-051-06; proposed default: no blank pages. All parts share one font resource per face (R-30), so the file is much smaller than the sum of individual parts.

**SPEC-051-R-63 Batch.** One command MUST export, as one job (R-02) with one progress indicator and one pre-export check: the full score, every part, and the combined parts, into their three folders (FIL-020); the user MAY deselect any of the three. Every file of the batch MUST come from the same snapshot (R-02). The full and condensed PDFs of CND-071 MUST be produced the same way, the condensed one from the display document SPEC-083 provides `[confirm]` SPEC-083.

**SPEC-051-R-64 Full score outline.** A full-score PDF of a score with more than one flow SHOULD have one bookmark per flow (its title, or "Movement *n*") at the page where it starts `[confirm]` SPEC-035 for the page of a flow start.

**SPEC-051-R-65 Tagged PDF (later).** The writer MUST NOT claim to be tagged (`/MarkInfo`) in this version. Its structure (per-run BT blocks, `BDC … EMC` spans) MUST leave room for a logical structure tree to be added by SPEC-902 without changing page drawing.

#### 5.2.10 File structure
**SPEC-051-R-66 Layout of the file.** Objects MUST be numbered in a fixed order: 1 catalog, 2 page tree, then per page in order its page object, content stream and any Form XObjects it introduces, then shared resources (ExtGStates, images, fonts and their parts) numbered when first used, then the XMP stream and the information dictionary last (their numbers reserved after the page tree is known `[confirm]` at implementation). A single, flat page tree MAY be used up to 1 000 pages; above that a balanced tree of fan-out 32 `[confirm]`. Content streams, images and font programs MUST be compressed with DEFLATE (zlib, D-04) at a **fixed** level (6) and strategy, with the pinned zlib version and without multithreaded or hardware-specific variants; the XMP stream stays uncompressed. The cross-reference table and trailer are classic (ISO 32000-1 §7.5.4, §7.5.5); line endings LF, except that every cross-reference entry MUST be exactly **20 bytes**: `nnnnnnnnnn ggggg n` (or `f`) followed by a space and LF (ISO 32000-1 §7.5.4 requires a 2-byte end-of-line in each entry) *(0.2, R17 M1)*; dictionary keys in a fixed order per object type.

**SPEC-051-R-67 File identifier.** The trailer MUST carry `/ID [<x> <x>]` (ISO 32000-1 §14.4), both elements equal, where x is the first 16 bytes of the SHA-256 (FIPS 180-4) of the bytes of every object written before the XMP stream, in file order. It MUST NOT be derived from a clock, a random source, a path or the document identifier. *Reasoning:* the identifier then changes exactly when the content changes, which is its purpose, and two exports of the same input agree. (The PDF specification suggests, but does not require, hashing time and path; we omit both for privacy and determinism.)

**SPEC-051-R-68 Size limits.** The writer MUST refuse, with R-132's message, an output whose cross-reference offsets would exceed 10 digits (≥ 10¹⁰ bytes) or whose object count would exceed 8 388 607 (the implementation limit ISO 32000-1 Annex C states `[confirm]`); neither is reachable by a score of PAGES-1000's size.

### 5.3 SVG
*Covers ENG-037; SPEC-031-R-70; R14 m4.*

**SPEC-051-R-80 One file per page.** Each page in the range MUST be written as one standalone SVG file (SVG has no pages). Copy as image (SPEC-023-R-112) MAY use the same writer for a clipped region (SPEC-050-R-131).

**SPEC-051-R-81 Root.** The file MUST be UTF-8 without BOM, begin with `<?xml version="1.0" encoding="UTF-8"?>`, have no DOCTYPE, and have the root `<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" version="1.1" width="Wmm" height="Hmm" viewBox="0 0 Wq Hq">`, where W and H are the page size in millimetres from SPEC-001-R-112 (exact decimals, 4 fractional digits) and Wq, Hq the page size in quanta. All other coordinates are integer quanta in that `viewBox` (DP2); SVG's y-down user space needs no flip (SPEC-050-R-03). The root's first child MUST be `<title>` with R-52's title (and " – page *n*"), and no other metadata element is written.

**SPEC-051-R-82 Allowed subset.** Only these elements MUST appear: `svg`, `title`, `defs`, `g`, `path`, `rect`, `use`, `clipPath`, `image`, and `text` only under R-86's option. Only presentation **attributes** are used (no `style` attribute, no `<style>` element, no CSS); allowed attributes: `id`, `d`, `x`, `y`, `width`, `height`, `transform` (only `matrix(…)`), `fill`, `fill-rule`, `fill-opacity`, `stroke`, `stroke-width`, `stroke-linecap`, `stroke-linejoin`, `stroke-miterlimit`, `stroke-dasharray`, `stroke-dashoffset`, `stroke-opacity`, `opacity`, `clip-path`, `clipPathUnits="userSpaceOnUse"`, `xlink:href`, `preserveAspectRatio="none"`, `image-rendering`, `aria-label`, and under R-86 `font-family`, `font-size`, `font-weight`, `font-style`. Not used: `symbol`, `marker`, `pattern`, gradients, `filter`, `mask`, `foreignObject`, `script`, event attributes, external references of any kind, `%` or unit-suffixed lengths outside the root, named colours, `rgba()`, `currentColor`. *Reasoning:* this is the common core of SVG 1.1 Second Edition and SVG 2 that current browsers and vector editors import alike (DP3) `[confirm]` C-051-05; `xlink:href` (deprecated in SVG 2 but still read by browsers) is chosen because some editors read only it.

**SPEC-051-R-83 Glyphs as outlines.** Every glyph run (both kinds, unless R-86) MUST be drawn as outlines (SPEC-031-R-70): each (face, glyph index) used on the page is defined once in `<defs>` as a `<path id="gF-N">` whose `d` is the glyph outline in **font units**, y up, exactly as SPEC-031-R-129 supplies it (quadratic segments as `Q`, cubic as `C`; fractional CFF coordinates as exact decimals), and each glyph is drawn with `<use xlink:href="#gF-N" transform="matrix(a b c d e f)" fill="…"/>`, where the matrix is the pen position, the run's transform and the scale (E/upm, −E/upm) composed exactly and written as exact decimals with 9 fractional digits (translations in integer quanta). F is the face's ordinal in first-use order on the page, N the glyph index. A face whose fsType forbids outline conversion stops the export (R-05; SPEC-031-R-70). Glyphs of one `text` run MUST be wrapped in `<g aria-label="…">` carrying the run's text, so that assistive tools can read it `[confirm]` SPEC-902. *Reasoning:* SMuFL alternates without code points cannot be named by SVG `text`, and an SVG that needs the music font installed would show the wrong shapes elsewhere (R14 m4).

**SPEC-051-R-84 Other primitives.** Rectangle: `<rect x y width height fill/>`. Path: `<path d>` with `M`, `L`, `C`, `Z` in absolute integer quanta, `fill` (or `none`), `fill-rule`, and for strokes `stroke`, `stroke-width`, `stroke-linecap`, `stroke-linejoin`, `stroke-miterlimit` (always written, SPEC-050-R-23), `stroke-dasharray` and `stroke-dashoffset` when dashed; fill-then-stroke relies on SVG's default paint order. Image: `<image x y width height preserveAspectRatio="none" xlink:href="data:image/png;base64,…">` (JPEG passed through as `image/jpeg` under R-45's condition, otherwise re-encoded PNG of the decoded sRGB pixels by §5.4's encoder), with `image-rendering="optimizeSpeed"` for `nearest` and `opacity` = opacity/255 (4 digits) when the image's opacity is < 255 (*0.2, R17 M3*); an image used twice on a page is defined once in `<defs>` and drawn with `<use>`. Group: an outer `<g clip-path="url(#cK)">` for the clip (the `clipPath` holding one `path` or `rect` in the coordinates of the outer `g`'s parent), an inner `<g transform="matrix(…)" opacity="…">` for transform and opacity (SVG group `opacity` is an isolated group, matching SPEC-050-R-15). *Reasoning:* SVG applies an element's own `transform` before its `clip-path`, so the clip goes on the outer element to keep SPEC-050's "clip in the coordinates in force at the group begin".

**SPEC-051-R-85 Colour.** Literal colours MUST be written as `#rrggbb` (lower case) with `fill-opacity` / `stroke-opacity` = alpha/255 (exact decimal, 4 digits) when alpha < 255. SVG's default colour space is sRGB, which matches SPEC-050-R-120. The `paper` paint and the background follow R-87. R-42's "All black" option applies to SVG too, if the owner wants it.

**SPEC-051-R-86 Live text option.** If the user chooses "SVG with editable text" (SPEC-031-R-70), `text` runs (never `music` runs) MUST be written as `<text>` with `font-family` (the face's family name), `font-size` (E), weight and style, and one `x` and `y` per character from the cluster map's first glyph of each cluster; the pre-export notice MUST list the fonts the file depends on. Right-to-left and complex-script runs MUST stay outlines even under this option `[confirm]` (their per-character positions cannot be stated reliably in SVG 1.1).

**SPEC-051-R-87 Background.** By default the writer MUST draw a white `<rect>` covering the page as the first drawing element, and write `paper` as `#ffffff`. With the **transparent background** option, no background rectangle is written and `paper` follows SPEC-050-R-46a's transparent-output rule, as for PNG (R-104) `[owner]` Q-051-04 for the default.

**SPEC-051-R-88 Deterministic text.** IDs are assigned in first-use order within the file; elements in paint order; attributes in the order of R-82's list; two-space indentation per nesting level and LF line endings; numbers by R-08. The file contains no date. SVG bytes are D1 (§5.7).

### 5.4 PNG
*Covers ENG-037; SPEC-050-R-104, R-106, R-120, R-142; SPEC-901-R-57.*

**SPEC-051-R-100 Source.** PNG pages MUST be rendered by SPEC-050's **reference raster** back-end (SPEC-050-R-82 item 1; exact area coverage R-104, sRGB-encoded blending R-105), one file per page.

**SPEC-051-R-101 Resolution.** The resolution MUST be chosen in dots per inch from 72, 96, 150, 300, 600, or a custom integer from 36 to 1 200; proposed default **300** `[owner]` Q-051-04. The raster scale is dpi/72 device pixels per point; the image size in pixels is the page size in points × dpi/72, rounded half to even (exact rational arithmetic). The file MUST record the resolution in a `pHYs` chunk (unit: metre; pixels per metre = dpi/0.0254 rounded half to even).

**SPEC-051-R-102 Anti-aliasing and hints.** Pixels are SPEC-050-R-104's coverage anti-aliasing with no screen hints, unless the owner chooses crisp lines for PNG (SPEC-050 Q-050-03), in which case R-106's snapping applies as an explicit export option, off by default.

**SPEC-051-R-103 Pixel format.** The writer MUST choose, from the rendered pixels, deterministically: **8-bit greyscale** if every pixel is opaque and neutral; else **8-bit RGB** if every pixel is opaque; else **8-bit RGBA**. Alpha is converted from the renderer's premultiplied values to PNG's unassociated alpha as c = round_half_even(c_p × 255 / a) (c = 0 where a = 0). No palette, no 16-bit, no interlacing.

**SPEC-051-R-104 Background.** Default **white paper**: pixels are composited over opaque white and `paper` is white. **Transparent background** option: no paper is drawn and `paper` follows SPEC-050-R-46a's transparent rule; until SPEC-030 decides for clip-out knock-outs, `paper` masks are drawn white and the option's description says so ("Text over staff lines keeps a small white background") `[confirm]` C-051-12, `[owner]` Q-051-04.

**SPEC-051-R-105 Colour tagging.** The file MUST carry an `sRGB` chunk (rendering intent 0, perceptual) and, for decoders that ignore it, the `gAMA` (45455) and `cHRM` values the PNG specification gives for sRGB `[confirm]` C-051-06; it MUST NOT carry `iCCP` (SPEC-050-R-120).

**SPEC-051-R-106 Encoding.** Chunks in the order `IHDR`, `sRGB`, `gAMA`, `cHRM`, `pHYs`, `tEXt`, `IDAT`…, `IEND`. Each row's filter type MUST be chosen by a fixed rule (the type with the smallest sum of absolute values of the filtered bytes, ties to the lowest type number); DEFLATE as R-66 (pinned zlib, level 6), `IDAT` chunks of a fixed size (65 536 bytes, last one shorter). `tEXt` chunks MUST be only `Title` and `Author` (R-52's values, omitted when empty or not Latin-1-representable) and `Software` ("Jubelle Next" and version). No `tIME` chunk and no other text (R-53).

**SPEC-051-R-107 Bands.** The writer MUST render and encode the page in horizontal bands (proposed 256 rows), streaming filtered rows to the compressor, so that memory stays within R-134 whatever the resolution. Tile invariance (SPEC-050-R-142) guarantees that bands give the same pixels as a whole page.

**SPEC-051-R-108 Size limit.** A page larger than 32 767 pixels on either side MUST be refused with a plain message suggesting a lower resolution `[confirm]` limit (common decoders' limits); at 1 200 dpi this allows pages up to 27 inches.

### 5.5 Where the code comes from
*SPEC-050-R-86, Appendix B; D-22, D-31; DEPENDENCIES policy; SPEC-031-R-124, R-128.*

**SPEC-051-R-120 Properties any choice must have.** Whatever produces the files MUST: accept integer geometry with one page scale (R-17) or at least lose no precision against R-17; write DeviceGray single-ink black (R-40); let us control subset tags, retained glyph indices, `ToUnicode` and `ActualText` from our cluster maps (R-31, R-33; SPEC-031-R-67); apply our fsType decisions (SPEC-031-R-66); produce the same bytes for the same input, including with the PDF/A option (R-67, §5.7); write only the subset of R-11 and R-82; use no shaping or Unicode module of its own (SPEC-031-R-128); and carry a licence allowed by the register's policy (or the owner's approval).

**SPEC-051-R-121 Recommendation (not a choice).** This specification **recommends our own PDF, SVG and PNG writers**, built on registered dependencies only: zlib (D-04) for DEFLATE, HarfBuzz's subsetter (part of D-08) for font subsets with retained glyph indices `[confirm]` C-051-03, pugixml (D-05) for the SVG self-check, and SPEC-050's chosen rasteriser for PNG pixels. *Reasoning:* (1) the input is a closed set of six primitives already shaped like PDF operators (SPEC-050-R-10), so the writers are small (estimate: PDF 3–5 thousand lines, SVG under 1 000, PNG container under 500, `[confirm]` at M05); (2) R-120's properties are then ours by construction; (3) Skia's PDF back-end, the main alternative, is documented by its own API reference as non-reproducible when its PDF/A option is on (a random document UUID) and when its parallel compression is used; it receives single-precision coordinates (SPEC-050-R-07's concern); and whether it can write DeviceGray black, keep glyph indices for SMuFL alternates, and take our `ToUnicode` and subset tags is unknown here `[confirm]` C-051-15; (4) printing (SPEC-052) can hand the OS the same PDF.

**SPEC-051-R-122 The alternative stays possible.** If the owner prefers fewer lines of our own code (with DN-01 and Q-050-01), Skia's PDF and SVG back-ends (D-31, BSD-3-Clause, already a register candidate) MAY be used, provided R-120 is verified for the pinned version; any property it cannot meet MUST be listed in this spec as a deviation before use (expected: PDF bytes D2 instead of D1, R-141). Other permissive candidates seen (to be registered before any use, no owner approval needed for MIT, BSD, Apache-2.0 or zlib licences): PDFio (Apache-2.0 `[confirm]`), libHaru (zlib `[confirm]`; old, limited font support), lodepng (zlib) for PNG. Not recommended: Cairo and PoDoFo (LGPL or MPL: owner approval needed, DN-06 spirit), libpng (its own licence is not on the policy list: registration and a policy reading needed, and not needed for writing).

**SPEC-051-R-123 Decision.** The choice goes with DN-01 and Q-050-01 (Q-051-08). It is `[owner]` only if the chosen library's licence is outside policy item 1. Nothing in this specification depends on the choice except the determinism class of PDF bytes (R-141).

### 5.6 Errors, cancellation, progress, very large scores
*SPEC-002-R-85 (plain messages), §5.8.3 (contained jobs); SPEC-010-R-106; ARCH-R-22; SPEC-900 PB-123.*

**SPEC-051-R-130 Conditions found before writing** are R-05's: one notice, nothing written until answered; "Cancel" leaves no file and changes nothing.

**SPEC-051-R-131 A font that forbids embedding** stops the export with SPEC-031-R-68's message (R-05, R-34). No PDF or SVG ever embeds or outlines such a face (SPEC-031-INV-08).

**SPEC-051-R-132 Write errors.** If writing a temporary file fails (disk full, permission denied, device removed, path too long, R-07's self-check fails, R-68 or R-108 limit), the job MUST delete that temporary file, leave the destination as it was, and tell the user in plain language what happened, that the score and any earlier export are safe, and what to do, e.g. "There isn't enough space on the disk to save *I Just Might – Full Score.pdf*. Nothing was changed. Free some space and export again." (codes behind "Details", SPEC-002-R-85). In a batch, files already completed MUST be kept, the job MUST stop at the first failure, and the message MUST list which files were written and which were not `[confirm]` (alternative: continue with the other files). The free space MAY be checked before starting, against an estimate, to fail early; the estimate never replaces handling the real error.

**SPEC-051-R-133 Cancellation.** The user MAY cancel at any time. The writer MUST reach SPEC-002-R-38's checkpoints (at most 1 ms of CPU apart for a Bulk job) and check for cancellation at each, including between pages, between bands (PNG) and within a page; DEFLATE MUST be fed in slices small enough to keep that spacing *(0.2, R17 M7)*. A library call that cannot be interrupted (the font subsetter) is the one exception, bounded by SPEC-031's P-031-12, and is to be confirmed with SPEC-002 `[confirm]` C-051-17. The job stops within P-051-06; it then deletes its temporary file. Files a batch already completed are kept and listed (as R-132).

**SPEC-051-R-134 Memory.** Writers MUST stream: PDF page content is written and released page by page (fonts, whose subsets need every page's glyphs, are written at the end from the glyph sets collected); SVG per page; PNG per band (R-107). The extra peak of an export MUST stay within SPEC-900 PB-123 (≤ 128 MB for ORCH-40×300) and within P-051-05 for PAGES-1000. Writer buffers are registered with the memory governor (SPEC-002-R-133).

**SPEC-051-R-135 Progress.** The job MUST report progress as a fraction that never decreases, weighted by pages (with font writing counted as a fixed share), updated at least every 250 ms while work is done, with a phase label: "Finishing layout…" while it waits for pending pages (SPEC-050-R-130), "Writing *file*… page *n* of *m*", "Checking…". A batch reports one fraction for all its files.

**SPEC-051-R-136 Contained failures.** An internal failure in a writer MUST be contained to the job (SPEC-002 §5.8.3): temporary file deleted, the document stays open and unchanged, a plain message with "Report a bug" offered.

### 5.7 Determinism
*SPEC-002-R-115, R-185; SPEC-050-R-140; SPEC-901-R-68.*

**SPEC-051-R-140 Pure function.** A file's bytes MUST depend only on: the printed view (canonical form), the page range, the export options, the R-52 values, the face files and image bytes used, the writer version, the pinned zlib and subsetter versions, and the date of R-142. Not on thread count, job order, locale, time zone, clock (except R-142), paths, or the machine.

**SPEC-051-R-141 Classes.** SVG bytes MUST be **D1**. PNG bytes MUST be **D2** (pixels are D2 by SPEC-050-R-140; the encoding of equal pixels is identical on every platform). PDF bytes MUST be **D2** (SPEC-002-R-115) and SHOULD be **D1** when written by our own writer with bundled fonts, because every input except the face files is integer data and the face files are identical (proposed; `[confirm]` with SPEC-002 and SPEC-050-R-140 if adopted). Documents using system or user-installed fonts are excluded from cross-platform comparison (SPEC-050 review R14 m9).

**SPEC-051-R-142 Dates.** The export option **Date** MUST have the values: **now** (default: the clock in UTC, to the second), **fixed** (a given UTC date; the default in `jubelle-cli` test runs and golden tests), and **none** (no date fields written; not allowed with the PDF/A option `[confirm]`). Dates appear only in PDF `/Info` and XMP (R-50, R-51), always in the fixed-width forms given there, so a date change never changes the file's length or any offset.

**SPEC-051-R-143 Canonical comparison form.** For PDF, the variable fields (SPEC-002-R-185) are exactly the date digits of R-50 and R-51; the canonical form replaces each by `0`. SVG and PNG have no variable fields. This answers SPEC-002-R-185's and SPEC-901-R-68's `[confirm]` "PDF metadata allowed to vary".

---

## 6. Invariants

| ID | Invariant | Checked by |
|---|---|---|
| **SPEC-051-INV-01** | No exported file contains an item of a never-printed layer, an overlay or a screen hint (unless R-102's PNG option is on) (R-01; SPEC-050-INV-02). | T-051-06 |
| **SPEC-051-INV-02** | Every face drawn in a PDF is embedded and subset (SPEC-031-INV-08), except under the owner's "Don't embed" option; no face whose fsType forbids it is embedded or outlined (R-32, R-34, R-83). | T-051-04 |
| **SPEC-051-INV-03** | All files of one job come from one snapshot revision (R-02). | T-051-11 |
| **SPEC-051-INV-04** | A destination file is either unchanged or a complete, self-checked file of this job; no partial file survives a failure or a cancellation (R-06, R-07, R-132, R-133). | T-051-12 |
| **SPEC-051-INV-05** | No exported file contains any value on R-53's list. | T-051-10 |
| **SPEC-051-INV-06** | Equal inputs give equal canonical bytes (R-140 to R-143). | T-051-08 |

## 7. Operations and behaviours

| Operation | Steps | Errors |
|---|---|---|
| Export PDF (one layout) | snapshot (R-02) → wait for complete pages → pre-export check (R-05) → write pages, then fonts, XMP, Info, xref, trailer → self-check (R-07) → replace (SPEC-010-R-106) | R-130 to R-136 |
| Export parts / combined parts | as above, one file per part (R-61) or one file for all (R-62) | as above |
| Batch (score, parts, combined; or full and condensed) | one snapshot, one check, one progress (R-63); files written one after another | first failure stops the batch; completed files kept and listed (R-132) |
| Export SVG | per page (R-80 to R-88), each file self-checked and replaced | R-131 (fsType forbids outlines), R-132 |
| Export PNG | per page, in bands (R-100 to R-108) | R-108 size limit, R-132 |
| Cancel | job stops within P-051-06; its temporary file deleted (R-133) | — |
| `jubelle-cli export` | as the commands above, with `--date fixed:<ISO 8601>` default in test runs (R-142) and the same options, including explicit answers to the pre-export check (R-05a); used by benchmarks and goldens (ARCH-R-03) | non-zero exit code with the message; pre-export items without an answer: nothing written, non-zero exit (R-05a) |

## 8. Performance and quality targets

Under SPEC-900's conditions (RM-W, RM-M; HOT unless stated; median of SPEC-900-R-52's runs). Each new row is proposed to SPEC-900 `[confirm]` (Appendix A). Targets are estimates from the work involved, to be confirmed at M05 on the reference machines.

| ID | What | Document | Target (MUST) | Serves |
|---|---|---|---|---|
| P-051-01 | PDF writing share of a full-score export: from a complete display document to a verified file (writing, subsetting, compression, self-check; excludes emission, SPEC-050 T-10) | ORCH-40×300 | ≤ 1.5 s (SHOULD ≤ 0.8 s); subsetting within SPEC-031 P-031-12 (≤ 300 ms) | PB-090 (≤ 3 s end to end) |
| P-051-02 | Full score and all 17 parts, separate files | BB-18×200 | within PB-092 (≤ 5 s) | PB-092 |
| P-051-03 | Batch: full score, 17 parts and combined parts | BB-18×200 | ≤ PB-092 + 1 s | new row |
| P-051-04 | PDF of a 1 000-page score | PAGES-1000 | within PB-093 (≤ 30 s) | PB-093 |
| P-051-05 | Extra memory peak during export | ORCH-40×300 / PAGES-1000 | ≤ 128 MB (PB-123) / ≤ 256 MB | PB-123; new row for PAGES-1000 |
| P-051-06 | Cancellation: from the user's Cancel to the job stopped and its temporary file deleted, excluding the remainder of a font-subset call in progress, which is reported separately (R-133; *0.2, R17 M7*) | any | p95 ≤ 250 ms | new row |
| P-051-07 | SVG, every page, 4 workers | ORCH-40×300 | ≤ 3 s | new row |
| P-051-08 | PNG at 150 dpi / 300 dpi, densest page, 1 thread (render + encode) | ORCH-40×300 | ≤ 250 ms / ≤ 800 ms (render share: SPEC-050 T-13) | new row |
| P-051-09 | PNG at 300 dpi, every page, 4 workers | ORCH-40×300 | ≤ 0.3 s × page count | new row |
| P-051-10 | File size (SHOULD): PDF page content after compression, average per page, fonts excluded; all font data per file | ORCH-40×300 | ≤ 60 KB per page; ≤ 400 KB per face | reported |
| P-051-11 | File size (SHOULD): SVG, densest page | ORCH-40×300 | ≤ 2 MB | reported |

**Quality targets.** QT-051-01: PDF and SVG pages, rasterised by the test rasterisers, equal the reference raster of the same page within SPEC-901-R-72's tolerances (no rounding of geometry in either file, DP2). QT-051-02: SPEC-901-R-58's glyph-metric goldens pass through the PDF path for every bundled music font (ROADMAP M05 exit; BUG-002). QT-051-03: text extracted from a PDF equals the source text of every `text` run (T-051-05).

## 9. Test obligations

All on Windows x86-64 and macOS arm64 (SPEC-901-R-100), through `jubelle-cli` in fixed-date mode unless stated. Test tools are those of SPEC-901 §5.24; tools named here and not yet listed there are proposed for it (Appendix A) and registered before use; **none that costs money or needs a licence outside policy item 1 is chosen** (veraPDF only if the owner wants PDF/A, Q-051-01).

**Golden formats** (proposed to SPEC-901):
- **G9 PDF check record** (SPEC-901-R-68), extended with: PDF version line; per page MediaBox and TrimBox; fonts (face, subset tag, glyph count, fsType); `ToUnicode` present per font; colour operators used (to show black is `g`); Info and XMP values; `/ID`.
- **G9a PDF dump (new):** a canonical text dump made by a test-side parser of ours: objects in file order, dictionaries with keys sorted, streams decompressed, content streams one operator per line, font programs and images as SHA-256 only, dates replaced (R-143). Committed as a text golden (SPEC-901-R-39), so a change shows as a readable diff.
- **SVG:** the files themselves are text goldens (D1).
- **PNG:** G4 (SPEC-901-R-57) for pixels, plus a chunk listing (types, lengths, `IHDR` and `pHYs` values, text chunks) as a text golden.

| ID | Verifies | Method |
|---|---|---|
| T-051-01 | R-10, R-11, R-15, R-24, R-66, R-67, R-68 | Structural check of every exported PDF in the suite with qpdf (`--check`, Apache-2.0 `[confirm]`); our G9a parser finds no forbidden key or object kind, every cross-reference entry is 20 bytes, every Form XObject has `/BBox` and `/Resources` (*0.2, R17 M1, M2*); boxes to 0.01 mm; `/ID` recomputed by the test from the file equals the written one |
| T-051-02 | R-17, R-20 to R-25, QT-051-01 | Hand-built scenes with every primitive, cap, join, miter limit, dash, fill rule, clip, transform (including 90°, arbitrary rotations and reflections, nested, on text, images and paths; *0.2, R17 M6*), nested opacity groups, alpha and image opacity: G9a goldens (`verified`, written by hand from ISO 32000-1); PDF rasterised by the test PDF rasteriser (PDFium, BSD-3-Clause `[confirm]`, or the OS renderers) vs the reference raster within SPEC-901-R-72; group opacity shows no darker overlap (SPEC-050 T-050-16) |
| T-051-03 | R-22, R-30 to R-32, QT-051-02 | G4g through the PDF path (SPEC-901-R-58) for every bundled music font; JT-SMUFL-1 alternates and ligatures without code points drawn correctly; content streams identical with and without other glyphs in the subset (retained indices) |
| T-051-04 | R-05a, R-32, R-34, R-83, R-131, INV-02 | SPEC-031 T-031-13 with the JT-FSTYPE fonts for PDF and SVG: embedding per fsType, export stopped with the message for restricted faces, subset glyph sets exact, subset tags equal across runs and platforms |
| T-051-05 | R-33, QT-051-03 | Text corpus TC-1 (SPEC-031) in title, lyric and expression positions: text extracted with the test rasteriser's text API (PDFium `[confirm]`) equals the source text per run, including ligatures, right-to-left runs and combining sequences; `ActualText` present exactly where R-33 requires; manual spot check in Acrobat Reader, macOS Preview and a browser viewer (copy and search) `[confirm]` C-051-04 |
| T-051-06 | R-01, INV-01 | SPEC-050 T-050-05 for PDF, SVG and PNG: documents with every annotation layer populated export files whose drawing equals the printed-only raster and whose G9a dump, SVG text and PNG text chunks contain no annotation item or text (link labels, marker names) |
| T-051-07 | R-40 to R-42 | Neutral colours written as DeviceGray and others as DeviceRGB (G9a); a CMYK separation preview of black staff lines shows the black plate only (by our test-side conversion of the content stream's operators); "All black" option if adopted |
| T-051-08 | R-08, R-140 to R-143, INV-06 | Export twice, with 1 and 16 threads, in two locales and time zones: canonical bytes identical (PDF, SVG, PNG); SVG and (if R-141's SHOULD is met) PDF identical across Windows and macOS; changing only the date changes only date digits and no length or offset |
| T-051-09 | R-40, R-25 | Viewer check: DeviceGray v and sRGB (v, v, v) display alike, and blending of alpha items matches SPEC-050 T-050-15, in PDFium and the OS renderers (measured); in Acrobat Reader, Preview, Chrome and Firefox (owner or agent screenshots, manual) |
| T-051-10 | R-50 to R-53, INV-05 | A score whose every metadata field, project field, custom field, instruction, timeline marker and link label holds a unique marker string, saved under a path holding another, with a title-frame JPEG whose Exif (GPS, artist), XMP and `COM` segments hold more (*0.2, R17 M4*): no exported file contains any marker except those R-52 allows, nor the path, user name or time zone (byte search of raw and decompressed content); the passed-through JPEG still decodes to the same pixels |
| T-051-11 | R-02, R-60 to R-64, INV-03 | Batch while edits are applied by a script: every file carries the start snapshot's revision (G9a of each part equals a part exported alone from that snapshot); combined-parts outline and page labels per R-62; file names per R-09 |
| T-051-12 | R-06, R-07, R-132, R-133, R-136, INV-04 | Fault injection in the platform file layer (SPEC-901 §5.12): disk full at random offsets, permission denied, device removal, a corrupted byte before the self-check, cancellation at random pages and bands: destination unchanged or complete, no temporary file left, earlier files of a batch kept and listed, messages from SPEC-901-R-24's deny-list check |
| T-051-13 | R-80 to R-88 | Every SVG parsed by pugixml and checked by a test-side allowlist of R-82's elements and attributes; rendered by headless Chrome and Firefox and by a permissive SVG renderer (resvg, licence `[confirm]`) vs the reference raster within SPEC-901-R-72; opened in Inkscape (GPL, run as a separate program, never linked, `[confirm]` coordinator) and in Illustrator or Affinity if available (manual, owner, no purchase) |
| T-051-14 | R-100 to R-108 | PNG: decode with zlib and compare pixels to the reference raster exactly (same platform); colour type per R-103; `sRGB`, `gAMA`, `cHRM`, `pHYs` values; no `tIME`; band rendering equals whole-page rendering; size limit message |
| T-051-15 | R-12 (only if Q-051-01 = yes) | PDF/A-2b (and -2u if chosen) validation with veraPDF (MPL-2.0 option, owner approval) on the whole suite; until then not run and reported "not run" (SPEC-901-R-160) |
| T-051-16 | R-134, R-135, §8 | Benchmarks B-RENDER-2 (PB-090, PB-092, PB-093, PB-123) and proposed B-SVG, B-PNG, B-EXPORT-CANCEL; progress fractions monotone and ≥ 4 updates per second (job log) |
| OC-051-01 | owner check, M05 | The symbol-sheet PDF per bundled font (SPEC-050 T-050-24, SPEC-031 OC-031-01) is produced by this writer; the owner opens it in his usual viewer and, if available, prints it |

## 10. Open questions

### 10.1 For the owner `[owner]`
| ID | Question | Proposal meanwhile |
|---|---|---|
| Q-051-01 | **Archival PDF (PDF/A-2b, maybe -2u):** do you want this option? Writing it costs nothing, but checking it properly needs the standard's text (sold by ISO, price `[confirm]`) and a validator whose usable licence (MPL-2.0) needs your approval. | files are written PDF/A-ready but claim nothing (R-12) |
| Q-051-02 | **CMYK for print shops:** is "black ink only for black and greys" (R-40) enough, or do you send coloured scores to print shops that need CMYK files? CMYK needs a press colour profile whose licence allows bundling. | black and greys single-ink; colours stay RGB |
| Q-051-03 | **"Print all colours as black"** (also Q-050-06): offer it in PDF (and SVG, PNG) export? | offered, off by default, if you agree |
| Q-051-04 | **PNG defaults:** 300 dpi? White paper or transparent background? (With a transparent background, text over staff lines keeps a small white patch until the engraving rules can cut the lines instead.) | 300 dpi, white |
| Q-051-05 | **PDF document properties:** title (with the part name for parts), composer as author, subtitle as subject, copyright. Add the arranger ("composer, arr. arranger")? Anything else? The export date is written in UTC (no time zone). | as listed, arranger not added |
| Q-051-06 | **Combined parts:** start every part on a right-hand page (blank pages added) when parts are two-sided? | no blank pages |
| Q-051-07 | **SVG:** white background by default? Do you need the "editable text" SVG option at all? | white; option offered |
| Q-051-08 | **Who writes the files** (with DN-01 and Q-050-01): our own writers (recommended, R-121) or Skia's PDF and SVG back-ends (R-122). No licence question either way. | own writers |
| (Q-031-10) | "Don't embed" for a font that forbids embedding (SPEC-031) | not offered |

### 10.2 Items to confirm `[confirm]`
| ID | Item | Where settled |
|---|---|---|
| C-051-01 | Section numbers of ISO 32000-1/-2, SVG 1.1/2 and PNG (3rd ed.) cited here; ISO 32000-1 Annex C limits (R-68) | reviewer with web access |
| C-051-02 | PDF/A-2 rules this design relies on: DeviceGray and DeviceRGB with an sRGB output intent; page transparency group colour space; XMP padding; whether "no date" is allowed; and that common viewers show DeviceGray v as sRGB (v, v, v) (R-12, R-25, R-40, R-41, R-142) | reviewer; T-051-09 |
| C-051-03 | Embedding form for CFF and CFF2 outlines with CID = glyph index; HarfBuzz subsetter's retained-glyph-index and instancing support at the pinned version (R-31, R-32, R-121) | M05 implementation |
| C-051-04 | `ToUnicode` for music glyphs without code points (base code point or U+FFFD) vs PDF/A-2u; `ActualText` support in common viewers (R-33) | SPEC-031 (R-69), T-051-05 |
| C-051-05 | That R-82's subset, `xlink:href` and the outer/inner group arrangement import correctly in current browsers, Inkscape, Illustrator, Affinity (R-82, R-84) | T-051-13 |
| C-051-06 | PNG chunk values and the recommendation to write `gAMA`/`cHRM` with `sRGB`; decoder size limits (R-105, R-108) | reviewer; T-051-14 |
| C-051-07 | PDF bytes as D1 (R-141): SPEC-002-R-115, SPEC-050-R-140; PDF variable fields = date digits only (R-143): SPEC-002-R-185, SPEC-901-R-68 | SPEC-002, SPEC-050, SPEC-901 revisions |
| C-051-08 | New SPEC-900 rows P-051-03 to P-051-09 and benchmarks B-SVG, B-PNG, B-EXPORT-CANCEL | SPEC-900 |
| C-051-09 | New golden G9a, the G9 extensions, test tools qpdf, PDFium, resvg, headless browsers, Inkscape (as an external program) | SPEC-901 §5.24, DEPENDENCIES |
| C-051-10 | R-05 as the single mechanism for SPEC-031-R-119 and SPEC-050-R-171 (C-031-11, C-050-15) | SPEC-031, SPEC-050 |
| C-051-11 | Image decoding (profiles, CMYK JPEG, orientation; R14 m15) and the pass-through condition (R-45) | SPEC-050 |
| C-051-12 | Knock-outs as clip-outs for transparent outputs (SPEC-050-R-46a) | SPEC-030 |
| C-051-13 | File names (R-09), the default answer to "Replace / Keep both" (SPEC-010 O-13), batch stop-or-continue (R-132) | SPEC-054, SPEC-010, SPEC-09x |
| C-051-14 | sRGB ICC profile generated by our own tool vs a registered third-party profile (R-44) | coordinator, SPEC-906 |
| C-051-15 | Skia's PDF back-end: colour operators written, glyph-index addressing, `ToUnicode` source, subset tags, document ID without the PDF/A option (only if R-122 is chosen) | M05, if needed |
| C-051-16 | Page size in quanta vs MediaBox (R-16); page of a flow start for bookmarks (R-64); score text language (R-54) | SPEC-050, SPEC-035, SPEC-031 |
| C-051-17 | *(0.2, R17 M7)* An exception to SPEC-002-R-38's 1 ms checkpoint spacing for an uninterruptible library call (the font subsetter, bounded by P-031-12), or running each subset as its own small job | SPEC-002 |

### 10.3 Uncertainties stated plainly
- The performance targets of §8 and the writer size estimates of R-121 are estimates, not measurements.
- The author could not re-read the PNG specification in this session (the fetch was not approved), and re-read only the PDF Association's page on ISO 32000-2's availability and Skia's `SkPDF::Metadata` API page; the other standard details are from the author's knowledge of the published texts and are marked `[confirm]`.
- Whether DeviceGray and RGB blending look identical in every viewer is a measured question (T-051-09), not settled here.

### 10.4 Proposed changes to SPEC-001 (owner-approved; listed only)
None. Everything this specification needs from the model (metadata fields R-007, layouts and page setup R-112, frames and images R-124, colours R-005) exists in SPEC-001 v0.4.

## 11. Change log
| Version | Date | Author | Changes |
|---|---|---|---|
| 0.1 | 9 Dec 2026 | fresh specification agent (`sessions/2026-12-09-A-SPEC-051-pdf-svg-png.prompt.md`) | First Draft. Web: pdfa.org (sponsored standards: ISO 32000-2 at no cost) and api.skia.org (`SkPDF::Metadata`) read; the W3C PNG page could not be fetched (approval not given); remaining section numbers `[confirm]` (C-051-01). |
| 0.2 | 9 Dec 2026 | Review R17 (fresh agent; `reviews/SPEC-051-review-R17.md`) | Major fixes applied, numbering kept: R-66 20-byte cross-reference entries (M1); R-24 Form XObject `/BBox`, own `/Resources`, transform inside the form, alpha reset relied on (M2); image opacity in R-23 and R-84, page-group condition in R-25 (M3); R-45 JPEG pass-through drops metadata segments (M4); `/Interpolate` absent with PDF/A, R-12 exception noted (M5); exact flip formula F·T·F in R-17, text matrix and first glyph in R-22, operator syntax `0 Tr` (M6); R-133 checkpoints per SPEC-002-R-38, new C-051-17, P-051-06 note (M7); new R-05a pre-export check without a user, §7 CLI row (M8); tests T-051-01, T-051-02, T-051-04, T-051-10 extended. 20 Minor findings left open for the next revision. Status **Reviewed (agent)** (no Blocker). |

---

## Appendix A: Proposed changes to other documents (not edited here)
- **SPEC-002:** R-115 and R-185: PDF variable fields are the date digits only (R-143); PDF bytes D1 when our writer and bundled fonts are used (R-141).
- **SPEC-031:** R-69 and R-70 settled as R-33 and R-83; R-119's notice and SPEC-050-R-171's stop are one pre-export check (R-05); C-031-07 answered except C-051-03 and C-051-04.
- **SPEC-050:** R-130's SVG row: glyph runs as outlines (R-83; R14 m4); R-140's PDF row (R-141); C-050-05 answered (R-17 exact page scale, R-40 single-ink black, R-05 export stop, R-45 images, R-143 metadata).
- **SPEC-900:** rows P-051-03 and P-051-05 to P-051-09; benchmarks B-SVG, B-PNG, B-EXPORT-CANCEL.
- **SPEC-901:** G9 extensions and G9a; R-68's `[confirm]` answered by R-143; test tools of §9 in §5.24; T-051-15 only if Q-051-01 = yes; the extra memory row for PAGES-1000.
- **DEPENDENCIES:** if R-121 is followed, no new shipped dependency (D-04, D-05, D-08 only); test-only tools as listed.
- **ROADMAP M05:** "Skia back-ends (… PDF with font subsets, SVG, PNG)" to read "PDF, SVG and PNG writers (SPEC-051, library choice Q-051-08)"; the PDF/A exit criterion depends on Q-051-01.
