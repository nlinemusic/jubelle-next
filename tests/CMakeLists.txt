# Jubelle Next: test suite. `ctest` runs every test registered below.

# D-03 Catch2 v3, fetched from its pinned archive (cmake/JubelleDependencies.cmake).
jubelle_fetch_dependency(catch2 JUBELLE_CATCH2_SOURCE_DIR)
set(CATCH_INSTALL_DOCS OFF CACHE BOOL "" FORCE)
set(CATCH_INSTALL_EXTRAS OFF CACHE BOOL "" FORCE)
set(CATCH_BUILD_TESTING OFF CACHE BOOL "" FORCE)
add_subdirectory("${JUBELLE_CATCH2_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/_deps/catch2-build" EXCLUDE_FROM_ALL SYSTEM)
list(APPEND CMAKE_MODULE_PATH "${JUBELLE_CATCH2_SOURCE_DIR}/extras")
include(Catch)

# MSVC flags std::getenv as deprecated (C4996); the tests read only optional
# settings with it (property-test seeds and case counts, verbose output).
if(MSVC)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
endif()

add_subdirectory(main)
add_subdirectory(core/values)
add_subdirectory(core/persistent)
add_subdirectory(platform)
add_subdirectory(model/organisation)
add_subdirectory(model/time)
add_subdirectory(model/events)
add_subdirectory(model/attachments)
add_subdirectory(model/spanners)
add_subdirectory(model/structure)
add_subdirectory(model/tempo)
add_subdirectory(model/keys)
add_subdirectory(accidentals)
add_subdirectory(model/layouts)
add_subdirectory(model/condensing)
add_subdirectory(model/jubelle)
add_subdirectory(snapshots)
add_subdirectory(model/transactions)
add_subdirectory(editing)
add_subdirectory(selection)
add_subdirectory(scheduler)
add_subdirectory(audio_boundary)
add_subdirectory(io_lanes)

# Build-system checks that run as CMake scripts (no compiler, no network).
add_test(NAME "SPEC-901-R-137 pinned archive with a changed SHA-256 is rejected"
    COMMAND "${CMAKE_COMMAND}" -DMODE=mismatch -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/fetch-mismatch
            -P "${CMAKE_SOURCE_DIR}/cmake/tests/FetchPinTest.cmake")
add_test(NAME "SPEC-901-R-137 pinned archive with the right SHA-256 is cached and unpacked"
    COMMAND "${CMAKE_COMMAND}" -DMODE=match -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/fetch-match
            -P "${CMAKE_SOURCE_DIR}/cmake/tests/FetchPinTest.cmake")
add_test(NAME "SPEC-901-R-137 damaged cached archive is rejected"
    COMMAND "${CMAKE_COMMAND}" -DMODE=damaged-cache -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/fetch-damaged
            -P "${CMAKE_SOURCE_DIR}/cmake/tests/FetchPinTest.cmake")
add_test(NAME "SPEC-901-R-160 CI uses only standard hosted runners and Windows and macOS are manual"
    COMMAND "${CMAKE_COMMAND}" -DWORKFLOW_DIR=${CMAKE_SOURCE_DIR}/.github/workflows
            -P "${CMAKE_SOURCE_DIR}/cmake/tests/CiBudgetTest.cmake")
add_subdirectory(runtime)
add_subdirectory(settings)

add_subdirectory(jg1)
add_subdirectory(persistence)

add_subdirectory(orchestral_fixtures)
