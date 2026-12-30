// jubelle_editing: the paste of a fragment (SPEC-021 sections 10.2 to 10.5),
// T-M02-06.
#pragma once

#include "clip_codec.h"
#include "clip_internal.h"

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace jubelle::editing::clip::detail {

enum class PasteMode : std::uint8_t { overwrite, merge_chords, insert };

// R-102's parameters.
struct PasteParams {
    std::optional<std::set<Category>> categories; // none: all that are in the fragment
    std::map<std::int64_t, std::int64_t> voice_map;
    PasteMode mode = PasteMode::overwrite;
    bool written_pitch = false;
    std::int64_t times = 1;
    bool append_bars = false;
    std::int64_t map_voice(std::int64_t v) const {
        auto it = voice_map.find(v);
        return it == voice_map.end() ? v : it->second;
    }
    static std::optional<PasteParams> from(const CommandContext& c);
};

// An item placed in destination flow time: a subtree with fresh IDs, or a
// fill (no tree) written by notate.
struct Placed {
    Rational at, length;
    Subtree tree;
    bool space = false;
};
// A span of one destination voice that the paste overwrites, with its items
// and the notes whose ties leave the fragment (with their event's end).
struct Region {
    Rational t, e;
    std::vector<Placed> items;
    std::vector<std::pair<Id, Rational>> tie_out;
};
// A pasted item in a frame, with its onset and length.
struct Timed {
    Rational at, length;
    Subtree tree;
};

struct Paster {
    const CommandContext& ctx;
    const Fragment& frag;
    PasteParams params;
    Score cur;
    Bars bars;
    rhythm::Options opts;
    edit::Preferences prefs;
    std::vector<Primitive> prims;
    std::vector<StepName> messages;
    bool same_document = false;

    // Destination (R-099 item 1).
    Id flow, first_staff;
    Rational t, total;
    std::int64_t anchor_voice = 0;
    bool preset = false; // the destination is set by the caller
    std::vector<Id> dest; // per fragment staff (none: left out)
    std::size_t staves_left_out = 0;
    bool system_ok = false;

    // IDs.
    rd::IdSource ids;
    std::map<std::size_t, std::map<Id, Id>> copies; // per copy: source ID -> fresh ID
    std::set<Id> kept_library;
    std::map<Id, Id> library_ids;
    std::vector<const Subtree*> library_copies;

    // Cell targets, written once (R-201).
    std::map<std::pair<Id, std::size_t>, std::size_t> target_index;
    std::vector<rd::CellContent> targets;
    std::vector<std::pair<Id, std::int64_t>> touched_voices;
    std::map<Id, Id> redirected; // a split event's note -> the note of its last piece
    std::size_t overwritten = 0;

    // Partial completion (R-012, R-101).
    std::uint64_t done_count = 0, left_out = 0;
    std::vector<std::string> left_out_places;

    Paster(const CommandContext& c, const Fragment& f, PasteParams pp);

    bool wanted(Category k) const;
    CommandFailure at(CommandFailure f, Id staff, Rational time) const;
    void destination(const Selection& sel);
    void map_staves();
    void bounds();
    void instruments();
    void allocate(std::size_t copy);
    Id component_for(std::size_t piece_staff, Id component) const;
    Subtree remap(const Subtree& tree, std::size_t copy, std::size_t piece_staff) const;
    rd::CellContent& cell(Id timeline, std::size_t bar);
    void place_items(const std::vector<Placed>& items, const std::vector<rd::Frame>& frames, std::int64_t voice,
                     std::vector<std::vector<Timed>>& out, Id staff);
    void compose(Id staff, std::int64_t voice, std::vector<Region> regions);
    Rational tree_length(const Subtree& tree, Rational bar_duration) const;

    // clip_paste_run.cpp
    void note_left_out(Id staff, Rational time);
    bool adapt_notes(Subtree& tree, std::size_t piece_staff, Rational onset);
    void music();
    void merge_chords();
    void markings();
    void creates();
    void create_library();
    void creates_at(std::size_t copy, Rational base, bool markings_only_items);
    Out run(const Selection& sel);
};

// The paste core (overwrite and merge) on a snapshot; insert mode runs
// Insert time first (clip_paste_run.cpp).
Out paste_fragment(const CommandContext& c, const Fragment& fragment, const Selection& destination);

} // namespace jubelle::editing::clip::detail
