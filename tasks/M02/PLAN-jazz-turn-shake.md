# Dedicated Jazz Turn and Shake

Owner request, 31 December 2026. Proposed delivery plan for review.
Base 8134f36. This plan leaves the pinned specifications unchanged.

## Existing support

SPEC-001-R-067 distinguishes jazz_turn and shake at event level. The
provisional SPEC-023 C7 filter searches for each kind. SPEC-001-R-135
covers Jazz Turn playback overrides. These are separate from classical
turns, valve trills, vibrato and tremolos.

## Delivery order

1. Dot tests the existing engine using synthetic fixtures. Verify each
   marking alone, both in one passage, unrelated ornaments, negative
   filters, scope and forward/backward navigation. Check note and event
   results separately for chords. Preserve the original document.
2. Astra prepares two named Jazz Articulations palette commands with
   distinct previews, accessible labels, assignable shortcuts and
   individual properties. Apply one event attachment per selected chord.
   Test removal, undo and redo independently.
3. Engraving work adds a distinct Jazz Turn sign and an adjustable wavy
   Shake line above the note. Review original proofs for single notes,
   chords, high brass ledger lines, slurs and stacked articulations.
   Verify collision handling, manual placement and consistent score,
   part and PDF output. Confirm glyph choice and commercial font rights
   before shipping. Confirm persistence of line length before coding.
4. Playback maps each kind independently through the confirmed instrument
   profile. Test Jazz Turn speed, half-step or whole-step width and
   on-beat or before-beat start. Propose Shake speed and intensity for
   review before adding fields. Never insert visible keyswitch notes or
   hard-code library patches. Preserve notation without a plug-in.
5. Integration tests must preserve both identities through native save,
   reopen, copy/paste and part extraction. Report unsupported interchange
   mappings explicitly. Claude retains review, integration and scanning.

## Review boundaries

Dedicated notation for each is requested. Exact artwork, playback
fallbacks, new fields and shortcut defaults remain open. No UI,
engraving or playback implementation is claimed by this proposal.
