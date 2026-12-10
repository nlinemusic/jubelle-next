# jubelle-cli: the command-line driver. In T-M01-00 it only prints its version.
configure_file(version.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/jubelle/cli/version.h" @ONLY)

add_executable(jubelle-cli main.cpp)
target_include_directories(jubelle-cli PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(jubelle-cli PRIVATE jubelle::core jubelle::platform jubelle::model)
jubelle_target_settings(jubelle-cli)
