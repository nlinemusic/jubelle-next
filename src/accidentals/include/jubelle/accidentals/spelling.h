// Jubelle Next proprietary, headless pitch spelling (SPEC-040).
#pragma once
#include "jubelle/model/keys.h"
#include <optional>
#include <span>
#include <vector>

namespace jubelle::accidentals {
using model::Id;
using model::KeySignature;
using model::Letter;
using model::SpelledPitch;
using model::SpelledInterval;
using core::Rational;

struct Slot {
    Letter letter=Letter::C;
    std::int32_t octave=4;
    friend auto operator<=>(const Slot&,const Slot&)=default;
};
Slot slot_of(SpelledPitch pitch);
// Integer part for a microtonal pitch (R-72).
int fifths_position(SpelledPitch pitch) noexcept;
std::optional<SpelledPitch> pitch_at_fifths(int position,std::int64_t semitone);
Rational key_alteration(const KeySignature&,Slot);
bool unusual_spelling(SpelledPitch,const KeySignature&);

struct WrittenKey {
    KeySignature key; // actual spelled key domain; not suppressed
    SpelledInterval transposition; // concert = written + interval
    int shift_fifths{}; // t
    int adjustment{}; // d
    bool suppress_signature{};
    KeySignature printed_key() const;
};
std::optional<WrittenKey> written_key(const KeySignature&,SpelledInterval,
    const std::optional<KeySignature>& override_key={},bool suppress_signature=false);

// written tie spelling, if present, is the first note's spelling before the
// local octave-line shift; its octave is inferred from the target semitone.
std::optional<SpelledPitch> written_pitch(SpelledPitch concert,const WrittenKey&,
    std::optional<SpelledPitch> override_pitch={},std::optional<SpelledPitch> tie_first={},
    bool simplify_open=true,std::int32_t display_octave_shift=0);
std::optional<SpelledPitch> concert_display_pitch(SpelledPitch,SpelledInterval,
    bool keep_octave,std::int32_t display_octave_shift=0);
struct EnteredPitch {
    SpelledPitch concert;
    std::optional<SpelledPitch> written_override;
};
std::optional<EnteredPitch> concert_from_written(SpelledPitch written,const WrittenKey&,
    bool simplify_open=true);

enum class SpellMode { step_time, batch };
struct UnspelledNote {
    Id id;
    std::int64_t midi{}; // integer 12-tone pitch in caller-selected domain
    std::int64_t voice=1;
    Rational end_beat; // absolute meter-group beat coordinate, >= onset
};
struct SpellOnset {
    Rational beat;
    KeySignature key;
    std::vector<UnspelledNote> notes;
};
struct Spelling {
    Id id;
    SpelledPitch pitch;
    bool unusual{};
    friend bool operator==(const Spelling&,const Spelling&)=default;
};
// Onsets strictly increasing in supplied exact beat coordinate; all notes at
// a shared onset, all voices, belong to the same SpellOnset. A zero-duration
// input is accepted. Output follows onset and canonical voice/pitch/ID order.
std::optional<std::vector<Spelling>> spell(std::span<const SpellOnset>,SpellMode);
} // namespace jubelle::accidentals
