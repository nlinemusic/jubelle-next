// jubelle_model (T-M02-04): the scoped checks of the incremental validator
// (validate_incremental.cpp, SPEC-001-R-170, R-180). Internal header.
//
// The incremental validator re-runs the full validator's own check code
// (the per-object, per-cell, per-spanner and per-key-change bodies of the
// checkers, split out for this) over the objects a transaction can affect,
// with the bar maps of the touched flows and a partial content index that
// holds exact places for the cells it needs. Any violation it finds sends
// the transaction to the full validator, so the reported errors are always
// the full validator's.
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/events.h"
#include "jubelle/model/time.h"
#include "jubelle/model/validate.h"

#include <map>
#include <set>
#include <span>
#include <vector>

namespace jubelle::model::detail {

// A timeline cell: its flow, the staff of its timeline and its ID.
struct IndexCell {
    Id flow;
    Id staff;
    Id cell;
};

// A closed flow-time range on one staff of one flow, where the partial index
// keeps grace-position counts.
struct GraceRange {
    Id flow;
    Id staff;
    Rational start;
    Rational end;
};

// A content index holding only the places of the events of `kept` (cells of
// `walked`, whose neighbours on their timelines must be in `walked` too, so
// that the grace slots at the kept bars' boundaries are exact), the events
// of their notes, and the grace-position counts inside `exact`. Built with
// ContentIndex::build's own code; any lookup outside these returns nothing.
[[nodiscard]] core::Result<ContentIndex> build_partial_index(const Score& score,
                                                             const std::map<Id, BarMap>& maps,
                                                             std::span<const IndexCell> walked,
                                                             const std::set<Id>& kept,
                                                             std::span<const GraceRange> exact) noexcept;

// One grace-position count of an index: (flow, staff, flow time) -> count.
struct GraceCount {
    Id flow;
    Id staff;
    Rational time;
    std::int32_t count = 0;
};
std::vector<GraceCount> grace_counts(const ContentIndex& index);

// What the content checks re-run (events/checks.cpp, check_content_scope).
struct ContentScope {
    std::vector<IndexCell> cells;        // the voices of these cells (INV-014 to INV-025)
    std::vector<Id> rationals;           // INV-009 of these objects
    std::vector<Id> tie_sources;         // INV-026, INV-027 of these notes' ties
    std::vector<Id> tie_targets;         // INV-028: incoming ties of these notes
    std::vector<Id> flows;               // INV-006: every place of the partial index in these flows
    std::vector<Id> instrument_changes;  // R-018 of these changes
    // Per flow, the instrument changes of every player whose staves hold a
    // place of the partial index or who makes a change above (all of each
    // such player's changes, in list order); a flow not listed uses all.
    std::map<Id, std::vector<Id>> flow_changes;
    // T-M01-12: (flow, timeline) pairs whose cell structure is re-checked
    // (R-045, INV-007, INV-008): the timelines that gained cells.
    std::vector<std::pair<Id, Id>> timelines;
};

core::Result<void> check_content_scope(const Score& s, const std::map<Id, BarMap>& maps,
                                       const ContentIndex& index, const ContentScope& scope,
                                       std::vector<Violation>& out) noexcept;

} // namespace jubelle::model::detail
