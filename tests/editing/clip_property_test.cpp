// Property tests of copy, cut and paste (SPEC-021-R-222; INV-01 to INV-04,
// INV-06, INV-10; R-016, R-231), T-M02-06: seeded random copy, cut, paste,
// paste special and repeat-selection actions with random sources,
// destinations and parameters, on random documents in ten meters (half of
// them with a meter change, so that music moves between meters), with two
// voices, tuplets, ties across barlines, grace notes, markings, slurs,
// hairpins and staff text. After each committed command: the full
// validator finds nothing, the incremental validator agrees with it, no ID
// is deleted and re-created (R-231), the selection refers only to live
// objects after remapping (INV-10), undo restores the document exactly and
// redo restores the result exactly. A refused command changes nothing
// (INV-01). One paste in ten is also computed from the serialised fragment,
// which must give the same transaction (R-016). A coverage check fails if a
// command or a paste-special value was never committed.
//
// 10^5 actions in optimised builds (10 seeded shards); JUBELLE_PROPERTY_CASES
// sets the total.
#include "clip_support.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

using namespace ctest;

namespace {

std::uint64_t cases_per_shard() {
    if (const char* v = std::getenv("JUBELLE_PROPERTY_CASES")) return std::max<std::uint64_t>(1, std::strtoull(v, nullptr, 10) / 10);
#if defined(NDEBUG) && !JUBELLE_SANITIZER_BUILD
    return 10'000;
#else
    return 300;
#endif
}

using Rng = std::mt19937_64;
std::size_t pick(Rng& rng, std::size_t n) { return n == 0 ? 0 : static_cast<std::size_t>(rng() % n); }
Rational plus(Rational a, Rational b) { return a.add(b).value(); }
Rational minus(Rational a, Rational b) { return a.subtract(b).value(); }
Rational over(Rational a, Rational b) { return a.divide(b).value(); }

std::string random_bar(Rng& rng, Rational bar, bool sparse) {
    struct V {
        const char* text;
        Rational len;
    };
    const V values[] = {{"16", R(1, 16)}, {"8", R(1, 8)}, {"8.", R(3, 16)}, {"4", R(1, 4)}, {"4.", R(3, 8)}, {"2", R(1, 2)}, {"2.", R(3, 4)}, {"1", R(1)}};
    const char* pitches[] = {"C4", "D4", "E4", "F4", "G4", "A4", "C5", "E5", "G5", "F#4", "Eb4", "D5"};
    std::string out;
    Rational t;
    std::string tie_pitch;
    while (t < bar) {
        const Rational left = minus(bar, t);
        if (tie_pitch.empty() && pick(rng, 8) == 0 && left >= R(1, 4) && over(t, R(1, 8)).is_integer()) {
            // Explicit draw order: preserve the established GNU test
            // stream, independent of overloaded operator+ evaluation order.
            const auto last = pitches[pick(rng, 12)];
            const std::string middle = pick(rng, 3) ? std::string(" 8") + pitches[pick(rng, 12)] : std::string(" 8r");
            const auto first = pitches[pick(rng, 12)];
            out += std::string(" 3:2/8[ 8") + first + middle + " 8" + last + " ]";
            t = plus(t, R(1, 4));
            continue;
        }
        std::vector<const V*> fit;
        for (const V& v : values)
            if (v.len <= left) fit.push_back(&v);
        const V& v = *fit[pick(rng, fit.size())];
        std::string kind;
        if (!tie_pitch.empty()) kind = tie_pitch;
        else if (pick(rng, sparse ? 2 : 4) == 0) kind = "r";
        else if (pick(rng, 5) == 0) {
            const std::string a = pitches[pick(rng, 12)], b = pitches[pick(rng, 12)];
            kind = a == b ? a : a + "," + b;
        } else kind = pitches[pick(rng, 12)];
        tie_pitch.clear();
        const bool tie = kind != "r" && kind.find(',') == std::string::npos && pick(rng, 5) == 0;
        out += std::string(" ") + v.text + kind + (tie ? "~" : "");
        if (tie) tie_pitch = kind;
        t = plus(t, v.len);
    }
    return out;
}

std::pair<Rational, AttachmentContent> random_staff_mark(Rng& rng) {
    // Function argument evaluation order must not select a different
    // random fixture on another compiler. Preserve the established draw
    // order: marking choice first, then offset.
    auto marking = pick(rng, 2) ? staff_text("dolce") : dynamic(DynamicKind::mf);
    const auto offset = R(static_cast<std::int64_t>(pick(rng, 2)), 4);
    return {offset, std::move(marking)};
}

struct World {
    Doc d;
    std::vector<Rational> bar_lengths;
};

World random_world(Rng& rng, const std::string& meter_text, bool change) {
    World w;
    const std::string other = meter_text == "3/4" ? "4/4" : "3/4";
    std::vector<std::pair<int, std::string>> changes;
    if (change) changes.push_back({3, other});
    Doc d = doc(meter_text, 6, 2, Rational(), changes);
    for (std::size_t b = 0; b < 6; ++b)
        w.bar_lengths.push_back(d.score.find(d.bars[b])->get<BarData>().actual_duration);
    for (std::size_t st = 0; st < 2; ++st)
        for (std::size_t b = 0; b < 6; ++b) {
            if (pick(rng, 5) == 0) continue;
            for (int attempt = 0; attempt < 5; ++attempt) {
                Doc trial = d;
                // A tie into the next bar only when its first note can take it.
                fill(trial, st, b, 1, random_bar(rng, w.bar_lengths[b], false));
                if (pick(rng, 4) == 0) fill(trial, st, b, 2, random_bar(rng, w.bar_lengths[b], true));
                auto v = find_document_violations(trial.score);
                if (v && v->empty()) {
                    d = std::move(trial);
                    break;
                }
            }
        }
    // Ties across barlines: the last chord of a bar tied to an equal first
    // chord of the next.
    for (std::size_t st = 0; st < 2; ++st)
        for (std::size_t b = 0; b + 1 < 6; ++b) {
            auto a = items(d, d.score, st, b), n = items(d, d.score, st, b + 1);
            if (a.empty() || n.empty() || pick(rng, 2)) continue;
            const auto* ea = d.score.find(a.back())->get_if<EventData>();
            const auto* en = d.score.find(n.front())->get_if<EventData>();
            if (!ea || !en || ea->variant != EventVariant::chord || en->variant != EventVariant::chord || ea->notes.size() != 1 ||
                en->notes.size() != 1)
                continue;
            Doc trial = d;
            const Id from = ea->notes.front(), to = en->notes.front();
            Subtree sub = subtree_of(trial.score, n.front()).value();
            std::get<NoteData>(sub[1].data).pitch = trial.score.find(from)->get<NoteData>().pitch;
            const Id voice = trial.score.find(n.front())->parent;
            std::vector<Subtree> list;
            for (Id x : trial.score.children(voice, Slot::voice_items)) list.push_back(x == n.front() ? sub : subtree_of(trial.score, x).value());
            apply_all_to(trial.score, {make_replace_items(trial.score, voice, list).value()});
            Id v2 = trial.score.find(a.back())->parent;
            std::vector<Subtree> la;
            for (Id x : trial.score.children(v2, Slot::voice_items)) {
                Subtree s2 = subtree_of(trial.score, x).value();
                if (x == a.back()) std::get<NoteData>(s2[1].data).tie_target = to;
                la.push_back(s2);
            }
            apply_all_to(trial.score, {make_replace_items(trial.score, v2, la).value()});
            auto v = find_document_violations(trial.score);
            if (v && v->empty()) d = std::move(trial);
        }
    // Markings through the commands, slurs, hairpins and staff text directly.
    {
        auto s = std::make_unique<ClipSession>(d.score);
        std::vector<Id> chords;
        for (Id tl : d.timelines)
            for (Id c : s->score().children(tl, Slot::timeline_cells))
                for (Id v : s->score().children(c, Slot::cell_voices))
                    for (Id ev : s->score().children(v, Slot::voice_items)) chords.push_back(ev);
        for (Id ev : chords) {
            const auto* ed = s->score().find(ev)->get_if<EventData>();
            if (!ed || ed->variant != EventVariant::chord) continue;
            s->selection = single(ev);
            const std::size_t r = pick(rng, 12);
            if (r == 0) s->cmd("grace.add", {{"pitches", "D5"}, {"position", pick(rng, 4) ? "before" : "after"}, {"value", "8"}});
            else if (r == 1) s->cmd("marking.add", {{"kind", "staccato"}});
            else if (r == 2) s->cmd("marking.add", {{"kind", "accent"}});
            else if (r == 3) s->cmd("marking.add", {{"kind", "fingering:2"}});
        }
        d.score = s->score();
    }
    for (std::size_t st = 0; st < 2; ++st) {
        for (std::size_t b = 0; b < 6; ++b) {
            auto list = items(d, d.score, st, b);
            std::vector<Id> notes;
            for (Id x : list)
                if (const auto* e = d.score.find(x)->get_if<EventData>(); e && e->variant == EventVariant::chord) notes.push_back(e->notes.front());
            if (notes.size() >= 2 && pick(rng, 3) == 0) {
                Doc trial = d;
                add_slur(trial, notes.front(), notes[1 + pick(rng, notes.size() - 1)]);
                auto v = find_document_violations(trial.score);
                if (v && v->empty()) d = std::move(trial);
            }
            if (pick(rng, 4) == 0) {
                Doc trial = d;
                add_hairpin(trial, st, b, Rational(), std::min<std::size_t>(5, b + pick(rng, 2)), R(1, 4));
                auto v = find_document_violations(trial.score);
                if (v && v->empty()) d = std::move(trial);
            }
            if (pick(rng, 5) == 0) {
                auto [offset, marking] = random_staff_mark(rng);
                add_staff_item(d, st, b, offset, std::move(marking));
            }
        }
    }
    must_be_valid(d.score);
    w.d = std::move(d);
    return w;
}

// Everything a selection may name.
struct Things {
    std::vector<Id> events, notes, attachments;
};
Things things(const Doc& d, const Score& s) {
    Things out;
    std::function<void(Id, Slot)> walk = [&](Id container, Slot slot) {
        for (Id x : s.children(container, slot)) {
            ObjectRef o = s.find(x);
            if (const auto* e = o->get_if<EventData>()) {
                out.events.push_back(x);
                for (Id n : e->notes) out.notes.push_back(n);
                for (Id a : e->attachments) out.attachments.push_back(a);
            } else if (o->get_if<TupletData>()) {
                walk(x, Slot::tuplet_items);
            } else {
                walk(x, Slot::tremolo_items);
            }
        }
    };
    for (Id tl : d.timelines) {
        for (Id c : s.children(tl, Slot::timeline_cells))
            for (Id v : s.children(c, Slot::cell_voices)) walk(v, Slot::voice_items);
        for (Id a : s.children(tl, Slot::timeline_attachments)) out.attachments.push_back(a);
    }
    return out;
}

// A range on an eighth grid (or whole bars), one or both staves.
Selection random_range(Rng& rng, const World& w, const Score& s) {
    const auto bars = s.children(w.d.flow, Slot::flow_bars);
    const std::size_t n = bars.size();
    const std::size_t b0 = pick(rng, n);
    auto len = [&](std::size_t b) { return s.find(bars[b])->get<BarData>().actual_duration; };
    auto eighths = [&](std::size_t b) { return static_cast<std::size_t>(over(len(b), R(1, 8)).num() / over(len(b), R(1, 8)).den()); };
    const Rational o0 = pick(rng, 2) ? Rational() : R(static_cast<std::int64_t>(pick(rng, eighths(b0))), 8);
    std::size_t b1 = std::min(n - 1, b0 + pick(rng, 3));
    Rational o1 = pick(rng, 2) ? len(b1) : R(static_cast<std::int64_t>(1 + pick(rng, eighths(b1))), 8);
    if (b1 == b0 && o1 <= o0) o1 = len(b1);
    std::vector<std::size_t> staves{pick(rng, 2)};
    if (pick(rng, 3) == 0) staves = {0, 1};
    Selection r = range(w.d, s, b0, o0, b1, o1, staves);
    return r;
}

Selection random_source(Rng& rng, const World& w, const Score& s) {
    const Things t = things(w.d, s);
    switch (pick(rng, 8)) {
    case 0:
        if (!t.events.empty()) return single(t.events[pick(rng, t.events.size())]);
        break;
    case 1:
        if (t.events.size() >= 2) {
            std::vector<Id> ids;
            for (std::size_t k = 0, m = 2 + pick(rng, 3); k < m; ++k) ids.push_back(t.events[pick(rng, t.events.size())]);
            std::sort(ids.begin(), ids.end());
            ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
            return list(ids);
        }
        break;
    case 2:
        if (!t.attachments.empty()) {
            std::vector<Id> ids{t.attachments[pick(rng, t.attachments.size())]};
            if (pick(rng, 2)) ids.push_back(t.attachments[pick(rng, t.attachments.size())]);
            std::sort(ids.begin(), ids.end());
            ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
            return list(ids);
        }
        break;
    default: break;
    }
    return random_range(rng, w, s);
}

Selection random_destination(Rng& rng, const World& w, const Score& s) {
    const Things t = things(w.d, s);
    if (pick(rng, 3) == 0 && !t.events.empty()) return single(t.events[pick(rng, t.events.size())]);
    if (pick(rng, 5) == 0 && !t.notes.empty()) return single(t.notes[pick(rng, t.notes.size())]);
    return random_range(rng, w, s);
}

cl::Filter random_filter(Rng& rng) {
    cl::Filter f = cl::Filter::defaults();
    if (pick(rng, 4) == 0) f.voices = {pick(rng, 2) ? std::int64_t{1} : std::int64_t{2}};
    if (pick(rng, 5) == 0) {
        const cl::Category drop[] = {cl::Category::articulations, cl::Category::slurs, cl::Category::ties, cl::Category::grace_notes,
                                     cl::Category::dynamics, cl::Category::notes_rests};
        f.categories.erase(drop[pick(rng, 6)]);
    }
    return f;
}

std::string filter_params(const cl::Filter& f, std::map<std::string, std::string>& p) {
    std::string v, c;
    for (std::int64_t x : f.voices) v += (v.empty() ? "" : ",") + std::to_string(x);
    for (cl::Category k : f.categories) c += (c.empty() ? "" : ",") + std::string(cl::category_name(k));
    p["filterVoices"] = v;
    p["filterCategories"] = c;
    return v + "/" + c;
}

std::map<std::string, std::string> random_special(Rng& rng, std::string* key = nullptr) {
    std::map<std::string, std::string> p;
    std::string k;
    switch (pick(rng, 7)) {
    case 0: p["mode"] = k = "mergeChords"; break;
    case 1: p["mode"] = k = "insert"; break;
    case 2: p["pitch"] = k = "written"; break;
    case 3: p["times"] = std::to_string(2 + pick(rng, 2)), k = "times"; break;
    case 4: p["voiceMap"] = pick(rng, 2) ? "1:2,2:1" : "2:3,3:2", k = "voiceMap"; break;
    case 5: p["categories"] = pick(rng, 2) ? "articulations,dynamics,slurs" : "notes,ties", k = "categories"; break;
    default: p["appendBars"] = "on", k = "appendBars"; break;
    }
    if (pick(rng, 4) == 0) p["appendBars"] = "on";
    if (key) *key = k;
    return p;
}

bool live(const Score& s, const Selection& sel) {
    for (Id x : sel.ids)
        if (!s.find(x)) return false;
    if (sel.kind == SelectionKind::range) {
        if (!s.find(sel.flow) || !s.find(sel.start.bar) || !s.find(sel.end.bar)) return false;
        for (Id st : sel.staves)
            if (!s.find(st)) return false;
    }
    return true;
}

const char* const special_keys[] = {"mergeChords", "insert", "written", "times", "voiceMap", "categories", "appendBars"};

} // namespace

TEST_CASE("SPEC-021-R-222 clipboard synthetic fixture RNG draw order is stable") {
    // Explicit small goldens from the std::mt19937_64 seed and draw order;
    // they check both the resulting fixture and how far the stream advanced.
    Rng sounded_triplet(38);
    CHECK(random_bar(sounded_triplet, R(1, 4), false) == " 3:2/8[ 8D5 8Eb4 8G5 ]");
    CHECK(sounded_triplet() == 4352909757313782270ULL);
    Rng rest_triplet(1);
    CHECK(random_bar(rest_triplet, R(1, 4), false) == " 3:2/8[ 8C5 8r 8C5 ]");
    CHECK(rest_triplet() == 6472927700900931384ULL);

    Rng dynamic_seed(0);
    auto [dynamic_offset, dynamic_mark] = random_staff_mark(dynamic_seed);
    CHECK(dynamic_offset == R(1, 4));
    CHECK(dynamic_mark == dynamic(DynamicKind::mf));
    CHECK(dynamic_seed() == 729919693006235833ULL);
    Rng text_seed(4);
    auto [text_offset, text_mark] = random_staff_mark(text_seed);
    CHECK(text_offset == R(0));
    CHECK(text_mark == staff_text("dolce"));
    CHECK(text_seed() == 10961989281185213082ULL);
}

TEST_CASE("SPEC-021-R-222 seeded copy, cut and paste actions keep every invariant; undo and redo restore exactly") {
    const char* meters[] = {"4/4", "3/4", "6/8", "2/4", "12/8", "5/4", "2+2+3/8", "2/2", "9/8", "3/8"};
    const int shard = GENERATE(range(0, 10));
    if (const char* only = std::getenv("JUBELLE_PROPERTY_SHARD"); only && std::atoi(only) != shard) return;
    const std::uint64_t cases = cases_per_shard();
    Rng rng(0xc11bu + static_cast<std::uint64_t>(shard) * 7919u);
    const std::string meter_text = meters[shard];
    const bool change = shard % 2 == 1;
    World w = random_world(rng, meter_text, change);
    auto s = std::make_unique<ClipSession>(w.d.score);
    std::uint64_t committed = 0, refused = 0, unchanged = 0, serial_checks = 0;
    std::map<std::string, std::uint64_t> tried, done, reasons;
    for (std::uint64_t i = 0; i < cases; ++i) {
        // A new document every 200 actions, or when pastes with Add bars
        // have made it long (the checks after each step read the whole
        // document).
        if (i % 200 == 199 || s->score().children(w.d.flow, Slot::flow_bars).size() > 16 ||
            s->score().children(w.d.flow, Slot::flow_spanners).size() > 150) {
            s.reset();
            w = random_world(rng, meter_text, change);
            s = std::make_unique<ClipSession>(w.d.score);
        }
        const Score before = s->score();
        const std::string before_dump = Harness::dump_of(before);
        const std::size_t kind = pick(rng, 10);
        std::string id;
        std::map<std::string, std::string> params;
        std::string key;
        bool ok = false;
        cl::Filter f = random_filter(rng);
        if (kind <= 1) {
            // Cut.
            id = "edit.cut";
            s->selection = random_source(rng, w, before);
            filter_params(f, params);
            ++tried[id];
            ok = s->cut(params);
        } else if (kind == 2) {
            id = "edit.repeatSelection";
            s->selection = pick(rng, 3) ? random_range(rng, w, before) : random_source(rng, w, before);
            if (pick(rng, 3) == 0) params["appendBars"] = "on";
            filter_params(f, params);
            ++tried[id];
            ok = s->cmd(id, params);
        } else {
            // Copy, then paste or paste special elsewhere.
            s->selection = random_source(rng, w, before);
            if (!s->copy(f)) {
                ++tried["copy-refused"];
                continue;
            }
            const bool special = kind >= 7;
            id = special ? "edit.pasteSpecial" : "edit.paste";
            if (special) {
                params = random_special(rng, &key);
            } else if (pick(rng, 3) == 0) {
                params["appendBars"] = "on";
            }
            s->selection = random_destination(rng, w, before);
            ++tried[id];
            if (!key.empty()) ++tried[key];
            // R-016: the serialised fragment gives the same transaction.
            if (pick(rng, 10) == 0) {
                const CommandInfo* info = s->registry.find(id);
                std::map<std::string, std::string> a = params, b = params;
                for (const auto& [k, v] : info->parameter_defaults) a.emplace(k, v), b.emplace(k, v);
                b["fragment"] = cl::to_text(*cl::serialise(*s->clipboard.get()));
                CommandContext ca{before, s->selection, s->input, a, s->prefs}, cb{before, s->selection, s->input, b, s->prefs};
                auto pa = info->core(ca), pb = info->core(cb);
                REQUIRE(static_cast<bool>(pa) == static_cast<bool>(pb));
                if (pa) CHECK(pa->primitives == pb->primitives);
                ++serial_checks;
            }
            ok = s->cmd(id, params);
        }
        const Score after = s->score();
        INFO("shard " << shard << " (" << meter_text << ") case " << i << " command " << id << " " << key);
        if (!ok) {
            if (std::getenv("JUBELLE_TEST_VERBOSE") && s->last_failure.code == ErrorCode::model_invariant) {
                // A refusal by the validator: why (the core and stages by hand).
                const CommandInfo* info = s->registry.find(id);
                std::map<std::string, std::string> pr = params;
                for (const auto& [k, v] : info->parameter_defaults) pr.emplace(k, v);
                CommandContext ctx{before, s->selection, s->input, pr, s->prefs};
                auto p = info->core(ctx);
                std::string what = p ? "core ok" : "core refused";
                if (p) {
                    std::vector<Primitive> prims = p->primitives;
                    const PipelineStages st = cl::stages();
                    int stage_no = 0;
                    for (const Stage* stage : {&st.rhythm_tidy, &st.reference_repair}) {
                        auto mid = apply_all(before, prims);
                        if (!mid) { what = "primitives do not apply"; break; }
                        auto vm = find_document_violations(*mid);
                        what += " [before stage " + std::to_string(stage_no) + ": " + (vm && vm->empty() ? std::string("valid") : std::string(vm->front().invariant.view())) + "]";
                        ++stage_no;
                        StageContext sc{before, *mid, ctx};
                        if (!(*stage)(sc, prims)) { what = "stage refused"; break; }
                    }
                    auto fin = apply_all(before, prims);
                    if (fin) {
                        auto v = find_document_violations(*fin);
                        if (v && !v->empty()) {
                            what += " final " + std::string(v->front().invariant.view()) + " " + std::string(v->front().what.view());
                            const Id bad = v->front().object;
                            auto bm0 = BarMap::build(before, w.d.flow).value();
                            auto bm1 = BarMap::build(*fin, w.d.flow).value();
                            auto show_sp = [&](const Score& sc, const BarMap& bm) -> std::string {
                                ObjectRef o = sc.find(bad);
                                if (!o || !o->get_if<SpannerData>()) return "-";
                                const auto& sd = o->get<SpannerData>();
                                auto a = bm.flow_time(sd.ends.start.position), b = bm.flow_time(sd.ends.end.position);
                                auto r = [](const jubelle::core::Result<Rational>& x) { return x ? std::to_string(x->num()) + "/" + std::to_string(x->den()) : std::string("?"); };
                                return r(a) + ".." + r(b) + " kind " + std::to_string(sd.content.index());
                            };
                            what += " | before " + show_sp(before, bm0) + " after " + show_sp(*fin, bm1);
                            if (std::string(v->front().invariant.view()) == "SPEC-001-INV-014") {
                                ObjectRef bo = fin->find(bad);
                                if (bo && bo->get_if<VoiceData>()) {
                                    const Id cell = bo->parent;
                                    const Id bar = fin->find(cell)->get<CellData>().bar;
                                    const Id tl = fin->find(cell)->parent;
                                    const auto bi = bm1.index_of(bar);
                                    what += "\n  bad voice " + std::to_string(bo->get<VoiceData>().number) + " bar " + std::to_string(bi ? *bi : 999) + " staff " +
                                            std::to_string(std::find(w.d.timelines.begin(), w.d.timelines.end(), tl) - w.d.timelines.begin()) + " starts " +
                                            std::to_string(bm1.start_of(bi ? *bi : 0).num()) + "/" + std::to_string(bm1.start_of(bi ? *bi : 0).den());
                                }
                                what += "\n  sel kind " + std::to_string(static_cast<int>(s->selection.kind));
                                for (const auto& pc : s->clipboard.get()->pieces)
                                    what += "\n   piece st" + std::to_string(pc.staff) + " v" + std::to_string(pc.voice) + " role " + std::to_string(static_cast<int>(pc.role)) +
                                            " at " + std::to_string(pc.onset.num()) + "/" + std::to_string(pc.onset.den()) + " len " + std::to_string(pc.length.num()) + "/" +
                                            std::to_string(pc.length.den()) + (pc.tree.empty() ? std::string(" fill") : " kind " + std::to_string(static_cast<int>(pc.tree.front().kind())));
                                for (const auto& fs : s->clipboard.get()->staves) what += "\n   staff offset " + std::to_string(fs.offset);
                            }
                            if (std::string(v->front().invariant.view()) == "SPEC-001-INV-014")
                                for (std::size_t st = 0; st < 2; ++st)
                                    for (std::int64_t vv = 1; vv <= 2; ++vv)
                                        what += "\n  after s" + std::to_string(st) + "v" + std::to_string(vv) + " " + music(w.d, *fin, st, vv);
                            auto sel = s->selection;
                            if (sel.kind == SelectionKind::range) {
                                auto t0 = bm0.flow_time(Anchor{sel.start.bar, sel.start.offset, 0});
                                what += " | dest " + (t0 ? std::to_string(t0->num()) + "/" + std::to_string(t0->den()) : std::string("?"));
                            }
                            auto frag = s->clipboard.get();
                            what += " | frag D " + std::to_string(frag->duration.num()) + "/" + std::to_string(frag->duration.den());
                            for (const auto& pc : frag->pieces)
                                if (pc.role == cl::PieceRole::spanner)
                                    what += " sp(" + std::to_string(pc.onset.num()) + "/" + std::to_string(pc.onset.den()) + " len " + std::to_string(pc.length.num()) + "/" +
                                            std::to_string(pc.length.den()) + ")";
                        }
                    }
                }
                if (params.count("mode") && params["mode"] == "insert") {
                    // Insert time alone, at the same place and length.
                    auto frag = s->clipboard.get();
                    const CommandInfo* ins = s->registry.find("time.insert");
                    const Rational dd = frag->duration;
                    std::map<std::string, std::string> ip{{"length", std::to_string(dd.num()) + "/" + std::to_string(dd.den())}};
                    std::map<std::string, std::string> ipr = s->prefs;
                    ipr["insertScope"] = "selected";
                    Selection isel = s->selection;
                    if (isel.kind == SelectionKind::range) {
                        // As the paste does: from the start, the fragment's length, on the mapped staves.
                        auto bmx = BarMap::build(before, w.d.flow).value();
                        const Rational t0 = bmx.flow_time(Anchor{isel.start.bar, isel.start.offset, 0}).value();
                        const Rational t1 = std::min(bmx.length(), t0.add(dd).value());
                        const Anchor e = bmx.position_at(t1).value();
                        isel.end = RangeEnd{e.bar, e.offset};
                        const auto first = std::find(w.d.staves.begin(), w.d.staves.end(), isel.staves.front()) - w.d.staves.begin();
                        isel.staves.clear();
                        for (const auto& fs : frag->staves)
                            if (first + fs.offset < 2) isel.staves.push_back(w.d.staves[static_cast<std::size_t>(first + fs.offset)]);
                    }
                    CommandContext ic{before, isel, s->input, ip, ipr};
                    auto r = ins->core(ic);
                    if (r) {
                        std::vector<Primitive> prims = r->primitives;
                        const PipelineStages st = ed::stages();
                        for (const Stage* stage : {&st.rhythm_tidy, &st.reference_repair}) {
                            auto mid = apply_all(before, prims);
                            if (!mid) break;
                            StageContext sc{before, *mid, ic};
                            if (!(*stage)(sc, prims)) break;
                        }
                        auto fin = apply_all(before, prims);
                        auto v = fin ? find_document_violations(*fin) : decltype(find_document_violations(before))(jubelle::core::fail(ErrorCode::model_precondition));
                        what += std::string(" | insert time alone: ") + (v && !v->empty() ? std::string(v->front().invariant.view()) + " " + std::string(v->front().what.view()) : std::string("valid"));
                    } else {
                        what += " | insert time alone refused";
                    }
                }
                std::string ps;
                for (const auto& [k, v] : params) ps += k + "=" + v + " ";
                std::printf("[T-M02-06] invariant refusal %s %s: %s\n  s0v1 %s\n  s0v2 %s\n  s1v1 %s\n", id.c_str(), ps.c_str(), what.c_str(),
                            music(w.d, before, 0, 1).c_str(), music(w.d, before, 0, 2).c_str(), music(w.d, before, 1, 1).c_str());
            }
            ++refused;
            ++reasons[id + ":" + std::string(reason_id(s->last_failure.reason)) + ":" + std::to_string(static_cast<int>(s->last_failure.code))];
            REQUIRE(Harness::dump_of(after) == before_dump); // INV-01
            continue;
        }
        if (!s->last_change) {
            ++unchanged;
            REQUIRE(Harness::dump_of(after) == before_dump); // R-003
            continue;
        }
        ++committed;
        ++done[id];
        if (!key.empty()) ++done[key];
        auto violations = find_document_violations(after);
        REQUIRE(violations);
        if (!violations->empty()) {
            INFO(std::string(violations->front().invariant.view()) << " " << std::string(violations->front().what.view()));
            REQUIRE(violations->empty());
        }
        const std::string moves = check_moves(before, after, *s->last_change);
        INFO(moves);
        REQUIRE(moves.empty()); // R-231
        const std::string inc = check_incremental(before, after, *s->last_change);
        INFO(inc);
        REQUIRE(inc.empty()); // T-M02-04
        REQUIRE(live(after, s->selection)); // INV-10
        const std::string after_dump = Harness::dump_of(after);
        REQUIRE(s->run->editor->undo());
        REQUIRE(Harness::dump_of(s->score()) == before_dump);
        auto redone = s->run->editor->redo();
        if (!redone && std::getenv("JUBELLE_TEST_VERBOSE")) {
            std::string kinds;
            for (const Primitive& p : s->last_change->primitives) kinds += std::to_string(p.index());
            std::printf("[T-M02-06] redo failed (code %d): primitive kinds %s\n", static_cast<int>(redone.error().code), kinds.c_str());
            auto again = apply_all(before, s->last_change->primitives);
            std::printf("[T-M02-06] re-applying the change to the state before: %s\n", again ? "ok" : "fails");
            if (again) {
                auto full = find_document_violations(*again);
                auto inc = find_incremental_violations(before, *again, s->last_change->primitives);
                std::printf("[T-M02-06]   full violations %zu, incremental %zu\n", full ? full->size() : 999,
                            inc ? inc->violations.size() : 999);
                // The same redo on a fresh document holding the state before.
                Run fresh(s->score());
                ChangeSet steps = *s->last_change;
                steps.document = fresh.score().document_id();
                auto r = fresh.document->redo(steps);
                std::printf("[T-M02-06]   redo on a fresh document: %s\n", r ? "ok" : std::to_string(static_cast<int>(r.error().code())).c_str());
            }
            if (!again) {
                Score cur = before;
                for (std::size_t k = 0; k < s->last_change->primitives.size(); ++k) {
                    auto next = apply_primitive(cur, s->last_change->primitives[k]);
                    if (!next) {
                        std::printf("[T-M02-06]   primitive %zu (kind %zu) fails\n", k, s->last_change->primitives[k].index());
                        break;
                    }
                    cur = std::move(next).value();
                }
            }
        }
        REQUIRE(redone);
        REQUIRE(Harness::dump_of(s->score()) == after_dump);
    }
    // Coverage (R-222): every command and every paste-special parameter
    // was committed at least once.
    for (const char* c : {"edit.cut", "edit.paste", "edit.pasteSpecial", "edit.repeatSelection"}) {
        INFO("never committed: " << c);
        CHECK(done[c] > 0);
    }
    for (const char* k : special_keys) {
        INFO("paste special never committed with: " << k);
        CHECK(done[k] > 0);
    }
    CHECK(serial_checks > 0);
    CHECK(committed > cases / 4);
    std::string why, per;
    for (const auto& [k, v] : reasons) why += " " + k + "=" + std::to_string(v);
    for (const auto& [k, v] : done) per += " " + k + "=" + std::to_string(v);
    UNSCOPED_INFO("[T-M02-06] shard " << shard << " (" << meter_text << (change ? ", meter change" : "") << "): " << cases << " actions, committed "
                                      << committed << ", refused " << refused << ", unchanged " << unchanged << "; refusals:" << why
                                      << "; committed:" << per);
    if (std::getenv("JUBELLE_TEST_VERBOSE"))
        std::printf("[T-M02-06] shard %d (%s%s): %llu actions, committed %llu, refused %llu, unchanged %llu, serial checks %llu;%s;%s\n", shard,
                    meter_text.c_str(), change ? ", meter change" : "", static_cast<unsigned long long>(cases),
                    static_cast<unsigned long long>(committed), static_cast<unsigned long long>(refused),
                    static_cast<unsigned long long>(unchanged), static_cast<unsigned long long>(serial_checks), why.c_str(), per.c_str());
    s.reset();
}

TEST_CASE("SPEC-021-INV-06 copy, cut and paste are deterministic, including IDs") {
    std::string dumps[2];
    for (int k = 0; k < 2; ++k) {
        Rng seed(91);
        World w = random_world(seed, "4/4", true);
        Rng rng(4242);
        auto s = std::make_unique<ClipSession>(w.d.score);
        for (int i = 0; i < 300; ++i) {
            const Score cur = s->score();
            // Enough once pastes have made the document long or crowded with
            // spanners (each step then costs more than it tells).
            if (cur.children(w.d.flow, Slot::flow_bars).size() > 16 || cur.children(w.d.flow, Slot::flow_spanners).size() > 150) break;
            s->selection = random_source(rng, w, cur);
            if (!s->copy()) continue;
            s->selection = random_destination(rng, w, cur);
            if (pick(rng, 2)) s->cmd("edit.paste");
            else s->cmd("edit.pasteSpecial", random_special(rng));
        }
        dumps[k] = Harness::dump_of(s->score());
        INFO("commits " << s->run->editor->history().current());
        CHECK(s->run->editor->history().current() > 20);
    }
    CHECK(dumps[0] == dumps[1]);
}
