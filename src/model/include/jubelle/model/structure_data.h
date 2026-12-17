// jubelle_model: the stored data of structure and navigation (SPEC-001
// section 5.10): voltas (R-091), navigation markers (R-092), jumps (R-093)
// and bar repeats (R-094); the playback passage spanner kind (R-136, which
// section 5.9 lists); and the score library objects of R-006 that this task
// adds: text styles (R-073), chord-symbol display conventions (R-078) and
// user-defined playing techniques (R-215).
//
// The repeat flags of SPEC-001-R-090 are bar properties (time_data.h,
// BarData::start_repeat and end_repeat).
//
// This header is a part of jubelle/model/organisation.h, which includes it
// where the object table's data types are listed. Include
// jubelle/model/organisation.h, not this file. Functions over these types
// (the derived playback order, R-096) are in jubelle/model/structure.h.
// T-M01-06e.
//
// Field lists follow SPEC-001 sections 5.10, 5.8 and 5.15.2; names are our
// own.
#pragma once

#ifndef JUBELLE_MODEL_ORGANISATION_TYPES
#error "include jubelle/model/organisation.h instead of jubelle/model/structure_data.h"
#endif

namespace jubelle::model {

// ---------------------------------------------------------------------------
// Spanner kinds of this task (listed in SpannerContent, spanner_data.h)
// ---------------------------------------------------------------------------

// The end of a volta's bracket: closed (with a hook) or open.
enum class VoltaHook : std::uint8_t { closed, open };

// A volta (ending) (SPEC-001-R-091): a system-level, bar-aligned spanner
// with its ending numbers (e.g. [1, 2] for "1.-2."; ascending, positive, no
// duplicates, at least one), a display text override, the end hook and the
// playback switch `play`.
// [confirm] SPEC-001-R-091 does not say what play = false does; the derived
// playback order (structure.h) skips such an ending.
struct Volta {
    std::vector<std::int64_t> endings{1};
    std::optional<std::string> text;
    VoltaHook hook = VoltaHook::closed;
    bool play = true;
    friend bool operator==(const Volta&, const Volta&) = default;
};

// A bar repeat (SPEC-001-R-094): a bar-aligned, staff-scoped, time-anchored
// spanner with a group size n in {1, 2, 4} and a count label: none, or a
// number at every k-th repetition (k >= 1).
struct BarRepeat {
    std::int64_t group_size = 1;
    std::optional<std::int64_t> count_every;
    friend bool operator==(const BarRepeat&, const BarRepeat&) = default;
};

// One override block of a playback passage: an articulation kind and its
// sparse parameter map (SPEC-001-R-135, R-136).
// [confirm] SPEC-001-R-135: the articulation kinds and parameter IDs belong
// to the playback specification; the kind is stored as an identifier
// (lower-case ASCII letters, digits, '.', '_' and '-'), e.g. "staccato",
// "fall"; parameters as for the common override block (sorted, unique).
struct ArticulationOverrideBlock {
    std::string articulation;
    PlaybackOverrides parameters;
    friend bool operator==(const ArticulationOverrideBlock&, const ArticulationOverrideBlock&) =
        default;
};

// A playback passage (SPEC-001-R-136): scoped to one instrument, covering
// [start, end), never printed, carrying one override block per
// articulation kind (sorted by kind, no duplicates).
struct PlaybackPassage {
    Id instrument; // reference to an instrument
    std::vector<ArticulationOverrideBlock> blocks;
    friend bool operator==(const PlaybackPassage&, const PlaybackPassage&) = default;
};

// ---------------------------------------------------------------------------
// Navigation markers and jumps (SPEC-001-R-092, R-093)
// ---------------------------------------------------------------------------

// The kinds of navigation marker (SPEC-001-R-092). The variants of Segno
// and Coda are told apart by their glyph; "To Coda 2" etc. by their label.
enum class MarkerKind : std::uint8_t { segno, coda, fine, to_coda };

// (object) A navigation marker at a system position (SPEC-001-R-092): its
// kind, its label used by jumps (e.g. "coda", "coda2", "segno2"; not
// empty), its printed glyph (a SMuFL name; none = the kind's default glyph)
// and printed text (none = derived from the kind). Owned by the flow (slot
// flow_markers). A marker may stand at the barline (an end-of-bar anchor,
// SPEC-001-R-038).
// [confirm] SPEC-001-R-092: "printed text/glyph (SMuFL names)" is read as an
// optional glyph override and an optional text override.
struct MarkerData {
    Anchor position;
    MarkerKind kind = MarkerKind::segno;
    std::string label = "segno";
    std::optional<std::string> glyph;
    std::optional<std::string> text;
    friend bool operator==(const MarkerData&, const MarkerData&) = default;
};

// Where a jump goes (SPEC-001-R-093): D.C. (to the start), D.S., D.S.S.
// (to a Segno-type marker), or custom.
enum class JumpKind : std::uint8_t { da_capo, dal_segno, dal_segno_segno, custom };

// How the music goes on after a jump (SPEC-001-R-093): to the end, al Fine
// (until a Fine marker), al Coda (until a To Coda marker, then on at a Coda
// marker), al Segno (until a Segno-type marker).
// [confirm] SPEC-001-R-093 lists "D.C./D.S. al Fine, al Coda, al Segno" as
// kinds; they are stored as a jump kind plus an ending.
enum class JumpEnding : std::uint8_t { none, al_fine, al_coda, al_segno };

// (object) A jump at a system position, normally at a bar end
// (SPEC-001-R-093): kind and ending; references to markers by ID: the jump
// target (a Segno-type marker; none = the start), play-until (Fine, To Coda
// or, for al Segno, a Segno-type marker) and continue-at (Coda); the
// "play repeats after the jump" flag (default false) and the playback switch
// `play` (default true). The printed text is derived from kind and
// references; text overrides it. Owned by the flow (slot flow_jumps).
struct JumpData {
    Anchor position;
    JumpKind kind = JumpKind::da_capo;
    JumpEnding ending = JumpEnding::none;
    Id target;      // reference to a marker, or none (the start)
    Id play_until;  // reference to a marker, or none
    Id continue_at; // reference to a marker, or none
    bool play_repeats = false;
    bool play = true;
    std::optional<std::string> text;
    friend bool operator==(const JumpData&, const JumpData&) = default;
};

// ---------------------------------------------------------------------------
// Score libraries (SPEC-001-R-006: text styles, chord-symbol conventions;
// R-215: user-defined playing techniques)
// ---------------------------------------------------------------------------

// (object) A named text style of the score library (SPEC-001-R-073): a
// name (not empty, unique in the library) and the run properties it sets
// (none or false = not set by the style).
// [confirm] SPEC-001-R-073/R-143: the style's full settings are the style
// specification's (section 5.15.6, a later task); this task stores the name
// and the run properties of R-073. Text runs cannot refer to styles yet:
// the attachment value check of T-M01-06d still refuses a style reference
// (its tests require that), see the task report.
struct TextStyleData {
    std::string name = "Style";
    std::optional<std::string> font_family;
    std::optional<Rational> size; // points, > 0
    bool bold = false;
    bool italic = false;
    bool underline = false;
    friend bool operator==(const TextStyleData&, const TextStyleData&) = default;
};

// One rendering choice of a display convention: the semantic element it
// renders (an identifier such as "quality.major_seventh",
// "quality.half_diminished", "alteration.altered") and its text (e.g.
// "maj7", "Δ" for the triangle) (SPEC-001-R-078).
// [confirm] SPEC-001-R-078 lists examples only; the element identifiers
// belong to the chord-symbol rendering specification.
struct ConventionSymbol {
    std::string element;
    std::string text;
    friend bool operator==(const ConventionSymbol&, const ConventionSymbol&) = default;
};

// The order of a chord symbol's alterations in display.
enum class AlterationOrder : std::uint8_t { as_entered, ascending, descending };

// (object) A chord-symbol display convention of the score library
// (SPEC-001-R-078): its name (not empty, unique in the library), its
// symbols (sorted by element, unique), superscript extensions,
// parenthesised alterations, the alteration order, "alt" for altered
// dominants, and the handwritten (jazz) look.
// [confirm] SPEC-001-R-078: the score's default convention and per-layout
// overrides are style settings (SPEC-001-R-143, a later task); chord
// symbols cannot refer to a convention yet (see TextStyleData).
struct ChordConventionData {
    std::string name = "Convention";
    std::vector<ConventionSymbol> symbols;
    bool superscript_extensions = false;
    bool parenthesised_alterations = false;
    AlterationOrder alteration_order = AlterationOrder::as_entered;
    bool use_alt = false;
    bool handwritten = false;
    friend bool operator==(const ChordConventionData&, const ChordConventionData&) = default;
};

// (object) A user-defined playing technique of the score library
// (SPEC-001-R-215): its identifier (unique in the library; lower-case ASCII
// letters, digits, '.', '_' and '-'), its cancel group (same form) and its
// display name (not empty). Technique attachments name techniques by
// identifier (attachment_data.h, PlayingTechnique).
// [confirm] SPEC-001-R-215 (Q-24): built-in catalogue identifiers are not
// known to the model, so an identifier is not checked against the
// catalogue.
struct TechniqueData {
    std::string identifier = "user.technique";
    std::string cancel_group = "user";
    std::string name = "Technique";
    friend bool operator==(const TechniqueData&, const TechniqueData&) = default;
};

} // namespace jubelle::model
