// jubelle_model (T-M01-06d): the canonical text of attachment and spanner
// property values, for the canonical dump (SPEC-001-R-208,
// organisation/dump.cpp). Every stored field is printed, so two values print
// alike exactly when they are equal. Internal header, not installed.
#pragma once

#include "jubelle/model/organisation.h"

#include <string>
#include <type_traits>

namespace jubelle::model::detail {

// The property value types of T-M01-06d that are not enumerations (those
// print as enumerations).
template <class T>
inline constexpr bool is_marking_value =
    std::is_same_v<T, AttachmentContent> || std::is_same_v<T, LayoutScope> ||
    std::is_same_v<T, PlaybackOverrides> || std::is_same_v<T, SpannerContent> ||
    std::is_same_v<T, SpannerEnds>;

void print_marking_value(std::string& out, const AttachmentContent& v);
void print_marking_value(std::string& out, const LayoutScope& v);
void print_marking_value(std::string& out, const PlaybackOverrides& v);
void print_marking_value(std::string& out, const SpannerContent& v);
void print_marking_value(std::string& out, const SpannerEnds& v);

} // namespace jubelle::model::detail
