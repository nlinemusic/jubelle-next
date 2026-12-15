# jubelle_model: first score hierarchy and musical value types (T-M01-06).
add_library(jubelle_model STATIC
    placeholder.cpp
    model.cpp
    pitch.cpp
    operations.cpp
    include/jubelle/model/placeholder.h
    include/jubelle/model/model.h
    include/jubelle/model/operations.h
    include/jubelle/model/pitch.h)
add_library(jubelle::model ALIAS jubelle_model)
target_include_directories(jubelle_model PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(jubelle_model PUBLIC jubelle::core)
jubelle_target_settings(jubelle_model)
