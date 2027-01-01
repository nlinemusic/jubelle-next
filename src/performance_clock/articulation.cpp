#include "articulation.h"
#include <algorithm>
#include <limits>

namespace jubelle::perform::clock {
namespace {
// [confirm] SPEC-060-R-54 provisional conversion anchors.
constexpr std::array levels{-3000,-2000,-1500,-1000,-400,0,400,800,1100};
constexpr std::array velocities{1,16,33,49,64,80,96,112,127};

int interpolate(int x, const std::array<int,9>& xs, const std::array<int,9>& ys) noexcept {
    if (x <= xs.front()) return ys.front();
    if (x >= xs.back()) return ys.back();
    const auto i = static_cast<std::size_t>(std::lower_bound(xs.begin(),xs.end(),x)-xs.begin());
    const int width = xs[i] - xs[i-1];
    return ys[i-1] + ((x-xs[i-1]) * (ys[i]-ys[i-1]) + width/2) / width;
}

// [confirm] SPEC-060-R-46 pending listening review.
constexpr std::array defaults{
    Override{50,Addition{0}}, Override{30,Addition{100}}, Override{100,Addition{0}},
    Override{75,Addition{0}}, Override{{},Addition{400}}, Override{75,Addition{600}},
    Override{{},Addition{200}}, Override{100,Addition{200}}, Override{{},Addition{-200}}
};
} // namespace

int velocity(int level) noexcept { return interpolate(level, levels, velocities); }
std::optional<int> millibels(int v) noexcept {
    if (v < 1 || v > 127) return {};
    return interpolate(v, velocities, levels);
}

std::optional<Style> resolve_marks(std::span<const MarkSettings> marks, int level,
                                   std::optional<int> dynamic_accent) noexcept {
    Style result{};
    if (dynamic_accent) result.addition = Choice{*dynamic_accent, Source::element};
    for (const auto& mark : marks) {
        const auto kind = static_cast<std::size_t>(mark.kind);
        if (kind >= defaults.size()) return {};
        auto settings = defaults[kind];
        Source length_source = Source::builtin, accent_source = Source::builtin;
        for (auto i = mark.overrides.size(); i > 0; --i) {
            const auto& patch = mark.overrides[i-1];
            if (patch.percent) {
                settings.percent = patch.percent;
                length_source = static_cast<Source>(i-1);
            }
            if (patch.addition) {
                settings.addition = patch.addition;
                accent_source = static_cast<Source>(i-1);
            }
        }
        if ((length_source == Source::passage || accent_source == Source::passage)
            && !mark.passage.is_valid()) return {};
        if (settings.percent) {
            if (*settings.percent <= 0) return {};
            if (!result.percent || *settings.percent < result.percent->value)
                result.percent = Choice{*settings.percent, length_source,
                    length_source == Source::passage ? mark.passage : core::Id{}};
        }
        int amount = settings.addition->amount;
        if (settings.addition->velocity_delta) {
            const auto v = std::clamp<Tick>(Tick{velocity(level)} + amount, 1, 127);
            const Tick delta = Tick{*millibels(static_cast<int>(v))} - level;
            if (delta < std::numeric_limits<int>::min() || delta > std::numeric_limits<int>::max())
                return {};
            amount = static_cast<int>(delta);
        }
        if (!result.addition || amount > result.addition->value)
            result.addition = Choice{amount, accent_source,
                accent_source == Source::passage ? mark.passage : core::Id{}};
    }
    return result;
}

Position sounding_end(NoteWindow note, Tick start, const Style& style,
                      bool slurred, std::optional<Tick> limit) noexcept {
    constexpr auto max = std::numeric_limits<Tick>::max();
    constexpr Position invalid{0,Failure::invalid}, overflow{0,Failure::overflow};
    if (note.end <= note.start || (limit && *limit <= start)) return invalid;
    if (note.start < 0 && note.end > max + note.start) return overflow;
    const Tick nominal = note.end - note.start;
    Tick end = note.end;
    if (!note.held && style.percent) {
        if (style.percent->value <= 0) return invalid;
        const auto length = scaled_ticks(nominal, *core::Rational::make(style.percent->value,100));
        if (length.failure != Failure::none || start > max - length.time) return overflow;
        end = start + length.time;
    } else if (!note.held && !slurred) {
        const auto gap = scaled_ticks(nominal, *core::Rational::make(1,20));
        end -= std::min(gap.time, frequency * 3 / 100);
    }
    // [confirm] SPEC-060-R-37. A hard instrument/grace limit wins over
    // the provisional 10 ms minimum if the two cannot both be satisfied.
    if (start > max - frequency / 100) return overflow;
    end = std::max(end, start + frequency / 100);
    if (limit) end = std::min(end,*limit);
    return {end,Failure::none};
}
} // namespace jubelle::perform::clock
