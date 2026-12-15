# jubelle_model: placeholder library (T-M01-00); its own task replaces the placeholder.
add_library(jubelle_model STATIC placeholder.cpp pitch.cpp)
add_library(jubelle::model ALIAS jubelle_model)
target_include_directories(jubelle_model PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(jubelle_model PUBLIC jubelle::core)
jubelle_target_settings(jubelle_model)
