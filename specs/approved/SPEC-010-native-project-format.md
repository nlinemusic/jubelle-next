# SPEC-010: Native project format and file handling

| Field | Value |
|---|---|
| ID | SPEC-010 |
| Title | Native project format and file handling: score file container and encoding, versioning, crash-safe saving, integrity, backups, autosave and recovery entry points, project folders and library on disk, pictures, rename and move, cross-platform paths, interchange hooks |
| Status | **Reviewed (agent)** (not yet approved by the owner) |
| Version | 0.6 |
| Date | 12 Dec 2026 (0.1: 1 Dec 2026; 0.2 and 0.3: 4 Dec 2026; 0.4: 5 Dec 2026; 0.5: 9 Dec 2026; 0.6: 12 Dec 2026) |
| Authoring session | `sessions/2026-12-01-A-SPEC-010-native-project-format.prompt.md`, fresh specification agent, environment ENV-A (0.1, interrupted at a usage limit); completeness check and gap filling by a second fresh agent, `sessions/2026-12-04-A-SPEC-010b-completeness.prompt.md` (0.2); Blocker and Major fixes of review R3 applied by the reviewer (0.3) |
| Depends on | SPEC-001 **v0.5** (Approved (owner), OD-912; 0.6, A-XREF-3: was v0.2); SPEC-020 **v0.2** (Draft); SPEC-021 v0.1 (Draft, being completed) |
| Reviewers | R3 (`sessions/2026-12-04-R3-review-SPEC-010.prompt.md`), fresh agent; review in `reviews/SPEC-010-review-R3.md`. No Blockers; the 13 Major findings are applied in 0.3; Minor findings open (listed in the review) |
| Inventory items covered | **FIL:** FIL-003, FIL-014, FIL-015 (the file side; the journal is SPEC-020), FIL-016 (entry points), FIL-017, FIL-018 (format corpus), FIL-020 (destination folders only), FIL-024, FIL-025 (hook only), FIL-026, FIL-027 (correct after rename and move), FIL-028 (shared import-report hook), FIL-029 (how stored), FIL-033 (the native-format equivalent: graceful degradation of newer data), FIL-037, FIL-049, FIL-052 and FIL-053 (shared hooks only). **APP:** APP-012 (file and folder engine), APP-052, APP-053, APP-054, APP-055, APP-056 (the folder side of New Score), APP-058, APP-059, APP-064 (own folders only), APP-091, APP-092 (storage of tags), APP-093, APP-047 and APP-157 (messages for file failures). **NOT-057** (hook only). **COM-024** (the uninstaller must never touch what this spec stores in user folders). |

**Numbering note (coordinator, 1 Dec):** this specification **also covers the roadmap's SPEC-011 ("project folders and library")**: the folder structure, categories, the library metadata and the file-system operations on projects are defined here (§5.9–§5.13). The *user interface* of the library remains SPEC-095. Cross-references used throughout: **SPEC-020** = transactions, undo and redo, the autosave journal and crash recovery (one combined specification, which also replaces the roadmap's SPEC-022); **SPEC-021** = editing operations; **SPEC-012** = MusicXML; **SPEC-013** = MIDI files. Where this spec relies on SPEC-020 or SPEC-021, which are being written in parallel, the assumed interface is stated and marked `[confirm]`.

---

## 0. Summary for the owner (plain language)

This document decides **how Jubelle Next keeps your work on disk**, and how it makes sure a save can never destroy a score.

1. **Your folders, as you described them.** Jubelle creates "Jubelle Projects" on your Desktop at first start (you can move it in Settings). Inside are your categories (Big Band - Jazz Band, Concert Band, Orchestra, Small Ensembles, Other, plus any you create). Each composition gets its own folder named after it, holding the score file and the folders Backups, PDF Exports (Full Score, Individual Parts, Combined Parts), Audio Exports, Video Exports and Other Exports. The export folders start empty: nothing is ever exported unless you ask.
2. **One score = one file.** The score is a single file (a compressed package, like a `.zip`). It contains everything the score needs, including pictures on title pages, so you can copy it, e-mail it or move it between Windows and Mac and it still opens.
3. **A save can never damage the last good version.** Jubelle writes the new version to a separate temporary file beside the old one, forces it onto the disk, reads it back and checks it, and only then swaps it in with one indivisible step. If the power fails at any moment, you have either the old version or the new one, complete, never a half-written file.
4. **Backups.** Every save first keeps the previous version in the project's Backups folder (by default the last 10 saves plus one per day for two weeks; your choice).
5. **Autosave doesn't touch your score file.** Every edit is recorded within about a second in a separate recovery record on your computer. After a crash, Jubelle offers to bring back your unsaved changes. Your actual score file changes only when you press Save (unless you choose otherwise, question O-03).
6. **Damaged files.** Every file carries fingerprints of its contents. If a file was damaged (for example by a failing USB stick), Jubelle tells you plainly, offers the newest good backup, or opens what it can and lists exactly what it had to repair. It never overwrites the damaged file silently.
7. **Future versions.** A score saved by a newer Jubelle opens in an older one when possible; anything the older version doesn't understand is kept untouched and passed on, and you're told. Every score saved by any released Jubelle Next will open in all later versions, forever.
8. **Renaming and moving** a composition renames its folder and score file together, safely, even if the computer crashes halfway. Two compositions with the same name never overwrite each other: the second gets "(2)".

Questions for you are in §11.

---

## 1. Scope and non-goals

### 1.1 Scope
- The **native score file**: container, part layout, encoding of the SPEC-001 model, manifest, digests, determinism.
- **Schema and versioning policy**: forward and backward compatibility, feature flags, migrations, preservation of unknown data.
- The **save pipeline**: crash-safe saving, verification, error handling, concurrent edits during a save, external changes.
- **Open and integrity checks**, damaged-file handling, repair reports.
- **Backups**: creation, naming, rotation, restore.
- **Autosave and recovery**: the division of work with SPEC-020, and the user-facing recovery entry points.
- **Project folders and library on disk** (the roadmap's SPEC-011): the main folder, categories, project folders and subfolders, project metadata, library metadata and index, project creation, rename, move, duplicate, delete, duplicate-name handling, "Add to Projects", external changes.
- **Pictures**: project card images, the Pictures folder, images embedded in scores.
- **Cross-platform paths**: Unicode, normalisation, case sensitivity, reserved names, long paths, cloud-synced folders, removable and network drives.
- **Export destinations** (where exports go; never automatic) and **shared interchange hooks** for SPEC-012 (MusicXML) and SPEC-013 (MIDI).
- Performance targets and test obligations, including round trips.

### 1.2 Non-goals (and where they go)
| Not defined here | Belongs to |
|---|---|
| The model's content and invariants | SPEC-001 (used here by requirement ID) |
| Undo history, the journal's record format, checkpoint timing, replay, the recovery dialog's mechanics | SPEC-020 (this spec supplies the file-side interface, §5.8) |
| Editing operations (including the printed-title edit offered at rename) | SPEC-021 |
| MusicXML and MIDI mapping | SPEC-012, SPEC-013 |
| The library and New Score **user interface** (cards, search, dialogs) | SPEC-095 and the New Score specification |
| Templates, engraving presets, workflow profiles, preferences **as file formats** | SPEC-09x (they MAY reuse the encoding rules of §5.3; templates reuse the container, §5.2.7) |
| PDF, audio, video export content | SPEC-05x, SPEC-07x (this spec defines only where files go and how they are written, §5.14) |
| MuseScore-format import (DN-04) | not designed; optional SPEC-014 |
| Real-time collaboration, cloud storage service | not planned |
| The uninstaller itself (COM-024) | SPEC-12x (this spec only says what it must leave alone, §5.1) |

### 1.3 Inventory coverage by section
*(Added in 0.2: the commission asks for the inventory IDs of each section.)*

| Section | Inventory items |
|---|---|
| §5.1 General | FIL-024, APP-047, APP-157, APP-064, COM-024 |
| §5.2, §5.3 Container and encoding | FIL-003, FIL-029 (how stored), FIL-033 |
| §5.4 Versioning | FIL-026, FIL-033, FIL-018 (format-history corpus) |
| §5.5 Saving | FIL-014, FIL-024, APP-047 |
| §5.6 Opening and integrity | FIL-049, APP-047 |
| §5.7 Backups | FIL-017, FIL-025 (hook only) |
| §5.8 Autosave and recovery | FIL-015, FIL-016 (entry points), NOT-057 (placement only) |
| §5.9 Main folder and library | APP-012, APP-091, APP-052, FIL-027 |
| §5.10, §5.11 Project folders, New Score | APP-053, APP-054, APP-056, APP-092 (storage of tags) |
| §5.12 File-system operations | APP-055, APP-059, APP-093, FIL-027 (after rename and move), FIL-028 (duplicates) |
| §5.13 Pictures | APP-058 |
| §5.14 Export destinations | FIL-020 (destinations only), APP-054 |
| §5.15 Names and paths | FIL-037 |
| §5.16 Interchange hooks | FIL-028 (shared import report), FIL-052, FIL-053 (hooks only) |

---

## 2. Inputs used

**Owner requirements:**
- `inputs/user/2026-11-14 Requirements (authoritative).md` [REQ]: "Performance, stability, and reliability" ("Ensure saving never corrupts the last valid version of a score"; faster loading and saving; large scores); "Project Organization, Templates, and New Score Setup" §1 (main project folder), §2 (categories), §3 (individual project folders, "Important Export Behavior", "Project Management"); §4 (New Score: composition name, category, project location); "Defined Linked Musical Passages" ("Links should remain intact when saving, closing, and reopening"); "Custom timeline markers" ("Preserve custom markers when saving and reopening"); §10 Windows and macOS ("Ensure project files work between both operating systems").
- `inputs/user/2026-12-01 Jubelle Next - Begin the Independent Development Process.md` [BR]: §3 "File handling" (native format; reliable save, autosave, recovery and backup; compatibility testing); §4 (reliable crash recovery and autosave); §7 (file reading and writing; autosave and recovery); §8 (benchmarks for opening and saving; large scores).
- `inputs/user/2026-12-01 Owner messages (verbatim).md` [OM]: 17:31 ("Make a copy of it so you do not ruin my I just might score": the owner values copies that never alter an original).

**Screened inputs:** `inputs/screened/feature-brief.md` [FB] §G (projects, pictures, Add to Projects), §M (performance; "saving never corrupts" implemented in current Jubelle), §U (offline; plain language; never weaken tests), §V (recorded tempo survives save and reopen), §X (project pictures "stored beside the project, never inside the score file; survives restart, rename and move"; missing font never silently replaced in the saved score), §Y (Add to Projects copies, asks once, duplicates by path and fingerprint), §AF (Projects page: Recent, categories with counts, delete refused while non-empty, tags, a score in several categories, card image, rename; New Score project row; "Done creates the project folder and all subfolders, then saves the score into it with a crash-safe save. If creation fails, the empty folder is removed"; accented file names), §AI (open, edit, save, close, reopen; save over an existing file).

**Architecture and registers:** `architecture/ARCHITECTURE.md` (ARCH) §3 P2, P4, P6; §5.3 (ARCH-R-16 to ARCH-R-21); §5.4 (ARCH-R-22, ARCH-R-23); §8.2 (ARCH-R-38 to ARCH-R-40); §8.4 (ARCH-R-42); §9.2 budgets; §11 (ARCH-R-47 to ARCH-R-56, container options, folder structure). `architecture/BENCHMARKS-AND-TESTING.md` (BENCH-T) §1.3 (B-OPEN, B-SAVE, B-RECOVER), §2 (corpus tiers C1–C6), §3.5, §3.6. `DECISIONS.md` (D-006; DN-16 file extension and backup retention). `DEPENDENCIES.md` (D-04 zlib, D-06 JSON). `LEGAL_RISKS.md` (LR-09 trademarks: the product and extension names). `FEATURE_INVENTORY.md`. `specs/SPEC-001-score-data-model.md` **v0.2** (after review R1; `reviews/SPEC-001-review-R1.md`, in particular M2, M13 and minor finding m13). `specs/SPEC-020-undo-journal-recovery.md` v0.1 (§6.7, §7, §12 interfaces I-1 to I-5). `specs/SPEC-021-editing-operations.md` v0.1 (SPEC-021-R-016, the clipboard fragment).

**Public standards and documentation (concepts only, restated in our own words):**
- PKWARE, *APPNOTE.TXT — .ZIP File Format Specification* (version 6.3.x): local headers, central directory, the UTF-8 name flag (general-purpose bit 11), ZIP64, "stored" and "deflate" methods.
- P. Deutsch, RFC 1951 *DEFLATE*; RFC 1950 *ZLIB*.
- OASIS *OpenDocument* packaging and W3C/IDPF *EPUB Open Container Format*: the practice of an uncompressed `mimetype` first entry in a ZIP so that the file type can be recognised from fixed bytes. Only the idea is used.
- T. Bray (ed.), RFC 8259 *The JavaScript Object Notation (JSON) Data Interchange Format* (including §6 on the interoperable integer range).
- A. Rundgren et al., RFC 8785 *JSON Canonicalization Scheme*: the ideas of sorted members and a single number form. We define our own, stricter profile.
- NIST FIPS 180-4 (SHA-256); the CRC-32C (Castagnoli) polynomial, RFC 3720 Appendix B.
- RFC 4122 / RFC 9562 (UUIDs); ISO 8601 / RFC 3339 (timestamps).
- Unicode Standard Annex #15 (*Unicode Normalization Forms*) and the default case folding of the Unicode Standard (ch. 3 and 5).
- Microsoft Learn: *Naming Files, Paths, and Namespaces* (forbidden characters, reserved device names, trailing dots and spaces); *Maximum Path Length Limitation* (MAX_PATH, the `\\?\` prefix, the LongPathsEnabled opt-in); *ReplaceFileW*, *MoveFileExW* (MOVEFILE_REPLACE_EXISTING, MOVEFILE_WRITE_THROUGH), *FlushFileBuffers*; the Known Folders API (the Desktop folder may be redirected).
- Apple: *fsync(2)* man page (fsync does not guarantee the drive has written its cache; `F_FULLFSYNC` asks the drive to flush); *rename(2)*; *Apple File System Guide* FAQ (APFS case and normalisation behaviour).
- The SQLite project's articles "SQLite As An Application File Format" and "Atomic Commit In SQLite" (reasoning about crash-safe single-file documents; cited by ARCH).
- T. S. Pillai et al., "All File Systems Are Not Created Equal: On the Complexity of Crafting Crash-Consistent Applications", OSDI 2014: the need for a file **and directory** flush around rename, and the method of testing crash consistency by recording and re-ordering writes.
- The Linux ext2/3/4 on-disk "compatible / read-only-compatible / incompatible feature" flags, as publicly documented, as the model for §5.4.3.

**Black-box statements** are marked "(black-box)". No source code of any notation program, and no description of any program's internal file format or file-reading code, was used. The REQ example tree shows a `.mscz` file name; that is the legacy product's extension and is superseded by D-006: nothing about that format is used here.

---

## 3. Design principles and the reasoning behind the main choices

**F1. Never lose work; never damage the last good version** [REQ Perf; ARCH P2]. A save is a *replacement* of one complete, verified file by another, never an edit in place. Unsaved work is protected separately by the journal (SPEC-020), so the save path can be simple and strict.

**F2. One score, one self-contained file** [ARCH-R-48, ARCH-R-54; REQ §10]. A score must survive being copied by Explorer or Finder, synced by OneDrive or iCloud, attached to an e-mail or put on a USB stick. A multi-file bundle or a live database with side files can be caught half-copied or half-synced. Therefore everything the score needs (including embedded images and plug-in states) is inside one file, and nothing inside refers to a path outside it.

**F3. The project folder is ordinary, visible, and repairable by hand.** The owner wants to work in Jubelle rather than Explorer [REQ §2], but folders will still be touched outside Jubelle. So every fact Jubelle needs to recognise a project travels **inside the project folder** (small metadata file, §5.10), the library index is only a rebuildable cache, and Jubelle copes with folders renamed or moved by hand.

**F4. Store choices, not results** [SPEC-001 P4, SPEC-001-R-187]. The file holds the model only. The single derived item allowed is an optional thumbnail (ARCH-R-56), which is excluded from all content identity.

**F5. Old files must look the same forever.** Built-in defaults will be improved over the years. A score must not change its appearance because the defaults changed. Therefore the full style is written explicitly (§5.3.5), and a setting added later has a recorded "value for older files" (§5.4.5).

**F6. Newer data is kept, not discarded** [FIL-026; SPEC-001-R-167]. An older Jubelle preserves what it doesn't understand, says so, and flags it so that the newer Jubelle checks it again (§5.4.4).

**F7. Determinism** [ARCH P4, ARCH-R-53]. The same model gives the same content bytes on every run and on both platforms. This makes integrity checks, duplicate detection, backups de-duplication and tests simple.

**F8. Plain-language outcomes** [FB U; APP-047; APP-157]. Every failure in this spec has a stated message and a way forward. No message contains IDs, codes or paths in raw form beyond the file or folder name the user knows.

### 3.1 Container: why a ZIP package
Options weighed (from ARCH §11.2): (A) ZIP package; (B) single-file SQLite database; (C) folder bundle; and, added here, (D) one uncompressed text or binary stream.
- (C) fails F2. (B) gives transactional writes, but its side files (rollback journal or WAL) and locking are risky in cloud-synced folders and network drives; we already get crash safety from the journal plus atomic replace (F1). (D) is simplest, but cannot read parts in parallel, cannot store images and plug-in blobs efficiently, and a single huge text stream is slow to parse for RD-3.
- (A) is a single file; it is universally readable by standard tools (useful for support and forensics); it allows parts to be compressed, hashed and parsed **in parallel**; images and binary blobs are stored as-is without text encoding; and a whole-file rewrite of a few MB per save fits the budget (§8). **Chosen: A**, restricted to a small, strictly validated subset of the ZIP specification (§5.2.2).

### 3.2 Encoding of parts: why canonical JSON (provisional, with a benchmark gate)
- Candidates (ARCH §11.2): canonical JSON vs a tagged binary encoding.
- JSON is a public standard [RFC 8259]; unknown members are naturally skippable and preservable (F6); a reader needs no schema compiler; diffs of two versions are readable in support work; a JSON library is already a candidate dependency (D-06).
- Cost estimate for RD-1 (≈ 80 000 notes, 60 000 events, 40 000 attachments, 8 000 spanners; SPEC-001-R-189): with compact member names, roughly 40–60 bytes per object gives **≈ 10 MB** of JSON before compression. Inflating and parsing 10 MB split into ~40 parts on several cores is in the order of tens of milliseconds; compressing it with deflate at a moderate level, in parallel, likewise. This estimate is unmeasured `[confirm]`.
- **Decision:** format 1 uses canonical JSON (§5.3) for every model part. **Gate:** before format 1.0 is frozen (milestone M03), B-OPEN-1 and B-SAVE-1 are run on RD-1 and RD-3; if the JSON encoding misses §8's budgets after reasonable optimisation, the tagged binary alternative is adopted *before* the freeze and this section is revised (SPEC-010-R-17). After the freeze, a change of encoding is a major format change.

### 3.3 Integrity: why two levels of checksums
ZIP already stores a CRC-32 per entry, which detects accidental damage of an entry. We add a **SHA-256 per part over its uncompressed bytes**, listed in a manifest, and a **content digest** over the whole document (§5.2.5). Reasons: the SHA-256 makes the document's identity independent of the compressor and its version (F7); it gives a reliable fingerprint for duplicate detection ("Add to Projects", backups), for deciding in recovery whether a file is the same saved file (SPEC-020-R-119; SPEC-020's own base files use the whole-file SHA-256), and for detecting external modification. SHA-256 costs ~20–40 ms for 10 MB on one core; acceptable.

### 3.4 Crash safety: why "temporary file + flush + verify + atomic replace + directory flush"
On mainstream file systems, a rename within one directory replaces the target name in one step, but **only data that has been flushed** is guaranteed to be on disk, and the rename itself must be flushed (Pillai et al., 2014; Apple *fsync(2)*: plain fsync may leave data in the drive cache, hence `F_FULLFSYNC`). The order "write temp → flush temp → replace → flush directory" makes every crash point leave either the old complete file or the new complete file. Volumes that do not offer an atomic replace (some FAT/exFAT drivers, some network shares) get a two-step procedure whose leftovers are recognised and repaired at the next start (§5.5.4).

---

## 4. Concepts and definitions

| Term | Definition |
|---|---|
| **Score file** | One native Jubelle Next file holding one SPEC-001 document. Extension `[owner]` (O-01); written `.<ext>` below, with `.jubelle` as the working placeholder. |
| **Part** | One entry of the ZIP package (e.g. one staff's music in one flow). |
| **Manifest** | The part `META/manifest.json`: format version, feature flags, writer stamp, the list of parts with sizes and SHA-256 digests, and the content digest. |
| **Part digest** | SHA-256 of a part's **uncompressed** bytes. |
| **Content digest** | SHA-256 over the sorted list of (part name, part digest) of all **content** parts (§5.2.5). Identifies the document's content independent of compression, writer stamp and thumbnail. |
| **Writer stamp** | Save time (UTC), app version, format version written. Lives in the manifest only. |
| **Format version** | `major.minor` of the on-disk schema (ARCH-R-50). It is the serialised form of SPEC-001's schema version (SPEC-001-R-006; ARCH-R-11). |
| **Feature flag** | A named capability used by a file, in one of three classes: compatible, read-only, incompatible (§5.4.3). |
| **Save** | Replacing the score file at its path with a verified new file made from one snapshot (SPEC-001-R-182). |
| **Clean / dirty** | *(0.3, R3 finding 3)* Decided only by SPEC-020-R-26: the document is clean when SPEC-020's saved node equals its current history node. This spec reads it through SPEC-020's `isDirty(document)` and `onDirtyChanged` (SPEC-020-R-132, interface I-11, added in SPEC-020 v0.3). This spec reports saves (R-72); it never decides clean or dirty by revision number, because an undo back to the saved state is itself a new revision (SPEC-001-R-172) yet must make the document clean again (SPEC-020-R-28). |
| **Save stamps** | *(0.3, R3 finding 2)* The values a save writes as part of saving rather than as an edit (R-25): the last-modified date and application version (SPEC-001-R-007), the composition name, tags and category hint of a project's main score (SPEC-001-R-008, R-26), and a new document UUID where R-27 requires one. `stamp(S, w)` is snapshot *S* with the stamp values *w* applied. |
| **Durable** | *(0.3, R3 finding 1)* On stable storage, so that it survives a power cut or an operating-system crash, not only a crash of Jubelle. |
| **Backup** | A complete, verified score file in the project's Backups folder holding an earlier saved version. |
| **Recovery data** | The journal and checkpoints of SPEC-020, kept in local application data, never in the project folder. |
| **Main folder** | "[Product] Projects" (default "Jubelle Projects" on the Desktop) [REQ Proj §1]. |
| **Category** | A first-level folder in the main folder [REQ Proj §2]. |
| **Project** | A second-level folder (main folder › category › project) holding one main score file, its project metadata and its subfolders [REQ Proj §3]. |
| **Project metadata** | The hidden folder `.jubelle/` in a project: `project.json`, the card image (§5.10). |
| **Library metadata** | `.jubelle-library.json` in the main folder: categories, their order and display names (§5.9). |
| **Library index** | A rebuildable cache in application data for fast browsing (§5.9.4). |
| **Display name / folder name** | The name the user typed (any Unicode text) / the file-system name derived from it (§5.15). |
| **Name key** | The comparison form of a name: NFC, then Unicode default case folding (§5.15.3). Two names with equal keys are "the same name". |
| **Intent log** | A small crash-safe record of a multi-step file-system operation (rename, move…) in application data, used to complete or undo it after a crash (§5.12). |
| **Repair report** | A plain-language list of what was repaired or left out when opening a damaged or invalid file. |

---

## 5. Normative requirements

Conventions: MUST / SHOULD / MAY as in RFC 2119. Names of files, members and folders in this section are normative unless marked illustrative.

### 5.1 General

**SPEC-010-R-01** The native score file MUST store exactly one SPEC-001 document (SPEC-001-R-006) and nothing that SPEC-001-R-187 lists as derived, except the optional thumbnail (§5.2.6). (ARCH-R-56)

**SPEC-010-R-02** All file operations of this spec MUST run off the UI thread (ARCH §6 I/O thread or worker pool). The UI thread's cost of starting a save MUST be only taking the snapshot and enqueuing the job (§8). Saving, backup and export MUST read only snapshots (SPEC-001-R-186).

**SPEC-010-R-03** Every failure MUST be reported as a value with a stable code, a plain-language message and a recovery action (ARCH-R-38). The messages of §7 are normative in meaning; their wording may be refined by the UI specification. Logs MUST follow ARCH-R-42: no titles, file names or full paths; paths as tokens.

**SPEC-010-R-04** No file inside the main folder, a project folder or next to a score file MAY be created, changed or deleted except by an explicit user action, a save, a backup rotation (§5.7), project creation (§5.11) or a file-system operation the user started (§5.12). In particular, **exports MUST never be generated automatically** [REQ Proj §3 "Important Export Behavior"; APP-054].

**SPEC-010-R-05** *(added in 0.2)* Jubelle MUST keep its own data only in: the main folder and the project folders (as this spec defines), its own application-data folders (recovery data, library index, intent logs, backups of scores outside Projects, settings), and files the user explicitly saves or exports elsewhere. It MUST NOT create, change or delete files in other programs' folders, and MUST NOT register itself for or alter other programs' file types or document folders [APP-064 "never touching their files"]. The uninstaller (SPEC-12x) MUST NOT remove the main folder, any project folder, any backup, or any score file wherever it is; it MAY remove the library index, logs and caches, and MUST ask before removing recovery data that still holds unsaved work [COM-024 "keeps user scores and settings"] `[confirm]` with SPEC-12x.

### 5.2 Container

#### 5.2.1 Recognition
**SPEC-010-R-06** A score file MUST be a ZIP package whose **first entry** is named `mimetype`, stored without compression and without extra fields, containing exactly the ASCII bytes of the media type `application/vnd.jubelle.score+zip` (working name; registration and final name `[confirm]` with the product name, LR-09). A reader MUST recognise a score file by these bytes at their fixed offset, not by the extension. A template file uses the same container with role `template` in the manifest (§5.2.7).

#### 5.2.2 Allowed ZIP subset
**SPEC-010-R-07** Writers MUST produce, and readers MUST accept only, this subset of APPNOTE: methods 0 (stored) and 8 (deflate); no encryption; no multi-disk archives; no data descriptors (sizes and CRC in the local header); entry names in UTF-8 with general-purpose bit 11 set; ZIP64 records only when a size, offset or entry count exceeds the 32-bit or 16-bit limits; no extra fields other than ZIP64; DOS date/time fixed at 1980-01-01 00:00:00; external attributes 0; no comments. Readers MUST tolerate (ignore) extra fields and an archive comment written by other tools (e.g. a user re-zipping by hand), but MUST reject encryption and unsupported methods with the "damaged or unsupported" outcome (§5.6).

**SPEC-010-R-08** Readers MUST defend against hostile or broken packages, rejecting the package (§5.6, outcome D3) when: an entry name is absolute, contains `..`, a backslash, a drive letter, a control character or an empty segment; two entries have the same name key; local and central headers disagree; entries overlap; the entry count exceeds 200 000; any part's declared uncompressed size exceeds 1 GiB, the total exceeds 4 GiB, or the actual inflated size exceeds the declared size; a deflate stream's expansion ratio exceeds 1 000:1 for a part over 1 MiB. Limits are `[confirm]` against RD-3 measurements and MUST be at least 4× the largest corpus file's figures. *(0.5, R16; SPEC-012 review R12 m11, C-12-03.)* The ZIP reader MUST take its **profile** as a parameter: the native profile (R-07, the limits above) or a foreign profile such as SPEC-012-R-21's for `.mxl` files, which sets its own limits and accepts data descriptors. In a profile that accepts data descriptors, an entry with general-purpose bit 3 set has zero sizes and CRC in its local header by design; for such an entry the "local and central headers disagree" check MUST compare the central directory with the data descriptor instead of with the local header's zero fields. Every other check of this requirement applies unchanged in every profile.

#### 5.2.3 Part layout
**SPEC-010-R-09** The package MUST contain these parts (names normative; `<id>` is the decimal SPEC-001 ID):

| Part | Content | Required | Compression |
|---|---|---|---|
| `mimetype` | media type (§5.2.1) | yes | stored |
| `score/score.json` | the Score root: document UUID, ID allocator state, metadata (SPEC-001-R-007), project metadata (SPEC-001-R-008), players, instruments, staves (§5.5 of SPEC-001), libraries (drum kits, tunings, swing feels, chord-symbol conventions, text styles), style and engraving rules (SPEC-001-R-143 to R-146), playback settings and setups (SPEC-001-R-134 to R-139, R-152, R-153), the automatic swing marking setting (SPEC-001-R-214, added in SPEC-001 v0.2), proofread dismissals (SPEC-001-R-142), *(0.6, A-XREF-3)* applied-style records (SPEC-001-R-146), import records (SPEC-001-R-220), last-resolved font records (SPEC-001-R-219, save stamps, R-25), the ordered list of flow IDs and layout IDs, the Score's extension store | yes | deflate |
| `score/flows/<flowId>/flow.json` | one flow except its per-staff content: header, bar map, meter and key maps, tempo map, recorded tempo, swing map, structure, system attachments, instrument changes, spanners, timeline markers, linked-passage groups, playback passages, generation records (SPEC-001-R-010) | one per flow | deflate |
| `score/flows/<flowId>/staves/<staffId>.json` | one staff's timeline in that flow: clefs, local meters and keys, staff attachments, cells → voices → items → events → notes (SPEC-001 §5.7) | one per (flow, staff) with content; absent = no cells (all bar rests) | deflate |
| `score/layouts/<layoutId>.json` | one layout (SPEC-001 §5.13, §5.14): settings, style overrides, page setup, breaks, locks, spacers, *(0.6, A-XREF-3)* bars-per-system ranges, keep-together ranges and width factors (SPEC-001-R-117), staff visibility ranges and system visibility overrides (SPEC-001-R-120), staff and element overrides, frames (height a number or `auto`, SPEC-001-R-124; the schema default of a frame's height, for a file that omits it under R-18 item 6, is `[confirm]`), page templates, condensing settings, groups and changes | one per layout | deflate |
| `assets/<sha256>.<ext>` | an embedded image (§5.13.4) | as referenced | stored |
| `blobs/<sha256>.bin` | an opaque binary value, e.g. a plug-in state (SPEC-001-R-152) | as referenced | deflate, or stored if not smaller |
| `ext/<namespace>/<name>` | a part of a kind this version does not know, preserved (§5.4.4) | as present | as found |
| `META/thumbnail.png` | optional first-page thumbnail (§5.2.6) | no | stored |
| `META/manifest.json` | the manifest (§5.2.4) | yes, **last entry** | deflate |

*Reasoning:* splitting by flow and by staff gives natural units for parallel compression, hashing and parsing (RD-1: 40 staff parts; RD-3: 100) and keeps any damage local (a damaged staff part loses one staff of one flow, not the score, §5.6). The manifest is written last so a writer can stream parts and compute digests in one pass.

**SPEC-010-R-10** Entries other than `mimetype` MUST appear in this order: `score/score.json`; for each flow in score order, `flow.json` then its staff parts in score staff order; layouts in score order; assets and blobs by name; `ext/` parts by name; thumbnail; manifest. (Determinism, F7.)

**SPEC-010-R-11** Binary values (plug-in states, any opaque bytes of SPEC-001) MUST be stored as `blobs/` parts and referenced from JSON by digest (`"blob": "sha256:<hex>"`), never embedded as base64. Identical values MUST be stored once. *Reasoning:* base64 costs a third more space and parse time, and plug-in states can be several MB.

#### 5.2.4 The manifest
**SPEC-010-R-12** `META/manifest.json` MUST contain (member names normative):
```json
{
  "format": "jubelle-score",
  "formatVersion": [1, 0],
  "role": "score",
  "documentId": "0f8e3c5a-…-uuid",
  "features": { "incompatible": [], "readOnly": [], "compatible": [], "unverified": [] },
  "writer": { "app": "Jubelle", "appVersion": "1.0.0", "formatVersion": [1, 0], "savedAt": "2027-03-01T14:32:05Z" },
  "contentDigest": "sha256:<64 hex>",
  "parts": [
    { "name": "score/score.json", "kind": "score", "encoding": "json", "required": true, "size": 18234, "sha256": "<64 hex>" }
  ]
}
```
- `role` is `score`, `template`, `checkpoint` (written only by SPEC-020 into application data) or `fragment` (clipboard fragments, SPEC-010-R-31). Whether a file is a backup is **not** stored (a backup is a byte copy of a saved file); readers MUST open a `checkpoint` file like a `score` file. *(0.2: this bullet ended mid-sentence in 0.1 and was completed.)*
- Every part except `mimetype` and the manifest MUST be listed, with `kind` (`score`, `flow`, `staff`, `layout`, `asset`, `blob`, `extension`, `thumbnail`), `encoding` (`json`, `binary`, `png`, `jpeg`…), `required`, uncompressed `size` and `sha256`.
- Each feature entry is `{ "name": "...", "since": [major, minor] }`.
- The manifest MUST NOT contain the OS, user name, machine name or any path (ARCH-R-54; privacy).

**SPEC-010-R-13** Entries present in the package but not listed in the manifest are **foreign**. Readers MUST ignore them, record them in the repair report only if the user asks for details, and MUST NOT write them back. (Newer Jubelle versions always list their parts, so foreign entries are never Jubelle data.)

#### 5.2.5 Content digest
**SPEC-010-R-14** `contentDigest` MUST be the SHA-256 of the UTF-8 text formed by, for every listed part whose kind is not `thumbnail`, sorted by part name in byte order, the line `<name>\t<sha256 hex>\n`. It MUST be identical for two files whose content parts have identical uncompressed bytes, whatever the compression, writer stamp or thumbnail. It is the document's **fingerprint** for: deciding whether a file is "the same saved file" in recovery (SPEC-020-R-119; *0.3: 0.2 said "the journal's base-file check", but SPEC-020 identifies its own base files and byte copies by the whole-file SHA-256, `fileSha256` in R-72; SPEC-020 C-22*), backup de-duplication (§5.7), external-change detection (§5.5.6) and duplicate detection on Add to Projects (§5.12.6).

#### 5.2.6 Thumbnail
**SPEC-010-R-15** A writer MAY include `META/thumbnail.png` (first page of the full score, at most 512 px on its long side). *(0.3, R3 finding 9)* The thumbnail MUST show the saved content: it MUST be rendered from a completed layout **of the snapshot's own revision**, or be the previous file's thumbnail reused unchanged when the content digest is unchanged; a layout of any other revision (earlier or later) MUST NOT be used, so the thumbnail never shows music that is not in the file. The writer MUST NOT delay the save to produce one: if neither is available, it omits the thumbnail. Its PNG bytes MUST be produced deterministically from the same rendered pixels (fixed encoder settings, no time or text chunks). Readers MUST NOT require it. It is excluded from the content digest. Images are encoded through R-120.

#### 5.2.7 Templates
**SPEC-010-R-16** A template file MUST use this container and encoding with `role: "template"`. Creating a score from a template MUST assign a new document UUID and reset metadata dates; the template file is never modified [FB X "supplied templates never overwritten"]. Template libraries and their folders are SPEC-099.

### 5.3 Encoding of model parts (canonical JSON, format 1)

**SPEC-010-R-17** Format 1 encodes every model part as JSON text (RFC 8259) under the canonical profile of this section. This choice is **provisional until the M03 benchmark gate** (§3.2): if, on the reference machine, RD-1 misses the save or open budget of §8 by more than 25% after optimisation, a tagged binary encoding MUST be specified and adopted before format 1.0 is frozen, and this section revised. The decision and measurements MUST be recorded in `DECISIONS.md`.

#### 5.3.1 Canonical form
**SPEC-010-R-18** A writer MUST produce, and the round-trip tests check, this canonical form:
1. UTF-8 without byte-order mark; no insignificant whitespace; a single trailing `\n`.
2. Object members sorted by member name in Unicode code-point order; no duplicate names. (Readers MUST reject duplicate member names as damage.)
3. Strings: only `"` `\` and U+0000–U+001F escaped, the latter as `\u00XX` except `\b \f \n \r \t`; every other character written literally. Lone surrogates and invalid UTF-8 MUST NOT occur (a writer finding one in the model has found a bug: the save is handled as a failed pre-save validation, SPEC-010-R-48; only in that unverified copy is each lone surrogate written as U+FFFD).
4. Integers within ±(2⁵³ − 1) written as JSON numbers without fraction or exponent; integers outside that range written as decimal **strings** (RFC 8259 §6 interoperability). Readers MUST accept both forms for any integer member.
5. Non-integer numbers (only where SPEC-001 permits non-musical real values, e.g. offsets in staff spaces, dB) written in the shortest form that reads back to the same IEEE-754 double (the "shortest round-trip" form also used by RFC 8785); `-0` written as `0`; NaN and infinities MUST NOT occur.
6. Members whose value equals the schema default MUST be omitted (sparse), **except** in the style dictionary (§5.3.5).
7. Ordered lists in model order; unordered sets (SPEC-001 sets such as ID sets) sorted ascending.

*Reasoning:* sorting members and fixing number forms makes the bytes a function of the model alone (F7) without a hand-maintained member order; sparse defaults keep RD-1 small.

#### 5.3.2 Mapping SPEC-001 objects
**SPEC-010-R-19** Each SPEC-001 object MUST be written as a JSON object containing `id` (its SPEC-001 ID, SPEC-001-R-155), `kind` (a stable schema name of its object kind, e.g. `note`, `slur`, `timelineMarker`), its stored properties, its owned children (as arrays in SPEC-001 order or as keyed objects), and `ext` (its extension store, SPEC-001-R-167) when non-empty. Schema names are fixed by the format schema (SPEC-010-R-23) and never reused for a different meaning.

**SPEC-010-R-20** **IDs MUST be written verbatim** (no renumbering on save), and the allocator counter (SPEC-001-R-156) MUST be written in `score.json`, so that loading reproduces exactly the same values (SPEC-001-R-216, added in SPEC-001 v0.2, which settles the first point of SPEC-001 Q-11; this requirement conforms to it and uses no compact delta form). *Reasoning:* journal records, recovery checkpoints and backups refer to IDs; keeping them makes replay against the saved base exact, makes diffs between versions meaningful and keeps determinism (SPEC-001-R-157). IDs reach 2⁵³ only after ~9×10¹⁵ allocations, so in practice they are JSON numbers; rule 4 covers the rest.

**SPEC-010-R-21** **References** (SPEC-001-R-159) MUST be written as members whose names end in `Id` (one reference, an integer or null) or `Ids` (an array of integers). No other member name may end in `Id`/`Ids`. *Reasoning:* this makes references recognisable **without knowing the object kind**, which an older reader needs to preserve unknown objects safely (§5.4.4).

**SPEC-010-R-122** *(added in 0.4, A-XREF-1; SPEC-141 §20.4, SPEC-141-R-82)* **Linked-passage objects.** The linked-passage groups of a flow (SPEC-001-R-131, SPEC-141 §6) MUST be written in the flow's part (`score/flows/<flowId>/flow.json`) as R-19 objects with the schema kind names **`linkGroup`**, **`linkPassage`** and **`linkFollower`**. Their reference members follow R-21: `staffId` (passage), `leaderEventId` and `followerEventIds` (correspondence entries), `elementId` (own marks) and `noteIds` (guessed notes). A group's optional "restored from" value (SPEC-141-R-03) names a group that may no longer exist, so it is **not** a reference and MUST NOT end in `Id`; its member name is `restoredFrom`. The remaining member names are fixed by the format schema (R-23). *Reasoning:* the names were proposed by SPEC-141 and fit R-19 and R-21; keeping the non-reference value out of the `Id` suffix keeps R-21's rule that every `…Id` member is a live reference an older reader can check.

**SPEC-010-R-22** Value types MUST be encoded as:
| SPEC-001 type | JSON form | Example |
|---|---|---|
| Rational (SPEC-001-R-001) | `[n, d]`, normalised, `d > 0` | `[3, 8]` |
| Position (SPEC-001 §5.6.4) | `{"barId": b, "at": [n, d]}` plus `"grace": g` when non-zero | `{"at":[1,4],"barId":812}` |
| Spelled pitch (R-003) | `{"step": "E", "alter": [-1,1], "oct": 5}` (+ `"cents"` when set) | |
| Spelled interval (R-004) | `{"steps": 8, "semis": [14,1]}` | |
| Colour (R-005) | `"#RRGGBBAA"` | `"#E600A9FF"` |
| Date-time | RFC 3339 UTC string | `"2027-03-01T14:32:05Z"` |
| Enumerations | stable lower-camel strings | `"laissezVibrer"` |
| UUID | lower-case canonical string | |
| Rich text (SPEC-001 §5.8.4) | an array of runs `{"t": "text", …style}` with field tokens as `{"field": "title"}` | |

**SPEC-010-R-23** The complete member-level schema for each format version MUST be maintained as a machine-readable JSON Schema document (draft 2020-12) in the implementation repository, generated from or checked against the model's declarations, and versioned with the format. This specification fixes the rules; the schema fixes the names. A schema change without a format-version change MUST fail the build. `[confirm]` that the schema is reviewed as an annex to this spec before format 1.0.

**SPEC-010-R-24** *(added in 0.2; ARCH §11.2 "a debug converter to readable text is required either way")* The implementation MUST provide a developer and support tool that converts a score file (and a fragment or checkpoint) to a readable, indented text dump of its manifest and parts and checks it against the schema, and the reverse conversion from the canonical dump to a valid package for building test cases. The tool is not shown to the owner as a feature. If the M03 gate (R-17) adopts a binary encoding, this tool becomes the only readable view of a file and MUST be kept in step with every format version.

#### 5.3.3 Metadata save stamps
**SPEC-010-R-25** SPEC-001-R-007's **last-modified date** and **application version that last saved it** MUST be treated as *save stamps*: on save the writer fills them from the writer stamp in the serialised output without creating a transaction, and on open the reader sets them from the manifest. Likewise the **composition name** of SPEC-001-R-008 is refreshed at save from the project metadata when the score is a project's main score (§5.12.2). *(0.6, A-XREF-3; SPEC-001-R-007, R-219; review R25 m3; SPEC-031 X-031-02.)* The **last-resolved font records** (SPEC-001-R-219, content by SPEC-031-R-116) are save stamps too: refreshed at each save for the font references the document then uses, except that the record of a reference missing at save time is kept unchanged. *Reasoning:* a save must not create an undo step or dirty the document. *(0.2 note: SPEC-001 v0.2 leaves this open as review R1 minor finding m13, which proposes the same two options: file-level metadata, or set outside the undo history. Recorded as C-16.)*

*(0.3, R3 finding 2; agrees with SPEC-020-R-115, added in SPEC-020 v0.2.)* The save stamps (§4) are applied as follows, so that "what was saved" stays exactly checkable:
1. At step 3 of R-41 the writer determines the stamp values *w* (save time and application version from the writer stamp; composition name, tags and category hint from `project.json` for a project's main score, R-26; a new document UUID where R-27 requires one; *(0.6)* the last-resolved font records, SPEC-001-R-219) and serialises **`stamp(S, w)`**, never *S* with stamps patched into the bytes.
2. Verification (R-42), INV-09 and the round-trip tests compare the loaded file with `stamp(S, w)`, by canonical equality (SPEC-001-R-208).
3. After a successful Save or Save As (step 12), the open document MUST adopt *w* as save stamps **outside the history**: no step, no change of SPEC-020's current or saved node, no dirtying, never reverted by undo, redo or a jump (SPEC-020-R-115). *w* MUST be passed to SPEC-020 in `onSaved` (and the new UUID and paths in `onPathChanged` for Save As, R-72), so that its `Saved` and `PathChange` records carry them and replay sets them (SPEC-020-R-115, SPEC-020-R-66).
4. A Save a Copy writes `stamp(S, w)` to the copy but the open document adopts nothing (INV-12).
5. On open, the reader takes the last-modified date and application version from the file as stored (they equal the manifest's writer stamp for files written by Jubelle; if they differ, the manifest wins and the difference is logged).
No other value MAY be changed by a save. ~~`[confirm]` C-16: SPEC-001 v0.2 still lists these fields as ordinary document data (SPEC-001-R-007, R-008); if review finding m13 is settled by moving them to file-level metadata, items 2 and 3 become trivial and this procedure still holds.~~ *(0.6, A-XREF-3)* C-16 closed: SPEC-001 v0.5 (R-007) keeps the save stamps as document data set outside the undo history, as this procedure assumes.

**SPEC-010-R-26** *(added in 0.2)* SPEC-001-R-008 also stores the project's **user tags** in the score, and `project.json` stores them for the library (R-85). For a project's main score, `project.json` MUST be authoritative: the score's tags are refreshed from it at each save, as a save stamp (R-25). When a score enters the library (Add to Projects, adoption by R-86, New Score from a template that carries tags), `project.json`'s tags MUST be initialised from the score's. A score outside the library keeps its own tags unchanged. The same applies to the optional project-category hint of SPEC-001-R-008: written at save from the project's home category, used only to suggest a category when the file is added to Projects. `[confirm]` with C-16.

#### 5.3.4 Document UUID on copies
**SPEC-010-R-27** Save As, Duplicate Project (§5.12.5), Save as Template and New from Template MUST give the resulting file a **new document UUID** (SPEC-001-R-006), as a save stamp. Ordinary Save and backups keep it. *Reasoning:* the UUID identifies the document for recovery matching (SPEC-020-R-64) and cross-document paste; two different files with one UUID would confuse both. *(0.2: confirmed by SPEC-001 v0.2, SPEC-001-R-217, which requires a new identifier for a document created from a template, saved under a new name, duplicated, or created by import. In this spec that covers Save As and Save a Copy (R-47), Duplicate Project (R-93), New from Template and Save as Template (R-16), every import (R-114) and Add to Projects (R-96). "Kept for the file's life" in SPEC-001-R-006 is read as "for this file and its backups".)*

#### 5.3.5 Style written in full
**SPEC-010-R-28** The style dictionary (SPEC-001-R-143) MUST be written **in full**: every setting the writing version knows, with its value, including values equal to the built-in defaults. *Answers SPEC-001 Q-11 (style). Reasoning:* F5: improving a default in a later version must not change the look of existing scores. Cost: a few hundred values per score and layout, negligible.

**SPEC-010-R-29** Engraving rules, swing feels, articulation-playback overrides and other sparse parameter maps of SPEC-001 MUST be written sparse (only what the user set), each with the schema version of its parameter set (SPEC-001 Q-17), because their absent entries mean "inherit" by definition, not "default".

#### 5.3.6 Subtrees and clipboard fragments (added in 0.2)
*Gap filled:* SPEC-020 (interface I-2, SPEC-020-R-49) encodes object subtrees inside journal records with "the native encoding of SPEC-010", and SPEC-021 (SPEC-021-R-016) assumes a serialised clipboard **fragment** from this spec. Draft 0.1 defined neither.

**SPEC-010-R-30** The format MUST provide a **subtree encoding**: `encodeSubtree(snapshot, objectId) → JSON bytes` and `decodeSubtree(bytes, formatVersion) → object tree`, writing one SPEC-001 object with all the objects it owns, by exactly the rules of §5.3.1 to §5.3.5 (canonical form, IDs verbatim, references by the `Id`/`Ids` rule, extension stores, blobs and assets by digest). The encoding is the JSON value only, with no container; the caller records the format version once (SPEC-020 records it in each journal segment header, SPEC-020-R-41). The encoder MUST be deterministic and MUST NOT need anything but the snapshot. Unknown data in a subtree MUST be preserved as in R-38. Asset and blob **bytes** referenced from a subtree are not inside it; the caller carries them (R-72, last row).

**SPEC-010-R-31** A clipboard **fragment** (SPEC-001-R-164, SPEC-001-R-165, SPEC-001-R-217) MUST be serialised as a package of this container with `role: "fragment"`, holding: `fragment/fragment.json` (the fragment's objects as subtrees, R-30, with their original IDs, and the range or selection shape of SPEC-001-R-166); `fragment/provenance.json` (source document UUID, source format version, and, for every `keep` reference, the **value** of the referenced library object as SPEC-001-R-217 requires, so that the destination can check it); and the assets and blobs the fragment references. The manifest rules (R-12 to R-14) apply. Remapping to fresh IDs on paste is the editing layer's job (SPEC-001-R-164; SPEC-021), not the decoder's. On the system clipboard Jubelle MUST offer the fragment under a private clipboard format `[confirm]` its name with the media-type decision (C-02), and SHOULD also offer MusicXML (SPEC-012) and plain text for other programs. *(0.4, A-XREF-1; SPEC-021-R-107, SPEC-021 review R5 M8 and C-21-02; SPEC-141 §20.4.)* `fragment/provenance.json` MUST reserve the member **`editing`** for the editing layer. Its content is defined by SPEC-021-R-107 (the fragment shape and the editing provenance) and, under its sub-member **`link`**, by SPEC-141-R-55 (the payload of a cut link group); it is covered by this spec's schema, versioning and unknown-data rules (R-23, §5.4) like every other member, so a fragment whose `editing` member uses an unknown incompatible feature is refused by R-37. *Reasoning:* reusing the container gives the fragment the same integrity checks, unknown-data rules and versioning as a score, so a paste between two Jubelle versions follows R-37 (an older Jubelle refuses a fragment with an unknown incompatible feature instead of pasting it wrongly).

### 5.4 Schema and versioning policy

#### 5.4.1 Versions
**SPEC-010-R-32** The format version is `major.minor` (ARCH-R-50). A **minor** increment adds optional members, object kinds, parts or compatible features that an older reader of the same major can skip and preserve. A **major** increment is any change an older reader cannot handle safely (changed meaning of an existing member, removed member, new required encoding). Format 1.0 is the first released version; pre-release files (0.x) carry no compatibility promise and MUST be refused by released versions with a plain message.

**SPEC-010-R-33** Every released format version MUST remain readable by every later Jubelle Next version, forever (ARCH-R-52). The format-history corpus (BENCH-T C5) MUST hold at least three files per released format version, made by the release that introduced it, including RD-2-sized and feature-rich ones.

#### 5.4.2 Reading older files (backward compatibility)
**SPEC-010-R-34** A reader MUST upgrade an older file **in memory** through a chain of pure, tested migration steps (`1.0 → 1.1 → … → current`), each a function on the JSON trees of the parts, before building the model. Opening MUST NOT modify the file on disk.

**SPEC-010-R-35** The first save of a file whose format version is older than the writer's MUST first keep the original as a **pinned backup** named "… (before update to Jubelle <version>)" (§5.7.4), and SHOULD tell the user once, in plain words, that the score will afterwards need this version of Jubelle or later. `[owner]` O-07 (whether to offer "save in the older format").

#### 5.4.3 Feature flags
**SPEC-010-R-36** A writer MUST list in `features` every named feature the file uses that was introduced after format 1.0, in one class:
- **compatible:** an older reader may open, edit and save, preserving the data (§5.4.4);
- **readOnly:** an older reader may open to view, play, print and export, but MUST NOT save the native file (it offers "Save a copy as MusicXML/PDF" only), because its edits could make the data inconsistent;
- **incompatible:** an older reader MUST refuse to open.
A newer **major** version implies all its new features are incompatible. *Reasoning:* finer than major/minor alone; the classification follows the public ext2/3/4 feature-flag model.

**SPEC-010-R-37** On open, a reader MUST compare the file against what it knows:
| Situation | Behaviour and message (meaning) |
|---|---|
| newer major, or any unknown incompatible feature | refuse: "*Song* was saved by a newer version of Jubelle (version X). Please update Jubelle to open it." The file is untouched. |
| unknown readOnly feature | open read-only with a banner: "This score uses features from a newer Jubelle. You can view, play and export it here, but saving needs version X or later." |
| newer minor or unknown compatible feature | open normally with a quiet notice: "Some parts of this score come from a newer Jubelle. They are kept when you save, but can't be shown or edited here." |
| older version | upgrade in memory (R-34); no message until first save (R-35) |

#### 5.4.4 Preservation of unknown data (forward compatibility)
**SPEC-010-R-38** A reader MUST preserve, through editing and saving, every piece of well-formed data it does not understand:
1. **Unknown members of a known object** go into that object's extension store (SPEC-001-R-167) under the key `json:<memberName>` with the raw JSON value, and are written back as the original member on save. They are deleted only if the object is deleted.
2. **Unknown objects inside a known child list or keyed slot** (an unknown `kind`) are kept as **opaque records** in the parent's extension store, with their `id`, their raw JSON and their position (the ID of the preceding known sibling, or "first"). Their IDs and the IDs of their descendants MUST be reserved in the allocator and in the uniqueness check (SPEC-001-INV-001), so new objects never collide with them. They are deleted with their parent.
3. **Unknown parts** listed in the manifest with kind `extension` (or any unknown kind) are kept byte-for-byte and written back under the same name, with the same digest.
4. **References held by preserved data** are recognised by the `Id`/`Ids` naming rule (SPEC-010-R-21). If an edit deletes an object referred to by preserved data, the reader MUST NOT try to repair the preserved data (it does not know the deletion policy) but MUST record the feature or member as **unverified** (next requirement).

**SPEC-010-R-39** When a writer saves a file containing preserved unknown data (any of items 1–3 of R-38), it MUST copy all unknown feature names to `features.unverified` (and add the generic entry `unknownData` if some unknown data has no feature name). A reader that **does** understand an unverified feature MUST, on open, re-validate that feature's data with the full validator (SPEC-001-R-181), repair dangling references with the feature's own deletion policies (SPEC-001-R-161), list any repair in the repair report, and remove the feature from `unverified` at its next save. *Reasoning:* the older version keeps the data but cannot keep it consistent with edits; it leaves an explicit note so the newer version cleans up, instead of trusting stale data.

**SPEC-010-R-119** *(added in 0.3, R3 finding 8)* **Assets and blobs needed by preserved data.** Preserved unknown data (R-38 items 1–3) may refer to an embedded image or a blob by digest in a way this version cannot see (inside an unknown member, an opaque record or an unknown part). Therefore, while the open document holds any preserved unknown data, the writer MUST keep, in addition to the assets and blobs the known model references, **every asset and blob that was present in the file as opened**, byte for byte under its original name, and MUST list `unknownData` in `features.unverified` (R-39). A reader that understands every feature of the file applies the normal rule (R-104) and drops what nothing references, at its next save. *Reasoning: without this rule an older Jubelle would silently drop an image that only a newer feature uses, which is exactly the loss F6 forbids; keeping a few unreferenced bytes until a newer version cleans up is the safe side.*

#### 5.4.5 Settings added later
**SPEC-010-R-40** Every style setting and every member with a non-trivial default added in format `1.n` MUST define a **value for files older than 1.n**, chosen to reproduce the older behaviour exactly (normally "off" for a new layout feature). The migration (R-34) inserts it. *Reasoning:* F5: an old score looks the same in a new version unless the user changes it.

### 5.5 Saving

#### 5.5.1 The save pipeline
**SPEC-010-R-41** A save of document *D* at revision *r* to path *P* MUST perform these steps, in order:
1. **Snapshot** *S = snapshot(r)* on the UI thread (≤ 1 µs, SPEC-001-R-194), tell SPEC-020 that a save snapshot was taken at the current history node (`onSaveSnapshot`, R-72; this ends open editing sessions, SPEC-020-R-27), and enqueue the job. Editing continues. (Plug-in states: R-52.)
2. **Validate** *S* with the full validator (SPEC-001-R-181). If it fails, nothing is written to *P* (see R-48).
3. **Serialise** all parts from *S* (in parallel), computing each part digest and the content digest.
4. **Check for external change** of *P* (§5.5.6).
5. **Back up** the current file at *P* if required (§5.7.2).
6. **Write a temporary file** *T* in **the same folder** as *P*, created exclusively (fails if it exists), named `.~<random 8 hex>.<ext>.tmp`, and marked hidden on Windows. Write the whole package.
7. **Flush** *T* to stable storage: `FlushFileBuffers` on Windows; `fcntl(F_FULLFSYNC)` on macOS, falling back to `fsync` where the volume does not support it.
8. **Verify** *T* (R-42). *(0.3, R3 finding 1)* By the end of this step, any backup made at step 5 MUST be durable (R-64), so that the previous version is safe even if the power fails during or just after the replace.
8a. *(added in 0.2)* **Announce the replace** to SPEC-020 (`beforeReplace`, R-72), which appends and flushes its `SaveIntent` record (SPEC-020-R-60 step 3). The replace MUST wait for that flush, for at most 2 s `[confirm]`; if the journal cannot write, the save continues (the journal's own notice, SPEC-020-R-53, covers it). Not called for checkpoints, exports or project metadata.
9. **Replace** *P* by *T* atomically (R-43), or by the two-step procedure on volumes without atomic replace (§5.5.4).
10. **Make the replace durable** (R-117): flush the folder and, where R-117 requires it, the replaced file. *(0.3: 0.1 and 0.2 said "Windows: write-through replace, R-43", but `ReplaceFileW` has no write-through option; R3 finding 1.)*
11. **Confirm**: re-open *P*, read the manifest, and check its content digest equals the expected one.
12. **Report success**, only after step 10 completed: for Save As, tell SPEC-020 `onPathChanged` first (R-47); tell SPEC-020 `onSaved` with the save stamps (§5.8, R-25 item 3), which makes the snapshot's node the saved node (SPEC-020-R-27); adopt the save stamps; update the library index and Recent list (FIL-027); then rotate backups (§5.7.3). *(0.4, A-XREF-1; SPEC-002 review R6 M2.)* `onPathChanged`, `onSaved` and `onSaveFailed` are **posted to the editing context** (SPEC-002's E, SPEC-002-R-177) and run there in the order the save job produced them; the save stamps are adopted on that context, as a commit that creates no history step (SPEC-020-R-115). *(0.3: 0.2 said "mark revision r clean"; clean and dirty are SPEC-020-R-26's test, §4, R3 finding 3.)*
If any step from 3 to 11 fails, *T* MUST be deleted if it exists, *P* MUST still hold its previous complete content, nothing of the save is adopted, and SPEC-020 is told (`onSaveFailed`, R-72) so that its saved node is unchanged (SPEC-020-R-60 step 6), which leaves the document dirty.

**SPEC-010-R-42** Verification of *T* (step 8) MUST at least: read *T* back through the normal reader's container layer, check the ZIP structure (R-07, R-08), and recompute and compare every part digest and the content digest. It SHOULD also fully decode *T* into a model and compare it with `stamp(S, w)` (R-25) by canonical document equality (SPEC-001-R-208, added in SPEC-001 v0.2), **including** the allocator counter (SPEC-001-R-216); this full check MUST run on the first save of each session for each document and on every save after a format upgrade, and SHOULD run on every save while the measured total save time stays within §8. Test builds MUST always run the full check. *(0.3, R3 finding 1, and ARCHITECTURE review R2 minor finding m-23.)* Reading *T* back normally returns the operating system's cached copy, not what is on the storage medium: this step checks the serialisation and the write path, not the medium. Durability comes only from the flushes of step 7 and R-117, and the specification MUST NOT be read as claiming more.

**SPEC-010-R-43** On Windows the replace MUST use `ReplaceFileW` when *P* exists (it keeps the file's identity, attributes and security settings, which helps sync clients and Explorer), falling back to `MoveFileExW` with `MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH`. Each documented failure code of these calls MUST be mapped so that afterwards either *P* holds the old content or *P* holds the new content; this mapping MUST be covered by fault-injection tests `[confirm]` in the implementation's platform layer. *(0.3, R3 finding 1.)* `ReplaceFileW` MUST be given a **backup file name** in the same folder (`.~<random 8 hex>.<ext>.old`), because, as the reviewer recalls Microsoft's published documentation (the page could not be fetched in the review session, `[confirm]` C-25), without one some failures can leave the old file deleted and the new one still under its temporary name; with one, every documented failure leaves the old content either at *P* or under that known name, from which Jubelle MUST immediately restore *P* (or complete the move of *T* to *P*) before reporting the outcome. The `.old` file is deleted after step 11 succeeds; a leftover one is handled by R-53's start-up rule. Neither call is relied on for durability: R-117 applies. On macOS the replace MUST be `rename(T, P)` followed by R-117, and SHOULD first copy to *T* the user-visible metadata of *P* (permissions, Finder tags and colour labels, creation date) so that a save does not lose them.

**SPEC-010-R-117** *(added in 0.3, R3 finding 1)* **Durable replace.** A save, a backup (R-64), a project-metadata write (R-85), an intent-log write (R-89) and every rename of §5.11 and §5.12 MUST be made **durable** (§4) before Jubelle reports success or relies on the result. In particular, a save MUST NOT be reported to SPEC-020 as successful (`onSaved`, R-41 step 12) before its replace is durable: after `onSaved` the user may close the document, SPEC-020 then deletes its journal (SPEC-020-R-62), and a replace that was still only in a cache could be undone by a power cut, losing a save the user saw succeed. Required means:
- **macOS:** after the rename, `fcntl(F_FULLFSYNC)` on the folder's descriptor, falling back to `fsync` where the volume refuses it (plain `fsync` does not ask the drive to empty its cache; Apple *fsync(2)*).
- **Windows:** neither `ReplaceFileW` nor a same-folder `MoveFileExW` is relied on for durability (the reviewer recalls that Microsoft documents `MOVEFILE_WRITE_THROUGH`'s flush guarantee for moves done as copy and delete, and states none for `ReplaceFileW`; `[confirm]` C-25). After the replace, Jubelle MUST open the replaced file *P* and call `FlushFileBuffers` on it, and MUST flush the folder by the platform layer's tested method (candidate: a handle to the folder opened with backup semantics, then `FlushFileBuffers`), `[confirm]` C-25.
- **Both:** if a flush call fails with an error other than "not supported", the operation counts as failed (R-45). If the volume does not support it, the operation continues with the strongest flush available, and this is logged once per volume.
Which calls actually achieve durability on NTFS, exFAT, APFS and HFS+ MUST be established by the power-cut test T-47 on real or virtualised hardware with write caching enabled, not only by the simulated layer of T-13. *Reasoning: Pillai et al. (2014) show that both the file and its directory entry must be flushed; read-back verification (R-42) cannot show it, because it reads the cache (R2 m-23).*

#### 5.5.2 Retries, locks and failures
**SPEC-010-R-44** Transient failures caused by other programs holding the file (sync clients, antivirus, search indexers: Windows sharing violations and access-denied on an existing file) MUST be retried with growing delays (about 50 ms doubling to 1.6 s) for up to **5 s** in total, without blocking the UI. After that the user gets: "Jubelle couldn't save *Song* because another program is using the file (often a sync or antivirus program). Your changes are safe. [Try again] [Save a copy elsewhere…]". (ARCH-R-48)

**SPEC-010-R-45** Other failures MUST give these outcomes (the document stays dirty; the journal still protects the changes; the old file is untouched):
| Failure | Message (meaning) | Actions |
|---|---|---|
| disk full | "There isn't enough free space on the drive to save *Song*." | Try again · Save a copy elsewhere… |
| folder read-only / no permission | "Jubelle isn't allowed to save in this folder." | Save a copy elsewhere… |
| folder or drive gone (unplugged, network lost) | "The folder of *Song* can't be reached right now." | Try again · Save a copy elsewhere… |
| verification failed (R-42) | "The saved copy didn't check out, so your previous version was kept. Please try again; if it happens again, save a copy elsewhere and report it." | Try again · Save a copy elsewhere… · Report a Bug |
| path too long, name invalid | §5.15 messages | Rename… · Save a copy elsewhere… |

**SPEC-010-R-46** "Save a copy elsewhere…" MUST be a **Save a Copy** (R-47) whose dialog defaults to the user's Documents folder; it MUST NOT change which file the open document is bound to. The dialog MAY offer "Continue working on the copy", which makes it a Save As. *(0.2: wording clarified; 0.1 called it "a Save As" that does not rebind, which is a contradiction.)*

**SPEC-010-R-47** *(added in 0.2; SPEC-020 interface I-4, SPEC-020-R-29)* **Save As** and **Save a Copy** MUST behave as follows:
| | Save As | Save a Copy |
|---|---|---|
| file written | the snapshot, to the new path, by the full pipeline (R-41), with a **new document UUID** (R-27, SPEC-001-R-217) | the same |
| open document afterwards | bound to the new path, carries the new UUID; only after the save has succeeded (R-41 step 12), SPEC-020 is told `onPathChanged` (old path, new path, new UUID) and then `onSaved` (its saved node becomes the snapshot's node, SPEC-020-R-29); a failed Save As changes neither path nor UUID *(0.3: order made explicit, R3 finding 2)* | unchanged: same path, same UUID, same saved node and dirty state; SPEC-020 is not told |
| backups | none of the old file; if the new path holds an existing score file that the user agreed to replace, that file is backed up first (R-64; scores outside Projects: R-63) | the same |
| inside the Projects library | a target in a project folder that belongs to another project is refused ("This folder belongs to *Other Song*. Use Add to Projects or choose another folder."); "Save as new project…" creates a project (§5.11) | the same |
| old file | never changed or deleted | the same |
Exports are never Save a Copy and never change the saved state (SPEC-020-R-29).

**SPEC-010-R-48** If pre-save validation (step 2) fails, the writer MUST NOT replace *P*. It MUST instead write the snapshot, unvalidated, as a separate file in the project's Backups folder (or the recovery area for files outside Projects) named "*Song* (unverified copy <date>)", tell the user "Jubelle found a problem in this score and didn't overwrite your saved version. A copy of your current work was kept. Please report this.", and offer Report a Bug. *Reasoning:* an invariant failure is a programming error (ARCH-R-40); the last valid file must win, but the user's work must not be lost either.

#### 5.5.3 Saving while editing; queueing; closing
**SPEC-010-R-49** At most one save per document MUST be in progress. A save requested during a save MUST be queued as one follow-up save of the latest revision at the moment it starts (requests coalesce). Whether the document is clean afterwards is decided by SPEC-020 alone (SPEC-020-R-26, R-27), and this spec reads it only through SPEC-020's `isDirty`/`onDirtyChanged` (SPEC-020-R-132, I-11; SPEC-020 C-21): edits made during the save leave it dirty, and an undo back to the saved node makes it clean again. *(0.3: 0.2 decided "clean" by revision number, which disagreed with SPEC-020-R-26 and R-28; SPEC-020 C-16, R3 finding 3.)*

**SPEC-010-R-50** Closing a dirty document (SPEC-020-R-26) MUST offer Save / Don't Save / Cancel. Closing or quitting while a save is in progress MUST wait for it, showing progress if it takes more than 0.5 s. "Don't Save" hands the recovery data to SPEC-020's discard policy (O-04). *(0.4, A-XREF-1; SPEC-002 review R6 M3.)* **A failed save cancels the close:** if the save that the close waits for (or that the user chose with Save) fails, the document MUST stay open and dirty with its recovery data untouched, the save's failure message is shown, and quitting stops at that document; the wait is a dependency on the editing context, never a blocking wait (SPEC-002-R-178; the user-visible part is SPEC-002 `[owner]` Q-07).

**SPEC-010-R-121** *(added in 0.3, R3 finding 13)* **First save of a document that has no file.** A document with no bound path (created by import, R-114; a recovered "never saved" score, SPEC-020-R-77; a document opened from D2 or D3, R-60; a restored backup, R-69; a document from a template created outside the New Score flow) MUST, on Save, offer **Save as new project…** as the default: the project-creation flow of R-87 for this open document, with the composition name taken from the document (R-114: the file's title or file name; for D2/D3 and restored documents the name R-60 or R-69 suggests) and the category last used, and with SPEC-020 told `onPathChanged` from "untitled" to the final path. **Save As…** to any folder MUST remain available. The library rules of R-47 (a folder that belongs to another project is refused) apply. *Reasoning: SPEC-020-R-77 says such a document's Save "goes through the normal new-project flow (SPEC-010/SPEC-090)", and 0.2 defined none; the owner wants every score organised in Projects without browsing [REQ §4 "Project Location"].*

**SPEC-010-R-51** Save MUST NOT run a licence check and MUST work when the licence is missing or expired (ARCH-R-46).

**SPEC-010-R-52** *(added in 0.2; ARCH §5.3 "Saving with plug-ins", R2 m-13)* Plug-in states (SPEC-001-R-152) are saved from the snapshot. Before taking the snapshot (step 1), Jubelle MAY ask each running plug-in host for its current state, with a deadline of **500 ms** in total `[confirm]` with SPEC-07x; states received in time are committed through the normal edit layer before the snapshot (how such a commit appears in the undo history is SPEC-020-R-38 and SPEC-07x, `[confirm]`). A host that is hung, crashed or late MUST NOT block or fail the save: the snapshot then holds the last state the host reported (or the state loaded from the file), and the user is told once, plainly: "The settings of *plug-in* on *Trumpet 1* couldn't be read, so the last known settings were saved."

#### 5.5.4 Volumes without atomic replace
**SPEC-010-R-53** The platform layer MUST classify the target volume (local fixed, removable, network, cloud-provider placeholder volume) and whether replace-by-rename is atomic there. Where it is not known to be atomic (FAT32, exFAT, some network shares `[confirm]` list), step 9 MUST be: (a) rename *P* to `.~<random>.<ext>.old` in the same folder; (b) rename *T* to *P*; (c) flush the folder; (d) delete the `.old` file after step 11 succeeds. At start-up and before opening a file, Jubelle MUST look for `.~*.old` and `.~*.tmp` files beside the file or in project folders it opens: an `.old` whose name partner *P* is missing or fails verification MUST be restored to *P*; leftover `.tmp` files MUST be deleted only after verifying they are not the only copy of a newer version (if a `.tmp` verifies and *P* is missing, it is restored as *P*). *(0.3)* The same start-up rule applies to the `.old` files that R-43 creates on Windows volumes with atomic replace.

#### 5.5.5 Files on cloud-synced folders
**SPEC-010-R-54** The default main folder is the Desktop [REQ Proj §1], which is often synced (OneDrive "Desktop backup", iCloud "Desktop & Documents"). Jubelle MUST: resolve the Desktop through the OS's known-folder service (so redirected Desktops work); never keep a score file open between operations (open, read, close; write *T*, close, replace); tolerate on-demand placeholders (opening triggers a download; show progress after 0.5 s; allow Cancel; time-out message "*Song* is still downloading from your cloud storage"); and not rely on file locks for correctness. It SHOULD detect conflict copies created by sync clients (a second score file in a project folder with the same document UUID) and show them in the library as "conflicting copy" with Open and "Keep both as separate projects" `[confirm]`.

#### 5.5.6 External changes and the same file opened twice
**SPEC-010-R-55** Jubelle MUST remember, for each open document, the size, modification time and content digest of *P* as last opened or saved. Before step 5, if size or time differ, it MUST re-read the manifest digest; if the content digest differs, the file was changed outside this window. It MUST then ask: "*Song* was changed by another program or computer since you opened it. [Save as a copy…] [Replace it with my version] [Cancel]". Replacing still backs up the external version first (§5.7.2).

**SPEC-010-R-56** *(added in 0.2; SPEC-020 interface I-5, SPEC-020-R-31)* External changes MUST also be detected **while the document is open**, not only at save: whenever Jubelle regains focus, and at most every 60 s while it has focus `[confirm]`, it compares the size and modification time of each open document's file with the remembered ones (folder metadata only; a cloud placeholder is never downloaded for this check), and on a difference reads the manifest's content digest. If the content digest differs, Jubelle MUST tell SPEC-020 (`onExternalChange`, R-72; its saved node becomes "none", so the document is dirty) and show a non-blocking bar: "*Song* was changed by another program or computer. Your version is still open and nothing is lost. [Open the changed version as well] [Keep working]". The first opens the file on disk as a separate, read-only-titled document "*Song* (version on disk)"; neither choice overwrites anything. The next Save then follows R-55. A file that **disappears** while open gives: "*Song* has been moved or deleted outside Jubelle. Your work is still open. [Save As…] [Keep working]"; for a project's main score Jubelle first tries to find it by `projectId` (R-98) and, if found, rebinds silently to the new path and tells SPEC-020 `onPathChanged`. *(0.3, R3 finding 5; SPEC-020-R-131, SPEC-020 C-20.)* If the file is **not** found again, Jubelle MUST tell SPEC-020 `onExternalChange` (its saved node becomes "none", so the document is dirty and the close prompt protects the work), and the next Save behaves as R-121 offers for a document without a file, suggesting the original folder.

**SPEC-010-R-57** Opening a path already open in this Jubelle MUST bring that window forward instead of opening a second copy. Opening a different file whose document UUID equals an open document's UUID MUST open it as a separate document. Recovery data is not keyed by the document UUID: SPEC-020 identifies each journal by its own session ID and matches it to a file by path, or by document UUID plus a matching last-saved **content digest** (SPEC-020-R-41, SPEC-020-R-64, SPEC-020-R-119) *(0.2: 0.1 assumed keying by (UUID, path); see C-17. 0.3: "saved-file hash" corrected to the content digest, SPEC-020 C-22)*. If **another running copy** of Jubelle has the file open (detected through that copy's journal lock, SPEC-020-R-81), Jubelle MUST say so and offer to open a read-only copy `[confirm]` SPEC-090.

### 5.6 Opening and integrity

**SPEC-010-R-58** Opening MUST proceed: recognise (R-06) → structural checks (R-07, R-08) → read manifest → version and feature check (R-37) → verify every listed part's size and digest, and the content digest → decode parts (in parallel) → migrate (R-34) → build the model (SPEC-001-R-197) → full validator (SPEC-001-R-181) → look for recovery data for this document (§5.8, R-72). Verification MAY overlap decoding; the model MUST NOT be shown as editable before validation completes (it MAY be shown read-only, e.g. the first page, earlier; §8).

**SPEC-010-R-59** Outcomes (FIL-049; ARCH-R-49):
| Code | Situation | Behaviour |
|---|---|---|
| **D0** | everything verifies | open normally |
| **D1** | only non-required parts damaged (thumbnail) | open normally; drop them silently; log |
| **D2** | some required parts damaged or missing, or invalid by the validator, but `score.json` and the manifest are readable | offer, in this order: (1) "Open the newest backup that is intact (saved <date>)" if one exists (§5.7); (2) recovery data if present (§5.8); (3) "Open what can be read": damaged staff parts become empty bars (rests), damaged flow parts lose their spanners/markers but keep bars from the layouts' references where possible `[confirm]`, damaged layouts are rebuilt from defaults, missing assets become a visible placeholder, missing blobs reset the plug-in to its default state; validator failures are repaired by the documented repair passes (R-61). A **repair report** lists every item in plain language ("Bar 12–40 of Trumpet 2 couldn't be read and are empty"). |
| **D3** | manifest or `score.json` unreadable, or the package is not a valid ZIP | try salvage: scan local headers to find parts when the central directory is damaged; if `score.json` is found and verifies against nothing (no manifest), treat as D2 with "unverified" warning; otherwise offer backups and recovery data only. Message: "*Song* is damaged and can't be opened. Jubelle found these earlier versions: …" |
| **D4** | not a Jubelle file, or encrypted/unsupported | "This file isn't a Jubelle score." (If it is MusicXML or MIDI by content, offer Import, §5.16.) |

**SPEC-010-R-60** A document opened from D2 or D3 MUST open as **unsaved**, titled "*Song* (repaired)", with Save behaving as Save As by default (suggesting "*Song* (repaired)" in the same folder). The damaged original MUST NOT be overwritten or deleted by Jubelle; when the user does save over it explicitly, the damaged file is first kept as a **pinned backup** "… (damaged)". Never silent data loss.

**SPEC-010-R-61** The repair passes MUST be a fixed, documented, tested list, each producing report lines: drop references to missing objects using SPEC-001-R-161 policies; pad or truncate voices to the bar duration with spaces (SPEC-001-INV-014); remove duplicate IDs (keep the first in document order, re-ID the rest); re-create the hidden default tempo mark (INV-038); re-create the full-score and missing part layouts (INV-042); clamp out-of-range values to the nearest valid value. A pass MUST NOT invent musical content.

**SPEC-010-R-62** A missing music or text font MUST NOT be treated as damage: the file opens, the font is substituted for display only, a notice says which font is missing, and the style setting is kept unchanged in the saved file (SPEC-001-R-144; FB X).

### 5.7 Backups

#### 5.7.1 Location and naming
**SPEC-010-R-63** For a project's main score, backups MUST be written to the project's `Backups` folder [REQ Proj §3; FIL-017]. For a score outside the Projects library, backups MUST be written to the application-data backup area, in a folder per document UUID, never beside the user's file `[owner]` O-05. Backup file names MUST be `<folder name of the score> <YYYY-MM-DD> <HH-MM-SS>.<ext>` in **local** time (readable for the owner), with " (2)" etc. on collision; pinned backups append a reason in parentheses ("before update to Jubelle 1.3", "damaged", "before restore"). The order of backups MUST be taken from the writer stamp inside each file, not from names or file times.

#### 5.7.2 Creation
**SPEC-010-R-64** At each save (step 5), if *P* exists and its content digest is not already the digest of the newest backup of this score, Jubelle MUST copy *P* into the backup location crash-safely (write a temporary file in the Backups folder, flush, verify its content digest equals *P*'s, rename into place, and make that rename durable by R-117 before step 9 of R-41; 0.3, R3 finding 1). A failure to back up MUST NOT block the save, but MUST be reported once per session ("Jubelle couldn't make a backup of *Song*: …") and logged. *Reasoning:* the backup holds the previous version (ARCH-R-20); de-duplication by digest avoids identical backups when the user saves repeatedly without changes.

**SPEC-010-R-65** Backups are complete, ordinary score files. They MUST open on their own, and the library MUST NOT list them as projects.

#### 5.7.3 Rotation
**SPEC-010-R-66** After a successful save, Jubelle MUST delete unpinned backups of that score beyond the retention policy. Default policy (ARCH-R-20) `[owner]` O-02: keep the **10 most recent**, plus the **newest backup of each calendar day for the last 14 days**, plus pinned backups. Retention is a preference (count 1–100; days 0–365; "Keep all"). Rotation MUST never delete: the newest backup; pinned backups; any backup whose digest is not verified to exist elsewhere when it is the only copy of a version still referred to by recovery data. Rotation MUST delete only files it can identify as backups of this score (by name pattern **and** document UUID in the manifest); unknown files in Backups are never touched.

**SPEC-010-R-67** Jubelle SHOULD warn once when a project's Backups folder exceeds 1 GB `[owner]` (large embedded images or plug-in states), offering to reduce retention for that project.

#### 5.7.4 Pinned backups and restore
**SPEC-010-R-68** Pinned backups (format upgrade R-35, damaged original R-60, before restore R-69, and backups the user marks "Keep this version") MUST never be deleted by rotation. "Keep this version" with a user-given label is the hook for version history (FIL-025, owner decision pending).

**SPEC-010-R-69** "Restore this version" MUST open the backup as an unsaved document titled "*Song* (restored from <date>)". Saving it to the main file is an ordinary save, which first pins the current main file as "before restore". Restoring never deletes any backup and never changes the main file without that save.

### 5.8 Autosave and recovery: the file-side interface with SPEC-020

**SPEC-010-R-70** Autosave in Jubelle Next is the **journal and checkpoints of SPEC-020**, stored in local application data (Windows: the local, non-roaming application-data folder; macOS: the user's Application Support folder), **never in the project folder** (ARCH-R-16; F2). By default, autosave MUST NOT write the user's score file (O-03). This spec defines no second, timed autosave file (answers SPEC-020 I-4 and the `[confirm SPEC-010]` of SPEC-020-R-61).

**SPEC-010-R-71** *(added in 0.2; NOT-057, O-14)* Undo history MUST NOT be written into the score file, a backup or an export (agrees with SPEC-020-R-05). If the owner decides that history survives closing and reopening (O-14 = SPEC-020 Q-01 = DN-18 Q-01), it MUST be kept with the recovery data in application data, keyed by the document UUID **and** the saved file's digest, and used only when the file is reopened unchanged.

**SPEC-010-R-72** This spec provides to SPEC-020 the following operations, and calls the SPEC-020 notifications listed. *(0.3, R3 finding 5: checked against SPEC-020 **v0.2**, whose §12 marks I-1 to I-5 and I-10 as agreed; the rows below now carry what SPEC-020 v0.2 asks for: the content digest as the file fingerprint, SPEC-020-R-119; the save stamps in `onSaved` and `onPathChanged`, SPEC-020-R-115; asset bytes, SPEC-020-R-120.)* *(0.2: the "Direction" column of 0.1 said "020 → 010" for notifications that 010 calls; it now says who calls whom. Rows marked "0.2" were added to match what SPEC-020 v0.1 actually asks for.)*

*(0.4, A-XREF-1; SPEC-002 review R6 M2.)* Every "010 → 020" notification below (`onSaveSnapshot` excepted, which is called on the editing context at step 1) is **posted to the editing context** (SPEC-002's E) and runs there in the order it was produced (SPEC-002-R-177); the "020 → 010" operations run where SPEC-002-R-177 places them.

| Caller → provider | Operation | Contract | SPEC-020 |
|---|---|---|---|
| 020 → 010 | `serialize(snapshot, role) → (package bytes, contentDigest, fileSha256)` | the same writer as Save; `role: "checkpoint"` for base snapshots; deterministic (INV-08) | I-1, SPEC-020-R-44 |
| 020 → 010 | `writeAtomically(path, bytes)` | steps 6–11 of R-41 without backup, SaveIntent or library side effects; SPEC-020 MAY instead write its base files itself by the same method (SPEC-020-R-44) | SPEC-020-R-44 |
| 020 → 010 | `load(bytes or path) → (document, report)` | the open pipeline of R-58 (outcomes D0–D3); accepts `role` `score` and `checkpoint` | I-1, SPEC-020-R-67 |
| 020 → 010 | `encodeSubtree` / `decodeSubtree` | R-30 | I-2, SPEC-020-R-49 |
| 020 → 010 | `contentDigest(path)` | reads only the manifest; ≤ 5 ms for any file on local disk (P-13) | — |
| 020 → 010 | `fileSha256(path)` | SHA-256 of the whole file's bytes, used **only** to check that a byte copy is exact (SPEC-020-R-45) and for SPEC-020's own base files; "is this the same saved file" is always decided by the content digest (SPEC-020-R-119; C-15 resolved in 0.3) | SPEC-020-R-45, SPEC-020-R-119 |
| 020 → 010 | `documentId(path)` | from the manifest | SPEC-020-R-64 |
| 010 → 020 | `onSaveSnapshot(document) → node` (0.2) | step 1 of R-41: SPEC-020 ends editing sessions and returns the history node of the snapshot | SPEC-020-R-27; SPEC-020-R-60 step 1 |
| 010 → 020 | `beforeReplace(document, node, path, contentDigest, fileSha256)` (0.2) | step 8a of R-41: SPEC-020 appends and flushes `SaveIntent` | I-3, SPEC-020-R-60 step 3 |
| 010 → 020 | `onSaved(document, node, path, contentDigest, fileSha256, size, stamps)` | called **in** step 12 of R-41, only on success and only after the replace is durable (R-117); never on failure (then `onSaveFailed`) *(0.3; SPEC-020 review R4 m25)*; `stamps` = the save-stamp values *w* written (R-25); SPEC-020 writes `Saved` with them, makes the node the saved node, and checkpoints from the saved bytes | I-3, SPEC-020-R-27, SPEC-020-R-56, SPEC-020-R-115 |
| 010 → 020 | `onSaveFailed(document, node)` (0.2) | the saved node is unchanged | SPEC-020-R-60 step 6 |
| 010 → 020 | `onPathChanged(document, oldPath, newPath, newDocumentId or none)` (0.2; parameters 0.3) | Save As (R-47, after success, with the new UUID), project creation's final rename (R-87), project rename (R-90) or move (R-91), category rename and main-folder move (R-118), rebinding after an external move (R-56); SPEC-020 writes `PathChange` | SPEC-020-R-46 (`PathChange`), SPEC-020-R-29 |
| 010 → 020 | `onExternalChange(document)` (0.2) | R-55, R-56, and (0.3) a file that disappeared while open and was not found again; SPEC-020 sets the saved node to "none" | I-5, SPEC-020-R-31, SPEC-020-R-131 |
| 020 → 010 | `isDirty(document)`, `onDirtyChanged(document, dirty)` (0.3) | provided by SPEC-020; used by the close prompt (R-50), the library's unsaved indicator and every place this spec needs clean or dirty (§4) | SPEC-020-R-132, I-11 |
| 010 → 020 | `onClosed(document, choice)` | normal close after Save or Don't Save; SPEC-020 writes `Close` and applies its discard policy (O-04 = SPEC-020 Q-07) | SPEC-020-R-62 |
| 010 → 020 | `recoveryCandidates() → list(sessionId, documentId, lastPath, savedContentDigest, lastChangeTime, title)` | at start-up and on open; keyed by SPEC-020's **session ID** (0.2; 0.1 assumed (UUID, path), C-17); 0.3: `savedContentDigest` replaces 0.2's `savedFileSha256` (SPEC-020-R-119, SPEC-020 C-11) | SPEC-020-R-41, SPEC-020-R-63, SPEC-020-R-64 |
| 010 → 020 | `recover(sessionId, choice) → document` | SPEC-020 builds the restored document and shows its own Recover Unsaved Work window (SPEC-020 §7.4); 010 opens the result **unsaved** (ARCH-R-19) | SPEC-020-R-67, SPEC-020-R-71 |
| both | assets and blobs | a journal record that adds an image or plug-in state MUST carry its bytes (or a checkpoint must), because the saved file may not contain them yet (agreed: SPEC-020-R-120, v0.2) | SPEC-020-R-47, SPEC-020-R-120 |
| 010 | no second autosave | this spec defines **no** timed autosave file and no autosave into the score file (R-70; O-03 = SPEC-020 Q-06) | I-4, SPEC-020-R-61 |

**SPEC-010-R-73** Recovery entry points (FIL-016). Jubelle MUST offer recovery as listed below. *(0.2 note: the recovery window, its choices and its wording belong to SPEC-020 §7.4 (SPEC-020-R-71 to SPEC-020-R-74): one "Recover Unsaved Work" window with **Restore**, **Save as a Copy…**, **Discard…** and **Decide Later**. Items 1 and 2 below were written from ARCH-R-19 ("Open restored copy / Compare / Discard") and from an assumed two-choice prompt; where they differ, SPEC-020's choices apply until the owner decides, C-18. This spec only defines where the entry points are.)*
1. **at start-up**, before any document is opened: SPEC-020's **Recover Unsaved Work** window for all interrupted sessions, with SPEC-020's choices and wording (SPEC-020-R-63, R-71 to R-74);
2. **when opening a file** for which SPEC-020 reports an interrupted session (matched as SPEC-020-R-64 says: by path, or by document UUID plus a matching last-saved content digest): SPEC-020's single on-open dialog (SPEC-020-R-124), shown before the file is opened as saved;
3. when the recovery data's base file **changed or disappeared**: SPEC-020 decides what can be replayed; this spec opens the result unsaved and suggests Save As in the original folder *(0.2: agrees with SPEC-020-R-77, which suggests "‹name› (recovered ‹date› ‹time›)" in the same project folder and re-creates a missing project folder through this spec's project creation, §5.11)*;
4. from **File › Recover › Backups…** and the project card's "Versions and backups…": the list of backups (date, time, pinned label) with Open and Restore (§5.7.4);
5. from **File › Recover › Unsaved work…**: every recovery candidate, including undecided ones (SPEC-020-R-125) and discarded ones still kept (O-04);
6. from the damaged-file flow (R-59).
A restored document MUST NOT silently overwrite any file (ARCH-R-19). *(0.3, R3 finding 4: 0.2 kept, in items 1 and 2, the choices "[Open restored copy] [Compare] [Discard]" and "[Open with the changes] [Open the saved version]" and the matching rule "same UUID and base digest", which contradicted SPEC-020-R-64, R-71 and R-124 even though the note above deferred to SPEC-020. They are replaced by references; the wording now lives only in SPEC-020.)*

**SPEC-010-R-74** Recovery MUST work offline, with no licence, and in safe mode (ARCH §5.3).

### 5.9 The main folder and the library

#### 5.9.1 Main folder
**SPEC-010-R-75** At first start, Jubelle MUST create the main folder named "`<Product name> Projects`" ("Jubelle Projects" unless the product name changes, LR-09) on the user's Desktop as resolved by the OS known-folder service [REQ Proj §1; APP-091]. If a folder with that name exists and contains `.jubelle-library.json`, it is adopted; if it exists without it, Jubelle MUST ask whether to use it (and adopt any project folders found) or create "Jubelle Projects (2)". The user MUST NOT be asked for a location at first start.

**SPEC-010-R-76** The location MUST be changeable in Settings and remembered (application settings). Changing it MUST offer: (a) **use a different folder** (adopt or create a library there; the old folder is left as it is); (b) **move my projects there**: copy everything, verify every score's content digest and every file's size, then, after the user confirms, remove the old folder's contents. A move MUST be resumable after a crash (intent log, §5.12.1) and MUST refuse a destination inside the current main folder or vice versa.

**SPEC-010-R-77** If the main folder is missing at start (deleted, renamed, drive unplugged), Jubelle MUST say so and offer: Locate… · Create a new one here · Try again. It MUST NOT silently re-create an empty main folder at the old path (which would make the projects look lost).

#### 5.9.2 Categories
**SPEC-010-R-78** Categories are the first-level folders of the main folder [REQ Proj §2; APP-052]. On first creation of a library, Jubelle MUST create the categories **Big Band - Jazz Band, Concert Band, Orchestra, Small Ensembles, Other** (the owner's example list; default set `[confirm]` O-09).

**SPEC-010-R-79** Category operations, all inside Jubelle [REQ Proj §2 "without File Explorer or Finder"]:
- **Create:** derive the folder name (§5.15); refuse a name key equal to an existing category's; create the folder; record it.
- **Rename:** rename the folder (case-only renames via an intermediate name, §5.15.4); update the library metadata; projects inside keep everything (references are relative, §5.10.2).
- **Delete:** refused while the category holds any project [FB AF]: "Move or delete the projects in *Concert Band* first." An empty category folder is deleted; a folder that holds non-project files is left on disk and only removed from the list, with a note.
- **Reorder:** changes only the order stored in the library metadata.
- **Move a project between categories:** §5.12.3.

#### 5.9.3 Library metadata
**SPEC-010-R-80** The main folder MUST contain `.jubelle-library.json` (hidden on Windows), written atomically, with: `schema` version, library UUID, and the ordered list of categories `{ "id": uuid, "displayName": "...", "folder": "..." }`. Folders in the main folder that are not listed MUST be adopted as categories at the next scan (appended to the order), and listed categories whose folder is gone MUST be dropped from the list after the user is told once.

#### 5.9.4 Library index
**SPEC-010-R-81** The library index (ARCH §11.4: SQLite in application data) MUST be a cache: deleting it MUST lose nothing, and it MUST be rebuildable from `.jubelle-library.json` and the projects' `project.json` files. It holds per project: project UUID, relative path, display name, category IDs, tags, document UUID, main score file name, last-saved time, content digest, card thumbnail cache. It MUST NOT be stored inside the main folder (keeps the synced folder free of database side files, ARCH-R-48).

**SPEC-010-R-82** Scanning MUST read only folder listings and the small metadata files; it MUST NOT open score files (on cloud folders that would download them). A full rebuild MUST meet §8. Recent files (FIL-027; FB AF "correct after restart, rename or move") MUST be stored as project UUIDs (for projects) or paths (for other files), so that rename and move never break them.

### 5.10 Project folders and project metadata

#### 5.10.1 Structure
**SPEC-010-R-83** A project folder MUST have this structure [REQ Proj §3; APP-053; ARCH §11.4]:
```
<Main folder>/<Category>/<Project folder name>/
├── <Project folder name>.<ext>        main score file
├── .jubelle/                          project metadata (hidden)
│   ├── project.json
│   └── card.<jpg|png>                 card image, if chosen (§5.13)
├── Backups/
├── PDF Exports/
│   ├── Full Score/
│   ├── Individual Parts/
│   └── Combined Parts/
├── Audio Exports/
├── Video Exports/
├── Other Exports/
└── Pictures/                          created only when first used (§5.13.3) [confirm]
```
All subfolders except `Pictures` MUST be created when the project is created; the export folders stay empty until the user exports (R-04; APP-054). The folder names are the owner's English names; if the interface is later localised, existing folders are **not** renamed, and `project.json` maps each role to its folder name so Jubelle finds them whatever they are called `[confirm]` O-10.

*Refinement of ARCH §11.4:* `project.json` moves into a hidden `.jubelle/` folder with the card image, so the project folder shows only what the owner listed. Explorer and Finder copies include hidden files, so nothing is lost when a folder is copied by hand.

**SPEC-010-R-84** A missing subfolder MUST be re-created when it is next needed (an export or a backup), never earlier, and its absence is not an error.

#### 5.10.2 project.json
**SPEC-010-R-85** `.jubelle/project.json` MUST be written atomically (same procedure as R-41 steps 6–11, no backup) and contain:
| Member | Meaning |
|---|---|
| `schema` | version of this metadata format |
| `projectId` | UUID, created with the project; identifies it in the library whatever its folder is called |
| `displayName` | the composition name as typed (any Unicode) [REQ §4 "Composition Name"] |
| `mainScore` | the main score's file name, **relative to the project folder** |
| `documentId` | the main score's document UUID (for recovery and conflict-copy detection) |
| `categoryId` | the category whose folder holds the project (UUID from the library metadata) |
| `extraCategoryIds` | further categories the project is listed in, without copying files [FB AF "a score can be in several categories"] |
| `tags` | list of strings (case-insensitive and shared across categories; APP-092) |
| `folders` | role → folder name, for `backups`, `pdfFullScore`, `pdfParts`, `pdfCombined`, `audio`, `video`, `other`, `pictures` |
| `card` | `{ "file": "card.jpg", "crop": [x, y, size] in 0–1 of the stored image, or "auto" }` or absent |
| `created`, `lastSaved` | RFC 3339 |
| `importedFrom` | for Add to Projects: `{ "fingerprint": "sha256:…", "originalName": "…" }` (no full path; §5.12.6) |
Paths in this file MUST be relative and use `/`. No absolute path MAY be stored anywhere in a project or score [REQ Proj §3 "Moving or renaming a project should not break its internal file references"; ARCH-R-54].

**SPEC-010-R-86** If `project.json` is missing or unreadable but the folder holds exactly one score file, Jubelle MUST re-create the metadata from the score (display name from the score's composition name, new project UUID if none can be recovered from the index) and tell the user nothing beyond a log line. If several score files exist, the main score is the one whose name matches the folder, else the most recently saved; the others are listed under the project as "other scores".

### 5.11 Creating a project

**SPEC-010-R-87** New Score [REQ §4; APP-056; FB AF] MUST create a project as one crash-safe operation:
1. derive the folder name from the composition name (§5.15) and resolve duplicates (§5.12.4); show the user "Will be saved in: Jubelle Projects › *Category* › *Name*", and a note when a number will be added;
2. create a staging folder `.~new-<random>` in the category folder; create all subfolders and `.jubelle/project.json` in it;
3. save the new score into it with the full save pipeline (R-41; no backup);
4. rename the staging folder to the final name; if the name was taken in the meantime, choose the next free number and retry; make the rename durable (R-117) and tell SPEC-020 `onPathChanged` (staging path → final path) for the open score *(0.3)*;
5. update the library index.
If any step fails, the staging folder MUST be removed completely and the user told plainly; the new score stays open, unsaved, with Save As available [FB AF "If creation fails, the empty folder is removed"].

*(0.3, R3 finding 6.)* Project creation MUST be recorded in the intent log (R-89) before step 2, with the staging and final names. At start-up, a logged creation, or any `.~new-*` folder found in a category folder, MUST be resolved as follows: if the staging folder holds a score file that verifies (D0), the creation MUST be **completed** (steps 4 and 5, with duplicate-name resolution), because that file may be the only saved copy of the user's new score; otherwise the staging folder is removed. The user is told only if a project was completed ("Jubelle finished creating the project *Song* that was interrupted."). *Reasoning: in 0.2 a crash between steps 3 and 4 left a staging folder that no requirement cleaned up (T-12 expected it), and deleting it blindly could delete the only saved copy.* *Reasoning:* the final folder appears in one rename, complete, so neither the library nor a sync client ever sees a half-made project.

**SPEC-010-R-88** Creating a project MUST NOT generate any export (R-04).

### 5.12 File-system operations on projects

#### 5.12.1 Intent log
**SPEC-010-R-89** Every operation of this section, and project creation (R-87, added in 0.3), that takes more than one file-system step MUST be recorded before it starts in an **intent log** in application data (one small file per operation, written atomically): operation, project UUID, source and destination relative paths, the planned steps, and the step reached (updated after each step). At start-up and before the library is shown, Jubelle MUST finish or undo every logged operation: it inspects which names exist, completes the remaining steps if the destination is consistent, otherwise reverses the completed ones; it then deletes the log entry and tells the user only if something could not be completed. (ARCH §11.4)

#### 5.12.2 Rename
**SPEC-010-R-90** Renaming a composition [REQ Proj §3; APP-055; FB AF] MUST:
1. derive the new folder name; refuse if its name key equals another project's folder in the same category (offer the next free number);
2. if the score is open, wait for any save in progress and hold further saves until the rename completes;
3. log the intent; rename the main score file inside the folder to the new name; rename the project folder (both are renames within one parent, so each is atomic); update `project.json` (`displayName`, `mainScore`); update the index and any open window's path, and tell SPEC-020 `onPathChanged` (R-72) for an open score;
4. offer, separately, to change the printed title too, as an ordinary undoable edit (SPEC-021) [FB AF].
Backups and existing exports keep their names (they record history) `[confirm]` O-11. The score's composition name is refreshed at its next save (R-25).

#### 5.12.3 Move between categories
**SPEC-010-R-91** Moving a project [REQ Proj §3 "movable between categories without losing their score files or exports"] MUST rename the project folder into the other category folder (one atomic rename when both are on one volume), after resolving a name collision there (R-92). If the category folders are on different volumes (e.g. a category folder that is a link to another drive), it MUST copy, verify (content digests of all score files, sizes of all files), then delete the source, under the intent log. Adding or removing **extra** categories changes only `project.json`. As for rename, an open score waits for any save in progress, follows the move, and SPEC-020 is told `onPathChanged`.

#### 5.12.4 Duplicate names
**SPEC-010-R-92** A new or renamed or moved project MUST never overwrite or merge into an existing folder [REQ Proj §3 "Duplicate composition names should not overwrite existing projects"]. When the derived folder name's key matches an existing entry in the target category (any file or folder, not only projects), Jubelle MUST use "`<name> (n)`" with the smallest n ≥ 2 that is free, and tell the user beforehand. The display name keeps what the user typed; the score file gets the same suffix as the folder `[confirm]` O-08. Comparison MUST use name keys (§5.15.3), because the default file systems of both platforms treat names differing only in case (and, on APFS, normalisation) as the same.

#### 5.12.5 Duplicate and delete
**SPEC-010-R-93** "Duplicate project" SHOULD exist (the owner asked for copies that protect an original [OM 17:31]): it copies the folder to "`<name> (copy)`" (then numbers), gives the copy a new project UUID and its score a new document UUID (R-27), and does not copy Backups or exports unless the user ticks them.

**SPEC-010-R-94** Deleting a project MUST move the whole project folder to the operating system's Recycle Bin / Trash, never delete it permanently, after a confirmation naming the project and saying that its backups and exports go too. If the volume has no trash, Jubelle MUST say the deletion is permanent and require a second confirmation.

#### 5.12.6 Add to Projects (files from outside)
**SPEC-010-R-95** A score opened from outside the library MUST show a slim bar "This score isn't in your Projects. [Add to Projects…] [Not now]", asked once on first save, with "Don't ask again for this file" stored in application settings keyed by document UUID and path (never in the file) [FB G, FB Y; APP-059, APP-093].

**SPEC-010-R-96** Add to Projects MUST ask for category and name, create the project as in §5.11, and **copy** the file into it as the main score, loaded and written through the save pipeline (R-41) with a **new document UUID** (SPEC-001-R-217: the copy is a duplicate). *(0.2: 0.1 kept the UUID unless it clashed with a project in the library; changed to follow SPEC-001 v0.2. Duplicate detection is unaffected because it uses the original file's fingerprint, stored in `importedFrom`.)* The original file MUST never be moved, changed or deleted [FB G "the original is never moved or changed"]. A MusicXML or MIDI file is imported (SPEC-012, SPEC-013) into a new native score that becomes the main score; the original file is not copied into the project `[owner]` O-06.

**SPEC-010-R-97** Duplicate detection [FB Y "by original path and content fingerprint"]: before adding, Jubelle MUST compare the file's fingerprint (the content digest for native files; SHA-256 of the file bytes for other formats) and its original path (kept in the library index only, never in the project) with the library; on a match it says "This score is already in your Projects as *Song* (Big Band - Jazz Band). [Open it] [Add another copy]". Import… MUST accept several files at once, with one summary at the end.

#### 5.12.7 Changes made outside Jubelle
**SPEC-010-R-98** At every library scan Jubelle MUST reconcile what it finds: a project folder renamed or moved by hand is recognised by its `projectId` (no duplicate entry); a project folder copied by hand (two folders with one `projectId`) MUST give the copy a new `projectId` and, at its first save, a new document UUID, with a quiet note; a project whose folder vanished is shown as "missing" with Locate… and Remove from list; a folder with a score file but no metadata is adopted (R-86).

#### 5.12.8 Open documents during folder operations (added in 0.3)
**SPEC-010-R-118** *(R3 finding 7)* Every operation of this spec that changes the path of a score file that is **open** in this Jubelle MUST, for each such document: wait for a save in progress and hold further saves until the operation completes (as R-90 does); then rebind the document to its new path, update its window, and tell SPEC-020 `onPathChanged` (R-72). This applies to project creation's final rename (R-87), project rename (R-90) and move (R-91), **category rename** (R-79), **main-folder move** (R-76 b) and adoption of a different main folder (R-76 a: documents in the old folder stay bound to their unchanged paths). **Deleting** a project (R-94) whose main score or any other score inside it is open MUST first close those documents through the normal close (R-50: Save / Don't Save / Cancel; Cancel cancels the deletion). If another running copy of Jubelle has an affected file open (R-57), the operation MUST be refused with a plain message ("*Song* is open in another Jubelle window. Close it there first."). *Reasoning: 0.2 told SPEC-020 about rename and move of one project but not about category rename or the main-folder move, after which an open score would have saved to a folder that no longer exists, and SPEC-020's recorded path would be wrong.*

### 5.13 Pictures

#### 5.13.1 Card images
**SPEC-010-R-99** A project has at most one card image [FB G, FB X, FB AF; APP-058], stored **in the project folder** (`.jubelle/card.<ext>`), never in the score file, referenced relatively, so it survives restart, rename and move. Choosing an image MUST copy it (never reference the original), apply its orientation tag, remove all embedded metadata (camera data and **location**, for privacy), downscale to at most 2048 px on the long side, and re-encode as JPEG (quality 90) or PNG (if it has transparency). Crop: a square region stored in `project.json`, or "auto-centre". Cancel keeps the old image; Remove deletes the file and restores the default tile. The score file is never touched.

**SPEC-010-R-100** Accepted card image inputs: PNG and JPEG; HEIC/HEIF and WebP where the operating system can decode them `[confirm]` O-12; at most 50 MB and 100 megapixels. Decoding MUST run in a worker with these limits checked before full decoding; a failure says "Jubelle can't read this picture. Try a JPEG or PNG file."

**SPEC-010-R-120** *(added in 0.3, R3 finding 11)* **Image decoding and encoding.** Card images (R-99, R-100), the file thumbnail (R-15) and any other image decoding, re-encoding, orientation handling or metadata removal in this spec MUST use the operating system's imaging services (Windows Imaging Component on Windows; ImageIO on macOS), which carry no third-party licence obligations for the product. A third-party image codec (for example a PNG, JPEG, HEIF or WebP library, including one bundled inside another dependency) MUST NOT be used for these purposes unless it is first recorded in `DEPENDENCIES.md` under the conservative policy; a codec whose licence is not on that policy's pre-approved list needs the owner's approval. HEIC/HEIF and WebP are accepted only where the OS service decodes them (R-100); Jubelle MUST NOT install or require additional codec packages. Embedded score images (R-103) are stored as their original bytes and need no decoding to be saved. Decoding untrusted image files MUST run with the limits of R-100 checked before full decoding. *Reasoning: R-99 and R-100 require decoding, re-encoding and metadata stripping, and 0.2 named no means; an implementer's free choice could bring in a codec whose licence the register has not reviewed (the conservative policy of D-005), and OS services also take the hardening of image parsers off Jubelle.*

#### 5.13.2 Thumbnails
**SPEC-010-R-101** The square card thumbnail shown in the library MUST be cached in the index (R-81), regenerated from the card file and crop when missing.

#### 5.13.3 The Pictures folder
**SPEC-010-R-102** The optional `Pictures` folder (owner decision P4, FB G) is for the user's own pictures for the project. Jubelle MUST create it when the user first chooses "Add pictures…" or "Open Pictures folder", MUST NOT read or modify its content except to list it, and the score never refers to it. `[confirm]` whether it should be created with every project instead.

#### 5.13.4 Images inside scores
**SPEC-010-R-103** Images placed in a score (title-page and frame images, SPEC-001-R-124) MUST be **embedded** in the score file as `assets/<sha256>.<ext>` parts with their original bytes (no recompression, preserving print quality) and referenced by digest. *Answers SPEC-001 Q-11 (images): embedded, because F2.* Accepted formats in format 1.0: PNG and JPEG; SVG and PDF graphics are `[confirm]` (useful for logos, but SVG needs a sanitised subset). Limits: 25 MB per image, 250 MB of assets per score `[confirm]`, with a plain refusal message beyond them. Identical images are stored once.

**SPEC-010-R-104** The writer MUST include exactly the assets and blobs referenced by the snapshot being saved, plus those R-119 requires while preserved unknown data is present (0.3). The in-memory asset store MUST keep an asset while any revision in the undo history or any unflushed journal record refers to it, so undo can restore a deleted image (SPEC-020 interface, R-72).

### 5.14 Export destinations (shared rules)

**SPEC-010-R-105** For a project's main score, export jobs (ARCH-R-22) MUST default their destination to [REQ Proj §3 "Important Export Behavior"; APP-054; FIL-020]:
| Export | Folder |
|---|---|
| PDF full score | `PDF Exports/Full Score` |
| PDF of individual parts (one file per part) | `PDF Exports/Individual Parts` |
| combined parts PDF | `PDF Exports/Combined Parts` |
| audio, stems, drum-component stems | `Audio Exports` (a batch of stems in a subfolder `<Title> stems <date>`) |
| video | `Video Exports` |
| MusicXML, MIDI, SVG, PNG and anything else | `Other Exports` |
The user MAY choose another folder for one export; the default does not change. For scores outside the library the default is the score's own folder `[confirm]`.

**SPEC-010-R-106** Exports MUST be written by the same temporary-file-then-replace procedure (steps 6–10 of R-41, no backup). When the destination file exists, Jubelle MUST ask "Replace" or "Keep both" (the latter adds " (2)"), with "Do this for all" in batch exports; the default answer is `[owner]` O-13. File names MUST follow §5.15 (part names such as "03 Tenor Sax 1" for librarian export, FIL-034, are defined by SPEC-054).

### 5.15 Names and paths across Windows and macOS

#### 5.15.1 Deriving file-system names
**SPEC-010-R-107** A folder or file name derived from a user's text (composition, category, part, export) MUST be made by: (1) normalising to Unicode **NFC**; (2) replacing each of `< > : " / \ | ? *` and every control character (U+0000–U+001F, U+007F) with "-", and collapsing runs of "-" and spaces; (3) removing leading and trailing spaces and dots, and a leading "~" or "."; (4) if the result (or its part before the first dot) is a Windows reserved device name (CON, PRN, AUX, NUL, COM1–COM9, LPT1–LPT9, and their superscript-digit variants, per Microsoft's naming documentation, case-insensitive), appending " -"; (5) limiting the name to **100** characters (counted in UTF-16 code units, cutting only at grapheme boundaries) `[confirm]` **and** to **150 bytes** in UTF-8 after canonical decomposition (NFD), cutting likewise *(0.3, R3 finding 10)*; (6) if empty, "Untitled". *Reasoning for the byte limit (0.3):* macOS limits a name to 255 UTF-8 bytes, and HFS+ stores names decomposed, which makes accented letters longer; 100 CJK characters are about 300 bytes, so 0.2's rule could derive a name that is invalid on macOS. 150 bytes leaves room for the longest additions this spec makes to a derived name (" (99)", the backup date and a pinned reason, R-63, and the extension). Every **composed** name (a backup name, R-63; an export name, R-106; a duplicate suffix, R-92) MUST also be checked against both platforms' limits (255 UTF-16 code units on NTFS, exFAT and FAT32; 255 UTF-8 bytes in NFD on macOS), shortening only the part derived from the user's text if needed. The display name keeps the original text. These rules apply on **both** platforms, so a project made on a Mac is valid on Windows (REQ §10; FIL-037).

**SPEC-010-R-108** File names written inside the score package are ASCII only (§5.2.3), so the container never depends on name encodings.

#### 5.15.2 Long paths
**SPEC-010-R-109** On Windows, Jubelle MUST perform all file operations with extended-length paths (the `\\?\` form or a long-path-aware application manifest), so that projects in deep folders (e.g. under a redirected OneDrive Desktop) work beyond the 260-character MAX_PATH limit. Because other programs (PDF viewers, e-mail, older tools) may still fail beyond it, Jubelle SHOULD, when creating or renaming a project, compute the longest path the project will normally produce (the deepest export with a typical part name) and, if it exceeds **240** characters, suggest a shorter name: "This name makes some file paths very long, which some programs can't open. Use a shorter name?" On macOS the limits are 255 UTF-8 bytes per name and 1024 bytes per path; exceeding them gives a plain refusal.

#### 5.15.3 Comparing names
**SPEC-010-R-110** Names MUST be compared by **name key**: NFC normalisation then Unicode default case folding. Names read back from the file system MUST be normalised to NFC before comparison or display (macOS volumes may return decomposed forms). Jubelle MUST NOT assume the file system is case-sensitive or case-insensitive: it MUST behave identically on both (case-sensitive APFS volumes and case-sensitive NTFS folders exist).

#### 5.15.4 Case-only and normalisation-only renames
**SPEC-010-R-111** A rename whose old and new names have the same key (e.g. "song" → "Song") MUST be done in two steps through a temporary unique name, under the intent log, because case-insensitive file systems may treat a direct rename as a no-op.

#### 5.15.5 Volumes
**SPEC-010-R-112** Projects MUST work on NTFS, APFS, HFS+ (read and write), exFAT and FAT32 (removable drives, with the non-atomic save of §5.5.4) and SMB network shares (best effort, with the same safety rules). A project folder copied between Windows and macOS by USB drive, network or cloud MUST open with all references intact (FIL-037).

### 5.16 Interchange hooks (shared by SPEC-012 and SPEC-013)

**SPEC-010-R-113** A **format registry** MUST identify files by content first, then extension: native (`mimetype` bytes, R-06), MusicXML (`.musicxml`, `.xml` with a `score-partwise` or `score-timewise` root; `.mxl` ZIP with `META-INF/container.xml`), Standard MIDI File (bytes "MThd"). Opening a non-native format through File › Open MUST behave as Import.

**SPEC-010-R-114** An **importer** MUST have the shape `import(bytes, options) → (new document, ImportReport)`: it builds a new, unsaved document through the edit layer as one transaction (ARCH §13.1), assigns a new document UUID, sets the composition name from the file's title or file name, and never writes any file. The **ImportReport** is shared by all importers: a list of entries `{ code (stable), severity (info, approximated, repaired, skipped), location (flow, bar number, staff name, as text for the user), message (plain language) }`, shown after import and available later from the score (FB G; FIL-028). *(0.5, R16; SPEC-012 review R12 m28 and §5.)* An entry MAY also carry a **structured location** (flow ID, bar ID, staff ID, offset in the bar), kept internally so that the location shown follows later edits (SPEC-012-R-31; a bar since deleted is shown as such); the text location stays the one the user sees. Every import ends in exactly one **outcome** from the set shared by all importers: S1 clean, S2 with notes, P partial, F2 refused, F3 failed, as SPEC-012-R-28 defines them (SPEC-013 cites the same set). Whether the definition of the outcomes should move here from SPEC-012 is `[confirm]` C-28. *(0.6, A-XREF-3; SPEC-001-R-220.)* The import's transaction MUST also append one **import record** (SPEC-001-R-220: source kind, import options, application version, date; never the source path or name) to the new document. Importers today only build new documents, so a document holds at most one import record.

**SPEC-010-R-115** An **exporter** MUST have the shape `export(snapshot, scope (whole score, layout IDs), options) → bytes or file set`, run as a background job, and write through R-106 into the destination of R-105.

**SPEC-010-R-116** Importing the same external file twice MUST be detected by its fingerprint (R-97) [FB G "importing the same file twice does not duplicate it"].

---

## 6. Invariants

On disk, after any completed operation of this specification:
- **SPEC-010-INV-01** Every score file at a path the user knows is a complete package whose manifest digests verify (or it is the user's own damaged file, which Jubelle never wrote).
- **SPEC-010-INV-02** For every save, the file at *P* is either the previous complete version or the new complete version; never a mixture, never absent (except transiently on volumes of §5.5.4, with a recoverable `.old`).
- **SPEC-010-INV-03** No score file and no project metadata contains an absolute path.
- **SPEC-010-INV-04** Each project folder has exactly one `projectId`, unique in the library; each library category has a unique name key.
- **SPEC-010-INV-05** No two entries in one folder created by Jubelle have equal name keys.
- **SPEC-010-INV-06** The content digest in a manifest equals the digest computed from its listed parts.
- **SPEC-010-INV-07** Every asset and blob referenced by the model exists in the package; every asset and blob in the package is referenced (no garbage), **except** those kept by R-119 while the file carries `unknownData` or an unknown feature in `features.unverified` (0.3).
- **SPEC-010-INV-08** Saving the same snapshot twice (with the same writer stamp) gives byte-identical packages; with different stamps, identical content parts and content digest (ARCH-R-53). *(0.3, R3 finding 9)* The thumbnail, the only part rendered rather than serialised, satisfies this because R-15 allows only a rendering of the snapshot's own revision with fixed encoder settings, or the reused previous bytes; tests of byte identity across machines (T-03) run with the thumbnail disabled or supplied as fixed bytes, because rasterised pixels may legitimately differ between platforms.
- **SPEC-010-INV-09** Load(save(S)) is equal to `stamp(S, w)` (R-25) by canonical document equality (SPEC-001-R-208), including IDs, order, extension stores **and the allocator counter** (SPEC-001-R-216). *(0.3: 0.2 compared with S, which the save stamps of R-25 and R-27 made false for every save; R3 finding 2.)* *(0.2: 0.1 cited SPEC-001-R-172's equality, which excludes the counter; SPEC-001 v0.2 defines equality in SPEC-001-R-208.)*
- **SPEC-010-INV-10** No export file exists that the user did not request.
- **SPEC-010-INV-11** *(added in 0.2)* decodeSubtree(encodeSubtree(S, x)) equals the subtree of x in S (SPEC-001-R-208), and the fragment package of R-31 verifies like a score file (INV-06, INV-07).
- **SPEC-010-INV-12** *(added in 0.2)* A Save a Copy never changes the open document's path, document UUID, saved node or dirty state; a Save As changes its path and document UUID together.

---

## 7. Operations and behaviours (summary, including errors)

| Operation | Requirements | Error outcomes |
|---|---|---|
| Save | R-41 to R-51 | locks (R-44), disk full, permission, unreachable, verification failed (R-45), invalid model (R-48), external change (R-55) |
| Save As / Save a copy | R-27, R-41, R-46, R-47 | as Save; target folder belongs to another project |
| Plug-in states at save | R-52 | host hung or late: last known state saved, user told |
| External change while open | R-56, R-55 | file changed, moved or deleted outside Jubelle |
| Subtree and fragment encoding (journal, clipboard) | R-30, R-31 | unknown incompatible feature in a pasted fragment: refused as R-37 |
| Open | R-58 to R-62, R-37 | D1–D4, newer version, read-only |
| Backup | R-63 to R-69 | backup failure reported, save continues (R-64) |
| Recover | R-70 to R-74, R-71 | per SPEC-020 |
| Own data, coexistence, uninstall | R-05 | — |
| New project | R-87, R-88 | staging removed; unsaved score kept open |
| Rename / move / duplicate / delete project | R-89 to R-94 | collision (R-92), intent-log completion, trash unavailable (R-94) |
| Category create / rename / delete / reorder | R-78 to R-80 | non-empty delete refused |
| Change main folder | R-76, R-77 | missing folder |
| Add to Projects / Import | R-95 to R-97, R-113 to R-116 | duplicate found; import report |
| Card image | R-99 to R-101 | unreadable picture |
| Export destination | R-105, R-106 | replace / keep both |
| *(0.3)* Durable replace (every save, backup, metadata write and rename) | R-117 | flush failure counts as a failed operation (R-45) |
| *(0.3)* First save of a document without a file | R-121, R-87 | as New project; Save As available |
| *(0.3)* Open documents during category rename, main-folder move, project delete | R-118 | refused while open in another running Jubelle |
| *(0.3)* Unknown data and assets | R-119 | — |
| *(0.3)* Image decoding and encoding | R-120 | unreadable picture (R-100) |

All messages follow F8: they name the score or folder by the name the user knows, say what happened and what is safe, and give actions.

---

## 8. Performance and quality targets

Measured on the reference machines of ~~ARCH §9.2 (RM-W, RM-M) `[owner]`~~ SPEC-900 §5.1 *(0.4)* with a local SSD, release build, ~~median of 10 runs with p95 reported~~ with the repetitions and statistics of SPEC-900-R-51 *(0.4; a p95 over 10 runs is in effect the slowest run, SPEC-900 X-08)*, using SPEC-001's reference documents RD-1 to RD-3 (SPEC-001-R-189) and BENCH-T's generated documents.

*(0.3, R3 finding 12.)* 0.2 wrote "RD-1 = ORCH-40×300, RD-2 = BB-18×200". They are **different documents**: RD-1 has about 60 000 events (SPEC-001-R-189), ORCH-40×300 about 150 000 (BENCH-T §2.3), and ARCHITECTURE §9.2's save and open budgets are stated on ORCH-40×300. Therefore the RD-1 rows below are this spec's own targets, and P-22 and P-23 add the ARCHITECTURE budgets on ORCH-40×300. The M03 encoding gate (R-17) MUST be judged on ORCH-40×300 (P-22, P-23) as well as RD-1 and RD-3. *(0.4, A-XREF-1: checked against SPEC-900 v0.2, which agrees (SPEC-900-R-16, R-18; review R8 finding 1): ORCH-40×300 is the ≈ 150 000-event document, RD-1 the ≈ 60 000-event one; RD-2 and RD-3 are generated as SPEC-900's BB-18×200 and STRESS-100×1000. P-22 and P-23 are adopted there as PB-048 and in chain 4 of PB-040; no change to them.)*

| ID | Operation | Document | Target |
|---|---|---|---|
| SPEC-010-P-01 | Save: UI-thread time (snapshot + enqueue) | any | ≤ 2 ms (ARCH budget 16 ms) |
| SPEC-010-P-02 | Save complete (validate, serialise, write, flush, verify level 1, replace, confirm), excluding backup copy | RD-1 | ≤ 400 ms median, ≤ 800 ms p95 (ARCH §9.2) |
| SPEC-010-P-03 | as P-02 | RD-2 | ≤ 150 ms median |
| SPEC-010-P-04 | as P-02 | RD-3 | ≤ 3 s median |
| SPEC-010-P-05 | Full verification (decode + structural compare) extra | RD-1 | ≤ 300 ms |
| SPEC-010-P-06 | Backup copy (R-64) | RD-1 file | ≤ 150 ms, overlapped with serialisation |
| SPEC-010-P-07 | Open: file → validated model (excluding layout) | RD-1 | ≤ 500 ms median (of which model build ≤ 150 ms, SPEC-001-R-197; validator ≤ 200 ms, SPEC-001-R-196) |
| SPEC-010-P-08 | Open: file → model ready for first-page layout (validation may continue) | RD-1 | ≤ 300 ms, so ARCH's "open → first page ≤ 0.8 s" leaves ≥ 500 ms for layout and drawing |
| SPEC-010-P-09 | Open | RD-2 | ≤ 200 ms to validated model |
| SPEC-010-P-10 | Open | RD-3 | ≤ 4 s to validated model |
| SPEC-010-P-11 | File size | RD-1 / RD-2 | ≤ 4 MB / ≤ 1.5 MB, without assets `[confirm]` after the prototype |
| SPEC-010-P-12 | Extra peak memory during save | RD-1 | ≤ 64 MB above the open document |
| SPEC-010-P-13 | Content digest of a file (manifest only) | any | ≤ 5 ms |
| SPEC-010-P-14 | Library scan, cold, from metadata only | 1 000 projects in 10 categories | ≤ 3 s; with a warm index, first library view ≤ 300 ms |
| SPEC-010-P-15 | Rename or move a project (same volume) | any | ≤ 500 ms, excluding cloud-sync activity |
| SPEC-010-P-16 | Create a project (folders + first save) | RD-2-sized template | ≤ 1 s |
| SPEC-010-P-17 | Data at risk after a crash | any | none of the saved file; unsaved edits per SPEC-020 (≤ 1 s, ARCH-R-17) |
| SPEC-010-P-18 | *(0.2)* External-change check (R-56), per open document, file unchanged | any | ≤ 2 ms (folder metadata only) |
| SPEC-010-P-19 | *(0.2)* `encodeSubtree` of one bar of one staff; of a 100-bar, 40-staff selection | RD-1 | ≤ 50 µs; ≤ 50 ms (keeps SPEC-020-R-92's ≤ 512-byte single-note record and the 50 ms write target, SPEC-020-R-89, reachable) `[confirm]` after the prototype |
| SPEC-010-P-20 | *(0.2)* Fragment package for copy, 100 bars × 40 staves | RD-1 | ≤ 100 ms, off the UI thread |
| SPEC-010-P-21 | *(0.2)* Save-time plug-in state request (R-52) | any | ≤ 500 ms in total, never blocking the UI thread |
| SPEC-010-P-22 | *(0.3)* Save complete, as P-02, including the flushes of R-117 and the `SaveIntent` wait (step 8a) | ORCH-40×300 | ≤ 400 ms median, ≤ 800 ms p95 (ARCH §9.2 "Save (complete, background)") |
| SPEC-010-P-23 | *(0.3)* Open: file → model ready for first-page layout, as P-08 | ORCH-40×300 | ≤ 300 ms, so that ARCH §9.2's "open → first page visible ≤ 0.8 s" on this document leaves ≥ 500 ms for layout and drawing |

The current Jubelle black-box observation for "open + save" of a 39-staff, 285-bar score is 8.1 s (FB M); P-02 + P-07 must beat it on the owner's machine with ORCH-39×285, measured as BR §8 requires (same document, same operations).

Quality targets: 0 damaged saved files and 0 lost saved versions in the fault-injection suite (§9.4); 0 crashes and 0 hangs over 24 h of reader fuzzing per release (§9.5).

---

## 9. Test obligations

### 9.1 Round trip and determinism
- **T-01 (INV-09)** For every C2, C3, C4 corpus document and RD-1 to RD-4: save, load, compare with `stamp(S, w)` (R-25; 0.3) by canonical equality (SPEC-001-R-208: all objects, properties, IDs, order, extension stores) plus the allocator counter, assets and blobs. Zero differences.
- **T-02 Property-based round trip:** with SPEC-001's random-document and random-command generators (SPEC-001-R-201), after every 50 commands: save → load → equal; ≥ 10 000 cases per CI run, ≥ 1 000 000 nightly before release `[confirm]` CI budget.
- **T-03 (INV-08)** Save the same snapshot twice: identical bytes with a fixed clock; identical content digest with different clocks; identical content bytes on Windows and macOS (cross-platform golden: the same generated document saved on both, compared byte by byte).
- **T-04 Canonical form:** a validator checks every written JSON part against R-18 (sorted members, number forms, escapes, sparse defaults, full style) and the format's JSON Schema (R-23).
- **T-05 Owner checks** [FB AI]: open, edit, save, close and reopen with the edit kept; save over an existing file; linked passages, custom timeline markers, recorded tempo, proofread "intentional" marks, condensing settings and overrides, plug-in presets all survive save and reopen [REQ; FB V; FB W].

### 9.2 Compatibility
- **T-06 Backward:** every C5 file of every released format version opens, validates and equals its stored expected model; migrations each have unit tests.
- **T-07 Forward (synthetic newer version):** a test writer produces "format 1.(n+1)" files with unknown members, unknown object kinds (with references by the `Id` rule), unknown parts, and compatible / readOnly / incompatible features. The current reader must: preserve all unknown data byte-exactly through open → random edits → save (except where the owning object was deleted); refuse incompatible; open readOnly as read-only; list `unverified` correctly. A "newer" reader built in the test then repairs the unverified data (R-39).
- **T-08 Old-value defaults (R-40):** each setting added after 1.0 has a test showing an older file renders identically before and after the upgrade (layout golden).

### 9.3 Integrity and damage
- **T-09** For a sample of files, flip each byte (or a random 10 000 bytes for large files), truncate at every 1/1000th of the length, delete each part, and swap parts between files: the reader must never crash or hang, never report D0 for damaged content (except harmless changes in ignored bytes), and give the outcome of R-59 with a correct repair report.
- **T-10** Hostile packages (R-08): path traversal, absolute names, duplicates by name key, ZIP bombs, overlapping entries, huge counts: rejected within 100 ms, memory bounded.
- **T-11** Repair passes (R-61): one test per pass; repaired documents validate; no invented content.

### 9.4 Crash safety (fault injection; BENCH-T §3.6)
- **T-12** Kill the process at every step boundary of R-41 and at ≥ 10 000 random points per release during save, backup, project creation, rename, move, category operations and main-folder move. After restart: the score file is the old or the new complete version (INV-02); intent logs complete or reverse (R-89); no orphaned staging folders or temp files remain after start-up cleanup; nothing the user saved is lost.
- **T-13 Power-loss simulation:** a recording file-system layer captures writes, flushes and renames, then replays every prefix and every reordering allowed between flushes (method of Pillai et al., 2014); each replayed state must satisfy INV-01/02.
- **T-14** Full disk, read-only folder, folder deleted during save, drive unplugged (removable-volume simulation), file held open by another process (R-44 retries, then message), external modification between open and save (R-55).
- **T-15 Non-atomic volumes:** the two-step procedure on exFAT and FAT32 images, with kills at each step; `.old`/`.tmp` recovery (R-53).
- **T-16** Each Windows replace failure code is produced (by a test hook in the platform layer) and checked against R-43.

### 9.5 Fuzzing
- **T-17** Coverage-guided fuzzing of the container reader, the JSON part decoder and migrations, `project.json`, `.jubelle-library.json` and intent-log readers: 24 h per release; every finding becomes a C6 corpus item (BENCH-T §3.5).

### 9.6 Projects and names
- **T-18** Folder structure after New Score equals R-83; no export files exist (INV-10); creation failure leaves no folder (R-87).
- **T-19 Names:** a table-driven test over: accented Latin (precomposed and decomposed), CJK, Arabic and Hebrew, emoji with modifiers, combining marks, every forbidden character, reserved device names with and without extensions, trailing dots and spaces, 100+ character names, names differing only in case or normalisation; on NTFS, APFS case-insensitive, APFS case-sensitive, exFAT. Expected derived names, collision suffixes and successful round trips across platforms [FB AF "accented (non-ASCII) file names"].
- **T-20 Long paths:** projects at depth producing 300+ character paths on Windows open, save, back up and export; the warning of R-109 triggers at 240.
- **T-21 Rename, move, duplicate, delete, case-only rename:** references intact; Recent list correct after restart, rename and move [FB AF]; open documents follow; backups untouched.
- **T-22 External changes (R-98):** folder renamed, moved, copied, deleted, metadata deleted, by a test harness outside Jubelle; library reconciles without duplicates or loss.
- **T-23 Cross-platform:** a project created on Windows, copied to macOS by exFAT USB stick and by a cloud folder, edited and saved, copied back: opens with everything intact (FIL-037).
- **T-24 Card images:** EXIF orientation applied; location and camera metadata absent after import (byte-level check); limits enforced; survives rename and move [FB X].
- **T-25 Add to Projects:** original file byte-identical and same modification time afterwards; duplicates detected by path and by fingerprint; several files at once [FB G, FB Y].

### 9.7 Backups and recovery
- **T-26** Rotation keeps exactly the policy's set over a simulated 60-day sequence of saves; pinned backups survive; unknown files untouched; de-duplication by digest.
- **T-27** Restore flow never overwrites without a save and pins "before restore" (R-69).
- **T-28** With SPEC-020: crash after N edits, restart, recovery offered (R-73 entry 1); open the file with newer recovery data (entry 2); base file changed or deleted (entry 3).

### 9.8 Performance
- **T-29** Benchmarks for every target of §8 (B-OPEN-1, B-SAVE-1, B-SAVE-2, B-RECOVER and the library scan), gated as BENCH-T §3.7. The M03 encoding gate (R-17) is a recorded run of P-02 and P-07 on RD-1 and RD-3.

### 9.9 Traceability
- **T-30** Every requirement and invariant of this specification is linked to at least one test ID in the implementation repository's test register.

### 9.10 Further tests (added in 0.2)
*Gap filled:* in 0.1 the following requirements had no named test beyond T-30.
- **T-31 Save stamps and project metadata (R-25, R-26):** a save changes no undo step and leaves a clean document clean; last-modified date and application version read back from the manifest; composition name and tags refreshed from `project.json` at save; tags initialised from the score on Add to Projects.
- **T-32 Document UUID (R-27, R-47, R-16, R-93, R-96, R-114; SPEC-001-R-217):** Save As, Save a Copy, Duplicate Project, New from Template, Save as Template, every import and Add to Projects give a new UUID; Save and backups keep it; INV-12 holds for Save a Copy and Save As, including SPEC-020's saved node (with SPEC-020).
- **T-33 Licence and safe mode (R-51, R-74):** save, open and recovery with no licence, an expired licence and in safe mode, offline.
- **T-34 Plug-in states at save (R-52):** a test host that answers, answers late, hangs and crashes; the save always completes within P-02 + P-21, saves the last known state and shows the notice once.
- **T-35 External change while open (R-56, R-55, R-57):** another process rewrites, touches without changing content, moves and deletes the open file; a second running Jubelle opens it. Expected: notice only on content change; SPEC-020's saved node becomes "none"; rebinding by `projectId`; read-only offer in the second copy; no file overwritten.
- **T-36 SPEC-020 interface (R-72, R-41 step 8a):** with a recording fake of SPEC-020, every save, failed save, Save As, rename, move and external change produces the notifications of R-72 in the documented order; `SaveIntent` is durable before the replace; a kill between `beforeReplace` and `onSaved` is recovered correctly by SPEC-020 (SPEC-020-R-108, both outcomes).
- **T-37 Subtrees and fragments (R-30, R-31, INV-11):** round trip of every object kind as a subtree (generated by SPEC-001-R-201's generator); determinism; unknown members and kinds preserved; fragments with `keep` references carry the referenced values; a fragment with an unknown incompatible feature is refused by an older reader; pasting between two documents made from one template (SPEC-001-R-217's case) with the editing layer (SPEC-021).
- **T-38 Fonts (R-62):** a score whose music and text fonts are missing opens with a notice and saves with the style setting unchanged (byte check of the style member).
- **T-39 Main folder and library (R-75 to R-82):** first start with no folder, with an adopted library, with a foreign folder of the same name; redirected Desktop (OneDrive); change location by "use a different folder" and by "move my projects there" with kills during the move; main folder missing at start; library metadata missing, extra and stale categories; index deleted and rebuilt with no loss; the scan opens no score file (checked by a file-access monitor); category create, rename (case-only), delete refused while non-empty, reorder.
- **T-40 Duplicate and delete (R-93, R-94):** duplicate gets new project and document UUIDs and no Backups or exports unless ticked; delete goes to the Recycle Bin / Trash; a volume without trash requires the second confirmation.
- **T-41 Card image limits (R-100):** oversize, over-pixel-count, truncated, HEIC and WebP inputs; decoding limits checked before full decode; the plain message.
- **T-42 Assets and blobs (R-11, R-103, R-104, INV-07):** identical images stored once; limits refused plainly; an image deleted and then restored by undo after a save is still saved; no unreferenced asset or blob in any saved package.
- **T-43 Exports (R-105, R-106, INV-10):** each export kind lands in its folder; "Replace" and "Keep both" in single and batch exports; a kill during an export leaves no partial file under the final name; no export exists that was not requested (file-system listing before and after every other test of §9.6).
- **T-44 Interchange hooks (R-113 to R-116):** content-based recognition of native, MusicXML (`.xml`, `.musicxml`, `.mxl`) and MIDI files with wrong or missing extensions; importers write no file; the shared ImportReport fields; the same file imported twice is detected.
- **T-45 Backup size warning (R-67)** and **own-data rules (R-05):** the warning appears once past the threshold; a file-system monitor shows no write outside the folders R-05 allows during the whole application test suite; an uninstall test leaves every score, project folder and backup in place.
- **T-46 Undo history placement (R-71):** no step data appears in any score file, backup or export (search for a marker string typed and then undone).

### 9.11 Further tests (added in 0.3, review R3)
- **T-47 Power cut on real storage (R-117, INV-02; R3 finding 1):** on Windows (NTFS, exFAT) and macOS (APFS, HFS+), in virtual machines with the guest's write cache enabled and the host forced to discard unflushed writes, or on physical test machines with a switched power supply: cut power at random points during saves, backups, project creation, rename and move, **and within 0–5 s after Jubelle reported success**. After restart: every save reported as successful is present (new content at *P*); every backup made is present; nothing else changes INV-01, INV-02. At least 200 cuts per platform and file system per release `[confirm]` the budget. The result decides which flush calls R-117 uses (C-25).
- **T-48 Replace failure codes (R-43):** each documented `ReplaceFileW` failure, produced through a platform-layer test hook, with the backup name given: *P* is restored or completed before the outcome is reported; no case leaves *P* absent.
- **T-49 Save stamps (R-25, INV-09):** after Save, Save As and Save a Copy, the loaded file equals `stamp(S, w)`; the open document adopts *w* after Save and Save As but not after Save a Copy; no undo step is created; undo back to the saved node leaves the document clean; with a recording fake of SPEC-020, `onSaved` and `onPathChanged` carry *w*, and a recovery replay reproduces the stamped values (with SPEC-020's T obligations for SPEC-020-R-115).
- **T-50 Clean and dirty (R-41 step 12, R-49):** save, edit, undo back: clean; save during edits: dirty afterwards; failed save: dirty; all decided through SPEC-020-R-26 (no revision comparison in SPEC-010's code path).
- **T-51 Project creation interrupted (R-87, R-89):** kill between every pair of steps; after restart a staging folder holding a verified score is completed as a project (with a number if the name was taken meanwhile), others are removed; SPEC-020 receives `onPathChanged` for the final rename.
- **T-52 Open documents during folder operations (R-118):** rename a category, move the main folder and delete a project while scores in them are open, including during a save: documents follow their files, the next save writes to the new path, SPEC-020 receives `onPathChanged`; a delete asks to close first; a file open in a second running Jubelle makes the operation refuse.
- **T-53 Unknown assets (R-119, INV-07):** a synthetic newer file in which an image is referenced only from an unknown member, an unknown object and an unknown part: opened, edited and saved by the current version, the image is still present byte for byte, `unknownData` is listed, and the "newer" test reader finds every reference intact.
- **T-54 Thumbnail (R-15):** with layout of a later revision ready and the snapshot's own not ready, the saved thumbnail is omitted or the reused previous one; never the later layout's; two saves of one snapshot on one machine give identical thumbnail bytes.
- **T-55 Name byte limits (R-107):** CJK, Hangul and accented composition names of 60–150 characters: derived folder, score, backup (with a pinned reason) and export names are valid on NTFS, exFAT, APFS and HFS+ (≤ 255 UTF-16 units; ≤ 255 UTF-8 bytes in NFD), and a project made on Windows opens on macOS and back.
- **T-56 Imaging (R-120):** a build check that no third-party image codec is linked for these purposes except as recorded in `DEPENDENCIES.md`; card images with orientation tags, GPS data, transparency, HEIC and WebP behave as R-99 and R-100 say on each platform, decoded by the OS service.
- **T-57 First save without a file (R-121):** an imported score, a recovered untitled score, a D2-repaired score and a restored backup: Save offers Save as new project by default with the right name and the last category; the result is a complete project (T-18); SPEC-020 receives `onPathChanged`.
- **T-58 ORCH-40×300 budgets (P-22, P-23):** measured nightly and at the M03 gate as P-02 and P-08 are.

---

## 10. Interfaces assumed from parallel specifications

| Spec | Assumption | Status |
|---|---|---|
| SPEC-020 (undo, journal, recovery) | the interface of R-72; journal in local application data; recovery documents open unsaved; recovery keyed by (document UUID, path); journal records carry new asset and blob bytes; save stamps (R-25) are not undoable and don't dirty the document; base-file check by content digest | 0.1 row, kept for the record; checked against SPEC-020 v0.1 in 0.2 (§10.1) and against **SPEC-020 v0.2** in 0.3 (§10.2): agreed, except the open points listed there |
| SPEC-021 (editing operations) | the printed-title change offered at rename is an ordinary undoable edit; importers use the edit layer's transaction; paste remaps fragment IDs (SPEC-001-R-164) | `[confirm]` |
| SPEC-001 v0.2 (model, Reviewed (agent)) | save stamps (R-25; SPEC-001 review m13 still open); new UUID on copies (R-27, now required by SPEC-001-R-217); IDs verbatim (R-20, now required by SPEC-001-R-216); equality as SPEC-001-R-208; full style written (allowed by SPEC-001-R-143); opaque records of unknown objects live in extension stores (R-38) and reserve their IDs; score tags and category hint of SPEC-001-R-008 refreshed from `project.json` (R-26) | `[confirm]` for save stamps, opaque records and R-26; the rest agrees with v0.2 |
| SPEC-07x (plug-in hosting) | state request at save with a deadline (R-52) | `[confirm]` |
| SPEC-090 (windows and documents) | read-only opening when another running Jubelle has the file (R-57) | `[confirm]` |
| SPEC-095 (library UI) | consumes §5.9–§5.13 | — |
| SPEC-012 / SPEC-013 | use §5.16; MusicXML also offered on the clipboard (R-31) | — |

### 10.1 Check against SPEC-020 v0.1 (added in 0.2)
SPEC-020 was finished after this draft. Its §6.7, §7 and §12 were compared with this spec.

**Agreements (no action):** the journal is the only autosave and the score file is written only by an explicit save (SPEC-020-R-61, SPEC-020-INV-08; R-70); undo history is never in the score file (SPEC-020-R-05; R-71); recovery opens an unsaved document and never overwrites the score file, backups or the journal before the user chooses (SPEC-020-R-70, SPEC-020-R-76; R-73); a changed external file is backed up before it is replaced (SPEC-020-R-77; R-55); a missing project folder is re-created through project creation (SPEC-020-R-77; §5.11); Save As renews the document UUID, which SPEC-020-R-29 asked about (R-27, R-47); external-change detection exists (SPEC-020 I-5; R-55, R-56); the subtree encoder exists (I-2; R-30); the hook before the replace exists (I-3; step 8a).

**Disagreements, recorded as `[confirm]` items (§11, C-15 to C-19):**
| # | This spec (0.1) | SPEC-020 v0.1 | Resolution in 0.2 |
|---|---|---|---|
| C-15 | A file is identified by its **content digest** (R-14: "the journal's base-file check") | compares files by the **SHA-256 of the whole file** (SPEC-020-R-41, SPEC-020-R-45, SPEC-020-R-60, SPEC-020-R-67 item 5, SPEC-020-R-77) | both values are now provided (R-72: `serialize` and `onSaved` return both; `fileSha256`). `[confirm]` which one SPEC-020 uses for "unchanged": the content digest survives a byte-different but identical re-save (another compressor version, a hand re-zip), the file hash does not. |
| C-16 | save stamps (last-modified date, application version, composition name, tags, the document UUID on Save As) are set **outside** transactions and undo (R-25, R-27, R-26) | "everything stored in the document … Jubelle data and metadata MUST be changed only through undoable commits" (SPEC-020-R-38) | unchanged here; needs a joint decision with SPEC-001 review finding m13 (move these values to file-level metadata, or exempt them). |
| C-17 | recovery data keyed by **(document UUID, path)** (R-57, R-72) | keyed by a random **session ID**, matched to a file by path, or by document UUID plus a matching saved-file hash (SPEC-020-R-41, SPEC-020-R-64) | this spec now follows SPEC-020 (R-57, R-72). |
| C-18 | recovery prompts: at start-up "[Open restored copy] [Compare] [Discard]" per score (from ARCH-R-19); on open "[Open with the changes] [Open the saved version]"; menu "File › Recover › Unsaved work…" | one Recover Unsaved Work window with **Restore / Save as a Copy… / Discard… / Decide Later**, Compare optional (SPEC-020-R-71, SPEC-020-R-73); the same choices on open (SPEC-020-R-64); "File › Recover Unsaved Work" | SPEC-020 owns these; R-73 now defers to it. ARCH-R-19's wording should be aligned by the coordinator. |
| C-19 | save order: back up the old file **before** writing the temporary file (step 5), rotate afterwards (step 12); `SaveIntent` after the temporary file is flushed **and verified** (step 8a) | SPEC-010 "atomically replaces the file, **rotates the old version into Backups**" in one step after `SaveIntent`, which follows "writes the temporary file" (SPEC-020-R-60 steps 2–4) | the observable result is the same; this spec's order is kept (a backup made before the replace cannot be lost if the replace fails). `[confirm]` that SPEC-020-R-60's wording is read this way. |

### 10.2 Check against SPEC-020 v0.2 and v0.3 (added in 0.3, review R3)
SPEC-020 v0.2 (completeness check, 4 Dec) answered this spec's C-15 to C-19 and raised its own C-11, C-14, C-16 and C-18 against SPEC-010 (its §12.1). Status after 0.3:

| SPEC-010 | SPEC-020 v0.2 | Point | Status after 0.3 |
|---|---|---|---|
| C-15 | C-11, SPEC-020-R-119 | file fingerprint | **Resolved:** content digest everywhere "the same file" is decided; `fileSha256` only for byte copies; `recoveryCandidates()` returns `savedContentDigest` (R-72). |
| C-16 | C-12, SPEC-020-R-38, R-115 | save stamps outside the history | **Agreed between SPEC-010 and SPEC-020:** R-25 (0.3) defines `stamp(S, w)`, adoption outside the history and passing *w* in `onSaved`/`onPathChanged`. Still `[confirm]` with SPEC-001 (review R1 finding m13; SPEC-001-R-007 and R-008 still describe these as ordinary document data). |
| C-17 | C-13 | recovery keyed by session ID | **Resolved** (agreed in both). |
| — | C-20, SPEC-020-R-131 (v0.3) | file disappears while open | **Resolved:** R-56 calls `onExternalChange` when the file is not found again. |
| — | C-21, SPEC-020-R-132, I-11 (v0.3) | `isDirty`/`onDirtyChanged` | **Resolved:** §4, R-49, R-72. |
| C-15 | C-22 (v0.3), R4 M9 | remaining "saved-file hash" wording | **Resolved:** R-14, §3.3, R-57, R-72, R-73. |
| C-18 | C-14, SPEC-020-R-71, R-124, R-125 | recovery prompts | **Resolved:** R-73 items 1 and 2 now refer to SPEC-020. ARCH-R-19's older wording remains for the coordinator. |
| C-19 | C-15, SPEC-020-R-60 | order of backup and `SaveIntent` | **Resolved:** SPEC-020-R-60 follows R-41. |
| — | C-16 | clean and dirty decided by revision | **Resolved here:** §4, R-41 step 12 and R-49 defer to SPEC-020-R-26. |
| C-21 | C-18, SPEC-020-R-116 | plug-in state pulled at save | SPEC-020-R-116 makes it an ordinary undoable commit before the snapshot, which agrees with R-52; `[confirm]` with SPEC-07x only. |
| C-23 | C-17 | 2 s wait for `SaveIntent` | agreed; value `[confirm]`. |
| R-72 last row | C-19, SPEC-020-R-120 | asset bytes in records | **Resolved.** |

**Points for SPEC-020's next revision (the other side should change; recorded here, not edited):** (1) SPEC-020-R-77 has no row for a file whose content digest equals an **earlier** `Saved` digest (for example after a backup was restored outside Jubelle, or a non-durable save was undone by a power cut on a system that R-117 could not flush): "Changed" requires a digest that differs from every digest in the journal, and "Unchanged" requires the last one; the saved node should become the node of that earlier `Saved` record. (2) SPEC-020's §1.2 still names "SPEC-010 / SPEC-011" for the library's rename/move journal; SPEC-011 is merged into this spec (D-009). (3) SPEC-020-R-62 deletes the journal at a normal close; this is safe only because R-117 (0.3) makes a successful save durable before `onSaved`; SPEC-020 may wish to cite R-117.

## 11. Open questions

**For the owner `[owner]`:**
- **O-01** The **file extension** and the name of the main folder. Working placeholders: `.jubelle` and "Jubelle Projects". Both depend on the product name and a trademark search (LR-09; DN-16).
- **O-02** **Backups kept:** proposed: the last 10 saves plus one per day for 14 days, plus versions you mark "Keep". More? Fewer? (DN-16)
- **O-03** **Autosave:** proposed: Jubelle keeps your unsaved changes safe in a separate recovery record every second, but changes your actual score file only when you press Save. Would you also like an option (off by default) "Save my scores automatically every few minutes"?
- **O-04** **"Don't Save" on close:** should Jubelle still keep those discarded changes for a few days (so you can get them back from File › Recover › Unsaved work…), or throw them away at once? Proposed: keep for 7 days.
- **O-05** **Backups of scores outside Projects** (e.g. a file on a USB stick): proposed in Jubelle's own data folder, not beside your file. OK?
- **O-06** When you **import a MusicXML or MIDI file** into Projects, should a copy of the original file be kept in the project (e.g. in Other Exports or a "Source files" folder)? Proposed: no; the original stays where it was.
- **O-07** Should Jubelle offer "**Save in an older Jubelle format**" for sharing with someone on an older version? Proposed: no (MusicXML is the route); simpler and safer.
- **O-08** **Duplicate names:** when "Song Name" exists, the new project's folder and score file become "Song Name (2)", while the composition name stays "Song Name". OK? And may the same composition name exist in two different categories without a number? (Proposed: yes.)
- **O-09** **First categories** created: Big Band - Jazz Band, Concert Band, Orchestra, Small Ensembles, Other (your example). Use exactly these?
- **O-10** If the interface is ever translated, should the folder names (Backups, PDF Exports…) stay English? Proposed: yes, existing folders never renamed.
- **O-11** When you **rename** a composition, should existing exported files (PDFs etc.) be renamed too? Proposed: no; they are records of what you exported.
- **O-12** Card pictures from **iPhone photos (HEIC)** and WebP: support them where the computer can read them? Proposed: yes.
- **O-13** When an export file of the same name exists: proposed default "Replace" for the same kind of export (you usually want the latest PDF), with "Keep both" available. Or ask every time?
- **O-14** Undo history after reopening (NOT-057, DN-18 Q-01): if you want it, it would be kept with the recovery data in Jubelle's data folder, **not** in the score file (keeps files small and private). Confirm that placement if the answer is yes.

**To confirm `[confirm]`:**
- **C-01** The M03 benchmark gate for JSON vs binary encoding (R-17) and the file-size targets (P-11).
- **C-02** The media type string and its registration (R-06).
- **C-03** The ZIP limits of R-08 against RD-3.
- **C-04** Windows `ReplaceFileW`/`MoveFileExW` failure-code mapping (R-43); the list of volumes treated as non-atomic (R-53).
- **C-05** The hidden `.jubelle/` folder per project (refines ARCH §11.4's visible `project.json`); the hidden temp-file naming and whether sync clients ignore it.
- **C-06** The interfaces of §10 with SPEC-020, SPEC-021 and the SPEC-001 review. *(0.2: SPEC-001 v0.2 and SPEC-020 v0.1 now exist; the specific open points are C-15 to C-22.)*
- **C-07** Name length limit 100 (R-107) and the 240-character path warning (R-109).
- **C-08** SVG and PDF images in scores; asset limits (R-103).
- **C-09** Conflict-copy handling for cloud-synced folders (R-54).
- **C-10** Damaged flow parts in D2 (R-59): exactly what can be rebuilt.
- **C-11** The Pictures folder created on demand vs with every project (R-102).
- **C-12** Export default folder for scores outside the library (R-105).
- **C-13** Numbering: ROADMAP still lists SPEC-011 (project folders and library), SPEC-022 (autosave, journal, recovery), SPEC-012/013; per the coordinator's note this spec covers SPEC-011 and SPEC-020 covers SPEC-022. ROADMAP and ARCH §5.4 should be updated by the coordinator.
- **C-14** SQLite for the library index is not yet in `DEPENDENCIES.md` (ARCH §12.8 notes it as "new, add to the register").

*Added in 0.2 (checks against SPEC-020 v0.1 and SPEC-001 v0.2; details in §10.1):*
- **C-15** **Disagreement with SPEC-020:** which fingerprint identifies "the same saved file": this spec's content digest (R-14) or SPEC-020's SHA-256 of the whole file (SPEC-020-R-41, SPEC-020-R-77). Both are now provided.
- **C-16** **Disagreement with SPEC-020 (and open SPEC-001 finding m13):** save stamps (R-25, R-27, R-26) change stored document values outside undoable commits, which SPEC-020-R-38 forbids.
- **C-17** **Disagreement with SPEC-020, resolved here in its favour:** recovery keyed by SPEC-020's session ID, not by (document UUID, path). To confirm with the SPEC-020 reviewer.
- **C-18** **Disagreement with SPEC-020, deferred to it:** the recovery prompts and their choices (R-73 items 1 and 2 vs SPEC-020-R-64, SPEC-020-R-71 to SPEC-020-R-74); ARCH-R-19 still shows the older choices.
- **C-19** **Wording difference with SPEC-020-R-60:** when the old version goes to Backups and when `SaveIntent` is written (step 5 and step 8a of R-41).
- **C-20** The clipboard fragment (R-31) and subtree encoding (R-30) were added for SPEC-020 I-2 and SPEC-021-R-016; SPEC-021 v0.1 refers to its own §10.7 for this, which does not exist yet (SPEC-021 is being completed). The private clipboard format name, and whether the system clipboard also carries MusicXML, to confirm with SPEC-021 and SPEC-012.
- **C-21** Plug-in state at save (R-52): the 500 ms deadline and how a pulled state is committed (an undo step or not), with SPEC-07x and SPEC-020-R-38.
- **C-22** Add to Projects now always gives the copy a new document UUID (R-96), following SPEC-001-R-217; 0.1 kept it unless it clashed. The tags and category hint of SPEC-001-R-008 are now refreshed from `project.json` (R-26); SPEC-001-R-008 still says "the project library (SPEC-09x) is authoritative", and the on-disk library is defined here (D-009).
- **C-23** Timings added in 0.2: the 2 s wait for `SaveIntent` (step 8a), the 60 s external-change poll (R-56), P-18 to P-21.
- **C-24** The uninstaller rules of R-05, with SPEC-12x.

*Status in 0.3 (review R3; details in §10.2):* C-15, C-17, C-18 and C-19 are resolved; C-16 is agreed with SPEC-020 v0.2 and remains open only with SPEC-001 (finding m13); C-21 remains open with SPEC-07x only.

*Status in 0.4 (A-XREF-1):* **C-16 resolved**: SPEC-001 v0.3 (R-007, R-171) now defines the save stamps as document values set outside the undo history as R-25 and SPEC-020-R-115 define. **C-20**: the home of SPEC-021's fragment members is settled by R-31's 0.4 text (`editing`); the private clipboard format name stays open with C-02. **C-22** resolved: SPEC-001 v0.3 R-008 names this spec's library as authoritative.

*Added in 0.3 (review R3):*
- **C-25** Durability on Windows (R-43, R-117): which calls make a same-folder replace durable on NTFS and exFAT (candidates: `FlushFileBuffers` on the replaced file and on a folder handle opened with backup semantics), and the exact documented failure states of `ReplaceFileW` with a backup name. The reviewer could not fetch Microsoft's pages in the review session and relied on recollection of the published documentation; the platform layer MUST confirm against the documentation and T-47 and T-48.
- **C-26** The 150-byte name limit (R-107) together with C-07.
- **C-27** Power-cut test budget and equipment (T-47): virtual machines with write caching, or a physical test machine.

*Added in 0.5 (combined re-review R16):*
- **C-28** SPEC-012 and SPEC-013: whether the import outcome set (S1, S2, P, F2, F3), now cited by R-114 from SPEC-012-R-28, should be defined here instead (SPEC-012 review R12 §5 S1 proposes it); and how the import report is stored with the document (SPEC-012-R-31; SPEC-012 C-12-03). *(0.6, A-XREF-3)* Partly answered by SPEC-001-R-220: how a score was imported (kind, options, version, date) is now stored as an import record (R-114); the import report's own persistence, and the outcome set's home, stay open.

---

## 12. Change log

| Version | Date | Author | Change |
|---|---|---|---|
| 0.1 | 1 Dec 2026 | Session A (SPEC-010), ENV-A | First draft. |
| 0.2 | 4 Dec 2026 | Session A-SPEC-010b (fresh agent, completeness check) | **Checked:** (1) every topic of the original commission (folders and categories, subfolders, no automatic exports, container and encoding, versioning and unknown data, crash-safe saving, integrity, backups and rotation, autosave with the journal, recovery entry points, large-score targets, pictures and card images, rename and move, duplicate names, cross-platform paths, round-trip tests, interchange hooks, inventory IDs per section) has numbered requirements; (2) SPEC-000's eleven required sections are present (this spec adds §3 design reasoning and §10 interfaces, with open questions in §11 and the change log in §12); (3) no section is empty or truncated; (4) requirement, invariant, test, target and question numbers are unique and sequential; (5) cross-references resolve; (6) every SPEC-001 citation against **v0.2**; (7) the interface with SPEC-020 v0.1 (§6.7, §7, §12). **Fixed:** the manifest's `role` bullet, which ended mid-sentence (R-12); R-18 item 3 cited the save pipeline instead of the pre-save validation failure (now R-48); requirement "R-35a" was out of sequence; the interface table's direction column (R-72); the contradictory "Save a copy elsewhere" (R-46); citations updated to SPEC-001 v0.2 (R-20 cites SPEC-001-R-216; R-27 cites SPEC-001-R-217; R-42, INV-09 and T-01 use SPEC-001-R-208 equality including the allocator counter; R-09 lists SPEC-001-R-214); Add to Projects now gives a new document UUID (R-96, SPEC-001-R-217); recovery keying (R-57) and the recovery prompts (R-73) now follow SPEC-020. **Added:** §1.3 inventory coverage by section; R-05 own data, coexistence and uninstaller (APP-064, COM-024); R-24 debug dump tool (ARCH §11.2); R-26 tags and category hint from `project.json`; §5.3.6 with R-30 subtree encoding (SPEC-020 I-2) and R-31 clipboard fragments (SPEC-021-R-016; new manifest role `fragment`); R-41 step 1 `onSaveSnapshot` and step 8a `beforeReplace`/`SaveIntent` (SPEC-020 I-3), `onSaveFailed`; R-47 Save As and Save a Copy (SPEC-020 I-4); R-52 plug-in states at save (ARCH §5.3, R2 m-13); R-56 external changes while open (SPEC-020 I-5); R-57 second running copy of Jubelle; R-70 "no second autosave" statement; R-71 undo-history placement (NOT-057); R-72 rows `fileSha256`, `encodeSubtree`, `onPathChanged`, `onExternalChange`; R-90 and R-91 tell SPEC-020 about rename and move; INV-11, INV-12; P-18 to P-21; T-31 to T-46 (tests for requirements that had none); §10 rewritten with §10.1 (agreements and disagreements with SPEC-020); C-15 to C-24. **Renumbering** (no other document cites SPEC-010 requirement numbers): R-01–R-04 unchanged; old R-05–R-22 → R-06–R-23; old R-23 → R-25; old R-24–R-26 → R-27–R-29; old R-27–R-34 → R-32–R-39; old R-35a → R-40; old R-35–R-40 → R-41–R-46; old R-41–R-44 → R-48–R-51; old R-45–R-47 → R-53–R-55; old R-48–R-61 → R-57–R-70; old R-62–R-106 → R-72–R-116. Status stays **Draft**. |
| 0.3 | 4 Dec 2026 | Review R3 (fresh agent, not an author; `sessions/2026-12-04-R3-review-SPEC-010.prompt.md`) | Reviewed against the commissioning prompts, all of `inputs/`, the inventory, ARCHITECTURE, BENCHMARKS-AND-TESTING, ROADMAP, DECISIONS (D-009), DEPENDENCIES, LEGAL_RISKS, SPEC-001 v0.2 and **SPEC-020 v0.2**; review in `reviews/SPEC-010-review-R3.md`. **No Blockers. All 13 Major findings applied:** (1) durable replace before success is reported: new **R-117**; R-41 steps 8–12, R-43 (backup name for `ReplaceFileW`), R-53, R-64 amended; R-42 states that read-back checks the cache, not the medium (ARCHITECTURE review R2 minor finding m-23); (2) save stamps: §4 terms, R-25 procedure with `stamp(S, w)`, R-42, R-47, INV-09, T-01 (agrees with SPEC-020-R-115); (3) clean and dirty decided only by SPEC-020-R-26: §4, R-41 step 12, R-49, R-50 (SPEC-020 C-16); (4) recovery entry points R-73 items 1–2 now refer to SPEC-020-R-64, R-71, R-124 (SPEC-020 C-14); (5) interface table R-72 aligned with SPEC-020 v0.2 (`savedContentDigest`, stamps in `onSaved`, parameters of `onPathChanged`, `fileSha256` scope, asset bytes); (6) interrupted project creation completed or cleaned up under the intent log, with `onPathChanged`: R-87, R-89; (7) open documents during category rename, main-folder move and project delete: new **R-118**; (8) assets and blobs needed by preserved unknown data: new **R-119**, R-104, INV-07; (9) thumbnail only from the snapshot's own revision, deterministic: R-15, INV-08; (10) derived names limited to 150 UTF-8 bytes in NFD and composed names checked on both platforms: R-107; (11) image codecs through OS services, no unregistered codec: new **R-120**; (12) RD-1 is not ORCH-40×300: §8 preamble, new **P-22**, **P-23**; (13) first save of a document without a file: new **R-121**. **Added:** §7 rows, §9.11 tests T-47 to T-58, §10.2 check against SPEC-020 v0.2, C-25 to C-27, status notes on C-15 to C-21. **Also applied, from SPEC-020 v0.3 and its review R4** (`reviews/SPEC-020-review-R4.md`): M9/C-22, matching by content digest (R-14, §3.3, R-57, R-72 rows, R-73 item 2); C-20, R-56 calls `onExternalChange` when an open file disappears and is not found again (SPEC-020-R-131); C-21, clean and dirty read through SPEC-020's `isDirty`/`onDirtyChanged` (§4, R-49, R-72 new row; SPEC-020-R-132); m24 (R-73 items 1–2, already finding 4); m25 (`onSaved` and `onPathChanged` only on success, in step 12: R-47, R-72). Requirement numbers are unchanged; new requirements are numbered from R-117 and placed in their sections. **Minor findings remain open** (listed in the review). Status set to **Reviewed (agent)**. |
| 0.4 | 5 Dec 2026 | Consistency revision, session A-XREF-1 (fresh agent) | Changes requested of this spec by other reviews, nothing else: R-31 reserves the `editing` member of `fragment/provenance.json` (content by SPEC-021-R-107, sub-member `link` by SPEC-141-R-55; SPEC-021 review R5 M8, C-21-02; SPEC-141 §20.4). New **R-122**: schema kind names `linkGroup`, `linkPassage`, `linkFollower` and their reference members (SPEC-141-R-82, §20.4); `restoredFrom` is not a reference. R-41 step 12 and R-72: the notifications are posted to the editing context (SPEC-002-R-177; SPEC-002 review R6 M2). R-50: a failed save cancels the close (SPEC-002-R-178; R6 M3). §8: reference machines and statistics now cite SPEC-900 §5.1 and R-51; P-22 and P-23 checked against SPEC-900 v0.2 and unchanged (SPEC-900 review R8 §3.3 item 4). §11: C-16 and C-22 marked resolved (SPEC-001 v0.3), C-20 partly resolved. No targets changed; numbering unchanged apart from the new R-122. Status stays **Reviewed (agent)**: all changes are confined to the cross-reference items assigned to A-XREF-1. |
| 0.5 | 9 Dec 2026 | Combined re-review R16 (fresh agent; OD-904; `reviews/CONSISTENCY-review-R16.md`) | Follow-ups from review R12 of SPEC-012 (§4.4), nothing else: R-08: the ZIP reader takes a profile as a parameter (native, or a foreign profile such as SPEC-012-R-21's), and for data-descriptor entries the header-agreement check compares the central directory with the descriptor (R12 m11, C-12-03); R-114: an optional structured location (flow, bar, staff IDs, offset) beside the text location (R12 m28), and every import ends in one outcome of the shared set defined by SPEC-012-R-28 (R12 §5 S1); new `[confirm]` C-28 (where the outcome set is defined; report storage). Numbering unchanged apart from C-28. Status stays **Reviewed (agent)**: changes confined to the listed follow-ups. |
| 0.6 | 12 Dec 2026 | Consistency revision, session A-XREF-3 (fresh agent; OD-912) | Follow-ups from review R25 of SPEC-001 v0.5 (§4, m3), nothing else: R-25 and its item 1: the last-resolved font records (SPEC-001-R-219) are save stamps (m3); R-25: stale `[confirm]` C-16 closed (SPEC-001-R-007); R-09 table: `score.json` lists applied-style records (SPEC-001-R-146), import records (SPEC-001-R-220) and last-resolved font records; layout parts list bars-per-system ranges, keep-together ranges, width factors (SPEC-001-R-117), staff visibility ranges and system visibility overrides (SPEC-001-R-120), frame height `auto` (SPEC-001-R-124), with the schema default for an omitted frame height left `[confirm]`; R-114: the import appends an import record (SPEC-001-R-220; at most one today, R25 m6); C-28 partly answered; header: depends on SPEC-001 v0.5. Consistency with SPEC-001 v0.5 (OD-912); confined to cross-reference items, status unchanged. |
