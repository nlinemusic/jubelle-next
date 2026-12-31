# jubelle_platform: files, atomic replace, durable flushes, clocks, threads
# (T-M01-05b). The placeholder of T-M01-00 is kept for the smoke test.
add_library(jubelle_platform STATIC
    placeholder.cpp
    file_common.cpp
    file_publish.cpp
    file_posix.cpp
    file_windows.cpp
    clock.cpp
    thread.cpp
    file_internal.h
    include/jubelle/platform/placeholder.h
    include/jubelle/platform/io_result.h
    include/jubelle/platform/file.h
    include/jubelle/platform/clock.h
    include/jubelle/platform/thread.h)
add_library(jubelle::platform ALIAS jubelle_platform)
target_include_directories(jubelle_platform PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
if(WIN32)
    target_link_libraries(jubelle_platform PRIVATE avrt)
else()
    find_package(Threads REQUIRED)
    target_link_libraries(jubelle_platform PUBLIC Threads::Threads)
endif()
jubelle_target_settings(jubelle_platform)
