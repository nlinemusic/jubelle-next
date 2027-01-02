// Jubelle Next: headless selection and structured Find & Select (SPEC-023).
#pragma once

#include "jubelle/model/events.h"
#include "jubelle/model/time.h"
#include "jubelle/selection/simple_filters.h"

#include <bitset>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace jubelle::selection {
using model::Id;
using model::Anchor;
using model::Rational;
using Revision = std::uint64_t;

enum class Category {
    notes_rests = 1, grace, articulations, dynamics, slurs, ties, lines,
    staff_text, system_text, harmony, lyrics, fingering, layout, playback,
    linked_passages, local_changes
};
enum class Preset { all_music, everything, notes_only, markings_only, voice_1, voice_2 };

struct Filter {
    std::bitset<8> voices{0xff};
    std::bitset<16> categories{0x8fff};
    static Filter preset(Preset preset);
    bool admits(Category category, std::optional<std::int64_t> voice) const;
    friend bool operator==(const Filter&, const Filter&) = default;
};

// The view supplies real model staff IDs in layout order, never presentation
// aliases. A staff omitted from visible_staves is hidden. An empty order is
// intentional (e.g. an empty layout), not shorthand for "all".
struct View {
    std::uint64_t id{};
    Id layout;
    std::vector<Id> staff_order;
    std::vector<Id> visible_staves;
};

enum class Kind { none, single, list, range };
enum class End { start, end };
enum class Direction { previous, next };
enum class Unit { event, bar, flow_edge };
struct Range {
    Id flow;
    Anchor start, end;
    std::vector<Id> staves;
    Anchor anchor_start, anchor_end;
    End active = End::end;
    Id anchor_staff, active_staff;
    Filter filter;
    friend bool operator==(const Range&, const Range&) = default;
};

// Operations return values, never mutate a published value. No public
// constructor can manufacture a list with an invalid anchor or a stale ID.
class Selection {
public:
    Kind kind() const;
    Revision revision() const { return revision_; }
    std::uint64_t view() const { return view_; }
    std::span<const Id> ids() const { return ids_; }
    Id anchor() const { return anchor_; }
    const Range* range() const { return range_ ? &*range_ : nullptr; }
    friend bool operator==(const Selection&, const Selection&) = default;
private:
    friend class Index;
    Selection(model::DocumentId document, Revision revision, std::uint64_t view)
        : document_(document), revision_(revision), view_(view) {}
    model::DocumentId document_;
    Revision revision_;
    std::uint64_t view_;
    bool single_{};
    std::vector<Id> ids_;
    Id anchor_;
    std::optional<Range> range_;
};

enum class Combination { replace, add, subtract, intersect };
enum class Target { notes, pitched_notes, chords, rests, events, articulations, dynamics, any };
enum class Relation { equal, less, at_most, greater, at_least, between, enharmonic };
enum class PitchBasis { written, sounding };
struct VoiceCriterion { std::vector<std::int64_t> values; };
struct ValueCriterion { std::vector<model::NoteValue> values; };
struct LengthCriterion { Relation relation; std::vector<Rational> values; bool tied{}; };
struct PitchClass { model::Letter letter; core::Rational alteration{}; };
struct PitchClassCriterion { std::vector<PitchClass> values; bool enharmonic{}; };
struct PitchCriterion { Relation relation; std::vector<model::SpelledPitch> values; };
struct MarkingCriterion { std::vector<model::ArticulationKind> values; };
struct GraceCriterion { bool grace; };
struct ArticulationCriterion { std::vector<model::ArticulationKind> values; };
struct DynamicCriterion { std::vector<model::DynamicKind> values; };
struct CueCriterion { bool cue; };
enum class ChordEdge { top, bottom, inner };
struct ChordPositionCriterion {
    ChordEdge edge;
    std::size_t rank = 1; // one-based from the chosen edge, leave at one for inner
};
struct ChordSizeCriterion { Relation relation; std::vector<std::int64_t> values; };
struct OnsetDynamicCriterion { std::vector<model::DynamicKind> values; }; // empty = any
struct TupletCriterion { std::optional<std::pair<std::int64_t, std::int64_t>> ratio; };
enum class PlayingRange { comfortable, professional };
struct OutsideRangeCriterion { PlayingRange range; };
enum class TieState { forward, incoming, untied, laissez_vibrer };
struct TieCriterion { TieState state; };
enum class BeatMatch { on, off, downbeat, number, offset };
struct BeatCriterion {
    BeatMatch match;
    std::vector<std::int64_t> numbers{};
    Rational offset{}; // whole-note units from the start of the beat
};
struct JazzMarkingCriterion { std::vector<model::JazzKind> values; };
enum class PhraseKind { slur, hairpin };
struct UnderPhraseCriterion { std::vector<PhraseKind> values; };
using CriterionValue = std::variant<VoiceCriterion, ValueCriterion, LengthCriterion,
    PitchCriterion, MarkingCriterion, GraceCriterion, ArticulationCriterion,
    DynamicCriterion, CueCriterion, ChordSizeCriterion, ChordPositionCriterion, PitchClassCriterion,
    OnsetDynamicCriterion, TupletCriterion, OutsideRangeCriterion, BeatCriterion, TieCriterion,
    JazzMarkingCriterion, UnderPhraseCriterion,
    NoteheadCriterion, ParenthesizedCriterion, VisibilityCriterion,
    GraceKindCriterion, GracePositionCriterion, StringNumberCriterion, PercussionComponentCriterion>;
struct Criterion { CriterionValue value; bool negated{}; };

// Structured document-local scope: IDs are resolved by the caller. Names
// support exact ASCII case-insensitive matching; non-ASCII names are explicitly
// rejected until a Unicode NFC/folding dependency is available.
struct Scope {
    std::vector<Id> flows, bars, players, staves;
    std::vector<std::string> names;
    bool current_selection{};
    bool hidden_staves{};
};
enum class SeedProperty { similar, same_kind, pitch, pitch_class, value, voice, staff, measure, beat };
enum class SeedScope { score, staff, instrument, staff_voice, selection, range };
struct Query {
    Target target = Target::notes;
    Scope scope;
    std::vector<Criterion> criteria; // AND; values within a criterion are OR
    std::optional<PitchBasis> pitch_basis;
    unsigned format_version = 1;
};
struct Evaluation {
    Revision revision{};
    std::vector<Id> matches;
    std::map<Id, std::size_t> per_player;
    std::size_t hidden{};
    std::vector<std::string> errors, unmatched_names;
    // Read-only count report; no selection or document mutation.
    std::size_t count() const { return matches.size(); }
    bool valid() const { return errors.empty(); }
};
// Read-only, frozen query scope. Rebuild after changing the query or its
// input selection. The index rejects navigation across revisions or views.
class SearchResults {
public:
    const Evaluation& report() const { return report_; }
private:
    friend class Index;
    explicit SearchResults(Selection identity) : identity_(std::move(identity)) {}
    Selection identity_;
    Evaluation report_;
    std::vector<std::size_t> positions_;
};
struct Applied {
    Selection selection;
    Evaluation report;
    std::string message;
};

// Build per immutable snapshot/view. The index owns a cheap Score copy.
// Failed model arithmetic/index construction gives nullopt. A stale/foreign
// value is refused rather than silently acting on a different revision.
class Index {
public:
    static std::optional<Index> build(model::Score score, Revision revision, View view);
    Selection clear() const;
    std::optional<Selection> single(Id id) const;
    std::optional<Selection> list(std::span<const Id> ids, Id anchor) const;
    std::optional<Selection> make_range(Range range) const;
    std::optional<Selection> add(const Selection& selection, Id id) const;
    std::optional<Selection> remove(const Selection& selection, Id id) const;
    std::optional<Selection> toggle(const Selection& selection, Id id) const;
    std::optional<Selection> change_filter(const Selection& selection, Filter filter) const;
    std::optional<Selection> extend(const Selection& selection, Unit unit, Direction direction) const;
    std::optional<Selection> extend_staff(const Selection& selection, Direction direction) const;
    std::optional<Selection> to_list(const Selection& selection) const;
    std::optional<Selection> to_range(const Selection& selection) const;
    std::optional<std::vector<Id>> enumerate(const Selection& selection) const;
    std::optional<std::string> describe(const Selection& selection) const;
    std::optional<Selection> select_bars(Id flow, Id first, Id last, std::vector<Id> staves,
                                        Filter filter = {}) const;
    // Remap one view's explicit selection or single-flow range. The old index
    // is required even for deleted IDs; hints map old ID -> live successor.
    std::optional<Selection> remap(const Index& old, const Selection& selection,
                                   const std::map<Id, Id>& hints = {}) const;
    // SPEC-023 R-51..57. Reject unsupported combinations rather than broadening scope.
    std::optional<Query> derive(const Selection& seeds, const Selection& current, SeedProperty property,
                                SeedScope scope, std::optional<PitchBasis> basis = {}) const;
    std::optional<Selection> tie_chain(Id member) const;
    Evaluation evaluate(const Query& query, const Selection& current) const;
    // SPEC-023-R-87. A placed item is an exclusive cursor. With no
    // cursor start at the corresponding edge. Return at most one match.
    Evaluation find_next(const Query& query, const Selection& current, Direction direction,
                         std::optional<Id> from = {}) const;
    SearchResults prepare_search(const Query&, const Selection&) const;
    Evaluation step_search(const SearchResults&, Direction, std::optional<Id> from = {}) const;
    Applied apply(const Query& query, const Selection& current, Combination mode = Combination::replace) const;
private:
    Evaluation scan(const Query&, const Selection&, std::optional<Direction>, std::optional<Id>) const;
    struct Location {
        Id id, flow, staff, player, event, layout, instrument;
        core::FlowInstant start, end;
        std::optional<std::int64_t> voice;
        Category category = Category::notes_rests;
        bool range_selectable{}, grace{}, shown_in_layout{true};
        std::size_t ordinal{}; // one-based, zero for items outside score order
    };
    Index(model::Score score, Revision revision, View view, model::ContentIndex content)
        : score_(std::move(score)), revision_(revision), view_(std::move(view)),
          content_(std::move(content)) {}
    bool prepare();
    bool fresh(const Selection& selection) const;
    bool real_staff(Id staff) const;
    bool participates(Id staff, Id flow) const;
    bool visible(Id staff) const;
    Id player_of(Id staff) const;
    std::optional<Location> locate(const model::ObjectRef& obj) const;
    std::optional<Range> normalize(Range range) const;
    std::vector<core::FlowInstant> boundaries(const Range& range, Unit unit) const;
    const Location* location(Id id) const;
    model::Score score_;
    Revision revision_;
    View view_;
    model::ContentIndex content_;
    std::map<Id, model::BarMap> bars_;
    std::map<Id, Location> locations_;
    std::vector<Id> ordered_;
};
} // namespace jubelle::selection
