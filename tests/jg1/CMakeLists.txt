add_executable(jubelle_jg1_tests plan_test.cpp)
jubelle_target_settings(jubelle_jg1_tests)
add_test(NAME "SPEC-900-R-23 and R-25 JG1 planning" COMMAND jubelle_jg1_tests)

# T-M01-11: the JG1 documents as model documents (SPEC-900-R-21 to R-25).
add_library(jubelle_jg1 STATIC document.cpp document.h events.h plan.h)
target_include_directories(jubelle_jg1 PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(jubelle_jg1 PUBLIC jubelle::model)
jubelle_target_settings(jubelle_jg1)

add_executable(jubelle_jg1_generator_tests generator_test.cpp)
target_link_libraries(jubelle_jg1_generator_tests PRIVATE jubelle_jg1)
jubelle_target_settings(jubelle_jg1_generator_tests)
# Release builds generate both full documents; other builds (debug and the
# sanitizers, where they would take too long) prefixes of both.
add_test(NAME "SPEC-900-R-21 R-22 R-24 JG1 documents are deterministic and valid"
    COMMAND jubelle_jg1_generator_tests $<IF:$<CONFIG:Release>,full,quick>)

# T-M01-11: the M01 exit's 10^6 random primitive-operation sequences
# (SPEC-901 section 6; SPEC-001-R-201), in 8 shards of 125 000 in Release;
# 8 shards of 2 000 in the other builds.
add_executable(jubelle_jg1_property_tests property_test.cpp)
target_link_libraries(jubelle_jg1_property_tests PRIVATE jubelle_jg1)
jubelle_target_settings(jubelle_jg1_property_tests)
foreach(shard RANGE 1 8)
    add_test(NAME "SPEC-001-R-201 M01 random primitive-operation sequences, shard ${shard} of 8"
        COMMAND jubelle_jg1_property_tests ${shard} $<IF:$<CONFIG:Release>,125000,2000>)
endforeach()
