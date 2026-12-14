# SPEC-012: MusicXML import and export

| Field | Value |
|---|---|
| ID | SPEC-012 |
| Title | MusicXML import and export (files, compressed `.mxl`, the clipboard flavour), import report, robustness, round trip |
| Status | **Reviewed (agent)** (not yet approved by the owner) |
| Version | 0.5 |
| Date | 5 Dec 2026 (0.2: 8 Dec 2026; 0.3: 9 Dec 2026; 0.4: 10 Dec 2026; 0.5: 12 Dec 2026) |
| Authoring session | `sessions/2026-12-05-A-SPEC-012-musicxml.prompt.md`, fresh specification agent, environment ENV-A |
| Reviewers | R12 (`sessions/2026-12-08-R12-review-SPEC-012.prompt.md`), fresh agent; review in `reviews/SPEC-012-review-R12.md`. All Major findings (M1 to M13) applied in version 0.2; no Blocker found; Minor findings open except m3, m4 and part of m1 (§11). |
| Roadmap | order 12; milestone **M04** (ROADMAP §M04; D-009 numbering) |
| Depends on | SPEC-001 v0.5 (model, by requirement ID; *0.2*: re-checked against v0.4, no cited ID changed meaning; *0.5*: v0.5, Approved (owner), OD-912, adds the objects used by R-74 and R-97); SPEC-002 v0.2 (untrusted input, R-87, R-130, R-131; new documents built off E, R-50; determinism D1, R-115); SPEC-010 v0.3 (format registry and importer/exporter shape, R-113 to R-116; ZIP hostile-package rules, R-07, R-08; export destinations, R-105, R-106; fingerprints, R-97); SPEC-020 v0.3 (an import into a new document starts an empty history, R-117); SPEC-021 v0.3 (rhythm notation engine §8, automatic spelling §12.6, paste R-099, R-105); SPEC-023 v0.2 (clipboard flavours R-108, R-111, R-113, R-114, R-116, R-117; C-06); SPEC-141 (links are not exported, R-58, R-85); SPEC-900 v0.2 (PB-055, PB-056, PB-095, PB-124); SPEC-901 v0.2 (R-34, R-62, R-70, R-83 to R-87, R-114 to R-117) |
| Inventory items covered | **Primary:** FIL-005 (MusicXML import), FIL-006 (MusicXML export), FIL-022 (compressed and uncompressed), FIL-052 (MusicXML 4.0 import and export with round-trip tests), FIL-030 (Noteflight import, through its MusicXML), FIL-028 (import report and duplicate detection; shared with SPEC-010 §5.16). **Test side:** FIL-048 (owner's Noteflight exports), FIL-018 (real-world compatibility; shared with SPEC-901). **Shared:** NOT-028 (exchange with other programs through the clipboard; SPEC-023 owns the clipboard service), FIL-029 (metadata mapping), CND-057 (export writes the players' music, never the condensed presentation). **Mapping only (the data is SPEC-001's):** the notation items SPEC-001 covers (NOT-004 to NOT-085 as listed in its header), ENG items whose stored data has a MusicXML form (breaks, page setup, frames: ENG-068 to ENG-073), PLY items with a MusicXML form (tempo, swing, repeat structure). **Explicit non-goals:** FIL-004 (base-program format, DN-04), FIL-021 (MNX), FIL-053 (MIDI: SPEC-013). |

## 0. Summary for the owner (plain language)

MusicXML is the common language notation programs use to exchange scores. This document says exactly how Jubelle Next **reads** MusicXML files (from current Jubelle, Noteflight and any other program) and **writes** them, and what happens to every kind of marking on the way in and out.

The main choices, and why:
1. **Reading is defensive.** A MusicXML file can come from anywhere, so Jubelle treats it as untrusted: it never follows links inside the file, never lets a file grow without limit while it is being read, and never crashes on a bad file. A damaged file is read as far as it safely can be, and you are told what was left out.
2. **Every import ends with a report in plain words**: "Bar 12, Trumpet 2: a triplet that crossed the barline was written as ordinary notes", grouped and counted, so you can check the few places that need a look. Nothing is dropped silently.
3. **Import is one step.** The imported score is built off-screen and appears complete; Undo history starts with it. A failed import leaves nothing behind.
4. **Writing follows the MusicXML 4.0 standard** and puts transposing instruments in written pitch with their transposition, as other programs expect. Files are the same, byte for byte, every time you export the same score with the same options.
5. **What MusicXML can't carry is listed, not hidden.** Linked passages, playback passages, recorded tempo, timeline markers, condensing and similar Jubelle features have no place in MusicXML. When you export, a short summary says which of them your score uses and that they stay only in the Jubelle file.
6. **Round trips are tested.** For everything MusicXML can express, a score exported and imported again must come back the same; this is checked automatically on a large set of test scores at every build.
7. **Copy and paste with other programs** uses MusicXML on the clipboard.

Questions for you are in §10.1.

---

## 1. Scope and non-goals

### 1.1 Scope
This specification defines:
- the **formats** read and written: MusicXML 1.0 to 4.0, partwise and timewise, uncompressed and compressed (`.mxl`); MusicXML 4.0 partwise written (§5.1);
- the **reader pipeline**: recognition, secure XML parsing, limits, timewise conversion, interpretation, building the document through the edit layer, validation (§5.2, §5.3);
- the **import report** and its codes (§5.4, Appendix B);
- the **mapping** in both directions between MusicXML and the SPEC-001 model, by SPEC-001 requirement IDs (§5.5 to §5.9);
- what Jubelle-only data is lost on export and how the user is told (§5.10);
- the **writer**: document structure, divisions, determinism, compressed packaging, options (§5.11);
- the **clipboard flavour** of SPEC-023 (§5.12);
- **interoperability**: what the reader tolerates, stated from the public specification and files we author (§5.13, Appendix C);
- **round-trip** guarantees and the definition of "equivalent" (§5.14, Appendix A);
- performance targets (§8) and test obligations (§9).

### 1.2 Non-goals (and where they go)
| Not defined here | Belongs to |
|---|---|
| The model itself | SPEC-001 |
| File-type recognition registry, the importer and exporter function shapes, the shared ImportReport record, export destinations, duplicate-import fingerprints | SPEC-010 §5.16 (used here) |
| The clipboard service, flavour choice at paste, staleness, the private flavour | SPEC-023 §5.12 to §5.14 (this spec supplies the MusicXML encoder and reader) |
| What a paste does to the music | SPEC-021 §10 |
| Dialogs, menus, the report window's look, the export dialog | SPEC-09x (application) |
| Automatic beaming, accidental display, stem directions, layout positions | SPEC-03x (this spec uses their results on export and compares with them on import) |
| The instrument catalogue (types, names, sounds) | catalogue specification (SPEC-09x) `[confirm]` |
| MIDI files | SPEC-013 |
| MNX (FIL-021) | watched; not in this version (ARCHITECTURE §13.1) |
| MuseScore-format files (FIL-004) | DN-04 (provisional: none) |
| The test corpus rules, normalised-MusicXML comparison tool, fuzzing harness | SPEC-901 (this spec states its own obligations under them) |

---

## 2. Inputs used

**Owner requirements (permitted inputs):**
- `inputs/user/2026-12-01 Jubelle Next - Begin the Independent Development Process.md` [BR]: §3 "MusicXML import and export", "MIDI import and export"; §8 benchmarks (compare the same documents).
- `inputs/user/2026-11-14 Requirements (authoritative).md` [REQ]: custom timeline markers "must never appear in the printed score or exported sheet music"; Project Organization (exports go to the project's export folders, never automatically); Linked passages; repeat playback controls (§5).
- `inputs/user/2026-12-01 Owner messages (verbatim).md` [OM].
- `inputs/screened/feature-brief.md` [FB]: §G ("MusicXML and Noteflight import… needs testing with the owner's real Noteflight exports. Importing the same file twice must not duplicate it; an import report is shown"); §T (Export menu); §AI (the owner's test: "PDF, MusicXML and MIDI export, then re-import"); §Y, §AB (swing marking and text never silently changes playback).
- `inputs/screened/condensing-requirements.md` [CR] Parts: "MusicXML and MIDI export: the players' music."

**Repository documents:** `architecture/ARCHITECTURE.md` [ARCH] §13.1, ARCH-R-38, ARCH-R-58; `architecture/BENCHMARKS-AND-TESTING.md` [BENCH-T] §1 (path E1a), §2, §3.2, §3.5; `ROADMAP.md` §M04 and the spec catalogue; `DECISIONS.md` (D-009, DN-04, DN-35); `DEPENDENCIES.md` (D-04 zlib, D-05 pugixml, D-11 MusicXML schema); `LEGAL_RISKS.md` (LR-06); `FEATURE_INVENTORY.md`; the specifications listed in the header.

**Public standards (used under their own terms, LR-06):**
- W3C Music Notation Community Group, *MusicXML 4.0*, Final Community Group Report, 1 June 2021 (W3C Community Final Specification Agreement), including its tutorial pages, element and data-type reference, `musicxml.xsd`, `container.xsd`, `sounds.xml`, and version history pages for 3.1 and 4.0. Pages read for this draft (5 Dec 2026): the specification index; "Compressed .MXL Files" (the `mimetype` entry, `META-INF/container.xml`, rootfiles, media types, extensions); "Version 4.0" (new elements: `concert-score`, `for-part`, `part-clef`, `part-transpose`, `instrument-change`, `swing`, `listen`, `listening`, `numeral`, `player`, `part-link`, and others; `function` deprecated; empty `multiple-rest` disallowed; clef sign `none` deprecated; DTDs deprecated in favour of XSD); "Version 3.1" (`mimetype` entry introduced; `.musicxml` recommended; recommended Uniform Type Identifiers introduced, values not listed on that page). Everything else about the format is from the public reference as the author knows it and is marked `[confirm]` where a detail matters and was not re-read (the web became unavailable during drafting).
- IANA media-type registrations `application/vnd.recordare.musicxml+xml` (extension `xml`; security considerations of RFC 3023 §10) and `application/vnd.recordare.musicxml` (extension `mxl`; Macintosh file type code `MXML`; security considerations of compressed and ZIP-based formats). Neither registration lists a Uniform Type Identifier or a Windows clipboard name.
- W3C public mailing list `public-music-notation-contrib`, message of April 2017 proposing the Uniform Type Identifiers `org.w3c.music-notation.musicxml` and `org.w3c.music-notation.musicxml.uncompressed` (a proposal in the group's public discussion; whether these are the final recommended values is `[confirm]`).
- W3C, *Extensible Markup Language (XML) 1.0* (Fifth Edition): well-formedness, encodings, DTDs and entities.
- RFC 3023 / RFC 7303, *XML Media Types*, security considerations (entity expansion, external references).
- PKWARE, *APPNOTE.TXT* (ZIP), as used by SPEC-010.
- SMuFL 1.4 (glyph names used in `smufl` attributes).
- Microsoft Learn, *Clipboard Formats* / *RegisterClipboardFormat*; Apple Developer Documentation, *NSPasteboard* and *Uniform Type Identifiers* (general platform facts; not re-read for this draft, `[confirm]`).

**Literature:** Elaine Gould, *Behind Bars* (Faber Music, 2011) for notation conventions used when a file's data must be interpreted (pickups, irregular bars, cue notes, transposing scores). OWASP, *XML External Entity Prevention Cheat Sheet* and the general literature on "billion laughs" entity expansion and ZIP bombs (cited for the attack classes only).

**Not used:** no source code, test files, sample files or internal documentation of any notation program, and no MusicXML library's source code. No other program's MusicXML output was examined for this draft; statements about "files from other programs" are about what the public specification permits, and are to be confirmed by black-box observation (§5.13) within SPEC-901's corpus rules.

---

## 3. Design principles (the reasoning behind this specification)

**MP1. The file is untrusted; the reader is a parser, not an interpreter of instructions.** A MusicXML file is data from anywhere (SPEC-002-R-87). XML offers mechanisms that let a file make the reader fetch other files or expand text without bound (external entities, DTD entity expansion). None of them is needed for music, so the reader **turns them all off** rather than trying to use them safely. Every resource the reader consumes is bounded before it is allocated (SPEC-002-R-130).

**MP2. Two stages: faithful reading, then musical interpretation.** Stage 1 turns bytes into a bounded element tree and checks only XML-level validity. Stage 2 interprets the tree **one measure of one part at a time** into a staging representation, repairing what it can and recording every repair. Only stage 3 builds the SPEC-001 document, through the edit layer, as one transaction validated by the full validator. *Reasoning:* errors at each stage have different remedies (reject the file; repair a bar; refuse an invariant), and a measure-local interpreter makes partial recovery natural: one bad measure costs one bar, not the file.

**MP3. Store intent, derive presentation (SPEC-001 P4) applies to imported data too.** A MusicXML file states everything explicitly: every beam, stem, accidental and position. Storing all of it as overrides would freeze the layout and make the score behave unlike a score made in Jubelle. So the importer keeps a file's presentation choice **only where it differs from what Jubelle would derive**, and keeps none of the file's absolute positions. The exporter, conversely, writes Jubelle's derived presentation explicitly, because other programs expect it.

**MP4. Concert pitch inside, the reader's convention outside.** The model stores concert pitch (SPEC-001-R-056); MusicXML normally stores written pitch plus a `transpose` element. Conversion is exact through spelled intervals (SPEC-001-R-004), so no spelling is lost in either direction.

**MP5. Nothing is lost silently.** Every element the reader skips, approximates or repairs produces a report entry (SPEC-002-R-80); every kind of Jubelle data the writer cannot express is named in the export summary. The report is written for the owner, not for a programmer.

**MP6. Determinism.** The same snapshot and options always give the same bytes (SPEC-002 D1), so exports are golden-testable and diffable (SPEC-901-R-61).

**MP7. Tolerance is principled.** The reader accepts what the public specification allows (including all its optional elements and defaults) and a named, tested list of common deviations (Appendix C), each with a defined interpretation. It does not guess at undocumented meanings.

**MP8. The standard is the only source.** The mapping is designed from the public MusicXML 4.0 reference and SPEC-001. Interoperability with particular programs is checked by black-box tests on files the owner or we produce, never by reading another program's code (CLEANROOM §2).

---

## 4. Concepts and definitions

| Term | Definition |
|---|---|
| **MusicXML document** | An XML document whose root is `score-partwise` or `score-timewise` (an `opus` root is recognised but not imported, §5.1). |
| **Partwise / timewise** | The two MusicXML layouts: parts containing measures, or measures containing parts. |
| **`.mxl` package** | A ZIP archive holding a MusicXML document, `META-INF/container.xml` naming the root file(s), an optional first entry `mimetype`, and optional other files (images, other renditions). |
| **Divisions** | MusicXML's unit of duration: the number of divisions per quarter note, set by `attributes/divisions`, changeable within a part. A duration of *d* divisions at *v* divisions per quarter is the rational *d* / (4 *v*) of a whole note. |
| **Cursor** | The current time within a measure of one part while reading: advanced by notes (not chord members, not grace notes) and `forward`, moved back by `backup`. |
| **Element tree** | The stage-1 result: a bounded, in-memory tree of elements, attributes and text, with line and column numbers kept for the report. |
| **Staging score** | The stage-2 result: an intermediate representation in SPEC-001 terms (players, bars, cells, events with rational durations, attachments, spanners as unresolved start/stop pairs), private to the importer. |
| **Import transaction** | The single SPEC-001 transaction that creates the imported document (ARCH §13.1; SPEC-020-R-117). |
| **Import report** | The SPEC-010-R-114 report: entries {code, severity, location, message}. Severities: `info`, `approximated`, `repaired`, `skipped`. This spec adds the import **outcome** (§5.4). |
| **Export summary** | The writer's counterpart: what kinds of data in the exported scope were not written, with counts (§5.10). |
| **Expressible subset** | The SPEC-001 data that has a MusicXML representation which this spec writes and reads back exactly (Appendix A). |
| **Projection P** | The function that removes from a document everything outside the expressible subset and normalises representational choices; used to define round-trip equality (§5.14). |
| **Round-trip hints** | A small, documented set of Jubelle data written in standard `miscellaneous-field` elements so that a Jubelle → MusicXML → Jubelle trip keeps it; ignored by other programs (§5.10.3; Q-12-01, answered by the owner on 9 Dec, OD-905). |
| **Home staff** | For a voice in one measure of a multi-staff part, the staff on which the voice's events are owned (SPEC-001-R-048); notes shown on another staff are cross-staff (staff shift). |
| **Foreign ZIP profile** | The ZIP subset accepted for `.mxl` files: wider than SPEC-010-R-07's native subset, because `.mxl` files are written by many tools (§5.3.3). |

---

## 5. Normative requirements

Conventions: MUST, SHOULD, MAY as in RFC 2119. "M R-nnn" means SPEC-001-R-nnn; "M INV-nnn" means SPEC-001-INV-nnn. MusicXML element names are written `like-this`; attribute names `@like-this`. Paths such as `note/pitch/alter` follow the MusicXML 4.0 schema.

### 5.1 Formats and versions
*Covers FIL-005, FIL-006, FIL-022, FIL-052.*

**SPEC-012-R-01** **Read.** The importer MUST read MusicXML documents of versions 1.0, 1.1, 2.0, 3.0, 3.1 and 4.0, with root `score-partwise` or `score-timewise`, either as an uncompressed XML file (any extension; recognised by content, SPEC-010-R-113) or inside an `.mxl` package. The version is taken from the root's `@version`; when absent it MUST be taken as 1.0 (the attribute's documented default `[confirm]`).

**SPEC-012-R-02** **One grammar for all versions.** The reader MUST interpret every version with **one** element grammar: the union of the elements of 1.0 to 4.0 as defined by the 4.0 reference (which retains earlier elements, deprecated ones included). Version-specific behaviour is limited to: (a) whether the `.mxl` `mimetype` entry is expected (from 3.1; its absence is never an error); (b) deprecated elements, which are read with their documented meaning (`function` → as a Roman-numeral analysis, §5.8.5; clef sign `none` → no clef, §5.6.3; an empty `multiple-rest` → ignored). *Reasoning:* later versions only add optional elements, so a 4.0 reader that tolerates absence is a reader of every earlier version; branching on version numbers would multiply code paths for no gain.

**SPEC-012-R-03** **Newer versions.** A document whose `@version` is greater than 4.0 MUST be read with the 4.0 grammar; unknown elements and attributes are skipped with one report entry per element name (code `MX-UNKNOWN-ELEMENT`, severity `skipped`, with a count), and the report starts with "This file uses a newer MusicXML version (x.y) than Jubelle knows; some markings may be missing."

**SPEC-012-R-04** **Timewise.** A `score-timewise` document MUST be converted to the partwise arrangement in the element tree (regrouping each part's measures in document order) before interpretation, by our own transformation written from the structure the specification describes; the result MUST be identical to reading the equivalent partwise document. Measures of a part that are missing from some timewise `measure` elements are treated as empty measures of that part (Appendix C, C-07).

**SPEC-012-R-05** **Opus.** A document with root `opus` (a list of links to other scores) MUST NOT be imported and MUST NOT cause any other file to be opened; the message is "This MusicXML file is only a list of other files. Open the score files it lists one by one." *Reasoning:* following links in an untrusted file is the external-reference risk of MP1.

**SPEC-012-R-06** **Packages.** In an `.mxl` package the importer MUST read the **first** `rootfile` of `META-INF/container.xml` whose media type is absent or `application/vnd.recordare.musicxml+xml` (per the specification, the first rootfile is the MusicXML root). Other rootfiles (PDF, audio, linked parts of a 4.0 `part-link` package) MUST NOT be read; each is mentioned once in the report (`MX-MXL-OTHER-ROOTFILE`, `info`). If `container.xml` is missing or unreadable, the importer MUST fall back to the single entry at the archive's top level whose name ends in `.musicxml` or `.xml` and whose root element is a score root, if exactly one exists, with a `repaired` report entry; otherwise the file is rejected (§5.4, outcome F2).

**SPEC-012-R-07** **Write.** The exporter MUST write MusicXML **4.0**, root `score-partwise`, `@version="4.0"`, encoded in UTF-8 without a byte-order mark, with an XML declaration. It MUST write an uncompressed file (extension `.musicxml`) or an `.mxl` package (§5.11.6), as the user chooses; the default is `.musicxml` `[confirm]` (Q-12-08). It MUST NOT write `.xml` as an extension (the specification recommends `.musicxml` since 3.1) and MUST NOT write timewise or opus documents.

**SPEC-012-R-08** **DOCTYPE on export.** The exporter SHOULD write the 4.0 partwise DOCTYPE declaration with its public identifier (`-//Recordare//DTD MusicXML 4.0 Partwise//EN`, system identifier `http://www.musicxml.org/dtds/partwise.dtd`) `[confirm]` exact strings against the 4.0 catalog, because readers built for earlier versions may look for it; DTDs are deprecated in 4.0 but still published. Jubelle's own reader never fetches it (R-15).

**SPEC-012-R-09** **The specification is the only source of the format.** Every element, attribute, default and meaning used by the reader and writer MUST be traceable to the public MusicXML 4.0 reference or schema (cited by element name in the implementation's mapping tables). Behaviour for deviations not permitted by the specification is limited to Appendix C. No knowledge of how any particular program reads or writes MusicXML internally may be used (CLEANROOM §2; SPEC-906 scan applies to the implementation).

### 5.2 The reader pipeline
*Covers FIL-005, FIL-028; ARCH §13.1; ARCH-R-58; SPEC-002-R-50.*

**SPEC-012-R-10** The importer MUST run these stages, each a pure function of its input plus options, on worker and IO contexts (never on the editing context E, SPEC-002-R-50):

| Stage | Input → output | Fails how |
|---|---|---|
| S0 Recognise | bytes → kind (uncompressed / `.mxl` / not MusicXML) | not MusicXML → SPEC-010 D4 message |
| S1 Unpack (`.mxl` only) | bytes → root document bytes (+ named image entries, R-100) | hostile or broken package → outcome F2 |
| S2 Parse | bytes → element tree | limits, encoding, well-formedness → F2, or partial (R-24) |
| S3 Normalise | element tree → partwise tree; part list resolved | no parts → F2 |
| S4 Interpret | partwise tree → staging score + report entries | per measure: repairs and skips (R-25), never fatal |
| S5 Resolve | staging score → staging score with spanners, ties, tuplets, structure and instruments resolved | per item: repairs and skips |
| S6 Build | staging score → one SPEC-001 transaction on a new, unpublished document | invariant failure → R-26 |
| S7 Validate and adopt | full validator (M R-181); adoption by E in O(1) (SPEC-002-R-50) | — |

**SPEC-012-R-11** **One transaction, one step.** The document MUST be created by one transaction (S6), and a new document MUST start with an empty history rooted at the imported state and a journal whose first base is that state (SPEC-020-R-117). The document receives a new document UUID (M R-217; SPEC-010-R-114). The importer MUST NOT write any file (SPEC-010-R-114; SPEC-010-INV-10).

**SPEC-012-R-12** **Cancellation.** S3 to S6 MUST check the job's cancellation token (SPEC-002 §5.4) at least once per measure interpreted; S0, S1 and the pre-scan of R-19 at least once per 1 MiB of input read or inflated; S2 before and after each call into the parser, and inside it wherever the chosen parser offers a checkpoint *(0.2, review R12 M1: a whole-buffer parser such as pugixml offers none)*. A cancelled import leaves nothing behind and shows no report. What the user sees on Cancel is governed by R-129.

**SPEC-012-R-13** **Progress.** The importer MUST report progress as the fraction of input bytes read, inflated or pre-scanned (S0, S1, R-19) and of measures interpreted (S4, S5), so that the "working…" state of SPEC-020-R-117 can show it. *(0.2, review R12 M1.)* During a parser call that reports no progress, the progress shown MUST stay at its last value (never advance on a guess).

**SPEC-012-R-129** *(0.2, review R12 M1)* **Cancel is immediate for the user.** Within 100 ms of Cancel (P-11), the document's "working…" state MUST end and the import MUST be treated as cancelled, whatever stage is running: the job is **detached**, its result is discarded when the running stage returns, and its memory is released then. A detached job's result MUST never be adopted (SPEC-002-R-50) or reported. *Reasoning:* the parser of R-16 parses a whole buffer in one call and cannot be interrupted; the user must not wait for it. A detached job still counts against the worker pool until it returns; at most one detached import per document is kept, and starting another import of the same file while one is detached waits for it `[confirm]` SPEC-002 job rules.

**SPEC-012-R-14** **Reuse of editing engines.** S4 and S5 MUST reuse, rather than re-implement: SPEC-021 §8 `notate` only to write durations that the file gives without a usable notated value (R-40); SPEC-021 §12.6 automatic spelling only for pitches the file gives without spelling (never, for valid MusicXML; Appendix C, C-22). Pitches and notated values present in the file MUST be kept as written (SPEC-021-R-074's "typed values are kept" applies to imported values). *Answers SPEC-021 C-21-14 for MusicXML.*

### 5.3 Robustness: hostile input, limits and recovery
*Covers FIL-005; SPEC-002-R-87, R-130, R-131; SPEC-010-R-08; SPEC-023-R-117; SPEC-901 §5.13.*

#### 5.3.1 XML security
**SPEC-012-R-15** **No DTD processing, no external access.** The XML parser MUST be configured so that, for every input: (a) no external entity, external DTD subset, XInclude, schema location or any other URI in the document is ever resolved or fetched (no file, network or registry access of any kind is caused by the document's content); (b) no entity declared in a DOCTYPE internal subset is ever expanded; (c) only the five predefined entities and numeric character references are decoded. A DOCTYPE declaration (with or without an internal subset) MUST be accepted and ignored. A reference to an undeclared or user-declared entity MUST be treated as literal text with a `repaired` report entry (`MX-XML-ENTITY`), or, if the parser cannot continue, as a well-formedness error (R-24). *Reasoning:* MusicXML needs no entities beyond the predefined ones; disabling the mechanisms removes the external-entity class (file disclosure, network requests) and the entity-expansion class ("billion laughs") at once (MP1; RFC 7303 security considerations).

**SPEC-012-R-16** **Parser library.** The parser SHOULD be pugixml (DEPENDENCIES D-05, MIT, Candidate), which as published does not process DTD entity declarations or fetch external resources `[confirm]` against the pinned version's documentation (C-12-02). The adoption check MUST demonstrate R-15 by the hostile-input tests of T-12-30 before the parser is used, whatever library is chosen. Using any other XML library is a dependency choice: allowed without approval only under DEPENDENCIES policy 1, otherwise `[owner]`. No new dependency is proposed by this specification.

**SPEC-012-R-17** **Encodings.** The reader MUST accept UTF-8 (with or without byte-order mark, and when declared as `US-ASCII` or `ASCII`, names compared case-insensitively) and UTF-16 (LE or BE, with byte-order mark). It SHOULD accept documents declaring ISO-8859-1 or windows-1252, converting them to UTF-8 (`MX-ENCODING-CONVERTED`, `info`); windows-1252 is decoded by a table of our own written from a public mapping (e.g. the WHATWG *Encoding Standard*), because the XML parser does not provide it *(0.2, review R12 M1)*. Any other declared encoding MUST be rejected (outcome F2) with "This file uses a text encoding Jubelle can't read (name)." All text taken into the model MUST be valid Unicode; invalid sequences are replaced by U+FFFD with one `repaired` entry per document. *(0.2, review R12 M1.)* Text SHOULD be normalised to NFC through the application's **shared Unicode normalisation service** once one is chosen; neither pugixml nor zlib provides one. Choosing it is a dependency question for the coordinator: OS services (Windows `NormalizeString`, macOS `CFStringNormalize`) bring no licence but may differ between OS versions, which would break D1 for import goldens (SPEC-901-R-31); tables generated from the Unicode Character Database fall under the Unicode License, which is not on DEPENDENCIES policy 1's list, so that route is `[owner]`. Until the service exists, text is kept exactly as given (no normalisation), and the name and word matching of R-38, R-82 and R-88 compares case-folded text with the accent-insensitive rule that service will define, falling back to exact case-insensitive comparison.

#### 5.3.2 Limits
**SPEC-012-R-18** The reader MUST enforce these limits, checked **before** the corresponding allocation (SPEC-002-R-130), each producing outcome F2 with a plain message naming the limit ("This file is larger than Jubelle can import (over 1 GB of music data).") and never a crash, hang or unbounded allocation. The values are proposals `[confirm]` (C-12-04) and MUST be at least 4× the largest figure measured on the C2 reference documents' MusicXML exports (the rule SPEC-010-R-08 uses):

| # | Limit | Value | Coordinated with |
|---|---|---|---|
| L1 | uncompressed document size | 1 GiB | SPEC-010-R-08 part limit |
| L2 | element count | 50 000 000 | ≈ 4× an estimate for STRESS-100×1000 |
| L3 | nesting depth | 64 | SPEC-023-R-117 (≤ 64); MusicXML's deepest valid paths are under 15 |
| L4 | attributes per element | 64 | — |
| L5 | length of any text node or attribute value | 1 MiB | SPEC-023-R-117 |
| L6 | element or attribute name length | 256 bytes | — |
| L7 | parts | 1 000 | — |
| L8 | staves per part (`staves`) | 16 | — |
| L9 | measures per part | 100 000 | — |
| L10 | `divisions` value and every duration in divisions | ≤ 2³¹ − 1, > 0 (zero and negative durations: Appendix C, C-14) | int32 readers |
| L11 | lyric lines per note, notes per chord, voices per staff in one measure | 64, 128, 64 | — |
| L12 | element tree memory | ≤ 4 × input size + 64 MiB `[confirm]` once the parser is chosen | SPEC-002-R-130 (c) |
| L13 | clipboard MusicXML (§5.12) | 64 MiB uncompressed | SPEC-023-R-113 |

**SPEC-012-R-19** **Depth before descent.** The reader MUST run a bounded pre-scan (a single pass over the bytes that tracks only nesting depth, element count and name lengths, and records the byte offset at which each `measure` element ends and the stack of open element names there) before parsing, and every later walk of the tree MUST be iterative or bounded by L3. *(0.2, review R12 M1: the pre-scan is now unconditional, because progress (R-13), prefix recovery (R-130) and the memory check need it; v0.1 required it only when the parser's depth handling was not guaranteed iterative, SPEC-002-R-131.)*

**SPEC-012-R-20** **Semantic arithmetic.** All conversions of divisions to rationals, and all sums of durations, MUST use SPEC-001's checked rational arithmetic (M R-002); an overflow in one measure makes that measure **unreadable** (R-25), never the file.

#### 5.3.3 `.mxl` packages
**SPEC-012-R-21** **Foreign ZIP profile.** The `.mxl` reader MUST share SPEC-010's ZIP reader and its hostile-package checks (SPEC-010-R-08: absolute names, `..`, backslashes, drive letters, control characters, empty segments, duplicate name keys, header disagreement, overlapping entries, declared or actual inflated size over limit, expansion ratio over 1 000:1 for an entry over 1 MiB), with these differences from the native profile of SPEC-010-R-07, because `.mxl` files are written by general ZIP tools: data descriptors (general-purpose bit 3) MUST be accepted, using the central directory's sizes and CRC; extra fields, archive comments, version-made-by values and DOS dates MUST be ignored; entry names not flagged UTF-8 MUST be decoded as UTF-8 if valid, else as code page 437; methods other than 0 and 8, encryption and multi-disk archives MUST be rejected (F2). Limits: at most 10 000 entries; only the entries R-06 and R-100 name are inflated *(0.2: v0.1 cited R-89 by mistake; review R12 m3)*; `container.xml` ≤ 1 MiB; the root document ≤ L1; total inflated ≤ 2 GiB. CRC mismatches MUST reject the entry (F2 for the root document; `skipped` for an image). `[confirm]` with SPEC-010 (C-12-03): the profile is a parameter of the shared reader, not a copy of it.

**SPEC-012-R-22** **Container paths.** A `rootfile/@full-path` MUST be resolved only inside the archive, by the name rules above; a path that would leave the archive, name a missing entry or name a directory makes the package unreadable (F2), except that a case-only mismatch with exactly one entry is accepted with a `repaired` entry (Appendix C, C-03). `container.xml` is itself parsed under R-15 and the limits of R-18.

**SPEC-012-R-23** **`mimetype`.** The `mimetype` entry is optional; if present and not equal to `application/vnd.recordare.musicxml` (after trimming ASCII whitespace), the reader MUST still proceed (recognition is by `container.xml`) with an `info` entry.

#### 5.3.4 Partial recovery
**SPEC-012-R-24** **Damaged XML.** When the document is not well-formed (for example a truncated download), the reader MUST report the line and column of the first error. If the well-formed prefix contains a complete `part-list` and at least one complete `measure` of some part, the importer MUST offer to import that prefix: in each part, measures after the last complete one are dropped, and the report begins with "The file is damaged after line N; Jubelle imported bars 1 to K." (`MX-XML-TRUNCATED`, `repaired`). Otherwise outcome F2. The offer is a single choice in the import outcome (§7.1), never silent. The prefix is built as R-130 says. *Reasoning:* a truncated file still holds most of a score; offering the readable part, clearly labelled, is more useful than refusing, and an explicit choice prevents mistaking a partial score for a whole one.

**SPEC-012-R-130** *(0.2, review R12 M1)* **Prefix recovery does not depend on the parser.** The importer MUST NOT rely on the XML parser keeping a usable partial tree after a well-formedness error. It MUST build the prefix of R-24 by cutting the input bytes at the end of the last complete `measure` element found by the pre-scan (R-19), appending the end tags of the elements still open at that point (from the pre-scan's stack), and parsing that prefix again under R-15 and R-18. If the prefix fails to parse, the outcome is F2. *Reasoning:* whether a given parser keeps partial data after an error is a detail of its version; cutting at a known-good boundary works with any parser and gives exactly the "complete measures" R-24 promises.

**SPEC-012-R-25** **Unreadable measures.** When the interpretation of one measure of one part fails (arithmetic overflow, an inconsistency no rule of §5.5 to §5.9 repairs), that part's cell content for that bar MUST be replaced by a voice-1 bar rest (M R-045) and one `skipped` entry ("Bar 37, Viola: this bar couldn't be read and was left empty.") MUST be recorded. Interpretation continues with the next measure, carrying forward attribute state (divisions, key, clef, time, transposition) as far as it was read.

**SPEC-012-R-26** **Build failures.** If S6 or S7 fails an invariant (which indicates a defect in S4/S5, since they must produce valid data), the importer MUST NOT crash or produce an invalid document: it MUST retry once with every **staff-position attachment and spanner** of the failing bar range removed and reported (`MX-INTERNAL-REPAIR`, `skipped`), and if that fails, abandon the import with outcome F3 ("Jubelle couldn't import this file. It has been noted for Report a Bug."), logging the error code and location without content (SPEC-002-R-80). Every F3 is a defect to fix (fuzz oracle, SPEC-901-R-85).

**SPEC-012-R-27** **No contract violations from input.** Every check in S0 to S5 MUST be an expected failure (result value, SPEC-002-R-76), never an assertion (SPEC-002-R-87).

### 5.4 Import outcome and report
*Covers FIL-028; SPEC-010-R-114; SPEC-901-R-70.*

**SPEC-012-R-28** Every import MUST end in exactly one **outcome**:

| Outcome | Meaning | The user sees |
|---|---|---|
| **S1 Clean** | no entries above `info` | the score; a quiet note "Imported. Nothing needed changing." with the info entries available |
| **S2 With notes** | ≥ 1 `approximated`, `repaired` or `skipped` entry | the score and the report window (SPEC-09x), summary first |
| **P Partial** | ~~R-24 prefix import accepted~~ *(0.3, R16; SPEC-013 review R13 m14)* part of the file could not be read and the rest was imported (for MusicXML: R-24's prefix import, accepted by the user; for MIDI: SPEC-013-R-23's damaged tracks) | as S2, with the entry naming what could not be read first |
| **F2 Refused** | the file can't be read (not MusicXML, encoding, limits, hostile package, no parts) | one plain message; no document |
| **F3 Failed** | internal failure (R-26) | one plain message; Report a Bug offered; no document |

**SPEC-012-R-29** **Report entries.** Each entry MUST use SPEC-010-R-114's record with: a stable **code** from Appendix B; a **severity**; a **location** as the user sees it: part name (the imported player's name), staff number when the part has several, displayed bar number (the file's measure number text, and the imported bar number if they differ), and beat when relevant; and a **message** from the message catalogue (SPEC-901-R-24), in plain language, without element names unless the user asks for "technical details". Entries with the same code and the same message parameters except location MUST be **grouped** ("Stem directions were recalculated (412 places)") with the locations listed on expansion.

**SPEC-012-R-30** **Summary.** The report MUST begin with a summary: counts per severity, then the five most frequent groups, then the "what to check" list: every `approximated` and `skipped` group, ordered by first musical location. *Reasoning:* the owner checks a few places, not hundreds of lines (ROADMAP M04 owner check).

**SPEC-012-R-31** **Persistence.** The report MUST be kept with the imported document so that it can be opened later (SPEC-010-R-114 "available later from the score"); the storage is SPEC-010's `[confirm]`. Report entries refer to locations by bar ID and staff ID internally, so that they follow later edits; a location whose bar was deleted shows "(bar since deleted)".

**SPEC-012-R-32** **Canonical dump.** The report MUST have a canonical text dump (entries sorted by flow, bar index, staff order, beat, then code) for golden tests (SPEC-901-R-70, G11).

**SPEC-012-R-33** **Info entries are bounded.** `info` entries that describe routine reinterpretation (stems recalculated, positions not kept, a sound ID matched) MUST be grouped into at most one entry per code, so a clean import of a large file has a short report.

**SPEC-012-R-34** **Duplicate import.** Before S2, the importer MUST compute the file fingerprint of SPEC-010-R-97 and, if the library already holds a project imported from the same fingerprint, the outcome dialog MUST say so and offer to open the existing project instead (SPEC-010-R-116; FB §G). Importing anyway creates a separate document.

### 5.5 Mapping: score, players and time
*Covers FIL-029, FIL-005, FIL-006; NOT items of SPEC-001 §5.3 to §5.7.*

General rule for all mapping tables in §5.5 to §5.9: the **Import** column says what S4/S5 create; the **Export** column what the writer emits; **RT** says whether the item is in the expressible subset (Appendix A): ✓ exact round trip, ≈ round trip after projection P, ✗ lost (listed in §5.10). Elements not named in any table MUST be skipped with `MX-UNKNOWN-ELEMENT` (grouped by name), except purely presentational ones listed in §5.9.2, which are ignored without an entry.

#### 5.5.1 Header and metadata (M R-007, R-009)

**SPEC-012-R-35**

| MusicXML | Import | Export | RT |
|---|---|---|---|
| `work/work-title` | title (M R-007) | title (or, for a multi-flow export, the score title; §5.5.7) | ✓ |
| `work/work-number` | work number | work number | ✓ |
| `work/opus` (a link) | ignored (`info`); never followed | not written | — |
| `movement-title`, `movement-number` | flow title and number (M R-009); if `work-title` is absent, `movement-title` also becomes the score title | flow title/number when set | ✓ |
| `identification/creator[@type]` | `composer`, `lyricist`, `arranger` → those fields; `transcriber`, `orchestrator` (case-insensitive) → orchestrator/transcriber; `poet` → lyricist; other types → custom field (name = type) | composer, lyricist, arranger, `transcriber` | ✓ |
| `identification/rights` (several) | copyright (joined by line breaks) | copyright, one `rights` per line | ✓ |
| `identification/encoding` (software, date, encoder, supports) | not stored; software and date shown in the report's technical details | software `Jubelle Next <version>`; `encoding-date` (R-108); `supports` (R-109); never `encoder` | — |
| `identification/source` | custom field "Source" | from that custom field | ✓ |
| `identification/miscellaneous/miscellaneous-field[@name]` | names in Jubelle's documented set (§5.10.3) → those fields or round-trip hints; others → custom fields | custom fields, metadata without a MusicXML field (subtitle, publisher, dedication, opus/catalogue number, instructions) under documented names (§5.10.3) | ✓ |
| `credit` | §5.9.4 | §5.9.4 | ≈ |
| `defaults` | §5.9.2 | §5.9.2 | ≈ |

Creation and last-modified dates are not imported (the new document's creation date is the import time, M R-007).

#### 5.5.2 Parts, players, instruments and staves (M R-013 to R-022)

**SPEC-012-R-36** **Parts become players.** Each `score-part` that has a matching `part` MUST become one **player** (kind individual) in part-list order, with one or more instruments (R-38). Name: `part-name` (or `part-name-display` text when present, its runs flattened) → full name; `part-abbreviation` (or `-display`) → short name. `@print-object="no"` on the names → the names are kept and a layout override hides them in the full-score layout `[confirm]`. A `score-part` without a `part`, or a `part` without a `score-part`, MUST be imported if it has content (named "Part n") and otherwise skipped, each with a `repaired` entry (Appendix C, C-05, C-06).

**SPEC-012-R-37** **Numbering.** Players whose names end in a number or Roman numeral after equal stems ("Trumpet 1", "Trumpet 2") MUST be imported with the stem as name and the number as the player number (M R-013 numbering) `[confirm]` with the instrument catalogue's naming rules; otherwise names are kept verbatim.

**SPEC-012-R-38** **Instruments.** Each part's `score-instrument` elements define its candidate instruments; a part with none has one instrument. The instrument type (M R-015) MUST be chosen, in this order: (1) `instrument-sound` (a `sounds.xml` ID such as `brass.trumpet`) mapped through a table from the MusicXML 4.0 `sounds.xml` IDs to catalogue types, refined by the transposition read (R-48) (e.g. `brass.trumpet` with −M2 → B♭ trumpet); (2) the part or instrument name matched against the catalogue's names and abbreviations (case- and accent-insensitive, in the catalogue's languages); (3) `midi-instrument/midi-program` (General MIDI program number, 1-based, R-133) with `midi-channel` 10 or `midi-unpitched` meaning percussion; (4) a generic type of the right family and transposition ("Instrument in B♭"). Each match below (1) yields one grouped `info` entry ("Trumpet 1: matched to B♭ Trumpet from its name."); a generic type yields `approximated`. The table of step (1) is data owned by the catalogue specification `[confirm]` (C-12-06). Export writes `instrument-sound` from the catalogue type's sound ID, `instrument-name`, and `midi-instrument` (channel, program; for percussion, `midi-unpitched` per component, §5.8.7) from the playback setup's General-MIDI defaults, never plug-in data.

**SPEC-012-R-133** *(0.2, review R12 M7)* **MIDI numbers in MusicXML are 1-based.** MusicXML writes `midi-channel` as 1–16, and `midi-program` and `midi-unpitched` as 1–128 (its 1-based MIDI data types). The importer and exporter MUST convert at the boundary: `midi-unpitched` = MIDI note number + 1; `midi-program` = MIDI program-change value + 1 (the 1-based numbering in which General MIDI programs are usually printed); `midi-channel` = channel index + 1. The model's drum-kit playback key (SPEC-001-R-025) and the playback setup's program numbers are taken as 0-based MIDI values `[confirm]` SPEC-001 and SPEC-013, which must use the same convention. Values outside the ranges are ignored with a grouped `repaired` entry (`MX-MIDI-RANGE`). *Reasoning:* without an explicit conversion every percussion component and program would be off by one (General MIDI key 36, bass drum 1, is `midi-unpitched` 37).

**SPEC-012-R-39** **Several instruments in one part.** When notes of one part refer (`note/instrument/@id`) to different `score-instrument`s at different times, or a MusicXML 4.0 `sound/instrument-change` occurs, or `transpose` changes mid-part to a value that the current instrument's type does not have, the player MUST receive one instrument per distinct instrument, and **instrument changes** (M R-016): each change placed at the position of the `instrument-change` if present, otherwise at the start of the run of voice-1 rests (or bar start) immediately before the first note of the new instrument (M R-018), with an `info` entry. If two instruments of a non-percussion part sound at the same time, the importer MUST keep the music on the first instrument and record `approximated` ("Piano 2: notes for two instruments at once were kept on one instrument."), because SPEC-001 allows simultaneous instruments only for percussion players (M R-017; Q-06). For percussion parts, each `score-instrument` is a drum-kit component, not an instrument (§5.8.7). Export: one `score-instrument` per instrument of the player; at each instrument change, a `sound/instrument-change`, the new `transpose` and clef in `attributes`, and the derived "To …" label as `words` (with `@print-object` matching the label's visibility); every note carries `instrument/@id` when the player has more than one instrument.

**SPEC-012-R-40** **Staves.** `attributes/staves` = *n* MUST give the instrument *n* staves (M R-019); staff types per §5.8.6 (tablature), §5.8.7 (percussion), `staff-details/staff-type` (`regular` → standard; `ossia`, `cue`, `editorial`, `alternate` → §5.8.8). `staff-details/staff-lines` → line count; `@print-object="no"` on `staff-details` → layout staff hidden over that range (a staff override, §5.9.2). `staff-size` (percentage) → the staff's default size factor (M R-019). A change of `staves` mid-part MUST be handled by keeping the largest count from the start, the extra staves empty before the change, with an `info` entry.

**SPEC-012-R-41** **Groups.** `part-group` start/stop pairs (matched by `@number`) MUST become player groups (M R-014) over the enclosed players, nested by enclosure; `group-name` → name, `group-symbol` (`brace`, `bracket`, `square`, `line`, `none`) and `group-barline` (`yes`, `no`, `Mensurstrich`) → bracket and barline-joining hints. A group spanning one multi-staff instrument with `brace` is implied by the instrument and not created. Unmatched starts or stops are dropped with `repaired`. Export writes the score's player groups as `part-group` pairs.

**SPEC-012-R-42** **`player` (4.0).** `score-part/player` elements (players sharing a part) MUST NOT create additional players; if there are two or more, the player's kind becomes `section` (M R-013) with an `info` entry `[confirm]`. Export writes none.

#### 5.5.3 Measures, bars and numbering (M R-028 to R-031)

**SPEC-012-R-43** **Shared bars.** Bars are shared by all staves of a flow (M R-028), but each MusicXML part has its own measures. The *i*-th `measure` of every part MUST map to bar *i* of the flow. Parts with fewer measures than the longest are padded with absent cells (bar rests) and one `repaired` entry; measures are matched by **position, never by `@number`**, because numbers may repeat, skip or contain text (Appendix C, C-08).

**SPEC-012-R-44** **Bar duration.** For bar *i*, with nominal duration *n* from the meter in force (R-60), let *e_p* be the extent of measure *i* in part *p* (the maximum cursor reached, R-46) and *d* = max over parts of *e_p*, where a part whose measure *i* holds only whole-measure rests (`rest/@measure="yes"`, R-62) and spaces is **neutral**: it does not contribute when any part has other content in measure *i*. If every part is neutral, *d* is the largest duration stated on those measure rests that is positive and valid (L10), or *n* if none is. *(0.2, review R12 M3: v0.1 let a measure rest contribute *n*, which turned a pickup played by one part into a full bar whenever the other parts held measure rests.)* Then:
1. *d* = *n*: a regular bar;
2. *d* < *n* and (*i* is the first bar, or any part marks the measure `@implicit="yes"`, or *i* is the last bar): an **irregular bar** of duration *d* (M R-030); if first: a **pickup** (`countsForNumbering = false`);
3. *d* < *n* otherwise: if every part with content agrees on *d*, an irregular bar *d* with an `info` entry ("Bar 40 is shorter than its time signature; kept as written."); otherwise an irregular bar *d* with a `repaired` entry;
4. *d* > *n*: an irregular bar of duration *d* with a `repaired` entry ("Bar 12 has more beats than its time signature; kept as a longer bar.");
5. measures with `@implicit="yes"` that are not first: `countsForNumbering = false` (a split bar's second half, M R-028).
In every case each voice shorter than *d* is completed with **space** events (M R-050) and, if the voice is voice 1 and the gap is not inside a `forward`, a grouped `repaired` entry. *Reasoning:* keeping the written length is the faithful reading; rewriting the music to fit a time signature would invent notation (FB U "Do not invent my decisions"). This answers SPEC-001 Q-13.

**SPEC-012-R-45** **Bar numbers.** The importer MUST compute Jubelle's derived bar number for each bar; where the file's `measure/@number` (or 3.1+ `@text`) differs from it and is a plain integer, a **numbering restart** MUST be stored at that bar if the following bars continue from it; otherwise the text is stored as the bar's **display text override** (M R-028), e.g. "12a". Non-printing numbers (`measure-numbering` settings) are layout data (§5.9.2). Export writes `@number` as the derived displayed number (text overrides in `@text`, with `@number` the derived integer and an `X` prefix per the specification's convention for non-controlling numbers `[confirm]`), `@implicit="yes"` for bars with `countsForNumbering = false`.

#### 5.5.4 Divisions, durations, cursor and voices (M R-035 to R-047)

**SPEC-012-R-46** **Cursor.** Within each measure of each part the reader MUST keep a rational cursor starting at 0: a non-chord, non-grace `note` advances it by its duration; `backup` moves it back and `forward` moves it on; a `chord` note takes the onset of the preceding non-chord note and does not advance it. `backup` beyond 0 MUST clamp to 0 (Appendix C, C-13); the cursor's maximum is the measure's extent. Directions, harmonies and other non-note elements are positioned at the cursor plus their `offset` (in divisions), clamped into [0, extent] with `repaired` if clamped (`offset` with `@sound="yes"` affects only playback and is ignored for placement `[confirm]`).

**SPEC-012-R-47** **Durations.** A duration of *k* divisions with *v* divisions per quarter MUST become exactly *k*/(4*v*) of a whole note (checked arithmetic). The **notated value** of an event MUST be taken from `type` and `dot` count; tuplet membership from `time-modification` (§5.6.6). The importer MUST check that the notated value, the tuplet ratios and the duration agree; when they don't: (a) if `type` is missing, derive the notated value from the duration and ratios, and if no single value fits, use `notate` (SPEC-021 §8) to write the duration as tied values (`repaired`); (b) if `type` is present and disagrees with the duration, **the duration wins for time** (it is what other parts are aligned to), the event keeps the written `type` and dots as notated value and is flagged `irregularNotation` with an explicit logical duration (M R-037), reported `approximated` ("Bar 9, Flute: a note's written value doesn't match its length."). Grace notes have no duration (any present is ignored). Two-note tremolos are recognised before these checks (R-132).

**SPEC-012-R-48** **Voices.** For each measure, part and staff, MusicXML `voice` values (strings; absent = "1") MUST be mapped to Jubelle voices 1 to 8 of the voice's **home staff** (R-49): numeric voice values in ascending numeric order, then non-numeric ones in order of first appearance, are assigned the lowest free voice numbers per staff; the mapping MUST be stable across the measures of a part so that a voice keeps its number where possible (a voice value first seen on staff 2 as "5" becomes voice 1 of staff 2 if staff 2 has no other voice). A ninth or later voice on one staff in one measure MUST be merged into the voice it overlaps least, or skipped if it overlaps all, with `skipped`/`approximated` entries (M R-046, Q-03).

**SPEC-012-R-49** **Home staff and cross-staff.** A note's `staff` element (absent = 1) gives the staff it is **shown** on. For each (measure, voice), the home staff MUST be the staff on which the first non-rest event of the voice in that measure is shown, or for a rest-only voice the rests' staff; events shown on another staff of the same instrument get a **staff shift** (M R-048, INV-021). Export: each voice is written on its home staff; shifted events carry the target `staff`.

**SPEC-012-R-50** **Gaps, spaces and invisible rests.** A `forward` with a `voice` inside a voice's span, or a gap in a voice's timeline, MUST become a **space** event; a rest with `@print-object="no"` becomes a rest with `visible = false` (M R-048). Export writes spaces as `forward` (with `voice` and `staff`) and invisible rests as rests with `@print-object="no"`; a voice ≥ 2 consisting only of spaces in a bar is not written. Voice 1 bar rests are written as `rest/@measure="yes"` with the bar's duration.

#### 5.5.5 Multiple flows and movements (M R-010, R-011)

**SPEC-012-R-51** (a) **Import.** One MusicXML document MUST become one flow, unless it carries Jubelle round-trip hints for flow boundaries (§5.10.3), which are validated (measure indexes in range and increasing) and then applied; invalid hints are ignored with an `info` entry.

(b) **Export.** A multi-flow score MUST be exported, by default, as **one** document in which flows follow each other: the first bar of each later flow carries a `print/@new-page="yes"` (if the layout starts flows on a new page) or `@new-system="yes"`, a final barline ends each flow, the flow title is written as a `credit` on the flow's first page where page numbers are known, else as `words` with `@system="only-top"` (4.0) above the first bar, and measure numbering restarts per flow; flow boundaries are recorded in round-trip hints. The alternative "one file per flow" (named `<score> - <flow title>.musicxml`) MUST be offered as an export option `[owner]` Q-12-05.

### 5.6 Mapping: pitch, transposition, keys, clefs, meters, tuplets
#### 5.6.1 Pitch and spelling (M R-003, R-054)

**SPEC-012-R-52** `pitch/step`, `alter`, `octave` MUST map to a spelled pitch (letter, alteration, octave), after transposition (R-54). `alter` is a decimal: values that are exact multiples of 1/2 MUST be stored as that rational; other decimals MUST be stored as the nearest rational with denominator ≤ 100 `[confirm]` (microtonal), with `approximated` if not exact; values outside [−3, +3] → clamped with `repaired` (M INV-025). Pitches outside C−1…G9 after transposition MUST be moved by octaves into range with `repaired`. Export writes `step`, `alter` (omitted when 0; decimals only for non-half-step alterations, written with up to 6 decimals), `octave`, in written pitch (R-54).

**SPEC-012-R-53** **Accidentals.** Displayed accidentals are derived in Jubelle (M R-054); the importer MUST NOT store an override merely because the file shows an accidental. It MUST store: `@parentheses="yes"` or `@cautionary="yes"` with parentheses → `courtesy-parentheses`; `@bracket="yes"` or `@editorial="yes"` → `courtesy-brackets`; `@cautionary="yes"` alone → `force-show`, **except** when the derived accidental already shows (SPEC-040-R-82 `wouldShow`, for example a courtesy accidental the chosen courtesy rules add), in which case no override is stored, so that switching courtesy accidentals off later still removes it *(0.4, R24; SPEC-040 review R20 m3)*; an accidental whose value does not correspond to the note's alteration (e.g. a quarter-tone glyph or an `@smufl` glyph) → the explicit SMuFL glyph override; an accidental element with `@print-object="no"` → `force-hide` only if the derived accidental would show one (SPEC-040-R-82 `wouldShow`, available with the notation resolver at M06; until then, the override is not stored and the case is counted in an `info` entry) *(0.4, R24: the former `[confirm]` "needs SPEC-03x accidental rules" is answered by SPEC-040)*. Export writes `accidental` for every accidental Jubelle displays in the exported layout (derived plus overrides), with `@cautionary`, `@parentheses`, `@bracket`, `@editorial` and `@smufl` as appropriate, and declares `supports element="accidental" type="yes"` only when the accidental derivation is available (R-109).

**SPEC-012-R-54** **Transposition (written vs sounding).** `attributes/transpose` (`diatonic`, `chromatic`, `octave-change`, and `double`) gives the interval from written to sounding pitch. On import, the spelled interval (diatonic steps = `diatonic` + 7 × `octave-change`; semitones = `chromatic` + 12 × `octave-change`) MUST become the instrument's transposition (M R-015, R-004), and every pitch MUST be converted exactly: concert = written + interval (M R-056). If the written spelling in the file differs from the written spelling Jubelle derives from the concert pitch, the instrument's transposition and the written key (M R-111), the note MUST receive a **written spelling override** (M R-055) so that the player's part reads as in the file. `transpose/@number` (per staff) different between staves of one instrument → the first staff's value is used, `approximated`. `double` (an octave doubling) has no model data → `skipped` (grouped). Export: in the default **transposed** mode, pitches are written in written pitch, with the instrument's interval as `transpose` in the first `attributes` and at every instrument change (SPEC-023-R-111). If the file's transposition disagrees with the matched catalogue type's (R-38), the file's interval is kept and an `info` entry recorded.

**SPEC-012-R-55** **Concert scores (4.0).** If `defaults/concert-score` is present, the file's pitches are **sounding** except for octave transpositions, and each part's transposition for written display is given by `attributes/for-part/part-transpose` (with `part-clef` giving the transposed part's clef) `[confirm]` semantics against the 4.0 reference (C-12-11). The importer MUST then: treat note pitches as concert pitch (after any octave `transpose` the concert score keeps), set each instrument's transposition from `part-transpose`, and map `part-clef` to a clef change with **applies-to `transposed-only`** and the concert clef to `concert-only` where they differ (M R-023). Export option "Concert pitch (MusicXML 4.0 concert score)" (default off, `[owner]` Q-12-03; SPEC-023 review m11) MUST write `concert-score`, sounding pitches with only octave transpositions in `transpose`, and `for-part` with `part-transpose` and `part-clef` for every transposing instrument.

#### 5.6.2 Key signatures (M R-108 to R-111)

**SPEC-012-R-56** **Standard keys.** `key/fifths` (+ `mode`) in written pitch MUST be converted to concert pitch with the part's transposition, then: the global key map (M R-109) at each bar start takes the concert key on which the most parts agree (ties: the first part in score order); parts whose concert key differs at that bar get a **local key** (M R-110) with an `info` entry, unless the difference is only the enharmonic choice of the written key, which becomes a **written-key override** (M R-111). `mode` values `major`, `minor`, `dorian`, `phrygian`, `lydian`, `mixolydian`, `aeolian`, `ionian`, `locrian`, `none` map directly. A part with transposition whose written key is always `fifths = 0` while the concert key is not C MUST be given the key-signature policy "no key signature" (M R-015; horns, timpani).

**SPEC-012-R-57** **Non-traditional keys.** `key-step`/`key-alter`/`key-accidental` sequences (and `key-octave`) MUST become a **custom key** (M R-108). `key/@print-object="no"` with `fifths = 0` and no mode → **open/atonal** if consistent across the part; otherwise a hidden standard key (`info`). `cancel` → the change's show-cancellation option. `key/@number` (per staff) → local key on that staff (M R-110).

**SPEC-012-R-58** **Mid-bar keys.** A key change at a non-zero cursor position MUST be placed at that position if the model's mid-bar key changes are supported (M R-109 SHOULD); otherwise at the next bar start with `approximated` `[confirm]` (C-12-05). Export writes `key` in written pitch for every part at each global or local change (and in the first measure), with `mode` when not `none`; open/atonal as `fifths 0` with `@print-object="no"`.

#### 5.6.3 Clefs (M R-023, R-024)

**SPEC-012-R-59** `clef` (`sign` G, F, C, `percussion`, `TAB`, `jianpu`, `none`; `line`; `clef-octave-change`; `@number`) MUST map to clef changes on that staff, with the staff line for movable clefs and octave displacement −2…+2, applies-to `both` (except R-55). A clef that precedes grace notes in the cursor order is placed at the grace slot before them (M R-038). `@additional="yes"` and `@after-barline` affect display only (ignored). `@print-object="no"` → layout hides the clef `[confirm]`. `jianpu` → `skipped` (treated as G clef), `none` → clef kind none. Courtesy clefs at system ends in the file (clefs at the very end of a measure followed by the same clef) are derived in Jubelle and not stored (M R-024): a clef at a measure's end is moved to the next bar's start. Export writes `clef` (with `@number` for multi-staff instruments) at every change, in transposed or concert form as R-55 decides.

#### 5.6.4 Time signatures (M R-032 to R-034)

**SPEC-012-R-60** `time` MUST map to a meter (M R-032):
- each `beats`/`beat-type` pair is one group; a `beats` value with `+` ("2+2+3") is one **additive** group with those numerators;
- several pairs in one `time` → a **combined** meter (sum);
- `interchangeable` (with its `time-relation`) → a second, display-only group;
- `@symbol`: `common` → common time; `cut` → cut time; `single-number` → numerator only; `note`, `dotted-note` → custom glyph display (SMuFL) `[confirm]`; `normal` → numeric;
- `senza-misura` → open meter (bars take their actual duration, R-44);
- `@print-object="no"` → hidden display;
- `time/@number` (per staff) with the same bar duration as the global meter → **local meter** (M R-034); with a different bar duration → the global meter governs, the staff's measures are interpreted against it (R-44), `approximated` ("Non-aligned time signatures aren't supported yet; Oboe's 5/8 was shown as 2/4+1/8." `[confirm]` wording; M Q-02, *0.3:* true polymeter reserved by the owner for a later milestone, OD-901).
The global meter at each bar is the one most parts agree on (ties: first part). Mid-measure time changes MUST be moved to the next bar start (`repaired`), since meters change at bar starts (M INV-012). Export writes `time` with the same structure; beat grouping (M R-032) other than the signature's default has no MusicXML form and is lost (✗, §5.10; beams written still show it).

#### 5.6.5 Notes, rests, chords (M R-048 to R-054, R-059)

**SPEC-012-R-61** A `note` without `chord` starts a new event; following `chord` notes join it. A chord whose members have different durations MUST be split: members with the first note's duration form the event; others are moved to a free voice of the same staff if one exists over that span, otherwise their durations are set to the first's (`approximated`). Duplicate pitches in one chord (M INV-018) are merged into one note (`repaired`).

**SPEC-012-R-62** **Rests.** `rest` → rest event; `rest/display-step`, `display-octave` → rest vertical position override (M R-049, staff step from the clef) only where it differs from the derived position, else nothing; `rest/@measure="yes"` → bar rest (M R-048) if it is the only event of its voice, else an ordinary rest of its duration.

**SPEC-012-R-63** **Cue and size.** `cue` (a note not played) → event `cue` size flag and **playback-skip** on its notes; `type/@size="cue"` or `"grace-cue"` → cue size only; `type/@size="large"` → ignored (`info`). Export writes `cue` for events whose notes are all playback-skipped and cue-sized, else `type/@size="cue"` for cue-sized events.

**SPEC-012-R-64** **Noteheads.** `notehead` values MUST map to SMuFL notehead names (M R-054): `slash`, `triangle`, `diamond`, `square`, `cross`, `x`, `circle-x`, `inverted triangle`, `arrow down`, `arrow up`, `circled`, `slashed`, `back slashed`, `normal`, `cluster`, `circle dot`, `left triangle`, `rectangle`, `none`, the shape-note values (`do` … `ti`), `other` with `@smufl`; `@parentheses="yes"` → parenthesised; `@filled` → the filled or open variant. A table from each value to a SMuFL name is part of the implementation and MUST be reviewed against SMuFL 1.4 `[confirm]`. `notehead-text` → `skipped`. Export writes the inverse, with `@smufl` for heads without a named MusicXML value.

**SPEC-012-R-65** **Rhythm slashes.** A note with `notehead` `slash` on a standard staff with no meaningful pitch (all notes of the passage on the middle line with slash heads), or any note within a `measure-style/slash` or `beat-repeat` region, MUST become a slash note (M R-059) or a slash region (M R-022, R-085; *0.2: v0.1 cited R-66, review R12 m4*); otherwise a pitched note with a slash notehead. Export writes slash notes as notes on the middle line (B4 in treble, D3 in bass) with `notehead` `slash`, and slash regions as `measure-style/slash` start/stop with `@use-stems` as stored. *(0.2, review R12 M8.)* Because a measure style changes only the display, the measures inside a slash region MUST still contain the music stored in their cells (bar rests where the cells are absent), written as R-111 says.

**SPEC-012-R-66** **Measure styles.** *(Rewritten in 0.2, review R12 M8.)* In MusicXML a measure style changes only how measures are **displayed**: the music being repeated or slashed is still encoded in each measure (public reference, `[confirm]` wording, C-12-11). Therefore:
- `measure-style/multiple-rest` → ignored (multi-bar rests are derived per layout, M R-123);
- `measure-repeat` start/stop: the group size *n* is the **text content** of the start element (absent or empty → 1); `@slashes` is the number of slashes drawn and is display only. If *n* ∈ {1, 2, 4} and the region covers a whole multiple of *n* measures, it becomes a bar-repeat spanner (M R-094) of group size *n* on that staff. The music written in each covered measure is compared (pitches, rhythms and voices) with the music the spanner derives from the *n* preceding bars: if equal, the covered cells are left absent (SPEC-001-INV-051) with no entry; if different, the written music is kept, no spanner is created, and the region is reported `approximated` (`MX-BAR-REPEAT-DIFFERS`, "Bars 17–20, Guitar: the repeat signs didn't match the written music; the written music was kept."). Other *n*, or a region that is not a whole multiple of *n*, → the written music, `approximated`;
- `beat-repeat` → the written music, with a slash region over the range, `approximated`;
- `slash` → slash region over the range (R-65), the written music kept in the cells.

Export writes a bar-repeat spanner as `measure-style/measure-repeat` `type="start"` with *n* as content and `@slashes` = 1 for *n* = 1, else 2 `[confirm]` display convention, in the first covered measure, and `type="stop"` in the measure after the last covered one (or in the last covered measure if the flow ends there `[confirm]` placement against the reference); and each covered measure contains the **derived repeated music** written out in full (never a measure rest), so that other programs play and can display it.

**SPEC-012-R-67** **Stems.** `stem` `up`/`down` values MUST NOT be stored by default (stem directions are derived, MP3), with one grouped `info` entry; `stem` `none` → notehead-only display: stored as a stem-direction override is not possible, so it is `approximated` (stems shown) unless the note is a slash or unpitched component whose default is stemless. *(0.4, R24; SPEC-033 P-033-01, review R21 m7.)* From the build that implements SPEC-033-R-23 item 6 (M06), the importer MUST instead store a **hide override on the derived key (event ID, `stem`)** (SPEC-033 Appendix B; SPEC-030 Appendix A role `stem`) in **every layout of the score** that exists after the import (full score and parts), because overrides are per layout (M R-121); the hidden stem also suppresses the flag and breaks the beam group. Layouts created later do not receive it `[confirm]` C-12-13; `double` → `skipped`. An import option "Keep stem directions from the file" MUST store `up`/`down` as event stem-direction overrides (M R-048). Export writes `stem` with the derived direction (or override) for every stemmed note, when the stem derivation is available (R-109).

#### 5.6.6 Tuplets (M R-041 to R-043)

**SPEC-012-R-68** **Reconstruction.** Tuplet containers MUST be built per voice from: `notations/tuplet` start/stop pairs (matched by `@number` within the voice; nesting from enclosure), each level's ratio from its `tuplet-actual`/`tuplet-normal` (number and type) when present; else from the notes' `time-modification` (`actual-notes`, `normal-notes`, `normal-type`, `normal-dot`) divided by the ratios of enclosing levels (`time-modification` of a note in nested tuplets reflects the combined ratio: the public reference describes it as the cumulative sounding effect; *0.2, review R12: confirmed by the reviewer from the reference as known, `[confirm]` removed*). Notes with `time-modification` but no `tuplet` brackets MUST be grouped into maximal runs with the same modification whose content sums to whole tuplet units (M INV-015). The unit (M R-041) is `normal-type` (+ dots), else the most common notated value in the group. Display: `@bracket` (yes/no) → bracket on/off, else auto; `@show-number` (`actual`, `both`, `none`) and `@show-type` → number style. Export writes `time-modification` on every member with the **combined** ratio, `tuplet` start/stop at each level with `@number` = nesting level, `tuplet-actual`/`tuplet-normal` when the ratio is not the default for its unit, and the display attributes.

**SPEC-012-R-69** **Unrepresentable tuplets.** A tuplet group that crosses a barline (M R-043, Q-12), nests deeper than SPEC-001 supports, or whose members don't sum to whole units, MUST be imported as events flagged `irregularNotation` with explicit logical durations (M R-037) keeping their written values, `approximated` ("Bar 22–23, Piano: a tuplet across the barline was kept as notes with their written values but no tuplet bracket."). Members' durations still sum to the bar (M INV-014).

### 5.7 Mapping: ties, slurs, grace notes, beams and note markings
#### 5.7.1 Ties (M R-057, INV-026 to INV-028)

**SPEC-012-R-70** Ties MUST be read from `notations/tied` (`start`, `stop`, `continue`, `let-ring`) and, where a note has no `tied`, from `tie` (the playback element), the two being equivalent evidence (Appendix C, C-15). A `start` on note A MUST be matched to the **next** note B in the same part and on the same instrument with equal semitone pitch (M INV-026) whose event starts where A's event ends (any voice or staff of the instrument), preferring the same voice, then a note carrying a `stop`. Matched → tie reference (M R-057). `let-ring` → `laissez-vibrer`. A `stop` with no matching start whose note follows a volta or repeat boundary → **tie-from-elsewhere** flag (M R-054, INV-027); other unmatched starts and stops are dropped with a grouped `repaired` entry. Export writes both `tie` and `tied` for every tie (start on the source, stop on the target), `tied type="let-ring"` for l.v., and `tied type="stop"` alone for tie-from-elsewhere. Tie direction and shape (`@orientation`, bezier) are presentation: ignored on import; on export `@orientation` only for a stored override.

#### 5.7.2 Slurs (M R-083, R-085)

**SPEC-012-R-71** `notations/slur` start/stop MUST be matched by `@number` (default 1) **within the part**, in the order of R-131 *(0.2, review R12 M4: v0.1 said "in document order")*, allowing different voices and staves of the same instrument. Anchors: a note anchor when the slurred note is in a chord with notes not slurred by another number, otherwise an **event** anchor (MusicXML attaches slurs to notes; Jubelle slurs between chords attach to events). `@line-type` (solid, dashed, dotted, wavy → solid with `approximated`) → style; `@placement` / `@orientation` → direction override (above/over → up) only when set; `continue` and bezier attributes ignored. Unmatched → dropped (`repaired`). A slur whose start and end are the same event → dropped (`repaired`, M INV-030). Export writes slurs with numbers 1…16 allocated so that nested and overlapping slurs in one part use distinct numbers (lowest free number at each start), `@line-type`, `@placement` from the stored direction.

**SPEC-012-R-131** *(0.2, review R12 M4)* **Pairing order for numbered start/stop elements.** Every element that MusicXML pairs by a start and a stop with a `@number` (slurs, `wedge`, `octave-shift`, `dashes`, `bracket`, `pedal` lines, `glissando`, `slide`, `wavy-line`, `ending`, and two-staff `arpeggiate` groups) MUST be paired within its scope (the part; for `wedge`, `octave-shift` and `pedal`, the part and staff) by processing its start, continue and stop events in **musical order**: by (flow time, grace slot) of the position each event is attached to (the note's onset, or the direction's cursor position plus `offset`, R-46); at equal position, `stop` before `start`; then document order. A `stop` closes the most recently opened `start` with the same number in that scope; `continue` events are ignored for pairing. *Reasoning:* a multi-voice measure is written voice after voice with `backup` between them, so document order is not time order. A slur from voice 2 on beat 1 to voice 1 on beat 4 has its `stop` first in the document; time order pairs it correctly. Stop-before-start at the same position lets one note end a slur and start the next one with the same number, the usual reuse of numbers.

#### 5.7.3 Grace notes (M R-052, R-053)

**SPEC-012-R-72** Notes with `grace` MUST form grace groups attached to the **next** non-grace event of the same voice and staff in the measure (*before* groups); grace notes with no following non-grace event in that voice in the measure attach *after* the last event (M R-052). `grace/@slash="yes"` → acciaccatura, else appoggiatura (the group's kind from its first chord); `@steal-time-previous` → playback placement before the beat with the fraction; `@steal-time-following` → on the beat with the fraction; `@make-time` → explicit playback duration (divisions → rational); none → automatic. Grace notes in a voice that has no other event in the measure MUST be attached to a space created at the grace position (`repaired`). Export writes `grace` (with `@slash` for acciaccaturas and the steal or make-time attributes for explicit placements), in the order before/after the principal.

#### 5.7.4 Beams (M R-051, R-053)

**SPEC-012-R-73** Beams are derived in Jubelle; the importer MUST, by default, keep the file's beaming **only where it differs** from Jubelle's automatic beaming for that meter and style: it computes the automatic beam groups for the voice and stores `begin`, `continue`, `break-all`, `break-to-level-n` or `none` beam modes on the events where the file's `beam` elements (levels 1–8: `begin`, `continue`, `end`, `forward hook`, `backward hook`) imply a different grouping. An import option "Use Jubelle's automatic beaming" MUST discard the file's beaming. `@fan` (`accel`, `rit`) on level 1 → feathered beam (M R-051). *(0.4, R24; SPEC-033 review R21 M5.)* The modes are computed by SPEC-033-R-121 (`beamModesFor`); a file beaming that stored modes cannot express (a join of a non-beamable event, a join across a tuplet boundary, non-nested levels) is first reduced to its nearest representable beaming and reported as one grouped `approximated` entry, as is a hook direction that differs from the derived one. *Dependency:* until the automatic beaming of SPEC-03x exists (M04 precedes M06), the importer MUST store the file's beaming as explicit modes on every beamed event, and the round-trip tests compare beam modes as stored `[confirm]` (C-12-07). Export writes `beam` elements for every beam level from the derived beams plus overrides, and `supports element="beam" type="yes"` when available (R-109).

#### 5.7.5 Articulations, technique marks and ornaments (M R-066 to R-070)

**SPEC-012-R-74** The mapping MUST be as follows (element under `notations/articulations`, `/technical` or `/ornaments` unless stated). All are event-level attachments unless noted; `@placement` → placement; `@smufl` on `other-*` elements identifies the glyph:

| MusicXML | Jubelle (M R-…) | RT |
|---|---|---|
| `accent`, `strong-accent` (`@type` up/down), `staccato`, `tenuto`, `detached-legato`, `staccatissimo`, `spiccato`, `stress`, `unstress`, `soft-accent` | accent, marcato, staccato, tenuto, portato, staccatissimo (wedge), staccatissimo (stroke), stress, unstress, soft accent (R-066) | ✓ |
| `notations/fermata` (shape `normal`, `angled`, `square`, `double-angled`, `double-square`, `double-dot`, `half-curve`, `curlew`; `@type` upright/inverted) | fermata short/normal/long/very long and variants (R-066); `@type="inverted"` → placement below | ✓ (shapes without a Jubelle kind ≈) |
| `barline/fermata` | fermata on the last event of voice 1 of each staff in that bar `approximated` | ≈ |
| `up-bow`, `down-bow`, `harmonic` (natural/artificial; `base-pitch`, `touching-pitch`, `sounding-pitch` → `skipped` detail), `open-string`, `stopped`, `snap-pizzicato`, `thumb-position` | up-bow, down-bow, harmonic, open, stopped (+), snap pizzicato (R-066); thumb position → `other` articulation by SMuFL name | ✓ / ≈ |
| `open`, `half-muted`, `harmon-mute` (brass, 3.1) | open (R-066); half-muted and harmon → SMuFL-named articulations `[confirm]` model kinds | ≈ |
| `fingering` (`@substitution`, `@alternate`), `pluck`, `string` | fingering, finger substitution, string number (R-082; note-level) | ✓ |
| `falloff`, `doit`, `plop`, `scoop` (under `articulations`; `@line-shape`, `@line-type`, `@line-length`) | jazz fall, doit, plop, scoop (R-067): length short/medium/long → short/long (`approximated` for medium); `@line-type` `wavy` → rough, else smooth `[confirm]` | ✓ |
| `brass-bend` | jazz bend (dip) (R-067) | ✓ |
| `smear`, `flip` (technical, 3.1) | jazz smear, flip (R-067) | ✓ |
| `shake` (ornament) | jazz shake (R-067) | ✓ |
| jazz lift (rip), jazz turn, valve trill (Jubelle kinds without a MusicXML element) | exported as `other-articulation` / `other-ornament` / `other-technical` with the SMuFL glyph name in `@smufl` (e.g. `brassLiftShort`, `brassJazzTurn`, `brassValveTrill` `[confirm]` names against SMuFL 1.4) and recognised by those names on import | ✓ |
| `bend` (guitar, with `bend-alter`, `pre-bend`, `release`, 4.0 `@shape`) | *(0.5, A-XREF-3)* guitar bend (R-221; note-level): `bend-alter` → amount in semitones, `pre-bend` → pre-bend flag, `release` → release flag; a release on the note after a bend → a second bend on that note with pre-bend and release set (R-221, OD-912 Q-31); 4.0 `@shape` → `skipped` detail. Export writes the reverse. The exact MusicXML encoding (the sign of `bend-alter` for a release, and how a bend with both flags is written) `[confirm]` against the MusicXML 4.0 reference; an amount outside > 0 to 4 semitones is clipped with an `approximated` entry `[confirm]` | ≈ |
| `hammer-on`, `pull-off` (`@type` start/stop, text), `tap` | *(0.5, A-XREF-3)* hammer-on, pull-off (R-221; spanner from the start note to the stop note; text other than the derived "H"/"P" → label text override); `tap` → tapping (R-221; note-level; its text and 4.0 `@hand` → `skipped` detail) | ✓ |
| `heel`, `toe`, `fingernails`, `hole`, `arrow`, `handbell`, `golpe`, `double-tongue`, `triple-tongue`, `fret` (see §5.8.6) | `skipped` (grouped), unless a SMuFL-named Jubelle articulation kind exists for it | ✗ |
| `trill-mark` (+ `accidental-mark`), `wavy-line` start/stop | trill with auxiliary accidental (R-068); a `wavy-line` from the trill's note → trill-line spanner (R-087); a `wavy-line` without trill-mark → trill line with its own symbol flag | ✓ |
| `mordent`, `inverted-mordent` (`@long`, `@approach`, `@departure`), `turn`, `inverted-turn`, `delayed-turn`, `delayed-inverted-turn`, `vertical-turn`, `inverted-vertical-turn`, `haydn`, `schleifer` | mordent, inverted mordent, long variants (R-068); turn, inverted turn; delayed turns → turn on the event with a placement after `approximated`; vertical turns, haydn, schleifer → SMuFL-named ornaments or `skipped` | ✓ / ≈ |
| `turn/@slash` | turn with slash | ✓ |
| `ornaments/accidental-mark` (above/below) | ornament accidentals (R-068) | ✓ |
| `ornaments/tremolo` `@type="single"` (1–5 strokes), `unmeasured` | single-note tremolo, strokes or buzz (R-061) | ✓ |
| `ornaments/tremolo` `start`/`stop` | two-note tremolo container (R-062) as **R-132** defines (recognised before R-47's checks; three encodings tolerated; export in the canonical form); across staves → tremolo spanner (R-085) | ✓ |
| `arpeggiate` (`@direction`, `@number`, 4.0 `@unbroken`), `non-arpeggiate` | arpeggio up/down/none (R-069); same `@number` on chords of several staves of one instrument at one time → two-staff arpeggio spanner; `non-arpeggiate` → non-arpeggio bracket | ✓ |
| `glissando`, `slide` (`@number`, `@line-type`, text) | glissando note → note (R-085): `glissando` wavy-line default, `slide` straight; text → line text; playback parameters ✗ | ✓ (playback ✗) |
| `articulations/breath-mark` (comma, tick, upbow, salzedo), `caesura` (normal, thick, short, curved, single) | breath mark or caesura (R-070), a **staff-position** attachment at the end of the event that carries it | ✓ |
| `other-articulation`, `other-technical`, `other-ornament`, `other-notation` | a Jubelle kind if `@smufl` names one; else `skipped` (grouped by text or glyph) | ✓ / ✗ |

Playback override blocks on any of these (M R-135) have no MusicXML form (✗, §5.10). Export writes each Jubelle kind with the element in the left column, choosing the first-listed element where several map to one kind.

**SPEC-012-R-132** *(0.2, review R12 M6)* **Two-note tremolos.** The public reference describes `time-modification` as showing the cumulative sounding effect of tuplets **and double-note tremolos**, so the canonical encoding of a two-note tremolo between two chords of notated value *V* (SPEC-001-R-062, lasting *V* in all) is: each chord written with `type` and dots of *V*, a `duration` of *V*/2, `time-modification` with `actual-notes` 2 and `normal-notes` 1 (multiplied into any enclosing tuplet's ratio, R-68), and `ornaments/tremolo` `type="start"` on the first and `type="stop"` on the second with the stroke count as content `[confirm]` the ratio's orientation against the 4.0 reference (C-12-11). **Import:** S4 MUST recognise a start/stop tremolo pair on two consecutive chords of one voice **before** applying R-47's duration checks, and accept: (a) the canonical form; (b) halved durations without `time-modification`; (c) both chords at full duration *V*, which overfills the voice: the pair is made a tremolo container lasting *V* and the rest of the voice moves back by *V* (`repaired`, `MX-TREMOLO-REPAIRED`) *only if* the measure's extent then agrees with the other voices and parts; otherwise the notes are kept as written with an `approximated` entry. Neither (a) nor (b) produces a report entry. **Export:** always the canonical form.

#### 5.7.6 Note-level playback data

**SPEC-012-R-75** `note/@dynamics`, `@end-dynamics`, `@attack`, `@release`, `@pizzicato` and `play` elements are playback hints for other programs. They MUST NOT be imported as overrides by default (one grouped `info`), because Jubelle's playback derives these (P5 of SPEC-001). Note velocity overrides and playback-skip flags in Jubelle are exported only as follows: velocity override *v* → `@dynamics` = *v* × 100 / 90 with up to four decimals (MusicXML's percentage of the forte velocity 90 `[confirm]`); playback-skip → nothing unless the note is a cue (R-63). Both are ✗ for round trip.

### 5.8 Mapping: directions, structure, lyrics, harmony, tablature, percussion
#### 5.8.1 Dynamics, hairpins and lines (M R-071, R-085, R-086)

**SPEC-012-R-76** **Dynamics.** `direction-type/dynamics` children (`p` … `ppppp`, `f` … `fffff`, `mp`, `mf`, `sf`, `sfz`, `sffz`, `sfp`, `sfpp`, `fp`, `rf`, `rfz`, `fz`, `n`, `pf`, `other-dynamics`) MUST become a dynamic (M R-071) on the staff (`direction/staff`) at the direction's position, for the voice given by `direction/voice` or all voices; several children in one element → combined kind where M R-071 lists it (e.g. `sf`+`p` → sfp), else custom text; `other-dynamics` → custom text. `words` in the same `direction` immediately before or after a dynamic with "più", "poco", "subito", "molto", "sempre", "meno" (closed list `[confirm]`) → prefix or suffix. `notations/dynamics` (on a note) → the same at the note's position. `sound/@dynamics` → not imported (`info`). Export writes `direction/direction-type/dynamics`, prefix and suffix as `words` in the same `direction`, and `sound/@dynamics` derived from the playback level table for compatibility (computed from the instrument family's level relative to mf `[confirm]` formula).

**SPEC-012-R-77** **Hairpins.** `wedge` (`crescendo`, `diminuendo`, `stop`, `continue`; `@number`; `@niente`; `@line-type`) MUST be paired by number within the part and staff, in the order of R-131, into a hairpin spanner [start, end) (M R-084, R-085) with niente circle and style; the end position is the position of the `stop` direction (if equal to the start, the end of the event at that position). Text crescendi: `words` "cresc."/"dim."/"decresc." followed by `dashes` start/stop → hairpin with text style; `words` alone → staff text (or expression). Export: wedge hairpins as `wedge` start at the start position and `stop` at the end position (as a `direction` before the first note at or after the end, with `offset` when needed, or at the end of the measure); text hairpins as `words` + `dashes`.

**SPEC-012-R-78** **Octave lines.** `octave-shift` (`@type` `up`/`down`/`stop`/`continue`, `@size` 8, 15, 22, `@number`), paired per R-131, MUST become an octave line (M R-085): `down` with size 8 → 8va (the notes are printed lower than their pitch data), `up` → 8vb, and likewise 15/22. The pitch data inside the line is the true pitch (`[confirm]` against the reference's wording, C-12-11) and MUST NOT be shifted (M R-086). Export: the inverse.

**SPEC-012-R-79** **Pedal.** `pedal` (`start`, `stop`, `change`, `continue`, `sostenuto`, 4.0 `discontinue`/`resume`; `@line`, `@sign`, `@abbreviated`), paired per R-131, MUST become pedal spanners (sustain; sostenuto for `sostenuto`) with pedal-change points at `change`, style from `@line`/`@sign`; `discontinue`/`resume` → the line style's gaps `approximated`. Una corda has no MusicXML pedal type: it is exported as `words` "una corda" / "tre corde" and imported as text (✗).

**SPEC-012-R-80** **Other lines.** `bracket` (`@line-end`, `@line-type`) and `dashes` with adjacent `words`, paired per R-131, MUST become generic lines (M R-085) with start text, line style and end hook. Lines whose start text is a gradual tempo term ("rit.", "ritard.", "rall.", "accel.", "allarg.", "string.", closed list `[confirm]`) MUST become **gradual tempo changes** (M R-098) with target "until the next tempo mark" and linear curve, `approximated` when no `sound/@tempo` gives the target. Export writes gradual tempo changes as `words` + `dashes` with `sound/@tempo` at the end when the target is absolute.

#### 5.8.2 Text, rehearsal marks, tempo and swing (M R-072 to R-074, R-097, R-104 to R-107, R-215)

**SPEC-012-R-81** **Words.** `direction-type/words` MUST become text: a **system text** if 4.0 `direction/@system` is `only-top` or `also-top` (copies in several parts merged per R-134), or if the same text occurs at the same position in the top part and all parts with `@print-object="no"` except one (Appendix C, C-19); otherwise **staff text** at `direction/staff`; `@placement` → placement. Formatting attributes (`@font-weight`, `@font-style`, `@font-size`, `@font-family`, `@underline`, `@enclosure`) → run properties when they differ from the style; positions ignored. A `words` with `@xml:lang` keeps its text. Several `words` / `symbol` (SMuFL glyph names) elements in one `direction-type` sequence → one text with several runs (M R-073).

**SPEC-012-R-82** **Playing techniques.** A `words` text that matches a playing-technique entry of the catalogue (SPEC-001-R-215, e.g. "pizz.", "arco", "con sord.", "senza sord.", "mute", "open") in the instrument's family MUST, by default, become a **playing-technique** attachment with that identifier and the file's text as displayed text, with a grouped `info` entry ("'pizz.' in Violin I was recognised as a playing technique (affects playback)."); a `sound/@pizzicato` at the same position confirms the match without an entry. An import option turns this off (all such texts stay plain staff text) `[owner]` Q-12-04. *Reasoning:* SPEC-001-R-215 forbids text silently changing playback; the recognition is explicit, reported and optional, and it reproduces the file's intent, since MusicXML's own semantics for "pizz." is the `sound` attribute. Export writes techniques as `words` plus `sound/@pizzicato` for pizzicato/arco and, for mutes, a 4.0 `play/mute` on the following notes `[confirm]`.

**SPEC-012-R-83** **Rehearsal marks.** `rehearsal` → rehearsal mark (M R-074) at the bar start (positions inside a bar move to the bar start, `info`), enclosure from `@enclosure` (`square`/`rectangle` → box, `circle` → circle, `none`). The label is stored as **auto** if it equals the label Jubelle's sequence would derive at that position under the score's style, else as explicit. Export writes the displayed label with `@enclosure`, in the parts and with the `@system` values of R-134 *(0.2, review R12 M10; v0.1 wrote it only in the top part and the system-item staves' parts)*.

**SPEC-012-R-84** **Tempo.** A `direction` containing `metronome` and/or tempo `words` and/or `sound/@tempo` MUST become one tempo mark (M R-097) at its position on the system: BPM from `metronome/per-minute` when numeric (text such as "c. 120" → 120 and the text kept as display), else from `sound/@tempo` (quarter notes per minute) converted to the beat unit; beat unit from `beat-unit` + `beat-unit-dot`; text from the `words`; display options from which parts are present and `@parentheses`; metric modulation (`metronome` with two `beat-unit` groups) → beat-unit equation; `metronome-note` sequences → `skipped` detail. A `sound/@tempo` with no visible element → a hidden tempo mark. Words "a tempo", "Tempo I", "Tempo primo" → relative marks (M R-097). If the flow has no tempo at its start, the default hidden tempo of M INV-038 is created. Export writes `direction` with `words` and/or `metronome` as displayed, always with `sound/@tempo` (quarter-note BPM, up to 4 decimals) for playback, in the parts and with the `@system` values of R-134.

**SPEC-012-R-85** **Swing (4.0).** `sound/swing` (`straight`, or `first`/`second` with `swing-type` eighth or 16th and optional `swing-style` text) MUST become a positional swing change (M R-105) at that position, for all players (or, if the `sound` is in a part-specific direction not repeated in others, a per-instrument override): `straight` → the built-in Straight feel; ratios 2:1 and 3:1 → the built-in feels of that ratio; others → a new custom feel with a fixed ratio named from `swing-style` or "Swing first:second". A visible text in the same direction becomes the linked swing marking only if it is generated-style text; otherwise ordinary text. Words such as "Swing" **without** a `sound/swing` element MUST stay plain text with no playback effect (M R-107). Export: each positional change or score-default feel at a flow start → `sound/swing` with the feel's ratio at the tempo in force (tempo-dependent and role-based feels are approximated by that ratio and listed in the export summary), with the generated marking as `words` when shown.

**SPEC-012-R-134** *(0.2, review R12 M10)* **System-level items are written in every part.** Every system-position item (SPEC-001-R-063: tempo marks and tempo text, rehearsal marks, system text, navigation markers and jumps, generated swing markings, gradual tempo changes) MUST be exported **in every part** at its position, so that a part read alone (by a program that makes parts from the file, or by a reader of a version before 4.0) still has it. In the parts whose staves are the exported layout's system-item staves (SPEC-001-R-112), the top part always among them, the `direction` carries `@system="also-top"`; in every other part, `@system="only-top"`. Hidden items keep `@print-object="no"` in every copy. On **import**, identical system-level directions (same kind, text, values and position) found in several parts, with `@system` `only-top`/`also-top` or, in files without `@system`, under Appendix C's C-19, MUST be merged into **one** system item; the parts whose copy is `also-top` (or visible, before 4.0) give the system-item staves when they differ from the score's default, with an `info` entry. *Reasoning:* an arranger exports MusicXML so that someone else can print parts; rehearsal letters, tempo and D.S./Coda signs must appear in every one of them. The values `only-top`, `also-top` and `none` are MusicXML 4.0's; how a receiving program treats `only-top` in a part it extracts is `[confirm]` against the 4.0 reference (C-12-11) and by black-box test (R-121).

#### 5.8.3 Repeats, endings and jumps (M R-090 to R-093)

**SPEC-012-R-86** **Barlines.** `barline` (`@location` left/right/middle) MUST map: `bar-style` `regular`, `dotted`, `dashed`, `heavy`, `light-light`, `light-heavy`, `heavy-light`, `heavy-heavy`, `tick`, `short`, `none` → bar end kinds single, dotted, dashed, heavy, double, final, (heavy-light: derived at start repeats; elsewhere heavy `approximated`), heavy-heavy, tick, short, none (M R-028); a left barline of bar *i* is the end barline of bar *i*−1 unless it is a repeat sign; a `middle` barline → `skipped`. `repeat` `forward` → start repeat on that bar; `backward` → end repeat with play count `@times` (default 2); 4.0 `@after-jump` → the jump's "play repeats after the jump" flag of the jump preceding it `[confirm]`. Barline style that only renders a repeat (light-heavy with a backward repeat) is not stored separately.

**SPEC-012-R-87** **Endings.** `ending` (`@number` list such as "1, 2" or "1.", `@type` start/stop/discontinue, text content), paired per R-131 (scope: the part; each part's endings are then merged into one system-level volta per bar range), MUST become voltas (M R-091) over the bars from start to stop, ending numbers parsed from `@number` (comma- or space-separated integers; non-numeric → displayed text with numbers from order), display text override from the element's text when it differs from the derived "1.–2.", open end for `discontinue`. Voltas violating M INV-036 (overlap, no preceding end repeat) MUST be repaired: a missing end repeat is added at the end of the first volta (`repaired`), overlapping voltas are truncated (`repaired`).

**SPEC-012-R-88** **Markers and jumps.** `segno`, `coda` direction types and `sound/@segno`, `@coda`, `@fine`, `@tocoda`, `@dalsegno`, `@dacapo` attributes MUST become navigation markers (M R-092) and jumps (M R-093), with references resolved by the attribute values (labels); `words` "Fine", "To Coda", "D.C.", "D.S.", "D.C. al Fine", "D.S. al Coda", "D.C. al Coda", "D.S. al Fine" (and their spelled-out Italian forms; closed list `[confirm]`) without `sound` attributes MUST, by default, also become markers and jumps resolved to the nearest preceding Segno and following Coda, `approximated` ("'D.S. al Coda' in bar 48 was read as a jump; check its playback."). Unresolvable jumps → text only (`repaired`). Export writes visible signs (`segno`, `coda`, `words`) together with the `sound` attributes, labels from the marker labels, in the parts and with the `@system` values of R-134. The playback switches `playRepeat` (M R-090), volta `play` (M R-091) and jump `play` (M R-093) have no MusicXML form: written only as round-trip hints (§5.10.3); otherwise ✗.

#### 5.8.4 Lyrics (M R-075, R-076)

**SPEC-012-R-89** `lyric` MUST become lyric syllables on the event of the note (the first note of a chord carrying lyrics), for the event's voice: `@number` → line number (non-numeric numbers → line numbers in order of first appearance per part); `@name` → line kind (`verse`, `chorus`, `translation` recognised case-insensitively; others → verse with the name kept as kind label `[confirm]`); `syllabic` + `text` → syllabic type and text runs; `elision` between two text/syllabic pairs → elision to the next syllable on the same event (a lyric with *k* elisions becomes *k*+1 syllables linked by elisions, M R-075); `extend` (`start`, or no type) → an extender ending on the last event of the same voice before the next syllable of the same line (or at the event with `extend type="stop"`), validated by M INV-032; `laughing`, `humming` → text "(laughing)"/"(humming)" `approximated`; `end-line`, `end-paragraph` → `skipped`. Lyrics on rests → attached to the rest (allowed: lyrics host is an event) `[confirm]`. A first syllable whose text begins with a verse label ("1. ", "2.") keeps the text verbatim (`[confirm]` whether to split it into the verse-label property). Export writes `lyric` with `@number` = line number, `@name` = line kind, `syllabic`, `text`, `elision` (and the following syllable in the same `lyric`), `extend type="start"` on the syllable and `extend type="stop"` on the extender's last event.

#### 5.8.5 Chord symbols, fretboards, figured bass and analysis (M R-077 to R-081)

**SPEC-012-R-90** **Harmony.** `harmony` MUST become a chord symbol (M R-077) on the staff given by `harmony/staff` (default 1) at the cursor position plus `offset`: `root/root-step` + `root-alter` → root (written pitch, converted to concert by the part's transposition, R-54 `[confirm]` that harmony in transposing parts is written, C-12-11); `kind` → quality and extension by the table below; `kind/@text` → when it differs from what the score's chord convention would display, stored as the **display override** (M R-077); `degree` (`degree-value`, `degree-alter`, `degree-type` add/alter/subtract) → additions, alterations, omissions; `bass/bass-step` + `bass-alter` → bass; `inversion` → bass computed from the inversion number `approximated`; `@print-frame`, `frame` → R-91; `@parentheses-degrees`, `@use-symbols`, `@stack-degrees` → convention hints, `info`; `@print-object="no"` → invisible; several `harmony` elements at one position on one staff → MusicXML has no standard polychord encoding `[confirm]`, so the first becomes the chord symbol and each further one is kept as a separate symbol at the same position, `approximated`. Kind table:

| `kind` value | Quality, extension |
|---|---|
| `major`, `minor`, `augmented`, `diminished` | triads |
| `dominant`, `major-seventh`, `minor-seventh`, `diminished-seventh`, `augmented-seventh`, `half-diminished`, `major-minor` | dominant 7, major 7, minor 7, diminished 7, augmented 7, half-diminished, minor (maj7) |
| `major-sixth`, `minor-sixth` | major 6, minor 6 |
| `dominant-ninth`, `major-ninth`, `minor-ninth`, `dominant-11th`, `major-11th`, `minor-11th`, `dominant-13th`, `major-13th`, `minor-13th` | extensions 9, 11, 13 with the quality |
| `suspended-second`, `suspended-fourth` | sus2, sus4 |
| `power` | power (5) |
| `none` | "N.C." (no root) |
| `Neapolitan`, `Italian`, `French`, `German`, `pedal`, `Tristan`, `other` | quality "other" with the kind's text (`approximated`) |

Export writes `harmony` with `root`, `kind` (the closest value; `@text` = Jubelle's displayed kind text, `@use-symbols` when the convention uses symbols), `degree` for each alteration, addition and omission, `bass`, and `frame` when a linked fretboard exists. *(0.2, review R12 M9.)* `root` and `bass` MUST be written in the **same pitch mode as the notes of that part**: in the default transposed mode, the concert root and bass (SPEC-001-R-079) transposed by the instrument's spelled interval and spelled by the written-key enharmonic policy of the exported layout (SPEC-001-R-111), exactly as the part's written notes and key are; in the concert-score mode of R-55, concert pitch with only the octave transpositions that mode keeps. The import rule above is the inverse, so a Jubelle → MusicXML → Jubelle trip returns the same concert symbols. Polychords, the display override string and convention details are ✗ (the displayed text survives in `@text`).

**SPEC-012-R-91** **Fretboards.** `frame` (`frame-strings`, `frame-frets`, `first-fret` → base fret, `frame-note` with `string`, `fret`, `fingering`, `barre` start/stop) MUST become a fretboard diagram (M R-081) linked to the chord symbol of its `harmony`; strings without a `frame-note` are muted, `fret` 0 open. Export writes `frame` inside the linked chord symbol's `harmony`; a fretboard without a chord symbol is written in a `harmony` with `kind` `none` and `@print-object="no"` on the root display `[confirm]`.

**SPEC-012-R-92** **Figured bass, Roman numerals, harp pedals.** SPEC-001 defines only a host for figured bass and harp-pedal diagrams (NOT-045 partial). `figured-bass`, `harmony/numeral` (4.0) and `harmony/function` (deprecated), and `harp-pedals` MUST be `skipped` with one grouped entry each ("Figured bass (bar 1–64, Continuo) isn't supported yet and was left out."), until a specification defines their content `[owner]` Q-12-06. Export writes none.

#### 5.8.6 Tablature (M R-021, R-027, R-058, R-020)

**SPEC-012-R-93** A staff whose clef is `TAB` (or `staff-details` with `staff-tuning`) MUST become a tablature staff with a tuning from `staff-tuning` (`tuning-step`, `tuning-alter`, `tuning-octave`, `@line` 1 = lowest string; reversed into M R-027's highest-first order), string count from `staff-lines`, `capo` → capo, fret count default from the catalogue. `technical/string` + `fret` → the note's string assignment (M R-058); if the derived fret (from pitch, tuning and capo) differs from the file's `fret`, the file's pitch wins and the entry is `repaired`. If a part has a standard staff and a tablature staff whose notes are, bar by bar, the same pitches and rhythms, the tablature staff MUST become a **mirror staff** of the standard staff (M R-020) and its duplicated notes are not imported separately (their string assignments are copied to the source notes); otherwise both staves keep their own content. Export writes a tablature staff (or mirror) as a staff with `TAB` clef, `staff-details` (`staff-lines`, `staff-tuning`, `capo`), and notes with `technical/string` and `fret` (derived where not assigned); a mirror staff's notes are written out from the source.

#### 5.8.7 Percussion and unpitched notes (M R-025, R-026, R-060)

**SPEC-012-R-94** For a part whose notes are `unpitched` (or whose clef is `percussion`), the importer MUST build one drum-kit definition: one **component** per distinct (`instrument/@id`, display position) pair, named from the `score-instrument`'s `instrument-name` (or "Percussion *n*"), staff position from `display-step`/`display-octave` under the clef in force, default notehead from the most common `notehead`, default stem direction from the most common `stem`, playback key from the `midi-instrument/midi-unpitched` of that instrument minus 1 (R-133; else none), and stem-export category from the `instrument-sound` ID (`drum.bass-drum` → kick, `drum.snare-drum` → snare, `metal.hi-hat` → closed hi-hat…, table `[confirm]`) or the General MIDI percussion key, as a 0-based MIDI note number after R-133's conversion, through the instrument catalogue's percussion key → stem-category table, the same table SPEC-013-R-48 uses (SPEC-013 C-13-07; *0.3, R16; SPEC-013 review R13 m3:* 0.2 gave its own list, which lacked keys 35, 37, 40, 53 and 59), currently 35/36 → kick, 37/38/40 → snare, 42 → closed hi-hat, 46 → open hi-hat, 44 → hi-hat pedal, 48/50 → high tom, 45/47 → mid tom, 41/43 → floor tom, 51/53/59 → ride, 49/57 → crash, 54 → tambourine, else "other percussion" (`info`). Notes of the same component with different noteheads or articulations become **variants** (M R-026). Each note → an unpitched note referring to (component, variant). `staff-lines` 1–5 → percussion staff line count. A part with several percussion score-instruments on **separate staves** and simultaneous notes → a `percussion-multi` player (M R-017) `[confirm]`. Export writes one `score-instrument` per component variant (with `midi-instrument` / `midi-unpitched` = playback key + 1, R-133), notes as `unpitched` with `display-step`/`display-octave` from the component's staff position, `notehead`, and `instrument/@id`.

#### 5.8.8 Ossia, cues, other staff types

**SPEC-012-R-95** `staff-details/staff-type` `ossia` on a staff for a range of measures, with the staff hidden elsewhere, SHOULD become an ossia spanner (M R-088) on the staff above or below holding that content; when the shape doesn't fit (not adjacent, content outside the range), the staff is imported as an ordinary staff (`approximated`). `cue` and `editorial`/`alternate` staff types → ordinary staves with an `info` entry. Cue spanners (M R-089) are exported, when the exported layout shows them, as their derived notes with `cue` and `type/@size="cue"` plus the label as `words`; on import such notes become cue-size, playback-skipped events (R-63), not a cue spanner (✗ for the spanner). Ossias are exported as an extra staff of the part with `staff-type` `ossia` and `@print-object="no"` outside the ossia range `[confirm]`.

### 5.9 Mapping: layout, appearance, credits and title pages
*Covers ENG-068 to ENG-073 (frame data), M §5.13.*

#### 5.9.1 Three classes of presentation data
**SPEC-012-R-96** Every presentation element or attribute of MusicXML MUST fall in exactly one class, and the implementation's mapping tables MUST record the class:
- **(A) imported as Jubelle data:** page size and margins, staff size (scaling), system and page breaks, element visibility (`@print-object`), placement above/below (`@placement`), colour (`@color`, M R-005), the music and text font names, text formatting that differs from the style, credits (R-99);
- **(B) ignored on import, recomputed by Jubelle:** every absolute or relative position (`@default-x`, `@default-y`, `@relative-x`, `@relative-y`), measure widths, system and staff distances, stem lengths and directions (R-67), beam slopes, bezier and curve attributes, `@print-spacing`, line widths and note sizes in `appearance`, `print/@staff-spacing`, `measure-layout`, `system-dividers`, accidental and courtesy display already derived (R-53);
- **(C) kept for round trip:** none from other programs. *Reasoning:* Jubelle lays out its own pages (MP3). Positions written by another program are meaningful only with that program's fonts and spacing; keeping them as overrides would place items wrongly and block magnetic layout. Class (B) data yields one grouped `info` entry ("Positions and spacing from the file were not kept; Jubelle laid out the score.").

#### 5.9.2 Page, system and staff layout (M R-112, R-116, R-120)

**SPEC-012-R-97** **Import** (into the full-score layout; single-part files into that player's part layout as well `[confirm]`):
- `defaults/scaling` (`millimeters` per `tenths`) → staff size: staff space = millimeters × 10 / tenths mm (40 tenths = staff height `[confirm]`);
- `defaults/page-layout` (`page-height`, `page-width` in tenths; `page-margins` with `@type` odd/even/both) → page setup, the size matched to a named class (Letter, A4, Tabloid, …) within 1 mm, else custom;
- `print/@new-system="yes"`, `@new-page="yes"` on the first part → system or page break after the previous bar (M R-116), origin **import** ~~`[confirm]` (a new origin value, C-12-05; until added, origin `user`)~~ *(0.5: defined by SPEC-001 v0.5 R-116)*; `@blank-page` → `skipped`; `print/@page-number` → `skipped`;
- `defaults/music-font`, `word-font`, `lyric-font` (`@font-family`, `@font-size`) → style settings when the font is installed; a missing font is recorded in the style **and** reported (M R-144: never silently replaced in the stored document) — but the music-font setting MUST only be stored if the font is a SMuFL font Jubelle can use, else the default music font is kept with an `info` entry `[confirm]`;
- `staff-details/@print-object="no"` over a range → ~~staff override "hidden" in that range is not representable per range; the staff is set to "hide when empty" `approximated` `[confirm]`~~ *(0.5, A-XREF-3)* a **staff visibility range** (M R-120) over those bars of that staff; it hides the staff only in systems lying wholly inside the range (M R-120, OD-912 Q-28).
An import option "Keep page size and breaks from the file" (default **on** `[owner]` Q-12-02) controls the first three bullets; when off, the layout uses the score's defaults. *(0.2, review R12 M12.)* When the file carries valid round-trip hints with a `jubelle-stored-breaks` field (R-106), only the breaks listed there are stored (with the option on); every other `print/@new-system` or `@new-page` is the writer's computed layout and is not stored (one grouped `info` entry, `MX-BREAKS-COMPUTED`). An empty field means "no stored breaks". *Reasoning:* R-98 writes every computed system and page start so that other programs reproduce the layout; without this rule a MusicXML round trip through Jubelle would turn every computed system into a fixed break.

**SPEC-012-R-98** **Export:** `defaults` with `scaling` (from the layout's staff size, millimeters for 40 tenths), `page-layout` (page size and margins of the exported layout, in tenths), `system-layout`/`staff-layout` only if computed by the layout engine (optional), fonts (music font name; text fonts from the style); `print/@new-system` and `@new-page` at every **stored** break of the exported layout and, if the layout engine is available and the option "Include Jubelle's line and page breaks" is on (default on `[confirm]`), at every computed system and page start; `measure-numbering` per the layout's bar-number settings. Positions (`@default-x/y`, `@relative-x/y`) are written only with the option "Include manual position adjustments" (default off, `[owner]` Q-12-07), and then only `@relative-x/y` from element overrides (M R-121; staff spaces × 10 tenths). The condensed presentation is never exported (CND-057; M R-130): export reads the players' music from the snapshot only.

#### 5.9.3 Visibility, placement, colour

*Class (A) details, part of R-96:* `@print-object="no"` on a note, rest, attachment or direction → `visible = false`; `@print-object="no"` on a whole part (all its measures) → the player is imported and its staves are hidden in the full score `[confirm]`. `@placement` → placement (M R-064) when the element allows it. `@color` (#RRGGBB or #AARRGGBB) → colour (M R-005). Export writes all three from the stored values (never from layout overrides other than the exported layout's visibility).

#### 5.9.4 Credits and title pages (M R-007, R-009, R-124, R-125)

**SPEC-012-R-99** **Import.** Each `credit` on page 1 (`@page` absent or 1) MUST become a **frame item** of the full-score layout's title frame (M R-124): `credit-words` runs → rich text runs; when `credit-type` is `title`, `subtitle`, `composer`, `arranger`, `lyricist`, `rights` or `part name`, the item's text is replaced by the corresponding **field token** (M R-009) if its text equals the metadata field (which is filled from the credit if empty); alignment from `@justify` / `@halign` (left, center, right) and vertical order from `@default-y` (higher first) and `@valign`; other position data is class (B). Credits on later pages → `skipped` (page headers and footers are derived from page templates, M R-125). `credit-image` → R-100. Credits from `part name` on page 1 also give the player name if none.

**SPEC-012-R-100** **Images.** A `credit-image/@source` that names an entry inside the `.mxl` package (relative path, resolved by R-22's rules) and is PNG or JPEG within the limits of score images, SPEC-010-R-103 (≤ 25 MB per image, ≤ 250 MB of images per score), and decodable within SPEC-010-R-100's decoding limit (≤ 100 megapixels, checked before full decoding, by OS services in a worker, SPEC-010-R-120) MUST become an embedded image asset (SPEC-010-R-103) in a frame item; an image over these limits is `skipped` (`MX-IMAGE-SKIPPED`) *(0.2, review R12 M2: v0.1 used SPEC-010-R-100's card-picture limit of 50 MB, which the native save would then refuse)*; any other source (absolute path, URL, missing entry, other format) MUST NOT be opened and is `skipped`. *Reasoning:* MP1; a file must not make Jubelle read other files.

**SPEC-012-R-101** **Export.** The full-score layout's title-frame items MUST be written as `credit` elements on page 1: text runs as `credit-words` with font attributes, the `credit-type` for items consisting of one metadata token (title, subtitle, composer, arranger, lyricist, rights; `part name` for part exports), `@justify`/`@halign`/`@valign` from alignment, and `@default-x`/`@default-y` computed from the layout when available, otherwise from page size and alignment (centre top for title, right for composer, left for lyricist, bottom centre for rights). Images are written only into `.mxl` packages (as entries `images/<sha256>.<ext>` with `credit-image`). Header and footer templates are not exported (✗).

### 5.10 Jubelle-only data: what is lost on export and how the user is told
*Covers FIL-006; SPEC-141-R-58, R-85; REQ Timeline ("never… exported sheet music"); CR Parts.*

#### 5.10.1 The list
**SPEC-012-R-102** The following SPEC-001 data MUST NOT be written to MusicXML (except as round-trip hints where R-106 says so), and import creates none of it. This list is the "not representable" list SPEC-901-R-34 removes before comparing (Appendix A gives the full projection):

| Data (M R-…) | On export | Why |
|---|---|---|
| Linked passages (R-131 to R-133) | omitted | no MusicXML element (SPEC-141-R-85) |
| Playback passages and all articulation-playback levels and override blocks (R-134 to R-137) | omitted | no MusicXML element |
| Dynamic level table and per-instrument trims (R-139) | only as `sound/@dynamics` values (R-76) | no table form |
| Recorded tempo (R-101 to R-103) | omitted; printed tempo is written | hidden data; playback-only |
| Swing feels' parameters beyond one ratio; per-instrument overrides; automatic swing marking setting (R-104 to R-107, R-214) | the ratio at the tempo in force (R-85) | MusicXML swing is one ratio |
| Repeat, volta and jump playback switches (R-090, R-091, R-093, R-140) | round-trip hints only (R-106) | no element |
| Timeline custom markers (R-141) | omitted, never as hints | owner: never in exported music |
| Proofread dismissals (R-142) | omitted | — |
| Style, engraving rules, applied presets (R-143 to R-146) other than fonts and page setup | omitted | no element |
| Layout data other than the exported layout's breaks and page setup: locks, keep-togethers, bars per system, width factors, spacers, element overrides (unless R-98's option), staff overrides, part and custom layouts, Apply Part Layout provenance (R-116 to R-122, R-148) | omitted | presentation is the receiving program's |
| Items whose layout scope (R-064) excludes the exported layout, e.g. parts-only texts in a full-score export *(0.2, review R12 M11)* | omitted; the scope of the items written is not marked | MusicXML has no per-layout visibility |
| Condensing settings, groups, changes (R-126 to R-130) | omitted; the players' music is written | CR Parts; CND-057 |
| Big Band Harmony generation records and tags (R-149, R-151) | omitted (generated notes are ordinary notes) | — |
| Playback setup, plug-in state, stem-export setup (R-152, R-153) | omitted, except General-MIDI programs (R-38) | privacy and size; program-specific |
| Chord-symbol conventions, display overrides, polychords, identification provenance (R-078, R-080) | displayed text in `kind/@text` | no element |
| Written-key overrides and written spelling overrides | applied: the written pitches and keys written are the overridden ones, so the music reads the same | the override itself is not marked |
| Meter beat grouping (R-032) | omitted (beams show it) | no element |
| Tuning offsets in cents (R-003), note velocity overrides, playback-skip (R-054) | velocity as `@dynamics` (R-75); others omitted | no exact element |
| Cue spanners (R-089), ossia spanners (R-088) | as notes / extra staff (R-95) | not re-importable as spanners |
| Glissando playback kind and parameters, fermata hold factors, breath pauses, section pauses (R-085, R-099, R-070, R-031) | omitted | playback-only |
| Player groups' engraving-rule scopes, family hints, instrument range overrides, octave-transposition flags (R-014, R-015) | omitted | no element |
| Bar-level data: section-start flags (R-031) | round-trip hints only (R-106) | no element |
| Extension stores (R-167) | omitted | private data of a newer Jubelle |
| Document UUID, IDs, allocator, project metadata (R-006, R-008) | omitted | identity is per document |

**SPEC-012-R-103** The writer MUST NOT write file paths, the operating-system user name, the machine name, the document UUID or any content of the playback setup (SPEC-023-R-101 applies to all exports, not only the clipboard).

#### 5.10.2 Telling the user
**SPEC-012-R-104** **Export summary.** After every file export (not after clipboard copies), the writer MUST produce an export summary listing, for the exported scope, each row of R-102 that the score **actually uses**, with a count and one plain sentence ("3 linked passages — links stay in the Jubelle file; the notes are exported.", "Recorded tempo — the printed tempo marks are exported instead."). If the list is empty nothing is shown. The summary is shown once per export with a "Don't show this again for this score" choice (stored as an application preference per document UUID, not in the document) `[confirm]` with SPEC-09x. It MUST also be written in the export's log entry (counts only).

**SPEC-012-R-105** **Before export, nothing is asked.** Export MUST NOT ask questions about lost data before exporting (the native file keeps everything); the summary informs after the fact. *Reasoning:* exports are frequent; a question every time trains the user to dismiss it.

#### 5.10.3 Round-trip hints
**SPEC-012-R-106** Unless the export option "Add Jubelle round-trip information" is off (default **on**; *0.3:* approved by the owner, OD-905, Q-12-01 answered), the writer MUST write, in `identification/miscellaneous`, these `miscellaneous-field` elements, and nothing else Jubelle-specific:

| `@name` | Content (plain text, ASCII) |
|---|---|
| `jubelle-hints-version` | `1` |
| `jubelle-flows` | for each flow after the first: `<measure index>:<flow title>` separated by `;` (title percent-encoded for `;`, `:` and `%`) |
| `jubelle-section-starts` | measure indexes with the section-start flag |
| `jubelle-stored-breaks` *(0.2, review R12 M12)* | the **stored** system and page breaks of the exported layout, as `<measure index><kind>` separated by `;`, kind `s` (system) or `p` (page), the measure index being the first measure after the break; written whenever hints are on, empty when there are none (R-97) |
| `jubelle-repeat-playback` | measure indexes of end repeats with `playRepeat = false` |
| `jubelle-volta-playback` | `<measure index>/<ending numbers>` of voltas with `play = false` |
| `jubelle-jump-playback` | measure indexes of jumps with `play = false`, and `+` suffix where "play repeats after the jump" differs from the default |
| `jubelle-subtitle`, `jubelle-publisher`, `jubelle-dedication`, `jubelle-opus`, `jubelle-instructions`, `jubelle-custom:<name>` | the metadata fields without a MusicXML element (R-35) |

Measure indexes are 1-based positions in the part order (R-43), not measure numbers. The importer MUST treat hints as untrusted: each field is parsed with the limits of R-18, indexes outside the file's measure range or not increasing invalidate that field (ignored, `info`), and hints never create anything the file's music does not support (a playback switch on a bar without an end repeat is ignored). Hints are valid MusicXML (`miscellaneous-field` takes any text) and other programs ignore or display them as metadata `[confirm]` by black-box test. *Reasoning:* the metadata rows are harmless and useful; the structure rows make the owner's repeat and flow choices survive a MusicXML trip (current-Jubelle users and benchmarks use MusicXML as the bridge, BENCH-T E1a), at the cost of a few lines of text. Nothing private or musical-content-bearing is hidden in them, and timeline markers are excluded by the owner's rule.

### 5.11 The writer
*Covers FIL-006, FIL-022; SPEC-010-R-115; SPEC-002 D1.*

**SPEC-012-R-107** **Shape and scope.** The exporter has SPEC-010-R-115's shape: `export(snapshot, scope, options) → bytes`, run as a background job off E, reading only the snapshot (M R-186). Scope: the full score (default) or one layout (a part or custom layout: its players in its order, its concert-pitch flag as the default for R-55's option, its breaks and page setup), or a list of layouts exported one file each (batch, FIL-020 `[confirm]` SPEC-09x). The flows exported are the layout's flows shown. *(0.2, review R12 M11.)* An export of layout *L* MUST write exactly the attachments and spanners **visible in *L***: those whose layout scope (SPEC-001-R-064) includes *L* (`all`, `score-only` for the full score, `parts-only` for part layouts, or an explicit set containing *L*), written as ordinary items without any scope marking. Items whose scope excludes *L* are omitted and counted in the export summary (R-102, R-104).

**SPEC-012-R-108** **Determinism.** The same snapshot, scope, options and Jubelle version MUST produce byte-identical output on every platform and thread count (SPEC-002-R-115 D1; SPEC-901-R-61). Therefore: element and attribute order follow the schema's sequences and a fixed attribute order; numbers are formatted by a locale-independent routine (decimal point, no exponent, no trailing zeros); line endings are LF; indentation two spaces; `encoding-date` is the snapshot's last-modified date (M R-007) in ISO 8601 date form, else its creation date, else no `encoding-date` element is written (a never-saved document has no last-modified save stamp; *0.2, review R12 M13*), or a fixed date supplied by the test harness, which replaces all three; part IDs are `P1`, `P2`, … in score order; `score-instrument` IDs `P<n>-I<m>`; no IDs from the model are written. `id` attributes (3.1+) are not written.

**SPEC-012-R-109** **`supports`.** The writer MUST declare in `encoding/supports` the elements whose presence is complete in the file: `accidental`, `beam`, `stem` (`type="yes"` when written from derivations, `no` otherwise), `print` with `@attribute="new-system"` and `"new-page"` (`yes` when R-98's break option is on and the layout engine supplied computed breaks, `no` otherwise). *Reasoning:* the specification uses `supports` to tell readers whether an absent element means "none" or "not encoded".

**SPEC-012-R-110** **Divisions.** For each part the writer MUST choose `divisions` (per quarter) as the least common multiple of the denominators of all onsets and durations of that part expressed in quarter notes, so every duration is an integer. If that value exceeds 2³¹ − 1 ÷ (largest duration in quarters) or 1 048 576 `[confirm]`, the writer MUST instead set `divisions` per measure (a new `attributes/divisions` at each measure where the needed value changes), choosing each measure's LCM; if a single measure still exceeds the limit (only pathological nested tuplets), that measure's durations are rounded to the nearest division of a 1 048 576 grid with each voice's last duration adjusted so the voice sums to the measure, and the export summary lists the measure ("Bar 14: a very complex rhythm was rounded for MusicXML."). *Reasoning:* MusicXML allows divisions to change, and many readers store durations in 32-bit integers; per-part LCMs keep common files simple (RD-4's worst case, 4 nested levels with terms ≤ 13, stays under the limit).

**SPEC-012-R-111** **Measures.** Every part MUST have one `measure` per exported bar, in bar order, with the first measure's `attributes` (divisions, key, time, staves, clefs, transpose, staff-details as needed) and `attributes` again wherever any of them changes. Within a measure, voices are written in order: voice 1 of staff 1, voice 2 of staff 1, …, voice 1 of staff 2, …, each after a `backup` to the measure start (a `backup` of the full extent written by the previous voice), with `voice` numbers unique within the part: voice *v* ≤ 4 of staff *s* is written as `(s − 1) × 4 + v`, and voice *v* from 5 to 8 of staff *s* as `4 × S + (s − 1) × 4 + (v − 4)`, where *S* is the part's staff count. *(0.2, review R12 M5: v0.1's "continuing for 5–8" gave staff 1 voice 5 the same number as staff 2 voice 1, which a reader would merge into one voice. The scheme is our own design: any numbering unique within the part is valid MusicXML, and this one keeps the simple form for parts with at most four voices per staff.)* Directions are written in time order before the note at or after their position, in the voice they apply to, with `offset` when they fall between notes, `staff` always for multi-staff parts. Harmony elements precede the note at their position.

**SPEC-012-R-112** **Empty bars.** A bar whose cell is absent (bar rest) MUST be written as a measure with one `rest/@measure="yes"` per staff with the bar's duration; a bar repeat as R-66.

**SPEC-012-R-113** **`.mxl` writing.** The writer MUST produce a ZIP that satisfies SPEC-010-R-07's native subset (method 0 or 8, no data descriptors, fixed dates, UTF-8 names), containing in this order: `mimetype` (stored, content `application/vnd.recordare.musicxml`, no extra field), `META-INF/container.xml` (one `rootfile` with `full-path="score.musicxml"` and `media-type="application/vnd.recordare.musicxml+xml"`), `score.musicxml` (deflate, fixed compression level), then image entries (R-101). The ZIP writer is SPEC-010's, so `.mxl` output is deterministic (R-108). Writing `part-link` parts packages (4.0) is not offered in this version.

**SPEC-012-R-114** **Destination.** File exports go to the project's "Other Exports" folder by default (SPEC-010 §5.14, R-105) through the safe-write path (SPEC-010-R-106); export is never automatic (REQ Project Organization; SPEC-010-INV-10). Default file name: the composition name (SPEC-010-R-107) plus, for layouts other than the full score, " - " and the layout name; extension `.musicxml` or `.mxl`.

**SPEC-012-R-115** **Self-validation.** In test builds (and optionally in release builds behind a diagnostic preference), the writer's output MUST be re-read by Jubelle's own reader and, in tests, validated against the MusicXML 4.0 XSD (T-12-10). A release build MUST NOT fail an export because of its own self-check; it logs the discrepancy.

### 5.12 The clipboard flavour
*Covers NOT-028 (shared); answers SPEC-023 C-06 (R-108 row 2, R-111, R-113, R-114, R-116, R-117).*

**SPEC-012-R-116** **Encoding a fragment.** For a SPEC-023 range fragment, the MusicXML flavour MUST be a complete, standalone 4.0 `score-partwise` document produced by the writer of §5.11 from a temporary score that contains only the fragment: one part per copied staff group (an instrument's staves together), in score order; measures covering the fragment's span, the first and last measures containing the fragment's partial bars padded with `forward` (spaces) so that the document is valid on its own; in the first measure the source's divisions, key, time, clefs and transposition in force at the fragment's start (SPEC-023-R-108); transposed pitch with `transpose` (SPEC-023-R-111); `identification/encoding` with software and `supports`, and **no** credits, `defaults`, round-trip hints, metadata or `encoding-date` other than a fixed value (privacy: SPEC-023-R-101). A list fragment containing events is encoded as the range spanning its events, with unselected events written as spaces. Fragments without events (only text items) produce no MusicXML flavour.

**SPEC-012-R-117** **Reading the clipboard.** MusicXML read from the clipboard (uncompressed text or `.mxl` bytes) MUST go through the same pipeline (§5.2) with limit L13 (64 MiB) and clipboard-proportionate time; the result is not a document but a **range fragment** (SPEC-023-R-116): staves are the parts' staves in document order; the duration is the sum of the measures' durations (R-44); notes are at concert pitch (R-54, R-55); time signatures, key signatures, barlines, repeats, endings, jumps, rehearsal marks, tempo marks, credits and layout are **not** included in the fragment (SPEC-021-R-096; Q-21-23); attachments and spanners within the music are. The import report becomes the paste's partial-completion report (SPEC-021-R-012).

**SPEC-012-R-118** **Platform identifiers.** The MusicXML 4.0 specification and the IANA registrations define media types but no clipboard names (checked 5 Dec 2026, §2). Therefore:
1. **Windows:** a registered clipboard format can carry any name (RegisterClipboardFormat, Microsoft Learn `[confirm]`). Jubelle MUST publish the uncompressed flavour under the registered format name `application/vnd.recordare.musicxml+xml`, and SHOULD publish the compressed form under `application/vnd.recordare.musicxml` only if a receiving program is shown to use it.
2. **macOS:** pasteboard types are Uniform Type Identifiers (`[confirm]` Apple documentation). MusicXML 3.1 introduced "recommended UTIs" whose values were not on the pages read; the group's April 2017 public proposal used `org.w3c.music-notation.musicxml` (compressed) and `org.w3c.music-notation.musicxml.uncompressed` (uncompressed). Jubelle MUST publish the uncompressed flavour under the **final recommended UTI** once confirmed from the published specification (C-12-01), declared in the application's imported type declarations as conforming to `public.xml`; until confirmed, the 2017 proposal values are used provisionally.
3. **Aliases by observation:** the reader MUST accept a configurable **alias table** of additional platform identifiers that other programs are observed to use, filled only by black-box observation (copying from another program we run and listing the clipboard's types, CLEANROOM §1 item 5), each entry recorded with the program, version and date of observation in the test register. Publishing under an alias is allowed when the alias was observed being **read** by a program, for interoperability.
4. **Content check:** whatever identifier carried the bytes, they are accepted only if S0 recognises a MusicXML root (or an `.mxl` package); otherwise the flavour is ignored as if absent.
5. Whether a plain-text flavour whose content is a MusicXML document may be read as MusicXML is `[confirm]` with SPEC-023 (Q-23-02: "plain text alone MUST NOT be interpreted as music"); this spec proposes yes, because it is recognised by content (item 4), not interpreted as musical text.

**SPEC-012-R-119** **Cost.** Producing the flavour for 8 bars × 18 staves of BB-18×200 MUST take ≤ 200 ms off E (SPEC-023-R-156); a flavour over 64 MiB is omitted (SPEC-023-R-113).

### 5.13 Interoperability: what the reader tolerates
*Covers FIL-005, FIL-030, FIL-048, FIL-018.*

**SPEC-012-R-120** **Basis.** The reader MUST accept every document valid against the MusicXML 4.0 schema (and the 1.0–3.1 DTDs, R-02), and additionally the deviations catalogued in Appendix C, each with the interpretation and report entry given there. Appendix C is derived **only** from: (a) the specification's optional elements, defaults and permissive data types; (b) generic XML and ZIP producer behaviour (encodings, declarations, ZIP features); (c) files we author to exercise each case (C4 corpus); (d) later, black-box observation of files produced by programs we run (CLEANROOM §1 item 5) and of the owner's own exports (C1, SPEC-901 §5.19.4). It is never derived from any program's source code, test suite or sample collection (SPEC-901-R-116).

**SPEC-012-R-121** **No program-specific branches without evidence.** The reader MUST NOT contain behaviour keyed to `encoding/software` values, except where a black-box observation recorded in the test register shows that a named program's files encode a specific construct differently from the specification, and a C4 test file we authored reproduces it. Such a rule is listed in Appendix C with its evidence ID. *Reasoning:* rules keyed to program names are brittle and hard to justify; when one is needed, its provenance must be visible (clean-room record).

**SPEC-012-R-122** **Third-party files.** Whether other people's freely licensed MusicXML files may be used to test import robustness is the owner's decision DN-35 (SPEC-901 Q-901-08), **which stays open**; until answered, none is used. Example files contained in the public MusicXML 4.0 specification MAY be used as parser inputs only, subject to LR-06 `[confirm]` (SPEC-901-R-115 item 5).

**SPEC-012-R-123** **Noteflight and current Jubelle.** Files exported by Noteflight (FIL-030, FIL-048) and by current Jubelle are read as generic MusicXML; their compatibility is established by the owner check of ROADMAP M04 and SPEC-901-R-36 on the owner's machine (C1, DN-33), with findings recorded as counts by report code only.

### 5.14 Round trips and equivalence
*Covers FIL-052; SPEC-901-R-34, R-62; M R-208; ROADMAP M04 exit criteria.*

**SPEC-012-R-124** **Projection P.** P(D) is the document D with: every item of R-102's list removed or reset to its default; representational choices normalised: instrument types replaced by the type R-38 would match from the exported data; player names re-derived as R-37 does; chord-symbol display overrides removed; text styles reset to the default style for their kind with only run-level differences kept; rehearsal labels in auto mode where R-83 would infer auto; beam modes compared as R-73 stores them; stem-direction overrides removed (R-67 default); accidental display overrides `force-hide` removed when not derivable (R-53); bar display-text overrides equal to the derived number removed; layouts other than the exported one removed; in the exported layout only page setup, staff size and stored breaks kept; attachments and spanners not visible in the exported layout removed and the layout scope of the others reset to `all` (R-107; *0.2, review R12 M11*); the full-score title frame kept as items with tokens and alignment only. Appendix A is normative for P's content.

**SPEC-012-R-125** **Guarantee J→X→J.** For every valid document D whose content is in the expressible subset after P (every C3 and C4 item and every random document from SPEC-901's generator restricted to the subset): `G1_b(P(import(export(D)))) = G1_b(P(D))`, where G1_b is SPEC-901's canonical dump in ID-agnostic mode (SPEC-901-R-51 (b)) and import uses default options. This is the meaning of "equivalent" for this specification. The import report of `import(export(D))` MUST contain no entry above `info`.

**SPEC-012-R-126** **Guarantee X→J→X.** For every MusicXML file F in the **canonical form** (a file Jubelle itself could write: Appendix A's subset, written by R-108 to R-111's conventions): `normalise(export(import(F))) = normalise(F)` (SPEC-901-R-62). For other valid files inside the subset, equality holds after SPEC-901-R-62's normalisation plus the canonical-form rewrite (voice numbering, element order within a measure, divisions, derived beams, stems and accidentals), and every element outside the subset appears in the import report (SPEC-901-R-34 item 2).

**SPEC-012-R-127** **Idempotence.** For every document D: `export(import(export(D))) = export(D)` byte for byte, with the same options, the same software version and the test harness's fixed `encoding-date` (R-108) for both exports (a cheap, strong check of both directions; a D1 golden comparison, SPEC-901-R-61). *(0.2, review R12 M13: v0.1 omitted the fixed date; the imported document is new and has no last-modified date of D, so the dates would differ.)*

**SPEC-012-R-128** **Weaker levels for real-world files.** For files outside the subset, tests and the owner report use two weaker levels, defined here so results can be stated precisely: **music-equivalent**: for every staff and voice, the same sequence of (onset, notated value, tuplet ratios, spelled sounding pitches, ties) and the same attachments kinds at the same positions; **sound-equivalent**: the same (onset, duration, sounding semitone pitch) multiset per instrument (SPEC-021-INV-05's sounding equivalence). Each import-report entry of severity `approximated` or `skipped` names which level it breaks.


---

## 6. Invariants

- **SPEC-012-INV-01** Every document produced by an import passes SPEC-001's full validator (M R-181); outcomes F2 and F3 leave no document at all.
- **SPEC-012-INV-02** Reading a file causes no file-system, network or registry access other than reading the file's own bytes (R-15, R-22, R-100); importing writes no file (SPEC-010-INV-10).
- **SPEC-012-INV-03** The reader's peak memory is bounded by L12 plus the staging score, and its run time by a linear function of the input size (no super-linear step except the bounded per-measure tuplet and voice reconstruction).
- **SPEC-012-INV-04** Every element of the input not represented in the imported document is in class (B) of R-96, named as "not imported" in a mapping table, or counted in an import-report entry (MP5).
- **SPEC-012-INV-05** The writer's output for a given snapshot, scope, options and version is byte-identical everywhere (R-108), well-formed, and (in tests) valid against the MusicXML 4.0 schema.
- **SPEC-012-INV-06** No export contains a file path, user name, machine name, document UUID, model ID, plug-in state, timeline marker or condensed presentation (R-102, R-103).
- **SPEC-012-INV-07** For documents in the expressible subset, R-125 and R-127 hold.

---

## 7. Operations and behaviours

### 7.1 Import (File › Open or File › Import)
1. The user picks a file (open, double-click, drag, or "Bring into Projects"). The format registry recognises MusicXML by content (SPEC-010-R-113); `.xml`, `.musicxml`, `.mxl` and wrong extensions all work.
2. The duplicate check (R-34) runs first; if the same file was imported before, the user may open the existing project instead.
3. Import options (SPEC-09x decides whether they are shown every time or under "Import with options…"): keep page size and breaks (R-97, default on); beaming from file or automatic (R-73); keep stem directions (R-67, default off); recognise playing techniques and D.S./Fine text (R-82, R-88, default on); partial import of a damaged file (R-24, asked only when needed).
4. The import runs as a large edit (ARCH-R-58; SPEC-020-R-117): a "working…" state with progress (R-13) and Cancel (R-12). Other documents stay usable.
5. Outcome (R-28): the new document opens unsaved, named from the title or file name (SPEC-010-R-114), with the report window for outcomes S2 and P.

**Errors** (plain messages from the message catalogue):

| Code | Outcome | Message (reference language) |
|---|---|---|
| `MX-F-NOT-MUSICXML` | F2 | "This file isn't a MusicXML score." |
| `MX-F-OPUS` | F2 | R-05's message |
| `MX-F-ENCODING` | F2 | R-17's message |
| `MX-F-LIMIT` | F2 | "This file is too large or too complex for Jubelle to import safely ({limit})." |
| `MX-F-PACKAGE` | F2 | "This compressed MusicXML file is damaged or uses a feature Jubelle can't read." |
| `MX-F-XML` | F2 or P | "This file is damaged at line {line}." (+ R-24's offer) |
| `MX-F-NO-PARTS` | F2 | "This file contains no music parts." |
| `MX-F-INTERNAL` | F3 | R-26's message |

### 7.2 Import into an open score
Importing a MusicXML file **into** an existing score (as new flows or players) is not defined in this version; the user can open the file and copy and paste, or paste MusicXML from another program (§5.12). `[confirm]` with SPEC-020-R-117, which lists "import into an open score" as a large edit (Q-12-09).

### 7.3 Export (File › Export › MusicXML)
1. The user chooses scope (full score, a part, a custom layout, or several), format (`.musicxml` or `.mxl`) and options: concert pitch (R-55, default off); include Jubelle's breaks (R-98, default on); include manual position adjustments (R-98, default off); add Jubelle round-trip information (R-106, default on); one file per flow (R-51, default off).
2. The export runs as a background job (SPEC-010-R-115) from the snapshot taken at the command; editing continues.
3. The file is written to Other Exports (R-114) by the safe-write path; on failure SPEC-010's messages apply and no partial file remains.
4. The export summary (R-104) is shown if anything was not exported.

### 7.4 Copy and paste
As SPEC-023 §5.12 to §5.14, with R-116 to R-119 here.

---

## 8. Performance and quality targets

Absolute targets are judged on SPEC-900's reference machines (RM-W/RM-W0, RM-M) under its protocol, on its C2 documents.

| ID | Target | Document | Value | Source |
|---|---|---|---|---|
| **SPEC-012-P-01** | import into a new document → first page shown | ORCH-40×300's MusicXML export | median ≤ 3 s (stretch ≤ 2 s); UI thread never blocked > 100 ms | PB-055 |
| **SPEC-012-P-02** | as P-01 | BB-18×200's export | median ≤ 1 s | PB-056 |
| **SPEC-012-P-03** | this spec's layer shares of P-01 (SPEC-900-R-71): S0–S2 read and parse ≤ 0.5 s; S3–S5 interpret and resolve ≤ 0.8 s; S6–S7 build, validate, adopt ≤ 0.6 s; leaving ≥ 1.1 s for first-page layout and reserve `[confirm]` (C-12-08) | ORCH-40×300 | as stated | SPEC-900-R-71 |
| **SPEC-012-P-04** | peak memory during import, above idle | ORCH-40×300 | ≤ 3 × the imported model's accounted size + 100 MB | PB-124 |
| **SPEC-012-P-05** | MusicXML export | ORCH-40×300 | median ≤ 2 s (stretch ≤ 1 s), off E | PB-095 |
| **SPEC-012-P-06** | `.mxl` export | ORCH-40×300 | ≤ P-05 + 1 s | new |
| **SPEC-012-P-07** | clipboard flavour, 8 bars × 18 staves | BB-18×200 | ≤ 200 ms off E | SPEC-023-R-156 |
| **SPEC-012-P-08** | clipboard MusicXML read into a fragment, same size | BB-18×200 | ≤ 200 ms off E | new |
| **SPEC-012-P-09** | rejection of input breaking a limit visible in headers (file size, declared ZIP sizes) | C6 | ≤ 100 ms; ≤ 16 MB above idle | SPEC-010 T-10 |
| **SPEC-012-P-10** | rejection of input breaking a limit found while parsing | C6 | ≤ time to parse the bytes read so far + 50 ms; memory ≤ L12 | R-18 |
| **SPEC-012-P-11** | cancellation latency, as seen by the user | ORCH-40×300; a file near L1 | ≤ 100 ms | R-12, R-129 |
| **SPEC-012-P-12** | determinism | C2, C3, C4 | byte-identical exports on Windows and macOS, 1 to 64 workers | R-108; SPEC-901-R-31 |
| **SPEC-012-P-13** | fuzzing | MusicXML and `.mxl` targets | 24 h per target with no finding, at M04 and before each release | SPEC-901-R-86 |
| **SPEC-012-P-14** | round-trip pass rate | C3, C4, random subset documents | 100 % of supported element kinds; every unsupported element in the report | ROADMAP M04; SPEC-901-R-34 |

Quality targets: the import report of each one-feature C4 file has no entry above `info` for that feature; for C1 files the owner confirms the listed differences are understood (ROADMAP M04 owner check).

---

## 9. Test obligations

All tests follow SPEC-901 (levels, result records, corpus rules R-114 to R-117). Corpus files named below are authored by us (C4) unless stated.

- **T-12-01 Formats and versions** [R-01 to R-09]: one C4 file per version 1.0, 1.1, 2.0, 3.0, 3.1, 4.0 with the same music (constructs available in each version), partwise and timewise, `.musicxml`, `.xml`, wrong extension, `.mxl` with and without `mimetype`, with data descriptors, with extra rootfiles; all import to the same document (G1_b equal); an `opus` file is refused without opening anything; a "5.0" file imports with the newer-version entry.
- **T-12-02 Mapping rows, import** [R-35 to R-101]: one C4 file per row of every mapping table (≈ 250 files), each with its expected G1 dump (golden) and expected report dump (G11); a review checks each row cites the 4.0 reference element.
- **T-12-03 Mapping rows, export** [same]: for each C4 Jubelle document (one per row), the export's normalised MusicXML (SPEC-901-R-62) equals its golden; byte goldens on both platforms (SPEC-901-R-61).
- **T-12-04 Bar-length repair** [R-43, R-44, R-46, R-47]: pickups, implicit measures, short last bar, underfull and overfull measures, parts of different lengths, `backup` beyond the start, durations disagreeing with `type`, measure rests with wrong durations; *(0.2, R12 M3)* a pickup played by one part while every other part has a whole-measure rest stated with the pickup's duration, with the full meter's duration, and with no valid duration (all give the pickup); a bar in which every part has only measure rests: expected bars, spaces, `irregularNotation` events and report entries.
- **T-12-05 Voices and staves** [R-48 to R-50]: voices numbered 1–4 per staff, "5–8" on staff 2, non-numeric voices, nine voices, cross-staff beaming between piano staves, rest-only voices, `forward` gaps.
- **T-12-06 Transposition** [R-54, R-55, R-56]: B♭ trumpet, E♭ alto, F horn without key signature, tenor sax (−M9), guitar (−P8), piccolo (+P8), mid-part transposition change, 4.0 concert score with `for-part`; concert pitches, written-spelling overrides and keys as expected; export → import returns the same concert pitches and written spellings (SPEC-023 T-23-45 shares the trumpet and alto cases); *(0.2, R12 M9)* chord symbols in the B♭ trumpet and E♭ alto parts are exported at written pitch in transposed mode and at concert pitch in concert-score mode, and re-import to the same concert symbols.
- **T-12-07 Tuplets and two-note tremolos** [R-68, R-69, R-132]: every ratio 2:3 to 13:8 at each unit value, nesting to 4 levels (RD-4), tuplets without brackets, with only `time-modification`, crossing a barline, inconsistent sums; *(0.2, R12 M6)* two-note tremolos in the three encodings of R-132, alone and inside a triplet, with no report entry for (a) and (b), and export in the canonical form.
- **T-12-08 Spanners and pairing** [R-70, R-71, R-77 to R-80, R-87, R-131]: *(0.2, R12 M4)* a slur from voice 2 to voice 1 in one measure written voice 1 first (stop before start in document order), a stop and a new start of the same number on one note, a wedge whose stop is written in an earlier voice; overlapping slur numbers, slurs across voices and staves, unmatched starts and stops, ties into voltas, hairpins ending at bar ends, octave lines, pedal changes, voltas without end repeats.
- **T-12-09 Text semantics** [R-81 to R-85, R-88]: techniques with and without `sound`, the option off; D.S. al Coda with and without `sound` attributes; "Swing" text without `swing`; 4.0 `swing` ratios 2:1, 3:1, 5:3, straight; metric modulation; tempo text only, metronome only, `sound` only.
- **T-12-10 Schema validity** [R-07, R-08, R-115, INV-05]: every export of C2, C3, C4 and random documents is valid against the published MusicXML 4.0 XSD, checked by a schema validator used as a build-time tool only (choice recorded in DEPENDENCIES by the coordinator, e.g. a permissively licensed validator, `[confirm]` C-12-09).
- **T-12-11 Round trip J→X→J** [R-124, R-125, INV-07]: C3, C4, and ≥ 10 000 random documents per CI run (≥ 1 000 000 nightly, SPEC-001-R-201's counts) from SPEC-901's generator restricted to Appendix A; failures shrunk and kept in C7.
- **T-12-12 Round trip X→J→X** [R-126]: canonical-form C4 files; non-canonical valid files equal after normalisation; every out-of-subset element reported.
- **T-12-13 Idempotence** [R-127]: all of C2, C3, C4 and the random documents.
- **T-12-14 Round-trip hints** [R-106, R-97]: flows, section starts, playback switches and metadata survive; *(0.2, R12 M12)* with computed breaks written (R-98 option on), J→X→J stores only the breaks listed in `jubelle-stored-breaks` (an empty field stores none), and a file without hints keeps every break; hints with out-of-range, decreasing, oversized, duplicated or malformed values are ignored with `info`; the option off writes no `miscellaneous-field` named `jubelle-*`; timeline markers never appear.
- **T-12-15 Export summary** [R-102 to R-105]: a document using every R-102 row lists each with its count; a document using none shows nothing; INV-06 checked by scanning exports for the test machine's user name, paths, UUID and canary strings placed in plug-in state.
- **T-12-16 Divisions** [R-110]: LCM per part; the per-measure fallback; the rounding fallback on a synthetic measure beyond the limit, listed in the summary.
- **T-12-17 Layout and credits** [R-96 to R-101]: page size and margins, breaks (option on/off), fonts present and missing, credits with types and without, credit images in `.mxl` (valid, oversized, outside the archive, absolute path, URL): no access outside the package (checked by a file-system and network access monitor in the test harness).
- **T-12-18 Clipboard** [R-116 to R-119]: fragment encodings (range, list, partial bars, transposing instruments) are standalone valid documents; reading MusicXML from a fake clipboard gives the expected fragment (no meters, keys or structure); identifiers published as R-118 says; alias table entries accepted; non-MusicXML bytes under a MusicXML identifier ignored; the 64 MiB limit.
- **T-12-19 Instruments and percussion** [R-36 to R-42, R-94, R-133]: matching by sound ID, name, MIDI program and generic fallback; doublings with instrument changes; drum kits from GM keys and sound IDs; variants; multi-staff percussion; *(0.2, R12 M7)* `midi-unpitched` 37 gives playback key 36 (kick) and export writes it back as 37; `midi-program` 1 is the first General MIDI program; values 0 and 129 are reported.
- **T-12-20 Tablature** [R-93]: tunings (drop D, 7-string, bass, banjo per catalogue), capo, mirror detection, disagreeing frets.
- **T-12-21 Lyrics and harmony** [R-89 to R-92]: verses, elisions, extenders, lyrics on rests; every `kind` value, degrees, bass, inversion, frames; figured bass, numerals and harp pedals reported as skipped.
- **T-12-22 Determinism** [R-108, P-12]: exports of C2, C3, C4 byte-identical on Windows and macOS, in Release and Test flavours, with 1, 2, 4, 8, 64 workers (SPEC-901-R-31).
- **T-12-23 Report** [R-28 to R-33]: canonical dump; grouping; summary order; locations follow later edits; a clean import of a large canonical file has ≤ 5 `info` groups.
- **T-12-24 Duplicate import** [R-34]: the same file twice, a renamed copy, a re-zipped `.mxl` (different bytes: not a duplicate, by design of SPEC-010-R-97).
- **T-12-25 Cancellation and progress** [R-12, R-13, R-129, P-11]: *(0.2, R12 M1)* Cancel during the parser call on the largest C2 export and on a file near L1 ends the "working…" state within 100 ms; the detached job's result is never adopted; progress never moves backwards or jumps during the parser call.
- **T-12-26 Partial recovery** [R-24, R-25, R-26]: truncation at every measure boundary and at 1 000 random byte offsets of a C3 file: either F2 or a P outcome importing exactly the complete measures, built by R-130's cut-and-close method (the test also runs with a parser stub that keeps no partial tree); a synthetic arithmetic overflow in one measure empties only that bar.
- **T-12-30 Hostile inputs** [R-15 to R-23, INV-02, INV-03; C6]: billion-laughs and quadratic-blowup entity documents; external entities and external DTD subsets pointing to a local canary file and to a local network listener (the test asserts the canary is never read and no connection arrives); XInclude; nesting depth 10⁶; 10⁸ empty elements; a 2 GiB attribute (streamed generator, not stored); names of 1 MB; UTF-16 without BOM; invalid UTF-8; `.mxl` ZIP bombs (high ratio, nested archives as entries, declared sizes lying), path traversal in entry names and `full-path`, symlink-like entries, duplicate names, 10⁶ entries, encrypted entries, CRC errors; `divisions` 2³¹ and durations overflowing 64-bit products; 10⁵ measures with LCM explosions. Each: no crash, no hang, the expected outcome, P-09/P-10 met, memory within L12.
- **T-12-31 Fuzzing** [R-24, R-27; SPEC-901-R-83 to R-87]: two targets (uncompressed document; `.mxl` package), structure-aware with an element and attribute dictionary built from the 4.0 XSD and a grammar-based generator of valid-looking documents; findings per SPEC-901-R-85, including the oracles "a loaded document passes the full validator" and "if it loads, export → import is music-equivalent to it (R-128)". Durations per SPEC-901-R-86.
- **T-12-32 Performance** [P-01 to P-11]: benchmarks B-IMPORT and B-MXL-EXPORT (SPEC-900) with layer timestamps for P-03.
- **T-12-33 Owner check (M04)** [R-123]: the owner's 5–10 charts exported from current Jubelle as MusicXML import with a report; results recorded as counts by code only (SPEC-901-R-36, DN-33).
- **T-12-35 System items in every part** [R-134; *0.2, R12 M10*]: a three-part score with rehearsal marks, tempo, D.S. al Coda and system text exports them in every part with `also-top` in the system-item staves' parts and `only-top` elsewhere; re-import gives one item each and the same system-item staves; a pre-4.0 file with the same text in every part (C-19) gives one item.
- **T-12-36 Layout scope** [R-107, R-102, R-124; *0.2, R12 M11*]: a parts-only text and a score-only text: the full-score export contains only the score-only one, a part export only the parts-only one; the export summary counts the omitted item; P makes J→X→J hold.
- **T-12-37 Dates and idempotence** [R-108, R-127; *0.2, R12 M13*]: a never-saved document exports with no `encoding-date`; a saved one with its last-modified date; with the harness date fixed, R-127 holds byte for byte for all C2, C3, C4 items.
- **T-12-38 Bar repeats and slash regions** [R-65, R-66; *0.2, R12 M8*]: one-, two- and four-bar repeats export with the repeated music written out in the covered measures and `measure-repeat` carrying *n*; import of such files gives absent cells and no report entry; a file whose covered measures differ from the repeated source keeps the written music with `MX-BAR-REPEAT-DIFFERS`; `@slashes` does not change the group size; slash regions keep their underlying music.
- **T-12-34 Black-box interop register** [R-118 item 3, R-121]: each alias identifier and each program-specific rule has an observation record and a C4 reproduction file; a test fails if an entry lacks either.

Traceability: every requirement and invariant of this specification MUST map to at least one test above in the implementation's test register (SPEC-001-R-207 practice).

---

## 10. Open questions

### 10.1 For the owner `[owner]`
- **Q-12-01** When Jubelle writes a MusicXML file, may it add a few lines of hidden, standard-conforming information (movement boundaries, section starts, which repeats are switched off for playback, extra score information such as publisher) so that the file comes back into Jubelle exactly? Other programs ignore them. Timeline markers are never included. *Proposed: yes, with an option to switch it off* (R-106). **Answered by the owner, 9 Dec 2026 (OD-905): approved**, on by default with an option to switch it off; only the specified interoperability information is written, never timeline markers or other private or unrelated internal data. R-106 stands as written.
- **Q-12-02** When importing, should Jubelle keep the **page size and the line and page breaks** from the file (proposed: yes, with an option), while always doing its own spacing and positions?
- **Q-12-03** Exports of transposing instruments: written pitch with transposition information, which every program understands (proposed default), or concert pitch as an option only?
- **Q-12-04** On import, should text such as "pizz.", "arco", "mute" and "D.S. al Coda" be **recognised** so that playback follows it (proposed: yes, always listed in the report, and can be switched off)?
- **Q-12-05** A score with several movements: export as **one file** (proposed default) or one file per movement?
- **Q-12-06** Figured bass, Roman-numeral analysis and harp-pedal diagrams are not supported yet and are left out of imports (listed in the report). Do you need any of them?
- **Q-12-07** Should exports include your **manual position adjustments** (proposed: off by default, because other programs space music their own way)?
- **Q-12-08** Default export format: uncompressed `.musicxml` (proposed; readable by more tools) or compressed `.mxl` (smaller)?
- **DN-35** (unchanged, stays open): whether other people's free score files may be used to test import robustness. Until you answer, none are used.

### 10.2 To confirm with other specifications or sources `[confirm]`
- **C-12-01 Clipboard identifiers** (SPEC-023 C-06): the final recommended UTIs of MusicXML 3.1/4.0 (the pages read state they exist but not their values; the 2017 public proposal is used provisionally); Windows registered format names; whether other programs read them (black-box, R-118 item 3). Platform facts about registered clipboard formats and pasteboard UTIs were not re-read from Microsoft and Apple documentation for this draft.
- **C-12-02 XML parser** (DEPENDENCIES D-05): pugixml's handling of DOCTYPE, entities, external references, encodings (UTF-16, Latin-1), memory per input byte, and whether parsing and tree destruction are non-recursive, for the pinned version. *(0.2, review R12 M1.)* pugixml and zlib do **not** by themselves suffice: Unicode NFC normalisation and accent-insensitive matching need a Unicode service (R-17; a dependency question for the coordinator, `[owner]` if Unicode data tables are bundled); windows-1252 needs our own table (R-17); cancellation and progress inside a whole-buffer parse are not possible, so R-129 and the pre-scan (R-13, R-19) provide them; partial trees after an error are not relied on (R-130). The ZIP container is read by SPEC-010's own reader, with zlib for inflation only.
- **C-12-03 SPEC-010**: the foreign ZIP profile as a parameter of the shared ZIP reader (R-21); report persistence with the document (R-31); the "Don't show again" preference (R-104).
- **C-12-04 Limits** (R-18, L1–L13): measure the C2 documents' MusicXML exports (SPEC-900-R-21 records their sizes) and check the 4× rule; align L13 and SPEC-023-R-117's proposed clipboard limits.
- **C-12-05 SPEC-001** model gaps and proposals found while mapping *(0.5, A-XREF-3: closed by SPEC-001 v0.5 for the break origin `import` (M R-116), guitar bends, hammer-ons, pull-offs and tapping (M R-221) and per-range staff hiding (M R-120); export of staff visibility ranges (R-98) is not yet specified `[confirm]`; the other items stay open)*: ~~a break origin `import` (R-97);~~ mid-bar key changes (R-58); tuplets across barlines (Q-12, R-69); figured-bass, harp-pedal and Roman-numeral content (R-92); ~~guitar bends~~ and other technique marks without a kind (R-74); half-muted/harmon kinds; polychord encoding; `transpose/double`; ~~per-range staff hiding (R-97)~~; lyric verse labels inside syllable text (R-89). SPEC-001 Q-13 is answered by R-44 and R-47.
- **C-12-06 Instrument catalogue**: the table from `sounds.xml` IDs and General-MIDI programs to catalogue types; percussion sound IDs to stem-export categories (R-38, R-94); playing-technique words (R-82).
- **C-12-07 SPEC-03x**: automatic beaming, accidental and stem derivations used on export (R-53, R-67, R-73, R-109) and by beam-override reconstruction; until they exist (M04 precedes M06), the fallbacks stated in those requirements apply.
- **C-12-08 SPEC-900**: the layer shares of P-03; new rows P-06, P-08 to P-11.
- **C-12-09 SPEC-901 and DEPENDENCIES**: Appendix A as the "not representable" list of SPEC-901-R-34 and the subset of SPEC-901-R-62; the canonical-form rewrite rules for X→J→X (R-126); a build-time XSD validator to record in DEPENDENCIES (T-12-10).
- **C-12-10 SPEC-023**: R-116 to R-118 against SPEC-023-R-108, R-111, R-114, R-116, R-117; plain-text flavours carrying MusicXML (R-118 item 5, Q-23-02); review m11 (concert-score indication) answered by R-55.
- **C-12-11 MusicXML details not re-read** (web unavailable during drafting; *0.2:* review R12 §3 gives the reviewer's confidence for each point; settled there: nested `time-modification` is cumulative, `octave-shift` 8va is `down`, the `@dynamics` reference is 90, `measure/@text` exists since 3.1, MIDI values are 1-based (R-133), `measure-repeat` content and encoded music (R-66); still open: the sign convention of `part-transpose`, harmony pitch in transposing parts, `@system` behaviour in extracted parts, `@after-jump`, the two-note tremolo ratio orientation, the `X` numbering convention; five reference pages could not be fetched during the review): the semantics of `concert-score`, `for-part`, `part-transpose`, `part-clef`; whether nested tuplets' `time-modification` is cumulative; the encoding of two-note tremolo durations; the `octave-shift` type convention; whether `harmony` in a transposing part is written pitch; the reference velocity of `@dynamics`; `falloff` and related attribute values; 4.0 `@system` values; `@after-jump`; `measure/@text` and non-controlling numbering; DOCTYPE identifiers for 4.0; the default of `score-partwise/@version`; SMuFL names `brassLiftShort`, `brassJazzTurn`, `brassValveTrill`.
- **C-12-12 SPEC-020** (Q-12-09): whether "import into an open score" is needed in this version (§7.2).
- **C-12-13** *(0.4, R24)* SPEC-033, SPEC-080: a `stem none` imported as per-layout hide overrides (R-67) does not reach a part or custom layout created after the import. Options: copy item-level hide overrides of the full score into a new layout, or accept the difference (the user hides the stems there). Needs a design choice no review made.

### 10.3 Uncertainties stated plainly
- The author has not observed any other program's MusicXML output for this draft; Appendix C is built from the specification's permissiveness and generic producer behaviour, and must grow by black-box observation within SPEC-901's corpus rules.
- Several mapping choices (R-44 bar lengths, R-73 beaming, R-82 technique words) trade fidelity to the file against Jubelle's "store intent" principle; they are reasoned above but untested on real files.

---

## 11. Change log

| Version | Date | Author | Change |
|---|---|---|---|
| 0.1 | 5 Dec 2026 | Fresh specification agent (`sessions/2026-12-05-A-SPEC-012-musicxml.prompt.md`) | First draft. |
| 0.2 | 8 Dec 2026 | Reviewer R12 (`sessions/2026-12-08-R12-review-SPEC-012.prompt.md`), fresh agent; review `reviews/SPEC-012-review-R12.md` | Applied every Major finding (no Blocker was found): **M1** parser sufficiency: R-12, R-13, R-17, R-19, R-24 amended, new R-129 (cancel detaches the job) and R-130 (prefix recovery by cut-and-close), C-12-02 rewritten; **M2** image limits from SPEC-010-R-103 (R-100); **M3** measure rests neutral in R-44 (pickups); **M4** new R-131, pairing of start/stop elements in musical order (R-71, R-77 to R-80, R-87); **M5** unique voice numbers (R-111); **M6** new R-132, two-note tremolos; **M7** new R-133, 1-based MIDI numbers (R-38, R-94); **M8** R-65, R-66 rewritten: repeated music is written in `measure-repeat` regions, group size from the element's content; **M9** chord symbols exported in the part's pitch mode (R-90); **M10** new R-134, system-level items in every part (R-81, R-83, R-84, R-88); **M11** layout scope (R-102, R-107, R-124, Appendix A); **M12** hint `jubelle-stored-breaks` (R-106, R-97); **M13** `encoding-date` rule and R-127 with a fixed date (R-108). Minor corrections m3 (R-21 cited R-89 for R-100) and m4 (R-65 cited R-66 for SPEC-001-R-085); SPEC-001 cited as v0.4. Tests T-12-04, -06, -07, -08, -14, -19, -25, -26 extended; T-12-35 to T-12-38 added; P-11 restated; Appendix B: four codes added. Status set to Reviewed (agent). **Open (Minor, for the next revision):** m1 (other dependency versions), m2 (outcome names clash with stage names), m5 (lyric verse labels; lyrics on rests allowed), m6 (missing R-102 rows and P normalisations: una corda, other frames, expression text, flow participation, left-hand pizzicato), m7 (key vote without unpitched parts), m8 (measure numbers on export), m9 (clipboard alignment with SPEC-023), m10 (batch import), m11 (ZIP allocation, data descriptors, image base path), m12 (memory at the limits), m13 (native fuzz oracle), m14 (golden kinds), m15 (clean-room wording in Appendix C), m16 to m28 (see the review). No requirement was renumbered. |
| 0.3 | 9 Dec 2026 | Combined re-review R16 (fresh agent; OD-904; `reviews/CONSISTENCY-review-R16.md`) | Follow-ups only: Q-12-01 marked answered by the owner (OD-905), R-106 unchanged; R-28 outcome **P** defined generically so that SPEC-013-R-23 can cite it (SPEC-013 review R13 m14); R-94's percussion key → stem-category mapping is the instrument catalogue's table shared with SPEC-013-R-48, adding keys 35, 37, 40, 53, 59 (R13 m3); R-60's local-meter item cites OD-901 for M Q-02. Numbering unchanged. Status stays **Reviewed (agent)**: changes confined to the listed follow-ups. |
| 0.4 | 10 Dec 2026 | Review R24, combined engraving consistency pass (fresh agent; `reviews/CONSISTENCY-review-R24.md`) | follow-ups of reviews R20 and R21 only. R-53: no `force-show` when the derived accidental already shows; the `@print-object="no"` case cites SPEC-040's `wouldShow` (R20 m3). R-67: `stem none` becomes a hide override on (event, `stem`) in every layout from M06 (SPEC-033 P-033-01, R21 m7); new C-12-13 for layouts created later. R-73: non-representable beamings reduced by SPEC-033-R-121 and reported `approximated` (R21 M5). Status stays **Reviewed (agent)**. |
| 0.5 | 12 Dec 2026 | Consistency revision, session A-XREF-3 (fresh agent; OD-912) | Follow-ups from review R25 of SPEC-001 v0.5 (§4), nothing else: R-74: `bend` → guitar bend, `hammer-on`/`pull-off` → spanners, `tap` → tapping (SPEC-001-R-221; Q-31 answer for a release on the next note), MusicXML encoding details and out-of-range clipping left `[confirm]`; R-97: break origin `import` defined (SPEC-001-R-116), `[confirm]` removed; `staff-details/@print-object="no"` over a range → staff visibility range (SPEC-001-R-120, Q-28), `[confirm]` removed; C-12-05: those items closed, export of staff visibility ranges noted `[confirm]`; header: depends on SPEC-001 v0.5. R-133 already agrees with SPEC-001-R-025. Consistency with SPEC-001 v0.5 (OD-912); confined to cross-reference items, status unchanged. |

---

## Appendix A: The expressible subset and projection P (normative)

**In the subset** (round trip exact after P): metadata fields of R-35 and R-106; players, instruments (type as matched, names, transposition, instrument changes), staves, staff types standard/percussion/tablature, line counts, mirror tab staves, player groups; flows (with hints); bars with durations, pickups and irregular bars, numbering restarts and display texts, barline kinds of R-86, section starts (with hints); meters (groups, additive, combined, display styles, open; local meters); keys (standard, custom, open, local; written-key choices as the written keys written); clefs (incl. applies-to via concert scores only when the concert option is used); events: chords, rests, bar rests, spaces, visibility, cue size, staff shifts, rest positions that differ from derived; notated values and dots; tuplets within one bar (nesting ≤ 4); grace groups before and after with kinds and playback placement; two-note and single-note tremolos; notes: spelled pitch, written spelling overrides, accidental overrides of R-53, noteheads with SMuFL equivalents, ties (incl. l.v. and tie-from-elsewhere), string assignments, slash and unpitched notes, drum kits (components, variants, staff positions, noteheads, playback keys, stem-export categories as R-94 infers them); attachments of R-74 marked ✓, dynamics with prefix/suffix, text with run formatting, playing techniques (with R-82 on), rehearsal marks, tempo marks (incl. relative and metric modulation), positional swing changes with built-in fixed-ratio feels, lyrics, chord symbols (semantics, not display overrides), fretboards; spanners: slurs, hairpins (incl. text style), octave lines, pedals (sustain, sostenuto), trill lines, glissandos (not playback), generic lines, gradual tempo changes with "until next" target, voltas, bar repeats, slash regions, two-staff arpeggios; repeats, markers and jumps (switches with hints); colour, placement, visibility; the exported layout's page setup, staff size and stored breaks; title-frame items as tokens/text with alignment.

**Projection P removes or normalises:** everything in R-102's table; items not visible in the exported layout, and the layout scope of the rest (reset to `all`; R-107); beat groupings; layouts other than the exported one and, in it, everything but page setup, staff size and stored breaks; element and derived-key overrides (unless R-98's option, then only offsets); stem-direction overrides; accidental `force-hide` overrides (until SPEC-03x); chord-symbol display overrides and polychords; text style references (to the kind's default); tempo-dependent or role-based swing feels (to the fixed ratio exported); instrument range overrides and octave-transposition flags; ossia and cue spanners; tuning offsets, velocity overrides and playback-skip except on cue notes; all IDs (ID-agnostic comparison); creation and modification dates; the document UUID.

## Appendix B: Import report codes (initial catalogue)

Severity in brackets. Messages are catalogue entries (SPEC-901-R-24); wording here is indicative.

| Code | Sev. | Meaning |
|---|---|---|
| `MX-VERSION-NEWER` | info | newer MusicXML version (R-03) |
| `MX-UNKNOWN-ELEMENT` | skipped | element not mapped (grouped by name) |
| `MX-ENCODING-CONVERTED` | info | Latin-1/windows-1252 converted (R-17) |
| `MX-TEXT-INVALID` | repaired | invalid text sequences replaced (R-17) |
| `MX-XML-ENTITY` | repaired | entity reference kept as text (R-15) |
| `MX-XML-TRUNCATED` | repaired | partial import of a damaged file (R-24) |
| `MX-MXL-OTHER-ROOTFILE` | info | other renditions ignored (R-06) |
| `MX-MXL-FALLBACK` | repaired | no usable container.xml (R-06) |
| `MX-MXL-PATH-CASE` | repaired | rootfile path matched by case (R-22) |
| `MX-PART-UNMATCHED` | repaired | part without score-part or vice versa (R-36) |
| `MX-INSTR-MATCHED` | info / approximated | instrument matched by name, MIDI or generic (R-38) |
| `MX-INSTR-SIMULTANEOUS` | approximated | two instruments at once kept on one (R-39) |
| `MX-PARTS-PADDED` | repaired | parts of different lengths (R-43) |
| `MX-BAR-SHORT`, `MX-BAR-LONG` | info / repaired | bar shorter or longer than its meter (R-44) |
| `MX-VOICE-GAP` | repaired | voice 1 completed with spaces (R-44) |
| `MX-DURATION-MISMATCH` | approximated | `type` disagrees with duration (R-47) |
| `MX-DURATION-NOTATED` | repaired | value written by `notate` (R-47) |
| `MX-VOICE-MERGED` | approximated / skipped | more than 8 voices (R-48) |
| `MX-BAR-UNREADABLE` | skipped | measure left empty (R-25) |
| `MX-PITCH-RANGE`, `MX-ALTER-APPROX` | repaired / approximated | pitch or alteration out of range (R-52) |
| `MX-TRANSPOSE-DOUBLE` | skipped | octave doubling (R-54) |
| `MX-KEY-LOCAL`, `MX-KEY-MOVED` | info / approximated | local keys; mid-bar key moved (R-56, R-58) |
| `MX-TIME-MOVED`, `MX-TIME-POLYMETER` | repaired / approximated | (R-60) |
| `MX-CHORD-DURATIONS` | approximated | chord members with different durations (R-61) |
| `MX-STEMS-RECALC`, `MX-POSITIONS-IGNORED`, `MX-PLAYBACK-HINTS-IGNORED` | info | (R-67, R-96, R-75) |
| `MX-TUPLET-IRREGULAR` | approximated | tuplet kept as plain values (R-69) |
| `MX-PAIR-UNMATCHED` | repaired | tie, slur, wedge, line, ending start/stop without partner |
| `MX-NOTATION-SKIPPED` | skipped | marking without a Jubelle kind (R-74), grouped by kind |
| `MX-TECHNIQUE-RECOGNISED`, `MX-JUMP-FROM-TEXT`, `MX-GRADUAL-TEMPO-FROM-TEXT` | info / approximated | (R-82, R-88, R-80) |
| `MX-VOLTA-REPAIRED` | repaired | (R-87) |
| `MX-FIGURED-BASS`, `MX-NUMERAL`, `MX-HARP-PEDALS` | skipped | (R-92) |
| `MX-TAB-FRET` | repaired | fret disagrees with pitch (R-93) |
| `MX-CREDIT-LATER-PAGE`, `MX-IMAGE-SKIPPED` | skipped | (R-99, R-100) |
| `MX-HINTS-INVALID` | info | round-trip hint ignored (R-106) |
| `MX-INTERNAL-REPAIR` | skipped | build retry removed items (R-26) |
| `MX-BREAKS-COMPUTED` | info | breaks not listed in `jubelle-stored-breaks` not stored (R-97; 0.2) |
| `MX-TREMOLO-REPAIRED` | repaired | two-note tremolo written at full durations (R-132; 0.2) |
| `MX-BAR-REPEAT-DIFFERS` | approximated | bar-repeat region whose written music differs from the repeated bars (R-66; 0.2) |
| `MX-MIDI-RANGE` | repaired | MIDI channel, program or unpitched value out of range (R-133; 0.2) |

## Appendix C: Tolerated deviations (initial catalogue)

Basis per R-120: (S) the specification permits it; (G) generic XML/ZIP producer behaviour; each has a C4 file we author. No entry is derived from another program's code or files.

| # | Deviation | Basis | Interpretation |
|---|---|---|---|
| C-01 | `.xml` extension, or none | S, G | recognised by content (SPEC-010-R-113) |
| C-02 | `.mxl` without `mimetype`; with data descriptors, extra fields, comments | S (pre-3.1), G | accepted (R-21, R-23) |
| C-03 | rootfile `full-path` differing only in letter case | G | accepted, `repaired` (R-22) |
| C-04 | UTF-16 with BOM; declared ISO-8859-1/windows-1252; DOCTYPE with internal subset | G | R-17, R-15 |
| C-05 | `score-part` without `part` | G | skipped if empty, else imported (R-36) |
| C-06 | `part` without `score-part` | G | imported as "Part n" (R-36) |
| C-07 | timewise measure missing some parts | S | empty measure for those parts (R-04) |
| C-08 | measure numbers repeated, skipped, non-numeric | S | matched by position (R-43, R-45) |
| C-09 | missing `divisions` before the first duration | G | divisions = 1, `repaired` |
| C-10 | missing `voice`, `staff`, `type` | S | voice "1", staff 1, type derived (R-47, R-48) |
| C-11 | `attributes` mid-measure (clef, key, time) | S | clef at that position; key R-58; time R-60 |
| C-12 | key/time only in the first part | G | apply to all parts at that bar (global map), `info` |
| C-13 | `backup` beyond the measure start; `forward` beyond the end | G | clamp to 0; extend extent (R-44, R-46) |
| C-14 | zero or negative durations on non-grace notes | G | treated as grace (zero) or skipped (negative), `repaired` |
| C-15 | `tie` without `tied` or vice versa | S | either is evidence (R-70) |
| C-16 | unmatched start/stop of ties, slurs, wedges, lines, endings, tuplets (after pairing in musical order, R-131) | G | dropped, `MX-PAIR-UNMATCHED` |
| C-17 | grace notes with a duration | G | duration ignored (R-47) |
| C-18 | chord members with different durations | G | R-61 |
| C-19 | system text repeated in every part, hidden in all but one | S (pre-4.0 practice permitted by `print-object`) | one system text (R-81) |
| C-20 | `harmony` before the first note or past the measure end | G | clamped into the measure, `repaired` |
| C-21 | lyrics on rests or on non-first chord notes | S | on the event (R-89) |
| C-22 | pitched notes without `pitch` (no `rest`/`unpitched`) | G | treated as rest, `repaired` |
| C-23 | `transpose` only in the first measure of a later instrument | S | instrument change (R-39) |
| C-24 | `@version` absent | S | 1.0 (R-01) |
| C-25 | decimal (non-integer) durations | S (`positive-divisions` is a decimal) | exact rational of the decimal; rounding never (R-47) |

Entries added later by black-box observation (R-121) carry an evidence ID column and the C4 reproduction file.
