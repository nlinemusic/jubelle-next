// Jubelle Next proprietary headless resolved accidentals (SPEC-040).
#pragma once
#include "jubelle/accidentals/spelling.h"
#include "jubelle/core/time.h"
#include <map>
#include <string>
#include <vector>

namespace jubelle::accidentals {
using core::FlowInstant;
enum class Preset { off, standard, thorough };
enum class TieRestate { plain, parentheses, none };
enum class Enclosure { none, parentheses, brackets };
enum class Reason { none, required, next_bars, other_octaves, other_staves,
    after_grace, after_clef, after_key, other_instruments, override_display, tie_restate };
struct Settings {
    bool enabled=false; // SPEC-040 Q-040-01: provisional off
    int next_bars=1;
    int max_beats=0;
    bool other_octaves=false, other_staves=false, after_grace=true,
        after_clef=false, after_key=true, other_instruments=false, parentheses=false;
    bool natural_prefix=false;
    TieRestate tie_restate=TieRestate::plain;
    bool keyless_written_simplify=true;
    static Settings preset(Preset,bool enabled=true);
    friend bool operator==(const Settings&,const Settings&)=default;
};
struct StateValue {
    Rational alteration;
    bool conflicted=false;
    friend bool operator==(const StateValue&,const StateValue&)=default;
};
struct Deviation {
    StateValue value;
    int age{}; // 1..4, includes rest bars
    std::optional<Rational> distance; // exact beats from last note through end of preceding bar
    friend bool operator==(const Deviation&,const Deviation&)=default;
};
struct LetterDeviation {std::int32_t octave{};Deviation record;friend bool operator==(const LetterDeviation&,const LetterDeviation&)=default;};
struct Context {
    std::map<Slot,Deviation> slots;
    std::map<Letter,LetterDeviation> letters;
    // Non-default tie-chain spellings belong to the presentation adapter;
    // a caller can retain those separately per chain.
    friend bool operator==(const Context&,const Context&)=default;
};
Context merge_contexts(std::span<const Context>);

// Provided by geometry-free presentation/S0.1. Each visible pitched note
// belongs to its printing staff, not its owning voice's home staff. The
// instant's flow_time is relative to the bar (after-grace at end allowed).
// The beat coordinate is exact, in the meter's grouping, in [0, bar_beats].
struct NoteInput {
    Id note,event,principal; // principal event for a grace note, otherwise none
    SpelledPitch displayed,concert;
    FlowInstant instant;
    Rational beat;
    std::int64_t voice=1;
    bool visible=true, pitched=true, tie_continuation=false;
    model::AccidentalDisplay override_display=model::AccidentalDisplay::automatic;
    std::optional<std::string> explicit_glyph;
};
enum class ChangeKind { key, clef, octave_boundary };
struct Change {
    FlowInstant instant;
    ChangeKind kind;
    KeySignature key; // only for key change
    bool cancellation_shown=true;
};
struct StaffBar {
    Id staff,instrument,bar;
    KeySignature initial_key; // shown key, before any explicit change at bar start
    bool prints_accidentals=true;
    Rational bar_beats=Rational::integer(4);
    Rational duration=Rational::integer(1); // actual bar length, whole-note units
    Settings settings;
    Context entry;
    std::vector<Change> changes;
    std::vector<NoteInput> notes;
};
struct ResolvedNote {
    Id note,staff;
    SpelledPitch displayed;
    StateValue assumed;
    bool required{}, shown{}, would_show{}, tie_candidate{}, glyph_fallback{};
    bool natural_prefix{};
    Reason reason=Reason::none;
    Enclosure enclosure=Enclosure::none;
    std::string glyph; // empty when not currently shown
    bool hidden_required{},enclosed_required{},stale_override{};
    // Candidate glyph is retained for S4, irrespective of courtesy switch.
    std::string tie_glyph;
    friend bool operator==(const ResolvedNote&,const ResolvedNote&)=default;
};
struct StaffResult {
    Id staff,bar;
    std::vector<ResolvedNote> notes;
    Context exit;
    std::map<Slot,StateValue> final_state;
    KeySignature final_key;
    friend bool operator==(const StaffResult&,const StaffResult&)=default;
};
// Resolve a complete set of presented staff-bars at one written bar;
// partner data is only consulted for explicitly enabled courtesy rules.
// No document or input is modified. False/nullopt denotes malformed inputs
// or unrepresentable rational beat arithmetic.
std::optional<std::vector<StaffResult>> resolve_bar(std::span<const StaffBar>);
// Reader state immediately before instant (change controls at instant apply,
// notes at that instant do not). Absent slots use key_alteration(result.key).
struct StateAt {KeySignature key;std::map<Slot,StateValue> slots;};
std::optional<StateAt> state_at(const StaffBar&,FlowInstant);
ResolvedNote at_system_start(ResolvedNote,model::AccidentalDisplay,TieRestate);
// Locale-independent G10 text: bar/staff/note, displayed pitch, shown,
// reason, enclosure, glyph and restatement/warning flags. Caller supplies
// written bar order (resolve_flow does so); staff order is canonical.
std::string resolved_dump(std::span<const StaffResult>);
struct Glyph {std::string name;bool fallback{};};
Glyph accidental_glyph(Rational,std::optional<std::string> explicit_name={});
} // namespace jubelle::accidentals
