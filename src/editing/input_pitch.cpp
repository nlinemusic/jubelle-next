// Note input: pitch helpers (SPEC-021-R-033, R-036, R-037, R-039, R-056),
// T-M02-03.
#include "jubelle/editing/note_input.h"

#include "jubelle/model/organisation.h"

namespace jubelle::editing::input {

using model::Letter;
using model::SpelledInterval;
using model::SpelledPitch;

namespace {

std::int64_t floor_div7(std::int64_t a) { return a >= 0 ? a / 7 : -((-a + 6) / 7); }
std::int64_t mod7(std::int64_t a) { return a - 7 * floor_div7(a); }

Rational R(std::int64_t n) { return Rational::from_integer(n).value(); }

// The natural (unaltered) semitone of a diatonic step from C0.
std::int64_t natural_semitone(std::int64_t step) {
    const std::int64_t oct = floor_div7(step);
    return 12 * (oct + 1) + model::letter_semitone(static_cast<Letter>(mod7(step)));
}

core::Result<SpelledPitch> at_step(std::int64_t step, Rational alteration) noexcept {
    return SpelledPitch::make(static_cast<Letter>(mod7(step)), alteration,
                              static_cast<std::int32_t>(floor_div7(step)));
}

} // namespace

Rational key_alteration(const model::KeySignature& key, Letter letter) {
    using model::KeyForm;
    if (key.form == KeyForm::open) return Rational();
    if (key.form == KeyForm::custom) {
        for (const auto& a : key.accidentals)
            if (a.letter == letter) return a.alteration;
        return Rational();
    }
    static constexpr Letter sharps[] = {Letter::F, Letter::C, Letter::G, Letter::D, Letter::A, Letter::E, Letter::B};
    static constexpr Letter flats[] = {Letter::B, Letter::E, Letter::A, Letter::D, Letter::G, Letter::C, Letter::F};
    std::int64_t count = 0;
    const std::int64_t f = key.fifths;
    const std::int64_t n = f >= 0 ? f : -f;
    for (std::int64_t j = 0; j < n && j < 21; ++j)
        if ((f >= 0 ? sharps : flats)[j % 7] == letter) ++count;
    return R(f >= 0 ? count : -count);
}

std::int32_t octave_for(Letter letter, const SpelledPitch& reference) {
    const std::int64_t r = reference.step();
    const std::int64_t d = mod7(static_cast<std::int64_t>(letter) - mod7(r));
    const std::int64_t s = d <= 3 ? r + d : r - (7 - d);
    return static_cast<std::int32_t>(floor_div7(s));
}

core::Result<SpelledPitch> chromatic_step(const SpelledPitch& pitch, int direction,
                                          const model::KeySignature& key) noexcept {
    auto semi = pitch.semitone();
    if (!semi) return core::fail(semi.error().code());
    auto target = semi->add(R(direction));
    if (!target) return core::fail(target.error().code());
    const std::int64_t step = pitch.step();
    auto needed = [&](std::int64_t st) { return target->subtract(R(natural_semitone(st))); };
    // (1) The diatonic letter of the key, if the result is diatonic.
    for (std::int64_t st : {step + direction, step}) {
        auto a = needed(st);
        if (!a) return core::fail(a.error().code());
        if (*a == key_alteration(key, static_cast<Letter>(mod7(st)))) return at_step(st, *a);
    }
    // (2) A sharp (up) or flat (down) of the same letter if the note had
    // none of the opposite kind; (3) else the natural of the current letter.
    // Either way: the same letter, moved by one semitone.
    auto same = needed(step);
    if (!same) return core::fail(same.error().code());
    const Rational one = R(1);
    const bool doubled = *same > one || *same < R(-1);
    if (!doubled) return at_step(step, *same);
    // A double accidental: the neighbouring letter instead.
    auto next = needed(step + direction);
    if (!next) return core::fail(next.error().code());
    return at_step(step + direction, *next);
}

std::optional<SpelledInterval> interval_of(std::int64_t number, const std::string& quality) {
    if (number < 1 || number > 64) return std::nullopt;
    const std::int64_t steps = number - 1;
    const std::int64_t simple = steps % 7, octaves = steps / 7;
    static constexpr std::int64_t base[] = {0, 2, 4, 5, 7, 9, 11};
    const bool perfect_class = simple == 0 || simple == 3 || simple == 4;
    std::int64_t semis = base[simple];
    if (quality == "perfect") {
        if (!perfect_class) return std::nullopt;
    } else if (quality == "major") {
        if (perfect_class) return std::nullopt;
    } else if (quality == "minor") {
        if (perfect_class) return std::nullopt;
        semis -= 1;
    } else if (quality == "augmented") {
        semis += 1;
    } else if (quality == "diminished") {
        semis -= perfect_class ? 1 : 2;
        if (steps == 0) return std::nullopt; // no diminished unison
    } else {
        return std::nullopt;
    }
    return SpelledInterval::make(steps, R(semis + 12 * octaves));
}

core::Result<SpelledPitch> spell_midi(std::int64_t note, const model::KeySignature& key) noexcept {
    if (note < 0 || note > 127) return core::fail(core::ErrorCode::model_precondition);
    // The key's major tonic: C moved by the signature's fifths.
    std::int64_t fifths = key.form == model::KeyForm::standard ? key.fifths : 0;
    if (fifths > 14 || fifths < -14) fifths = 0;
    SpelledPitch tonic; // C4
    const SpelledInterval fifth = SpelledInterval::make(fifths >= 0 ? 4 : -4, R(fifths >= 0 ? 7 : -7));
    for (std::int64_t i = 0; i < (fifths >= 0 ? fifths : -fifths); ++i) {
        auto t = model::transpose(tonic, fifth);
        if (!t) return t;
        tonic = *t;
        if (tonic.octave() > 5) tonic = SpelledPitch::make(tonic.letter(), tonic.alteration(), tonic.octave() - 1).value();
        if (tonic.octave() < 3) tonic = SpelledPitch::make(tonic.letter(), tonic.alteration(), tonic.octave() + 1).value();
    }
    auto ts = tonic.semitone();
    if (!ts) return core::fail(ts.error().code());
    const std::int64_t tonic_pc = ((ts->num() / ts->den()) % 12 + 12) % 12;
    const std::int64_t k = ((note - tonic_pc) % 12 + 12) % 12;
    static constexpr std::int64_t degree[] = {0, 0, 1, 2, 2, 3, 3, 4, 5, 5, 6, 6};
    auto spelled = model::transpose(tonic, SpelledInterval::make(degree[k], R(k)));
    if (!spelled) return spelled;
    const Rational alt = spelled->alteration();
    const std::int64_t natural = model::letter_semitone(spelled->letter());
    // note = 12 (octave + 1) + natural + alteration.
    const std::int64_t whole_alt = alt.num() / alt.den();
    const std::int64_t rest = note - natural - whole_alt;
    const std::int64_t octave = (rest >= 0 ? rest / 12 : -((-rest + 11) / 12)) - 1;
    auto out = SpelledPitch::make(spelled->letter(), alt, static_cast<std::int32_t>(octave));
    if (!out) return out;
    auto check = out->semitone();
    if (!check || *check != R(note)) return core::fail(core::ErrorCode::model_precondition);
    return out;
}

} // namespace jubelle::editing::input
