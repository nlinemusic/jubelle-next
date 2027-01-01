add_library(jubelle_fonts STATIC registry.cpp metadata.cpp resolution.cpp include/jubelle/fonts/resolution.h include/jubelle/fonts/fonts.h)
add_library(jubelle::fonts ALIAS jubelle_fonts)
target_include_directories(jubelle_fonts PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(jubelle_fonts PUBLIC jubelle::core)
jubelle_target_settings(jubelle_fonts)

# Opt-in until D-10 / LR-06 review. Never download or install external data.
set(JUBELLE_SMUFL14_DIR "" CACHE PATH "Local directory of pinned SMuFL 1.4 metadata")
if(JUBELLE_SMUFL14_DIR)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(output "${CMAKE_CURRENT_BINARY_DIR}/standard14.h")
    add_custom_command(OUTPUT "${output}"
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/generate.py"
            "${JUBELLE_SMUFL14_DIR}" "${output}"
        DEPENDS generate.py "${JUBELLE_SMUFL14_DIR}/glyphnames.json"
            "${JUBELLE_SMUFL14_DIR}/classes.json" "${JUBELLE_SMUFL14_DIR}/ranges.json"
        VERBATIM)
    target_sources(jubelle_fonts PRIVATE "${output}")
    target_include_directories(jubelle_fonts PUBLIC "${CMAKE_CURRENT_BINARY_DIR}")
endif()
