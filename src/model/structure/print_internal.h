// jubelle_model (T-M01-06e): the canonical text of the property values of
// structure, tempo, swing and key objects, and of the spanner kinds of
// T-M01-06e, for the canonical dump (SPEC-001-R-208,
// organisation/dump.cpp, attachments/print.cpp). Every stored field is
// printed, so two values print alike exactly when they are equal. Internal
// header, not installed.
#pragma once

#include "jubelle/model/organisation.h"

#include <optional>
#include <string>
#include <type_traits>
#include <vector>

namespace jubelle::model::detail {

// The property value types of T-M01-06e that are not enumerations (those
// print as enumerations).
template <class T>
inline constexpr bool is_structure_value =
    std::is_same_v<T, std::optional<EndRepeat>> || std::is_same_v<T, std::optional<RelativeTempo>> ||
    std::is_same_v<T, std::optional<BeatEquation>> ||
    std::is_same_v<T, std::optional<TempoDependentRatio>> ||
    std::is_same_v<T, std::vector<RoleAdjustment>> || std::is_same_v<T, FeelRef> ||
    std::is_same_v<T, std::optional<Anchor>> || std::is_same_v<T, AutoSwingMarking> ||
    std::is_same_v<T, KeySignature> || std::is_same_v<T, std::vector<WrittenKeyOverride>> ||
    std::is_same_v<T, std::optional<KeySignature>> ||
    std::is_same_v<T, std::vector<ConventionSymbol>>;

void print_structure_value(std::string& out, const std::optional<EndRepeat>& v);
void print_structure_value(std::string& out, const std::optional<RelativeTempo>& v);
void print_structure_value(std::string& out, const std::optional<BeatEquation>& v);
void print_structure_value(std::string& out, const std::optional<TempoDependentRatio>& v);
void print_structure_value(std::string& out, const std::vector<RoleAdjustment>& v);
void print_structure_value(std::string& out, const FeelRef& v);
void print_structure_value(std::string& out, const std::optional<Anchor>& v);
void print_structure_value(std::string& out, const AutoSwingMarking& v);
void print_structure_value(std::string& out, const KeySignature& v);
void print_structure_value(std::string& out, const std::vector<WrittenKeyOverride>& v);
void print_structure_value(std::string& out, const std::optional<KeySignature>& v);
void print_structure_value(std::string& out, const std::vector<ConventionSymbol>& v);

// The spanner kinds of T-M01-06e, for attachments/print.cpp.
void print_structure_content(std::string& out, const Volta& v);
void print_structure_content(std::string& out, const TempoChange& v);
void print_structure_content(std::string& out, const BarRepeat& v);
void print_structure_content(std::string& out, const PlaybackPassage& v);

} // namespace jubelle::model::detail
