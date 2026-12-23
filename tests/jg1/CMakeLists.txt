add_executable(jubelle_jg1_tests plan_test.cpp)
jubelle_target_settings(jubelle_jg1_tests)
add_test(NAME "SPEC-900-R-23 and R-25 JG1 planning" COMMAND jubelle_jg1_tests)
