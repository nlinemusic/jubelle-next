// SPEC-023 R-65: C10, C11, C13, C19 and C22 structured query values.
#pragma once
#include "jubelle/model/events.h"
#include <cstdint>
#include <string>
#include <vector>

namespace jubelle::selection {
// Stable kind names (normal, x, diamond, slash, triangle, square,
// circle-x, auto) or an exact SMuFL notehead glyph name. "auto" tests
// absence of a note-level override; families test the effective head
// where the model supplies it (including percussion component/variant).
struct NoteheadCriterion { std::vector<std::string> values; };
struct ParenthesizedCriterion { bool parenthesized = true; };
struct VisibilityCriterion { bool visible = true; }; // stored flag, not staff visibility
struct GraceKindCriterion { std::vector<model::GraceKind> values; };
struct GracePositionCriterion { model::GracePosition position; };
// Player-facing numbering starts at 1 (highest/first string in tuning).
// Notes with no assigned string are inapplicable until derived fingering is available.
struct StringNumberCriterion { std::vector<std::int64_t> values; };
// Exact component names, resolved in each unpitched note's own drum kit.
// Not MIDI keys, variants or export-stem categories.
struct PercussionComponentCriterion { std::vector<std::string> values; };
} // namespace jubelle::selection
