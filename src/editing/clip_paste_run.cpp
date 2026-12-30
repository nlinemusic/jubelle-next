// Paste (SPEC-021 sections 10.2 to 10.4): the music, Merge chords, markings
// only, the staff, system and spanner items, and Insert mode, T-M02-06.
#include "clip_paste.h"

#include "edit_cores.h"

#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace jubelle::editing::clip::detail {

namespace {

Object* find_object(Subtree& tree, Id id) {
    for (Object& o : tree)
        if (o.id == id) return &o;
    return nullptr;
}

// Rebuilds a subtree in canonical pre-order (each object followed by its
// children slot by slot) from its objects; objects not reached are dropped.
Subtree canonical(const Subtree& objects) {
    std::map<Id, const Object*> by_id;
    for (const Object& o : objects) by_id[o.id] = &o;
    Subtree out;
    std::vector<Id> stack{objects.front().id};
    std::function<void(Id)> visit = [&](Id x) {
        auto it = by_id.find(x);
        if (it == by_id.end()) return;
        out.push_back(*it->second);
        const Object& o = *it->second;
        for (Slot slot : model::slots_of(o.kind()))
            for (Id child : *model::children_of(o.data, slot)) visit(child);
    };
    visit(objects.front().id);
    return out;
}

// The span of an object's own subtree inside a pre-order subtree.
std::pair<std::size_t, std::size_t> span_in(const Subtree& tree, Id id) {
    std::size_t i = 0;
    while (i < tree.size() && tree[i].id != id) ++i;
    if (i == tree.size()) return {i, i};
    std::set<Id> in{id};
    std::size_t j = i + 1;
    while (j < tree.size() && in.count(tree[j].parent)) {
        in.insert(tree[j].id);
        ++j;
    }
    return {i, j};
}

// Events of a pasted item with their flow-time onsets and lengths (grace
// events excluded), descending into tuplets and two-note tremolos.
struct FlatEvent {
    Id id;
    Rational at, length;
};
void flatten(const Subtree& tree, Id item, Rational at, Rational scale, std::vector<FlatEvent>& out) {
    const Object* o = nullptr;
    for (const Object& x : tree)
        if (x.id == item) o = &x;
    if (!o) return;
    if (const auto* e = o->get_if<EventData>()) {
        const Rational len = e->explicit_duration ? *e->explicit_duration : rd::checked(model::plain_duration(e->value));
        out.push_back(FlatEvent{item, at, mul(len, scale)});
        return;
    }
    if (const auto* td = o->get_if<model::TupletData>()) {
        const Rational inner = mul(scale, rat(td->normal, td->actual));
        Rational x = at;
        for (Id child : td->items) {
            const std::size_t before = out.size();
            flatten(tree, child, x, inner, out);
            Rational len;
            const Object* co = nullptr;
            for (const Object& y : tree)
                if (y.id == child) co = &y;
            if (co && co->get_if<model::TupletData>()) {
                const auto* ct = co->get_if<model::TupletData>();
                len = mul(times(rd::checked(model::plain_duration(ct->unit)), ct->normal), inner);
            } else if (out.size() > before) {
                len = out[before].length;
            }
            x = add(x, len);
        }
        return;
    }
    if (const auto* tr = o->get_if<model::TremoloData>()) {
        for (Id child : tr->items) flatten(tree, child, at, scale, out);
    }
}

} // namespace

void Paster::note_left_out(Id staff, Rational time) {
    ++left_out;
    if (left_out_places.size() < 5) {
        CommandFailure f = at(precondition(Reason::staff_kind), staff, time);
        left_out_places.push_back(f.location ? describe(*f.location) : std::string());
    }
}

// R-099 item 5 and R-101: pitches through the destination's transposition,
// written overrides, and notes the destination staff cannot hold (their
// events become rests). Returns false if the event lost every note.
bool Paster::adapt_notes(Subtree& tree, std::size_t piece_staff, Rational onset) {
    const Id staff = dest[piece_staff];
    const FragmentStaff& fs = frag.staves[piece_staff];
    const auto* sd = rd::data_of<model::StaffData>(cur, staff);
    const auto* in = rd::data_of<model::InstrumentData>(cur, instrument_of(cur, staff));
    if (!sd || !in) rd::broken();
    const bool percussion = sd->type.kind == model::StaffKind::percussion;
    const bool same_transposition = in->transposition == fs.transposition;
    std::set<Id> gone;
    for (Object& o : tree) {
        auto* nd = o.get_if<NoteData>();
        if (!nd) continue;
        bool keep = true;
        if (nd->kind == model::PitchKind::pitched && percussion) keep = false;
        if (nd->kind == model::PitchKind::unpitched && (!percussion || !nd->component.is_valid())) keep = false;
        if (!keep) {
            gone.insert(o.id);
            note_left_out(staff, onset);
            continue;
        }
        if (nd->kind != model::PitchKind::pitched) continue;
        if (params.written_pitch && !same_transposition) {
            // R-102 pitch = written: the written pitch of the source on the
            // destination (concert recomputed through its transposition).
            auto back = fs.transposition.negated();
            if (!back) throw rd::ArithmeticError{back.error().code()};
            auto written = model::transpose(nd->pitch, *back);
            auto concert = written ? model::transpose(*written, in->transposition) : written;
            if (!concert || !id::in_range(*concert)) throw at(precondition(Reason::range_limit), staff, onset);
            nd->pitch = *concert;
        }
        if (!same_transposition) nd->written_override.reset(); // M R-055
    }
    if (gone.empty()) return true;
    prune(tree, [&](const Object& o) { return gone.count(o.id) != 0; });
    // Events without notes become rests (R-101).
    bool all_kept = true;
    std::set<Id> rests;
    for (Object& o : tree) {
        auto* e = o.get_if<EventData>();
        if (!e || e->variant != EventVariant::chord || !e->notes.empty()) continue;
        e->variant = EventVariant::rest;
        e->tremolo = model::SingleTremolo{};
        rests.insert(o.id);
        all_kept = false;
    }
    if (!rests.empty())
        prune(tree, [&](const Object& o) {
            if (!rests.count(o.parent)) return false;
            if (o.slot == Slot::event_grace_groups) return true;
            if (const auto* ad = o.get_if<AttachmentData>()) return !rest_may_carry(ad->content);
            return false;
        });
    // A two-note tremolo of rests is not a tremolo: [confirm] its events stay.
    return all_kept;
}

void Paster::music() {
    for (std::size_t i = 0; i < frag.staves.size(); ++i) {
        if (!dest[i].is_valid()) continue;
        for (std::int64_t v : frag.staves[i].voices) {
            const std::int64_t dv = params.map_voice(v);
            Region r{t, add(t, total), {}, {}};
            for (std::int64_t k = 0; k < params.times; ++k) {
                const Rational base = add(t, times(frag.duration, k));
                for (const Piece& p : frag.pieces) {
                    if (p.staff != i || p.voice != v || (p.role != PieceRole::voice_item && p.role != PieceRole::fill)) continue;
                    Placed pl{add(base, p.onset), p.length, {}, dv != 1 && p.space};
                    if (p.role == PieceRole::voice_item) {
                        pl.tree = remap(p.tree, static_cast<std::size_t>(k), i);
                        prune(pl.tree, [&](const Object& o) {
                            if (o.slot == Slot::event_grace_groups) return !wanted(Category::grace_notes);
                            if (const auto* ad = o.get_if<AttachmentData>()) {
                                auto c = category_of(*ad, false);
                                return !c || !wanted(*c);
                            }
                            return false;
                        });
                        if (!wanted(Category::ties))
                            for (Object& o : pl.tree)
                                if (auto* n = o.get_if<NoteData>()) n->tie_target = Id();
                        adapt_notes(pl.tree, i, pl.at);
                        if (wanted(Category::ties)) {
                            std::set<Id> present;
                            for (const Object& o : pl.tree) present.insert(o.id);
                            for (Id n : p.tie_out) {
                                const Id fresh = copies[static_cast<std::size_t>(k)].at(n);
                                if (present.count(fresh)) r.tie_out.push_back({fresh, add(pl.at, pl.length)});
                            }
                        }
                        ++done_count;
                    }
                    r.items.push_back(std::move(pl));
                }
            }
            compose(dest[i], dv, {std::move(r)});
        }
    }
}

// R-102 mergeChords.
void Paster::merge_chords() {
    const model::BarMap& bm = bars.of(flow);
    struct Merge {
        Id dest_event;
        std::size_t bar;
        Id timeline;
        Subtree tree; // the pasted item (fresh IDs)
        Id event;     // the pasted event inside it
    };
    for (std::size_t i = 0; i < frag.staves.size(); ++i) {
        if (!dest[i].is_valid()) continue;
        const Id timeline = rd::find_timeline(cur, flow, dest[i]);
        for (std::int64_t v : frag.staves[i].voices) {
            const std::int64_t dv = params.map_voice(v);
            // The destination's events over the span.
            std::vector<id::Ev> devs;
            const std::size_t b0 = id::bar_index(bm, t), b1 = id::bar_index(bm, add(t, total), true);
            for (std::size_t b = b0; b <= b1 && b < bm.size(); ++b) {
                const auto items = id::voice_items(cur, bm, timeline, b, dv);
                devs.insert(devs.end(), items.events.begin(), items.events.end());
            }
            auto chord = [&](const id::Ev& e) {
                const auto* ed = e.id.is_valid() ? rd::data_of<EventData>(cur, e.id) : nullptr;
                return e.tremolo || (ed && ed->variant == EventVariant::chord);
            };
            std::vector<Region> regions;
            std::vector<Merge> merges;
            for (std::int64_t k = 0; k < params.times; ++k) {
                const Rational base = add(t, times(frag.duration, k));
                for (const Piece& p : frag.pieces) {
                    if (p.staff != i || p.voice != v || p.role != PieceRole::voice_item) continue;
                    const Rational a = add(base, p.onset), b = add(a, p.length);
                    Subtree tree = remap(p.tree, static_cast<std::size_t>(k), i);
                    adapt_notes(tree, i, a);
                    std::vector<FlatEvent> flat;
                    flatten(tree, tree.front().id, a, rat(1), flat);
                    const bool has_chord = std::any_of(flat.begin(), flat.end(), [&](const FlatEvent& fe) {
                        const auto* e = find_object(tree, fe.id)->get_if<EventData>();
                        return e->variant == EventVariant::chord;
                    });
                    if (!has_chord) continue; // pasted rests leave the destination alone [confirm]
                    std::vector<const id::Ev*> over;
                    for (const id::Ev& e : devs)
                        if (e.start < b && add(e.start, e.length) > a) over.push_back(&e);
                    if (std::none_of(over.begin(), over.end(), [&](const id::Ev* e) { return chord(*e); })) {
                        Region r{a, b, {Placed{a, p.length, std::move(tree), false}}, {}};
                        regions.push_back(std::move(r));
                        ++done_count;
                        continue;
                    }
                    // Every sounding event on both sides must line up.
                    std::set<Id> matched;
                    for (const FlatEvent& fe : flat) {
                        const auto* e = find_object(tree, fe.id)->get_if<EventData>();
                        if (e->variant != EventVariant::chord) continue;
                        const id::Ev* m = nullptr;
                        for (const id::Ev* d : over)
                            if (d->start == fe.at && d->length == fe.length && !d->tremolo && chord(*d)) m = d;
                        if (!m) throw at(precondition(Reason::no_target), dest[i], fe.at); // a different rhythm (E6)
                        matched.insert(m->id);
                        const std::size_t bar = id::bar_index(bm, m->start);
                        merges.push_back(Merge{m->id, bar, timeline, tree, fe.id});
                    }
                    for (const id::Ev* d : over)
                        if (chord(*d) && !matched.count(d->id)) throw at(precondition(Reason::no_target), dest[i], std::max(d->start, a));
                    ++done_count;
                }
            }
            // Regions next to each other become one.
            std::sort(regions.begin(), regions.end(), [](const Region& x, const Region& y) { return x.t < y.t; });
            std::vector<Region> joined;
            for (Region& r : regions) {
                if (!joined.empty() && joined.back().e == r.t) {
                    joined.back().e = r.e;
                    for (Placed& pl : r.items) joined.back().items.push_back(std::move(pl));
                    continue;
                }
                joined.push_back(std::move(r));
            }
            compose(dest[i], dv, std::move(joined));
            // Pitches and markings added to the matching chords.
            for (Merge& m : merges) {
                rd::CellContent& cc = cell(m.timeline, m.bar);
                for (rd::VoiceContent& vc : cc.voices)
                    for (Subtree& st : vc.items) {
                        auto [lo, hi] = span_in(st, m.dest_event);
                        if (lo == hi) continue;
                        Subtree own(st.begin() + static_cast<std::ptrdiff_t>(lo), st.begin() + static_cast<std::ptrdiff_t>(hi));
                        auto& ed = std::get<EventData>(own.front().data);
                        Subtree extra;
                        const Object* src = find_object(m.tree, m.event);
                        const auto& sed = src->get<EventData>();
                        auto [slo, shi] = span_in(m.tree, m.event);
                        const Subtree pasted(m.tree.begin() + static_cast<std::ptrdiff_t>(slo), m.tree.begin() + static_cast<std::ptrdiff_t>(shi));
                        auto owned_by = [&](Id root) {
                            auto [a, b] = span_in(pasted, root);
                            return Subtree(pasted.begin() + static_cast<std::ptrdiff_t>(a), pasted.begin() + static_cast<std::ptrdiff_t>(b));
                        };
                        for (Id n : sed.notes) {
                            const auto& nd = find_object(m.tree, n)->get<NoteData>();
                            const bool dup = std::any_of(ed.notes.begin(), ed.notes.end(), [&](Id x) {
                                const Object* xo = find_object(own, x);
                                return xo && xo->get<NoteData>().pitch == nd.pitch;
                            });
                            if (dup) continue; // M INV-018
                            Subtree note = owned_by(n);
                            note.front().parent = m.dest_event;
                            ed.notes.push_back(n);
                            extra.insert(extra.end(), note.begin(), note.end());
                        }
                        for (Id a : sed.attachments) {
                            const auto& ad = find_object(m.tree, a)->get<AttachmentData>();
                            const bool has = std::any_of(ed.attachments.begin(), ed.attachments.end(), [&](Id x) {
                                const Object* xo = find_object(own, x);
                                return xo && same_marking(xo->get<AttachmentData>().content, ad.content);
                            });
                            if (has) continue;
                            Subtree att = owned_by(a);
                            att.front().parent = m.dest_event;
                            ed.attachments.push_back(a);
                            extra.insert(extra.end(), att.begin(), att.end());
                        }
                        // (`ed` refers into `own`: the new objects join it only now.)
                        own.insert(own.end(), extra.begin(), extra.end());
                        Subtree rebuilt = canonical(own);
                        st.erase(st.begin() + static_cast<std::ptrdiff_t>(lo), st.begin() + static_cast<std::ptrdiff_t>(hi));
                        st.insert(st.begin() + static_cast<std::ptrdiff_t>(lo), rebuilt.begin(), rebuilt.end());
                    }
            }
            touched_voices.push_back({dest[i], dv});
        }
    }
}

// Staff-position, system and spanner items (R-099 item 6), created after the
// voices.
void Paster::creates() {
    for (std::int64_t k = 0; k < params.times; ++k) creates_at(static_cast<std::size_t>(k), add(t, times(frag.duration, k)), false);
}

void Paster::creates_at(std::size_t copy, Rational base, bool markings_only_items) {
    const model::BarMap& bm = bars.of(flow);
    const bool notes = wanted(Category::notes_rests) && !frag.markings_only && !markings_only_items;
    {
        for (const Piece& p : frag.pieces) {
            if (p.role != PieceRole::staff_item && p.role != PieceRole::system_item && p.role != PieceRole::spanner) continue;
            const Rational at_time = add(base, p.onset);
            if (at_time >= bm.length()) continue;
            const Object& root = p.tree.front();
            if (markings_only_items && !(root.get_if<AttachmentData>() ||
                                         (root.get_if<SpannerData>() && root.get<SpannerData>().ends.kind == model::AnchorKind::time)))
                continue;
            Subtree tree = remap(p.tree, copy, p.staff);
            Object& o = tree.front();
            const model::Anchor pos = position_at(bm, at_time);
            if (p.role == PieceRole::staff_item || p.role == PieceRole::system_item) {
                const bool system = p.role == PieceRole::system_item;
                if (system && (!system_ok || !wanted(Category::system_items))) continue;
                Id parent;
                if (system) {
                    parent = flow;
                } else {
                    if (p.staff >= dest.size() || !dest[p.staff].is_valid()) continue;
                    parent = rd::find_timeline(cur, flow, dest[p.staff]);
                }
                if (const auto* ad = root.get_if<AttachmentData>()) {
                    auto c = category_of(*ad, system);
                    if (!c || !wanted(*c)) continue;
                    auto& nd = o.get<AttachmentData>();
                    nd.position = pos;
                    if (nd.voice) nd.voice = params.map_voice(*nd.voice);
                } else if (root.get_if<model::ClefChangeData>()) {
                    if (!notes) continue;
                    o.get<model::ClefChangeData>().position = pos;
                } else if (root.get_if<model::LocalKeyChangeData>()) {
                    if (!notes) continue;
                    o.get<model::LocalKeyChangeData>().position = pos;
                } else if (auto* td = o.get_if<model::TempoMarkData>()) {
                    td->position = pos;
                    if (td->relative && td->relative->kind == model::RelativeTempoKind::earlier_mark && !td->relative->mark.is_valid())
                        td->relative.reset(); // M R-164 drop: the pasted mark is absolute
                } else {
                    continue;
                }
                // The same kind at the same Position is replaced ([confirm]
                // R-099 item 6, for staff items too).
                const Slot slot = root.slot;
                const auto list = cur.children(parent, slot);
                for (Id x : std::vector<Id>(list.begin(), list.end())) {
                    model::ObjectRef xo = cur.find(x);
                    bool same = false;
                    if (const auto* xa = xo->get_if<AttachmentData>()) {
                        const auto& na = o.get<AttachmentData>();
                        same = xa->position == pos && model::kind_of(xa->content) == model::kind_of(na.content) &&
                               (system || same_marking(xa->content, na.content));
                    } else if (const auto* xc = xo->get_if<model::ClefChangeData>()) {
                        same = xc->position == pos;
                    } else if (const auto* xk = xo->get_if<model::LocalKeyChangeData>()) {
                        same = xk->position == pos;
                    } else if (const auto* xt = xo->get_if<model::TempoMarkData>()) {
                        same = xt->position == pos;
                    }
                    if (same) push_delete(cur, prims, x);
                }
                tree.front().parent = parent;
                push(cur, model::CreatePrimitive{parent, slot, cur.children(parent, slot).size(), std::move(tree)}, prims);
                continue;
            }
            // Spanners.
            const auto& sd0 = root.get<SpannerData>();
            auto c = category_of(sd0);
            if (!c || !wanted(*c)) continue;
            auto& sd = o.get<SpannerData>();
            if (sd.ends.kind == model::AnchorKind::time) {
                if (sd.scope == model::SpannerScope::system) {
                    if (!system_ok) continue;
                } else if (p.staff >= dest.size() || !dest[p.staff].is_valid() || !sd.staff.is_valid()) {
                    continue;
                }
                const Rational end_time = std::min(add(at_time, p.length), bm.length());
                sd.ends.start.position = pos;
                sd.ends.end.position = position_at(bm, end_time);
                if (auto* pd = std::get_if<model::Pedal>(&sd.content)) {
                    pd->changes.clear();
                    for (Rational x : p.times) {
                        const Rational ct = add(base, x);
                        if (ct > at_time && ct < end_time) pd->changes.push_back(position_at(bm, ct));
                    }
                }
            } else {
                if (!notes) continue;
                if (!sd.ends.start.element.is_valid() || !sd.ends.end.element.is_valid()) continue;
                if (!cur.find(sd.ends.start.element) || !cur.find(sd.ends.end.element)) continue; // an end was left out
            }
            if (sd.voice) sd.voice = params.map_voice(*sd.voice);
            o.parent = flow;
            push(cur, model::CreatePrimitive{flow, Slot::flow_spanners, cur.children(flow, Slot::flow_spanners).size(), std::move(tree)}, prims);
        }
    }
}

// R-104 and R-102 "markings only": attachments placed on destination events
// at the same relative onsets, staff items at the same relative positions;
// no note changes.
void Paster::markings() {
    const model::BarMap& bm = bars.of(flow);
    // Application points: (origin time, origin staff, voice or 0).
    struct Origin {
        Rational at;
        Id staff;
        std::int64_t voice = 0;
    };
    std::vector<Origin> origins;
    if (frag.markings_only && (ctx.selection.kind == SelectionKind::range || ctx.selection.kind == SelectionKind::list)) {
        // R-104: once per destination event onset, in time order.
        Bars b2;
        b2.reset(ctx.snapshot);
        std::vector<Place> places;
        for (Id e : selected_events(ctx.snapshot, b2, ctx.selection))
            if (auto pl = place_of(ctx.snapshot, b2, e); pl && !pl->grace && pl->flow == flow) places.push_back(*pl);
        std::stable_sort(places.begin(), places.end(), [](const Place& a, const Place& b) { return a.onset < b.onset; });
        for (const Place& pl : places) origins.push_back(Origin{pl.onset, pl.staff, pl.voice_number});
    }
    if (origins.empty()) origins.push_back(Origin{t, first_staff, frag.markings_only ? anchor_voice : 0});
    const auto order = staff_order(cur);
    auto host_at = [&](Id staff, std::int64_t voice, Rational x) -> Id {
        const Id timeline = rd::find_timeline(cur, flow, staff);
        if (!timeline.is_valid() || x >= bm.length()) return Id();
        auto e = id::event_at(cur, bm, timeline, voice, x);
        return e && e->id.is_valid() && !e->tremolo ? e->id : Id();
    };
    for (const Origin& og : origins) {
        const auto base_at = std::find(order.begin(), order.end(), og.staff);
        if (base_at == order.end()) continue;
        std::vector<Id> staves(frag.staves.size());
        for (std::size_t i = 0; i < frag.staves.size(); ++i) {
            const std::int64_t k = (base_at - order.begin()) + frag.staves[i].offset;
            if (k >= 0 && k < static_cast<std::int64_t>(order.size())) staves[i] = order[static_cast<std::size_t>(k)];
        }
        dest = staves;
        std::map<Id, Id> mapped; // fragment events and notes -> destination ones (spanner ends)
        const std::size_t copy = copies.size();
        const std::uint64_t used_before = ids.used;
        allocate(copy);
        if (ids.used > used_before) push(cur, model::AllocateIdsPrimitive{ids.used - used_before}, prims);
        if (copy == 0) create_library();
        auto attach = [&](Id host, Subtree tree) {
            const bool on_note = rd::data_of<NoteData>(cur, host) != nullptr;
            const Slot slot = on_note ? Slot::note_attachments : Slot::event_attachments;
            const auto& ad = tree.front().get<AttachmentData>();
            const std::vector<Id> list = on_note ? rd::data_of<NoteData>(cur, host)->attachments : rd::data_of<EventData>(cur, host)->attachments;
            for (Id x : list)
                if (const auto* xa = rd::data_of<AttachmentData>(cur, x); xa && same_marking(xa->content, ad.content)) return;
            const auto* ed = on_note ? nullptr : rd::data_of<EventData>(cur, host);
            if (ed && ed->variant != EventVariant::chord && !rest_may_carry(ad.content)) return;
            // R-094: the members of its exclusive groups give way.
            if (const unsigned g = exclusive_groups(ad.content))
                for (Id x : list)
                    if (const auto* xa = rd::data_of<AttachmentData>(cur, x); xa && (exclusive_groups(xa->content) & g)) push_delete(cur, prims, x);
            tree.front().parent = host;
            tree.front().slot = slot;
            push(cur, model::CreatePrimitive{host, slot, cur.children(host, slot).size(), std::move(tree)}, prims);
            ++done_count;
        };
        auto wanted_attachment = [&](const Object& o) {
            const auto* ad = o.get_if<AttachmentData>();
            if (!ad) return false;
            auto c = category_of(*ad, false);
            return c && wanted(*c);
        };
        for (const Piece& p : frag.pieces) {
            const Rational x = add(og.at, p.onset);
            if (p.role == PieceRole::marking) {
                if (!wanted_attachment(p.tree.front()) || p.staff >= staves.size() || !staves[p.staff].is_valid()) continue;
                const std::int64_t voice = og.voice ? og.voice : params.map_voice(p.voice);
                Id host = host_at(staves[p.staff], voice, x);
                if (host.is_valid() && p.on_note) {
                    const auto* ed = rd::data_of<EventData>(cur, host);
                    host = ed && !ed->notes.empty() ? ed->notes.front() : Id();
                }
                if (!host.is_valid()) {
                    note_left_out(staves[p.staff], x); // skipped and reported (R-104)
                    continue;
                }
                attach(host, remap(p.tree, copy, p.staff));
                continue;
            }
            if (p.role != PieceRole::voice_item) continue;
            if (p.staff >= staves.size() || !staves[p.staff].is_valid()) continue;
            // R-102 markings only: the event's markings onto the destination
            // event at the same relative onset.
            const Id host = host_at(staves[p.staff], params.map_voice(p.voice), x);
            const Object& root = p.tree.front();
            const auto* red = root.get_if<EventData>();
            if (!red) continue; // [confirm] markings inside tuplets are not transferred
            if (!host.is_valid()) {
                if (std::any_of(p.tree.begin(), p.tree.end(), wanted_attachment)) note_left_out(staves[p.staff], x);
                continue;
            }
            mapped[root.id] = host;
            const auto* hed = rd::data_of<EventData>(cur, host);
            for (std::size_t j = 0; j < red->notes.size() && hed && j < hed->notes.size(); ++j) mapped[red->notes[j]] = hed->notes[j];
            const Subtree tree = remap(p.tree, copy, p.staff);
            const auto& ted = tree.front().get<EventData>();
            auto owned = [&](Id x0) {
                auto [a, b] = span_in(tree, x0);
                return Subtree(tree.begin() + static_cast<std::ptrdiff_t>(a), tree.begin() + static_cast<std::ptrdiff_t>(b));
            };
            for (Id a : ted.attachments)
                if (const Object* ao = find_object(const_cast<Subtree&>(tree), a); ao && wanted_attachment(*ao)) attach(host, owned(a));
            for (std::size_t j = 0; j < ted.notes.size(); ++j) {
                const Object* no = find_object(const_cast<Subtree&>(tree), ted.notes[j]);
                const auto* hed2 = rd::data_of<EventData>(cur, host);
                if (!no || !hed2 || j >= hed2->notes.size()) continue;
                const Id host_note = hed2->notes[j]; // (attach changes `cur`)
                for (Id a : no->get<NoteData>().attachments)
                    if (const Object* ao = find_object(const_cast<Subtree&>(tree), a); ao && wanted_attachment(*ao)) attach(host_note, owned(a));
            }
        }
        // Staff items, system items and time-anchored spanners at the same
        // relative places.
        const std::size_t before_creates = prims.size();
        creates_at(copy, og.at, true);
        done_count += prims.size() - before_creates;
        // Note- and event-anchored spanners: both ends mapped.
        for (const Piece& p : frag.pieces) {
            if (p.role != PieceRole::spanner || p.tree.front().get<SpannerData>().ends.kind == model::AnchorKind::time) continue;
            const auto& sd0 = p.tree.front().get<SpannerData>();
            auto c = category_of(sd0);
            if (!c || !wanted(*c) || !mapped.count(sd0.ends.start.element) || !mapped.count(sd0.ends.end.element)) continue;
            Subtree tree = remap(p.tree, copy, p.staff);
            auto& sd = tree.front().get<SpannerData>();
            sd.ends.start.element = mapped[sd0.ends.start.element];
            sd.ends.end.element = mapped[sd0.ends.end.element];
            if (sd.voice) sd.voice = params.map_voice(*sd.voice);
            tree.front().parent = flow;
            push(cur, model::CreatePrimitive{flow, Slot::flow_spanners, cur.children(flow, Slot::flow_spanners).size(), std::move(tree)}, prims);
            ++done_count;
        }
    }
}

// Library objects copied by value (M R-165, R-217), with fresh IDs.
void Paster::create_library() {
    for (const Subtree* lib : library_copies) {
        Subtree copy = *lib;
        for (Object& o : copy) {
            auto fix = [&](Id& x) {
                if (auto it = library_ids.find(x); it != library_ids.end()) x = it->second;
            };
            fix(o.id);
            fix(o.parent);
            for (Slot slot : model::slots_of(o.kind()))
                for (Id& ch : *model::children_of(o.data, slot)) fix(ch);
        }
        const Slot slot = copy.front().slot;
        push(cur, model::CreatePrimitive{Id(), slot, cur.children(Id(), slot).size(), std::move(copy)}, prims);
    }
}

Out Paster::run(const Selection& sel) {
    return guarded_out([&]() -> Out {
        if (!preset) destination(sel);
        map_staves();
        if (std::none_of(dest.begin(), dest.end(), [](Id x) { return x.is_valid(); })) return Fail(at(precondition(Reason::no_target), first_staff, t));
        const bool music_paste = !frag.markings_only && wanted(Category::notes_rests);
        if (music_paste) {
            bounds();
            instruments();
        } else {
            total = frag.duration;
        }
        ids = rd::IdSource{cur.allocator().next_value(), 0};
        const std::uint64_t fresh_base = ids.next;
        std::vector<Primitive> creates_out;
        if (music_paste) {
            for (std::int64_t k = 0; k < params.times; ++k) allocate(static_cast<std::size_t>(k));
            if (params.mode == PasteMode::merge_chords) merge_chords();
            else music();
            // References to pasted objects that were left out are cleared.
            std::set<Id> present;
            for (const rd::CellContent& cc : targets)
                for (const rd::VoiceContent& v : cc.voices)
                    for (const Subtree& st : v.items)
                        for (const Object& o : st) present.insert(o.id);
            auto sweep = [&](Id& x) {
                if (x.is_valid() && x.value() >= fresh_base && x.value() < ids.next && !present.count(x)) x = Id();
            };
            for (rd::CellContent& cc : targets)
                for (rd::VoiceContent& v : cc.voices)
                    for (Subtree& st : v.items)
                        for (Object& o : st) {
                            if (auto* nd = o.get_if<NoteData>()) sweep(nd->tie_target);
                            if (auto* ad = o.get_if<AttachmentData>()) {
                                if (auto* ly = model::alt_if<model::LyricSyllable>(ad->content)) sweep(ly->extender);
                                if (auto* fb = model::alt_if<model::FretboardDiagram>(ad->content)) sweep(fb->chord_symbol);
                            }
                        }
            if (ids.used) push(cur, model::AllocateIdsPrimitive{ids.used}, prims);
            create_library();
            rd::emit(cur, targets, prims);
            creates();
        } else {
            // Markings only: IDs are allocated per application.
            markings();
            if (done_count == 0) return Fail(at(precondition(Reason::no_target), first_staff, t));
        }
        Selection after;
        const model::BarMap& bm = bars.of(flow);
        after.kind = SelectionKind::range;
        after.flow = flow;
        const Rational end = std::min(add(t, std::max(total, Rational())), bm.length());
        const model::Anchor a = position_at(bm, t), b = position_at(bm, end);
        after.start = RangeEnd{a.bar, a.offset};
        after.end = RangeEnd{b.bar, b.offset};
        for (Id st : dest)
            if (st.is_valid()) after.staves.push_back(st);
        if (end <= t) after = ctx.selection; // nothing of length was pasted
        std::int64_t bar_count = static_cast<std::int64_t>(id::bar_index(bm, end, true) - id::bar_index(bm, t)) + 1;
        Proposal p = proposal(ctx, std::move(prims), after, "paste");
        p.name = StepName{"paste", {NameParam{"staves", static_cast<std::int64_t>(after.staves.size()), false}, NameParam{"bars", bar_count, false}}};
        p.messages = messages;
        if (left_out > 0 || staves_left_out > 0) {
            PartialReport rep;
            rep.done = done_count;
            rep.left_out = left_out + staves_left_out;
            rep.first_locations = left_out_places;
            p.partial = rep;
            p.messages.push_back(StepName{staves_left_out ? "paste-staves-left-out" : "paste-partial",
                                          {NameParam{"count", static_cast<std::int64_t>(rep.left_out), false}}});
        }
        return p;
    });
}

namespace {

// Merges, for each voice, a ReplaceItems of the first list with the next
// ReplaceItems of the same voice in the second (Insert mode: the rests the
// inserted time made are replaced by the paste, so they never appear).
std::vector<Primitive> joined(std::vector<Primitive> first, std::vector<Primitive> second) {
    for (Primitive& p : second) {
        auto* r2 = std::get_if<model::ReplaceItemsPrimitive>(&p);
        if (!r2) continue;
        model::ReplaceItemsPrimitive* r1 = nullptr;
        for (Primitive& q : first)
            if (auto* r = std::get_if<model::ReplaceItemsPrimitive>(&q); r && r->voice == r2->voice) r1 = r;
        if (!r1 || r1->new_items != r2->old_items) continue;
        r1->new_items = std::move(r2->new_items);
        p = model::AllocateIdsPrimitive{}; // marker, removed below
        std::get<model::AllocateIdsPrimitive>(p).count = 0;
    }
    // Every allocation first (exact: only AllocateIds advances the counter,
    // and the merged ReplaceItems now creates the second list's IDs).
    std::uint64_t count = 0;
    std::vector<Primitive> rest;
    for (std::vector<Primitive>* list : {&first, &second})
        for (Primitive& p : *list) {
            if (const auto* a = std::get_if<model::AllocateIdsPrimitive>(&p)) {
                count += a->count;
                continue;
            }
            rest.push_back(std::move(p));
        }
    std::vector<Primitive> out;
    if (count) out.push_back(model::AllocateIdsPrimitive{count});
    for (Primitive& p : rest) out.push_back(std::move(p));
    return out;
}

} // namespace

Out paste_fragment(const CommandContext& c, const Fragment& fragment, const Selection& destination) {
    auto pp = PasteParams::from(c);
    if (!pp) return Fail(precondition());
    if (pp->mode != PasteMode::insert || fragment.markings_only) {
        Paster p(c, fragment, *pp);
        return p.run(destination);
    }
    // R-102 insert: the fragment's length of time is inserted (section 9.3)
    // in the destination staves, then the fragment overwrites it.
    return guarded_out([&]() -> Out {
        Paster probe(c, fragment, *pp);
        probe.destination(destination);
        probe.map_staves();
        const Rational d = times(fragment.duration, pp->times);
        const model::BarMap& bm = probe.bars.of(probe.flow);
        Selection at_sel;
        at_sel.kind = SelectionKind::range;
        at_sel.flow = probe.flow;
        const model::Anchor a = position_at(bm, probe.t);
        const model::Anchor b = position_at(bm, std::min(bm.length(), add(probe.t, d)));
        at_sel.start = RangeEnd{a.bar, a.offset};
        at_sel.end = RangeEnd{b.bar, b.offset};
        for (Id st : probe.dest)
            if (st.is_valid()) at_sel.staves.push_back(st);
        if (at_sel.staves.empty()) return Fail(precondition(Reason::no_target));
        std::map<std::string, std::string> ip{{"length", std::to_string(d.num()) + "/" + std::to_string(d.den())}};
        std::map<std::string, std::string> iprefs = c.preferences;
        iprefs["insertScope"] = "selected"; // [confirm] R-102: the ripple scope is every voice of the destination staves
        CommandContext ic{c.snapshot, at_sel, c.input, ip, iprefs};
        auto inserted = edit::detail::insert_time(ic);
        if (!inserted) return Fail(inserted.error());
        auto mid = model::apply_all(c.snapshot, inserted->primitives);
        if (!mid) return Fail(failure(mid.error().code()));
        // The destination again, by flow time, in the shifted document.
        auto bm2 = model::BarMap::build(*mid, probe.flow);
        if (!bm2) return Fail(failure(bm2.error().code()));
        Selection again = at_sel;
        const model::Anchor a2 = position_at(*bm2, probe.t);
        const model::Anchor b2 = position_at(*bm2, std::min(bm2->length(), add(probe.t, d)));
        again.start = RangeEnd{a2.bar, a2.offset};
        again.end = RangeEnd{b2.bar, b2.offset};
        again.staves = {probe.first_staff};
        PasteParams over = *pp;
        over.mode = PasteMode::overwrite;
        CommandContext pc{*mid, again, c.input, c.parameters, c.preferences};
        Paster p(pc, fragment, over);
        auto pasted = p.run(again);
        if (!pasted) return Fail(pasted.error());
        Proposal out = std::move(pasted).value();
        out.primitives = joined(inserted->primitives, std::move(out.primitives));
        for (const StepName& m : inserted->messages) out.messages.push_back(m);
        return out;
    });
}

} // namespace jubelle::editing::clip::detail
