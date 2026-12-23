# Platform tests (T-M01-05b): files, atomic replace, durable flushes, crash
# simulation, clocks, threads.
add_executable(jubelle_platform_tests
    test_support.h
    file_test.cpp
    clock_test.cpp
    thread_test.cpp)
# The crash simulation uses fork and waitpid: Linux CI only; on Windows it
# is a manual run (crash_test.cpp header, T-M01-05b acceptance).
if(NOT WIN32)
    target_sources(jubelle_platform_tests PRIVATE crash_test.cpp)
endif()
target_link_libraries(jubelle_platform_tests PRIVATE jubelle::platform Catch2::Catch2WithMain)
jubelle_target_settings(jubelle_platform_tests)
catch_discover_tests(jubelle_platform_tests DISCOVERY_MODE PRE_TEST)
