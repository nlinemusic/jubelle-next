add_executable(jubelle_selection_tests selection_test.cpp)
target_link_libraries(jubelle_selection_tests PRIVATE jubelle::selection)
if(NOT JUBELLE_SINGLE_THREAD)
    find_package(Threads REQUIRED)
    target_link_libraries(jubelle_selection_tests PRIVATE Threads::Threads)
endif()
jubelle_target_settings(jubelle_selection_tests)
add_test(NAME "SPEC-023 selection and structured Find and Select" COMMAND jubelle_selection_tests)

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
