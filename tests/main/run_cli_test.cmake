# Runs jubelle-cli and checks that it exits with 0 and prints its version.
# Usage: cmake -DCLI=<path> -DVERSION=<x.y.z> -P run_cli_test.cmake
execute_process(COMMAND "${CLI}" RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors)
message("${output}${errors}")
if(NOT result EQUAL 0)
    message(FATAL_ERROR "jubelle-cli exited with '${result}', expected 0")
endif()
string(REPLACE "." "\\." version_regex "${VERSION}")
if(NOT output MATCHES "^jubelle-cli ${version_regex} \\(Jubelle Next\\)\n")
    message(FATAL_ERROR "jubelle-cli did not print 'jubelle-cli ${VERSION} (Jubelle Next)' first")
endif()
