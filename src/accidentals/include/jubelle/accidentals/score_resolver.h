// Geometry-free adapter for immutable score snapshots (SPEC-040 R-82).
#pragma once
#include "jubelle/accidentals/accidentals.h"
#include "jubelle/model/score.h"
namespace jubelle::accidentals {
struct LayoutOptions {
    Settings defaults;
    std::map<Id,Settings> per_staff;
    bool cancellation_naturals=true;
};
// Derives real staff bars, including source/mirror and cross-staff content.
// Layout geometry, condensed presentation aliases, style registry and
// incremental scheduling are supplied by the caller's S0 integration.
// This convenience adapter resolves a complete flow; resolve_bar is the
// bounded-context service intended for incremental use.
std::optional<std::vector<StaffResult>> resolve_flow(const model::Score&,Id flow,
    Id layout,const LayoutOptions& options={});
} // namespace jubelle::accidentals
