// jubelle_editing: the command cores of section 9 (T-M02-05), registered in
// edit_commands.cpp.
#pragma once

#include "edit_internal.h"

namespace jubelle::editing::edit::detail {

// 9.1 durations
core::Result<std::size_t, CommandFailure> set_duration_of(Score& cur, Bars& bars, Id event, model::NoteValue value,
                                                         const Preferences& prefs, const rhythm::Options& o,
                                                         std::vector<Primitive>& out, std::vector<StepName>& messages,
                                                         Id* first_out);
Out set_durations(const CommandContext& c, const std::function<std::optional<model::NoteValue>(const EventData&)>& value_for,
                  const std::string& name);
Out halve_double(const CommandContext& c, bool halve);
// 9.2 delete
Out delete_selection(const CommandContext& c);
Out clear_bars(const CommandContext& c);
// 9.3 time
Out insert_time(const CommandContext& c);
Out delete_time(const CommandContext& c);
// 9.4 voices
Out move_to_voice(const CommandContext& c);
Out exchange_voices(const CommandContext& c);
Out reset_default_voice(const CommandContext& c);
// 9.5 chords and notes
Out add_pitch(const CommandContext& c);
Out keep_or_delete_edge(const CommandContext& c, bool top, bool keep);
Out staff_shift(const CommandContext& c);
Out set_notehead(const CommandContext& c);
Out set_stem(const CommandContext& c);
Out set_flag(const CommandContext& c, bool visibility);
Out set_colour(const CommandContext& c);
// 9.6 ties
Out remove_ties(const CommandContext& c);
Out tie_selection(const CommandContext& c);
Out join_tied(const CommandContext& c);
Out split_note(const CommandContext& c);
std::optional<Id> tie_target(const Score& s, Bars& bars, Id note);
// 9.7 tuplets
Out create_tuplet_range(const CommandContext& c);
Out remove_tuplets(const CommandContext& c);
Out change_tuplet(const CommandContext& c);
Out tuplet_display(const CommandContext& c);
Out select_tuplet(const CommandContext& c);
// 9.8 grace notes
Out grace_kind(const CommandContext& c);
Out grace_value(const CommandContext& c);
Out grace_side(const CommandContext& c);
Out grace_delete(const CommandContext& c);
Out grace_playback(const CommandContext& c);
Out grace_make_real(const CommandContext& c);
Out make_grace(const CommandContext& c);
// 9.9 beams
Out beam_set(const CommandContext& c);
Out beam_reset(const CommandContext& c);
Out beam_together(const CommandContext& c);
Out beam_feather(const CommandContext& c);
// 9.10 markings
Out add_marking(const CommandContext& c);

} // namespace jubelle::editing::edit::detail
