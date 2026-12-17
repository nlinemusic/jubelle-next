// jubelle_model: key signatures (SPEC-001 section 5.12): the key in force
// on a staff at a position (the global key map with local key changes,
// R-109, R-110) and the derived written key of a transposing instrument
// (R-111). T-M01-06e.
//
// The stored objects (global and local key changes, key signature values)
// are listed in jubelle/model/organisation.h (key_data.h). Cancellation
// naturals and written keys are derived, never stored (SPEC-001-R-187),
// except the written-key overrides.
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/score.h"

#include <cstdint>
#include <optional>

namespace jubelle::model {

// The position of an interval on the line of fifths: the number of perfect
// fifths (up, negative = down) that spell the same pitch class, e.g. +2 for
// a major second up, -2 for a major second down, -3 for a major sixth down.
// For s diatonic steps and c semitones it is 7c - 12s. model.E-PRECONDITION
// for an interval with a fractional semitone count (a microtonal
// transposition has no position on the line of fifths); model.E-OVERFLOW if
// not representable.
[[nodiscard]] core::Result<std::int64_t> interval_fifths(const SpelledInterval& interval) noexcept;

// How a written key is spelled (SPEC-001-R-111, the layout's policy).
// - fewer_accidentals (the default): the spelling with fewer accidentals
//   (never more than 7); at a tie (6 sharps or 6 flats), flats for B-flat
//   and E-flat instruments (a transposition of -2 or -3 fifths, e.g.
//   trumpet, clarinet, tenor and alto saxophone), else sharps.
// - as_transposed: the concert key moved by the transposition, unchanged
//   (may exceed 7 accidentals).
// [confirm] SPEC-001-R-111 (Q-14): the tie rule for instruments other than
// B-flat and E-flat ones is not stated; sharps are used. Layouts (section
// 5.13) are a later task's, so the policy is a parameter here.
enum class EnharmonicPolicy : std::uint8_t { fewer_accidentals, as_transposed };

// The written key of a concert key for an instrument with this
// transposition (concert = written + transposition, SPEC-001-R-015):
// - a standard key moves by -interval_fifths(transposition) and is then
//   spelled by the policy; its mode is kept;
// - a custom key's accidentals are transposed letter by letter (each
//   accidental's letter moves down by the interval's steps and its
//   alteration keeps the pitch class), and the octaves for display are
//   kept [confirm];
// - an open key stays open.
// Errors as interval_fifths; model.E-PRECONDITION if a custom accidental
// would need more than three sharps or flats.
[[nodiscard]] core::Result<KeySignature> written_key(const KeySignature& concert,
                                                     const SpelledInterval& transposition,
                                                     EnharmonicPolicy policy) noexcept;

// The key in force (concert pitch) on a staff at a position (SPEC-001-R-109,
// R-110): the latest global key change at or before the position, unless a
// local key change of the staff's timeline is in force: the latest local
// change at or before the position that is later than the latest global
// change, or (when it does not yield to global changes) later than any
// earlier local change. Ordering is by (flow time, grace slot), and at one
// instant the local change wins over the global one [confirm].
struct KeyInForce {
    KeySignature key;     // the open key when nothing is in force
    Id source;            // the global or local key change, or none
    bool local = false;   // source is a local key change
    friend bool operator==(const KeyInForce&, const KeyInForce&) = default;
};
// model.E-PRECONDITION if the flow or staff does not exist or the position
// is not in the flow.
[[nodiscard]] core::Result<KeyInForce> key_at(const Score& score, Id flow, Id staff,
                                              const Anchor& at) noexcept;

// The written key shown on a staff at a position (SPEC-001-R-111): the
// written-key override stored at the key change in force for the staff's
// instrument, if any; else the concert key in force made written by the
// instrument's transposition and the policy. An instrument with the "no key
// signature" policy (SPEC-001-R-015) shows the open key [confirm]. Errors as
// key_at and written_key.
[[nodiscard]] core::Result<KeySignature> written_key_at(const Score& score, Id flow, Id staff,
                                                        const Anchor& at,
                                                        EnharmonicPolicy policy) noexcept;

} // namespace jubelle::model
