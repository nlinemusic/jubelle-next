// SPEC-023 R-65 C1/C7/C9: structured notation filters, independent of UI/parser.
#pragma once
#include "jubelle/model/organisation.h"
#include <optional>
#include <vector>
#include <string>

namespace jubelle::selection {
struct OrnamentCriterion { std::vector<model::OrnamentKind> values; };
struct FermataCriterion { std::vector<model::ArticulationKind> values; }; // empty = any fermata
struct BreathCriterion { std::vector<model::BreathKind> values; };
struct ArpeggioCriterion { std::vector<model::ArpeggioDirection> values; };
enum class TremoloForm { single_strokes, single_buzz, two_note, cross_staff };
struct TremoloCriterion {
    std::vector<TremoloForm> values;
    std::optional<std::int64_t> strokes; // 1–5; buzz has no strokes
};
enum class LineKind { octave, pedal, trill };
struct UnderLineCriterion { std::vector<LineKind> values; };
struct OctaveLineCriterion { std::vector<model::OctaveKind> values; };
struct PedalCriterion { std::vector<model::PedalKind> values; };
enum class LabelMatch { equal, contains, starts_with };
// Deliberately an explicit stored ASCII label criterion, not the full C20
// resolved display text/Unicode service. Automatic marks are inapplicable.
struct ExplicitRehearsalLabelCriterion { LabelMatch relation; std::string value; bool match_case{}; };
} // namespace jubelle::selection
