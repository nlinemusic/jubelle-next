# SPEC-906: Provenance records and the similarity scan

| Field | Value |
|---|---|
| ID | SPEC-906 |
| Title | Provenance records and the similarity scan: per-unit provenance records in the implementation repository, the session ledger, approved-specification pins and their SHA-256 check, the CI provenance checks, specification-level provenance, and the similarity scan of our code against GPL notation code in an isolated verification environment (scope, reporting, operators, thresholds, triage, remediation, schedule, self-test), with the candidate scanning techniques and tools |
| Status | **Reviewed (agent)** (not yet approved by the owner) |
| Version | 0.3 |
| Date | 5 Dec 2026 (0.1); 6 Dec 2026 (0.2, after review R11); 9 Dec 2026 (0.3, combined re-review R16) |
| Authoring session | A-SPEC-906 (`sessions/2026-12-05-A-SPEC-906-provenance-similarity-scan.prompt.md`), fresh specification agent, environment ENV-A |
| Reviewers | R11 (`sessions/2026-12-06-R11-review-SPEC-906.prompt.md`), fresh agent (ENV-A); review in `reviews/SPEC-906-review-R11.md`. 1 Blocker and 11 Major findings, all applied in 0.2; Minor m5 applied (m8 closed through M9); the other Minor findings open |
| Depends on | `CLEANROOM.md`; `PROVENANCE.md`; `LEGAL_RISKS.md` (LR-01, LR-02, LR-03, LR-04, LR-06, LR-16); `DEPENDENCIES.md` (policy items 1–5); `DECISIONS.md` (D-002, D-005, D-009; DN-34); `architecture/ARCHITECTURE.md` v0.3 (P8, §4.1, ARCH-R-01, ARCH-R-59, ARCH-R-60, §12.2, §15); `architecture/BENCHMARKS-AND-TESTING.md` v0.3 (§2, §4); `ROADMAP.md` v0.3 (§1 items 1 and 7, M01, §7a COM rows); SPEC-000; SPEC-001 v0.2; SPEC-002 v0.2 (R-115 determinism classes, R-121 seeded randomness); SPEC-900 v0.2 (generator JG1, R-18, R-26); SPEC-901 v0.2 (R-01 statuses, R-05, R-13 to R-16, R-115 to R-122, R-133, R-137 item 8, R-138, R-139, R-154, R-160, R-161) |
| Inventory items covered | **Primary:** COM-015 (provenance record for every component: specification, authoring environment, dependencies, licence, history, tests, references; AI involvement and human contributions), COM-048 (similarity scan of new code against GPL notation code), COM-013 (only reviewed-licence dependencies; the register; the check side). **Shared:** COM-049 (release fails if a shipped component lacks a recorded licence; notices generated from the register: the provenance side, §5.6), COM-011 (complete third-party notices: the check side), COM-047 (legal-risk register; no legal conclusion presented as guaranteed: the scan's limits and wording, §5.13), COM-012 (Jubelle Next kept separate from the current Jubelle: the legacy code in the comparison corpus, §5.9), COM-045 (honesty: no invented decisions; a scan that did not run is "not run"), COM-050 (no purchases or sign-ups without the owner: tools, hosting and corpus, §5.15), COM-042 (no copying of copyrighted texts: the licence-notice screen, §5.5). **Regression guard:** BUG-005 (shipped components without their licence notice). |
| Companion documents | SPEC-901 (places the checks in the PR, MILESTONE and RELEASE gates: §5.22, §5.23, R-137 item 8, R-138); `PROVENANCE.md` of both repositories |

---

## 0. Summary for the owner (plain language)

This document says **how anyone (you, a reviewer, a lawyer later) can check that Jubelle Next was built the clean-room way**, and how we look for accidental copying of other programs' code.

1. **Every file in the new program has a "birth certificate"** (a provenance record). It says which approved specification the file implements (identified by a fingerprint of that exact document, so nobody can quietly swap in a different version), which AI session or person wrote it, from which kind of environment, which outside libraries it uses (each one from the licence register), and, for anything produced by a program, how to produce it again. The records are small text files kept next to the code, and an automatic check refuses any change that leaves a file without one.
2. **Every AI session has an entry in a session ledger** with its full instructions, so you can see exactly what each session was told and allowed to read. The coordinator session, which read MuseScore code in the past, can never be recorded as the author of program code.
3. **The approved specifications copied into the program's repository are checked byte for byte** against the fingerprints recorded when they were approved.
4. **The similarity scan** compares our new code with MuseScore's code and other free notation programs' code, to catch the risk that an AI reproduces code it memorised (LR-03). It runs in a **separate, sealed place** that is the only place holding that other code. The people and AI sessions who write specifications or program code never see that code. The scan's report may only say "no match" or "something in *our* file X, lines 120–160, resembles foreign code"; it never shows the foreign code.
5. **If something matches,** the milestone stops. You (or someone you choose) decide what it is. If it is real copying, that part of our code is deleted and **re-written from the specification by a fresh AI session that has seen neither the foreign code nor the flagged code**.
6. **The scan is tested on itself** with practice examples we invent (code that pretends to be "foreign"), so we know it catches what it should, before it is trusted.
7. **No scan proves legal safety.** It can catch copied text, not copied ideas. It is evidence of care, kept for a later professional review.

What we need from you (§10.1): which programs and versions go into the comparison collection, where the sealed environment lives and whether it may cost anything, which scanning tool (if any) to use alongside our own, who operates the sealed environment (a dedicated session, never the one that runs the project), and who looks at a match. You will not need to run anything yourself.

---

## Outline
0. Summary for the owner
1. Scope and non-goals
2. Inputs used
3. Design principles (the reasoning)
4. Concepts and definitions
5. Normative requirements
   - 5.1 Provenance units and coverage
   - 5.2 The provenance record: required fields
   - 5.3 Format and location of records
   - 5.4 The session ledger, environment classes and commit attribution
   - 5.5 Approved-specification pins and the `specs/approved/` check
   - 5.6 Dependencies, licences and notices
   - 5.7 Generated assets, corpus items and goldens
   - 5.8 The CI provenance checks (PV-01 to PV-18)
   - 5.9 The similarity scan: purpose, subject and comparison corpus
   - 5.10 The isolated verification environment and its operators
   - 5.11 Detection lanes, normalisation and thresholds
   - 5.12 What the scan may report
   - 5.13 Triage, disposition and remediation
   - 5.14 Schedule, gate statuses and records
   - 5.15 Self-test and calibration of the scan
   - 5.16 Candidate scanning techniques (from the literature)
   - 5.17 Candidate tools and their licences
   - 5.18 Specification-level provenance (specification repository)
   - 5.19 Additions from review R11 (R-123 to R-134)
6. Invariants
7. Operations and behaviours (procedures, including errors)
8. Performance and quality targets
9. Test obligations
10. Open questions (`[owner]`) and items to confirm (`[confirm]`)
11. Change log
- Appendix A: provenance record schema and an invented example
- Appendix B: scan report schema
- Appendix C: worked example of normalisation and winnowing (invented code)
- Appendix D: traceability

---

## 1. Scope and non-goals

### 1.1 Scope
1. **Implementation repository (`jubelle-next`):** provenance records for every tracked file (modules, tests, test data, generated assets, build and CI files, tools, documentation); the session ledger; the approved-specification pins; the commit-attribution rule; the CI checks that verify all of these; the release-time bill of materials.
2. **Specification repository (`jubelle-next-specs`):** the provenance that specifications already carry (header, sessions, inputs, reviews), stated as requirements, plus a machine-readable ledger that makes the hand-over to `specs/approved/` checkable.
3. **The similarity scan:** its purpose and limits; what is compared; the isolated verification environment; who may operate it; detection lanes, normalisation and thresholds; what the report may contain; triage, disposition and remediation; schedule and gate statuses (SPEC-901-R-138); the scan's self-test.
4. **Candidate techniques and tools,** described from public literature and public project pages, with licences checked against `DEPENDENCIES.md`. **No tool is chosen and no corpus is obtained here** (owner decisions, §10.1).

### 1.2 Non-goals
| Not in this specification | Where |
|---|---|
| The test register, result records, statuses, tiers and gates as such | SPEC-901 (this specification supplies the provenance and scan checks it places in L18, MILESTONE and RELEASE) |
| The corpus manifest fields (SPEC-901-R-117) and corpus admissibility | SPEC-901 §5.19 (this specification only checks that manifest authors appear in the session ledger, PV-09) |
| Which dependencies to adopt; licence facts of each | `DEPENDENCIES.md` (coordinator) |
| `THIRD_PARTY_NOTICES` content and the About box (COM-023) | the commercial-infrastructure specifications (M12); this specification only checks agreement with the register (PV-12) |
| Legal conclusions of any kind | none: `LEGAL_RISKS.md` records questions; nothing here is legal advice (COM-047) |
| Provenance of *musical* data inside scores (e.g. SPEC-001-R-080 "identified by the chord identifier", R-146 applied preset, SPEC-010-R-31 clipboard `provenance.json`) | SPEC-001, SPEC-010, SPEC-021. That is a different meaning of the word; this specification is about the provenance of the program's own files. |
| How the existing `tools/cleanroom_guard.py` works | not seen and not consulted. §5.8 says what the checks must do; whether the current script does it is checked by the conformance suite T-906-01 `[confirm]` C-906-01 |
| A similarity scan of the specification text against foreign *documentation* (manuals) | not required; the hygiene review (SPEC-000 §4) covers specification text. An identifier and comment screen of specification text is offered as a MAY (R-122) |

---

## 2. Inputs used
**Owner's requirements (verbatim files in `inputs/user/`):**
- *Jubelle Next: Begin the Independent Development Process* (1 Dec 2026): §2 (two environments; "If you are uncertain whether a dependency, reference, or piece of material is suitable, flag it before using it"), §9 (every component's record of its originating approved specification, authoring environment, dependencies, licence, implementation history, tests and external references; the register; "Do not use the fact that AI generated code as evidence that the code is automatically owned by us or legally safe"; "Document AI involvement and meaningful human contributions"), §10 (no legal conclusions as guaranteed; no spending or sign-ups without approval), §11 Phase 1 item 10 (provenance documentation structure), §12 (no unclear licences; no purchases).
- *Owner messages (verbatim)*, 1 Dec 2026, 18:18 ("Maintain provenance records…"; "Do not compromise the clean-room separation to save time"; "Do not make destructive, irreversible, financial, licensing, or public-release decisions without my explicit approval").

**Project documents (this repository):** `CLEANROOM.md` (§1 permitted inputs, §2 forbidden inputs, §3 roles, §4 statuses); `PROVENANCE.md` (environment classes ENV-C, ENV-C2, ENV-A, ENV-S, ENV-O; document register; session log with SHA-256 prefixes; human contributions); `LEGAL_RISKS.md` (LR-01, LR-02, LR-03, LR-04, LR-06, LR-16); `DEPENDENCIES.md` (policy; D-01 to D-31; R-01 to R-07); `DECISIONS.md` (D-002, D-005, D-009; DN-04, DN-16, DN-34); `architecture/ARCHITECTURE.md` v0.3 (P8; §4.1 module list; ARCH-R-59; ARCH-R-60; §12.2 pinned dependencies with SHA-256; §13.3 isolated `interchange-mscz`; §15); `architecture/BENCHMARKS-AND-TESTING.md` v0.3 (BT-R-02 to BT-R-06; §4 gate item 3); `ROADMAP.md` v0.3 (§1 items 1 and 7; M01 scope; COM rows of §7a); `reviews/ARCHITECTURE-review-R2.md` (M-6, m-32, m-37: "future reviews should not assert other programs' internal names, even to avoid them"); `FEATURE_INVENTORY.md` (COM items listed in the header); SPEC-000 (§2 required sections, §4 hygiene checks, §5 hand-over); SPEC-001 v0.2, SPEC-002 v0.2 (R-115, R-121, R-185), SPEC-010 v0.3, SPEC-020 v0.3, SPEC-021 v0.3 (where they mention generators or provenance); SPEC-900 v0.2 (§5.3 generator JG1, R-18, R-26); SPEC-901 v0.2 (as listed in the header).

**Public standards and literature (cited by title; restated in our own words):**
- S. Schleimer, D. S. Wilkerson, A. Aiken, "Winnowing: local algorithms for document fingerprinting", Proc. ACM SIGMOD 2003.
- U. Manber, "Finding similar files in a large file system", USENIX Winter 1994.
- A. Z. Broder, "On the resemblance and containment of documents", Compression and Complexity of Sequences 1997.
- R. M. Karp, M. O. Rabin, "Efficient randomized pattern-matching algorithms", IBM Journal of Research and Development 31(2), 1987.
- M. J. Wise, "String similarity via greedy string tiling and running Karp-Rabin matching", Univ. of Sydney technical report, 1993 `[confirm]` exact title and year; L. Prechelt, G. Malpohl, M. Philippsen, "Finding plagiarisms among a set of programs with JPlag", Journal of Universal Computer Science 8(11), 2002.
- B. S. Baker, "On finding duplication and near-duplication in large software systems", Proc. WCRE 1995.
- T. Kamiya, S. Kusumoto, K. Inoue, "CCFinder: a multilinguistic token-based code clone detection system for large scale source code", IEEE TSE 28(7), 2002.
- I. D. Baxter, A. Yahin, L. Moura, M. Sant'Anna, L. Bier, "Clone detection using abstract syntax trees", Proc. ICSM 1998.
- L. Jiang, G. Misherghi, Z. Su, S. Glondu, "DECKARD: scalable and accurate tree-based detection of code clones", Proc. ICSE 2007.
- R. Komondoor, S. Horwitz, "Using slicing to identify duplication in source code", Proc. SAS 2001.
- H. Sajnani, V. Saini, J. Svajlenko, C. K. Roy, C. V. Lopes, "SourcererCC: scaling code clone detection to big code", Proc. ICSE 2016.
- C. K. Roy, J. R. Cordy, R. Koschke, "Comparison and evaluation of code clone detection techniques and tools: a qualitative approach", Science of Computer Programming 74(7), 2009 (clone types 1 to 4).
- S. Bellon, R. Koschke, G. Antoniol, J. Krinke, E. Merlo, "Comparison and evaluation of clone detection tools", IEEE TSE 33(9), 2007.
- C. Ragkhitwetsagul, J. Krinke, D. Clark, "A comparison of code similarity analysers", Empirical Software Engineering 23, 2018 `[confirm]` volume.
- R. Maertens et al., "Discovering and exploring cases of educational source code plagiarism with Dolos", arXiv:2402.10853, 2024 (winnowing over tree-sitter token streams, as the paper describes).
- N. Carlini et al., "Extracting training data from large language models", USENIX Security 2021; N. Carlini et al., "Quantifying memorization across neural language models", ICLR 2023 (why regurgitation of memorised text by a model is a real, measurable risk; LR-03) `[confirm]` citations.
- SPDX Specification (Linux Foundation; version 2.3, and ISO/IEC 5962:2021 for 2.2.1): licence identifiers and expressions, `LicenseRef-` identifiers, and software bills of materials.
- IETF RFC 8259 (JSON); JSON Schema, draft 2020-12; FIPS 180-4 (SHA-256); the git documentation of commit trailers (`git interpret-trailers`).
- Public project pages, read 5 Dec 2026 through the web tool (stored copies): the Dolos repository page (MIT licence; local command-line analysis), the JPlag repository page (GPL-3.0; C++ supported; base-code and old/new options; computed locally), the SCANOSS engine page (GPL-2.0; snippet matching against a knowledge base built locally with its `minr` tool). The PMD and jscpd pages could not be fetched (permission timed out): their licences are `[confirm]` (C-906-10).

**No other sources.** In particular, no notation program's source code, internal names or file-reading code was consulted, and every code example in this specification (Appendix C, Appendix A) is invented for it.

---

## 3. Design principles (the reasoning)

**P1. Evidence, not assurance.** The owner cannot yet afford legal review (BR §10). The records therefore exist so that a later reviewer can *check* the process, not so that we can *claim* anything. Every record states facts (who, when, from what), never conclusions ("clean", "safe", "owned"). This is why R-13 forbids such words in records.

**P2. Records live with what they describe, and one fact has one home.** A record next to its module moves with it and is reviewed in the same change. Facts that already have an owner are referenced, not copied: tests come from the SPEC-901 test register, corpus provenance from the SPEC-901 manifest, licence facts from `DEPENDENCIES.md`, pinned archive hashes from the build's lock file. Duplicated facts drift; references can be checked.

**P3. Hashes bind versions.** A specification is cited by ID, version **and** SHA-256 (FIPS 180-4), so a reader can prove which text was implemented, and a later edit to a copy is detected. The same holds for prompts, dependencies and generated assets.

**P4. Checks are mechanical and fail closed.** A missing or unreadable record is a failure, not a warning; an unrun scan is "not run", never "no match" (SPEC-901-R-01, R-138).

**P5. The comparison corpus is radioactive.** The scan must compare our code with code we must never read. Only an isolated environment may hold it, operated only by someone who writes neither specifications nor code; its output is reduced, by a validator inside the environment, to locations in *our* code. Anyone who does see foreign text is recorded and kept away from re-writing that area (the taint register). This follows the classic clean-room separation between the people who examine the original and the people who write the new work, applied here to a verification step.

**P6. Remediation never passes through a contaminated mind.** If our code matches foreign code, the fix is a deletion and a re-write from the specification by a fresh agent who has seen neither the foreign text nor the flagged region. Editing the flagged region "until the scanner is quiet" is forbidden: it would launder, not remove, the copied expression.

**P7. The scanner must prove it works without ever touching foreign code in its tests.** Its self-test uses invented "foreign" code with planted copies, transformations, near-misses and independent re-implementations, plus a canary in every real run.

**P8. Lean and owner-controlled.** No tool, hosting or corpus is chosen here; nothing costs money without the owner (BR §10, §12; SPEC-901-R-160). The provenance checks run in the PR tier in seconds; the scan runs only at milestone and release gates (and optionally more often, if the owner wants it).

---

## 4. Concepts and definitions
| Term | Meaning |
|---|---|
| **Implementation repository** | `jubelle-next`. Written "the repository" below unless stated otherwise. |
| **Specification repository** | `jubelle-next-specs` (this repository). |
| **Tracked file** | a file under version control in the repository at a given commit. |
| **Provenance unit** | a set of tracked files that share one provenance: a module (§4.1 of ARCH, e.g. `model`), a test suite of a module, a tool, a data set, a generated asset, the build system, CI configuration, or documentation. Every tracked file belongs to exactly one unit (R-02). |
| **Unit kind** | one of `module`, `test`, `tool`, `build`, `ci`, `data`, `corpus`, `golden`, `generated`, `third-party-pin`, `doc`, `process`, `provenance` (Table 1). |
| **Provenance record** | the machine-readable description of one unit (§5.2, Appendix A). |
| **Session** | one AI agent session or one human working period that produced or reviewed files, with a stable **session ID** (e.g. `A3`, `R5`, `I-M01-007`) recorded in the session ledger. |
| **Session ledger** | the machine-readable list of sessions (§5.4): ID, environment class, role, prompt file and its SHA-256, permitted inputs, dates, commits, reported model, taint entries. |
| **Environment class** | the authoring environment as `PROVENANCE.md` defines it (ENV-C, ENV-C2, ENV-A, ENV-S, ENV-O), plus the classes this specification proposes for the implementation side: **ENV-I** (fresh implementation agent) and **ENV-V** (verification-environment operator), §5.4 `[confirm]` C-906-02. |
| **Spec pin** | the triple (specification ID, version, SHA-256 of the exact file) plus its status at pinning, the specification-repository commit it came from, and the implementation-repository commit that added the copy to `specs/approved/` (§5.5). |
| **Register ID** | a `DEPENDENCIES.md` entry ID (`D-nn`) for a third-party component. |
| **Lock file** | the build's list of pinned third-party archives with URL, version and SHA-256 (ARCH §12.2). Its exact name is the build specification's choice; called `deps.lock` below `[confirm]` C-906-03. |
| **Generated asset** | a file (committed or regenerated on demand) produced by a program: C2 documents (generator JG1 and seed), goldens, tables generated from public standards (e.g. SMuFL metadata, LR-06), code generated from schemas, `THIRD_PARTY_NOTICES`, the provenance report. |
| **Comparison corpus (the corpus, in §5.9–§5.15)** | the collection of foreign source code the scan compares against: MuseScore and other GPL-family notation code, and the legacy Jubelle/Stavelle code (§5.9). Not to be confused with the *test* corpus of SPEC-901 (tiers C1–C7). |
| **Subject snapshot** | the exact tree of *our* files that a scan examines: a commit of the implementation repository (and, optionally, of the specification repository), exported as an archive with its SHA-256. |
| **Verification environment (VE)** | the isolated environment that alone holds the comparison corpus and runs the scan (§5.10). |
| **Operator** | the session or person who runs the VE. Writes neither specifications nor code (ARCH-R-60). |
| **Lane** | one detection method of the scan (§5.11): L-TOK (normalised-token fingerprints), L-TXT (verbatim comments and string literals), L-ID (distinctive identifiers), L-HASH (whole-file hashes), L-AST (optional, syntax-tree similarity). |
| **Candidate** | a region of our code that a lane reports above its threshold, before triage. |
| **Finding** | a candidate after triage, with a class F0 to F3 and a disposition (§5.13). |
| **Commons filter** | the set of fingerprints that are not evidence of copying because they come from public standards, registered shared third-party code, or language idioms (§5.11). |
| **Taint register** | the record of who has seen which foreign text (or which flagged region of ours), so they are excluded from re-writing or reviewing that area (§5.13). |
| **Calibration corpus** | invented "foreign" code and planted copies used only to test the scan (§5.15). Never contains real foreign code. |
| **Canary** | a planted pair (an invented file in a copy of the subject snapshot, its twin in a copy of the corpus) that every real run must detect, proving that the comparison actually happened (§5.15). |
| **Clone types** | as in Roy, Cordy and Koschke 2009: **type 1** identical except whitespace, layout and comments; **type 2** also renamed identifiers, literals or types; **type 3** also statements added, removed or changed; **type 4** same computation written differently. |

**Table 1. Unit kinds**
| Kind | Examples | Implements a spec? | Special fields |
|---|---|---|---|
| `module` | `core`, `model`, `persist`, `app-ui-<toolkit>` (ARCH §4.1) | yes (≥ 1 pin) | requirement IDs implemented |
| `test` | a module's test sources | yes (the pins of the specs whose requirements it tests) | test IDs come from the SPEC-901 register |
| `tool` | `jubelle-cli` test parts, the provenance checker, the scanner, the generator JG1, golden printers | yes, where a spec defines it (e.g. SPEC-900 for JG1, this spec for the checker and the scanner); else `process` reference | |
| `build`, `ci` | CMake files, presets, CI workflow files | ARCH §12.2, SPEC-901 §5.22 | |
| `data` | schemas, message catalogues, templates (product assets) | yes | origin and licence of the content |
| `corpus` | SPEC-901 C3 to C7 items | via SPEC-901 | **the SPEC-901-R-117 manifest entry is the record** (R-45) |
| `golden` | SPEC-901 goldens | via SPEC-901 | **the SPEC-901 golden metadata is the record** (INV-03; R-46) |
| `generated` | tables from SMuFL metadata, code from schemas, `THIRD_PARTY_NOTICES` | yes | generator, version, inputs with hashes, seed (R-43) |
| `third-party-pin` | an entry of the lock file (sources are fetched, not committed) | no | register ID, version, URL, SHA-256 (R-35) |
| `doc` | README, developer notes, user documentation sources | optional | |
| `process` | `PROVENANCE.md`, `specs/approved/*`, licence files of our own | no | written by the coordinator (ENV-C/ENV-C2 allowed) |
| `provenance` | the records, the ledger, scan reports, the taint register | no | |

---

## 5. Normative requirements

### 5.1 Provenance units and coverage
*Covers COM-015; BR §9; ARCH-R-59 ("every module … and every build target"); the task's "every module, test, data file and generated asset".*

**SPEC-906-R-01 Full coverage.** Every tracked file of the implementation repository MUST belong to a provenance unit that has a provenance record. This includes source and header files, test sources, scripts and tools, build and CI configuration, schemas, data files, product assets (templates, icons, message catalogues), committed generated files, documentation, and the provenance files themselves (kind `provenance`). *Reasoning:* ARCH-R-59 names modules and build targets; the owner's brief says "every new component"; a file outside every unit is exactly where unrecorded material could enter, so coverage is checked per file, not per module.

**SPEC-906-R-02 Exactly one unit per file.** Each tracked file MUST be claimed by exactly one unit. A unit claims files by its **scope**: its directory and the path patterns of §5.3; a file listed explicitly in a record's `files` overrides a directory claim. Two claims of equal specificity on one file are an error (PV-01).

**SPEC-906-R-03 Stable unit IDs.** Unit IDs MUST be stable and never reused (like specification numbers, SPEC-000 §1). Proposed form: `U-<area>-<name>` (e.g. `U-mod-model`, `U-test-model`, `U-tool-jg1`, `U-gen-smufl-tables`). A renamed or moved unit keeps its ID; a split unit gets new IDs and each new record names the old ID in `derived_from`.

**SPEC-906-R-04 Nothing is exempt by default.** The only files outside R-01 are those not tracked (build outputs, caches, the C1 private files of SPEC-901-R-121, which must never be tracked). There is no "ignore list" for tracked files. Third-party source code is never committed (ARCH §12.2: archives are fetched and verified by SHA-256); if the owner ever allows vendored third-party sources, each vendored tree is a unit of kind `third-party-pin` with its own record and its licence file kept beside it `[owner]` Q-906-07.

### 5.2 The provenance record: required fields
*Covers COM-015 item by item (specification, environment, dependencies, licence, history, tests, references; AI involvement and human contributions); ARCH-R-59; BR §9; LR-01.*

**SPEC-906-R-05 Identity fields.** Every record MUST contain: `schema` (the record-schema version, R-18); `unit` (ID, R-03); `kind` (Table 1); `title` (plain words); `scope` (directory and path patterns, R-16); `files` (explicit file list where the scope alone is not enough); `build_targets` (the build targets the unit produces, for `module`, `tool` and `test`); and `derived_from` (earlier unit IDs, if split or merged).

**SPEC-906-R-06 Originating specifications.** Records of kinds `module`, `test`, `tool`, `data` and `generated` MUST contain `implements`: a non-empty list of **spec pins**, each giving the specification ID, version and the SHA-256 of the pinned copy (exactly as in `provenance/specs.json`, R-29), and, for each pin, the requirement IDs the unit implements or tests (`requirements`: `SPEC-NNN-R-xx`, `SPEC-NNN-INV-xx`, `ARCH-R-xx`, and so on, as SPEC-901 §4 defines requirement IDs). A unit that implements a whole specification MAY say `"requirements": "all"` only if the specification is wholly assigned to it; otherwise IDs are listed. For `build` and `ci` units, `implements` cites the architecture or SPEC-901 sections they follow. *Reasoning:* BR §9's "originating approved specification" needs to be precise enough that a reviewer can open the exact text; the SHA-256 makes the citation tamper-evident.

**SPEC-906-R-07 Status at implementation.** Each pin MUST record the specification's status when the unit was first implemented against it (`Reviewed (agent)` or `Approved (owner)`), and whether implementation began under DN-03 (provisional until the owner approves). When the owner later approves a pinned version, the record is not edited by hand; the status comes from `provenance/specs.json` and the report shows both (R-19).

**SPEC-906-R-08 Implementation history.** Every record MUST contain `history`: an append-only list of entries, one per session that wrote, changed or reviewed files of the unit, each with:
1. `session` (an ID in the session ledger, R-20);
2. `env` (the session's environment class, copied from the ledger and checked against it);
3. `role` (`author`, `reviser`, `reviewer`, `rewriter` (R-91), `generator-run`, `owner-decision`);
4. `commits` (full commit hashes in this repository, or a first..last range with a count);
5. `dates` (first and last, UTC);
6. `ai_involvement` (`ai-authored`, `ai-assisted` (a human wrote, an AI suggested), `human-authored`, `generated-by-tool`);
7. `human_contribution` (free text, may be empty): the owner's or another human's meaningful contribution, stated factually with a reference (e.g. "owner chose 'tied at the middle of the bar' (DN-30), which this code implements"; "owner reviewed and approved the record on 2027-01-12");
8. `spec_pins_used` (which pins the session worked from).

*Reasoning:* BR §9 asks for "implementation history" and for "AI involvement and meaningful human contributions" to be documented; LR-01 makes human authorship evidence valuable. Recording it per session, with commits, lets a reviewer reconstruct who did what without trusting prose.

**SPEC-906-R-09 Dependencies.** Records of kinds `module`, `tool` and `test` MUST contain `dependencies`: the third-party components the unit's build targets link, include, load at run time or execute at build time, each as a **register ID** (`D-nn`) with the lock-file entry name. Dependencies on our own units are listed in `uses_units` (and must agree with the build graph, PV-07). The pinned version and SHA-256 are **not** repeated here: they live in the lock file (P2).

**SPEC-906-R-10 Licence.** Every record MUST contain `licence` as an SPDX licence expression (SPDX specification, licence expressions). Our own code and data use one identifier, proposed `LicenseRef-JubelleNext-Proprietary`, defined once in `provenance/licences.json` with the text of the notice the owner chooses `[owner]` Q-906-08. Third-party pins use the SPDX identifier recorded in `DEPENDENCIES.md` for the pinned version. A data unit whose content has its own licence (an OFL font, CC0 data, SMuFL metadata under the W3C FSA, LR-06) records that licence, not ours.

**SPEC-906-R-11 Tests.** A record MAY list `tests` (test IDs). The authoritative link between tests and units is the SPEC-901 test register (SPEC-901-R-13: each test's owning module and requirement IDs). The provenance report (R-19) MUST show, for every unit, the tests that the register maps to it and their latest results per platform (SPEC-901-R-16). If a record lists tests, PV-10 checks that the list equals the register's. *Reasoning:* one home per fact (P2).

**SPEC-906-R-12 External references.** Every record MUST contain `references`: the public standards, literature and public library documentation the unit's authors used **beyond** the pinned specifications (title, edition or version, and URL with retrieval date where it is a web page), or the explicit value `"none beyond the pinned specifications"`. References the pinned specifications already cite need not be repeated, but MAY be. A reference to anything on the `CLEANROOM.md` §2 forbidden list is an error that PV-05 cannot detect by itself (it is free text); reviewers check it (SPEC-000 §4), and PV-11 flags URLs whose host is a source-code host of a notation project on the deny-list of R-60 `[confirm]` C-906-04.

**SPEC-906-R-13 No claims.** Records, the ledger, scan reports and the provenance report MUST state facts only. They MUST NOT state or imply that code is owned, original, non-infringing, legally safe, "clean" or "cleared", or that a scan result is a clearance (BR §9: "Do not use the fact that AI generated code as evidence that the code is automatically owned by us or legally safe"; COM-047; LR-01). PV-13 flags such wording in the free-text fields against a short list of phrases; the list is a heuristic aid, not a guarantee.

**SPEC-906-R-14 What the authors were allowed to read.** The permitted inputs of each authoring session are recorded once, in the session ledger (R-20, item 6), by reference to the stored prompt; records do not repeat them. A session that, during its work, read anything outside its permitted inputs MUST say so in its hand-back report, and the coordinator records it in the ledger as an **input deviation** with its date and what was read; PV-05 reports every unit with a history entry from a session that has a deviation, so that the deviation is reviewed (as LR-04's screening deviation was recorded). Who reviews a deviation and which outcomes let the check pass is set by R-131 *(0.2, review R11 M6)*.

### 5.3 Format and location of records
*Covers ARCH-R-59 ("machine-readable"); P2.*

**SPEC-906-R-15 Format.** Records, the ledger and the pins MUST be **JSON** (RFC 8259), UTF-8 without a byte-order mark, LF line endings, with a canonical layout: object keys in a fixed order defined by the schema (and alphabetical for keys the schema does not order), two-space indentation, one array element per line for lists of commits, files and requirement IDs. A formatter MUST exist and PV-02 MUST fail on any file not in canonical form. *Reasoning:* JSON is read by the Python standard library (the guard is a Python script) and by our C++ stack (nlohmann/json, D-06); it has no implicit typing surprises (unlike YAML); a canonical layout makes reviews and diffs readable. JSON has no comments, so every record has a `notes` field.

**SPEC-906-R-16 Where records live.** A unit's record MUST be a file named `PROVENANCE.json` at the root directory of the unit's scope (e.g. `engine/model/PROVENANCE.json`). A directory holding several small units (e.g. `tools/`) MAY instead hold one `PROVENANCE.json` whose top level is a list of records, each with explicit `files`. *Reasoning:* the record moves with the code and is reviewed in the same change (P2).

**SPEC-906-R-17 Repository-level provenance files.** The repository MUST hold a `provenance/` directory with:
| File | Content | Written by |
|---|---|---|
| `provenance/specs.json` | the spec pins (R-29) | coordinator only |
| `provenance/sessions.json` | the session ledger (R-20) | coordinator only |
| `provenance/prompts/` | the stored prompts of implementation sessions (R-23); specification-session prompts stay in the specification repository and are referenced by path and hash | coordinator only |
| `provenance/licences.json` | our own licence identifiers and notice texts (R-10) | coordinator, from the owner's decision |
| `provenance/taint.json` | the taint register (R-89) | coordinator, from the operator's records |
| `provenance/scan/` | redacted scan reports and finding dispositions (R-80, R-87) | coordinator, from the operator's reports |
| `provenance/schema/` | the JSON Schemas of every file above and of `PROVENANCE.json` | an ENV-I session implementing this specification |
| `provenance/REPORT.md` | the generated human-readable report, committed part (R-19) | the report generator only |
| `provenance/handbacks/` | stored hand-backs of authoring sessions with file manifests and URL lists (R-128, R-129) *(0.2, R11)* | coordinator, verbatim from each session |
| `provenance/corrections.json` | correction entries (R-130) *(0.2, R11)* | coordinator, with a named reviewer |
| `provenance/deny-list.json` | the deny-list of foreign source locations (R-60) *(0.2, R11)* | coordinator |

The implementation repository's `PROVENANCE.md` (already in place, SPEC-000 §5) MUST stay consistent with `specs.json` and `sessions.json`: either it is generated from them, or PV-03 checks that every SHA-256 it lists equals the pin `[confirm]` C-906-05 (the coordinator chooses; the existing file has not been seen by this author).

**SPEC-906-R-18 Schemas and versioning.** Every provenance file MUST validate against its JSON Schema (draft 2020-12). The schema version is `major.minor`: a new optional field is a minor change; a new required field or a changed meaning is a major change and comes with a migration script that updates every record in one reviewed change. The checker MUST refuse records with a major version it does not know.

**SPEC-906-R-19 The generated report.** A generator MUST produce `provenance/REPORT.md` (and, on request, the same content as JSON) from the records, the ledger, the pins, the test register and the latest result records: per unit, its specifications (with current status), history (sessions, environments, AI involvement, human contributions), dependencies with licences, tests with latest results per platform, references and open scan findings. *(0.2, review R11 M8)* The report has two parts: the **committed part** (`provenance/REPORT.md`) holds only facts derived from committed files (records, ledger, pins, test register, `provenance/scan/` records, `findings.json`); the **run part** (latest test results per platform, the current gate's scan status) is generated by each CI run as an artefact of that run, never committed. It is regenerated by CI and never edited by hand; PV-14 fails when the committed part differs from a fresh generation from the same commit. The report opens with the R-13 statement: "This report records facts about how each part was made. It is not a legal opinion and does not claim ownership or freedom from infringement."

### 5.4 The session ledger, environment classes and commit attribution
*Covers BR §9 ("authoring environment"; AI involvement); CLEANROOM §3; PROVENANCE.md environment table; LR-01, LR-02, LR-04; ARCH-R-60 (operators).*

**SPEC-906-R-20 Ledger entries.** `provenance/sessions.json` MUST hold one entry per session that wrote, reviewed or generated anything in the repository, or operated the VE, with:
1. `id` (stable; the specification repository's session IDs, e.g. `A3`, `R7`, are reused unchanged for specification sessions, so both repositories agree);
2. `env` (environment class, R-21);
3. `role` (`spec-author`, `spec-reviewer`, `screening`, `implementer`, `code-reviewer`, `coordinator`, `operator`, `owner`, `rewriter`);
4. `dates` (start, end, interruptions and resumptions, as the specification repository already records them);
5. `prompt` (path and SHA-256 of the full prompt as given, including any launch note; for ENV-O, the reference to the owner's message or decision record);
6. `permitted_inputs` (a short list copied from the prompt's clean-room limits, e.g. "approved specs in `specs/approved/`; `DEPENDENCIES.md`; public documentation of registered dependencies");
7. `platform_session` (the AI service's own session identifier or URL, where known), `model` (the model name and version as the service reports it, where known) and `service_terms` (the version or date of the AI service's terms in effect, where known, for LR-02) `[confirm]` C-906-06 whether these are obtainable for each session;
8. `commits` (the commits it authored, filled in by the coordinator when it commits on the session's behalf);
9. `deviations` (R-14) and `taint` (references into the taint register, R-89);
10. `hand_back` (path and SHA-256 of the session's final report, where stored).

**SPEC-906-R-21 Environment classes.** The ledger MUST use `PROVENANCE.md`'s classes unchanged (ENV-C, ENV-C2, ENV-A, ENV-S, ENV-O) and MUST add, by a process change the coordinator makes in both repositories' `PROVENANCE.md` `[confirm]` C-906-02:
- **ENV-I, fresh implementation agent:** a new AI session with no inherited context, whose prompt permits only the approved specifications (`specs/approved/`), the implementation repository, `DEPENDENCIES.md`, and the public documentation and source of *registered* dependencies (needed to use them); never the specification repository's drafts, never the legacy repositories, never the comparison corpus or the VE.
- **ENV-V, verification-environment operator:** a session (or person) that operates the VE (§5.10). It holds the comparison corpus and writes only scan reports, finding records and taint entries. It MUST NOT write or review specifications, code, tests, corpus items or prompts for authoring sessions (other than the templated rewrite request of R-92). *(0.2, review R11 B1)* An ENV-V operator is a **dedicated** session or person (R-124): a session that commissions other sessions or writes their prompts MUST NOT act as ENV-V, and an AI operator works only in a separate AI-service context (R-123). ARCH-R-60's example ("for example the coordinator") is met in substance: ENV-V is excluded from authorship exactly as the coordinator classes are.
- Further human contributors, if any (e.g. a hired developer or a reviewer), get a class when the owner decides it `[owner]` Q-906-09.

**SPEC-906-R-22 Who may author what.** The checks MUST enforce Table 2 from the ledger and the history entries.

**Table 2. Permitted roles by environment class** (✓ allowed; ✗ forbidden; PV-05 fails on ✗)
| Unit kind ↓ / class → | ENV-C, ENV-C2 | ENV-A | ENV-S | ENV-I | ENV-V | ENV-O |
|---|---|---|---|---|---|---|
| `module`, `test`, `tool`, `data`, `generated` (author, reviser, rewriter) | ✗ | ✗ `[confirm]` C-906-07 | ✗ | ✓ | ✗ | ✓ (rare; recorded) |
| `corpus` C3–C7 items (author) | ✗ | ✓ (SPEC-901-R-115 item 1 allows specification agents) | ✗ | ✓ | ✗ | ✓ (C1 never committed) |
| code review of the above (reviewer) | ✗ | ✓ | ✗ | ✓ | ✗ | ✓ |
| `build`, `ci` | ✗ | ✗ | ✗ | ✓ | ✗ | ✓ |
| `process`, `provenance` (ledger, pins, scan records) | ✓ | ✗ | ✗ | ✗ (except schemas and the report generator, which are `tool` units) | scan records only, through the coordinator | ✓ |
| `doc` | ✓ for process documents only | ✓ | ✗ | ✓ | ✗ | ✓ |
| `generator-run` (running a registered generator) | ✓ (it writes no content; the generator's output is fixed by its seed) | ✓ | ✗ | ✓ | ✗ | ✓ |

*Reasoning:* the coordinator classes read MuseScore source in the past (LR-04) and are kept out of authorship everywhere, as `CLEANROOM.md` §3 already does for specifications; ENV-V holds the corpus and is kept out for the same reason. Whether a specification agent (ENV-A) may also write implementation code is not settled by any document I have seen; the conservative default above keeps the two sides apart, which also keeps "implementation from the specification only" checkable `[confirm]` C-906-07.

**SPEC-906-R-23 Stored prompts.** Every ENV-I session's full prompt (including launch notes and resumption notes) MUST be stored in `provenance/prompts/` before the session's first commit is merged, and its SHA-256 recorded in the ledger. A prompt is never edited after use; a correction is a new note file, hashed and listed. *(0.2, review R11 M1, M5, B1)* Prompts written by a coordinator class follow the content rule of R-125; every authoring prompt includes the deny-list (R-60), the web-access rules of R-129 and the context rule of R-123.

**SPEC-906-R-24 Commit attribution.** Every commit in the implementation repository after the **provenance baseline** (the first commit at which PV-01 to PV-18 are enforced; recorded in `provenance/specs.json` as `baseline_commit`) MUST carry one or more git trailers `Jubelle-Session: <ledger ID>` naming the session(s) that authored its content. A commit made by the coordinator on an agent's behalf names the agent's session in `Jubelle-Session` and the coordinator's own session in `Jubelle-Committed-By: <ledger ID>`, and MUST match the agent's hand-back manifest byte for byte (R-128). Other trailers (for example an AI service's own session URL) MAY be present and are informational. Commits before the baseline are described by a one-time **baseline entry** in the ledger listing them with their sessions, written by the coordinator and reviewed `[confirm]` C-906-08.

**SPEC-906-R-25 History follows commits.** For every commit after the baseline, every unit with a changed file MUST have a history entry for each session named in the commit's `Jubelle-Session` trailers, listing that commit (PV-06). A tool (`provenance record-commit`, or equivalent) SHOULD append these entries automatically before commit, so that agents never hand-edit history; the check verifies the result, whatever produced it.

**SPEC-906-R-26 Human contributions.** The owner's decisions, approvals, reviews and hands-on results that shape a unit MUST be recorded as ENV-O ledger entries (with the `DECISIONS.md` ID, the owner's message reference or the checklist result reference) and referenced from the unit's history (`role: owner-decision`). Where a human (the owner or anyone else) writes or edits code or data, the commit carries their ledger ID and the history entry says `human-authored`. *Reasoning:* LR-01; BR §9.

**SPEC-906-R-27 Ledger integrity.** The ledger is append-only in substance: entries are added; existing entries change only to add commits, end dates, deviations, taint references or hand-back references. PV-05 fails if an entry's `id`, `env`, `role` or `prompt.sha256` changes after the entry's first commit. A mistake in such a field, or in a commit's trailers, is corrected only by a correction entry (R-130), never by editing.

### 5.5 Approved-specification pins and the `specs/approved/` check
*Covers SPEC-000 §5 (copy and record SHA-256); CLEANROOM §4; SPEC-901-R-15 (b); ARCH-R-59 ("cites a SPEC not in Reviewed (agent) or Approved (owner) status").*

**SPEC-906-R-28 Pins file.** `provenance/specs.json` MUST list every specification copy present in `specs/approved/` (now or in the past) with: `id`; `version`; `title`; `file` (path in `specs/approved/`); `sha256` of the file's bytes; `status` at copy time; `status_history` (each later status change with date and its record: `DECISIONS.md` ID or review file); `source` (the specification repository's commit hash at which the copied file has those exact bytes, and the specification repository's path); `copied_in` (the implementation-repository commit that added the copy); `copied_by` (ledger ID of the coordinator session); `superseded_by` (if any); and `reviewed_version` with the revisions since that review (R-134) *(0.2, review R11 M11)*.

**SPEC-906-R-29 Byte-identical copies.** A copy in `specs/approved/` MUST be byte-identical to the specification-repository file at the recorded `source` commit; no line-ending conversion, no re-formatting. The repository's attributes MUST mark `specs/approved/` as binary-safe for line endings (no automatic conversion) `[confirm]` C-906-09.

**SPEC-906-R-30 Hash check.** PV-03 MUST recompute the SHA-256 of every file in `specs/approved/` and fail when: a file has no pin; a pin's file is missing at its `copied_in` commit; the bytes differ from the pin; two pins claim the same ID and version with different hashes; a pin's status is not `Reviewed (agent)` or `Approved (owner)` (or `Superseded`, kept for history). PV-03 also applies R-134 (pinned version later than the last reviewed version).

**SPEC-906-R-31 Old versions stay checkable.** When a newer version of a specification is copied in, the older copy MAY be removed from the working tree, but its pin stays, and PV-03 MUST still be able to verify it from git history at its `copied_in` commit. Records may cite only pins that PV-03 can verify.

**SPEC-906-R-32 Citing only what is pinned.** PV-04 MUST fail when a record cites a specification (ID, version, SHA-256) that is not in `specs.json` or whose status at the unit's first implementation commit was not `Reviewed (agent)` or `Approved (owner)`; and when a requirement ID cited in a record (R-06) or in the test register does not occur in the pinned copy's text (the same check as SPEC-901-R-15 (b)). Requirement IDs are recognised by the patterns of SPEC-901 §4.

**SPEC-906-R-33 Stale pins.** When a unit cites a pin that is not the newest version of that specification in `specs.json`, PV-04 MUST report a **stale pin** with the list of requirement IDs added, removed or changed between the two versions (by comparing the text of each requirement in the two pinned copies). At PR tier a stale pin is a warning; at MILESTONE and RELEASE tier it is a failure unless the unit has a history entry of role `reviewer` against the newer pin stating that the differences were checked, or the unit is re-pinned. *Reasoning:* implementation may legitimately lag a revision for a short time, but a milestone must not certify code against superseded text without a recorded check.

**SPEC-906-R-34 Agreement with the specification repository.** At every MILESTONE and RELEASE gate, the coordinator (or a CI job with read access to both repositories) MUST check that each pin's `source` commit exists in the specification repository, that the file at that commit has the pinned SHA-256, and that the specification repository's records (R-117) list the same version and status. A disagreement blocks the gate. The result is recorded in `provenance/scan/` with the gate's other records.

### 5.6 Dependencies, licences and notices
*Covers COM-013, COM-049, COM-011 (check side), BUG-005 (guard); `DEPENDENCIES.md` policy items 1–5; ARCH §12.2; BENCH-T §4 item 3 ("dependency licences verified, including transitive components").*

**SPEC-906-R-35 Lock and register agree.** Every entry of the lock file MUST name a register ID; every register ID named by a record MUST have a lock entry (or be an OS component, a toolchain, or a build-time tool installed outside the lock, which the register marks as such); and the lock's version and SHA-256 for each entry MUST equal what the register records as the pinned version (PV-07).

**SPEC-906-R-36 Only admitted components.** PV-07 MUST fail when a unit's build targets use a component whose register status is not `Adopted` (licence file verified for the pinned version, `DEPENDENCIES.md` status key), or whose licence class requires the owner's approval (LGPL, MPL-2.0, commercial, anything that costs money; policy item 2) without a `DECISIONS.md` approval reference in the register entry, or whose licence class is not allowed (policy item 3). A `Candidate` may be fetched and built in a LOCAL experiment, never merged.

**SPEC-906-R-37 Undeclared dependencies.** PV-07 MUST derive the components actually used from the build graph (link libraries, include directories outside the repository, fetched archives, and run-time-loaded libraries named in our code) and fail when one is used by a unit whose record does not list it, or when a record lists one the build graph does not use. Our-unit dependencies (`uses_units`) are checked the same way against the build graph, which also catches layering errors already covered by ARCH-R-01.

**SPEC-906-R-38 Transitive components.** For every adopted dependency, the register entry (or a file it references) MUST list the third-party components bundled *inside* it (sub-libraries, vendored code, fonts, data), each with its own licence identifier and licence-file location in the pinned archive; PV-07 fails at RELEASE when a shipped dependency lacks this list. *Reasoning:* BUG-005 (a component shipped without its notice) arose from something inside a larger package; BENCH-T §4 item 3 asks for transitive licences.

**SPEC-906-R-39 Notices from the register.** `THIRD_PARTY_NOTICES` (whatever its final form, M12) MUST be a generated asset (R-43) produced from the register, the lock and the transitive lists; PV-12 fails at RELEASE when a component linked into any shipped binary has no notice entry, or when the notices contain an entry for a component not shipped (COM-049, COM-011).

**SPEC-906-R-40 Bill of materials.** Every Testing or Stable release build MUST produce a software bill of materials in the SPDX format (SPDX 2.3 or a later version the owner's tools accept `[confirm]` C-906-11), listing every shipped file with its SHA-256, the unit that produced it, that unit's licence expression, and every third-party component with its version, SHA-256, licence and register ID. It is stored with the release records; it contains no source code.

**SPEC-906-R-41 Foreign licence and copyright text in our files.** PV-11 MUST scan every tracked file outside the third-party notice files, licence files of registered components and the specification copies, and fail when it finds:
1. an SPDX licence identifier other than ours or one recorded for that unit (e.g. a GPL identifier in one of our source files);
2. recognisable licence-grant text of a copyleft licence (phrases characteristic of the GNU licences' notices, such as "under the terms of the GNU General Public License");
3. a copyright line naming any holder other than the owner's chosen notice (R-10), except in files of kind `data` whose recorded licence names that holder (e.g. an OFL font's own copyright);
4. a URL on the deny-list of R-60 (source-code hosts of notation projects), in code or records.

*(0.2, review R11 M7)* Items 2 and 4 do not apply to units of kind `process` and `provenance` (process documents, the deny-list file itself, stored prompts, which quote the deny-list as part of their clean-room limits, and records that discuss licence policy). Those files are examined instead by the similarity scan (R-55, as amended) and, for prompts, by PV-17 (R-125).
*Reasoning:* copied code often carries its notice with it; this is a cheap, public-text check that runs at every PR without any foreign code (the phrases are from public licence texts, permitted inputs). It complements, and never replaces, the scan.

### 5.7 Generated assets, corpus items and goldens
*Covers the task's "generated assets with their generator and seed"; SPEC-002-R-121 (seeded randomness); SPEC-900 R-25, R-26 (JG1, versioned); SPEC-901-R-117 (manifest), INV-03 (golden provenance); BENCH-T §2.3; LR-06.*

**SPEC-906-R-42 Generators are units.** Every program that produces a generated asset (the JG1 score generator, golden printers, table generators, schema-to-code generators, the notices generator, the report generator) MUST itself be a unit of kind `tool` with a record, and MUST have a version that changes whenever its output for an existing input changes (as SPEC-900-R-26 requires for JG1).

**SPEC-906-R-43 Generated-asset fields.** Every generated asset (committed, or regenerated on demand and cached by hash) MUST have a record (kind `generated`), or an entry in a `generated` list inside its generator's record, with:
1. `generator` (unit ID) and `generator_version` (e.g. `JG1`), and the commit of the generator's code used;
2. `inputs`: every input file with its SHA-256 (for tables generated from a public standard: the standard's title, version, the URL it was obtained from, the retrieval date, the SHA-256 of the obtained file and its licence, e.g. the SMuFL metadata under the W3C FSA, LR-06);
3. `parameters` (the full parameter set) and `seed` (for any pseudo-random generation, as SPEC-002-R-121 requires);
4. `command` (the exact command that regenerates it, from a clean checkout);
5. `output_sha256` (of the canonical output, where the output is D1-deterministic, SPEC-002-R-115) or `determinism: D2|D3` with the comparison rule (SPEC-901-R-158) where it is not;
6. `committed: true|false`.

**SPEC-906-R-44 Regeneration check.** PV-08 MUST regenerate every committed generated asset whose generation takes under 60 seconds at PR tier, and every other one at NIGHTLY tier, and fail when the output (in canonical form) differs from `output_sha256`, or when a committed generated file has been edited by hand (its bytes differ from what its recorded command produces). C2 documents that are not committed are regenerated and hashed at NIGHTLY, and a mismatch with the frozen counts and hashes of SPEC-900-R-21 is a failure.

**SPEC-906-R-45 Corpus items.** For test-corpus items (SPEC-901 tiers C3 to C7), the SPEC-901-R-117 **manifest entry is the provenance record**; no second record is written. PV-09 checks that every corpus file is covered by a complete manifest entry (delegating the field rules to SPEC-901), that the authoring session it names is in the ledger with a class allowed by Table 2, and that the session's permitted inputs include no forbidden source (SPEC-901-R-116), as far as the stored prompt shows.

**SPEC-906-R-46 Goldens.** For goldens, the SPEC-901 golden metadata (kind, format version, corpus item version, blessing commit, change note; SPEC-901-INV-03) is the provenance record; PV-09 checks it is present and that the blessing commit carries a `Jubelle-Session` trailer naming a ledger session.

**SPEC-906-R-47 Non-code assets made by AI or people.** Images, icons, artwork, example texts, help text and similar assets MUST record how they were made: authored by a person (who; ENV-O or another class), generated by a tool (R-43), or generated by an AI model (the session, the prompt reference and the model as reported). An asset taken from outside (a photograph, an icon set, a font) is a third-party component and goes through the register (R-36). *Reasoning:* the owner's brief requires "Jubelle's own installer artwork" (COM-036) and documentation of AI involvement (BR §9); assets are as exposed to provenance questions as code.

### 5.8 The CI provenance checks (PV-01 to PV-18)
*Covers ARCH-R-59 ("CI MUST fail when …"); SPEC-901-R-137 item 8 (which places these checks in L18 at PR); SPEC-901-R-15; SPEC-901-R-01 (statuses).*

**SPEC-906-R-48 The checks.** The provenance checker MUST implement the checks in Table 3. Each check produces a SPEC-901 result record (SPEC-901-R-03) with its own test ID (`T-906-PV-nn`), so that "provenance complete" is a claim backed by run IDs (SPEC-901-R-162). The checker is the existing `tools/cleanroom_guard.py` or its successor; this specification defines **what** each check must establish, not how any present script does it.

**Table 3. Provenance checks**
| ID | Check | Fails when | Tier |
|---|---|---|---|
| PV-01 | **Coverage** (R-01, R-02, R-04) | a tracked file is in no unit, or in two units of equal specificity | PR |
| PV-02 | **Well-formed** (R-05, R-15, R-18) | a provenance file is not valid UTF-8 JSON, does not validate against its schema, has an unknown major version, or is not in canonical layout | PR |
| PV-03 | **Approved copies** (R-28 to R-31, R-134) | a `specs/approved/` file has no pin, differs from its SHA-256, or a pin cannot be verified from history; a pin's status is not allowed; `PROVENANCE.md` disagrees with `specs.json` (R-17); a pinned version later than its last reviewed version (R-134) | PR (R-134: warning); MILESTONE and RELEASE (R-134: failure unless allowed by R-134) |
| PV-04 | **Spec citations** (R-06, R-07, R-32, R-33) | a record of kind `module`, `test`, `tool`, `data` or `generated` has no pin; a cited pin is not in `specs.json`; a cited requirement ID is absent from the pinned text; a stale pin without a recorded check (MILESTONE, RELEASE) | PR (stale pins: warning); MILESTONE and RELEASE (stale pins: failure) |
| PV-05 | **Sessions and classes** (R-08, R-14, R-20 to R-23, R-26, R-27) | a history entry names a session not in the ledger; the entry's class differs from the ledger's; a role is forbidden by Table 2; a stored prompt is missing or its hash differs; a ledger entry's fixed fields changed (other than by a correction entry, R-130); a unit has history from a session with an input deviation not yet reviewed under R-131; a session with a taint entry for a unit appears in a history entry of that unit dated **after** the taint entry (R-89, R-126, INV-06); a rewriter or step-4 reviewer is not fresh (R-126) | PR |
| PV-06 | **Commit attribution** (R-24, R-25, R-130) | a commit after the baseline lacks a `Jubelle-Session` trailer naming a ledger session and has no correction entry (R-130); a changed unit lacks the matching history entry; a commit attributed to ENV-C, ENV-C2 or ENV-V changes a file of a kind Table 2 forbids to that class | PR (the commits of the change); MILESTONE and RELEASE (the whole history since the baseline) |
| PV-07 | **Dependencies** (R-09, R-35 to R-38) | lock and register disagree; a used component is not `Adopted` or lacks a required approval; the build graph and the records disagree; transitive lists missing (RELEASE) | PR; RELEASE for transitive lists |
| PV-08 | **Generated assets** (R-42 to R-44) | a generated asset lacks generator, version, inputs, seed or command; regeneration differs; a generated file was edited by hand | PR (fast ones); NIGHTLY (all) |
| PV-09 | **Corpus and goldens** (R-45, R-46) | a corpus item or golden lacks its SPEC-901 metadata or names a session not in the ledger or of a forbidden class | PR |
| PV-10 | **Tests** (R-11) | a record's optional test list disagrees with the register; a test's owning module has no record | PR |
| PV-11 | **Foreign licence and copyright text; deny-listed URLs** (R-12, R-41) | as R-41 (items 2 and 4 not applied to `process` and `provenance` units) | PR |
| PV-12 | **Notices** (R-39) | a shipped component lacks a notice, or a notice names an unshipped component | RELEASE (and MILESTONE from M12) |
| PV-13 | **No claims** (R-13) | a free-text field contains a phrase from the claims list | PR |
| PV-14 | **Report current** (R-19) | the committed part of the report (`provenance/REPORT.md`) differs from a fresh generation from the same commit | PR |
| PV-15 | **Bill of materials** (R-40) | the release build has no SBOM, or the SBOM disagrees with the records, the lock or the shipped files' hashes | RELEASE |
| PV-16 | **Scan status** (§5.14) | the gate's similarity-scan record for this exact commit is missing, `not run`, `error`, or `matches under review` | MILESTONE, RELEASE |
| PV-17 | **Prompt content** (R-125) *(0.2, review R11 M1)* | a stored prompt written by a coordinator class contains code-like content (a code block, or lines the code heuristic of R-125 flags) without a recorded non-design review | PR |
| PV-18 | **Hand-backs** (R-128, R-129) *(0.2, review R11 M4, M5)* | an authoring session's commit has no stored hand-back; a commit with `Jubelle-Committed-By` changes files or bytes other than those its hand-back manifest lists; a hand-back lacks its URL list, or lists a URL on the deny-list | PR |

**SPEC-906-R-49 Fail closed.** A check that cannot complete (a file unreadable, git history unavailable, a schema missing) MUST report `error`, which blocks the gate like `failed` (SPEC-901-R-01). No check has a "warn only" mode except the stale-pin rule of R-33 at PR tier.

**SPEC-906-R-50 Plain messages.** Every failure MUST name the file, the unit, the rule (PV-nn and the SPEC-906-R number) and, where it can, the fix in one sentence (e.g. "`engine/model/tuplet.cpp` is not covered by any PROVENANCE.json; add it to the `model` unit's scope or create a unit").

**SPEC-906-R-51 No waivers.** There MUST be no switch, environment variable or annotation that disables a PV check for a file, unit or commit. A check that is wrong is fixed by a reviewed change to the checker (its own unit, with tests, R-52), never bypassed. *Reasoning:* SPEC-901's rule that tests are never weakened (COM-045) applies with special force to the clean-room checks.

**SPEC-906-R-52 The checker is tested.** The checker MUST be a `tool` unit with a conformance suite (T-906-01): a fixture repository, built by the test, containing one planted fault per failure condition of Table 3 and one fully valid unit of every kind; every planted fault must be reported by the right check with the right file, and the valid fixture must pass. The suite runs at PR whenever the checker, the schemas or this specification's pin change.

**SPEC-906-R-53 Speed.** PV-01 to PV-07, PV-09 to PV-11, PV-13, PV-14, PV-17 and PV-18 together MUST finish within the target of §8 (T-PV), so that they never become a reason to skip the PR tier.

### 5.9 The similarity scan: purpose, subject and comparison corpus
*Covers COM-048; LR-03; ARCH-R-60; COM-012 (legacy code in the corpus); COM-047 (limits).*

**SPEC-906-R-54 Purpose and limits.** The scan MUST look for regions of our code that reproduce foreign code **textually**: clone types 1, 2 and 3 (Roy, Cordy and Koschke 2009). It is a check against an AI model reproducing memorised code (LR-03; Carlini et al. 2021 and 2023 show that language models can emit memorised training text verbatim), and against accidental import of legacy material. It cannot detect type-4 similarity (the same computation written differently), copied *structure* or *algorithms* expressed in new text, or copying from sources outside the corpus. Every report, the provenance report and every progress message that mentions it MUST state, in words to this effect: "The similarity scan looks for copied code text. It cannot detect copied ideas or code from outside its comparison collection, and it is not a legal clearance." (COM-047; R-13).

**SPEC-906-R-55 Subject.** Each gate's scan MUST examine every tracked text file of the implementation repository at the gate's exact commit (the subject snapshot), of every unit kind, including tests, tools, build files, scripts, data files (XML, JSON, text) and committed generated assets, with these exceptions only: the copies in `specs/approved/` (specification text, see R-122); the provenance files (§5.3) **other than** the stored prompts in `provenance/prompts/`; binary files, which go only to lane L-HASH. *(0.2, review R11 M1)* Stored prompts and units of kind `process` are part of the subject and are examined by every lane that applies to their content (L-TXT and L-ID always; L-TOK and L-HASH on any code they contain), because prompts are the channel through which coordinator-class sessions reach implementation sessions. *Reasoning:* reproduced code can hide in tests and scripts as easily as in modules; test data could mirror another program's test files (SPEC-901-R-161).

**SPEC-906-R-56 Comparison corpus: groups.** The comparison corpus MUST be organised in groups, each item labelled with its group:
| Group | Content | Status |
|---|---|---|
| **G1** | MuseScore source code: the public source releases of its versions (which versions: `[owner]` Q-906-03; proposal: the last release of each major version from the first publicly released source to the newest, plus the main development line on the day the corpus is built) | required by ARCH-R-60 |
| **G2** | the legacy Jubelle/Stavelle code: the legacy repository's application source, the frozen `engine/next` branch, `jubelle_engine/`, all `legacy/*` branches, and the legacy AI-generated implementation notes (the material `CLEANROOM.md` §2 forbids) | proposed: it is the foreign material closest to our domain and to our own team's history, and the most likely to be reproduced by a session that has been exposed to it; needs the owner's approval to copy it into the VE `[owner]` Q-906-03; its scope and handling are set by R-132 *(0.2, review R11 M9)* |
| **G3** | other notation programs whose source is published under a GPL-family licence (GPL, LGPL, AGPL), as the owner chooses. Candidates named only by project, from public knowledge, each licence `[confirm]` before inclusion: LilyPond, Frescobaldi, Denemo, Rosegarden, Canorus, MusE (its score editor), Verovio (reported as LGPL), abcm2ps | `[owner]` Q-906-03 |
| **G4** | optional: GPL-family audio and MIDI code that a notation program's playback might resemble (for example FluidSynth, reported as LGPL-2.1+, D-18), relevant once our own sampler exists (ARCH §5.9) | `[owner]` Q-906-03 |
The composition is recorded per **corpus version** (R-58). *Reasoning:* ARCH-R-60 names "MuseScore and other GPL notation code"; G2 is added because `CLEANROOM.md` §2 forbids it for the same reasons and because an earlier session of this project worked on it.

**SPEC-906-R-57 Vendored components inside the corpus.** Foreign projects often include third-party libraries in their trees. The operator MUST label each such sub-tree inside a corpus item with its own licence family (as declared in its licence file), so that a match against, say, a permissive library that we also use under the register can be classified as F1 (R-84) rather than mistaken for reproduction of the notation program.

**SPEC-906-R-58 Corpus manifest (inside the VE).** The operator MUST keep, inside the VE, a corpus manifest: for each item, the project, version or commit, the official public URL it came from, the retrieval date, the SHA-256 of the obtained archive, the declared licence, the group, and the labelled vendored sub-trees. Each change makes a new **corpus version** (`CV-nnn`). Only these leave the VE: the corpus version ID, the SHA-256 of the manifest, and the list of projects and versions per group (project names and version numbers are public facts and reveal no code).

**SPEC-906-R-59 Obtaining the corpus.** The corpus MUST be obtained **only by the operator, inside the VE**, only from the projects' official public distribution points (or, for G2, from the legacy repository with the owner's approval), and only after the owner has approved the VE's location and the corpus composition (`[owner]` Q-906-02, Q-906-03; COM-050). No corpus file, extract, listing of foreign file names, or derived index MAY ever be placed in the specification repository, the implementation repository, an authoring session's workspace, CI, or any shared storage. *This specification obtains nothing* (task rule).

**SPEC-906-R-60 Deny-list of foreign source locations.** The coordinator MUST keep, in the implementation repository, a deny-list of host and path prefixes of the public source repositories and source download locations of the corpus projects (names and addresses only, no content). It is used by PV-11 (R-41 item 4) and by the review of `references` (R-12), and MUST be given to every authoring session as part of its clean-room limits ("never open these") *(0.2, review R11 M5: was SHOULD)*. The deny-list file is a unit of kind `provenance` (R-41's exception).

### 5.10 The isolated verification environment and its operators
*Covers ARCH-R-60 ("the only place holding the comparison corpus"; "operated only by a session or person that writes neither specifications nor implementation code"); CLEANROOM §3; P5.*

**SPEC-906-R-61 Isolation properties.** The VE MUST have all of the following properties, whatever its form:
1. **Exclusive storage:** the corpus, the corpus manifest, the fingerprint indexes and the VE log live only on storage that no ENV-A, ENV-S or ENV-I session and no CI runner of either repository can read or mount.
2. **No write path into the repositories:** the VE holds no credentials that can push to either repository or write to their CI; its only output is the validated report file (R-80), which the operator hands to the coordinator, who commits it.
3. **Inbound subject only by commit:** our code enters the VE as an archive (or bundle) of the subject commit, whose SHA-256 the run records.
4. **Network:** outbound network access only during recorded set-up windows (to obtain the corpus and pinned tools); during a scan, none `[confirm]` C-906-12 whether the chosen hosting can enforce this; if not, the run records that it could not. The only exception is an AI operator's connection to its AI service in its separate context, if the owner accepts it (R-123, R-112, Q-906-13) *(0.2, review R11 B1)*.
5. **Pinned tools:** every tool in the VE is installed from a pinned version with its SHA-256 recorded in the VE log and registered in `DEPENDENCIES.md` with the note "verification environment only, not shipped" (R-113).
6. **No authoring:** no specification, code, test or corpus item is written in the VE.
7. **Separate sessions:** an AI session that has operated the VE (its conversation may contain foreign text) MUST NOT later be used, resumed or summarised into any authoring, reviewing or coordinating session; its transcript is not shared with any; and it runs in a separate AI-service context with no memory or conversation search shared with any other session (R-123) *(0.2, review R11 B1)*.

**SPEC-906-R-62 Forms the VE may take (informative).** Options, each `[owner]` Q-906-02 for location, access and cost (none is chosen here): (a) a virtual machine on a computer the owner controls, used only for this; (b) a separate cloud workspace with its own storage, used only by ENV-V sessions; (c) a private corpus repository readable only by ENV-V credentials, cloned only into (a) or (b). A cloud workspace or private repository may involve sign-up or cost (COM-050; SPEC-901-R-160). *(0.2, review R11 M10)* Whatever the form, the owner does not run commands (SPEC-901-R-156; FB §U): the set-up and every run are done by the ENV-V operator, and the owner's part is limited to decisions and approvals (Q-906-01 to Q-906-03, Q-906-13) and, for option (a), written permission for an operator agent to work on the owner's computer, recorded in `DECISIONS.md` (as SPEC-901-R-156 (B)). Each option, when proposed to the owner, MUST state who does the work, what the owner must do, and any cost.

**SPEC-906-R-63 Operators.** The VE MUST be operated only by an ENV-V session or person (R-21), recorded in the ledger before its first run. An operator MUST NOT, before or after operating, author or review specifications, code, tests, corpus items or authoring prompts (other than the templated rewrite request, R-92). A session that has been an operator is permanently barred from ENV-A and ENV-I roles (PV-05 enforces it through the ledger). *(0.2, review R11 B1)* A coordinator session that commissions sessions or writes prompts MUST NOT operate the VE (R-124); the operator is a dedicated ENV-V session or person, working in a separate AI-service context if it is an AI session (R-123).

**SPEC-906-R-64 Operator conduct.** The operator MUST NOT copy, quote, paraphrase, summarise or describe any foreign text, foreign file name, foreign identifier or foreign structure outside the VE, in any medium (reports, commit messages, `PROGRESS.md`, messages to the owner or to agents, prompts). The operator's plain-language explanation of a finding to the owner (R-86) uses only the report's fields and the fixed reason vocabulary (Appendix B).

**SPEC-906-R-65 The owner and other humans in the VE.** The owner (or a person the owner names) MAY look at foreign text inside the VE to decide a finding (R-86). Each such viewing MUST be recorded in the taint register (R-89) for the units concerned; the viewer MUST NOT then write or review code for those units, nor describe what was seen to an authoring session. *Reasoning:* the owner writes requirements, not code, so this rarely limits the owner; recording it keeps the evidence honest.

**SPEC-906-R-66 The scanner software.** Any scanner code we write (R-114) MUST be written by ENV-I sessions from this specification, **without access to the corpus or the VE** (it needs only the algorithms of §5.16), tested with the calibration corpus (§5.15), pinned by commit and SHA-256, and installed in the VE by the operator. Third-party scanning tools follow R-113.

**SPEC-906-R-67 VE log.** The operator MUST log, inside the VE, every set-up window and every run: run ID, date and time (UTC), operator ledger ID, subject commit and snapshot SHA-256, corpus version, tool versions and hashes, parameters, commons-filter version, calibration version, canary result, duration, outcome, the report's SHA-256, and every look at foreign text (who, which finding). A summary of each run (the report itself) leaves the VE; the log stays.

**SPEC-906-R-68 Retention.** Each corpus version used by a gate run, the VE log and the fingerprint indexes MUST be kept at least until the owner decides otherwise (they are the evidence of what a gate was compared with), and deleted only with the owner's recorded approval (BR §12: no irreversible actions without approval) `[owner]` Q-906-10.

### 5.11 Detection lanes, normalisation and thresholds
*Covers the task's "thresholds"; P7; the techniques of §5.16.*

**SPEC-906-R-69 Lanes.** A scan run MUST use the lanes L-TOK, L-TXT and L-HASH on every subject file they apply to; SHOULD use L-ID; and MAY use L-AST (SHOULD at RELEASE gates once a tool for it is adopted). A run that skipped a required lane for any in-scope file reports that file as skipped, and the run's status is `not run` (R-97) unless the skip is for a recorded technical reason that the owner accepted for that gate.

**SPEC-906-R-70 Normalisation for L-TOK.** Source is tokenised per language (C and C++ including preprocessor lines, Python, CMake, shell and batch scripts, JSON, XML; other languages by a generic tokenizer). Then: whitespace, line layout and comments are removed (comments go to L-TXT); every identifier becomes the class token `ID`, every numeric literal `NUM`, every string literal `STR`, every character literal `CHR`; keywords, operators and punctuation stay as they are; macros are **not** expanded (so the result does not depend on a build configuration). Every token keeps its file, line and column **in its own source**, so a match maps back to exact lines of our file. *Reasoning:* this makes the lane insensitive to renaming and reformatting (clone type 2), which is what an adapting model or a careless copier changes first (Prechelt et al. 2002; Kamiya et al. 2002).

**SPEC-906-R-71 Fingerprints for L-TOK.** Fingerprints are hashes of every k-gram of consecutive normalised tokens, selected by **winnowing** (Schleimer, Wilkerson and Aiken 2003) with window w = t − k + 1, where k is the noise threshold (shorter shared runs are ignored) and t is the guarantee threshold (every shared run of at least t tokens is detected). Proposed parameters, to be confirmed by calibration (R-109): **k = 20 tokens, t = 40 tokens** (about 4 to 8 lines of typical C++). The hash function is any fixed 64-bit hash (a rolling Karp–Rabin hash is the classic choice) with a fixed seed recorded in the run.

**SPEC-906-R-72 Candidate rule for L-TOK.** After the commons filter (R-76), a region of one of our files is a **candidate** when either:
1. **region size:** matched fingerprints shared with one corpus file cover at least **R_min = 60 normalised tokens** of our file within a span where gaps between matched k-grams are at most **g = 12 tokens** (this tolerates small edits: type 3); or
2. **containment:** for a file of ours of at least 200 normalised tokens, at least **30 %** of its fingerprints occur in one corpus file (Broder 1997's containment measure).
All three numbers are proposals `[confirm]` by calibration (R-109) and the false-positive measurement of §8.

**SPEC-906-R-73 L-TXT: comments and strings.** Comments and string literals are compared as text after lower-casing and collapsing whitespace. A candidate is any comment or string run of at least **8 words or 50 characters** shared verbatim (after normalisation) with the corpus, not in the commons filter. *Reasoning:* comments are discarded by L-TOK, yet a copied comment is among the strongest signs of copying, and models reproduce comments with code.

**SPEC-906-R-74 L-HASH: exact files and lines.** (a) Whole-file SHA-256 after normalising line endings and trailing whitespace, for text and binary files; (b) runs of at least **6 consecutive non-trivial lines** identical after whitespace normalisation (a line is non-trivial when it has at least 3 tokens and is not only braces, brackets or a preprocessor guard). This lane also covers data files (for example a test MusicXML file identical to one in a foreign project's tests, SPEC-901-R-161).

**SPEC-906-R-75 L-ID: distinctive identifiers (SHOULD).** Identifiers of our code are split into sub-words (case changes, underscores, digits). An identifier is **distinctive** when it has at least 3 sub-words or at least 16 characters, is not in the commons vocabulary (C++ and Python standard library names, names from the APIs of registered dependencies, element and attribute names of MusicXML, SMuFL glyph and class names, MIDI terms, and the vocabulary of our approved specifications), and occurs in at most 5 files of the corpus. A file of ours sharing at least **3 distinct distinctive identifiers** with one corpus file is a candidate, located at the lines of those identifiers. Proposed values `[confirm]` by calibration. *Reasoning:* a model that reproduces a design from memory may reproduce its names even when it rewrites the code; but music has a shared vocabulary ("TimeSignature" is a term of art), hence the commons vocabulary and the "distinctive" rule. L-ID candidates are expected to be mostly F0, so they are triaged in the VE and leave it only when classed F2 or F3 (R-79).

**SPEC-906-R-76 Commons filter.** Fingerprints, comment runs, lines and identifiers that are not evidence of copying MUST be removed before candidates are formed, using a versioned **commons filter** built inside the VE only from: (a) the sources of our registered third-party dependencies at their pinned versions; (b) public standards and their examples (MusicXML 4.0, SMuFL metadata, MIDI specifications) and the texts of public licences; (c) a boilerplate list written by an ENV-I session from general programming knowledge (include guards, trivial accessors, common loop shapes); (d) the commons vocabulary of R-75; (e) *(0.2, review R11 M9)* text the owner wrote in `inputs/` and the text of the approved specifications, so that user-visible wording the owner specified (menu labels, messages, which the legacy program may also contain) is recognised as owner-specified (reason `owner-specified-text`). Items MUST NOT be added to the filter to silence a particular finding; each addition records which of (a) to (e) justifies it. A new filter version requires recalibration (R-109).

**SPEC-906-R-77 Parameters are fixed per run and changed only with evidence.** Every run records k, t, w, R_min, g, the containment threshold, the L-TXT, L-HASH and L-ID thresholds and the hash seed. A parameter change MUST be made only through recalibration showing that §8's recall targets still hold, recorded in the VE log and in the next report. A parameter MUST NOT be changed during a gate to make that gate pass; a change takes effect from the next gate, and the gate in progress uses the earlier calibrated values.

**SPEC-906-R-78 L-AST (MAY).** If adopted, the AST lane parses both sides with an error-tolerant parser, and compares subtrees by hashing normalised subtrees (Baxter et al. 1998) or by characteristic vectors with locality-sensitive hashing (Jiang et al. 2007), reporting regions of at least the size R_min covers in L-TOK. It adds sensitivity to type-3 clones with reordered or inserted statements; its parser for C++ will be imperfect (templates, macros), so it supplements L-TOK and never replaces it.

### 5.12 What the scan may report
*Covers ARCH-R-60 ("reports only match / no-match with locations in our code, never the matched foreign text"); P5.*

**SPEC-906-R-79 Report content.** The only artefact that leaves the VE for a run is the **report** (Appendix B), containing exactly: the run ID; the subject commit and snapshot SHA-256; the corpus version, its manifest SHA-256 and its list of projects and versions per group; tool versions and SHA-256s; all parameters; the commons-filter and calibration versions with the calibration's date and result; the canary result; the files examined and skipped per lane, with skip reasons from a fixed list; counts of candidates per lane and per class; and, for every candidate that is **pending** or classed **F2** or **F3**, a finding entry with: finding ID, our file path, our line range at the subject commit, lane, size (tokens or lines), similarity measure (containment percentage or matched-token count), the corpus **group** (G1 to G4) and the triage state. Candidates classed F0 or F1 leave only as counts per lane and class (their locations stay in the VE log).

**SPEC-906-R-80 Forbidden content and the validator.** The report MUST NOT contain foreign text, foreign file names or paths, foreign identifiers, foreign line numbers, foreign project-internal structure, hashes of foreign regions, or free text. A **report validator** inside the VE MUST check every report before it leaves: the JSON Schema with no additional properties; every string field matches its pattern or enumeration; every path exists in the subject snapshot; every line range lies within that file; reason codes come from the fixed vocabulary. A report that fails validation MUST NOT leave the VE; the run's status is `error` until a valid report is produced. *Reasoning:* the validator, not the operator's care, guarantees the boundary (P5); a schema with no free text leaves nowhere for foreign text to hide.

**SPEC-906-R-81 Why the group label is allowed.** The corpus group (G1 to G4) is included because it matters to triage and to a later legal assessment (MuseScore code, legacy code, another program) and reveals no text: the project lists per group are public facts. The owner MAY decide to drop it `[owner]` Q-906-04.

**SPEC-906-R-82 One-way hand-over.** The operator hands the validated report to the coordinator, who commits it unchanged to `provenance/scan/<gate>/<run-id>.json`; its SHA-256 MUST equal the one in the VE log (checked at the next run, which reports the previous report's hash).

**SPEC-906-R-83 Leaks are incidents.** If foreign text, or anything R-80 forbids, reaches any place outside the VE (by a tool fault or a human or agent mistake), the coordinator MUST: stop distribution of it; record who and what received it in the taint register (R-89), marking those sessions tainted for the units concerned; remove it from the working tree of the repository it reached (git history is **not** rewritten without the owner's approval, BR §12; the owner decides `[owner]` Q-906-11); record the incident in `LEGAL_RISKS.md` under LR-03; and check, by re-scan, any unit the tainted sessions wrote after the leak.

### 5.13 Triage, disposition and remediation
*Covers ARCH-R-60 ("A match blocks the milestone until a human reviews it"); the task's "what happens to a match"; P6.*

**SPEC-906-R-84 Classes.** Every candidate MUST end in one class:
| Class | Meaning | Examples (invented) |
|---|---|---|
| **F0** not evidence | coincidence, idiom, or text derived from the same public standard | a loop over the seven diatonic steps; a table of MIDI controller numbers taken from the MIDI specification |
| **F1** shared lawful component | the same registered third-party component, used under its licence, appears inside a corpus item (R-57) | a copy of a permissive XML parser's API usage boilerplate |
| **F2** probable reproduction | type 1–3 similarity not explained by F0 or F1 | a 90-token region with matching structure and renamed variables |
| **F3** reproduction | the same, beyond reasonable doubt (e.g. a copied comment with matching code, or a long type-1 region) | — |
Until classed, a candidate is **pending**.

**SPEC-906-R-85 First triage in the VE.** The operator examines each candidate inside the VE (both sides), proposes a class and a reason code from the fixed vocabulary (Appendix B), and records it in the VE log.

**SPEC-906-R-86 The deciding human.** The human review that ARCH-R-60 requires is the **owner's** decision by default, or the decision of a person the owner names `[owner]` Q-906-05. The operator presents, in plain language and from the report's fields and reason codes only: the location in our code, the lane, the size and similarity, the group, and the proposed class. The owner MAY decide F0 and F1 proposals as one batch per gate, and MUST decide F2 and F3 proposals one by one. The owner MAY view the two sides in the VE (R-65). A finding stays `pending` (blocking) until decided.

**SPEC-906-R-87 Finding records.** Every decided finding MUST be recorded in `provenance/scan/findings.json`: finding ID, run ID, our location (path, line range, commit), lane, group, class, decider (ledger ID), date, reason code, and for F2 and F3 the remediation reference (deletion commit, rewrite session, re-scan run ID) and closure date. No foreign content (R-80).

**SPEC-906-R-88 Remediation of F2 and F3.** An F2 or F3 finding MUST be remediated by these steps, in order:
1. **Quarantine:** the finding is open; PV-16 blocks every MILESTONE and RELEASE gate; no release may contain the region.
2. **Deletion:** the smallest enclosing complete syntactic unit (at least the whole function, class or data block containing the region, at most the file) is deleted in a commit made by a tool given the finding's location, or by an untainted ENV-I session; the commit names the finding ID. If deletion breaks the build, the remaining code is left with the minimal declarations needed for the rewrite's interface, and failing tests are recorded as failing (never weakened, COM-045).
3. **Rewrite from the specification:** a **fresh** ENV-I session (role `rewriter`; freshness as defined and checked by R-126) that has never seen the foreign text, the flagged region or the deleted text writes the replacement from the unit's spec pins and requirement IDs, against the remaining interfaces and the existing tests. It works from a checkout **without history** (for example a shallow clone at the deletion commit), so the deleted text is not at hand, and its prompt is the template of R-92.
4. **Review:** an untainted reviewer session, fresh by R-126, reviews the rewrite against the specification.
5. **Re-scan:** the rewritten unit is scanned with all lanes; the finding is closed only when the new code yields no candidate above threshold at the same place, or every candidate there is decided F0 or F1.
*Reasoning:* editing a flagged region until the scanner stops reporting it would keep the copied expression in a disguised form; deletion and a fresh rewrite from the specification is the only remedy that removes the copied expression rather than hiding it (P6).

**SPEC-906-R-89 Taint register.** `provenance/taint.json` MUST record every exposure: who (ledger ID or person), what (finding IDs, units, regions), how (`viewed-foreign-text`, `viewed-flagged-region`, `received-leak`, `authored-flagged-region`), and when. `viewed-flagged-region` entries are also created automatically by R-126 for every session with history on the unit while the region existed *(0.2, review R11 M2)*. PV-05 MUST fail when a tainted session or person appears in a later history entry of an affected unit as author, reviser, rewriter or reviewer. The **original author session** of an F2 or F3 region is recorded as `authored-flagged-region`: the text came from its memory, so it may not rewrite or review that unit.

**SPEC-906-R-90 Look-back.** For every F3, and whenever one authoring session has two or more F2 findings, the coordinator MUST commission a look-back: every unit with history from that session is scanned again with the guarantee threshold lowered by a quarter (t × 0.75, R_min × 0.75) and the results triaged as usual; the session's stored prompt and hand-back are checked for input deviations; and the incident is noted under LR-03 in `LEGAL_RISKS.md`.

**SPEC-906-R-91 The rewriter role.** A `rewriter` history entry MUST cite the finding ID. PV-05 checks that the rewriter's ledger entry is ENV-I, that it has no taint entry for the unit, and that its prompt matches the template (R-92).

**SPEC-906-R-92 Templated rewrite request.** The prompt for a rewrite session MUST be the stored template (kept in `provenance/prompts/templates/`, written by an ENV-I session as part of the scanner tooling) with only these fields filled: unit ID; files and line range removed (at the deletion commit); spec pins and requirement IDs to satisfy; the names and signatures of the interfaces the remaining code expects (taken from the remaining code by a tool); the test IDs that must pass. PV-05 MUST compare the stored prompt with the template and fail if anything else differs. *Reasoning:* the coordinator may have operated the VE and seen the foreign text; a fixed template stops any description of it from slipping into the prompt.

**SPEC-906-R-93 No silent edits to flagged regions.** While a finding is open, a change to the flagged region by any route other than R-88 MUST cause the finding to remain open, and the next scan treats the changed region as a new pending candidate in addition to the open finding.

**SPEC-906-R-94 Dismissals persist only while the code is unchanged.** An F0 or F1 decision MAY be remembered inside the VE (by finding ID and the fingerprints of our region) so that the same unchanged region is not re-triaged at the next gate; the memory expires when the region's text changes, when the corpus version changes the matched side, or when the parameters change. Remembered dismissals are counted in the report.

**SPEC-906-R-95 Matches found outside the scan.** A suspected reproduction reported by any other route (a reviewer's remark, a user, a later tool) MUST be entered as a pending finding and handled as F2 until decided.

### 5.14 Schedule, gate statuses and records
*Covers ARCH-R-60 (before each milestone is marked "built and tested", before every release; built and validated in M01 before the first engine code is merged); BENCH-T §4 item 3; ROADMAP §1 item 7; SPEC-901-R-05, R-133, R-138.*

**SPEC-906-R-96 When the scan runs.**
1. **M01 validation:** the scanner, the VE and the calibration (§5.15) MUST be in place and the calibration MUST have passed **before the first engine code is merged** (ARCH-R-60; ROADMAP M01). If the owner has not yet decided Q-906-01 to Q-906-03, this condition cannot be met, and the coordinator MUST report it to the owner as a blocker of engine merges rather than relax it.
2. **MILESTONE gate:** a full scan of the gate commit, at each milestone's "built and tested" point.
3. **RELEASE gate:** a full scan of the release commit, before every Testing or Stable release.
4. **Optional interim scans** (SHOULD, if the owner accepts the time and any cost `[owner]` Q-906-06): after the first merge of each new module, or at a fixed interval, so that a reproduction is caught before much code depends on it. Interim scans MAY examine only changed files; gate scans MUST be full.
Gate scans MUST NOT reuse results from another commit (SPEC-901-R-05).

**SPEC-906-R-97 Statuses.** Each gate's scan result MUST be one of the three statuses of SPEC-901-R-138, defined precisely:
- **"no match"**: a run on this exact commit completed; the canary was detected; the index-integrity and self-recall checks passed (R-127); the calibration in force passed and matches the run's tool, parameters and filter versions; every in-scope file was examined by every required lane; and every candidate is decided F0 or F1 (or there were none).
- **"matches under review"**: the run completed as above, but at least one candidate is pending, or at least one F2 or F3 finding is not yet closed by R-88.
- **"not run"**: anything else: no run for this commit; a run that ended in `error` (including a failed validation, R-80, or a missed canary, R-106); an expired or mismatched calibration; a required lane skipped (R-69); a failed index-integrity or corpus self-recall check (R-127) *(0.2, review R11 M3)*.
In SPEC-901 result-record terms, the gate's scan test (`T-906-SCAN`) is `passed` for "no match", `failed` for "matches under review", and `not run` or `error` for "not run".

**SPEC-906-R-98 Gate rule.** A milestone or release MUST NOT be reported "built and tested" or released unless its scan status is "no match" (SPEC-901-R-138; BENCH-T §4 item 3). PV-16 enforces this from the committed report and findings.

**SPEC-906-R-99 Records outward.** Each gate keeps, in `provenance/scan/<gate>/`: the report(s), the findings decided at that gate, the calibration summary in force, and a one-line status. Progress reports cite the run ID (SPEC-901-R-162) and include the limits sentence of R-54.

**SPEC-906-R-100 Specifications agreement at gates.** The R-34 check (pins against the specification repository) runs with the scan at every MILESTONE and RELEASE gate, and its result is recorded with the scan's.

**SPEC-906-R-101 Timeliness.** A gate scan SHOULD start within 2 working days of the gate commit being fixed, and the operator's first triage SHOULD be complete within 2 further working days, so that the owner's decisions are the only open wait (measured, §8).

### 5.15 Self-test and calibration of the scan
*Covers the task's "planted known matches in a test corpus we author, never foreign code"; P7; SPEC-901-R-161 (no recreation of other programs' material).*

**SPEC-906-R-102 Calibration corpus, authored by us.** The scan MUST be calibrated on a **calibration corpus** that is entirely invented: one or more "pseudo-foreign" code bases written from scratch for this purpose by ENV-I (or ENV-A) sessions, in the languages of R-70, of realistic size and style (proposal: at least 20,000 lines in total, at least 60 % C++; staged by R-133, with a smaller minimum at M01 *(0.2, review R11 M10)*), on music-like and general topics so that the domain vocabulary is exercised. Its authors MUST NOT reproduce, from memory or otherwise, any real program's code, file names or structure (as SPEC-901-R-161 requires for test material), and their prompts say so. It is a unit (kind `data`) in the implementation repository with its own record.

**SPEC-906-R-103 Planted copies.** A calibration generator (a `tool` unit, seeded, R-43) MUST build a synthetic "our side" by planting fragments of the pseudo-foreign code into fresh invented host files, with these transformations, each at several fragment sizes from below k to well above t:
1. type 1: verbatim; whitespace and layout changed; comments removed or changed;
2. type 2: identifiers renamed (consistently and inconsistently), literals and types changed;
3. type 3: 10 %, 20 % and 30 % of statements inserted, deleted or reordered; a fragment split across two places of a file; a fragment split across two files;
4. comment-only copies (L-TXT), copied data files and line runs (L-HASH), distinctive identifiers without copied code (L-ID).
A ground-truth file lists every plant with its expected detection (by size and lane) and its exact location.

**SPEC-906-R-104 Negative controls.** The calibration MUST also contain: (a) **independent re-implementations**: for at least 30 functions of the pseudo-foreign code (10 at the M01 stage, R-133), a different session, given only a plain-language description of what each function does (never its code), writes its own version; these should not be reported, and are the main false-positive measure; (b) idiom-heavy code that the commons filter should absorb; (c) code from registered dependencies inside the pseudo-foreign tree, labelled as a vendored component (to test F1 handling, R-57).

**SPEC-906-R-105 Scoring.** A calibration run MUST compute, per lane and per transformation: **recall** (planted fragments at or above the guarantee size that were reported), **localisation** (reported line range overlaps at least 80 % of the planted lines and extends no more than 20 lines beyond them), **false-positive rate** (reported candidates in the negative controls per 1,000 lines), and **below-threshold reports** (plants below k reported, which should be rare). Results are compared with §8's targets; a calibration that misses any target fails.

**SPEC-906-R-106 The canary.** Every real scan run MUST include a canary: the operator's tooling takes an invented fragment from a canary pool (part of the calibration corpus), inserts it at a randomly chosen path and line in a **copy** of the subject snapshot, and inserts its twin into a **copy** of the corpus index; the run must report it at the exact location by L-TOK and L-HASH. The canary's finding is removed from the report by the validator after the check, and the report states only "canary: detected" or "canary: missed". A missed canary makes the run `error` (R-97). *Reasoning:* a scan that silently compared nothing (wrong paths, a tokenizer failure) would otherwise report "no match"; the canary turns that silent failure into a visible one. *(0.2, review R11 M3)* Because the canary's twin is added to the index copy, the canary proves the subject-to-index pipeline but not that the **real** corpus was indexed and searched: an empty, truncated or wrong index would still find the canary. R-127 covers that side.

**SPEC-906-R-107 Validator and isolation tests.** The calibration MUST also test: (a) the report validator, by feeding it at least 1,000 synthetic reports (200 at the M01 stage, R-133) into which pseudo-foreign text, pseudo-foreign paths, identifiers or free text have been planted in every field: all must be rejected; (b) where the VE's isolation is network-based, an attempt to reach an outside address during a scan fails; (c) the PV-05 template check (R-92) with altered prompts.

**SPEC-906-R-108 Separation of calibration and real data.** The calibration corpus and canary pool are invented and live in the implementation repository; real corpus files never enter the calibration, and calibration results never mention real corpus content. Calibration runs may take place outside the VE (they involve no foreign code); the canary insertion happens only inside the VE.

**SPEC-906-R-109 When to calibrate.** A calibration MUST pass: before the first real run (M01); after any change of scanner version, tokenizer, lane parameters or commons filter; after a corpus change that adds a language not covered before; and at least once every 12 months. Each run records the calibration version in force; a run under a calibration that does not match its tool, parameters and filter is `error`.

**SPEC-906-R-110 Calibration records.** Each calibration's numbers (per lane and transformation) are committed to `provenance/scan/calibration/` and cited in every report that relies on it.

### 5.16 Candidate scanning techniques (from the literature)
*Covers the task's item 3 (techniques). Informative, except R-111. Described from the cited public literature in my own words; no notation program's code or tooling was consulted.*

**Table 4. Techniques**
| Technique | How it works (in brief) | Strengths | Limits | Fit for us |
|---|---|---|---|---|
| **Exact file and line hashing** | hash whole files, or runs of normalised lines, and look them up | trivial, exact, fast; catches verbatim copies of data files and code | any renaming or reformatting defeats it | needed as L-HASH; cheap |
| **k-gram fingerprinting** (Manber 1994; Broder 1997) | hash every substring of k tokens or characters; documents sharing many hashes are similar; resemblance and containment measures | index-based, so one subject can be compared with a huge corpus in one pass | storing every k-gram is large; sampling by "hash mod p" can miss matches in a region | the basis of L-TOK |
| **Winnowing** (Schleimer, Wilkerson, Aiken 2003) | from every window of w consecutive k-gram hashes keep the minimum (rightmost on ties) | a **guarantee**: any shared run of at least t = w + k − 1 tokens is detected; density about 2/(w+1) of the hashes, so the index stays small; matches can be mapped back to locations | depends entirely on normalisation for robustness; type-3 edits break runs into pieces (handled by gap tolerance, R-72) | **recommended** core of L-TOK |
| **Greedy String Tiling with Karp–Rabin matching** (Wise; JPlag, Prechelt et al. 2002) | finds maximal non-overlapping common token tiles between two token strings, longest first | robust to renaming and reordering of blocks; well studied for plagiarism | pairwise: comparing each of our files with each corpus file is costly for a large corpus | a possible second opinion on candidate pairs only |
| **Suffix-tree or suffix-array token matching** (Baker 1995, parameterised matching; CCFinder, Kamiya et al. 2002) | builds a suffix structure over token sequences (identifiers parameterised) and reports maximal repeats | exact maximal matches; handles consistent renaming precisely | memory-heavy for big corpora; type-3 needs post-processing | an alternative to winnowing for L-TOK |
| **Token-bag indexing** (SourcererCC, Sajnani et al. 2016) | compares code blocks as bags of tokens with an overlap threshold, using filtering heuristics | scales to very large corpora; good for near-miss (type-3) clones | block-level, so localisation is coarser; ignores order | an option for type-3 recall |
| **AST subtree hashing** (Baxter et al. 1998) and **characteristic vectors** (DECKARD, Jiang et al. 2007) | parse to syntax trees; hash normalised subtrees, or summarise them as vectors grouped by locality-sensitive hashing | insensitive to layout and renaming; better type-3 detection | needs a parser for every language; C++ parsing without the build configuration is approximate; heavier | L-AST (MAY) |
| **Program-dependence-graph comparison** (Komondoor and Horwitz 2001) | finds isomorphic subgraphs of data and control dependences | can detect some reordered or interleaved copies | expensive; many false positives on small graphs; needs full semantic analysis of C++ | not recommended |
| **Learned code embeddings** (neural clone detectors) | a trained model maps code to vectors; nearby vectors mean similar code | can find type-4 similarity | opaque, hard to calibrate and to explain to a reviewer, results depend on model versions; would mainly flag independent implementations of the same well-known algorithm | not recommended for a gate |

*Note on terminology:* comparative studies (Roy, Cordy and Koschke 2009; Bellon et al. 2007; Ragkhitwetsagul, Krinke and Clark 2018) report that no single technique wins on all clone types, and that normalisation choices matter as much as the matching algorithm. Hence the multi-lane design of §5.11.

**SPEC-906-R-111 Required capabilities.** Whatever technique or tool is adopted for each lane MUST: (1) run entirely offline inside the VE; (2) handle C++ (to C++20, including templates and preprocessor lines without expanding them), Python, CMake, JSON and XML; (3) compare one subject against the whole corpus by an index, without needing every pair (a pairwise method is allowed only for second-opinion checks of candidates); (4) map every match to exact files and lines of our code; (5) give the same output for the same inputs, parameters and seed (so that a gate result can be reproduced); (6) produce machine-readable output that the validator (R-80) can reduce to the report; (7) expose the thresholds of §5.11, or equivalents that calibration can set; (8) meet the licence rules of R-113.

### 5.17 Candidate tools and their licences
*Covers the task's item 3 (tools); `DEPENDENCIES.md` policy; COM-013, COM-050. **No tool is chosen here** (`[owner]` Q-906-01).*

**Table 5. Candidate tools** (licence facts as published; "page read" means the public project page was read on 5 Dec 2026 through a stored copy; every licence MUST be re-verified for the exact version before any use, `DEPENDENCIES.md` policy item 1)
| Tool | Technique | Licence (as published) | Local / offline | Notes for us | Policy status |
|---|---|---|---|---|---|
| **Our own scanner** (written by ENV-I from §5.11 and §5.16) | winnowing over normalised tokens (L-TOK), plus L-TXT, L-HASH, L-ID | ours (`LicenseRef-JubelleNext-Proprietary`) | yes | the algorithms are short and public; full control of normalisation, localisation and the report boundary; costs agent time; needs calibration like any tool | allowed (own code); it is a `tool` unit |
| **Dolos** (Ghent University) | winnowing over tree-sitter token streams (per its paper, arXiv:2402.10853) | MIT (page read) | yes, command-line local analysis with a local web viewer (page read) | C and C++ support not confirmed from the page `[confirm]` C-906-10; runs on Node.js; it bundles tree-sitter grammars, each with its own licence `[confirm]`; designed for comparing a set of submissions with each other, so comparing one subject with a large reference corpus needs checking `[confirm]` | permissive: allowed without the owner's approval once the pinned version's licence files (including bundled grammars) are verified and registered as "VE only, not shipped" |
| **JPlag** | token-based matching with a minimum match length (Greedy String Tiling in the literature) | GPL-3.0 (page read) | yes, computed locally, no upload (page read) | supports C++; has a base-code option (could carry the commons filter) and old/new submission options (could compare our code with an "old" corpus) | GPL: policy item 3 forbids GPL "in anything shipped"; a VE-only tool is not shipped, but under the conservative policy any GPL tool needs the owner's approval `[owner]` Q-906-01, and whether running it creates any obligation for our code is a legal question `[confirm]` (LR-03 review) |
| **SCANOSS engine** | snippet matching against a knowledge base; the knowledge base can be built locally with its `minr` tool (page read) | GPL-2.0 (page read) | probably, with a self-built knowledge base; fully offline operation not confirmed `[confirm]` | its public online service and knowledge base must **not** be used (R-112) | as JPlag (GPL; owner's approval) |
| **MOSS** (Stanford) | winnowing, as a web service | service terms, not a software licence `[confirm]` | **no**: code is uploaded to a third-party server | excluded by R-112 | excluded |
| **PMD CPD** (copy-paste detector) | token-based duplicate detection; supports C++ (from general knowledge) | BSD-style `[confirm]` C-906-10 (page could not be fetched) | yes | designed for duplicates within one code base; reports both sides; would need a wrapper | permissive if confirmed |
| **jscpd** | token-based duplicate detection with Rabin–Karp hashing (from general knowledge) | MIT `[confirm]` C-906-10 (page could not be fetched) | yes | as PMD CPD | permissive if confirmed |
| **SIM** (D. Grune), **NiCad** (Cordy and Roy), **DECKARD**, **SourcererCC** | token-based; pretty-printing plus line comparison; AST vectors; token bags | not checked `[confirm]` C-906-10 | yes | research tools; maintenance and C++20 support uncertain | unknown until checked |

**SPEC-906-R-112 No outside services.** No scan, calibration or triage step MAY send our code, our fingerprints, or any part of the corpus to a service outside the VE (for example MOSS or any online code-matching knowledge base). *Reasoning:* our code is proprietary and unpublished; fingerprints are derived from it; the owner's instructions forbid sign-ups without approval (COM-050). The owner may revisit this only by an explicit decision recorded in `DECISIONS.md`. *(0.2, review R11 B1)* The one named exception is the AI service used by an AI operator for triage inside its separate context (R-123): it sees our code (as every authoring session's service already does) and the corpus side of candidates. It applies only if the owner accepts it (Q-906-13); otherwise triage is done by a person, or by an operator using tools only.

**SPEC-906-R-113 Licence rules for VE tools.** Every tool installed in the VE MUST be registered in `DEPENDENCIES.md` with the note "verification environment only, not shipped", pinned with its SHA-256 (R-61 item 5), and admitted under the policy: permissive licences after verification of the pinned version's licence files; GPL, AGPL, LGPL, MPL, commercial or paid tools only with the owner's recorded approval (policy items 2 and 3; the conservative reading of item 3 applied to tools as well). Tool output never enters our product.

**SPEC-906-R-114 Recommendation (not a choice).** My recommendation to the owner is: build **our own scanner** for L-TOK, L-TXT, L-HASH and L-ID from the public algorithms (winnowing; exact hashing), because the report boundary (R-80) and localisation are easier to guarantee in code we control, and because it raises no licence question; and, optionally, adopt **one permissive third-party tool** (Dolos, if C++ support is confirmed) as an independent second opinion at RELEASE gates, calibrated on the same calibration corpus. GPL tools add licence questions without a capability we need. This is a recommendation for the owner's decision `[owner]` Q-906-01, not a decision.

### 5.18 Specification-level provenance (specification repository)
*Covers SPEC-000 §2, §3, §5; CLEANROOM §3, §5; `PROVENANCE.md`; the task's item 4. These requirements state, and make checkable, what this repository already does. They bind the coordinator's process documents; they are written here because the hand-over check needs them.*

**SPEC-906-R-115 Specification headers.** Every specification MUST carry the header of SPEC-000 §2 item 1, and in particular: its status and version; the authoring session(s) by ledger ID **and** prompt path; its reviewers by ledger ID and review file path; the inventory IDs covered; and its "Inputs used" section (SPEC-000 §2 item 3). A revision by a later session (completion or review) adds that session to the header and to the change log.

**SPEC-906-R-116 Stored prompts.** Every specification, screening and review session's full prompt (and any launch or resumption note) MUST be stored in `sessions/` before its output is committed, and never edited afterwards (notes are added as separate files or appended sections dated and marked as additions).

**SPEC-906-R-117 Machine-readable specification ledger.** The specification repository SHOULD hold `provenance/spec-ledger.json` (proposal; the coordinator decides its exact form `[confirm]` C-906-13), the machine-readable counterpart of `PROVENANCE.md`: for every specification version that reached a status (`Draft` once committed, `Reviewed (agent)`, `Approved (owner)`, `Superseded`): ID, version, status, path, the **full** SHA-256 of the file, the commit, the authoring and revising sessions, the review sessions with their review files' SHA-256, and the owner's approval reference (`DECISIONS.md` and `reviews/`). Sessions use the same IDs as the implementation repository's ledger (R-20 item 1); prompts are listed with their SHA-256. `PROVENANCE.md`'s prose and its abbreviated hashes (e.g. "ac1ec6cb…") remain for people; the ledger holds the full values.

**SPEC-906-R-118 Specification-repository checks.** Before each commit to the specification repository (by the coordinator, or by CI if that repository gets one), a check SHOULD verify: every specification's authoring and reviewing sessions have stored prompts in `sessions/`; every reviewer listed has a review file in `reviews/`; a `Reviewed (agent)` status is backed by a review whose session differs from every authoring session (SPEC-000 §3); every ledger hash equals the file at its recorded commit; and a specification marked `Reviewed (agent)` or `Approved (owner)` has not been edited since the recorded hash without a new version in its change log.

**SPEC-906-R-119 Hand-over.** When the coordinator copies a specification into `jubelle-next/specs/approved/` (SPEC-000 §5), it MUST in the same working day: copy the bytes unchanged (R-29); add the pin to `provenance/specs.json` (R-28) with the specification-repository commit as `source`; and record the same full SHA-256 in `spec-ledger.json` (R-117) and `PROVENANCE.md`. PV-03 then verifies the copy at every PR, and R-34 verifies the agreement of both repositories at every gate.

**SPEC-906-R-120 Inputs are versioned.** The files in `inputs/` (the owner's verbatim requirements and the screened inputs) SHOULD be listed in the specification ledger with their SHA-256, so that a specification's "Inputs used" can be tied to exact versions of those files; a changed input file is a new version, not an edit in place.

**SPEC-906-R-121 Review independence.** A review session MUST NOT have authored or revised the specification it reviews (SPEC-000 §3); the ledger shows it, and R-118 checks it.

**SPEC-906-R-122 Specification text and the scan (MAY).** The coordinator MAY include a snapshot of the specification repository in a gate scan, examined only by lanes L-TXT and L-ID, so that distinctive foreign identifiers or copied comments in specification text are flagged by location in our specifications (complementing the hygiene review of SPEC-000 §4). Findings are handled as in §5.13, with "rewrite" meaning a revision of the specification text by a fresh specification agent. The copies in `specs/approved/` are covered through this route, not through R-55.

### 5.19 Additions from review R11 (R-123 to R-134)
*Added in 0.2 by review R11 (`reviews/SPEC-906-review-R11.md`); numbering of earlier requirements unchanged. Covers ARCH-R-60, LR-03, COM-012, COM-015, COM-045, COM-048, COM-050.*

**SPEC-906-R-123 Separate AI context for an AI operator** (R11 B1). Where the operator is an AI session, it MUST run in an AI-service context (account, workspace or project) that no specification, screening, implementation, reviewing or coordinating session uses, and in which:
1. no memory, saved summary or project knowledge is shared with any other context, in either direction;
2. no search over past conversations can reach, or be reached from, any other session;
3. no files, folders or connected storage are shared with any other context, except the inbound subject archive (R-61 item 3) and the outbound validated report (R-82);
4. the context's identifier (never its content) is recorded in the operator's ledger entry.
Every authoring and reviewing prompt MUST forbid consulting past conversations, memory or project files other than those the prompt lists. If the AI service cannot offer a context meeting items 1 to 3, an AI session MUST NOT operate the VE; the operator is then a person, or an operator using tools only, as the owner decides (Q-906-13). The AI service of an AI operator is the one named exception to R-112 and R-61 item 4, and applies only if the owner accepts it (Q-906-13). *Reasoning:* modern AI services keep memories and searchable histories across conversations; a transcript need not be "shared" to reach another session, so isolation must be stated for the context, not only for disks and credentials.

**SPEC-906-R-124 The operator is dedicated** (R11 B1). The VE MUST be operated only by an ENV-V ledger entry created for that purpose (a dedicated AI session per gate or per set-up window, or a person). A session that commissions other sessions, writes or fills prompts (other than the rewrite template, which is filled by a tool, R-92), or writes process documents MUST NOT operate the VE. If a coordinator session ever does operate it, that session MUST stop coordinating from then on; a new coordinator session continues from a written handoff that contains no foreign text, and the ledger records both facts. *Reasoning:* the coordinator writes every prompt (`CLEANROOM.md` §3); if it had read the matched foreign text, every later prompt would be a channel for it, and R-63 would forbid the coordinator from doing its job.

**SPEC-906-R-125 Content of prompts written by coordinator classes** (R11 M1). A prompt for any authoring or reviewing session written by an ENV-C or ENV-C2 session (or any future coordinator) MUST contain only: the task and its scope; the spec pins and requirement IDs to implement; the permitted inputs and clean-room limits (including the deny-list, R-60, and R-123, R-129); procedures, file locations, interfaces to existing code named by path; and the hand-back format. It MUST NOT contain source code, pseudo-code, identifier names for code still to be written, data-structure or algorithm guidance, or descriptions of how any other program works. **PV-17** flags code-like content in stored prompts: fenced code blocks, and lines whose proportion of programming punctuation or of identifier-shaped tokens exceeds a threshold set by the checker's tests (`[confirm]` C-906-20). A flagged prompt passes only when an untainted ENV-I or ENV-A reviewer records in the ledger, before the session's first commit is merged, that the flagged content is not design content (e.g. a file path or a command line); otherwise the prompt is rewritten (a new prompt, R-23) before use. Stored prompts are part of the scan subject (R-55).

**SPEC-906-R-126 Exposure of our flagged regions and fresh remediators** (R11 M2). When an F2 or F3 finding is decided:
1. every session with a history entry on the unit (any role) dated between the commit that introduced the flagged region and the deletion commit is recorded in the taint register as `viewed-flagged-region` for that unit, automatically, from the history and the git blame of the region; the original author is recorded as `authored-flagged-region` (R-89);
2. the rewriter (R-88 item 3) and the step-4 reviewer (R-88 item 4) MUST be ledger entries whose start date is after the deletion commit and that have no history entry on the unit before it;
3. PV-05 checks items 1 and 2 from the ledger, the history and the taint register.
*Reasoning:* a reviewer of the original commit has read the reproduced text as surely as its author; "fresh" must be a checkable property, not an assertion.

**SPEC-906-R-127 Index integrity and corpus self-recall** (R11 M3). Every real run MUST, inside the VE and before forming candidates:
1. check **index integrity**: for each corpus item of the corpus version, the number of fingerprints and an index digest recorded when that corpus version was indexed (R-58) equal what the run's index holds; every group listed in the report's `corpus` field has a non-empty index;
2. run a **corpus self-recall** check: at least 20 corpus files chosen at random (seed recorded in the VE log), each cut to a fragment of at least 2t tokens and transformed by one R-103 type-1 or type-2 transformation, are scanned against the index and MUST all be found in the right corpus item.
Results leave the VE only as `index: pass|fail` and `self_recall: n/n` (Appendix B fields `index_check`, `self_recall`). Any failure makes the run `error` and the gate status "not run" (R-97). *Reasoning:* the canary (R-106) proves that our side reaches the index; this proves that the index is the real corpus. The self-recall fragments never leave the VE.

**SPEC-906-R-128 Hand-back manifests and verbatim commits** (R11 M4). Every authoring, revising, rewriting or generating session MUST end with a stored hand-back (R-20 item 10; stored in `provenance/handbacks/`, kind `provenance`) that lists every file it created, changed or deleted, with the SHA-256 of each resulting file (or `deleted`). A commit carrying `Jubelle-Committed-By` MUST change exactly those files to exactly those bytes; where several hand-backs are committed together, the commit equals their union. Merge conflicts, formatting and any other change to agent output are made by an ENV-I session with its own hand-back, never by a coordinator class. **PV-18** checks this. *Reasoning:* a coordinator that "tidies" agent output becomes an unrecorded author of code, which Table 2 forbids and the trailer would hide.

**SPEC-906-R-129 Web access by authoring sessions** (R11 M5). Every authoring and reviewing session's hand-back MUST list every URL it fetched and every web search it made (query text), or state "no web access". **PV-18** fails when a listed URL matches the deny-list (R-60); such a session is recorded as an input deviation (R-14) and reviewed under R-131. Code MUST NOT be copied or adapted from any web source except examples in the documentation of a registered dependency, used under that dependency's licence and noted in `references` (R-12); code from question-and-answer sites, blogs, forums, other repositories or code-sharing pages is a third-party component and goes through the register (R-36) before any use. *Reasoning:* the scan covers only GPL notation code; snippets from other sources carry their own licences (often share-alike or none stated) and are invisible to it.

**SPEC-906-R-130 Correction entries** (R11 M6). A mistake in a ledger field fixed by R-27, in a history entry, or in a commit's trailers (missing, wrong session) MUST be corrected only by an appended **correction entry** in `provenance/corrections.json` (kind `provenance`, written by the coordinator): the commit or entry and field corrected, the wrong and corrected values, the evidence (hand-back, stored prompt, platform session identifier), the date, and a reviewer (the owner, or an untainted ENV-A or ENV-I session) who confirms the evidence. PV-05 and PV-06 read the corrected value. A correction MUST NOT change an environment class, or the author of content, in a way that turns a forbidden authorship (Table 2) into a permitted one; such content is instead deleted and re-authored by R-88 items 2 to 5 (treated as an F2 finding without a scan). *Reasoning:* fail-closed checks over an append-only history need a recorded, reviewable way to fix honest mistakes, or one slip blocks every later gate.

**SPEC-906-R-131 Review of input deviations** (R11 M6). An input deviation (R-14, R-129) MUST be reviewed by the owner or by an untainted ENV-A or ENV-I reviewer named in the ledger, who records one outcome: `no-effect` (what was read cannot have shaped the session's output, with the reason, e.g. "a licence page of a registered dependency"), or `remediate` (the session's output for the affected units is deleted and re-authored by R-88 items 2 to 5, and the session is tainted for those units). A deviation that touched the deny-list or foreign code is never `no-effect` without the owner's own decision. PV-05 passes once every deviation has an outcome and every `remediate` is closed.

**SPEC-906-R-132 Legacy Jubelle code in the corpus (G2)** (R11 M9). If the owner approves G2 (Q-906-03):
1. the approval names the repository, branches and paths to copy; by default only source code, build files and the legacy implementation notes that `CLEANROOM.md` §2 lists;
2. the operator MUST exclude credentials, signing material, CI secrets and configuration holding them, the owner's scores and personal documents, and any other file the owner marks private (SPEC-901-R-121 applies to them as C1 material);
3. access to the legacy repository uses a read-only credential, only during a recorded set-up window, and the credential is not kept in the VE afterwards;
4. a G2 file that is identical to a G1 file is labelled with both groups, and a finding lists every group it matches (Appendix B);
5. user-visible wording that the owner specified (in `inputs/` or in the approved specifications) and that legacy code also contains is filtered by R-76 (e) and, where it still reaches triage, classed F0 with reason `owner-specified-text`.
*Reasoning:* the legacy repository mixes MuseScore-derived code, code written for the owner's own features (LR-14), the owner's private material, and secrets; only the first two belong in a comparison corpus, and the owner's own wording must not be mistaken for copying.

**SPEC-906-R-133 Staged calibration** (R11 M10). The calibration of §5.15 is built in two stages, with the same targets (§8) at both:
1. **M01 minimum** (before the first engine code is merged, R-96 item 1): a calibration corpus of at least 5,000 lines (at least 60 % C++) in the languages the subject contains at that time; at least 10 independent re-implementations (R-104 (a)); at least 200 synthetic validator reports (R-107 (a));
2. **full size**: the sizes of R-102, R-104 and R-107 by the first Testing release, or earlier if the owner asks.
Calibration records state which stage they meet. *Reasoning:* the full calibration is AI usage spent on throwaway code before the first useful line; a smaller first stage still exercises every lane and transformation, and the gate scans at M01 compare only a small code base.

**SPEC-906-R-134 Reviewed version of each pin** (R11 M11). Each pin (R-28) and each specification-ledger entry (R-117) MUST record `reviewed_version`: the latest version of that specification that a review session covered, with the review file, and, if the pinned version is later, the list of revising sessions and their change-log entries since that review. PV-03 reports every pin whose version is later than its `reviewed_version`: a warning at PR; at MILESTONE and RELEASE a failure, unless a review covers the pinned version or the owner has decided (Q-906-14) that consistency revisions by a fresh agent may keep the `Reviewed (agent)` status, in which case the pin passes and the report lists it. *Reasoning:* implementation under DN-03 relies on text a different agent has reviewed; when later revisions keep the status without a new review, that fact must be visible, and whether it is acceptable is the owner's decision, not this specification's.

---

## 6. Invariants
- **SPEC-906-INV-01 Coverage.** At every commit after the baseline, every tracked file of the implementation repository belongs to exactly one unit with a valid record (R-01, R-02).
- **SPEC-906-INV-02 Pinned text.** Every specification cited by a record is pinned in `provenance/specs.json`, and its bytes, retrievable from the repository, hash to the pinned SHA-256 (R-28 to R-32).
- **SPEC-906-INV-03 Authorship classes.** No history entry gives an author, reviser, rewriter or reviewer role on a code, test, data, build or generated unit to ENV-C, ENV-C2, ENV-S or ENV-V (Table 2), and every session in any history entry exists in the ledger with a stored, hash-matching prompt (R-20 to R-23).
- **SPEC-906-INV-04 Corpus confinement.** No file, extract, listing or index derived from the comparison corpus exists outside the VE (R-59, R-61).
- **SPEC-906-INV-05 Report boundary.** Every report committed to `provenance/scan/` validates against the Appendix B schema and contains no field outside it (R-79, R-80).
- **SPEC-906-INV-06 Taint exclusion.** No session or person with a taint entry for a unit appears after that entry as author, reviser, rewriter or reviewer of that unit (R-89).
- **SPEC-906-INV-07 Gate truth.** A milestone or release marked "built and tested" or released has a scan record with status "no match" for its exact commit, under a matching calibration, with the canary detected (R-96 to R-98, R-106, R-109).
- **SPEC-906-INV-08 Reproducible assets.** Every committed generated asset is reproduced byte for byte (or by its declared comparison rule) by its recorded command (R-43, R-44).
- **SPEC-906-INV-09 No claims.** No record, report or provenance document states that code is owned, original, safe, clean or cleared (R-13, R-54).
- **SPEC-906-INV-10 Remediation by deletion and rewrite.** Every closed F2 or F3 finding has a deletion commit, a rewrite by an untainted ENV-I session with a template-matching prompt, a review, and a re-scan run ID (R-88, R-92).
- **SPEC-906-INV-11 Operator separation** *(0.2, R11 B1)*. No session that has operated the VE appears in the ledger afterwards as a coordinator, author, reviewer or prompt writer; every AI operator's ledger entry names a context identifier used by no other ledger entry (R-123, R-124).
- **SPEC-906-INV-12 Commits match hand-backs** *(0.2, R11 M4)*. Every commit after the baseline that carries `Jubelle-Committed-By` changes exactly the files, to exactly the bytes, listed in the hand-backs of the sessions it names (R-128).

## 7. Operations and behaviours

### 7.1 Adding a new module (ENV-I session)
1. The session's prompt is stored and hashed in `provenance/prompts/`; the coordinator adds the session to the ledger (R-20, R-23).
2. The session creates the module directory with `PROVENANCE.json`: identity fields, `implements` with pins copied from `specs.json`, requirement IDs, `dependencies` by register ID, `licence`, `references`, an empty or initial `history` (R-05 to R-12).
3. Each commit carries `Jubelle-Session: <its ID>`; the record tool appends history entries (R-24, R-25).
4. The PR tier runs PV-01 to PV-11, PV-13, PV-14; any failure blocks the merge with a plain message (R-50).

### 7.2 Handing over a specification (coordinator)
1. The specification reaches `Reviewed (agent)` or `Approved (owner)` in the specification repository; the coordinator records its full SHA-256 in the specification ledger (R-117).
2. The coordinator copies the file byte for byte into `specs/approved/`, adds the pin to `provenance/specs.json` with `source`, `copied_in` and `copied_by`, and updates `PROVENANCE.md` (R-28, R-29, R-119).
3. PV-03 verifies the copy; PV-04 reports stale pins in units that cite an older version (R-33).

### 7.3 A gate scan (operator)
1. The gate commit is fixed. The coordinator exports the subject snapshot (archive and SHA-256) and hands it to the operator.
2. The operator checks that the calibration in force matches the scanner version, parameters and filter (R-109); otherwise the run cannot start and the status is "not run".
3. The operator checks index integrity and corpus self-recall (R-127), inserts the canary into copies of the subject and the corpus index (R-106) and runs all required lanes (R-69).
4. Candidates are formed (R-72 to R-75) after the commons filter (R-76); the operator triages each in the VE (R-85).
5. The validator reduces the output to the report and checks it (R-80); the canary result is recorded and the canary finding removed.
6. The report leaves the VE and is committed unchanged (R-82). The operator presents pending and proposed classes to the owner in plain language (R-86).
7. The owner decides; decisions are recorded in `findings.json` (R-87). If any F2 or F3 exists, §7.4 runs; the gate status is "matches under review" until every one is closed.
8. When every candidate is F0 or F1, the status is "no match" (R-97); PV-16 passes; the R-34 agreement check result is recorded with it (R-100).

### 7.4 Handling an F2 or F3 finding
1. Quarantine (gate blocked; region not releasable).
2. Deletion commit by a tool or an untainted ENV-I session, citing the finding (R-88 item 2).
3. The rewrite template is filled by a tool (R-92) and the coordinator starts a fresh ENV-I rewriter (fresh by R-126) on a history-less checkout (R-88 item 3); the ledger and the taint register are updated (the original author session is marked `authored-flagged-region`, R-89, and every session with history on the unit while the region existed `viewed-flagged-region`, R-126).
4. Untainted review; re-scan; closure recorded (R-87, R-88 items 4 and 5).
5. For F3, or the second F2 from one session: look-back (R-90).

### 7.5 Updating the corpus, the scanner or the parameters
1. A corpus change is approved by the owner (R-59), obtained in a recorded set-up window, and becomes a new corpus version (R-58); if it adds a language, recalibrate (R-109).
2. A scanner, tokenizer, parameter or commons-filter change: recalibrate (R-109); the new calibration's numbers are committed (R-110); the change applies from the next gate (R-77).

### 7.6 Errors and their handling
| Situation | Behaviour |
|---|---|
| A provenance file is missing, malformed or unreadable | the relevant PV check reports `failed` or `error`; merge blocked (R-49) |
| A `specs/approved/` copy differs from its pin | PV-03 fails, naming the file and both hashes; the coordinator re-copies from the recorded `source` (never edits the pin to match) |
| A session is not in the ledger | PV-05 fails; the coordinator adds the entry with the stored prompt, or the commit is reattributed |
| The VE is unavailable at a gate | the gate's scan status is "not run"; the gate does not pass (R-97, R-98) |
| The canary is missed | run status `error` → "not run"; the operator investigates the pipeline; nothing is reported as "no match" (R-106) |
| Index integrity or corpus self-recall fails | run status `error` → "not run"; the operator re-indexes the corpus version (R-127) |
| An attribution mistake is found after merge | a correction entry with evidence and a reviewer (R-130); never an edit of history or ledger |
| A session's hand-back lists a deny-listed URL | input deviation, reviewed under R-131 |
| No AI-service context meets R-123 | no AI session operates the VE; the owner decides who does (Q-906-13); meanwhile scans are "not run" |
| The report fails validation | it does not leave the VE; run `error` (R-80) |
| Foreign text leaks | incident procedure R-83 |
| The owner is unavailable to decide findings | the gate stays "matches under review"; nothing else may decide in the owner's place unless the owner has named a delegate (R-86) |
| A finding's region was edited outside R-88 | the finding stays open and the new text is a new pending candidate (R-93) |

## 8. Performance and quality targets
| ID | Target | Value | How measured |
|---|---|---|---|
| T-PV | PR-tier provenance checks (PV-01 to PV-07, PV-09 to PV-11, PV-13, PV-14) | ≤ 60 s per platform for a repository of up to 20,000 tracked files and 5,000 commits since the baseline, on the CI runner `[confirm]` C-906-14 | timing in the check's result record |
| T-SCAN-1 | Full gate scan, all required lanes | ≤ 8 hours on the VE machine for a subject of up to 1,000,000 lines `[confirm]` C-906-14 (depends on the corpus size and the VE machine, both unknown) | VE log |
| T-SCAN-2 | Determinism | two runs of the same subject, corpus version, tool, parameters and seed produce identical reports (apart from run ID and times) | T-906-15 |
| T-CAL-1 | Recall, type 1 (verbatim and layout changes), fragments ≥ t | ≥ 99 % per lane where the lane applies | calibration (R-105) |
| T-CAL-2 | Recall, type 2 (renamed identifiers, changed literals), fragments ≥ t | ≥ 97 % (L-TOK) | calibration |
| T-CAL-3 | Recall, type 3 with 10 % / 20 % of statements changed, fragments ≥ 2t | ≥ 90 % / ≥ 75 % (L-TOK, or L-TOK and L-AST together); 30 % is measured and reported only | calibration |
| T-CAL-4 | Recall, copied comments and strings ≥ the L-TXT threshold; copied data files and line runs ≥ the L-HASH threshold | ≥ 99 % | calibration |
| T-CAL-5 | Localisation of reported plants | ≥ 95 % of reports overlap ≥ 80 % of the planted lines and extend ≤ 20 lines beyond | calibration |
| T-CAL-6 | False positives on independent re-implementations and idiom code (negative controls) | ≤ 0.5 candidates per 1,000 lines before triage, per lane; none classed F2 or F3 by the operator | calibration |
| T-CAL-7 | Reports of plants below k | ≤ 5 % | calibration |
| T-CAN | Canary detection | 100 % of runs (a miss makes the run `error`) | every run |
| T-IDX | Index integrity and corpus self-recall *(0.2, R11 M3)* | 100 % of runs pass; self-recall finds every sampled fragment | every run (R-127) |
| T-VAL | Validator rejection of planted leaks | 100 % of ≥ 1,000 synthetic reports | calibration (R-107) |
| T-TIME | Gate scan started and first triage finished | ≤ 2 + 2 working days (R-101) | VE log |
All values are first proposals `[confirm]` C-906-14: the M01 calibration measures them, and a target is changed only by a recorded decision with the measurements (as SPEC-901 and SPEC-900 require for their targets), never to make a gate pass.

## 9. Test obligations
| Test | Verifies | How | Tier |
|---|---|---|---|
| **T-906-01** checker conformance suite | R-48 to R-52, PV-01 to PV-18 | a fixture repository built by the test, with one planted fault per failure condition of Table 3 and one valid unit of each kind; each fault reported by the right check, file and rule; the valid fixture passes; also runs against the existing `tools/cleanroom_guard.py` to show which checks it already covers `[confirm]` C-906-01 | PR (when the checker, schemas or this pin change) |
| **T-906-02** coverage | R-01, R-02, R-04, INV-01 | a file outside every scope; a file in two equal scopes; a new untracked build output (ignored) | PR (in T-906-01) and on the real repository every PR (PV-01) |
| **T-906-03** pins | R-28 to R-33, INV-02 | a changed byte in a copy; a pin without a file; an old version removed from the tree but verifiable from history; a requirement ID absent from the pinned text; a stale pin (warning at PR, failure at MILESTONE) | PR |
| **T-906-04** sessions and classes | R-20 to R-27, Table 2, INV-03 | history from ENV-C on a module; ENV-V as reviewer; a prompt whose bytes changed; a ledger entry whose class changed; a session with an input deviation | PR |
| **T-906-05** commit attribution | R-24, R-25 | a commit without a trailer; a trailer naming an unknown session; a changed unit without a history entry for the commit | PR |
| **T-906-06** dependencies | R-35 to R-38 | a lock entry without a register ID; a `Candidate` linked; an LGPL component without approval; a component used but not declared; a transitive list missing (RELEASE) | PR, RELEASE |
| **T-906-07** generated assets | R-42 to R-44, INV-08 | a hand-edited generated file; a generator version change without a version bump (output differs for the same inputs); a missing seed | PR, NIGHTLY |
| **T-906-08** licence and claims screens | R-13, R-41, R-60 | planted GPL notice text, a foreign SPDX identifier, a foreign copyright line, a deny-listed URL, a "legally safe" phrase in a record; a permitted OFL notice in a font's data unit is not flagged | PR |
| **T-906-09** notices and SBOM | R-39, R-40 | a shipped component without notice; a notice for an unshipped component; an SBOM hash mismatch | RELEASE (and MILESTONE from M12) |
| **T-906-CAL** calibration | R-102 to R-105, R-109, §8 T-CAL-1 to T-CAL-7 | the calibration corpus and ground truth; scoring per lane and transformation | at M01 and per R-109 |
| **T-906-10** canary and index *(amended in 0.2, R11 M3)* | R-106, R-127, T-CAN, T-IDX | (a) a run whose canary insertion is disabled (the twin is not added to the index copy) must end `error`, not "no match"; (b) a run against an index with one corpus item's fingerprints removed, and one against an empty index (the canary twin still inserted), must both end `error` through R-127; (c) a normal run detects the canary at the exact location and passes R-127 | per calibration (with the calibration corpus standing in for the real corpus); every real run (self-check) |
| **T-906-11** validator | R-80, R-107 (a), T-VAL | ≥ 1,000 synthetic reports with pseudo-foreign text, paths, identifiers or free text in each field are all rejected; valid reports pass | per calibration |
| **T-906-12** rewrite template | R-92, R-107 (c) | a stored rewrite prompt with any extra text fails PV-05; a template-exact prompt passes | PR (in T-906-01) |
| **T-906-13** taint enforcement | R-89, INV-06 | a tainted session as rewriter or reviewer of the affected unit fails PV-05; the same session on another unit passes | PR (in T-906-01) |
| **T-906-14** gate statuses | R-96 to R-98, INV-07 | synthetic scan records: no record → "not run"; record for another commit → "not run"; a pending candidate → "matches under review"; an F2 not closed → "matches under review"; all F0/F1 with canary and matching calibration → "no match"; PV-16 blocks the first four | PR (in T-906-01) |
| **T-906-15** determinism of the scan | R-111 item 5, T-SCAN-2 | two calibration runs with the same inputs give identical reports | per calibration |
| **T-906-16** isolation | R-61, R-107 (b) | where network isolation is used, an outbound connection attempt during a scan fails; the VE holds no repository push credential (checked by the operator's checklist, recorded) | at VE set-up and yearly |
| **T-906-17** specification-repository checks | R-115 to R-121 | a specification whose reviewer has no review file; a `Reviewed (agent)` file edited after its recorded hash without a version change; a reviewer who is also an author | before specification-repository commits (coordinator) |
| **T-906-18** incident drill | R-83, R-88, R-90 | a table-top run of a leak and of an F3 finding using calibration material only: the steps, records and taint entries are produced as specified | once before M01 ends, then yearly |
| **T-906-19** prompt content *(0.2, R11 M1)* | R-125, PV-17, R-55 | a stored coordinator prompt with a fenced code block, or with code-like lines, fails PV-17; the same prompt with a recorded non-design review passes; a prompt with only paths and commands passes; a planted invented "foreign" comment in a stored prompt is reported by the calibration scan | PR (in T-906-01); calibration |
| **T-906-20** exposure and freshness *(0.2, R11 M2)* | R-126, R-89, INV-06 | after a synthetic F2 decision, the original code reviewer of the region is recorded `viewed-flagged-region`; a rewriter or reviewer whose ledger entry starts before the deletion commit, or who has earlier history on the unit, fails PV-05; a fresh one passes | PR (in T-906-01) |
| **T-906-21** index integrity and self-recall *(0.2, R11 M3)* | R-127, T-IDX | with the calibration corpus as the stand-in corpus: a removed corpus item, a changed index digest, or a self-recall miss each make the run `error`; an intact index passes | per calibration |
| **T-906-22** verbatim commits *(0.2, R11 M4)* | R-128, PV-18, INV-12 | a coordinator commit that changes one byte of an agent's file, or adds a file not in the hand-back, fails PV-18; an exact commit passes; a commit of two hand-backs equals their union | PR (in T-906-01) |
| **T-906-23** web access records *(0.2, R11 M5)* | R-129, R-60, PV-18 | a hand-back without a URL list fails; a hand-back listing a deny-listed URL fails and creates a deviation; "no web access" passes | PR (in T-906-01) |
| **T-906-24** corrections and deviations *(0.2, R11 M6)* | R-130, R-131, PV-05, PV-06 | a commit without a trailer fails PV-06 until a reviewed correction entry exists, then passes; a correction that would turn ENV-C authorship of a module into ENV-I authorship is rejected; a deviation without an outcome fails PV-05, with `no-effect` passes; the original author's pre-taint history entry no longer fails PV-05 after remediation | PR (in T-906-01) |

## 10. Open questions and items to confirm

### 10.1 Owner decisions (`[owner]`)
| ID | Question | Proposal (not a decision) | Blocks |
|---|---|---|---|
| **Q-906-01** *(answered, OD-902; see below)* | Which scanner: our own (R-114), a permissive tool (Dolos, if C++ is confirmed), a GPL tool (JPlag, SCANOSS engine; needs your approval under the licence policy), or a combination? | our own scanner, with Dolos as an optional second opinion at releases | the M01 calibration; engine-code merges (R-96 item 1) |
| **Q-906-02** *(answered, OD-902; see below)* | Where the sealed verification environment lives (a virtual machine on your computer, set up and run by an operator agent with your written permission; a separate cloud workspace; a private corpus repository), who holds access, and whether any cost or sign-up is acceptable. You will not need to run anything yourself (R-62, as amended in 0.2) | the cheapest option that keeps the corpus off every shared place; nothing paid without your approval | as Q-906-01 |
| **Q-906-03** *(answered, OD-902; see below)* | What goes into the comparison collection: which MuseScore versions (G1); whether the legacy Jubelle/Stavelle code may be copied into the sealed environment (G2); which other GPL-family notation programs (G3); whether to add GPL-family audio code (G4) | G1: the last release of each major version plus the current development line; G2: yes; G3: LilyPond, Denemo, Rosegarden, Canorus, Verovio (each licence checked first); G4: later, when our sampler is built | as Q-906-01 |
| **Q-906-04** | Should reports say which group a match came from (MuseScore, legacy, other)? | yes (R-81) | — |
| **Q-906-05** | Who decides findings: you, or someone you name? Do you want to look at the foreign code yourself, or decide from the operator's plain-language summary? | you decide, from the summary; you look only if you wish (each look is recorded) | every gate with candidates |
| **Q-906-06** | Interim scans between gates (after each new module, or every few weeks)? | yes, if the time is acceptable and nothing is paid | — |
| **Q-906-07** | May third-party source code ever be committed ("vendored") to the repository, or only fetched and checked by hash? | fetched only (as ARCH §12.2) | — |
| **Q-906-08** | The licence identifier and copyright notice for our own code and data (e.g. "Copyright © 2026 <owner's legal name or business name>. All rights reserved.") | as in this repository's README, with the legal name you choose | R-10 |
| **Q-906-09** | If a human developer or reviewer ever joins, which environment class and rules apply? | decide when it arises | — |
| **Q-906-10** | How long to keep each comparison collection version and the verification log | until you decide otherwise; never deleted without your approval | — |
| **Q-906-11** | If foreign code ever leaked into a repository, may its git history be rewritten to remove it? | your decision at the time; until then, history is kept and the incident recorded | R-83 |
| **Q-906-12** *(answered, OD-902; see below)* | ARCH-R-60 requires the scan to be validated before the first engine code is merged. If Q-906-01 to Q-906-03 are not decided by then, do you accept that engine merges wait? | the requirement stands as written; the coordinator reports the wait as a blocker | M01 |
| **Q-906-13** *(0.2, R11 B1; answered, OD-903; see below)* | Who operates the sealed environment: a dedicated AI session in a **separate** AI account, workspace or project with no memory or chat history shared with the project's other sessions (R-123), or a person you name? If an AI session, do you accept that it sends the code it compares (ours, which the AI service already sees, and the matching parts of the other programs' public code) to the AI service (the exception to R-112)? A separate account or workspace may need a sign-up or cost | a dedicated AI session in a separate context, if the AI service offers one at no extra cost; otherwise decide then | the M01 calibration; every gate scan |
| **Q-906-14** *(0.2, R11 M11; answered for A-XREF-1 and A-XREF-2, OD-904; see below)* | When a reviewed specification is later revised for consistency by a fresh agent without a new review (as happened on 5 Dec), may it keep the "Reviewed (agent)" status for implementation, or must the revised version be reviewed again first? | a short re-review of the changes only, before a milestone relies on them | MILESTONE and RELEASE gates (R-134) |

*Answered by the owner on 9 Dec 2026 (`DECISIONS.md` Part 3; recorded here in 0.3 by review R16):*
- **Q-906-01, Q-906-02, Q-906-03, Q-906-12 (OD-902):** we build **our own scanner** from this specification's methods (R-114); Dolos may be added later as an optional second check; **no GPL scanning tools**. Scans run in a separate, isolated **cloud** environment (form (b) of R-62); the public MuseScore source is fetched fresh for each scan. The first comparison collection is **G1** (the last release of each major MuseScore version and the current version) and **G2** (the legacy Jubelle code); G3 and G4 may be added later. M01 code may be written on a separate branch before the first scan, but **nothing is merged until the required scan passes** (R-96 item 1 stands).
- **Q-906-13 (OD-903):** Option A, a **separate Claude project used only for similarity scanning**. The coordinator must verify that its memory, project files, conversation history and context are genuinely isolated, and stop and present an alternative if that cannot be guaranteed (R-123). Only the minimum code needed for the comparison may be sent to the AI service within that environment; no unrelated project files, credentials or private information. The coordinator never operates the scanner (R-124).
- **Q-906-14 (OD-904):** for the consistency passes A-XREF-1 and A-XREF-2, one independent combined re-review of the changes (review R16). The general rule for later consistency revisions was not stated by the owner; the proposal (a short re-review of the changes before a milestone relies on them) stands provisionally.

These answers change no requirement's wording; where a requirement offered options (R-62, R-114, R-132), the owner's choice above selects among them.

### 10.2 Items to confirm (`[confirm]`)
- **C-906-01** Which PV checks the existing `tools/cleanroom_guard.py` already performs: to be established by running T-906-01 against it (an ENV-I session may read the guard; this author has not).
- **C-906-02** The coordinator adds ENV-I and ENV-V to both repositories' `PROVENANCE.md` environment tables (R-21).
- **C-906-03** The lock file's name and format (the build specification's choice).
- **C-906-04** The deny-list of foreign source locations (R-60): the coordinator compiles it from public project pages (addresses only).
- **C-906-05** Whether the implementation repository's existing `PROVENANCE.md` is generated from `specs.json` and `sessions.json`, or checked against them (R-17).
- **C-906-06** Whether the AI service exposes, per session, the model name and version and the terms version in effect (R-20 item 7; LR-02).
- **C-906-07** Whether a specification agent (ENV-A) may also write implementation code; Table 2 assumes not.
- **C-906-08** The baseline entry for commits made before the provenance checks are enforced (R-24).
- **C-906-09** The repository attribute that stops line-ending conversion in `specs/approved/` (R-29).
- **C-906-10** Tool facts not verified from a fetched page: Dolos's C and C++ support and the licences of its bundled grammars; PMD CPD's and jscpd's licences (pages not fetched: permission timed out); SIM, NiCad, DECKARD and SourcererCC licences; whether the SCANOSS engine runs fully offline; MOSS's terms.
- **C-906-11** The SPDX version for the bill of materials (R-40).
- **C-906-12** Whether the chosen VE can enforce "no network during a scan" (R-61 item 4).
- **C-906-13** The exact form of the specification ledger (R-117), decided by the coordinator.
- **C-906-14** Every numeric target and threshold (R-71 to R-75, §8): first proposals, to be set by the M01 calibration and the first real runs.
- **C-906-15** Citation details: Wise's report title and year; the volume of Ragkhitwetsagul et al.; the two Carlini et al. papers.
- **C-906-16** SPEC-901 consistency edits for its next revision: R-137 item 8 to cite PV-01 to PV-18; R-138's statuses to refer to R-97's definitions; Appendix A's row for ARCH-R-59/60 to cite T-906-01 to T-906-18; §10's SPEC-906 row to "Draft, written".
- **C-906-17** `FEATURE_INVENTORY.md`: COM-013, COM-015, COM-047, COM-048 milestone "M01 and every gate" (ROADMAP §7a already says so; the inventory still shows `M?`).
- **C-906-18** Candidate G3 projects' licences (R-56): each to be checked by the operator from the project's own licence file before inclusion.
- **C-906-19** *(0.2, R11 m11)* Runtimes needed by tools: Python (PSF-2.0, permissive but not on `DEPENDENCIES.md`'s allowed list; the coordinator classifies it), Node.js for Dolos (MIT `[confirm]`), a Java runtime for PMD CPD or JPlag (OpenJDK: GPL-2.0 with the Classpath Exception `[confirm]`, so owner's approval under the conservative policy even in the VE). Register each with the tools (R-113).
- **C-906-20** *(0.2, R11 M1)* The code-likeness heuristic and threshold of PV-17 (R-125), set by the checker's tests on invented prompts.
- **C-906-21** *(0.2, R11 B1)* Whether the AI service offers a context that meets R-123 items 1 to 3 (separate memory, no cross-conversation search, no shared files), and at what cost; to be checked by the coordinator from the service's public documentation.

## 11. Change log
| Version | Date | Author | Change |
|---|---|---|---|
| 0.1 | 5 Dec 2026 | session A-SPEC-906 (fresh specification agent, ENV-A) | First draft: provenance units and records (R-01 to R-19); session ledger, environment classes ENV-I and ENV-V (proposed), Table 2 and commit trailers (R-20 to R-27); specification pins and the `specs/approved/` check (R-28 to R-34); dependencies, notices, SBOM and the foreign-licence-text screen (R-35 to R-41); generated assets, corpus items and goldens (R-42 to R-47); checks PV-01 to PV-16 (R-48 to R-53); the similarity scan: purpose and limits, subject, corpus groups G1–G4, VE isolation and operators, lanes L-TOK, L-TXT, L-HASH, L-ID, L-AST with proposed thresholds, report boundary and validator, triage classes F0–F3, remediation by deletion and fresh rewrite, taint register, look-back, schedule and statuses, calibration with planted copies, negative controls and a per-run canary (R-54 to R-110); techniques and tools with licences (R-111 to R-114); specification-level provenance (R-115 to R-122); INV-01 to INV-10; targets; T-906-01 to T-906-18; Q-906-01 to Q-906-12; C-906-01 to C-906-18. |
| 0.2 | 6 Dec 2026 | review session R11 (fresh agent, ENV-A; `reviews/SPEC-906-review-R11.md`) | Status set to **Reviewed (agent)** (Blocker B1 applied; none remains). **Blocker B1:** separate AI-service context for any AI operator and a dedicated operator who never commissions sessions or writes prompts (new R-123, R-124; R-21, R-61 items 4 and 7, R-62, R-63, R-112 amended; INV-11; Q-906-13; C-906-21). **Major:** M1 coordinator prompts constrained and scanned (R-125, PV-17; R-23, R-41, R-55 amended; T-906-19; C-906-20); M2 exposure of flagged regions and checkable freshness of rewriters and reviewers (R-126; R-88, R-89 amended; T-906-20); M3 index integrity and corpus self-recall (R-127; R-97, R-106, §7.3, Appendix B amended; T-IDX; T-906-10 corrected; T-906-21); M4 hand-back manifests and verbatim commits (R-128, PV-18, INV-12; R-24 amended; T-906-22); M5 deny-list mandatory in prompts, web-access records, no code from outside sources except registered dependencies' documentation (R-129; R-60 amended; T-906-23); M6 correction entries and deviation review, PV-05 taint row aligned with INV-06 (R-130, R-131; R-14, R-27, Table 3 amended; T-906-24); M7 PV-11 not applied to process and provenance units for items 2 and 4 (R-41 amended); M8 committed and per-run parts of the report (R-19, PV-14 amended); M9 G2 scope, secrets, private material and owner-specified text (R-132; R-56, R-76 (e), Appendix B `group` list and reason `owner-specified-text`); M10 staged calibration and an owner who runs nothing (R-133; R-62, R-102, R-104, R-107, Q-906-02 amended); M11 reviewed version of each pin (R-134, Q-906-14; R-28, R-30, PV-03 amended). **Minor applied:** m5 (Appendix C token count 25, 21 k-grams); m8 through M9. New files in `provenance/`: `handbacks/`, `corrections.json`, `deny-list.json`. New C-906-19 (tool runtimes' licences). Existing numbers unchanged; new IDs R-123 to R-134, PV-17, PV-18, INV-11, INV-12, T-IDX, T-906-19 to T-906-24, Q-906-13, Q-906-14, C-906-19 to C-906-21. Open Minor findings: see the review. |
| 0.3 | 9 Dec 2026 | Combined re-review R16 (fresh agent; OD-904; `reviews/CONSISTENCY-review-R16.md`) | Owner decisions of 9 Dec applied only: Q-906-01, -02, -03, -12 answered (OD-902), Q-906-13 (OD-903), Q-906-14 for the two consistency passes (OD-904), with a summary of the answers below §10.1's table. No requirement changed; numbering unchanged. Status stays **Reviewed (agent)**. |

---

## Appendix A: provenance record schema and an invented example

### A.1 `PROVENANCE.json` (unit record), fields in schema order
| Field | Type | Required for | Rule |
|---|---|---|---|
| `schema` | string `"major.minor"` | all | R-18 |
| `unit` | string `U-…` | all | R-03 |
| `kind` | enum (Table 1) | all | R-05 |
| `title` | string | all | R-05 |
| `scope` | object: `dir`, `include` (patterns), `exclude` (patterns) | all | R-02, R-16 |
| `files` | array of paths | when the scope is not enough | R-02 |
| `build_targets` | array of strings | `module`, `tool`, `test` | R-05 |
| `derived_from` | array of unit IDs | when split or merged | R-03 |
| `implements` | array of {`spec`, `version`, `sha256`, `status_at_implementation`, `dn03_provisional`, `requirements`} | `module`, `test`, `tool`, `data`, `generated` | R-06, R-07 |
| `uses_units` | array of unit IDs | `module`, `tool`, `test` | R-09, R-37 |
| `dependencies` | array of {`register_id`, `lock_entry`} | `module`, `tool`, `test` | R-09 |
| `licence` | SPDX expression | all | R-10 |
| `tests` | array of test IDs | optional | R-11 |
| `references` | array of {`title`, `edition`, `url`, `retrieved`} or the string `"none beyond the pinned specifications"` | all | R-12 |
| `generated` | array of generated-asset entries (A.2) | generators listing their outputs | R-43 |
| `history` | array of {`session`, `env`, `role`, `commits`, `dates`, `ai_involvement`, `human_contribution`, `spec_pins_used`, `finding`} | all | R-08, R-91 |
| `notes` | string | optional | R-15 |

### A.2 Generated-asset entry
`path`, `generator` (unit ID), `generator_version`, `generator_commit`, `inputs` (array of {`path` or `title`/`version`/`url`/`retrieved`, `sha256`, `licence`}), `parameters` (object), `seed` (integer or null), `command`, `output_sha256` or {`determinism`, `comparison_rule`}, `committed` (boolean). (R-43)

### A.3 Invented example (values are illustrative; hashes shortened as `<64 hex>`)
```json
{
  "schema": "1.0",
  "unit": "U-mod-model",
  "kind": "module",
  "title": "Score data model",
  "scope": { "dir": "engine/model", "include": ["**"], "exclude": [] },
  "build_targets": ["jn_model"],
  "implements": [
    {
      "spec": "SPEC-001",
      "version": "0.2",
      "sha256": "<64 hex>",
      "status_at_implementation": "Reviewed (agent)",
      "dn03_provisional": true,
      "requirements": ["SPEC-001-R-001", "SPEC-001-R-002", "SPEC-001-INV-01"]
    }
  ],
  "uses_units": ["U-mod-core"],
  "dependencies": [],
  "licence": "LicenseRef-JubelleNext-Proprietary",
  "references": "none beyond the pinned specifications",
  "history": [
    {
      "session": "I-M01-003",
      "env": "ENV-I",
      "role": "author",
      "commits": ["<40 hex>", "<40 hex>"],
      "dates": { "first": "2027-01-04", "last": "2027-01-06" },
      "ai_involvement": "ai-authored",
      "human_contribution": "",
      "spec_pins_used": ["SPEC-001@0.2"]
    },
    {
      "session": "O-2027-01-12",
      "env": "ENV-O",
      "role": "owner-decision",
      "commits": [],
      "dates": { "first": "2027-01-12", "last": "2027-01-12" },
      "ai_involvement": "human-authored",
      "human_contribution": "Owner approved SPEC-001 v0.2 (decision record D-0xx); no code change.",
      "spec_pins_used": ["SPEC-001@0.2"]
    }
  ],
  "notes": ""
}
```
The session IDs, dates and decision number above are invented for the example.

### A.4 `provenance/specs.json` entry (R-28)
`id`, `version`, `title`, `file`, `sha256`, `status`, `status_history` [{`status`, `date`, `record`}], `source` {`repository`, `commit`, `path`}, `copied_in`, `copied_by`, `superseded_by`; top level: `schema`, `baseline_commit`, `pins` [].

### A.5 `provenance/sessions.json` entry (R-20)
`id`, `env`, `role`, `dates` {`start`, `end`, `interruptions` []}, `prompt` {`path`, `sha256`, `notes` [{`path`, `sha256`}]}, `permitted_inputs` [], `platform_session`, `model`, `service_terms`, `commits` [], `deviations` [{`date`, `what`, `reviewed_by`, `outcome`}], `taint` [taint IDs], `hand_back` {`path`, `sha256`}.

### A.6 `provenance/taint.json` entry (R-89)
`id`, `who` (ledger ID or person), `units` [], `findings` [], `how` (enum), `date`, `recorded_by`.

## Appendix B: scan report schema (R-79, R-80)
No field holds free text. Every string is a pattern or an enumeration value.
| Field | Type and constraint |
|---|---|
| `schema` | `"major.minor"` |
| `run_id` | `S-` + date + `-` + 3 digits |
| `gate` | `M01`…`M23`, `REL-<version>`, or `INTERIM` |
| `subject` | {`commit`: 40 hex, `snapshot_sha256`: 64 hex, `spec_snapshot_commit`: 40 hex or null (R-122)} |
| `corpus` | {`version`: `CV-` + 3 digits, `manifest_sha256`: 64 hex, `groups`: {G1…G4: array of {`project`: from a fixed list kept with the deny-list, `version`: version pattern}}} |
| `tools` | array of {`name` (fixed list), `version`, `sha256`} |
| `parameters` | {`k`, `t`, `w`, `r_min`, `g`, `containment_pct`, `txt_words`, `txt_chars`, `hash_lines`, `id_subwords`, `id_chars`, `id_max_files`, `id_min_shared`, `hash_seed`}: integers |
| `filter_version`, `calibration` | {`version`, `date`, `result`: `pass`} |
| `canary` | `detected` or `missed` |
| `index_check` | `pass` or `fail` (R-127) *(0.2, R11 M3)* |
| `self_recall` | {`found`: integer, `sampled`: integer} (R-127) |
| `coverage` | per lane: {`files_examined`: integer, `files_skipped`: array of {`path` (existing in subject), `reason`: enum `binary`, `encoding`, `parser-failure`, `too-large`}} |
| `counts` | per lane: {`candidates`, `F0`, `F1`, `F2`, `F3`, `pending`, `remembered_dismissals`}: integers |
| `findings` | array of {`id`: `F-` + run ID + 3 digits, `path` (existing in subject), `lines`: [first, last] within the file, `lane`: enum, `size`: integer, `size_unit`: `tokens` or `lines`, `similarity_pct`: integer 0–100, `group`: a non-empty list of `G1`…`G4` (every group with a matching corpus file; *0.2, review R11 M9, m8*) (or absent if Q-906-04 says so), `state`: `pending`, `F2`, `F3`, `proposed_class`: enum, `reason`: enum} |
| `status` | `no match`, `matches under review`, `not run` (R-97) |
| `previous_report_sha256` | 64 hex or null (R-82) |
| `limits` | the constant sentence of R-54 (a fixed value, checked by the validator) |

**Fixed reason vocabulary** (`reason`): `idiom`, `public-standard-derived`, `registered-dependency`, `coincidental-short`, `structure-and-names-match`, `long-verbatim`, `comment-verbatim`, `data-file-identical`, `distinctive-identifiers`, `owner-specified-text` (R-76 (e); *0.2, review R11 M9*), `under-review`.

## Appendix C: worked example of normalisation and winnowing (invented code)
The code below is invented for this specification and taken from no program.

**Our file** (lines 10–14 of an invented `engine/core/bars.cpp`):
```cpp
// Returns the number of beats left in the bar.
int beatsLeft(int beatIndex, int beatsPerBar) {
    if (beatIndex >= beatsPerBar) return 0;
    return beatsPerBar - beatIndex;
}
```
**A "pseudo-foreign" file in the calibration corpus** (invented, renamed):
```cpp
int remaining(int pos, int len) {
  if (pos >= len)
    return 0;
  return len - pos;
}
```
**L-TOK normalisation (R-70)** gives the same 25-token stream for both:
`int ID ( int ID , int ID ) { if ( ID >= ID ) return NUM ; return ID - ID ; }`
(the comment is removed and sent to L-TXT, where its 9 words meet the 8-word threshold of R-73 and are compared on their own.)

**Fingerprinting with toy parameters** (k = 5, w = 4, so t = w + k − 1 = 8; the real proposal is k = 20, t = 40). The 25 tokens give 21 five-token k-grams, numbered 0 to 20 *(0.2, review R11 m5: was 24 and 20)*. For brevity the walk-through uses the first 20 of them; suppose their hashes are (values made up for illustration):
`77 74 42 17 98 50 17 98 8 88 67 39 77 74 42 17 98 50 23 61`
Winnowing takes each window of 4 consecutive hashes and keeps its minimum, the rightmost one on a tie, recording each kept position once:
- windows 0–2 keep 17 at position 3; window 3 (17 98 50 17) keeps the rightmost 17, at position 6; window 4 keeps it again;
- windows 5–8 keep 8 at position 8;
- windows 9–11 keep 39 at position 11;
- windows 12–15 keep 17 at position 15;
- window 16 keeps 23 at position 18.
The fingerprints are **(17, 3), (17, 6), (8, 8), (39, 11), (17, 15), (23, 18)**: 6 of the 20 hashes shown. Both files yield the same set, so the region is found, and each position maps back to a token, and each token to a line in **our** file (lines 11–14). With the real thresholds (t = 40, R_min = 60; R-71, R-72), a 25-token region is too short, so this tiny function on its own would **not** be a candidate; the example shows the mechanism, not a finding. The report, if it were one, would contain only `engine/core/bars.cpp`, lines 11–14, lane L-TOK, size 25 tokens, the similarity, the group and the state: never the pseudo-foreign text.

## Appendix D: traceability
| Source requirement | Covered by |
|---|---|
| BR §9 "originating approved specification" | R-06, R-07, R-28 to R-33 |
| BR §9 "authoring environment" | R-08, R-20 to R-23 |
| BR §9 "dependencies", "license"; register | R-09, R-10, R-35 to R-40 |
| BR §9 "implementation history" | R-08, R-24, R-25 |
| BR §9 "tests" | R-11 (via SPEC-901-R-13) |
| BR §9 "external references" | R-12 |
| BR §9 AI involvement, human contributions; no ownership claims | R-08 items 6–7, R-26, R-13, R-19 |
| ARCH-R-59 record contents; CI failures (no record; spec status; unregistered dependency) | R-05 to R-12; PV-01, PV-04, PV-07 |
| ARCH-R-60 isolated environment; only place with the corpus; report boundary | R-59, R-61, R-79, R-80, R-123, R-127 |
| ARCH-R-60 operator writes neither specifications nor code (dedicated operator) | R-63, R-124, INV-11 |
| Clean-room channel from coordinator classes to implementers (prompts, commits) | R-125, R-128, PV-17, PV-18, INV-12 |
| Outside code reached by web access | R-60, R-129 |
| Legacy code (G2) handling | R-56, R-132, R-76 (e) |
| ARCH-R-60 operators; agents see only "review this location" | R-63, R-64, R-92 |
| ARCH-R-60 before each milestone and release; built and validated in M01 | R-96, R-109 |
| ARCH-R-60 a match blocks until a human reviews it | R-86, R-97, R-98 |
| ARCH-R-60 limits documented; no legal clearance | R-54, R-13 |
| BENCH-T §4 item 3 | PV-01 to PV-18; R-38; R-98 |
| SPEC-901-R-137 item 8 | Table 3 (PV-01, PV-04, PV-07) and R-48 |
| SPEC-901-R-138 statuses | R-97 |
| SPEC-901-R-15 (b) | R-32 (PV-04) |
| SPEC-901-R-117, INV-03 | R-45, R-46 |
| SPEC-000 §5 hand-over | R-28 to R-31, R-119 |
| COM-013 / COM-015 / COM-047 / COM-048 / COM-049 / COM-011 / COM-050 | §5.6 / §5.1–§5.5, §5.7 / R-13, R-54 / §5.9–§5.15 / R-38 to R-40 / R-39 / R-59, R-62, R-112, R-113 |
