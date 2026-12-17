// jubelle_model: the stored data of key signatures (SPEC-001 section 5.12):
// key signature values (R-108), the global key map of a flow (R-109), local
// key changes of a staff timeline (R-110) and written-key overrides (R-111).
//
// This header is a part of jubelle/model/organisation.h, which includes it
// where the object table's data types are listed. Include
// jubelle/model/organisation.h, not this file. Functions over these types
// (the key in force, the derived written key) are in jubelle/model/keys.h.
// T-M01-06e.
//
// Field lists follow SPEC-001 section 5.12; names are our own.
#pragma once

#ifndef JUBELLE_MODEL_ORGANISATION_TYPES
#error "include jubelle/model/organisation.h instead of jubelle/model/key_data.h"
#endif

namespace jubelle::model {

// The modes of a standard key (SPEC-001-R-108 "major, minor, dorian, ...").
// [confirm] SPEC-001-R-108 lists major, minor and dorian and elides the
// rest; the seven church modes are provided besides major and minor.
enum class KeyMode : std::uint8_t {
    major,
    minor,
    ionian,
    dorian,
    phrygian,
    lydian,
    mixolydian,
    aeolian,
    locrian
};

// One accidental of a custom key signature (SPEC-001-R-108): its letter,
// its alteration in semitones (-3 to +3, exact; microtonal values allowed)
// and an optional octave for display (scientific pitch notation).
struct KeyAccidental {
    Letter letter = Letter::C;
    Rational alteration;
    std::optional<std::int32_t> octave;
    friend bool operator==(const KeyAccidental&, const KeyAccidental&) = default;
};

// standard: a number of fifths and an optional mode; custom: an ordered
// list of accidentals; open: no key signature (C major display, semantically
// "none") (SPEC-001-R-108).
enum class KeyForm : std::uint8_t { standard, custom, open };

// A key signature value (SPEC-001-R-108). The fields of the other forms keep
// their defaults (checked).
// - fifths: -15 to +15 (beyond +-7 for theoretical keys); negative = flats.
// - mode: none, or the mode of a standard key.
// - accidentals: the custom key's accidentals, in display order, at least
//   one [confirm] (an empty custom key would be the open key).
struct KeySignature {
    KeyForm form = KeyForm::standard;
    std::int64_t fifths = 0;
    std::optional<KeyMode> mode;
    std::vector<KeyAccidental> accidentals;
    friend bool operator==(const KeySignature&, const KeySignature&) = default;
};

// The cancellation naturals at a key change are derived (SPEC-001-R-109);
// each change may override the style option.
enum class CancellationDisplay : std::uint8_t { style_default, show, hide };

// A written-key override for one instrument at one global key change
// (SPEC-001-R-111), e.g. force D flat rather than C sharp.
struct WrittenKeyOverride {
    Id instrument; // reference to an instrument
    KeySignature key;
    friend bool operator==(const WrittenKeyOverride&, const WrittenKeyOverride&) = default;
};

// (object) A change of the global key map of a flow, in concert pitch
// (SPEC-001-R-109): at a bar start (MUST), or mid-bar at an event position.
// written lists the per-instrument written-key overrides, sorted by
// instrument ID without duplicates. Owned by the flow (slot
// flow_key_changes); the list's order carries no meaning.
struct KeyChangeData {
    Anchor position;
    KeySignature key;
    CancellationDisplay cancellation = CancellationDisplay::style_default;
    std::vector<WrittenKeyOverride> written;
    friend bool operator==(const KeyChangeData&, const KeyChangeData&) = default;
};

// (object) A local key change of one staff (SPEC-001-R-110): from its
// position it replaces the global key for the staff until the next local
// change, or, when yields_to_global is set, until the next global change if
// that comes first (the per-change option of R-110).
// [confirm] SPEC-001-R-110 "as a per-change option": read as the choice
// whether a later global key change ends the local key; default: it does.
// written: a written-key override for this staff's instrument (R-111)
// [confirm] (R-111 names per-instrument overrides at key changes; for a
// local change the instrument is the staff's).
// Owned by the staff timeline (slot timeline_local_keys).
struct LocalKeyChangeData {
    Anchor position;
    KeySignature key;
    CancellationDisplay cancellation = CancellationDisplay::style_default;
    bool yields_to_global = true;
    std::optional<KeySignature> written;
    friend bool operator==(const LocalKeyChangeData&, const LocalKeyChangeData&) = default;
};

} // namespace jubelle::model
