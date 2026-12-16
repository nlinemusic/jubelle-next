// jubelle_model (T-M01-06c): the entry points that the organisation code of
// T-M01-06b calls for the time and content objects: per-object value checks
// and anchor rewriting. Internal header, not installed.
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/organisation.h"

namespace jubelle::model::detail {

// Checks the values of one object's data that do not involve other objects
// (as check_object_values, jubelle/model/organisation.h). model.E-PRECONDITION
// on failure; model.E-OVERFLOW if an exact sum cannot be represented;
// model.E-UNSUPPORTED for the reserved field of SPEC-001-R-044.
core::Result<void> check_meter_values(const Meter& meter);
core::Result<void> check_extended_values(const BarData& d);
core::Result<void> check_extended_values(const MeterChangeData& d);
core::Result<void> check_extended_values(const StaffTimelineData& d);
core::Result<void> check_extended_values(const ClefChangeData& d);
core::Result<void> check_extended_values(const LocalMeterChangeData& d);
core::Result<void> check_extended_values(const CellData& d);
core::Result<void> check_extended_values(const VoiceData& d);
core::Result<void> check_extended_values(const EventData& d);
core::Result<void> check_extended_values(const TupletData& d);
core::Result<void> check_extended_values(const TremoloData& d);
core::Result<void> check_extended_values(const GraceGroupData& d);
core::Result<void> check_extended_values(const NoteData& d);
// T-M01-06d (src/model/attachments, src/model/spanners).
core::Result<void> check_extended_values(const AttachmentData& d);
core::Result<void> check_extended_values(const SpannerData& d);

// The anchor (SPEC-001-R-038) stored in an object's data, or nullptr: the
// position of an instrument change, a global or local meter change or a clef
// change, or (T-M01-06d) an attachment's position. Anchors are not reference fields (their bars are resolved through
// the bar map, SPEC-001-INV-013), so a paste remaps them separately.
const Anchor* anchor_of(const ObjectData& data) noexcept;
Anchor* anchor_of(ObjectData& data) noexcept;

} // namespace jubelle::model::detail
