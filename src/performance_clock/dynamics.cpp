#include "dynamics.h"
#include <limits>

namespace jubelle::perform::clock {
namespace {
using Q = core::Rational;
using D = Dynamic;
// [confirm] SPEC-060-R-50: provisional values for listening review.
constexpr std::array defaults{-3000,-2500,-2000,-1500,-1000,-400,0,400,800,1100,1300,1500,-6000};
int value(D mark, const Levels& score) noexcept {
    const auto i = static_cast<std::size_t>(mark);
    return score[i].value_or(defaults[i]);
}

// Reverse descending intervals so ties round toward the louder integer.
std::optional<int> blend(int a, int b, Q fraction) noexcept {
    if (a > b) {
        const auto reverse = Q::integer(1).subtract(fraction);
        if (!reverse) return {};
        return blend(b,a,*reverse);
    }
    const auto step = scaled_ticks(Tick{b}-a,fraction);
    if (step.failure != Failure::none) return {};
    return static_cast<int>(a+step.time);
}
} // namespace

std::optional<Loudness> dynamics(std::span<const DynamicMark> marks, Q at,
    core::Id instrument, core::Id staff, unsigned voice, const Levels& score,
    std::optional<int> note_velocity) noexcept {
    if (!instrument.is_valid() || !staff.is_valid() || !voice) return {};
    if (note_velocity) {
        const auto level = millibels(*note_velocity);
        if (!level) return {};
        return Loudness{*level};
    }
    const DynamicMark* base = nullptr;
    const DynamicMark* transient = nullptr;
    auto prefer = [staff](const DynamicMark& m, const DynamicMark* prior) {
        if (!prior || m.at != prior->at) return !prior || m.at > prior->at;
        if ((m.staff == staff) != (prior->staff == staff)) return m.staff == staff;
        return m.voice > prior->voice;
    };
    for (const auto& m : marks) {
        if (m.instrument != instrument || m.at > at || (m.voice && m.voice != voice)) continue;
        if (m.kind < D::ppppp || m.kind > D::sfpp) return {};
        if (m.kind >= D::sf && m.at == at) {
            if (prefer(m,transient)) transient = &m;
        } else if ((m.kind <= D::niente || m.kind >= D::fp) && prefer(m,base)) base = &m;
    }
    int current = value(D::mf,score);
    if (base) {
        if (base->kind >= D::fp) current = value(base->kind == D::sfpp ? D::pp : D::p,score);
        else current = base->override_mb.value_or(value(base->kind,score));
    }
    Loudness result{current};
    if (transient) {
        const auto kind = transient->kind;
        if (kind == D::fp) result.level = value(D::f,score);
        else result.accent = kind == D::sffz ? 800 : 600;
        if (kind >= D::fp) result.fall_to = value(kind == D::sfpp ? D::pp : D::p,score);
        if (transient->override_mb) result.level = *transient->override_mb;
    }
    return result;
}

std::optional<int> attack_level(const Loudness& loudness, Tick elapsed) noexcept {
    if (elapsed < 0) return {};
    const Tick initial = Tick{loudness.level} + loudness.accent.value_or(0);
    if (initial < std::numeric_limits<int>::min() || initial > std::numeric_limits<int>::max())
        return {};
    // [confirm] SPEC-060-R-51: fp family holds through 100 ms, then falls.
    constexpr Tick onset = frequency/10, finish = frequency/4;
    if (!loudness.fall_to || elapsed <= onset) return static_cast<int>(initial);
    if (elapsed >= finish) return loudness.fall_to;
    return blend(static_cast<int>(initial),*loudness.fall_to,
                 *Q::make(elapsed-onset,finish-onset));
}

std::optional<Hairpin> hairpin(Q begin, Q end, int start, bool rising, Q bar,
    std::optional<int> stored, std::optional<Following> following,
    bool niente_start, bool niente_end, const Levels& score) noexcept {
    if (end <= begin || bar.sign() <= 0) return {};
    if (niente_start) start = -6000;
    auto ahead = [=](int level) { return rising ? level > start : level < start; };
    int target = start;
    if (niente_end) target = -6000;
    else if (stored) target = *stored;
    else {
        for (std::size_t i = 1; i <= 10; ++i) {
            const auto candidate = score[i].value_or(defaults[i]);
            if (ahead(candidate) && (target == start ||
                (rising ? candidate < target : candidate > target))) target = candidate;
        }
        if (following && following->at >= end && ahead(following->level)) {
            auto distance = following->at.subtract(end);
            if (!distance) return {};
            if (*distance <= bar) target = following->level;
        }
    }
    return Hairpin{begin,end,start,target};
}

std::optional<int> Hairpin::level(Q at) const noexcept {
    if (end <= begin) return {};
    if (at <= begin) return start_mb;
    if (at >= end) return target_mb;
    const auto width = end.subtract(begin);
    const auto offset = at.subtract(begin);
    if (!width || !offset) return {};
    const auto t = offset->divide(*width);
    if (!t) return {};
    return blend(start_mb,target_mb,*t);
}

std::optional<std::size_t> loudness_curve(const Hairpin& span,
    std::span<const CurveSample> samples, Tick start, std::span<LevelPoint> output) noexcept {
    if (samples.size() < 2 || samples.front().time < start ||
        samples.back().time <= samples.front().time ||
        (start < 0 && samples.back().time > std::numeric_limits<Tick>::max()+start)) return {};
    const auto first = span.level(samples.front().written);
    const auto last = span.level(samples.back().written);
    if (!first || !last) return {};
    const Tick origin = samples.front().time;
    const Tick duration = samples.back().time - origin;
    std::size_t count = 0;
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const auto& s = samples[i];
        if (s.time > samples.back().time || (i && (s.time <= samples[i-1].time ||
            s.written < samples[i-1].written))) return {};
        const auto level = span.level(s.written);
        if (!level) return {};
        if (i && i+1 < samples.size()) {
            const auto ratio = Q::make(s.time-origin,duration);
            const auto linear = blend(*first,*last,*ratio);
            if (!linear) return {};
            const Tick error = Tick{*level} - *linear;
            if (error >= -25 && error <= 25) continue;
        }
        if (count == output.size()) return {};
        output[count++] = {s.time-start,*level};
    }
    return count;
}
} // namespace jubelle::perform::clock
