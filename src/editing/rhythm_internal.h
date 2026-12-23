// jubelle_editing: shared helpers of the rhythm notation engine (T-M02-02).
// Exact rational arithmetic that reports a failure by an internal
// exception, caught at every public function of the engine and returned as
// a result value there (SPEC-002-R-76: no exception crosses a module API).
#pragma once

#include "jubelle/core/rational.h"
#include "jubelle/core/result.h"
#include "jubelle/editing/command.h"

#include <cstdint>
#include <new>

namespace jubelle::editing::rhythm::detail {

using core::Rational;

struct ArithmeticError {
    core::ErrorCode code = core::ErrorCode::model_overflow;
};

inline Rational checked(core::Result<Rational> r) {
    if (!r) throw ArithmeticError{r.error().code()};
    return *r;
}
inline Rational add(Rational a, Rational b) { return checked(a.add(b)); }
inline Rational sub(Rational a, Rational b) { return checked(a.subtract(b)); }
inline Rational mul(Rational a, Rational b) { return checked(a.multiply(b)); }
inline Rational div(Rational a, Rational b) { return checked(a.divide(b)); }
inline Rational rat(std::int64_t n, std::int64_t d = 1) { return checked(Rational::make(n, d)); }
inline Rational times(Rational a, std::int64_t n) { return mul(a, rat(n)); }

// Whether x is an integer multiple of unit (unit > 0).
inline bool multiple_of(Rational x, Rational unit) { return div(x, unit).is_integer(); }

// floor(x / unit) for unit > 0.
inline std::int64_t floor_div(Rational x, Rational unit) {
    const Rational q = div(x, unit);
    std::int64_t f = q.num() / q.den();
    if (q.num() < 0 && f * q.den() != q.num()) --f;
    return f;
}

inline bool power_of_two(std::int64_t n) { return n > 0 && (n & (n - 1)) == 0; }

inline CommandFailure failure(core::ErrorCode code, Reason reason = Reason::none) {
    CommandFailure f;
    f.code = code;
    f.reason = reason;
    return f;
}
inline CommandFailure not_notatable() {
    return failure(core::ErrorCode::model_precondition, Reason::not_notatable);
}

// Runs body() and turns an internal failure into a CommandFailure.
template <class T, class F>
core::Result<T, CommandFailure> guarded(F&& body) {
    try {
        return body();
    } catch (const CommandFailure& f) {
        return core::Unexpected<CommandFailure>(f);
    } catch (const ArithmeticError& e) {
        return core::Unexpected<CommandFailure>(failure(e.code));
    } catch (const std::bad_alloc&) {
        return core::Unexpected<CommandFailure>(failure(core::ErrorCode::memory_nomem));
    }
}

} // namespace jubelle::editing::rhythm::detail
