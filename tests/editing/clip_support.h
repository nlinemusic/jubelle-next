// Test support for copy, cut and paste (T-M02-06): a session with every
// editing command (note input, Regroup rhythms, section 9 and section 10)
// and a clipboard, through the pipeline with the section 10 stages, and
// documents with several instruments (transposing, percussion).
#pragma once

#include "edit_support.h"

#include "jubelle/editing/clipboard.h"

#include <algorithm>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace ctest {

using namespace etest;
namespace cl = jubelle::editing::clip;

struct ClipSession {
    std::unique_ptr<Run> run;
    CommandRegistry registry;
    std::unique_ptr<Pipeline> pipeline;
    cl::Clipboard clipboard;
    InputState input;
    Selection selection;
    std::map<std::string, std::string> prefs;
    std::vector<std::string> messages;
    CommandFailure last_failure;
    std::shared_ptr<const ChangeSet> last_change;
    std::optional<PartialReport> last_partial;

    explicit ClipSession(const Score& s) {
        run = std::make_unique<Run>(s);
        require(static_cast<bool>(in::register_commands(registry)), "register input");
        require(static_cast<bool>(registry.add(rh::regroup_command())), "regroup");
        require(static_cast<bool>(ed::register_commands(registry)), "register edit");
        require(static_cast<bool>(cl::register_commands(registry, clipboard)), "register clip");
        pipeline = std::make_unique<Pipeline>(registry, *run->editor, cl::stages());
    }
    ~ClipSession() { pipeline.reset(); }

    Score score() { return run->score(); }

    bool after(jubelle::core::Result<RunResult, CommandFailure> r) {
        messages.clear();
        last_change.reset();
        last_partial.reset();
        if (!r) {
            last_failure = r.error();
            return false;
        }
        input = r->input;
        selection = in::remap(r->selection, score());
        last_change = r->commit.change;
        last_partial = r->partial;
        for (const auto& m : r->messages) messages.push_back(m.key);
        return true;
    }
    bool cmd(const std::string& id, std::map<std::string, std::string> params = {}) {
        return after(pipeline->run(id, selection, input, std::move(params), prefs));
    }
    // Copy of the current selection onto the clipboard.
    bool copy(const cl::Filter& f = cl::Filter::defaults()) {
        auto frag = cl::copy(score(), selection, f);
        if (!frag) {
            last_failure = frag.error();
            return false;
        }
        clipboard.set(std::make_shared<const cl::Fragment>(std::move(frag).value()));
        return true;
    }
    bool cut(std::map<std::string, std::string> params = {}) {
        return after(cl::cut(*pipeline, clipboard, score(), selection, input, std::move(params), prefs));
    }
    bool has_message(const std::string& key) const {
        return std::find(messages.begin(), messages.end(), key) != messages.end();
    }
};

// A document with one player per instrument description: "piano" (one
// staff), "trumpet" (B-flat: concert = written - M2), "alto" (E-flat: concert
// = written - M6), "drums" (a percussion staff with a kit).
struct Multi {
    Doc d;                     // d.staves: every staff in order; d.player/instrument: the first
    std::vector<Id> players, instruments;
    Id kit;
};

inline Multi multi(const std::string& meter_text, int bars, const std::vector<std::string>& kinds) {
    Multi m;
    m.d = doc(meter_text, bars, 1);
    Score& score = m.d.score;
    auto allocate = [&](std::uint64_t n) {
        const Id first = Id::from_value(score.allocator().next_value());
        apply_all_to(score, {AllocateIdsPrimitive{n}});
        return first;
    };
    m.players.push_back(m.d.player);
    m.instruments.push_back(m.d.instrument);
    auto transposition = [&](Id instrument, std::int64_t steps, std::int64_t semitones) {
        apply_all_to(score, {make_set(score, instrument, Property::instrument_transposition, SpelledInterval::make(steps, R(semitones))).value()});
    };
    for (std::size_t k = 0; k < kinds.size(); ++k) {
        const std::string& kind = kinds[k];
        Id instrument, staff, player;
        if (k == 0) {
            instrument = m.d.instrument;
            staff = m.d.staves.front();
            player = m.d.player;
        } else {
            player = allocate(3);
            instrument = Id::from_value(player.value() + 1);
            staff = Id::from_value(player.value() + 2);
            PlayerData pd;
            pd.name_full = kind;
            pd.name_short = kind;
            pd.instruments = {instrument};
            InstrumentData id;
            id.type_id = "test." + kind;
            id.name_full = kind;
            id.name_short = kind;
            id.staves = {staff};
            Subtree tree{{player, Id(), Slot::score_players, pd}, {instrument, player, Slot::player_instruments, id},
                         {staff, instrument, Slot::instrument_staves, StaffData{}}};
            apply_all_to(score, {CreatePrimitive{Id(), Slot::score_players, score.children(Id(), Slot::score_players).size(), tree}});
            // Taking part in the flow, holding its instrument, with a timeline.
            auto flow = score.find(m.d.flow)->get<FlowData>();
            flow.players.push_back(player);
            std::sort(flow.players.begin(), flow.players.end());
            apply_all_to(score, {make_set(score, m.d.flow, Property::flow_players, flow.players).value()});
            const Id ch = allocate(1);
            InstrumentChangeData holding;
            holding.player = player;
            holding.instrument = instrument;
            holding.position = Anchor{m.d.bars.front(), Rational(), 0};
            apply_all_to(score, {CreatePrimitive{m.d.flow, Slot::flow_instrument_changes,
                                                 score.children(m.d.flow, Slot::flow_instrument_changes).size(),
                                                 {{ch, m.d.flow, Slot::flow_instrument_changes, holding}}}});
            const Id tl = allocate(1);
            StaffTimelineData timeline;
            timeline.staff = staff;
            apply_all_to(score, {CreatePrimitive{m.d.flow, Slot::flow_staff_timelines, score.children(m.d.flow, Slot::flow_staff_timelines).size(),
                                                 {{tl, m.d.flow, Slot::flow_staff_timelines, timeline}}}});
            auto part = plan_create_layout(score, LayoutKind::part, kind, {player});
            require(static_cast<bool>(part), "part layout");
            apply_all_to(score, part->primitives);
            for (Id l : score.children(Id(), Slot::score_layouts)) {
                const auto& ld = score.find(l)->get<LayoutData>();
                if (ld.kind != LayoutKind::full_score) continue;
                std::vector<Id> players = ld.players;
                players.push_back(player);
                apply_all_to(score, {make_set(score, l, Property::layout_players, players).value()});
            }
            m.d.staves.push_back(staff);
            m.d.timelines.push_back(tl);
            m.players.push_back(player);
            m.instruments.push_back(instrument);
        }
        if (kind == "trumpet") transposition(instrument, -1, -2);
        if (kind == "alto") transposition(instrument, -5, -9);
        if (kind == "drums") {
            m.kit = Id::from_value(score.allocator().next_value());
            apply_all_to(score, {AllocateIdsPrimitive{3}});
            DrumKitData kd;
            const Id snare = Id::from_value(m.kit.value() + 1), kick = Id::from_value(m.kit.value() + 2);
            kd.components = {snare, kick};
            DrumComponentData sn;
            sn.name = "Snare";
            sn.short_name = "Sn";
            sn.staff_position = 1;
            DrumComponentData kc;
            kc.name = "Kick";
            kc.short_name = "K";
            kc.staff_position = -4;
            Subtree tree{{m.kit, Id(), Slot::score_drum_kits, kd}, {snare, m.kit, Slot::kit_components, sn}, {kick, m.kit, Slot::kit_components, kc}};
            apply_all_to(score, {CreatePrimitive{Id(), Slot::score_drum_kits, score.children(Id(), Slot::score_drum_kits).size(), tree}});
            apply_all_to(score, {make_set(score, instrument, Property::instrument_drum_kit, m.kit).value()});
            StaffTypeSpec spec;
            spec.kind = StaffKind::percussion;
            apply_all_to(score, {make_set(score, staff, Property::staff_type, spec).value()});
        }
    }
    must_be_valid(score);
    return m;
}

// The kinds of primitive in a change set (SPEC-021-R-201).
inline std::set<std::string> primitive_kinds(const ChangeSet& c) {
    std::set<std::string> out;
    for (const Primitive& p : c.primitives) {
        static const char* names[] = {"Create", "Delete", "Set", "Move", "AllocateIds", "ReplaceItems"};
        out.insert(names[p.index()]);
    }
    return out;
}

// Undo and redo restore exactly; the incremental validator agrees with the
// full one; IDs are never deleted and re-created (R-231).
inline std::string check_step(ClipSession& s, const Score& before) {
    const Score after = s.score();
    auto v = find_document_violations(after);
    if (!v) return "validator failed";
    if (!v->empty()) return std::string("invalid: ") + std::string(v->front().invariant.view()) + " " + std::string(v->front().what.view());
    if (!s.last_change) return "no change";
    if (auto m = check_moves(before, after, *s.last_change); !m.empty()) return m;
    if (auto i = check_incremental(before, after, *s.last_change); !i.empty()) return i;
    const std::string b = Harness::dump_of(before), a = Harness::dump_of(after);
    if (!s.run->editor->undo()) return "undo failed";
    if (Harness::dump_of(s.score()) != b) return "undo not exact";
    if (!s.run->editor->redo()) return "redo failed";
    if (Harness::dump_of(s.score()) != a) return "redo not exact";
    return {};
}

// Markings built directly in a document (the spanner and text commands are
// later tasks').
inline Id fresh_id(Score& score) {
    const Id id = Id::from_value(score.allocator().next_value());
    apply_all_to(score, {AllocateIdsPrimitive{1}});
    return id;
}
inline Id add_slur(Doc& d, Id from_note, Id to_note) {
    SpannerData sd;
    sd.content = Slur{};
    sd.scope = SpannerScope::instrument;
    sd.ends.kind = AnchorKind::note;
    sd.ends.start.element = from_note;
    sd.ends.end.element = to_note;
    const Id id = fresh_id(d.score);
    apply_all_to(d.score, {CreatePrimitive{d.flow, Slot::flow_spanners, d.score.children(d.flow, Slot::flow_spanners).size(), {{id, d.flow, Slot::flow_spanners, sd}}}});
    return id;
}
inline Id add_hairpin(Doc& d, std::size_t staff, std::size_t b0, Rational o0, std::size_t b1, Rational o1) {
    SpannerData sd;
    sd.content = Hairpin{};
    sd.scope = SpannerScope::staff;
    sd.staff = d.staves[staff];
    sd.ends.kind = AnchorKind::time;
    sd.ends.start.position = Anchor{d.bars[b0], o0, 0};
    sd.ends.end.position = Anchor{d.bars[b1], o1, 0};
    const Id id = fresh_id(d.score);
    apply_all_to(d.score, {CreatePrimitive{d.flow, Slot::flow_spanners, d.score.children(d.flow, Slot::flow_spanners).size(), {{id, d.flow, Slot::flow_spanners, sd}}}});
    return id;
}
inline Id add_staff_item(Doc& d, std::size_t staff, std::size_t bar, Rational offset, AttachmentContent content) {
    AttachmentData ad;
    ad.content = std::move(content);
    ad.position = Anchor{d.bars[bar], offset, 0};
    const Id id = fresh_id(d.score);
    const Id tl = d.timelines[staff];
    apply_all_to(d.score, {CreatePrimitive{tl, Slot::timeline_attachments, d.score.children(tl, Slot::timeline_attachments).size(), {{id, tl, Slot::timeline_attachments, ad}}}});
    return id;
}
inline AttachmentContent staff_text(const std::string& text) {
    Text t;
    TextRun r;
    r.value = text;
    t.runs = {r};
    return Boxed<Text>(t);
}
inline AttachmentContent dynamic(DynamicKind k) {
    Dynamic dy;
    dy.kind = k;
    return Boxed<Dynamic>(dy);
}
inline std::vector<Id> spanners(const Doc& d, const Score& s) {
    const auto list = s.children(d.flow, Slot::flow_spanners);
    return {list.begin(), list.end()};
}

} // namespace ctest
