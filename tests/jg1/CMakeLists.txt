add_executable(jubelle_jg1_tests plan_test.cpp)
jubelle_target_settings(jubelle_jg1_tests)
add_test(NAME "SPEC-900-R-23 and R-25 JG1 planning" COMMAND jubelle_jg1_tests)

add_executable(jubelle_jg1_model_tests model_test.cpp model_adapter.cpp)
target_link_libraries(jubelle_jg1_model_tests PRIVATE jubelle::model)
jubelle_target_settings(jubelle_jg1_model_tests)
add_test(NAME "SPEC-900-R-23 R-24 R-25 JG1 reference documents" COMMAND jubelle_jg1_model_tests)

# Optional diagnostics: no CTest registration or wall-clock threshold in CI.
add_executable(jubelle_jg1_bench EXCLUDE_FROM_ALL bench.cpp model_adapter.cpp)
target_link_libraries(jubelle_jg1_bench PRIVATE jubelle::model)
if(WIN32)
    target_link_libraries(jubelle_jg1_bench PRIVATE Psapi)
endif()
jubelle_target_settings(jubelle_jg1_bench)
