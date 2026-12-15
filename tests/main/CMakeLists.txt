# Smoke tests: one per library, plus the build-flavour contract and the CLI.
add_executable(jubelle_main_tests
    smoke_core_test.cpp
    smoke_platform_test.cpp
    platform_layer_test.cpp
    smoke_model_test.cpp
    build_flavour_test.cpp)
target_link_libraries(jubelle_main_tests PRIVATE
    jubelle::core jubelle::platform jubelle::model Catch2::Catch2WithMain)
jubelle_target_settings(jubelle_main_tests)
catch_discover_tests(jubelle_main_tests DISCOVERY_MODE PRE_TEST)

add_test(NAME "SPEC-901-R-17 jubelle-cli exists, prints its version and exits with 0"
    COMMAND "${CMAKE_COMMAND}" "-DCLI=$<TARGET_FILE:jubelle-cli>" "-DVERSION=${PROJECT_VERSION}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/run_cli_test.cmake")
