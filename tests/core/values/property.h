// Test support for the core value tests: a seeded pseudo-random generator
// and a small property-test runner that records seeds (SPEC-901-R-25, R-26).
//
// The generator is SplitMix64 (Steele, Lea and Flood 2014), the algorithm
// SPEC-002-R-121 names; it is written here from its published definition.
//
// Seeds: every run uses a master seed (default below, or the environment
// variable JUBELLE_PROPERTY_SEED, decimal or 0x-hexadecimal). Case i of a
// property uses the i-th output of SplitMix64(master seed XOR property salt)
// as its case seed. A failure reports the master seed and the failing case
// seed; setting JUBELLE_PROPERTY_CASE_SEED to that case seed replays exactly
// that one case.
#pragma once

#include <charconv>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>

namespace jubelle::test {

class SplitMix64 {
public:
    explicit SplitMix64(std::uint64_t seed) noexcept : state_(seed) {}

    std::uint64_t next() noexcept {
        std::uint64_t z = (state_ += 0x9E3779B97F4A7C15u);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9u;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBu;
        return z ^ (z >> 31);
    }

    // Uniform enough for tests in [0, bound), bound > 0 (modulo bias is
    // irrelevant here).
    std::uint64_t below(std::uint64_t bound) noexcept { return next() % bound; }

    // Uniform in [lo, hi], lo <= hi, both small enough not to overflow.
    std::int64_t between(std::int64_t lo, std::int64_t hi) noexcept {
        return lo + static_cast<std::int64_t>(below(static_cast<std::uint64_t>(hi - lo) + 1u));
    }

private:
    std::uint64_t state_;
};

inline constexpr std::uint64_t default_master_seed = 0x4A55424C45000001u;

inline bool parse_seed(const char* text, std::uint64_t& out) noexcept {
    if (text == nullptr || *text == '\0') {
        return false;
    }
    std::string_view s(text);
    int base = 10;
    if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s.remove_prefix(2);
        base = 16;
    }
    const auto r = std::from_chars(s.data(), s.data() + s.size(), out, base);
    return r.ec == std::errc{} && r.ptr == s.data() + s.size();
}

inline bool environment_seed(const char* name, std::uint64_t& seed) noexcept {
#ifdef _MSC_VER
    char* value = nullptr;
    const auto status = _dupenv_s(&value, nullptr, name);
    const bool valid = status == 0 && parse_seed(value, seed);
    std::free(value);
    return valid;
#else
    return parse_seed(std::getenv(name), seed);
#endif
}

inline std::uint64_t master_seed() noexcept {
    std::uint64_t seed = 0;
    // Test-only environment input; no product code reads it.
    return environment_seed("JUBELLE_PROPERTY_SEED", seed) ? seed : default_master_seed;
}

struct PropertyOutcome {
    std::uint64_t master_seed = 0;
    std::uint64_t cases_run = 0;
    std::uint64_t failures = 0;
    std::uint64_t first_failing_case_seed = 0;
    std::string first_failure;
    bool replay = false;

    // A readable report for the test log.
    std::string report() const {
        std::string s = "master seed " + std::to_string(master_seed) + ", cases run " +
                        std::to_string(cases_run) + ", failures " + std::to_string(failures);
        if (failures != 0) {
            s += "; first failure: case seed " + std::to_string(first_failing_case_seed) +
                 " (replay with JUBELLE_PROPERTY_CASE_SEED=" +
                 std::to_string(first_failing_case_seed) + "): " + first_failure;
        }
        return s;
    }
};

// Runs `cases` cases of a property. `check(rng, message)` returns true when the
// case holds; on failure it may describe the case in `message`.
template <class Check>
PropertyOutcome run_property(std::uint64_t salt, std::uint64_t cases, Check check) {
    PropertyOutcome out;
    out.master_seed = master_seed();
    std::uint64_t replay_seed = 0;
    out.replay = environment_seed("JUBELLE_PROPERTY_CASE_SEED", replay_seed);
    SplitMix64 seeder(out.master_seed ^ salt);
    const std::uint64_t total = out.replay ? 1 : cases;
    for (std::uint64_t i = 0; i < total; ++i) {
        const std::uint64_t case_seed = out.replay ? replay_seed : seeder.next();
        SplitMix64 rng(case_seed);
        std::string message;
        const bool ok = check(rng, message);
        ++out.cases_run;
        if (!ok) {
            if (out.failures == 0) {
                out.first_failing_case_seed = case_seed;
                out.first_failure = message;
            }
            ++out.failures;
        }
    }
    return out;
}

} // namespace jubelle::test
