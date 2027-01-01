#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>

namespace jubelle::mix {
struct Pair { float left{}, right{}; };
struct Gain { double left{}, right{}; };
struct Controls {
    double trim{}, fader{}, pan{}; // dB, dB (-infinity allowed), normalized [-1,1]
    bool mono{}, muted{}, audible{true};
};

// Entirely builder-side. Reduce the exponent before evaluating exp by Taylor.
inline double linear(double db) noexcept {
    double x = db * (0.1151292546497022842 / 64);
    double value = 1;
    for (int n = 12; n; --n) value = 1 + value*x/n;
    for (int n = 0; n < 6; ++n) value *= value;
    return value;
}

inline double level(double db) noexcept {
    if (!std::isfinite(db)) return 0;
    return linear(std::clamp(db,-90.0,12.0));
}

inline double sineQuarter(double fraction) noexcept {
    if (fraction == 0 || fraction == 1) return fraction;
    const double x = fraction * 1.57079632679489661923;
    double sum = 1;
    for (int n = 19; n >= 3; n -= 2) sum = 1 - sum*x*x/(n*(n-1));
    return sum*x;
}

struct Taps { double pre{}; Gain output{}; };
inline Taps targets(Controls c) noexcept {
    if (!c.audible || c.muted || !std::isfinite(c.trim) || !std::isfinite(c.pan)) return {};
    const double pre = linear(std::clamp(c.trim,-24.0,24.0));
    const double scale = pre * level(c.fader);
    const double p = std::clamp(c.pan,-1.0,1.0);
    auto side = [&](double pos) {
        double g = sineQuarter((1+pos)/2);
        return scale*(c.mono ? g : pos >= 0 ? 1 : g/sineQuarter(0.5));
    };
    return {pre,{side(-p),side(p)}};
}

inline double ensemble(unsigned sounding) noexcept {
    return sounding >= 26 ? linear(-14) : 1/std::sqrt(double(std::max(1u,sounding)));
}

class Ramp {
    double value{}, target{}, step{};
    unsigned left{};
public:
    void reset(double v) noexcept { value = target = v; left = 0; }
    void change(double v, unsigned frames) noexcept {
        if (!frames) { reset(v); return; }
        if (target == v) return;
        target = v;
        left = frames;
        step = (v-value)/frames;
    }
    double next() noexcept {
        if (left) value = --left ? value+step : target;
        return value;
    }
};

struct Signal { Pair pre, post; };
class Strip {
    Ramp pre, left, right;
public:
    void set(Taps t, unsigned frames = 0) noexcept {
        pre.change(t.pre,frames);
        left.change(t.output.left,frames);
        right.change(t.output.right,frames);
    }
    // Mono inputs arrive duplicated. Pre is after trim and mute, before fader and pan.
    Signal process(Pair input) noexcept {
        const double gain = pre.next();
        return {{float(input.left*gain),float(input.right*gain)},
                {float(input.left*left.next()),float(input.right*right.next())}};
    }
};

struct Meter {
    double peak{}, energy{};
    std::uint64_t count{}, clips{}, invalid{};
    void observe(float sample) noexcept {
        if (!std::isfinite(sample)) { ++invalid; return; }
        peak = std::max(peak,std::abs(double(sample)));
        clips += std::abs(sample)>1;
        energy += double(sample)*sample;
        ++count;
    }
    double rms() const noexcept { return count ? std::sqrt(energy/double(count)) : 0; }
};

// Fixed storage for rates through 384 kHz. Prepare off the callback thread.
// Every arriving peak can demand a steeper descent. Keep descending until
// the deepest outstanding peak is safe, then hold through its output frame.
class Limiter {
    static constexpr unsigned capacity = 1920;
    std::array<Pair,capacity> delay{};
    // Minimum gain for the next length+1 frames. A tree bounds the work
    // per sample even when the peak sequence changes direction.
    std::array<double,4096> tree{};
    unsigned index{}, length{}, release{}, cursor{}, remaining{};
    double gain{1}, slope{}, destination{1}, rise{};
    std::uint64_t invalid{};

    float clean(float x) noexcept {
        if (std::isfinite(x)) return x;
        ++invalid;
        return 0;
    }
public:
    // Largest binary32 at or below 10^(-1/20).
    static constexpr float ceiling = 0.891250908374786376953125f;
    bool prepare(unsigned rate) noexcept {
        *this = {};
        if (rate < 8000 || rate > 384000) return false;
        tree.fill(1);
        length = (rate+199)/200;
        release = (rate+9)/10;
        return true;
    }
    unsigned latency() const noexcept { return length; }
    double reduction() const noexcept { return 1-gain; }
    std::uint64_t rejected() const noexcept { return invalid; }

    Pair process(Pair in) noexcept {
        if (!length) return {};
        in = {clean(in.left),clean(in.right)};
        Pair out = delay[index];
        delay[index] = in;
        if (++index == length) index = 0;
        const double peak = std::max(std::abs(in.left),std::abs(in.right));
        const double need = peak > ceiling ? ceiling/peak : 1;
        unsigned node = 2048 + cursor;
        if (++cursor > length) cursor = 0;
        tree[node] = need;
        while (node > 1) {
            node /= 2;
            tree[node] = std::min(tree[node*2], tree[node*2+1]);
        }
        const double target = tree[1];
        if (target < gain) {
            slope = std::max(slope,(gain-target)/length);
            gain = std::max(target,gain-slope);
            remaining = 0;
        } else {
            slope = 0;
            if (target == gain) remaining = 0;
            else {
                if (!remaining || destination != target) {
                    remaining = release;
                    destination = target;
                    rise = (target-gain)/release;
                }
                gain = --remaining ? std::min(target,gain+rise) : target;
            }
        }
        auto apply = [&](float x) {
            return std::clamp(float(x*gain),-ceiling,ceiling);
        };
        return {apply(out.left),apply(out.right)};
    }
};

class Master {
    Ramp main;
    Limiter limiter;
    unsigned ramp{};
public:
    Meter l, r;
    bool prepare(unsigned rate, double gain) noexcept {
        l = r = {};
        main.reset(gain);
        ramp = rate/100;
        return limiter.prepare(rate);
    }
    void change(double gain) noexcept { main.change(gain,ramp); }
    const Limiter& stats() const noexcept { return limiter; }
    Pair process(std::span<const Pair> inputs) noexcept {
        double a = 0, b = 0;
        for (auto s : inputs) { a += s.left; b += s.right; }
        const auto g = main.next();
        Pair in{float(a*g),float(b*g)};
        l.observe(in.left);
        r.observe(in.right);
        return limiter.process(in);
    }
};
}
