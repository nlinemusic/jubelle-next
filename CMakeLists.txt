# Jubelle Next: top-level build.
cmake_minimum_required(VERSION 3.25)

# [confirm] The product version numbering is not fixed by the approved
# specifications; 0.0.1 marks the build-system foundation (T-M01-00).
project(JubelleNext
    VERSION 0.0.1
    DESCRIPTION "Jubelle Next music notation application"
    LANGUAGES CXX)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR "Configure into a separate build directory, e.g. cmake --preset linux-clang-debug")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")
include(JubelleBuildSettings)
include(JubelleDependencies)

message(STATUS "Jubelle Next ${PROJECT_VERSION}: sanitize=${JUBELLE_SANITIZE} "
               "single-thread=${JUBELLE_SINGLE_THREAD} tests=${JUBELLE_BUILD_TESTS}")

# Libraries (placeholders until their tasks fill them) and the command-line driver.
add_subdirectory(src/core)
add_subdirectory(src/platform)
add_subdirectory(src/runtime)
add_subdirectory(src/scheduler)
add_subdirectory(src/snapshots)
add_subdirectory(src/audio_boundary)
add_subdirectory(src/tone_kernel)
add_subdirectory(src/io_lanes)
add_subdirectory(src/settings)
add_subdirectory(src/model)
add_subdirectory(src/accidentals)
add_subdirectory(src/editing)
add_subdirectory(src/selection)
add_subdirectory(src/persistence)
add_subdirectory(src/cli)

if(JUBELLE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
