// jubelle_model (T-M01-06f): per-object value checks of condensing settings,
// groups and changes (SPEC-001-R-126 to R-128), as documented in
// condensing_data.h, and the options in force with an override block
// (jubelle/model/condensing.h).
#include "../layouts/layouts_internal.h"
#include "../organisation/score_internal.h"
#include "../time/extension_internal.h"
#include "jubelle/model/condensing.h"

#include <algorithm>

namespace jubelle::model {

CondensingOptions apply_condensing_overrides(const CondensingOptions& options,
                                             const CondensingOptionOverrides& o) {
    CondensingOptions r = options;
    auto take = [](auto& field, const auto& value) {
        if (value) {
            field = *value;
        }
    };
    take(r.families, o.families);
    take(r.max_chord_span, o.max_chord_span);
    take(r.allow_crossing, o.allow_crossing);
    take(r.phrase_rest, o.phrase_rest);
    take(r.min_phrase_bars, o.min_phrase_bars);
    take(r.unison_label, o.unison_label);
    take(r.solo_labels, o.solo_labels);
    take(r.rests_in_two_voice, o.rests_in_two_voice);
    take(r.rests_in_solo, o.rests_in_solo);
    take(r.horn_pairing, o.horn_pairing);
    take(r.label_style, o.label_style);
    take(r.condense_when_tacet, o.condense_when_tacet);
    take(r.mix_transpositions, o.mix_transpositions);
    return r;
}

namespace detail {

using core::Result;

namespace {

Result<void> bad(core::StaticText what) {
    return core::fail(precondition(what));
}

template <class E>
bool enum_le(E value, E last) noexcept {
    return static_cast<std::uint32_t>(value) <= static_cast<std::uint32_t>(last);
}

bool families_ok(const std::vector<InstrumentFamily>& f) {
    for (std::size_t i = 0; i < f.size(); ++i) {
        if (!enum_le(f[i], InstrumentFamily::other) || (i > 0 && !(f[i - 1] < f[i]))) {
            return false;
        }
    }
    return true;
}

bool threshold_ok(const PhraseRestThreshold& t) {
    return t.all_players_beats.sign() > 0 && t.one_player_bars.sign() > 0;
}

bool span_ok(std::int64_t semitones) {
    return semitones >= 0 && semitones <= 48;
}

bool anchor_ok(const Anchor& a) {
    return a.offset.sign() >= 0 && a.grace_slot <= 0;
}

// Every option value of R-126 (or of an override block) in range.
template <class Families, class Span, class Threshold, class Min, class U, class S, class H,
          class L>
bool option_values_ok(const Families& families, const Span& span, const Threshold& threshold,
                      const Min& min_phrase, const U& unison, const S& solo, const H& horn,
                      const L& label) {
    return families_ok(families) && span_ok(span) && threshold_ok(threshold) &&
           min_phrase.sign() > 0 && enum_le(unison, UnisonLabel::unis) &&
           enum_le(solo, SoloLabel::solo) && enum_le(horn, HornPairing::one_two_three_four) &&
           enum_le(label, CondensedLabelStyle::abbreviated);
}

} // namespace

Result<void> check_extended_values(const CondensingSettingsData& d) {
    const CondensingOptions& o = d.options;
    if (!option_values_ok(o.families, o.max_chord_span, o.phrase_rest, o.min_phrase_bars,
                          o.unison_label, o.solo_labels, o.horn_pairing, o.label_style)) {
        return bad("condensing.options: value out of range");
    }
    return {};
}

Result<void> check_extended_values(const CondensingGroupData&) {
    // 2 to 4 distinct compatible players: SPEC-001-INV-044 (checks.cpp).
    return {};
}

Result<void> check_extended_values(const CondensingChangeData& d) {
    if (!anchor_ok(d.position) || (d.end && !anchor_ok(*d.end))) {
        return bad("condensing_change: position or end");
    }
    if (!enum_le(d.action, CondensingAction::reset_to_automatic)) {
        return bad("condensing_change.action");
    }
    if (d.group.is_valid() == !d.players.empty()) {
        return bad("condensing_change: exactly one of group or player set");
    }
    for (std::size_t i = 0; i < d.players.size(); ++i) {
        if (!d.players[i].is_valid() || (i > 0 && !(d.players[i - 1] < d.players[i]))) {
            return bad("condensing_change.players: not a sorted set");
        }
    }
    // The override block: each value present must be in range. Absent
    // values are checked against the defaults, which are in range.
    const CondensingOptions defaults;
    const CondensingOptions merged = apply_condensing_overrides(defaults, d.overrides);
    if (!option_values_ok(merged.families, merged.max_chord_span, merged.phrase_rest,
                          merged.min_phrase_bars, merged.unison_label, merged.solo_labels,
                          merged.horn_pairing, merged.label_style)) {
        return bad("condensing_change.overrides: value out of range");
    }
    return {};
}

} // namespace detail
} // namespace jubelle::model
