# Model tests, layouts (T-M01-06f): layout kinds, page setup, breaks, locks,
# ranges, width factors, spacers, staff and system visibility, element
# overrides, frames, page templates, the resolution order, policies, bar
# deletion, and seeded random sequences over every primitive so far.
add_executable(jubelle_model_layouts_tests
    layout_support.h
    layout_test.cpp
    property_test.cpp)
target_link_libraries(jubelle_model_layouts_tests PRIVATE jubelle::model Catch2::Catch2WithMain)
jubelle_target_settings(jubelle_model_layouts_tests)
catch_discover_tests(jubelle_model_layouts_tests DISCOVERY_MODE PRE_TEST)
