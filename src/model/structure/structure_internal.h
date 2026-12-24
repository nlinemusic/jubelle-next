// jubelle_model (T-M01-06e): the entry points that the organisation, time,
// attachment and spanner code of earlier tasks calls for the objects of
// sections 5.10 to 5.12 (structure, tempo, swing, keys, libraries): value
// checks, reference rewriting for copy and paste, the nullify policies, the
// R-210 and R-211 bar edits and the rest of bar deletion (R-162), and the
// invariant checks. Internal header, not installed.
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/events.h"
#include "jubelle/model/primitive.h"
#include "jubelle/model/time.h"
#include "jubelle/model/validate.h"

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <vector>

namespace jubelle::model::detail {

// --- Value checks (the per-object rules documented in the data headers) ------------------

core::Result<void> check_structure_content(const Volta& v);
core::Result<void> check_structure_content(const TempoChange& v);
core::Result<void> check_structure_content(const BarRepeat& v);
core::Result<void> check_structure_content(const PlaybackPassage& v);
// SPEC-001-R-099: the fermata parameters of an attachment's playback block
// (tempo_data.h) only on fermata articulations, with their value ranges.
core::Result<void> check_fermata(const AttachmentData& d);
core::Result<void> check_key_signature(const KeySignature& key);

// --- References ---------------------------------------------------------------------------

// True for the data of the object kinds of T-M01-06e.
bool is_structure(const ObjectData& data) noexcept;

// Rewrites every reference of the data of a T-M01-06e kind: f(field, target)
// returns the new target, or std::nullopt to drop the reference (single
// fields become none; list entries, and written-key override entries, are
// removed). Nothing for other data.
template <class F>
void rewrite_structure_refs(ObjectData& data, F&& f) {
    auto one = [&](RefField field, Id& ref) {
        if (ref.is_valid()) {
            ref = f(field, ref).value_or(Id());
        }
    };
    std::visit(
        [&](auto& d) {
            using T = std::remove_cvref_t<decltype(d)>;
            if constexpr (std::is_same_v<T, JumpData>) {
                one(RefField::jump_target, d.target);
                one(RefField::jump_play_until, d.play_until);
                one(RefField::jump_continue_at, d.continue_at);
            } else if constexpr (std::is_same_v<T, TempoMarkData>) {
                if (d.relative) {
                    one(RefField::tempo_reference, d.relative->mark);
                }
            } else if constexpr (std::is_same_v<T, SwingChangeData>) {
                one(RefField::swing_change_feel, d.feel.custom);
                std::vector<Id> kept;
                for (Id p : d.players) {
                    if (auto n = f(RefField::swing_change_players, p)) {
                        kept.push_back(*n);
                    }
                }
                std::sort(kept.begin(), kept.end());
                kept.erase(std::unique(kept.begin(), kept.end()), kept.end());
                d.players = std::move(kept);
            } else if constexpr (std::is_same_v<T, SwingOverrideData>) {
                one(RefField::swing_override_instrument, d.instrument);
                one(RefField::swing_override_feel, d.feel.custom);
            } else if constexpr (std::is_same_v<T, SwingMarkingData>) {
                one(RefField::swing_marking_change, d.change);
            } else if constexpr (std::is_same_v<T, PlaybackSettingsData>) {
                one(RefField::settings_default_feel, d.default_feel.custom);
            } else if constexpr (std::is_same_v<T, KeyChangeData>) {
                std::vector<WrittenKeyOverride> kept;
                for (const WrittenKeyOverride& w : d.written) {
                    if (auto n = f(RefField::key_written_instrument, w.instrument)) {
                        kept.push_back(WrittenKeyOverride{*n, w.key});
                    }
                }
                std::sort(kept.begin(), kept.end(),
                          [](const WrittenKeyOverride& a, const WrittenKeyOverride& b) {
                              return a.instrument < b.instrument;
                          });
                d.written = std::move(kept);
            }
        },
        data);
}

// Whether a pasted object (`rewritten`, after its references were remapped
// from `original`) may be pasted: false for a jump that lost a marker
// reference, a swing change that lost every player of a non-empty set, an override or a
// playback passage that lost its instrument, a marking that lost its
// change, and an assignment whose custom feel could not be kept or copied.
bool structure_pastable(const ObjectData& original, const ObjectData& rewritten) noexcept;

// Calls f(Anchor&) for the anchors of T-M01-06e data that anchor_of
// (time/extension_internal.h) does not return: a take's start and end and a
// swing override's `from`. Nothing for other data.
template <class F>
void for_each_structure_anchor(ObjectData& data, F&& f) {
    if (auto* take = std::get_if<TempoTakeData>(&data)) {
        f(take->start);
        f(take->end);
    } else if (auto* o = std::get_if<SwingOverrideData>(&data)) {
        if (o->from) {
            f(*o->from);
        }
    }
}

// The root slot of a library object kind (drum kits and tunings of
// T-M01-06b; swing feels, text styles, conventions and techniques), for
// pasting a library object by value.
Slot library_slot(ObjectKind kind) noexcept;

// The nullify policy for the referrer `referrer` (a T-M01-06e object) of
// objects in `gone`: the Set primitives that clear its references, and
// whether the referrer must be deleted instead (a swing change left without
// players). A relative tempo mark whose reference is deleted becomes
// absolute at the referenced mark's tempo (SPEC-001-R-211).
struct NullifyPlan {
    std::vector<SetPrimitive> sets;
    bool delete_referrer = false;
};
core::Result<NullifyPlan> structure_nullify(const Score& s, Id referrer, const std::set<Id>& gone);

// --- Bar edits (SPEC-001-R-162, R-210, R-211) ----------------------------------------------

// The property holding the position of a T-M01-06e point object (marker,
// jump, tempo mark, tempo point, swing change, swing marking, key change,
// local key change), or nullopt.
std::optional<Property> structure_position_property(ObjectKind kind) noexcept;

// SPEC-001-R-210: the flow-start objects of T-M01-06e (the first global key
// and the first tempo mark), that is the key changes and tempo marks at
// offset 0 of the flow's first bar `first_bar`.
std::vector<Id> structure_flow_start_objects(const Score& s, Id flow, Id first_bar);

// SPEC-001-R-211: the state-carrying objects of T-M01-06e of a flow, one
// list per kind and scope: global key changes, tempo marks and positional
// swing changes (scope: the flow), local key changes (scope: the staff
// timeline).
std::vector<std::vector<Id>> structure_state_scopes(const Score& s, Id flow);

// SPEC-001-R-162 for the other T-M01-06e objects when the bars at `deleted`
// (indices of `map`) of `flow` are deleted, after the state-carrying objects
// were moved (R-211):
// - item 4: jumps in the deleted bars, and jumps referring to markers in
//   them, are deleted; then the markers in them;
// - swing markings in the deleted bars follow their source change when it
//   survives (moved to its position) [confirm], else are deleted;
// - per-instrument swing overrides from a position in the deleted bars move
//   to the start of the first surviving bar after the run, or are deleted
//   when none survives [confirm];
// - item 2: recorded-tempo takes are clipped to the surviving bars (their
//   points in deleted bars are deleted), or deleted when nothing survives;
//   bar repeats are clipped to the largest remaining multiple of their group
//   size, or deleted (R-094).
// Voltas, gradual tempo changes and playback passages are time-anchored
// spanners: the spanner clipping of T-M01-06d handles them.
core::Result<std::vector<Primitive>>
plan_structure_in_deleted_bars(const Score& s, Id flow, const BarMap& map,
                               const std::set<std::size_t>& deleted);

// --- Invariant checks -----------------------------------------------------------------------

// SPEC-001-INV-013 for a point position of an object `at` of `flow`: its
// bar is a bar of the flow, 0 <= offset <= bar duration (offset = duration
// only when end_of_bar: structure items at the barline, range ends,
// SPEC-001-R-038), grace slot <= 0, and a grace slot < 0 only where a grace
// position exists on `staff` (none: on any staff of the flow). Reports a
// violation and returns nullopt when it does not hold; else the position's
// ordering key.
std::optional<core::FlowInstant> check_point_anchor(const Score& s, const BarMap& m,
                                                    const ContentIndex& index, Id flow, Id staff,
                                                    const Anchor& a, bool end_of_bar, Id at,
                                                    std::vector<Violation>& out);

// The invariant checks of T-M01-06e (SPEC-001-INV-009, INV-013, INV-035 to
// INV-037, INV-039 to INV-041, INV-048, INV-051 and the rules R-006, R-073,
// R-078, R-097, R-101, R-104, R-105, R-109 to R-111, R-215 for the objects
// of sections 5.10 to 5.12), given the bar maps of the flows and the content
// index that the time and content checks built; called from the registered
// checker of T-M01-06c (src/model/events/checks.cpp), whose labels list
// them.
core::Result<void> check_structure(const Score& s, const std::map<Id, BarMap>& maps,
                                   const ContentIndex& index, std::vector<Violation>& out);

// T-M02-04: INV-051 for the listed bar-repeat spanners only, and R-109 and
// R-110 (a mid-bar key change at an event position) for the listed global
// and local key changes only (the scoped checks of the incremental
// validator), with the same code as check_structure and check_keys.
core::Result<void> check_bar_repeats_scope(const Score& s, const std::map<Id, BarMap>& maps,
                                           const ContentIndex& index,
                                           std::span<const Id> spanners,
                                           std::vector<Violation>& out);
core::Result<void> check_key_positions_scope(const Score& s, const std::map<Id, BarMap>& maps,
                                             const ContentIndex& index,
                                             std::span<const Id> key_changes,
                                             std::vector<Violation>& out);

// The flow-start presence checks (SPEC-001-INV-011 key part, INV-038), run
// by find_complete_violations (validate.h) only.
core::Result<void> check_flow_start_presence(const Score& s, std::vector<Violation>& out);

} // namespace jubelle::model::detail
