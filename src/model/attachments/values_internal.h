// jubelle_model (T-M01-06d): value checks shared by attachments and spanners.
// Internal header, not installed.
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/organisation.h"

#include <string>
#include <vector>

namespace jubelle::model::detail {

// A technique or playback-parameter identifier: lower-case ASCII letters,
// digits, '.', '_' and '-'; not empty.
bool is_identifier(const std::string& s) noexcept;
// A SMuFL glyph name: ASCII lower camel case.
bool is_glyph_name(const std::string& s) noexcept;
// The checks of rich text runs (SPEC-001-R-073).
core::Result<void> check_runs(const std::vector<TextRun>& runs);
// The checks of the common properties (SPEC-001-R-064).
core::Result<void> check_common(Placement placement, const LayoutScope& scope,
                                const PlaybackOverrides& playback);

} // namespace jubelle::model::detail
