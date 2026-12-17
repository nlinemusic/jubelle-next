# Model tests, Jubelle-specific records (T-M01-06g): linked passages and
# their repair, articulation-playback levels, repeats overview, timeline
# markers, dismissals, styles and font records, engraving rules, applied
# styles, page-turn breaks, Apply Part Layout, generation records, playback
# and stem-export setups, explicit layout sets, and seeded random sequences
# over every primitive so far.
add_executable(jubelle_model_jubelle_tests
    jubelle_support.h
    jubelle_test.cpp
    property_test.cpp)
target_link_libraries(jubelle_model_jubelle_tests PRIVATE jubelle::model Catch2::Catch2WithMain)
jubelle_target_settings(jubelle_model_jubelle_tests)
catch_discover_tests(jubelle_model_jubelle_tests DISCOVERY_MODE PRE_TEST)
