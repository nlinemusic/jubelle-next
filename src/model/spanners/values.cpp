// jubelle_model (T-M01-06d): per-object value checks of spanners (the rules
// documented in spanner_data.h and jubelle/model/spanners.h), the kinds'
// rules (SPEC-001-R-083, R-085, R-221), octave shifts (R-086) and extents
// (R-084).
#include "jubelle/model/spanners.h"

#include "../attachments/values_internal.h"
#include "../organisation/score_internal.h"
#include "../time/extension_internal.h"
#include "../structure/structure_internal.h"

#include <algorithm>

namespace jubelle::model {

namespace {

constexpr std::uint8_t bit(AnchorKind a) {
    return static_cast<std::uint8_t>(1u << static_cast<unsigned>(a));
}
constexpr std::uint8_t bit(SpannerScope s) {
    return static_cast<std::uint8_t>(1u << static_cast<unsigned>(s));
}

} // namespace

SpannerRules spanner_rules(SpannerKind kind) noexcept {
    using A = AnchorKind;
    using S = SpannerScope;
    switch (kind) {
    case SpannerKind::slur:
        return {static_cast<std::uint8_t>(bit(A::note) | bit(A::event)), bit(S::instrument),
                VoiceUse::none, false, true, false};
    case SpannerKind::hairpin:
        return {bit(A::time), bit(S::staff), VoiceUse::optional, false, false, false};
    case SpannerKind::octave_line:
    case SpannerKind::pedal:
    case SpannerKind::cue:
    case SpannerKind::slash_region:
        return {bit(A::time), bit(S::staff), VoiceUse::none, false, false, false};
    case SpannerKind::trill_line:
        return {bit(A::time), bit(S::voice), VoiceUse::required, false, false, false};
    case SpannerKind::glissando:
        return {bit(A::note), bit(S::instrument), VoiceUse::none, false, true, false};
    case SpannerKind::generic_line:
        return {bit(A::time), static_cast<std::uint8_t>(bit(S::staff) | bit(S::system)),
                VoiceUse::none, false, false, false};
    case SpannerKind::ossia:
        return {bit(A::time), bit(S::staff), VoiceUse::none, true, false, false};
    case SpannerKind::hammer_on:
    case SpannerKind::pull_off:
        return {bit(A::note), bit(S::staff), VoiceUse::none, false, true, true};
    case SpannerKind::staff_arpeggio:
    case SpannerKind::cross_staff_tremolo:
        return {bit(A::event), bit(S::instrument), VoiceUse::none, false, false, false};
    // T-M01-06e: voltas (R-091, system, bar-aligned), gradual tempo changes
    // (R-098, system), bar repeats (R-094, staff, bar-aligned), playback
    // passages (R-136, one instrument).
    case SpannerKind::volta:
        return {bit(A::time), bit(S::system), VoiceUse::none, true, false, false};
    case SpannerKind::tempo_change:
        return {bit(A::time), bit(S::system), VoiceUse::none, false, false, false};
    case SpannerKind::bar_repeat:
        return {bit(A::time), bit(S::staff), VoiceUse::none, true, false, false};
    case SpannerKind::playback_passage:
        return {bit(A::time), bit(S::instrument), VoiceUse::none, false, false, false};
    }
    return {};
}

std::int32_t octave_shift(OctaveKind kind) noexcept {
    switch (kind) {
    case OctaveKind::ottava_alta:
        return 1;
    case OctaveKind::ottava_bassa:
        return -1;
    case OctaveKind::quindicesima_alta:
        return 2;
    case OctaveKind::quindicesima_bassa:
        return -2;
    case OctaveKind::ventiduesima_alta:
        return 3;
    case OctaveKind::ventiduesima_bassa:
        return -3;
    }
    return 0;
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

bool anchor_ok(const Anchor& a) {
    return a.offset.sign() >= 0 && a.grace_slot <= 0;
}

bool text_ok(const std::optional<std::string>& s) {
    return !s || !s->empty();
}

Result<void> content(const Slur& x) {
    if (!enum_le(x.direction, CurveDirection::down) || !enum_le(x.style, LineStyle::dotted)) {
        return bad("slur values");
    }
    return {};
}
Result<void> content(const Hairpin& x) {
    if (!enum_le(x.kind, HairpinKind::diminuendo) || !enum_le(x.style, HairpinStyle::text) ||
        (x.target && !enum_le(*x.target, DynamicKind::custom))) {
        return bad("hairpin values");
    }
    if (x.target == DynamicKind::custom) {
        return bad("hairpin.target: a dynamic kind, not custom text");
    }
    return {};
}
Result<void> content(const OctaveLine& x) {
    return enum_le(x.kind, OctaveKind::ventiduesima_bassa) ? Result<void>{}
                                                            : bad("octave_line.kind");
}
Result<void> content(const Pedal& x) {
    if (!enum_le(x.kind, PedalKind::una_corda) || !enum_le(x.style, PedalStyle::mixed) ||
        !std::all_of(x.changes.begin(), x.changes.end(), anchor_ok)) {
        return bad("pedal values");
    }
    return {};
}
Result<void> content(const TrillLine&) {
    return {};
}
Result<void> content(const Glissando& x) {
    if (!enum_le(x.kind, GlissandoKind::slide) || !enum_le(x.playback, GlissandoPlayback::harp) ||
        !enum_le(x.speed, SpeedCurve::decelerating) ||
        !(x.line == LineStyle::solid || x.line == LineStyle::wavy) || !text_ok(x.text)) {
        return bad("glissando values");
    }
    if (x.start &&
        (x.start->value.sign() < 0 ||
         (x.start->of_note && x.start->value > Rational::make(9, 10).value()))) {
        return bad("glissando.start: 0 to 0.9 of the note, or >= 0 whole notes");
    }
    return {};
}
Result<void> content(const GenericLine& x) {
    if (!enum_le(x.end, LineEnd::arrow) || !enum_le(x.line, LineStyle::wavy) ||
        !text_ok(x.start_text) || !text_ok(x.continuation_text) || !text_ok(x.end_text)) {
        return bad("line values");
    }
    return {};
}
Result<void> content(const Ossia&) {
    return {};
}
Result<void> content(const Cue& x) {
    if (!x.player.is_valid() || !x.instrument.is_valid() || !x.staff.is_valid()) {
        return bad("cue: source player, instrument and staff");
    }
    for (std::size_t i = 0; i < x.voices.size(); ++i) {
        if (x.voices[i] < 1 || x.voices[i] > 8 || (i > 0 && x.voices[i - 1] >= x.voices[i])) {
            return bad("cue.voices: 1-8, sorted, unique");
        }
    }
    if (x.clef && (!enum_le(x.clef->kind, ClefKind::none) || x.clef->line < 1 ||
                   x.clef->line > 5 || x.clef->octave < -2 || x.clef->octave > 2)) {
        return bad("cue.clef");
    }
    if (x.octave < -2 || x.octave > 2 || !text_ok(x.label)) {
        return bad("cue: octave or label");
    }
    return {};
}
Result<void> content(const HammerOn& x) {
    return text_ok(x.label) ? Result<void>{} : bad("hammer_on.label");
}
Result<void> content(const PullOff& x) {
    return text_ok(x.label) ? Result<void>{} : bad("pull_off.label");
}
Result<void> content(const StaffArpeggio& x) {
    return enum_le(x.direction, ArpeggioDirection::non_arpeggio) ? Result<void>{}
                                                                 : bad("staff_arpeggio.direction");
}
Result<void> content(const CrossStaffTremolo& x) {
    return x.strokes >= 1 && x.strokes <= 5 ? Result<void>{} : bad("cross_staff_tremolo.strokes");
}
Result<void> content(const SlashRegion&) {
    return {};
}
// T-M01-06e (src/model/structure).
Result<void> content(const Volta& x) {
    return check_structure_content(x);
}
Result<void> content(const TempoChange& x) {
    return check_structure_content(x);
}
Result<void> content(const BarRepeat& x) {
    return check_structure_content(x);
}
Result<void> content(const PlaybackPassage& x) {
    return check_structure_content(x);
}

} // namespace

Result<void> check_extended_values(const SpannerData& d) {
    JM_TRY(check_common(d.placement, d.layout_scope, d.playback));
    if (!enum_le(d.ends.kind, AnchorKind::time) || !enum_le(d.scope, SpannerScope::system)) {
        return bad("spanner: anchor kind or scope");
    }
    JM_TRY(std::visit([](const auto& c) { return content(c); }, d.content));
    const SpannerKind kind = kind_of(d.content);
    const SpannerRules rules = spanner_rules(kind);
    if (!rules_allow(rules, d.ends.kind) || !rules_allow(rules, d.scope)) {
        return bad("spanner: anchor kind or scope not allowed for the kind");
    }
    if (d.voice && (*d.voice < 1 || *d.voice > 8)) {
        return bad("spanner.voice");
    }
    if ((rules.voice == VoiceUse::required && !d.voice) ||
        (rules.voice == VoiceUse::none && d.voice)) {
        return bad("spanner.voice: required or not used by the kind");
    }
    if (d.ends.kind == AnchorKind::time) {
        if (d.ends.start.element.is_valid() || d.ends.end.element.is_valid() ||
            !anchor_ok(d.ends.start.position) || !anchor_ok(d.ends.end.position)) {
            return bad("spanner: time anchors");
        }
        const bool staff_scoped = d.scope == SpannerScope::staff || d.scope == SpannerScope::voice;
        if (staff_scoped != d.staff.is_valid()) {
            return bad("spanner.staff: exactly for staff- and voice-scoped time anchors");
        }
    } else {
        if (!d.ends.start.element.is_valid() || !d.ends.end.element.is_valid() ||
            !(d.ends.start.position == Anchor{}) || !(d.ends.end.position == Anchor{}) ||
            d.staff.is_valid()) {
            return bad("spanner: note or event anchors");
        }
    }
    if (!d.cells.empty() && kind != SpannerKind::ossia) {
        return bad("spanner.cells: ossia only");
    }
    return {};
}

} // namespace detail

core::Result<SpannerExtent> spanner_extent(const Score& score, Id spanner, const BarMap& map,
                                           const ContentIndex& index) noexcept {
    const Object* o = score.find(spanner);
    const auto* d = o ? std::get_if<SpannerData>(&o->data) : nullptr;
    if (d == nullptr) {
        return core::fail(detail::precondition_at("spanner_extent: not a spanner", spanner));
    }
    return detail::guarded<core::Result<SpannerExtent>>(
        "spanner_extent", [&]() -> core::Result<SpannerExtent> {
            SpannerExtent e;
            if (d->ends.kind == AnchorKind::time) {
                JM_ASSIGN(e.start, map.instant(d->ends.start.position));
                JM_ASSIGN(e.end, map.instant(d->ends.end.position));
                e.end_time = e.end.flow_time;
                return e;
            }
            auto place = [&](Id element) -> const EventPlace* {
                const Id event =
                    d->ends.kind == AnchorKind::note ? index.event_of_note(element) : element;
                const EventPlace* p = index.find(event);
                return p != nullptr && p->flow == map.flow() ? p : nullptr;
            };
            const EventPlace* a = place(d->ends.start.element);
            const EventPlace* b = place(d->ends.end.element);
            if (a == nullptr || b == nullptr) {
                return core::fail(detail::precondition_at("spanner_extent: anchor not placed",
                                                          spanner));
            }
            e.start = core::FlowInstant{a->flow_start, a->grace_slot};
            e.end = core::FlowInstant{b->flow_start, b->grace_slot};
            JM_ASSIGN(e.end_time, b->flow_start.add(b->duration));
            return e;
        });
}

} // namespace jubelle::model
