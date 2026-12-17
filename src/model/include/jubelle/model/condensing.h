// jubelle_model (T-M01-06f): operations on condensing data (SPEC-001 section
// 5.14) that the model owns: the compatibility rule of custom condensing
// groups (SPEC-001-R-127, INV-044) and the options in force for a change
// with a sparse option-override block (SPEC-001-R-128).
//
// The condensed presentation itself (shared staves, textures, labels) is
// derived by the condensing engine and never stored (SPEC-001-R-130).
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/score.h"

#include <span>

namespace jubelle::model {

// Whether `players` may form a custom condensing group in `layout`
// (SPEC-001-R-127, INV-044): 2 to 4 distinct existing players whose
// instruments are of the same instrument type, transposition and staff type,
// unless the options permit. The options are the layout's condensing
// settings' (defaults if it has none).
// [confirm] SPEC-001-R-127: players may hold several instruments; each
// player's first instrument is compared: the same catalogue type
// (type_id), the same transposition, and the same staff kinds in order. With
// `mix_transpositions` on, a concert-pitch layout may group players of
// different transpositions (R-126 "transposition-mixing option for concert
// layouts").
bool condensing_group_compatible(const Score& score, Id layout,
                                 std::span<const Id> players) noexcept;

// The options in force for a change's group (SPEC-001-R-128): the layout's
// options with every value the override block sets replaced.
CondensingOptions apply_condensing_overrides(const CondensingOptions& options,
                                             const CondensingOptionOverrides& overrides);

} // namespace jubelle::model
