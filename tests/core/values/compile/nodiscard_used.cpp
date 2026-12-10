// Must compile with warnings as errors: the control case for
// nodiscard_ignored.cpp (the same code with the Result used).
#include "jubelle/core/rational.h"

bool use_a_result() {
    return jubelle::core::Rational::make(1, 2).has_value();
}
