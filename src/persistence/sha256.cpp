// Original implementation from NIST FIPS 180-4, sections 5.1.1, 5.2.1,
// 5.3.3, 4.1.2, 4.2.2 and 6.2; no third-party implementation code.
#include "sha256_internal.h"

#include <algorithm>
#include <bit>

namespace jubelle::persistence {
namespace {

constexpr std::array<std::uint32_t, 64> round_constants{
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u,
    0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
    0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u,
    0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u,
    0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
    0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu,
    0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au,
    0x5b9cca4fu, 0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
    0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};

} // namespace

void detail::Sha256State::compress(std::span<const std::byte, 64> block) noexcept {
    std::array<std::uint32_t, 64> schedule{};
    for (std::size_t i = 0; i < 16; ++i) {
        for (std::size_t j = 0; j < 4; ++j) {
            schedule[i] = (schedule[i] << 8) | std::to_integer<std::uint32_t>(block[i * 4 + j]);
        }
    }
    for (std::size_t i = 16; i < schedule.size(); ++i) {
        const auto x = schedule[i - 15];
        const auto y = schedule[i - 2];
        const auto s0 = std::rotr(x, 7) ^ std::rotr(x, 18) ^ (x >> 3);
        const auto s1 = std::rotr(y, 17) ^ std::rotr(y, 19) ^ (y >> 10);
        schedule[i] = schedule[i - 16] + s0 + schedule[i - 7] + s1;
    }

    auto [a, b, c, d, e, f, g, h] = words_;
    for (std::size_t i = 0; i < schedule.size(); ++i) {
        const auto s1 = std::rotr(e, 6) ^ std::rotr(e, 11) ^ std::rotr(e, 25);
        const auto choose = (e & f) ^ (~e & g);
        const auto t1 = h + s1 + choose + round_constants[i] + schedule[i];
        const auto s0 = std::rotr(a, 2) ^ std::rotr(a, 13) ^ std::rotr(a, 22);
        const auto majority = (a & b) ^ (a & c) ^ (b & c);
        const auto t2 = s0 + majority;
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    words_[0] += a;
    words_[1] += b;
    words_[2] += c;
    words_[3] += d;
    words_[4] += e;
    words_[5] += f;
    words_[6] += g;
    words_[7] += h;
}

void detail::Sha256State::update(std::span<const std::byte> bytes) noexcept {
    length_ += static_cast<std::uint64_t>(bytes.size());
    while (!bytes.empty()) {
        if (used_ == 0 && bytes.size() >= tail_.size()) {
            compress(bytes.first<64>());
            bytes = bytes.subspan(tail_.size());
        } else {
            const auto count = std::min(bytes.size(), tail_.size() - used_);
            std::copy_n(bytes.begin(), count, tail_.data() + used_);
            used_ += count;
            bytes = bytes.subspan(count);
            if (used_ == tail_.size()) {
                compress(tail_);
                used_ = 0;
            }
        }
    }
}

Sha256 detail::Sha256State::finish() noexcept {
    // Append a single one bit, pad with zero bits, then append the
    // original message length in bits as a 64-bit big-endian integer.
    tail_[used_++] = std::byte{0x80};
    if (used_ > 56) {
        std::fill(tail_.data() + used_, tail_.data() + tail_.size(), std::byte{0});
        compress(tail_);
        used_ = 0;
    }
    std::fill(tail_.data() + used_, tail_.data() + 56, std::byte{0});
    auto bit_length = length_ * 8;
    for (std::size_t i = 64; i > 56; --i) {
        tail_[i - 1] = static_cast<std::byte>(bit_length & 0xffu);
        bit_length >>= 8;
    }
    compress(tail_);

    Sha256 digest{};
    for (std::size_t i = 0; i < words_.size(); ++i) {
        for (std::size_t j = 0; j < 4; ++j) {
            digest[i * 4 + j] = static_cast<std::byte>((words_[i] >> ((3 - j) * 8)) & 0xffu);
        }
    }
    return digest;
}

Sha256 sha256(std::span<const std::byte> bytes) noexcept {
    detail::Sha256State state;
    state.update(bytes);
    return state.finish();
}

std::string sha256_hex(const Sha256& digest) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string hex;
    hex.reserve(digest.size() * 2);
    for (auto byte : digest) {
        auto n = std::to_integer<unsigned>(byte);
        hex.push_back(digits[n >> 4]);
        hex.push_back(digits[n & 0xfu]);
    }
    return hex;
}

} // namespace jubelle::persistence
