// Editing existing music: beams (SPEC-021 section 9.9) and articulations,
// ornaments and other event markings (9.10), T-M02-05.
#include "edit_cores.h"

#include <algorithm>

namespace jubelle::editing::edit::detail {

using model::ArticulationKind;
using model::AttachmentContent;
using model::AttachmentData;

namespace {

// Principal events of the selection, in time order (grace chords as named).
std::vector<Id> ordered_events(const Score& s, Bars& bars, const Selection& sel) {
    auto events = selected_events(s, bars, sel);
    std::vector<std::pair<Rational, Id>> v;
    for (Id e : events)
        if (auto p = place_of(s, bars, e)) v.push_back({p->onset, e});
    std::stable_sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<Id> out;
    for (auto& x : v) out.push_back(x.second);
    return out;
}

} // namespace

// --- Beams (R-092) -----------------------------------------------------------------------

Out beam_set(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        Bars bars;
        bars.reset(c.snapshot);
        const std::string m = param(c, "mode");
        model::BeamMode mode;
        if (m == "begin") mode.kind = model::BeamModeKind::begin;
        else if (m == "continue") mode.kind = model::BeamModeKind::continue_beam;
        else if (m == "breakAll") mode.kind = model::BeamModeKind::break_all;
        else if (m == "breakTo") {
            mode.kind = model::BeamModeKind::break_to_level;
            std::int64_t level = 1;
            if (!param(c, "level").empty() && !param_int(c, "level", level)) return Fail(precondition());
            if (level < 1 || level > 8) return Fail(precondition());
            mode.level = level;
        } else if (m == "none") mode.kind = model::BeamModeKind::none;
        else if (m == "auto") mode.kind = model::BeamModeKind::automatic;
        else return Fail(precondition());
        const auto events = ordered_events(c.snapshot, bars, c.selection);
        if (events.empty()) return Fail(precondition(Reason::no_target));
        Score cur = c.snapshot;
        std::vector<Primitive> prims;
        for (Id e : events) push_set(cur, prims, e, model::Property::event_beam, mode);
        return proposal(c, std::move(prims), c.selection, "beam");
    });
}

Out beam_reset(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        Bars bars;
        bars.reset(c.snapshot);
        const auto events = ordered_events(c.snapshot, bars, c.selection);
        if (events.empty()) return Fail(precondition(Reason::no_target));
        Score cur = c.snapshot;
        std::vector<Primitive> prims;
        for (Id e : events) push_set(cur, prims, e, model::Property::event_beam, model::BeamMode{});
        return proposal(c, std::move(prims), c.selection, "reset-beams");
    });
}

Out beam_together(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        Bars bars;
        bars.reset(c.snapshot);
        auto events = ordered_events(c.snapshot, bars, c.selection);
        // [confirm] R-092: one voice at a time; the voice of the first event.
        if (events.size() < 2) return Fail(precondition(Reason::no_target));
        const Score& s = c.snapshot;
        auto first = place_of(s, bars, events.front());
        std::vector<Id> same;
        for (Id e : events) {
            auto p = place_of(s, bars, e);
            if (p && !p->grace && p->staff == first->staff && p->voice_number == first->voice_number) same.push_back(e);
        }
        if (same.size() < 2) return Fail(precondition(Reason::no_target));
        Score cur = s;
        std::vector<Primitive> prims;
        for (std::size_t i = 0; i < same.size(); ++i) {
            model::BeamMode mode;
            mode.kind = i == 0 ? model::BeamModeKind::begin : model::BeamModeKind::continue_beam;
            push_set(cur, prims, same[i], model::Property::event_beam, mode);
        }
        return proposal(c, std::move(prims), c.selection, "beam-together");
    });
}

Out beam_feather(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        Bars bars;
        bars.reset(c.snapshot);
        const std::string v = param(c, "style", "none");
        model::Feather f;
        if (v == "none") f = model::Feather::none;
        else if (v == "accelerando") f = model::Feather::accelerando;
        else if (v == "ritardando") f = model::Feather::ritardando;
        else return Fail(precondition());
        const auto events = ordered_events(c.snapshot, bars, c.selection);
        if (events.empty()) return Fail(precondition(Reason::no_target));
        Score cur = c.snapshot;
        std::vector<Primitive> prims;
        push_set(cur, prims, events.front(), model::Property::event_feather, f);
        return proposal(c, std::move(prims), c.selection, "feathered-beam");
    });
}

// --- Markings (R-093, R-094) --------------------------------------------------------------

namespace {

enum class HostKind : std::uint8_t { event, note, staff, tremolo };

struct Mark {
    HostKind host = HostKind::event;
    AttachmentContent content;
    unsigned groups = 0;  // exclusive groups (bits)
    bool release = false; // on the last event of a tie chain
    bool rest_ok = false;
    model::SingleTremolo tremolo;
};

constexpr unsigned g_staccato = 1, g_accent = 2, g_tenuto = 4, g_bow = 8, g_fermata = 16, g_release = 32, g_tremolo = 64;

unsigned groups_of(const AttachmentContent& c) {
    if (const auto* a = std::get_if<model::Articulation>(&c)) {
        switch (a->kind) {
        case ArticulationKind::staccato:
        case ArticulationKind::staccatissimo_wedge:
        case ArticulationKind::staccatissimo_stroke: return g_staccato;
        case ArticulationKind::portato: return g_staccato | g_tenuto;
        case ArticulationKind::tenuto: return g_tenuto;
        case ArticulationKind::accent:
        case ArticulationKind::marcato: return g_accent;
        case ArticulationKind::up_bow:
        case ArticulationKind::down_bow: return g_bow;
        case ArticulationKind::fermata_short:
        case ArticulationKind::fermata:
        case ArticulationKind::fermata_long:
        case ArticulationKind::fermata_very_long:
        case ArticulationKind::fermata_short_henze:
        case ArticulationKind::fermata_long_henze: return g_fermata;
        default: return 0;
        }
    }
    if (const auto* j = model::alt_if<model::JazzArticulation>(c))
        return j->kind == model::JazzKind::fall || j->kind == model::JazzKind::doit ? g_release : 0;
    return 0;
}

// Whether an attachment is "the same marking" as K (same kind and subkind).
bool same_mark(const AttachmentContent& a, const AttachmentContent& k) {
    if (a.index() != k.index()) return false;
    if (const auto* x = std::get_if<model::Articulation>(&a)) return x->kind == std::get<model::Articulation>(k).kind;
    if (const auto* x = model::alt_if<model::JazzArticulation>(a)) return x->kind == model::alt_get<model::JazzArticulation>(k).kind;
    if (const auto* x = model::alt_if<model::Ornament>(a)) return x->kind == model::alt_get<model::Ornament>(k).kind;
    if (const auto* x = std::get_if<model::BreathMark>(&a)) return x->kind == std::get<model::BreathMark>(k).kind;
    if (const auto* x = model::alt_if<model::Fingering>(a)) return x->finger == model::alt_get<model::Fingering>(k).finger;
    if (const auto* x = std::get_if<model::StringNumber>(&a)) return x->string == std::get<model::StringNumber>(k).string;
    return true; // arpeggios: one per host
}

std::optional<Mark> parse_mark(const std::string& kind) {
    static const std::pair<const char*, ArticulationKind> arts[] = {
        {"staccato", ArticulationKind::staccato},
        {"staccatissimo", ArticulationKind::staccatissimo_wedge},
        {"staccatissimoStroke", ArticulationKind::staccatissimo_stroke},
        {"tenuto", ArticulationKind::tenuto},
        {"portato", ArticulationKind::portato},
        {"accent", ArticulationKind::accent},
        {"marcato", ArticulationKind::marcato},
        {"stress", ArticulationKind::stress},
        {"unstress", ArticulationKind::unstress},
        {"softAccent", ArticulationKind::soft_accent},
        {"fermata", ArticulationKind::fermata},
        {"fermataShort", ArticulationKind::fermata_short},
        {"fermataLong", ArticulationKind::fermata_long},
        {"fermataVeryLong", ArticulationKind::fermata_very_long},
        {"upBow", ArticulationKind::up_bow},
        {"downBow", ArticulationKind::down_bow},
        {"open", ArticulationKind::open},
        {"stopped", ArticulationKind::stopped},
        {"snapPizzicato", ArticulationKind::snap_pizzicato},
        {"leftHandPizzicato", ArticulationKind::left_hand_pizzicato},
    };
    Mark m;
    for (const auto& [name, k] : arts)
        if (kind == name) {
            m.content = model::Articulation{k};
            m.groups = groups_of(m.content);
            const bool fermata = (m.groups & g_fermata) != 0;
            m.release = fermata;
            m.rest_ok = fermata;
            return m;
        }
    if (kind == "harmonic") {
        m.host = HostKind::note; // R-093: note-level
        m.content = model::Articulation{ArticulationKind::harmonic};
        return m;
    }
    static const std::pair<const char*, model::JazzKind> jazz[] = {
        {"fall", model::JazzKind::fall}, {"doit", model::JazzKind::doit},   {"scoop", model::JazzKind::scoop},
        {"plop", model::JazzKind::plop}, {"lift", model::JazzKind::lift},   {"smear", model::JazzKind::smear},
        {"bend", model::JazzKind::bend}, {"flip", model::JazzKind::flip},   {"shake", model::JazzKind::shake},
        {"jazzTurn", model::JazzKind::jazz_turn},
    };
    for (const auto& [name, k] : jazz)
        if (kind == name) {
            model::JazzArticulation j;
            j.kind = k;
            m.content = model::Boxed<model::JazzArticulation>(j);
            m.groups = groups_of(m.content);
            // Gould: a fall happens at the release (R-093 [confirm]).
            m.release = k == model::JazzKind::fall || k == model::JazzKind::doit;
            return m;
        }
    static const std::pair<const char*, model::OrnamentKind> orn[] = {
        {"trill", model::OrnamentKind::trill},
        {"mordent", model::OrnamentKind::mordent},
        {"invertedMordent", model::OrnamentKind::inverted_mordent},
        {"longMordent", model::OrnamentKind::long_mordent},
        {"longInvertedMordent", model::OrnamentKind::long_inverted_mordent},
        {"turn", model::OrnamentKind::turn},
        {"invertedTurn", model::OrnamentKind::inverted_turn},
        {"turnWithSlash", model::OrnamentKind::turn_with_slash},
    };
    for (const auto& [name, k] : orn)
        if (kind == name) {
            model::Ornament o;
            o.kind = k;
            m.content = model::Boxed<model::Ornament>(o);
            return m;
        }
    if (kind == "arpeggio" || kind == "arpeggioUp" || kind == "arpeggioDown") {
        model::Arpeggio a;
        a.direction = kind == "arpeggioUp" ? model::ArpeggioDirection::up
                      : kind == "arpeggioDown" ? model::ArpeggioDirection::down
                                               : model::ArpeggioDirection::none;
        m.content = a;
        return m;
    }
    if (kind == "breath" || kind == "caesura") {
        model::BreathMark b;
        b.kind = kind == "breath" ? model::BreathKind::comma : model::BreathKind::caesura;
        m.content = b;
        m.host = HostKind::staff;
        m.release = true;
        m.rest_ok = true;
        return m;
    }
    if (kind.rfind("fingering:", 0) == 0 && kind.size() > 10) {
        model::Fingering f;
        f.finger = kind.substr(10);
        m.content = model::Boxed<model::Fingering>(f);
        m.host = HostKind::note;
        return m;
    }
    if (kind.rfind("string:", 0) == 0 && kind.size() > 7) {
        model::StringNumber n;
        try {
            n.string = std::stoll(kind.substr(7));
        } catch (...) {
            return std::nullopt;
        }
        if (n.string < 1 || n.string > 16) return std::nullopt;
        m.content = n;
        m.host = HostKind::note;
        return m;
    }
    if (kind.rfind("tremolo:", 0) == 0 && kind.size() > 8) {
        m.host = HostKind::tremolo;
        m.groups = g_tremolo;
        if (kind.substr(8) == "buzz") {
            m.tremolo.kind = model::TremoloKind::buzz;
        } else {
            std::int64_t n = 0;
            try {
                n = std::stoll(kind.substr(8));
            } catch (...) {
                return std::nullopt;
            }
            if (n < 1 || n > 5) return std::nullopt;
            m.tremolo.kind = model::TremoloKind::strokes;
            m.tremolo.strokes = n;
        }
        return m;
    }
    return std::nullopt;
}

} // namespace

Out add_marking(const CommandContext& c) {
    return guarded_out([&]() -> Out {
        const Score& s = c.snapshot;
        auto mark = parse_mark(param(c, "kind"));
        if (!mark) return Fail(precondition());
        Bars bars;
        bars.reset(s);
        // The hosts (R-093).
        std::vector<Id> hosts;                               // events or notes
        std::vector<std::pair<Id, model::Anchor>> positions; // staff hosts: (timeline, position)
        auto add_h = [&](Id h) {
            if (std::find(hosts.begin(), hosts.end(), h) == hosts.end()) hosts.push_back(h);
        };
        if (mark->host == HostKind::note) {
            for (Id n : selected_notes(s, bars, c.selection)) {
                const auto* nd = rd::data_of<NoteData>(s, n);
                if (!nd) continue;
                // Guitar bends and tapping only on pitched notes; fingerings
                // and string numbers on any note.
                add_h(n);
            }
        } else {
            for (Id ev : selected_events(s, bars, c.selection)) {
                const auto* ed = rd::data_of<EventData>(s, ev);
                if (!ed || ed->variant == EventVariant::space) continue;
                if (ed->variant == EventVariant::rest && !mark->rest_ok) continue; // rests: fermatas and breath marks only
                if (mark->host == HostKind::tremolo && ed->variant != EventVariant::chord) continue;
                Id host = ev;
                if (ed->variant == EventVariant::chord && !is_grace_event(s, ev)) {
                    const auto chain = chain_of(s, ev);
                    host = mark->release ? chain.back() : chain.front();
                }
                if (mark->host == HostKind::staff) {
                    auto p = place_of(s, bars, host);
                    if (!p || p->grace) continue;
                    const model::BarMap& bm = bars.of(p->flow);
                    const model::Anchor at = id::anchor_at(bm, add(p->onset, p->length));
                    if (std::none_of(positions.begin(), positions.end(), [&](const auto& x) { return x.first == p->timeline && x.second == at; }))
                        positions.push_back({p->timeline, at});
                    continue;
                }
                add_h(host);
            }
        }
        if (hosts.empty() && positions.empty()) return Fail(precondition(Reason::no_target));
        Score cur = s;
        std::vector<Primitive> prims;
        // R-094: toggle when every host already has K; otherwise add K where
        // it is missing, replacing the members of its exclusive groups.
        if (mark->host == HostKind::tremolo) {
            const bool all = std::all_of(hosts.begin(), hosts.end(), [&](Id h) { return rd::data_of<EventData>(s, h)->tremolo == mark->tremolo; });
            for (Id h : hosts) push_set(cur, prims, h, model::Property::event_tremolo, all ? model::SingleTremolo{} : mark->tremolo);
            return proposal(c, std::move(prims), c.selection, "add-marking");
        }
        auto list_of = [&](Id host) -> std::vector<Id> {
            if (const auto* e = rd::data_of<EventData>(cur, host)) return e->attachments;
            if (const auto* n = rd::data_of<NoteData>(cur, host)) return n->attachments;
            return {};
        };
        auto has = [&](Id host) {
            for (Id a : list_of(host)) {
                const auto* ad = rd::data_of<AttachmentData>(cur, a);
                if (ad && same_mark(ad->content, mark->content)) return true;
            }
            return false;
        };
        auto staff_has = [&](const std::pair<Id, model::Anchor>& at) {
            for (Id a : cur.children(at.first, Slot::timeline_attachments)) {
                const auto* ad = rd::data_of<AttachmentData>(cur, a);
                if (ad && ad->position == at.second && same_mark(ad->content, mark->content)) return true;
            }
            return false;
        };
        const bool all = std::all_of(hosts.begin(), hosts.end(), has) && std::all_of(positions.begin(), positions.end(), staff_has);
        if (all) {
            for (Id h : hosts)
                for (Id a : list_of(h)) {
                    const auto* ad = rd::data_of<AttachmentData>(cur, a);
                    if (ad && same_mark(ad->content, mark->content)) push_delete(cur, prims, a);
                }
            for (const auto& at : positions) {
                const auto list = cur.children(at.first, Slot::timeline_attachments);
                for (Id a : std::vector<Id>(list.begin(), list.end())) {
                    const auto* ad = rd::data_of<AttachmentData>(cur, a);
                    if (ad && ad->position == at.second && same_mark(ad->content, mark->content)) push_delete(cur, prims, a);
                }
            }
            Proposal p = proposal(c, std::move(prims), c.selection, "remove-marking");
            return p;
        }
        // Exclusive groups (R-094 [confirm] Q-21-22).
        const unsigned groups = groups_of(mark->content);
        std::vector<Id> need;
        for (Id h : hosts) {
            if (has(h)) continue;
            for (Id a : list_of(h)) {
                const auto* ad = rd::data_of<AttachmentData>(cur, a);
                if (ad && groups && (groups_of(ad->content) & groups)) push_delete(cur, prims, a);
            }
            need.push_back(h);
        }
        std::vector<std::pair<Id, model::Anchor>> need_staff;
        for (const auto& at : positions)
            if (!staff_has(at)) need_staff.push_back(at);
        rd::IdSource ids{cur.allocator().next_value(), 0};
        std::vector<Id> fresh;
        for (std::size_t i = 0; i < need.size() + need_staff.size(); ++i) fresh.push_back(ids.take());
        if (ids.used) push(cur, model::AllocateIdsPrimitive{ids.used}, prims);
        std::size_t k = 0;
        for (Id h : need) {
            AttachmentData ad;
            ad.content = mark->content;
            const bool note = rd::data_of<NoteData>(cur, h) != nullptr;
            const Slot slot = note ? Slot::note_attachments : Slot::event_attachments;
            push(cur, model::CreatePrimitive{h, slot, cur.children(h, slot).size(), Subtree{Object{fresh[k++], h, slot, ad}}}, prims);
        }
        for (const auto& at : need_staff) {
            AttachmentData ad;
            ad.content = mark->content;
            ad.position = at.second;
            push(cur, model::CreatePrimitive{at.first, Slot::timeline_attachments, cur.children(at.first, Slot::timeline_attachments).size(),
                                             Subtree{Object{fresh[k++], at.first, Slot::timeline_attachments, ad}}},
                 prims);
        }
        // [confirm] SPEC-021-R-095 (more than 10,000 hosts: the large-edit
        // path off the editing thread) is not implemented: such commands run
        // here like any other.
        return proposal(c, std::move(prims), c.selection, "add-marking");
    });
}

} // namespace jubelle::editing::edit::detail
