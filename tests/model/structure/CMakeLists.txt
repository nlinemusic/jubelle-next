# Model tests, structure and navigation (T-M01-06e): repeat flags, voltas,
# markers, jumps, bar repeats, playback passages, the playback order, bar
# deletion, the libraries, copy and paste, every new property; seeded random
# primitive sequences over every primitive so far.
add_executable(jubelle_model_structure_tests
    structure_support.h
    structure_test.cpp
    property_test.cpp)
target_link_libraries(jubelle_model_structure_tests PRIVATE jubelle::model Catch2::Catch2WithMain)
jubelle_target_settings(jubelle_model_structure_tests)
catch_discover_tests(jubelle_model_structure_tests DISCOVERY_MODE PRE_TEST)
