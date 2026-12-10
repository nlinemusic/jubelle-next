// Must NOT compile with warnings as errors: a Result is ignored
// (SPEC-002-R-76). Used by nodiscard_check.cmake.
#include "jubelle/core/rational.h"

void ignore_a_result() {
    jubelle::core::Rational::make(1, 2);
}
