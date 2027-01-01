add_executable(jubelle_selection_tests selection_test.cpp)
target_link_libraries(jubelle_selection_tests PRIVATE jubelle::selection)
if(NOT JUBELLE_SINGLE_THREAD)
    find_package(Threads REQUIRED)
    target_link_libraries(jubelle_selection_tests PRIVATE Threads::Threads)
endif()
jubelle_target_settings(jubelle_selection_tests)
add_test(NAME "SPEC-023 selection and structured Find and Select" COMMAND jubelle_selection_tests)

add_executable(jubelle_simple_filter_tests simple_filter_test.cpp)
target_link_libraries(jubelle_simple_filter_tests PRIVATE jubelle::selection)
if(NOT JUBELLE_SINGLE_THREAD)
    target_link_libraries(jubelle_simple_filter_tests PRIVATE Threads::Threads)
endif()
jubelle_target_settings(jubelle_simple_filter_tests)
add_test(NAME "SPEC-023 R-65 C10 C11 C13 C19 C22 structured filters" COMMAND jubelle_simple_filter_tests)

# Independent owner-requested arranging regression suite, test-only branch.
add_executable(jubelle_chord_position_regression_tests chord_position_regression_test.cpp)
target_link_libraries(jubelle_chord_position_regression_tests PRIVATE jubelle::selection)
if(NOT JUBELLE_SINGLE_THREAD)
    target_link_libraries(jubelle_chord_position_regression_tests PRIVATE Threads::Threads)
endif()
jubelle_target_settings(jubelle_chord_position_regression_tests)
add_test(NAME "SPEC-023 R-65 C18 independent chord-position regression"
    COMMAND jubelle_chord_position_regression_tests)
add_test(NAME "SPEC-023 R-81 R-87 inner-note pitch order"
    COMMAND jubelle_chord_position_regression_tests spec-order)

add_executable(jubelle_jazz_marking_regression_tests jazz_marking_regression_test.cpp)
target_link_libraries(jubelle_jazz_marking_regression_tests PRIVATE jubelle::selection)
jubelle_target_settings(jubelle_jazz_marking_regression_tests)
add_test(NAME "SPEC-023 independent jazz marking selection" COMMAND jubelle_jazz_marking_regression_tests)

add_executable(jubelle_rhythm_jazz_regression_tests rhythm_jazz_regression_test.cpp)
target_link_libraries(jubelle_rhythm_jazz_regression_tests PRIVATE jubelle::selection Catch2::Catch2WithMain)
jubelle_target_settings(jubelle_rhythm_jazz_regression_tests)
add_test(NAME "SPEC-001 R-041 R-052 R-067 SPEC-023 R-65 R-68 R-166 jazz and rhythm regression"
    COMMAND jubelle_rhythm_jazz_regression_tests)
