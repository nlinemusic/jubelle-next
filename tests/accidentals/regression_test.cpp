// Independently derived synthetic regression cases, ENV-I; SPEC-040.
#include "jubelle/accidentals/accidentals.h"
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <array>
#include <limits>

namespace {
using namespace jubelle;
using namespace jubelle::accidentals;

SpelledPitch pitch(Letter letter, int alter, int octave = 4) {
    auto result = SpelledPitch::make(letter, Rational::integer(alter), octave);
    REQUIRE(result);
    return *result;
}
Rational fraction(int n, int d) {
    auto result = Rational::make(n, d);
    REQUIRE(result);
    return *result;
}
KeySignature key(int fifths) {
    KeySignature k;
    k.fifths = fifths;
    return k;
}
StaffBar bar(unsigned index, int fifths = 0) {
    StaffBar result;
    result.staff = Id::from_value(1);
    result.instrument = Id::from_value(2);
    result.bar = Id::from_value(index + 100);
    result.initial_key = key(fifths);
    return result;
}
NoteInput note(unsigned id, SpelledPitch p, int beat, int voice = 1) {
    NoteInput result;
    result.note = Id::from_value(id);
    result.event = Id::from_value(id + 1000);
    result.displayed = result.concert = p;
    result.instant = {fraction(beat, 4), 0};
    result.beat = Rational::integer(beat);
    result.voice = voice;
    return result;
}
StaffResult read(const StaffBar& b) {
    auto result = resolve_bar(std::span(&b, 1));
    REQUIRE(result);
    REQUIRE(result->size() == 1);
    return result->front();
}
const ResolvedNote& find(const StaffResult& r, unsigned id) {
    auto it = std::find_if(r.notes.begin(), r.notes.end(), [&](const auto& n) {
        return n.note == Id::from_value(id);
    });
    REQUIRE(it != r.notes.end());
    return *it;
}
}

TEST_CASE("SPEC-040-R-81 simultaneous octave conflict survives into courtesy context") {
    // G major; F#4 is ordinary, but F#5 and F natural 5 sound together.
    // The letter record must be conflicted even if the canonical first note
    // and another octave's first note happen to have identical alterations.
    auto first = bar(1, 1);
    first.settings = Settings::preset(Preset::thorough);
    first.notes = {note(1, pitch(Letter::F, 1), 0, 1),
                   note(2, pitch(Letter::F, 1, 5), 0, 1),
                   note(3, pitch(Letter::F, 0, 5), 0, 2)};
    const auto original = read(first);
    CHECK(find(original, 2).required);
    CHECK(find(original, 3).required);
    REQUIRE(original.exit.letters.contains(Letter::F));
    CHECK(original.exit.letters.at(Letter::F).record.value.conflicted);
    auto next = bar(2, 1);
    next.settings = first.settings;
    next.entry = original.exit;
    next.notes = {note(4, pitch(Letter::F, 1, 6), 0)};
    CHECK(find(read(next), 4).reason == Reason::other_octaves);
    std::reverse(first.notes.begin(), first.notes.end());
    CHECK(read(first) == original);
}

TEST_CASE("SPEC-040-R-30 extreme octave adjustment is range checked") {
    const auto octave_down = SpelledInterval::make(-7, Rational::integer(-12));
    const auto octave_up = SpelledInterval::make(7, Rational::integer(12));
    // A cancellation in wide arithmetic is legitimate, even when the
    // intermediate octave adjustment would exceed int32_t.
    const auto min = std::numeric_limits<std::int32_t>::min();
    const auto max = std::numeric_limits<std::int32_t>::max();
    auto low = concert_display_pitch(pitch(Letter::C, 0, min), octave_down, true, max);
    REQUIRE(low);
    CHECK(*low == pitch(Letter::C, 0, 0));
    auto high = concert_display_pitch(pitch(Letter::C, 0, max), octave_up, true, min);
    REQUIRE(high);
    CHECK(*high == pitch(Letter::C, 0, -2));
    CHECK_FALSE(concert_display_pitch(pitch(Letter::C, 0, 4), octave_down, true, max));
}

TEST_CASE("SPEC-040-R-31 R-32 R-40 R-44 R-51 transposed voice and key-change matrix") {
    // Concert C major to G major mid-bar.  C#/C/C# across voices, then
    // concert F-sharp in G major needs no sign; F-natural explicitly does.
    // Written pitches determined by ordinary interval arithmetic. No engine
    // output captured as an expectation.
    struct InstrumentCase {
        int steps, semitones, c_signature, g_signature;
        Letter c_letter, f_letter;
        int octave, c_alt, f_alt;
    };
    const std::array<InstrumentCase, 4> cases{{
        {-1, -2, 2, 3, Letter::D, Letter::G, 4, 0, 0}, // Bb trumpet
        {-5, -9, 3, 4, Letter::A, Letter::D, 4, 0, 0}, // Eb alto, D5 for F4
        {-12, -21, 3, 4, Letter::A, Letter::D, 5, 0, 0}, // Eb bari
        {-4, -7, 1, 2, Letter::G, Letter::C, 4, 0, 0} // F horn
    }};
    for (const auto& c : cases) {
        const auto interval = SpelledInterval::make(c.steps, Rational::integer(c.semitones));
        auto c_domain = written_key(key(0), interval);
        auto g_domain = written_key(key(1), interval);
        REQUIRE(c_domain);
        REQUIRE(g_domain);
        CHECK(c_domain->key.fifths == c.c_signature);
        CHECK(g_domain->key.fifths == c.g_signature);
        const auto c_sharp = pitch(Letter::C, 1);
        const auto c_natural = pitch(Letter::C, 0);
        const auto f_sharp = pitch(Letter::F, 1);
        const auto f_natural = pitch(Letter::F, 0);
        const int f_octave = c.octave + (c.c_letter == Letter::A || c.c_letter == Letter::G ? 1 : 0);
        CHECK(written_pitch(c_sharp, *c_domain) == pitch(c.c_letter, c.c_alt + 1, c.octave));
        CHECK(written_pitch(c_natural, *c_domain) == pitch(c.c_letter, c.c_alt, c.octave));
        CHECK(written_pitch(f_sharp, *g_domain) == pitch(c.f_letter, c.f_alt + 1, f_octave));
        CHECK(written_pitch(f_natural, *g_domain) == pitch(c.f_letter, c.f_alt, f_octave));
        auto b = bar(1, c.c_signature);
        b.changes = {{{fraction(1, 2), 0}, ChangeKind::key, key(c.g_signature), true}};
        b.notes = {note(1, pitch(c.c_letter, 1, c.octave), 0, 1),
                   note(2, pitch(c.c_letter, 1, c.octave), 0, 2),
                   note(3, pitch(c.c_letter, 0, c.octave), 1, 3),
                   note(4, pitch(c.f_letter, 1, f_octave), 2, 2),
                   note(5, pitch(c.f_letter, 0, f_octave), 3, 1)};
        auto resolved = read(b);
        CHECK(find(resolved, 1).required);
        CHECK_FALSE(find(resolved, 2).shown);
        CHECK(find(resolved, 3).required);
        CHECK_FALSE(find(resolved, 4).shown);
        CHECK(find(resolved, 5).required);
        b.settings = Settings::preset(Preset::standard);
        auto second = bar(2, c.g_signature);
        second.settings = b.settings;
        second.entry = read(b).exit;
        second.notes = {note(6, pitch(c.f_letter, 1, f_octave), 0)};
        CHECK(find(read(second), 6).reason == Reason::next_bars);
        second.settings.enabled = false;
        CHECK_FALSE(find(read(second), 6).shown);
    }
}

TEST_CASE("SPEC-040-R-40 R-42 R-50 R-53 R-54 R-81 tied voice and courtesy horizon") {
    // F sharp tied from a C-major bar through a rest in another voice.
    // The sounding record, not the reader state, gets carried forward.
    CHECK_FALSE(Settings{}.enabled);
    for (int horizon = 1; horizon <= 4; ++horizon) {
        for (int rest_count = 0; rest_count <= 4; ++rest_count) {
            auto first = bar(1);
            first.settings = Settings::preset(Preset::standard);
            first.settings.next_bars = horizon;
            first.notes = {note(1, pitch(Letter::F, 1), 3, 2)};
            auto tied = bar(2);
            tied.settings = first.settings;
            tied.entry = read(first).exit;
            tied.notes = {note(2, pitch(Letter::F, 1), 0, 2)};
            tied.notes.front().tie_continuation = true;
            auto continuation = read(tied);
            CHECK_FALSE(find(continuation, 2).shown);
            CHECK(continuation.final_state.empty());
            REQUIRE(find(continuation, 2).tie_candidate);
            const auto& n = find(continuation, 2);
            CHECK(at_system_start(n, model::AccidentalDisplay::automatic, TieRestate::plain).glyph == "accidentalSharp");
            CHECK(at_system_start(n, model::AccidentalDisplay::automatic, TieRestate::parentheses).enclosure == Enclosure::parentheses);
            CHECK_FALSE(at_system_start(n, model::AccidentalDisplay::automatic, TieRestate::none).shown);
            auto context = continuation.exit;
            for (int r = 0; r < rest_count; ++r) {
                auto rest = bar(static_cast<unsigned>(3 + r));
                rest.settings = first.settings;
                rest.entry = context;
                context = read(rest).exit;
            }
            auto end = bar(static_cast<unsigned>(3 + rest_count));
            end.settings = first.settings;
            end.entry = context;
            end.notes = {note(3, pitch(Letter::F, 0), 0, 1), note(4, pitch(Letter::F, 0), 1, 3)};
            const auto result = read(end);
            CHECK(find(result, 3).shown == (rest_count < horizon));
            CHECK_FALSE(find(result, 3).required);
            CHECK_FALSE(find(result, 4).shown);
            end.settings.enabled = false;
            CHECK_FALSE(find(read(end), 3).shown);
        }
    }
}
