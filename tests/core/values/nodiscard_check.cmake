# SPEC-002-R-76: ignoring a Result is a compiler warning, and with warnings as
# errors the build fails. Compiles a control file (must succeed) and a file
# that discards a Result (must fail). GCC-like compilers only.
# Inputs: CXX (compiler path), INCLUDE_DIR, SOURCE_DIR.
foreach(var CXX INCLUDE_DIR SOURCE_DIR)
    if(NOT DEFINED ${var})
        message(FATAL_ERROR "nodiscard_check: ${var} not set")
    endif()
endforeach()

set(flags -std=c++20 -fsyntax-only -Wall -Wextra -Werror -I "${INCLUDE_DIR}")

execute_process(COMMAND "${CXX}" ${flags} "${SOURCE_DIR}/compile/nodiscard_used.cpp"
    RESULT_VARIABLE used_result ERROR_VARIABLE used_errors)
if(NOT used_result EQUAL 0)
    message(FATAL_ERROR "control file failed to compile:\n${used_errors}")
endif()

execute_process(COMMAND "${CXX}" ${flags} "${SOURCE_DIR}/compile/nodiscard_ignored.cpp"
    RESULT_VARIABLE ignored_result ERROR_VARIABLE ignored_errors)
if(ignored_result EQUAL 0)
    message(FATAL_ERROR "a discarded Result compiled without a warning")
endif()
if(NOT ignored_errors MATCHES "unused|nodiscard")
    message(FATAL_ERROR "the discarded Result failed for another reason:\n${ignored_errors}")
endif()
message(STATUS "a discarded Result is rejected")
