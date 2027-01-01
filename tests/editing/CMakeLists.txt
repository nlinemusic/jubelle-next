# Editing engine tests (T-M02-01): the history (SPEC-020 section 5) against
# golden cases and a reference oracle, and the command pipeline (SPEC-021
# section 5).
add_executable(jubelle_editing_tests
    support.h
    history_test.cpp
    command_test.cpp
    property_test.cpp)
target_link_libraries(jubelle_editing_tests PRIVATE jubelle::editing Catch2::Catch2WithMain)
if(NOT JUBELLE_SINGLE_THREAD)
    find_package(Threads REQUIRED)
    target_link_libraries(jubelle_editing_tests PRIVATE Threads::Threads)
endif()
jubelle_target_settings(jubelle_editing_tests)
catch_discover_tests(jubelle_editing_tests DISCOVERY_MODE PRE_TEST)

# T-M02-02: the rhythm notation engine (SPEC-021 section 8): the hierarchy and
# value rules, the golden set, writes, the tidy, Regroup rhythms, seeded
# write/undo properties and latency measurements.
target_sources(jubelle_editing_tests PRIVATE
    rhythm_support.h
    rhythm_values_test.cpp
    rhythm_golden_test.cpp
    rhythm_write_test.cpp
    rhythm_property_test.cpp
    rhythm_bench_test.cpp)

# T-M02-03: note input (SPEC-021 section 7): unit tests by requirement,
# scripted key-press sessions, seeded input-action properties and latency.
target_sources(jubelle_editing_tests PRIVATE
    input_support.h
    input_values_test.cpp
    input_session_test.cpp
    input_property_test.cpp
    input_bench_test.cpp)

# T-M02-05: editing existing music (SPEC-021 section 9): unit tests by
# requirement, scripted editing sessions, seeded editing-action properties
# and latency measurements.
target_sources(jubelle_editing_tests PRIVATE
    edit_support.h
    edit_values_test.cpp
    edit_property_test.cpp
    edit_session_test.cpp
    edit_bench_test.cpp)

# T-M02-06: copy, cut and paste (SPEC-021 section 10): unit tests by
# requirement, serialisation, scripted sessions, seeded copy/cut/paste
# properties and latency measurements.
target_sources(jubelle_editing_tests PRIVATE
    clip_support.h
    clip_values_test.cpp
    clip_serial_test.cpp
    clip_property_test.cpp
    clip_session_test.cpp
    clip_bench_test.cpp)

# Dot's R-210 follow-up: preserve the pipeline and tie semantics while
# avoiding duplicate materialization of the immutable score/cell data.
target_sources(jubelle_editing_tests PRIVATE paste_perf_regression_test.cpp)
