add_library(jubelle_accidentals STATIC
    spelling.cpp
    accidentals.cpp
    score_resolver.cpp
    include/jubelle/accidentals/spelling.h
    include/jubelle/accidentals/accidentals.h
    include/jubelle/accidentals/score_resolver.h)
add_library(jubelle::accidentals ALIAS jubelle_accidentals)
target_include_directories(jubelle_accidentals PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(jubelle_accidentals PUBLIC jubelle::model)
jubelle_target_settings(jubelle_accidentals)
