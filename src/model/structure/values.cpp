// jubelle_model (T-M01-06e): per-object value checks of structure objects
// (markers, jumps, voltas, bar repeats, playback passages) and of the
// library objects (text styles, chord conventions, techniques), as
// documented in structure_data.h; the copy and paste helpers of these kinds.
#include "structure_internal.h"

#include "../attachments/values_internal.h"
#include "../organisation/score_internal.h"
#include "../time/extension_internal.h"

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

bool anchor_ok(const Anchor& a) {
    return a.offset.sign() >= 0 && a.grace_slot <= 0;
}

bool text_ok(const std::optional<std::string>& s) {
    return !s || !s->empty();
}

// A sparse parameter map: identifiers, sorted, unique.
bool parameters_ok(const PlaybackOverrides& p) {
    for (std::size_t i = 0; i < p.size(); ++i) {
        if (!is_identifier(p[i].id) || (i > 0 && !(p[i - 1].id < p[i].id))) {
            return false;
        }
    }
    return true;
}

} // namespace

// --- Spanner kinds ---------------------------------------------------------------------------

Result<void> check_structure_content(const Volta& v) {
    if (v.endings.empty() || !enum_le(v.hook, VoltaHook::open) || !text_ok(v.text)) {
        return bad("volta values");
    }
    for (std::size_t i = 0; i < v.endings.size(); ++i) {
        if (v.endings[i] < 1 || (i > 0 && v.endings[i - 1] >= v.endings[i])) {
            return bad("volta.endings: positive, ascending, unique");
        }
    }
    return {};
}

Result<void> check_structure_content(const BarRepeat& v) {
    if (v.group_size != 1 && v.group_size != 2 && v.group_size != 4) {
        return bad("bar_repeat.group_size: 1, 2 or 4");
    }
    if (v.count_every && *v.count_every < 1) {
        return bad("bar_repeat.count_every");
    }
    return {};
}

Result<void> check_structure_content(const PlaybackPassage& v) {
    if (!v.instrument.is_valid()) {
        return bad("playback_passage.instrument");
    }
    for (std::size_t i = 0; i < v.blocks.size(); ++i) {
        const ArticulationOverrideBlock& b = v.blocks[i];
        if (!is_identifier(b.articulation) ||
            (i > 0 && !(v.blocks[i - 1].articulation < b.articulation)) ||
            !parameters_ok(b.parameters)) {
            return bad("playback_passage.blocks: identifiers, sorted, unique");
        }
    }
    return {};
}

// --- Objects -----------------------------------------------------------------------------------

Result<void> check_extended_values(const MarkerData& d) {
    if (!anchor_ok(d.position) || !enum_le(d.kind, MarkerKind::to_coda) || d.label.empty() ||
        (d.glyph && !is_glyph_name(*d.glyph)) || !text_ok(d.text)) {
        return bad("marker values");
    }
    return {};
}

Result<void> check_extended_values(const JumpData& d) {
    if (!anchor_ok(d.position) || !enum_le(d.kind, JumpKind::custom) ||
        !enum_le(d.ending, JumpEnding::al_segno) || !text_ok(d.text)) {
        return bad("jump values");
    }
    return {};
}

Result<void> check_extended_values(const TextStyleData& d) {
    if (d.name.empty() || !text_ok(d.font_family) || (d.size && d.size->sign() <= 0)) {
        return bad("text_style values");
    }
    return {};
}

Result<void> check_extended_values(const ChordConventionData& d) {
    if (d.name.empty() || !enum_le(d.alteration_order, AlterationOrder::descending)) {
        return bad("chord_convention values");
    }
    for (std::size_t i = 0; i < d.symbols.size(); ++i) {
        if (!is_identifier(d.symbols[i].element) ||
            (i > 0 && !(d.symbols[i - 1].element < d.symbols[i].element))) {
            return bad("chord_convention.symbols: identifiers, sorted, unique");
        }
    }
    return {};
}

Result<void> check_extended_values(const TechniqueData& d) {
    if (!is_identifier(d.identifier) || !is_identifier(d.cancel_group) || d.name.empty()) {
        return bad("technique values");
    }
    return {};
}

// --- Copy and paste ----------------------------------------------------------------------------

bool is_structure(const ObjectData& data) noexcept {
    return data.index() >= static_cast<std::size_t>(ObjectKind::marker);
}

Slot library_slot(ObjectKind kind) noexcept {
    switch (kind) {
    case ObjectKind::drum_kit:
        return Slot::score_drum_kits;
    case ObjectKind::swing_feel:
        return Slot::score_swing_feels;
    case ObjectKind::text_style:
        return Slot::score_text_styles;
    case ObjectKind::chord_convention:
        return Slot::score_chord_conventions;
    case ObjectKind::technique:
        return Slot::score_techniques;
    default:
        return Slot::score_tunings;
    }
}

namespace {

bool lost(Id before, Id after) {
    return before.is_valid() && !after.is_valid();
}

bool feel_lost(const FeelRef& before, const FeelRef& after) {
    return lost(before.custom, after.custom);
}

} // namespace

bool structure_pastable(const ObjectData& original, const ObjectData& rewritten) noexcept {
    if (original.index() != rewritten.index()) {
        return false;
    }
    return std::visit(
        [&](const auto& before) -> bool {
            using T = std::remove_cvref_t<decltype(before)>;
            const T& after = std::get<T>(rewritten);
            if constexpr (std::is_same_v<T, JumpData>) {
                return !lost(before.target, after.target) &&
                       !lost(before.play_until, after.play_until) &&
                       !lost(before.continue_at, after.continue_at);
            } else if constexpr (std::is_same_v<T, SwingChangeData>) {
                return !feel_lost(before.feel, after.feel) &&
                       (before.players.empty() || !after.players.empty());
            } else if constexpr (std::is_same_v<T, SwingOverrideData>) {
                return !feel_lost(before.feel, after.feel) &&
                       !lost(before.instrument, after.instrument);
            } else if constexpr (std::is_same_v<T, SwingMarkingData>) {
                return !lost(before.change, after.change);
            } else if constexpr (std::is_same_v<T, PlaybackSettingsData>) {
                return !feel_lost(before.default_feel, after.default_feel);
            } else if constexpr (std::is_same_v<T, SpannerData>) {
                const auto* a = std::get_if<PlaybackPassage>(&before.content);
                const auto* b = std::get_if<PlaybackPassage>(&after.content);
                return a == nullptr || b == nullptr || !lost(a->instrument, b->instrument);
            } else {
                return true;
            }
        },
        original);
}

} // namespace jubelle::model::detail
