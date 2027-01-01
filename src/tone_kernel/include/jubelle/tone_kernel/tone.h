// Interface-neutral, per-attack test-tone DSP (SPEC-070 R-34, R-40..R-44).
// This is not the source/transport API; the eventual FS-5 adapter owns attacks,
// event ramps, voice slots, device lifetime and stop/reset scheduling.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace jubelle::tone_kernel {

// [confirm] Provisional kernel input bounds; not an audio-device negotiation rule.
inline constexpr std::uint32_t min_rate = 16000;
inline constexpr std::uint32_t max_rate = 384000;
inline constexpr std::int32_t min_loudness_mb = -12000;
inline constexpr std::int32_t max_loudness_mb = 2400;

enum class Family : std::uint8_t { woodwind, brass, strings, falling };
// Caller maps saxophones to brass; voices/other to strings; keyboards,
// plucked and pitched percussion to falling.
[[nodiscard]] std::optional<double> pitch_hz(unsigned key, double offset_semitones) noexcept;
[[nodiscard]] std::optional<double> loudness_gain(std::int32_t millibels) noexcept;

struct PitchedAttack {
    std::uint32_t sample_rate = 48000;
    unsigned key = 69;
    double offset_semitones = 0;
    std::int32_t loudness_mb = 0;
    Family family = Family::woodwind;
    // Stable attack-ID reduction belongs to the adapter; this kernel accepts
    // an already deterministic 64-bit seed, independent of voice-slot identity.
    std::uint64_t seed = 0;
};

class PitchedVoice {
public:
    // Invalid input clears any old state, returns false, and produces silence.
    // A valid pitch above the partial cutoff succeeds silently (no partials).
    [[nodiscard]] bool start(PitchedAttack attack) noexcept;
    void release() noexcept;
    [[nodiscard]] float next() noexcept;
    [[nodiscard]] bool active() const noexcept { return active_; }
    [[nodiscard]] std::size_t partial_count() const noexcept { return partial_count_; }
    // Gain of the envelope for the next frame, before oscillator and loudness.
    [[nodiscard]] double envelope() const noexcept { return envelope_; }

private:
    struct Partial {
        double sine{}, cosine{}, step_sine{}, step_cosine{}, weight{};
    };
    enum class Stage : std::uint8_t { attack, decay, sustain, falling, release };
    void advance_envelope() noexcept;
    std::array<Partial, 8> partials_{};
    std::size_t partial_count_{};
    std::uint32_t attack_frames_{}, decay_frames_{}, stage_frame_{}, renorm_frame_{};
    double envelope_{}, attack_step_{}, decay_factor_{}, sustain_{}, release_factor_{}, peak_bound_{};
    Stage stage_ = Stage::attack;
    bool falling_{}, active_{};
};

enum class DrumKind : std::uint8_t { kick, tom, snare, hat, cymbal, click };
struct DrumShape {
    DrumKind kind;
    double initial_hz, final_hz;
    std::uint32_t duration_ms;
    bool noise, high_noise;
};
// Only valid MIDI playback keys 0..127 are accepted.
[[nodiscard]] std::optional<DrumShape> drum_shape(unsigned key) noexcept;
struct DrumAttack {
    std::uint32_t sample_rate = 48000;
    unsigned key = 36;
    std::int32_t loudness_mb = 0;
    std::uint64_t seed = 0;
};
class DrumVoice {
public:
    [[nodiscard]] bool start(DrumAttack attack) noexcept;
    [[nodiscard]] float next() noexcept;
    [[nodiscard]] bool active() const noexcept { return frame_ < frames_; }
    [[nodiscard]] std::uint32_t duration_frames() const noexcept { return frames_; }
private:
    struct Filter {
        double b0{}, b1{}, b2{}, a1{}, a2{}, z1{}, z2{};
        [[nodiscard]] double run(double x) noexcept;
    };
    Filter highpass_[2]{};
    std::uint64_t seed_{};
    std::uint32_t frames_{}, frame_{}, attack_frames_{};
    double phase_{}, step_{}, step_delta_{}, scale_{}, noise_scale_{};
    DrumShape shape_{};
};
} // namespace jubelle::tone_kernel
