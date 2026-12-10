// jubelle_core: notated values, logical durations and positions
// (SPEC-001-R-035, R-036, R-038, R-040).
#include "jubelle/core/time.h"

namespace jubelle::core {

namespace {

Unexpected<Error> precondition(StaticText operation, StaticText reason) noexcept {
    Error e(ErrorCode::model_precondition);
    e.add_param("reason", reason);
    e.add_context(ContextKind::operation, operation);
    return fail(std::move(e));
}

// Power-of-two exponent of a base value: maxima 2^3 ... 1024th 2^-10.
constexpr int exponent(BaseValue base) noexcept {
    return 3 - static_cast<int>(base);
}

// 2^e as a Rational, for -14 <= e <= 3 (well inside the representable range).
Rational power_of_two(int e) noexcept {
    if (e >= 0) {
        return Rational::integer(std::int32_t{1} << e);
    }
    return Rational::make(1, std::int64_t{1} << (-e)).value();
}

} // namespace

Result<NotatedValue> NotatedValue::make(BaseValue base, int dots) noexcept {
    if (static_cast<std::uint8_t>(base) > static_cast<std::uint8_t>(BaseValue::n1024th)) {
        return precondition("time.notated_value", "unknown base value");
    }
    if (dots < 0 || dots > max_dots) {
        return precondition("time.notated_value", "dot count outside 0 to 4");
    }
    return NotatedValue(base, static_cast<std::uint8_t>(dots));
}

Rational NotatedValue::base_duration() const noexcept {
    return power_of_two(exponent(base_));
}

Rational NotatedValue::plain_duration() const noexcept {
    // base x (2 - 2^-dots) = base x (2^(dots+1) - 1) / 2^dots. The factor
    // (2^(dots+1) - 1) is odd, so the result is in lowest terms; both parts
    // are at most 31 x 8 and 2^14.
    const std::int64_t odd = (std::int64_t{1} << (dots_ + 1)) - 1;
    const int e = exponent(base_) - dots_;
    if (e >= 0) {
        return Rational::make(odd * (std::int64_t{1} << e), 1).value();
    }
    return Rational::make(odd, std::int64_t{1} << (-e)).value();
}

Result<TupletRatio> TupletRatio::make(std::int64_t actual, std::int64_t normal) noexcept {
    if (actual <= 0 || normal <= 0) {
        return precondition("time.tuplet_ratio", "tuplet ratio terms must be positive");
    }
    return TupletRatio(actual, normal);
}

Rational TupletRatio::scale() const noexcept {
    // Positive terms: make cannot fail.
    return Rational::make(normal_, actual_).value();
}

Result<Rational> logical_duration(NotatedValue value,
                                  std::span<const TupletRatio> enclosing_tuplets,
                                  TremoloMember tremolo) noexcept {
    Rational d = value.plain_duration();
    for (const TupletRatio& ratio : enclosing_tuplets) {
        auto scaled = d.multiply(ratio.scale());
        if (!scaled) {
            scaled.error().add_context(ContextKind::operation, "time.logical_duration");
            return fail(std::move(scaled).error());
        }
        d = *scaled;
    }
    if (tremolo == TremoloMember::yes) {
        auto halved = d.multiply(Rational::make(1, 2).value());
        if (!halved) {
            halved.error().add_context(ContextKind::operation, "time.logical_duration");
            return fail(std::move(halved).error());
        }
        d = *halved;
    }
    return d;
}

Result<Position> Position::make(Id bar, Rational offset, std::int32_t grace_slot,
                                Rational bar_actual_duration, EndOfBar end_of_bar) noexcept {
    if (!bar.is_valid()) {
        return precondition("time.position", "invalid bar ID");
    }
    if (bar_actual_duration.sign() <= 0) {
        return precondition("time.position", "bar duration must be positive");
    }
    if (offset.sign() < 0) {
        return precondition("time.position", "negative offset");
    }
    const auto against_end = offset <=> bar_actual_duration;
    if (against_end > 0) {
        return precondition("time.position", "offset past the end of the bar");
    }
    if (against_end == 0 && end_of_bar == EndOfBar::not_allowed) {
        return precondition("time.position", "end-of-bar offset not allowed for this anchor");
    }
    if (grace_slot > 0) {
        return precondition("time.position", "grace slot must be 0 or negative");
    }
    return Position(bar, offset, grace_slot);
}

std::strong_ordering operator<=>(FlowInstant a, FlowInstant b) noexcept {
    const std::strong_ordering by_time = a.flow_time <=> b.flow_time;
    if (by_time != 0) {
        return by_time;
    }
    return a.grace_slot <=> b.grace_slot;
}

} // namespace jubelle::core
