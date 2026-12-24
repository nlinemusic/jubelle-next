// jubelle_model (T-M01-06d): the entry points that the organisation, time
// and content code (T-M01-06b, T-M01-06c) calls for attachments and spanners
// ("markings"): reference rewriting for copy and paste, the on-delete
// policies (nullify, retarget-nearest), bar deletion, and the invariant
// checks. Internal header, not installed.
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/events.h"
#include "jubelle/model/primitive.h"
#include "jubelle/model/time.h"
#include "jubelle/model/validate.h"

#include <map>
#include <optional>
#include <set>
#include <span>
#include <vector>

namespace jubelle::model::detail {

// True for the data of an attachment or a spanner.
inline bool is_marking(const ObjectData& data) noexcept {
    return std::holds_alternative<AttachmentData>(data) ||
           std::holds_alternative<SpannerData>(data);
}

// Calls one(RefField, Id&) for every reference field of an attachment or a
// spanner, in the order of references_of (jubelle/model/references.h).
template <class One>
void rewrite_marking_refs(AttachmentData& d, One&& one) {
    if (auto* lyric = std::get_if<LyricSyllable>(&d.content)) {
        one(RefField::lyric_extender, lyric->extender);
    } else if (auto* diagram = std::get_if<FretboardDiagram>(&d.content)) {
        one(RefField::fretboard_chord, diagram->chord_symbol);
    }
}
template <class One>
void rewrite_marking_refs(SpannerData& d, One&& one) {
    if (d.ends.kind == AnchorKind::note) {
        one(RefField::spanner_start_note, d.ends.start.element);
        one(RefField::spanner_end_note, d.ends.end.element);
    } else if (d.ends.kind == AnchorKind::event) {
        one(RefField::spanner_start_event, d.ends.start.element);
        one(RefField::spanner_end_event, d.ends.end.element);
    }
    one(RefField::spanner_staff, d.staff);
    if (auto* cue = std::get_if<Cue>(&d.content)) {
        one(RefField::cue_player, cue->player);
        one(RefField::cue_instrument, cue->instrument);
        one(RefField::cue_staff, cue->staff);
    } else if (auto* pp = std::get_if<PlaybackPassage>(&d.content)) {
        one(RefField::passage_instrument, pp->instrument); // T-M01-06e
    }
}

// Calls f(Anchor&) for the anchors of a spanner that anchor_of
// (time/extension_internal.h) does not return: the two time-anchored ends
// and a pedal's change points. Nothing for other data.
template <class F>
void for_each_extra_anchor(ObjectData& data, F&& f) {
    if (auto* d = std::get_if<SpannerData>(&data)) {
        if (d->ends.kind == AnchorKind::time) {
            f(d->ends.start.position);
            f(d->ends.end.position);
        }
        if (auto* pedal = std::get_if<Pedal>(&d->content)) {
            for (Anchor& a : pedal->changes) {
                f(a);
            }
        }
    }
}

// False for a spanner that lost an anchored note or event (a paste dropped
// it); such a spanner is not pasted.
bool marking_pastable(const ObjectData& data) noexcept;

// The Set primitives that clear the references of the attachment `referrer`
// to objects in `gone` (the nullify policy: lyric extender, fretboard link).
core::Result<std::vector<SetPrimitive>> marking_nullify(const Score& s, Id referrer,
                                                        const std::set<Id>& gone);

// Clears, inside item subtrees about to be written by ReplaceItems, the
// references of attachments to objects in `gone` (lyric extenders).
void clear_marking_refs(std::vector<Subtree>& items, const std::set<Id>& gone);

// The retarget-nearest policy (SPEC-001-R-161) for the spanner `spanner`
// whose note or event ends name objects in `gone`: the Set primitive that
// moves each such end to the nearest surviving event of the same staff and
// voice number within the original span (read in `before`; candidates are
// taken from `after`, without the objects in `gone`), or nullopt when the
// spanner must be deleted instead (both ends deleted, or no candidate).
core::Result<std::optional<SetPrimitive>> spanner_retarget(const Score& before, const Score& after,
                                                           Id spanner, const std::set<Id>& gone);

// The capo-change attachments among a timeline's attachments (state-carrying
// objects of SPEC-001-R-211).
std::vector<Id> capo_changes(const Score& s, std::span<const Id> attachments);

// SPEC-001-R-162 items 1 and 2 for markings, when the bars at `deleted`
// (indices of `map`) of `flow` are deleted: staff- and system-position
// attachments in those bars are deleted (capo changes excepted: R-211 moves
// them first), time-anchored spanners are clipped to the surviving bars, or
// deleted when they lie wholly inside the deleted bars; pedal change points
// in deleted bars are removed. Note- and event-anchored spanners follow the
// deletion of the cells (retarget-nearest).
core::Result<std::vector<Primitive>>
plan_markings_in_deleted_bars(const Score& s, Id flow, const BarMap& map,
                              const std::set<std::size_t>& deleted);

// The invariant checks of attachments and spanners (SPEC-001-INV-009,
// INV-013, INV-019 and INV-022 for their data, INV-029 to INV-034, R-081,
// R-087, R-088, R-089), given the bar maps of the flows and the content
// index the time and content checks built.
core::Result<void> check_markings(const Score& s, const std::map<Id, BarMap>& maps,
                                  const ContentIndex& index, std::vector<Violation>& out);

// The attachment part of check_markings (src/model/attachments/checks.cpp).
// T-M02-04: the checks of the listed attachments and spanners only (the
// scoped checks of the incremental validator, validate_incremental.cpp),
// with the same code as check_attachments and check_markings.
core::Result<void> check_attachments_scope(const Score& s, const std::map<Id, BarMap>& maps,
                                           const ContentIndex& index,
                                           std::span<const Id> attachments,
                                           std::vector<Violation>& out);
core::Result<void> check_spanners_scope(const Score& s, const std::map<Id, BarMap>& maps,
                                        const ContentIndex& index, std::span<const Id> spanners,
                                        std::vector<Violation>& out);

core::Result<void> check_attachments(const Score& s, const std::map<Id, BarMap>& maps,
                                     const ContentIndex& index, std::vector<Violation>& out);

} // namespace jubelle::model::detail
