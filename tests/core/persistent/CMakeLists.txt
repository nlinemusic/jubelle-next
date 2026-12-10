# Persistent-container and hashing tests (T-M01-02).
add_executable(jubelle_core_persistent_tests
    hash_test.cpp
    vector_test.cpp
    map_test.cpp
    property_test.cpp
    concurrency_test.cpp
    support.h)
target_include_directories(jubelle_core_persistent_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    # The seeded property-test runner of the core value tests (property.h).
    "${CMAKE_CURRENT_SOURCE_DIR}/../values")
find_package(Threads REQUIRED)
target_link_libraries(jubelle_core_persistent_tests PRIVATE jubelle::core Catch2::Catch2WithMain Threads::Threads)
jubelle_target_settings(jubelle_core_persistent_tests)
catch_discover_tests(jubelle_core_persistent_tests DISCOVERY_MODE PRE_TEST)

# Micro-benchmark (SPEC-900 B-MODEL container share; M01 exit figure). Full
# sizes (10^3 to 10^6) in Release, a quick run elsewhere; --check gates the
# superseded-snapshot memory everywhere and the edit time in Release only.
add_executable(jubelle_core_persistent_bench persistent_bench.cpp)
target_link_libraries(jubelle_core_persistent_bench PRIVATE jubelle::core)
jubelle_target_settings(jubelle_core_persistent_bench)
add_test(NAME "SPEC-001-R-194 SPEC-900 persistent-container update benchmark"
    COMMAND jubelle_core_persistent_bench $<IF:$<CONFIG:Release>,--full,--quick> --check)
