// Test support for the Jubelle-specific records (T-M01-06g): builds linked
// passages, markers, dismissals, styles, rules and playback records through
// the primitives, on top of the layout support of T-M01-06f
// (tests/model/layouts/layout_support.h, used unchanged).
#pragma once

#include "../layouts/layout_support.h"
#include "jubelle/model/jubelle.h"

#include <optional>
#include <string>
#include <vector>

namespace jm_test {

inline LinkPassageData passage_data(Id staff, Anchor start, Anchor end,
                                    std::vector<std::int64_t> voices = {1}) {
    LinkPassageData p;
    p.staff = staff;
    p.voices = std::move(voices);
    p.start = start;
    p.end = end;
    return p;
}

// A LayoutDoc with helpers for the objects of T-M01-06g.
class JubelleDoc : public LayoutDoc {
public:
    JubelleDoc() = default;
    explicit JubelleDoc(Score s) : LayoutDoc(std::move(s)) {}

    // The Create of a group with its leader passage and one follower per
    // passage in `followers` (the whole subtree; IDs allocated first).
    CreatePrimitive link_primitive(Id flow, LinkPassageData leader,
                                   std::vector<LinkPassageData> followers,
                                   LinkFollowerData follower = {}) {
        const std::uint64_t n = 2 + 2 * followers.size();
        const Id g = allocate(n);
        Subtree sub;
        LinkGroupData gd;
        const Id lp = next(g, 1);
        gd.leader = {lp};
        for (std::size_t i = 0; i < followers.size(); ++i) {
            gd.followers.push_back(next(g, 2 + 2 * i));
        }
        const std::size_t at = score.children(flow, Slot::flow_link_groups).size();
        sub.push_back(Object{g, flow, Slot::flow_link_groups, gd});
        sub.push_back(Object{lp, g, Slot::link_group_leader, std::move(leader)});
        for (std::size_t i = 0; i < followers.size(); ++i) {
            const Id f = next(g, 2 + 2 * i);
            const Id fp = next(g, 3 + 2 * i);
            LinkFollowerData fd = follower;
            fd.passage = {fp};
            sub.push_back(Object{f, g, Slot::link_group_followers, fd});
            sub.push_back(Object{fp, f, Slot::link_follower_passage, std::move(followers[i])});
        }
        return CreatePrimitive{flow, Slot::flow_link_groups, at, std::move(sub)};
    }
    // Creates such a group; its ID.
    Id link(Id flow, LinkPassageData leader, std::vector<LinkPassageData> followers,
            LinkFollowerData follower = {}) {
        CreatePrimitive c = link_primitive(flow, std::move(leader), std::move(followers), follower);
        const Id g = c.subtree.front().id;
        apply(std::move(c));
        return g;
    }
    // The data of an object (T-M01-06g kinds through JubelleData).
    template <class T>
    const T& get(Id id) const {
        if constexpr (is_jubelle_kind_data<T>) {
            return jubelle_get<T>(score.find(id)->data);
        } else {
            return StructDoc::get<T>(id);
        }
    }
    Id leader_of(Id group) const { return score.children(group, Slot::link_group_leader).front(); }
    std::vector<Id> followers_of(Id group) const {
        auto c = score.children(group, Slot::link_group_followers);
        return std::vector<Id>(c.begin(), c.end());
    }
    Id passage_of(Id follower) const {
        return score.children(follower, Slot::link_follower_passage).front();
    }
    Id root(Slot slot, ObjectData data) { return add(Id(), slot, std::move(data)); }
    Id style(StyleSettings settings, Id layout = Id()) {
        return layout.is_valid() ? add(layout, Slot::layout_style, StyleData{std::move(settings)})
                                 : root(Slot::score_style, StyleData{std::move(settings)});
    }
};

// LayoutFixture's score (Flute; Piano with two staves; one flow of four 4/4
// bars; full score and parts): valid under the document validator.
struct JubelleFixture {
    JubelleDoc d;
    Id flute, piano, flute_inst, piano_inst, flute_staff, upper, lower, flow;
    Id full, flute_part, piano_part;

    JubelleFixture() {
        const LayoutFixture fx;
        d = JubelleDoc(fx.d.score);
        flute = fx.flute;
        piano = fx.piano;
        flute_inst = fx.flute_inst;
        piano_inst = fx.piano_inst;
        flute_staff = fx.flute_staff;
        upper = fx.upper;
        lower = fx.lower;
        flow = fx.flow;
        full = fx.full;
        flute_part = fx.flute_part;
        piano_part = fx.piano_part;
    }
    Id bar(std::size_t i) const { return d.bar(flow, i); }
    Anchor at(std::size_t bar_index, Rational offset = Rational(), std::int32_t grace = 0) const {
        return Anchor{bar(bar_index), offset, grace};
    }
    Anchor bar_end(std::size_t bar_index) const { return Anchor{bar(bar_index), rat(1), 0}; }
    // Four quarter notes (C5 D5 E5 F5) in a bar of a staff; the events.
    std::vector<Id> quarters(Id staff, std::size_t bar_index, std::int64_t voice = 1) {
        return d.fill(flow, staff, bar(bar_index),
                      {chord(nv(quarter), {pitch(Letter::C, 0, 5)}),
                       chord(nv(quarter), {pitch(Letter::D, 0, 5)}),
                       chord(nv(quarter), {pitch(Letter::E, 0, 5)}),
                       chord(nv(quarter), {pitch(Letter::F, 0, 5)})},
                      voice);
    }
};

inline bool violates_doc(const Score& s, std::string_view inv) {
    return violates_document(s, inv);
}

} // namespace jm_test
