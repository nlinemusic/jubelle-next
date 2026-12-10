# Core value tests (T-M01-01): rationals, musical time values, IDs, results.
add_executable(jubelle_core_values_tests
    result_test.cpp
    rational_test.cpp
    rational_property_test.cpp
    time_test.cpp
    id_test.cpp
    property.h)
target_link_libraries(jubelle_core_values_tests PRIVATE jubelle::core Catch2::Catch2WithMain)
jubelle_target_settings(jubelle_core_values_tests)
catch_discover_tests(jubelle_core_values_tests DISCOVERY_MODE PRE_TEST)

add_test(NAME "SPEC-001-R-001 core value types use no floating point"
    COMMAND "${CMAKE_COMMAND}" "-DCORE_DIR=${CMAKE_SOURCE_DIR}/src/core"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/no_float_check.cmake")

if(JUBELLE_COMPILER_FAMILY STREQUAL "gcc-like")
    add_test(NAME "SPEC-002-R-76 ignoring a Result fails a warnings-as-errors build"
        COMMAND "${CMAKE_COMMAND}" "-DCXX=${CMAKE_CXX_COMPILER}"
                "-DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/src/core/include"
                "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/nodiscard_check.cmake")
endif()
