# Pseudo-foreign calibration build file (invented for the scanner's self-test).
cmake_minimum_required(VERSION 3.20)
project(pseudo_alpha VERSION 2.4.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(ALPHA_BUILD_TOOLS "Build the table generator and the batch tools" ON)
option(ALPHA_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
set(ALPHA_DEFAULT_DIVISION 480 CACHE STRING "Ticks per quarter note in exported files")

add_library(alpha_core STATIC
    src/meter_grid.cpp
    src/pitch_speller.cpp
    src/beam_planner.cpp
    src/staff_layout.cpp
    src/midi_writer.cpp
    src/undo_stack.cpp
    src/chord_symbols.cpp
    src/text_shaper.cpp
)
target_include_directories(alpha_core
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/vendor
)
target_compile_definitions(alpha_core PRIVATE ALPHA_DEFAULT_DIVISION=${ALPHA_DEFAULT_DIVISION})

if(MSVC)
    target_compile_options(alpha_core PRIVATE /W4 /permissive-)
    if(ALPHA_WARNINGS_AS_ERRORS)
        target_compile_options(alpha_core PRIVATE /WX)
    endif()
else()
    target_compile_options(alpha_core PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
    if(ALPHA_WARNINGS_AS_ERRORS)
        target_compile_options(alpha_core PRIVATE -Werror)
    endif()
endif()

function(alpha_add_table name source)
    set(out ${CMAKE_CURRENT_BINARY_DIR}/generated/${name}.inc)
    add_custom_command(
        OUTPUT ${out}
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_tables.py
                --kind ${name} --input ${source} --output ${out}
        DEPENDS ${source} ${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_tables.py
        COMMENT "Generating the ${name} table from ${source}"
        VERBATIM
    )
    target_sources(alpha_core PRIVATE ${out})
endfunction()

if(ALPHA_BUILD_TOOLS)
    find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
    alpha_add_table(instruments ${CMAKE_CURRENT_SOURCE_DIR}/data/instruments.json)
    alpha_add_table(layout ${CMAKE_CURRENT_SOURCE_DIR}/data/layout_defaults.xml)
endif()

enable_testing()
foreach(name IN ITEMS meter speller beams spacing midi undo chords text)
    add_executable(alpha_test_${name} tests/test_${name}.cpp)
    target_link_libraries(alpha_test_${name} PRIVATE alpha_core)
    add_test(NAME alpha_${name} COMMAND alpha_test_${name})
endforeach()

install(TARGETS alpha_core ARCHIVE DESTINATION lib)
install(DIRECTORY include/ DESTINATION include)
