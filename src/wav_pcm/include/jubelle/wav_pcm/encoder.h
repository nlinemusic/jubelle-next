// SPEC-070-R-62: first-sound minimal stereo 24-bit PCM WAV.
// A bounded byte encoder, not a filesystem or rendering API.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace jubelle::wav_pcm {

inline constexpr std::size_t header_size = 44;
inline constexpr std::size_t frame_size = 6;
inline constexpr std::uint32_t default_rate = 48000;
// [confirm] "4 GB": use the classic RIFF total-file limit below 2^32.
inline constexpr std::uint64_t max_frames = (std::uint64_t{0xffffffff} - header_size) / frame_size;

enum class Error : std::uint8_t {
    none,
    invalid_rate,
    file_too_large,
    incomplete_frame,
    too_many_frames,
    buffer_too_small,
    nonfinite_sample
};

struct EncodeResult {
    Error error = Error::none;
    std::size_t bytes_written = 0;
    [[nodiscard]] explicit operator bool() const noexcept { return error == Error::none; }
};

// Caller supplies the final frame count, writes header() once, and appends
// bounded interleaved L,R chunks using a disjoint reusable output buffer.
// The filesystem owner must check complete() and all I/O results before
// publishing the staged file. Nothing here writes or opens a file.
class Encoder {
public:
    explicit Encoder(std::uint64_t frames, std::uint32_t rate = default_rate) noexcept;

    [[nodiscard]] Error status() const noexcept { return error_; }
    // Empty if construction failed; otherwise exactly 44 bytes.
    [[nodiscard]] std::span<const std::byte> header() const noexcept;
    [[nodiscard]] std::uint64_t frames_written() const noexcept { return written_; }
    [[nodiscard]] std::uint64_t frames_expected() const noexcept { return total_; }
    [[nodiscard]] bool complete() const noexcept;

    // No allocation, no state or output change on error. Extra output bytes
    // remain untouched. Input and destination storage must not overlap.
    // [confirm] nonfinite input is refused, not silently mapped to silence.
    [[nodiscard]] EncodeResult append(std::span<const float> interleaved,
                                      std::span<std::byte> destination) noexcept;

private:
    std::array<std::byte, header_size> header_{};
    std::uint64_t total_ = 0;
    std::uint64_t written_ = 0;
    Error error_ = Error::none;
};

} // namespace jubelle::wav_pcm
