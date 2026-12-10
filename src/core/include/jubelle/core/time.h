// jubelle_core: musical time values: notated values and durations
// (SPEC-001 section 5.6.3) and positions (section 5.6.4).
//
// All durations are exact Rationals of a whole note (SPEC-001-R-001).
#pragma once

#include "jubelle/core/id.h"
#include "jubelle/core/rational.h"
#include "jubelle/core/result.h"

#include <compare>
#include <cstdint>
#include <span>

namespace jubelle::core {

// Base note values, longest first (SPEC-001-R-035).
enum class BaseValue : std::uint8_t {
    maxima,  // 8 whole notes
    longa,   // 4
    breve,   // 2
    whole,   // 1
    half,    // 1/2
    quarter, // 1/4
    eighth,  // 1/8
    n16th,
    n32nd,
    n64th,
    n128th,
    n256th,
    n512th,
    n1024th, // 1/1024
};

// A base value with 0 to 4 dots (SPEC-001-R-035).
class NotatedValue {
public:
    static constexpr int max_dots = 4;

    // A base value outside the enumeration, or dots outside 0..4, is
    // model.E-PRECONDITION.
    [[nodiscard]] static Result<NotatedValue> make(BaseValue base, int dots) noexcept;

    constexpr BaseValue base() const noexcept { return base_; }
    constexpr int dots() const noexcept { return dots_; }

    // The base value's duration (8 for the maxima down to 1/1024).
    Rational base_duration() const noexcept;
    // base x (2 - 2^-dots) (SPEC-001-R-035). Always representable.
    Rational plain_duration() const noexcept;

    friend constexpr bool operator==(NotatedValue, NotatedValue) noexcept = default;

private:
    constexpr NotatedValue(BaseValue base, std::uint8_t dots) noexcept : base_(base), dots_(dots) {}
    BaseValue base_ = BaseValue::quarter;
    std::uint8_t dots_ = 0;
};

// A tuplet ratio actual : normal, e.g. 3 : 2 for a triplet ("3 in the time of
// 2"); both terms positive (SPEC-001-R-041). Its time scale is normal/actual.
class TupletRatio {
public:
    [[nodiscard]] static Result<TupletRatio> make(std::int64_t actual,
                                                  std::int64_t normal) noexcept;

    constexpr std::int64_t actual() const noexcept { return actual_; }
    constexpr std::int64_t normal() const noexcept { return normal_; }
    // normal / actual, normalised.
    Rational scale() const noexcept;

    friend constexpr bool operator==(TupletRatio, TupletRatio) noexcept = default;

private:
    constexpr TupletRatio(std::int64_t actual, std::int64_t normal) noexcept
        : actual_(actual), normal_(normal) {}
    std::int64_t actual_ = 1;
    std::int64_t normal_ = 1;
};

// Whether an event is a member of a two-note tremolo group (SPEC-001-R-062),
// whose logical duration is halved.
enum class TremoloMember : bool { no, yes };

// An event's logical duration (SPEC-001-R-036): its plain duration times the
// scale of every enclosing tuplet (in any order: the product is exact), halved
// for a two-note tremolo member. model.E-OVERFLOW if not representable.
[[nodiscard]] Result<Rational> logical_duration(NotatedValue value,
                                                std::span<const TupletRatio> enclosing_tuplets,
                                                TremoloMember tremolo = TremoloMember::no) noexcept;

// Whether a position may lie at the very end of its bar (SPEC-001-R-038):
// only spanner ends, structure items at the barline and selection-range ends
// may; the caller, which knows the kind of anchor, says which rule applies.
enum class EndOfBar : bool { not_allowed, allowed };

// An anchor in a flow: (bar ID, offset in the bar, grace slot)
// (SPEC-001-R-038). The offset is a Rational with 0 <= offset < the bar's
// actual duration, or = it for an allowed end-of-bar anchor; the grace slot is
// <= 0 (0 = at the principal time, -k = the k-th grace position before it).
class Position {
public:
    // Checks the rules above against the bar's actual duration (which the bar
    // map supplies). Any violation is model.E-PRECONDITION: an invalid bar ID,
    // a bar duration <= 0, a negative offset, an offset past the end (or at
    // the end when not allowed), or a positive grace slot.
    [[nodiscard]] static Result<Position> make(Id bar, Rational offset, std::int32_t grace_slot,
                                               Rational bar_actual_duration,
                                               EndOfBar end_of_bar) noexcept;

    constexpr Id bar() const noexcept { return bar_; }
    constexpr Rational offset() const noexcept { return offset_; }
    constexpr std::int32_t grace_slot() const noexcept { return grace_slot_; }

    // Structural equality (same bar, offset and grace slot). Positions are
    // ordered through their flow time, which the bar map derives
    // (SPEC-001-R-039), as FlowInstant below.
    friend constexpr bool operator==(Position, Position) noexcept = default;

private:
    constexpr Position(Id bar, Rational offset, std::int32_t grace_slot) noexcept
        : bar_(bar), offset_(offset), grace_slot_(grace_slot) {}
    Id bar_;
    Rational offset_;
    std::int32_t grace_slot_ = 0;
};

// The ordering key of a position within a flow: (flow time, grace slot),
// compared lexicographically (SPEC-001-R-040). A more negative grace slot
// comes earlier at the same flow time.
// [confirm] SPEC-001-R-040: an end-of-bar anchor of one bar and offset 0 of the
// next bar have the same flow time and can have the same grace slot; this key
// then treats them as equivalent (neither before the other). The tie-break
// between such positions, if one is wanted, is not specified.
struct FlowInstant {
    Rational flow_time;
    std::int32_t grace_slot = 0;

    friend constexpr bool operator==(FlowInstant, FlowInstant) noexcept = default;
    friend std::strong_ordering operator<=>(FlowInstant a, FlowInstant b) noexcept;
};

} // namespace jubelle::core
