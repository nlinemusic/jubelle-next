// Independent test support, not part of the audio engine.
// SPEC-070-R-62 (minimal PCM RIFF/WAVE); T-20.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

namespace jubelle::testing::wav {
using Bytes = std::span<const std::uint8_t>;

inline bool tag(Bytes bytes, std::size_t at, std::string_view expected) {
    if (at > bytes.size() || bytes.size() - at < expected.size()) return false;
    for (std::size_t i = 0; i < expected.size(); ++i)
        if (bytes[at + i] != static_cast<std::uint8_t>(expected[i])) return false;
    return true;
}

// Internal helpers; caller has checked the extent.
inline std::uint32_t le(Bytes bytes, std::size_t at, unsigned width) {
    std::uint32_t result = 0;
    for (unsigned i = 0; i < width; ++i)
        result |= static_cast<std::uint32_t>(bytes[at + i]) << (8U * i);
    return result;
}

struct View {
    std::uint32_t rate{};
    Bytes pcm;
    std::size_t additional_chunks{};
    std::size_t frames() const { return pcm.size() / 6; }

    std::optional<std::int32_t> sample(std::size_t frame, unsigned channel) const {
        if (frame >= frames() || channel >= 2) return std::nullopt;
        const auto raw = le(pcm, frame * 6 + channel * 3, 3);
        return raw >= 0x800000U ? static_cast<std::int32_t>(raw) - 16777216
                                : static_cast<std::int32_t>(raw);
    }
};

// Borrowed view; input must outlive the result. Accept bounded ancillary
// chunks so tests may separately assert that none were emitted. The minimal
// first-sound format is PCM (format tag 1), with exactly one fmt and data.
inline std::optional<View> inspect(Bytes bytes) {
    if (bytes.size() < 12 || bytes.size() > std::numeric_limits<std::uint32_t>::max() ||
        !tag(bytes, 0, "RIFF") || !tag(bytes, 8, "WAVE") ||
        le(bytes, 4, 4) != bytes.size() - 8) return std::nullopt;

    View view;
    bool format = false;
    bool data = false;
    std::size_t at = 12;
    while (at < bytes.size()) {
        if (bytes.size() - at < 8) return std::nullopt;
        const auto size = le(bytes, at + 4, 4);
        const auto start = at + 8;
        if (size > bytes.size() - start) return std::nullopt;
        const auto chunk = bytes.subspan(start, size);
        if (tag(bytes, at, "fmt ")) {
            if (format || data || size != 16 || le(chunk, 0, 2) != 1 ||
                le(chunk, 2, 2) != 2 || le(chunk, 12, 2) != 6 ||
                le(chunk, 14, 2) != 24) return std::nullopt;
            view.rate = le(chunk, 4, 4);
            if ((view.rate != 44100 && view.rate != 48000 && view.rate != 96000) ||
                le(chunk, 8, 4) != view.rate * 6U) return std::nullopt;
            format = true;
        } else if (tag(bytes, at, "data")) {
            if (!format || data || size % 6 != 0) return std::nullopt;
            data = true;
            view.pcm = chunk;
        } else {
            ++view.additional_chunks;
        }
        at = start + size;
        if ((size & 1U) != 0) {
            if (at == bytes.size() || bytes[at] != 0) return std::nullopt;
            ++at;
        }
    }
    if (!format || !data) return std::nullopt;
    return view;
}

// Independent mathematical expected output for finite samples. Saturate
// before the multiplication to avoid overflowing even with very large values.
inline std::optional<std::int32_t> pcm24(double input) {
    if (!std::isfinite(input)) return std::nullopt;
    if (input <= -1.0) return -8388608;
    if (input >= 1.0) return 8388607;
    const double scaled = input * 8388608.0;
    const auto floor = static_cast<std::int32_t>(std::floor(scaled));
    const double fraction = scaled - static_cast<double>(floor);
    const auto rounded = floor + ((fraction > 0.5 || (fraction == 0.5 && floor % 2 != 0)) ? 1 : 0);
    return rounded > 8388607 ? 8388607 : rounded;
}

// Minimal 44-byte header; no allocation. The provisional bound assumes
// "4 GB" means the classic RIFF 32-bit file-size boundary, not decimal GB.
inline bool fits_minimal(std::uint64_t frames) {
    return frames <= (std::uint64_t{0xffffffff} - 44U) / 6U;
}
} // namespace jubelle::testing::wav
