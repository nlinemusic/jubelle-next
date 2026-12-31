#include "jubelle/selection/selection.h"
#include "simple_filter_internal.h"
#include "notation_filter_internal.h"

#include <algorithm>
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
    const auto* object = score.find(id);
    return object ? std::get_if<T>(&object->data) : nullptr;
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
    const auto* s = score.find(staff);
    const auto* instrument = s ? data<InstrumentData>(score, s->parent) : nullptr;
    if (!instrument) return {};
    const auto inverse = instrument->transposition.negated();
    if (!inverse) return {};
    const auto pitch = transpose(note.pitch, *inverse);
    if (!pitch) return {};
    return *pitch;
}
} // namespace

Evaluation Index::evaluate(const Query& q, const Selection& current) const {
    return scan(q, current, {}, {});
}

Evaluation Index::find_next(const Query& q, const Selection& current, Direction direction,
                            std::optional<Id> from) const {
    return scan(q, current, direction, from);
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
    if (static_cast<unsigned>(q.target) > static_cast<unsigned>(Target::rehearsal_marks))
        result.errors.push_back("Unknown query target.");
    bool need_dynamics = false, need_lines = false, need_cross_tremolos = false;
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
            } else if constexpr (detail::notation_criterion<T>) {
                if(const auto* error=detail::validate_notation(q.target,c)) invalid(error);
                if constexpr (std::is_same_v<T,TremoloCriterion>)
                    need_cross_tremolos=need_cross_tremolos||has(c.values,TremoloForm::cross_staff);
            } else if constexpr (std::is_same_v<T, UnderLineCriterion>) {
                if(const auto* error=detail::validate_notation(q.target,c)) invalid(error);
                need_lines=true;
            } else if constexpr (std::is_same_v<T, VoiceCriterion>) {
                if (c.values.empty() || std::any_of(c.values.begin(), c.values.end(),
                    [](auto v){ return v < 1 || v > 8; })) invalid("voice");
            } else if constexpr (std::is_same_v<T, ValueCriterion>) {
                if (!musical_target(q.target) || c.values.empty() ||
                    std::any_of(c.values.begin(), c.values.end(), [](NoteValue v){ return !plain_duration(v); }))
                    invalid("notated value");
            } else if constexpr (std::is_same_v<T, LengthCriterion>) {
                if (!musical_target(q.target) || !valid_relation(c.relation, c.values.size()) ||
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
        for (Id id : ids) if (const auto* o = score_.find(id); !o || o->kind() != kind)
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
    using Onset = std::tuple<Id, Id, core::FlowInstant>;
    std::multimap<Onset, std::pair<std::optional<std::int64_t>, DynamicKind>> dynamics;
    if (need_dynamics) {
        for (Id id : ordered_) {
            const auto* a = data<AttachmentData>(score_, id);
            const auto* d = a ? std::get_if<Dynamic>(&a->content) : nullptr;
            if (!d) continue;
            const auto& loc = locations_.at(id);
            if (loc.shown_in_layout)
                dynamics.emplace(Onset{loc.flow, loc.staff, loc.start}, std::pair{loc.voice, d->kind});
        }
    }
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
    detail::LineCoverage lines;
    if(need_lines) {
        for(Id id:ordered_) {
            const auto* span=data<SpannerData>(score_,id);
            const auto& loc=locations_.at(id);
            if(span&&loc.shown_in_layout) lines.add(loc.flow,loc.staff,span->voice,*span,loc.start,loc.end);
        }
        lines.finish();
    }
    std::map<Id,std::vector<std::int64_t>> cross_tremolos;
    if(need_cross_tremolos && musical_target(q.target)) {
        for(Id id:ordered_) {
            const auto* span=data<SpannerData>(score_,id);
            if(!span||!locations_.at(id).shown_in_layout||span->ends.kind!=AnchorKind::event)continue;
            if(const auto* t=std::get_if<CrossStaffTremolo>(&span->content)) {
                cross_tremolos[span->ends.start.element].push_back(t->strokes);
                cross_tremolos[span->ends.end.element].push_back(t->strokes);
            }
        }
    }
    // R-65 C18. Rank the complete chord before any query filters.
    // [confirm] Equal pitches retain their order in the event.
    const EventData* ranked = nullptr;
    std::map<Id, std::size_t> ranks;
    while (first != last) {
        const Id id = ordered_[backwards ? --last : first++];
        const auto& l = locations_.at(id);
        const auto& obj = *score_.find(id);
        const auto* note = std::get_if<NoteData>(&obj.data);
        const auto* event = data<EventData>(score_, l.event);
        const auto* a = std::get_if<AttachmentData>(&obj.data);
        const auto* articulation = a ? std::get_if<Articulation>(&a->content) : nullptr;
        const auto* dynamic = a ? std::get_if<Dynamic>(&a->content) : nullptr;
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
        default: target=detail::notation_target(q.target,obj); break;
        }
        const auto instrument_has_staff = [&](Id staff) {
            const auto* o = score_.find(staff); return o && o->parent == l.instrument;
        };
        const bool explicitly_scoped_staff = has(q.scope.staves, l.staff) ||
            (l.instrument.is_valid() && std::any_of(q.scope.staves.begin(), q.scope.staves.end(), instrument_has_staff));
        if (!target || !l.shown_in_layout || (musical_target(q.target) && l.grace && !positive_grace) ||
            (l.layout.is_valid() && l.layout != view_.layout) ||
            (!q.scope.flows.empty() && !has(q.scope.flows, l.flow)) ||
            (!players.empty() && !players.contains(l.player)) ||
            (!q.scope.staves.empty() && !explicitly_scoped_staff) ||
            (q.scope.current_selection && !in_selection.contains(id))) continue;
        if (!q.scope.bars.empty()) {
            // C11: an after-grace at the barline belongs to the principal's
            // bar, whereas a before-grace at that same instant belongs to
            // the following bar. The content index retains the owning cell.
            if (l.grace) {
                const auto* place = content_.find(l.event);
                if (!place || !has(q.scope.bars, place->bar)) continue;
            } else {
                const auto& map = bars_.at(l.flow);
                const auto pos = map.position_at(l.start.flow_time);
                if (!pos || !has(q.scope.bars, pos->bar)) continue;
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
                } else if constexpr (detail::notation_criterion<T>) {
                    std::span<const std::int64_t> cross;
                    if constexpr (std::is_same_v<T,TremoloCriterion>)
                        if(auto it=cross_tremolos.find(l.event);it!=cross_tremolos.end())cross=it->second;
                    return detail::match_notation({score_,obj,l.event,q.target,cross},c);
                } else if constexpr (std::is_same_v<T, UnderLineCriterion>) {
                    return event ? std::optional{lines.matches(l.flow,l.staff,l.voice,l.start,c)} : std::nullopt;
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
                    return relation_matches(c.relation, p->duration, c.values);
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
                } else if constexpr (std::is_same_v<T, MarkingCriterion>) {
                    if (!event) return {};
                    for (Id marking : event->attachments)
                        if (auto* attachment = data<AttachmentData>(score_, marking))
                            if (auto* m = std::get_if<Articulation>(&attachment->content); m && has(c.values, m->kind))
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
                    for (auto* parent = score_.find(l.event); parent; parent = score_.find(parent->parent)) {
                        if (const auto* t = std::get_if<TupletData>(&parent->data))
                            if (!c.ratio || *c.ratio == std::pair{t->actual, t->normal}) return true;
                        if (parent->kind() == ObjectKind::voice) break;
                    }
                    return false;
                } else if constexpr (std::is_same_v<T, OutsideRangeCriterion>) {
                    const auto* staff = score_.find(l.staff);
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
