# Model tests, organisation objects (T-M01-06b): value types, score root,
# metadata, flows, players, instruments, staves, drum kits, tunings;
# primitives and inverses; invariants; deletion and copy policies; seeded
# random primitive sequences; snapshot concurrency.
add_executable(jubelle_model_organisation_tests
    support.h
    fixture.h
    pitch_test.cpp
    organisation_test.cpp
    primitive_test.cpp
    invariant_test.cpp
    policy_test.cpp
    dump_test.cpp
    property_test.cpp
    concurrency_test.cpp)
find_package(Threads REQUIRED)
target_link_libraries(jubelle_model_organisation_tests PRIVATE
    jubelle::model Catch2::Catch2WithMain Threads::Threads)
jubelle_target_settings(jubelle_model_organisation_tests)
catch_discover_tests(jubelle_model_organisation_tests DISCOVERY_MODE PRE_TEST)
