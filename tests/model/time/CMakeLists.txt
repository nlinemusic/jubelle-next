# Model tests, time (T-M01-06c): bars, meters, pickups, positions, the bar
# map, staff timelines and clef changes, bar insertion and deletion.
add_executable(jubelle_model_time_tests
    time_support.h
    time_test.cpp)
target_link_libraries(jubelle_model_time_tests PRIVATE jubelle::model Catch2::Catch2WithMain)
jubelle_target_settings(jubelle_model_time_tests)
catch_discover_tests(jubelle_model_time_tests DISCOVERY_MODE PRE_TEST)
