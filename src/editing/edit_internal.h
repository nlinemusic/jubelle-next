// jubelle_editing: shared helpers of the section 9 commands (T-M02-05):
// where an event is, what a selection holds, a voice's or a tuplet's items
// as segments, and the writers that turn rewritten segments into the
// primitives of SPEC-021-R-201 and R-231.
#pragma once

#include "jubelle/editing/edit_existing.h"

#include "input_context.h"
#include "input_internal.h"

#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace jubelle::editing::edit::detail {

using input::detail::add;
using input::detail::div;
using input::detail::failure;
using input::detail::mul;
using input::detail::rat;
using input::detail::sub;
using input::detail::times;
using model::EventData;
using model::EventVariant;
using model::NoteData;
using model::Object;
using model::Primitive;
using model::Score;
using model::Slot;
using model::Subtree;
using rhythm::Segment;
using rhythm::SegmentKind;
namespace rd = rhythm::detail;
namespace id = input::detail;
using Fail = core::Unexpected<CommandFailure>;
using Out = core::Result<Proposal, CommandFailure>;

// --- Parameters ---------------------------------------------------------------------

std::string param(const CommandContext& c, const std::string& key, const std::string& fallback = {});
bool param_int(const CommandContext& c, const std::string& key, std::int64_t& out);
bool param_on(const CommandContext& c, const std::string& key);
std::optional<Rational> param_rational(const CommandContext& c, const std::string& key); // "3/8", "1"
std::optional<core::BaseValue> base_of(const std::string& v); // "B", "1", "2", "4" ... "128"

CommandFailure precondition(Reason r = Reason::none);

// --- Bar maps -----------------------------------------------------------------------

// Bar maps by flow, built once per command.
struct Bars {
    const Score* score = nullptr;
    std::map<Id, model::BarMap> maps;
    const model::BarMap& of(Id flow);
    void reset(const Score& s) {
        score = &s;
        maps.clear();
    }
};

// --- Where an event is ------------------------------------------------------------

struct Place {
    Id event;
    Id flow, staff, timeline, cell, bar, voice;
    std::size_t bar_index = 0;
    std::int64_t voice_number = 1;
    Rational onset;          // flow time (a grace event: its principal's onset, or end for "after")
    Rational length;         // flow time; 0 for a grace event
    std::vector<Id> tuplets; // enclosing tuplets, outermost first
    Id root;                 // the voice item holding the event
    Id container;            // the voice or the innermost tuplet (or two-note tremolo)
    Rational local_onset;    // onset in the container's time (content time in a tuplet)
    Rational local_length;   // length in the container's time
    bool grace = false;
    Id principal;            // of a grace event
};
std::optional<Place> place_of(const Score& s, Bars& bars, Id event);

// Where an event lies in its bar without building the flow's bar map (for
// stages that check many events): its flow, staff, bar, offset in the bar
// and length (principal events; a grace event: its principal's onset and
// length 0).
struct BarPlace {
    Id flow, staff, bar;
    Rational offset, length;
};
std::optional<BarPlace> bar_place(const Score& s, Id event);
// Whether event b starts where event a ends, in one flow (bars counted from
// the flow's bar list).
bool adjacent(const Score& s, const BarPlace& a, const BarPlace& b);

// The flow time span [start, end) of a range selection and its staves.
struct Span {
    Id flow;
    Rational start, end;
    std::vector<Id> staves;
};
std::optional<Span> span_of(const Score& s, Bars& bars, const Selection& sel);

// The principal events whose onset lies in [start, end) on the span's staves,
// in time, staff and voice order (R-018). With `voice` > 0, that voice only.
std::vector<Place> events_in(const Score& s, Bars& bars, const Span& span, std::int64_t voice = 0);

// Events and notes a selection names: single and list selections by their
// IDs (a note gives its event), ranges by events_in. Grace events are
// included only when named.
std::vector<Id> selected_events(const Score& s, Bars& bars, const Selection& sel);
// Notes: named notes, and every note of named events (and of a range).
std::vector<Id> selected_notes(const Score& s, Bars& bars, const Selection& sel);

bool is_event(const Score& s, Id id);
bool is_grace_event(const Score& s, Id id);

// The events of the tie chain through `event` (R-067: every note tied and
// equal note counts), in order.
std::vector<Id> chain_of(const Score& s, Id event);

// --- Items as segments ----------------------------------------------------------------

// One item of a container with its time in the container's time frame.
struct Item {
    Id id;
    Rational start, length;
    SegmentKind kind = SegmentKind::rest; // sound, rest, space; atomic for tuplets and tremolos
};
// The items of a voice (flow time, from the bar's start) or a tuplet (content
// time from 0).
std::vector<Item> items_of(const Score& s, Id container, Rational start, Rational bar_duration);

Segment kept(const Item& item);
Segment free_segment(SegmentKind kind, Rational onset, Rational length);
// A voice absent from a bar (R-045: voice 1 is then a bar rest).
Segment absent_segment(std::int64_t voice, Rational onset, Rational length);

// Every item of one bar of a voice as a kept segment (absent: one absent
// segment).
std::vector<Segment> bar_segments(const Score& s, const model::BarMap& bars, Id timeline, std::size_t bar,
                                  std::int64_t voice);

// --- Writers ---------------------------------------------------------------------------

// The segments of one voice over bars [first, last] of a staff, to write.
struct VoicePlan {
    Id flow, staff;
    std::int64_t voice = 1;
    std::size_t first = 0, last = 0;
    std::vector<Segment> segments;
};

// Writes the plans with notate (sources read from `cur`), relocating kept
// items that change cell or voice with Move before the ReplaceItems of the
// cells (R-231), creating absent cells and voices, and deleting voices and
// cells that become absent. Plans of one cell are written together.
void write_plans(Score& cur, const model::BarMap& bars, std::vector<VoicePlan>& plans, const rhythm::Options& o,
                 std::vector<Primitive>& out);

// Rewrites a container's items: a voice (segments in flow time over its
// bar) or a tuplet (segments in content time).
void rewrite_container(Score& cur, Bars& bars, Id container, std::vector<Segment> segments,
                       const rhythm::Options& o, std::vector<Primitive>& out);

// The segments of a container as kept items (a voice: over its bar).
std::vector<Segment> container_segments(const Score& s, Bars& bars, Id container, Rational* start = nullptr,
                                        Rational* length = nullptr);

// R-029 items 2, 3 and 6 on a list of segments (a voice stream or a
// tuplet's content, chains joined): `written` (segments in order, covering
// [t, e) exactly) replaces what lay in [t, e); an event that started before
// t is shortened, the remainder of a sound whose attack was overwritten (its
// whole chain) becomes implicit rests, absent segments in the span are
// filled around it (fill kind `fill`). Every other segment is kept as its
// items. Fails with X-SPLITS-ATOMIC when the span cuts an atomic block.
// `overwritten` counts the sounding chains whose attack was removed and
// that are not sources of `written` (INV-11). `bar_duration_at` gives the
// duration of the bar at a time (bar rests).
core::Result<std::vector<Segment>, CommandFailure>
overwrite(const Score& s, const std::vector<Segment>& stream, const std::function<Rational(Rational)>& bar_duration_at,
          Rational t, Rational e, std::vector<Segment> written, SegmentKind fill, std::size_t* overwritten = nullptr);

// The stream of a voice from bar `first` to the bar holding `e` (exclusive
// end), extended while a chain whose attack lies in [t, e) continues into
// the next bar (R-029 item 3: the whole chain becomes rests).
core::Result<rhythm::VoiceStream, CommandFailure>
stream_for(const Score& s, const model::BarMap& bars, const rhythm::VoiceRef& voice, std::size_t first, Rational t,
           Rational e);

// Applies a primitive to `cur` and appends it.
inline void push(Score& cur, Primitive p, std::vector<Primitive>& out) { rd::push(cur, std::move(p), out); }
void push_set(Score& cur, std::vector<Primitive>& out, Id id, model::Property property, model::PropertyValue value);
void push_delete(Score& cur, std::vector<Primitive>& out, Id id);
// ReplaceItems of the voice holding `event` with the event's subtree
// replaced by `replacement`.
void replace_event(Score& cur, Id event, Subtree replacement, std::vector<Primitive>& out);

// Appends note subtrees to an event's subtree in canonical pre-order (after
// the subtrees of its existing notes, before its grace groups and
// attachments), and lists them in the event's notes.
void append_notes(Subtree& tree, const std::vector<Object>& notes);

// Turns a chord into a rest keeping its ID (R-065): attachments a rest
// cannot carry are deleted (all of them with `all_attachments`), grace
// groups follow R-055 (moved before the next chord of the voice, or deleted
// and reported) unless `delete_grace`.
void to_rest(Score& cur, Bars& bars, Id event, bool all_attachments, bool delete_grace, std::vector<Primitive>& out,
             std::vector<StepName>& messages);
bool rest_may_carry(const model::AttachmentContent& content);

// The location of a flow time on a staff (R-011).
CommandFailure located(CommandFailure f, const Score& s, Id flow, Id staff, Rational t);

// A proposal with the given primitives, the selection after and a name.
Proposal proposal(const CommandContext& c, std::vector<Primitive> prims, Selection after, const std::string& name);

template <class F>
Out guarded_out(F&& body) {
    return rd::guarded<Proposal>(std::forward<F>(body));
}

} // namespace jubelle::editing::edit::detail
