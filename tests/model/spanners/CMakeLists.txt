# Model tests, spanners (T-M01-06d): kinds, anchors, scopes, the spanner
# invariants, retarget-nearest, clipping on bar deletion, copy, the
# canonical dump; seeded random primitive sequences over every primitive so
# far (organisation, time, content, attachments, spanners).
add_executable(jubelle_model_spanners_tests
    ../attachments/marking_support.h
    spanner_test.cpp
    policy_test.cpp
    property_test.cpp)
target_link_libraries(jubelle_model_spanners_tests PRIVATE jubelle::model Catch2::Catch2WithMain)
jubelle_target_settings(jubelle_model_spanners_tests)
catch_discover_tests(jubelle_model_spanners_tests DISCOVERY_MODE PRE_TEST)
