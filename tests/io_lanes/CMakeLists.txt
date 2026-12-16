add_executable(jubelle_io_lanes_tests lanes_test.cpp)
target_link_libraries(jubelle_io_lanes_tests PRIVATE jubelle::io_lanes)
jubelle_target_settings(jubelle_io_lanes_tests)
add_test(NAME "SPEC-002 IO lanes" COMMAND jubelle_io_lanes_tests)
