#pragma once
#include "articulation.h"

namespace jubelle::perform::clock {
enum class Dynamic { ppppp, pppp, ppp, pp, p, mp, mf, f, ff, fff, ffff, fffff, niente,
                     sf, sfz, fz, rf, rfz, sffz, fp, sfp, sfpp };
using Levels = std::array<std::optional<int>,13>;
struct DynamicMark {
    core::Rational at;
    core::Id instrument, staff;
    unsigned voice; // zero for all voices
    Dynamic kind;
    std::optional<int> override_mb{};
};
struct Loudness {
    int level;
    std::optional<int> accent{};
    std::optional<int> fall_to{};
};
// Resolve at a written position, independently of the order in which it plays.
// Reuse the same mark list for every pass. Levels are in millibels.
[[nodiscard]] std::optional<Loudness> dynamics(std::span<const DynamicMark> marks,
    core::Rational at, core::Id instrument, core::Id staff, unsigned voice,
    const Levels& score = {}, std::optional<int> note_velocity = {}) noexcept;

struct Hairpin {
    core::Rational begin, end;
    int start_mb, target_mb;
    [[nodiscard]] std::optional<int> level(core::Rational at) const noexcept;
};
struct Following {
    core::Rational at;
    int level;
};
[[nodiscard]] std::optional<Hairpin> hairpin(core::Rational begin, core::Rational end,
    int start, bool rising, core::Rational bar_duration,
    std::optional<int> stored = {}, std::optional<Following> following = {},
    bool niente_start = false, bool niente_end = false, const Levels& score = {}) noexcept;

struct CurveSample {
    core::Rational written;
    Tick time;
};
struct LevelPoint { Tick offset; int mb; };
[[nodiscard]] std::optional<int> attack_level(const Loudness& loudness, Tick elapsed) noexcept;
// Supply clipped endpoints and every tempo, hold and pause boundary between.
[[nodiscard]] std::optional<std::size_t> loudness_curve(const Hairpin& span,
    std::span<const CurveSample> samples, Tick note_start, std::span<LevelPoint> output) noexcept;
} // namespace jubelle::perform::clock
