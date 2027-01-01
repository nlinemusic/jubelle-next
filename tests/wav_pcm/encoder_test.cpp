#include "jubelle/wav_pcm/encoder.h"
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cfenv>
#include <limits>
#include <vector>

using namespace jubelle::wav_pcm;

namespace {
using Octets = std::vector<unsigned>;
Octets octets(std::span<const std::byte> bytes) {
    Octets values;
    for (const auto byte : bytes) values.push_back(std::to_integer<unsigned>(byte));
    return values;
}

struct RoundingMode {
    const int original = std::fegetround();
    ~RoundingMode() { if (original != -1) (void)std::fesetround(original); }
};

constexpr float lsb = 1.0F / 8388608.0F;
} // namespace

TEST_CASE("SPEC-070-R-62 minimal PCM24 header has exactly the specified fields", "[wav-pcm]") {
    const Encoder three(3);
    REQUIRE(three.status() == Error::none);
    const Octets expected{
        'R','I','F','F',54,0,0,0,'W','A','V','E',
        'f','m','t',' ',16,0,0,0,1,0,2,0,
        0x80,0xbb,0,0,0,0x65,0x04,0,6,0,24,0,
        'd','a','t','a',18,0,0,0
    };
    CHECK(octets(three.header()) == expected);
    CHECK_FALSE(three.complete());
    const Encoder empty(0);
    REQUIRE(empty.status() == Error::none);
    CHECK(empty.complete());
    CHECK(empty.header()[4] == std::byte{36});
    CHECK(empty.header()[40] == std::byte{0});
    const Encoder one(1, 44100);
    const Octets rate44{0x44,0xac,0,0,0x98,0x09,0x04,0};
    CHECK(octets(one.header().subspan(24,8)) == rate44);
    CHECK(one.header()[4] == std::byte{42});
    CHECK(one.header()[40] == std::byte{6});
    const Encoder rate96(1, 96000);
    const Octets rate96bytes{0,0x77,1,0,0,0xca,8,0};
    CHECK(octets(rate96.header().subspan(24,8)) == rate96bytes);
}

TEST_CASE("SPEC-070-R-62 signed stereo data is rounded to nearest even and saturated", "[wav-pcm]") {
    const std::array<float, 20> samples{
        0.0F,-0.0F, 1.0F,-1.0F, lsb,-lsb,
        0.5F*lsb,-0.5F*lsb, 1.5F*lsb,-1.5F*lsb,
        2.5F*lsb,-2.5F*lsb, 3.5F*lsb,-3.5F*lsb,
        2.0F,-2.0F, 1.0F-0.5F*lsb,-1.0F+0.5F*lsb,
        0.51F*lsb,-0.49F*lsb
    };
    const Octets expected{
        0,0,0,0,0,0,
        0xff,0xff,0x7f,0,0,0x80,
        1,0,0,0xff,0xff,0xff,
        0,0,0,0,0,0,
        2,0,0,0xfe,0xff,0xff,
        2,0,0,0xfe,0xff,0xff,
        4,0,0,0xfc,0xff,0xff,
        0xff,0xff,0x7f,0,0,0x80,
        0xff,0xff,0x7f,0,0,0x80,
        1,0,0,0,0,0
    };
    RoundingMode restore;
    for (auto mode : {FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO}) {
        REQUIRE(std::fesetround(mode) == 0);
        Encoder encoder(samples.size()/2);
        std::array<std::byte,60> bytes{};
        const auto result = encoder.append(samples, bytes);
        REQUIRE(result);
        CHECK(result.bytes_written == bytes.size());
        CHECK(octets(bytes) == expected);
        CHECK(encoder.complete());
    }
}

TEST_CASE("SPEC-070-R-62 chunk sizes and boundaries cannot change the bytes", "[wav-pcm]") {
    // Independent integer sample values yield exact representable float inputs.
    constexpr std::size_t frames = 4097;
    std::vector<float> samples;
    samples.reserve(frames * 2);
    Octets expected;
    for (std::size_t i = 0; i < frames * 2; ++i) {
        const auto value = static_cast<std::int32_t>((i * 131123U) % 16777216U) - 8388608;
        samples.push_back(static_cast<float>(value) * lsb);
        const auto word = static_cast<std::uint32_t>(value);
        expected.push_back(word & 255U);
        expected.push_back((word >> 8U) & 255U);
        expected.push_back((word >> 16U) & 255U);
    }
    for (const std::size_t chunk_size : {1U,63U,64U,65U,256U,1024U,4097U}) {
        Encoder encoder(frames);
        std::vector<std::byte> buffer(chunk_size * frame_size + 1, std::byte{0x5a});
        Octets combined;
        for (std::size_t at = 0; at < frames;) {
            const auto n = std::min(chunk_size, frames - at);
            const auto result = encoder.append(std::span(samples).subspan(at * 2,n * 2), buffer);
            REQUIRE(result);
            REQUIRE(result.bytes_written == n * frame_size);
            CHECK(buffer[n * frame_size] == std::byte{0x5a});
            const auto out = octets(std::span(buffer).first(result.bytes_written));
            combined.insert(combined.end(),out.begin(),out.end());
            at += n;
            CHECK(encoder.frames_written() == at);
            std::fill(buffer.begin(),buffer.end(),std::byte{0x5a});
        }
        CHECK(encoder.complete());
        CHECK(combined == expected);
    }
}

TEST_CASE("SPEC-070-R-62 RIFF limit and rejected chunks never mutate output or count", "[wav-pcm]") {
    Encoder limit(715827875);
    REQUIRE(limit.status() == Error::none);
    CHECK(octets(limit.header().subspan(4,4)) == Octets{0xf6,0xff,0xff,0xff});
    CHECK(octets(limit.header().subspan(40,4)) == Octets{0xd2,0xff,0xff,0xff});
    const Encoder oversized(715827876);
    CHECK(oversized.status() == Error::file_too_large);
    CHECK(oversized.header().empty());
    CHECK_FALSE(oversized.complete());
    CHECK(Encoder(std::numeric_limits<std::uint64_t>::max()).status() == Error::file_too_large);
    for (auto rate : {0U,8000U,32000U,47999U,48001U,192000U})
        CHECK(Encoder(1, rate).status() == Error::invalid_rate);

    Encoder writer(2);
    const std::array<float,2> good{0.0F,1.0F};
    const std::array<float,3> odd{0.0F,0.0F,0.0F};
    const std::array<float,6> too_many{};
    const std::array<float,4> bad{0.0F,1.0F,std::numeric_limits<float>::infinity(),0.0F};
    const std::array<float,2> nan{0.0F,std::numeric_limits<float>::quiet_NaN()};
    std::array<std::byte,12> out;
    out.fill(std::byte{0x5a});
    const auto unchanged = out;
    CHECK(writer.append(odd,out).error == Error::incomplete_frame);
    CHECK(writer.append(too_many,out).error == Error::too_many_frames);
    CHECK(writer.append(good,std::span(out).first(5)).error == Error::buffer_too_small);
    CHECK(writer.append(bad,out).error == Error::nonfinite_sample);
    CHECK(writer.append(nan,out).error == Error::nonfinite_sample);
    CHECK(out == unchanged);
    CHECK(writer.frames_written() == 0);
    REQUIRE(writer.append(good,out));
    CHECK_FALSE(writer.complete());
    REQUIRE(writer.append(good,out));
    CHECK(writer.complete());
    const auto finished = out;
    CHECK(writer.append(good,out).error == Error::too_many_frames);
    CHECK(out == finished);
    CHECK(writer.frames_written() == 2);
    CHECK(writer.append({},out));
    Encoder invalid(1,0);
    CHECK(invalid.append(good,out).error == Error::invalid_rate);
    CHECK(out == finished);
}
