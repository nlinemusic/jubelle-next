#include "jubelle/tone_kernel/tone.h"
#include "jubelle/core/hash.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace jubelle::tone_kernel {
namespace {
constexpr double tau = 2.0 * std::numbers::pi_v<double>;
constexpr double ceiling = 0.00003162277660168379; // -90 dBFS peak bound
constexpr double root_two = std::numbers::sqrt2_v<double>;
constexpr double root_three = 1.7320508075688772935;
constexpr double nominal_rms = 0.1;

bool valid_rate(std::uint32_t rate) noexcept { return rate >= min_rate && rate <= max_rate; }
std::uint32_t frames(std::uint32_t rate, std::uint32_t millis) noexcept {
    return (rate * millis + 500u) / 1000u; // bounds ensure no overflow
}
double db_gain(double db) noexcept { return std::pow(10.0, db / 20.0); }
// SplitMix64; use the adopted core finaliser, then 53 exact high bits.
double unit(std::uint64_t& state) noexcept {
    state += 0x9e3779b97f4a7c15ULL;
    return static_cast<double>(core::mix64(state) >> 11u) * 0x1p-53;
}
struct Timbre {
    std::array<double, 8> weights;
    std::uint32_t attack, decay;
    double sustain_db;
    std::uint32_t release;
    bool falling;
};
constexpr std::array timbres{
    Timbre{{1,.35,.40,.12,.10,.05,.03,.02},25,60,-2,60,false},
    Timbre{{1,.80,.60,.45,.30,.20,.12,.08},20,80,-2,60,false},
    Timbre{{1,.55,.40,.28,.20,.14,.10,.07},45,80,-1,90,false},
    Timbre{{1,.50,.25,.15,.08,.05,.03,.02},3,0,0,90,true},
};
// Mean square of linear attack + exponential 12 dB/s fall over first 250ms.
double falling_rms(double attack_seconds) noexcept {
    constexpr double duration = .25;
    const double k = 12.0 * std::log(10.0) / 10.0;
    return std::sqrt((attack_seconds / 3.0 - std::expm1(-k * (duration - attack_seconds)) / k) / duration);
}
// [confirm] The percussion envelope is a 2 ms linear attack and a linear
// fall to zero by the specified duration. Calibrate its first 50 ms.
double drum_envelope_rms(double attack, double duration) noexcept {
    constexpr double window = .05;
    const double tail = std::min(window, duration) - attack;
    const double remaining = duration - attack;
    const double x = tail / remaining;
    return std::sqrt((attack / 3.0 + tail * (1.0 - x + x*x/3.0)) / window);
}
} // namespace

std::optional<double> pitch_hz(unsigned key, double offset) noexcept {
    if (key > 127u || !std::isfinite(offset)) return {};
    const double hz = 440.0 * std::exp2((static_cast<double>(key) + offset - 69.0) / 12.0);
    if (!std::isfinite(hz) || hz <= 0.0) return {};
    return hz;
}
std::optional<double> loudness_gain(std::int32_t mb) noexcept {
    if (mb < min_loudness_mb || mb > max_loudness_mb) return {};
    return db_gain(static_cast<double>(mb) / 100.0);
}

bool PitchedVoice::start(PitchedAttack a) noexcept {
    *this = {};
    const auto hz = pitch_hz(a.key, a.offset_semitones);
    const auto gain = loudness_gain(a.loudness_mb);
    const auto family = static_cast<std::size_t>(a.family);
    if (!hz || !gain || !valid_rate(a.sample_rate) || family >= timbres.size()) return false;
    const auto& t = timbres[family];
    const double rate = static_cast<double>(a.sample_rate);
    attack_frames_ = frames(a.sample_rate,t.attack);
    decay_frames_ = frames(a.sample_rate,t.decay);
    attack_step_ = 1.0 / static_cast<double>(attack_frames_);
    sustain_ = db_gain(t.sustain_db);
    release_factor_ = db_gain(-60.0 / static_cast<double>(frames(a.sample_rate,t.release)));
    falling_ = t.falling;
    decay_factor_ = falling_ ? db_gain(-12.0 / rate) : db_gain(t.sustain_db / static_cast<double>(decay_frames_));
    double energy = 0.0;
    for (std::size_t i = 0; i < t.weights.size(); ++i) {
        const double partial = *hz * static_cast<double>(i+1);
        if (partial > 0.45 * rate) break;
        const double phase = tau * unit(a.seed);
        const double step = tau * partial / rate;
        partials_[i] = {std::sin(phase), std::cos(phase), std::sin(step), std::cos(step), t.weights[i]};
        energy += t.weights[i] * t.weights[i];
        ++partial_count_;
    }
    if (partial_count_ == 0) return true;
    const double reference = falling_ ? falling_rms(static_cast<double>(attack_frames_)/rate) : sustain_;
    const double normalizer = nominal_rms * root_two * *gain / (std::sqrt(energy) * reference);
    for (std::size_t i=0; i<partial_count_; ++i) {
        partials_[i].weight *= normalizer;
        peak_bound_ += partials_[i].weight;
    }
    active_ = true;
    return true;
}
void PitchedVoice::release() noexcept {
    if (!active_ || stage_ == Stage::release) return;
    stage_ = Stage::release;
    if (envelope_ * peak_bound_ < ceiling) active_ = false;
}
void PitchedVoice::advance_envelope() noexcept {
    switch(stage_) {
    case Stage::attack:
        if (++stage_frame_ >= attack_frames_) {
            envelope_ = 1.0;
            stage_frame_ = 0;
            stage_ = falling_ ? Stage::falling : Stage::decay;
        } else envelope_ = static_cast<double>(stage_frame_) * attack_step_;
        break;
    case Stage::decay:
        if (++stage_frame_ >= decay_frames_) {
            envelope_ = sustain_;
            stage_ = Stage::sustain;
        } else envelope_ *= decay_factor_;
        break;
    case Stage::sustain: break;
    case Stage::falling:
        envelope_ *= decay_factor_;
        if (envelope_ * peak_bound_ < ceiling) active_ = false;
        break;
    case Stage::release:
        envelope_ *= release_factor_;
        if (envelope_ * peak_bound_ < ceiling) active_ = false;
        break;
    }
}
float PitchedVoice::next() noexcept {
    if (!active_) return 0.0f;
    double sample = 0.0;
    const bool renorm = ++renorm_frame_ == 4096u;
    if (renorm) renorm_frame_ = 0;
    for (std::size_t i=0; i<partial_count_; ++i) {
        auto& p = partials_[i];
        sample += p.sine * p.weight;
        const double s = p.sine*p.step_cosine + p.cosine*p.step_sine;
        const double c = p.cosine*p.step_cosine - p.sine*p.step_sine;
        if (renorm) {
            const double inverse = 1.0 / std::sqrt(s*s + c*c);
            p.sine = s*inverse;
            p.cosine = c*inverse;
        } else { p.sine=s; p.cosine=c; }
    }
    const auto result = static_cast<float>(sample * envelope_);
    advance_envelope();
    return result;
}

std::optional<DrumShape> drum_shape(unsigned key) noexcept {
    if (key > 127u) return {};
    switch (key) {
    case 35: case 36: return DrumShape{DrumKind::kick,120,50,180,false,false};
    // [confirm] Even spacing in listed key order over the required 80..200 Hz.
    case 41: case 43: case 45: case 47: case 48: case 50: {
        constexpr std::array keys{41u,43u,45u,47u,48u,50u};
        const double hz=80.0 + 24.0 * static_cast<double>(std::find(keys.begin(),keys.end(),key)-keys.begin());
        return DrumShape{DrumKind::tom,hz,hz,250,false,false};
    }
    case 37: case 38: case 40: return DrumShape{DrumKind::snare,190,190,150,true,false};
    case 42: case 44: return DrumShape{DrumKind::hat,0,0,50,true,true};
    case 46: return DrumShape{DrumKind::hat,0,0,350,true,true};
    case 49: case 51: case 52: case 53: case 55: case 57: case 59:
        return DrumShape{DrumKind::cymbal,0,0,900,true,true};
    default: return DrumShape{DrumKind::click,800,800,60,false,false};
    }
}
double DrumVoice::Filter::run(double x) noexcept {
    const double y = b0*x + z1;
    z1 = b1*x - a1*y + z2;
    z2 = b2*x - a2*y;
    return y;
}
bool DrumVoice::start(DrumAttack a) noexcept {
    *this = {};
    const auto shape = drum_shape(a.key);
    const auto gain = loudness_gain(a.loudness_mb);
    if (!shape || !gain || !valid_rate(a.sample_rate)) return false;
    shape_ = *shape;
    seed_ = a.seed;
    phase_ = tau * unit(seed_);
    frames_ = frames(a.sample_rate,shape_.duration_ms);
    attack_frames_ = frames(a.sample_rate,2u);
    const double rate = static_cast<double>(a.sample_rate);
    step_ = tau * shape_.initial_hz / rate;
    step_delta_ = tau * (shape_.final_hz - shape_.initial_hz) / (rate * static_cast<double>(frames_-1u));
    scale_ = nominal_rms * *gain / drum_envelope_rms(static_cast<double>(attack_frames_)/rate,static_cast<double>(frames_)/rate);
    noise_scale_ = root_three;
    if (shape_.high_noise) {
        // [confirm] Cascaded second-order high-pass sections at 5 kHz;
        // digital high-pass approximation, not brick-wall spectral support.
        const double w = tau * 5000.0 / rate;
        const double c = std::cos(w), alpha = std::sin(w) / root_two;
        const double a0 = 1.0 + alpha;
        const double b0 = (1.0 + c) / (2.0*a0);
        const Filter section{b0,-2.0*b0,b0,-2.0*c/a0,(1.0-alpha)/a0,0,0};
        highpass_[0] = section;
        highpass_[1] = section;
        // Expected variance contribution of the filter = sum of squared
        // impulse response. Fixed bound covers its decay at all allowed rates.
        Filter f0=section, f1=section;
        double energy=0.0;
        for (unsigned i=0;i<2048u;++i) {
            const double y=f1.run(f0.run(i==0 ? 1.0 : 0.0));
            energy += y*y;
        }
        noise_scale_ /= std::sqrt(energy);
    }
    return true;
}
float DrumVoice::next() noexcept {
    if (!active()) return 0.0f;
    const double e = frame_ < attack_frames_ ? static_cast<double>(frame_) / static_cast<double>(attack_frames_) :
        static_cast<double>(frames_-1u-frame_) / static_cast<double>(frames_-1u-attack_frames_);
    const bool tone = shape_.initial_hz > 0.0;
    double y = 0.0;
    if (tone) {
        y = root_two * std::sin(phase_);
        phase_ += step_;
        if (phase_ >= tau) phase_ -= tau;
        step_ += step_delta_;
    }
    if (shape_.noise) {
        double noise = 2.0*unit(seed_) - 1.0;
        if (shape_.high_noise) noise=highpass_[1].run(highpass_[0].run(noise));
        y += noise_scale_*noise;
        if (tone) y /= root_two; // [confirm] equal-RMS tone/noise blend
    }
    ++frame_;
    return static_cast<float>(scale_*e*y);
}
} // namespace jubelle::tone_kernel
