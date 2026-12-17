// jubelle_model (T-M01-06f): the stored data of condensing (SPEC-001
// section 5.14): per-layout condensing settings, custom condensing groups and
// manual condensing changes with their option overrides.
//
// The condensed presentation (which staves are shared, textures, labels) is
// derived and has no field (SPEC-001-R-130, INV-046); the "View > Show
// condensing" toggle is application view state, not document data
// (SPEC-001-R-129). Included by organisation.h.
#pragma once

#ifndef JUBELLE_MODEL_ORGANISATION_TYPES
#error "include jubelle/model/organisation.h instead"
#endif

#include <cstdint>
#include <optional>
#include <vector>

namespace jubelle::model {

// The unison label: "a2"/"a3" or "unis." (SPEC-001-R-126).
enum class UnisonLabel : std::uint8_t { a_number, unis };
// The solo labels: "1."/"2." or "Solo".
enum class SoloLabel : std::uint8_t { numbers, solo };
// Horn pairing: 1+3 / 2+4 or 1+2 / 3+4.
enum class HornPairing : std::uint8_t { one_three_two_four, one_two_three_four };
// The staff label style: "Trumpet 1.2", "Trumpets 1.2", stacked numbers, or
// the abbreviated "Tpt. 1.2" (the owner's preference, [CR]).
enum class CondensedLabelStyle : std::uint8_t { singular, plural, stacked, abbreviated };

// The phrase rest threshold (SPEC-001-R-126): a rest of at least
// `all_players_beats` beats in all players, or of at least
// `one_player_bars` bars in one player, ends a phrase. Both exact, > 0.
// [confirm] SPEC-001-R-126 gives only the default ("1 beat in all players or
// 1 bar in one"); the threshold is stored as these two lengths.
struct PhraseRestThreshold {
    Rational all_players_beats = Rational::integer(1);
    Rational one_player_bars = Rational::integer(1);
    friend bool operator==(const PhraseRestThreshold&, const PhraseRestThreshold&) = default;
};

// The condensing options of a layout (SPEC-001-R-126), every option except
// `enabled`, with the defaults of R-126.
// - families: instrument families included, sorted, without duplicates
//   (default woodwind and brass).
// - max_chord_span: in semitones, 0 to 48 (default 12, an octave)
//   [confirm] (the unit and range are not specified).
// - allow_crossing: default no.
// - phrase_rest: default "1 beat in all players or 1 bar in one".
// - min_phrase_bars: minimum phrase length in bars, exact, > 0 (default 1).
// - unison_label, solo_labels: default "a2/a3" and "1./2." [confirm]
//   (R-126 lists the choices; the first listed is used as the default).
// - rests_in_two_voice, rests_in_solo: rests for the silent player, shown in
//   two-voice texture (default true) and in solo texture (default false).
// - horn_pairing: default 1+3/2+4 [confirm] (first listed).
// - label_style: default the abbreviated "Tpt. 1.2" style (owner preference
//   [CR]).
// - condense_when_tacet: condense when the system is tacet (default yes).
// - mix_transpositions: the transposition-mixing option for concert layouts
//   (default off); with it on, a concert-pitch layout may group players of
//   different transpositions [confirm].
struct CondensingOptions {
    std::vector<InstrumentFamily> families{InstrumentFamily::woodwind, InstrumentFamily::brass};
    std::int64_t max_chord_span = 12;
    bool allow_crossing = false;
    PhraseRestThreshold phrase_rest;
    Rational min_phrase_bars = Rational::integer(1);
    UnisonLabel unison_label = UnisonLabel::a_number;
    SoloLabel solo_labels = SoloLabel::numbers;
    bool rests_in_two_voice = true;
    bool rests_in_solo = false;
    HornPairing horn_pairing = HornPairing::one_three_two_four;
    CondensedLabelStyle label_style = CondensedLabelStyle::abbreviated;
    bool condense_when_tacet = true;
    bool mix_transpositions = false;
    friend bool operator==(const CondensingOptions&, const CondensingOptions&) = default;
};

// (object) A layout's condensing settings (SPEC-001-R-126): enabled (default
// off; always off for single-player part layouts, SPEC-001-INV-045) and the
// options. Owned by its layout (slot layout_condensing_settings), exactly
// one per layout.
struct CondensingSettingsData {
    bool enabled = false;
    CondensingOptions options;
    friend bool operator==(const CondensingSettingsData&, const CondensingSettingsData&) = default;
};

// (object) A custom condensing group (SPEC-001-R-127): an ordered list of 2
// to 4 distinct player IDs, each one of its layout's players [confirm], of
// the same instrument type, transposition and staff type unless the options
// permit (condensing_group_compatible, jubelle/model/condensing.h); a player
// is in at most one group per layout (SPEC-001-INV-044). Derived default
// groups are not stored.
struct CondensingGroupData {
    std::vector<Id> players; // references to players, ordered
    friend bool operator==(const CondensingGroupData&, const CondensingGroupData&) = default;
};

// The action of a manual condensing change (SPEC-001-R-128).
enum class CondensingAction : std::uint8_t { separate_from_here, condense_here, reset_to_automatic };

// A sparse option-override block (SPEC-001-R-128): a value for any option of
// SPEC-001-R-126 except `enabled`; absent = the layout's option applies.
struct CondensingOptionOverrides {
    std::optional<std::vector<InstrumentFamily>> families;
    std::optional<std::int64_t> max_chord_span;
    std::optional<bool> allow_crossing;
    std::optional<PhraseRestThreshold> phrase_rest;
    std::optional<Rational> min_phrase_bars;
    std::optional<UnisonLabel> unison_label;
    std::optional<SoloLabel> solo_labels;
    std::optional<bool> rests_in_two_voice;
    std::optional<bool> rests_in_solo;
    std::optional<HornPairing> horn_pairing;
    std::optional<CondensedLabelStyle> label_style;
    std::optional<bool> condense_when_tacet;
    std::optional<bool> mix_transpositions;
    friend bool operator==(const CondensingOptionOverrides&, const CondensingOptionOverrides&) = default;
};

// (object) A manual condensing change (SPEC-001-R-128), owned by its layout
// (slot layout_condensing_changes):
// - position: its Position anchor (bar ID + offset; never a bar number);
// - end: optional end Position (absent: until the next change or a phrase
//   boundary as the condensing specification defines); when present, in the
//   same flow and after `position`;
// - target: exactly one of `group` (a custom group of the same layout) or
//   `players` (a player set, sorted, without duplicates, each one of the
//   layout's players [confirm]; derived default groups are addressed by
//   their players);
// - action, and the sparse option overrides, applying to the change's group
//   from the change until the next change.
// [confirm] SPEC-001-R-128: a player set may name a single player (e.g.
// "separate from here" for one player); it is not empty.
struct CondensingChangeData {
    Anchor position;
    std::optional<Anchor> end;
    Id group;                // reference to a condensing group, or none
    std::vector<Id> players; // references to players, sorted
    CondensingAction action = CondensingAction::condense_here;
    CondensingOptionOverrides overrides;
    friend bool operator==(const CondensingChangeData&, const CondensingChangeData&) = default;
};

} // namespace jubelle::model
