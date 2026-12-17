# Model tests, condensing data (T-M01-06f): condensing settings, custom
# groups and their compatibility, manual changes with option overrides.
add_executable(jubelle_model_condensing_tests
    ../layouts/layout_support.h
    condensing_test.cpp)
target_link_libraries(jubelle_model_condensing_tests PRIVATE jubelle::model Catch2::Catch2WithMain)
jubelle_target_settings(jubelle_model_condensing_tests)
catch_discover_tests(jubelle_model_condensing_tests DISCOVERY_MODE PRE_TEST)
