# jubelle_core: placeholder library (T-M01-00); its own task replaces the placeholder.
add_library(jubelle_core STATIC placeholder.cpp)
add_library(jubelle::core ALIAS jubelle_core)
target_include_directories(jubelle_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
jubelle_target_settings(jubelle_core)
