# Model tests, key signatures (T-M01-06e): key values, the global key map,
# local keys, the key in force, written keys and overrides.
add_executable(jubelle_model_keys_tests
    ../structure/structure_support.h
    keys_test.cpp)
target_link_libraries(jubelle_model_keys_tests PRIVATE jubelle::model Catch2::Catch2WithMain)
jubelle_target_settings(jubelle_model_keys_tests)
catch_discover_tests(jubelle_model_keys_tests DISCOVERY_MODE PRE_TEST)
