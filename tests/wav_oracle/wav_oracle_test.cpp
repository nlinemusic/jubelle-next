#include "wav_oracle.h"

#include <catch2/catch_test_macros.hpp>
#include <array>
#include <vector>

using namespace jubelle::testing::wav;
namespace {
using Buffer = std::vector<std::uint8_t>;

// Literal byte layout, not an audio writer. Three hand-derived stereo frames:
// silence; positive and negative full scale; +1 and -1 integer LSB.
const Buffer fixture{
    'R','I','F','F', 54,0,0,0, 'W','A','V','E',
    'f','m','t',' ', 16,0,0,0, 1,0,2,0,
    0x80,0xbb,0,0, 0x00,0x65,0x04,0,
    6,0,24,0, 'd','a','t','a', 18,0,0,0,
    0,0,0,0,0,0, 0xff,0xff,0x7f,0,0,0x80, 1,0,0,0xff,0xff,0xff
};
void set_le(Buffer& b, std::size_t at, std::uint32_t value, unsigned width) {
    for (unsigned i = 0; i < width; ++i)
        b.at(at + i) = static_cast<std::uint8_t>((value >> (i * 8U)) & 0xffU);
}
} // namespace

TEST_CASE("SPEC-070-R-62 independent WAV header and signed PCM24 frame oracle", "[wav-oracle]") {
    for (const auto rate : {44100U, 48000U, 96000U}) {
        auto bytes = fixture;
        set_le(bytes, 24, rate, 4);
        set_le(bytes, 28, rate * 6, 4);
        const auto parsed = inspect(bytes);
        REQUIRE(parsed);
        CHECK(parsed->rate == rate);
        CHECK(parsed->additional_chunks == 0);
        CHECK(parsed->frames() == 3);
        CHECK(parsed->sample(0, 0) == 0);
        CHECK(parsed->sample(0, 1) == 0);
        CHECK(parsed->sample(1, 0) == 8388607);
        CHECK(parsed->sample(1, 1) == -8388608);
        CHECK(parsed->sample(2, 0) == 1);
        CHECK(parsed->sample(2, 1) == -1);
        CHECK_FALSE(parsed->sample(3, 0));
        CHECK_FALSE(parsed->sample(0, 2));
        CHECK_FALSE(parsed->sample(std::numeric_limits<std::size_t>::max(), 0));
    }
    for (const unsigned frames : {0U, 1U}) {
        auto bytes = fixture;
        bytes.resize(44 + 6 * frames);
        set_le(bytes, 4, static_cast<std::uint32_t>(bytes.size() - 8), 4);
        set_le(bytes, 40, 6 * frames, 4);
        const auto parsed = inspect(bytes);
        REQUIRE(parsed);
        CHECK(parsed->frames() == frames);
    }
}

TEST_CASE("SPEC-070-R-62 independent reader rejects inconsistent and truncated headers", "[wav-oracle]") {
    for (std::size_t n = 0; n < fixture.size(); ++n) {
        CAPTURE(n);
        CHECK_FALSE(inspect(std::span(fixture).first(n)));
    }
    for (auto at : {0U, 4U, 8U, 12U, 16U, 20U, 22U, 24U, 28U, 32U, 34U, 36U, 40U}) {
        auto bytes = fixture;
        bytes[at] ^= 0x40;
        CAPTURE(at);
        CHECK_FALSE(inspect(bytes));
    }
    auto huge = fixture;
    set_le(huge, 40, 0xffffffffU, 4);
    CHECK_FALSE(inspect(huge));
    auto metadata = fixture;
    const Buffer unknown{'J','U','N','K', 1,0,0,0, 0x5a,0};
    metadata.insert(metadata.begin() + 36, unknown.begin(), unknown.end());
    set_le(metadata, 4, static_cast<std::uint32_t>(metadata.size() - 8), 4);
    const auto read = inspect(metadata);
    REQUIRE(read);
    CHECK(read->additional_chunks == 1);
    CHECK(read->frames() == 3);
    metadata[45] = 1;
    CHECK_FALSE(inspect(metadata)); // nonzero pad
    auto duplicated = fixture;
    duplicated.insert(duplicated.end(), fixture.begin() + 36, fixture.end());
    set_le(duplicated, 4, static_cast<std::uint32_t>(duplicated.size() - 8), 4);
    CHECK_FALSE(inspect(duplicated));
    auto partial_frame = fixture;
    partial_frame.resize(61);
    set_le(partial_frame, 4, 53, 4);
    set_le(partial_frame, 40, 17, 4);
    CHECK_FALSE(inspect(partial_frame));
}

TEST_CASE("SPEC-070-R-62 quantization ties-to-even and RIFF limit oracle", "[wav-oracle]") {
    constexpr double lsb = 1.0 / 8388608.0;
    const std::array samples{0.0, 1.0, -1.0, 2.0, -2.0,
        0.5*lsb, 1.5*lsb, 2.5*lsb, 3.5*lsb,
        -0.5*lsb, -1.5*lsb, -2.5*lsb, -3.5*lsb,
        0.49*lsb, 0.51*lsb, -0.49*lsb, -0.51*lsb,
        1.0 - 0.5*lsb, -1.0 + 0.5*lsb};
    const std::array expected{0,8388607,-8388608,8388607,-8388608,
        0,2,2,4,0,-2,-2,-4,0,1,0,-1,8388607,-8388608};
    for (std::size_t i = 0; i < samples.size(); ++i) {
        CAPTURE(i);
        CHECK(pcm24(samples[i]) == expected[i]);
    }
    CHECK_FALSE(pcm24(std::numeric_limits<double>::infinity()));
    CHECK_FALSE(pcm24(std::numeric_limits<double>::quiet_NaN()));
    CHECK(fits_minimal(0));
    CHECK(fits_minimal(1));
    CHECK(fits_minimal(715827875));
    CHECK_FALSE(fits_minimal(715827876));
    CHECK_FALSE(fits_minimal(std::numeric_limits<std::uint64_t>::max()));
}
