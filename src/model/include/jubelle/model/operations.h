// Structural validation and immutable score construction helpers.
#pragma once

#include "jubelle/model/model.h"

namespace jubelle::model {

// Validates the score-model subset implemented by T-M01-06. Invariants whose
// data belongs to later tasks (meter/key/tempo maps, references, attachments,
// layouts and playback) are intentionally not claimed by this checker.
[[nodiscard]] core::Result<void> validate_score_structure(const Score& score) noexcept;

// Adds or replaces a global meter change at a bar start. Changes that
// alter the duration of existing non-irregular bars are rejected; re-barring
// is the responsibility of a higher-level editing command.
[[nodiscard]] core::Result<Score> set_meter_at_bar(
    const Score& score, Id flow_id, Id bar_id, Meter meter) noexcept;

// Result of immutable ID reservation: the returned score has an advanced
// allocator and the returned IDs are reserved for the caller's next edit.
struct IdReservation {
    Score score;
    PersistentVector<Id> ids;
};

// Advances the score allocator without changing any live objects. Allocation
// is intentionally not rolled back if a later edit is abandoned.
[[nodiscard]] core::Result<IdReservation> allocate_ids(
    const Score& score, std::uint32_t count) noexcept;

// Computes the exact nominal duration of a meter (the first/sounding group).
[[nodiscard]] core::Result<Rational> meter_bar_duration(const Meter& meter) noexcept;

// Validates a position against a flow, including its bar and grace-slot bounds.
[[nodiscard]] core::Result<void> validate_position(
    const Flow& flow, Position position, bool allow_end_of_bar = false) noexcept;

// Creates a new score value with a fresh document identity supplied by the
// caller. Supplying identity explicitly keeps random generation at the
// application boundary and makes tests deterministic.
[[nodiscard]] core::Result<Score> make_score(DocumentId document_id) noexcept;

// Returns a new score with the player, its instruments and its staves appended.
// Fresh IDs are assigned from the returned score allocator; the input remains
// unchanged on both success and failure.
[[nodiscard]] core::Result<Score> add_player(const Score& score, Player player) noexcept;

// Sets the ordered player subset participating in a flow. Every existing
// cell must belong to a player in the resulting subset.
[[nodiscard]] core::Result<Score> set_flow_participation(
    const Score& score, Id flow_id, PersistentVector<Id> player_ids) noexcept;

// Adds/removes score-level percussion and tablature libraries with fresh IDs.
// A library cannot be deleted while an instrument references it.
[[nodiscard]] core::Result<Score> add_drum_kit(const Score& score, DrumKit kit) noexcept;
[[nodiscard]] core::Result<Score> add_tablature_tuning(
    const Score& score, TablatureTuning tuning) noexcept;
[[nodiscard]] core::Result<Score> remove_drum_kit(const Score& score, Id kit_id) noexcept;
[[nodiscard]] core::Result<Score> remove_tablature_tuning(
    const Score& score, Id tuning_id) noexcept;

// Creates an additional flow with a default 4/4 opening bar and fresh IDs.
[[nodiscard]] core::Result<Score> add_flow(
    const Score& score, FlowHeader header = {}) noexcept;

// Deletes an instrument and its staves/cells. A player's last instrument
// cannot be removed; remove the player instead.
[[nodiscard]] core::Result<Score> remove_instrument(
    const Score& score, Id player_id, Id instrument_id) noexcept;

// Adds an instrument to an existing player. The instrument and all of its
// staves receive fresh document-wide IDs; the input score remains unchanged.
[[nodiscard]] core::Result<Score> add_instrument(
    const Score& score, Id player_id, Instrument instrument) noexcept;

// Adds a staff to an existing instrument with a fresh document-wide ID.
[[nodiscard]] core::Result<Score> add_staff(
    const Score& score, Id player_id, Id instrument_id, Staff staff) noexcept;

// Adds a cell to a flow. Event and note IDs are allocated by the score so
// callers cannot accidentally introduce IDs from another document.
[[nodiscard]] core::Result<Score> add_cell(
    const Score& score, Id flow_id, Cell cell) noexcept;

// Replaces one voice's complete event sequence. Existing IDs may be retained
// for surviving events/notes; new IDs must already have been allocated by the
// score allocator. Full validation is performed before returning the snapshot.
[[nodiscard]] core::Result<Score> replace_voice_items(
    const Score& score, Id flow_id, Id staff_id, Id bar_id,
    std::uint8_t voice_number, PersistentVector<Event> items) noexcept;

// Deletes a player and its owned instruments/staves, participation entries,
// and cells. IDs are not reused; the input snapshot remains unchanged.
[[nodiscard]] core::Result<Score> remove_player(
    const Score& score, Id player_id) noexcept;

// Appends a bar to an existing flow with a fresh stable ID. The caller must
// explicitly mark a duration differing from the flow meter as irregular;
// meter-map consistency is checked by the later timeline validator.
[[nodiscard]] core::Result<Score> append_bar(
    const Score& score, Id flow_id, Rational actual_duration, bool irregular = false) noexcept;

} // namespace jubelle::model
