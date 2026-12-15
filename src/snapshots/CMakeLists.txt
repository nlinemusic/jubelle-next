add_library(jubelle_snapshots STATIC snapshots.cpp snapshots.h)
add_library(jubelle::snapshots ALIAS jubelle_snapshots)
target_include_directories(jubelle_snapshots PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
jubelle_target_settings(jubelle_snapshots)
