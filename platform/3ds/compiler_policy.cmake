# Shared eligibility gate for all compiler-dependent layout pins. Never cached:
# reconfiguring the same build directory with another compiler rechecks it.
function(release_compiler_policy contract_file)
    file(READ "${contract_file}" contract)
    foreach(key id version target)
        string(JSON tested_${key} GET "${contract}" tested_compiler "${key}")
    endforeach()
    # A loaded build machine can take minutes to start a process; a probe that ran out of time says nothing about the
    # compiler, so it refuses instead of silently turning the layout pins off (other build steps can time out
    # under the same load).
    execute_process(COMMAND "${CMAKE_C_COMPILER}" -dumpmachine
                    RESULT_VARIABLE target_result OUTPUT_VARIABLE actual_target
                    OUTPUT_STRIP_TRAILING_WHITESPACE TIMEOUT 600 ERROR_QUIET)
    if(target_result MATCHES "[Tt]ime")
        message(FATAL_ERROR "Could not check the compiler: '${CMAKE_C_COMPILER} -dumpmachine' did not answer in 600 s "
                            "(${target_result}). Build again when the machine is less busy.")
    endif()
    set(enabled OFF)
    if(CMAKE_C_COMPILER_ID STREQUAL tested_id AND CMAKE_C_COMPILER_VERSION VERSION_EQUAL tested_version
       AND target_result EQUAL 0 AND actual_target STREQUAL tested_target)
        set(enabled ON)
    else()
        # STATUS is intentional: this is advice, not a compiler warning or a refusal.
        message(STATUS "Tested with devkitARM GCC ${tested_version} (${tested_target}); found ${CMAKE_C_COMPILER_ID} ${CMAKE_C_COMPILER_VERSION} (${actual_target}), so layout pins are off and performance may differ slightly.")
    endif()
    set(CTRPORT_LAYOUT_PINS_ENABLED "${enabled}" PARENT_SCOPE)
endfunction()

# Check the effective macro at compile time, including custom flags and -UNDEBUG.
# The header emits no code/data; Debug and diagnostic configurations keep working.
function(release_require_ndebug target)
    target_compile_options(${target} PRIVATE
        "$<$<AND:$<CONFIG:Release>,$<COMPILE_LANGUAGE:C>>:SHELL:-include \"${CMAKE_CURRENT_FUNCTION_LIST_DIR}/release_guard.h\">")
endfunction()
