add_library(jubelle_selection STATIC
    selection.cpp
    query.cpp
    notation_filters.cpp
    notation_filter_internal.h
    include/jubelle/selection/notation_filters.h
    simple_filters.cpp
    simple_filter_internal.h
    include/jubelle/selection/simple_filters.h
    include/jubelle/selection/selection.h)
add_library(jubelle::selection ALIAS jubelle_selection)
target_include_directories(jubelle_selection PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(jubelle_selection PUBLIC jubelle::model)
jubelle_target_settings(jubelle_selection)
