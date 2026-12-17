// Test support for layouts and condensing data (T-M01-06f): builds layouts,
// layout marks, overrides, frames and condensing objects through the
// primitives, on top of the structure support of T-M01-06e
// (tests/model/structure/structure_support.h, used unchanged).
#pragma once

#include "../structure/structure_support.h"
#include "jubelle/model/condensing.h"
#include "jubelle/model/layouts.h"

#include <optional>
#include <string>
#include <vector>

namespace jm_test {

// A StructDoc with helpers for the objects of T-M01-06f.
class LayoutDoc : public StructDoc {
public:
    LayoutDoc() = default;
    explicit LayoutDoc(Score s) : StructDoc(std::move(s)) {}

    // A layout with its condensing settings (plan_create_layout).
    Id layout(LayoutKind kind, std::vector<Id> players, const std::string& name = "Layout") {
        auto plan = plan_create_layout(score, kind, name, std::move(players));
        REQUIRE(plan.has_value());
        apply_plan(plan->primitives);
        return plan->layout;
    }
    Id settings_of(Id layout_id) const { return condensing_settings_of(score, layout_id); }
    Id mark(Id layout_id, LayoutMarkContent c) {
        return add(layout_id, Slot::layout_marks, LayoutMarkData{std::move(c)});
    }
    Id staff_override(Id layout_id, Id staff, StaffOverrideValues v) {
        return add(layout_id, Slot::layout_staff_overrides, StaffOverrideData{staff, std::move(v)});
    }
    Id element_override(Id layout_id, OverrideTarget t, OverrideValues v) {
        return add(layout_id, Slot::layout_element_overrides,
                   ElementOverrideData{std::move(t), std::move(v)});
    }
    Id frame(Id layout_id, FrameData f) { return add(layout_id, Slot::layout_frames, std::move(f)); }
    Id frame_item(Id frame_id, FrameItemData i) {
        return add(frame_id, Slot::frame_items, std::move(i));
    }
    Id group(Id layout_id, std::vector<Id> players) {
        return add(layout_id, Slot::layout_condensing_groups, CondensingGroupData{std::move(players)});
    }
    Id change(Id layout_id, CondensingChangeData c) {
        return add(layout_id, Slot::layout_condensing_changes, std::move(c));
    }
    const LayoutData& layout_data(Id id) const { return get<LayoutData>(id); }
    const LayoutMarkContent& mark_of(Id id) const { return get<LayoutMarkData>(id).content; }
};

inline OverrideValues offset_override(std::int64_t x, std::int64_t y) {
    OverrideValues v;
    v.offset = SpaceOffset{rat(x), rat(y)};
    return v;
}

inline FrameData text_frame(FramePosition position, Id bar, Id flow) {
    FrameData f;
    f.kind = FrameKind::text;
    f.placement = FramePlacement{position, bar, flow};
    return f;
}

inline CondensingChangeData change_data(Anchor at, std::vector<Id> players, Id group = Id(),
                                        std::optional<Anchor> end = std::nullopt,
                                        CondensingAction action = CondensingAction::condense_here) {
    CondensingChangeData c;
    c.position = at;
    c.end = end;
    c.group = group;
    c.players = std::move(players);
    std::sort(c.players.begin(), c.players.end());
    c.action = action;
    return c;
}

// True if find_document_violations reports `inv`.
inline bool violates_document(const Score& s, std::string_view inv) {
    auto v = find_document_violations(s);
    REQUIRE(v.has_value());
    for (const Violation& x : *v) {
        if (x.invariant.view() == inv) {
            return true;
        }
    }
    return false;
}

inline bool valid_document(const Score& s) {
    const bool ok = validate_document(s).has_value();
    if (!ok && std::getenv("JUBELLE_TEST_VERBOSE") != nullptr) {
        auto v = find_document_violations(s);
        for (const Violation& x : *v) {
            std::cerr << std::string(x.invariant.view()) << " #" << x.object.value() << " "
                      << std::string(x.what.view()) << "\n";
        }
    }
    return ok;
}

// StructFixture's score (Flute; Piano with two staves; one flow of four 4/4
// bars with a key and a tempo mark) with a full-score layout showing both
// players and one part layout per player: valid under the document
// validator.
struct LayoutFixture {
    LayoutDoc d;
    Id flute, piano, flute_inst, piano_inst, flute_staff, upper, lower, flow;
    Id full, flute_part, piano_part;

    LayoutFixture() {
        const StructFixture fx;
        d = LayoutDoc(fx.d.score);
        flute = fx.flute;
        piano = fx.piano;
        flute_inst = fx.flute_inst;
        piano_inst = fx.piano_inst;
        flute_staff = fx.flute_staff;
        upper = fx.upper;
        lower = fx.lower;
        flow = fx.flow;
        full = d.layout(LayoutKind::full_score, {flute, piano}, "Full score");
        flute_part = d.layout(LayoutKind::part, {flute}, "Flute");
        piano_part = d.layout(LayoutKind::part, {piano}, "Piano");
        REQUIRE(valid_document(d.score));
    }
    Id bar(std::size_t i) const { return d.bar(flow, i); }
    Anchor at(std::size_t bar_index, Rational offset = Rational(), std::int32_t grace = 0) const {
        return Anchor{bar(bar_index), offset, grace};
    }
    Anchor bar_end(std::size_t bar_index) const { return Anchor{bar(bar_index), rat(1), 0}; }
};

// The error code of a primitive that must fail, applied to a copy.
inline ErrorCode set_error(const Score& s, Id id, Property p, PropertyValue v) {
    auto set = make_set(s, id, p, std::move(v));
    REQUIRE(set.has_value());
    auto r = apply_primitive(s, *set);
    REQUIRE_FALSE(r.has_value());
    return r.error().code();
}

} // namespace jm_test
