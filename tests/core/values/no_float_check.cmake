# T-M01-01 acceptance and SPEC-001-R-001: the core value types use no floating
# point. Fails if a floating-point type name appears in their sources.
# Input: CORE_DIR (src/core).
if(NOT DEFINED CORE_DIR)
    message(FATAL_ERROR "no_float_check: CORE_DIR not set")
endif()
set(files
    rational.cpp time.cpp id.cpp result.cpp
    include/jubelle/core/rational.h include/jubelle/core/time.h
    include/jubelle/core/id.h include/jubelle/core/result.h)
set(found "")
foreach(file IN LISTS files)
    file(READ "${CORE_DIR}/${file}" text)
    string(REGEX MATCHALL "(^|[^A-Za-z0-9_])(float|double|long double|_Float[0-9]+)([^A-Za-z0-9_]|$)" hits "${text}")
    if(hits)
        list(APPEND found "${file}")
    endif()
endforeach()
if(found)
    message(FATAL_ERROR "floating-point types found in: ${found}")
endif()
message(STATUS "no floating-point types in the core value sources")
