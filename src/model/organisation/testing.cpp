// jubelle_model: test hooks (jubelle/model/testing.h).
#include "jubelle/model/testing.h"

#include "score_internal.h"

namespace jubelle::model::testing {

core::Result<Score> with_extra_referrer(const Score& score, Id target, Id referrer) noexcept {
    Score s = score;
    detail::ScoreAccess::ReverseIndex index = detail::ScoreAccess::reverse(s);
    JM_TRY(detail::ScoreAccess::add_referrer(index, target, referrer, 1));
    detail::ScoreAccess::set_reverse(s, std::move(index));
    return s;
}

} // namespace jubelle::model::testing
