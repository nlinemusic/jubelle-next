#include "jubelle/selection/selection.h"
#include "simple_filter_internal.h"

#include <algorithm>
#include <limits>
#include <set>
#include <type_traits>
#include <tuple>

namespace jubelle::selection {
namespace {
using namespace model;
template<class R, class T> bool has(const R& items, const T& value) {
    return std::find(items.begin(), items.end(), value) != items.end();
}
template<class T> const T* data(const Score& score, Id id) {
    ObjectRef object = score.find(id);
    return object ? object->get_if<T>() : nullptr;
}
// Compare exact classes without multiplying a large denominator by 12.
// Rational is reduced, so the fractional remainder stays reduced too.
auto chromatic_class(PitchClass p) {
    const auto n = p.alteration.num(), d = p.alteration.den();
    auto whole = letter_semitone(p.letter) + n / d;
    auto remainder = n % d;
    if (remainder < 0) { remainder += d; --whole; }
    return std::tuple{(whole + 12) % 12, remainder, d};
}
using LocalMeters = std::map<std::pair<Id, Id>, std::map<std::size_t, const Meter*>>;

LocalMeters local_meters(const Score& score, const std::map<Id, BarMap>& maps) {
    LocalMeters locals;
    for (const auto& [flow, bars] : maps) {
        for (Id timeline : score.children(flow, Slot::flow_staff_timelines)) {
            const auto* t = data<StaffTimelineData>(score, timeline);
            if (!t) continue;
            for (Id change : t->local_meters) {
                const auto* m = data<LocalMeterChangeData>(score, change);
                if (!m) continue;
                if (auto i = bars.index_of(m->position.bar)) locals[{flow, t->staff}][*i] = &m->meter;
            }
        }
    }
    return locals;
}

// R-70: global numbering is supplied by the model. Local meters share
// bar boundaries but can group the same duration into different beats.
std::optional<BarBeat> beat_at(const Score& score, const BarMap& bars, Id staff,
                               Rational time, const LocalMeters& locals) {
    const auto pos = bars.position_at(time);
    if (!pos) return {};
    const auto index = bars.index_of(pos->bar);
    if (!index) return {};
    const Meter* local = nullptr;
    const auto found = locals.find({bars.flow(), staff});
    if (found != locals.end()) {
        auto change = found->second.upper_bound(*index);
        if (change != found->second.begin()) local = (--change)->second;
    }
    if (!local) {
        const auto global = bars.bar_and_beat(*pos);
        if (!global) return {};
        return *global;
    }
    BarBeat result;
    result.beat_offset = pos->offset;
    if (local->open) return result;
    const auto beats = meter_beats(*local);
    const auto total = meter_bar_duration(*local);
    if (!beats || beats->empty() || !total || total->sign() <= 0) return {};
    if (*index == 0) {
        const auto pickup = has_pickup(score, bars.flow());
        if (!pickup) return {};
        if (*pickup) {
            const auto remaining = bars.duration_of(0).subtract(pos->offset);
            if (!remaining) return {};
            const auto shifted = total->subtract(*remaining);
            if (!shifted) return {};
            result.beat_offset = *shifted;
        }
    }
    if (result.beat_offset >= *total) {
        const auto quotient = result.beat_offset.divide(*total);
        if (!quotient) return {};
        const auto cycles = quotient->num() / quotient->den();
        const auto count = static_cast<std::int64_t>(beats->size());
        if (cycles > (std::numeric_limits<std::int64_t>::max() - count) / count) return {};
        result.beat += cycles * count;
        const auto whole_cycles = Rational::from_integer(cycles);
        if (!whole_cycles) return {};
        const auto elapsed = total->multiply(*whole_cycles);
        if (!elapsed) return {};
        const auto rest = result.beat_offset.subtract(*elapsed);
        if (!rest) return {};
        result.beat_offset = *rest;
    }
    for (const auto width : *beats) {
        if (result.beat_offset < width) return result;
        const auto rest = result.beat_offset.subtract(width);
        if (!rest) return {};
        result.beat_offset = *rest;
        ++result.beat;
    }
    return {};
}

bool note_target(Target t) { return t == Target::notes || t == Target::pitched_notes; }
bool musical_target(Target t) {
    return note_target(t) || t == Target::chords || t == Target::rests || t == Target::events;
}
bool ascii(const std::string& s) {
    return std::all_of(s.begin(), s.end(), [](unsigned char c){ return c < 128; });
}
std::string fold(std::string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}
template<class T> bool relation_matches(Relation r, const T& value, const std::vector<T>& limits) {
    switch (r) {
    case Relation::equal: case Relation::enharmonic: return has(limits, value);
    case Relation::less: return value < limits.front();
    case Relation::at_most: return value <= limits.front();
    case Relation::greater: return value > limits.front();
    case Relation::at_least: return value >= limits.front();
    case Relation::between: return value >= limits.front() && value <= limits.back();
    }
    return false;
}
bool valid_relation(Relation relation, std::size_t size, bool enharmonic = false) {
    switch (relation) {
    case Relation::equal: return size != 0;
    case Relation::enharmonic: return enharmonic && size != 0;
    case Relation::less: case Relation::at_most: case Relation::greater: case Relation::at_least:
        return size == 1;
    case Relation::between: return size == 2;
    }
    return false;
}
template<class T> bool valid_order(Relation r, const std::vector<T>& values) {
    return r != Relation::between || values.size() != 2 || values.front() <= values.back();
}
template<class Enum> bool enum_values(const std::vector<Enum>& values, Enum last) {
    return !values.empty() && std::all_of(values.begin(), values.end(), [=](Enum v) {
        return static_cast<unsigned>(v) <= static_cast<unsigned>(last);
    });
}
std::optional<SpelledPitch> pitch_for(const Score& score, const NoteData& note, Id staff, PitchBasis basis) {
    if (note.kind != PitchKind::pitched) return {};
    if (basis == PitchBasis::sounding) return note.pitch;
    if (note.written_override) return *note.written_override;
    ObjectRef s = score.find(staff);
    const auto* instrument = s ? data<InstrumentData>(score, s->parent) : nullptr;
    if (!instrument) return {};
    const auto inverse = instrument->transposition.negated();
    if (!inverse) return {};
    const auto pitch = transpose(note.pitch, *inverse);
    if (!pitch) return {};
    return *pitch;
}
} // namespace

std::optional<Selection> Index::tie_chain(Id member) const {
    if (!data<NoteData>(score_, member) || !location(member)) return {};
    std::map<Id, Id> previous;
    for (Id id : ordered_) {
        const auto* n = data<NoteData>(score_, id);
        if (n && n->tie_target.is_valid()) previous.emplace(n->tie_target, id);
    }
    Id head = member;
    for (std::size_t count = 0; previous.contains(head); ++count) {
        if (count >= previous.size()) return {};
        head = previous.at(head);
    }
    std::vector<Id> chain;
    for (Id id = head; id.is_valid();) {
        const auto* n = data<NoteData>(score_, id);
        if (!n || chain.size() >= ordered_.size()) return {};
        chain.push_back(id);
        id = n->tie_target;
    }
    return list(chain, member);
}

std::optional<Query> Index::derive(const Selection& seeds, const Selection& current,
                                   SeedProperty property, SeedScope scope,
                                   std::optional<PitchBasis> basis) const {
    using P = SeedProperty;
    using S = SeedScope;
    if (!fresh(seeds) || !fresh(current) || seeds.ids().empty() ||
        static_cast<unsigned>(scope) > static_cast<unsigned>(S::range) ||
        static_cast<unsigned>(property) > static_cast<unsigned>(P::beat) ||
        (scope == S::range && !current.range())) return {};
    if ((property == P::pitch || property == P::pitch_class) != basis.has_value()) return {};
    if (basis && *basis != PitchBasis::written && *basis != PitchBasis::sounding) return {};
    Query q;
    q.pitch_basis = basis;
    q.scope.current_selection = scope == S::selection || scope == S::range;
    const auto append = [](auto& v, auto x) { if (!has(v, x)) v.push_back(x); };
    std::optional<Target> target;
    std::optional<bool> grace;
    std::optional<Id> voice_staff;
    ValueCriterion values;
    VoiceCriterion voices;
    PitchCriterion pitches{Relation::equal, {}};
    PitchClassCriterion classes;
    ArticulationCriterion marks;
    DynamicCriterion dynamics;
    const auto locals = property == P::beat ? local_meters(score_, bars_) : LocalMeters{};
    BeatCriterion numbers{BeatMatch::number};
    std::optional<Rational> offset;
    for (Id id : seeds.ids()) {
        const auto* l = location(id);
        if (!l || !l->ordinal) return {};
        const auto* note = data<NoteData>(score_, id);
        const auto* event = data<EventData>(score_, l->event);
        const auto* a = data<AttachmentData>(score_, id);
        Target type;
        if (note) {
            type = Target::notes;
            if (grace && *grace != l->grace) return {};
            grace = l->grace;
            if (property == P::same_kind) {
                if (note->kind != PitchKind::pitched) return {};
                type = Target::pitched_notes;
            }
        } else if (property != P::similar && property != P::same_kind) return {};
        else if (a && alt_holds<Articulation>(a->content)) {
            type = Target::articulations;
            append(marks.values, alt_get<Articulation>(a->content).kind);
        } else if (a && alt_holds<Dynamic>(a->content)) {
            type = Target::dynamics;
            if (property == P::same_kind) append(dynamics.values, alt_get<Dynamic>(a->content).kind);
        } else if (event && id == l->event && event->variant == EventVariant::rest && property == P::similar)
            type = Target::rests;
        else return {};
        if (target && *target != type) return {};
        target = type;
        if (scope == S::staff || scope == S::staff_voice || property == P::staff) {
            if (!real_staff(l->staff)) return {};
            append(q.scope.staves, l->staff);
        }
        if (scope == S::instrument && property != P::staff) {
            ObjectRef staff = score_.find(l->staff);
            if (!staff || !real_staff(l->staff)) return {};
            for (Id st : score_.children(staff->parent, Slot::instrument_staves))
                if (real_staff(st)) append(q.scope.staves, st);
            if (q.scope.staves.empty()) return {};
        }
        if (scope == S::staff_voice || property == P::voice) {
            if (!l->voice || (voice_staff && *voice_staff != l->staff)) return {};
            if (scope == S::staff_voice) voice_staff = l->staff;
            append(voices.values, *l->voice);
        }
        if (property == P::value) {
            if (!event) return {};
            append(values.values, event->value);
        } else if (basis) {
            const auto pitch = pitch_for(score_, *note, l->staff, *basis);
            if (!pitch) return {};
            if (property == P::pitch) append(pitches.values, *pitch);
            else classes.values.push_back({pitch->letter(), pitch->alteration()});
        } else if (property == P::measure || property == P::beat) {
            const auto& bars = bars_.at(l->flow);
            const auto pos = bars.position_at(l->start.flow_time);
            if (!pos) return {};
            if (property == P::measure) append(q.scope.bars, pos->bar);
            else {
                const auto beat = beat_at(score_, bars, l->staff, l->start.flow_time, locals);
                if (!beat || (offset && *offset != beat->beat_offset)) return {};
                offset = beat->beat_offset;
                append(numbers.numbers, beat->beat);
            }
        }
    }
    q.target = *target;
    const auto add = [&](const auto& criterion) { q.criteria.push_back({criterion}); };
    if (grace.value_or(false)) add(GraceCriterion{true});
    if (!voices.values.empty()) add(voices);
    if (!values.values.empty()) add(values);
    if (!pitches.values.empty()) add(pitches);
    if (!classes.values.empty()) add(classes);
    if (!marks.values.empty()) add(marks);
    if (!dynamics.values.empty()) add(dynamics);
    if (offset) { add(numbers); add(BeatCriterion{BeatMatch::offset, {}, *offset}); }
    return q;
}

Evaluation Index::evaluate(const Query& q, const Selection& current) const {
    return scan(q, current, {}, {});
}

Evaluation Index::find_next(const Query& q, const Selection& current, Direction direction,
                            std::optional<Id> from) const {
    return scan(q, current, direction, from);
}

SearchResults Index::prepare_search(const Query& query, const Selection& selection) const {
    SearchResults search(clear());
    search.report_ = evaluate(query, selection);
    search.positions_.reserve(search.report_.matches.size());
    for (Id id : search.report_.matches) search.positions_.push_back(locations_.at(id).ordinal);
    return search;
}

Evaluation Index::step_search(const SearchResults& search, Direction direction, std::optional<Id> from) const {
    Evaluation result;
    result.revision = revision_;
    if (!fresh(search.identity_)) {
        result.errors.push_back("The search belongs to a different revision or view.");
        return result;
    }
    if (direction != Direction::next && direction != Direction::previous) {
        result.errors.push_back("Unknown search direction.");
        return result;
    }
    if (!search.report_.valid() || !search.report_.unmatched_names.empty()) return search.report_;
    const auto& positions = search.positions_;
    const bool backwards = direction == Direction::previous;
    auto it = backwards ? positions.end() : positions.begin();
    if (from) {
        const auto* cursor = location(*from);
        if (!cursor || !cursor->ordinal) {
            result.errors.push_back("Search position is outside this score view.");
            return result;
        }
        it = backwards ? std::lower_bound(positions.begin(), positions.end(), cursor->ordinal)
                       : std::upper_bound(positions.begin(), positions.end(), cursor->ordinal);
    }
    if (backwards) {
        if (it == positions.begin()) return result;
        --it;
    } else if (it == positions.end()) return result;
    const auto id = search.report_.matches[static_cast<std::size_t>(it - positions.begin())];
    const auto& loc = locations_.at(id);
    result.matches.push_back(id);
    if (loc.player.is_valid()) ++result.per_player[loc.player];
    if (!visible(loc.staff) || (loc.instrument.is_valid() &&
        std::none_of(view_.visible_staves.begin(), view_.visible_staves.end(), [&](Id staff) {
            ObjectRef obj = score_.find(staff);
            return obj && obj->parent == loc.instrument;
        }))) result.hidden = 1;
    return result;
}

Evaluation Index::scan(const Query& q, const Selection& current, std::optional<Direction> step,
                       std::optional<Id> from) const {
    Evaluation result; result.revision = revision_;
    if (step && *step != Direction::next && *step != Direction::previous) {
        result.errors.push_back("Unknown search direction.");
        return result;
    }
    if (!fresh(current)) { result.errors.push_back("The selection belongs to a different revision or view."); return result; }
    if (q.format_version != 1) result.errors.push_back("This query needs a newer query format.");
    if (static_cast<unsigned>(q.target) > static_cast<unsigned>(Target::any))
        result.errors.push_back("Unknown query target.");
    bool need_phrases = false;
    bool need_dynamics = false, need_beats = false, need_ties = false;
    bool pitch_criterion = false, positive_grace = false;
    for (const auto& criterion : q.criteria) {
        std::visit([&](const auto& c) {
            using T = std::decay_t<decltype(c)>;
            const auto invalid = [&](const char* property) {
                result.errors.push_back(std::string("Invalid ") + property + " criterion for this target.");
            };
            if constexpr (detail::simple_criterion<T>) {
                if (const auto* error=detail::validate_simple(q.target,c)) invalid(error);
                if constexpr (detail::positive_grace_criterion<T>)
                    if (!criterion.negated) positive_grace=true;
            } else if constexpr (std::is_same_v<T, VoiceCriterion>) {
                if (c.values.empty() || std::any_of(c.values.begin(), c.values.end(),
                    [](auto v){ return v < 1 || v > 8; })) invalid("voice");
            } else if constexpr (std::is_same_v<T, ValueCriterion>) {
                if (!musical_target(q.target) || c.values.empty() ||
                    std::any_of(c.values.begin(), c.values.end(), [](NoteValue v){ return !plain_duration(v); }))
                    invalid("notated value");
            } else if constexpr (std::is_same_v<T, LengthCriterion>) {
                if (c.tied) need_ties = true;
                if ((c.tied && !note_target(q.target)) || !musical_target(q.target) || !valid_relation(c.relation, c.values.size()) ||
                    !valid_order(c.relation, c.values) || std::any_of(c.values.begin(), c.values.end(),
                    [](Rational v){ return v.sign() <= 0; })) invalid("length");
            } else if constexpr (std::is_same_v<T, PitchClassCriterion>) {
                pitch_criterion = true;
                if (!note_target(q.target) || c.values.empty() ||
                    std::any_of(c.values.begin(), c.values.end(), [](PitchClass v) {
                        return v.letter > Letter::B || !SpelledPitch::make(v.letter, v.alteration, 4);
                    })) invalid("pitch class");
            } else if constexpr (std::is_same_v<T, PitchCriterion>) {
                pitch_criterion = true;
                std::vector<Rational> semitones;
                for (auto p : c.values) if (auto x = p.semitone()) semitones.push_back(*x);
                if (!note_target(q.target) || !valid_relation(c.relation, c.values.size(), true) ||
                    semitones.size() != c.values.size() || !valid_order(c.relation, semitones)) invalid("pitch");
            } else if constexpr (std::is_same_v<T, JazzMarkingCriterion>) {
                if (!musical_target(q.target) || !enum_values(c.values, JazzKind::valve_trill))
                    invalid("jazz marking");
            } else if constexpr (std::is_same_v<T, UnderPhraseCriterion>) {
                need_phrases = true;
                if (!musical_target(q.target) || !enum_values(c.values, PhraseKind::hairpin))
                    invalid("slur or hairpin");
            } else if constexpr (std::is_same_v<T, MarkingCriterion>) {
                if (!musical_target(q.target) || !enum_values(c.values, ArticulationKind::left_hand_pizzicato))
                    invalid("event articulation");
            } else if constexpr (std::is_same_v<T, GraceCriterion>) {
                if (!musical_target(q.target) || q.target == Target::rests) invalid("grace");
                if (c.grace && !criterion.negated) positive_grace = true;
            } else if constexpr (std::is_same_v<T, ArticulationCriterion>) {
                if (q.target != Target::articulations || !enum_values(c.values, ArticulationKind::left_hand_pizzicato))
                    invalid("articulation kind");
            } else if constexpr (std::is_same_v<T, DynamicCriterion>) {
                if (q.target != Target::dynamics || !enum_values(c.values, DynamicKind::custom))
                    invalid("dynamic kind");
            } else if constexpr (std::is_same_v<T, CueCriterion>) {
                if (!musical_target(q.target)) invalid("cue size");
            } else if constexpr (std::is_same_v<T, TieCriterion>) {
                need_ties = true;
                if (!note_target(q.target) || static_cast<unsigned>(c.state) >
                    static_cast<unsigned>(TieState::laissez_vibrer)) invalid("tie");
            } else if constexpr (std::is_same_v<T, BeatCriterion>) {
                need_beats = true;
                if ((!musical_target(q.target) && q.target != Target::dynamics && q.target != Target::any) ||
                    static_cast<unsigned>(c.match) > static_cast<unsigned>(BeatMatch::offset) ||
                    (c.match == BeatMatch::number) != !c.numbers.empty() ||
                    std::any_of(c.numbers.begin(), c.numbers.end(), [](auto n){ return n < 1; }) ||
                    c.offset.sign() < 0 || (c.match != BeatMatch::offset && c.offset.sign())) invalid("beat");
            } else if constexpr (std::is_same_v<T, OnsetDynamicCriterion>) {
                need_dynamics = true;
                if (!musical_target(q.target) || (!c.values.empty() && !enum_values(c.values, DynamicKind::custom)))
                    invalid("onset dynamic");
            } else if constexpr (std::is_same_v<T, TupletCriterion>) {
                if (!musical_target(q.target) || (c.ratio && (c.ratio->first < 1 || c.ratio->second < 1)))
                    invalid("tuplet");
            } else if constexpr (std::is_same_v<T, OutsideRangeCriterion>) {
                pitch_criterion = true;
                if (!note_target(q.target) || (c.range != PlayingRange::comfortable &&
                    c.range != PlayingRange::professional)) invalid("instrument range");
            } else if constexpr (std::is_same_v<T, ChordPositionCriterion>) {
                if (!note_target(q.target) || !c.rank ||
                    (c.edge != ChordEdge::top && c.edge != ChordEdge::bottom &&
                     (c.edge != ChordEdge::inner || c.rank != 1))) invalid("chord position");
            } else if constexpr (std::is_same_v<T, ChordSizeCriterion>) {
                if ((!note_target(q.target) && q.target != Target::chords) ||
                    !valid_relation(c.relation, c.values.size()) || !valid_order(c.relation, c.values) ||
                    std::any_of(c.values.begin(), c.values.end(), [](auto v){ return v < 1; }))
                    invalid("chord size");
            }
        }, criterion.value);
    }
    if (pitch_criterion != q.pitch_basis.has_value() ||
        (q.pitch_basis && *q.pitch_basis != PitchBasis::written && *q.pitch_basis != PitchBasis::sounding))
        result.errors.push_back("Pitch criteria require an explicit written or sounding pitch basis; other queries must omit it.");
    const auto check_ids = [&](const std::vector<Id>& ids, ObjectKind kind, const char* label) {
        for (Id id : ids) if (ObjectRef o = score_.find(id); !o || o->kind() != kind)
            result.errors.push_back(std::string("Unknown ") + label + " in query scope.");
    };
    check_ids(q.scope.flows, ObjectKind::flow, "flow");
    check_ids(q.scope.bars, ObjectKind::bar, "bar");
    check_ids(q.scope.players, ObjectKind::player, "player");
    for (Id id : q.scope.staves)
        if (!real_staff(id)) result.errors.push_back("Unknown real staff in query scope.");
    std::set<Id> players(q.scope.players.begin(), q.scope.players.end());
    for (const auto& name : q.scope.names) {
        if (name.empty() || !ascii(name)) {
            result.errors.push_back("Instrument names must be nonempty ASCII until Unicode name matching is supported.");
            continue;
        }
        const auto wanted = fold(name);
        bool found = false;
        for (Id p : score_.children({}, Slot::score_players)) {
            const auto* player = data<PlayerData>(score_, p);
            if (!player) continue;
            bool matches = fold(player->name_full) == wanted || fold(player->name_short) == wanted;
            for (Id i : player->instruments)
                if (const auto* inst = data<InstrumentData>(score_, i))
                    matches = matches || fold(inst->name_full) == wanted || fold(inst->name_short) == wanted;
            if (matches) { found = true; players.insert(p); }
        }
        if (!found) result.unmatched_names.push_back(name);
    }
    if (!result.valid() || !result.unmatched_names.empty()) return result;
    std::set<Id> in_selection;
    if (q.scope.current_selection) {
        const auto selected = enumerate(current);
        if (!selected) { result.errors.push_back("Cannot enumerate current selection."); return result; }
        in_selection.insert(selected->begin(), selected->end());
        if (current.kind() != Kind::range)
            for (Id id : *selected) {
                if (const auto* e = data<EventData>(score_, id)) {
                    in_selection.insert(e->notes.begin(), e->notes.end());
                    in_selection.insert(e->attachments.begin(), e->attachments.end());
                    for (Id note : e->notes)
                        if (const auto* n = data<NoteData>(score_, note))
                            in_selection.insert(n->attachments.begin(), n->attachments.end());
                }
            }
    }
    // C9: index complete spans before scope filtering, so searches
    // inside a passage also see phrases starting outside it. Voice 0
    // means all voices. Use the spanner's own restriction, not the
    // voice inherited from its first anchor by the selection index.
    using PhraseKey = std::tuple<Id, Id, PhraseKind, std::int64_t>;
    using Interval = std::pair<core::FlowInstant, core::FlowInstant>;
    std::map<PhraseKey, std::vector<Interval>> phrases;
    if (need_phrases) for (Id id : ordered_) {
        const auto* span = data<SpannerData>(score_, id);
        if (!span) continue;
        const auto& loc = locations_.at(id);
        if (!loc.shown_in_layout || !loc.staff.is_valid()) continue;
        PhraseKind kind;
        if (std::holds_alternative<Slur>(span->content)) kind = PhraseKind::slur;
        else if (std::holds_alternative<Hairpin>(span->content)) kind = PhraseKind::hairpin;
        else continue;
        auto& runs = phrases[{loc.flow, loc.staff, kind, span->voice.value_or(0)}];
        // ordered_ visits starts chronologically, including nested spans.
        if (runs.empty() || runs.back().second < loc.start) runs.emplace_back(loc.start, loc.end);
        else runs.back().second = std::max(runs.back().second, loc.end);
    }
    const auto covered = [&](const Location& loc, PhraseKind kind, std::int64_t voice) {
        const auto found = phrases.find({loc.flow, loc.staff, kind, voice});
        if (found == phrases.end()) return false;
        const auto& runs = found->second;
        auto after = std::upper_bound(runs.begin(), runs.end(), loc.start,
            [](const auto& onset, const Interval& run){ return onset < run.first; });
        return after != runs.begin() && loc.start < (--after)->second;
    };
    std::set<Id> tied;
    if (need_ties) for (Id id : ordered_) {
        const auto* n = data<NoteData>(score_, id);
        if (n && n->tie_target.is_valid()) tied.insert(n->tie_target);
    }
    const auto locals = need_beats ? local_meters(score_, bars_) : LocalMeters{};
    using Onset = std::tuple<Id, Id, core::FlowInstant>;
    std::multimap<Onset, std::pair<std::optional<std::int64_t>, DynamicKind>> dynamics;
    if (need_dynamics) {
        for (Id id : ordered_) {
            const auto* a = data<AttachmentData>(score_, id);
            const auto* d = a ? alt_if<Dynamic>(a->content) : nullptr;
            if (!d) continue;
            const auto& loc = locations_.at(id);
            if (loc.shown_in_layout)
                dynamics.emplace(Onset{loc.flow, loc.staff, loc.start}, std::pair{loc.voice, d->kind});
        }
    }
    // Avoid rescanning long bar and staff lists for every candidate.
    const std::set<Id> bar_ids(q.scope.bars.begin(), q.scope.bars.end());
    const std::set<Id> staff_ids(q.scope.staves.begin(), q.scope.staves.end());
    const std::set<Id> flow_ids(q.scope.flows.begin(), q.scope.flows.end());
    // Walk the same score order in either direction, including distinct
    // notes at the same onset. The cursor need not satisfy the query.
    std::size_t first = 0, last = ordered_.size();
    const bool backwards = step == Direction::previous;
    if (from) {
        const auto* cursor = location(*from);
        if (!cursor || cursor->ordinal == 0) {
            result.errors.push_back("Search position is outside this score view.");
            return result;
        }
        if (backwards) last = cursor->ordinal - 1;
        else first = cursor->ordinal;
    }
    // R-65 C18. Rank the complete chord before any query filters.
    // [confirm] Equal pitches retain their order in the event.
    const EventData* ranked = nullptr;
    std::map<Id, std::size_t> ranks;
    while (first != last) {
        const Id id = ordered_[backwards ? --last : first++];
        const auto& l = locations_.at(id);
        const ObjectRef obj = score_.find(id);
        const auto* note = obj.get_if<NoteData>();
        const auto* event = data<EventData>(score_, l.event);
        const auto* a = obj.get_if<AttachmentData>();
        const auto* articulation = a ? alt_if<Articulation>(a->content) : nullptr;
        const auto* dynamic = a ? alt_if<Dynamic>(a->content) : nullptr;
        bool target = false;
        switch (q.target) {
        case Target::notes: target = note != nullptr; break;
        case Target::pitched_notes: target = note && note->kind == PitchKind::pitched; break;
        case Target::chords: target = obj.kind() == ObjectKind::event && event && event->variant == EventVariant::chord; break;
        case Target::rests: target = obj.kind() == ObjectKind::event && event && event->variant == EventVariant::rest; break;
        case Target::events: target = obj.kind() == ObjectKind::event && event && event->variant != EventVariant::space; break;
        case Target::articulations: target = articulation != nullptr; break;
        case Target::dynamics: target = dynamic != nullptr; break;
        case Target::any: target = true; break;
        }
        const auto instrument_has_staff = [&](Id staff) {
            ObjectRef o = score_.find(staff); return o && o->parent == l.instrument;
        };
        const bool explicitly_scoped_staff = staff_ids.contains(l.staff) ||
            (l.instrument.is_valid() && std::any_of(q.scope.staves.begin(), q.scope.staves.end(), instrument_has_staff));
        if (!target || !l.shown_in_layout || (musical_target(q.target) && l.grace && !positive_grace) ||
            (l.layout.is_valid() && l.layout != view_.layout) ||
            (!q.scope.flows.empty() && !flow_ids.contains(l.flow)) ||
            (!players.empty() && !players.contains(l.player)) ||
            (!q.scope.staves.empty() && !explicitly_scoped_staff) ||
            (q.scope.current_selection && !in_selection.contains(id))) continue;
        if (!q.scope.bars.empty()) {
            // C11: an after-grace at the barline belongs to the principal's
            // bar, whereas a before-grace at that same instant belongs to
            // the following bar. The content index retains the owning cell.
            if (l.grace) {
                const auto* place = content_.find(l.event);
                if (!place || !bar_ids.contains(place->bar)) continue;
            } else {
                const auto& map = bars_.at(l.flow);
                const auto pos = map.position_at(l.start.flow_time);
                if (!pos || !bar_ids.contains(pos->bar)) continue;
            }
        }
        const bool hidden = !visible(l.staff) || (l.instrument.is_valid() &&
            !std::any_of(view_.visible_staves.begin(), view_.visible_staves.end(), instrument_has_staff));
        const bool hidden_in_layout = q.scope.hidden_staves && (has(view_.staff_order, l.staff) ||
            (l.instrument.is_valid() && std::any_of(view_.staff_order.begin(), view_.staff_order.end(), instrument_has_staff)));
        if (hidden && !hidden_in_layout && !players.contains(l.player) && !explicitly_scoped_staff) continue;
        bool matches = true;
        for (const auto& criterion : q.criteria) {
            // nullopt means property inapplicable: it must not become a match
            // when a criterion is negated (e.g. a grace note has no length).
            auto passed = std::visit([&](const auto& c) -> std::optional<bool> {
                using T = std::decay_t<decltype(c)>;
                if constexpr (detail::simple_criterion<T>) {
                    return detail::match_simple({score_,obj,note,l.event,l.staff},c);
                } else if constexpr (std::is_same_v<T, VoiceCriterion>) {
                    if (!l.voice) return {};
                    return has(c.values, *l.voice);
                } else if constexpr (std::is_same_v<T, ValueCriterion>) {
                    if (!event) return {};
                    return has(c.values, event->value);
                } else if constexpr (std::is_same_v<T, LengthCriterion>) {
                    if (!event || l.grace) return {};
                    const auto* p = content_.find(l.event);
                    if (!p) return {};
                    auto duration = p->duration;
                    if (c.tied) {
                        if (!note || tied.contains(id) || note->tie_from_elsewhere) return {};
                        auto* part = note;
                        for (std::size_t count = 0; part->tie_target.is_valid(); ++count) {
                            if (count >= ordered_.size()) return {};
                            const auto next = part->tie_target;
                            part = data<NoteData>(score_, next);
                            const auto* place = content_.find(content_.event_of_note(next));
                            if (!part || !place || place->grace_slot < 0) return {};
                            const auto sum = duration.add(place->duration);
                            if (!sum) return {};
                            duration = *sum;
                        }
                    }
                    return relation_matches(c.relation, duration, c.values);
                } else if constexpr (std::is_same_v<T, PitchClassCriterion>) {
                    if (!note) return {};
                    const auto p = pitch_for(score_, *note, l.staff, *q.pitch_basis);
                    if (!p) return {};
                    const PitchClass actual{p->letter(), p->alteration()};
                    return std::any_of(c.values.begin(), c.values.end(), [&](PitchClass wanted) {
                        if (c.enharmonic) return chromatic_class(actual) == chromatic_class(wanted);
                        return actual.letter == wanted.letter && actual.alteration == wanted.alteration;
                    });
                } else if constexpr (std::is_same_v<T, PitchCriterion>) {
                    if (!note) return {};
                    const auto p = pitch_for(score_, *note, l.staff, *q.pitch_basis);
                    if (!p) return {};
                    if (c.relation == Relation::equal) return has(c.values, *p);
                    const auto semitone = p->semitone();
                    if (!semitone) return {};
                    std::vector<Rational> limits;
                    for (const auto& v : c.values) {
                        auto x = v.semitone();
                        if (!x) return {};
                        limits.push_back(*x);
                    }
                    return relation_matches(c.relation, *semitone, limits);
                } else if constexpr (std::is_same_v<T, JazzMarkingCriterion>) {
                    if (!event) return {};
                    for (Id marking : event->attachments) {
                        const auto* item = data<AttachmentData>(score_, marking);
                        const auto* jazz = item ? alt_if<JazzArticulation>(item->content) : nullptr;
                        if (jazz && has(c.values, jazz->kind)) return true;
                    }
                    return false;
                } else if constexpr (std::is_same_v<T, UnderPhraseCriterion>) {
                    if (!event) return {};
                    for (auto kind : c.values) {
                        if (covered(l, kind, 0) || (l.voice && covered(l, kind, *l.voice))) return true;
                    }
                    return false;
                } else if constexpr (std::is_same_v<T, MarkingCriterion>) {
                    if (!event) return {};
                    for (Id marking : event->attachments)
                        if (auto* attachment = data<AttachmentData>(score_, marking))
                            if (auto* m = alt_if<Articulation>(attachment->content); m && has(c.values, m->kind))
                                return true;
                    return false;
                } else if constexpr (std::is_same_v<T, GraceCriterion>) {
                    return l.grace == c.grace;
                } else if constexpr (std::is_same_v<T, ArticulationCriterion>) {
                    if (!articulation) return {};
                    return has(c.values, articulation->kind);
                } else if constexpr (std::is_same_v<T, DynamicCriterion>) {
                    if (!dynamic) return {};
                    return has(c.values, dynamic->kind);
                } else if constexpr (std::is_same_v<T, CueCriterion>) {
                    if (!event) return {};
                    return (event->cue || (note && note->cue)) == c.cue;
                } else if constexpr (std::is_same_v<T, TieCriterion>) {
                    if (!note) return {};
                    const bool incoming = note->tie_from_elsewhere || tied.contains(id);
                    if (c.state == TieState::incoming) return incoming;
                    if (c.state == TieState::forward) return note->tie_target.is_valid();
                    if (c.state == TieState::laissez_vibrer) return note->laissez_vibrer;
                    return !incoming && !note->tie_target.is_valid() && !note->laissez_vibrer;
                } else if constexpr (std::is_same_v<T, BeatCriterion>) {
                    if (!note && obj.kind() != ObjectKind::event && obj.slot != Slot::timeline_attachments) return {};
                    const auto beat = beat_at(score_, bars_.at(l.flow), l.staff, l.start.flow_time, locals);
                    if (!beat) return {};
                    if (c.match == BeatMatch::number) return has(c.numbers, beat->beat);
                    if (c.match == BeatMatch::offset) return beat->beat_offset == c.offset;
                    const bool on = beat->beat_offset.sign() == 0;
                    if (c.match == BeatMatch::downbeat) return on && beat->beat == 1;
                    return c.match == BeatMatch::on ? on : !on;
                } else if constexpr (std::is_same_v<T, OnsetDynamicCriterion>) {
                    if (!event) return {};
                    const auto [begin, end] = dynamics.equal_range({l.flow, l.staff, l.start});
                    for (auto it = begin; it != end; ++it) {
                        const auto& [voice, kind] = it->second;
                        if ((!voice || voice == l.voice) && (c.values.empty() || has(c.values, kind))) return true;
                    }
                    return false;
                } else if constexpr (std::is_same_v<T, TupletCriterion>) {
                    if (!event) return {};
                    for (ObjectRef parent = score_.find(l.event); parent; parent = score_.find(parent->parent)) {
                        if (const auto* t = parent->get_if<TupletData>())
                            if (!c.ratio || *c.ratio == std::pair{t->actual, t->normal}) return true;
                        if (parent->kind() == ObjectKind::voice) break;
                    }
                    return false;
                } else if constexpr (std::is_same_v<T, OutsideRangeCriterion>) {
                    ObjectRef staff = score_.find(l.staff);
                    if (!note || !staff || note->kind != PitchKind::pitched) return {};
                    const auto* inst = data<InstrumentData>(score_, staff->parent);
                    // Missing catalogue data is unknown, even for a negated query.
                    if (!inst || !inst->ranges) return {};
                    const auto& r = *inst->ranges;
                    const bool pro = c.range == PlayingRange::professional;
                    auto low = (pro ? r.professional_low : r.comfortable_low).semitone();
                    auto high = (pro ? r.professional_high : r.comfortable_high).semitone();
                    const auto p = pitch_for(score_, *note, l.staff, *q.pitch_basis);
                    if (!p || !low || !high) return {};
                    // Convert the resolved pitch back to the concert range basis.
                    auto concert = p->semitone();
                    if (*q.pitch_basis == PitchBasis::written) {
                        const auto sounding = transpose(*p, inst->transposition);
                        if (!sounding) return {};
                        concert = sounding->semitone();
                    }
                    if (!concert) return {};
                    return *concert < *low || *concert > *high;
                } else if constexpr (std::is_same_v<T, ChordPositionCriterion>) {
                    if (!note || !event) return {};
                    if (ranked != event) {
                        ranked = event;
                        ranks.clear();
                        std::vector<std::pair<Rational, Id>> pitches;
                        for (Id member : event->notes) {
                            const auto* n = data<NoteData>(score_, member);
                            if (!n || n->kind != PitchKind::pitched) break;
                            const auto pitch = n->pitch.semitone();
                            if (!pitch) break;
                            pitches.emplace_back(*pitch, member);
                        }
                        if (pitches.size() != event->notes.size()) return {};
                        std::stable_sort(pitches.begin(), pitches.end(),
                            [](const auto& a, const auto& b){ return a.first < b.first; });
                        for (std::size_t i = 0; i < pitches.size(); ++i)
                            ranks.emplace(pitches[i].second, i + 1);
                    }
                    const auto pos = ranks.find(id);
                    if (pos == ranks.end()) return {};
                    const auto low = pos->second;
                    const auto high = ranks.size() - low + 1;
                    if (c.edge == ChordEdge::inner) return low > 1 && high > 1;
                    return (c.edge == ChordEdge::top ? high : low) == c.rank;
                } else if constexpr (std::is_same_v<T, ChordSizeCriterion>) {
                    if (!event) return {};
                    return relation_matches(c.relation, static_cast<std::int64_t>(event->notes.size()), c.values);
                }
            }, criterion.value);
            if (!passed || *passed == criterion.negated) { matches = false; break; }
        }
        if (matches) {
            result.matches.push_back(id);
            if (l.player.is_valid()) ++result.per_player[l.player];
            if (hidden) ++result.hidden;
            if (step) break;
        }
    }
    return result;
}
Applied Index::apply(const Query& query, const Selection& current, Combination mode) const {
    // Always evaluate on this revision, rather than accepting a previously
    // computed result list. A prior count is not authority for a new edit.
    auto report = evaluate(query, current);
    if (static_cast<unsigned>(mode) > static_cast<unsigned>(Combination::intersect))
        report.errors.push_back("Unknown selection combination mode.");
    if (!report.valid()) return {current, std::move(report), "Invalid query"};
    if (report.matches.empty()) return {current, std::move(report), "Nothing found"};
    std::vector<Id> ids;
    if (mode != Combination::replace) {
        auto resolved = enumerate(current);
        if (!resolved) return {current, std::move(report), "Selection is stale"};
        ids = std::move(*resolved);
    }
    const std::set<Id> matches(report.matches.begin(), report.matches.end());
    if (mode == Combination::subtract)
        std::erase_if(ids, [&](Id id){ return matches.contains(id); });
    else if (mode == Combination::intersect)
        std::erase_if(ids, [&](Id id){ return !matches.contains(id); });
    else {
        std::set<Id> seen(ids.begin(), ids.end());
        for (Id id : report.matches) if (seen.insert(id).second) ids.push_back(id);
    }
    if (ids.empty()) return {current, std::move(report), "Nothing found"};
    const std::set<Id> combined(ids.begin(), ids.end());
    Id anchor = current.anchor();
    for (Id id : report.matches)
        if (combined.contains(id)) { anchor = id; break; }
    if (!combined.contains(anchor)) anchor = ids.back();
    auto selection = list(ids, anchor);
    if (!selection) return {current, std::move(report), "Cannot select the result"};
    return {std::move(*selection), std::move(report), {}};
}
} // namespace jubelle::selection
