add_executable(jubelle_model_transaction_tests transaction_test.cpp)
target_link_libraries(jubelle_model_transaction_tests PRIVATE jubelle::model)
if(NOT JUBELLE_SINGLE_THREAD)
    find_package(Threads REQUIRED)
    target_link_libraries(jubelle_model_transaction_tests PRIVATE Threads::Threads)
endif()
jubelle_target_settings(jubelle_model_transaction_tests)
add_test(NAME "SPEC-001-R-170 to R-186 transaction and snapshot integration" COMMAND jubelle_model_transaction_tests)

# T-M02-04: the incremental validator (SPEC-001-R-170, R-180; SPEC-002-R-91,
# R-94): scoped checks against the full validator, the equivalence property
# over seeded transaction sequences, and edit-latency measurements.
# T-M01-15: one long live session through a ModelDocument (session_test.cpp).
add_executable(jubelle_model_incremental_tests
    incremental_support.h
    incremental_test.cpp
    incremental_bench_test.cpp
    session_test.cpp)
target_link_libraries(jubelle_model_incremental_tests PRIVATE jubelle::model Catch2::Catch2WithMain)
if(NOT JUBELLE_SINGLE_THREAD)
    find_package(Threads REQUIRED)
    target_link_libraries(jubelle_model_incremental_tests PRIVATE Threads::Threads)
endif()
jubelle_target_settings(jubelle_model_incremental_tests)
catch_discover_tests(jubelle_model_incremental_tests DISCOVERY_MODE PRE_TEST)

# T-M01-12: model performance (SPEC-001-R-190, R-194, R-209, R-180; SPEC-900
# PB-113, PB-119): compact object storage, allocation-free snapshot acquire,
# ReplaceItems skipping unchanged objects, scoped validation of cell
# creation, and memory and latency measurements. This executable replaces
# the global allocation functions to count heap bytes (perf_alloc.cpp).
add_executable(jubelle_model_perf_tests
    incremental_support.h
    perf_support.h
    perf_alloc.cpp
    perf_bench_test.cpp
    perf_test.cpp)
target_link_libraries(jubelle_model_perf_tests PRIVATE jubelle::model Catch2::Catch2WithMain)
if(NOT JUBELLE_SINGLE_THREAD)
    find_package(Threads REQUIRED)
    target_link_libraries(jubelle_model_perf_tests PRIVATE Threads::Threads)
endif()
jubelle_target_settings(jubelle_model_perf_tests)
catch_discover_tests(jubelle_model_perf_tests DISCOVERY_MODE PRE_TEST)
