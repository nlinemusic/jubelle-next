# Jubelle Next: the M01 exit measurements (T-M01-11; SPEC-900 v0.6). Engine
# only (SPEC-900-R-13). The results are in M01-RESULTS.md.
add_executable(jubelle_m01_bench m01_bench.cpp)
target_link_libraries(jubelle_m01_bench PRIVATE jubelle_jg1 jubelle::model jubelle::snapshots)
jubelle_target_settings(jubelle_m01_bench)
# The bench counts allocations by replacing the global allocation functions,
# except in the sanitizer builds, whose runtimes own them.
if(JUBELLE_SANITIZE OR JUBELLE_SANITIZE_THREAD)
    target_compile_definitions(jubelle_m01_bench PRIVATE JUBELLE_BENCH_COUNTING=0)
else()
    target_compile_definitions(jubelle_m01_bench PRIVATE JUBELLE_BENCH_COUNTING=1)
endif()
# CI runs the bench in its quick form only, so that it keeps building and
# running; CI runners are gate machines whose timings are never judged
# against the budgets (SPEC-900-R-04).
add_test(NAME "SPEC-900-R-13 M01 benchmarks run (quick form, not judged)"
    COMMAND jubelle_m01_bench quick)
