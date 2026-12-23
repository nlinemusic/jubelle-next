# Jubelle Next: build flavours, options and per-target compiler settings.
#
# Flavours (SPEC-002-R-91, a subset for M01):
#   Debug      CMAKE_BUILD_TYPE=Debug,   contract-check level 2 (SPEC-002-R-92)
#   Release    CMAKE_BUILD_TYPE=Release, contract-check level 0
#   Sanitizer  JUBELLE_SANITIZE=ON: address + undefined-behaviour sanitizers,
#              moderate optimisation, check level 3 (the Test flavour's level)
# Option JUBELLE_SINGLE_THREAD selects the single-threaded mode (SPEC-002 5.14).

include_guard(GLOBAL)

option(JUBELLE_SANITIZE "Build the sanitizer flavour (AddressSanitizer + UndefinedBehaviorSanitizer)" OFF)
option(JUBELLE_SANITIZE_THREAD "Build with ThreadSanitizer (linux-clang-tsan; T-M01-02)" OFF)
option(JUBELLE_SINGLE_THREAD "Build the single-threaded mode (SPEC-002 section 5.14)" OFF)
option(JUBELLE_WARNINGS_AS_ERRORS "Treat compiler warnings as errors in Jubelle targets" ON)
option(JUBELLE_BUILD_TESTS "Build the test suite" ON)

if(MSVC)
    set(JUBELLE_COMPILER_FAMILY "msvc")
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    set(JUBELLE_COMPILER_FAMILY "gcc-like")
else()
    message(FATAL_ERROR "Unsupported compiler: ${CMAKE_CXX_COMPILER_ID}")
endif()

# Sanitizers apply to every target in the build, third-party test code
# included, so that instrumented and uninstrumented code are not mixed.
if(JUBELLE_SANITIZE)
    if(JUBELLE_COMPILER_FAMILY STREQUAL "msvc")
        # [confirm] SPEC-002-R-91: MSVC offers AddressSanitizer but no
        # UndefinedBehaviorSanitizer, so the Windows sanitizer flavour is ASan only.
        # The windows-msvc-asan preset removes /RTC1 from the Debug flags,
        # because the run-time checks cannot be combined with ASan.
        add_compile_options(/fsanitize=address)
        add_link_options(/INCREMENTAL:NO /DEBUG)
        # The ASan run-time DLL ships beside cl.exe; executables get a copy so
        # that tests run without a developer command prompt.
        get_filename_component(jubelle_msvc_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
        find_file(JUBELLE_MSVC_ASAN_DLL NAMES clang_rt.asan_dynamic-x86_64.dll
                  HINTS "${jubelle_msvc_bin}" NO_DEFAULT_PATH)
    else()
        add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all
                            -fno-omit-frame-pointer -O1 -g)
        add_link_options(-fsanitize=address,undefined)
    endif()
endif()

# ThreadSanitizer (SPEC-002 R-T01, R-T03): a separate build, because it cannot
# be combined with AddressSanitizer. Applies to every target in the build.
if(JUBELLE_SANITIZE_THREAD)
    if(JUBELLE_SANITIZE)
        message(FATAL_ERROR "JUBELLE_SANITIZE_THREAD cannot be combined with JUBELLE_SANITIZE")
    endif()
    if(JUBELLE_COMPILER_FAMILY STREQUAL "msvc")
        message(FATAL_ERROR "ThreadSanitizer is not available with MSVC")
    endif()
    add_compile_options(-fsanitize=thread -fno-omit-frame-pointer -O1 -g)
    add_link_options(-fsanitize=thread)
endif()

# Applies Jubelle's own settings to one of our targets (never to third-party
# targets): warnings, floating-point rules, flavour and mode definitions.
function(jubelle_target_settings target)
    target_compile_features(${target} PUBLIC cxx_std_20)

    if(JUBELLE_COMPILER_FAMILY STREQUAL "msvc")
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus
            # SPEC-002-R-118: no value-changing floating-point optimisation.
            /fp:precise
            # C4324 only reports the padding that an alignas(64) cache-line
            # separation asks for (snapshots, runtime log); it is intended.
            /wd4324)
        if(JUBELLE_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion
            # SPEC-002-R-118: no fast math, no reassociation, no contraction
            # of multiply-add into fused operations.
            -fno-fast-math -ffp-contract=off)
        if(JUBELLE_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()

    get_target_property(target_type ${target} TYPE)
    if(JUBELLE_SANITIZE AND JUBELLE_MSVC_ASAN_DLL AND target_type STREQUAL "EXECUTABLE")
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${JUBELLE_MSVC_ASAN_DLL}" "$<TARGET_FILE_DIR:${target}>")
    endif()

    if(JUBELLE_SANITIZE)
        set(check_level 3)
        set(flavour "Sanitizer")
    else()
        # Multi-config generators (Visual Studio) choose the configuration at
        # build time, so the level is a generator expression.
        set(check_level "$<IF:$<CONFIG:Debug>,2,0>")
        set(flavour "$<CONFIG>")
    endif()
    target_compile_definitions(${target} PRIVATE
        JUBELLE_CHECK_LEVEL=${check_level}
        JUBELLE_BUILD_FLAVOUR="${flavour}"
        JUBELLE_SANITIZER_BUILD=$<BOOL:${JUBELLE_SANITIZE}>
        JUBELLE_SINGLE_THREAD=$<BOOL:${JUBELLE_SINGLE_THREAD}>)
endfunction()
