# CF-002 boilerplate, R-76 (c): CMake shapes

# M01 minimum version and project line
cmake_minimum_required(VERSION 3.20)
project(name VERSION 1.0.0 LANGUAGES C CXX)

# M02 C++ standard settings
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# M03 option and default build type
option(BUILD_TESTS "Build tests" ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# M04 library with include directories and links
add_library(name STATIC src/a.cpp src/b.cpp)
target_include_directories(name PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include PRIVATE src)
target_link_libraries(name PUBLIC other PRIVATE Threads::Threads)
target_compile_features(name PUBLIC cxx_std_20)
target_compile_definitions(name PRIVATE APP_VERSION="${PROJECT_VERSION}")

# M05 executable linking the library
add_executable(app src/main.cpp)
target_link_libraries(app PRIVATE name)

# M06 compiler warnings per compiler
if(MSVC)
  target_compile_options(name PRIVATE /W4 /permissive- /utf-8)
else()
  target_compile_options(name PRIVATE -Wall -Wextra -Wpedantic)
endif()

# M07 threads package
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

# M08 tests with CTest
if(BUILD_TESTS)
  enable_testing()
  add_executable(tests tests/main.cpp)
  target_link_libraries(tests PRIVATE name)
  add_test(NAME tests COMMAND tests)
endif()

# M09 loop over a list of sources
set(SOURCES a.cpp b.cpp c.cpp)
foreach(src IN LISTS SOURCES)
  list(APPEND ALL_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/${src})
endforeach()

# M10 subdirectories and install rules
add_subdirectory(src)
install(TARGETS name app RUNTIME DESTINATION bin LIBRARY DESTINATION lib ARCHIVE DESTINATION lib)
install(DIRECTORY include/ DESTINATION include)

# M11 platform checks
if(WIN32)
  target_compile_definitions(name PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
elseif(APPLE)
  target_link_libraries(name PRIVATE "-framework CoreFoundation")
elseif(UNIX)
  target_link_libraries(name PRIVATE dl)
endif()

# M12 function with arguments and message
function(add_tool tool)
  add_executable(${tool} ${ARGN})
  target_link_libraries(${tool} PRIVATE name)
  message(STATUS "tool: ${tool}")
endfunction()
