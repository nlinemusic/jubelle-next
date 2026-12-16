# Model tests, content (T-M01-06c): cells, voices, events, tuplets,
# tremolos, grace notes, notes, ties, instrument changes against content;
# ReplaceItems, deletion and copy policies, the full validator; seeded
# random primitive sequences over the combined primitives.
add_executable(jubelle_model_events_tests
    ../time/time_support.h
    content_test.cpp
    edit_test.cpp
    property_test.cpp)
target_link_libraries(jubelle_model_events_tests PRIVATE jubelle::model Catch2::Catch2WithMain)
jubelle_target_settings(jubelle_model_events_tests)
catch_discover_tests(jubelle_model_events_tests DISCOVERY_MODE PRE_TEST)
