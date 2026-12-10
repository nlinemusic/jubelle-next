# Checks the GitHub Actions workflows against the zero-spending rule
# (SPEC-901-R-134, R-160; T-M01-00): only standard GitHub-hosted runners, no
# larger or self-hosted runners, and Windows and macOS jobs only on manual
# dispatch (workflow_dispatch).
#
# Usage: cmake -DWORKFLOW_DIR=<.github/workflows> -P CiBudgetTest.cmake

cmake_minimum_required(VERSION 3.25)

# Standard runner labels, written out literally in the workflows.
set(allowed_linux ubuntu-24.04)
set(allowed_manual windows-2025 macos-15)
set(triggers_forbidden_for_manual push pull_request pull_request_target schedule
    workflow_run workflow_call merge_group repository_dispatch)

file(GLOB workflows "${WORKFLOW_DIR}/*.yml" "${WORKFLOW_DIR}/*.yaml")
if(NOT workflows)
    message(FATAL_ERROR "no workflows found in ${WORKFLOW_DIR}")
endif()

set(errors "")
foreach(workflow IN LISTS workflows)
    get_filename_component(name "${workflow}" NAME)
    file(STRINGS "${workflow}" lines)

    set(uses_manual_platform FALSE)
    set(in_on_block FALSE)
    set(triggers "")
    foreach(line IN LISTS lines)
        if(line MATCHES "^[ \t]*#")
            continue()
        endif()
        # Top-level "on:" block: collect the trigger names (two-space indent).
        if(line MATCHES "^on:[ \t]*$")
            set(in_on_block TRUE)
            continue()
        elseif(line MATCHES "^on:[ \t]*(.+)$")
            string(REGEX MATCHALL "[a-z_]+" inline_triggers "${CMAKE_MATCH_1}")
            list(APPEND triggers ${inline_triggers})
        elseif(in_on_block)
            if(line MATCHES "^[^ \t]")
                set(in_on_block FALSE)
            elseif(line MATCHES "^  ([a-z_]+):")
                list(APPEND triggers "${CMAKE_MATCH_1}")
            endif()
        endif()

        if(line MATCHES "runs-on:[ \t]*(.*)$")
            string(STRIP "${CMAKE_MATCH_1}" label)
            if(label IN_LIST allowed_linux)
                # allowed on every trigger
            elseif(label IN_LIST allowed_manual)
                set(uses_manual_platform TRUE)
            else()
                list(APPEND errors "${name}: runs-on '${label}' is not a standard runner on the allowlist")
            endif()
        endif()
    endforeach()

    if(NOT triggers)
        list(APPEND errors "${name}: no triggers found")
    endif()
    if(uses_manual_platform)
        foreach(trigger IN LISTS triggers)
            if(trigger IN_LIST triggers_forbidden_for_manual)
                list(APPEND errors "${name}: Windows or macOS job on automatic trigger '${trigger}'")
            elseif(NOT trigger STREQUAL "workflow_dispatch")
                list(APPEND errors "${name}: Windows or macOS job on unexpected trigger '${trigger}'")
            endif()
        endforeach()
    endif()
    message(STATUS "${name}: triggers [${triggers}], Windows/macOS jobs: ${uses_manual_platform}")
endforeach()

if(errors)
    string(REPLACE ";" "\n  " text "${errors}")
    message(FATAL_ERROR "CI budget check failed:\n  ${text}")
endif()
message(STATUS "PASS: workflows use only allowed runners; Windows and macOS are manual only")
