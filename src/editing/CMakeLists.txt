# jubelle_editing: the editing engine (T-M02-01): the undo/redo history
# (SPEC-020 section 5) and the command pipeline (SPEC-021 section 5), on top
# of the model's transactions and typed snapshots (T-M01-06h).
add_library(jubelle_editing STATIC
    include/jubelle/editing/step_name.h
    include/jubelle/editing/selection.h
    include/jubelle/editing/history.h
    include/jubelle/editing/compaction.h
    include/jubelle/editing/editor.h
    include/jubelle/editing/command.h
    step_name.cpp
    compaction.cpp
    history.cpp
    editor.cpp
    command.cpp)
add_library(jubelle::editing ALIAS jubelle_editing)
target_include_directories(jubelle_editing PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(jubelle_editing PUBLIC jubelle::model)
jubelle_target_settings(jubelle_editing)

# T-M02-02: the rhythm notation engine (SPEC-021 section 8).
target_sources(jubelle_editing PRIVATE
    include/jubelle/editing/rhythm.h
    rhythm_internal.h
    rhythm_meter.cpp
    rhythm_stream.cpp
    rhythm_write.cpp
    rhythm_tidy.cpp
    rhythm_regroup.cpp)

# T-M02-03: note input (SPEC-021 section 7) and the selection operations it
# needs (section 6).
target_sources(jubelle_editing PRIVATE
    include/jubelle/editing/note_input.h
    input_internal.h
    input_context.h
    input_state.cpp
    input_pitch.cpp
    input_context.cpp
    input_write.cpp
    input_selection.cpp
    input_commands.cpp)

# T-M02-05: editing existing music (SPEC-021 section 9): durations, delete,
# time shifting, voices, chords, ties, tuplets, grace notes, beams and
# markings.
target_sources(jubelle_editing PRIVATE
    include/jubelle/editing/edit_existing.h
    edit_internal.h
    edit_cores.h
    edit_support.cpp
    edit_rhythm.cpp
    edit_delete.cpp
    edit_time.cpp
    edit_voices.cpp
    edit_grace.cpp
    edit_marks.cpp
    edit_commands.cpp)

# T-M02-06: copy, cut and paste (SPEC-021 section 10): fragments, their
# serialisation, and the paste commands.
target_sources(jubelle_editing PRIVATE
    include/jubelle/editing/clipboard.h
    clip_codec.h
    clip_internal.h
    clip_paste.h
    clip_codec.cpp
    clip_copy.cpp
    clip_serial.cpp
    clip_paste.cpp
    clip_paste_run.cpp
    clip_commands.cpp)
