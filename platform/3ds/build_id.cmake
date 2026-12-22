# Writes OUT, a header defining CTRPORT_COMMIT_TEXT as the first 9 characters of SOURCE_DIR's commit (with "-dirty"
# when tracked files have changes), for the log header and the boot screen. The length is fixed: git's --short
# prefix grows with the objects a clone can see, so a shared clone and a full clone of one commit would stamp
# different IDs. Nine is what full clones have stamped so far, and what tools/ reads. The `ctrport_build_id`
# target runs this on every build, so the ID follows every commit, merge and checkout without a reconfigure. OUT is
# only rewritten when the ID changes, so a build at the same commit recompiles nothing.
#
# A build with generated GML (AOT_DIR) gets the set's tag from its aot_table.c: "+aot4" for the 4 MB
# set, "+aot12" for the 12 MB one. Test results then tell AOT builds apart from the rest at the same commit.
#
# usage: cmake -DSOURCE_DIR=<repo dir> -DOUT=<header> [-DGIT_EXECUTABLE=<git>] [-DAOT_DIR=<dir>]
#              [-DGIT_TIMEOUT=<seconds per git call, 600: a hang guard for a loaded host>] -P build_id.cmake

get_filename_component(release_root "${SOURCE_DIR}/../.." ABSOLUTE)
include("${CMAKE_CURRENT_LIST_DIR}/release_contract.cmake")
release_read_contract("${release_root}")
set(commit "${RELEASE_archive_id_prefix}${RELEASE_VERSION}")
if(REBUILD_IDENTITY)
    release_read_rebuild("${release_root}" "${REBUILD_IDENTITY}")
    set(commit "${REBUILD_COMMIT}")
endif()
release_git_budget()

# Run one git query in this source tree; its status goes in git_result, its output in git_output. Anything but status
# 0 stops the build with the call and the reason: a query git didn't answer (it ran out of time, was killed, could not
# start or failed) must never read as an answer, whether that is "clean", "no such commit" or "not a checkout".
# ACCEPT_FAILURE leaves a status git itself returned to the caller; no status at all (CMake's words) still stops.
function(build_id_git)
    cmake_parse_arguments(ARG "ACCEPT_FAILURE" "" "COMMAND" ${ARGN})
    execute_process(COMMAND "${GIT_EXECUTABLE}" ${ARG_COMMAND} WORKING_DIRECTORY "${SOURCE_DIR}"
        RESULT_VARIABLE result OUTPUT_VARIABLE output OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_VARIABLE error ERROR_STRIP_TRAILING_WHITESPACE TIMEOUT ${GIT_TIMEOUT})
    if(NOT result EQUAL 0 AND NOT (ARG_ACCEPT_FAILURE AND result EQUAL 128))
        string(REPLACE ";" " " call "${ARG_COMMAND}")
        set(limit "")
        if(result MATCHES "timeout")
            set(limit " after ${GIT_TIMEOUT} s")
        endif()
        message(FATAL_ERROR "build ID: 'git ${call}' gave no answer${limit} (${result}), so the commit and changes this "
            "build is made from are unknown. ${error}")
    endif()
    set(git_result "${result}" PARENT_SCOPE)
    set(git_output "${output}" PARENT_SCOPE)
    set(git_error "${error}" PARENT_SCOPE)
endfunction()

# Only a tree with its own .git can be a checkout, so a source archive never asks git and never depends on one: an
# archive inside another checkout uses its own stamp rather than the containing repository's HEAD.
set(read_commit FALSE)
set(git_marker "${release_root}/.git")
if(EXISTS "${git_marker}" OR IS_SYMLINK "${git_marker}")
    if(NOT GIT_EXECUTABLE)
        message(STATUS "build ID: unexpected fallback: this checkout has no git to read it with; stamping ${commit}")
    else()
        # Inherited redirection could answer for another repository, and a killed status must leave no index.lock.
        foreach(git_env GIT_DIR GIT_WORK_TREE GIT_COMMON_DIR GIT_INDEX_FILE GIT_OBJECT_DIRECTORY
                GIT_ALTERNATE_OBJECT_DIRECTORIES GIT_NAMESPACE GIT_PREFIX GIT_CEILING_DIRECTORIES
                GIT_DISCOVERY_ACROSS_FILESYSTEM)
            unset(ENV{${git_env}})
        endforeach()
        set(ENV{GIT_OPTIONAL_LOCKS} 0)
        set(ENV{LC_ALL} C)
        release_git_dead("${git_marker}" git_dead)
        build_id_git(ACCEPT_FAILURE COMMAND rev-parse --show-toplevel)
        # Git reports the top level with links resolved; compare it with the same form of this tree's root.
        get_filename_component(git_real "${git_output}" REALPATH)
        get_filename_component(root_real "${release_root}" REALPATH)
        if(git_result EQUAL 0 AND git_real STREQUAL root_real)
            set(read_commit TRUE)
        elseif(NOT git_dead OR (NOT git_result EQUAL 0 AND NOT git_error MATCHES
                "not a git repository|gitfile does not point to a valid repository"))  # native Git, newer (MSYS) Git
            message(FATAL_ERROR "build ID: 'git rev-parse --show-toplevel' could not read this checkout (${git_result}, "
                "top level '${git_output}'), so the commit this build is made from is unknown. ${git_error}")
        else()
            message(STATUS "build ID: expected fallback: the repository ${git_marker} names is gone (a copied "
                "worktree): ${git_error}; stamping ${commit}")
        endif()
    endif()
endif()
if(read_commit)
    build_id_git(COMMAND rev-parse --verify HEAD)
    set(hash "${git_output}")
    string(LENGTH "${hash}" hash_length)
    if(NOT hash MATCHES "^[0-9a-f]+$" OR hash_length LESS 40)
        message(FATAL_ERROR "git gave HEAD as '${hash}', not a full commit ID")
    endif()
    string(SUBSTRING "${hash}" 0 9 commit)
    # Tools find a build's source from these 9 characters, so they must name HEAD alone. Count the commit objects
    # whose hash starts with them (never resolve them as a name: a tag or branch called that would answer), so a
    # tag object or blob sharing the prefix doesn't count. A shared clone sees every object of its source.
    build_id_git(COMMAND rev-parse "--disambiguate=${commit}")
    string(REGEX MATCHALL "[0-9a-f]+" objects "${git_output}")
    set(commits "")
    foreach(object IN LISTS objects)
        build_id_git(COMMAND cat-file -t "${object}")
        if(git_output STREQUAL "commit")
            list(APPEND commits "${object}")
        endif()
    endforeach()
    list(LENGTH commits count)
    if(NOT hash IN_LIST commits)
        message(FATAL_ERROR "build ID: git lists no commit ${hash} for its own HEAD's first 9 characters "
            "(${count} other commits), so tools could not tell which commit built it")
    elseif(NOT count EQUAL 1)
        message(FATAL_ERROR "build ID '${commit}' is ambiguous in this clone: ${count} commits start with the "
            "same 9 characters as HEAD ${hash}, so tools could not tell which commit built it")
    endif()
    # core.checkStat=minimal: see smdh.cmake's status call (MSYS git rehashes every file of a Git for Windows index).
    build_id_git(COMMAND -c core.checkStat=minimal --no-optional-locks status --porcelain --untracked-files=no)
    if(NOT git_output STREQUAL "")
        string(APPEND commit "-dirty")
    endif()
endif()

if(AOT_DIR)
    set(tag "aot")
    if(EXISTS "${AOT_DIR}/aot_table.c")
        file(STRINGS "${AOT_DIR}/aot_table.c" line REGEX "^const char aotBuildTag\\[\\] = \"[^\"]*\";")
        if(line MATCHES "= \"([^\"]*)\"")
            set(tag "${CMAKE_MATCH_1}")
        endif()
    elseif(EXISTS "${AOT_DIR}/aot_modules.txt")
        # One module per chapter (prepare.py --chapters): "+aot4ch".
        file(STRINGS "${AOT_DIR}/aot_modules.txt" line REGEX "^tag ")
        if(line MATCHES "^tag ([^ ]+)")
            set(tag "${CMAKE_MATCH_1}")
        endif()
    endif()
    # Numeric and ordinary tables retain the same aotBuildTag bytes. Mark the
    # separately generated numeric entry in the fixed-width build ID instead.
    if(EXISTS "${AOT_DIR}/aot_utold_loop.c")
        string(APPEND tag "n")
    endif()
    string(APPEND commit "+${tag}")
endif()

# main.c keeps the ID in a fixed-size array (source/ctr_build_id.h: a leading NUL, the ID and its NUL in 40 bytes), so
# its length never moves .rodata. Say so here rather than at the compiler's static assertion.
string(LENGTH "${commit}" length)
math(EXPR text_limit "${RELEASE_build_id_storage_bytes} - 2")
if(length GREATER text_limit)
    message(FATAL_ERROR "build ID '${commit}' has ${length} characters; release contract holds ${text_limit}")
endif()
# A release (archive) build's Legal page shows "Build: <id>" as one of its 3 source lines (ctr_legal.c luiDrawHub).
string(LENGTH "Build: ${commit}" legal_length)
if(commit MATCHES "^${RELEASE_archive_id_prefix}" AND legal_length GREATER 40)
    message(FATAL_ERROR "build ID '${commit}' is too long for the Legal page's 40-column Build line")
endif()
set(content "// Generated by build_id.cmake on every build.\n#define CTRPORT_COMMIT_TEXT \"${commit}\"\n")
# An m0b build records its full source commit as CTRPORT_CENSUS_SHA.
# The commit binds a recording to the build and identifies each build in a comparison.
# Use the publish recipe's commit for an explicit rebuild, Git's HEAD in a clean checkout,
# the commit `git archive` wrote into census_source.txt (export-subst) in an archive, or "unknown". Other builds omit it.
if(M0B)
    set(census_sha unknown)
    if(REBUILD_IDENTITY)
        file(READ "${REBUILD_IDENTITY}" identity)
        string(JSON census_sha GET "${identity}" census_sha)
        string(LENGTH "${census_sha}" census_length)
        string(SUBSTRING "${census_sha}" 0 9 census_prefix)
        if(NOT census_length EQUAL 40 OR NOT census_sha MATCHES "^[0-9a-f]+$" OR
           NOT census_prefix STREQUAL REBUILD_COMMIT)
            message(FATAL_ERROR "Invalid publish rebuild census stamp in ${REBUILD_IDENTITY}")
        endif()
    elseif(read_commit AND git_output STREQUAL "")
        set(census_sha "${hash}")
    elseif(NOT read_commit)
        file(STRINGS "${SOURCE_DIR}/census_source.txt" archive_hash LIMIT_COUNT 1)
        string(LENGTH "${archive_hash}" archive_hash_length)
        if(archive_hash_length EQUAL 40 AND archive_hash MATCHES "^[0-9a-f]+$")
            set(census_sha "${archive_hash}")
        endif()
    endif()
    string(APPEND content "#define CTRPORT_CENSUS_SHA \"${census_sha}\"\n")
endif()
set(old "")
if(EXISTS "${OUT}")
    file(READ "${OUT}" old)
endif()
if(NOT old STREQUAL content)
    file(WRITE "${OUT}" "${content}")
endif()
