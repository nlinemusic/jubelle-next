// jubelle_model (T-M01-06g): the entry points that the organisation, time,
// event and attachment code of earlier tasks calls for the Jubelle-specific
// records (SPEC-001 section 5.15) and for the explicit layout sets of
// attachments and spanners (R-064): reference visiting and rewriting, the
// nullify policies and linked-passage group repair (SPEC-141-R-08, R-15),
// pasting, the bar-deletion rules (R-162), the canonical text of the
// property values, the value checks and the invariant checks. Internal
// header, not installed.
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/events.h"
#include "jubelle/model/primitive.h"
#include "jubelle/model/references.h"
#include "jubelle/model/time.h"
#include "jubelle/model/validate.h"
#include "jubelle/model/jubelle.h"

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <type_traits>
#include <vector>

namespace jubelle::model::detail {

// --- References -----------------------------------------------------------------------------

// Calls one(field, Id&) for every reference held by the data of a T-M01-06g
// kind (entries of lists of structs included), list(field,
// std::vector<Id>&) for every plain reference list (sorted sets), and the
// explicit layout sets of attachments and spanners (R-064). Nothing for
// other data. `Data` is ObjectData or const ObjectData.
template <class Data, class One, class List>
void visit_jubelle_refs(Data& data, One&& one, List&& list) {
    auto value = [&](RefField field, auto& v) {
        if (auto* r = std::get_if<LibraryRef>(&v)) {
            one(field, r->target);
        }
    };
    auto inner = [&](auto& d) {
            using T = std::remove_cvref_t<decltype(d)>;
            if constexpr (std::is_same_v<T, LinkPassageData>) {
                one(RefField::passage_staff, d.staff);
            } else if constexpr (std::is_same_v<T, LinkFollowerData>) {
                for (auto& e : d.correspondence) {
                    one(RefField::correspondence_leader, e.leader);
                    for (auto& f : e.followers) {
                        one(RefField::correspondence_follower, f);
                    }
                }
                for (auto& m : d.own_marks) {
                    one(RefField::own_mark_element, m.element);
                }
                list(RefField::guessed_note, d.guessed_notes);
            } else if constexpr (std::is_same_v<T, DismissalData>) {
                list(RefField::dismissal_element, d.elements);
            } else if constexpr (std::is_same_v<T, StyleData>) {
                for (auto& setting : d.settings) {
                    value(RefField::style_library, setting.value);
                }
            } else if constexpr (std::is_same_v<T, EngravingRuleData>) {
                one(RefField::rule_group, d.scope.group);
                one(RefField::rule_instrument, d.scope.instrument);
                list(RefField::rule_layouts, d.layouts.layouts);
                value(RefField::rule_library, d.value);
            } else if constexpr (std::is_same_v<T, GenerationRecordData>) {
                one(RefField::generation_melody_staff, d.melody.staff);
                for (auto& t : d.targets) {
                    one(RefField::generation_target_staff, t.staff);
                }
                list(RefField::generation_chord_source, d.chord_sources);
            } else if constexpr (std::is_same_v<T, PlaybackSetupData>) {
                one(RefField::playback_setup_instrument, d.instrument);
            } else if constexpr (std::is_same_v<T, StemExportData>) {
                one(RefField::stem_export_instrument, d.instrument);
                for (auto& g : d.groups) {
                    for (auto& c : g.components) {
                        one(RefField::stem_export_component, c);
                    }
                }
            } else if constexpr (std::is_same_v<T, ArticulationPlaybackData>) {
                one(RefField::articulation_playback_instrument, d.instrument);
            }
    };
    visit_data(
        [&](auto& d) {
            using T = std::remove_cvref_t<decltype(d)>;
            if constexpr (std::is_same_v<T, JubelleData>) {
                visit_data(inner, content_of(d));
            } else if constexpr (std::is_same_v<T, AttachmentData>) {
                list(RefField::attachment_layouts, d.layout_scope.layouts);
            } else if constexpr (std::is_same_v<T, SpannerData>) {
                list(RefField::spanner_layouts, d.layout_scope.layouts);
            }
        },
        data);
}

// Calls f(field, target) for every non-null reference of the data (see
// visit_jubelle_refs), in field order.
template <class F>
void for_each_jubelle_ref(const DataRef& data, F&& f) {
    visit_jubelle_refs(
        data,
        [&](RefField field, const Id& id) {
            if (id.is_valid()) {
                f(field, id);
            }
        },
        [&](RefField field, const std::vector<Id>& ids) {
            for (Id id : ids) {
                if (id.is_valid()) {
                    f(field, id);
                }
            }
        });
}

// Removes what lost its reference after a rewrite (single fields set to
// none): correspondence follower IDs, entries without a leader or without
// followers, own marks, generation targets, stem-group components and
// groups left empty. Nothing for other data.
void tidy_jubelle_refs(ObjectData& data);

// Rewrites every reference of the data (see visit_jubelle_refs): f(field,
// target) returns the new target, or std::nullopt to drop it; then tidies
// (tidy_jubelle_refs). Lists stay sorted sets without duplicates.
template <class F>
void rewrite_jubelle_refs(ObjectData& data, F&& f) {
    bool touched = false;
    visit_jubelle_refs(
        data,
        [&](RefField field, Id& ref) {
            if (ref.is_valid()) {
                ref = f(field, ref).value_or(Id());
                touched = true;
            }
        },
        [&](RefField field, std::vector<Id>& refs) {
            std::vector<Id> kept;
            for (Id r : refs) {
                if (auto n = f(field, r)) {
                    kept.push_back(*n);
                }
                touched = true;
            }
            std::sort(kept.begin(), kept.end());
            kept.erase(std::unique(kept.begin(), kept.end()), kept.end());
            refs = std::move(kept);
        });
    if (touched) {
        tidy_jubelle_refs(data);
    }
}

// A field's value as a PropertyValue (inside JubelleValue for the new
// value types).
template <class F>
PropertyValue to_property_value(const F& field) {
    if constexpr (is_optional_box<F>::value) { // T-M01-13: held out of line
        return PropertyValue(std::in_place_type<typename field_value<F>::type>, field.to_optional());
    } else if constexpr (is_property_value_type<F>) {
        return PropertyValue(std::in_place_type<F>, field);
    } else {
        return PropertyValue(std::in_place_type<JubelleValue>, field);
    }
}

// Whether field may point to an object of kind beyond its declared target
// (ref_target_accepts, references.h).
bool jubelle_ref_accepts(RefField field, ObjectKind kind) noexcept;

// True for the data of the object kinds of T-M01-06g.
bool is_jubelle(const DataRef& data) noexcept;
// True for data holding references visited by visit_jubelle_refs (the
// T-M01-06g kinds, attachments and spanners).
bool has_jubelle_refs(const DataRef& data) noexcept;

// The nullify policies of the referrer `referrer` for the objects in
// `gone` (T-M01-06g kinds, and the explicit layout sets of attachments and
// spanners): the Set primitives that remove the gone entries, and whether
// the referrer must be deleted instead (a `cascade` field names a gone
// object, a generation record whose melody staff is gone).
struct JubelleNullifyPlan {
    std::vector<SetPrimitive> sets;
    bool delete_referrer = false;
};
core::Result<JubelleNullifyPlan> jubelle_nullify(const Score& s, Id referrer,
                                                 const std::set<Id>& gone);

// --- Linked-passage group repair (SPEC-141-R-15) -------------------------------------------

// Whether id is a live linked passage.
bool is_link_passage(const Score& s, Id id) noexcept;
// The group owning a follower or a passage (directly or through its
// follower), or none.
Id link_group_of(const Score& s, Id id) noexcept;

// The primitives that remove the passage `passage` (cascaded from its
// staff, clipped away by bar deletion, or deleted by a command):
// - a follower's passage: the follower (link record) is deleted;
// - the leader passage: the first remaining follower in score order is
//   promoted (its passage moves to the leader slot; its own and guessed
//   marks go with the deleted follower record); the other followers'
//   correspondence, defined against the old leader, is cleared
//   [confirm] (rebuilding it by the link-time rule is SPEC-021-R-176's, the
//   editing layer's); their pitch relations are kept (R-15 item 3);
// - a group left without followers is deleted (R-15 item 2).
core::Result<std::vector<Primitive>> plan_passage_removal(const Score& s, Id passage);

// The primitives that delete every live group among `groups` that has no
// follower left (R-15 item 2).
core::Result<std::vector<Primitive>> plan_empty_link_groups(const Score& s,
                                                            const std::set<Id>& groups);

// Calls f(Anchor&) for every anchor of the data of a T-M01-06g kind (a
// passage's start and end, a timeline marker's position, a dismissal's
// position, a generation record's ranges). Nothing for other data.
template <class F>
void for_each_jubelle_anchor(ObjectData& data, F&& f) {
    if (auto* p = jubelle_if<LinkPassageData>(data)) {
        f(p->start);
        f(p->end);
    } else if (auto* m = jubelle_if<TimelineMarkerData>(data)) {
        f(m->position);
    } else if (auto* d = jubelle_if<DismissalData>(data)) {
        if (d->position) {
            f(*d->position);
        }
    } else if (auto* g = jubelle_if<GenerationRecordData>(data)) {
        f(g->melody.start);
        f(g->melody.end);
        for (GenerationRange& t : g->targets) {
            f(t.start);
            f(t.end);
        }
    }
}

// Whether a pasted object of a T-M01-06g kind (after its references were
// rewritten) may be pasted: false for a passage without its staff (copy
// policy drop, SPEC-141-R-08), a dismissal without elements, a generation
// record without its melody staff, a playback setup, stem-export setup or
// engraving rule that lost the instrument or group its scope needs, and an
// instrument-level articulation-playback record without its instrument.
// True for other data.
bool jubelle_pastable(const DataRef& original, const DataRef& rewritten) noexcept;

// --- Bar deletion (SPEC-001-R-162) -------------------------------------------------------------

// The Jubelle-specific data of `flow` when the bars at `deleted` (indices of
// `map`) are deleted:
// - linked passages are clipped to their surviving bars in normal form
//   (SPEC-141-R-08 `clip`, R-09); a passage with nothing left is removed
//   with group repair (plan_passage_removal);
// - timeline markers (point anchors, R-162 item 3) move to the start of the
//   first surviving bar after the run, else to the end of the flow; one
//   already at that position makes the moved one deleted [confirm] (Q-10);
// - generation records' ranges are clipped; a target range with nothing
//   left is removed; a record whose melody range has nothing left is
//   deleted [confirm];
// - dismissals whose Position lies in a deleted bar are deleted [confirm]
//   (their finding was about deleted music).
core::Result<std::vector<Primitive>>
plan_jubelle_in_deleted_bars(const Score& s, Id flow, const BarMap& map,
                             const std::set<std::size_t>& deleted);

// --- Value checks (SPEC-001 section 5.15; organisation.cpp's check_object_values) ------------

// The value checks of each T-M01-06g kind (check_extended_values(const
// JubelleData&), time/extension_internal.h, dispatches to these).
core::Result<void> check_jubelle_values(const LinkGroupData& d);
core::Result<void> check_jubelle_values(const LinkPassageData& d);
core::Result<void> check_jubelle_values(const LinkFollowerData& d);
core::Result<void> check_jubelle_values(const TimelineMarkerData& d);
core::Result<void> check_jubelle_values(const DismissalData& d);
core::Result<void> check_jubelle_values(const StyleData& d);
core::Result<void> check_jubelle_values(const EngravingRuleData& d);
core::Result<void> check_jubelle_values(const AppliedStyleData& d);
core::Result<void> check_jubelle_values(const GenerationRecordData& d);
core::Result<void> check_jubelle_values(const PlaybackSetupData& d);
core::Result<void> check_jubelle_values(const StemExportData& d);
core::Result<void> check_jubelle_values(const ArticulationPlaybackData& d);

core::Result<void> check_font_records(const std::vector<FontRecord>& records);

// --- Canonical text (SPEC-001-R-208) ---------------------------------------------------------

// The canonical text of a JubelleValue (each of its types, below).
void print_jubelle_value(std::string& out, const JubelleValue& v);
void print_jubelle_value(std::string& out, const CategorySet& v);
void print_jubelle_value(std::string& out, const std::vector<std::int64_t>& v);
void print_jubelle_value(std::string& out, const std::optional<CategorySet>& v);
void print_jubelle_value(std::string& out, const PitchRelation& v);
void print_jubelle_value(std::string& out, const std::vector<CorrespondenceEntry>& v);
void print_jubelle_value(std::string& out, const std::vector<OwnMark>& v);
void print_jubelle_value(std::string& out, const StyleSettings& v);
void print_jubelle_value(std::string& out, const RuleScope& v);
void print_jubelle_value(std::string& out, const StyleValue& v);
void print_jubelle_value(std::string& out, const GenerationRange& v);
void print_jubelle_value(std::string& out, const std::vector<GenerationRange>& v);
void print_jubelle_value(std::string& out, const SoundSource& v);
void print_jubelle_value(std::string& out, const std::optional<PluginState>& v);
void print_jubelle_value(std::string& out, const MixerState& v);
void print_jubelle_value(std::string& out, const std::vector<StemGroup>& v);
void print_jubelle_value(std::string& out, const std::vector<ArticulationOverrideBlock>& v);
void print_jubelle_value(std::string& out, const std::vector<DynamicLevel>& v);
void print_font_record(std::string& out, const FontRecord& r);

// --- Invariant checks -------------------------------------------------------------------------

// The invariant checks of T-M01-06g (SPEC-001-INV-047 with SPEC-141-INV-01
// to INV-07, INV-049, INV-009 and INV-013 for these objects, and the rules
// R-112 (one style override per layout), R-134, R-139, R-141, R-142, R-143,
// R-145, R-152, R-153), given the bar maps and content index of the time
// and content checks; called from the registered checker of T-M01-06c
// (src/model/events/checks.cpp), whose labels list them.
core::Result<void> check_jubelle(const Score& s, const std::map<Id, BarMap>& maps,
                                 const ContentIndex& index, std::vector<Violation>& out);

} // namespace jubelle::model::detail
