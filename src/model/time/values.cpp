// jubelle_model (T-M01-06c): per-object value checks of the time and content
// objects (the rules documented in time_data.h and event_data.h), and the
// anchors stored in object data.
#include "extension_internal.h"

#include "../organisation/score_internal.h"
#include "jubelle/model/time.h"

#include <algorithm>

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

// A SMuFL glyph name: ASCII lower camel case (a lower-case letter, then
// letters and digits).
bool is_glyph_name(const std::string& s) noexcept {
    if (s.empty() || s[0] < 'a' || s[0] > 'z') {
        return false;
    }
    return std::all_of(s.begin(), s.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    });
}

Result<void> check_anchor(const Anchor& a) {
    // The bar and the offset's upper bound are checked against the bar map
    // (SPEC-001-INV-013).
    if (a.offset.sign() < 0 || a.grace_slot > 0) {
        return bad("anchor: offset < 0 or grace slot > 0");
    }
    return {};
}

Result<void> check_clef(const Clef& c) {
    if (!enum_le(c.kind, ClefKind::none) || c.line < 1 || c.line > 5 || c.octave < -2 ||
        c.octave > 2) {
        return bad("clef value");
    }
    return {};
}

bool note_value_ok(NoteValue v) noexcept {
    return enum_le(v.base, core::BaseValue::n1024th) && v.dots >= 0 &&
           v.dots <= core::NotatedValue::max_dots;
}

} // namespace

Result<void> check_meter_values(const Meter& m) {
    if (!enum_le(m.display, MeterDisplay::custom)) {
        return bad("meter.display");
    }
    if (m.groups.empty()) {
        return bad("meter: no group");
    }
    for (const MeterGroup& g : m.groups) {
        if (g.numerators.empty() || g.denominator < 1 ||
            std::any_of(g.numerators.begin(), g.numerators.end(),
                        [](std::int64_t n) { return n < 1; })) {
            return bad("meter: group numerators and denominator must be >= 1");
        }
    }
    Rational bar;
    JM_ASSIGN(bar, meter_bar_duration(m));
    if (!m.beats.empty()) {
        Rational sum;
        for (const Rational& b : m.beats) {
            if (b.sign() <= 0) {
                return bad("meter: beat <= 0");
            }
            JM_ASSIGN(sum, sum.add(b));
        }
        if (sum != bar) {
            return bad("meter: beat grouping does not sum to the bar duration");
        }
    }
    if ((m.display == MeterDisplay::custom) == m.custom_glyphs.empty() ||
        !std::all_of(m.custom_glyphs.begin(), m.custom_glyphs.end(), is_glyph_name)) {
        return bad("meter: custom glyphs");
    }
    return {};
}

Result<void> check_extended_values(const BarData& d) {
    if (d.actual_duration.sign() <= 0) {
        return bad("bar.actual_duration <= 0");
    }
    if (!enum_le(d.end_barline, BarlineKind::none) ||
        !enum_le(d.start_barline, BarlineKind::none)) {
        return bad("bar.barline");
    }
    // [confirm] SPEC-001-R-028: a numbering restart value is >= 0.
    if (d.numbering_restart && *d.numbering_restart < 0) {
        return bad("bar.numbering_restart");
    }
    if (d.section_pause && (!d.section_start || d.section_pause->sign() < 0)) {
        return bad("bar.section_pause");
    }
    return {};
}

Result<void> check_extended_values(const MeterChangeData& d) {
    JM_TRY(check_anchor(d.position));
    return check_meter_values(d.meter);
}

Result<void> check_extended_values(const LocalMeterChangeData& d) {
    JM_TRY(check_anchor(d.position));
    return check_meter_values(d.meter);
}

Result<void> check_extended_values(const StaffTimelineData& d) {
    if (d.independent_barlines) {
        // SPEC-001-R-044: reserved for non-aligned polymeter (Q-02).
        return core::fail(unsupported("staff timeline: independent barline map (polymeter)"));
    }
    return {};
}

Result<void> check_extended_values(const ClefChangeData& d) {
    JM_TRY(check_anchor(d.position));
    JM_TRY(check_clef(d.clef));
    if (!enum_le(d.applies_to, ClefAppliesTo::concert_only)) {
        return bad("clef_change.applies_to");
    }
    return {};
}

Result<void> check_extended_values(const CellData&) {
    return {};
}

Result<void> check_extended_values(const VoiceData& d) {
    // The voice number's range is SPEC-001-INV-022 (the validator's).
    if (!enum_le(d.stem, StemChoice::down)) {
        return bad("voice.stem");
    }
    return {};
}

Result<void> check_extended_values(const EventData& d) {
    if (!enum_le(d.variant, EventVariant::space) || !enum_le(d.stem, StemChoice::down) ||
        !enum_le(d.beam.kind, BeamModeKind::none) || !enum_le(d.feather, Feather::ritardando) ||
        !enum_le(d.tremolo.kind, TremoloKind::buzz)) {
        return bad("event.enumeration");
    }
    if (!note_value_ok(d.value)) {
        return bad("event.value");
    }
    if (d.explicit_duration && d.explicit_duration->sign() <= 0) {
        return bad("event.explicit_duration <= 0");
    }
    // [confirm] SPEC-001-R-051: break-to-level-n needs n >= 1; the level of
    // other modes is kept at 1.
    if (d.beam.level < 1 || (d.beam.kind != BeamModeKind::break_to_level && d.beam.level != 1)) {
        return bad("event.beam level");
    }
    const bool strokes_ok = d.tremolo.kind == TremoloKind::strokes
                                ? d.tremolo.strokes >= 1 && d.tremolo.strokes <= 5
                                : d.tremolo.strokes == 0;
    if (!strokes_ok) {
        return bad("event.tremolo strokes");
    }
    // T-M01-06d: the generation tag's target (a generation record,
    // SPEC-001-R-149) is a later task's object [confirm].
    if (d.generation_tag.is_valid()) {
        return core::fail(unsupported("event.generation_tag: generation records"));
    }
    return {};
}

Result<void> check_extended_values(const TupletData& d) {
    // Ratio terms >= 1 are SPEC-001-INV-015 (the validator's).
    if (!note_value_ok(d.unit) || !enum_le(d.number, TupletNumber::ratio_with_note) ||
        !enum_le(d.bracket, TupletBracket::off)) {
        return bad("tuplet values");
    }
    return {};
}

Result<void> check_extended_values(const TremoloData& d) {
    if (d.strokes < 1 || d.strokes > 5) {
        return bad("tremolo.strokes");
    }
    return {};
}

Result<void> check_extended_values(const GraceGroupData& d) {
    if (!enum_le(d.position, GracePosition::after) || !enum_le(d.kind, GraceKind::appoggiatura) ||
        !enum_le(d.playback, GracePlayback::before_beat)) {
        return bad("grace_group.enumeration");
    }
    if (d.playback_duration &&
        (d.playback_duration->value.sign() <= 0 ||
         (d.playback_duration->of_principal &&
          d.playback_duration->value > Rational::integer(1)))) {
        return bad("grace_group.playback_duration");
    }
    return {};
}

Result<void> check_extended_values(const NoteData& d) {
    if (!enum_le(d.kind, PitchKind::slash) ||
        !enum_le(d.accidental, AccidentalDisplay::courtesy_brackets)) {
        return bad("note.enumeration");
    }
    if (d.tuning_cents && (*d.tuning_cents < Rational::integer(-100) ||
                           *d.tuning_cents > Rational::integer(100))) {
        return bad("note.tuning_cents");
    }
    if ((d.accidental_glyph && !is_glyph_name(*d.accidental_glyph)) ||
        (d.notehead && !is_glyph_name(*d.notehead))) {
        return bad("note.glyph");
    }
    if (d.tie_target.is_valid() && d.laissez_vibrer) {
        return bad("note: tie target and laissez vibrer");
    }
    if (d.string_index && *d.string_index < 0) {
        return bad("note.string_index");
    }
    if (d.velocity && (*d.velocity < 1 || *d.velocity > 127)) {
        return bad("note.velocity");
    }
    return {};
}

namespace {
template <class D, class A>
A* anchor_impl(D& data) noexcept {
    return visit_data(
        [](auto& d) -> A* {
            using T = std::remove_cvref_t<decltype(d)>;
            if constexpr (std::is_same_v<T, InstrumentChangeData> ||
                          std::is_same_v<T, MeterChangeData> ||
                          std::is_same_v<T, LocalMeterChangeData> ||
                          std::is_same_v<T, ClefChangeData> ||
                          // T-M01-06d: a staff or system attachment's
                          // position (note and event hosts keep the default).
                          std::is_same_v<T, AttachmentData> ||
                          // T-M01-06e: the point objects of sections 5.10
                          // to 5.12.
                          std::is_same_v<T, MarkerData> || std::is_same_v<T, JumpData> ||
                          std::is_same_v<T, TempoMarkData> ||
                          std::is_same_v<T, TempoPointData> ||
                          std::is_same_v<T, SwingChangeData> ||
                          std::is_same_v<T, SwingMarkingData> ||
                          std::is_same_v<T, KeyChangeData> ||
                          std::is_same_v<T, LocalKeyChangeData>) {
                return &d.position;
            } else {
                return nullptr;
            }
        },
        data);
}
} // namespace

const Anchor* anchor_of(const DataRef& data) noexcept {
    return anchor_impl<const DataRef, const Anchor>(data);
}
Anchor* anchor_of(ObjectData& data) noexcept {
    return anchor_impl<ObjectData, Anchor>(data);
}

} // namespace jubelle::model::detail
