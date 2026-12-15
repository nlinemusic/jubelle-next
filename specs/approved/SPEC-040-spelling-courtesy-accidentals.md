# SPEC-040: Pitch spelling, accidental state and courtesy accidentals

| Field | Value |
|---|---|
| ID | SPEC-040 |
| Title | Pitch spelling (when Jubelle chooses a spelling, the shared spelling service, written spelling in transposed and concert layouts, written-key simplification); accidental state (which accidentals are printed, per staff and per bar); courtesy (cautionary) accidentals (rules, presets, overrides, parentheses); microtonal accidental display at the M06 level; the S0 sub-step contract (context, reach, invalidation); targets and tests |
| Status | **Reviewed (agent)** |
| Version | 0.3 |
| Date | 9 Dec 2026 (0.1, 0.2); 10 Dec 2026 (0.3) |
| Authoring session | `sessions/2026-12-09-A-SPEC-040-spelling-accidentals.prompt.md`, fresh specification agent |
| Reviewers | R20 (fresh agent, `reviews/SPEC-040-review-R20.md`): 0 Blocker, 9 Major, 10 Minor; all Majors applied in 0.2 |
| Roadmap | order 19; milestone **M06** ("accidentals (with the courtesy-accidental rules engine)"; "microtonal accidental display (NOT-051)"); the courtesy-accidental interface is M13 |
| Depends on | SPEC-001 v0.4 **Approved (owner)** (R-003, R-004, R-015, R-020, R-052, R-054 to R-057, R-086, R-108 to R-112, R-143, R-154; OD-901 Q-14); SPEC-030 v0.2 (R-01, R-02, R-03, R-06, R-11, R-40, R-41, R-50, R-110 EQ-09, R-112, §5.9); SPEC-032 v0.2 (R-10, R-12, R-14, R-23, R-26, R-27, R-28, R-68, R-70, PT-032-01, PT-032-04, PT-032-10); SPEC-021 v0.6 (R-033, R-035, R-036, R-056 via M, R-122, R-128 to R-137, R-232, C-21-12); SPEC-012 (R-53, R-109); SPEC-013 (R-76, C-13-09); SPEC-141 (R-11, R-12); SPEC-900; SPEC-901 (R-25 to R-29, R-38, R-55, R-69) |
| Feeds | SPEC-033 (S0 sub-step 3 and S1 read the resolved accidentals; S4 places system-start restatements); SPEC-012, SPEC-013 (spelling and accidental services); SPEC-021 (spelling service, state query); SPEC-082/083 (shared-staff accidentals, CND-031); proofreading (APP-106, ARR-022); SPEC-094 (Style dialog page, live examples); SPEC-037 (ornament accidentals, later) |
| Inventory items covered | **Primary:** NOT-029, NOT-058, NOT-059 (rules and examples; the dialog is SPEC-094), NOT-060 (display side), NOT-061 (setting; the menu is SPEC-094), NOT-056 (display side), NOT-051 (display at M06), ENG-085 (spelling part), EQ-09 (SPEC-030). **Shared:** NOT-012, NOT-020 (written spelling and written key), NOT-005 (accidentals on ties), NOT-021 (voices), NOT-036 (grace notes), NOT-042 (cross-staff), NOT-025 (tablature: none printed), ENG-055 (parentheses are part of the note), CND-031, CND-032 (state rules for shared staves), PLY-009 and FIL-007 (spelling service for MIDI), FIL-006 (export of derived accidentals), APP-106 and ARR-022 (queries for proofreading), ARR-052, ARR-053 (principles reused by SPEC-142). |

## 0. Summary for the owner (plain language)
1. **Your spellings are kept.** Every note is stored with its spelling (SPEC-001). Jubelle only *chooses* a spelling when nobody has: MIDI input, MIDI import, "Respell automatically", and a few transposition cases. MusicXML import keeps the file's spellings. Your own respellings and written-spelling overrides always win.
2. **Transposed parts are worked out, never stored.** A B♭ trumpet part is the concert music moved up a major second, and when the written key would have too many sharps or flats it switches to the simpler key (your decision of 9 Dec, OD-901: automatic, with a per-instrument override). The notes follow the key they are shown in.
3. **Which accidentals print follows the standard rule** (Gould, Read): an accidental lasts to the end of the bar, for that note in that octave, on that staff, in every voice. A tied note does not repeat its accidental in the next bar, but a later note of the same pitch in that bar does.
4. **Courtesy accidentals** are extra reminders. Each rule is a separate switch with a small live example: how many bars back to look (1 to 4), other octaves, the instrument's other staves (piano), after grace notes, after clef and key changes, and (new, off) clashes with other instruments. Three presets: Off, Standard, Thorough. One score switch turns them all off, and switching it off returns the page exactly to how it looked before.
5. **Your own marks win:** a courtesy accidental you add, hide or put in brackets stays (as in the version you tested), until you change that note's pitch, which resets it (SPEC-021-R-232, added in the new design so that an old mark can't hide a needed accidental).
6. Questions for you are in §10.1: whether courtesy accidentals are on for new scores (the version you tested had them off, and they stay off until you decide; this spec recommends Standard on), the contents of the presets, and three smaller ones.

---
## 1. Scope and non-goals

### 1.1 Scope
1. Where spellings come from, and the precedence of stored spellings and overrides (§5.1).
2. The **spelling service**: the line-of-fifths algorithm, its modes and tie-breaks; SPEC-040 becomes its owner (§5.2).
3. **Written spelling** in transposed layouts, the written key and its simplification, concert layouts and octave transposition (§5.3).
4. **Accidental state**: which accidentals are required (§5.4).
5. **Courtesy accidentals**: rules, presets, overrides, parentheses (§5.5, §5.6).
6. Microtonal accidental display at the M06 level (§5.7).
7. The S0 sub-step contract for SPEC-032 (context, reach, style footprint, invalidation), services for other specs, determinism (§5.8, §5.9).

### 1.2 Non-goals (and where they go)
| Topic | Owner |
|---|---|
| Accidental glyph placement, stacking columns, collision with dots and seconds | SPEC-033 (S1) |
| Key-signature drawing, cancellation naturals in the key signature | SPEC-033 |
| Courtesy keys, clefs and meters at system ends: visibility, widths, horizontal placement *(0.3, R24: was "SPEC-033, SPEC-035" in the row above; C-034-03, C-035-05)* | SPEC-034 (R-43); the staff lines under them SPEC-035 (R-30); their glyphs SPEC-033 |
| Editing commands (respell, transpose, accidental commands) and what they store | SPEC-021 (this spec supplies the algorithm and the state query) |
| Courtesy-accidental dialog, menu toggle, live-example rendering | SPEC-094 (this spec supplies the rule list and example content, R-91) |
| Shared-staff accidentals in condensing in detail | SPEC-083 (this spec supplies the state merge rule, R-55) |
| Ornament and trill-auxiliary accidentals; cue-note accidentals | SPEC-037, SPEC-080 (they use the state query, R-82) `[confirm]` |
| Chord-symbol spelling | SPEC-021-R-148, SPEC-039 |
| Proofreading checks themselves | SPEC-09x proofreading (this spec supplies queries, R-83) |
| Microtonal systems beyond quarter tones; custom microtonal key signatures | later milestone `[confirm]` C-040-09 |

---
## 2. Inputs used
- `inputs/user/2026-11-14 Requirements (authoritative).md` [REQ], "Automatic courtesy accidentals": determine automatically when they appear; customizable rules; update automatically on edits; an option to enable or disable; built into the engine, no plug-in. "Built-in chord identification": "Recognize inversions and enharmonic spellings".
- `inputs/screened/feature-brief.md` [FB]: §F (courtesy-accidental interface: presets, live example per rule, on/off); §R and §Y (presets Off / Standard / Thorough, live example under each rule, menu toggle); §S (engraving checklist: "courtesy accidentals after a bar with an accidental, and across octaves and staves of the same instrument"; "simplest enharmonic spelling"; no accidental collisions); §T (Enharmonic spelling menu); §AA (courtesy parentheses are part of note outlines); §AF ("Add courtesy accidentals automatically", **off by default**, "Also in other octaves", updated live, switching off removes them; later rule types "only across a system break" and "keep for two bars"); §AG (rules as delivered: 1 to 4 bars, default 1; the instrument's other staves, default off; parentheses default off, display only, never stored, user-added parentheses kept, needed accidentals never parenthesised); §AI ("switching every courtesy option off returns the score to exactly how it looked before"); §W (Proofread: "cautionary needed", "doubly augmented spellings").
- `inputs/screened/big-band-harmony-requirements.md` [BBH] §2.10: fewest symbols; respect the key signature; descending chromatic lines in flats; avoid B♯, C♭, E♯, F♭; intervals look the way they sound; spell per player as written.
- `inputs/screened/condensing-requirements.md` [CR] "Accidentals and spelling": one accidental state per shared staff; courtesy rules look at the shared staff's previous bar; condensing never respells.
- `DECISIONS.md` Part 3: OD-901 (SPEC-001 approved; Q-14 written key simplified automatically, per-instrument override).
- `FEATURE_INVENTORY.md`, `ROADMAP.md` §M06.
- **Literature** (practices restated in our own words; section names, not page numbers, are cited, `[confirm]` C-040-10):
  - Elaine Gould, *Behind Bars* (Faber Music, 2011), Part I, chapter "Accidentals" (duration of an accidental in the bar, octave scope, tied notes across barlines and systems, cautionary accidentals and their brackets, accidentals in multiple voices, grace notes, microtones) and the chapter on transposing instruments and key signatures in scores and parts [Gould].
  - Gardner Read, *Music Notation: A Manual of Modern Practice* (2nd ed., 1969), chapter on accidentals [Read].
  - Ted Ross, *The Art of Music Engraving and Processing* (1970), section on accidentals [Ross].
  - David Temperley, *The Cognition of Basic Musical Structures* (MIT Press, 2001), chapter "Pitch Spelling and the Tonal-Pitch-Class Representation" (the line of fifths; spelling by proximity to a moving centre; chromatic voice-leading) [Temperley]. D. Meredith, "The ps13 pitch spelling algorithm", *J. New Music Research* 35 (2006), and E. Chew and Y.-C. Chen, "Real-time pitch spelling using the Spiral Array", *Computer Music Journal* 29/2 (2005): cited for the idea of context windows only, as in SPEC-021.
  - W3C Music Notation CG, *SMuFL* 1.4, ranges "Standard accidentals" and "Stein-Zimmermann accidentals (24-EDO)" (glyph names) [SMuFL]; *MusicXML 4.0* `accidental` element and its `cautionary`, `parentheses`, `bracket`, `editorial` attributes [MusicXML].
- No web page was fetched for this draft; the literature is cited from general knowledge of the published books and standards, hence C-040-10.

---
## 3. Design principles (the reasoning)
- **DP1 Spell once, at the source; derive everything else.** A spelling is a musical decision. It is made when a note enters the document (by the user, the file or the service) and is stored (M R-003, R-056). Display never respells stored concert notes; written spellings are an exact, invertible function of the concert spelling, the transposition and the displayed key (§5.3). So a note looks the same on every redraw and in every export.
- **DP2 The line of fifths is the one geometry.** Spellings, keys, transposition intervals and enharmonic shifts are all integers on the line of fifths (Temperley): a spelling is a position p; a key is a position k; transposition adds a constant; an enharmonic respelling adds ±12. Every rule in this spec is integer arithmetic on it, which makes it exact and deterministic (SPEC-002 D1).
- **DP3 A reader model defines "required".** An accidental is **required** when a musician reading the printed bar by the standard rule (§5.4) would otherwise play a different pitch. This gives an independent oracle for tests (T-040-20): a simple reader recovers every pitch from the printed page.
- **DP4 Courtesy is pure addition.** Courtesy rules only *add* accidentals on notes that need none; they never remove or change a required one, and they never change the music. Together with deterministic layout, switching them all off restores the earlier page exactly (FB §AI; R-53).
- **DP5 Locality.** Everything a bar needs from earlier bars is carried in a small entry context with a bounded horizon (≤ 4 bars), so an edit re-resolves only a few bars and early cutoff (SPEC-032-R-27) stops the ripple.

---
## 4. Concepts and definitions
| Term | Meaning |
|---|---|
| **Line-of-fifths position** p | Integer naming a spelling without octave: F = −1, C = 0, G = 1, D = 2, A = 3, E = 4, B = 5; +7 adds a sharp, −7 a flat (F♯ = 6, B♭ = −2, F𝄫 = −15, B𝄪 = 19). Letter = "FCGDAEB"[(p + 1) mod 7]; alteration = ⌊(p + 1) / 7⌋; pitch class = 7p mod 12. Positions −15 … 19 have \|alteration\| ≤ 2. (SPEC-021-R-136 uses the same numbering.) |
| **Fifths of an interval** | For a spelled interval of s diatonic steps and c semitones (M R-004): f = 7c − 12s (P5 → 1, M2 → 2, m3 → −3, P8 → 0). |
| **Key position** k | A standard key's number of fifths (M R-108): D major = 2, E♭ major = −3. The key's diatonic positions are [k − 1, k + 5]; the **key alteration** of a letter is the unique a such that the letter's natural position + 7a lies in that range. Minor and modal keys use their signature's k. |
| **Key window** | SPEC-021-R-136 step 1's 12 chromatic positions: [k − 4, k + 7] for major and signature-only keys, [k − 2, k + 9] for minor (tonic at k + 3, window [μ − 5, μ + 6]). |
| **Displayed pitch** | A note as printed on a staff in a layout: letter, alteration and octave after the written derivation (§5.3), octave transposition and octave lines (M R-086). |
| **Displayed key** | The key signature a staff shows at a position: the written key (§5.3) in transposed layouts, the concert key in concert layouts; **keyless** when the instrument's key-signature policy is "no key signature" (M R-015) or the key is open/atonal (all key alterations natural). |
| **Pitch slot** | (letter, octave) of a displayed pitch. Accidental state is kept per slot. |
| **Accidental state** | For a staff at a point in a bar: per slot, the alteration a reader assumes (from the key, or the last accidental printed in the bar), or **conflicted** (§5.4). |
| **Required accidental** | An accidental the reader model needs (DP3, R-40). |
| **Courtesy accidental** | An accidental on a note that needs none, added by a courtesy rule (§5.5); also called cautionary (Gould, Read). |
| **Deviation record** | For a slot (or a letter), the most recent alteration that ended a bar differing from that bar's key alteration, and its **age** in bars (§5.8). |
| **Horizon** H | The largest number of earlier bars any enabled courtesy rule looks at; H ≤ 4. |
| **Resolved accidental** | S0 output per note: shown or not; **reason** (`required`, `courtesy:<rule>`, `override`, `tieRestate`); alteration shown; glyph name; enclosure (none, parentheses, brackets). |

---
## 5. Normative requirements
Requirement IDs are `SPEC-040-R-nn`. "M R-nnn" abbreviates SPEC-001-R-nnn; "E R-nnn" SPEC-021-R-nnn; "S-030" and "S-032" the stage specifications.

### 5.1 Where spellings come from
*Covers NOT-056 (display side), ENG-085 (spelling), CND-032; M R-003, R-054 to R-056, R-111.*

**SPEC-040-R-01 Stored spelling wins.** The displayed spelling of a pitched note MUST be: in a concert layout, its stored concert spelling; in a transposed layout, its written-spelling override (M R-055) if it has one, else the derivation of §5.3. No style setting, courtesy rule, condensing (CND-032), layout or view change MAY respell a stored note. *Reasoning:* DP1; the owner's own respellings must survive every redraw.

**SPEC-040-R-02 When Jubelle chooses a spelling.** A spelling MUST be chosen automatically only in the situations below, each by the stated rule; in every other situation the spelling supplied with the pitch is stored unchanged.

| Situation | Rule | Owner of the command |
|---|---|---|
| Letter-name entry in step time | key alteration of the displayed key for that letter (E R-033); or the bar's current state for that letter and octave when `letterUsesBarAccidentals` is on (state query, R-82) | SPEC-021 |
| Accidental commands; semitone up/down | E R-035, R-036 | SPEC-021 |
| MIDI step-time and real-time input | spelling service, `stepTime` mode (R-11) | SPEC-021 |
| "Respell automatically"; MIDI file import | spelling service, `batch` mode (R-11) | SPEC-021-R-135; SPEC-013-R-76 |
| MusicXML import | the file's `step` and `alter` are stored as they are; never respelled | SPEC-012 |
| Transpose by interval, by key, diatonically | exact spelled-interval arithmetic (E R-129 to R-132); the service only for E R-129's overflow fallback and its `simplify` option | SPEC-021 |
| Linked-passage pitch propagation | exact arithmetic (SPEC-141-R-12) | SPEC-141 |
| Paste, copy, explode, implode | spellings copied unchanged | SPEC-021, SPEC-023 |
| Generated parts (Big Band Harmony) | ARR-052, ARR-053 priorities; MAY call the service for candidates | SPEC-142 |
| Written pitch in transposed layouts; the concert/transposed toggle | derivation (§5.3), never stored | this spec |
| Written key of a transposing instrument | R-31 (OD-901, Q-14) | this spec |

**SPEC-040-R-03 Entry in a transposed layout.** *(0.2, R20 M2.)* SPEC-040 owns the conversion **function** for a pitch entered or edited while a transposed layout is shown: the inverse derivation R-33. SPEC-021 owns **when** it is called and what is stored (E R-009). The result MUST display exactly as entered: when R-32 applied to the converted note gives a different written spelling (overflow, R-32 item 1; keyless simplification, item 2), the command stores a written-spelling override equal to the entered pitch (E R-009's override clause; M R-055). E R-009's phrase "with the instrument's spelled interval" MUST be read as R-33 until SPEC-021's next revision (C-040-01). *Reasoning:* both readings show the note as typed, but only R-33 stores the concert spelling that the concert score expects (concert B major, B♭ trumpet in D♭ major, written F: R-33 stores D♯, diatonic in B major; the instrument's interval alone stores E♭ plus an override).

**SPEC-040-R-04 No silent respelling.** Automatic spelling MUST NOT change an existing note's spelling except through an explicit command (Respell automatically, Spell like the key, transposition with `simplify`; E R-135, R-137).

### 5.2 The spelling service (line of fifths)
*Takes over SPEC-021 §12.6 as owner of the algorithm (C-21-12, SPEC-013 C-13-09). Temperley's line of fifths; BBH §2.10; Gould on chromatic spelling.*

**SPEC-040-R-10 Ownership.** SPEC-040 is **authoritative for the spelling algorithm** (R-11 to R-15: candidates, key windows, chromatic rule, context centre, avoidance, chords, tie-breaks). SPEC-021 is **authoritative for which commands call it, with which mode and scope, and what they store** (E R-135, R-137). The algorithm below restates SPEC-021-R-136 step for step; where it is more precise, the difference is listed in R-15, and SPEC-021's next revision SHOULD replace §12.6's steps by a reference to this section (C-040-02). Until then, a disagreement between the two texts MUST be resolved in favour of this section. SPEC-013-R-76 and every other caller use the service unchanged.

**SPEC-040-R-11 Algorithm.** The service MUST spell a sequence of onsets on one staff (each onset: the semitone pitches of the notes starting there, per voice), in the **key domain the caller names** *(0.2, R20 M1)*: concert pitch and the concert key for imports (SPEC-013-R-76) and every caller that stores concert spellings directly; the displayed pitch and displayed key of the staff for commands acting in a layout (E R-135; the caller converts with R-33). The result never depends on which layout happens to be shown, except for such commands. It works in one of two modes: `stepTime` (context = music before the onset only) or `batch` (the whole range, left to right, each decision feeding the context of the next). For each note:
1. **Candidates** C(n): the positions p in [−15, 19] with 7p ≡ pitch class (mod 12) (two or three; \|alteration\| ≤ 2).
2. **Key window** (SPEC-021-R-136 step 1; Q-21-20): w(n) = the candidate inside the key window of the key in force (§4). Keyless and open keys use C major's window. This is the result unless step 3 or 4 applies.
3. **Chromatic rule** *(rewritten in 0.2, R20 M1)*: applies only when w(n) is **not diatonic** in the key (outside [k − 1, k + 5]); diatonic notes keep their key spelling. Neighbouring notes are those of the same voice.
   (a) **Resolution** (`batch` mode only): if the next note is a semitone away and is diatonic, n MUST be spelled a diatonic semitone (minor second) from it: position next + 5 when the next note is higher, next − 5 when it is lower (C♯ before D, D♭ before C; so a lower neighbour D–C♯–D and an upper neighbour C–D♭–C come out right).
   (b) **Approach** (otherwise): if the previous note, at position q, is a semitone away, n MUST be spelled as its chromatic alteration: q + 7 when ascending, q − 7 when descending (C → C♯, D → D♭).
   The result of (a) or (b) is used only if it is in C(n), and is still subject to step 5. *Effect:* raised notes ascending, lowered notes descending (Gould, chromatic spelling; BBH §2.10). The chromatic scale is C C♯ D D♯ E F F♯ G G♯ A A♯ B C upwards and C B B♭ A A♭ G G♭ F E E♭ D D♭ C downwards in C major; in G major … E F F♯ G (E♯ avoided by step 5). *(v0.1's "shares its letter with the previous note" clause, taken from SPEC-021-R-136 step 2, gave C D♭ E𝄫 … and is withdrawn.)*
4. **Context centre:** otherwise, let c be the mean position (an exact rational) of the notes of the same staff, all voices, sounding in the two beats (SPEC-033's beat grouping of the meter) before the onset; if there are none, skip this step. If \|w(n) − c\| > 6, the candidate nearest c MUST be chosen instead (Temperley's moving centre).
5. **Avoidance:** if the result is B♯, E♯, C♭, F♭ or has \|alteration\| = 2, and it lies outside the key window, the next-nearest candidate (to c if step 4 applied, else to the key window's centre k + 1.5, or k + 3.5 for minor) that is not avoided MUST be chosen; if every candidate is avoided, the result stands (BBH §2.10, ARR-053).
6. **Chords:** R-12.

**SPEC-040-R-12 Chords.** Notes sharing an onset on one staff (all voices) MUST be spelled together. Notes fixed by step 3 keep their spelling. For the others, for every candidate a of every note, form the set S(a) that gives each note its candidate nearest a (ties by R-14), plus the fixed notes; choose the S(a) with the smallest sum of \|p − m\| over its notes, where m is the set's mean position (SPEC-021-R-136 step 5: "compact on the line of fifths", so intervals look the way they sound, BBH §2.10); ties: more members inside the key window, then R-14 applied to the lowest note first. Step 5 (avoidance) is then applied to the chosen set as a whole: a set containing an avoided spelling outside the key window loses to any set without one whose sum exceeds it by at most 3 `[confirm]` C-040-03. *Reasoning:* sets generated from one anchor are compact by construction, and there are at most 3n of them, so the search is O(n²) and exact, with no floating point.

**SPEC-040-R-13 Output.** For each note the service MUST return the chosen spelled pitch (in the displayed domain) and a flag `unusual` when the spelling is B♯, E♯, C♭, F♭ or a double accidental outside the key window, for the reports of ARR-020 and ARR-053 and for Proofread (R-83).

**SPEC-040-R-14 Tie-breaks.** Wherever two candidates are equally good, the order MUST be: (1) the key-window candidate; (2) the smaller \|alteration\|; (3) the lower position (flat side). *Reasoning:* fixed by data, never by iteration order (SPEC-032-R-68 item 6). Flat side at the last step follows BBH §2.10's preference for flats in descending and ambiguous chromatic writing.

**SPEC-040-R-15 Differences from SPEC-021 §12.6 (for C-040-02).** (a) The candidate range is fixed at [−15, 19]. (b) The centre is an exact rational mean over the two beats before the onset, all voices of the staff; step 4 is skipped without context. (c) The chord search is R-12. (d) Tie-breaks are R-14. (e) The service works in the key domain the caller names (R-11); callers convert written ↔ concert by R-32 and R-33. (f) *(0.2, R20 M1)* The chromatic rule (R-11 step 3) replaces SPEC-021-R-136 step 2: it applies only to non-diatonic notes, uses resolution before approach, and is subject to avoidance; step 2's "shares a letter" clause is withdrawn. (a) to (e) change no result for a single note with context in a major key; (f) corrects chromatic lines and neighbour notes.

### 5.3 Written spelling, written key and concert layouts
*Covers NOT-012, NOT-020; OD-901 Q-14; M R-015, R-055, R-056, R-086, R-110, R-111; Gould, transposing instruments.*

**SPEC-040-R-30 Concert layouts.** In a concert layout every note MUST be shown with its stored concert spelling; the octave part of a transposition is kept or dropped per the instrument's octave-transposition flag (M R-015), which never changes letters or alterations (an octave has 0 fifths). Written-spelling and written-key overrides are ignored there.

**SPEC-040-R-31 Written key (OD-901, Q-14: automatic, with a per-instrument override).** For an instrument with transposition I (concert = written + I; M R-015), let t = −f(I) (B♭ trumpet t = 2, E♭ alto saxophone t = 3, F horn t = 1, A clarinet t = −3, guitar t = 0). For a concert key k_c (global, or local per M R-110) the **exact written key** is k_x = k_c + t. The **displayed written key** k_w MUST be:
1. the written-key override stored for that instrument and key change, if any (M R-111);
2. otherwise the member of {k_x − 12, k_x, k_x + 12} ∩ [−7, 7] with the fewest accidentals; at a tie (\|k\| = 6, F♯ or G♭ major and their relative minors), **flats when t > 0** (B♭, E♭ and F instruments, as M R-111 states), sharps when t < 0, and the side of k_c when t = 0 `[confirm]` C-040-04 for t < 0 and t = 0.
Modes are carried unchanged. Open/atonal keys stay open. Custom keys (M R-108) are transposed entry by entry exactly, without simplification `[confirm]` C-040-09. *Example:* concert B major (5) for B♭ trumpet gives k_x = 7 (C♯ major); k_w = −5 (D♭ major), as Q-14 described.

**SPEC-040-R-32 Written spelling of a note.** Without a written-spelling override, a note with concert position p MUST be shown at written position w = p + t + d, where d = k_w − k_x ∈ {−12, 0, 12}; in spelled-interval terms, the written pitch is the concert pitch moved by −I and then by d/12 descending diminished seconds (one step, 0 semitones each: D♯ → E♭ for d = −12). Then:
1. **overflow:** if \|alteration(w)\| > 2, w MUST be replaced by whichever of w − 12, w + 12 has \|alteration\| ≤ 2 (E R-129's rule, applied to display);
2. **keyless display:** when the displayed key is open/atonal and `spelling.keylessWrittenSimplify` is on (default on `[confirm]` C-040-05), a written B♯, E♯, C♭, F♭ or double accidental whose concert spelling was none of these MUST be replaced by its enharmonic neighbour (w ± 12) with the smaller \|alteration\|. Instruments with the "no key signature" policy (horns, timpani) are **not** keyless for this rule: their written key k_w still governs d, and only its display is suppressed (Gould: such parts are spelled as in the key, with accidentals).
3. **tie chains** *(0.2, R20 M4)*: a tie continuation MUST show the written letter and alteration of the first note of its tie chain, even where d, overflow or item 2 would give another spelling at the continuation (for example, a tie across a key change at which the written key switches between C♯ and D♭ major). A tie joins identical written spellings (Gould, ties).
The octave follows from the spelled-interval arithmetic (M R-004); octave lines then shift the displayed octave only (M R-086).

**SPEC-040-R-33 Inverse derivation.** A written pitch w entered in a transposed layout MUST be stored as concert position p = w − t − d (with the octave by exact spelled-interval arithmetic), so that R-32 returns w. This is how M R-056's "converted to concert pitch exactly via the spelled interval" is read: the interval in force at that point is I combined with the written key's enharmonic adjustment d. If a written-spelling override is set instead, M INV-023 holds trivially. *Reasoning:* converting by I alone would, under a simplified written key, store a concert spelling that displays as a different (often double-flat) written note, which then needs an override; R-33 is the exact inverse of the derivation that M R-111 requires ("notes then derive written spellings consistent with the written key"), so it reads M R-056 ("via the spelled interval") faithfully and needs no change to SPEC-001 (0.2, R20 M2; P-040-01 is only an optional wording note). Where R-32 would not return w (overflow, keyless simplification, tie chains), R-03 stores an override. `[confirm]` C-040-01 (SPEC-021-R-009 wording).

**SPEC-040-R-34 Changes of instrument and transposition.** The transposition in force at a note is that of the instrument active there (M R-016). Changing an instrument's transposition changes no stored spelling (E R-133); written spellings, written keys and every accidental of that staff are re-derived (R-84).

**SPEC-040-R-35 Consistency with step-time entry (answers C-21-12, first half).** Because key windows are position ranges, shifting a key window by t + d gives the key window of k_w. Hence a note spelled by R-11 step 2 in the concert key displays, in every transposed layout, as the key-window spelling of the displayed written key, which is what step-time entry in that layout would have produced. This MUST hold for every standard key and every catalogue transposition (T-040-12).

### 5.4 Accidental state and required accidentals
*Covers NOT-029 (base rule), NOT-005, NOT-021, NOT-036, NOT-042, NOT-025; Gould, Read and Ross on the duration of accidentals.*

**SPEC-040-R-40 The bar rule (reader model).** For each staff of a layout and each bar, the resolver MUST compute the accidental state and required accidentals as follows.
1. **Scope:** one state per **displayed staff** per bar. Every voice on the staff shares it (Gould, Read: an accidental applies to all voices on its staff). A cross-staff note (M R-048 staff shift) belongs to the staff on which it is printed (Gould). Different staves, including the two staves of a piano, have separate states.
2. **Keys of the state:** pitch slots (letter, displayed octave). An accidental applies only to its own octave (Gould, Read, Ross; see R-45 for the older practice). The octave is the written (displayed) one under every clef, octave-transposing clefs such as treble 8vb included (0.2, R20 m6; how such clefs relate to the instrument's octave transposition is SPEC-001's, `[confirm]`). For a custom key with octave-specific entries (M R-108), the key alteration is per slot.
3. **Initial state** at the bar start: the displayed key's alteration for each slot (keyless: natural).
4. **Order:** events in onset order (flow time); at one onset, the grace notes before it in their order, then the principal notes; grace notes after a principal (M R-052) come after it. Hidden notes (`visible = false`), rests, spaces, unpitched and slash notes are not read and change nothing.
5. **Required:** a note that is not a tie continuation needs a **required** accidental if its alteration differs from the state of its slot, or the slot is conflicted. After it, the slot's state is the note's alteration.
6. **Simultaneous clash:** if notes at one onset (in one chord or in different voices) fall on the same slot with different alterations, every one of them MUST show its accidental, and the slot becomes **conflicted** until the next note on it (which then shows its accidental). *Reasoning:* F and F♯ struck together cannot both be read from one state; Gould asks for both accidentals.
7. **Tie continuations** never need an accidental and do not change the state. So, after a tie across a barline, a later note of the same slot in the new bar MUST show the accidental again (Gould; Read). Within a bar, the tied-from note has already set the state.
8. **Key change inside a bar:** at the change, every slot resets to the new key's alteration (Gould) `[confirm]` C-040-10. **Clef change inside a bar:** the state is kept (an accidental belongs to a pitch, not to a staff line); R-51's `afterClefChange` may restate. **Octave line starting or ending inside a bar** *(0.2, R20 M5)*: every slot whose state at that point differs from the key alteration becomes **conflicted** (as in item 6), so the first later note on that slot shows its accidental, with reason `required`; slots at the key alteration are unchanged. *Reasoning:* the meaning of a displayed octave changes there, so neither keeping nor resetting the state is safe for every reader; marking the altered slots conflicted only adds signs compared with both (v0.1's reset could drop the ♮ on an F5 under a new 8va line after an F♯5) `[confirm]` C-040-10.
9. **Staves that print no accidentals:** tablature staves, including tablature mirror staves (M R-020), unpitched percussion and slash staves. A standard-notation mirror staff computes its own state from its displayed content.
10. **Barlines** reset the state (step 3 of the next bar). A bar split by a mid-bar key change is still one bar.

**SPEC-040-R-41 Required means shown.** A required accidental MUST be shown whatever the courtesy settings; only the note's own `force-hide` override hides it (R-60).

**SPEC-040-R-42 Tied notes at the start of a system.** A tie continuation that is the first note of its slot in the first bar of a system, and whose alteration differs from the displayed key's alteration there, MUST show its accidental at the system start per `accidentals.tieRestateAtSystemStart` (`plain`, the default; `parentheses`; `none`) (Gould: the accidental of a tied note is restated at a new system or page) `[confirm]` C-040-10. Because it depends on breaks, S0 only marks each such continuation as a **restatement candidate** and S1/S2 count it in the system-start extra; S4 shows it (S-030-R-02, R-06). It is not a courtesy accidental: the courtesy switch does not affect it.

**SPEC-040-R-43 What is shown.** A shown accidental shows the note's own alteration. Going from a double sharp to a sharp (or double flat to flat) shows ♯ (♭) alone by default; `accidentals.cancelDoubles = naturalPrefix` shows ♮♯ (♮♭), the older practice (Gould describes both; modern editions use the single sign).

**SPEC-040-R-44 Multiple voices.** No per-voice state exists; the extra clarity some editors give to voices in keyboard and divisi writing is a courtesy matter left to overrides `[confirm]` C-040-10. *Reasoning:* the sources agree on a per-staff state; a per-voice state would print accidentals the reader does not need.

**SPEC-040-R-45 Literature differences taken (S-030-R-112).** (a) *Octave scope:* some older editions treat an accidental as valid in every octave of the bar; current practice (Gould, Read) limits it to its octave and recommends a cautionary sign in other octaves. Jubelle follows current practice and offers the cautionary sign as `otherOctaves` (R-51). (b) *Ties across barlines:* some editions let the tied note carry the accidental into the new bar for later notes; Gould restates it. Jubelle restates (R-40 item 7): it can only add a sign, never lose one. (c) *Cautionary brackets:* Read shows cautionary accidentals in parentheses; Gould accepts plain or bracketed signs and prefers restraint. Jubelle shows them plain by default (FB §AG), with `parentheses` as a setting. (d) *How far back a cautionary looks:* Gould's normal case is the next bar; editors of contemporary music go further. Jubelle's `nextBars` covers 0 to 4 bars (FB §AG).

### 5.5 Courtesy accidentals
*Covers NOT-029, NOT-058, NOT-059, NOT-060 (display side), NOT-061; REQ "Automatic courtesy accidentals"; FB §F, §R, §S, §Y, §AF, §AG, §AI; M R-143, R-154.*

**SPEC-040-R-50 Switch, preset and rules.** Courtesy accidentals MUST be controlled by style settings (M R-154): `accidentals.courtesy.enabled` (the score's on/off switch, NOT-061), `accidentals.courtesy.preset` (`off`, `standard`, `thorough`, `custom`) and the rule settings of R-51. The engine MUST read only `enabled` and the rule settings: when `enabled` is false, no courtesy rule runs. Choosing a preset MUST write every rule setting to the preset's values in one transaction (SPEC-021); changing a rule setting MUST set `preset` to the name of the preset whose values now match, else `custom`. Switching `enabled` off and on MUST keep the rule settings. Every rule setting is rule-targetable by instrument scope (S-030-R-60), so that, for example, strings can use Thorough while the rest use Standard. *Default of `enabled` (0.2, R20 M9):* SPEC-040 is the owner of this default (SPEC-030 Appendix A defers to SPEC-040 by its own `[confirm]`). Until the owner answers Q-040-01, it is **`false`**, the behaviour the owner tested (FB §AF). SPEC-030's "true" is that specification's proposal and is not in force (C-040-11).

**SPEC-040-R-51 Rules and presets.** The rules, and the values each preset writes, MUST be:

| Setting (`accidentals.courtesy.…`) | Type, range | Off | Standard | Thorough | Fires on the first note of a slot in the bar (no required accidental, not a tie continuation) when… | Source |
|---|---|---|---|---|---|---|
| `nextBars` | int 0–4 | 0 | 1 | 2 | a deviation record of the same slot, of age ≤ n bars, has a different alteration | FB §AG (1–4, default 1); Gould |
| `maxBeats` | int 0–32 (0 = no limit) | 0 | 0 | 0 | (limits `nextBars`, `otherOctaves`, `otherStaves`) the earlier note lies at most this many beats before the note | Jubelle design (the commission's "within a beat range") |
| `otherOctaves` | bool | off | off | on | the same as `nextBars` for the same letter in another octave; and, in the same bar, an earlier note of that letter in another octave showed an accidental with a different alteration | FB §AF ("Also in other octaves"); FB §S; Gould |
| `otherStaves` | bool | off | off | on | the same as `nextBars` (and `otherOctaves` if on) using the records and earlier notes of the **other staves of the same instrument** in the layout | FB §AG (default off); FB §S |
| `afterGrace` | bool | off | on | on | the note is the principal of a grace group in which a note on its slot showed an accidental | Gould (grace notes are easily missed) `[confirm]` C-040-10 |
| `afterClefChange` | bool | off | off | on | a clef change lies between the last accidental shown on the slot in this bar and the note | Gould `[confirm]` C-040-10 |
| `afterKeyChange` | bool | off | on | on | a key change at or before the note in this bar shows **no** cancellation (hidden by style or per change, M R-109) and changed the key alteration of the note's letter | Jubelle design |
| `otherInstruments` | enum `off`, `sameOnset` | off | off | off | another presented staff of the layout has, at the same onset, a note of the same **concert** letter with a different concert alteration | Jubelle design `[owner]` Q-040-04 |
| `parentheses` | bool | off | off | off | (display) courtesy accidentals are drawn in parentheses; never stored | FB §AG |
| `acrossSystemBreakOnly` *(M07)* | bool | off | off | off | (limits `nextBars`, `otherOctaves`, `otherStaves`) the earlier bar ends the previous system | FB §AF "later rule types" |

"First note of a slot" for the same-bar clauses means the first note of the slot after the triggering note. The registry defaults of the rule settings are Standard's values; the default of `enabled` is Q-040-01's.

**SPEC-040-R-52 What a courtesy accidental is.** A courtesy accidental MUST be added only to a note that is pitched, visible, on a staff that prints accidentals, not a tie continuation, with no required accidental and an `auto` override. It shows the note's own alteration. It updates the state like any shown accidental (no change, since the alteration is the state's). Its reason (`courtesy:<rule>`, the first rule in R-51's order that fired) is part of the resolved result.

**SPEC-040-R-53 Pure addition (FB §AI; DP4).** *(Restated in 0.2, R20 M7.)* (a) For any document and any settings, S0's resolved accidentals (per note, before breaks) with courtesy rules enabled MUST be a superset of those with `enabled` off, and differ only by accidentals with a `courtesy:` reason; tie-restatement candidates (R-42) are the same in both. (b) Switching every courtesy option off MUST give a display list identical to the one before they were switched on (SPEC-901-R-28 item 5). (b) follows from layout being a pure function of the document and its settings (S-032 INV-01), not from (a): on the printed page the superset need not hold, because added widths can move system breaks and with them the tie restatements of R-42.

**SPEC-040-R-54 Bars without notes.** Bars are counted in the flow's written order, rest bars and bars inside multi-bar rests included; a deviation record ages through them. Repeat-aware rules (the first bar of a second ending, the first bar after a backward jump) are not part of M06 `[confirm]` C-040-07.

**SPEC-040-R-55 Shared staves (CND-031; for SPEC-083).** A condensed shared staff has one state, so the bar rule handles F♯ in one player followed by F♮ in the other. When a shared staff's bar follows a bar presented as separate staves (or the reverse), its entry context MUST be the merge of the contributing staves' exit contexts: for each slot, the common record if they agree, else a record marked **conflicted** with the smaller age, which makes the slot's first note show its accidental when courtesy is enabled `[confirm]` SPEC-083.

### 5.6 Overrides, edits and interchange
*Covers NOT-060; M R-054; E R-232, C-21-12; SPEC-012-R-53, R-109.*

**SPEC-040-R-60 Overrides win (M R-054, R-115 level L2).** `auto`: as derived. `force-show`: shown, plain, reason `override`, even when neither required nor courtesy. `force-hide`: not shown, even when required. `courtesy-parentheses` / `courtesy-brackets`: shown with that enclosure, even when required. An explicit glyph: used whenever the accidental is shown (visibility still follows the rules and the other override values). The `parentheses` setting MUST NOT enclose a required accidental (FB §AG "needed accidentals never parenthesised"); a user's override on a required accidental is kept and reported by Proofread (R-83) `[owner]` Q-040-03.

**SPEC-040-R-61 Overrides are local.** The state MUST be updated with the note's true alteration whether its accidental is shown or hidden, so that an override never adds or removes accidentals on other notes.

**SPEC-040-R-62 After edits (E R-232; answers C-21-12, second half).** A note whose override was reset to `auto` by E R-232 MUST be treated exactly as any `auto` note. The resolver MUST NOT change or remove overrides on other notes, even when the context that motivated them has changed (FB §AG "user-added parentheses kept"); Proofread may report them (R-83, `staleOverride`). Turning courtesy off keeps every override. Because courtesy accidentals are derived, every edit updates them in the next layout (NOT-060) with no command.

**SPEC-040-R-63 MusicXML (answers SPEC-012-R-53's `[confirm]`).** On import, `@print-object="no"` MUST become `force-hide` exactly when `wouldShow(note)` (R-82) is true in the imported full-score layout. On export, a shown accidental MUST be written with: no attribute for `required`; `@cautionary="yes"` for `courtesy:*` and for `force-show`, plus `@parentheses="yes"` when enclosed in parentheses; `@bracket="yes"` for brackets; `@smufl` for an explicit glyph. The derivation exists from M06, so SPEC-012-R-109 may then declare `accidental` support.

### 5.7 Microtonal and special accidentals (NOT-051, display at M06)
**SPEC-040-R-70 Rational alterations.** Alterations are rationals (M R-003); the state and every rule MUST compare them exactly. A quarter-tone note follows the same bar rule and courtesy rules as any note.

**SPEC-040-R-71 Default glyphs.** Without an explicit glyph, the shown accidental MUST be the SMuFL glyph for its alteration: −3 `accidentalTripleFlat`, −2 `accidentalDoubleFlat`, −3/2 `accidentalThreeQuarterTonesFlatZimmermann`, −1 `accidentalFlat`, −1/2 `accidentalQuarterToneFlatStein`, 0 `accidentalNatural`, +1/2 `accidentalQuarterToneSharpStein`, +1 `accidentalSharp`, +3/2 `accidentalThreeQuarterTonesSharpStein`, +2 `accidentalDoubleSharp`, +3 `accidentalTripleSharp` (names `[confirm]` C-040-08 against SMuFL 1.4). Any other alteration without an explicit glyph MUST be drawn with the glyph of the nearest listed alteration (ties toward 0) and listed once in the layout warnings ("3 notes have no accidental symbol for their tuning; set one in Properties").

**SPEC-040-R-72 Spelling.** The spelling service and R-31 handle the 12-tone part only. A microtonal note keeps its stored spelling; its written spelling is R-32 applied to its integer part, with the fractional part kept (integer part = alteration rounded toward zero) `[confirm]` C-040-09. Microtonal key signatures and systems beyond quarter tones are later (C-040-09).

### 5.8 The S0 sub-step: contract for SPEC-032
*Answers SPEC-032-R-70's obligations and C-032-03 for SPEC-040; S-030-R-03, R-06, R-11.*

**SPEC-040-R-80 Declaration.** SPEC-040's work is S0 sub-step (2) (S-030-R-11), run per **staff-bar** (S-032-R-10; lead SPEC-033):

| Item | Declaration |
|---|---|
| Unit | staff-bar (staff ID, bar ID) of a presented staff in a layout |
| Reads | the staff-bar's content; cross-staff notes printed on this staff (from partner staff-bars of the same bar); the staff's entry context (R-81); the **entry contexts and same-bar content of the instrument's other presented staves** when `otherStaves` is on; the same-bar content of **every presented staff** of the layout when `otherInstruments` ≠ `off`; P's per-staff part (pitch mode, transposition in force, octave-transposition flag, key-signature policy, written-key overrides, condensed staff set); the key map, clef changes and octave lines touching the bar; meter (beats, for R-11 step 4 and `maxBeats`); S0.1's result for the bar |
| Reach | own bar; partner staves of the same instrument, same bar; all presented staves of the same bar only when `otherInstruments` is on. No later bar is read. For the planner (S-032-R-23) the reach of an input change is: those units, plus, when `otherStaves` is on, the partner staves' **next** bar (whose entry contexts change), plus every **mirror staff** (M R-020) presenting the staff. *(0.2, R20 M8. Amends S-032-R-10's S0 row, which lists partner staff-bars but not their entry contexts, the partner next bar, mirror staves or the all-staves read; C-040-13.)* |
| Style footprint | `accidentals.*`, `spelling.*` (Appendix A), resolved per staff scope (S-032-R-28) |
| Fonts | none (geometry-free, S-030-R-06; S-032-R-25) |
| Outputs | per note: displayed spelled pitch and the resolved accidental (§4); per staff-bar: the exit context; the list of tie-restatement candidates (R-42) for S1/S4 |
| Rounds | none |
| Warnings | R-71 (no symbol for a tuning) |

**SPEC-040-R-81 Context content and equality.** SPEC-040's part of the S0 context of a staff at a bar start MUST hold exactly:
1. **slot records:** slot → (alteration or `conflicted`, age in bars 1…H, and, only when `maxBeats` > 0, distance in beats from the note to the end of its bar as an exact rational (0.2, R20 m4)), for each slot whose last note within the horizon ended its bar with an alteration different from that bar's key alteration. *(0.2, R20 M6.)* A slot's **end-of-bar result** is the alteration of the last note **sounding** on that slot in the bar, tie continuations included (so F♯ tied from bar 1 into bar 2 leaves a record at the end of bar 2, and an F in bar 3 gets its reminder under `nextBars` = 1); the bar state used for required accidentals (R-40 item 7) is unchanged;
2. **letter records** (only when `otherOctaves` is on): letter → (alteration or `conflicted`, octave, age, beat distance when `maxBeats` > 0), defined in the same way over any octave;
3. **tie-chain spellings** *(0.2, R20 M4)*: for each tie continuing into the bar, the written letter and alteration of its chain's first note (R-32 item 3), present only in transposed layouts and only when it differs from what R-32 would give at the continuation.
H is the largest horizon of the rules resolved for the staff (`nextBars`), and 0 when courtesy is disabled, so the slot and letter records are then empty (item 3 is independent of courtesy). The exit context of bar b is built from the entry context by adding 1 to every age, replacing the record of every slot and letter that occurs in bar b by its end-of-bar result (or removing it when that result equals the key alteration), and dropping records older than H. Equality is equality of the canonical sorted lists with exact rationals. The key, clef and tie facts are read from the snapshot or shared with SPEC-033's part of the context, never duplicated here `[confirm]` C-040-06. *Reasoning:* only facts a later bar actually reads are carried, so after at most H + 1 unchanged bars the exit context equals the old one and early cutoff stops the ripple (DP5).

**SPEC-040-R-82 Services.** Through the notation-resolver interface (S-030-R-06), callable for any range without layout geometry, the engine MUST offer: `spell(onsets, staff, mode)` (R-11 to R-13); `writtenKey(instrument, position)` (R-31); `displayedPitch(note, layout)` (R-30, R-32); `concertFromWritten(pitch, staff, position)` (R-33); `stateAt(staff, position, layout)` (the state of every slot just before a position, for E R-033's `letterUsesBarAccidentals` and for ornament and cue accidentals, SPEC-037, SPEC-080); `resolvedAccidentals(range, layout)`; `wouldShow(note, layout)`.

**SPEC-040-R-83 Queries for Proofread (APP-106, ARR-022).** The resolver MUST be able to list, for a range: `hiddenRequired` (a `force-hide` on a required accidental); `enclosedRequired` (a user enclosure on a required accidental); `staleOverride` (a `force-show` or enclosure on a note where no rule would show an accidental); `cautionaryNeeded` (notes where the Thorough rules would add a courtesy accidental that the current settings do not); `unusualSpelling` (R-13's flag on displayed spellings); `misleadingInterval` (consecutive notes of one voice whose written interval is augmented or diminished, e.g. an augmented second that looks like a third, ARR-022). The checks, thresholds and wording are the proofreading specification's.

**SPEC-040-R-84 Invalidation.** Before early cutoff, the following changes MUST make the listed SPEC-040 units candidates (S-032-R-20, R-23); the context chain (S-032-R-26) then runs until the exit context is unchanged. *(0.2, R20 M8.)* **Context chain across staves:** when the exit context of (s, b) changes, (s, b + 1) MUST become a candidate and, when `otherStaves` is on, so MUST every partner staff's (p, b + 1), because it reads s's entry context there (R-80); a recomputed (s, b) also makes every mirror staff of s at b a candidate.

| Change | Staff-bars re-resolved |
|---|---|
| A note's pitch, spelling, override, visibility, voice, onset or grace group in staff-bar (s, b) | (s, b); the staff it is printed on if cross-staff; mirror staves of s at b; the instrument's other staves at b, and at b + 1 through the context chain, if `otherStaves`; every presented staff at b if `otherInstruments` |
| A tie added or removed (inside a bar, or across barline b \| b + 1) | every staff-bar containing a note of the tie, and their mirror staves (0.2) |
| A mirror staff added, removed or its staff type changed; a staff's type or definition changed (standard ↔ tablature, M R-020) *(0.2)* | every staff-bar of that staff in the layouts presenting it |
| A condensing change, or a change of a system's condensed staff set (CND-031; P's per-system parts) *(0.2)* | the staff-bars of the shared and contributing staves in the bars where the presentation changes, and the first bar after each such change (R-55's entry merge) |
| A staff shift (cross-staff) | the home and the printing staff-bars |
| A key change (global, or local per M R-110) added, removed or edited, or its cancellation shown or hidden | every staff in its scope from the change to the next key change (key-map input, S-032-R-20 item 1) |
| A written-key override; an instrument's transposition; an instrument change | that instrument's staves in transposed layouts, from the change to the next key change or instrument change |
| The layout's concert-pitch flag | the layout's staves whose instrument has a transposition or an octave-transposition flag |
| A clef change | the bar containing it |
| An octave line | the bars it touches |
| Bars inserted, deleted or moved | the new bars, and the first bar after the edit on each staff |
| A meter change | the bars from the change to the next meter change, only where the staff's `maxBeats` > 0 or a spelling call is pending |
| A setting of the footprint, in a scope | every staff-bar in that scope (S-032-R-28) |
| Breaks, locks, spacers, fonts, annotations, link marks (linked-passage propagation arrives as ordinary note edits, S-032-R-21) | none (tie restatements are re-decided in S4) |

With the Standard preset, a one-note edit therefore recomputes at most 1 + (H + 1) = 3 staff-bars of its staff before cutoff, within S-032 PT-032-10's "S0 ≤ 3 staff-bars plus context propagation".

**SPEC-040-R-85 Determinism.** Every SPEC-040 computation MUST use integer and exact rational arithmetic only (no floating point); iterate maps in canonical key order; and process notes in R-40 item 4's order, breaking remaining ties by voice number, then by position in the chord ordered by displayed pitch (lowest first), then by note ID. Results are D1 (S-030-R-121; S-032-R-68).

### 5.9 House styles and live examples
**SPEC-040-R-90 House-style values.** Each built-in house style (S-030 §5.8) MUST set every Appendix A setting explicitly. Proposed for all built-in house styles: rule values of the Standard preset, `parentheses` off, `tieRestateAtSystemStart` `plain`, `cancelDoubles` `plain`; `enabled` per Q-040-01 `[owner]` Q-040-02.

**SPEC-040-R-91 Live examples (NOT-059).** Each rule of R-51 and each display setting of Appendix A MUST have a fixed **example document** (Appendix B), part of the setting's registry descriptor, which the Style dialog (SPEC-094) lays out with the rule on and off. The example MUST show an accidental with the rule on and none (or the other form) with it off (T-040-51).

---
## 6. Invariants
- **SPEC-040-INV-01** Display never changes stored spellings (R-01, R-04).
- **SPEC-040-INV-02** In every layout, the reader model R-40 applied to the printed result recovers every visible pitched note's alteration, unless a `force-hide` override is present (DP3).
- **SPEC-040-INV-03** *(restated in 0.2, R20 M3)* (a) Entry round trip: a written pitch entered in a transposed layout displays as entered (R-32 ∘ R-33 is the identity on written positions, with R-03's override where R-32 would replace the result). (b) R-33 ∘ R-32 is the identity on concert positions for which R-32 applied none of items 1 to 3. (c) Both directions preserve semitone pitch, and R-32 never yields \|alteration\| > 2 for an input with \|alteration\| ≤ 2. (d) The two notes of every tie show the same written spelling.
- **SPEC-040-INV-04** Courtesy accidentals are a pure addition (R-53); an override affects only its own note (R-61).
- **SPEC-040-INV-05** A staff-bar's resolved accidentals depend only on the reads of R-80; the exit context contains every fact a later bar reads (S-032-R-26).

## 7. Operations and behaviours
- **Toggle "Courtesy accidentals"** (menu, NOT-061): sets `enabled`; one undoable transaction; the page updates in the next layout.
- **Choose a preset; change a rule** (NOT-058, NOT-059): R-50; one transaction; Properties shows the value's source (S-030-R-52).
- **Accidental override commands** (force show, hide, brackets, parentheses, glyph): SPEC-021 commands on M R-054; displayed per R-60.
- **Errors and warnings:** none of these operations can fail on valid values; out-of-range values follow S-030-R-43. The only layout warning is R-71's.

---
## 8. Performance and quality targets
Shares of SPEC-032's budgets (PT-032-01, PT-032-04, PT-032-10), on the reference machines of SPEC-900; all figures are estimates from the nature of the work (a few integer operations per note), to be measured at M06 `[confirm]` C-040-14.

| ID | Target | Measured on | Statistic | Limit |
|---|---|---|---|---|
| PT-040-01 | SPEC-040's part of S0 for a one-note edit, including the context chain to cutoff (Standard preset) | ORCH-40×300 | p95 | ≤ 0.15 ms (of S0's 0.5 ms in PT-032-01) |
| PT-040-02 | SPEC-040's part of S0 in a full layout, default workers | ORCH-40×300 | median | ≤ 50 ms (of S0's 150 ms in PT-032-04) |
| PT-040-03 | Units re-resolved for a one-note edit, Standard, no other change | any | count | ≤ 3 staff-bars of the edited staff (+ its mirror staves, and partner staves at the same bars when `otherStaves`) |
| PT-040-04 | Spelling service, `batch` mode | BB-18×200 (≈ 26 000 notes) | median | ≤ 60 ms in total (MIDI import share, SPEC-013) |
| PT-040-05 | SPEC-040's part of one S0 context | ORCH and BB profiles | p99 | ≤ 256 bytes (inside PT-032-09) |
| PT-040-06 | Written derivation R-32 per note | microbenchmark | mean | ≤ 50 ns |
| — | Quality goal EQ-09 (S-030-R-110): simplest spelling, courtesy accidentals per the chosen preset | §9 goldens; owner M06 check | — | all verified goldens pass |

## 9. Test obligations
Goldens are `verified` (SPEC-901-R-38): each expected result is written by hand from the rule and source cited in the test, and the record names the checker. Property counts follow SPEC-901-R-27 (editing-command family for T-040-20 to T-040-24; incremental family for T-040-40). SPEC-040 adds a **resolved-accidentals dump** (per staff-bar and note: displayed pitch, shown, reason, enclosure, glyph) to SPEC-901-R-69's G10 list `[confirm]` C-040-12.

| ID | Test | Verifies |
|---|---|---|
| T-040-01 | Unit: position ↔ letter, alteration, pitch class for all positions −15…19; f(I) for every catalogue transposition; key alterations for k = −15…15 | §4, R-31 |
| T-040-02 | Service goldens: chromatic scale up (sharps) and down (flats) in C, G (… E F F♯ G) and E♭; chromatic lower neighbour D–C♯–D and upper neighbour C–D♭–C (0.2, R20 M1); C–E–G♯ and the German sixth in C (where compactness and convention may differ, C-040-03); A minor ascending melodic (F♯, G♯); a passage in F♯ major written in C (A♯ by the centre, Temperley's example type); A♭ major arpeggio not G♯–B♯ (BBH §2.10); C7 with B♭ not A♯; diminished seventh chords on each root; 6- and 7-sharp keys (window spellings allowed); every R-14 tie-break | R-11 to R-14 |
| T-040-03 | `stepTime` vs `batch`: a chromatic passing note spelled as a neighbour in step time and as a passing note in batch | R-11 step 3 |
| T-040-10 | Written-key table: 15 major and 15 minor keys × B♭, E♭, F, A, D, G and octave transpositions, hand-computed by R-31, including concert B major → D♭ for B♭ trumpet; written-key overrides; a note tied across a key change where the written key switches (C♯ ↔ D♭ major) keeps one written spelling (0.2) | R-31, R-32 item 3, OD-901 |
| T-040-11 | Property, all keys and catalogue transpositions: (a) every written position −15…19 entered through R-03 displays as entered (with an override exactly when R-32 would replace it); (b) R-33(R-32(p)) = p for every concert position where R-32 applied none of items 1 to 3; explicit cases: concert B𝄪 for B♭ trumpet (overflow), concert A♯3 for horn in an open key (keyless); (c) equal semitone pitch and no \|alteration\| > 2 throughout (0.2, R20 M3) | R-03, R-32, R-33, INV-03 |
| T-040-12 | Property: key-window spellings in the concert key display as key-window spellings of the written key | R-35 (C-21-12) |
| T-040-13 | Metamorphic: concert ↔ transposed toggle changes no G1 data, and toggling back restores G3 (SPEC-901-R-28 item 3) | R-01, R-30 |
| T-040-20 | Property, **reader oracle**: an independent reader (SPEC-901-R-29), written from R-40 alone, reads the resolved-accidentals dump and recovers every visible note's alteration; generated documents (SPEC-901-R-25) with random keys, clefs, octave lines, voices, ties, grace notes, cross-staff notes, transpositions and courtesy settings; documents with `force-hide` excluded | INV-02, R-40 |
| T-040-21 | Property, **minimality**: courtesy disabled, no overrides: removing any shown accidental (except tie restatements) makes the reader oracle fail | R-40, R-41 |
| T-040-22 | Property: (a) pure addition on the resolved-accidentals dump (S0, tie-restatement candidates equal); (b) switching courtesy off restores G3 byte for byte (SPEC-901-R-28 item 5), including documents where the added widths move system breaks (0.2, R20 M7) | R-53, FB §AI |
| T-040-23 | Metamorphic: transposing a whole flow (keys and notes) by an interval that keeps every key within ±7 without simplification and every note within ±2 leaves the set of notes showing accidentals, and their reasons, unchanged | R-40, R-51 |
| T-040-24 | Property: adding any override to one note changes no other note's resolved accidental | R-61, INV-04 |
| T-040-30 | Bar-rule goldens (Gould, Read): duration to the barline; same octave only; tie across a barline then the same pitch later restated; two voices sharing a state; simultaneous F and F♯ both shown and the next F shown; cross-staff note in the printing staff's state; mid-bar key change; mid-bar clef change (state kept); octave line starting mid-bar after F♯5 (the F5 under it shows ♮, and an F♯5 under it shows ♯) (0.2, R20 M5); hidden note ignored; ♯ after 𝄪 (both `cancelDoubles` values); tablature mirror shows none; quarter-tone F then F needs ♮ | R-40, R-43, R-70 |
| T-040-31 | Courtesy goldens, one per rule and preset (Appendix B examples plus: `nextBars` 1 vs 2 over a rest bar; F♯ tied from bar 1 into bar 2, F in bar 3 gets ♮ with `nextBars` = 1 (0.2, R20 M6); right-hand C♯4 added in bar 1 updates the left hand's ♮ in bar 2 incrementally (`otherStaves`, M8); `maxBeats`; piano `otherStaves`; `otherOctaves` in the same and the next bar; `afterKeyChange` with cancellation hidden and shown; `otherInstruments` across a transposing instrument, compared in concert pitch) | R-50 to R-54 |
| T-040-32 | Tie at a new system: restated per each `tieRestateAtSystemStart` value; unaffected by the courtesy switch (G3) | R-42 |
| T-040-33 | Overrides: each M R-054 value on required, courtesy and plain notes; `parentheses` never encloses a required accidental; Proofread queries list the expected notes | R-60, R-83 |
| T-040-34 | Editing: repitching a note with an override shows the derived accidental; other notes' overrides unchanged (with SPEC-021's R-232 test) | R-62 |
| T-040-35 | MusicXML: import of `print-object="no"` with and without a derived accidental; export attributes for each reason; round trip under SPEC-012's projection | R-63 |
| T-040-40 | Incremental = from scratch (S-032 INV-01) on random edit sequences including key changes, transposition and instrument changes, written-key overrides, concert toggles, courtesy settings, condensing on/off, `otherStaves` edits on piano, mirror (tablature and standard) staves, ties inside bars and across key changes, local keys and staff-type changes (0.2, R20 M8) | R-80, R-84 |
| T-040-41 | Read tracer: no SPEC-040 read outside R-80's declaration (S-032 T-032-03) | R-80, INV-05 |
| T-040-42 | Unit counts for single edits (PT-040-03); context equality restored after H + 1 unchanged bars | R-81, R-84 |
| T-040-43 | Platform and thread-count parity of the resolved-accidentals dump | R-85 |
| T-040-50 | PT-040-01 to PT-040-06 on SPEC-900's corpora | §8 |
| T-040-51 | Live examples: each Appendix B example shows the accidental with its rule on and not with it off | R-91 |
| T-040-60 | Owner M06 check (ROADMAP M06, EQ-15): accidentals and spelling items of the FB §S checklist on the owner's charts, with the preset chosen by Q-040-01 | EQ-09 |

---
## 10. Open questions

### 10.1 For the owner `[owner]`
- **Q-040-01 Courtesy accidentals on or off for new scores?** The version you tested had "Add courtesy accidentals automatically" **off by default** (FB §AF); the engraving overview (SPEC-030) proposed **on, Standard**. This spec recommends **on, Standard** for new scores (including imported ones), because your requirement asks Jubelle to decide automatically and your engraving checklist expects them; switching off restores the page exactly. Until you decide, the default is **off**, as you tested it, in every specification (R-50; SPEC-030's "on" is only its proposal).
- **Q-040-02 Preset contents** (R-51): Standard = 1 bar back, same octave only, after grace notes, after a key change without cancellation naturals; Thorough adds 2 bars back, other octaves, the instrument's other staves (piano), after clef changes. Parentheses off in both. Is that what you want?
- **Q-040-03 Your own brackets or "hide" on a needed accidental** (R-60): keep your choice and mention it in Proofread (proposed), or refuse it?
- **Q-040-04 Clashes between instruments** (`otherInstruments`): e.g. flute F♯ against oboe F at the same moment gets a reminder ♮ in the oboe. Offer it as an option, off in every preset (proposed), or leave it out?
- **Q-040-05 Tied note at a new system** (R-42): restate the accidental plainly (proposed, Gould), in parentheses, or not at all?

### 10.2 Items to confirm `[confirm]`
| ID | Item | Where settled |
|---|---|---|
| C-040-01 | SPEC-021-R-009's "with the instrument's spelled interval" to read "by SPEC-040-R-33", keeping its override clause (R-03; 0.2, R20 M2). No owner action: R-33 is a faithful reading of M R-056 and R-111 — *applied in SPEC-021 v0.7 R-009 (R24)* | — (closed) |
| C-040-02 | SPEC-021 §12.6 to refer to §5.2; the refinements of R-15, in particular R-136 step 2's chromatic rule, which gives C D♭ E𝄫 … and is replaced by R-11 step 3 (R-15 (f)) — *applied in SPEC-021 v0.7 R-136 (R24)* | — (closed) |
| C-040-03 | Chord avoidance margin (3 positions) in R-12 | M06 goldens |
| C-040-04 | Written-key tie side for t < 0 and t = 0 (R-31) | literature check; owner if it matters |
| C-040-05 | `spelling.keylessWrittenSimplify` and its rule (R-32 item 2) | literature check (Gould, transposing parts) |
| C-040-06 | Division of the S0 context between SPEC-033 and SPEC-040 (C-032-03) — *answered (0.3, R24):* SPEC-033-R-02 holds SPEC-033's part, R-81 this specification's; SPEC-032-R-26 cites both | — (closed) |
| C-040-07 | Repeat-aware courtesy rules (second endings, backward jumps): non-local reads, later milestone | later revision |
| C-040-08 | SMuFL glyph names of R-71 | SPEC-031 / SMuFL 1.4 |
| C-040-09 | Custom and microtonal key signatures; alterations beyond quarter tones; microtonal written derivation (R-72) | later milestone |
| C-040-10 | Literature claims stated from general knowledge of the books (mid-bar key and octave-line resets, tie restatement at systems, grace-note and clef-change cautionaries, voices, octave scope, brackets); section names, not page numbers | check against Gould, Read and Ross when available |
| C-040-11 | SPEC-030 §5.9 row: `enabled` default per Q-040-01 (provisional false, not true); `preset` gains `custom`; footprint S0, plus S4 for `tieRestateAtSystemStart` and `acrossSystemBreakOnly` — *applied in SPEC-030 v0.3 (R24)* | — (closed) |
| C-040-12 | Resolved-accidentals dump added to SPEC-901-R-69 (G10) — *applied in SPEC-901 v0.5 R-69 (R24)* | — (closed) |
| C-040-13 | SPEC-032-R-10's S0 row to include partner entry contexts, the partner staves' next bar when `otherStaves` is on, mirror staves, and the conditional all-staves read (R-80); SPEC-032-R-26's chain to include those partner units (R-84) — *applied in SPEC-032 v0.3 (R24)* | — (closed) |
| C-040-14 | Performance figures of §8 | M06 measurement |
| C-040-15 | `maxBeats` beats counted with SPEC-033's beat grouping of each bar's meter — *answered (0.3, R24) by SPEC-033 C-033-16:* the meter's beat grouping (M R-032), not the beaming record's spans, so a beaming preference never changes which courtesy accidentals print | — (closed) |

### 10.3 Proposed changes to SPEC-001 (for the owner)
SPEC-001 v0.4 is approved (OD-901); nothing here changes it without the owner's approval.
- **P-040-01 Wording of M R-056 (optional clarification, no data change; downgraded in 0.2, R20 M2: not needed, no owner action now; for a future SPEC-001 revision only).** Read "converted to concert pitch exactly via the spelled interval" as "via the instrument's spelled interval combined with the written key's enharmonic adjustment (M R-111)". *Reason:* with an automatically simplified written key (Q-14), conversion by the instrument's interval alone stores a concert spelling that displays as a different written note (an F typed in D♭ major for B♭ trumpet would show as G𝄫). R-33 already behaves this way; the clarification only removes the ambiguity.
- No other change is needed: overrides (M R-054, R-055), written-key overrides (R-111), style storage (R-143, R-154) and per-change cancellation (R-109) cover everything here.

### 10.4 Uncertainties stated plainly
- The literature citations are by chapter or section from general knowledge of the books; exact positions and a few practices (C-040-10) need checking against the printed editions.
- R-12's chord rule is a precise reading of SPEC-021's "compact on the line of fifths"; it has not yet been tried on a large corpus.

## 11. Change log
| Version | Date | Author | Change |
|---|---|---|---|
| 0.1 | 9 Dec 2026 | fresh specification agent (session `2026-12-09-A-SPEC-040-spelling-accidentals`) | First draft. |
| 0.2 | 9 Dec 2026 | Review R20 (fresh agent, not the author; `reviews/SPEC-040-review-R20.md`): 0 Blocker, 9 Major, 10 Minor. **Majors applied:** M1 chromatic rule rewritten (R-11 step 3, step 5, R-15 (f)) and the service's key domain named by the caller (R-11); M2 R-03 and R-33 reconciled with SPEC-021-R-009 (SPEC-040 owns the conversion function, SPEC-021 what is stored), P-040-01 downgraded to optional, C-040-01 retargeted; M3 INV-03 and T-040-11 restated (overflow, keyless); M4 tie chains keep one written spelling (R-32 item 3, R-81 item 3); M5 octave-line boundary marks altered slots conflicted (R-40 item 8); M6 end-of-bar result includes tie continuations (R-81); M7 pure addition stated on S0 results, exact restoration from determinism (DP4, R-53, T-040-22); M8 invalidation: partner next bars, mirror staves, ties, local keys, staff types, condensing (R-80, R-84, C-040-13, T-040-40); M9 `enabled` default owned by SPEC-040, provisional false (R-50, Q-040-01, Appendix A). **Minors applied:** m1 (§0 item 5), m4 (beat distance only when `maxBeats` > 0), m6 (octave-transposing clefs, R-40 item 2), m9 (C-040-02), m10 (header). Tests T-040-02, -10, -11, -22, -30, -31, -40 amended. Requirement numbering unchanged. Status set to **Reviewed (agent)**. |
| 0.3 | 10 Dec 2026 | Review R24, combined engraving consistency pass (fresh agent; `reviews/CONSISTENCY-review-R24.md`) | §1.2: courtesy keys, clefs and meters at system ends owned by SPEC-034 (C-034-03, C-035-05); C-040-06 and C-040-15 answered (SPEC-033-R-02, C-033-16); C-040-11 and C-040-13 applied in SPEC-030 v0.3 and SPEC-032 v0.3. C-040-01, -02 applied in SPEC-021 v0.7 and C-040-12 in SPEC-901 v0.5; rows marked closed. No requirement or owner question changed; status stays **Reviewed (agent)**. |

---
## Appendix A. Registry descriptors (namespaces `accidentals.`, `spelling.`)
All settings: levels layout (L3), engraving rule (L4) and score (L5) (S-030-R-50), rule-targetable by instrument scope; not font-dependent; since: style schema 1; legacy value = default (no earlier Jubelle Next files exist); UI group: Style › Accidentals (SPEC-094).

| ID | Type | Default | Range | Footprint | Meaning (tooltip) | Source |
|---|---|---|---|---|---|---|
| `accidentals.courtesy.enabled` | bool | false, provisional until Q-040-01; SPEC-040 owns this default (R-50; SPEC-030's "true" is not in force) | — | S0 | Add courtesy accidentals automatically. | REQ; FB §AF; M R-154 |
| `accidentals.courtesy.preset` | enum `off`, `standard`, `thorough`, `custom` | `standard` | — | none (label) | Which set of rules is in use. | FB §R, §Y |
| `accidentals.courtesy.nextBars` | int | 1 | 0–4 | S0 | Remind for this many bars after an accidental. | FB §AG |
| `accidentals.courtesy.maxBeats` | int | 0 | 0–32 | S0 | Only remind when the earlier note is this close (0: no limit). | Jubelle design |
| `accidentals.courtesy.otherOctaves` | bool | false | — | S0 | Also remind for the same note in other octaves. | FB §AF |
| `accidentals.courtesy.otherStaves` | bool | false | — | S0 | Also remind after accidentals on the instrument's other staves. | FB §AG |
| `accidentals.courtesy.afterGrace` | bool | true | — | S0 | Repeat a grace note's accidental on the main note. | Gould |
| `accidentals.courtesy.afterClefChange` | bool | false | — | S0 | Repeat an accidental after a clef change in the bar. | Gould |
| `accidentals.courtesy.afterKeyChange` | bool | true | — | S0 | Remind after a key change shown without cancellation naturals. | Jubelle design |
| `accidentals.courtesy.otherInstruments` | enum `off`, `sameOnset` | `off` | — | S0 | Remind when another instrument plays a clashing note at the same moment. | Jubelle design (Q-040-04) |
| `accidentals.courtesy.parentheses` | bool | false | — | S0 | Draw courtesy accidentals in parentheses (never needed ones). | FB §AG |
| `accidentals.courtesy.acrossSystemBreakOnly` *(M07)* | bool | false | — | S4 | Only remind when the earlier accidental is on the previous system. | FB §AF |
| `accidentals.tieRestateAtSystemStart` | enum `plain`, `parentheses`, `none` | `plain` | — | S4 (S0 marks candidates) | Repeat a tied note's accidental at a new system. | Gould (Q-040-05) |
| `accidentals.cancelDoubles` | enum `plain`, `naturalPrefix` | `plain` | — | S0 | After a double sharp or flat, show ♯ or ♭ alone, or ♮♯ / ♮♭. | Gould |
| `spelling.keylessWrittenSimplify` | bool | true | — | S0 | In parts without a key, avoid B♯, E♯, C♭, F♭ and doubles created by transposition. | Jubelle design (C-040-05) |

## Appendix B. Live-example documents (R-91)
Each is two bars of 4/4, quarter notes, treble clef and C major unless stated; "→" gives what the rule adds.

| Setting | Example | With the rule |
|---|---|---|
| `nextBars` | bar 1: F♯4; bar 2: F4 | ♮ on bar 2's F4 |
| `maxBeats` (= 2) | bar 1: F♯4 on beat 1, rests; bar 2: F4 on beat 1 | no ♮ (4 beats apart); ♮ when `maxBeats` = 0 or ≥ 4 |
| `otherOctaves` | bar 1: F♯4; bar 2: F5 | ♮ on F5 |
| `otherStaves` | piano; right hand bar 1: C♯4; left hand (bass clef) bar 2: C4 | ♮ on the left hand's C4 |
| `afterGrace` | grace F♯4 before F♯4 | ♯ on the main note |
| `afterClefChange` | cello; bass clef A♯3, tenor clef, A♯3 | ♯ restated after the clef |
| `afterKeyChange` | bar 1 in D major; bar 2 in C major, cancellation hidden; F4 | ♮ on F4 |
| `otherInstruments` | flute F♯5 and oboe F5 on the same beat | ♮ on the oboe's F5 |
| `parentheses` | as `nextBars` | (♮) |
| `tieRestateAtSystemStart` | F♯4 tied across a system break | ♯ (or (♯)) at the new system |
| `cancelDoubles` | F𝄪4 then F♯4 in one bar | ♯ or ♮♯ |
| `keylessWrittenSimplify` | horn in F, open key; concert D♯4 written A♯4 stays; concert A♯3 written E♯4 → F4 | F4 instead of E♯4 |

## Appendix C. Inventory traceability
| Inventory item | Requirements |
|---|---|
| NOT-029 courtesy accidentals in the engine, on/off | R-40 to R-55, R-50 |
| NOT-058 presets Off / Standard / Thorough | R-50, R-51 |
| NOT-059 customisable rules with live examples | R-51, R-91, Appendix B |
| NOT-060 updated automatically on edits | R-62, R-84 (display side; SPEC-021-R-232 editing side) |
| NOT-061 score on/off toggle | R-50, §7 |
| NOT-056 enharmonic respelling (display side) | R-01, R-04 |
| NOT-051 microtonal accidentals (display) | R-70 to R-72 |
| NOT-012, NOT-020 transposition, written and concert pitch | R-30 to R-35 |
| NOT-005, NOT-021, NOT-036, NOT-042, NOT-025 | R-40 items 1, 4, 7, 9; R-42 |
| ENG-085 simplest spelling; EQ-09 | R-11 to R-14, R-31, R-32 |
| ENG-055 parentheses part of the note | R-60 (outline: SPEC-033, S-030-R-104) |
| CND-031, CND-032 | R-55, R-01 |
| PLY-009, FIL-007 (MIDI spelling) | R-10, R-11 |
| FIL-006 (MusicXML accidentals) | R-63 |
| APP-106, ARR-022 | R-83 |
| ARR-052, ARR-053 | R-11 step 5, R-12, R-13 |
