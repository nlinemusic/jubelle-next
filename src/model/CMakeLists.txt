# jubelle_model: the score data model (SPEC-001). T-M01-06b adds the
# organisation objects (value types, score root, metadata, flows, players,
# instruments, staves, drum kits, tunings) with their primitives and
# invariant checker; the placeholder of T-M01-00 is kept for the smoke test.
# T-M01-06c adds time (bars, meters, staff timelines, clef changes) and
# content (cells, voices, events, tuplets, tremolos, grace groups, notes),
# the ReplaceItems primitive and the registered checkers.
# T-M01-06d adds attachments and spanners, with their policies and checks.
# T-M01-06e adds structure and navigation, tempo, recorded tempo and swing,
# key signatures, the text-style, chord-convention and technique libraries
# and the playback settings.
# T-M01-06f adds layouts and condensing data.
# T-M01-06g adds the Jubelle-specific records.
add_library(jubelle_model STATIC
    placeholder.cpp
    include/jubelle/model/placeholder.h
    include/jubelle/model/pitch.h
    include/jubelle/model/organisation.h
    include/jubelle/model/boxed.h
    include/jubelle/model/references.h
    include/jubelle/model/score.h
    include/jubelle/model/property.h
    include/jubelle/model/primitive.h
    include/jubelle/model/validate.h
    include/jubelle/model/edit.h
    include/jubelle/model/dump.h
    include/jubelle/model/testing.h
    organisation/errors.h
    organisation/score_internal.h
    organisation/pitch.cpp
    organisation/organisation.cpp
    organisation/references.cpp
    organisation/score.cpp
    organisation/property.cpp
    organisation/primitive.cpp
    organisation/validate.cpp
    # T-M02-04: the incremental validator.
    organisation/incremental_internal.h
    organisation/validate_incremental.cpp
    organisation/edit.cpp
    organisation/dump.cpp
    organisation/testing.cpp
    # T-M01-06c: time (SPEC-001 section 5.6, R-023) and content (5.7).
    include/jubelle/model/time_data.h
    include/jubelle/model/event_data.h
    include/jubelle/model/time.h
    include/jubelle/model/events.h
    time/extension_internal.h
    time/values.cpp
    time/bar_map.cpp
    time/bar_edit.cpp
    events/fields_internal.h
    events/replace_items_internal.h
    events/replace_items.cpp
    events/content.cpp
    events/checks_internal.h
    events/checks.cpp
    events/registry.cpp
    # T-M01-06d: attachments (SPEC-001 section 5.8) and spanners (5.9).
    include/jubelle/model/attachment_data.h
    include/jubelle/model/spanner_data.h
    include/jubelle/model/attachments.h
    include/jubelle/model/spanners.h
    attachments/print_internal.h
    attachments/values_internal.h
    attachments/print.cpp
    attachments/values.cpp
    attachments/checks.cpp
    spanners/markings_internal.h
    spanners/values.cpp
    spanners/checks.cpp
    spanners/policies.cpp
    # T-M01-06e: structure and navigation (SPEC-001 section 5.10), tempo and
    # swing (5.11), key signatures (5.12), the libraries and playback
    # settings.
    include/jubelle/model/key_data.h
    include/jubelle/model/structure_data.h
    include/jubelle/model/tempo_data.h
    include/jubelle/model/keys.h
    include/jubelle/model/structure.h
    include/jubelle/model/tempo.h
    structure/print_internal.h
    structure/structure_internal.h
    structure/values.cpp
    structure/print.cpp
    structure/policies.cpp
    structure/playback_order.cpp
    structure/checks.cpp
    tempo/tempo_internal.h
    tempo/values.cpp
    tempo/tempo_map.cpp
    tempo/swing.cpp
    tempo/recording.cpp
    tempo/checks.cpp
    keys/keys_internal.h
    keys/values.cpp
    keys/keys.cpp
    keys/checks.cpp
    # T-M01-06f: layouts (SPEC-001 section 5.13) and condensing data (5.14).
    include/jubelle/model/layout_data.h
    include/jubelle/model/condensing_data.h
    include/jubelle/model/layouts.h
    include/jubelle/model/condensing.h
    layouts/layouts_internal.h
    layouts/values.cpp
    layouts/print.cpp
    layouts/policies.cpp
    layouts/checks.cpp
    layouts/layouts.cpp
    condensing/values.cpp
    condensing/condensing.cpp
    # T-M01-06g: the Jubelle-specific records (SPEC-001 section 5.15).
    include/jubelle/model/jubelle_data.h
    include/jubelle/model/jubelle.h
    jubelle/jubelle_internal.h
    jubelle/fields_internal.h
    jubelle/values.cpp
    jubelle/print.cpp
    jubelle/checks.cpp
    jubelle/jubelle.cpp
    include/jubelle/model/transaction.h
    transactions/remap_internal.h
    transactions/transaction.cpp)
add_library(jubelle::model ALIAS jubelle_model)
target_include_directories(jubelle_model PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(jubelle_model PUBLIC jubelle::core jubelle::snapshots)
jubelle_target_settings(jubelle_model)
