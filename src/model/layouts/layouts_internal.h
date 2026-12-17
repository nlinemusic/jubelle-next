// jubelle_model (T-M01-06f): the entry points that the organisation, time,
// event and attachment code of earlier tasks calls for layouts (SPEC-001
// section 5.13) and condensing data (5.14), and for the text-style and
// chord-convention references of attachments (R-073, R-078): reference
// visiting and rewriting, the nullify policies, pasting, the bar-deletion
// rules (R-119, R-162), the canonical text of the property values and the
// invariant checks. Internal header, not installed.
#pragma once

#include "jubelle/core/result.h"
#include "jubelle/model/events.h"
#include "jubelle/model/primitive.h"
#include "jubelle/model/references.h"
#include "jubelle/model/time.h"
#include "jubelle/model/validate.h"

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <type_traits>
#include <vector>

namespace jubelle::model::detail {

// --- References -----------------------------------------------------------------------------

// Calls one(field, Id&) for every single reference and list(field,
// std::vector<Id>&) for every reference list held by the data of a
// T-M01-06f kind, and one(...) for the text-style references of runs and the
// convention reference of chord symbols in attachments. Nothing for other
// data. `Data` is ObjectData or const ObjectData.
template <class Data, class One, class List>
void visit_layout_refs(Data& data, One&& one, List&& list) {
    auto runs = [&](RefField field, auto& rs) {
        for (auto& r : rs) {
            one(field, r.style);
        }
    };
    auto tmpl = [&](auto& t) {
        runs(RefField::layout_template_style, t.header_left);
        runs(RefField::layout_template_style, t.header_centre);
        runs(RefField::layout_template_style, t.header_right);
        runs(RefField::layout_template_style, t.footer_left);
        runs(RefField::layout_template_style, t.footer_centre);
        runs(RefField::layout_template_style, t.footer_right);
    };
    std::visit(
        [&](auto& d) {
            using T = std::remove_cvref_t<decltype(d)>;
            if constexpr (std::is_same_v<T, LayoutData>) {
                list(d.kind == LayoutKind::part ? RefField::layout_part_player
                                                : RefField::layout_players,
                     d.players);
                list(RefField::layout_hidden_flows, d.hidden_flows);
                list(RefField::layout_new_page_flows, d.new_page_flows);
                list(RefField::layout_system_item_players, d.system_item_players);
                tmpl(d.page_templates.first);
                tmpl(d.page_templates.odd);
                tmpl(d.page_templates.even);
            } else if constexpr (std::is_same_v<T, LayoutMarkData>) {
                std::visit(
                    [&](auto& c) {
                        using C = std::remove_cvref_t<decltype(c)>;
                        if constexpr (std::is_same_v<C, LayoutBreak> ||
                                      std::is_same_v<C, WidthFactor> ||
                                      std::is_same_v<C, MultiBarRestBreak>) {
                            one(RefField::mark_bar, c.bar);
                        } else if constexpr (std::is_same_v<C, StaffSpacer> ||
                                             std::is_same_v<C, SystemVisibilityOverride>) {
                            one(RefField::mark_bar, c.bar);
                            one(RefField::mark_staff, c.staff);
                        } else if constexpr (std::is_same_v<C, StaffVisibilityRange>) {
                            one(RefField::mark_bar, c.start);
                            one(RefField::mark_end_bar, c.end);
                            one(RefField::mark_staff, c.staff);
                        } else {
                            one(RefField::mark_bar, c.start);
                            one(RefField::mark_end_bar, c.end);
                        }
                    },
                    d.content);
            } else if constexpr (std::is_same_v<T, StaffOverrideData>) {
                one(RefField::staff_override_staff, d.staff);
            } else if constexpr (std::is_same_v<T, ElementOverrideData>) {
                one(RefField::override_element, d.target.element);
            } else if constexpr (std::is_same_v<T, FrameData>) {
                one(RefField::frame_bar, d.placement.bar);
                one(RefField::frame_flow, d.placement.flow);
            } else if constexpr (std::is_same_v<T, FrameItemData>) {
                if (auto* text = std::get_if<FrameText>(&d.content)) {
                    runs(RefField::frame_item_style, text->runs);
                }
            } else if constexpr (std::is_same_v<T, CondensingGroupData>) {
                list(RefField::condensing_group_players, d.players);
            } else if constexpr (std::is_same_v<T, CondensingChangeData>) {
                one(RefField::condensing_change_group, d.group);
                list(RefField::condensing_change_players, d.players);
            } else if constexpr (std::is_same_v<T, AttachmentData>) {
                if (auto* text = std::get_if<Text>(&d.content)) {
                    runs(RefField::run_style, text->runs);
                } else if (auto* technique = std::get_if<PlayingTechnique>(&d.content)) {
                    runs(RefField::run_style, technique->display);
                } else if (auto* lyric = std::get_if<LyricSyllable>(&d.content)) {
                    runs(RefField::run_style, lyric->text);
                } else if (auto* chord = std::get_if<ChordSymbol>(&d.content)) {
                    one(RefField::chord_convention, chord->convention);
                }
            }
        },
        data);
}

// Calls f(field, target) for every non-null reference of the data (see
// visit_layout_refs), in field order.
template <class F>
void for_each_layout_ref(const ObjectData& data, F&& f) {
    visit_layout_refs(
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

// Whether a reference list keeps its order (the players shown by a layout,
// a group's players) or is a set sorted by ID.
inline bool ordered_list(RefField field) noexcept {
    return field == RefField::layout_players || field == RefField::layout_part_player ||
           field == RefField::condensing_group_players;
}

// Rewrites every reference of the data (see visit_layout_refs): f(field,
// target) returns the new target, or std::nullopt to drop it (single fields
// become none; list entries are removed; sets stay sorted and ordered lists
// keep their order, without duplicates). Nothing for other data.
template <class F>
void rewrite_layout_refs(ObjectData& data, F&& f) {
    visit_layout_refs(
        data,
        [&](RefField field, Id& ref) {
            if (ref.is_valid()) {
                ref = f(field, ref).value_or(Id());
            }
        },
        [&](RefField field, std::vector<Id>& refs) {
            std::vector<Id> kept;
            for (Id r : refs) {
                if (auto n = f(field, r)) {
                    if (std::find(kept.begin(), kept.end(), *n) == kept.end()) {
                        kept.push_back(*n);
                    }
                }
            }
            if (!ordered_list(field)) {
                std::sort(kept.begin(), kept.end());
            }
            refs = std::move(kept);
        });
}

// True for the data of the object kinds of T-M01-06f.
bool is_layout(const ObjectData& data) noexcept;

// The nullify policies of the T-M01-06f referrer `referrer` for objects in
// `gone`: the Set primitives that remove the gone entries from its lists,
// and whether the referrer must be deleted instead (a condensing group left
// with fewer than 2 players, a condensing change left with no player).
struct LayoutNullifyPlan {
    std::vector<SetPrimitive> sets;
    bool delete_referrer = false;
};
core::Result<LayoutNullifyPlan> layout_nullify(const Score& s, Id referrer,
                                               const std::set<Id>& gone);

// Calls f(Anchor&) for a condensing change's position and end (the anchors
// that anchor_of, time/extension_internal.h, does not return). Nothing for
// other data.
template <class F>
void for_each_layout_anchor(ObjectData& data, F&& f) {
    if (auto* c = std::get_if<CondensingChangeData>(&data)) {
        f(c->position);
        if (c->end) {
            f(*c->end);
        }
    }
}

// Whether a pasted object of a T-M01-06f kind (after its references were
// rewritten) may be pasted: false for a part layout without its player, a
// layout mark, staff override, element override or frame that lost a
// reference it needs, a condensing group left with fewer than 2 players and
// a change left with neither group nor player [confirm]. True for other
// data.
bool layout_pastable(const ObjectData& rewritten) noexcept;

// --- Bar deletion (SPEC-001-R-119, R-162) ----------------------------------------------------

// The layout data of every layout when the bars at `deleted` (indices of
// `map`) of `flow` are deleted:
// - breaks and multi-bar-rest breaks after a deleted bar move to the first
//   surviving bar after the run, else to the flow's last surviving bar
//   [confirm] ("the end of the flow"); one of the same kind already there
//   makes the moved one deleted (R-162 item 3);
// - system locks, keep-together, bars-per-system and staff visibility
//   ranges are clipped to their surviving bars, or deleted when none
//   survives (R-119 `clip`);
// - frames before a deleted bar move before the first surviving bar after
//   the run, else after the flow's end [confirm];
// - condensing changes: ranges (with an end) are clipped (start to the
//   start of the first surviving bar after its run, end to the end of the
//   last surviving bar before its run; deleted when nothing remains), point
//   changes move to the start of the first surviving bar after the run, else
//   to the end of the flow; one of the same layout and target already there
//   makes the moved one deleted (R-162 items 2 and 3) [confirm].
// Width factors, system visibility overrides and spacers in deleted bars are
// deleted with the bar (mark_bar: cascade).
core::Result<std::vector<Primitive>>
plan_layouts_in_deleted_bars(const Score& s, Id flow, const BarMap& map,
                             const std::set<std::size_t>& deleted);

// --- Canonical text (SPEC-001-R-208) ---------------------------------------------------------

// The property value types of T-M01-06f that are not enumerations.
template <class T>
inline constexpr bool is_layout_value =
    std::is_same_v<T, PageSetup> || std::is_same_v<T, InstrumentNameSettings> ||
    std::is_same_v<T, PageTemplates> || std::is_same_v<T, LayoutMarkContent> ||
    std::is_same_v<T, StaffOverrideValues> || std::is_same_v<T, OverrideTarget> ||
    std::is_same_v<T, OverrideValues> || std::is_same_v<T, FramePlacement> ||
    std::is_same_v<T, FrameSize> || std::is_same_v<T, FrameItemContent> ||
    std::is_same_v<T, FrameItemPlacement> || std::is_same_v<T, CondensingOptions> ||
    std::is_same_v<T, CondensingOptionOverrides>;

void print_layout_value(std::string& out, const PageSetup& v);
void print_layout_value(std::string& out, const InstrumentNameSettings& v);
void print_layout_value(std::string& out, const PageTemplates& v);
void print_layout_value(std::string& out, const LayoutMarkContent& v);
void print_layout_value(std::string& out, const StaffOverrideValues& v);
void print_layout_value(std::string& out, const OverrideTarget& v);
void print_layout_value(std::string& out, const OverrideValues& v);
void print_layout_value(std::string& out, const FramePlacement& v);
void print_layout_value(std::string& out, const FrameSize& v);
void print_layout_value(std::string& out, const FrameItemContent& v);
void print_layout_value(std::string& out, const FrameItemPlacement& v);
void print_layout_value(std::string& out, const CondensingOptions& v);
void print_layout_value(std::string& out, const CondensingOptionOverrides& v);

// --- Invariant checks -------------------------------------------------------------------------

// The invariant checks of T-M01-06f (SPEC-001-INV-009, INV-013, INV-042
// (consistency part), INV-043, INV-044, INV-045, INV-052 and the rules
// R-112, R-117, R-118, R-120, R-121, R-123, R-124, R-126 to R-128 for the
// objects of sections 5.13 and 5.14), given the bar maps of the flows and
// the content index that the time and content checks built; called from the
// registered checker of T-M01-06c (src/model/events/checks.cpp), whose
// labels list them.
core::Result<void> check_layouts(const Score& s, const std::map<Id, BarMap>& maps,
                                 const ContentIndex& index, std::vector<Violation>& out);

// The layout presence checks (SPEC-001-INV-042: exactly one full-score
// layout and exactly one part layout per player; SPEC-001-R-112: the full
// score shows every player), run by find_document_violations (validate.h)
// only.
core::Result<void> check_layout_presence(const Score& s, std::vector<Violation>& out);

} // namespace jubelle::model::detail
