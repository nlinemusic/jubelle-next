// Structural validation and immutable score construction helpers.
#pragma once

#include "jubelle/model/model.h"

namespace jubelle::model {

// Validates the score-model subset implemented by T-M01-06. Invariants whose
// data belongs to later tasks (meter/key/tempo maps, references, attachments,
// layouts and playback) are intentionally not claimed by this checker.
[[nodiscard]] core::Result<void> validate_score_structure(const Score& score) noexcept;

// Creates a new score value with a fresh document identity supplied by the
// caller. Supplying identity explicitly keeps random generation at the
// application boundary and makes tests deterministic.
[[nodiscard]] core::Result<Score> make_score(DocumentId document_id) noexcept;

// Returns a new score with the player, its instruments and its staves appended.
// Fresh IDs are assigned from the returned score allocator; the input remains
// unchanged on both success and failure.
[[nodiscard]] core::Result<Score> add_player(const Score& score, Player player) noexcept;

// Appends a bar to an existing flow with a fresh stable ID. The caller must
// explicitly mark a duration differing from the flow meter as irregular;
// meter-map consistency is checked by the later timeline validator.
[[nodiscard]] core::Result<Score> append_bar(
    const Score& score, Id flow_id, Rational actual_duration, bool irregular = false) noexcept;

} // namespace jubelle::model
