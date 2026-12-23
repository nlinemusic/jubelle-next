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
