// Property tests of editing existing music (SPEC-021-R-222; INV-01 to
// INV-04, INV-06, INV-10; R-231), T-M02-05: seeded random editing actions,
// drawn from every section 9 command with random selections (events,
// notes, lists, ranges, tuplets, grace chords) and parameters, on random
// documents in ten meters. After each committed command: the full
// validator finds nothing (every SPEC-001 invariant it checks, including
// full voices, INV-014), the incremental validator (T-M02-04) agrees with
// it, no ID is deleted and re-created and kept objects that change voice
// were moved with Move (R-231), the selection refers only to live objects
// after remapping (INV-10), undo restores the document exactly and redo
// restores the result exactly (SPEC-020-R-102). A refused command changes
// nothing (INV-01). A coverage check fails if a command was never tried.
//
// 10^5 actions in optimised builds (10 seeded shards); JUBELLE_PROPERTY_CASES
// sets the total (T-M01-13's TSan preset sets 10 000).
#include "edit_support.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <random>

using namespace etest;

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

// Random bar content as item notation (rhythm_support.h): values that fill
// the bar, pitches, rests, ties to a repeated pitch, sometimes a triplet.
std::string random_bar(Rng& rng, Rational bar, bool sparse) {
    struct V {
        const char* text;
        Rational len;
    };
    const V values[] = {{"16", R(1, 16)}, {"8", R(1, 8)}, {"8.", R(3, 16)}, {"4", R(1, 4)},
                        {"4.", R(3, 8)},  {"2", R(1, 2)}, {"2.", R(3, 4)},  {"1", R(1)}};
    const char* pitches[] = {"C4", "D4", "E4", "F4", "G4", "A4", "C5", "E5", "G5", "F#4", "Eb4", "D5"};
    std::string out;
    Rational t;
    std::string tie_pitch;
    while (t < bar) {
        const Rational left = minus(bar, t);
        if (tie_pitch.empty() && pick(rng, 9) == 0 && left >= R(1, 4) && over(t, R(1, 8)).is_integer()) {
            out += std::string(" 3:2/8[ 8") + pitches[pick(rng, 12)] + (pick(rng, 3) ? std::string(" 8") + pitches[pick(rng, 12)] : std::string(" 8r")) + " 8" +
                   pitches[pick(rng, 12)] + " ]";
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
        else if (pick(rng, 5) == 0) kind = std::string(pitches[pick(rng, 12)]) + "," + pitches[pick(rng, 12)];
        else kind = pitches[pick(rng, 12)];
        if (kind.find(',') != std::string::npos) {
            // no duplicate spelled pitches in a chord (M INV-018)
            const auto comma = kind.find(',');
            if (kind.substr(0, comma) == kind.substr(comma + 1)) kind = kind.substr(0, comma);
        }
        tie_pitch.clear();
        const bool tie = kind != "r" && kind.find(',') == std::string::npos && plus(t, v.len) < bar && pick(rng, 6) == 0;
        out += std::string(" ") + v.text + kind + (tie ? "~" : "");
        if (tie) tie_pitch = kind;
        t = plus(t, v.len);
    }
    return out;
}

Doc random_doc(Rng& rng, const std::string& meter_text) {
    Doc d = doc(meter_text, 4, 2);
    const Rational bar = meter_bar_duration(meter(meter_text)).value();
    for (std::size_t st = 0; st < 2; ++st)
        for (std::size_t b = 0; b < 4; ++b) {
            if (pick(rng, 5) == 0) continue; // absent cell
            for (int attempt = 0; attempt < 5; ++attempt) {
                Doc trial = d;
                fill(trial, st, b, 1, random_bar(rng, bar, false));
                if (pick(rng, 4) == 0) fill(trial, st, b, 2, random_bar(rng, bar, true));
                auto v = find_document_violations(trial.score);
                if (v && v->empty()) {
                    d = std::move(trial);
                    break;
                }
            }
        }
    // Grace notes on some chords (before or after), so that the grace
    // commands have work.
    for (Id tl : d.timelines)
        for (Id c : std::vector<Id>(d.score.children(tl, Slot::timeline_cells).begin(), d.score.children(tl, Slot::timeline_cells).end()))
            for (Id v : d.score.children(c, Slot::cell_voices))
                for (Id ev : std::vector<Id>(d.score.children(v, Slot::voice_items).begin(), d.score.children(v, Slot::voice_items).end())) {
                    const auto* ed = d.score.find(ev)->get_if<EventData>();
                    if (!ed || ed->variant != EventVariant::chord || pick(rng, 6) != 0) continue;
                    Score trial = d.score;
                    const Id g = Id::from_value(trial.allocator().next_value());
                    apply_all_to(trial, {AllocateIdsPrimitive{3}});
                    const Id ge = Id::from_value(g.value() + 1), gn = Id::from_value(g.value() + 2);
                    GraceGroupData gd;
                    gd.position = pick(rng, 4) ? GracePosition::before : GracePosition::after;
                    gd.events = {ge};
                    EventData chord;
                    chord.variant = EventVariant::chord;
                    chord.value = NoteValue{BaseValue::eighth, 0};
                    chord.notes = {gn};
                    Subtree tree{{g, ev, Slot::event_grace_groups, gd}, {ge, g, Slot::grace_events, chord}, {gn, ge, Slot::event_notes, note("D5")}};
                    apply_all_to(trial, {CreatePrimitive{ev, Slot::event_grace_groups, 0, tree}});
                    auto viol = find_document_violations(trial);
                    if (viol && viol->empty()) d.score = std::move(trial);
                }
    must_be_valid(d.score);
    return d;
}

// Everything a selection may name.
struct Things {
    std::vector<Id> events, notes, tuplets, graces, attachments;
};
void walk_items(const Score& s, Id container, Slot slot, Things& out) {
    for (Id x : s.children(container, slot)) {
        ObjectRef o = s.find(x);
        if (const auto* e = o->get_if<EventData>()) {
            out.events.push_back(x);
            for (Id n : e->notes) {
                out.notes.push_back(n);
                for (Id a : s.children(n, Slot::note_attachments)) out.attachments.push_back(a);
            }
            for (Id a : e->attachments) out.attachments.push_back(a);
            for (Id g : e->grace_groups)
                for (Id ge : s.children(g, Slot::grace_events)) out.graces.push_back(ge);
        } else if (o->get_if<TupletData>()) {
            out.tuplets.push_back(x);
            walk_items(s, x, Slot::tuplet_items, out);
        } else {
            walk_items(s, x, Slot::tremolo_items, out);
        }
    }
}
Things things(const Doc& d, const Score& s) {
    Things out;
    for (Id tl : d.timelines)
        for (Id c : s.children(tl, Slot::timeline_cells))
            for (Id v : s.children(c, Slot::cell_voices)) walk_items(s, v, Slot::voice_items, out);
    return out;
}

Selection random_selection(Rng& rng, const Doc& d, const Score& s, const std::string& meter_text) {
    const Things t = things(d, s);
    const Rational bar = meter_bar_duration(meter(meter_text)).value();
    const std::size_t bars = s.children(d.flow, Slot::flow_bars).size();
    switch (pick(rng, 10)) {
    case 0:
    case 1:
    case 2:
        if (!t.events.empty()) return single(t.events[pick(rng, t.events.size())]);
        break;
    case 3:
        if (!t.notes.empty()) return single(t.notes[pick(rng, t.notes.size())]);
        break;
    case 4:
        if (t.events.size() >= 2) {
            std::vector<Id> ids;
            for (std::size_t k = 0, n = 2 + pick(rng, 3); k < n; ++k) ids.push_back(t.events[pick(rng, t.events.size())]);
            std::sort(ids.begin(), ids.end());
            ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
            return list(ids);
        }
        break;
    case 5:
        if (!t.tuplets.empty()) return single(t.tuplets[pick(rng, t.tuplets.size())]);
        break;
    case 6:
        if (!t.graces.empty()) return single(t.graces[pick(rng, t.graces.size())]);
        if (!t.attachments.empty()) return single(t.attachments[pick(rng, t.attachments.size())]);
        break;
    default: break;
    }
    // A range on an eighth grid (or whole bars), one or both staves.
    const std::size_t b0 = pick(rng, bars);
    const std::int64_t eighths = over(bar, R(1, 8)).num() / over(bar, R(1, 8)).den();
    Rational o0 = pick(rng, 2) ? Rational() : R(static_cast<std::int64_t>(pick(rng, static_cast<std::size_t>(eighths))), 8);
    std::size_t b1 = std::min(bars - 1, b0 + pick(rng, 2));
    Rational o1 = pick(rng, 2) ? bar : R(static_cast<std::int64_t>(1 + pick(rng, static_cast<std::size_t>(eighths))), 8);
    if (b1 == b0 && o1 <= o0) o1 = bar;
    std::vector<std::size_t> staves{pick(rng, 2)};
    if (pick(rng, 3) == 0) staves = {0, 1};
    return range(d, s, b0, o0, b1, o1, staves);
}

struct Action {
    std::string id;
    std::map<std::string, std::string> params;
};

const char* const command_ids[] = {
    "duration.set", "duration.dot", "duration.halve", "duration.double", "edit.delete", "bars.clear", "time.insert", "time.delete",
    "voice.move", "voice.exchange", "percussion.resetVoice", "chord.addPitch", "chord.keepTop", "chord.keepBottom",
    "chord.deleteTop", "chord.deleteBottom", "event.staffShift", "note.notehead", "event.stem", "element.visible", "element.cue",
    "element.colour", "tie.remove", "tie.selection", "tie.join", "note.split", "tuplet.createRange", "tuplet.remove",
    "tuplet.ratio", "tuplet.display", "tuplet.select", "grace.kind", "grace.value", "grace.side", "grace.delete",
    "grace.playback", "grace.makeReal", "grace.makeGrace", "beam.set", "beam.reset", "beam.together", "beam.feather",
    "marking.add"};

Action random_action(Rng& rng) {
    const std::size_t n = sizeof(command_ids) / sizeof(command_ids[0]);
    Action a{command_ids[pick(rng, n)], {}};
    const char* values[] = {"1", "2", "4", "8", "16"};
    if (a.id == "duration.set" || a.id == "grace.value") {
        a.params["value"] = values[pick(rng, 5)];
        a.params["dots"] = std::to_string(pick(rng, 3) == 0 ? 1 : 0);
    } else if (a.id == "time.insert") {
        if (pick(rng, 2)) a.params["value"] = values[1 + pick(rng, 4)];
        else a.params["length"] = pick(rng, 2) ? "3/8" : "1/4";
    } else if (a.id == "voice.move") {
        a.params["voice"] = std::to_string(1 + pick(rng, 3));
    } else if (a.id == "voice.exchange") {
        a.params["first"] = "1";
        a.params["second"] = std::to_string(2 + pick(rng, 2));
    } else if (a.id == "chord.addPitch") {
        a.params["letter"] = std::string(1, "CDEFGAB"[pick(rng, 7)]);
    } else if (a.id == "event.staffShift") {
        const char* dirs[] = {"up", "down", "reset"};
        a.params["direction"] = dirs[pick(rng, 3)];
    } else if (a.id == "note.notehead") {
        a.params["glyph"] = pick(rng, 2) ? "noteheadXBlack" : "auto";
    } else if (a.id == "event.stem") {
        const char* dirs[] = {"auto", "up", "down"};
        a.params["direction"] = dirs[pick(rng, 3)];
    } else if (a.id == "element.visible" || a.id == "element.cue") {
        a.params["value"] = pick(rng, 2) ? "on" : "off";
    } else if (a.id == "element.colour") {
        a.params["colour"] = pick(rng, 2) ? "#3366cc" : "auto";
    } else if (a.id == "note.split") {
        const char* at[] = {"1/8", "1/16", "1/4", "3/16"};
        if (pick(rng, 3)) a.params["at"] = at[pick(rng, 4)];
    } else if (a.id == "tuplet.createRange") {
        const char* ratios[][2] = {{"3", "2"}, {"5", "4"}, {"3", "2"}, {"6", "4"}, {"2", "3"}};
        const auto& r = ratios[pick(rng, 5)];
        a.params["actual"] = r[0];
        a.params["normal"] = r[1];
    } else if (a.id == "tuplet.ratio") {
        const char* ratios[][3] = {{"6", "4", "16"}, {"3", "2", "8"}, {"5", "4", "16"}, {"3", "2", "4"}};
        const auto& r = ratios[pick(rng, 4)];
        a.params["actual"] = r[0];
        a.params["normal"] = r[1];
        a.params["unit"] = r[2];
    } else if (a.id == "tuplet.display") {
        a.params["number"] = pick(rng, 2) ? "ratio" : "actual";
        a.params["bracket"] = pick(rng, 2) ? "on" : "auto";
    } else if (a.id == "grace.kind") {
        a.params["kind"] = pick(rng, 2) ? "appoggiatura" : "acciaccatura";
    } else if (a.id == "grace.playback") {
        a.params["placement"] = pick(rng, 2) ? "onBeat" : "auto";
    } else if (a.id == "beam.set") {
        const char* modes[] = {"begin", "continue", "breakAll", "breakTo", "none", "auto"};
        a.params["mode"] = modes[pick(rng, 6)];
    } else if (a.id == "beam.feather") {
        a.params["style"] = pick(rng, 2) ? "accelerando" : "none";
    } else if (a.id == "marking.add") {
        const char* kinds[] = {"staccato", "accent", "tenuto", "portato", "marcato", "fermata", "trill", "fall", "doit",
                               "arpeggio", "breath", "caesura", "fingering:2", "string:3", "tremolo:3", "harmonic", "upBow"};
        a.params["kind"] = kinds[pick(rng, 17)];
    }
    return a;
}

std::map<std::string, std::string> random_prefs(Rng& rng) {
    std::map<std::string, std::string> p;
    if (pick(rng, 3) == 0) p["rippleBoundary"] = "endOfFlow";
    if (pick(rng, 4) == 0) p["insertScope"] = pick(rng, 2) ? "staff" : "selected";
    if (pick(rng, 6) == 0) p["secondaryVoiceFill"] = "spaces";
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

} // namespace

TEST_CASE("SPEC-021-R-222 seeded editing actions keep every invariant; undo and redo restore exactly") {
    const char* meters[] = {"4/4", "3/4", "6/8", "2/4", "12/8", "5/4", "2+2+3/8", "2/2", "9/8", "3/8"};
    const int shard = GENERATE(range(0, 10));
    const std::uint64_t cases = cases_per_shard();
    Rng rng(0x5e9u + static_cast<std::uint64_t>(shard) * 104729u);
    const std::string meter_text = meters[shard];
    Doc d = random_doc(rng, meter_text);
    std::unique_ptr<EditSession> s = std::make_unique<EditSession>(d.score);
    std::uint64_t committed = 0, refused = 0, unchanged = 0;
    std::map<std::string, std::uint64_t> tried, done;
    std::map<std::string, std::uint64_t> reasons;
    for (std::uint64_t i = 0; i < cases; ++i) {
        if (i % 250 == 249) {
            s.reset();
            d = random_doc(rng, meter_text);
            s = std::make_unique<EditSession>(d.score);
        }
        const Score before = s->score();
        const std::string before_dump = Harness::dump_of(before);
        Doc view = d;
        view.score = before;
        s->selection = random_selection(rng, view, before, meter_text);
        s->prefs = random_prefs(rng);
        const Action a = random_action(rng);
        ++tried[a.id];
        const auto node_before = s->run->editor->history().current();
        const bool ok = s->cmd(a.id, a.params);
        const Score after = s->score();
        INFO("shard " << shard << " (" << meter_text << ") case " << i << " command " << a.id);
        if (!ok) {
            ++refused;
            ++reasons[std::string(reason_id(s->last_failure.reason))];
            if (s->last_failure.reason == Reason::none)
                ++reasons[a.id + ":" + std::to_string(static_cast<int>(s->last_failure.code))];
            if (std::getenv("JUBELLE_TEST_VERBOSE") && s->last_failure.code != ErrorCode::model_precondition) {
                std::string params;
                for (const auto& [k, v] : a.params) params += k + "=" + v + " ";
                for (const auto& [k, v] : s->prefs) params += k + "=" + v + " ";
                std::string sel = std::to_string(static_cast<int>(s->selection.kind));
                for (Id x : s->selection.ids) sel += " " + std::to_string(x.value());
                if (s->selection.kind == SelectionKind::range) {
                    sel += " bar " + std::to_string(s->selection.start.bar.value()) + "+" + std::to_string(s->selection.start.offset.num()) + "/" +
                           std::to_string(s->selection.start.offset.den()) + " to bar " + std::to_string(s->selection.end.bar.value()) + "+" +
                           std::to_string(s->selection.end.offset.num()) + "/" + std::to_string(s->selection.end.offset.den());
                    for (Id st : s->selection.staves) sel += " staff " + std::to_string(st.value());
                }
                std::printf("[T-M02-05] %s\n", diagnose(before, s->selection, a.id, a.params, s->prefs).c_str());
                std::printf("[T-M02-05] %s code %d: %s| sel %s\n  staff0 v1 %s\n  staff0 v2 %s\n  staff1 v1 %s\n  staff1 v2 %s\n", a.id.c_str(),
                            static_cast<int>(s->last_failure.code), params.c_str(), sel.c_str(), music(d, before, 0, 1).c_str(),
                            music(d, before, 0, 2).c_str(), music(d, before, 1, 1).c_str(), music(d, before, 1, 2).c_str());
            }
            REQUIRE(Harness::dump_of(after) == before_dump); // INV-01
            continue;
        }
        if (s->run->editor->history().current() == node_before) {
            ++unchanged;
            REQUIRE(Harness::dump_of(after) == before_dump); // R-003
            continue;
        }
        ++committed;
        ++done[a.id];
        auto violations = find_document_violations(after);
        REQUIRE(violations);
        if (!violations->empty()) {
            INFO(std::string(violations->front().invariant.view()) << " " << std::string(violations->front().what.view()));
            INFO(music(d, before, 0, 1) << "  ->  " << music(d, after, 0, 1));
            REQUIRE(violations->empty());
        }
        REQUIRE(s->last_change);
        const std::string moves = check_moves(before, after, *s->last_change);
        INFO(moves);
        REQUIRE(moves.empty()); // R-231
        const std::string inc = check_incremental(before, after, *s->last_change);
        INFO(inc);
        REQUIRE(inc.empty()); // T-M02-04
        REQUIRE(live(after, s->selection)); // INV-10
        // SPEC-020-R-102: undo restores, redo restores.
        const std::string after_dump = Harness::dump_of(after);
        REQUIRE(s->run->editor->undo());
        REQUIRE(Harness::dump_of(s->score()) == before_dump);
        REQUIRE(s->run->editor->redo());
        REQUIRE(Harness::dump_of(s->score()) == after_dump);
    }
    // Coverage (R-222): every command of section 9 was tried.
    for (const char* id : command_ids) {
        INFO("never tried: " << id);
        CHECK(tried[id] > 0);
    }
    std::string why;
    for (const auto& [k, v] : reasons) why += " " + (k.empty() ? std::string("other") : k) + "=" + std::to_string(v);
    std::string per;
    for (const auto& [k, v] : done) per += " " + k + "=" + std::to_string(v);
    INFO("refusals:" << why);
    CHECK(committed > cases / 5);
    UNSCOPED_INFO("[T-M02-05] shard " << shard << " (" << meter_text << "): " << cases << " actions, committed " << committed
                                      << ", refused " << refused << ", unchanged " << unchanged << "; refusals:" << why
                                      << "; committed by command:" << per);
    if (std::getenv("JUBELLE_TEST_VERBOSE"))
        std::printf("[T-M02-05] shard %d (%s): %llu actions, committed %llu, refused %llu, unchanged %llu;%s;%s\n", shard,
                    meter_text.c_str(), static_cast<unsigned long long>(cases), static_cast<unsigned long long>(committed),
                    static_cast<unsigned long long>(refused), static_cast<unsigned long long>(unchanged), why.c_str(), per.c_str());
    s.reset();
}

TEST_CASE("SPEC-021-INV-06 editing commands are deterministic, including IDs") {
    Rng seed(77);
    const Doc d = random_doc(seed, "4/4");
    std::string dumps[2];
    for (int k = 0; k < 2; ++k) {
        Rng rng(1234);
        auto s = std::make_unique<EditSession>(d.score);
        for (int i = 0; i < 400; ++i) {
            Doc view = d;
            view.score = s->score();
            s->selection = random_selection(rng, view, view.score, "4/4");
            s->prefs = random_prefs(rng);
            const Action a = random_action(rng);
            s->cmd(a.id, a.params);
        }
        dumps[k] = Harness::dump_of(s->score());
    }
    CHECK(dumps[0] == dumps[1]);
}
