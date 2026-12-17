# Model tests, tempo, recorded tempo and swing (T-M01-06e): tempo marks,
# gradual changes, fermata playback, the tempo function and seconds, takes
# and points, recording, swing feels, assignments, markings, the flow-start
# objects of bar edits.
add_executable(jubelle_model_tempo_tests
    ../structure/structure_support.h
    tempo_test.cpp
    swing_test.cpp)
target_link_libraries(jubelle_model_tempo_tests PRIVATE jubelle::model Catch2::Catch2WithMain)
jubelle_target_settings(jubelle_model_tempo_tests)
catch_discover_tests(jubelle_model_tempo_tests DISCOVERY_MODE PRE_TEST)
