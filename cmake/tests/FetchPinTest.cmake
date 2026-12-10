# Tests of cmake/JubelleFetch.cmake (SPEC-901-R-137 item 10; SPEC-906 section 5.6).
# Runs without a network: archives are made locally and fetched by file:// URL.
#
# Usage: cmake -DMODE=<match|mismatch|damaged-cache> -DWORK_DIR=<dir> -P FetchPinTest.cmake
# (MODE=child-* is used internally to run one fetch in a separate process.)

cmake_minimum_required(VERSION 3.25)
include("${CMAKE_CURRENT_LIST_DIR}/../JubelleFetch.cmake")

if(NOT WORK_DIR)
    message(FATAL_ERROR "WORK_DIR is required")
endif()

function(make_archive out_archive out_sha256)
    set(payload "${WORK_DIR}/payload/sample-1.0")
    file(REMOVE_RECURSE "${WORK_DIR}/payload")
    file(WRITE "${payload}/hello.txt" "pinned content\n")
    file(MAKE_DIRECTORY "${WORK_DIR}/mirror")
    set(archive "${WORK_DIR}/mirror/sample-1.0.tar.gz")
    file(REMOVE "${archive}")
    execute_process(COMMAND "${CMAKE_COMMAND}" -E tar czf "${archive}" sample-1.0
                    WORKING_DIRECTORY "${WORK_DIR}/payload" RESULT_VARIABLE tar_result)
    if(NOT tar_result EQUAL 0)
        message(FATAL_ERROR "could not create the sample archive")
    endif()
    file(SHA256 "${archive}" sha)
    set(${out_archive} "${archive}" PARENT_SCOPE)
    set(${out_sha256} "${sha}" PARENT_SCOPE)
endfunction()

# Returns the hash with its last hex digit changed.
function(flip_last_digit sha out)
    string(SUBSTRING "${sha}" 0 63 head)
    string(SUBSTRING "${sha}" 63 1 last)
    if(last STREQUAL "0")
        set(last "1")
    else()
        set(last "0")
    endif()
    set(${out} "${head}${last}" PARENT_SCOPE)
endfunction()

function(fetch_sample sha)
    jubelle_fetch_archive(
        NAME sample
        URL "file://${WORK_DIR}/no-such-upstream/sample-1.0.tar.gz"
        FILENAME sample-1.0.tar.gz
        SHA256 "${sha}"
        CACHE_DIR "${WORK_DIR}/cache"
        EXTRACT_DIR "${WORK_DIR}/extract"
        MIRROR "${WORK_DIR}/mirror"
        OUT_SOURCE_DIR source_dir)
    set(fetched_source_dir "${source_dir}" PARENT_SCOPE)
endfunction()

function(run_child mode sha out_result out_output)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -DMODE=${mode} -DWORK_DIR=${WORK_DIR} -DSHA=${sha}
                -P "${CMAKE_CURRENT_LIST_FILE}"
        RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors)
    set(${out_result} "${result}" PARENT_SCOPE)
    set(${out_output} "${output}${errors}" PARENT_SCOPE)
endfunction()

if(MODE STREQUAL "child-fetch")
    fetch_sample("${SHA}")
    return()
endif()

file(REMOVE_RECURSE "${WORK_DIR}")
make_archive(archive sha)

if(MODE STREQUAL "match")
    fetch_sample("${sha}")
    if(NOT EXISTS "${WORK_DIR}/cache/sample/${sha}-sample-1.0.tar.gz")
        message(FATAL_ERROR "verified archive was not kept in the cache")
    endif()
    file(READ "${fetched_source_dir}/hello.txt" content)
    if(NOT content STREQUAL "pinned content\n")
        message(FATAL_ERROR "unpacked content differs: '${content}'")
    endif()
    # A second fetch must use the cache, even with the mirror gone.
    file(REMOVE_RECURSE "${WORK_DIR}/mirror")
    fetch_sample("${sha}")
    message(STATUS "PASS: matching archive cached, unpacked and reused")

elseif(MODE STREQUAL "mismatch")
    flip_last_digit("${sha}" wrong)
    run_child(child-fetch "${wrong}" result output)
    message("${output}")
    if(result EQUAL 0)
        message(FATAL_ERROR "fetch with a changed SHA-256 succeeded; it must fail")
    endif()
    if(NOT output MATCHES "SHA-256 mismatch for the downloaded archive")
        message(FATAL_ERROR "fetch failed, but not with the SHA-256 mismatch message")
    endif()
    file(GLOB left_over "${WORK_DIR}/cache/sample/*")
    if(left_over)
        message(FATAL_ERROR "rejected archive was left in the cache: ${left_over}")
    endif()
    if(EXISTS "${WORK_DIR}/extract/sample")
        message(FATAL_ERROR "rejected archive was unpacked")
    endif()
    message(STATUS "PASS: changed SHA-256 rejected, nothing cached or unpacked")

elseif(MODE STREQUAL "damaged-cache")
    fetch_sample("${sha}")
    file(APPEND "${WORK_DIR}/cache/sample/${sha}-sample-1.0.tar.gz" "x")
    run_child(child-fetch "${sha}" result output)
    message("${output}")
    if(result EQUAL 0)
        message(FATAL_ERROR "fetch from a damaged cache succeeded; it must fail")
    endif()
    if(NOT output MATCHES "SHA-256 mismatch for the cached archive")
        message(FATAL_ERROR "fetch failed, but not with the cached-archive mismatch message")
    endif()
    message(STATUS "PASS: damaged cached archive rejected")

else()
    message(FATAL_ERROR "unknown MODE '${MODE}'")
endif()
