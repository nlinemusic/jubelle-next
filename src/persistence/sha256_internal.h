// Internal incremental FIPS 180-4 SHA-256 for native content digests.
#pragma once

#include "jubelle/persistence/native_manifest.h"

namespace jubelle::persistence::detail {

class Sha256State {
public:
    void update(std::span<const std::byte> bytes) noexcept;
    Sha256 finish() noexcept; // consumes the state; call once

private:
    void compress(std::span<const std::byte, 64> block) noexcept;
    std::array<std::uint32_t, 8> words_{
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
    std::array<std::byte, 64> tail_{};
    std::size_t used_ = 0;
    std::uint64_t length_ = 0;
};

} // namespace jubelle::persistence::detail
