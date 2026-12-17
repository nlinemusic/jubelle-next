// jubelle_model (T-M01-06e): per-object value checks of tempo marks,
// gradual tempo changes, the recorded tempo track, takes and points, swing
// feels, assignments and markings, playback settings, and fermata playback
// (the rules documented in tempo_data.h and attachment_data.h). Rules that
// SPEC-001 section 7 states as invariants (point BPM > 0, INV-039; one feel
// per assignment, INV-040) are the validator's.
#include "tempo_internal.h"

#include "../attachments/values_internal.h"
#include "../organisation/score_internal.h"
#include "../structure/structure_internal.h"
#include "../time/extension_internal.h"

namespace jubelle::model::detail {

using core::Result;

namespace {

Result<void> bad(core::StaticText what) {
    return core::fail(precondition(what));
}

template <class E>
bool enum_le(E value, E last) noexcept {
    return static_cast<std::uint32_t>(value) <= static_cast<std::uint32_t>(last);
}

bool anchor_ok(const Anchor& a) {
    return a.offset.sign() >= 0 && a.grace_slot <= 0;
}

bool text_ok(const std::optional<std::string>& s) {
    return !s || !s->empty();
}

bool feel_ok(const FeelRef& f) {
    return !f.builtin || enum_le(*f.builtin, BuiltInFeel::basie);
}

Result<void> custom_text(SwingMarkingStyle style, const std::optional<std::string>& text) {
    if (!enum_le(style, SwingMarkingStyle::custom) ||
        (style == SwingMarkingStyle::custom) != (text.has_value() && !text->empty()) ||
        (text && text->empty())) {
        return bad("swing marking style: custom text exactly for the custom style");
    }
    return {};
}

} // namespace

bool tempo_note_value_ok(NoteValue v) noexcept {
    return enum_le(v.base, core::BaseValue::n1024th) && v.dots >= 0 &&
           v.dots <= core::NotatedValue::max_dots;
}

Result<void> check_structure_content(const TempoChange& v) {
    if (!enum_le(v.direction, TempoChangeDirection::custom) || !text_ok(v.text) ||
        (v.direction == TempoChangeDirection::custom && !v.text)) {
        return bad("tempo_change: direction and text");
    }
    switch (v.target.kind) {
    case TempoTargetKind::absolute:
    case TempoTargetKind::percentage:
        if (v.target.value.sign() <= 0) {
            return bad("tempo_change.target: > 0");
        }
        break;
    case TempoTargetKind::next_mark:
        if (!v.target.value.is_zero()) {
            return bad("tempo_change.target: no value for next_mark");
        }
        break;
    default:
        return bad("tempo_change.target kind");
    }
    if (!enum_le(v.curve.kind, TempoCurveKind::power) ||
        (v.curve.kind == TempoCurveKind::power ? v.curve.exponent.sign() <= 0
                                               : v.curve.exponent != Rational::integer(1))) {
        return bad("tempo_change.curve");
    }
    return {};
}

Result<void> check_fermata(const AttachmentData& d) {
    const PlaybackParam* hold = nullptr;
    const PlaybackParam* added = nullptr;
    const PlaybackParam* pause = nullptr;
    for (const PlaybackParam& p : d.playback) {
        if (p.id == fermata_hold_factor) {
            hold = &p;
        } else if (p.id == fermata_added_seconds) {
            added = &p;
        } else if (p.id == fermata_pause_after) {
            pause = &p;
        }
    }
    if (hold == nullptr && added == nullptr && pause == nullptr) {
        return {};
    }
    const auto* a = std::get_if<Articulation>(&d.content);
    if (a == nullptr || a->kind < ArticulationKind::fermata_short ||
        a->kind > ArticulationKind::fermata_long_henze) {
        return bad("fermata playback parameters: fermata articulations only");
    }
    if ((hold != nullptr && added != nullptr) || (hold != nullptr && hold->value.sign() <= 0) ||
        (added != nullptr && added->value.sign() < 0) ||
        (pause != nullptr && pause->value.sign() < 0)) {
        return bad("fermata playback: hold factor > 0 or added seconds >= 0, pause >= 0");
    }
    return {};
}

Result<void> check_extended_values(const TempoMarkData& d) {
    if (!anchor_ok(d.position) || d.bpm.sign() <= 0 || !tempo_note_value_ok(d.beat_unit) ||
        !text_ok(d.text) || !enum_le(d.display, TempoDisplay::hidden)) {
        return bad("tempo_mark values");
    }
    if (d.relative) {
        const bool earlier = d.relative->kind == RelativeTempoKind::earlier_mark;
        if (!enum_le(d.relative->kind, RelativeTempoKind::before_last_gradual) ||
            earlier != d.relative->mark.is_valid()) {
            return bad("tempo_mark.relative: a mark exactly for earlier_mark");
        }
    }
    if (d.equation &&
        (!tempo_note_value_ok(d.equation->left) || !tempo_note_value_ok(d.equation->right))) {
        return bad("tempo_mark.equation");
    }
    return {};
}

Result<void> check_extended_values(const TempoTrackData&) {
    return {};
}

Result<void> check_extended_values(const TempoTakeData& d) {
    if (!anchor_ok(d.start) || !anchor_ok(d.end) || (d.smoothing && d.smoothing->sign() < 0) ||
        !enum_le(d.source, TakeSource::imported) || !is_iso8601_date(d.date)) {
        return bad("tempo_take values");
    }
    return {};
}

Result<void> check_extended_values(const TempoPointData& d) {
    if (!anchor_ok(d.position) || !enum_le(d.transition, TempoTransition::curve) ||
        (d.transition == TempoTransition::curve ? d.shape.sign() <= 0
                                                : d.shape != Rational::integer(1))) {
        return bad("tempo_point values");
    }
    if (d.pass) {
        // SPEC-001-R-103: the pass number is reserved for a later version.
        return core::fail(unsupported("tempo_point.pass: repeat-aware points"));
    }
    return {};
}

Result<void> check_extended_values(const SwingFeelData& d) {
    if (d.name.empty() || !enum_le(d.subdivision, SwingSubdivision::sixteenth) ||
        d.fixed_ratio.has_value() == d.tempo_ratio.has_value() ||
        (d.fixed_ratio && d.fixed_ratio->sign() <= 0)) {
        return bad("swing_feel: name, subdivision, exactly one ratio");
    }
    if (const auto& t = d.tempo_ratio) {
        if (t->low_tempo.sign() <= 0 || t->high_tempo <= t->low_tempo ||
            t->low_ratio.sign() <= 0 || t->high_ratio.sign() <= 0 ||
            !enum_le(t->interpolation, RatioInterpolation::step)) {
            return bad("swing_feel.tempo_ratio");
        }
    }
    for (std::size_t i = 0; i < d.roles.size(); ++i) {
        const RoleAdjustment& r = d.roles[i];
        if (!enum_le(r.role, SwingRole::other) || (i > 0 && !(d.roles[i - 1].role < r.role)) ||
            r.length.sign() <= 0 || r.velocity < -127 || r.velocity > 127) {
            return bad("swing_feel.roles");
        }
    }
    return {};
}

Result<void> check_extended_values(const SwingChangeData& d) {
    if (!anchor_ok(d.position) || !feel_ok(d.feel)) {
        return bad("swing_change values");
    }
    for (std::size_t i = 0; i < d.players.size(); ++i) {
        if (!d.players[i].is_valid() || (i > 0 && !(d.players[i - 1] < d.players[i]))) {
            return bad("swing_change.players: sorted, unique");
        }
    }
    return {};
}

Result<void> check_extended_values(const SwingOverrideData& d) {
    if (!d.instrument.is_valid() || !feel_ok(d.feel) || (d.from && !anchor_ok(*d.from))) {
        return bad("swing_override values");
    }
    return {};
}

Result<void> check_extended_values(const SwingMarkingData& d) {
    if (!anchor_ok(d.position)) {
        return bad("swing_marking.position");
    }
    return custom_text(d.style, d.custom_text);
}

Result<void> check_extended_values(const PlaybackSettingsData& d) {
    if (!feel_ok(d.default_feel) ||
        !enum_le(d.auto_marking.placement, SwingMarkingPlacement::above_first_tempo_mark)) {
        return bad("playback_settings values");
    }
    return custom_text(d.auto_marking.style, d.auto_marking.custom_text);
}

} // namespace jubelle::model::detail
