// jubelle_model: the registration list of extra invariant checkers for the
// full validator (jubelle/model/validate.h, registered_checkers()). Each
// task that adds objects adds its checkers here, in a fixed order.
#include "checks_internal.h"

namespace jubelle::model {

std::span<const InvariantChecker> registered_checkers() noexcept {
    // T-M01-06c: time (SPEC-001 section 5.6) and content (section 5.7).
    return detail::time_and_content_checkers();
}

} // namespace jubelle::model
