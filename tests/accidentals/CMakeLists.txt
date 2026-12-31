add_executable(jubelle_accidental_golden_tests golden_test.cpp)
target_link_libraries(jubelle_accidental_golden_tests PRIVATE jubelle::accidentals)
jubelle_target_settings(jubelle_accidental_golden_tests)
add_test(NAME "SPEC-040 verified accidental spelling and courtesy goldens"
    COMMAND jubelle_accidental_golden_tests "${CMAKE_CURRENT_SOURCE_DIR}/G10-example.txt")
add_executable(jubelle_accidental_property_tests property_test.cpp)
target_link_libraries(jubelle_accidental_property_tests PRIVATE jubelle::accidentals)
jubelle_target_settings(jubelle_accidental_property_tests)
add_test(NAME "SPEC-040 seeded accidental reader and transposition properties"
    COMMAND jubelle_accidental_property_tests)
