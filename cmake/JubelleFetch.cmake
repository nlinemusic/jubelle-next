# Jubelle Next: fetcher for pinned third-party source archives.
#
# Downloads a source archive by URL, checks its SHA-256 against the pinned
# value, keeps it in a local cache and extracts it into the build tree. Any
# mismatch stops configuration (SPEC-906 section 5.6; SPEC-901-R-137 item 10).
#
# Works in project mode and in script mode (cmake -P), so that the checks can
# be exercised by the test suite without a network connection.
#
# jubelle_fetch_archive(
#   NAME        <lock entry name>          e.g. catch2
#   URL         <upstream URL>
#   FILENAME    <archive file name>        used for the cache and for mirrors
#   SHA256      <64 lowercase hex digits>
#   CACHE_DIR   <directory>                where verified archives are kept
#   EXTRACT_DIR <directory>                where the archive is unpacked
#   [MIRROR     <base URL or directory>]   optional alternative source; the
#                                          archive must still match SHA256
#   [OFFLINE]                              never download; the cache must hold it
#   OUT_SOURCE_DIR <variable>              receives the unpacked top directory
# )

include_guard(GLOBAL)

function(jubelle_fetch_archive)
    set(options OFFLINE)
    set(one NAME URL FILENAME SHA256 CACHE_DIR EXTRACT_DIR MIRROR OUT_SOURCE_DIR)
    cmake_parse_arguments(PARSE_ARGV 0 F "${options}" "${one}" "")

    foreach(required NAME URL FILENAME SHA256 CACHE_DIR EXTRACT_DIR OUT_SOURCE_DIR)
        if(NOT F_${required})
            message(FATAL_ERROR "jubelle_fetch_archive: ${required} is required")
        endif()
    endforeach()

    string(TOLOWER "${F_SHA256}" expected)
    if(NOT expected MATCHES "^[0-9a-f]+$")
        message(FATAL_ERROR "jubelle_fetch_archive(${F_NAME}): pinned SHA-256 '${F_SHA256}' is not hexadecimal")
    endif()
    string(LENGTH "${expected}" expected_length)
    if(NOT expected_length EQUAL 64)
        message(FATAL_ERROR "jubelle_fetch_archive(${F_NAME}): pinned SHA-256 must have 64 hex digits, has ${expected_length}")
    endif()

    # The cached file is named after its pinned hash, so a changed pin never
    # reuses an archive verified under another pin.
    set(cache_dir "${F_CACHE_DIR}/${F_NAME}")
    set(cached "${cache_dir}/${expected}-${F_FILENAME}")
    file(MAKE_DIRECTORY "${cache_dir}")

    if(EXISTS "${cached}")
        file(SHA256 "${cached}" actual)
        if(NOT actual STREQUAL expected)
            message(FATAL_ERROR
                "jubelle_fetch_archive(${F_NAME}): SHA-256 mismatch for the cached archive\n"
                "  file:     ${cached}\n"
                "  expected: ${expected}\n"
                "  actual:   ${actual}\n"
                "The cache is damaged or was altered. Delete the file and configure again.")
        endif()
        message(STATUS "jubelle_fetch_archive(${F_NAME}): using cached ${cached}")
    else()
        if(F_OFFLINE)
            message(FATAL_ERROR
                "jubelle_fetch_archive(${F_NAME}): offline mode and no cached archive at ${cached}")
        endif()

        if(F_MIRROR)
            if(F_MIRROR MATCHES "^[A-Za-z][A-Za-z0-9+.-]*://")
                set(source_url "${F_MIRROR}/${F_FILENAME}")
            else()
                file(TO_CMAKE_PATH "${F_MIRROR}" mirror_path)
                if(mirror_path MATCHES "^/")
                    set(source_url "file://${mirror_path}/${F_FILENAME}")
                else()
                    # A drive-letter path (C:/...) needs the empty host form.
                    set(source_url "file:///${mirror_path}/${F_FILENAME}")
                endif()
            endif()
        else()
            set(source_url "${F_URL}")
        endif()

        set(partial "${cached}.part")
        file(REMOVE "${partial}")
        message(STATUS "jubelle_fetch_archive(${F_NAME}): downloading ${source_url}")
        file(DOWNLOAD "${source_url}" "${partial}" STATUS download_status TLS_VERIFY ON)
        list(GET download_status 0 download_code)
        if(NOT download_code EQUAL 0)
            list(GET download_status 1 download_message)
            file(REMOVE "${partial}")
            message(FATAL_ERROR
                "jubelle_fetch_archive(${F_NAME}): download failed (${download_code}: ${download_message})\n"
                "  url: ${source_url}")
        endif()

        file(SHA256 "${partial}" actual)
        if(NOT actual STREQUAL expected)
            file(REMOVE "${partial}")
            message(FATAL_ERROR
                "jubelle_fetch_archive(${F_NAME}): SHA-256 mismatch for the downloaded archive\n"
                "  url:      ${source_url}\n"
                "  expected: ${expected}\n"
                "  actual:   ${actual}\n"
                "The archive was not used. Check the pin in cmake/JubelleDependencies.cmake.")
        endif()
        file(RENAME "${partial}" "${cached}")
    endif()

    # Unpack once per pinned hash; the stamp records which archive was unpacked.
    set(extract_dir "${F_EXTRACT_DIR}/${F_NAME}")
    set(stamp "${extract_dir}/.jubelle-sha256")
    set(stamp_value "")
    if(EXISTS "${stamp}")
        file(READ "${stamp}" stamp_value)
    endif()
    if(NOT stamp_value STREQUAL expected)
        file(REMOVE_RECURSE "${extract_dir}")
        file(MAKE_DIRECTORY "${extract_dir}")
        file(ARCHIVE_EXTRACT INPUT "${cached}" DESTINATION "${extract_dir}")
        file(WRITE "${stamp}" "${expected}")
    endif()

    # The archive must hold exactly one top-level directory.
    file(GLOB top_entries LIST_DIRECTORIES true "${extract_dir}/*")
    set(top_dirs "")
    foreach(entry IN LISTS top_entries)
        if(IS_DIRECTORY "${entry}")
            list(APPEND top_dirs "${entry}")
        endif()
    endforeach()
    list(LENGTH top_dirs top_count)
    if(NOT top_count EQUAL 1)
        message(FATAL_ERROR
            "jubelle_fetch_archive(${F_NAME}): expected one top-level directory in the archive, found ${top_count}")
    endif()
    set(${F_OUT_SOURCE_DIR} "${top_dirs}" PARENT_SCOPE)
endfunction()
