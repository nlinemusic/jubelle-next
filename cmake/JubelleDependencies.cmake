# Jubelle Next: pinned third-party dependencies (the build's lock entries).
#
# Each entry names its register ID in the specification repository's
# DEPENDENCIES.md, the upstream source archive URL and the SHA-256 of that
# archive. Configuration fails when a downloaded or cached archive does not
# match (cmake/JubelleFetch.cmake). Nothing here is installed by a package
# manager.
#
# [confirm] SPEC-906-R-35: SPEC-906 calls for a lock file whose entries name
# register IDs; its final format is not fixed by the approved specifications.
# This file is the lock until that format is decided.

include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/JubelleFetch.cmake")

# Where verified archives are kept between builds. Outside the source tree's
# tracked files: build/ is ignored by git and by the clean-room guard.
set(JUBELLE_DEPS_CACHE "${CMAKE_SOURCE_DIR}/build/_deps-cache" CACHE PATH
    "Directory holding verified dependency archives")
set(JUBELLE_DEPS_MIRROR "" CACHE STRING
    "Optional base URL or directory to fetch dependency archives from instead of upstream (still SHA-256 checked)")
option(JUBELLE_DEPS_OFFLINE "Never download dependency archives; use the cache only" OFF)

# ---------------------------------------------------------------------------
# D-03 Catch2 v3 (BSL-1.0): unit-test framework, build-time only, never shipped.
# ---------------------------------------------------------------------------
set(JUBELLE_DEP_CATCH2_REGISTER_ID "D-03")
set(JUBELLE_DEP_CATCH2_VERSION "3.16.1")
set(JUBELLE_DEP_CATCH2_LICENCE "BSL-1.0")
set(JUBELLE_DEP_CATCH2_URL "https://github.com/catchorg/Catch2/archive/refs/tags/v3.16.1.tar.gz")
set(JUBELLE_DEP_CATCH2_FILENAME "Catch2-v3.16.1.tar.gz")
set(JUBELLE_DEP_CATCH2_SHA256 "d16bd1b8b2364918bd472cb216394acb93bde6784890df0d91bccfb3f28d777d")

# Fetches one pinned dependency by its lock entry name and returns the
# directory of its unpacked sources.
function(jubelle_fetch_dependency name out_source_dir)
    string(TOUPPER "${name}" key)
    if(NOT DEFINED JUBELLE_DEP_${key}_SHA256)
        message(FATAL_ERROR "jubelle_fetch_dependency: '${name}' has no lock entry in JubelleDependencies.cmake")
    endif()
    set(extra "")
    if(JUBELLE_DEPS_MIRROR)
        list(APPEND extra MIRROR "${JUBELLE_DEPS_MIRROR}")
    endif()
    if(JUBELLE_DEPS_OFFLINE)
        list(APPEND extra OFFLINE)
    endif()
    jubelle_fetch_archive(
        NAME "${name}"
        URL "${JUBELLE_DEP_${key}_URL}"
        FILENAME "${JUBELLE_DEP_${key}_FILENAME}"
        SHA256 "${JUBELLE_DEP_${key}_SHA256}"
        CACHE_DIR "${JUBELLE_DEPS_CACHE}"
        EXTRACT_DIR "${CMAKE_BINARY_DIR}/_deps"
        ${extra}
        OUT_SOURCE_DIR source_dir)
    message(STATUS "Dependency ${JUBELLE_DEP_${key}_REGISTER_ID} ${name} ${JUBELLE_DEP_${key}_VERSION} "
                   "(${JUBELLE_DEP_${key}_LICENCE}) verified")
    set(${out_source_dir} "${source_dir}" PARENT_SCOPE)
endfunction()
