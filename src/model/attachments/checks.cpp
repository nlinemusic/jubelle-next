// jubelle_model (T-M01-06d): invariant checks of attachments (SPEC-001
// section 7): INV-029 (hosts), INV-019 (no attachment on a space), INV-013
// (positions of staff and system attachments), INV-009 (their rationals),
// INV-032 (lyric extenders), INV-033 (chord symbols), INV-034 (fretboard
// diagrams) and R-081 (the fretboard's chord-symbol link). Run by
// check_markings (src/model/spanners/checks.cpp) from the registered checker
// of the full validator.
#include "../spanners/markings_internal.h"

#include "../organisation/score_internal.h"
#include "jubelle/model/attachments.h"

#include <algorithm>
#include <numeric>

namespace jubelle::model::detail {

using core::Result;
using core::StaticText;

namespace {

constexpr StaticText INV009 = "SPEC-001-INV-009";
constexpr StaticText INV013 = "SPEC-001-INV-013";
constexpr StaticText INV019 = "SPEC-001-INV-019";
constexpr StaticText INV029 = "SPEC-001-INV-029";
constexpr StaticText INV032 = "SPEC-001-INV-032";
constexpr StaticText INV033 = "SPEC-001-INV-033";
constexpr StaticText INV034 = "SPEC-001-INV-034";
constexpr StaticText R081 = "SPEC-001-R-081";

struct AttachmentChecker {
    const Score& s;
    const std::map<Id, BarMap>& maps;
    const ContentIndex& index;
    std::vector<Violation>& out;

    void report(StaticText inv, Id at, StaticText what) { out.push_back({inv, at, what}); }

    template <class T>
    const T* data_of(Id id) const {
        const Object* o = s.find(id);
        return o ? std::get_if<T>(&o->data) : nullptr;
    }

    // --- INV-009 ----------------------------------------------------------------------
    bool normalised(const Rational& r) const {
        return r.den() > 0 && std::gcd(r.num(), r.den()) == 1;
    }
    void rationals(Id id, const AttachmentData& d) {
        bool ok = normalised(d.position.offset);
        auto opt = [&](const std::optional<Rational>& r) { ok = ok && (!r || normalised(*r)); };
        auto runs = [&](const std::vector<TextRun>& rs) {
            for (const TextRun& r : rs) {
                opt(r.size);
            }
        };
        auto harmony = [&](const ChordHarmony& h) {
            if (h.root) {
                ok = ok && normalised(h.root->alteration);
            }
            if (h.bass) {
                ok = ok && normalised(h.bass->alteration);
            }
            for (const ChordDegree& x : h.alterations) {
                ok = ok && normalised(x.alteration);
            }
            for (const ChordDegree& x : h.additions) {
                ok = ok && normalised(x.alteration);
            }
        };
        for (const PlaybackParam& p : d.playback) {
            ok = ok && normalised(p.value);
        }
        std::visit(
            [&](const auto& c) {
                using T = std::remove_cvref_t<decltype(c)>;
                if constexpr (std::is_same_v<T, JazzArticulation>) {
                    opt(c.depth);
                    opt(c.start);
                    opt(c.range);
                    opt(c.contour_length);
                    opt(c.curve);
                    opt(c.turn_speed);
                } else if constexpr (std::is_same_v<T, Ornament>) {
                    opt(c.above);
                    opt(c.below);
                    opt(c.speed);
                    if (c.auxiliary) {
                        ok = ok && normalised(c.auxiliary->alteration());
                    }
                } else if constexpr (std::is_same_v<T, BreathMark>) {
                    opt(c.pause);
                } else if constexpr (std::is_same_v<T, Dynamic>) {
                    opt(c.level_db);
                } else if constexpr (std::is_same_v<T, Text>) {
                    runs(c.runs);
                } else if constexpr (std::is_same_v<T, PlayingTechnique>) {
                    runs(c.display);
                } else if constexpr (std::is_same_v<T, LyricSyllable>) {
                    runs(c.text);
                } else if constexpr (std::is_same_v<T, ChordSymbol>) {
                    harmony(c.harmony);
                    if (c.upper) {
                        harmony(*c.upper);
                    }
                } else if constexpr (std::is_same_v<T, GuitarBend>) {
                    ok = ok && normalised(c.amount);
                }
            },
            d.content);
        if (!ok) {
            report(INV009, id, "rational not normalised");
        }
    }

    // --- INV-029, INV-019 ---------------------------------------------------------------
    void host(const Object& o, const AttachmentData& d, AttachmentHost h) {
        if (!host_allowed(d.content, h)) {
            report(INV029, o.id, "attachment kind not allowed on this kind of host");
            return;
        }
        const bool positional =
            h == AttachmentHost::staff_position || h == AttachmentHost::system_position;
        // [confirm] SPEC-001-R-063: an attachment hosted by a note or an
        // event stores no position or voice; a system attachment no voice.
        if ((!positional && !(d.position == Anchor{})) ||
            (h != AttachmentHost::staff_position && d.voice)) {
            report(INV029, o.id, "position or voice stored for a host that has none");
        }
        if (h == AttachmentHost::event) {
            if (const auto* e = data_of<EventData>(o.parent);
                e != nullptr && e->variant == EventVariant::space) {
                report(INV019, o.id, "attachment on a space");
            }
        }
        const AttachmentKind kind = kind_of(d.content);
        if (h == AttachmentHost::note &&
            (kind == AttachmentKind::guitar_bend || kind == AttachmentKind::tapping)) {
            const auto* n = data_of<NoteData>(o.parent);
            if (n == nullptr || n->kind != PitchKind::pitched) {
                report(INV029, o.id, "guitar bend or tapping on a note that is not pitched");
            }
        }
        if (kind == AttachmentKind::capo_change) {
            const auto* tl = data_of<StaffTimelineData>(o.parent);
            const Object* staff = tl ? s.find(tl->staff) : nullptr;
            const auto* inst = staff ? data_of<InstrumentData>(staff->parent) : nullptr;
            const auto* tuning = inst ? data_of<TuningData>(inst->tuning) : nullptr;
            const auto& capo = std::get<CapoChange>(d.content);
            if (tuning == nullptr || (capo.fret && *capo.fret > tuning->frets)) {
                report(INV029, o.id, "capo change on a staff without a tuning, or past its frets");
            }
        }
    }

    // --- INV-013 ------------------------------------------------------------------------
    void position(const Object& o, const AttachmentData& d, AttachmentHost h) {
        Id flow;
        Id staff;
        if (h == AttachmentHost::staff_position) {
            const Object* tl = s.find(o.parent);
            const auto* td = tl ? std::get_if<StaffTimelineData>(&tl->data) : nullptr;
            if (td == nullptr) {
                return; // INV-002
            }
            flow = tl->parent;
            staff = td->staff;
        } else {
            flow = o.parent;
        }
        auto mit = maps.find(flow);
        if (mit == maps.end()) {
            return; // the flow's bar map is reported by the time checks
        }
        const BarMap& m = mit->second;
        const auto at = m.index_of(d.position.bar);
        if (!at) {
            report(INV013, o.id, "position's bar is not a bar of the owner's flow");
            return;
        }
        if (d.position.offset.sign() < 0 || d.position.offset >= m.duration_of(*at) ||
            d.position.grace_slot > 0) {
            report(INV013, o.id, "position's offset or grace slot outside the bar");
            return;
        }
        if (d.position.grace_slot < 0) {
            auto t = m.flow_time(d.position);
            if (!t) {
                return;
            }
            std::int32_t graces = 0;
            if (staff.is_valid()) {
                graces = index.grace_positions(flow, staff, *t);
            } else {
                const auto* fd = data_of<FlowData>(flow);
                for (Id tl : fd ? fd->staff_timelines : std::vector<Id>{}) {
                    if (const auto* td = data_of<StaffTimelineData>(tl)) {
                        graces = std::max(graces, index.grace_positions(flow, td->staff, *t));
                    }
                }
            }
            if (-d.position.grace_slot > graces) {
                report(INV013, o.id, "grace slot without a grace position");
            }
        }
    }

    // --- INV-032 ------------------------------------------------------------------------
    void lyric(const Object& o, const LyricSyllable& l) {
        if (!l.extender.is_valid()) {
            return;
        }
        const EventPlace* from = index.find(o.parent);
        const EventPlace* to = index.find(l.extender);
        if (from == nullptr || to == nullptr || from->flow != to->flow ||
            from->staff != to->staff || from->voice_number != to->voice_number ||
            core::FlowInstant{to->flow_start, to->grace_slot} <
                core::FlowInstant{from->flow_start, from->grace_slot}) {
            report(INV032, o.id, "lyric extender not on the same staff and voice at or after");
        }
    }

    // --- INV-033 ------------------------------------------------------------------------
    static bool step_ok(const ChordStep& st) {
        return static_cast<std::uint32_t>(st.letter) <= static_cast<std::uint32_t>(Letter::B) &&
               st.alteration >= Rational::integer(-2) && st.alteration <= Rational::integer(2);
    }
    bool harmony_ok(const ChordHarmony& h) const {
        if ((h.quality == ChordQuality::no_chord) == h.root.has_value()) {
            return false; // N.C. has no root; every other quality has one
        }
        return (!h.root || step_ok(*h.root)) && (!h.bass || step_ok(*h.bass)) &&
               !(h.quality == ChordQuality::no_chord && h.bass);
    }
    void chord(const Object& o, const ChordSymbol& c) {
        // [confirm] SPEC-001-INV-033: an N.C. symbol has no bass and no
        // upper structure; an upper structure is never N.C.
        if (!harmony_ok(c.harmony) ||
            (c.upper && (!harmony_ok(*c.upper) || c.upper->quality == ChordQuality::no_chord ||
                         c.harmony.quality == ChordQuality::no_chord))) {
            report(INV033, o.id, "chord symbol root or bass invalid, or N.C. with a root");
        }
    }

    // --- INV-034, R-081 -----------------------------------------------------------------
    void fretboard(const Object& o, const AttachmentData& d, const FretboardDiagram& f) {
        bool ok = static_cast<std::int64_t>(f.strings.size()) == f.string_count;
        for (const Barre& b : f.barres) {
            ok = ok && b.from_string >= 1 && b.from_string <= b.to_string &&
                 b.to_string <= f.string_count;
        }
        for (const DiagramDot& dot : f.dots) {
            ok = ok && dot.string >= 1 && dot.string <= f.string_count;
        }
        if (!ok) {
            report(INV034, o.id, "fretboard string data or barres outside the string count");
        }
        if (f.chord_symbol.is_valid()) {
            const Object* c = s.find(f.chord_symbol);
            const auto* cd = c ? std::get_if<AttachmentData>(&c->data) : nullptr;
            if (cd == nullptr || !std::holds_alternative<ChordSymbol>(cd->content) ||
                c->parent != o.parent || c->slot != o.slot || !(cd->position == d.position)) {
                report(R081, o.id, "fretboard link not to a chord symbol at the same position");
            }
        }
    }

    void run() {
        s.for_each_object([&](const Object& o) { one(o); });
    }

    // Every check of one attachment (T-M02-04: the body of run, shared with
    // the scoped checks of the incremental validator).
    void one(const Object& o) {
        {
            const auto* d = std::get_if<AttachmentData>(&o.data);
            if (d == nullptr) {
                return;
            }
            rationals(o.id, *d);
            const auto h = host_of_slot(o.slot);
            if (!h) {
                return; // INV-002 (the owner slot does not hold attachments)
            }
            host(o, *d, *h);
            if (*h == AttachmentHost::staff_position || *h == AttachmentHost::system_position) {
                position(o, *d, *h);
            }
            if (const auto* l = std::get_if<LyricSyllable>(&d->content)) {
                lyric(o, *l);
            } else if (const auto* c = std::get_if<ChordSymbol>(&d->content)) {
                chord(o, *c);
            } else if (const auto* f = std::get_if<FretboardDiagram>(&d->content)) {
                fretboard(o, *d, *f);
            }
        }
    }
};

} // namespace

Result<void> check_attachments_scope(const Score& s, const std::map<Id, BarMap>& maps,
                                     const ContentIndex& index, std::span<const Id> attachments,
                                     std::vector<Violation>& out) {
    return guarded<Result<void>>("check_attachments_scope", [&]() -> Result<void> {
        AttachmentChecker c{s, maps, index, out};
        for (Id id : attachments) {
            if (const Object* o = s.find(id)) {
                c.one(*o);
            }
        }
        return {};
    });
}

Result<void> check_attachments(const Score& s, const std::map<Id, BarMap>& maps,
                               const ContentIndex& index, std::vector<Violation>& out) {
    return guarded<Result<void>>("check_attachments", [&]() -> Result<void> {
        AttachmentChecker c{s, maps, index, out};
        c.run();
        return {};
    });
}

} // namespace jubelle::model::detail
