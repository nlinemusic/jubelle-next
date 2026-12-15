add_library(jubelle_platform STATIC platform.cpp)
add_library(jubelle::platform ALIAS jubelle_platform)
target_include_directories(jubelle_platform PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
jubelle_target_settings(jubelle_platform)
