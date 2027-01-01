#include "jubelle/wav_pcm/encoder.h"

#include <cmath>
#include <limits>
#include <string_view>

namespace jubelle::wav_pcm {
namespace {

void tag(std::span<std::byte> bytes, std::size_t start, std::string_view text) noexcept {
    for (std::size_t i = 0; i < text.size(); ++i)
        bytes[start + i] = static_cast<std::byte>(text[i]);
}

void little_endian(std::span<std::byte> bytes, std::size_t start,
                   std::uint32_t value, unsigned width) noexcept {
    for (unsigned i = 0; i < width; ++i)
        bytes[start + i] = static_cast<std::byte>((value >> (i * 8U)) & 0xffU);
}

std::int32_t quantise(float sample) noexcept {
    constexpr std::int32_t positive_limit = 8388607;
    constexpr std::int32_t negative_limit = -8388608;
    if (sample >= 1.0F) return positive_limit;
    if (sample <= -1.0F) return negative_limit;

    // The input is finite, and its power-of-two scaling is exact in double.
    // Work with the magnitude so tie handling is symmetric, and do not rely
    // on the caller's floating-point rounding mode.
    const double magnitude = std::abs(static_cast<double>(sample)) * 8388608.0;
    auto whole = static_cast<std::int32_t>(magnitude);
    const double remainder = magnitude - static_cast<double>(whole);
    if (remainder > 0.5 || (remainder == 0.5 && whole % 2 != 0)) ++whole;
    if (sample < 0.0F) return -whole;
    return whole > positive_limit ? positive_limit : whole;
}

} // namespace

Encoder::Encoder(std::uint64_t frames, std::uint32_t rate) noexcept : total_(frames) {
    if (rate != 44100 && rate != default_rate && rate != 96000) {
        error_ = Error::invalid_rate;
        return;
    }
    if (frames > max_frames) {
        error_ = Error::file_too_large;
        return;
    }

    const auto bytes = static_cast<std::uint32_t>(frames * frame_size);
    tag(header_, 0, "RIFF");
    little_endian(header_, 4, bytes + 36U, 4);
    tag(header_, 8, "WAVE");
    tag(header_, 12, "fmt ");
    little_endian(header_, 16, 16, 4);
    little_endian(header_, 20, 1, 2); // Integer PCM
    little_endian(header_, 22, 2, 2); // Stereo
    little_endian(header_, 24, rate, 4);
    little_endian(header_, 28, rate * 6U, 4);
    little_endian(header_, 32, 6, 2); // Block alignment
    little_endian(header_, 34, 24, 2);
    tag(header_, 36, "data");
    little_endian(header_, 40, bytes, 4);
}

std::span<const std::byte> Encoder::header() const noexcept {
    if (error_ != Error::none) return {};
    return header_;
}

bool Encoder::complete() const noexcept {
    return error_ == Error::none && written_ == total_;
}

EncodeResult Encoder::append(std::span<const float> interleaved,
                             std::span<std::byte> destination) noexcept {
    if (error_ != Error::none) return {error_, 0};
    if (interleaved.size() % 2 != 0) return {Error::incomplete_frame, 0};
    const auto frames = interleaved.size() / 2;
    if (frames > total_ - written_) return {Error::too_many_frames, 0};
    if (frames > std::numeric_limits<std::size_t>::max() / frame_size ||
        destination.size() / frame_size < frames)
        return {Error::buffer_too_small, 0};
    for (float sample : interleaved)
        if (!std::isfinite(sample)) return {Error::nonfinite_sample, 0};

    for (std::size_t i = 0; i < interleaved.size(); ++i) {
        const auto sample = static_cast<std::uint32_t>(quantise(interleaved[i]));
        little_endian(destination, i * 3, sample, 3);
    }
    written_ += frames;
    return {Error::none, frames * frame_size};
}

} // namespace jubelle::wav_pcm
