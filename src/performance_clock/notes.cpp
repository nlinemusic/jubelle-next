#include "notes.h"

namespace jubelle::perform::clock {
std::optional<Pitch> sounding_pitch(std::int32_t concert, std::int32_t tuning) noexcept {
    const auto value = static_cast<std::int64_t>(concert) + tuning;
    // [confirm] SPEC-060-R-28: check the nearest key after rounding.
    if (value < -5000 || value >= 1275000) return {};
    const auto key = static_cast<int>((value + 5000) / 10000);
    return Pitch{key, static_cast<int>(value) - key * 10000};
}

std::optional<Strike> percussion(Drum drum) noexcept {
    if (!drum.component.is_valid() || !drum.key || *drum.key < 0 || *drum.key > 127)
        return {};
    return Strike{drum.component, drum.variant, {*drum.key, 0}};
}

std::optional<NoteWindow> note_window(const Timeline& timeline, WaitIndex waits,
                                      PlayedRange range, Beat attack,
                                      core::Rational logical_duration) noexcept {
    if (!range.bar.is_valid() || range.from.sign() < 0 || attack.offset < range.from ||
        attack.offset >= range.to || logical_duration.sign() <= 0) return {};
    const auto remaining = range.to.subtract(attack.offset);
    if (!remaining) return {};
    const bool clipped = logical_duration > *remaining;
    auto limit = range.to;
    if (logical_duration < *remaining) {
        const auto end = attack.offset.add(logical_duration);
        if (!end) return {};
        limit = *end;
    }
    const auto start = timeline.times(attack, waits);
    const auto finish = timeline.times({attack.visit, limit}, waits);
    if (!start || !finish || finish->release <= start->departure) return {};
    return NoteWindow{start->departure, finish->release, clipped,
                      finish->release > finish->arrival};
}
} // namespace jubelle::perform::clock
