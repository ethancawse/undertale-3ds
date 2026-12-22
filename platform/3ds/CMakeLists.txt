# the 3DS frontend.
#
# Builds the Butterscotch engine core from ../../engine/src together with the
# 3DS platform layer in source/. Configure with the devkitPro toolchain:
#
#   cmake -S platform/3ds -B build/3ds-undertale-n3ds \
#         -DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/3DS.cmake \
#         -DCTRPORT_GAME=undertale -DCTRPORT_TARGET=n3ds
#   cmake --build build/3ds-undertale-n3ds               # .elf + .3dsx
#   cmake --build build/3ds-undertale-n3ds --target cia  # .elf + .3dsx + .cia (needs makerom + bannertool)
#
# or just run platform/3ds/build.sh.
cmake_minimum_required(VERSION 3.19)
# The contract separates the public label, numeric project version and CIA allocation.
# ASM is needed for the embedded shader binary.
include("${CMAKE_CURRENT_SOURCE_DIR}/release_contract.cmake")
release_read_contract("${CMAKE_CURRENT_SOURCE_DIR}/../..")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../../docs/release/build-contract.json"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../${RELEASE_version_file}")
project(ctrport VERSION ${RELEASE_NUMERIC_VERSION} LANGUAGES C ASM)
# Keep the ordered object list in a response file: long checkout paths exceed
# the Windows process command-line limit even with short individual paths.
set(CMAKE_C_USE_RESPONSE_FILE_FOR_OBJECTS 1)
include("${CMAKE_CURRENT_SOURCE_DIR}/compiler_policy.cmake")
release_compiler_policy("${CMAKE_CURRENT_SOURCE_DIR}/../../docs/release/build-contract.json")

if(NOT NINTENDO_3DS)
    message(FATAL_ERROR "Configure with -DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/3DS.cmake")
endif()

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CTRPORT_GAME "undertale" CACHE STRING "Game this build runs: undertale or deltarune")
set_property(CACHE CTRPORT_GAME PROPERTY STRINGS undertale deltarune)
# UNDERTALE links plain-S only (AGENTS.md); DELTARUNE keeps its late-reserve link (late_reserve.ld).
# A fresh configure takes the game's link; an explicit value that doesn't match it is refused below.
if(CTRPORT_GAME STREQUAL "undertale")
    set(plain_s_default ON)
else()
    set(plain_s_default OFF)
endif()
option(CTRPORT_PLAIN_S "Use the UNDERTALE plain speed link, UNDERTALE's only link" ${plain_s_default})
if(CTRPORT_GAME STREQUAL "undertale" AND NOT CTRPORT_PLAIN_S)
    message(FATAL_ERROR "UNDERTALE links plain-S only: CTRPORT_PLAIN_S=ON (build.sh sets it)")
endif()
if(CTRPORT_PLAIN_S)
    if(NOT CTRPORT_GAME STREQUAL "undertale" OR NOT CMAKE_BUILD_TYPE STREQUAL "Release")
        message(FATAL_ERROR "plain-s requires an UNDERTALE Release configuration (including Release-type lab profiles)")
    endif()
    if(NOT CTRPORT_LAYOUT_PINS_ENABLED)
        message(FATAL_ERROR "plain-s requires the tested devkitARM compiler in docs/release/build-contract.json")
    endif()
    # build.sh gives every UNDERTALE build CTRPORT_LEVER1, an Old word: refuse it on New here (this read also keeps
    # New's configure warning-free).
    if(CTRPORT_LEVER1 AND NOT CTRPORT_TARGET STREQUAL "o3ds")
        message(FATAL_ERROR "plain-s: lever1 is an UNDERTALE Old word")
    endif()
    # The SDK's Release baseline is -O2 (also recorded in the H23 S ELF's C producer entries).
    string(REGEX MATCHALL "(^|[ \t])-O[^ \t]*" plain_optimizations "${CMAKE_C_FLAGS} ${CMAKE_C_FLAGS_RELEASE}")
    if(plain_optimizations)
        list(GET plain_optimizations -1 plain_optimization)
        string(STRIP "${plain_optimization}" plain_optimization)
    endif()
    if(NOT plain_optimization STREQUAL "-O2")
        message(FATAL_ERROR "plain-s requires the devkitPro -O2 Release C optimization baseline")
    endif()
endif()

set(ENGINE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../engine")
get_filename_component(ENGINE_DIR "${ENGINE_DIR}" ABSOLUTE)

# Each game needs exactly one bytecode format, and building only that one lets
# the compiler drop every version check from the interpreter.
if(CTRPORT_GAME STREQUAL "undertale")
    set(GAME_WAD_DEFINE ENABLE_WAD16)
    set(GAME_TITLE "UNDERTALE")
    set(GAME_DIR_NAME "undertale")
elseif(CTRPORT_GAME STREQUAL "deltarune")
    set(GAME_WAD_DEFINE ENABLE_WAD17)
    set(GAME_TITLE "DELTARUNE")
    set(GAME_DIR_NAME "deltarune")
else()
    message(FATAL_ERROR "CTRPORT_GAME must be undertale or deltarune, not '${CTRPORT_GAME}'")
endif()

# One build per hardware class, so each gets its own .cia memory mode and, later, its own asset tier. The code can
# test CTRPORT_TARGET_N3DS / CTRPORT_TARGET_O3DS.
set(CTRPORT_TARGET "n3ds" CACHE STRING "Hardware this build is for: n3ds (New 3DS, New 2DS XL) or o3ds (Old 3DS, 3DS XL, 2DS)")
set_property(CACHE CTRPORT_TARGET PROPERTY STRINGS n3ds o3ds)
if(CTRPORT_TARGET STREQUAL "n3ds")
    set(TARGET_DEFINE CTRPORT_TARGET_N3DS)
    set(TARGET_LABEL "New 3DS")
elseif(CTRPORT_TARGET STREQUAL "o3ds")
    set(TARGET_DEFINE CTRPORT_TARGET_O3DS)
    set(TARGET_LABEL "Old 3DS/2DS")
else()
    message(FATAL_ERROR "CTRPORT_TARGET must be n3ds or o3ds, not '${CTRPORT_TARGET}'")
endif()

# .cia memory modes; trade-offs in cia/*.rsf and docs/building-cia.md. A .3dsx always gets whatever its launcher has
# (64 MB on Old 3DS, 124 MB on New 3DS).
set(CTRPORT_N3DS_MEMORY "124MB" CACHE STRING "New 3DS .cia memory: 124MB (no reboot) or 178MB (reboots on start and exit)")
set_property(CACHE CTRPORT_N3DS_MEMORY PROPERTY STRINGS 124MB 178MB)
set(CTRPORT_O3DS_MEMORY "80MB" CACHE STRING "DELTARUNE .cia Old 3DS memory: 80MB or 72MB (reboot on start and exit) or 64MB (no reboot); UNDERTALE's is always 64MB")
set_property(CACHE CTRPORT_O3DS_MEMORY PROPERTY STRINGS 80MB 72MB 64MB)
if(NOT CTRPORT_N3DS_MEMORY MATCHES "^(178MB|124MB)$")
    message(FATAL_ERROR "CTRPORT_N3DS_MEMORY must be 178MB or 124MB, not '${CTRPORT_N3DS_MEMORY}'")
endif()
if(NOT CTRPORT_O3DS_MEMORY MATCHES "^(80MB|72MB|64MB)$")
    message(FATAL_ERROR "CTRPORT_O3DS_MEMORY must be 80MB, 72MB or 64MB, not '${CTRPORT_O3DS_MEMORY}' (96MB crashes the HOME Menu)")
endif()
# UNDERTALE fits the Old 3DS's standard 64 MB, the same as its .3dsx, so both its CIAs ignore the setting
# above (the n3ds CIA's Old 3DS mode, used only on an Old 3DS, matches), and a value cached in an old build directory
# cannot bring 80 MB back.
if(GAME_DIR_NAME STREQUAL "undertale")
    set(CIA_O3DS_MEMORY "64MB")
else()
    set(CIA_O3DS_MEMORY "${CTRPORT_O3DS_MEMORY}")
endif()

# .cia identity, one per game and target so all four install side by side. Title ID = 00040000 000<UniqueId>00.
# Keep in sync with the tables in cia/*.rsf and docs/building-cia.md.
#                              UniqueId  ProductCode  Title (8 chars max)
set(CIA_ID_undertale_n3ds      0xDE170   CTR-H-UT3N   ut3dsNew)
set(CIA_ID_undertale_o3ds      0xDE171   CTR-H-UT3O   ut3dsOld)
set(CIA_ID_deltarune_n3ds      0xDE172   CTR-H-DR3N   dr3dsNew)
set(CIA_ID_deltarune_o3ds      0xDE173   CTR-H-DR3O   dr3dsOld)
list(GET CIA_ID_${GAME_DIR_NAME}_${CTRPORT_TARGET} 0 CIA_UNIQUE_ID)
list(GET CIA_ID_${GAME_DIR_NAME}_${CTRPORT_TARGET} 1 CIA_PRODUCT_CODE)
list(GET CIA_ID_${GAME_DIR_NAME}_${CTRPORT_TARGET} 2 CIA_TITLE)

# The build ID (git's short commit, plus "+aot4" and the like for a build with generated GML) for the log header and
# the performance test results: build_id.cmake writes it into a generated header on every
# build, so it follows every commit and merge without a reconfigure. Only main.c includes it, to define the fixed-size
# array of source/ctr_build_id.h, and the header is only rewritten when the ID changes, so a new commit recompiles one
# file rather than every one.
find_package(Git QUIET)
set(CTRPORT_BUILD_ID_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(CTRPORT_BUILD_ID_HEADER "${CTRPORT_BUILD_ID_DIR}/ctrport_build_id.h")
file(MAKE_DIRECTORY "${CTRPORT_BUILD_ID_DIR}")
release_package_names("${GAME_DIR_NAME}" "${CTRPORT_TARGET}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/package-stem.txt"
    CONTENT "${RELEASE_PACKAGE_STEM}\n" @ONLY)
set(CTRPORT_RELEASE_SOURCE_URL "" CACHE STRING "Exact corresponding-source URL (empty: development repository)")
option(CTRPORT_M0B "Compile in the composer on the Split route (test builds)" OFF)
set(CTRPORT_PUBLISH OFF CACHE BOOL "The published prebuilt download's build (build.sh publish)")
set(CTRPORT_REBUILD_IDENTITY "" CACHE FILEPATH "Identity from a prebuilt source archive")
if(CTRPORT_REBUILD_IDENTITY AND NOT CTRPORT_PUBLISH)
    message(FATAL_ERROR "A publish rebuild identity requires build.sh publish")
endif()
# HOME and Homebrew Launcher text "v<VERSION>" and the release publisher (smdh.cmake RELEASE_LABEL), set by build.sh
# for publish and its byte-identical lab twin publish-twin only.
set(CTRPORT_SMDH_RELEASE_LABEL OFF CACHE BOOL "Release HOME label (build.sh publish and publish-twin)")
if(CTRPORT_PUBLISH AND NOT CTRPORT_SMDH_RELEASE_LABEL)
    message(FATAL_ERROR "build.sh publish requires the release HOME label (CTRPORT_SMDH_RELEASE_LABEL)")
endif()
set(CTRPORT_PUBLISH_SFX_PACK "" CACHE FILEPATH "Verified Old UNDERTALE SFX pack supplied by build.sh")
option(CTRPORT_STOREPACK_BOOT "Old UNDERTALE lab-only isolated boot measurements" OFF)
if(CTRPORT_STOREPACK_BOOT AND (CTRPORT_RELEASE_SOURCE_URL OR CTRPORT_PUBLISH OR "$ENV{CTRPORT_PLAYER_BUILD}" STREQUAL "1" OR
   NOT CTRPORT_GAME STREQUAL "undertale" OR NOT CTRPORT_TARGET STREQUAL "o3ds" OR NOT CTRPORT_PUBLISH_SFX_PACK))
    message(FATAL_ERROR "storepackboot needs a non-release Old UNDERTALE build and verified RomFS sound pack")
endif()
# The builder passes {repository}/tree/{public commit} (tools/release/release_contract.py validate_source); the build log
# keeps that link. The Legal page has 3 lines of 40 columns for source and build (ctr_legal.c luiDrawHub), too few for
# a 40-digit commit, so it shows the release tag, which release day binds to that commit
# (docs/release/build-contract.md).
set(RELEASE_SOURCE_REPOSITORY "${RELEASE_development_source_base}${GAME_DIR_NAME}-3ds")
if(CTRPORT_RELEASE_SOURCE_URL)
    string(REGEX REPLACE "/tree/[0-9a-f]+$" "" release_source_prefix "${CTRPORT_RELEASE_SOURCE_URL}")
    if(NOT release_source_prefix STREQUAL RELEASE_SOURCE_REPOSITORY
       OR NOT CTRPORT_RELEASE_SOURCE_URL MATCHES "/tree/[0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f]$")
        message(FATAL_ERROR "CTRPORT_RELEASE_SOURCE_URL must be ${RELEASE_SOURCE_REPOSITORY}/tree/ and a 40-digit commit, not '${CTRPORT_RELEASE_SOURCE_URL}'")
    endif()
    message(STATUS "Corresponding source: ${CTRPORT_RELEASE_SOURCE_URL} (Legal page: tag v${RELEASE_VERSION})")
    set(RELEASE_SOURCE_HEADING "Source:")
    set(RELEASE_SOURCE_URL "${RELEASE_SOURCE_REPOSITORY}/tree/v${RELEASE_VERSION}")
    # luiBlock wraps after a '/': line 1 is the heading and the base, line 2 the rest of the link.
    string(LENGTH "${RELEASE_SOURCE_HEADING} ${RELEASE_development_source_base}" release_line1)
    string(LENGTH "${GAME_DIR_NAME}-3ds/tree/v${RELEASE_VERSION}" release_line2)
    if(release_line1 GREATER 40 OR release_line2 GREATER 40 OR NOT RELEASE_development_source_base MATCHES "/$")
        message(FATAL_ERROR "The Legal page's source link no longer fits two 40-column lines")
    endif()
else()
    set(RELEASE_SOURCE_HEADING "${RELEASE_VERSION} source")
    set(RELEASE_SOURCE_URL "${RELEASE_SOURCE_REPOSITORY}")
endif()
if(NOT RELEASE_SOURCE_URL MATCHES "^https://[A-Za-z0-9:/._?=#%+-]+$")
    message(FATAL_ERROR "CTRPORT_RELEASE_SOURCE_URL must be a printable HTTPS URL")
endif()
# The Legal page's copyright holder for the port (source/ctr_legal.c's summary): the name under "3DS port" in the
# Credits page's own text, docs/release/credits-port.txt, read as tools/aot/credits.py reads it. That file is the one
# place the builder kit's owner-name rule allows the name (tools/release/check_kit_hygiene.py), so it is written once.
set(release_credit_file "${CMAKE_CURRENT_SOURCE_DIR}/../../docs/release/credits-port.txt")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${release_credit_file}")
file(STRINGS "${release_credit_file}" release_credit_lines ENCODING UTF-8)
set(RELEASE_PORT_HOLDER "")
set(release_credit_next FALSE)
foreach(release_credit_line IN LISTS release_credit_lines)
    if(release_credit_next)
        if(release_credit_line MATCHES "^N(.+)$")
            string(STRIP "${CMAKE_MATCH_1}" RELEASE_PORT_HOLDER)
        endif()
        break()
    endif()
    if(release_credit_line STREQUAL "H3DS port")
        set(release_credit_next TRUE)
    endif()
endforeach()
if(NOT RELEASE_PORT_HOLDER MATCHES "^[A-Za-z0-9 ()&.,'-]+$")
    message(FATAL_ERROR "docs/release/credits-port.txt needs a plain name on the line after 'H3DS port' (the Legal page's copyright)")
endif()
file(CONFIGURE OUTPUT "${CTRPORT_BUILD_ID_DIR}/ctr_release_contract.h"
    CONTENT "#define CTR_RELEASE_BUILD_ID_SIZE ${RELEASE_build_id_storage_bytes}\n#define CTR_RELEASE_O3DS_FILENAME \"${RELEASE_O3DS_FILENAME}\"\n#define CTR_RELEASE_LEGAL_COLUMNS ${RELEASE_legal_columns}\n#define CTR_RELEASE_LEGAL_LINES ${RELEASE_legal_lines}\n#define CTR_RELEASE_SOURCE_URL \"${RELEASE_SOURCE_URL}\"\n#define CTR_RELEASE_SOURCE_HEADING \"${RELEASE_SOURCE_HEADING}\"\n#define CTR_RELEASE_LABEL \"${RELEASE_VERSION}\"\n#define CTR_RELEASE_PORT_HOLDER \"${RELEASE_PORT_HOLDER}\"\n" @ONLY)
add_custom_target(ctrport_build_id
    COMMAND "${CMAKE_COMMAND}" "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}" "-DOUT=${CTRPORT_BUILD_ID_HEADER}"
            "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}" "-DAOT_DIR=${CTRPORT_AOT_DIR}" "-DM0B=${CTRPORT_M0B}"
            "-DREBUILD_IDENTITY=${CTRPORT_REBUILD_IDENTITY}" -P "${CMAKE_CURRENT_SOURCE_DIR}/build_id.cmake"
    BYPRODUCTS "${CTRPORT_BUILD_ID_HEADER}"
    VERBATIM)

# ===[ Engine core ]===
file(GLOB ENGINE_SOURCES "${ENGINE_DIR}/src/*.c")
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_step_motion.c" "${ENGINE_DIR}/src/z_step_bbox.c"
    "${ENGINE_DIR}/src/z_step_angle.c")
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_ctr_waverbatch.c")
if(CTRPORT_DRAWPATH)
    list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_ctr_waverbatch.c")
    set_source_files_properties("${ENGINE_DIR}/src/z_ctr_waverbatch.c" PROPERTIES COMPILE_OPTIONS "-fno-merge-constants")
endif()
# Cursor coverage and performance have been qualified for UNDERTALE.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_substrcursor.c")
if(CTRPORT_GAME STREQUAL "undertale")
    list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_substrcursor.c")
    set_source_files_properties("${ENGINE_DIR}/src/z_substrcursor.c" PROPERTIES COMPILE_OPTIONS "-fno-merge-constants")
endif()
# RNG contract correction: append both new objects; their entire contents are late.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_rngexact.c" "${ENGINE_DIR}/src/z_rngexact_vm.c")
if(CTRPORT_GAME STREQUAL "undertale")
    list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_rngexact.c" "${ENGINE_DIR}/src/z_rngexact_vm.c")
else()
    # drgate: qualify these shared fixes separately when DELTARUNE work resumes.
    list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_room_name_bounds.c")
endif()
set_source_files_properties("${ENGINE_DIR}/src/z_rngexact.c" "${ENGINE_DIR}/src/z_rngexact_vm.c"
    PROPERTIES COMPILE_OPTIONS "-fno-merge-constants")
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_action_move_exact.c")
if(CTRPORT_GAME STREQUAL "undertale")
    list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_action_move_exact.c")
    set_source_files_properties("${ENGINE_DIR}/src/z_action_move_exact.c"
        PROPERTIES COMPILE_OPTIONS "-fno-merge-constants")
endif()
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_round_gm14.c")
if(CTRPORT_GAME STREQUAL "undertale")
    list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_round_gm14.c")
    set_source_files_properties("${ENGINE_DIR}/src/z_round_gm14.c"
        PROPERTIES COMPILE_OPTIONS "-fno-merge-constants")
endif()
# drhitbox is appended explicitly, on the proved DR path only.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_drhitbox.c")
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_colexact.c")
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_hitcheck.c")
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_utlife.c")
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_utlife_collision.c")
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_utlife_collision_membership.c")
# loop.c is the desktop main loop; source/main.c replaces it.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/loop.c")
# Allocation helpers are cold; link them last to keep new code out of the
# renderer/VM prefix. Ordinary literal-array TPAG readers gain no calls.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/data_win_slots_3ds.c")
list(APPEND ENGINE_SOURCES
    "${ENGINE_DIR}/src/image/image_decoder.c"
    "${ENGINE_DIR}/src/physics/physics.c"
    "${ENGINE_DIR}/src/physics/disabled/physics_disabled.c"
    # For regression runs (statehash.txt in the game folder, see main.c).
    "${ENGINE_DIR}/src/cli/state_hash.c"
)
# A reach-gate build (docs/perf/reach-gate.md; build.sh ... reachgate): never a Release build. The words in statehash.txt
# configure it.
option(CTRPORT_REACH_GATE "Compile in the reach-mode identity gate (testing)" OFF)
if(CTRPORT_REACH_GATE)
    list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/cli/reach_gate.c")
endif()
# Append the null guard to the existing .heapfrag section after the checked stb
# allocators. A new output section changes BFD section IDs and every AOT veneer
# hash; growing .fatalflush would move the later video and heapfrag functions.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/rvalue_numeric_string.c")
list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/rvalue_numeric_string.c")
# Late code only (colflip): last, like the late sections it fills.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/collision_compat.c")
list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/collision_compat.c")
# UNDERTALE's collision rules (colflip): late code only, after collision_compat.c. DELTARUNE (bytecode 17 only) never
# registers them: it compiles collision_gm14_dr.c in their place (late_reserve.ld's
# DELTARUNE lines below keep the later late code three pages lower and the late constants and statics in place).
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/collision_gm14.c")
if(CTRPORT_GAME STREQUAL "deltarune")
    list(APPEND ENGINE_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/collision_gm14_dr.c")
else()
    list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/collision_gm14.c")
endif()
# Typed-only units follow the original engine objects, preserving shared weak helper selection.
set(TYPED_ENGINE_SOURCES "${ENGINE_DIR}/src/vm_aot_inline.c" "${ENGINE_DIR}/src/vm_aot_typed_runtime.c")
list(REMOVE_ITEM ENGINE_SOURCES ${TYPED_ENGINE_SOURCES})
list(APPEND ENGINE_SOURCES ${TYPED_ENGINE_SOURCES})
# UNDERTALE's alarm setter (colflip, alarm14): late code only, after collision_gm14.c and typed3's units.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/alarm_gm14.c")
list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/alarm_gm14.c")
# UNDERTALE's line, circle, distance and colour builtins (colflip, follow-up check): late code only, after alarm_gm14.c.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/colline_gm14.c")
list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/colline_gm14.c")
# UNDERTALE's console prompts (btnprompt): late code only, last (after colline_gm14.c).
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_btnprompt.c")
list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_btnprompt.c")
# Escape elision's materializer (drold, G9): late code only, last (after z_btnprompt.c).
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/vm_aot_escape.c")
list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/vm_aot_escape.c")
# Its strings unmerged (-fno-merge-constants): late_reserve.ld places them after its code, where a mergeable pool would
# join z_btnprompt.c's and move what follows it.
set_source_files_properties("${ENGINE_DIR}/src/vm_aot_escape.c" PROPERTIES COMPILE_OPTIONS "-fno-merge-constants")
# UNDERTALE's fire-attack fast paths (utflames): late code only, last (after vm_aot_escape.c); empty for DELTARUNE.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_utflames.c")
list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_utflames.c")
# UNDERTALE's Photoshop Flowey pipe Draws (utflowey): late code only, last (after z_utflames.c); empty for
# DELTARUNE. Each double operation rounds once, in bytecode order, as in aot_typed.c: no fast math, no contraction.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_utflowey.c")
list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_utflowey.c")
set_source_files_properties("${ENGINE_DIR}/src/z_utflowey.c" PROPERTIES COMPILE_OPTIONS "-fno-fast-math;-ffp-contract=off")
# UNDERTALE's heat shimmer (utflames): late code only, last (after z_utflames.c); empty for DELTARUNE. Its strings
# unmerged, as vm_aot_escape.c's.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_utflames_waver.c")
list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_utflames_waver.c")
set_source_files_properties("${ENGINE_DIR}/src/z_utflames_waver.c" PROPERTIES COMPILE_OPTIONS "-fno-merge-constants")
# Swarms of short-lived instances (utdust): late code only, last; UNDERTALE only (Policy E: its hooks in runner.c
# are under ENABLE_WAD16).
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_utdust.c")
if(CTRPORT_GAME STREQUAL "undertale")
    list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_utdust.c")
endif()
# UNDERTALE's falling-water foreground: late code only, last (after z_utflames_waver.c); empty for
# DELTARUNE. Its strings unmerged.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_utflames_wfall.c")
list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_utflames_wfall.c")
set_source_files_properties("${ENGINE_DIR}/src/z_utflames_wfall.c" PROPERTIES COMPILE_OPTIONS "-fno-merge-constants")
# UNDERTALE's draw_self_border_true (Asgore's sided fire): a native body bound by gmlaot.py's UTF_NATIVE. Late code
# only (late_reserve.ld: last); empty for DELTARUNE. Its constants unmerged, so they stay with its code.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_asgborder.c")
list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_asgborder.c")
set_source_files_properties("${ENGINE_DIR}/src/z_asgborder.c" PROPERTIES COMPILE_OPTIONS "-fno-merge-constants")
# The runner's event runs skipping events whose code starts with a false test of a global (z_evguard.c, vm.h's
# VM_BEGIN_EVENT_RUN). Late code only (late_reserve.ld: after itemfront); empty for DELTARUNE. Its constants unmerged.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_evguard.c")
list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_evguard.c")
set_source_files_properties("${ENGINE_DIR}/src/z_evguard.c" PROPERTIES COMPILE_OPTIONS "-fno-merge-constants")
# UNDERTALE's monster dust: native bodies for the dust maker's Draw and the dust pixel's Create, bound by
# gmlaot.py's UTF_NATIVE. Late code only, last; empty for DELTARUNE. Its strings unmerged (-fno-merge-constants), so they
# stay with its code in the late text.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_utkill_vapor.c")
list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_utkill_vapor.c")
set_source_files_properties("${ENGINE_DIR}/src/z_utkill_vapor.c" PROPERTIES COMPILE_OPTIONS "-fno-merge-constants")
# UNDERTALE's monster dust as a swarm: late code only, last (after z_utkill_vapor.c); UNDERTALE only.
# Its strings unmerged (-fno-merge-constants), so they stay with its code in the late text.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_utkill_swarm.c")
if(CTRPORT_GAME STREQUAL "undertale")
    list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_utkill_swarm.c")
endif()
set_source_files_properties("${ENGINE_DIR}/src/z_utkill_swarm.c" PROPERTIES COMPILE_OPTIONS "-fno-merge-constants")
# UNDERTALE's waving sprite rows: late code only, last (after z_utkill_swarm.c); UNDERTALE only. Its
# strings unmerged (-fno-merge-constants), so they stay with its code in the late text.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_utkill_waver.c")
if(CTRPORT_GAME STREQUAL "undertale")
    list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_utkill_waver.c")
endif()
set_source_files_properties("${ENGINE_DIR}/src/z_utkill_waver.c" PROPERTIES COMPILE_OPTIONS "-fno-merge-constants")
# boardgrid, bound by gmlaot.py's BOARD_NATIVE: late code
# only, last; no part of an UNDERTALE build.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_boardgrid.c")
if(CTRPORT_GAME STREQUAL "deltarune" AND CTRPORT_TARGET STREQUAL "n3ds")
    list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_boardgrid.c")
endif()
# UNDERTALE's filled-rectangle script (utrect): a builtin of the script's name, registered by the wrap of
# Utgap_registerAll (VM_create's last registration; only that call's target changes). Late code only, last;
# UNDERTALE only. Its strings unmerged (-fno-merge-constants), so they stay with its code in the late text; -Os, as
# the UNDERTALE 1.0 late reserve is tight.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_utrect.c")
if(CTRPORT_GAME STREQUAL "undertale")
    list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_utrect.c")
endif()
set_source_files_properties("${ENGINE_DIR}/src/z_utrect.c" PROPERTIES COMPILE_OPTIONS "-Os;-fno-merge-constants")
# Omega Flowey's vine burst (utburst): the vine Create's native body and the master's held sound
# calls, bound by gmlaot.py's UTF_NATIVE. Late code only, last; UNDERTALE only. Its constants unmerged, so they stay
# with its code in the late text; -Os, as the UNDERTALE late reserve is tight.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_utburst.c")
if(CTRPORT_GAME STREQUAL "undertale")
    list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_utburst.c")
endif()
set_source_files_properties("${ENGINE_DIR}/src/z_utburst.c" PROPERTIES COMPILE_OPTIONS "-Os;-fno-merge-constants")
# Omega Flowey's ring attack (utring): the ring boss's Create's native body, bound by gmlaot.py's
# UTF_NATIVE (for --target o3ds only). Late code only, last; UNDERTALE Old only (UT New's release late text has no
# room for it); its constants unmerged and -Os, as utburst.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_utring.c")
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds")
    list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_utring.c")
endif()
set_source_files_properties("${ENGINE_DIR}/src/z_utring.c" PROPERTIES COMPILE_OPTIONS "-Os;-fno-merge-constants")
# The first draw of a bone wall (sansspawn): draw_self_border_true's first call on an instance, native too.
# Bound by gmlaot.py's UTF_NATIVE_FIRST (for --target o3ds only). Late code only, last; UNDERTALE Old only.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_sansspawn.c")
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds")
    list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_sansspawn.c")
endif()
set_source_files_properties("${ENGINE_DIR}/src/z_sansspawn.c" PROPERTIES COMPILE_OPTIONS "-Os;-fno-merge-constants")
# The border run (engine/src/z_borderrun.c says what it is and why it is exact): a run of
# border-self walls (tools/aot/borderrun.py's build-time list) worked out and drawn at the first one's call, the later
# walls' events passed by in runner.c's draw loop (CTRPORT_BORDERRUN: z_borderrun.h's hook).
# z_borderrun.c's BorderRun_borderDraw stands in front of z_asgborder.c's native body,
# which keeps its name, place and bytes: both of the script's callers (its AOT wrapper and SansSpawn_borderFirst) reach
# the firebreak link wrap (--wrap=UtFlames_borderDraw below), whose real call ctr_renderer.c makes to
# BorderRun_borderDraw here, and that calls the body as __real_UtFlames_borderDraw (the
# body and every frozen tenant keep their places; the run's code is in its own appended late area). IEEE steps on
# plain reals: no fast math, no contraction; constants unmerged. Late code only, last; UNDERTALE Old only.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_borderrun.c")
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds")
    list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_borderrun.c")
    set_property(SOURCE "${ENGINE_DIR}/src/z_borderrun.c" "${ENGINE_DIR}/src/runner.c" APPEND PROPERTY
                 COMPILE_DEFINITIONS CTRPORT_BORDERRUN)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS
                 "__real_UtFlames_borderDraw=BorderRun_borderDraw")
endif()
set_source_files_properties("${ENGINE_DIR}/src/z_borderrun.c" PROPERTIES COMPILE_OPTIONS
                            "-fno-fast-math;-ffp-contract=off;-fno-merge-constants")
# The snow floor's Draw at rest: native, bound by gmlaot.py's UTF_NATIVE (--target o3ds only). Late code
# only, last; UNDERTALE Old only.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_snowfloor.c")
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds")
    list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_snowfloor.c")
endif()
set_source_files_properties("${ENGINE_DIR}/src/z_snowfloor.c" PROPERTIES COMPILE_OPTIONS "-Os;-fno-merge-constants")
# The snow floor's Draw with kicked balls (snowkick): native, bound by gmlaot.py's UTF_NATIVE_NEXT behind
# z_snowfloor.c's body (--target o3ds only). Late code only, last; UNDERTALE Old only.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_snowkick.c")
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds")
    list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_snowkick.c")
endif()
set_source_files_properties("${ENGINE_DIR}/src/z_snowkick.c" PROPERTIES COMPILE_OPTIONS "-Os;-fno-merge-constants")
# Automatic depth layers' element lists as a deque (depthmove): late code only, last (after z_boardgrid.c);
# DELTARUNE only (its macros in runner.c are the original code without CTRPORT_DEPTHMOVE). Its strings unmerged.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_depthmove.c")
if(CTRPORT_GAME STREQUAL "deltarune")
    list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_depthmove.c")
endif()
set_source_files_properties("${ENGINE_DIR}/src/z_depthmove.c" PROPERTIES COMPILE_OPTIONS "-fno-merge-constants")
# Asgore's fire bullets' Step (asgstep): the helix, ember and generic fire events taken without their
# set-up when nothing can differ, and the motion trig behind them (engine/src/z_asgstep.c; its wraps further down).
# Late code, constants and statics only (late_reserve.ld: .text_asgstep, .rodata_asgstep, .bss_asgstep), last;
# UNDERTALE only.
# IEEE arithmetic in the bodies (no -ffast-math), constants unmerged so they stay in its sections, no tables.
# build.sh's noasgstep / asgstep-fallback / asgstep-mutant (test builds) leave it out, send every bullet to the stock
# event, or make the prefilter's deliberate error the state hash must catch. Development builds count and log.
set(CTRPORT_ASGSTEP_MODE "ON" CACHE STRING "Asgore fire Step fast path: ON, OFF, FALLBACK or MUTANT (UNDERTALE)")
# Without z_asgstep.c a tree builds with the fast path off,
# no unit and no link wraps.
if(NOT EXISTS "${ENGINE_DIR}/src/z_asgstep.c")
    set(CTRPORT_ASGSTEP_MODE "OFF")
endif()
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_asgstep.c")
if(CTRPORT_GAME STREQUAL "undertale" AND NOT CTRPORT_ASGSTEP_MODE STREQUAL "OFF")
    list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_asgstep.c")
    set_source_files_properties("${ENGINE_DIR}/src/z_asgstep.c" PROPERTIES COMPILE_OPTIONS
        "-fno-fast-math;-ffp-contract=off;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    set_property(SOURCE "${ENGINE_DIR}/src/z_asgstep.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_ASGSTEP)
    if(CTRPORT_ASGSTEP_MODE STREQUAL "FALLBACK")
        set_property(SOURCE "${ENGINE_DIR}/src/z_asgstep.c" APPEND PROPERTY COMPILE_DEFINITIONS ASGSTEP_FALLBACK)
    elseif(CTRPORT_ASGSTEP_MODE STREQUAL "MUTANT")
        set_property(SOURCE "${ENGINE_DIR}/src/z_asgstep.c" APPEND PROPERTY COMPILE_DEFINITIONS ASGSTEP_MUTANT)
    elseif(NOT CTRPORT_ASGSTEP_MODE STREQUAL "ON")
        message(FATAL_ERROR "CTRPORT_ASGSTEP_MODE must be ON, OFF, FALLBACK or MUTANT, not '${CTRPORT_ASGSTEP_MODE}'")
    endif()
    if(NOT CTRPORT_RELEASE_SOURCE_URL)
        set_property(SOURCE "${ENGINE_DIR}/src/z_asgstep.c" APPEND PROPERTY COMPILE_DEFINITIONS ASGSTEP_COUNT)
    endif()
endif()
# Live responder lists (livelist): the event passes read only the responders that have instances
# (engine/src/z_livelist.c; its hooks in runner.c are under LIVELIST_ON, z_livelist.h). Late code and statics only
# (late_reserve.ld: the .late.text.livelist area, and .bss_livelist); UNDERTALE only, the unit is empty for DELTARUNE.
list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_livelist.c")
if(CTRPORT_GAME STREQUAL "undertale")
    list(APPEND ENGINE_SOURCES "${ENGINE_DIR}/src/z_livelist.c")
endif()

set(VENDOR_SOURCES
    "${ENGINE_DIR}/vendor/md5/md5.c"
    "${ENGINE_DIR}/vendor/base64/base64.c"
    "${ENGINE_DIR}/vendor/sha1/sha1.c"
    "${ENGINE_DIR}/vendor/miniz/miniz.c"
    "${ENGINE_DIR}/vendor/miniz/miniz_tdef.c"
    "${ENGINE_DIR}/vendor/miniz/miniz_tinfl.c"
    "${ENGINE_DIR}/vendor/bzip2/bz_internal_error.c"
    "${ENGINE_DIR}/vendor/bzip2/bzlib.c"
    "${ENGINE_DIR}/vendor/bzip2/crctable.c"
    "${ENGINE_DIR}/vendor/bzip2/decompress.c"
    "${ENGINE_DIR}/vendor/bzip2/huffman.c"
    "${ENGINE_DIR}/vendor/bzip2/randtable.c"
)
set_source_files_properties(${VENDOR_SOURCES} PROPERTIES COMPILE_OPTIONS "-w")

# PacketVideo's AAC-LC decoder, for DELTARUNE's video audio (vendor/pvaac/README.md). Its C++ sources
# are kept as C; they only need bool from C++.
if(CTRPORT_GAME STREQUAL "deltarune")
    file(GLOB PVAAC_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/vendor/pvaac/src/*.c")
    set_source_files_properties(${PVAAC_SOURCES} PROPERTIES
        COMPILE_OPTIONS "-w;-include;stdbool.h"
        COMPILE_DEFINITIONS "OSCL_IMPORT_REF=;OSCL_EXPORT_REF=;OSCL_UNUSED_ARG=")
    list(APPEND VENDOR_SOURCES ${PVAAC_SOURCES})
endif()

# ===[ 3DS platform layer ]===
file(GLOB PLATFORM_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/source/*.c")
# At the selected bundle's existing data-version check, refresh generated caches
# once per release. The late adapter retains the original UT/DR dispatch.
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY COMPILE_DEFINITIONS
    CtrDataVersion_check=CtrCacheUpgrade_checkVersion)
if(NOT CTRPORT_GAME STREQUAL "undertale")
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_benchmark_status_flush.c")
endif()
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_fpsghost_hintpage.c")
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_gofps.c") # gofps.cmake
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_audioboost.c") # Explicit Old-only unit below.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_bootline_console.c") # Added explicitly for UT below.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_stalecarry.c") # Only stalecarry builds add it below.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_froghint.c") # froghint: UNDERTALE, added last below.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_signoffhash.c") # signoff: non-public UT, below.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_instpool.c") # instpool: UNDERTALE, added last below.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_asgembertc.c") # asgember: camera play builds, below.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_cdtopup.c") # cdtopup: UNDERTALE, added last below.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_cdpool.c") # cdpool: UNDERTALE Old, added last below.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_savewarn.c") # savewarn: UNDERTALE, added last below.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_saveresult.c")
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_scissorwrap.c") # scissorwrap: added last below.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_gameclock.c") # gameclock: both games, added last below.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_listflush.c") # Only listflush builds add it below.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_memreclaim.c") # memreclaim: UNDERTALE, added last below.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_wide3doff.c") # wide3doff: UNDERTALE, added last below.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_roomstall.c") # roomstall: its lab build adds it below.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_fightload.c") # fightload: UNDERTALE Old, added last below.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_bootfast.c") # bootfast: UNDERTALE, added below.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_roomcache.c") # roomcache: UNDERTALE, added last below.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_musopen.c") # musopen: UNDERTALE, added below.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_muskeep.c") # muskeep: UNDERTALE, added below.
# Frame was withdrawn from 1.0 by the owner; keep its recoverable sources out of every link.
list(FILTER PLATFORM_SOURCES EXCLUDE REGEX "/z_bottomframe(_core|_assets|_settings)?\\.c$")
if(NOT CTRPORT_GAME STREQUAL "undertale" OR NOT CTRPORT_TARGET STREQUAL "o3ds")
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_boxcache.c")
endif()
if(CTRPORT_GAME STREQUAL "undertale")
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_aac_debug_bits.c")
endif()
if(NOT CTRPORT_GAME STREQUAL "undertale")
    list(REMOVE_ITEM PLATFORM_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_rosabl.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_trace_wake.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_thinrule.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_dwkeep.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_storyentry.c")
endif()
if(NOT (CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds"))
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_rosalow.c")
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_vramtop.c") # gpuburst F1: UNDERTALE Old only
endif()
if(CTRPORT_GAME STREQUAL "deltarune")
    # UNDERTALE Old's asset tables are absent from the curated DELTARUNE kit.
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_utold_tile_assets.c")
endif()
if(NOT CTRPORT_GAME STREQUAL "undertale")
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_keeplit.c") # keep-lit: UNDERTALE only
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_dimlight.c") # dimlight: UNDERTALE only
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_oflog.c") # oflog: UNDERTALE only
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_stackfloor.c") # stackfloor: UNDERTALE only
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_scanout.c") # scanout: UNDERTALE only
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_menutime.c") # menutime: UNDERTALE only
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_heldslow.c") # heldslow: UNDERTALE only
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_layout.c") # layout: UNDERTALE only
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_touch_original.c")
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_bootahead.c") # bootahead: UNDERTALE only
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_newgame.c") # newgame: UNDERTALE Old only
endif()
# GPU-1 is compiled only by the New DR switch below.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_knightnew_history.c")
# collision_gm14_dr.c goes in collision_gm14.c's place in the engine list (DELTARUNE only, above).
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/collision_gm14_dr.c")
if(NOT CTRPORT_GAME STREQUAL "undertale" OR NOT CTRPORT_GOG_COMPAT)
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_gogut.c")
endif()
# sdlat is appended only to profile builds below; ordinary Release has no object.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_sdlat.c")
# pacealign (UNDERTALE only): a bench window's edges log the pacer's
# numbers (source/z_pacealign.c, all late code). Three calls in ctr_benchmark.c go there (ctr_benchmark.h's
# BENCH_PACE_* names), ctr_benchmark.c gains an accessor at its end, and ctr_frame_pacer.c's end cuts the pacer's
# numbers at the edge's frame end (CtrPacer_frameBegun and CtrPacer_frameEnded wrapped, below the executable).
# DELTARUNE has neither the object, the definition nor the wraps, so its code is unchanged.
if(CTRPORT_GAME STREQUAL "undertale")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_benchmark.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_frame_pacer.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_pacealign.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_PACEALIGN)
else()
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_pacealign.c")
endif()
# UT releases do not enable the deferred DR chapter-selection runtime (Policy E).
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_builderx_chapters.c")
if(NOT (CTRPORT_GAME STREQUAL "deltarune" AND CTRPORT_TARGET STREQUAL "n3ds"))
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_builderx_new.c")
endif()
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_builderx_new.c" PROPERTIES COMPILE_OPTIONS "-Os")
if(NOT (CTRPORT_GAME STREQUAL "deltarune" AND CTRPORT_TARGET STREQUAL "o3ds"))
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_builderx_old.c")
endif()
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_builderx_old.c" PROPERTIES COMPILE_OPTIONS "-Os")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_builderx_receipt.c" PROPERTIES COMPILE_OPTIONS "-Os")
if(NOT CTRPORT_GAME STREQUAL "undertale")
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_builderx_review.c")
endif()
if(NOT CTRPORT_GAME STREQUAL "undertale")
    # Policy E: inputlate is UNDERTALE-only; do not even compile its objects for DR.
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_input.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_inputlate.c")
endif()
if(NOT CTRPORT_GAME STREQUAL "undertale")
    # battlesplit (the split battle layout) is UNDERTALE-only, like inputlate, whose beginFrame link calls it.
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplitbsr.c")
    # smartcompact A (z_smartcompact.c: Smart's ensure test and the drawSprite fold) is UNDERTALE-only too.
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_smartcompact.c")
endif()
# The spike recorder (build.sh ... spikerec): playtest builds only. Without the word its file is not
# even compiled, so release builds link exactly the objects they did before (its wraps and defines are further down).
option(CTRPORT_SPIKEREC "Spike recorder: frames that miss their slot, written to spikes.txt at room changes (test builds)" OFF)
if(NOT CTRPORT_SPIKEREC)
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_spikerec.c")
endif()
# The fight gallery (build.sh ... fightgal): an UNDERTALE dev build, never a release. Without the word
# its file is not even compiled, so release builds link exactly the objects they did before (its wraps, defines,
# RomFS file and linker lines are further down, all under CTRPORT_FIGHTGAL).
option(CTRPORT_FIGHTGAL "UNDERTALE fight gallery: start any battle group with a chosen attack forced (dev build)" OFF)
if(CTRPORT_FIGHTGAL AND (NOT CTRPORT_GAME STREQUAL "undertale" OR CTRPORT_RELEASE_SOURCE_URL))
    message(FATAL_ERROR "fightgal is an UNDERTALE gallery build, never a release")
endif()
if(NOT CTRPORT_FIGHTGAL)
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_fightgal.c")
endif()
# labguard (source/z_labguard.c says why): the lab's startup guard and bounded leave, UNDERTALE
# builds without CTRPORT_RELEASE_SOURCE_URL only. Every public and builder build has that URL: they compile none of it,
# and their objects, link and bytes are what they were (its defines and wraps are further down).
option(CTRPORT_LABCRASH "Test only: labguard's fault injection (--labguard-crash, --lab-crash stall-<step>)" OFF)
if(CTRPORT_GAME STREQUAL "undertale" AND NOT CTRPORT_RELEASE_SOURCE_URL)
    set(CTRPORT_LABGUARD_ON ON)
else()
    set(CTRPORT_LABGUARD_ON OFF)
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_labguard.c")
    # settingsline (source/z_settingsline.c): the boot log line with settings.ini's byte count
    # and SHA-256. The same builds as labguard and main.c's one call under CTRPORT_LABGUARD; a public or builder
    # build compiles none of it.
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_settingsline.c")
    if(CTRPORT_LABCRASH)
        message(FATAL_ERROR "labcrash: UNDERTALE test builds only (no CTRPORT_RELEASE_SOURCE_URL)")
    endif()
endif()
# flowdiag (build.sh ... flowdiag): every draw-time tile load and floor guard decision with
# free linear and heap memory and plan membership, lab builds only. Without the word its file is not even compiled and
# its define reaches no object (its wraps are further down).
option(CTRPORT_FLOWSTREAM_DIAG "LAB ONLY: draw-time tile loads and floor guard decisions with memory and plan membership; never release" OFF)
if(NOT CTRPORT_FLOWSTREAM_DIAG)
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_flowdiag.c")
elseif(NOT CTRPORT_GAME STREQUAL "undertale")
    message(FATAL_ERROR "flowdiag is UNDERTALE only")
elseif(CTRPORT_RELEASE_SOURCE_URL)
    message(FATAL_ERROR "flowdiag must never be packaged as a release")
endif()
# frametrace (build.sh ... frametrace): a bench window's frames and SD, decode and tile events, test
# builds only. Without the word its file is not even compiled (its wraps and defines are further down).
option(CTRPORT_FRAMETRACE "Frame trace: every frame of a bench window and its SD, decode and tile events, to frametrace.txt (tests)" OFF)
if(NOT CTRPORT_FRAMETRACE)
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_frametrace.c")
endif()
# freewins (build.sh ... freewins): main-loop segment timers and off switches, diagnostic builds only. Without the
# word its file is not compiled and its define reaches no object, so release builds are unchanged.
option(CTRPORT_FREEWINS "Main-loop segment timers and off switches (freewins diagnostics)" OFF)
if(NOT CTRPORT_FREEWINS)
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_freewins.c")
endif()
# The Titan CPU attribution recorder (build.sh ... titandiag): diagnosis builds only, never a release.
# Without the word its file is not compiled (its wraps are further down).
option(CTRPORT_TITANDIAG "Titan CPU recorder: slow bench frames split by phase and by event, as [td] log lines (diagnosis)" OFF)
if(NOT CTRPORT_TITANDIAG)
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_titandiag.c")
endif()
# The exit trail (build.sh ... exittrail): o2DS kernel panic diagnosis builds only, never a release.
# Without the word its file is not compiled (its wraps are further down).
option(CTRPORT_EXITTRAIL "Exit trail: the exit's steps after the last log line, in labboot.txt (diagnosis)" OFF)
if(NOT CTRPORT_EXITTRAIL)
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_exittrail.c")
endif()
# labcrash's fault injection is left out with the exit trail (LG_CRASHTEST below), so asking for both would build a
# vehicle without its injection: refuse it, as build.sh does.
if(CTRPORT_LABCRASH AND CTRPORT_EXITTRAIL)
    message(FATAL_ERROR "labcrash: not with exittrail (its fault injection would be left out)")
endif()
# ballast (dsplan B10.2, build.sh ... ballast): an UNDERTALE test build holding the second-screen features' reserved
# heap, linear, CPU and GPU budget (source/z_ballast.c). Test builds only, never a release: refused with a release
# source URL. Without the word its file is not compiled and nothing is retargeted (the retargets are further down).
option(CTRPORT_BALLAST "Ballast: --ini ballast_* keys hold heap, linear, CPU and GPU budget (test builds only)" OFF)
if(NOT CTRPORT_BALLAST)
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_ballast.c")
elseif(CTRPORT_RELEASE_SOURCE_URL OR NOT CTRPORT_GAME STREQUAL "undertale")
    message(FATAL_ERROR "CTRPORT_BALLAST is an UNDERTALE test build and never a release (no CTRPORT_RELEASE_SOURCE_URL)")
endif()
# Room-bound AOT entries on UNDERTALE Old register through VM_aotBindFront
# in CtrRenderer_prefetchRoom's wrap chain
# (z_roomplan.c, ctr_wrap_chain.h). Late text only; the definition goes on the files that read it (ctr_audio_system.c:
# flowhitch's link, after roomplan's, calls textfront's).
# build.sh passes this cache setting for every target; only UT Old consumes its behavior below.
set(CTRPORT_WRITERFRONT_MODE "ON" CACHE STRING "Writer front: ON, OFF, FALLBACK or COUNT (UNDERTALE Old)")
set(CTRPORT_STRIPFRONT_MODE "OFF" CACHE STRING "Strips front: OFF, ON, FALLBACK or COUNT (UNDERTALE Old, writerfront builds)")
set(CTRPORT_HGSKIP_MODE "OFF" CACHE STRING "Hyper Goner covered-strip skip (lab): OFF, ON or DIAG (ON plus the lab's measurement; UNDERTALE Old stripfront + drawpath builds)")
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds")
    set_property(SOURCE "${ENGINE_DIR}/src/vm.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_roomplan.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_room_draw.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_audio_system.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_DODGEFRONT)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_room_draw.c" APPEND PROPERTY COMPILE_OPTIONS
        "-Os;-fno-tree-switch-conversion;-fno-jump-tables")
    if(CTRPORT_AOT_DIR AND NOT CTRPORT_AOT_MODULES AND EXISTS "${CTRPORT_AOT_DIR}/aot_draw_loop.inc")
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_room_draw.c" APPEND PROPERTY
            INCLUDE_DIRECTORIES "${CTRPORT_AOT_DIR}")
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_room_draw.c" APPEND PROPERTY
            COMPILE_DEFINITIONS CTRPORT_ROOM_DRAW_INPUT)
    endif()
    # textcase: the dialogue script's switch jumps straight to its case from the builder's
    # table (source/z_textcase.c, romfs:/textcase.bin from tools/aot/textcase.py), the prefetchRoom chain's link before
    # dodgefront's (ctr_wrap_chain.h). Late text only.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_textcase.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_DODGEFRONT)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_textcase.c" APPEND PROPERTY COMPILE_OPTIONS
        "-Os;-fno-tree-switch-conversion;-fno-jump-tables")
    # writerfront: the native dialogue Draw with the generated function as its fallback
    # (source/z_writerfront.c), the prefetchRoom chain's link between textfront's and dodgefront's (ctr_wrap_chain.h)
    # and vm.c's late VM_aotSwapFront. Late text only. build.sh's nowriterfront / writerfront-fallback /
    # writerfront-count words (test builds) leave it out, send every Draw to the fallback, or count.
    if(CTRPORT_WRITERFRONT_MODE STREQUAL "OFF")
        list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_writerfront.c")
        list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_strnum.c")
        list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_room_array.c")
        list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_writerfirst.c")
        list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_bulletsplit.c")
        list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_stripfront.c")
    else()
        # Whole-number string conversion stays in the same late slot and prefetch chain position.
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_strnum.c" APPEND PROPERTY COMPILE_DEFINITIONS
            CTRPORT_DODGEFRONT CTRPORT_WRITERFRONT CTRPORT_STRING_NUMBER)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_strnum.c" APPEND PROPERTY COMPILE_OPTIONS
            "-Os;-fno-tree-switch-conversion;-fno-jump-tables")
        # Generate array traversals outside the primary AOT table.
        if(CTRPORT_AOT_DIR AND NOT CTRPORT_AOT_MODULES AND EXISTS "${CTRPORT_AOT_DIR}/aot_array_map.inc")
            set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_room_array.c" APPEND PROPERTY
                INCLUDE_DIRECTORIES "${CTRPORT_AOT_DIR}")
            set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_room_array.c"
                "${CMAKE_CURRENT_SOURCE_DIR}/source/z_strnum.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_ROOM_MAP_INPUT)
        endif()
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_room_array.c" APPEND PROPERTY COMPILE_DEFINITIONS
            CTRPORT_DODGEFRONT CTRPORT_WRITERFRONT)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_room_array.c" APPEND PROPERTY COMPILE_OPTIONS
            "-Os;-fno-tree-switch-conversion;-fno-jump-tables")
        # writerfirst: wraps writerfront's front so a writer's first Draw takes it too
        # (source/z_writerfirst.c), the prefetchRoom chain's link between itemfront's and textcase's, with vm.c's late
        # VM_aotBoundFn. Late text only.
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_writerfirst.c" APPEND PROPERTY COMPILE_DEFINITIONS
            CTRPORT_DODGEFRONT CTRPORT_WRITERFRONT)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_writerfirst.c" APPEND PROPERTY COMPILE_OPTIONS
            "-Os;-fno-tree-switch-conversion;-fno-jump-tables")
        # bulletsplit: the credits bullets' text drawn after their run (source/z_bulletsplit.c), the
        # prefetchRoom chain's link between writerfirst's and textcase's. Late text only.
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_bulletsplit.c" APPEND PROPERTY COMPILE_DEFINITIONS
            CTRPORT_DODGEFRONT CTRPORT_WRITERFRONT)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_bulletsplit.c" APPEND PROPERTY COMPILE_OPTIONS
            "-Os;-fno-tree-switch-conversion;-fno-jump-tables")
        # stripfront: the Draw of Asriel's first-form strips in native code with the generated
        # function as its fallback (source/z_stripfront.c), the prefetchRoom chain's link between bulletsplit's and
        # textcase's (ctr_wrap_chain.h: z_bulletsplit.c gets the define for its next link). Late text only. In a
        # build only with build.sh's stripfront word (stripfront-fallback: every Draw to the fallback after the
        # checks; stripfront-count: the fall details logged).
        if(CTRPORT_STRIPFRONT_MODE STREQUAL "OFF")
            list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_stripfront.c")
        else()
            # (z_battlesplit.c: the Split adapter's entry for the front's rows and its off arm, diag/ctr_m0b_fast.inc and
            # diag/ctr_m0b.inc under CTRPORT_STRIPFRONT; without them the front draws its rows itself. ctr_renderer.c: the
            # draw path's side of the rows' bracket, ctr_drawpath_rows.inc, which the adapter's entry needs to link)
            set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_stripfront.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_bulletsplit.c"
                "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c"
                APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_STRIPFRONT)
            set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_stripfront.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_DODGEFRONT CTRPORT_WRITERFRONT)
            if(CTRPORT_STRIPFRONT_MODE STREQUAL "FALLBACK")
                set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_stripfront.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_STRIPFRONT_FALLBACK)
            elseif(CTRPORT_STRIPFRONT_MODE STREQUAL "COUNT")
                set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_stripfront.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_STRIPFRONT_COUNT)
            endif()
            # hgskip (LAB ONLY): diag/ctr_hgskip.inc in z_battlesplit.c's adapter (CtrM0b_strips asks it
            # after pass 1; the ini's compose_m0b_hgskip arms it). Only with build.sh's hgskip or hgskipdiag word.
            # z_datarefuse.c gives its bind the boot check's answer (CtrDataRefuse_known: armed on known data only).
            if(CTRPORT_HGSKIP_MODE STREQUAL "ON" OR CTRPORT_HGSKIP_MODE STREQUAL "DIAG")
                set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_HGSKIP)
                set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_datarefuse.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_HGSKIP)
                set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" APPEND PROPERTY OBJECT_DEPENDS
                    "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_hgskip.inc" "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_hgskip_rule.h")
                if(CTRPORT_HGSKIP_MODE STREQUAL "DIAG")
                    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_HGSKIP_DIAG)
                endif()
            endif()
        endif()
        # utburst: the vine Create's stop / play scripts' check made at build time (gmlaot.py's
        # UTF_NATIVE "bound:" operands), proven at run time through vm.c's late VM_aotBoundFn (engine/src/z_utburst.c).
        set_property(SOURCE "${ENGINE_DIR}/src/z_utburst.c" APPEND PROPERTY COMPILE_DEFINITIONS UTBURST_BOUND)
        # utring: the ring parts made without their Create's dispatch, when the part's Create is
        # the code gmlaot.py checked (UTF_NATIVE "objfn:"), proven at run time through VM_aotBoundFn.
        set_property(SOURCE "${ENGINE_DIR}/src/z_utring.c" APPEND PROPERTY COMPILE_DEFINITIONS UTRING_BOUND)
        set_property(SOURCE "${ENGINE_DIR}/src/vm.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_room_draw.c"
            "${CMAKE_CURRENT_SOURCE_DIR}/source/z_writerfront.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_WRITERFRONT)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_writerfront.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_DODGEFRONT)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_smalltext.c"
            "${CMAKE_CURRENT_SOURCE_DIR}/source/z_writerfront.c" "${ENGINE_DIR}/src/cli/state_hash.c"
            APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_TEXTSHIP)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY OBJECT_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_smooth_writer.inc" "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_smooth_writer.h")
        if(CTRPORT_WRITERFRONT_MODE STREQUAL "FALLBACK")
            set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_writerfront.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_WRITERFRONT_FALLBACK)
        elseif(CTRPORT_WRITERFRONT_MODE STREQUAL "COUNT")
            set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_writerfront.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_WRITERFRONT_COUNT)
        endif()
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_writerfront.c" APPEND PROPERTY COMPILE_OPTIONS
            "-Os;-fno-tree-switch-conversion;-fno-jump-tables")
        # letterdraw glyph-pair memo: stCarry's glyph metrics kept in one heap block
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_smalltext.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_LDMEMO)
        # letterdraw plan variants: bcPlanFor keeps a writer's plan per first-glyph offset
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_smalltext.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_LDPLAN)
    endif()
else()
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_room_draw.c")
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_writerfront.c")
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_stripfront.c")
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_strnum.c")
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_room_array.c")
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_textcase.c")
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_writerfirst.c")
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_bulletsplit.c")
endif()
# utorder: UNDERTALE only; its wraps and options are further down.
if(NOT CTRPORT_GAME STREQUAL "undertale")
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_utorder.c")
endif()
if(CTRPORT_GAME STREQUAL "undertale")
    # Introduce the new RomFS dependency only after the original libctru inputs have been extracted. Otherwise
    # the driver's references to utf.o reorder existing library code even though the driver itself is late.
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_romfs.c")
    add_library(benchromfs_mount STATIC "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_romfs.c")
    target_compile_definitions(benchromfs_mount PRIVATE $<TARGET_PROPERTY:ctrport,COMPILE_DEFINITIONS>)
    target_include_directories(benchromfs_mount PRIVATE $<TARGET_PROPERTY:ctrport,INCLUDE_DIRECTORIES>)
    target_compile_options(benchromfs_mount PRIVATE $<TARGET_PROPERTY:ctrport,COMPILE_OPTIONS>)
endif()
# swkbd (UNDERTALE only, Policy E): Mettaton's essay opens the software keyboard (source/z_swkbd.c). Like the RomFS
# mount above it is a library linked after libctru's original members, so the keyboard applet's members join the link
# last and every library section that was already there keeps its place (its new sections are late: late_reserve.ld).
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_swkbd.c")
# The phase plan (source/z_phaseplan.c) is DELTARUNE only (on UNDERTALE it gained about
# nothing for 4.9 KB of late code); UNDERTALE doesn't build it.
if(CTRPORT_GAME STREQUAL "undertale")
    list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_phaseplan.c")
endif()
if(CTRPORT_GAME STREQUAL "undertale")
    add_library(swkbd_late STATIC "${CMAKE_CURRENT_SOURCE_DIR}/source/z_swkbd.c")
    target_compile_definitions(swkbd_late PRIVATE $<TARGET_PROPERTY:ctrport,COMPILE_DEFINITIONS>)
    target_include_directories(swkbd_late PRIVATE $<TARGET_PROPERTY:ctrport,INCLUDE_DIRECTORIES>)
    target_compile_options(swkbd_late PRIVATE $<TARGET_PROPERTY:ctrport,COMPILE_OPTIONS>
        -fno-builtin -fno-tree-switch-conversion -fno-jump-tables)
endif()
# Keep ctr_memory_lock.c next to ctr_memory.c in sorted source order.
# Its code is in the late reserve; its two TLS bytes fit the alignment
# gap before the next TLS object. Full ELF layout is gated.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_argui.c")
list(APPEND PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_argui.c")
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_benchfid_window.c")
list(APPEND PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_benchfid_window.c")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_benchfid_window.c"
    PROPERTIES COMPILE_OPTIONS "-fno-builtin;-fno-jump-tables;-fno-tree-switch-conversion")


# The renderer's vertex shaders (the plain one, the one for batches that
# sample several textures, the one for palette shaders' texture pairs, and
# the one for textures sampled by target position), assembled with picasso
# and linked in as data (render2d_shader_shbin.h).
ctr_add_shader_library(render2d_shader "${CMAKE_CURRENT_SOURCE_DIR}/source/shaders/render2d.v.pica"
                       "${CMAKE_CURRENT_SOURCE_DIR}/source/shaders/render2d_multi.v.pica"
                       "${CMAKE_CURRENT_SOURCE_DIR}/source/shaders/render2d_pair.v.pica"
                       "${CMAKE_CURRENT_SOURCE_DIR}/source/shaders/render2d_texgen.v.pica")
dkp_add_embedded_binary_library(render2d_shader_data render2d_shader)

# The performance test's scenes for this game (bench/<game>.txt), then the battle sweep's battles
# (bench/sweep_<game>.txt, which may include the scenes), packaged in the romfs in the same byte order. Coverage
# additions (bench/coverage_<game>.txt) are a second RomFS file, bench-supplement.txt (below).
set(BENCH_SCENE_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/bench/${GAME_DIR_NAME}.txt" "${CMAKE_CURRENT_SOURCE_DIR}/bench/sweep_${GAME_DIR_NAME}.txt")
set(COVERAGE_SCENE_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/bench/coverage_${GAME_DIR_NAME}.txt")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${BENCH_SCENE_SOURCES} "${COVERAGE_SCENE_SOURCE}")
# The three scripts are private: the source export leaves them out (manifest-ut.txt, manifest-dr.txt), so a source
# archive builds both lists empty. A published prebuilt arm is built from a checkout, which has them, so the publish
# word packs both lists empty too: the download carries no scene scripts and its source archive rebuilds its RomFS
# byte for byte (romfs_formats.py refuses a non-empty list; srcexport). Lab builds keep the scenes; the
# code is the same either way. build.sh gives publish its own build
# directory (-publish), so the lab twin's packages stay beside it. romfs.py --empty checks the pair again when it packs,
# after every writer below.
if(CTRPORT_PUBLISH)
    if(NOT CTRPORT_RELEASE_SOURCE_URL)
        message(FATAL_ERROR "publish is the published download's build: it needs CTRPORT_RELEASE_SOURCE_URL")
    endif()
    if(NOT CTRPORT_GAME STREQUAL "undertale")
        message(FATAL_ERROR "publish is UNDERTALE's only: the release RomFS gate describes UNDERTALE's files alone, "
                            "so a DELTARUNE publish arm could not be checked")
    endif()
    # The diagnostic words that add scenes to the supplement can't ship in a publish arm: gameend and dimlightdiag.
    # m0b, the third writer below, leaves its probes arm's scenes out of a publish arm (the release-layout reset).
    if(CTRPORT_LET_GAME_END)
        message(FATAL_ERROR "publish packs empty scene lists; gameend (CTRPORT_LET_GAME_END) adds its check's scene "
                            "to bench-supplement.txt, so the two can't be built together")
    endif()
    if(CTRPORT_DIMLIGHT_DIAG)
        message(FATAL_ERROR "publish packs empty scene lists; dimlightdiag (CTRPORT_DIMLIGHT_DIAG) adds its scenes "
                            "to bench-supplement.txt, so the two can't be built together")
    endif()
    set(BENCH_SCENE_SOURCES "")
    set(COVERAGE_SCENE_SOURCE "")
endif()
set(BENCH_SCENE_TEXT "")
foreach(source ${BENCH_SCENE_SOURCES})
    if(EXISTS "${source}")
        file(READ "${source}" text)
        string(APPEND BENCH_SCENE_TEXT "${text}\n")
    endif()
endforeach()
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/bench_scenes.txt.new" "${BENCH_SCENE_TEXT}")
configure_file("${CMAKE_CURRENT_BINARY_DIR}/bench_scenes.txt.new" "${CMAKE_CURRENT_BINARY_DIR}/bench_scenes.txt" COPYONLY)
set(CTRPORT_ROMFS_DIR "${CMAKE_CURRENT_BINARY_DIR}/romfs")
file(MAKE_DIRECTORY "${CTRPORT_ROMFS_DIR}")
configure_file("${CMAKE_CURRENT_BINARY_DIR}/bench_scenes.txt" "${CTRPORT_ROMFS_DIR}/bench_scenes.txt" COPYONLY)

# Coverage additions are an optional RomFS file next to bench_scenes.txt, never extra resident
# scene constants; the loader keeps the primary list's IDs.
if(EXISTS "${COVERAGE_SCENE_SOURCE}")
    configure_file("${COVERAGE_SCENE_SOURCE}" "${CTRPORT_ROMFS_DIR}/bench-supplement.txt" COPYONLY)
else()
    file(WRITE "${CTRPORT_ROMFS_DIR}/bench-supplement.txt" "")
endif()
set(COVERAGE_ROMFS_FILE "${CTRPORT_ROMFS_DIR}/bench-supplement.txt")
# The fight gallery's groups (bench/fightgal_undertale.txt), in its build alone.
set(FIGHTGAL_ROMFS_FILES "")
if(CTRPORT_FIGHTGAL)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/bench/fightgal_undertale.txt")
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/bench/fightgal_undertale.txt" "${CTRPORT_ROMFS_DIR}/fightgal.txt" COPYONLY)
    set(FIGHTGAL_ROMFS_FILES "${CTRPORT_ROMFS_DIR}/fightgal.txt")
endif()
# UNDERTALE's console prompts (btnprompt): the 3DS button glyphs, our own art (assets/btnprompt_glyphs.txt).
set(BTNPROMPT_ROMFS_FILES "")
if(CTRPORT_GAME STREQUAL "undertale")
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/assets/btnprompt_glyphs.txt" "${CTRPORT_ROMFS_DIR}/btnprompt_glyphs.txt" COPYONLY)
    set(BTNPROMPT_ROMFS_FILES "${CTRPORT_ROMFS_DIR}/btnprompt_glyphs.txt")
endif()
# The loading screens' art (loadscreen and packscreen, source/z_loadscreen.c): both games' first time setup line,
# and DELTARUNE's loading text and Chapter 3's dog, cut from the player's own files when the game is built (build.sh
# runs tools/aot/loadscreen_art.py); never in the repository. Without the file the loading screen is a bar alone.
set(CTRPORT_LOADSCREEN_ART "" CACHE FILEPATH "loadscreen.bin for the RomFS (build.sh makes it)")
set(LOADSCREEN_ROMFS_FILES "")
if(CTRPORT_LOADSCREEN_ART AND EXISTS "${CTRPORT_LOADSCREEN_ART}")
    configure_file("${CTRPORT_LOADSCREEN_ART}" "${CTRPORT_ROMFS_DIR}/loadscreen.bin" COPYONLY)
    set(LOADSCREEN_ROMFS_FILES "${CTRPORT_ROMFS_DIR}/loadscreen.bin")
else()
    file(REMOVE "${CTRPORT_ROMFS_DIR}/loadscreen.bin")
endif()

# Private opaque-run initializer. The public declaration keeps its original object,
# alignment, section and size, so this adds no runtime symbol or loader work.
set(CTRPORT_PIXGRID_RUNS "" CACHE FILEPATH "Private pixgrid_runs.inc from tools/aot/pixgrid.py")
if(CTRPORT_GAME STREQUAL "undertale")
    if(NOT CTRPORT_PIXGRID_RUNS OR NOT EXISTS "${CTRPORT_PIXGRID_RUNS}")
        message(FATAL_ERROR "Battle-grid runs missing: use build.sh with data=<your UNDERTALE folder>")
    endif()
    configure_file("${CTRPORT_PIXGRID_RUNS}" "${CTRPORT_BUILD_ID_DIR}/pixgrid_runs.inc" COPYONLY)
    get_filename_component(CTRPORT_PROMPT_INPUT_DIR "${CTRPORT_PIXGRID_RUNS}" DIRECTORY)
    foreach(prompt_input btnprompt_guards.inc btnprompt_fallback.c)
        if(NOT EXISTS "${CTRPORT_PROMPT_INPUT_DIR}/${prompt_input}")
            message(FATAL_ERROR "Private prompt table missing: use build.sh with data=<your UNDERTALE folder>")
        endif()
        configure_file("${CTRPORT_PROMPT_INPUT_DIR}/${prompt_input}" "${CTRPORT_BUILD_ID_DIR}/${prompt_input}" COPYONLY)
    endforeach()
    # UNDERTALE Old's covered-star key (tools/aot/dskip.py), included by runner.c's utkDrawRoom tail.
    if(NOT EXISTS "${CTRPORT_PROMPT_INPUT_DIR}/dskip_key.inc")
        message(FATAL_ERROR "Covered-star key missing: use build.sh with data=<your UNDERTALE folder>")
    endif()
    configure_file("${CTRPORT_PROMPT_INPUT_DIR}/dskip_key.inc" "${CTRPORT_BUILD_ID_DIR}/dskip_key.inc" COPYONLY)
    # UNDERTALE Old's border-self objects (tools/aot/borderrun.py), included by engine/src/z_borderrun.c.
    if(NOT EXISTS "${CTRPORT_PROMPT_INPUT_DIR}/borderrun_objects.inc")
        message(FATAL_ERROR "Border run list missing: use build.sh with data=<your UNDERTALE folder>")
    endif()
    configure_file("${CTRPORT_PROMPT_INPUT_DIR}/borderrun_objects.inc" "${CTRPORT_BUILD_ID_DIR}/borderrun_objects.inc" COPYONLY)
    # The Ruins Froggit's 3DS Mode hint's guards (tools/aot/froghint.py), included by source/z_froghint.c.
    if(NOT EXISTS "${CTRPORT_PROMPT_INPUT_DIR}/froghint_guards.inc")
        message(FATAL_ERROR "Froggit hint guards missing: use build.sh with data=<your UNDERTALE folder>")
    endif()
    configure_file("${CTRPORT_PROMPT_INPUT_DIR}/froghint_guards.inc" "${CTRPORT_BUILD_ID_DIR}/froghint_guards.inc" COPYONLY)
endif()

# Deep frame skip's Draw classes for this game (bench/drawskip_<game>.txt), as drawskip_txt.h.
set(DRAWSKIP_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/bench/drawskip_${GAME_DIR_NAME}.txt")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${DRAWSKIP_SOURCE}")
configure_file("${DRAWSKIP_SOURCE}" "${CMAKE_CURRENT_BINARY_DIR}/drawskip.txt" COPYONLY)
dkp_add_embedded_binary_library(drawskip_data "${CMAKE_CURRENT_BINARY_DIR}/drawskip.txt")

list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_legal_romfs.c")
# The test-only counter probe (CTRPORT_ASG_PROBE, below) is compiled only in its own build.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_asgprobe.c")
# The test-only renderer table chain check (CTRPORT_VTCHAIN_CHECK, below) only in its own build.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_vtchain.c")
# The test-only half-resolution census and art (CTRPORT_HALF_CENSUS, CTRPORT_HALFART, below) only in their own builds.
list(REMOVE_ITEM PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_halfcensus.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_halfart.c")
add_library(relprep_romfs STATIC "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_legal_romfs.c")
target_compile_options(relprep_romfs PRIVATE -Wall -Wextra)
# Defer the new reference until the original libctru archive pass has completed.
# Otherwise RomFS extracts the already-linked UTF helpers earlier and moves them.
set(RELPREP_ROMFS_ARCHIVE "${CMAKE_CURRENT_BINARY_DIR}/${CMAKE_STATIC_LIBRARY_PREFIX}relprep_romfs${CMAKE_STATIC_LIBRARY_SUFFIX}")
set(CMAKE_C_STANDARD_LIBRARIES "${CMAKE_C_STANDARD_LIBRARIES} \"${RELPREP_ROMFS_ARCHIVE}\" -lctru")
add_executable(ctrport ${PLATFORM_SOURCES} ${ENGINE_SOURCES} ${VENDOR_SOURCES}
    "${ENGINE_DIR}/src/data_win_slots_3ds.c" "cold/ctr_readback.c" "cold/ctr_log_rotation.c")
release_require_ndebug(ctrport)
add_dependencies(ctrport relprep_romfs)
set_property(TARGET ctrport APPEND PROPERTY LINK_DEPENDS "${RELPREP_ROMFS_ARCHIVE}")
# origdust: monster dust's wide pixels. The generated code's calls of the dust maker's native Draw come to
# z_utkill_vapor.c's wide branch first, which passes every other call on.
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=Utkill_vaporDraw)
endif()
# source/ctr_legal.c: the legal viewer, opened from the paused settings menu's Legal notices item (its options page,
# source/ctr_screens.c, wraps CtrMenu_open and CtrMenu_update).
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_legal.c"
    PROPERTIES COMPILE_OPTIONS "-fno-jump-tables;-fno-tree-switch-conversion;-fno-builtin")
set_target_properties(ctrport PROPERTIES OUTPUT_NAME "${GAME_DIR_NAME}-3ds")
add_dependencies(ctrport ctrport_build_id)
# pacealign (UNDERTALE only, above): the renderer's two calls that end a frame in the pacer go to the cut's wrappers.
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrPacer_frameBegun,--wrap=CtrPacer_frameEnded)
endif()
# The renderer finds coverage runs with clz (towerNextRun) and does not call libgcc's __ctzdi2. It stays
# linked so the code after it keeps its addresses: the late text is 4 KiB set-phase sensitive.
if(GAME_WAD_DEFINE STREQUAL "ENABLE_WAD17" AND CTRPORT_TARGET STREQUAL "n3ds")
    target_link_options(ctrport PRIVATE -Wl,--undefined=__ctzdi2)
endif()

option(CTRPORT_PLAY "Compile declared Split play changes (Old witness late RX shortfall: Steam 7940 B, GOG 4900 B)" OFF)
option(CTRPORT_PROFILE "Compile in the GML script profiler" OFF)
option(CTRPORT_DIMLIGHT_DIAG "Dimlight sandbox/overlay/fault/optical diagnostic (never release)" OFF)
if(NOT CTRPORT_PLAIN_S)
# DELTARUNE only (UNDERTALE links plain-S only, which needs none of this reserve and per-unit placement configuration).
# Late sections and their fixed reserves (late_reserve.ld says why and how features use them). ld only finds 3dsx.ld's
# sections for that script's INSERTs when the script comes first, and the toolchain's -specs=3dsx.specs names 3dsx.ld
# first. The link therefore uses a copy of devkitARM's 3dsx.specs that names late_reserve.ld ahead of it. The specs
# hold native paths: gcc and ld are Windows programs even when CMake runs in MSYS2.
set(CTRPORT_LATE_LD_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/late_reserve.ld")
set(CTRPORT_LATE_LD "${CMAKE_CURRENT_BINARY_DIR}/late_reserve.ld")
file(READ "${CTRPORT_LATE_LD_SOURCE}" CTRPORT_LATE_LD_TEXT)
if(CTRPORT_PROFILE OR CTRPORT_REACH_GATE OR CTRPORT_HEAP_PROFILE OR CTRPORT_FREEWINS
   OR NOT CMAKE_BUILD_TYPE STREQUAL "Release")
    # Resolve this before ld reads the script: DEFINED with a later --defsym
    # in 3dsx.specs' link command can still select the Release default. DELTARUNE New's release already has 0x4000
    # (below), so its measurement builds keep one page more.
    # Heap, segment-timer and development configurations also add diagnostics;
    # keep those in the existing test reserve rather than the release reserve.
    if(CTRPORT_TARGET STREQUAL "n3ds")
        string(REPLACE "/* TEST_RODATA_RESERVE */ 0x2000" "0x5000"
               CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
    endif()
    string(REPLACE "/* TEST_RODATA_RESERVE */ 0x2000" "0x4000"
           CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
endif()
# DELTARUNE: two more 4 KiB pages of late code, 0x32000 (on Old
# bggrid and crispart did not fit in the 3223 B left; on New crispart did not fit in the 4491 B left after bggrid,
# so both get pages). Only DELTARUNE's .rodata, .data and .bss move, by whole pages; UNDERTALE keeps 0x30000.
# Later: DELTARUNE Old 3DS two more pages, 0x34000 (crispart needs 6168 B of
# late code and 971 B were left); DELTARUNE New 3DS one more page, 0x33000 (123 B would be left after crispart, and
# the DELTARUNE effects need New late code). Only that target's .rodata, .data and .bss move, by whole pages.
# Then flowergpu: DELTARUNE New 3DS two more pages, 0x35000
# (flowergpu needs 7984 B more late code; 3864 B were left, so 0x34000 still misses by 23 B), and one more
# page of late constants, 0x3000 (2 B would be left). Only that target's .rodata, .data and .bss move.
# Later: DELTARUNE Old two more pages, 0x36000; DELTARUNE New four, 0x39000
# (pacer 2328 B, oomport about 2 KB, the room-load swap 2768 B, dlgvid 1264 B, flowergpu 3720 B on New,
# and New has room for more code of its own). Only that target's .rodata, .data and .bss move.
# Later: DELTARUNE Old two more pages, 0x38000; DELTARUNE New two,
# 0x3B000 (the SD folder move 3460 B on both, packscreen's first time setup 4997 B on both, flowergpu's
# decoration runs 4536 B on New; Old had 646 B left before these, New 6710 B). Only that target's
# .rodata, .data and .bss move, by whole pages.
# Then one more page on each: DELTARUNE Old 0x39000, New 0x3C000, for the runtime RomFS
# name fix and the options menu and boot log fixes (1944 B on both; Old was 1557 B short, New 37 B).
# Only that target's .rodata, .data and .bss move, by one page.
# Later: five more pages on each, DELTARUNE Old 0x3E000, New
# 0x41000. With smartcut, rosalina, the tile loop, the phase plan and the pacer spool, Old was 7,589 B
# and New 7,269 B over; screenshot (shots) builds use about 5.7 KB more; then utstall (1,190 B), flowergpu's
# hook (1,821 B, New) and one spare page. Only that target's .rodata, .data and .bss move, by whole pages.
# Later: DELTARUNE Old one more page, 0x3F000 (8,979 B were left, and
# 3,299 B in shots builds: one spare page). DELTARUNE New ten more, 0x4B000, for the code that all goes there:
# 9,299 B were left (3,635 B in shots); drresid uses about 13.2 KB, the room preload 0x3000, then
# drresid's Flowery code and knightnew, and one spare page. Only that target's .rodata, .data and .bss move.
# Later: DELTARUNE Old one more page, 0x40000, for gamedir (the game folder's
# listing and settings.ini's worker save: 8,652 B there, its constants in late text since DELTARUNE Old had 505 B of
# late constants left), 1,165 B over at 0x3F000; 2,931 B left. 4 KiB less heap on that target only.
# Then two more pages, 0x42000: legalui's Legal and Credits pages (3,566 B) did not fit in
# the 2,931 B left (the link failed), and the credits fix brings 1,444 B more; one spare page. Only DELTARUNE Old's
# .rodata, .data and .bss move, by two pages (8 KiB less heap on that target only).
# Later: DELTARUNE Old one more page, 0x43000. 844 B were left, and the
# pacer's game_screen fix and fpsbox, both built for every target, take about 840 B of it. Only DELTARUNE Old's
# .rodata, .data and .bss move, by one page (Old L1 set mapping unchanged).
# DELTARUNE New three more pages, 0x4E000. The late text had 19,376 B left
# and the features to come need 24,753 B: hitches' room preload 12,917, titanthrash 2,745, flowend
# 2,206, knightnew's pool 2,048 and GPU work 1,288, perf-titan's markers <= 2,048, perf-knight 901, drsweep's
# list read 348 and credcap 252. Two pages cover them (2,815 B left); the third is the spare page (shots builds use
# about 5.7 KB more). Only DELTARUNE New's .rodata, .data and .bss move, by three pages (memory is plentiful on New).
# DELTARUNE New four more pages, 0x52000. The late text
# had 6,307 B left; knightgpu needs 1,476 and perf-flowery about 10,132
# (an estimate), so three pages cover them and the fourth is the spare page. Late rodata (2,459 B left) is
# unchanged: knightgpu uses none. Only DELTARUNE New's .rodata, .data and .bss move, by four pages (linear -16 KB).
# DELTARUNE New two more pages, 0x54000. The late text had 5,336 B and then
# 3,160 B left; knightgpu's cover-cull needs 5,296 B of it (+240 B late rodata, 4,312 B late bss) beside flowerhw,
# the pinwheel and the pacer. Text does not move; only DELTARUNE New's .rodata, .data, .bss and TLS move, by
# two pages (linear -8 KB).
# DELTARUNE New five more pages, 0x59000, sized once for several features:
# titancpu 5,024 B and pacer gbot's veneer move 80 B, then knightgpu 5,744 B (+ up to 62 B of
# phase pads), fpsbox DR ~1,576 B, titancpu's second part +448 B, pacer 5,104 B, titan75's climb pre-read
# 4,096 B (ceiling) and knightgpu kolp ~1,424 B, against 7,735 B left: about 4.6 KB spare after all of them.
# Late rodata keeps its page (2,386 B left; knightgpu +294, pacer +826 and titan75 +256 leave ~1,010 B). Whole pages,
# so text and the 4 KiB set phase do not move; only DELTARUNE New's .rodata, .data, .bss and TLS move, by five pages
# (linear -20 KB).
# Then one more late-constants page, 0x4000: about 950 B would be left after knightgpu, pacer and titan75, with
# kolp's constants unpriced. Only DELTARUNE New's .data, .bss and TLS move, by one whole page (linear -4 KB).
# DELTARUNE New three more pages, 0x5C000. The late text had
# 7,828 B left against 14,730 B of pending features: gsfix 2,439, flowerhw lever 294, the no-move dspe port ~4,108,
# titancpu sharebuf 4,976, pacer 2,912 and repacka 1. Two pages cover them (~1,290 B left); the third is the
# spare page. Text and the 4 KiB set phase do not move; only DELTARUNE New's .rodata, .data, .bss and TLS move, by three
# whole pages (linear -12 KB).
# DELTARUNE New two more pages, 0x5E000. The late text had
# 9,336 B left against 12,224 B of pending features: knightgpu trim 2,608, titancpu 2,580, flowerhw entry
# ~1,044, pacer 5,992 and repacka 320; with 1,759 more for repacka and ~600 more for titancpu about 2.6 KB
# are left. Late constants keep their page (~3.5 KB left after them). Text and the 4 KiB set phase do not move; only
# DELTARUNE New's .rodata, .data, .bss and TLS move, by two whole pages (linear -8 KB).
# DELTARUNE Old one more page, 0x44000. dofl2
# (1,599 B on both DELTARUNE targets) left 104 B, and repacka's padded part needs 256 B (measured on Old 3DS:
# DR Old Flowery worst frames 13-70 ms lower). Text and the 4 KiB set phase do not move; only DELTARUNE Old's
# .rodata, .data, .bss and TLS move, by one whole page. DR Old's linear memory is at its 32 MB cap, so the 4 KiB
# comes off the heap (.3dsx 25,536 -> 25,532 KB; installed 80 MB CIA about 39,880 -> 39,876 KB).
# DELTARUNE New four more pages, 0x62000, reserved ahead of their users: 4,464 B were left, against
# 5,016 B for weirdshd when it is on (its own page folds into
# these), flowerhw palpre (palfast + palpre) 7,040 B, flowerhw vrgen 320 B and flowerhw afill ~3.5-4.5 KB (an
# estimate): about 4-5 KB are left after all of them. Late constants keep their page. Text and the 4 KiB set phase
# do not move; only DELTARUNE New's .rodata, .data, .bss and TLS move, by four whole pages (linear -16 KB).
# menusound: DELTARUNE Old one more page, 0x45000. The menu's hold,
# the ">" rows and the counter's corner are 592 B on every target, and it had 307 B left: 284 B over, the link fails. Text and
# the 4 KiB set phase do not move; only DELTARUNE Old's .rodata, .data, .bss and TLS move, by one whole page, and the 4 KiB comes
# off the heap, as linear is at its cap. 3,811 B left. UNDERTALE and DELTARUNE New are untouched.
# Vertex ring: one more late-text page per DELTARUNE model. The ring stack left 473 B on
# Old and 649 B on New. Read-only and writable segments move by one page, with text addresses and set phase fixed.
# drroom: one sized step instead of a page per feature. DELTARUNE Old six more late-text pages, 0x4C000,
# and one more late-constants page, 0x3000; DELTARUNE New five more late-text pages, 0x68000. Before this step
# the release (URL, openh264=off) left Old 1,979 B of late text and 670 B of late constants, New 3,947 B and
# 3,997 B; the DELTARUNE code this makes room for (4,987 B, 1,836 B and the linkSend allowance of 64 B)
# takes 6,887 B, and at least 16 KiB stays free after it: Old 19,668 B, New 17,540 B. Late data keeps its page (Old
# 2,107 B, New 2,399 B left). Text and the 4 KiB set phase do not move; only that target's .rodata, .data, .bss and
# TLS move, by whole pages. DR Old's linear is at its cap, so its 28 KiB come off the heap.
# These values include the vertex-ring page (one late-text page per DELTARUNE model), so
# they sit 0x7000 (plus the constants page) Old and 0x6000 New above the previous 0x45000 / 0x62000.
# bubblecheck test builds (CTRPORT_BUBBLE_CHECK, never Release): four more pages for the checker, which is late code
# with the rest of z_smalltext.c. Added ahead of the game's own value below, which then replaces the placeholder.
if(CTRPORT_BUBBLE_CHECK)
    string(REPLACE "/* LATE_TEXT_RESERVE */ 0x30000" "0x4000 + /* LATE_TEXT_RESERVE */ 0x30000"
           CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
endif()
if(CTRPORT_TARGET STREQUAL "o3ds")
    string(REPLACE "/* LATE_TEXT_RESERVE */ 0x30000" "0x4C000"
           CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
    string(REPLACE "/* TEST_RODATA_RESERVE */ 0x2000" "0x3000"
           CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
else()
    string(REPLACE "/* LATE_TEXT_RESERVE */ 0x30000" "0x68000"
           CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
    string(REPLACE "/* TEST_RODATA_RESERVE */ 0x2000" "0x4000"
           CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
endif()
# freebytes: DELTARUNE compiles collision_gm14_dr.c in collision_gm14.c's place
# (GameMaker 1.4's collision rules never apply to bytecode 17). Its two small functions take the start of the old
# block; a pad then ends the block 0x3000 bytes (three 4 KiB pages) before its old end, which was collision_gm14.c's
# 15,308 bytes (.text.late.colflip_gm14 0x3a98 plus its two RValue copies) after the block's 8-byte alignment. Every
# later late function moves by exactly -0x3000, so the instruction-cache sets of all of them stay the same. The pad
# would be negative, and the link fail, if the new code ever outgrew the kept 3,020 bytes. The late constants that
# were collision_gm14.c's are kept (KEEP: nothing references them now), so no late constant moves.
if(CTRPORT_GAME STREQUAL "deltarune")
    string(FIND "${CTRPORT_LATE_LD_TEXT}" "    *(.text.late.colflip_gm14)
" g3_at)
    if(g3_at LESS 0)
        message(FATAL_ERROR "freebytes G3: late_reserve.ld has no line *(.text.late.colflip_gm14)")
    endif()
    string(REPLACE "    *(.text.late.colflip_gm14)
" "    __colflip14_dr_start = ABSOLUTE(.);
    *(.text.late.colflip_gm14)
" CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
    string(FIND "${CTRPORT_LATE_LD_TEXT}" "    *collision_gm14.o(.text .text.*)
" g3_at)
    if(g3_at LESS 0)
        message(FATAL_ERROR "freebytes G3: late_reserve.ld has no line *collision_gm14.o(.text .text.*)")
    endif()
    string(REPLACE "    *collision_gm14.o(.text .text.*)
" "    __colflip14_dr_pad = ABSOLUTE(.);
    . += __colflip14_dr_start + ((0 - __colflip14_dr_start) & 7) + 15308 - 0x3000 - __colflip14_dr_pad;
" CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
    string(FIND "${CTRPORT_LATE_LD_TEXT}" "    *(.rodata.late.colflip_gm14)
" g3_at)
    if(g3_at LESS 0)
        message(FATAL_ERROR "freebytes G3: late_reserve.ld has no line *(.rodata.late.colflip_gm14)")
    endif()
    string(REPLACE "    *(.rodata.late.colflip_gm14)
" "    KEEP(*(.rodata.late.colflip_gm14))
" CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
endif()
# relprep move: the Legal page's code and constants go last in late text
# and late constants, since their size follows the release source URL (the builder's release profile). The pads left
# in their old places keep everything after them on its earlier cache-line phase: each anchor is the address
# mod 32 that followed relprep's code (text) and its constants (rodata) in the Steam release link of this game
# and model before the move. The pad is 0-31 B, computed by ld from it.
if(CTRPORT_TARGET STREQUAL "o3ds")
    set(ctrport_relprep_phase 12 24)
else()
    set(ctrport_relprep_phase 12 20)
endif()
list(GET ctrport_relprep_phase 0 ctrport_relprep_text_phase)
list(GET ctrport_relprep_phase 1 ctrport_relprep_rodata_phase)
foreach(kind TEXT RODATA)
    string(TOLOWER "${kind}" kind_lower)
    string(FIND "${CTRPORT_LATE_LD_TEXT}" "/* RELPREP_${kind}_PHASE */ 0" relprep_at)
    if(relprep_at LESS 0)
        message(FATAL_ERROR "relprep: late_reserve.ld has no RELPREP_${kind}_PHASE anchor")
    endif()
    string(REPLACE "/* RELPREP_${kind}_PHASE */ 0" "${ctrport_relprep_${kind_lower}_phase}"
           CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
endforeach()
# Phase pads after UNDERTALE's late groups. DELTARUNE has none of these groups:
# each anchor is the pad's own start, a 0 B pad. The bootlog anchor is the address mod 32 after bootlog's constants
# (DR Old 8, DR New 28), so later late code keeps its phase.
foreach(pad smalltext utfaot utflames utfhelix statehash itemfront evguard pacerflt flowhitch postkick
        smalltextro aotlate utsfx utlava utoldreg cheaplevers asgborder aotlhelp aotlgen utlhelp)
    set(ctrport_${pad}_text_phase __${pad}_text_gap_start)
endforeach()
if(CTRPORT_TARGET STREQUAL "o3ds")
    set(ctrport_bootlog_text_phase 8)
else()
    set(ctrport_bootlog_text_phase 28)
endif()
# knightgpu FC rev 2 pads: rev 2 grows SY and FC on DELTARUNE New. After SY:
# the earlier release address mod 32 of CtrMemory_vramAllocFit, 0x3458c8 (8), FC's own proven phase.
# After FC: that of flowerhw tshare tsStep0 before SY + FC came in, 0x3456b4 (20), so tshare and
# every late function after it keep their 32 B phase. Elsewhere, and with FC off, each anchor is the pad's own start, a
# 0 B pad.
if(CTRPORT_GAME STREQUAL "deltarune" AND CTRPORT_TARGET STREQUAL "n3ds"
   AND NOT (DEFINED CTRPORT_KNIGHTGPU_FRAGCOPY AND NOT CTRPORT_KNIGHTGPU_FRAGCOPY))
    set(ctrport_kgsy_text_phase 8)
    set(ctrport_kgfc_text_phase 20)
else()
    set(ctrport_kgsy_text_phase __kgsy_text_gap_start)
    set(ctrport_kgfc_text_phase __kgfc_text_gap_start)
endif()
foreach(pad SMALLTEXT UTFAOT UTFLAMES UTFHELIX STATEHASH BOOTLOG ITEMFRONT EVGUARD PACERFLT FLOWHITCH POSTKICK
            SMALLTEXTRO AOTLATE UTSFX UTLAVA UTOLDREG CHEAPLEVERS ASGBORDER AOTLHELP AOTLGEN UTLHELP KGSY KGFC)
    string(TOLOWER "${pad}" pad_lower)
    string(FIND "${CTRPORT_LATE_LD_TEXT}" "/* ${pad}_TEXT_PHASE */ 0" pad_at)
    if(pad_at LESS 0)
        message(FATAL_ERROR "phase pads: late_reserve.ld has no ${pad}_TEXT_PHASE anchor")
    endif()
    string(REPLACE "/* ${pad}_TEXT_PHASE */ 0" "${ctrport_${pad_lower}_text_phase}"
           CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
endforeach()
# freebytes: the H1 holes of late_reserve.ld are UNDERTALE's; on DELTARUNE each H1 pad anchors
# at its own start, a 0 B pad.
foreach(pad loadtime coverage rend utstall bxreview relprep utloop)
    set(ctrport_h1${pad}_text_phase __h1${pad}_text_gap_start)
endforeach()
foreach(pad LOADTIME COVERAGE REND UTSTALL BXREVIEW RELPREP UTLOOP)
    string(TOLOWER "${pad}" pad_lower)
    string(FIND "${CTRPORT_LATE_LD_TEXT}" "/* H1${pad}_TEXT_PHASE */ 0" pad_at)
    if(pad_at LESS 0)
        message(FATAL_ERROR "freebytes H1: late_reserve.ld has no H1${pad}_TEXT_PHASE anchor")
    endif()
    string(REPLACE "/* H1${pad}_TEXT_PHASE */ 0" "${ctrport_h1${pad_lower}_text_phase}"
           CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
endforeach()
# relprep's RELPREP_ROMFS_<kind> placeholders stay empty: DELTARUNE links libctru's RomFS driver at its own addresses.
foreach(kind text rodata data bss)
    string(REPLACE "/* RELPREP_ROMFS_${kind} */" "" CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
endforeach()
# The spike recorder's playtest builds only: two more 4 KiB pages of late code on top of the target's
# reserve, for its 4.8 KB (UNDERTALE Old had 572 B left, New 2036 B). Text keeps its addresses;
# .rodata, .data and .bss move by two whole pages in those builds alone. Release builds never see this.
if(CTRPORT_SPIKEREC)
    string(REPLACE "__late_text_limit = ALIGN(__late_text_start, 0x1000) +" "__late_text_limit = ALIGN(__late_text_start, 0x1000) + 0x2000 +"
           CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
endif()
# frametrace's test builds only: the same two pages for its code and constants (z_frametrace.c). Text
# keeps its addresses; .rodata, .data and .bss move by whole pages in those builds alone.
if(CTRPORT_FRAMETRACE)
    string(REPLACE "__late_text_limit = ALIGN(__late_text_start, 0x1000) +" "__late_text_limit = ALIGN(__late_text_start, 0x1000) + 0x2000 +"
           CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
endif()
# The Titan CPU recorder (titandiag builds only): two more 4 KiB pages of late code for its own. Never a
# release; .rodata, .data and .bss move by two pages in those builds alone.
if(CTRPORT_TITANDIAG)
    string(REPLACE "__late_text_limit = ALIGN(__late_text_start, 0x1000) +" "__late_text_limit = ALIGN(__late_text_start, 0x1000) + 0x2000 +"
           CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
endif()
# Screenshot (shots) builds on Old 3DS, both games: one more 4 KiB page of
# late code. Shots builds keep test code release builds leave out, and UNDERTALE Old had 2,984 B left and DELTARUNE
# Old 1,807 B there, less than the Legal and Credits pages' 3.5 KB. Lab and test builds only: release builds, their
# layout and heap are unchanged; in shots builds .rodata, .data and .bss move by one page.
# New 3DS too: UNDERTALE New had 1,449 B of late code left and its shots build no
# longer linked. Still shots builds only, never a release.
if(CTRPORT_PLAYER_SHOTS)
    string(REPLACE "__late_text_limit = ALIGN(__late_text_start, 0x1000) +" "__late_text_limit = ALIGN(__late_text_start, 0x1000) + 0x1000 +"
           CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
endif()
# Playtest shots builds (drawpath playtest shots: the scanout trace on the draw path playtest), lab captures only and
# never a release or a package in a player's hands: one more 4 KiB page (the shots link
# ran 425 B past; the playtest build itself keeps 4,927 B). CTRPORT_PLAY_TEST is the command line's cache value here.
if(CTRPORT_PLAYER_SHOTS AND CTRPORT_PLAY_TEST)
    string(REPLACE "__late_text_limit = ALIGN(__late_text_start, 0x1000) +" "__late_text_limit = ALIGN(__late_text_start, 0x1000) + 0x1000 +"
           CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
endif()
# Touch tests without the draw path or m0b reserve space for the post-camera areas (late-order.json): Old 0x4000,
# New 0x2000. Touch tests with the draw path or m0b use their build family's reserve above instead. These are
# test links only (build.sh refuses touchtest with a release URL). Text keeps its addresses, but .rodata, .data
# and .bss move up in these test links.
if(CTRPORT_TOUCH_TEST AND NOT CTRPORT_DRAWPATH AND NOT CTRPORT_M0B)
    if(CTRPORT_TARGET STREQUAL "o3ds")
        set(ctrport_touch_pages 0x4000)
    else()
        set(ctrport_touch_pages 0x2000)
    endif()
    string(REPLACE "__late_text_limit = ALIGN(__late_text_start, 0x1000) +"
           "__late_text_limit = ALIGN(__late_text_start, 0x1000) + ${ctrport_touch_pages} +"
           CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
endif()
# DELTARUNE Old, every build: one more 4 KiB page of late code. DELTARUNE Old had
# 860 B left there, and the overlay reads (z_overlayread.c: a save that is there is never
# read as missing, both games) need 2,079 B. Its .rodata, .data and .bss move by one page and its
# heap is 4 KB smaller. UNDERTALE and DELTARUNE New are unchanged.
if(CTRPORT_GAME STREQUAL "deltarune" AND CTRPORT_TARGET STREQUAL "o3ds")
    string(REPLACE "__late_text_limit = ALIGN(__late_text_start, 0x1000) +" "__late_text_limit = ALIGN(__late_text_start, 0x1000) + 0x1000 +"
           CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
endif()
# battletouch: libctru's hidTouchRead goes to late code in UNDERTALE only, where battletouch first links it. DELTARUNE
# keeps it where it is (Old's hot-text pin keeps it linked in the library tail, which must not move).
if(CTRPORT_GAME STREQUAL "deltarune")
    string(FIND "${CTRPORT_LATE_LD_TEXT}" "    *libctru.a:hid.o(.text.hidTouchRead)
" battletouch_at)
    if(battletouch_at LESS 0)
        message(FATAL_ERROR "battletouch: late_reserve.ld has no line *libctru.a:hid.o(.text.hidTouchRead)")
    endif()
    string(REPLACE "    *libctru.a:hid.o(.text.hidTouchRead)
" "" CTRPORT_LATE_LD_TEXT "${CTRPORT_LATE_LD_TEXT}")
endif()
file(WRITE "${CTRPORT_LATE_LD}.new" "${CTRPORT_LATE_LD_TEXT}")
configure_file("${CTRPORT_LATE_LD}.new" "${CTRPORT_LATE_LD}" COPYONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CTRPORT_LATE_LD_SOURCE}")
endif()
set(CTRPORT_SPECS "${CMAKE_CURRENT_BINARY_DIR}/ctrport-3dsx.specs")
get_filename_component(CTRPORT_DKA_BIN "${CMAKE_C_COMPILER}" DIRECTORY)
set(CTRPORT_3DSX_SPECS "${CTRPORT_DKA_BIN}/../arm-none-eabi/lib/3dsx.specs")
if(NOT EXISTS "${CTRPORT_3DSX_SPECS}")
    message(FATAL_ERROR "late_reserve.ld: no 3dsx.specs at ${CTRPORT_3DSX_SPECS}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CTRPORT_3DSX_SPECS}")
find_program(CTRPORT_CYGPATH cygpath)
mark_as_advanced(CTRPORT_CYGPATH)
function(ctrport_native_path out path)
    # GCC expands specs after shell quoting is gone. All generated linker inputs live beside the link
    # command: relative names avoid embedding a player's home/work path in GCC's specs language.
    file(RELATIVE_PATH path "${CMAKE_CURRENT_BINARY_DIR}" "${path}")
    if(path MATCHES "[ %]")
        message(FATAL_ERROR "late_reserve.ld: a specs file can't name '${path}' (space or %)")
    endif()
    set(${out} "${path}" PARENT_SCOPE)
endfunction()
ctrport_native_path(CTRPORT_SPECS_NATIVE "${CTRPORT_SPECS}")
file(READ "${CTRPORT_3DSX_SPECS}" CTRPORT_SPECS_TEXT)
if(CTRPORT_PLAIN_S)
    include("${CMAKE_CURRENT_SOURCE_DIR}/plain_s.cmake")
    set(CTRPORT_SDK_3DSX_LD "${CTRPORT_DKA_BIN}/../arm-none-eabi/lib/3dsx.ld")
    set(CTRPORT_PLAIN_LD "${CMAKE_CURRENT_BINARY_DIR}/plain-s.ld")
    ctrport_plain_s_linker("${CTRPORT_SDK_3DSX_LD}" "${CTRPORT_PLAIN_LD}" "${CTRPORT_DRAWCHECK}")
    string(REPLACE "-T 3dsx.ld%s" "-T plain-s.ld" CTRPORT_SPECS_NEW "${CTRPORT_SPECS_TEXT}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CTRPORT_SDK_3DSX_LD}")
    set_property(TARGET ctrport APPEND PROPERTY LINK_DEPENDS "${CTRPORT_PLAIN_LD}")
    message(STATUS "UNDERTALE link: plain S (SDK 3dsx.ld with semantic input families)")
else()
    ctrport_native_path(CTRPORT_LATE_LD_NATIVE "${CTRPORT_LATE_LD}")
    string(REPLACE "-T 3dsx.ld%s" "-T ${CTRPORT_LATE_LD_NATIVE} -T 3dsx.ld%s" CTRPORT_SPECS_NEW "${CTRPORT_SPECS_TEXT}")
    set_property(TARGET ctrport APPEND PROPERTY LINK_DEPENDS "${CTRPORT_LATE_LD}")
endif()
if(CTRPORT_SPECS_NEW STREQUAL CTRPORT_SPECS_TEXT)
    message(FATAL_ERROR "Unexpected ${CTRPORT_3DSX_SPECS}: no '-T 3dsx.ld%s' to replace")
endif()
if(CTRPORT_PLAIN_S)
    # No AAC extent padding or placement wrappers; the decoder still omits AAC.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_audio_decoder.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_NO_AAC)
endif()
# (The specs file is written after the options below: the hot-text alignment pad may add a script to it.)
string(REPLACE "-specs=3dsx.specs" "-specs=${CTRPORT_SPECS_NATIVE}" CTRPORT_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS}")
if(CTRPORT_EXE_LINKER_FLAGS STREQUAL CMAKE_EXE_LINKER_FLAGS)
    message(FATAL_ERROR "late_reserve.ld: CMAKE_EXE_LINKER_FLAGS has no -specs=3dsx.specs to replace")
endif()
set(CMAKE_EXE_LINKER_FLAGS "${CTRPORT_EXE_LINKER_FLAGS}")
set_property(TARGET ctrport APPEND PROPERTY LINK_DEPENDS "${CTRPORT_SPECS}")

target_include_directories(ctrport PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/source"
    "${CTRPORT_BUILD_ID_DIR}"
    "${ENGINE_DIR}/src"
    "${ENGINE_DIR}/src/image"
    "${ENGINE_DIR}/src/video"
)
target_include_directories(ctrport SYSTEM PRIVATE
    "${ENGINE_DIR}/vendor/stb/ds"
    "${ENGINE_DIR}/vendor/stb/vorbis"
    "${ENGINE_DIR}/vendor/stb/image"
    "${ENGINE_DIR}/vendor/md5"
    "${ENGINE_DIR}/vendor/base64"
    "${ENGINE_DIR}/vendor/sha1"
    "${ENGINE_DIR}/vendor/miniz"
    "${ENGINE_DIR}/vendor/bzip2"
    "${CMAKE_CURRENT_SOURCE_DIR}/vendor/pvaac/src"
)

target_compile_definitions(ctrport PRIVATE
    PLATFORM_3DS
    ${GAME_WAD_DEFINE}
    ${GAME_DEFINES}
    ${TARGET_DEFINE}
    MINIZ_NO_ARCHIVE_APIS
    MINIZ_NO_STDIO
    CTRPORT_GAME_TITLE="${GAME_TITLE}"
    CTRPORT_GAME_DIR="sdmc:/3ds/${GAME_DIR_NAME}-3ds"
)

target_compile_options(ctrport PRIVATE
    -Wall -Wextra -Wvla
    # devkitARM defines int32_t as long, so the engine's %d formats all warn.
    -Wno-format
    -ffast-math -fno-finite-math-only
    -fomit-frame-pointer
)
# Paths in the build are relative to the repository: __FILE__ (safeMalloc, require*) and the debug information name
# "./engine/src/vm.c" rather than the checkout's absolute path. A build then comes out byte-identical in every
# checkout, and the compiler cache (tools/buildcache) can share objects between them.
# -DCTRPORT_FILE_PREFIX_MAP=OFF keeps the absolute paths.
option(CTRPORT_FILE_PREFIX_MAP "Build with repo-relative paths in __FILE__ and the debug information" ON)
if(CTRPORT_FILE_PREFIX_MAP)
    get_filename_component(CTRPORT_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
    target_compile_options(ctrport PRIVATE "-ffile-prefix-map=${CTRPORT_REPO_ROOT}=.")
    # relprep_romfs (ctr_legal_romfs.c) is its own library and doesn't inherit ctrport's options; without the map its
    # debug information kept the checkout's absolute path, so ELFs of one commit built in two folders differed
    # (loaded bytes and the 3dsx were equal).
    target_compile_options(relprep_romfs PRIVATE "-ffile-prefix-map=${CTRPORT_REPO_ROOT}=.")
endif()

# Music is decoded with Tremor (integer Vorbis) when the portlibs are installed:
#   pacman -S 3ds-libvorbisidec 3ds-libogg
# Builds the VM with the GML script profiler compiled in. It only runs when
# profile.txt exists in the game folder, but the hooks cost a little even then,
# so release builds leave it out.
set(CTRPORT_DEBUG_RECORD_FAIL_AFTER "" CACHE STRING "Diagnostic: fail recorded-surface growth after this many operations (empty: off)")
if(NOT CTRPORT_DEBUG_RECORD_FAIL_AFTER STREQUAL "")
    if(NOT CTRPORT_DEBUG_RECORD_FAIL_AFTER MATCHES "^(0|[1-9][0-9]*)$" OR CTRPORT_DEBUG_RECORD_FAIL_AFTER GREATER 32767)
        message(FATAL_ERROR "CTRPORT_DEBUG_RECORD_FAIL_AFTER must be an operation count from 0 through 32767")
    endif()
    target_compile_definitions(ctrport PRIVATE "CTRPORT_DEBUG_RECORD_FAIL_AFTER=${CTRPORT_DEBUG_RECORD_FAIL_AFTER}")
endif()
# A performance test that reaches game_end lets the game close (build.sh gameend), to test the exit path; a test
# otherwise ends the scene there. 0 in every other build, where the code is unchanged.
option(CTRPORT_LET_GAME_END "Let game_end close the game during a performance test" OFF)
if(CTRPORT_LET_GAME_END)
    target_compile_definitions(ctrport PRIVATE CTRPORT_LET_GAME_END=1)
    # Its check's scene (bench/gameend_<game>.txt) follows the coverage scenes in the RomFS supplement.
    set(GAMEEND_SCENE_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/bench/gameend_${GAME_DIR_NAME}.txt")
    if(EXISTS "${GAMEEND_SCENE_SOURCE}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${GAMEEND_SCENE_SOURCE}")
        file(READ "${COVERAGE_SCENE_SOURCE}" coverage_text)
        file(READ "${GAMEEND_SCENE_SOURCE}" gameend_text)
        file(WRITE "${COVERAGE_ROMFS_FILE}" "${coverage_text}
${gameend_text}")
    endif()
else()
    target_compile_definitions(ctrport PRIVATE CTRPORT_LET_GAME_END=0)
endif()
option(CTRPORT_SLOT_DIAGNOSTICS "Log per-room dynamic sprite/TPAG slot lifetimes and heap layout" OFF)
if(CTRPORT_SLOT_DIAGNOSTICS)
    target_compile_definitions(ctrport PRIVATE CTRPORT_SLOT_DIAGNOSTICS)
endif()
# Diagnostic: the state hash dumps every variable's hash at this frame (diag/ctr_state_dump.c sets
# STATE_HASH_DUMP_FRAME before main). Empty: off.
set(CTRPORT_STATE_DUMP_FRAME "" CACHE STRING "State hash: dump every variable's hash at this frame (diagnostic)")
if(NOT CTRPORT_STATE_DUMP_FRAME STREQUAL "")
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_state_dump.c")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_state_dump.c" PROPERTIES
        COMPILE_DEFINITIONS "CTRPORT_STATE_DUMP_FRAME=${CTRPORT_STATE_DUMP_FRAME}")
endif()
# Diagnostic: the other-screen text fit and the dialogue draws left on the game screen, one
# log line per run of frames (platform/3ds/diag/ctr_textfit.inc, included at ctr_renderer.c's end). build.sh textfit
# only, never a release; off, the renderer's preprocessed text keeps its tokens and line numbers.
option(CTRPORT_TEXTFIT_LOG "Log the other-screen text fit (diagnostic, build.sh textfit)" OFF)
if(CTRPORT_TEXTFIT_LOG)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CTRPORT_TEXTFIT_LOG)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_textfit.inc")
endif()
# Diagnostic: a per-bank VRAM census at the bench's own VRAM samples (platform/3ds/diag/
# ctr_vram_census.c). Only ctr_benchmark.c's vramSpaceFree calls are renamed to it, so it samples where "vram min"
# comes from.
option(CTRPORT_VRAM_CENSUS "Per-bank VRAM free and largest gap at the bench's samples (diagnostic)" OFF)
if(CTRPORT_VRAM_CENSUS)
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_vram_census.c")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_benchmark.c" APPEND PROPERTY COMPILE_DEFINITIONS
        vramSpaceFree=CtrVramCensus_benchFree)
    # layout's transition test driver (settings.ini layout_ops) and its records of targets and largest gaps.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_layout.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CTRPORT_LAYOUT_TEST)
endif()
# Test build (build.sh's word `drawcheck`): every GPU command list goes by way of the draw check's
# recorder (platform/3ds/diag/ctr_drawcheck.c; GX_ProcessCommandList wrapped at the link, its one caller being
# ctr_gpu_queue.c's C3D_FrameSplit), which writes the words of the frames drawcheck.txt asks for. UNDERTALE only.
option(CTRPORT_DRAWCHECK "Record the GPU's command words for the draw check (test builds)" OFF)
if(CTRPORT_DRAWCHECK)
    if(NOT CTRPORT_GAME STREQUAL "undertale")
        message(FATAL_ERROR "CTRPORT_DRAWCHECK (drawcheck) is an UNDERTALE test build")
    endif()
    if(CTRPORT_RELEASE_SOURCE_URL)
        message(FATAL_ERROR "CTRPORT_DRAWCHECK (drawcheck) is a test build and never a release (no CTRPORT_RELEASE_SOURCE_URL)")
    endif()
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_drawcheck.c")
    # logInfo: the lines that say a frame leaves the draw path for the existing route (ctr_drawcheck.c, "Why a frame left
    # the draw path"). C3D_FrameBufTransfer: a recorded frame's screen transfers (PRES), and the GX commands queued
    # after its last list, written before them. gxCmdQueueClear: a queue begun again, seen before it is, so that a late
    # read noted in it is kept (ctr_drawcheck.c __wrap_gxCmdQueueClear).
    # --build-id: the id a recording names (the late constants' __dc_build_id, placed above).
    target_link_options(ctrport PRIVATE -Wl,--wrap=GX_ProcessCommandList -Wl,--wrap=logInfo -Wl,--wrap=C3D_FrameBufTransfer
                        -Wl,--wrap=gxCmdQueueClear -Wl,--build-id=sha1)
    # For the hooks that the draw path's backend calls under it (ctr_drawpath.inc: CtrDrawcheck_beginDraw, _piece, _endDraw).
    target_compile_definitions(ctrport PRIVATE CTRPORT_DRAWCHECK)
endif()
# Lab measurement (build.sh's word `flushcut`): one binary for both arms of the whole-heap flush A/B.
# `--ini flushcut=N` (diag/ctr_flushcut.c): bit 0 flushes each command list by range (GX_CMDLIST_FLUSH) and skips
# C3D_FrameEnd's whole-heap GSPGPU_FlushDataCache (ctr_gpu_queue.c's FLUSHCUT_* macros); bit 1 skips releaseReady's
# LCD register read on the frame-end path; N / 256 sets the app's core-1 time limit (a measurement arm, re-applied and
# logged whenever the game sets it again: the APT_SetAppCpuTimeLimit wrap). With bit 0 each new linear block is flushed
# once when allocated (ctr_memory.c's FLUSHCUT_NEW_LINEAR). Every GSP flush, register read and command-queue trigger is
# timed by caller and by its phase on the kernel's 2 ms core-1 round. A console row carries the arm in
# compose_m0b_fastrow (bit 536870912 = 3, bit 1073741824 = limit 30%), its 16 --ini being taken. UNDERTALE with drawpath
# only: the key is read at battlesplit's --ini link and the draw path's settings.ini link. Those are lever1's two wrap
# points too: with lever1 its wraps stay, and their next-link calls in ctr_renderer.c (ctr_lever1.inc) are renamed to
# flushcut's two links, which go on to the real ones (diag/ctr_flushcut.c FC_LINK_*).
option(CTRPORT_FLUSHCUT "Lab: compare whole-heap flushing and measure GSP call timing" OFF)
if(CTRPORT_FLUSHCUT)
    if(CTRPORT_RELEASE_SOURCE_URL)
        message(FATAL_ERROR "CTRPORT_FLUSHCUT (flushcut) is a lab build and never a release (no CTRPORT_RELEASE_SOURCE_URL)")
    endif()
    if(NOT CTRPORT_GAME STREQUAL "undertale" OR NOT CTRPORT_DRAWPATH)
        message(FATAL_ERROR "CTRPORT_FLUSHCUT (flushcut) is UNDERTALE with drawpath (the key's links)")
    endif()
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_flushcut.c")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gpu_queue.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_memory.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_FLUSHCUT)
    # CTRPORT_LEVER1 is declared further down (an option, default OFF); build.sh gives it on the command line.
    if(CTRPORT_LEVER1)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_flushcut.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_LEVER1)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS
            "__real_CtrArgui_chainOverrideBattlesplit=CtrFlushcut_chainOverrideBattlesplit"
            "__real_CtrDrawpath_ini=CtrFlushcut_drawpathIni")
    endif()
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=GSPGPU_FlushDataCache,--wrap=GSPGPU_ReadHWRegs,--wrap=GSPGPU_TriggerCmdReqQueue
        -Wl,--wrap=CtrArgui_chainOverrideBattlesplit,--wrap=CtrDrawpath_ini,--wrap=APT_SetAppCpuTimeLimit)
endif()
# The release implementation of flushcut's bits 0 and 1 (build.sh's word listflush):
# each command list is flushed by range as GSP takes it and C3D_FrameEnd's whole-heap flush is
# gone; each new linear block is flushed once, a linear render target when made, and CtrBlank_copyShown invalidates
# first. No timing, no arm, and nothing in place: ctr_gpu_queue.c and ctr_memory.c keep the default's code size, their
# FLUSHCUT_* macros only change call targets, and the --wrap of CtrGpu_renderTargetAnywhere adds the target's flush;
# all new code is source/ctr_listflush.c's late text (in-place hunks broke DELTARUNE Old's hot pins).
# Bit 1: releaseReady's LCD read is skipped at the frame end through its call target, and the wrap of
# CtrGpu_logShownWrites says so every [pace] window. The Wide exit: the wrap of
# gfxSetWide invalidates the top framebuffer as leaveWideMode leaves Wide, before it reads it. The proof:
# tools/analysis/test_gpu_cache_writers.py.
# OFF by default. Never with the GPU kick (DELTARUNE New drops GX_CMDLIST_FLUSH
# and keeps its own heap flushes; the source's #error holds it too) or with the lab word.
option(CTRPORT_LISTFLUSH "Flush each GPU command list by range instead of the whole heap at frame end" OFF)
if(CTRPORT_LISTFLUSH)
    if(CTRPORT_FLUSHCUT)
        message(FATAL_ERROR "CTRPORT_LISTFLUSH and CTRPORT_FLUSHCUT (its lab form) are the same change: build one")
    endif()
    if(CTRPORT_GAME STREQUAL "deltarune" AND CTRPORT_TARGET STREQUAL "n3ds" AND CTRPORT_GPU_KICK)
        message(FATAL_ERROR "CTRPORT_LISTFLUSH can't go with the GPU kick (DELTARUNE New): give gpukick=off")
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gpu_queue.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_memory.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_LISTFLUSH)
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_listflush.c")
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=CtrGpu_logShownWrites,--wrap=gfxSetWide,--wrap=CtrGpu_renderTargetAnywhere)
endif()
# Diagnostic: records what the DSP mixes and every channel start/stop (platform/3ds/diag/ctr_audio_capture.c).
# ctr_audio_system.c gets a forced include that routes its NDSP channel calls there; its source is unchanged.
option(CTRPORT_AUDIO_CAPTURE "Record the DSP mix and channel events to the SD card (diagnostic)" OFF)
if(CTRPORT_AUDIO_CAPTURE)
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_audio_capture.c")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_audio_system.c" PROPERTIES
        COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_audio_capture_wrap.h")
    # menusound's probe in ctr_audio_capture.c: every menu sound; its presses (audiocap-menu.txt): benchhid, below.
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrAudio_menuSound)
    if(DEFINED ENV{CTRPORT_MENUSOUND_PROBE}) # console rows have no audiocap-menu.txt: the same three numbers at the build
        target_compile_definitions(ctrport PRIVATE CTRPORT_MENUSOUND_PROBE="$ENV{CTRPORT_MENUSOUND_PROBE}")
    endif()
endif()
# Diagnostic: logs an FNV-1a hash of every stream's queued PCM (ctr_audio_system.c), to compare builds sample for sample.
option(CTRPORT_AUDIO_PCM_HASH "Log a hash of every stream's PCM (diagnostic)" OFF)
if(CTRPORT_AUDIO_PCM_HASH)
    target_compile_definitions(ctrport PRIVATE CTR_AUDIO_PCM_HASH)
endif()
option(CTRPORT_LOADAUDIO_CONTROL "Matched loadaudio observer without spare first-buffer preparation (pcmhash only)" OFF)
if(CTRPORT_LOADAUDIO_CONTROL)
    if(NOT CTRPORT_GAME STREQUAL "undertale" OR NOT CTRPORT_AUDIO_PCM_HASH)
        message(FATAL_ERROR "loadaudio control is an UNDERTALE pcmhash diagnostic only")
    endif()
    target_compile_definitions(ctrport PRIVATE CTRPORT_LOADAUDIO_CONTROL)
endif()
option(CTRPORT_ADPCM_PROBE "Compare native DSP-ADPCM against its PCM reference before audio startup" OFF)
option(CTRPORT_ADPCM_SFX "Prototype compressed SFX through the existing PCM feeder" OFF)
option(CTRPORT_ADPCM_MUSIC "Prototype native DSP music with explicit Vorbis fallback" OFF)
option(CTRPORT_ADPCM_TEST_UNKNOWN_MTIME "TEST ONLY: accept unknown timestamps on a detected emulator" OFF)
# UNDERTALE's exact-dual-mono sound effects as DSP-ADPCM, checked by content at audio startup.
option(CTRPORT_ADPCM_SFXPACK "UNDERTALE mono sound effects as DSP-ADPCM from adpcm-sfx.dtsp" OFF)
if(CTRPORT_ADPCM_SFXPACK)
    if(NOT CTRPORT_GAME STREQUAL "undertale" OR CTRPORT_ADPCM_MUSIC OR CTRPORT_ADPCM_SFX OR CTRPORT_ADPCM_PROBE)
        message(FATAL_ERROR "adpcmpack is UNDERTALE only and owns the audio factory wrapper alone")
    endif()
    target_compile_definitions(ctrport PRIVATE CTRPORT_ADPCM_SFXPACK)
    target_link_options(ctrport PRIVATE "-Wl,--wrap=CtrAudioSystem_create")
endif()
set(PUBLISH_SFX_ROMFS_FILE "")
if(CTRPORT_STOREPACK_BOOT)
    set_property(SOURCE source/main.c source/ctr_texture_pack.c source/ctr_bench_io.c
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_STOREPACK_BOOT)
endif()
if(CTRPORT_PUBLISH_SFX_PACK)
    if(NOT CTRPORT_ADPCM_SFXPACK OR NOT CTRPORT_GAME STREQUAL "undertale" OR
       NOT CTRPORT_TARGET STREQUAL "o3ds" OR NOT EXISTS "${CTRPORT_PUBLISH_SFX_PACK}")
        message(FATAL_ERROR "The verified sound pack requires an Old UNDERTALE build with adpcmpack")
    endif()
    set(PUBLISH_SFX_ROMFS_FILE "${CTRPORT_ROMFS_DIR}/adpcm-sfx.dtsp")
    configure_file("${CTRPORT_PUBLISH_SFX_PACK}" "${PUBLISH_SFX_ROMFS_FILE}" COPYONLY)
    set_property(SOURCE source/ctr_audio_system.c APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_ADPCM_PACK_ROMFS_REQUIRED)
elseif(CTRPORT_PUBLISH AND CTRPORT_TARGET STREQUAL "o3ds")
    message(FATAL_ERROR "Publishing Old UNDERTALE requires a verified sound pack")
else()
    file(REMOVE "${CTRPORT_ROMFS_DIR}/adpcm-sfx.dtsp")
endif()
# TEST ONLY (build word adpcmfault): one linear allocation of the sound feeder or the pack fails (1 tail, 2 seam,
# 3 piece pool, 4 a voice's ring), to prove no compressed payload reaches a raw DSP queue.
set(CTRPORT_ADPCM_FAULT "0" CACHE STRING "TEST ONLY: the feeder/pack allocation that fails (0 none)")
if(NOT CTRPORT_ADPCM_FAULT STREQUAL "0")
    if(NOT CTRPORT_ADPCM_SFXPACK OR NOT CTRPORT_ADPCM_FAULT MATCHES "^[1-4]$")
        message(FATAL_ERROR "adpcmfault needs adpcmpack and one of tail, seam, pool, ring")
    endif()
    target_compile_definitions(ctrport PRIVATE CTRPORT_ADPCM_FAULT=${CTRPORT_ADPCM_FAULT})
endif()
if(CTRPORT_ADPCM_TEST_UNKNOWN_MTIME)
    if(NOT CTRPORT_ADPCM_MUSIC)
        message(FATAL_ERROR "adpcmtestmtime requires the adpcmmusic measurement build")
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_adpcm_store.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_audio_system.c" APPEND PROPERTY
        COMPILE_DEFINITIONS CTRPORT_ADPCM_TEST_UNKNOWN_MTIME=1)
endif()
if(CTRPORT_ADPCM_MUSIC)
    if(CTRPORT_ADPCM_PROBE OR CTRPORT_ADPCM_SFX)
        message(FATAL_ERROR "adpcmmusic owns a separate audio factory wrapper")
    endif()
    target_compile_definitions(ctrport PRIVATE CTRPORT_ADPCM_MUSIC)
    target_link_options(ctrport PRIVATE "-Wl,--wrap=CtrAudioSystem_create")
endif()
if(CTRPORT_ADPCM_SFX)
    if(CTRPORT_ADPCM_PROBE)
        message(FATAL_ERROR "adpcmsfx and adpcmprobe own separate audio factory wrappers")
    endif()
    target_compile_definitions(ctrport PRIVATE CTRPORT_ADPCM_SFX)
    target_link_options(ctrport PRIVATE "-Wl,--wrap=CtrAudioSystem_create")
endif()
if(CTRPORT_ADPCM_PROBE)
    if(NOT CTRPORT_GAME STREQUAL "undertale" OR NOT CMAKE_BUILD_TYPE STREQUAL "Release" OR CTRPORT_PROFILE)
        message(FATAL_ERROR "adpcmprobe is an unprofiled UNDERTALE Release diagnostic")
    endif()
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_adpcm_probe.c")
    target_link_options(ctrport PRIVATE "-Wl,--wrap=CtrAudioSystem_create")
endif()
option(CTRPORT_AUDIO_METRICS "Attribute audio decoder allocations and decode ticks (diagnostic)" OFF)
if(CTRPORT_AUDIO_METRICS)
    if(NOT CMAKE_BUILD_TYPE STREQUAL "Release" OR CTRPORT_PROFILE)
        message(FATAL_ERROR "audiometrics retains Release allocator slots; use an unprofiled Release build")
    endif()
    if(CTRPORT_HEAP_PROFILE)
        message(FATAL_ERROR "audiometrics and heap use different allocator hooks")
    endif()
    target_compile_definitions(ctrport PRIVATE CTRPORT_AUDIO_METRICS)
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=_malloc_r -Wl,--wrap=_calloc_r -Wl,--wrap=_realloc_r
        -Wl,--wrap=CtrDecoder_openFile -Wl,--wrap=CtrDecoder_openMemory
        -Wl,--wrap=CtrDecoder_read -Wl,--wrap=CtrDecoder_seek -Wl,--wrap=CtrDecoder_close)
endif()
# Diagnostic (natsurf6): logs how every game surface is made, bound and drawn out (platform/3ds/diag/
# ctr_surface_census.inc, included at the end of ctr_renderer.c; main.c installs it). Release builds never have it.
option(CTRPORT_SURFACE_CENSUS "Log how every game surface is made, bound and drawn out (diagnostic)" OFF)
if(CTRPORT_SURFACE_CENSUS)
    target_compile_definitions(ctrport PRIVATE CTRPORT_SURFACE_CENSUS)
endif()
# Diagnostic: instance census and offdraw.txt's kill / hash-skip experiments (platform/3ds/diag/
# ctr_offdraw.c; main.c and engine/src/cli/state_hash.c call it). Release builds never have it.
option(CTRPORT_OFFDRAW "Instance census and off-screen kill experiments (diagnostic)" OFF)
if(CTRPORT_OFFDRAW)
    target_compile_definitions(ctrport PRIVATE CTRPORT_OFFDRAW)
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_offdraw.c")
endif()
# natsurf6: native-scale game surfaces of any even size (source/ctr_natsurf6.c, late code). Its outer vtable goes in
# after the other wrappers, from CtrRenderer_loadFlickerProbe, which main.c calls once per load (UNDERTALE), or from
# CtrBtnprompt_setDisplay, main.c's next once-per-load call (DELTARUNE, where cmdlabel wraps the probe). Surfaces whose draws may differ by a native pixel are native-scale too (step 2); the wide
# build reads other class masks from natsurf6.txt for experiments.
# CtrBtnprompt_setDisplay is wrapped once, by boxedge's line below (a symbol can be wrapped once); on DELTARUNE
# natsurf6's wrapper installs its table and then calls boxedge's (Boxedge_setDisplay), which calls the real one.
if(NOT CTRPORT_GAME STREQUAL "deltarune")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrRenderer_loadFlickerProbe)
endif()
option(CTRPORT_NATSURF6_WIDE "natsurf6: class mask, size and watch from natsurf6.txt (experiments)" OFF)
if(CTRPORT_NATSURF6_WIDE)
    target_compile_definitions(ctrport PRIVATE CTRPORT_NATSURF6_WIDE)
endif()
if(CTRPORT_PROFILE)
    # CTRPORT_RENDER_TIMING times the renderer's own CPU work for the log.
    target_compile_definitions(ctrport PRIVATE ENABLE_VM_GML_PROFILER CTRPORT_RENDER_TIMING)
endif()

# typedaot prototype only: event counters for the CPU census (CTRPORT_TYPED_CENSUS) and the per-frame step/draw
# log (CTRPORT_TYPED_FRAMELOG). Never on a merge path.
option(CTRPORT_TYPED_CENSUS "typedaot census counters (prototype)" OFF)
if(CTRPORT_TYPED_CENSUS)
    target_compile_definitions(ctrport PRIVATE CTRPORT_TYPED_CENSUS)
endif()
# spdcount (build.sh "spdcount"): per-frame [spd] counts of the speed/direction memo. Test only.
option(CTRPORT_SPDCOUNT "creddodge: per-frame speed/direction memo counts in log.txt (test builds only)" OFF)
if(CTRPORT_SPDCOUNT)
    target_compile_definitions(ctrport PRIVATE CTRPORT_SPDCOUNT)
endif()
option(CTRPORT_TYPED_FRAMELOG "typedaot: per-frame step/draw log for matched-frame A/B (prototype)" OFF)
if(CTRPORT_TYPED_FRAMELOG)
    target_compile_definitions(ctrport PRIVATE CTRPORT_TYPED_FRAMELOG)
endif()

# Typed AOT regions (tools/aot/typed.py): the generated code came from prepare.py --typed and has
# an aot_typed.c, compiled with CTRPORT_TYPED_AOT_OPTIONS below. CTRPORT_TYPED_STATS counts each region's entries,
# guard failures, hand-overs and exits for the log (the every-entry check); CTRPORT_TYPED_STRESS=<n> fails the guards
# of one region entry in n and hands over at one block start in n (a test of the fallback paths).
option(CTRPORT_TYPED_AOT "Compile the typed regions (aot_typed.c) of code from prepare.py --typed" OFF)
option(CTRPORT_TYPED_STATS "Typed AOT: count each region's entries, guard failures, hand-overs and exits" OFF)
set(CTRPORT_TYPED_STRESS "" CACHE STRING "Typed AOT: fail one region entry in n and hand over at one block in n (empty: off)")
# Each double operation in a typed region rounds once, in bytecode order, as the interpreter's handlers do: no fast math,
# no contraction (vm_aot_typed.h refuses to compile with __FAST_MATH__).
set(CTRPORT_TYPED_AOT_OPTIONS "-fno-schedule-insns;-fno-var-tracking;-fno-var-tracking-assignments;-fno-fast-math;-ffp-contract=off")
# The definitions go only on the files that read them: vm.c (aot/vm_aot_bridge.inc), main.c (the stats log) and the
# generated aot_typed.c (below and in aot/aot_modules.cmake). Everything else compiles as in a build without typed
# regions, so the compiler cache shares it.
set(CTRPORT_TYPED_DEFS "")
if(CTRPORT_TYPED_AOT)
    if(CTRPORT_TYPED_STATS)
        list(APPEND CTRPORT_TYPED_DEFS CTRPORT_TYPED_STATS)
    endif()
    if(CTRPORT_TYPED_STRESS)
        list(APPEND CTRPORT_TYPED_DEFS CTRPORT_TYPED_STRESS=${CTRPORT_TYPED_STRESS})
    endif()
    set_property(SOURCE "${ENGINE_DIR}/src/vm_aot_typed_runtime.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_TYPED_AOT ${CTRPORT_TYPED_DEFS})
    if(CTRPORT_TYPED_STATS)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_TYPED_STATS)
    endif()
elseif(CTRPORT_TYPED_STATS OR CTRPORT_TYPED_STRESS)
    message(FATAL_ERROR "CTRPORT_TYPED_STATS and CTRPORT_TYPED_STRESS need CTRPORT_TYPED_AOT (build.sh typed)")
endif()

# ctr_apt_trace.c logs the libctru and citro3d calls on the way to the HOME Menu.
target_link_options(ctrport PRIVATE
    -Wl,--wrap=GSPGPU_SaveVramSysArea,--wrap=GSPGPU_ImportDisplayCaptureInfo,--wrap=GSPGPU_ReleaseRight,--wrap=GSPGPU_AcquireRight,--wrap=gxCmdQueueWait)
# ctr_watchdog.c records which thread holds newlib's heap lock for hang reports.
target_link_options(ctrport PRIVATE -Wl,--wrap=__malloc_lock,--wrap=__malloc_unlock)
# spdmemo: z_spdmemo.c keeps the last two speed/direction results in front of the engine function.
target_link_options(ctrport PRIVATE -Wl,--wrap=Instance_computeSpeedFromComponents)
# asgstep (UNDERTALE): the runner's event run begin and per-event calls and the motion components go
# through z_asgstep.c, which calls the real ones for everything it doesn't take; only those calls' targets change.
if(CTRPORT_GAME STREQUAL "undertale" AND NOT CTRPORT_ASGSTEP_MODE STREQUAL "OFF")
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=VM_beginEventRunGuard,--wrap=VM_runEventGuarded,--wrap=Instance_computeComponentsFromSpeed
        -Wl,--wrap=Runner_finishChapterUnload,--wrap=VM_findSurfaceReaders)
endif()
# asgstep8 (UNDERTALE): the step cleanup's draw-list fast keep (runner.c's end) takes runner.o's call of
# Utdust_deferDestroyed and z_utdust.o's call of Utk_keepDrawList; only those calls' targets change. It is title-wide
# by design: every UNDERTALE room's cleanup tries it, not Asgore's alone, and it is
# exact or the real keep runs. Development builds count fast keeps and keeps per room (UTKFAST_COUNT).
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=Utdust_deferDestroyed,--wrap=Utk_keepDrawList)
    if(NOT CTRPORT_RELEASE_SOURCE_URL)
        set_property(SOURCE "${ENGINE_DIR}/src/runner.c" APPEND PROPERTY COMPILE_DEFINITIONS UTKFAST_COUNT)
    endif()
endif()
# ofpoll: ctr_open_files.c's end looks at the keepers without the lock before CtrOpenFiles_poll
# takes it, so a frame with nothing to shed never waits on a thread that holds it.
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrOpenFiles_poll)
# glyphsafe: z_glyphsafe.c draws argui's text (first-boot hint, FPS counter) only when every
# font page and tile it reads is resident.
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrFps_drawText,--wrap=CtrFpsbox_drawDigits)
# glyphfallback (UNDERTALE): z_glyphfallback.c classes a text left out for a char gspglyph's partial
# table lacks by its font page's state: one EXPECTED FALLBACK line a run while it may still load, UNEXPECTED when it
# never can; other misses stay gspglyph's UNEXPECTED count. Main's exit reports the last paint's (CtrExit_closeFilesLog).
# Exit-trail lab builds wrap that name already (z_exittrail.c, below): there z_exittrail.c's wrap calls this file's
# link, which calls the real one.
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrGspglyph_miss,--wrap=CtrGspglyph_mainTick)
    if(CTRPORT_EXITTRAIL)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_exittrail.c" APPEND PROPERTY COMPILE_DEFINITIONS
            "__real_CtrExit_closeFilesLog=CtrGlyphfallback_closeFilesLog")
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_glyphfallback.c" APPEND PROPERTY COMPILE_DEFINITIONS
            "__wrap_CtrExit_closeFilesLog=CtrGlyphfallback_closeFilesLog")
    else()
        target_link_options(ctrport PRIVATE -Wl,--wrap=CtrExit_closeFilesLog)
    endif()
endif()
# inisafe: z_inisafe.c points the builtins that change a file at stubs that drop the INI
# cache first, once VMBuiltins_registerAll has registered them.
target_link_options(ctrport PRIVATE -Wl,--wrap=VMBuiltins_registerAll)
# dndrel: z_dndrel.c points action_set_motion at a builtin that adds the motion (as
# motion_add) when the D&D Relative flag is set, once Hitbox_registerAll (UNDERTALE's last builtin registration) ends.
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=Hitbox_registerAll)
endif()
# alphabyte: the two draws other files call directly, z_smalltext.c's Smalltext_drawTexture and
# z_utkill_waver.c's CtrUtk_waverRows, reach them through ctr_renderer.c's draw alpha stubs (ABQ), as the vtable's do.
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=Smalltext_drawTexture,--wrap=CtrUtk_waverRows)
endif()
# bakkeep: z_bakkeep.c recovers a save stranded in its .bak (a failed write) before
# ctr_file_system.c's rename or delete forgets the backup, and keeps the .bak if that recovery fails.
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrSafeSave_forgetBackup)
# symkeep: z_symkeep.c gives symmetric halving's copy array (CtrRenderer.symTex) its
# whole capacity at a room change while it is empty, so a batch never draws a copy through a block that moved; where
# the array still grows, CtrArray_add draws the renderer's batches first, and the display caps link names
# the renderer.
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrRenderer_chainFontVerdictsSymverdict,--wrap=CtrArray_add,--wrap=CtrRenderer_chainCapsItemverdict)
endif()
# credfail: z_credfail.c says on the Credits page when the build has no credits to show
# (romfs:/credits.txt missing, empty or unreadable) and that B goes back, once ctr_legal.c's CtrLegalui_open drew it.
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrLegalui_open)
endif()
# sleepflush: z_sleepflush.c adds an APT hook at the first CtrFileSystem_create that
# flushes the save queue before the console sleeps or the HOME Menu opens.
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrFileSystem_create,--wrap=CtrFileSystem_destroy)
# wrapfix: z_wrapfix.c points draw_text_ext at a copy whose wrap keeps every letter of a
# word wider than the width and runs it past the width, as GameMaker 1.4 on PC does, once UtKill_registerAll (in
# VM_create's builtin chain, called from z_utflames.c) ends.
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=UtKill_registerAll)
endif()
# overlayread: z_overlayread.c gives every overlay file system whole-file readers
# that fail unless they read the whole file (ctr_file_system.c's and main.c's OverlayFileSystem_create calls).
target_link_options(ctrport PRIVATE -Wl,--wrap=OverlayFileSystem_create)
# Setup notices: the layout and the advice of a notice, with main.c and the audio unchanged.
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrNotice_first,--wrap=CtrNotice_missing)
# credclip: z_credclip.c keeps the Credits roll's rows outside its window black after
# each line ctr_legal.c draws through the menu font's painter, so lines slide in and out instead of popping.
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrOptmenu_text)
endif()
# scanout (site 2): a Game screen change presents each screen's new picture with its new format at a vblank, no refresh
# of a half-written or wrong-format buffer. The move runs from keepBottom's releaseMirrors call (the end of
# ctr_renderer.c), so no code before it changes.
# The wrapper tells keepBottom's call by its return address, so every UNDERTALE link is checked: all keepBottom's
# calls in the window, no new one, keepBottom longer than the window; the ELF is deleted otherwise.
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrTextures_releaseMirrors)
    # Also a wrap meant for one caller (CTRPORT_ONE_CALLER, set where the wrap is): no other linked object may name it.
    file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/link-objects.rsp"
        CONTENT "\"$<JOIN:$<TARGET_OBJECTS:ctrport>,\"\n\">\"\n")
    set_property(TARGET ctrport APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/check_scanout_hook.cmake")
    add_custom_command(TARGET ctrport POST_BUILD
        COMMAND "${CMAKE_COMMAND}" "-DELF=$<TARGET_FILE:ctrport>" "-DNM=${CTRPORT_DKA_BIN}/arm-none-eabi-nm"
                "-DOBJDUMP=${CTRPORT_DKA_BIN}/arm-none-eabi-objdump"
                "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" -DCALLS=3
                "-DONE_CALLER=$<TARGET_PROPERTY:ctrport,CTRPORT_ONE_CALLER>"
                "-DOBJECTS=${CMAKE_CURRENT_BINARY_DIR}/link-objects.rsp"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/check_scanout_hook.cmake"
        VERBATIM)
    # bstall's strip and fine runs: one copy of CtrBattlesplit_tallKeeps, called by
    # UNDERTALE Old's fine run wrappers and run entries, or the ELF is deleted.
    set_property(TARGET ctrport APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/check_fbrtall_keeps.cmake")
    add_custom_command(TARGET ctrport POST_BUILD
        COMMAND "${CMAKE_COMMAND}" "-DELF=$<TARGET_FILE:ctrport>" "-DNM=${CTRPORT_DKA_BIN}/arm-none-eabi-nm"
                "-DOBJDUMP=${CTRPORT_DKA_BIN}/arm-none-eabi-objdump"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/check_fbrtall_keeps.cmake"
        VERBATIM)
endif()
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_credclip.c" PROPERTIES COMPILE_OPTIONS "-Os")
# Timestamp logs from before libctru service/heap setup, retaining its r0 argument.
target_link_options(ctrport PRIVATE -Wl,--wrap=__libctru_init)
# ctr_frame_pacer.c holds citro3d's screen flips for the vblank that ends each frame's slot.
target_link_options(ctrport PRIVATE -Wl,--wrap=gfxScreenSwapBuffers)

# Opt-in pacer experiment. Observation is identical on R0 and R2+R3a arms.
# Bench results drain on every normal quit, before filesystem teardown.
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrExit_begin)
option(CTRPORT_PACER_OBSERVE "Observe benchmark presentation and cushion latency" OFF)
option(CTRPORT_PACER_R2R3A "Prototype: margin recovery and per-room cushion reactivation" OFF)
if(CTRPORT_PACER_OBSERVE OR CTRPORT_PACER_R2R3A)
    message(FATAL_ERROR "Adaptive pacer cushion retired by owner: use constant low input delay")
endif()
if(NOT (CTRPORT_GAME STREQUAL "deltarune" AND CTRPORT_TARGET STREQUAL "o3ds"))
    # The bench's held-frame lines (ctr_benchheld.inc): read at benchshownRead's flip read, reported at
    # each scene's result. The retired cushion prototype cannot wrap this path.
    # DELTARUNE Old builds link none of it (its +2 KB of late text did not fit there): that build
    # stays byte-identical but for its build id, until a DELTARUNE Old late page takes it.
    target_compile_definitions(ctrport PRIVATE CTRPORT_BENCH_HELD=1)
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrPacer_logLevels)
    if(CTRPORT_GAME STREQUAL "deltarune")
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_frame_pacer.c" APPEND PROPERTY COMPILE_DEFINITIONS
            "__real_gfxScreenSwapBuffers=CtrBenchHeld_swap")
    endif()
endif()

option(CTRPORT_BENCH_ADOPT "Old UNDERTALE benchmark adoption attribution (lab only)" OFF)
if(CTRPORT_BENCH_ADOPT)
    if(NOT CTRPORT_GAME STREQUAL "undertale" OR NOT CTRPORT_TARGET STREQUAL "o3ds" OR CTRPORT_RELEASE_SOURCE_URL)
        message(FATAL_ERROR "benchadopt requires an Old UNDERTALE measurement build")
    endif()
    foreach(source ctr_benchmark ctr_frame_pacer)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/${source}.c" APPEND PROPERTY
            COMPILE_DEFINITIONS CTRPORT_BENCH_ADOPT)
    endforeach()
endif()

# DR New tower cuts (vine_new_retain.inc): their tower CPU profile (build.sh ... towerprof),
# [tprof] lines with the tower draws' CPU time per frame. Test builds only.
option(CTRPORT_FLOWERHW_TPROF "Test-only: tower draw CPU profile (flowerhw)" OFF)
if(CTRPORT_FLOWERHW_TPROF)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_FLOWERHW_TPROF)
endif()
# Its forced branches (build.sh ... towerforce1 / towerforce2): the tower strips without coverage (1), and with every
# cut 7d draw refused as well (2), to prove towerEmit's other branches give the same pictures (vine_new_retain.inc).
set(CTRPORT_FLOWERHW_FORCE "0" CACHE STRING "Test-only: tower strips' forced branches, 0 off, 1 or 2 (flowerhw)")
if(NOT CTRPORT_FLOWERHW_FORCE STREQUAL "0")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_FLOWERHW_FORCE=${CTRPORT_FLOWERHW_FORCE})
endif()

option(CTRPORT_PACER_CSV_DIAG "Test-only sweep CSV filesystem bypass; never a release" OFF)
if(CTRPORT_PACER_CSV_DIAG)
    if(NOT GAME_DIR_NAME STREQUAL "undertale")
        message(FATAL_ERROR "pacer-csv-diag is an UNDERTALE-only diagnostic")
    endif()
    target_compile_definitions(ctrport PRIVATE CTRPORT_PACER_CSV_DIAG=1)
    target_link_options(ctrport PRIVATE -Wl,--wrap=stat,--wrap=fopen,--wrap=fputs,--wrap=fputc,--wrap=fclose)
else()
    # Log-only timing rows; unchanged benchmark/stdio bodies, late policy code.
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=CtrExitFiles_openLog,--wrap=stat,--wrap=fopen,--wrap=fputs,--wrap=fputc,--wrap=fclose
        -Wl,--wrap=fflush,--wrap=fprintf,--wrap=fwrite,--wrap=mkdir)
    if(GAME_DIR_NAME STREQUAL "deltarune" AND CTRPORT_TARGET STREQUAL "o3ds")
        # The I/O wrappers change the order of the TLS GOT entries and literals.
        # This hash size restores it.
        target_link_options(ctrport PRIVATE -Wl,--hash-size=16411)
    endif()
endif()
# benchfix: a tour room's warm-up starts after a warp frame longer than the warm-up (ctr_benchmark.c's end).
target_link_options(ctrport PRIVATE -Wl,--wrap=benchfidBeginFrame)
# benchfix: a bench's stat of chapter 1's data.win (the sweep start's chapterAvailable(1)) answers from one asked on the
# bench's first frame (ctr_benchmark.c's end; newlib's stat() is the one caller of _stat_r).
target_link_options(ctrport PRIVATE -Wl,--wrap=_stat_r)
# benchfix: the held-frame lines' gpuwait also counts CtrGpu_waitDraws (ctr_benchmark.c's end), wherever the held lines
# are built (ctr_benchheld.inc's condition: not pacer-observe, not DELTARUNE Old). Only ctr_renderer.c's one call moves.
if(NOT CTRPORT_PACER_OBSERVE AND NOT (CTRPORT_GAME STREQUAL "deltarune" AND CTRPORT_TARGET STREQUAL "o3ds"))
    target_compile_definitions(ctrport PRIVATE CTRPORT_BENCHFIX_DRAWWAIT=1)
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrGpu_waitDraws)
endif()
# benchfix probe (build.sh ... bfprobe; never a release): times the main thread's waits in a sweep (ctr_benchmark.c's
# end). Only call targets change; without the word nothing here is compiled or wrapped.
option(CTRPORT_EXITSAFE_EXTERNAL_WAITS "Lab probe supplies the wait wrappers" OFF)
if(CTRPORT_EXITSAFE_EXTERNAL_WAITS)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_argcrash.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_perfsignals.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_EXITSAFE_EXTERNAL_WAITS)
else()
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=svcSleepThread,--wrap=svcWaitSynchronization,--wrap=svcWaitSynchronizationN
        -Wl,--wrap=svcArbitrateAddress,--wrap=svcArbitrateAddressNoTimeout,--wrap=CondVar_Wait)
endif()
option(CTRPORT_BENCHFIX_PROBE "Main-thread wait probe for sweep starts (benchfix; diagnostics only)" OFF)
if(CTRPORT_BENCHFIX_PROBE)
    if(CTRPORT_SPIKEREC)
        message(FATAL_ERROR "bfprobe and spikerec both wrap FSFILE_Read")
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_benchmark.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_watchdog.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_BENCHFIX_PROBE)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_argcrash.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_EXITSAFE_BFPROBE)
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=CtrLog_beginConsole,--wrap=LightLock_Lock,--wrap=RecursiveLock_Lock,--wrap=LightEvent_Wait
        -Wl,--wrap=CondVar_Wait,--wrap=CondVar_WaitTimeout
        -Wl,--wrap=LightEvent_WaitTimeout,--wrap=FSUSER_OpenFile,--wrap=FSUSER_OpenFileDirectly
        -Wl,--wrap=FSUSER_OpenDirectory,--wrap=FSUSER_CreateDirectory,--wrap=FSUSER_DeleteFile,--wrap=FSUSER_RenameFile
        -Wl,--wrap=FSFILE_Read,--wrap=FSFILE_Write,--wrap=FSFILE_GetSize,--wrap=FSFILE_Flush,--wrap=FSFILE_Close
        -Wl,--wrap=FSDIR_Read)
endif()

# Every linear memory call, libctru's and citro3d's included, takes the lock in source/ctr_memory.c: libctru's linear
# allocator has none, and several threads use it. Linear and VRAM frees made while the GPU is busy are held back
# there until it is done with what it was running.
target_link_options(ctrport PRIVATE
    -Wl,--wrap=linearAlloc,--wrap=linearMemAlign,--wrap=linearRealloc,--wrap=linearGetSize,--wrap=linearFree,--wrap=linearSpaceFree
    -Wl,--wrap=vramAlloc,--wrap=vramAllocAt,--wrap=vramMemAlign,--wrap=vramMemAlignAt,--wrap=vramFree,--wrap=vramSpaceFree)
# pcmwait (both games): a linear allocation that fails frees the sound blocks waiting for the DSP that no channel
# reads any more and tries once more (ctr_audio_system.c's end). Wrapped, so ctr_memory_lock.c's entry keeps its code;
# only their call target changes.
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrMemory_linearAllocOnce)
# pcmwait (both games): every channel clear and reset notes the NDSP frame callback count (the DSP takes the cut a
# few frames later, and a block it may still read waits until then), and the uta callback's set/unset and ndspExit
# keep the DSP's on/off state in a flag (no check reads the audio system, which a worker can outlive). Wrapped, so
# their callers keep their code; only the call target changes.
target_link_options(ctrport PRIVATE -Wl,--wrap=ndspChnReset,--wrap=ndspChnWaveBufClear,--wrap=ndspSetCallback,--wrap=ndspExit)
# samestart (UNDERTALE; source/ctr_samestart.inc): a sound played twice in one step starts its second play on the
# first's DSP frame (the second piece's window moves by the frames it is late). Wrapped, so uta's code and every
# other caller keep their code; only the call target changes. ndspiUpdateChn (libctru's channel publication, called by
# ndspThreadMain and ndspInitialize in another object of libctru) is wrapped to run under uta's lock and be counted.
if(GAME_WAD_DEFINE STREQUAL "ENABLE_WAD16")
    target_link_options(ctrport PRIVATE -Wl,--wrap=ndspChnWaveBufAdd,--wrap=ndspiUpdateChn)
endif()
# Azahar only: every new VRAM block is touched (source/ctr_vram_touch.c, late code). Wrapped, so the allocator entries
# in source/ctr_memory_lock.c and the renderer's tile copies stay as they were.
target_link_options(ctrport PRIVATE
    -Wl,--wrap=CtrMemory_vramAllocOnce,--wrap=CtrMemory_vramAllocAtOnce,--wrap=CtrMemory_vramMemAlignOnce,--wrap=CtrMemory_vramMemAlignAtOnce
    -Wl,--wrap=CtrTextures_addMirror)
# malloc, calloc, realloc and free go through source/ctr_memory.c (the heap profiler's wrappers replace these and call
# it): when the heap can't satisfy an allocation, the texture cache drops its packed copies (game thread only), and
# then linear memory takes it. Threads free newlib's per-thread number caches when they end. newlib's own _free_r is
# wrapped too: fclose frees setvbuf's buffer, which came from malloc, with it.
target_link_options(ctrport PRIVATE -Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free,--wrap=_free_r,--wrap=threadCreate)
target_link_options(ctrport PRIVATE -Wl,--wrap=gspInit,--wrap=archiveUnmountAll)
# source/main.c: an abort after such an allocation failed anyway shows an out-of-memory screen.
target_link_options(ctrport PRIVATE -Wl,--wrap=abort)
# Keep the caller and return address through the worker fatal check. UNDERTALE also reads the save guard's clock
# before the claim (R216b4), including on the separate CtrLab_aimHost path.
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrLab_fail)
if(GAME_WAD_DEFINE STREQUAL "ENABLE_WAD16")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrLab_aimHost)
endif()
# source/memory_report.c (heapfrag): each heap layout report also gives the largest block malloc can hand out and the
# largest linear piece, and the out-of-memory screen records the top chunk at the failure; the log writer thread warms
# its number caches before it starts. Wrapped, so ctr_memory.c's code and its callers' stay as they were.
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrMemory_logHeapLayout,--wrap=CtrMemory_emergencyFree,--wrap=CtrLab_runThread)
# nativemac: data versions added after revision 1 (ctr_data_version.c's end). The one wrap of CtrDataVersion_check;
# its chain's links and their order are in source/ctr_wrap_chain.h.
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrDataVersion_check)
# utrect (UNDERTALE only): z_utrect.c registers the filled-rectangle script's builtin after VM_create's
# other registrations through this wrap, so vm.c changes only that call's target.
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=Utgap_registerAll,--wrap=VM_free)
endif()
option(CTRPORT_SUBSTRCURSOR_STATS "Print UNDERTALE snapshot hits, misses and over-cap fallbacks" OFF)
if(CTRPORT_SUBSTRCURSOR_STATS)
    if(NOT CTRPORT_GAME STREQUAL "undertale" OR CTRPORT_RELEASE_SOURCE_URL)
        message(FATAL_ERROR "CTRPORT_SUBSTRCURSOR_STATS requires an UNDERTALE diagnostic build")
    endif()
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/diag/z_substrcursor_stats.c")
    set_property(SOURCE "${ENGINE_DIR}/src/z_substrcursor.c" "${CMAKE_CURRENT_SOURCE_DIR}/diag/z_substrcursor_stats.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_SUBSTRCURSOR_STATS)
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrRenderer_logStats)
endif()
# source/z_chapterleak.c (chapterleak): the chapter switch gives back the renderer's effect textures (ctr_renderer.c's
# late tail) before the renderer goes. Wrapped, so ctr_chapters.c and main.c stay as they were.
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrChapters_unloadGame)
# source/z_itemverdict.c (smartcut): Smart smoothing's item verdicts from the build, read right after the font verdicts
# at a room change and at the options menu: the last link of the CtrRenderer_loadFontVerdicts and
# CtrRenderer_getDisplayCaps chains (source/ctr_wrap_chain.h; each is wrapped once below, per game), so z_roomload.c
# stays as it was; ctr_renderer.c gains a data table. All of it is late code, and its formats are named late constants
# (no printf folding, no switch tables in .rodata).
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_itemverdict.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
# source/z_loadscreen.c (loadscreen): the loading screens' thread follows the load through these. Wrapped, so main.c
# stays as it was. Compiled like ctr_screens.c (its strings are named arrays in the late code), and for size. It also
# heads the CtrDataVersion_check and CtrWatchdog_stop wrap chains (source/ctr_wrap_chain.h), wrapped once elsewhere.
target_link_options(ctrport PRIVATE
    -Wl,--wrap=C3D_Init,--wrap=CtrPack_setDataWinPath,--wrap=DataWin_parse
    -Wl,--wrap=CtrPackScreen_run,--wrap=VM_create,--wrap=SandboxFileSystem_create,--wrap=CtrPacer_loadStress
    -Wl,--wrap=Runner_initFirstRoom)
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_loadscreen.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
# The game screen and other screen settings (screens-port), as late code: source/ctr_screens.c and the
# late code at the ends of ctr_renderer.c, ctr_frame_pacer.c and main.c. Wrapped, so main's settings, menu, renderer and
# pacer code keeps its addresses, its magnifier compiled but no longer selectable.
target_link_options(ctrport PRIVATE
    -Wl,--wrap=CtrDisplay_load,--wrap=CtrDisplay_override,--wrap=CtrDisplay_saveEdits,--wrap=CtrMenu_open,--wrap=CtrMenu_update
    -Wl,--wrap=CtrRenderer_create,--wrap=CtrRenderer_setDisplay,--wrap=CtrRenderer_yieldBottomScreen,--wrap=CtrRenderer_leaveForExit
    -Wl,--wrap=CtrPacer_onVBlank,--wrap=C3D_FrameCounter,--wrap=gspWaitForEvent,--wrap=gspSetEventCallback,--wrap=CtrPacer_setGameScreen,--wrap=CtrPacer_frameEnding
    -Wl,--wrap=CtrDisplay_topModeName,--wrap=CtrDisplay_stereoModeName,--wrap=CtrDisplay_bottomModeName,--wrap=CtrLog_emergencyKeepLink)
# The options menu holds every sound while it is open (menupause), as late code at the
# end of source/ctr_audio_system.c: the menu's open wrap above calls CtrLegal_close first (its only caller outside
# ctr_legal.c), and every close goes through CtrMenu_close. Wrapped, so main's and the menu's code keep their addresses.
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrLegal_close,--wrap=CtrMenu_close)
# A held key on the Legal and Credits pages keeps repeating past 255 frames,
# through a wrap at ctr_legal.c's end (.text_legalheld), so CtrLegalui_update keeps its size.
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrLegalui_update)
# The game folder's names from one listing, settings.ini read once and written once (gamedir):
# source/z_gamedir.c, a layer over the card's device that main()'s first call (CtrOpenFiles_track, wrapped) installs
# over ctr_open_files' own; CtrLog_openFile, wrapped, logs what the listing found. A missing name in the game folder
# is answered without the card, which took about 200-400 ms a lookup on the Old test consoles; settings.ini's writes
# go to a copy in memory that a worker thread writes once, crash-safe, after they go quiet. All late code
# (late_reserve.ld), compiled for size like z_sdmigrate.c.
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrOpenFiles_track,--wrap=CtrLog_openFile)
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_gamedir.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
# Backlights the app powered off come back on for HOME, sleep, closing and the exit (menupause),
# as late code at the end of source/ctr_screens.c: every power-off and power-on is wrapped to keep which
# screens are dark, and gfxExit to switch them on as the app leaves.
target_link_options(ctrport PRIVATE -Wl,--wrap=GSPLCD_PowerOffBacklight,--wrap=GSPLCD_PowerOnBacklight,--wrap=gfxExit)
# Shared fatal-exit fix: invalidate the software painter before libctru closes
# graphics. Preserve the existing backlight wrapper and redirect its one call.
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_screens.c" APPEND PROPERTY
    COMPILE_DEFINITIONS "__real_gfxExit=CtrFatalGfx_exit")
# Luma3DS's Rosalina menu with the other screen Off: source/ctr_rosalina.c, all late
# code, lights the bottom backlight while the player's buttons form Rosalina's combo. gspLcdExit is wrapped to start
# its watcher at the first backlight change that leaves the bottom screen dark. Compiled like ctr_screens.c (named
# constants, no folded printf or switch tables). Release builds log nothing from it; CTRPORT_ROSALINA_PROBE (build.sh
# "rosaprobe") adds its pause and switch log lines, and CTRPORT_ROSALINA_SIM (an Azahar test) also fakes Luma.
target_link_options(ctrport PRIVATE -Wl,--wrap=gspLcdExit)
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_rosalina.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
# rosacore: the watcher's threadCreate calls go to z_leavekeep.c's CtrRosalina_threadCreate (the
# same call, another target; no instruction in ctr_rosalina.c changes). On a core-1 ask with the app's CPU time limit
# still 0 it returns NULL as the kernel's refusal (E0A01839) would, without the refused create: that create looks
# to keep a thread count past the process's end, one per run (docs/3ds-hardware.md, "Thread slots lost across 3dsx
# launches"). The watcher then falls back to -2, as it did after the refusal.
# UNDERTALE only (DELTARUNE Old's late text is full): the
# create goes through ctr_rosalina.c's CtrRosalina_threadPub first (it publishes the watcher's handle atomically and
# makes no watcher once a crash screen has stopped it), and the file's CtrScreens_bottomDark calls go to its
# CtrRosalina_dark (the bottom counts as lit once a crash screen has stopped the watcher); z_argcrash.c's
# CtrRosalina_quiet call goes to its CtrArgcrash_quiet, which asks the pending screen's paint again while the watcher
# is not yet quiet. Each is the same call to another target; no instruction of an existing body changes. (The
# watcher's thread then runs CtrRosalina_watchRun, which lights the bottom after a crash stop; DELTARUNE's create is
# CtrRosalina_threadCreate.)
if(GAME_WAD_DEFINE STREQUAL "ENABLE_WAD16")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_rosalina.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "threadCreate=CtrRosalina_threadPub" "CtrScreens_bottomDark=CtrRosalina_dark")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_argcrash.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrRosalina_quiet=CtrArgcrash_quiet")
else()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_rosalina.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "threadCreate=CtrRosalina_threadCreate")
endif()
# Rosalina's combo (source/z_rosabl.c says why): no bottom power-off while the combo is forming or
# just was. The watcher's sleep, the HID shared memory it reads and its gsp::Lcd send (its power-off after the
# hold and power-on after that carry out the app's newest bottom request) go to z_rosabl.c in ctr_rosalina.c, and the
# real power-off and power-on calls go there in ctr_screens.c: the same calls and loads, other targets, so no
# instruction in either file changes (on UNDERTALE Old their late code can't grow: the holes after it pad
# 0 B). z_rosabl.c is appended late code, compiled like ctr_rosalina.c.
if(CTRPORT_GAME STREQUAL "undertale")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_rosalina.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrRosalina_guardSleep=CtrDimlight_rosalinaSleep" "hidSharedMem=CtrRosabl_hid" "svcSendSyncRequest=CtrRosabl_send")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_screens.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "__real_GSPLCD_PowerOffBacklight=CtrRosabl_powerOff" "__real_GSPLCD_PowerOnBacklight=CtrRosabl_powerOn")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_rosabl.c" PROPERTIES COMPILE_OPTIONS
        "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
endif()
# keep-lit (source/z_keeplit.c says why): Other screen Off with dialogue on the bottom keeps that
# screen lit. The same calls, other targets, so no instruction in either file changes. ctr_renderer.c checks the offsets.
if(CTRPORT_GAME STREQUAL "undertale")
    set(CTRPORT_KEEPLIT_OFFSETS "CTRPORT_KEEPLIT_DIRTY_AT=12828" "CTRPORT_KEEPLIT_BACKLIGHT_AT=12829")
    # layout F8: ctr_screens.c's question goes through CtrLayout_keepLit (z_layout.c), which asks keep-lit's and adds
    # the top screen while a refused borrow of the bottom screen holds the game there.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_screens.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrArgui_keepLit=CtrLayout_keepLit")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrArgui_keepLit=CtrKeeplit_keepLit" "CtrRenderer_chainDisplayInputlate=CtrKeeplit_setDisplay" ${CTRPORT_KEEPLIT_OFFSETS})
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_keeplit.c" APPEND PROPERTY COMPILE_DEFINITIONS ${CTRPORT_KEEPLIT_OFFSETS})
    # layout's test builds log the bottom backlight's request from the same offset (z_layout.c, the vramcensus build only).
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_layout.c" APPEND PROPERTY COMPILE_DEFINITIONS ${CTRPORT_KEEPLIT_OFFSETS})
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_keeplit.c" PROPERTIES COMPILE_OPTIONS "-Os")
endif()

# dimlight: retain existing power/keep-lit bodies and retarget their callers.
# The early loader records settings after optmenu and all CLI overrides. Only
# its calls use these new names; the existing parser and menu wrappers stay put.
set(CTRPORT_LCD_ON_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_optmenu.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/z_argcrash.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/z_dimlight.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/z_loadscreen.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/z_rosabl.c")
set(CTRPORT_LCD_OFF_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_optmenu.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/z_dimlight.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/z_rosabl.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/z_selectland.c")
set(CTRPORT_GFX_EXIT_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/z_dimlight.c")
if(CTRPORT_GAME STREQUAL "undertale")
    # Cold LCD opens must not wait for session capacity during restore/exit.
    # The wrapper passes every other service straight to libctru.
    target_link_options(ctrport PRIVATE -Wl,--wrap=srvGetServiceHandle,--wrap=gspLcdInit)
    # Rosalina already owns __wrap_gspLcdExit. Keep its body/start-watcher
    # behavior and retarget only its real-release continuation through our guard
    # (below: in development builds through z_dimlight.c's log first).
    # The log (z_dimlight.c's end): in development builds only (no release
    # source URL), the backlight requests are logged through dimlight's dev wrappers; release builds make the calls as
    # before.
    if(CTRPORT_RELEASE_SOURCE_URL)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_rosalina.c" APPEND PROPERTY COMPILE_DEFINITIONS
            "__real_gspLcdExit=CtrDimlight_lcdExit")
        set(dimlight_suffix "")
    else()
        set(dimlight_suffix "Bsr")
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_rosalina.c" APPEND PROPERTY COMPILE_DEFINITIONS
            "__real_gspLcdExit=CtrDimlight_lcdExitBsr")
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_dimlight.c"
            "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplitbsr.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_BSR_LOG)
        # The renderer's LCD opens go through CtrBattlesplit_lcdInitBsr (z_battlesplitbsr.c), which logs a failed one
        # (the same call; dimlight's wrapper still answers it).
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS
            "gspLcdInit=CtrBattlesplit_lcdInitBsr")
    endif()
    set_property(SOURCE ${CTRPORT_LCD_ON_SOURCES} APPEND PROPERTY COMPILE_DEFINITIONS
        "GSPLCD_PowerOnBacklight=CtrDimlight_powerOn${dimlight_suffix}")
    set_property(SOURCE ${CTRPORT_LCD_OFF_SOURCES} APPEND PROPERTY COMPILE_DEFINITIONS
        "GSPLCD_PowerOffBacklight=CtrDimlight_powerOff${dimlight_suffix}")
    set_property(SOURCE ${CTRPORT_GFX_EXIT_SOURCES} APPEND PROPERTY COMPILE_DEFINITIONS
        "gfxExit=CtrDimlight_gfxExit")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrKeeplit_setDisplay=CtrDimlight_setDisplay")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_argui.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "fpsboxFlushConsoles=CtrDimlight_flushConsoles")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_loadscreen.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrDisplay_load=CtrDimlight_load" "CtrDisplay_override=CtrDimlight_override"
        "gspLcdInit=CtrDimlight_topOnInit")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_leavekeep.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrAptTrace_exit=CtrDimlight_exit")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrScanout_noticeClear=CtrDimlight_noticeClear" "gspLcdInit=CtrDimlight_emergencyInit")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_screens.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "gspLcdInit=CtrDimlight_backlightsInit")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_dimlight.c" PROPERTIES COMPILE_OPTIONS "-Os")
endif()
# oflog (source/z_oflog.c says why): a room change's open-files line takes the handle
# census only where the kernel gives a believable count, which every console does; on Azahar the census was 61 ms of
# every room change. Late code only.
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrOpenFiles_log)
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_oflog.c" PROPERTIES COMPILE_OPTIONS "-Os")
endif()
# stackfloor (source/z_stackfloor.c says why): no thread stack under 8 KiB. ctr_memory.c's
# threadCreate wrap calls the floor instead of CtrExitGsp_threadCreate: the same call, another target, so no instruction
# there changes; the floor is late code, appended last.
if(CTRPORT_GAME STREQUAL "undertale")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_memory.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrExitGsp_threadCreate=CtrStackfloor_threadCreate")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_stackfloor.c" PROPERTIES COMPILE_OPTIONS "-Os")
endif()
# bootahead (source/z_bootahead.c says why): the menu's song and its level's
# tiles behind the loading bar. Boot-only code, run once a boot.
if(CTRPORT_GAME STREQUAL "undertale")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_bootahead.c" PROPERTIES COMPILE_OPTIONS "-Os")
endif()
# argbind (DELTARUNE only, source/z_argbind.c says why): argui's texture cache, audio system and asset
# indices follow a chapter switch from its first frame. ctr_renderer.c's CtrTextures_init call and main.c's
# CtrBench_sessionStartedLate call go to z_argbind.c (the same calls, another target; no other instruction in either
# file changes), which make them and then set the new load's values, as argui's prefetch wrap does one frame later.
# main.c's CtrChapters_unloadGame call goes there too: it empties argui's cache and audio pointers before the old load
# is freed (the new renderer's screen set-up swaps buffers before its texture set-up).
if(CTRPORT_GAME STREQUAL "deltarune")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrTextures_init=CtrArgbind_texturesInit")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrBench_sessionStartedLate=CtrArgbind_sessionStartedLate" "CtrChapters_unloadGame=CtrArgbind_unloadGame")
endif()
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_argbind.c" APPEND PROPERTY COMPILE_OPTIONS "-Os;-fno-jump-tables")
option(CTRPORT_ROSALINA_SIM "Test only: run the Rosalina watcher without Luma, on simulated buttons and a pause" OFF)
option(CTRPORT_ROSALINA_PROBE "Test only: log each pause and switch the Rosalina watcher sees" OFF)
if(CTRPORT_ROSALINA_PROBE)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_rosalina.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_ROSALINA_PROBE)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_rosabl.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_ROSALINA_PROBE)
    if(GAME_WAD_DEFINE STREQUAL "ENABLE_WAD16" AND NOT CTRPORT_RELEASE_SOURCE_URL)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_memory.c"
            "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_rosalina.c"
            "${CMAKE_CURRENT_SOURCE_DIR}/source/z_leavekeep.c"
            APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_THREAD_PROBE)
    endif()
endif()
# rosalow, on UNDERTALE Old (source/z_rosalow.c says why): the app's core 1 limit goes down to 25 while the
# player's buttons form Rosalina's combo. z_rosabl.c's sleep goes to z_rosalow.c, the session's input start is wrapped, so
# and the watcher's thread create, so no existing instruction changes; ctr_rosalina.c gets one late function at its end (CTRPORT_ROSALOW), which starts the
# watcher at session start whatever the bottom backlight does. The watcher then passes at HID's 234 a second, so
# z_rosabl.c's 150 ms of grace takes 36 passes. z_rosalow.c is appended late code, compiled like ctr_rosalina.c.
# CTRPORT_ROSALOW_TEST (build.sh rosalow=arm or rosalow=script, tests only): the arm byte, or Azahar's scripted buttons.
set(CTRPORT_ROSALOW_TEST "" CACHE STRING "Test only: arm or script (source/z_rosalow.c)")
option(CTRPORT_ROSAWATCH_CONTROL "Test only: retain the Old watcher's game-core fallback with the core probe" OFF)
option(CTRPORT_ROSAWATCH_TRY_IDLE "Test only: price the Old watcher's low-priority game-core fallback" OFF)
if(CTRPORT_ROSAWATCH_CONTROL AND
   (CTRPORT_RELEASE_SOURCE_URL OR NOT CTRPORT_ROSALINA_PROBE OR
    NOT (CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds")))
    message(FATAL_ERROR "CTRPORT_ROSAWATCH_CONTROL requires the UNDERTALE Old lab core probe")
endif()
if(CTRPORT_ROSAWATCH_TRY_IDLE AND
   (CTRPORT_RELEASE_SOURCE_URL OR CTRPORT_ROSAWATCH_CONTROL OR NOT CTRPORT_ROSALINA_PROBE OR
    NOT (CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds")))
    message(FATAL_ERROR "CTRPORT_ROSAWATCH_TRY_IDLE requires the UNDERTALE Old lab core probe without control")
endif()
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrInput_start -Wl,--wrap=CtrRosalina_threadCreate)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_rosabl.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrRosalina_guardSleep=CtrRosalow_wait" "ROSABL_GRACE_POLLS=36")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_rosalina.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_ROSALOW)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_rosalina.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CTRPORT_ROSAWATCH "CtrRosalina_threadCreate=CtrRosawatch_create")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_inputlate.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrInput_start=CtrRosawatch_sessionInput")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_rosalow.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CTRPORT_ROSAWATCH)
    if(CTRPORT_ROSAWATCH_CONTROL)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_rosalina.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_ROSAWATCH_CONTROL)
    endif()
    if(CTRPORT_ROSAWATCH_TRY_IDLE)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_rosalina.c" APPEND PROPERTY COMPILE_DEFINITIONS
            CTRPORT_ROSAWATCH_TRY_IDLE)
    endif()
    if(CTRPORT_ROSALINA_SIM)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_rosalow.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_ROSALINA_SIM)
    endif()
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_rosalow.c" PROPERTIES COMPILE_OPTIONS
        "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
    if(CTRPORT_ROSALINA_PROBE)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_rosalow.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_ROSALINA_PROBE)
    endif()
    if(CTRPORT_ROSALOW_TEST STREQUAL "arm")
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_rosalow.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_ROSALOW_ARM)
    elseif(CTRPORT_ROSALOW_TEST STREQUAL "script")
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_rosalow.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_ROSALOW_SCRIPT)
    endif()
endif()
if(CTRPORT_ROSALINA_SIM)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_rosalina.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_ROSALINA_SIM)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_rosabl.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CTRPORT_ROSALINA_SIM CTRPORT_ROSALINA_PROBE)
    # When the simulated pause starts after the watcher does, and how long every app thread stays stopped (ms).
    set(CTRPORT_ROSALINA_SIM_AT_MS 3000 CACHE STRING "Rosalina sim: pause start after the watcher starts (ms)")
    set(CTRPORT_ROSALINA_SIM_PAUSE_MS 12000 CACHE STRING "Rosalina sim: pause length (ms)")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_rosalina.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CTRPORT_ROSALINA_SIM_AT_MS=${CTRPORT_ROSALINA_SIM_AT_MS} CTRPORT_ROSALINA_SIM_PAUSE_MS=${CTRPORT_ROSALINA_SIM_PAUSE_MS})
endif()
# The release options menu (optmenu), all late code in source/ctr_optmenu.c: argui's menu and
# settings entry points are wrapped, so main.c, z_btnprompt_ctr.c and argui's own code keep their addresses. Compiled
# like ctr_screens.c, for size: no switch tables or folded printf calls in .rodata.
target_link_options(ctrport PRIVATE
    -Wl,--wrap=CtrArgui_menuOpen,--wrap=CtrArgui_menuUpdate,--wrap=CtrArgui_menuClose
    -Wl,--wrap=CtrArgui_load,--wrap=CtrArgui_override,--wrap=CtrArgui_saveEdits,--wrap=CtrArgui_keepLit)
# The menu opens on SELECT's press: ctr_optmenu.c wraps hidKeysUp, which only main's
# combo calls, so main's code keeps its addresses.
target_link_options(ctrport PRIVATE -Wl,--wrap=hidKeysUp)
# The boot's log unseen unless Other screen is Stats and log, late code at the end of
# source/main.c: main's CtrSdMigrate_run call moves the stats and log consoles to the bottom screen's other buffer,
# CtrLab_booted shows them again for Stats and log, the renderer's move of the consoles to the top screen during the
# boot (game_screen Bottom) keeps them unseen, and the first CtrLog_setConsoleEnabled moves them back. Wrapped, so
# main's and the renderer's code keep their addresses.
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrLab_booted,--wrap=CtrLog_setConsoleEnabled,--wrap=CtrScreens_moveConsoles)
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_optmenu.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
# The options menu's Controls page, all late code in source/ctr_ctrlui.c: optmenu's Controls row
# and its keys for a page not its own call it (two call changes in ctr_optmenu.c, slots kept). Compiled like optmenu.
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_ctrlui.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
# The player's L+SELECT screenshot (off in release builds, kept for debug and development). Its wrap,
# late code in source/ctr_screens.c, does nothing unless CTRPORT_PLAYER_SHOTS (build.sh ... shots). There it also
# wraps hidScanInput to hold the capture back while D-pad Down could be part of Rosalina's L+Down+SELECT.
option(CTRPORT_PLAYER_SHOTS "Keep the player's L+SELECT screenshot combo (debug and development)" OFF)
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrRenderer_requestPlayerScreenshot)
if(CTRPORT_PLAYER_SHOTS)
    target_compile_definitions(ctrport PRIVATE CTRPORT_PLAYER_SHOTS)
    target_link_options(ctrport PRIVATE -Wl,--wrap=hidScanInput)
    # optmenu's test probe (ctr_optmenu.c) counts frames there; release builds don't wrap it.
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrRenderer_dialogueShown)
endif()
# Its strings are named arrays in the late constants; printf folded to puts, or a switch table, would add constants to
# .rodata and move it.
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_screens.c" PROPERTIES COMPILE_OPTIONS
    "-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
# UNDERTALE's console prompts (btnprompt): late code, constants and statics only, compiled like ctr_screens.c,
# and for size (-Os): it runs at load and on a settings change, never per frame.
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_btnprompt_ctr.c" "${ENGINE_DIR}/src/z_btnprompt.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
# source/ctr_renderer.c (contention): tiles' copies in VRAM on the Old models, late code at the end of the file. Wrapped,
# so the renderer's code before it, which calls these, stays as it was.
target_link_options(ctrport PRIVATE
    -Wl,--wrap=CtrTextures_takeHot,--wrap=CtrMemory_vramAllocNow,--wrap=C3D_TexInitWithParams,--wrap=C3D_RenderTargetCreate
    -Wl,--wrap=CtrTextures_destroy
    -Wl,--wrap=CtrTextures_prefetchRoom,--wrap=C3D_SyncDisplayTransfer,--wrap=CtrScreens_flushConsoles)
# source/ctr_gpu_queue.c (contention): a frame begin at the command ring's end takes its start without waiting for
# the GPU when the completion count proves it free, and such a frame runs on past its cap instead of running so far
# (canWrap), late code at the end of the file. Wrapped, so the renderer's calls and the queue's code before stay as
# they were.
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrGpu_frameBeginOverlapped -Wl,--wrap=CtrGpu_canWrapCommandBuffer)
# Its log-only finish callback check (FINISH MISMATCH): a lock per queue finish, so identity and diagnostic builds
# only, never production or timing builds.
option(CTRPORT_RING_FINISH_CHECK "Compile in the command ring's finish callback check (identity, diagnostics)" OFF)
if(CTRPORT_RING_FINISH_CHECK)
    target_compile_definitions(ctrport PRIVATE CTRPORT_RING_FINISH_CHECK)
endif()

# view_snap (uthud; UNDERTALE's default since pixfix): source/ctr_uthud_snap.c, at the display-caps query
# after each CtrRenderer_create, reads the switch and hooks the renderer. screens-port already wraps CtrRenderer_create
# and the settings loaders. No existing function changes. UNDERTALE only: DELTARUNE builds compile the file empty.
# -Os: the UNDERTALE 1.0 late reserve is tight (a new file, so nothing else is compiled differently).
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrRenderer_getDisplayCaps)
endif()
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_uthud_snap.c" PROPERTIES COMPILE_OPTIONS "-Os")
# DELTARUNE's HP label at one shape (pixfix, task D): source/ctr_pixfix_hpname.c, at the same display-caps query,
# hooks the renderer's init. DELTARUNE only (UNDERTALE's builds wrap the query for view_snap): UNDERTALE compiles it empty.
# Either way the query is wrapped once, and the chain's links (itemverdict's after these) are in source/ctr_wrap_chain.h.
if(CTRPORT_GAME STREQUAL "deltarune")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrRenderer_getDisplayCaps)
endif()
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_pixfix_hpname.c" PROPERTIES COMPILE_OPTIONS "-Os")
# UNDERTALE's battle grid at native (pixfix, task F): source/ctr_pixgrid.c puts an outer vtable in front of the
# renderer's once main.c has made it (CtrRenderer_setSurfaceReaders runs once per load right after
# CtrRenderer_create, and nothing else wraps it). ctr_renderer.c only gains a data table at its end. DELTARUNE builds
# compile the file empty.
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrRenderer_setSurfaceReaders)
endif()
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_pixgrid.c" PROPERTIES COMPILE_OPTIONS "-Os")
# UNDERTALE's KR label kept sharp under Smart smoothing (smoothux): source/ctr_krsharp.c gives the KR meter's items
# the verdict Smart keeps sharp, once per frame from CtrRenderer_setFrameSkipKeepApp (main.c's per-frame call, which
# nothing else wraps). Late code only. DELTARUNE builds compile the file empty.
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrRenderer_setFrameSkipKeepApp)
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrMagic_setLegacyCrisp,--wrap=CtrMagic_tagReplayItem)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CtrRenderer_setFrameSkipKeepApp=CtrMagic_frameKeepApp)
    set_property(SOURCE "${ENGINE_DIR}/src/runner.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CtrUtk_armPlain=CtrMagic_armPlain CtrUtk_plainReady=CtrMagic_plainReady
        CtrUtk_plainAt=CtrMagic_plainAt CtrUtk_plainBatch=CtrMagic_plainBatch CtrUtk_turnedFast=CtrMagic_turnedFast)
    # magicland: the Smoothing page's notice asks Magic's capability reader (CtrMagic_smoothingCaps, ctr_krsharp.c),
    # which wraps optbugs' pinned one, so .text_optbugs keeps its bytes and no later late code moves.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_ctrlui.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CtrOptbugs_smoothingCaps=CtrMagic_smoothingCaps)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_magic_legacy.inc"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/analysis/vine_extract.py")
endif()
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_krsharp.c" PROPERTIES COMPILE_OPTIONS "-Os")
# argui (after btnprompt): game-themed options menu, first-boot hint and FPS counter, late code only
# (source/ctr_argui.c). GSPLCD_PowerOffBacklight is wrapped once, by menupause (ctr_screens.c), whose wrapper
# asks CtrArgui_keepLit first.
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_argui.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
# DELTARUNE's attack-bar PRESS drawn for the screen (pixfix, task E; after argui): source/ctr_pixfix_press.c finds the sprite
# after CtrTextures_init and rewrites its word in each tile as it loads, at the tile's C3D_TexFlush (nothing else
# wraps either), and forgets the pages at the start of the renderer init (CtrPacer_init). DELTARUNE only: UNDERTALE
# compiles the file empty.
if(CTRPORT_GAME STREQUAL "deltarune")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrTextures_init,--wrap=C3D_TexFlush,--wrap=CtrPacer_init)
endif()
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_pixfix_press.c" PROPERTIES COMPILE_OPTIONS "-Os")
# source/ctr_pixfix_nslice.c works from an
# outer vtable installed after CtrRenderer_create
# (UNDERTALE wraps the same function for ctr_pixgrid.c):
# UNDERTALE compiles the file empty.
if(CTRPORT_GAME STREQUAL "deltarune")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrRenderer_setSurfaceReaders)
endif()
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_pixfix_nslice.c" PROPERTIES COMPILE_OPTIONS "-Os")
# Crisp small text (smalltext; UNDERTALE, and DELTARUNE New through source/z_smalltext_dr.c, linked last like
# z_symverdict_dr.c below; DELTARUNE Old's late code reserve can't hold it; the Smoothing menu's choices since smoothux,
# UNDERTALE only): source/z_smalltext.c puts an outer vtable with its own text
# draws in front of the renderer's at a room change, when a Crisp key is on; CtrRenderer_loadFontVerdicts (z_roomload.c's call into the renderer) is wrapped
# for that, so z_roomload.c and ctr_renderer.c keep their code. Its --ini keys come through the CtrArgui_override chain
# (source/ctr_wrap_chain.h); DELTARUNE wraps CtrRenderer_loadFontVerdicts for crispart below, and on New the chain
# starts at smalltext. Compiled like z_loadscreen.c: its strings
# are named arrays in the late code area, and no printf folding or switch tables add constants to .rodata.
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrRenderer_loadFontVerdicts)
endif()
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_smalltext.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/z_smalltext_dr.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
# CTRPORT_BUBBLE_CHECK (build.sh "bubblecheck"; test builds only): z_smalltext.c checks every Crisp line, any font,
# against PC's ink and logs those closer to their bubble's or the battle box's right edge than PC allows, off the screen
# where PC is on it, or closer to the line below than PC (tools/analysis/bubblecheck_report.py).
option(CTRPORT_BUBBLE_CHECK "Test only: log Crisp lines that cross their bubble, box, screen or neighbours" OFF)
if(CTRPORT_BUBBLE_CHECK)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_smalltext.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_BUBBLE_CHECK)
endif()
# Symmetric halving's first look from the build (utfirstuse, UNDERTALE only): source/z_symverdict.c marks the items
# tools/aot/symverdict.py found symCopy would draw plain (romfs/fonts/<data.win folder>.dtsy, written by build.sh's
# fontverdict.py step) in the renderer's symState at each room change, a link of the CtrRenderer_loadFontVerdicts chain
# wrapped above for smalltext (source/ctr_wrap_chain.h); ctr_renderer.c gains a data table. Late code only, compiled
# like z_smalltext.c. DELTARUNE: New 3DS builds only, after crispart (below), compiled through z_symverdict_dr.c so
# that it links last (late_reserve.ld); Old builds compile both empty, and UNDERTALE z_symverdict_dr.c.
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_symverdict.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/z_symverdict_dr.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
# source/z_sdmigrate.c (sdmigrate, both games): what is left of the old SD folder's move (retired:
# CtrSdMigrate_run does nothing) and, on DELTARUNE, the chapter check's line and cache folder (a wrap of
# BxChapterHash_check). Compiled like z_smalltext.c, so all of it stays in the late code area.
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_sdmigrate.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
if(GAME_DIR_NAME STREQUAL "deltarune")
    target_link_options(ctrport PRIVATE -Wl,--wrap=BxChapterHash_check)
endif()
# source/z_roomload.c (roomload): the room change finishes the room's code and tile reads before its first frame is
# shown. It runs inside argui's wrapper of CtrTextures_prefetchRoom (ctr_argui.c calls CtrRoomload_prefetchRoom, which
# calls __real_CtrTextures_prefetchRoom), so CtrTextures_prefetchRoom and its caller stay as they were; all of it is
# late code, and its log formats are named late constants (no printf folding, no switch tables in .rodata).
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_roomload.c" PROPERTIES COMPILE_OPTIONS
    "-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
# The room plan's code list goes through roomload's read (z_roomload.c): its own per-entry read stands down.
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_roomplan.c" APPEND PROPERTY COMPILE_DEFINITIONS ROOMPLAN_OWN_CODE_READ=0)
# utstall (UNDERTALE): source/z_utstall.c moves more of a room's known tile loads into the hidden room load: a
# battle group's planned tiles stand in for the battle room's record, the plan's tiles first used after frame 45 are marked
# for the room load, and the room load gets more time. It wraps CtrRoomload_prefetchRoom (ctr_argui.c's call) and
# CtrTextures_roomLoadFinish (z_roomload.c's call), which nothing else wraps. Late code only; DELTARUNE compiles it empty.
option(CTRPORT_PKLIN_DIAG "UNDERTALE Old: a linear free-block census at each room load (test only)" OFF)
option(CTRPORT_PKLIN_STRESS "UNDERTALE Old: slow promotion reads that each room load stops (test only)" OFF)
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrRoomload_prefetchRoom,--wrap=CtrTextures_roomLoadFinish)
    # z_utstall.c also wraps RoomLoad_collect (z_roomload.c; texcacheCollectWholeRead's once-a-frame call), so
    # that in a scene, tiles with a packed copy look older than tiles that would come from the SD card.
    target_link_options(ctrport PRIVATE -Wl,--wrap=RoomLoad_collect)
    if(CTRPORT_TARGET STREQUAL "o3ds")
        # Packed-tier fix (UNDERTALE Old only): a promotion needs its size plus 4 MB of heap free (the
        # low-heap line, 3 MB, and 1 MB), not 8 MB, which a 64 MB Old 3DS never has in play. Within the packed budget,
        # idle copies go one for one for it. z_utstall.c's RoomLoad_collect wrap promotes only a page read from the SD
        # card again within a minute, and sizes the Old budget from the game's measured heap need.
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_tile_reader.c" APPEND PROPERTY COMPILE_DEFINITIONS
            "READER_PROMOTION_RESERVE=(4u * 1024u * 1024u)")
        # UNDERTALE Old only: the linear tier is removed; CTRPORT_PKLIN stays for the CTR_PKLIN_*
        # names (z_utstall.c's forwards) and for freewins, which keys on it. pklindiag and pklinstress do nothing now.
        target_compile_definitions(ctrport PRIVATE CTRPORT_PKLIN)
        # UNDERTALE Old only: usReadCode's call of RoomPlan_roomCode reads the plan's code after
        # the tiles with z_roomload.c's coalesced, non-aborting reader and hands usReadCode nothing (z_roomload.c's end).
        target_link_options(ctrport PRIVATE -Wl,--wrap=RoomPlan_roomCode)
        target_link_options(ctrport PRIVATE -Wl,--wrap=CtrAudioSystem_shedSfx)
        # freewins L1: the overflow allocator's linear piece (z_utstall_l2.c; ctr_memory.c calls it in place of
        # linearAlloc). The heap reliever's wrap hands it the texture cache; nothing else wraps it in UNDERTALE.
        target_link_options(ctrport PRIVATE -Wl,--wrap=CtrMemory_setHeapReliever)
        if(CTRPORT_PKLIN_DIAG)
            target_compile_definitions(ctrport PRIVATE CTRPORT_PKLIN_DIAG)
        endif()
        if(CTRPORT_PKLIN_STRESS)
            target_compile_definitions(ctrport PRIVATE CTRPORT_PKLIN_STRESS)
        endif()
    endif()
else()
    # DELTARUNE only: source/z_phaseplan.c (phaseplan) wraps RoomLoad_collect. romfs:/roomplan/phases.dtph
    # (tools/roomplan/build_phases.py, made by build.sh) splits a long room's tiles into phases; once a phase starts,
    # the next one's tiles are readied in the background.
    target_link_options(ctrport PRIVATE -Wl,--wrap=RoomLoad_collect)
endif()
# Both games: a tile read the game thread performs while it waits for another
# (CtrTileReader_wait) uses the cache file the game thread keeps open instead of opening its own and handing it to
# the reader thread to close. Late code in ctr_tile_reader.c and ctr_textures.c; nothing else wraps these two.
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrTileReader_wait,--wrap=CtrTileReader_start)
# Step 1b' (both games): a finished pack worker closes its data.win handles (ctr_texture_pack.c's tail, the wrap of
# CtrPackWorker_poll, which nothing else wraps).
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrPackWorker_poll)
# Step 1c (both games): with the complete marker there at the chapter's start, the background worker skips the
# header-only checks once packed copies stop fitting (ctr_texture_pack.c's tail; nothing else wraps these two).
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrPack_isComplete,--wrap=CtrPackWorker_setKeepPacked)
# racefix (both games): distrustPack's deletion of a damaged page file tells the background worker first (ctr_textures.c's
# end; nothing else wraps it).
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrPack_removeFile)
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_utstall.c" PROPERTIES COMPILE_OPTIONS
    "-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_phaseplan.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
# DELTARUNE's battle command labels at native (cmdlabel): at native size in extended space by default (option 2b), and
# settings.ini's cmdlabel key picks another mode; the HP label is redrawn 5 output rows tall (hplabel key, 0 for as
# before). The same hook asks Smart smoothing for a verdict on the hero heads' small items over tiles of two formats
# (smartmix key, 0 for as before). source/ctr_cmdlabel.c hooks the renderer's drawSprite, drawSpritePart and init at
# CtrRenderer_loadFlickerProbe, which main.c calls once per load after CtrRenderer_setSurfaceReaders, and which nothing
# else wraps. DELTARUNE only: UNDERTALE compiles the file empty.
if(CTRPORT_GAME STREQUAL "deltarune")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrRenderer_loadFlickerProbe)
endif()
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_cmdlabel.c" PROPERTIES COMPILE_OPTIONS "-Os")
# Its wrap hands on to source/ctr_panelgrid.c (panelgrid key, 0 by default): the battle panel's slots on the pixel grid
# at native, each slot and Chapter 1's button row moved as one piece.
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_panelgrid.c" PROPERTIES COMPILE_OPTIONS "-Os")
# Thin bars at half resolution (boxedge; both games): source/ctr_boxedge.c hooks the renderer's drawSprite where
# main.c applies the loaded settings, CtrBtnprompt_setDisplay, after every other hook is in place (on DELTARUNE
# natsurf6's wrapper of it calls boxedge's, Boxedge_setDisplay). Late code only, for size (-Os).
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrBtnprompt_setDisplay)
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_boxedge.c" PROPERTIES COMPILE_OPTIONS "-Os")
# DELTARUNE's battle grid between output pixels at native (bggrid; settings.ini's bggrid key, mode 4 by default
# so that the grid matches the PC picture; 0 draws it as before): source/ctr_bggrid.c
# hooks the renderer's drawSpriteTiled at CtrRenderer_setSliderOverride, which main.c calls once per load with -1
# after CtrRenderer_loadFlickerProbe, and which nothing else wraps.
if(CTRPORT_GAME STREQUAL "deltarune")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrRenderer_setSliderOverride)
endif()
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_bggrid.c" PROPERTIES COMPILE_OPTIONS "-Os")

# TPAG helpers use the shared late reserve; layout includes retain vacated cold slots.
# Friendly crash screen and release-quiet logging (argcrash): source/z_argcrash.c, all in .text.late.argcrash,
# .rodata.argcrash_in_text and .bss.late.argcrash. Wrapped so every existing translation unit keeps its exact code.
option(CTRPORT_CRASH_TEST "Compile in the debug crash-test trigger in source/z_argcrash.c" OFF)
set(ARGCRASH_COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables;-DCTRPORT_RELEASE_VER=${RELEASE_VERSION}")
if(CTRPORT_CRASH_TEST OR CTRPORT_EXITTRAIL)
    list(APPEND ARGCRASH_COMPILE_OPTIONS "-DCTRPORT_CRASH_TEST=1")
endif()
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_argcrash.c" PROPERTIES COMPILE_OPTIONS "${ARGCRASH_COMPILE_OPTIONS}")
# The one wrap of CtrWatchdog_stop; its chain's links and their order are in source/ctr_wrap_chain.h.
target_link_options(ctrport PRIVATE
    -Wl,--wrap=CtrLaunchArgs_parse,--wrap=CtrMemory_markGameThread,--wrap=CtrWatchdog_watch,--wrap=CtrWatchdog_stop,--wrap=CtrHbldr_setNext
    -Wl,--wrap=CtrLab_exiting,--wrap=CtrLab_poll,--wrap=CtrLog_emergency,--wrap=LightEvent_Init,--wrap=LightEvent_Signal
    -Wl,--wrap=platformLog,--wrap=svcOutputDebugString,--wrap=aptMainLoop,--wrap=svcBreak,--wrap=exit)
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=aptLaunchLibraryApplet)
endif()

# Builds with the heap profiler (source/ctr_heap_profile.c), which logs the call stacks holding the most heap at
# each [mem] line. Every allocation walks its call stack, so loading is slower.
option(CTRPORT_HEAP_PROFILE "Compile in the heap profiler" OFF)
if(CTRPORT_HEAP_PROFILE)
    target_compile_definitions(ctrport PRIVATE CTRPORT_HEAP_PROFILE)
    target_compile_options(ctrport PRIVATE -funwind-tables)
    # strdup allocates inside newlib, out of sight of the malloc wrapper, and so do number conversion and stdio
    # (_malloc_r and the rest, recorded only when malloc's wrapper isn't the caller), and memalign (instpool's
    # Instance blocks: without its wrapper a freed block stays live in the census).
    target_link_options(ctrport PRIVATE -Wl,--wrap=strdup,--wrap=strndup,--wrap=_malloc_r,--wrap=_calloc_r,--wrap=_realloc_r,--wrap=_memalign_r)
endif()

# Test only: performance counters around the step, the draw and sampled drawSprite calls
# (source/ctr_asgprobe.c, all late code). The link sends main.c's Runner_step and Runner_drawViews calls to its wrappers.
option(CTRPORT_ASG_PROBE "Compile in the performance-counter frame probe" OFF)
if(CTRPORT_ASG_PROBE)
    if(CTRPORT_RELEASE_SOURCE_URL)
        message(FATAL_ERROR "asgprobe is unavailable in release builds")
    endif()
    target_compile_definitions(ctrport PRIVATE CTRPORT_ASG_PROBE)
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_asgprobe.c")
    target_link_options(ctrport PRIVATE -Wl,--wrap=Runner_step,--wrap=Runner_drawViews)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "RunnerKeyboard_beginFrame=Asgprobe_keyboardBeginFrame")
    # (asgore30) runner.c's event runs, for the probe's split of the step by code.
    target_link_options(ctrport PRIVATE -Wl,--wrap=VM_beginEventRun,--wrap=VM_endEventRun,--wrap=VM_runEventBound)
    # Compiled for size, to fit the late text reserve beside the units it measures.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_asgprobe.c" APPEND PROPERTY COMPILE_OPTIONS "-Os")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_asgprobe.c" APPEND PROPERTY COMPILE_DEFINITIONS "AP_LEAN")
    # UNDERTALE's inputlate wraps Runner_step too: in this build its wrapper is renamed (apInputlateStep) and the
    # probe's calls it, so its step runs inside the probe's (ctr_asgprobe.c).
    if(CTRPORT_GAME STREQUAL "undertale")
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_inputlate.c" APPEND PROPERTY COMPILE_DEFINITIONS
                     "__wrap_Runner_step=apInputlateStep" "__real_Runner_step=apRealStep")
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_asgprobe.c" APPEND PROPERTY COMPILE_DEFINITIONS
                     "AP_INPUTLATE")
    endif()
endif()

# Compare planned Smart-fine draws against the full path, independently of the PMU probe.
option(CTRPORT_UTA_SHADOW "Check Smart-fine draw plans against the full draw path" OFF)
if(CTRPORT_UTA_SHADOW)
    if(NOT CTRPORT_GAME STREQUAL "undertale" OR CTRPORT_RELEASE_SOURCE_URL OR CTRPORT_PROFILE)
        message(FATAL_ERROR "utashadow requires an UNDERTALE lab build without render profiling")
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "UTA_SHADOW=1")
endif()

# Test only: each table put in front of the renderer's notes itself (CTR_VTCHAIN_NOTE,
# ctr_renderer.h) and source/ctr_vtchain.c stops the run when one goes on in front of a chain that already holds it (a
# copy calling back into its own table loops: smalltext over the tower decorations). build.sh never sets it: a test
# build directory's cache does, and a release never carries it (the notes are no tokens without it; the run logs a
# "vtchain:" line at each install with it).
option(CTRPORT_VTCHAIN_CHECK "Test only: stop the run when a renderer table goes on in front of a chain holding it" OFF)
if(CTRPORT_VTCHAIN_CHECK)
    target_compile_definitions(ctrport PRIVATE CTRPORT_VTCHAIN_CHECK)
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_vtchain.c")
endif()
# Test only: the largest scale each texture page item is drawn at in one room (source/ctr_halfcensus.c,
# all late code). The link sends main.c's Runner_drawViews call to its wrapper.
option(CTRPORT_HALF_CENSUS "Compile in the half-resolution draw-scale census" OFF)
if(CTRPORT_HALF_CENSUS)
    target_compile_definitions(ctrport PRIVATE CTRPORT_HALF_CENSUS)
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_halfcensus.c")
    target_link_options(ctrport PRIVATE -Wl,--wrap=Runner_drawViews)
endif()
# Prototype: art stored at half resolution (source/ctr_halfart.c, all late code), from the patch
# tools/analysis/halfart_pack.py made at build time (romfs:/halfart/<game>.dthr). The link sends the texture cache's
# key and its PNG page decodes to the wrappers there.
set(CTRPORT_HALFART_FILE "" CACHE FILEPATH "The half-resolution art patch for the RomFS (build.sh halfart=...; empty: none)")
if(CTRPORT_HALFART_FILE)
    # Its SD texture cache goes in a folder of its own, cache_lt_<n>, n from the patch's SHA-256 with the top bit set
    # (above any texture_cache_run setting), so a cache written by a full-art build or another patch is never read.
    file(SHA256 "${CTRPORT_HALFART_FILE}" CTRPORT_HALFART_SHA)
    string(SUBSTRING "${CTRPORT_HALFART_SHA}" 0 8 CTRPORT_HALFART_TAG)
    math(EXPR CTRPORT_HALFART_CACHE_RUN "0x${CTRPORT_HALFART_TAG} | 0x80000000" OUTPUT_FORMAT DECIMAL)
    target_compile_definitions(ctrport PRIVATE CTRPORT_HALFART "CTRPORT_HALFART_PATH=\"romfs:/halfart/${CTRPORT_GAME}.dthr\""
        "CTRPORT_HALFART_CACHE_RUN=${CTRPORT_HALFART_CACHE_RUN}u")
    message(STATUS "Half-resolution art: ${CTRPORT_HALFART_FILE}, texture cache folder cache_lt_${CTRPORT_HALFART_CACHE_RUN}")
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_halfart.c")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrPack_keyFor,--wrap=CtrPng_decode,--wrap=CtrPack_setTestRun)
    configure_file("${CTRPORT_HALFART_FILE}" "${CTRPORT_ROMFS_DIR}/halfart/${CTRPORT_GAME}.dthr" COPYONLY)
else()
    file(REMOVE "${CTRPORT_ROMFS_DIR}/halfart/${CTRPORT_GAME}.dthr")
endif()

# The engine's section order and late text are for unprofiled GCC Release only.
if(CMAKE_BUILD_TYPE STREQUAL "Release" AND NOT CTRPORT_PROFILE AND NOT CTRPORT_HEAP_PROFILE AND NOT CTRPORT_FREEWINS)
    set_property(SOURCE "${ENGINE_DIR}/src/runner.c" "${ENGINE_DIR}/src/vm_builtins.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_LAYERFIX_RELEASE_LAYOUT)
    if(CTRPORT_GAME STREQUAL "undertale")
        set_property(SOURCE "${ENGINE_DIR}/src/z_round_gm14.c"
            APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_LAYERFIX_RELEASE_LAYOUT)
    endif()
endif()

# simplefix: runner.c's and vm_builtins.c's Collision_computeBBox round their edges through
# z_bboxround.c's Collision_bboxRound (the same bits as GMLReal_bankersRound, without newlib's floor). Other users of
# collision.h keep the old rounding.
set_property(SOURCE "${ENGINE_DIR}/src/runner.c" "${ENGINE_DIR}/src/vm_builtins.c"
    APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_BBOX_ROUND)

# The reach gate (CTRPORT_REACH_GATE, with the engine sources above): its hooks and accessor compile in only here.
if(CTRPORT_REACH_GATE)
    target_compile_definitions(ctrport PRIVATE BS_REACH_GATE)
endif()

# A test build for an emulator that grants more memory than the console: the memory the heap and linear memory split
# between, in KB, as the console grants it (source/ctr_memory.c). Empty (the default) takes what the system grants.
# A separate installed-CIA ELF preserves ordinary HBL/UT/New code bytes.
option(CTRPORT_DR_OLD_CIA80_TILES "DR Old CIA80: shift 8 MiB of heap to linear tiles" OFF)
if(CTRPORT_DR_OLD_CIA80_TILES)
    if(NOT CTRPORT_GAME STREQUAL "deltarune" OR NOT CTRPORT_TARGET STREQUAL "o3ds"
       OR NOT CTRPORT_O3DS_MEMORY STREQUAL "80MB")
        message(FATAL_ERROR "CIA80 tiles require DELTARUNE o3ds with an 80MB CIA exheader")
    endif()
    target_compile_definitions(ctrport PRIVATE CTRPORT_DR_OLD_CIA80_TILES)
    target_link_options(ctrport PRIVATE -Wl,--wrap=__system_allocateHeaps,--undefined=__system_allocateHeaps)
endif()
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_memory.c" APPEND PROPERTY OBJECT_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_allocate_heaps.inc")

set(CTRPORT_MEMORY_CAP_KB "" CACHE STRING "Memory to split between the heap and linear memory, in KB (empty: all granted)")
if(CTRPORT_MEMORY_CAP_KB)
    target_compile_definitions(ctrport PRIVATE CTRPORT_MEMORY_CAP_KB=${CTRPORT_MEMORY_CAP_KB})
endif()

# Selective AOT: CTRPORT_AOT_DIR names a directory holding the aot_gen_*.c and aot_table.c
# that tools/aot/gmlaot.py made from your own data.win. They are compiled alongside the engine; code entries
# they do not match run in the interpreter. Empty (the default) builds the plain interpreter.
set(CTRPORT_AOT_DIR "" CACHE PATH "Directory with the generated aot_gen_*.c and aot_table.c (empty: no AOT)")
if(CTRPORT_GAME STREQUAL "undertale" AND NOT CTRPORT_AOT_DIR)
    # Same upstream table format, privately generated even when AOT is off.
    target_sources(ctrport PRIVATE "${CTRPORT_BUILD_ID_DIR}/btnprompt_fallback.c")
endif()
if(CTRPORT_AOT_DIR)
    # Cold dependency invalidation retains the original VM functions and their warm input-section placement.
    target_link_options(ctrport PRIVATE -Wl,--wrap=VM_reset)
endif()
option(CTRPORT_AOT_STRESS "Make the generated code hand over to the interpreter every few blocks (testing)" OFF)
# A directory from prepare.py --chapters holds one folder of generated code per chapter (aot_modules.txt lists them).
# Each is linked into a module of its own, loaded when its chapter starts (source/ctr_aot_module.h); see "AOT modules"
# below. The region they load into is CTRPORT_AOT_REGION_MB, by default the target's budget.
set(CTRPORT_AOT_MODULES OFF)
if(CTRPORT_AOT_DIR AND EXISTS "${CTRPORT_AOT_DIR}/aot_modules.txt")
    set(CTRPORT_AOT_MODULES ON)
endif()
if(CTRPORT_TARGET STREQUAL "o3ds")
    set(CTRPORT_AOT_REGION_DEFAULT 4)
else()
    set(CTRPORT_AOT_REGION_DEFAULT 12)
endif()
set(CTRPORT_AOT_REGION_MB "${CTRPORT_AOT_REGION_DEFAULT}" CACHE STRING "MB reserved for the AOT module of the running chapter")
if(CTRPORT_AOT_MODULES)
    # Rebinding exists only with chapter modules; static-table UT must not retain this unused VM body.
    target_link_options(ctrport PRIVATE -Wl,--wrap=VM_aotUseTable)
    if(CTRPORT_AOT_STRESS)
        message(FATAL_ERROR "aot-stress builds link the generated code in: use aot=<dir> with a directory from prepare.py without --chapters")
    endif()
    target_compile_definitions(ctrport PRIVATE CTRPORT_AOT CTRPORT_AOT_MODULES CTRPORT_AOT_REGION_MB=${CTRPORT_AOT_REGION_MB})
elseif(CTRPORT_AOT_DIR)
    # aot_late.c: UNDERTALE's generated late copies. late_reserve.ld places the Flowey and Old Opera inputs separately.
    file(GLOB CTRPORT_AOT_SOURCES CONFIGURE_DEPENDS "${CTRPORT_AOT_DIR}/aot_gen_*.c" "${CTRPORT_AOT_DIR}/aot_table.c"
         "${CTRPORT_AOT_DIR}/aot_late.c" "${CTRPORT_AOT_DIR}/aot_gettext.c")
    # Typed regions: aot_typed.c from a typed list, or aot_typed_bind.c and aot_typed_<n>.c from prepare.py --typed all
    # (aot/aot_modules.cmake; linked in, every file is kept).
    set(CTRPORT_TYPED_SOURCES "")
    if(CTRPORT_TYPED_AOT)
        file(GLOB CTRPORT_TYPED_SOURCES CONFIGURE_DEPENDS "${CTRPORT_AOT_DIR}/aot_typed.c" "${CTRPORT_AOT_DIR}/aot_typed_*.c")
        if(NOT CTRPORT_TYPED_SOURCES)
            message(FATAL_ERROR "CTRPORT_AOT_DIR ${CTRPORT_AOT_DIR} has no aot_typed.c: run tools/aot/prepare.py with --typed")
        endif()
        list(APPEND CTRPORT_AOT_SOURCES ${CTRPORT_TYPED_SOURCES})
    endif()
    # Appended entries follow every existing unit, including typed code. Keep the original glob/link order intact.
    file(GLOB CTRPORT_AOT_APPEND_SOURCES CONFIGURE_DEPENDS "${CTRPORT_AOT_DIR}/aot_append_*.c")
    list(APPEND CTRPORT_AOT_SOURCES ${CTRPORT_AOT_APPEND_SOURCES})
    # Hot entries (gmlaot.py --hot-from): new entries for the worst frames, after the appended
    # units, so every existing unit keeps its place and only the padding below shrinks. Each file carries its entries'
    # reference arrays and strings in its own text (gmlaot.py hot_refs).
    file(GLOB CTRPORT_AOT_HOT_SOURCES CONFIGURE_DEPENDS "${CTRPORT_AOT_DIR}/aot_hot_*.c")
    list(APPEND CTRPORT_AOT_SOURCES ${CTRPORT_AOT_HOT_SOURCES})
    set(CTRPORT_AOT_GENERATED_SOURCES ${CTRPORT_AOT_SOURCES})
    if(NOT EXISTS "${CTRPORT_AOT_DIR}/aot_table.c")
        message(FATAL_ERROR "CTRPORT_AOT_DIR ${CTRPORT_AOT_DIR} has no aot_table.c: run tools/aot/gmlaot.py first")
    endif()
    target_sources(ctrport PRIVATE ${CTRPORT_AOT_SOURCES})
    # A generated function can be thousands of instructions long. GCC's scheduling before register allocation and its
    # variable tracking for debug info both take time that grows much faster than the function; without them the largest
    # file builds in a third of the time. Line information is kept.
    # Not the hole tenants: they keep their own options (above).
    set_source_files_properties(${CTRPORT_AOT_GENERATED_SOURCES} PROPERTIES COMPILE_OPTIONS "-fno-schedule-insns;-fno-var-tracking;-fno-var-tracking-assignments")
    if(CTRPORT_AOT_APPEND_SOURCES)
        # Appended load-time entries have their own helpers; fit them in the retained budget without moving old code.
        set_property(SOURCE ${CTRPORT_AOT_APPEND_SOURCES} APPEND PROPERTY COMPILE_OPTIONS "-Os;-fno-merge-constants")
    endif()
    if(CTRPORT_AOT_HOT_SOURCES)
        # Hot entries keep the generated files' -O2. GCC puts a switch's jump table in .rodata, and the block's constant
        # padding is a few hundred bytes against the hundreds of KB of text padding: compare chains instead keep all of
        # a hot file in text (about 1% more code, measured on 14 entries).
        set_property(SOURCE ${CTRPORT_AOT_HOT_SOURCES} APPEND PROPERTY COMPILE_OPTIONS "-fno-jump-tables")
    endif()
    # aot_late.c's strings and constants unmerged: late_reserve.ld places them in late text, where a mergeable pool would
    # take over an equal string or constant of an earlier late input and move what follows it.
    set_property(SOURCE "${CTRPORT_AOT_DIR}/aot_late.c" APPEND PROPERTY COMPILE_OPTIONS "-fno-merge-constants")
    # aot_gettext.c: UNDERTALE's text lookup front (gmlaot.py's GETTEXT_FAST), the whole file after every other late input.
    set_property(SOURCE "${CTRPORT_AOT_DIR}/aot_gettext.c" APPEND PROPERTY COMPILE_OPTIONS "-fno-merge-constants")
    # UNDERTALE's generated numeric lava copy. Both entire objects (including
    # header helpers/constants) live in utoldloop's late reserve selectors.
    file(GLOB CTRPORT_NUMERIC_SOURCES CONFIGURE_DEPENDS "${CTRPORT_AOT_DIR}/aot_utold_loop.c" "${CTRPORT_AOT_DIR}/aot_utold_regions.c")
    if(CTRPORT_NUMERIC_SOURCES)
        if(NOT CTRPORT_GAME STREQUAL "undertale" OR NOT CTRPORT_TYPED_AOT)
            message(FATAL_ERROR "Pre-generated late numeric AOT requires UNDERTALE and typed; regenerate without late numeric code to disable it")
        endif()
        list(LENGTH CTRPORT_NUMERIC_SOURCES CTRPORT_NUMERIC_SOURCE_COUNT)
        if(NOT CTRPORT_NUMERIC_SOURCE_COUNT EQUAL 2)
            message(FATAL_ERROR "Late numeric caller and regions must both exist")
        endif()
        target_sources(ctrport PRIVATE "${CTRPORT_AOT_DIR}/aot_utold_loop.c" "${CTRPORT_AOT_DIR}/aot_utold_regions.c")
        set_source_files_properties("${CTRPORT_AOT_DIR}/aot_utold_loop.c" PROPERTIES
            COMPILE_OPTIONS "-fno-schedule-insns;-fno-var-tracking;-fno-var-tracking-assignments;-fno-merge-constants")
        set_source_files_properties("${CTRPORT_AOT_DIR}/aot_utold_regions.c" PROPERTIES
            COMPILE_OPTIONS "-fno-schedule-insns;-fno-var-tracking;-fno-var-tracking-assignments;-fno-merge-constants;-fno-fast-math;-ffp-contract=off"
            COMPILE_DEFINITIONS "${CTRPORT_TYPED_DEFS}")
        # freebytes: aot_late.c and aot_utold_loop.c share one aotStoreSlow and aotToInt32Slow (engine/src/aot/vm_aot.h,
        # AOT_LATE_SHARED_*) and call collision_gm14.c's RValue conversions (engine/src/rvalue.h, RVALUE_OTHER_EXTERN);
        # these two files' copies were byte-identical after relocation and their callers' code is unchanged.
        # UNDERTALE Old only: each fold's freed bytes
        # stay a hole in place (late_reserve.ld's holes), filled with cold loading-screen code, so no hot code moves
        # by less than a whole 4 KiB set period. UNDERTALE New keeps its own copies and its bytes.
        if(CTRPORT_TARGET STREQUAL "o3ds")
            set(CTRPORT_LATE_OTHER_DEFS "RValue_toRealOther=Colflip14_toRealOther;RValue_toInt32Other=Colflip14_toInt32Other;RVALUE_OTHER_EXTERN")
            set_property(SOURCE "${CTRPORT_AOT_DIR}/aot_late.c" APPEND PROPERTY COMPILE_DEFINITIONS AOT_LATE_SHARED_DEFINE ${CTRPORT_LATE_OTHER_DEFS})
            set_property(SOURCE "${CTRPORT_AOT_DIR}/aot_utold_loop.c" APPEND PROPERTY COMPILE_DEFINITIONS AOT_LATE_SHARED_EXTERN ${CTRPORT_LATE_OTHER_DEFS})
            # z_asgborder.c (Asgore's sided fire, UNDERTALE late) had a third aotStoreSlow from the same source: it calls
            # aot_late.c's. Not byte-identical: GCC scheduled three blocks differently, with the same live state, memory
            # writes and calls at each join.
            set_property(SOURCE "${ENGINE_DIR}/src/z_asgborder.c" APPEND PROPERTY COMPILE_DEFINITIONS AOT_LATE_SHARED_EXTERN)
        endif()
    endif()
    # UNDERTALE's late-text reclaim leaves aotResolveInlineBindings out of static-table builds
    # (vm_aot_inline.c); it comes back only when the generated code calls it (gmlaot.py emits the call in aot_gen_*.c
    # for a typed region that inlines a script). The default UNDERTALE typed list inlines none.
    foreach(_aot_src IN LISTS CTRPORT_AOT_SOURCES CTRPORT_NUMERIC_SOURCES)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_aot_src}")
        file(STRINGS "${_aot_src}" _aot_binds REGEX "aotResolveInlineBindings\\(" LIMIT_COUNT 1)
        if(_aot_binds)
            set_property(SOURCE "${ENGINE_DIR}/src/vm_aot_inline.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_TYPED_INLINE)
            break()
        endif()
    endforeach()
    if(CTRPORT_TYPED_SOURCES)
        set_source_files_properties(${CTRPORT_TYPED_SOURCES} PROPERTIES COMPILE_OPTIONS "${CTRPORT_TYPED_AOT_OPTIONS}"
                                    COMPILE_DEFINITIONS "${CTRPORT_TYPED_DEFS}")
    endif()
    target_compile_definitions(ctrport PRIVATE CTRPORT_AOT)
    if(CTRPORT_AOT_STRESS)
        target_compile_definitions(ctrport PRIVATE CTRPORT_AOT_STRESS)
    endif()
endif()

# Without them the build falls back to the vendored stb_vorbis, which works but
# decodes in floating point and costs noticeably more CPU.
option(CTRPORT_USE_TREMOR "Decode Ogg Vorbis with Tremor if it is installed" ON)
set(CTRPORT_AUDIO_LIBS "")
if(CTRPORT_USE_TREMOR)
    find_path(TREMOR_INCLUDE_DIR tremor/ivorbisfile.h)
    find_library(TREMOR_LIBRARY vorbisidec)
    find_library(OGG_LIBRARY ogg)
endif()
if(CTRPORT_USE_TREMOR AND TREMOR_INCLUDE_DIR AND TREMOR_LIBRARY AND OGG_LIBRARY)
    message(STATUS "Ogg Vorbis decoder: Tremor (${TREMOR_LIBRARY})")
    target_compile_definitions(ctrport PRIVATE CTRPORT_HAVE_TREMOR)
    target_include_directories(ctrport SYSTEM PRIVATE "${TREMOR_INCLUDE_DIR}")
    set(CTRPORT_AUDIO_LIBS ${TREMOR_LIBRARY} ${OGG_LIBRARY})
else()
    message(STATUS "Ogg Vorbis decoder: stb_vorbis (install 3ds-libvorbisidec and 3ds-libogg for Tremor)")
endif()

# Software H.264 decoding where there's no hardware decoder (the Old 3DS, or an
# emulator without the New 3DS's): openh264's decoder (BSD-2-Clause) built for
# the ARM11. tools/deps/openh264/build.sh fetches and builds it into
# build/deps/openh264/ (libopenh264dec.a and include/), which is used when it is
# there; CTRPORT_OPENH264_DIR names another directory laid out the same way.
# Without it, videos play without pictures where there's no hardware decoder.
# UNDERTALE plays no videos, so it goes without.
option(CTRPORT_VIDEO_OPENH264 "Decode H.264 video in software with openh264 where there's no hardware decoder" ON)
set(CTRPORT_OPENH264_DIR "" CACHE PATH "Directory with libopenh264dec.a and include/codec_api.h (empty: build/deps/openh264)")
set(OPENH264_DIR "${CTRPORT_OPENH264_DIR}")
if(NOT OPENH264_DIR)
    set(OPENH264_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../build/deps/openh264")
endif()
get_filename_component(OPENH264_DIR "${OPENH264_DIR}" ABSOLUTE)
if(CTRPORT_GAME STREQUAL "undertale")
    message(STATUS "Software H.264 decoder: none (UNDERTALE plays no videos)")
elseif(CTRPORT_VIDEO_OPENH264 AND CTRPORT_OPENH264_DIR AND NOT EXISTS "${OPENH264_DIR}/libopenh264dec.a")
    message(FATAL_ERROR "CTRPORT_OPENH264_DIR: no libopenh264dec.a in ${OPENH264_DIR}")
elseif(CTRPORT_VIDEO_OPENH264 AND EXISTS "${OPENH264_DIR}/libopenh264dec.a")
    message(STATUS "Software H.264 decoder: openh264 from ${OPENH264_DIR}")
    target_compile_definitions(ctrport PRIVATE CTRPORT_HAVE_OPENH264)
    target_include_directories(ctrport SYSTEM PRIVATE "${OPENH264_DIR}/include")
    set(CTRPORT_AUDIO_LIBS ${CTRPORT_AUDIO_LIBS} "${OPENH264_DIR}/libopenh264dec.a" stdc++)
    set(CTRPORT_OPENH264_LINKED ON)
elseif(CTRPORT_VIDEO_OPENH264)
    message(STATUS "Software H.264 decoder: none, so no video pictures without the hardware decoder (run tools/deps/openh264/build.sh to fetch and build openh264)")
else()
    message(STATUS "Software H.264 decoder: none (CTRPORT_VIDEO_OPENH264 is off)")
endif()
target_link_libraries(ctrport PRIVATE render2d_shader_data drawskip_data citro3d ${CTRPORT_AUDIO_LIBS} m)
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_libraries(ctrport PRIVATE ctru m benchromfs_mount swkbd_late ctru)
endif()
target_link_options(ctrport PRIVATE "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/release-link.map")
# release-link.objects: the sha256 of this ELF, its map and each object file it loaded, so a reader (link receipts,
# check_layout) can prove an object directory is this link's. Development builds only, not the player's.
if(NOT "$ENV{CTRPORT_PLAYER_BUILD}" STREQUAL "1")
    set(layout_registry_arg "")
    if(NOT CTRPORT_PLAIN_S)
        get_filename_component(layout_registry "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/analysis/late-order.json" ABSOLUTE)
        set(layout_registry_arg "-DLATE_ORDER=${layout_registry}")
        set_property(TARGET ctrport APPEND PROPERTY LINK_DEPENDS "${layout_registry}")
    endif()
    set_property(TARGET ctrport APPEND PROPERTY LINK_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/link_objects.cmake")
    add_custom_command(TARGET ctrport POST_BUILD
        COMMAND "${CMAKE_COMMAND}" "-DELF=$<TARGET_FILE:ctrport>" "-DMAP=${CMAKE_CURRENT_BINARY_DIR}/release-link.map"
                "-DDIR=${CMAKE_CURRENT_BINARY_DIR}" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/release-link.objects"
                ${layout_registry_arg} -P "${CMAKE_CURRENT_SOURCE_DIR}/link_objects.cmake"
        VERBATIM)
endif()

# The heap / linear memory split (source/ctr_memory.c) is worked out from what the load image leaves of the grant, and
# some of its rules switch at a threshold. check_memory_split.cmake stops the build when this ELF is within 4 MB of
# one (UNDERTALE New's image once passed 12 MB and its linear memory fell from 56 to 32 MB unnoticed).
# A CTRPORT_MEMORY_CAP_KB test build splits a different amount, so it is not checked.
if(NOT CTRPORT_MEMORY_CAP_KB)
    if(GAME_WAD_DEFINE STREQUAL "ENABLE_WAD17")
        set(CTRPORT_SPLIT_WAD17 1)
    else()
        set(CTRPORT_SPLIT_WAD17 0)
    endif()
    if(CTRPORT_AOT_MODULES)
        set(CTRPORT_SPLIT_REGION_MB "${CTRPORT_AOT_REGION_MB}")
    else()
        set(CTRPORT_SPLIT_REGION_MB 0)
    endif()
    set_property(TARGET ctrport APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/check_memory_split.cmake")
    add_custom_command(TARGET ctrport POST_BUILD
        COMMAND "${CMAKE_COMMAND}" "-DELF=$<TARGET_FILE:ctrport>" "-DREADELF=${CTRPORT_DKA_BIN}/arm-none-eabi-readelf"
                "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_memory.c" "-DCONSOLE=${CTRPORT_TARGET}"
                "-DWAD17=${CTRPORT_SPLIT_WAD17}" "-DAOT_REGION_MB=${CTRPORT_SPLIT_REGION_MB}"
                "-DCIA80_TILES=${CTRPORT_DR_OLD_CIA80_TILES}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/check_memory_split.cmake"
        VERBATIM)
endif()
# creddodge tbox: drawTextImpl's string test calls the cdReachBox thunk, which passes r9 on as the text
# length. check_cdreach_thunk.cmake proves r9 holds textLen at that call on every build, whatever the compiler, pins or
# profile, and deletes the ELF otherwise, before either package target reads it. 0 B at run time.
if(GAME_WAD_DEFINE STREQUAL "ENABLE_WAD16" AND NOT CTRPORT_PROFILE AND NOT CMAKE_BUILD_TYPE MATCHES "^(Debug|MinSizeRel)$")
    set(CTRPORT_CDREACH_EXPECT 1) # ctr_renderer.c builds the thunk (UNDERTALE without CTRPORT_RENDER_TIMING)
else()
    set(CTRPORT_CDREACH_EXPECT 0)
endif()
set_property(TARGET ctrport APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/check_cdreach_thunk.cmake")
add_custom_command(TARGET ctrport POST_BUILD
    COMMAND "${CMAKE_COMMAND}" "-DELF=$<TARGET_FILE:ctrport>" "-DNM=${CTRPORT_DKA_BIN}/arm-none-eabi-nm"
            "-DOBJDUMP=${CTRPORT_DKA_BIN}/arm-none-eabi-objdump" "-DEXPECT=${CTRPORT_CDREACH_EXPECT}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/check_cdreach_thunk.cmake"
    VERBATIM)
# Hot-text alignment pad. On the Old models, whose 16 KB 4-way
# I-cache has no L2 behind it, shifting the hot code by a few cache lines cost up to 2.4% fps.
# hotpin/<game>-<target>.ld puts the code back at the addresses of the base it was generated from, with zero fill that
# never runs. It only matches the configuration it was made for (plain Release, no openh264), and it only holds until
# the next text change ahead of the hot set.
set(CTRPORT_HOTPIN_LD "${CMAKE_CURRENT_SOURCE_DIR}/hotpin/${GAME_DIR_NAME}-${CTRPORT_TARGET}.ld")
option(CTRPORT_HOTPIN "Link with the hot-text alignment pad when hotpin/ has one for this game and target" ON)
if(NOT CTRPORT_PLAIN_S AND CTRPORT_LAYOUT_PINS_ENABLED AND CTRPORT_HOTPIN AND EXISTS "${CTRPORT_HOTPIN_LD}" AND CMAKE_BUILD_TYPE STREQUAL "Release"
   AND NOT CTRPORT_PROFILE AND NOT CTRPORT_HEAP_PROFILE AND NOT CTRPORT_AOT_STRESS AND NOT CTRPORT_MEMORY_CAP_KB
   AND NOT CTRPORT_OPENH264_LINKED AND NOT CTRPORT_REACH_GATE
   AND CTRPORT_DEBUG_RECORD_FAIL_AFTER STREQUAL "")
    # CMake may hash any object's directory. Expand the platform exclusion by
    # unique filenames so new platform objects still go to .text.pinrest.
    get_target_property(hotpin_sources ctrport SOURCES)
    set(hotpin_names "")
    set(hotpin_platform_names "")
    foreach(source IN LISTS hotpin_sources)
        get_filename_component(name "${source}" NAME)
        string(REGEX REPLACE "\\.[cCSs]$" ".o" name "${name}")
        list(APPEND hotpin_names "${name}")
        get_filename_component(absolute "${source}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
        file(RELATIVE_PATH relative "${CMAKE_CURRENT_SOURCE_DIR}" "${absolute}")
        if(relative MATCHES "^source/" AND name MATCHES "\\.o$")
            list(APPEND hotpin_platform_names "${name}")
        endif()
    endforeach()
    set(CTRPORT_HOTPIN_PLATFORM_OBJECTS "")
    foreach(name IN LISTS hotpin_platform_names)
        set(matches "${hotpin_names}")
        string(REPLACE "." "\\." pattern "${name}")
        list(FILTER matches INCLUDE REGEX "^${pattern}$")
        list(LENGTH matches count)
        if(NOT count EQUAL 1)
            message(FATAL_ERROR "hotpin: ${name} matches ${count} application sources; expected 1")
        endif()
        string(APPEND CTRPORT_HOTPIN_PLATFORM_OBJECTS " */${name}")
    endforeach()
    if(NOT CTRPORT_HOTPIN_PLATFORM_OBJECTS)
        message(FATAL_ERROR "hotpin: no platform objects to exclude")
    endif()
    configure_file("${CTRPORT_HOTPIN_LD}" "${CMAKE_CURRENT_BINARY_DIR}/hotpin.ld" @ONLY)
    ctrport_native_path(CTRPORT_HOTPIN_LD_NATIVE "${CMAKE_CURRENT_BINARY_DIR}/hotpin.ld")
    # The active pad already fills ctrCreateSpriteFromSurface's vacated tail.
    target_compile_definitions(ctrport PRIVATE CTRPORT_TPAGGROW_HOTPIN)
    string(REPLACE "-T ${CTRPORT_LATE_LD_NATIVE} " "-T ${CTRPORT_LATE_LD_NATIVE} -T ${CTRPORT_HOTPIN_LD_NATIVE} "
           CTRPORT_SPECS_NEW "${CTRPORT_SPECS_NEW}")
    # The pad's ASSERTs stop the link when a pinned function would start past its pin. check_hot.cmake then checks
    # that every hot function in the .hot list (engine and libraries included) is still at its address, and deletes
    # the ELF if one moved. Either way the build stops when a text change shifts the hot set.
    # CTRPORT_HOTPIN_CHECK=OFF skips the .hot check, only for the one build that regenerates the list.
    set(CTRPORT_HOTPIN_HOT "${CMAKE_CURRENT_SOURCE_DIR}/hotpin/${GAME_DIR_NAME}-${CTRPORT_TARGET}.hot")
    option(CTRPORT_HOTPIN_CHECK "Check after the link that the pad's hot functions are at their listed addresses" ON)
    set_property(TARGET ctrport APPEND PROPERTY LINK_DEPENDS "${CTRPORT_HOTPIN_LD}" "${CMAKE_CURRENT_BINARY_DIR}/hotpin.ld")
    if(CTRPORT_HOTPIN_CHECK)
        if(NOT EXISTS "${CTRPORT_HOTPIN_HOT}")
            message(FATAL_ERROR "Hot-text alignment pad: hotpin/${GAME_DIR_NAME}-${CTRPORT_TARGET}.ld has no .hot list")
        endif()
        set_property(TARGET ctrport APPEND PROPERTY LINK_DEPENDS "${CTRPORT_HOTPIN_HOT}"
                     "${CMAKE_CURRENT_SOURCE_DIR}/hotpin/check_hot.cmake")
        add_custom_command(TARGET ctrport POST_BUILD
            COMMAND "${CMAKE_COMMAND}" "-DELF=$<TARGET_FILE:ctrport>" "-DNM=${CTRPORT_DKA_BIN}/arm-none-eabi-nm"
                    "-DLIST=${CTRPORT_HOTPIN_HOT}" -P "${CMAKE_CURRENT_SOURCE_DIR}/hotpin/check_hot.cmake"
            VERBATIM)
        message(STATUS "Hot-text alignment pad: hotpin/${GAME_DIR_NAME}-${CTRPORT_TARGET}.ld")
    else()
        message(STATUS "Hot-text alignment pad: hotpin/${GAME_DIR_NAME}-${CTRPORT_TARGET}.ld (no .hot check)")
    endif()
else()
    message(STATUS "Hot-text alignment pad: none")
endif()
file(WRITE "${CTRPORT_SPECS}.new" "${CTRPORT_SPECS_NEW}")
configure_file("${CTRPORT_SPECS}.new" "${CTRPORT_SPECS}" COPYONLY)

# ===[ .3dsx ]===
# Placeholder art drawn by assets/make_art.py: one icon and banner per game and target.
option(CTRPORT_SMDH_SHOP_TEST "Use the SHOP SPLIT TEST title on the shop playtest package" OFF)
if(CTRPORT_SMDH_SHOP_TEST AND NOT CTRPORT_PLAY_TEST)
    message(FATAL_ERROR "CTRPORT_SMDH_SHOP_TEST requires the playtest recipe")
endif()
if(CTRPORT_GAME STREQUAL "undertale")
    set(APP_NAME "UNDERTALE")
    if(CTRPORT_SMDH_SHOP_TEST)
        set(APP_NAME "SHOP SPLIT TEST")
    elseif(CTRPORT_FIGHTGAL)
        # The private encounter gallery (build.sh fightgal) on build.sh's playtest recipe: its own title beside that build's.
        set(APP_NAME "UT GALLERY (playtest)")
    elseif(CTRPORT_PLAY_TEST)
        # A title of its own: HOME and the Homebrew Launcher tell a playtest package
        # from a release. The shop package keeps its own title above; release titles are unchanged.
        set(APP_NAME "UNDERTALE (playtest)")
    endif()
else()
    set(APP_NAME "deltarune-3ds (unofficial)")
endif()
set(CTRPORT_3DSX_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${RELEASE_PACKAGE_STEM}.3dsx")
include("${CMAKE_CURRENT_SOURCE_DIR}/legal.cmake")
# Description and build identity are generated only in SMDH, never in the ELF.
set(CTRPORT_SMDH_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/smdh.cmake")
set(CTRPORT_SMDH_ARGS "-DROOT=${CMAKE_CURRENT_SOURCE_DIR}/../.." "-DGAME=${CTRPORT_GAME}"
    "-DMODEL=${CTRPORT_TARGET}" "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}" "-DREBUILD_IDENTITY=${CTRPORT_REBUILD_IDENTITY}"
    "-DRELEASE_LABEL=${CTRPORT_SMDH_RELEASE_LABEL}")
set(APP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon-${GAME_DIR_NAME}-${CTRPORT_TARGET}.png")
set(APP_BANNER "${CMAKE_CURRENT_SOURCE_DIR}/assets/banner-${GAME_DIR_NAME}-${CTRPORT_TARGET}.png")

# Enabled by build.sh only for the measured GOG data digest; Steam retains the original link and bodies.
set(CTRPORT_GOG_DEFINE_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_data_version.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_pixgrid.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/z_argcrash.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/z_itemverdict.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/z_labguard.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/z_storepack.c")
# The DELTARUNE source export omits the UNDERTALE-only compatibility implementation.
if(CTRPORT_GAME STREQUAL "undertale" OR EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/source/z_gogut.c")
    list(APPEND CTRPORT_GOG_DEFINE_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/source/z_gogut.c")
endif()
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_GOG_COMPAT)
    set_property(SOURCE ${CTRPORT_GOG_DEFINE_SOURCES} APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_GOG_COMPAT)
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrChapters_init,--wrap=CtrChapters_returnToLauncher,--wrap=CtrPack_romfsName)
endif()
option(CTRPORT_TOUCH_ORIGINAL_TABLE "Use the draw placement table generated from verified UNDERTALE data by build.sh" OFF)
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TOUCH_ORIGINAL_TABLE)
    set(touch_original_dir "${CMAKE_CURRENT_BINARY_DIR}/touch-original")
    if(NOT EXISTS "${touch_original_dir}/draws.inc")
        message(FATAL_ERROR "Original battle touch requires the generated touch-original/draws.inc")
    endif()
    set(touch_original_source "${CMAKE_CURRENT_SOURCE_DIR}/source/z_touch_original.c")
    set_property(SOURCE "${touch_original_source}" APPEND PROPERTY INCLUDE_DIRECTORIES "${touch_original_dir}")
    set_property(SOURCE "${touch_original_source}" APPEND PROPERTY COMPILE_DEFINITIONS
        CTRPORT_TOUCH_ORIGINAL_TABLE="draws.inc")
endif()
# datarefuse: UNDERTALE builds only from an unmodified Steam or
# GOG data.win. build.sh passes that file's size after tools/aot/data_versions.py --build-input checked it against the
# known rows (and refused anything else); the data-version tables then keep only that row (DATA_VERSION_SIZE,
# source/ctr_data_version.h), so any other data.win, another known copy too, is unknown on the console: the RomFS
# tables are made from the input. main.c's data-version notice goes to source/z_datarefuse.c (its one CtrNotice_report
# call; main.c's code changes only that branch target): a warning the player continues past with A, or a stop when
# data.win can't be read. Empty (no data found when building): every known row stays.
set(CTRPORT_DATA_SIZE "" CACHE STRING "Size of the UNDERTALE data.win the build was made from (build.sh; empty: any known one)")
if(CTRPORT_GAME STREQUAL "undertale")
    if(CTRPORT_DATA_SIZE)
        if(NOT CTRPORT_DATA_SIZE MATCHES "^[1-9][0-9]*$")
            message(FATAL_ERROR "CTRPORT_DATA_SIZE must be a data.win size in bytes, not '${CTRPORT_DATA_SIZE}'")
        endif()
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_data_version.c"
            "${CMAKE_CURRENT_SOURCE_DIR}/source/z_gogut.c" APPEND PROPERTY COMPILE_DEFINITIONS
            CTRPORT_DATA_SIZE=${CTRPORT_DATA_SIZE}ULL)
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CtrNotice_report=CtrDataRefuse_report)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_datarefuse.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CtrNotice_report=CtrDrop_confirmDataPaused)
    # crash.txt and each hang.txt report start with the unsupported data.win's line: the three report
    # writers' file writes go to z_datarefuse.c, which writes the line ahead of a report. Only these call targets change.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_argcrash.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_lab.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_watchdog.c" APPEND PROPERTY COMPILE_DEFINITIONS
        FSFILE_Write=CtrDataRefuse_reportWrite)
    # An unknown data.win never gets offkill.bin/offdoom.bin's early destroys (build-input object numbers, z_datarefuse.c).
    target_link_options(ctrport PRIVATE -Wl,--wrap=OffKill_roomChange)
endif()
set(APP_BANNER_AUDIO "${CMAKE_CURRENT_SOURCE_DIR}/assets/banner.wav")
set(CTRPORT_PUBLISH_HOME "" CACHE PATH "Verified HOME inputs for a prebuilt download or its lab twin")
if(CTRPORT_PUBLISH AND NOT CTRPORT_PUBLISH_HOME)
    message(FATAL_ERROR "publish needs the staged HOME inputs (build.sh publish)")
endif()
if(CTRPORT_PUBLISH_HOME)
    set(APP_ICON "${CTRPORT_PUBLISH_HOME}/icon-${GAME_DIR_NAME}-${CTRPORT_TARGET}.png")
    set(APP_BANNER "${CTRPORT_PUBLISH_HOME}/banner-${GAME_DIR_NAME}-${CTRPORT_TARGET}.png")
    set(APP_BANNER_AUDIO "${CTRPORT_PUBLISH_HOME}/banner.wav")
    foreach(asset IN ITEMS "${APP_ICON}" "${APP_BANNER}" "${APP_BANNER_AUDIO}")
        if(NOT EXISTS "${asset}")
            message(FATAL_ERROR "missing staged HOME input: ${asset}")
        endif()
    endforeach()
endif()

# Check at every build, including after a commit without reconfiguration. The
# helper rewrites its output only when metadata, icon or packaging tool changes.
add_custom_target(ctrport_smdh
    COMMAND "${CMAKE_COMMAND}" ${CTRPORT_SMDH_ARGS} "-DMODE=3dsx" "-DTOOL=${CTR_SMDHTOOL_EXE}"
        "-DNAME=${APP_NAME}" "-DICON=${APP_ICON}"
        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/ctrport.smdh" -P "${CTRPORT_SMDH_SCRIPT}"
    BYPRODUCTS "${CMAKE_CURRENT_BINARY_DIR}/ctrport.smdh"
    DEPENDS ctrport_build_id "${APP_ICON}" "${CTRPORT_SMDH_SCRIPT}"
    VERBATIM)
set(CTRPORT_ROMFS_RAW "${CMAKE_CURRENT_BINARY_DIR}/canonical.romfs")
set(CTRPORT_ROMFS_IVFC "${CMAKE_CURRENT_BINARY_DIR}/canonical.ivfc")
if(CTRPORT_AOT_MODULES)
    include("${CMAKE_CURRENT_SOURCE_DIR}/aot/aot_modules.cmake")
else()
    # ctr_create_3dsx accepts directories only; feed the shared canonical image directly.
    add_custom_command(OUTPUT "${CTRPORT_3DSX_OUTPUT}"
        COMMAND "${CTR_3DSXTOOL_EXE}" "$<TARGET_FILE:ctrport>" "${CTRPORT_3DSX_OUTPUT}"
                "--smdh=${CMAKE_CURRENT_BINARY_DIR}/ctrport.smdh" "--romfs=${CTRPORT_ROMFS_RAW}"
        DEPENDS ctrport "${CMAKE_CURRENT_BINARY_DIR}/ctrport.smdh" "${CTRPORT_ROMFS_RAW}"
        VERBATIM)
    add_custom_target(ctrport_3dsx ALL DEPENDS "${CTRPORT_3DSX_OUTPUT}")
    dkp_set_target_file(ctrport_3dsx "${CTRPORT_3DSX_OUTPUT}")
    add_custom_command(OUTPUT "${CTRPORT_3DSX_OUTPUT}" APPEND
        DEPENDS "${CTRPORT_ROMFS_DIR}/bench_scenes.txt" "${COVERAGE_ROMFS_FILE}")
endif()
if(BTNPROMPT_ROMFS_FILES)
    add_custom_command(OUTPUT "${CTRPORT_3DSX_OUTPUT}" APPEND DEPENDS ${BTNPROMPT_ROMFS_FILES})
endif()
if(LOADSCREEN_ROMFS_FILES)
    add_custom_command(OUTPUT "${CTRPORT_3DSX_OUTPUT}" APPEND DEPENDS ${LOADSCREEN_ROMFS_FILES})
endif()
# repack (ctr_repack.inc, DELTARUNE on New 3DS) moves the new room's tile marks onto its new tiles before the room
# change's hidden load (z_roomload.c's call), so that load reads them. On UNDERTALE utstall wraps the same call.
if(CTRPORT_GAME STREQUAL "deltarune" AND CTRPORT_TARGET STREQUAL "n3ds")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrTextures_roomLoadFinish)
endif()
# Test builds (build.sh repacktest=<folder>): repack's files (tools/repack/repack.py, made from the player's own cache)
# go into romfs/repack/<data.win folder>/, and diag/ctr_repack_test.c copies them into the cache folder at startup
# (repack.bin as repack.tst, the name test builds read; its sections are last in late text), so a
# hardware row needs no SD step. Never in a release build; built from files outside the repository.
set(CTRPORT_REPACK_TEST_DIR "" CACHE PATH "Folder of <data.win folder>/ repack files for a test build's RomFS (build.sh repacktest=)")
file(REMOVE_RECURSE "${CTRPORT_ROMFS_DIR}/repack")
if(CTRPORT_REPACK_TEST_DIR)
    if(NOT IS_DIRECTORY "${CTRPORT_REPACK_TEST_DIR}")
        message(FATAL_ERROR "repacktest: ${CTRPORT_REPACK_TEST_DIR} is not a folder")
    endif()
    file(GLOB_RECURSE REPACK_TEST_SOURCES RELATIVE "${CTRPORT_REPACK_TEST_DIR}" "${CTRPORT_REPACK_TEST_DIR}/*/*")
    set(REPACK_TEST_ROMFS_FILES "")
    foreach(f IN LISTS REPACK_TEST_SOURCES)
        configure_file("${CTRPORT_REPACK_TEST_DIR}/${f}" "${CTRPORT_ROMFS_DIR}/repack/${f}" COPYONLY)
        list(APPEND REPACK_TEST_ROMFS_FILES "${CTRPORT_ROMFS_DIR}/repack/${f}")
    endforeach()
    add_custom_command(OUTPUT "${CTRPORT_3DSX_OUTPUT}" APPEND DEPENDS ${REPACK_TEST_ROMFS_FILES})
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_REPACK_TEST=1)
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_repack_test.c")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_repack_test.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_REPACK_TEST=1)
endif()
add_custom_command(OUTPUT "${CTRPORT_3DSX_OUTPUT}" APPEND DEPENDS ${RELEASE_LEGAL_FILES})
# The font and item verdict tables (romfs/fonts/*.dtfv, *.dtiv): build.sh writes them after configuring, with
# tools/aot/fontverdict.py, which rewrites fonts-inputs.txt beside the RomFS whenever it rewrites them. A new table
# repacks the .3dsx and the .cia. Made empty here when missing, so that a build without them has the file too.
set(CTRPORT_FONT_TABLES_STAMP "${CMAKE_CURRENT_BINARY_DIR}/fonts-inputs.txt")
if(NOT EXISTS "${CTRPORT_FONT_TABLES_STAMP}")
    file(WRITE "${CTRPORT_FONT_TABLES_STAMP}" "")
endif()
add_custom_command(OUTPUT "${CTRPORT_3DSX_OUTPUT}" APPEND DEPENDS "${CTRPORT_FONT_TABLES_STAMP}")
add_dependencies(ctrport_3dsx legal_texts ctrport_smdh)

# ===[ .cia ]===
# makerom (Project_CTR) and bannertool are not part of devkitPro; docs/building-cia.md says where to get them. Without
# them the `cia` target only prints a note, so the .3dsx build is unaffected.
find_program(MAKEROM_EXE NAMES makerom HINTS "${DEVKITPRO}/tools/bin")
find_program(BANNERTOOL_EXE NAMES bannertool HINTS "${DEVKITPRO}/tools/bin")
set(CIA_RSF "${CMAKE_CURRENT_SOURCE_DIR}/cia/${CTRPORT_TARGET}.rsf")
set(CIA_EXTRA_DEPENDS "")
# Use the same sorted payload as the 3dsx, wrapped in an IVFC hash tree.
set(CIA_EXTRA_DEPENDS ${CTRPORT_AOT_MODULE_FILES} "${CTRPORT_ROMFS_DIR}/bench_scenes.txt"
    "${COVERAGE_ROMFS_FILE}" ${BTNPROMPT_ROMFS_FILES} ${LOADSCREEN_ROMFS_FILES} "${CTRPORT_FONT_TABLES_STAMP}"
    ${REPACK_TEST_ROMFS_FILES})
set(CIA_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${RELEASE_PACKAGE_STEM}.cia")

if(MAKEROM_EXE)
    # makerom v0.19.0 drops the minor part of the title version (Project_CTR issue #169), so 0.1.0 comes out as 0.0.0.
    execute_process(COMMAND "${MAKEROM_EXE}" OUTPUT_VARIABLE MAKEROM_BANNER ERROR_VARIABLE MAKEROM_BANNER)
    if(MAKEROM_BANNER MATCHES "MAKEROM v([0-9.]+)")
        set(MAKEROM_VERSION "${CMAKE_MATCH_1}")
        if(MAKEROM_VERSION VERSION_EQUAL 0.19.0)
            message(WARNING "makerom ${MAKEROM_VERSION} writes a wrong .cia title version; use v0.18.4")
        endif()
    endif()
endif()

if(MAKEROM_EXE AND BANNERTOOL_EXE)
    set(CIA_SMDH_FLAGS "visible,allow3d,recordusage")
    if(CTRPORT_TARGET STREQUAL "n3ds")
        # The Old 3DS HOME Menu refuses to start it instead of running it in a memory mode it wasn't built for.
        string(APPEND CIA_SMDH_FLAGS ",new3ds")
    endif()

    add_custom_target(ctrport_cia_icon
        COMMAND "${CMAKE_COMMAND}" ${CTRPORT_SMDH_ARGS} "-DMODE=cia" "-DTOOL=${BANNERTOOL_EXE}"
            "-DNAME=${APP_NAME}" "-DICON=${APP_ICON}" "-DFLAGS=${CIA_SMDH_FLAGS}"
            "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/ctrport.icn" -P "${CTRPORT_SMDH_SCRIPT}"
        BYPRODUCTS "${CMAKE_CURRENT_BINARY_DIR}/ctrport.icn"
        DEPENDS ctrport_build_id "${APP_ICON}" "${CTRPORT_SMDH_SCRIPT}"
        VERBATIM)
    add_custom_command(OUTPUT ctrport.bnr
        COMMAND "${BANNERTOOL_EXE}" makebanner -i "${APP_BANNER}" -a "${APP_BANNER_AUDIO}" -o ctrport.bnr
        DEPENDS "${APP_BANNER}" "${APP_BANNER_AUDIO}"
        VERBATIM
    )
    add_custom_command(OUTPUT "${CIA_OUTPUT}"
        COMMAND "${MAKEROM_EXE}" -f cia -o "${CIA_OUTPUT}" -target t -exefslogo
                -rsf "${CIA_RSF}" -elf "$<TARGET_FILE:ctrport>"
                -icon ctrport.icn -banner ctrport.bnr -romfs "${CTRPORT_ROMFS_IVFC}"
                -major ${RELEASE_CIA_MAJOR} -minor ${RELEASE_CIA_MINOR} -micro ${RELEASE_CIA_PATCH}
                "-DAPP_TITLE=${CIA_TITLE}" "-DAPP_PRODUCT_CODE=${CIA_PRODUCT_CODE}" "-DAPP_UNIQUE_ID=${CIA_UNIQUE_ID}"
                "-DAPP_SYSTEM_MODE=${CIA_O3DS_MEMORY}" "-DAPP_SYSTEM_MODE_EXT=${CTRPORT_N3DS_MEMORY}"
        DEPENDS ctrport "${CIA_RSF}" "${CMAKE_CURRENT_BINARY_DIR}/ctrport.icn" "${CMAKE_CURRENT_BINARY_DIR}/ctrport.bnr"
                ${CIA_EXTRA_DEPENDS} ${RELEASE_LEGAL_FILES} "${CTRPORT_ROMFS_IVFC}"
        COMMENT "Building CIA ${CIA_OUTPUT}"
        VERBATIM
    )
    add_custom_target(cia DEPENDS "${CIA_OUTPUT}")
    add_dependencies(cia legal_texts ctrport_cia_icon)
    if(CTRPORT_AOT_MODULES)
        # The modules are linked by aotm_modules only: a parallel build would otherwise link them twice at once.
        add_dependencies(cia aotm_modules)
    endif()
else()
    set(CIA_MISSING "")
    if(NOT MAKEROM_EXE)
        list(APPEND CIA_MISSING makerom)
    endif()
    if(NOT BANNERTOOL_EXE)
        list(APPEND CIA_MISSING bannertool)
    endif()
    string(REPLACE ";" " and " CIA_MISSING "${CIA_MISSING}")
    set(CIA_SKIP_NOTE "CIA packaging skipped: ${CIA_MISSING} not found in ${DEVKITPRO}/tools/bin or PATH")
    message(WARNING "${CIA_SKIP_NOTE}. The .3dsx still builds.")
    add_custom_target(cia COMMAND "${CMAKE_COMMAND}" -E echo "${CIA_SKIP_NOTE}" VERBATIM)
endif()
# Preserve 3DSX-before-CIA ordering in one Make walk, including shared verification.
add_dependencies(cia ctrport_3dsx)
add_custom_target(ctrport_packages)
add_dependencies(ctrport_packages cia)

# Choose the palette retry hooks for the Old binary once at link time.
# The New binary keeps main's calls and loading policy with no runtime test.
if(CTRPORT_TARGET STREQUAL "o3ds")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrTextures_beginFrame,--wrap=CtrTextures_lendBudget)
endif()

# Private Old reference: save the original renderer assembly.
include("${CMAKE_CURRENT_SOURCE_DIR}/screenmovestamp.cmake")
get_target_property(vine_delegate ctrport C_COMPILER_LAUNCHER)
if(NOT CTRPORT_PYTHON_EXECUTABLE)
  message(FATAL_ERROR "Diagnostic launcher requires the qualified host Python")
endif()
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY OBJECT_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_smart_region_axes.inc")
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/source/vine_old_observer.inc" "${CMAKE_CURRENT_SOURCE_DIR}/source/vine_new_retain.inc" "${CMAKE_CURRENT_SOURCE_DIR}/source/drpix_replay.inc")
# titancpu L1's late code, and the launcher's own routing tables (a changed route recompiles the renderer).
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/source/vine_titancpu.inc"
             "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/analysis/vine_old_observer_compile.py" "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/analysis/vine_old_parent.py")
set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/analysis/vine_old_observer_compile.py;${vine_delegate};--")
if(CTRPORT_GAME STREQUAL "deltarune" AND CTRPORT_RELEASE_SOURCE_URL AND CMAKE_BUILD_TYPE STREQUAL "Release"
   AND NOT CTRPORT_PROFILE AND NOT CTRPORT_HEAP_PROFILE AND NOT CTRPORT_FREEWINS)
    # The atlas and spare calls now reach the generation fences. Keep the two
    # original queue definitions and their input placements in the release.
    target_link_options(ctrport PRIVATE -Wl,--undefined=C3D_FrameSync,--undefined=CtrGpu_waitDraws)
endif()

# The room plan (roomplan): source/z_roomplan.c gives each room without a rooms.dtm record the plan's first tiles
# (tools/roomplan/build_plan.py, made by build.sh from the player's data.win), and leaves rooms still as planned out of
# rooms.dtm; phase 2 reads the scene's code entries back at the room change where the bytecode lives on file (Old).
# Late code only; wrapped, so the boot check, the texture cache and the tile reader keep their code. UNDERTALE:
# romfs:/roomplan/undertale.dtp, seeded after CtrTextures_init. DELTARUNE: romfs:/roomplan/<chapter folder>.dtp, one per
# chapter, seeded at CtrTextures_init's CtrMemory_setHeapReliever call (pixpress wraps CtrTextures_init there).
set(CTRPORT_ROOMPLAN_FILE "" CACHE FILEPATH "The UNDERTALE room plan for the RomFS (build.sh makes it; empty: none)")
set(CTRPORT_MUSAHEAD_FILE "" CACHE FILEPATH "UNDERTALE battle music table derived with the room plan")
set(CTRPORT_ROOMPLAN_DIR "" CACHE PATH "The DELTARUNE room plans (<chapter folder>.dtp) for the RomFS (build.sh makes them; empty: none)")
option(CTRPORT_ROOMPLAN_RECORDER "Record each room visit's draws, tiles and code reads (debug: the room plan campaign)" OFF)
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_roomplan.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
if(CTRPORT_GAME STREQUAL "undertale")
    # CtrDataVersion_check: roomplan is a link of its chain (source/ctr_wrap_chain.h), wrapped once above.
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrTextures_init,--wrap=CtrTileReader_writeFile)
    if(CTRPORT_MUSAHEAD_FILE AND CTRPORT_USE_TREMOR AND TREMOR_INCLUDE_DIR AND TREMOR_LIBRARY AND OGG_LIBRARY)
        configure_file("${CTRPORT_MUSAHEAD_FILE}" "${CMAKE_CURRENT_BINARY_DIR}/generated/musahead_generated.h" COPYONLY)
        foreach(source z_musahead.c z_utstall.c ctr_audio_system.c)
            set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/${source}" APPEND PROPERTY
                COMPILE_DEFINITIONS CTRPORT_MUSAHEAD)
        endforeach()
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_musahead.c" APPEND PROPERTY
            INCLUDE_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR}/generated")
    endif()
    # Phase 2: the scene's code entries are read back at the room change where the bytecode lives on file (Old).
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrRenderer_prefetchRoom)
    if(CTRPORT_ROOMPLAN_FILE)
        configure_file("${CTRPORT_ROOMPLAN_FILE}" "${CTRPORT_ROMFS_DIR}/roomplan/undertale.dtp" COPYONLY)
        add_custom_command(OUTPUT "${CTRPORT_3DSX_OUTPUT}" APPEND DEPENDS "${CTRPORT_ROMFS_DIR}/roomplan/undertale.dtp")
    else()
        file(REMOVE "${CTRPORT_ROMFS_DIR}/roomplan/undertale.dtp")
    endif()
else()
    # CtrDataVersion_check: roomplan is a link of its chain (source/ctr_wrap_chain.h), wrapped once above.
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=CtrMemory_setHeapReliever,--wrap=CtrTileReader_writeFile,--wrap=CtrRenderer_prefetchRoom)
    file(GLOB roomplan_stale "${CTRPORT_ROMFS_DIR}/roomplan/*.dtp")
    if(roomplan_stale)
        file(REMOVE ${roomplan_stale})
    endif()
    if(CTRPORT_ROOMPLAN_DIR)
        file(GLOB roomplan_files "${CTRPORT_ROOMPLAN_DIR}/*.dtp")
        foreach(roomplan_file IN LISTS roomplan_files)
            get_filename_component(roomplan_name "${roomplan_file}" NAME)
            configure_file("${roomplan_file}" "${CTRPORT_ROMFS_DIR}/roomplan/${roomplan_name}" COPYONLY)
            add_custom_command(OUTPUT "${CTRPORT_3DSX_OUTPUT}" APPEND DEPENDS "${CTRPORT_ROMFS_DIR}/roomplan/${roomplan_name}")
        endforeach()
    endif()
endif()
# The phase plan (phaseplan, DELTARUNE only; source/z_phaseplan.c, wired with RoomLoad_collect's wrap above).
set(CTRPORT_PHASEPLAN_FILE "" CACHE FILEPATH "The phase plan for the RomFS (build.sh makes it; empty: none)")
if(CTRPORT_PHASEPLAN_FILE AND CTRPORT_GAME STREQUAL "deltarune")
    configure_file("${CTRPORT_PHASEPLAN_FILE}" "${CTRPORT_ROMFS_DIR}/roomplan/phases.dtph" COPYONLY)
    add_custom_command(OUTPUT "${CTRPORT_3DSX_OUTPUT}" APPEND DEPENDS "${CTRPORT_ROMFS_DIR}/roomplan/phases.dtph")
else()
    file(REMOVE "${CTRPORT_ROMFS_DIR}/roomplan/phases.dtph")
endif()
# The sound plan (utsfx, UNDERTALE only): source/z_utsfx.c copies the sounds each scene plays into the SFX cache at
# the room change, in the frame that isn't shown (tools/roomplan/build_sfxplan.py, made by build.sh from the player's
# data.win, as romfs:/roomplan/undertale-sfx.dtp). Late code only; CtrRenderer_skipPresent is wrapped, so main.c keeps
# its code, and CtrDataVersion_check's chain has a link for it (source/ctr_wrap_chain.h).
set(CTRPORT_SFXPLAN_FILE "" CACHE FILEPATH "The UNDERTALE sound plan for the RomFS (build.sh makes it; empty: none)")
set(CTRPORT_LAYOUT_SCENES_FILE "" CACHE FILEPATH "The UNDERTALE scene table for the RomFS (build.sh makes it; empty: none)")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_utsfx.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_freebies.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrRenderer_skipPresent)
    if(NOT CTRPORT_RELEASE_SOURCE_URL)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_benchfid_window.c"
                            "${CMAKE_CURRENT_SOURCE_DIR}/source/z_utsfx.c"
                     APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_SONGAHEAD_LAB)
    endif()
    # usstop (UT-002): shutdownAudio's CtrReadAhead_shutdown call first holds the sound plan's worker idle
    # (source/ctr_audio_system.c's end). Wrapped, so shutdownAudio keeps its code; DELTARUNE has no worker. A copy
    # still under way after its wait keeps the heap: the exit's owner decides at aptExit, and svcExitProcess calls
    # a return address set aside there (exit trail builds chain aptExit after z_exittrail.c's wrap).
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrReadAhead_shutdown,--wrap=aptExit,--wrap=svcExitProcess)
    # freebies (source/z_freebies.c): restarting the room into another planned scene gets the room load. Wrapped, so the
    # runner, main.c and z_utstall.c keep their code; DELTARUNE compiles the file empty and wraps nothing.
    target_link_options(ctrport PRIVATE -Wl,--wrap=Runner_handlePendingRoomChange,--wrap=RoomPlan_utstallPlan)
    if(CTRPORT_TARGET STREQUAL "o3ds")
        target_link_options(ctrport PRIVATE -Wl,--wrap=CtrTextures_roomLoadedOld)
    endif()
    if(CTRPORT_SFXPLAN_FILE)
        configure_file("${CTRPORT_SFXPLAN_FILE}" "${CTRPORT_ROMFS_DIR}/roomplan/undertale-sfx.dtp" COPYONLY)
        add_custom_command(OUTPUT "${CTRPORT_3DSX_OUTPUT}" APPEND DEPENDS "${CTRPORT_ROMFS_DIR}/roomplan/undertale-sfx.dtp")
    else()
        file(REMOVE "${CTRPORT_ROMFS_DIR}/roomplan/undertale-sfx.dtp")
    endif()
endif()
# roomstall (build.sh "roomstall", UNDERTALE tests only, never a release): source/z_roomstall.c
# times each room payload read and the log file's writes, and adds two run-time switches (--ini roomstall_cache=N,
# --ini roomstall_flush=S; off unless given). Late code and wraps only; ctr_bench_io.c's stdio wraps call it.
option(CTRPORT_ROOMSTALL "Lab spike: room payload and log write timing, payload cache and log flush switches" OFF)
if(CTRPORT_ROOMSTALL)
    if(NOT CTRPORT_GAME STREQUAL "undertale" OR CTRPORT_PACER_CSV_DIAG OR CTRPORT_RELEASE_SOURCE_URL)
        message(FATAL_ERROR "roomstall is an UNDERTALE lab build: never a release (CTRPORT_RELEASE_SOURCE_URL), "
            "without pacer-csv-diag")
    endif()
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_roomstall.c")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_bench_io.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_benchfid_window.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_ROOMSTALL)
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=DataWin_loadRoomPayloadSized,--wrap=BinaryReader_beginRoomWindow,--wrap=CtrLog_flushSoon)
endif()
# bootfast (UNDERTALE, source/z_bootfast.c says why): data.win's parse reads its chunks ahead on a
# thread (engine/src/data_win.c's UNDERTALE console hooks; Old and New), and big scripts' bytecode is kept through the
# move to cache/bytecode.bin (z_btlentry.c's CtrCodeVerify_move; Old). No wrap. Storyfill (CTRPORT_STORYFILL, UNDERTALE
# Old, as fightload's builds): the boot's story room waits for its first frame's tiles only and fills in the rest while
# it plays; the setting storyfill (settings.ini or --ini) turns it off (0; 1, the default). Hooks in z_utstall.c,
# z_newgame.c, ctr_textures.c, ctr_tile_reader.c and z_benchfid_window.c, a save-chain link in ctr_wrap_chain.h. The lab
# build word "bootfast" (CTRPORT_BOOTFAST, never a release) puts the read-ahead and the kept bytecode behind --ini
# bootfast=MASK (0 by default), logs the story's fill-in and closes, and keeps the lab boot trail's file open.
if(CTRPORT_GAME STREQUAL "undertale")
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_bootfast.c")
endif()
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds" AND NOT CTRPORT_ROOMPLAN_RECORDER)
    target_compile_definitions(ctrport PRIVATE CTRPORT_STORYFILL)
endif()
option(CTRPORT_BOOTFAST "Lab spike: boot-time levers behind --ini bootfast=MASK" OFF)
if(CTRPORT_BOOTFAST)
    if(NOT CTRPORT_GAME STREQUAL "undertale" OR CTRPORT_RELEASE_SOURCE_URL)
        message(FATAL_ERROR "bootfast is an UNDERTALE lab build: never a release (CTRPORT_RELEASE_SOURCE_URL)")
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_bootfast.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_textures.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_utstall.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_newgame.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_boot_trail.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_benchfid_window.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_tile_reader.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_BOOTFAST)
endif()
set(CTRPORT_AUDHANDLE_LENGTHS_FILE "" CACHE FILEPATH "UNDERTALE game-step audio durations")
if(CTRPORT_GAME STREQUAL "undertale")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY
        COMPILE_DEFINITIONS "Hitcheck_createRunner=Audhandle_createRunner")
    # audioid: ctr_audioid.inc counts the backend's silent voice refusals and stolen streams at their sites and
    # publishes them with the [audit] window lines, before each bench scene's line and at the session's end, marking
    # a count shown only when the log took its line (--wrap=CtrExit_postRecord: postLine's one call).
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=CtrAudio_menuSound,--wrap=Sa_reportWindow,--wrap=Sa_reportExit,--wrap=CtrBench_lateSceneStart
        -Wl,--wrap=CtrExit_postRecord)
    if(CTRPORT_AUDHANDLE_LENGTHS_FILE)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_audio_system.c" APPEND PROPERTY
            COMPILE_DEFINITIONS CTRPORT_AUDHANDLE_REQUIRED=1)
        configure_file("${CTRPORT_AUDHANDLE_LENGTHS_FILE}" "${CTRPORT_ROMFS_DIR}/audio/undertale.asl" COPYONLY)
        add_custom_command(OUTPUT "${CTRPORT_3DSX_OUTPUT}" APPEND DEPENDS "${CTRPORT_ROMFS_DIR}/audio/undertale.asl")
    else()
        file(REMOVE "${CTRPORT_ROMFS_DIR}/audio/undertale.asl")
    endif()
endif()
# source/z_drresid.c reads romfs:/roomplan/tracks.dtp
# (tools/roomplan/build_tracks.py, made by build.sh) and wraps CtrTextures_beginFrame:
# The New builds wrap frame begin for room residency (DELTARUNE) or tile load counters (UNDERTALE).
# The palette retry and recorder builds already provide that hook.
if(CTRPORT_TARGET STREQUAL "n3ds" AND NOT CTRPORT_ROOMPLAN_RECORDER)
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrTextures_beginFrame)
endif()
# z_drresid.c wraps CtrRoomload_prefetchRoom,
# which nothing else wraps there; the flowcode probe build does, so it goes without.
# OFF builds without it.
option(CTRPORT_FLOWERHW_COLD "Finish the first room's seed after a save or chapter load, on DELTARUNE New" ON)
if(CTRPORT_FLOWERHW_COLD AND NOT CTRPORT_FLOWCODE AND CTRPORT_GAME STREQUAL "deltarune" AND CTRPORT_TARGET STREQUAL "n3ds"
   AND NOT CTRPORT_ROOMPLAN_RECORDER)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_drresid.c" APPEND PROPERTY
        COMPILE_DEFINITIONS CTRPORT_FLOWERHW_COLD)
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrRoomload_prefetchRoom)
endif()
# flowstream (UNDERTALE Old): source/z_flowstream.c, the background refill of plan tiles evicted in play (late code
# only; every other build compiles it empty). Small rather than fast: once a frame, and on the reader once a refill read.
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_flowstream.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_drresid.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
# flowstream (UNDERTALE Old): the define that compiles z_flowstream.c. A refill's tile read is
# admitted with the promotion reserve (4 MiB there) and allocated with heap relief off: ctr_tile_reader.c's heapFree
# mallinfo, perform's header parse and its malloc call z_flowstream.c's late hooks instead (CTR_READ_*; every other build
# compiles the original calls). Its page file opens go through a hook too (the game thread's wait never
# opens or reads for the refill read), and ctr_textures.c gets CtrTextures_flowstreamInstall (late code at its end).
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_tile_reader.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_flowstream.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_textures.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_FLOWSTREAM_READ)
endif()
# btlentry (UNDERTALE Old): source/z_btlentry.c reads a battle group's planned tiles on the reader during the encounter
# animation, before the room change (late code only; every other build compiles it empty). It wraps flowstream's
# once-a-frame call and its five reader hooks; the wrapped calls are in z_utstall.c and ctr_tile_reader.c. It also reads
# the battle's code, and wraps main.c's DataWin_moveBytecodeToFile call for the bytecode file's path.
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_btlentry.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_storyentry.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds" AND NOT CTRPORT_ROOMPLAN_RECORDER)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_btlentry.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_FLOWSTREAM_READ)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CtrPacer_logLevelStats=CtrStoryEntry_logLevelStats)
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrFlowstream_collect,--wrap=CtrFlowstream_readHeader,--wrap=CtrFlowstream_readMallinfo,--wrap=CtrFlowstream_readMalloc
        -Wl,--wrap=CtrFlowstream_gameFile,--wrap=CtrFlowstream_openFile,--wrap=DataWin_moveBytecodeToFile
        -Wl,--wrap=rename) # z_btlentry.c's end: the bytecode file read back as it is written
    # utfade (z_btlentry.c's end): a door's destination read during its fade-out. Two calls are pointed at it by name,
    # each unit's code the same size: z_utstall.c's once-a-frame call of flowstream (it calls btlentry's wrap on) and
    # ctr_textures.c's call of the room load in CtrTextures_roomLoadedOld (it calls z_utstall.c's wrap on).
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_utstall.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CtrFlowstream_collect=CtrUtfadeA_collect)
    # entryload (ctr_textures.c's end): z_utstall.c's (and z_newgame.c's) calls of the real CtrTextures_roomLoadFinish go
    # to entryload's by name, which makes that call and then keeps the dialogue fonts' tiles packed in the heap; a draw's
    # CtrTextures_ensureTiles unpacks a missing one from there. flowdiag and frametrace wrap those calls themselves, so
    # their builds keep nothing.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_utstall.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_newgame.c"
        APPEND PROPERTY COMPILE_DEFINITIONS __real_CtrTextures_roomLoadFinish=CtrEntryload_roomLoadFinish)
    if(NOT CTRPORT_FLOWSTREAM_DIAG AND NOT CTRPORT_FRAMETRACE)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_textures.c" APPEND PROPERTY COMPILE_DEFINITIONS
            CTRPORT_ENTRYLOAD_TILES)
        target_link_options(ctrport PRIVATE -Wl,--wrap=CtrTextures_ensureTiles,--wrap=CtrTextures_ensureTilesBut)
        # tilenames: entryload's wraps call z_utstall.c's in place of the real ensure functions
        # (each call the same size), which call the real ones and log a line for each tile a draw reads from the card.
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_textures.c" APPEND PROPERTY COMPILE_DEFINITIONS
            __real_CtrTextures_ensureTilesBut=CtrTilenames_ensureTilesBut __real_CtrTextures_ensureTiles=CtrTilenames_ensureTiles)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_utstall.c" APPEND PROPERTY COMPILE_DEFINITIONS
            CTRPORT_TILENAMES)
    endif()
    # bthand (z_btlentry.c's end): that call goes to bthand's first, which hands btlentry's
    # finished reads to the battle room's load and then calls utfade's (the same size). storyentry
    # (z_btlentry.c's end): it goes to storyentry's first, which places btlentry's code read and makes room for
    # its tiles, then calls bthand's (the same size).
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_textures.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CtrRoomload_prefetchRoom=CtrStoryEntry_roomLoad)
    # storyentry: source/z_storyentry.c (btlentry's pick of a New Home story battle's encounter scene, and the room
    # making) compiles only here. Other UNDERTALE builds compile it empty.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_storyentry.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CTRPORT_STORYENTRY)
    if(CTRPORT_LABGUARD_ON)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_storyentry.c"
            "${CMAKE_CURRENT_SOURCE_DIR}/source/z_btlentry.c" APPEND PROPERTY COMPILE_DEFINITIONS
            CTRPORT_STORYHITCH_WALK_LOG)
    endif()
    # r220 F1: btlentry's calls of the reader's CtrTileReader_finished go to utfade A's (the same size, in its slot), so
    # its once-a-frame installs never take a door read; utfade A reaches the reader's own by its assembler name.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_btlentry.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CtrTileReader_finished=CtrUtfadeA_finished)
endif()
# leftcode (UNDERTALE Old): after the whole room load, the room's object code its step 1 left on a
# slow card (z_roomload.c's end, CtrLeftcode_roomLoaded, which calls CtrTextures_roomLoadedOld first).
# newgame: then, on the boot's first story load if it has no save, the new-game path's payload windows, code
# and tiles load behind the loading bar (source/z_newgame.c, CtrNewgame_roomLoaded, which calls leftcode's
# first). z_selectland.c's call is pointed at newgame's by name, the same size; and z_utstall.c's call of bootahead's
# CtrBootahead_begin is pointed at CtrNewgame_bootahead, the same size, which calls it and takes the boot's one decision
# from its level. Nothing else changes.
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_selectland.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CtrTextures_roomLoadedOld=CtrNewgame_roomLoaded)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_utstall.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CtrBootahead_begin=CtrNewgame_bootahead)
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_newgame.c" PROPERTIES COMPILE_OPTIONS "-Os")
endif()
# menufirst (UNDERTALE): the options menu's two sounds go into the SFX cache at each room load,
# the first behind the loading bar, so its first open sounds at once (ctr_optmenu.c's end, CtrOptmenu_prepareRoom, which
# calls CtrOptmenu_prepareGlyphs first). ctr_argui.c's call is pointed at it by name, the same size; nothing else changes.
if(CTRPORT_GAME STREQUAL "undertale")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_argui.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CtrOptmenu_prepareGlyphs=CtrOptmenu_prepareRoom)
    # credwait's vblank wait for a moved Legal or Credits page (z_credclip.c's one call) goes through
    # CtrOptmenu_credWait, which notes it, so optFlush's copy of those pages doesn't wait a second time that frame.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_credclip.c" APPEND PROPERTY COMPILE_DEFINITIONS
        gspWaitForEvent=CtrOptmenu_credWait)
endif()
# LAB ONLY, never release: the smallest heap free per window around a battle's
# start, after every heap allocation (newlib's allocators wrapped); with FAULT, btlentry's reads cycle through refused,
# failed and dropped outcomes, for the fallback's identity gate.
option(CTRPORT_BTLENTRY_DIAG "LAB ONLY btlentry heap free proof, never release" OFF)
option(CTRPORT_BTLENTRY_FAULT "LAB ONLY btlentry read faults, never release" OFF)
if(CTRPORT_BTLENTRY_DIAG OR CTRPORT_BTLENTRY_FAULT)
    if(CTRPORT_RELEASE_SOURCE_URL OR CTRPORT_HEAP_PROFILE OR CTRPORT_AUDIO_METRICS)
        message(FATAL_ERROR "btlentry's diag is lab only, and wraps newlib's allocators as the heap profiler and audiometrics do")
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_btlentry.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_BTLENTRY_DIAG)
    if(CTRPORT_BTLENTRY_FAULT)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_btlentry.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_BTLENTRY_FAULT)
    endif()
    target_link_options(ctrport PRIVATE -Wl,--wrap=_malloc_r,--wrap=_calloc_r,--wrap=_realloc_r,--wrap=_memalign_r)
endif()
if(CTRPORT_FLOWSTREAM_DIAG)
    if(CTRPORT_FRAMETRACE OR CTRPORT_ROOMPLAN_RECORDER)
        message(FATAL_ERROR "flowdiag, frametrace and the room plan recorder all wrap CtrTextures_ensureTiles")
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_flowdiag.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_flowstream.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_FLOWSTREAM_DIAG)
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_flowdiag.c" PROPERTIES COMPILE_OPTIONS
        "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrTextures_ensureTiles,--wrap=CtrTextures_ensureTilesBut)
endif()
if(CTRPORT_ROOMPLAN_RECORDER)
    # The Old builds wrap CtrTextures_beginFrame for the palette retries (above); the campaign runs on the New model.
    if(NOT CTRPORT_TARGET STREQUAL "n3ds")
        message(FATAL_ERROR "the room plan recorder is for n3ds builds")
    endif()
    target_compile_definitions(ctrport PRIVATE CTRPORT_ROOMPLAN_RECORDER)
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrTextures_beginFrame,--wrap=CtrTextures_ensureTiles,--wrap=CtrTextures_ensureTilesBut,--wrap=Runner_create)
endif()

# seamTiles skips CtrTextures_ensureTilesBut where the call would change nothing (ctr_renderer.c, seamSettled).
# Builds whose wraps of it act on every call (flowdiag, frametrace, the room plan recorder) make every call.
if(CTRPORT_GAME STREQUAL "undertale" AND NOT CTRPORT_FLOWSTREAM_DIAG AND NOT CTRPORT_FRAMETRACE AND NOT CTRPORT_ROOMPLAN_RECORDER)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS
        SEAM_ENSURE_SKIP)
endif()
# cut10: 1.0 has Standard / Normal only, including legacy --ini values. Keep
# the retained parser/default bodies and all hot renderer code in place.
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrDisplay_defaults)
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_screens.c" APPEND PROPERTY
    COMPILE_DEFINITIONS "__real_CtrDisplay_override=CtrCut10_override")
# cut10 + benchfid: the screens wrapper now hands --ini lines to benchfid's override first
# (z_benchfid_window.c), whose fallthrough must still reach cut10's normalization, not the raw parser.
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_benchfid_window.c" APPEND PROPERTY
    COMPILE_DEFINITIONS "__real_CtrDisplay_override=CtrCut10_override")
# Crisp sprite art (crispart): exact-sized packs and late hooks only. Existing wrappers chain
# through ctr_wrap_chain.h / optmenu's next-link aliases. UNDERTALE's pack (its battle buttons, hudart) is read by
# z_smalltext.c; UNDERTALE compiles only z_crispart.c's pack check.
set(CTRPORT_CRISPART_DIR "" CACHE PATH "Verified .dtca packs made by build.sh")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_crispart.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
if(CTRPORT_GAME STREQUAL "deltarune")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrRenderer_loadFontVerdicts)
    # crispart's next link (symverdict's on New 3DS, then itemverdict's) is named in source/ctr_wrap_chain.h.
endif()
file(GLOB crispart_stale "${CTRPORT_ROMFS_DIR}/art/*.dtca")
if(crispart_stale)
    file(REMOVE ${crispart_stale})
endif()
if(CTRPORT_CRISPART_DIR)
    file(GLOB crispart_files "${CTRPORT_CRISPART_DIR}/*.dtca")
    foreach(crispart_file IN LISTS crispart_files)
        get_filename_component(crispart_name "${crispart_file}" NAME)
        set(crispart_dest "${CTRPORT_ROMFS_DIR}/art/${crispart_name}")
        configure_file("${crispart_file}" "${crispart_dest}" COPYONLY)
        add_custom_command(OUTPUT "${CTRPORT_3DSX_OUTPUT}" APPEND DEPENDS "${crispart_dest}")
        if(MAKEROM_EXE AND BANNERTOOL_EXE)
            add_custom_command(OUTPUT "${CIA_OUTPUT}" APPEND DEPENDS "${crispart_dest}")
        endif()
    endforeach()
endif()

# inputlate: the accepted HID latch, all new code/state late. Existing display,
# menu and watchdog links keep their bodies; downstream order is in ctr_wrap_chain.h.
if(CTRPORT_GAME STREQUAL "undertale")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_input.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_inputlate.c"
    PROPERTIES COMPILE_OPTIONS "-Os;-fno-builtin;-fno-tree-switch-conversion;-fno-jump-tables")
set(CTRPORT_INPUTLATE_PERIOD_MS "16" CACHE STRING "HID sampler interval; 0/8 are cost diagnostics only")
set(CTRPORT_INPUTLATE_STALL_MS "0" CACHE STRING "Diagnostic Core 1 worker-read blackout, once after 120 main drains")
if(NOT CTRPORT_INPUTLATE_PERIOD_MS MATCHES "^(0|8|16)$" OR
   NOT CTRPORT_INPUTLATE_STALL_MS MATCHES "^[0-9]+$" OR CTRPORT_INPUTLATE_STALL_MS GREATER 1000)
    message(FATAL_ERROR "Invalid inputlate diagnostic interval or stall (0..1000 ms)")
endif()
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_input.c" APPEND PROPERTY COMPILE_DEFINITIONS
    "CTRPORT_INPUTLATE_PERIOD_MS=${CTRPORT_INPUTLATE_PERIOD_MS}"
    "CTRPORT_INPUTLATE_STALL_MS=${CTRPORT_INPUTLATE_STALL_MS}")
target_link_options(ctrport PRIVATE
    -Wl,--wrap=CtrBench_sessionStarted,--wrap=CtrRenderer_beginFrame,--wrap=CtrRenderer_endFrame
    -Wl,--wrap=CtrBench_beginFrameTimed,--wrap=hidKeysHeld
    -Wl,--wrap=RunnerKeyboard_onKeyDown,--wrap=RunnerKeyboard_onKeyUp,--wrap=Runner_step
    -Wl,--wrap=InputRecording_createPlayer,--wrap=InputRecording_processFrame,--wrap=CtrChapters_takeGameChange,--wrap=_exit)
# The diagnostic recorder and the input latch both observe bench begin. Keep inputlate's wrapper outermost:
# recorder -> real begin -> recorder accounting -> inputlate pause latch. Release preprocessing is unchanged.
if(CTRPORT_TITANDIAG)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_inputlate.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CTRPORT_TITANDIAG_INPUTLATE_CHAIN)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_titandiag.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "__wrap_CtrBench_beginFrameTimed=Titandiag_beginFrameTimed")
endif()
endif()

# postkick: a frame that changes no room runs main.c's UTSW_ROOMCHANGE after the GPU has the frame
# (source/z_postkick.c; the endFrame chain's last link, ctr_wrap_chain.h). Its own block, after inputlate's link
# options (the same order on the link line), so inputlate's block keeps one target_link_options call
# (inputlate's link test relies on that).
if(CTRPORT_GAME STREQUAL "undertale")
target_link_options(ctrport PRIVATE -Wl,--wrap=Utsw_handleRoomChange)
endif()

# build.sh refreshes this after every RomFS producer, including fonts. This covers added/removed
# chapter modules, plans and font verdicts as well as changes to files known at configure time.
set(ROMFS_CONTENT_STAMP "${CMAKE_CURRENT_BINARY_DIR}/romfs-content.stamp")
if(NOT EXISTS "${ROMFS_CONTENT_STAMP}")
    file(WRITE "${ROMFS_CONTENT_STAMP}" "")
endif()
add_custom_command(OUTPUT "${CTRPORT_3DSX_OUTPUT}" APPEND DEPENDS "${ROMFS_CONTENT_STAMP}")
if(MAKEROM_EXE AND BANNERTOOL_EXE)
    add_custom_command(OUTPUT "${CIA_OUTPUT}" APPEND DEPENDS "${ROMFS_CONTENT_STAMP}")
endif()

set(CTRPORT_MAGIC_TABLE_FILE "" CACHE FILEPATH "The UNDERTALE sampling table made by build.sh")
set(CTRPORT_MAGIC_ARROWS_FILE "" CACHE FILEPATH "The UNDERTALE Crisp shield-arrow atlas made by build.sh")
set(MAGIC_ROMFS_FILES "")
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_MAGIC_TABLE_FILE)
    set(MAGIC_TABLE_ROMFS_FILE "${CTRPORT_ROMFS_DIR}/layout/undertale.dtma")
    configure_file("${CTRPORT_MAGIC_TABLE_FILE}" "${MAGIC_TABLE_ROMFS_FILE}" COPYONLY)
    list(APPEND MAGIC_ROMFS_FILES "${MAGIC_TABLE_ROMFS_FILE}")
else()
    file(REMOVE "${CTRPORT_ROMFS_DIR}/layout/undertale.dtma")
endif()
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_MAGIC_ARROWS_FILE)
    set(MAGIC_ARROWS_ROMFS_FILE "${CTRPORT_ROMFS_DIR}/layout/undertale.dtua")
    configure_file("${CTRPORT_MAGIC_ARROWS_FILE}" "${MAGIC_ARROWS_ROMFS_FILE}" COPYONLY)
    list(APPEND MAGIC_ROMFS_FILES "${MAGIC_ARROWS_ROMFS_FILE}")
else()
    file(REMOVE "${CTRPORT_ROMFS_DIR}/layout/undertale.dtua")
endif()

# Both external packers enumerate directories in host order. Serialize once with
# an explicit UTF-16 key; no timestamp, locale or filesystem-order dependency.
# publish: the packer itself refuses unless both bench lists are present and empty, after every writer above and below.
set(CTRPORT_ROMFS_EMPTY_ARGS "")
if(CTRPORT_PUBLISH)
    set(CTRPORT_ROMFS_EMPTY_ARGS --empty bench_scenes.txt --empty bench-supplement.txt)
endif()
add_custom_command(OUTPUT "${CTRPORT_ROMFS_RAW}" "${CTRPORT_ROMFS_IVFC}"
    COMMAND "${CTRPORT_PYTHON_EXECUTABLE}" -X utf8 -I "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/romfs.py"
            --source "${CTRPORT_ROMFS_DIR}" --raw "${CTRPORT_ROMFS_RAW}" --ivfc "${CTRPORT_ROMFS_IVFC}"
            ${CTRPORT_ROMFS_EMPTY_ARGS}
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/romfs.py"
            "${ROMFS_CONTENT_STAMP}" "${CTRPORT_FONT_TABLES_STAMP}"
            ${CTRPORT_AOT_MODULE_FILES} ${RELEASE_LEGAL_FILES}
            "${CTRPORT_ROMFS_DIR}/bench_scenes.txt" "${COVERAGE_ROMFS_FILE}" ${MAGIC_ROMFS_FILES}
            ${BTNPROMPT_ROMFS_FILES} ${LOADSCREEN_ROMFS_FILES} ${PUBLISH_SFX_ROMFS_FILE} ${FIGHTGAL_ROMFS_FILES}
    COMMENT "Packing sorted RomFS for both formats"
    VERBATIM)
add_custom_target(ctrport_romfs DEPENDS "${CTRPORT_ROMFS_RAW}" "${CTRPORT_ROMFS_IVFC}")
add_dependencies(ctrport_romfs legal_texts)
if(CTRPORT_AOT_MODULES)
    add_dependencies(ctrport_romfs aotm_modules)
endif()
add_dependencies(ctrport_3dsx ctrport_romfs)
if(MAKEROM_EXE AND BANNERTOOL_EXE)
    add_dependencies(cia ctrport_romfs)
endif()

# A public UNDERTALE build (CTRPORT_RELEASE_SOURCE_URL: every builder and release build) has no Performance test in
# its options menu: the Debug page is Stats and log and Back (ctr_optmenu.c), and z_builderx_review.c
# greys no row. Only these two objects see the define, so lab and development builds compile
# as before and keep the test.
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_RELEASE_SOURCE_URL)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_optmenu.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_builderx_review.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_PUBLIC_MENU)
    # Same public-build policy: ignore leftover lab file triggers, retaining explicit --bench.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_public_benchfile.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_PUBLIC_BENCH_FILE)
    target_link_options(ctrport PRIVATE -Wl,--wrap=bootHookStat)
    # benchsilent: the refused benchrun.txt is named once, when the log is open (z_public_benchfile.c,
    # BENCHFILE_IGNORED). z_labguard.c wraps the same function only in non-public builds.
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrWatchdog_start)
endif()
# Keep UT's release-only performance-test menu guard; DR uses upstream's exact runtime.
if(CTRPORT_GAME STREQUAL "undertale")
    get_target_property(builderx_delegate ctrport C_COMPILER_LAUNCHER)
    set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
        "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/builderx_compile.py;${builderx_delegate};--builderx-compiler")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_optmenu.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_smalltext.c"
        APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/builderx_compile.py")
endif()
# DR compact adapters: only main's three cold calls change; UT's compiler path stays exactly as qualified.
if(CTRPORT_GAME STREQUAL "deltarune")
    get_target_property(builderx_delegate ctrport C_COMPILER_LAUNCHER)
    set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
        "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/builderx_compile.py;${builderx_delegate};--builderx-compiler")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c"
        APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/builderx_compile.py")
endif()

# Lab-only Azahar SD floors, selected by benchrun.txt. No code or link wrap in
# ordinary Release; no existing function body or compiler line number changes.
option(CTRPORT_SDLAT "Include the lab SD hook in profile builds (OFF: layout reference)" ON)
if(CTRPORT_PROFILE AND CTRPORT_SDLAT)
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_sdlat.c")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_sdlat.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-jump-tables")
    # CtrOpenFiles_track is wrapped by gamedir in every build; sdlat is the next link of its chain (ctr_wrap_chain.h).
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=CtrBench_autorun,--wrap=CtrPacer_logStats)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_gamedir.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CTRPORT_SDLAT_CHAIN)
endif()

# uttc (build.sh "uttc=off" / "uttc-force", test builds only): without the tile pre-filter (runner.h's
# UTTC_ON), or with its fallbacks forced (runner.c's end).
set(CTRPORT_UTTC_MODE "" CACHE STRING "uttc test mode: empty, OFF or FORCE")
if(CTRPORT_UTTC_MODE STREQUAL "OFF")
    set_property(SOURCE "${ENGINE_DIR}/src/runner.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_UTTC_OFF)
elseif(CTRPORT_UTTC_MODE STREQUAL "FORCE")
    set_property(SOURCE "${ENGINE_DIR}/src/runner.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_UTTC_FORCE)
endif()

# dprank (build.sh "dprank=off" / "dprank-diag", test builds only): drawPassFind always takes the scan, or
# also counts its rank hits and fallbacks into the log (runner.c, below drawPassFirst).
set(CTRPORT_DPRANK_MODE "" CACHE STRING "dprank test mode: empty, OFF or DIAG")
if(CTRPORT_DPRANK_MODE STREQUAL "OFF")
    set_property(SOURCE "${ENGINE_DIR}/src/runner.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_DPRANK_OFF)
elseif(CTRPORT_DPRANK_MODE STREQUAL "DIAG")
    set_property(SOURCE "${ENGINE_DIR}/src/runner.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_DPRANK_DIAG)
endif()

if(CTRPORT_FREEWINS)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_freewins.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" "${ENGINE_DIR}/src/runner.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_FREEWINS)
endif()

# The spike recorder (source/z_spikerec.c says how it works): the main loop's watchdog marks, its
# room-change call and the game thread's SD card reads are wrapped, so main.c and every existing function keep their
# code and addresses; only those call targets change. Its define reaches only the two files that use it (z_spikerec.c,
# and ctr_audio_system.c's accessor at its end), so every other object is the release build's. Compiled like
# ctr_screens.c (named-array strings, no folded printf calls or switch tables), and for size: it runs once a frame.
if(CTRPORT_SPIKEREC)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_spikerec.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_audio_system.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_SPIKEREC)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_spikerec.c" APPEND PROPERTY COMPILE_OPTIONS
        "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrWatchdog_mark,--wrap=CtrBench_handleRoomChange,--wrap=FSFILE_Read)
endif()
# The fight gallery (source/z_fightgal.c says how it works): the bench's per-frame call, its picker and
# bottom-screen questions, its session start and the Options menu's save are wrapped, z_argcrash.c's next link of the
# launch-arguments chain is the gallery's (ctr_wrap_chain.h), and ctr_optmenu.c's FPS counter call (CtrOptmenu_drawFps)
# is pointed at the gallery's by name; every existing function keeps its code, only those call targets change.
# Compiled like z_spikerec.c, for size.
if(CTRPORT_FIGHTGAL)
    if(CTRPORT_TITANDIAG)
        message(FATAL_ERROR "fightgal and titandiag both wrap CtrBench_sessionStartedLate")
    endif()
    if(CTRPORT_FRAMETRACE OR CTRPORT_SPIKEREC)
        message(FATAL_ERROR "fightgal's trace and frametrace or spikerec all wrap CtrWatchdog_mark")
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_fightgal.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_argcrash.c"
                        "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_exit.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_FIGHTGAL)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_optmenu.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "__wrap_arguiDrawText=CtrFightgal_fpsDraw")
    # -fno-merge-constants: its strings must not join the late string pool, or ld dedupes an earlier late unit's
    # string into them and every late function after that unit moves (by z_writerfront's 3 bytes, for example).
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_fightgal.c" APPEND PROPERTY COMPILE_OPTIONS
        "-Os;-fno-merge-constants;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=CtrBench_beginFrame,--wrap=CtrBench_pickerOpen,--wrap=CtrBench_wantsBottomScreen
        -Wl,--wrap=CtrBench_sessionStartedLate,--wrap=CtrBtnprompt_saveEdits
        # The recipe's pins, written after each Step (z_fightgal.c, fgPinAfterStep).
        -Wl,--wrap=CtrMidfight_afterStep
        # --exit-after leaves once go mode has run its range (main.c asks CtrBench_takeFinished).
        -Wl,--wrap=CtrBench_takeFinished
        # The frame trace: the main loop's watchdog marks (heldslow's CtrHeldslow_mark calls CtrWatchdog_mark; framelead
        # already wraps CtrHeldslow_mark), as frametrace and spikerec take them.
        -Wl,--wrap=CtrWatchdog_mark
        # greenswipe's self-test pen (z_battletouch.c's end): the touch screen's read, taken over only while
        # greenswipe_test.txt's script holds the pen.
        -Wl,--wrap=hidTouchRead)
    # The trace's pacer state: frametrace's accessor at ctr_frame_pacer.c's end, in the gallery's late text.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_frame_pacer.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CTRPORT_FIGHTGAL)
    # galcue (ctr_musguess.inc's end): an entry's fresh song spare also forgets the song opened before it.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_audio_system.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CTRPORT_FIGHTGAL)
    # greenswipe (the product path is in every UNDERTALE build, z_battletouch.c's end): the gallery adds its
    # preset and look switches, the self-test pen and the log (CTRPORT_GREENSWIPE_TEST).
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battletouch.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CTRPORT_GREENSWIPE_TEST)
endif()
# frametrace (source/z_frametrace.c says what it records): the main loop's watchdog marks, the SD and
# RomFS calls, audio decode reads and the renderer's tile loads are wrapped, so every existing function keeps its code
# and address; only those call targets change. Its define reaches only the three files that use it (z_frametrace.c, and
# ctr_benchmark.c's and ctr_frame_pacer.c's accessors at their ends). ctr_audio_system.c's own CtrDecoder_read wrap
# (unconditional) is renamed there, and z_frametrace.c's wrap calls it. Compiled like z_spikerec.c.
if(CTRPORT_FRAMETRACE)
    if(CTRPORT_SPIKEREC)
        message(FATAL_ERROR "frametrace and spikerec both wrap CtrWatchdog_mark and FSFILE_Read")
    endif()
    if(CTRPORT_BENCHFIX_PROBE)
        message(FATAL_ERROR "frametrace and bfprobe both wrap the FSUSER and FSFILE calls")
    endif()
    if(CTRPORT_ROOMPLAN_RECORDER)
        message(FATAL_ERROR "frametrace and the room plan recorder both wrap CtrTextures_ensureTiles")
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_frametrace.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_benchmark.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_frame_pacer.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_FRAMETRACE)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_audio_system.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "__wrap_CtrDecoder_read=ftInner_CtrDecoder_read")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_frametrace.c" APPEND PROPERTY COMPILE_OPTIONS
        "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=CtrWatchdog_mark,--wrap=FSUSER_OpenFile,--wrap=FSUSER_OpenFileDirectly,--wrap=FSUSER_RenameFile
        -Wl,--wrap=FSUSER_DeleteFile,--wrap=FSFILE_Read,--wrap=FSFILE_Write,--wrap=FSFILE_Flush,--wrap=FSFILE_Close
        -Wl,--wrap=CtrTextures_ensureTiles,--wrap=CtrTextures_ensureTilesBut,--wrap=CtrBench_takeFinished)
endif()
# The Titan CPU recorder (source/z_titandiag.c says how it works): the main loop's watchdog marks, the
# bench's per-frame calls, the runner's profiler zones, its event calls into the VM and the render target calls are
# wrapped, so every existing function keeps its code; only those call targets change. Diagnosis builds only.
if(CTRPORT_TITANDIAG)
    if(CTRPORT_FRAMETRACE)
        message(FATAL_ERROR "titandiag and frametrace both wrap CtrWatchdog_mark")
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_titandiag.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_TITANDIAG)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_titandiag.c" APPEND PROPERTY COMPILE_OPTIONS "-O2;-fno-jump-tables")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrWatchdog_mark,--wrap=CtrBench_sessionStartedLate,--wrap=CtrBench_beginFrameTimed,--wrap=CtrBench_endFrameTimed,--wrap=Profiler_enterKind,--wrap=Profiler_exit,--wrap=VM_beginEventRun,--wrap=VM_endEventRun,--wrap=VM_runEvent,--wrap=VM_executeCode,--wrap=C3D_RenderTargetDelete,--wrap=CtrPacer_waitForSlot,--wrap=CtrPacer_levelWait)
endif()
# framelead (UNDERTALE Old only; the end of source/ctr_frame_pacer.c says how it works): a
# frame's work may start frame_lead_ms (settings.ini or --ini, 0-8; default 6) before its slot's vblank. New and
# DELTARUNE link none of it: their call targets are unchanged. Only call targets
# change: the pacer's own next calls of C3D_FrameCounter, gspWaitForEvent and gspSetEventCallback (its pacebot wraps,
# above) go through framelead first; settings.ini's read, --ini and the settings' save go through it on their way to
# the parser (benchfid's load, cut10's override, battletouch's save). The slot wait and the stats line are wrapped,
# or, where titandiag or sdlat already wraps them, framelead is their next link.
# ctr_frame_pacer.c's own __real_ names go to CtrFramelead_link_* names that --defsym binds to the links: pointed
# straight at the links, GCC saw calls into its own file and re-ordered pacebot's late functions (4 moved).
# Auto's level wait and main.c's watchdog marks (heldslow's, by name) are wrapped too, and heldslow's
# wrap of the frames' swap goes on to framelead's link (battletouch's define, below) before battletouch's: each shows
# its reader a led slot's tick no later than now.
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_frame_pacer.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "__real_C3D_FrameCounter=CtrFramelead_link_frameCounter" "__real_gspWaitForEvent=CtrFramelead_link_waitEvent"
        "__real_gspSetEventCallback=CtrFramelead_link_setEventCallback")
    target_link_options(ctrport PRIVATE
        -Wl,--defsym=CtrFramelead_link_frameCounter=CtrFramelead_frameCounter
        -Wl,--defsym=CtrFramelead_link_waitEvent=CtrFramelead_waitEvent
        -Wl,--defsym=CtrFramelead_link_setEventCallback=CtrFramelead_setEventCallback
        -Wl,--defsym=CtrFramelead_link_pacerSwap=CtrFramelead_pacerSwap -Wl,--wrap=CtrHeldslow_mark)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_benchfid_window.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "__real_CtrDisplay_load=CtrFramelead_load")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_cut10.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "__real_CtrDisplay_override=CtrFramelead_override")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battletouch.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "__real_CtrDisplay_save=CtrFramelead_save")
    if(CTRPORT_TITANDIAG)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_frame_pacer.c" APPEND PROPERTY COMPILE_DEFINITIONS
            CTRPORT_FRAMELEAD_UNDER_TITANDIAG)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_titandiag.c" APPEND PROPERTY COMPILE_DEFINITIONS
            "__real_CtrPacer_waitForSlot=CtrFramelead_waitForSlot" "__real_CtrPacer_levelWait=CtrFramelead_levelWait")
    else()
        target_link_options(ctrport PRIVATE -Wl,--wrap=CtrPacer_waitForSlot,--wrap=CtrPacer_levelWait)
    endif()
    if(CTRPORT_PROFILE AND CTRPORT_SDLAT)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_frame_pacer.c" APPEND PROPERTY COMPILE_DEFINITIONS
            CTRPORT_FRAMELEAD_UNDER_SDLAT)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_sdlat.c" APPEND PROPERTY COMPILE_DEFINITIONS
            "__real_CtrPacer_logStats=CtrFramelead_logStats")
    else()
        target_link_options(ctrport PRIVATE -Wl,--wrap=CtrPacer_logStats)
    endif()
endif()
# The exit trail (source/z_exittrail.c says what it marks): calls into the exit's steps are wrapped, so every existing
# function keeps its code; only those call targets change.
if(CTRPORT_EXITTRAIL)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_exittrail.c" APPEND PROPERTY COMPILE_OPTIONS "-Os;-fno-jump-tables")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrExit_closeFilesLog,--wrap=threadJoin,--wrap=fsExit,--wrap=aptExit,--wrap=srvExit,--wrap=__appExit,--wrap=__libctru_exit,--wrap=CtrLinkFiles_enable,--wrap=CtrExit_flush,--wrap=CtrExitOnce_chain,--wrap=CtrLinkFiles_prepare,--wrap=CtrLab_crashTest)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_leavekeep.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_EXITTRAIL)
    # usstop's provoke test (--ini usprovoke=1-13 or usprovoke.txt, UNDERTALE) and the paint/acknowledgement markers.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_audio_system.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_argcrash.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_EXITTRAIL)
    if(CTRPORT_GAME STREQUAL "undertale")
        # usstop's provoke test: with usprovoke.txt, the run leaves after its bench (Azahar has no --exit-after).
        target_link_options(ctrport PRIVATE -Wl,--wrap=CtrLaunchArgs_sendFilesMB,--wrap=envDestroyHandles,--wrap=srvGetServiceHandleDirect)
    endif()
endif()
# leavekeep (source/z_leavekeep.c says why): the lab leaves and filesRecover end without libctru's heap unmap (and,
# in exit trail builds only, --lab-crash can fire after NDSP starts: the CtrLab_crashTest wrap in the block above).
# svcControlMemory, not __libctru_exit, is wrapped: a wrap's __real_ reference
# from a port object pulls its libctru archive member earlier and moves libctru's text (svc.o is in the link already).
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_leavekeep.c" APPEND PROPERTY COMPILE_OPTIONS "-Os;-fno-jump-tables")
target_link_options(ctrport PRIVATE -Wl,--wrap=svcControlMemory)
# labguard (source/z_labguard.c; UNDERTALE non-public builds only, CTRPORT_LABGUARD_ON above): ctr_lab.c's leave calls
# (the renames below) and main.c's lab config (ctr_lab.h's CTR_LABGUARD_PICK) change only call targets; the
# rest is late code and these wraps (the log open, boot trail marks, which config starts the lab). Its --lab-crash
# kinds need CtrLab_crashTest's wrap, which the exit trail's own wrap takes in its builds.
if(CTRPORT_LABGUARD_ON)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_labguard.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_LABGUARD)
    # Admission snapshots are a lab-only settings file in the game-folder cache.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_launch_args.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_gamedir.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_bootfast.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_settingsline.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_benchsettings.c" # a snapshot's battle_layout = 2 is not migrated
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_ROW_SETTINGS)
    # homesave must pause the startup fallback before its queued-save drain.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_sleepflush.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_LABGUARD)
    # ctr_lab.c's leave steps go through z_labguard.c: these names are renamed for that one file (as datarefuse's
    # FSFILE_Write is, and before its first line, so its declarations are renamed with its calls). Its source is
    # unchanged and every function keeps its code shape; only call targets change. fallbackMain's wait becomes the
    # steps' monitor; CtrSaveguard_exit and CtrSaveguard_labAppend are what the renames of CtrExitFiles_labExit and
    # LabProto_append lead to; datarefuse's report writer leads to the report file's stamp.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_lab.c" APPEND PROPERTY COMPILE_DEFINITIONS
        LightEvent_Signal=CtrLabguard_leaveSignal LightEvent_Wait=CtrLabguard_fallback
        CtrHbldr_setNext=CtrLabguard_setNext FSUSER_OpenFileDirectly=CtrLabguard_fsOpen
        FSFILE_SetSize=CtrLabguard_fsSetSize CtrDataRefuse_reportWrite=CtrLabguard_fsWrite
        FSFILE_Close=CtrLabguard_fsClose aptExit=CtrLabguard_aptExit CtrSaveguard_exit=CtrLabguard_labExit
        CtrSaveguard_labAppend=CtrLabguard_append)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_labguard.c" APPEND PROPERTY COMPILE_OPTIONS
        "-Os;-fno-jump-tables;-fno-merge-constants")
    # The essay keyboard's launch (z_argcrash.c's wrap) goes through labguard's applet gate (z_labguard.c part 3): one
    # call target in that file; its source and every public build are unchanged.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_argcrash.c" APPEND PROPERTY COMPILE_DEFINITIONS
        __real_aptLaunchLibraryApplet=CtrLabguard_launchApplet)
    # datarefuse's report writer (every UNDERTALE build's FSFILE_Write define for ctr_lab.c, above) stays the next link.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_labguard.c" APPEND PROPERTY COMPILE_DEFINITIONS
        LG_FS_WRITE_NEXT=CtrDataRefuse_reportWrite)
    # runnerhash: state_hash.c's runner-only state hash (statehash.txt's "runnerhash", az.py run
    # --runner-hash) in these builds only; a public or builder build's state_hash.c preprocesses as before.
    set_property(SOURCE "${ENGINE_DIR}/src/cli/state_hash.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_LABGUARD)
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrWatchdog_start,--wrap=CtrBootTrail_mark,--wrap=CtrLab_start)
    # labguard's own fault injection (--labguard-crash, --lab-crash stall-<step>) only with build.sh's "labcrash"
    # option: no row uses it, so the plain dev build leaves it out and CtrLab_crashTest binds as in
    # release.
    if(CTRPORT_LABCRASH AND NOT CTRPORT_EXITTRAIL)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_labguard.c" APPEND PROPERTY COMPILE_DEFINITIONS LG_CRASHTEST)
        target_link_options(ctrport PRIVATE -Wl,--wrap=CtrLab_crashTest)
        # --labguard-crash: argcrash's parse wrap calls labguard's argument filter next (ctr_wrap_chain.h).
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_argcrash.c" APPEND PROPERTY COMPILE_DEFINITIONS
            CTRPORT_LABGUARD_ARGS)
    endif()
endif()
# Both games' lab builds share the exit transport. Startup labguard and its wrappers stay UNDERTALE-only.
if(NOT CTRPORT_RELEASE_SOURCE_URL)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_exit_files.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_log.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_exit_midfile.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_exit_log.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_LAB_EXIT_LINK)
endif()
# utorder (source/z_utorder.c says why; UNDERTALE only): GameMaker 1.4's draw order at equal depth. Each instance's key
# is taken where it is made and where its depth changes, and main.c's draw calls keep the list first (no full rebuild
# by id); all are calls from other files, so wraps leave every existing function's code as it was (only the call
# targets change).
if(CTRPORT_GAME STREQUAL "undertale")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_utorder.c" APPEND PROPERTY COMPILE_OPTIONS "-Os;-fno-jump-tables")
    target_link_options(ctrport PRIVATE -Wl,--wrap=Instance_create,--wrap=Runner_moveInstanceToDepthLayer
        -Wl,--wrap=Runner_drawPre,--wrap=Runner_drawPost,--wrap=Runner_drawGUI)
endif()
# noshots (source/z_noshots.c says why; both games): a timing row (--bench noshots, which bench_io=0 adds) skips the
# scenes' "shot" steps. benchRoomsTakeShot's call goes to the wrap; no existing function's code changes.
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_noshots.c" APPEND PROPERTY COMPILE_OPTIONS "-Os;-fno-jump-tables")
target_link_options(ctrport PRIVATE -Wl,--wrap=BenchScript_takeShot)
# exitonce (z_leavekeep.c): one thread runs the exit. UNDERTALE already wraps _exit (inputlate; ctr_wrap_chain.h
# puts exitonce after it); DELTARUNE has no other _exit link.
if(NOT CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=_exit)
endif()

# flowervramg round18: DR Old only, after roomload collection and before
# phaseplan/Step/Draw. UT's packed-tier sizing/admission belongs to utflowey.
if(CTRPORT_GAME STREQUAL "deltarune" AND CTRPORT_TARGET STREQUAL "o3ds")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_phaseplan.c" APPEND PROPERTY
        COMPILE_DEFINITIONS "__real_RoomLoad_collect=FvgPromotion_collect")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_flowervramg_promotion.c"
        PROPERTIES COMPILE_OPTIONS "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
endif()

# Palette priority belongs only to the separate DR Old 80 MB CIA layout.
# Ordinary HBL, UT and New keep their existing palette path and code bytes.
# The option's game/model/exheader validation above rejects other targets.
if(CTRPORT_DR_OLD_CIA80_TILES)
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=CtrTextures_roomThrashing,--wrap=CtrTextures_lendBudgetInRoom
        -Wl,--undefined=CtrTextures_roomThrashing,--undefined=CtrTextures_lendBudgetInRoom)
endif()

# flowfull's exact New DR code acquisition probe; no renderer or VM instrumentation.
option(CTRPORT_FLOWCODE "Move recognized chapter-5 bytecode to exact hidden-room preloads" OFF)
set(CTRPORT_FLOWCODE_PLAN "" CACHE FILEPATH "Numeric exact-file FCD1 room code plan")
if(CTRPORT_FLOWCODE)
    if(NOT CTRPORT_GAME STREQUAL "deltarune" OR NOT CTRPORT_TARGET STREQUAL "n3ds" OR CTRPORT_ROOMPLAN_RECORDER OR CTRPORT_ASG_PROBE)
        message(FATAL_ERROR "flowcode requires normal DELTARUNE New without recorder/frame probe")
    endif()
    if(NOT EXISTS "${CTRPORT_FLOWCODE_PLAN}")
        message(FATAL_ERROR "Generate the exact-file flowcode plan first")
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_flowcode.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_crispart.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_FLOWCODE=1)
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_flowcode.c" PROPERTIES COMPILE_OPTIONS
        "-Os;-fno-builtin;-fno-tree-switch-conversion;-fno-jump-tables")
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=Runner_create,--wrap=Runner_free,--wrap=Runner_step
        -Wl,--wrap=DataWin_loadCodeBytes,--wrap=CtrBench_handleRoomChange,--wrap=CtrRoomload_prefetchRoom)
    set(flowcode_dest "${CTRPORT_ROMFS_DIR}/roomplan/chapter5-flowcode.bin")
    configure_file("${CTRPORT_FLOWCODE_PLAN}" "${flowcode_dest}" COPYONLY)
    add_custom_command(OUTPUT "${CTRPORT_3DSX_OUTPUT}" APPEND DEPENDS "${flowcode_dest}")
    if(MAKEROM_EXE AND BANNERTOOL_EXE)
        add_custom_command(OUTPUT "${CIA_OUTPUT}" APPEND DEPENDS "${flowcode_dest}")
    endif()
else()
    file(REMOVE "${CTRPORT_ROMFS_DIR}/roomplan/chapter5-flowcode.bin")
endif()

# knightnew: the Knight's afterimage spill copies skip their unused native columns.
# build.sh turns it on for DELTARUNE New by default ("knightnew-history=off" leaves it out); the switch is accepted but
# empty in both UNDERTALE targets and DELTARUNE Old. It has no cache or preload part (drresid handles SD stalls).
option(CTRPORT_KNIGHTNEW_HISTORY "Trim Knight history spill padding on New DR" OFF)
# knightgpu-compact: a hot spilled surface that finds no VRAM gap of its size gets one by
# sliding a bank's surfaces together (ctr_renderer.c's and ctr_memory.c's ends). build.sh "knightgpu-compact=off" is
# the control without it; "knightgpu-compact=force" the forced control (moves every few frames; tests only).
option(CTRPORT_KNIGHTGPU_COMPACT "Compact VRAM for hot spilled surfaces on New DR" ON)
option(CTRPORT_KNIGHTGPU_COMPACT_FORCE "Forced VRAM compaction control (tests only)" OFF)
if(CTRPORT_KNIGHTNEW_HISTORY AND CTRPORT_GAME STREQUAL "deltarune" AND CTRPORT_TARGET STREQUAL "n3ds")
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_knightnew_history.c")
    foreach(part ctr_renderer z_knightnew_history)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/${part}.c" APPEND PROPERTY
            COMPILE_DEFINITIONS CTRPORT_KNIGHTNEW_HISTORY)
    endforeach()
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=CtrRenderer_beginFrame,--wrap=CtrRenderer_endFrame,--wrap=GX_TextureCopy)
    # Knight GPU: while the application surface draws native, its texture's unused full-resolution
    # memory holds hot spilled surfaces (ctr_renderer.c's end), through the beginFrame wrapper. Exact pixels.
    option(CTRPORT_KNIGHTGPU_LEND "Lend the application surface's unused memory to spilled surfaces on New DR" ON)
    if(CTRPORT_KNIGHTGPU_LEND)
        foreach(part ctr_renderer z_knightnew_history)
            set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/${part}.c" APPEND PROPERTY
                COMPILE_DEFINITIONS CTRPORT_KNIGHTGPU_LENDER)
        endforeach()
        # C3D_FrameBufClear: the slots go back before a resolution change's clear (ctr_renderer.c's end).
        target_link_options(ctrport PRIVATE -Wl,--wrap=C3D_TexDelete,--wrap=C3D_FrameBufClear)
        if(CTRPORT_KNIGHTGPU_COMPACT)
            foreach(part ctr_renderer ctr_memory ctr_vram_touch z_knightnew_history)
                set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/${part}.c" APPEND PROPERTY
                    COMPILE_DEFINITIONS CTRPORT_KNIGHTGPU_COMPACT_ON)
            endforeach()
            if(CTRPORT_KNIGHTGPU_COMPACT_FORCE)
                set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY
                    COMPILE_DEFINITIONS CTRPORT_KNIGHTGPU_COMPACT_FORCE_ON)
            endif()
        endif()
    endif()
    # Knight GPU: tiled draws make no tile quads out of view, and held additive passes are made a
    # texture tile at a time (ctr_renderer.c's end, through e5xDrawSpriteTiled). Exact pixels.
    option(CTRPORT_KNIGHTGPU_TILED "Cull tiled draws' tile quads and batch held additive passes by tile on New DR" ON)
    if(CTRPORT_KNIGHTGPU_TILED)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY
            COMPILE_DEFINITIONS CTRPORT_KNIGHTGPU_TILED_ON)
    endif()
    # Knight GPU SY: tiles' copies in VRAM are given up for a surface only when that leaves a block
    # it fits (ctr_renderer.c's end, through initVramTarget's call). Exact pixels.
    option(CTRPORT_KNIGHTGPU_SMARTYIELD "Give up tiles' VRAM copies for a surface only when that makes room on New DR" ON)
    if(CTRPORT_KNIGHTGPU_SMARTYIELD)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY
            COMPILE_DEFINITIONS CTRPORT_KGSY_ON)
    endif()
    # Knight GPU FC: while the detail-keeping shrink's strip is neither made nor wanted (native drawing),
    # hot tiles get VRAM copies placed best fit, leaving the room's wanted size in one piece, instead of none while its
    # 1408 KB stays free (ctr_renderer.c's and ctr_memory.c's ends, through KnightGpu_beginFrame). Exact pixels. Needs
    # the lending (L-A) and SY. ON here; its late code fits the 0x54000 late text page.
    #
    option(CTRPORT_KNIGHTGPU_FRAGCOPY "Copy hot tiles into VRAM gaps a room cannot use on New DR" ON)
    if(CTRPORT_KNIGHTGPU_FRAGCOPY AND CTRPORT_KNIGHTGPU_LEND AND CTRPORT_KNIGHTGPU_SMARTYIELD)
        foreach(part ctr_renderer ctr_memory)
            set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/${part}.c" APPEND PROPERTY
                COMPILE_DEFINITIONS CTRPORT_KGFC_ON)
        endforeach()
        # FC rev 2: the copies are invisible to every other VRAM request (ctr_renderer.c's end): the free-space and
        # block queries leave them out, and vramAlloc's entries (ctr_vram_touch.c) and the block moves give them up
        # first. Wrapped, so the callers keep their code.
        if(CTRPORT_KNIGHTGPU_COMPACT)
            foreach(part ctr_renderer ctr_vram_touch)
                set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/${part}.c" APPEND PROPERTY
                    COMPILE_DEFINITIONS CTRPORT_KGFC2_ON)
            endforeach()
            target_link_options(ctrport PRIVATE
                -Wl,--wrap=CtrMemory_vramBlocks,--wrap=CtrMemory_vramTaken,--wrap=CtrMemory_vramFreeNow,--wrap=CtrMemory_vramMoveTo)
            # FC's tiles go into mirrorHotTiles' list as without their copies. flowdiag, frametrace and the room plan
            # recorder wrap these too: in those builds the list leaves FC's tiles out while they have copies.
            if(NOT CTRPORT_FLOWSTREAM_DIAG AND NOT CTRPORT_FRAMETRACE AND NOT CTRPORT_ROOMPLAN_RECORDER)
                set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY
                    COMPILE_DEFINITIONS CTRPORT_KGFC2_HOT)
                target_link_options(ctrport PRIVATE -Wl,--wrap=CtrTextures_ensureTiles,--wrap=CtrTextures_ensureTilesBut)
            endif()
        endif()
    endif()
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_knightnew_history.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-tree-switch-conversion;-fno-jump-tables")
endif()
# Knight GPU O9: blend and fog calls made while a batch is open are held, and drawn only when they
# change something (ctr_renderer.c's end). The exports other files draw with are wrapped to settle them first. The
# condition below is the one line that picks the builds (DELTARUNE New now; UNDERTALE once it has the bytes free:
# widen it to (CTRPORT_GAME STREQUAL "undertale" OR (TILED and n3ds)); the pads already fit UNDERTALE New and Old).
# New only, named here so a stray -DCTRPORT_KNIGHTGPU_TILED=ON cannot turn it on for Old. Never with the natsurf6 wide
# experiment: its soft draws change filterOverride before the checked draw, and a held run that merges (blend and fog
# back where they were) does not compare filterOverride, so the open batch would flush with the new filter.
option(CTRPORT_KNIGHTGPU_LAZY "Hold blend and fog calls that change nothing" ON)
# knightgpu T1 (on O9 only): O9's eager blend and fog setters write citro3d's state straight into the command buffer
# (the changed combiner stages, the blend word), so the next batch keeps the texture-only draw shortcut. OFF
# (build.sh knightgpu-texenv=off) builds the same binary as O9 alone.
option(CTRPORT_KNIGHTGPU_TEXENV "Cheaper blend and fog switches" ON)
if(CTRPORT_KNIGHTGPU_LAZY AND CTRPORT_GAME STREQUAL "deltarune" AND CTRPORT_TARGET STREQUAL "n3ds" AND
   CTRPORT_KNIGHTGPU_TILED AND NOT CTRPORT_NATSURF6_WIDE)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY
        COMPILE_DEFINITIONS CTRPORT_KNIGHTGPU_LAZY_ON)
    if(CTRPORT_KNIGHTGPU_TEXENV)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY
            COMPILE_DEFINITIONS CTRPORT_KNIGHTGPU_TEXENV_ON)
    endif()
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=CtrRenderer_uploadVideoFrame,--wrap=CtrRenderer_fillVideoSurface
        -Wl,--wrap=CtrRenderer_createVideoSurface,--wrap=CtrRenderer_releaseVideo)
    if(CTRPORT_GAME STREQUAL "deltarune")
        target_link_options(ctrport PRIVATE -Wl,--wrap=Crispart_drawTexture)
    endif()
endif()
# knightgpu dspe (DELTARUNE New): typed regions' draw_surface_part_ext calls with real arguments
# (Knight_scalarSurfacePartExt, vm_builtins.c's end); SESSION adds their draw session (vine_titancpu.inc's
# Knight_stripDrawExt). build.sh turns on both this and the generator's side (CTRPORT_AOT_DSPE for tools/aot/typed.py).
set(CTRPORT_KNIGHTGPU_DSPE "OFF" CACHE STRING "draw_surface_part_ext in typed AOT regions: OFF, SCALAR or SESSION (build.sh: SESSION in DELTARUNE New)")
if(NOT CTRPORT_KNIGHTGPU_DSPE STREQUAL "OFF" AND CTRPORT_GAME STREQUAL "deltarune" AND CTRPORT_TARGET STREQUAL "n3ds")
    set_property(SOURCE "${ENGINE_DIR}/src/vm_builtins.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_KNIGHTGPU_DSPE)
    if(CTRPORT_KNIGHTGPU_DSPE STREQUAL "SESSION")
        set_property(SOURCE "${ENGINE_DIR}/src/vm_builtins.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c"
                     APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_KNIGHTGPU_DSPE_SESSION)
    endif()
endif()
# flowend (both games): the audio loader thread's decode reads into the SFX cache go in pieces with every queued sound
# read done between them (ctr_audio_system.c's end). Wrapped, so runPrepDecode, utaDecRead and the stream decode
# keep their code; only their call target changes, and other threads' reads pass straight through.
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrDecoder_read)
# flowend (UNDERTALE only): the room's planned sounds stay out of keepLinearFloor's sound shedding (ctr_audio_system.c's
# end). Wrapped, so ctr_textures.c and z_utsfx.c keep their code.
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=CtrAudioSystem_beginSfxPlan,--wrap=CtrAudioSystem_preloadSfx,--wrap=CtrAudioSystem_queueSfx,--wrap=CtrAudioSystem_shedSfx)
endif()
# flowend (both games): the next created stream is opened ahead of its play on the opener thread, at its "waiting"
# note (ctr_audio_system.c's end). Wrapped, so openStream and the opener keep their code.
if(CTRPORT_USE_TREMOR AND TREMOR_INCLUDE_DIR AND TREMOR_LIBRARY AND OGG_LIBRARY) # the code needs Tremor's state
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrDecoder_openFile,--wrap=CtrWatchdog_note)
    # pacer C3 (UNDERTALE Old 3DS): streams with the same codebooks share one decoded set (ctr_audio_system.c's end).
    # Only vorbisfile.o calls these two, so only its call targets change. The code reads Tremor's private set-up
    # (codec_setup_info: books +0x1c, book_param +0x820, fullbooks +0xc20; codebook 0x34 B), which no installed header
    # declares, so it is on only for the libvorbisidec.a whose layout was checked (3ds-libvorbisidec 1.2.1, disassembly
    # of block.o / info.o / sharedbook.o). Any other build of the library: C3 compiles out and Tremor's own path runs.
    if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds" AND NOT CTRPORT_AUDIO_METRICS)
        file(SHA256 "${TREMOR_LIBRARY}" ctrport_tremor_sha256)
        if(ctrport_tremor_sha256 STREQUAL "8b40b8425702d85fe5bc4249204069184da6c5293817a950ffee8be55d6c7b23")
            target_compile_definitions(ctrport PRIVATE CTRPORT_PACER_SHARE)
            target_link_options(ctrport PRIVATE -Wl,--wrap=vorbis_synthesis_init,--wrap=vorbis_info_clear)
        else()
            message(STATUS "Vorbis codebook share off: ${TREMOR_LIBRARY} is not the checked Tremor build")
        endif()
    endif()
    # soulahead r2 (UNDERTALE; source/ctr_soulahead.inc): a stream's open is seen at its read-ahead start, and each
    # room change at the runner's physics set-up. Wrapped, so openStream and the runner keep their code.
    if(CTRPORT_GAME STREQUAL "undertale")
        target_link_options(ctrport PRIVATE -Wl,--wrap=CtrDecoder_startReadAhead,--wrap=Physics_initRoom)
    endif()
endif()
# pacer A + E1 (UNDERTALE Old 3DS): the audio threads' blocks of up to 256 KiB come from an arena of their own, so a
# core-1 audio thread paused inside malloc or free (the app time limit) no longer holds newlib's heap lock against the
# game thread (ctr_audio_system.c's end). newlib's allocator entries are wrapped (only the call targets in newlib's own
# members change) and ctr_memory.c's free and usable-size paths end in the arena's. Not with the diagnostics that wrap
# the same entries (heap profiler, audiometrics, btlentry's diag): those keep newlib's heap for every thread.
option(CTRPORT_PACER_ARENA_LOG "Test only: audio arena peak, fallback and heap-lock census log lines (never release)" OFF)
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds" AND NOT CTRPORT_AUDIO_METRICS
   AND NOT CTRPORT_HEAP_PROFILE AND NOT CTRPORT_BTLENTRY_DIAG AND NOT CTRPORT_BTLENTRY_FAULT)
    target_compile_definitions(ctrport PRIVATE CTRPORT_PACER_ARENA)
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=_malloc_r,--wrap=_calloc_r,--wrap=_realloc_r,--wrap=_memalign_r)
    if(CTRPORT_PACER_ARENA_LOG)
        if(CTRPORT_RELEASE_SOURCE_URL)
            message(FATAL_ERROR "arenalog is a test word, never a release")
        endif()
        target_compile_definitions(ctrport PRIVATE PACER_ARENA_LOG) # E1: the release arena's size
    endif()
elseif(CTRPORT_PACER_ARENA_LOG)
    message(FATAL_ERROR "arenalog needs the audio arena: UNDERTALE o3ds, no heap profiler, audiometrics or btlentry diag")
endif()

# utold Continue transition: registration is cold and all new storage is late.
if(CTRPORT_GAME STREQUAL "undertale")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_utold_contblack.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    target_link_options(ctrport PRIVATE -Wl,--wrap=Btnprompt_registerAll)
endif()

# utlife: Outside Room's UT compatibility bounds; absent from DR builds.
if(CTRPORT_GAME STREQUAL "undertale")
    target_sources(ctrport PRIVATE "${ENGINE_DIR}/src/z_utlife.c")
    set_source_files_properties("${ENGINE_DIR}/src/z_utlife.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants")
endif()

# hitcheck: all UT box readers select PC bounds. Install inside the
# colexact/RNG assembly chain.
if(CTRPORT_GAME STREQUAL "undertale")
    target_sources(ctrport PRIVATE "${ENGINE_DIR}/src/z_hitcheck.c")
    set_source_files_properties("${ENGINE_DIR}/src/z_hitcheck.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables"
        COMPILE_DEFINITIONS CTRPORT_BBOX_ROUND)
    if(CMAKE_BUILD_TYPE STREQUAL "Release" AND NOT CTRPORT_PROFILE AND NOT CTRPORT_HEAP_PROFILE AND NOT CTRPORT_FREEWINS)
        get_target_property(hitcheck_delegate ctrport C_COMPILER_LAUNCHER)
        set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
            "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/hitcheck_compile.py;${hitcheck_delegate};--hitcheck-compiler")
        set_property(SOURCE "${ENGINE_DIR}/src/runner.c" "${ENGINE_DIR}/src/vm_builtins.c" "${ENGINE_DIR}/src/spatial_grid.c"
            APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_HITCHECK_ROUTED)
        set_property(SOURCE "${ENGINE_DIR}/src/runner.c" "${ENGINE_DIR}/src/vm_builtins.c" "${ENGINE_DIR}/src/spatial_grid.c"
            APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/hitcheck_compile.py")
    endif()
endif()

# colexact: append the new bbox correction object, preserving earlier weak helpers.
if(CTRPORT_GAME STREQUAL "undertale")
    if(CMAKE_BUILD_TYPE STREQUAL "Release" AND NOT CTRPORT_PROFILE AND NOT CTRPORT_HEAP_PROFILE AND NOT CTRPORT_FREEWINS)
        set_property(SOURCE "${ENGINE_DIR}/src/spatial_grid.c" "${ENGINE_DIR}/src/debug_overlay.c"
            APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_LAYERFIX_RELEASE_LAYOUT)
    endif()
    target_sources(ctrport PRIVATE "${ENGINE_DIR}/src/z_colexact.c")
    set_source_files_properties("${ENGINE_DIR}/src/z_colexact.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
endif()

# utbugs4: replace center before VM_create caches it, set Runner position hooks before room creation events.
if(CTRPORT_GAME STREQUAL "undertale")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/analysis/utwindow_compile.py")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_utwindow.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_utold_contblack.c" APPEND PROPERTY
        COMPILE_DEFINITIONS __real_Btnprompt_registerAll=CtrUtWindow_register)
    # The room change reaches the real function from ctr_loadaudio_mix.inc (CtrLoadmix_handleRoomChange, included by
    # ctr_audio_system.c); on z_freebies.c this define would be dead and the window hooks never
    # installed. tools/analysis/test_utwindow_chain.py checks the chain from the caller.
    # utfade (source/z_utfade.c) sits in front: a door's room change shows black while the room loads. The chain is
    # CtrLoadmix_handleRoomChange -> CtrUtfade_pendingRoom -> CtrGameover_pendingRoom -> CtrListfree_pendingRoom
    # -> CtrUtWindow_pendingRoom -> the real function; each unit's __real_ call names the next link. No new link wraps.
    # (listfree's two defines sit with game over's, near the end of this file.)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_audio_system.c" APPEND PROPERTY
        COMPILE_DEFINITIONS __real_Runner_handlePendingRoomChange=CtrUtfade_pendingRoom)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_utfade.c" APPEND PROPERTY
        COMPILE_DEFINITIONS __real_Runner_handlePendingRoomChange=CtrGameover_pendingRoom)
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_utfade.c" PROPERTIES COMPILE_OPTIONS
        "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
    # utfadeprobe (build.sh "utfadeprobe", tests only, never Release): z_utfade.c writes the game screen's picture
    # during each room change's load to the game folder (its probe's comment says how).
    option(CTRPORT_UTFADE_PROBE "Test only: write the game screen's picture during each room change's load" OFF)
    if(CTRPORT_UTFADE_PROBE)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_utfade.c" APPEND PROPERTY COMPILE_DEFINITIONS
            CTRPORT_UTFADE_PROBE)
    endif()
endif()

if(CTRPORT_GAME STREQUAL "deltarune")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrArgbind_unloadGame)
endif()
# labcut: one lab-only join wrapper. Keep its late input last after player-facing units.
target_link_options(ctrport PRIVATE -Wl,--wrap=CtrExit_closeLog)
# depthmove (DELTARUNE only): runner.c keeps automatic layers' element lists as deques (z_depthmove.c). The other
# objects' layer lookups are wrapped so that a list they grow with arrput always has a spare slot; runner.c's own
# calls are direct.
if(CTRPORT_GAME STREQUAL "deltarune")
    set_property(SOURCE "${ENGINE_DIR}/src/runner.c" "${ENGINE_DIR}/src/z_depthmove.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_DEPTHMOVE)
    target_link_options(ctrport PRIVATE -Wl,--wrap=Runner_findRuntimeLayerById)
endif()

# knsurf: a forced-off control compiles the original call and no new code.
option(CTRPORT_KNSURF "Reuse a prepared surface strip batch on DELTARUNE New" ON)
if(CTRPORT_KNSURF AND CTRPORT_GAME STREQUAL "deltarune" AND CTRPORT_TARGET STREQUAL "n3ds" AND NOT CTRPORT_PROFILE)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY
        COMPILE_DEFINITIONS CTRPORT_KNSURF)
endif()

# sharebuf: surfaces made by the objects the builder lists (romfs:/roomplan/sharebuf.dtp,
# tools/roomplan/build_sharebuf.py) share one buffer. ctr_renderer_sharebuf.inc is compiled in the vine helper pass
# only (the original pass, and so the file's own code, never sees it); vine_old_observer_compile.py routes the calls
# to it in the assembly, and its sections are linked last. Off (build.sh sharebuf=off) compiles none of it;
# build.sh sharebuf=test forces one violation, to show its log fires. G2 (ctr_renderer_sharebuf_g2.inc, appended
# after G1 in sections of its own) is on with sharebuf; sharebuf=g1 leaves it out (the base of its layout check),
# and sharebuf=fulltest fills every whole clear of a shared scratch whole and checks the rows G2 would have filled
# (SHAREBUF BOX MISS), a test build.
option(CTRPORT_SHAREBUF "Let listed objects' surfaces share one buffer on DELTARUNE New" ON)
option(CTRPORT_SHAREBUF_TEST "Force one sharebuf violation (test builds only)" OFF)
option(CTRPORT_SHAREBUF_G2 "Sharebuf G2: whole clears of shared scratches fill only the rows drawn on" ON)
option(CTRPORT_SHAREBUF_FULLTEST "Fill shared scratches whole and check G2's rows (test builds only)" OFF)
if(CTRPORT_SHAREBUF AND CTRPORT_GAME STREQUAL "deltarune" AND CTRPORT_TARGET STREQUAL "n3ds")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY
        COMPILE_DEFINITIONS CTRPORT_SHAREBUF)
    # The helper pass's include is in no dependency file the original pass writes.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer_sharebuf.inc" "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/analysis/vine_extract.py")
    if(CTRPORT_SHAREBUF_G2)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY
            COMPILE_DEFINITIONS CTRPORT_SHAREBUF_G2)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY OBJECT_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer_sharebuf_g2.inc")
    endif()
    if(CTRPORT_SHAREBUF_TEST)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY
            COMPILE_DEFINITIONS CTRPORT_SHAREBUF_TEST)
    endif()
    if(CTRPORT_SHAREBUF_G2 AND CTRPORT_SHAREBUF_FULLTEST)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY
            COMPILE_DEFINITIONS CTRPORT_SHAREBUF_FULLTEST)
    endif()
endif()

# dlghold: retain genuine dialogue gaps, but end replay on the first menu frame.
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_dlghold.c" PROPERTIES COMPILE_OPTIONS "-Os;-fno-merge-constants")
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrDialogue_holdAllowed
        -Wl,--undefined=__wrap_CtrDialogue_holdAllowed)
else()
    # DELTARUNE New: Crisp art's ARM entry is fpsbox's retained one (ctr_fpsbox.c, CtrFpsbox_crispVeneer, which
    # z_crispart.c names); dlghold adds none of its own (one shared entry).
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrDialogue_init)
endif()

# flowerhw L2 (DELTARUNE New): the phase plan's eviction drops the wanted marks of the tiles it took (z_phaseplan.c's
# ppEvict), so the fill doesn't load them again at once. New only: DELTARUNE Old keeps its phase plan as it is.
# CTRPORT_FLOWERHW_PPFORCE is TEST-ONLY, never in a release: the eviction runs as if no room were left and logs L2's
# counts, so Azahar (which never reaches phase 4) takes the path; with L2 OFF it is the control arm.
option(CTRPORT_FLOWERHW_L2 "Drop the wanted marks of the tiles the phase plan evicts on DELTARUNE New" ON)
option(CTRPORT_FLOWERHW_PPFORCE "TEST-ONLY: force the phase plan's eviction and log L2's counts" OFF)
if(CTRPORT_GAME STREQUAL "deltarune" AND CTRPORT_TARGET STREQUAL "n3ds")
    if(CTRPORT_FLOWERHW_L2)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_phaseplan.c" APPEND PROPERTY
            COMPILE_DEFINITIONS CTRPORT_PPL2)
    endif()
    if(CTRPORT_FLOWERHW_PPFORCE)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_phaseplan.c" APPEND PROPERTY
            COMPILE_DEFINITIONS CTRPORT_PPFORCE)
    endif()
endif()

# GPU kick: while a DELTARUNE New frame still
# records, an existing split hands the GPU the commands recorded so far (ctr_gpu_kick.inc, included at the end of
# ctr_gpu_queue.c). build.sh's gpukick words; default ON in DELTARUNE New in multi mode with the rev3 gate, and
# "gpukick=off" is the control: then no object or link command changes. The flags and hooks never reach
# UNDERTALE or DELTARUNE Old. The launcher compiles each ordinary body without the kick and
# appends only the kick's late sections; z_knightnew_history.c's wrappers and benchfix's draw wait keep their bodies,
# with only their downstream calls routed (tools/analysis/cheaplevers_kick_compile.py). Mode: single (one prefix per
# recording, history guard), multi (a prefix at each later split once the last is off the GPU, series-time guard) or
# multi-force (every recording; Azahar identity diagnostic only, never a console or release package).
# Rev2: no prefix in a frame that loads or sync-copies textures, or right after one that loaded
# (C3D_SyncTextureCopy is wrapped to count them), and a per-frame kick trace for slow frames in the log.
# Rev3: multi kicks only after 3 frames in a row whose main + GPU passed the
# slot while each fit it (ctr_gpu_kick.inc's gate), and logs each turn of the gate.
# KM rev 5 (append-only): a bounded chain of 8 KB ranges, the gate on the
# late-serial shape, no frame-end self-joins (ctr_gpu_kick5.inc). The launcher's first helper pass still builds rev 4.1
# (ctr_gpu_kick.inc) in place, its exports branching to rev 5, whose code, constants and state are appended in their
# own late sections (.pacer_km5_late), so no existing address moves. Multi only (the single prefix is gone).
option(CTRPORT_GPU_KICK "Submit flushed command prefixes while recording (DR New)" ON)
set(CTRPORT_GPU_KICK_MODE "multi" CACHE STRING "GPU kick mode: multi or multi-force (identity diagnostic)")
# Compact per-frame trace (KT lines between bench windows, a 1024-record ring): OFF for release;
# console row builds turn it on (build.sh gpukick-trace).
option(CTRPORT_GPU_KICK_TRACE "GPU kick per-frame trace between bench windows (KM rev 5; row builds only)" OFF)
if(CTRPORT_GAME STREQUAL "deltarune" AND CTRPORT_TARGET STREQUAL "n3ds" AND CTRPORT_GPU_KICK)
    set(kick_sources "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gpu_queue.c"
                     "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c"
                     "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_memory.c"
                     "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_benchmark.c")
    if(CTRPORT_KNIGHTNEW_HISTORY)
        list(APPEND kick_sources "${CMAKE_CURRENT_SOURCE_DIR}/source/z_knightnew_history.c")
    endif()
    set_property(SOURCE ${kick_sources} APPEND PROPERTY COMPILE_DEFINITIONS CTR_GPU_KICK)
    if(CTRPORT_GPU_KICK_MODE STREQUAL "multi")
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gpu_queue.c" APPEND PROPERTY
            COMPILE_DEFINITIONS CTR_KICK_MULTI)
    elseif(CTRPORT_GPU_KICK_MODE STREQUAL "multi-force")
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gpu_queue.c" APPEND PROPERTY
            COMPILE_DEFINITIONS CTR_KICK_MULTI CTR_KICK_FORCE)
    else()
        # KM rev 5's chain is the multi kick only; the single prefix (cheaplevers) is gone.
        message(FATAL_ERROR "CTRPORT_GPU_KICK_MODE must be multi or multi-force")
    endif()
    get_target_property(kick_delegate ctrport C_COMPILER_LAUNCHER)
    set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
        "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/analysis/cheaplevers_kick_compile.py;${kick_delegate};--kick-cc--")
    set_property(SOURCE ${kick_sources} APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gpu_kick.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gpu_kick.inc"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gpu_kick_renderer.inc"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gpu_kick5.inc"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gpu_kick5_renderer.inc"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gpu_kick_chain.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/analysis/cheaplevers_kick_compile.py")
    # The same link options as cheaplevers' release31 kick (waitDraws, beginFrame and endFrame are wrapped already
    # in DELTARUNE New: benchfix and Knight GPU-1; the launcher renames the kick's own links into those chains).
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=C3D_FrameSplit,--wrap=C3D_FrameEnd,--wrap=CtrGpu_frameEndBehind
        -Wl,--wrap=CtrGpu_waitIdle,--wrap=CtrGpu_waitDraws,--wrap=CtrGpu_busy
        -Wl,--wrap=CtrGpu_wrapCommandBuffer,--wrap=CtrGpu_cancelCopy,--wrap=CtrRenderer_beginFrame
        -Wl,--wrap=CtrRenderer_endFrame,--wrap=CtrRenderer_stopBackgroundWork,--wrap=C3D_SyncTextureCopy
        -Wl,--wrap=gxCmdQueueRun,--wrap=CtrPacer_stressStep
        -Wl,-u,C3D_FrameSplit,-u,C3D_FrameEnd,-u,CtrGpu_frameEndBehind
        -Wl,-u,CtrGpu_waitIdle,-u,CtrGpu_waitDraws,-u,CtrGpu_busy
        -Wl,-u,CtrGpu_wrapCommandBuffer,-u,CtrGpu_cancelCopy,-u,CtrRenderer_beginFrame,-u,C3D_SyncTextureCopy)
    # KM rev 4.1: the totals are bench-only output, printed as a test run ends (main.c's CtrBench_takeFinished call).
    # frametrace wraps that call itself (a symbol is wrapped once): with it on, KM prints no totals.
    if(NOT CTRPORT_FRAMETRACE)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gpu_queue.c" APPEND PROPERTY
            COMPILE_DEFINITIONS CTR_KICK_BENCH_TOTALS)
        target_link_options(ctrport PRIVATE -Wl,--wrap=CtrBench_takeFinished)
        if(CTRPORT_GPU_KICK_TRACE)
            # Read only by rev 5's helper pass (the launcher drops it from the ordinary and rev 4.1 passes).
            set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gpu_queue.c" APPEND PROPERTY
                COMPILE_DEFINITIONS CTR_KICK_FRAME_TRACE)
        endif()
    endif()
endif()

# drhitbox: append-only WAD17 / GM 2022.9 legacy collision correction.
# Do not add this object, adapter, or wraps to UNDERTALE.
if(CTRPORT_GAME STREQUAL "deltarune")
    target_sources(ctrport PRIVATE "${ENGINE_DIR}/src/z_drhitbox.c")
    set_source_files_properties("${ENGINE_DIR}/src/z_drhitbox.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    get_target_property(drhitbox_delegate ctrport C_COMPILER_LAUNCHER)
    set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
        "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/drhitbox_compile.py;${drhitbox_delegate};--drhitbox-compiler")
    set_property(SOURCE "${ENGINE_DIR}/src/collision_compat.c" "${ENGINE_DIR}/src/runner.c"
        APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/drhitbox_compile.py")
    target_link_options(ctrport PRIVATE -Wl,--wrap=Colflip_registerAll,--wrap=Colflip14_scanPixels)
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/pinwheel.cmake")

# dlgtop: UT loading only; DR compile and link paths are untouched.
if(CTRPORT_GAME STREQUAL "undertale")
# loadgame: choose the console screen before its first print; retain main's calls.
target_link_options(ctrport PRIVATE -Wl,--wrap=consoleInit,--wrap=gfxFlushBuffers)
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_benchmark.c"
    APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_BENCH_STATUS_FLUSH)
target_link_options(ctrport PRIVATE -Wl,--wrap=gfxSetScreenFormat)
# Keep the console control-character dispatch in its late code section. GCC's
# jump table otherwise adds 14 bytes to ordinary rodata before the AOT tables.
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_rgb8_console.c"
    APPEND PROPERTY COMPILE_OPTIONS -fno-jump-tables)

# The loading screen's two swap calls go to the startup cover (loadgame_compile.py).
get_target_property(loadgame_delegate ctrport C_COMPILER_LAUNCHER)
set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
    "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/loadgame_compile.py;${loadgame_delegate};--loadgame-compiler")
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_loadscreen.c"
    APPEND PROPERTY OBJECT_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/loadgame_compile.py")
endif()

# drawbatch: seam copies are for the Old models (a burst of draws there holds a frame; the New 3DS has the time).
if(NOT CTRPORT_TARGET STREQUAL "o3ds")
    target_compile_definitions(ctrport PRIVATE CTRPORT_SEAM_OFF)
endif()
# drawbatch: seam copies (source/z_seamcopy.c, UNDERTALE only), in their own unit so ctr_renderer.c keeps its code and
# static data where they were; late code only, its formats named late constants (no printf folding, no switch
# tables in .rodata).
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_seamcopy.c" PROPERTIES
    COMPILE_OPTIONS "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
# thinrule (first update, UNDERTALE only): Smart smoothing's whole-rows table, read after the item verdicts (the font
# verdict and display caps chains, source/ctr_wrap_chain.h). Late code only; its strings are named late constants.
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_thinrule.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
# numcache (both games): a thread's number-cache walk takes newlib's real list count, and the
# UNDERTALE Old 3DS audio arena's calloc zeroes its whole block (source/z_numcache.c). Late code only; no strings.
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_numcache.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
# dwkeep (UNDERTALE only): data.win's later opens to read are sub-files of one kept handle, so
# they skip the game folder's lookup (source/z_dwkeep.c; a link of CtrOpenFiles_track's chain, ctr_wrap_chain.h).
# Late code only; its strings are named constants in its late text.
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_dwkeep.c" PROPERTIES COMPILE_OPTIONS
    "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")

# thinart: small late-only loader; keep all literals named in its late section.
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_thinart.c" PROPERTIES
    COMPILE_OPTIONS "-Os;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")

# UNDERTALE RNG and GM 1.4 rounding redirects run after the canonical-pool pass.
if(CTRPORT_GAME STREQUAL "undertale")
    get_target_property(rngexact_delegate ctrport C_COMPILER_LAUNCHER)
    set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
        "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/rngexact_compile.py;${rngexact_delegate};--rngexact-compiler")
    set_property(SOURCE "${ENGINE_DIR}/src/vm_builtins.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/rngexact_compile.py")
endif()

# saveaudit: startup cannot expose a partial save index or failed backup recovery.
# Redirect only the three external calls in this object, preserving its bodies.
if(CTRPORT_GAME STREQUAL "undertale")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_file_system.c" APPEND PROPERTY
        COMPILE_DEFINITIONS "opendir=CtrSaveaudit_scanOpen;readdir=CtrSaveaudit_scanNext;CtrSafeSave_recover=CtrSaveaudit_scanRecover")
endif()

# R333: test-only fatal UI injection, isolated from the player's saves directory.
option(CTRPORT_SAVEAUDIT_FATAL_TEST "Inject startup EIO against saveaudit-fatal-test only (never ship)" OFF)
if(CTRPORT_GAME STREQUAL "undertale")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_saveaudit_scan.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants")
    if(CTRPORT_SAVEAUDIT_FATAL_TEST)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_saveaudit_scan.c" APPEND PROPERTY
            COMPILE_DEFINITIONS "CTRPORT_SAVEAUDIT_FATAL_TEST")
    endif()
endif()

# Native UT 1.08 serialization, before auditfixe's existing INI cache wrappers.
# Redirect one already-late registration call; leave engine object bytes intact.
if(CTRPORT_GAME STREQUAL "undertale")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_inisafe.c" APPEND PROPERTY
        COMPILE_DEFINITIONS "__real_VMBuiltins_registerAll=CtrSaveaudit_registerAll")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_saveaudit_format.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants")
endif()

# audpar: append the audio object's Sans music and sound duplicate bodies and route their calls.
if(CTRPORT_GAME STREQUAL "undertale" AND CMAKE_BUILD_TYPE STREQUAL "Release")
    get_target_property(audpar_delegate ctrport C_COMPILER_LAUNCHER)
    set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
        "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/audpar_compile.py;${audpar_delegate};--audpar-compiler")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_audio_system.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/audpar_compile.py;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/sfxlate_object.py")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_audio_system.c" APPEND PROPERTY
        COMPILE_DEFINITIONS "CTRPORT_SANS_MUSIC_FROZEN")
endif()

# Remember the menu-open snapshot and submit pending edits at
# the existing post-loop call, before teardown. Only call targets change in main.
if(CTRPORT_GAME STREQUAL "undertale")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY
        COMPILE_DEFINITIONS "CtrArgui_menuOpen=Upd1_menuOpen;CtrRenderer_endFlickerProbe=Upd1_endFlickerProbe;ctrReleaseStatsFormat=Upd1_statsFormat")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_fps_clock.c" APPEND PROPERTY
        COMPILE_DEFINITIONS "ctrReleaseStatsFormat=Upd1_statsFormat")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_upd1_audio.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_upd1_options.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants")
endif()

# battlesplit (UNDERTALE): the split battle layout. All its code, constants and state are late
# (late_reserve.ld). It takes main.c's Runner_drawViews call, except in the test builds that take it themselves (the
# counter probe and the half census). The half census never splits; the counter probe passes the call on to it.
if(CTRPORT_GAME STREQUAL "undertale")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplitbsr.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    if(NOT CTRPORT_ASG_PROBE AND NOT CTRPORT_HALF_CENSUS)
        target_link_options(ctrport PRIVATE -Wl,--wrap=Runner_drawViews)
    elseif(NOT CTRPORT_HALF_CENSUS)
        # asgsmart: the counter probe's draw wrapper calls the split's by the name it has here, so a
        # probe run with battle_layout=1 splits and its counts are the Split's (the probe's step wrapper does the same
        # with inputlate's, above).
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" APPEND PROPERTY COMPILE_DEFINITIONS
                     "__wrap_Runner_drawViews=Battlesplit_drawViewsUnlinked")
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_asgprobe.c" APPEND PROPERTY COMPILE_DEFINITIONS
                     "AP_BATTLESPLIT")
    endif()
    # battlesplit11f: runner.c's run draws, so each later draw of a run is routed (z_battlesplit.c defines the
    # wrappers where runner.c makes the calls, UTK_PLAIN_RUNS).
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=CtrUtk_plainAt,--wrap=CtrUtk_plainBatch,--wrap=CtrUtk_turnedKept,--wrap=CtrUtk_turnedFast)
    # firebreak (fine runs, UNDERTALE Old): runner.c's arm and its question after the armed draw come to
    # ctr_renderer.c's end first, and the split's run wrappers call ctr_fbrtall.c's functions as their real ones
    # (which call ctr_renderer.c's, except for a draw bstall's strip could keep), so a fine run's later draws are
    # routed as a plain run's.
    # L2: the split's two plain run wrappers are renamed CtrBsRun_*, and ctr_fbrtall.c's run entries take the wraps'
    # names in front of them (a tall frame's moved fine run draws in the run).
    if(CTRPORT_TARGET STREQUAL "o3ds")
        target_link_options(ctrport PRIVATE -Wl,--wrap=CtrUtk_armPlain,--wrap=CtrUtk_plainReady)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" APPEND PROPERTY COMPILE_DEFINITIONS
                     "__real_CtrUtk_plainAt=CtrFbrTall_plainAt" "__real_CtrUtk_plainBatch=CtrFbrTall_plainBatch"
                     "CtrUtk_bsRunDraw11f=CtrFbr_runDraw"
                     "__wrap_CtrUtk_plainAt=CtrBsRun_plainAt" "__wrap_CtrUtk_plainBatch=CtrBsRun_plainBatch")
        # firebreak, the part run: the border script's calls (its AOT wrapper's and SansSpawn_borderFirst's) come to
        # ctr_renderer.c's end first, which puts its part draw in the table that script's draw_sprite_part calls last.
        target_link_options(ctrport PRIVATE -Wl,--wrap=UtFlames_borderDraw)
        # lever1 (a release may build it; build.sh
        # gives it to the draw path's UNDERTALE Old lab builds by default): turned fine runs and the stars, armed unless a
        # fastrow line lacks bit 1048576 (diag/ctr_lever1.inc and ctr_lever1_stars.inc at ctr_renderer.c's end; for the
        # bit, the --ini chain's battlesplit link and, for settings.ini's line, z_battlesplit.c's calls of the draw
        # path's key reader are wrapped). z_battlesplit.c takes the word for the composer's answer the lever asks
        # (CtrM0b_lever1Answers, at diag/ctr_m0b_fast.inc's end) and the stars' copies driver (ctr_m0b.inc).
        option(CTRPORT_LEVER1 "Turned fine runs and stars in the UNDERTALE Old draw path; default in lab builds" OFF)
        if(CTRPORT_LEVER1)
            if(NOT CTRPORT_GAME STREQUAL "undertale" OR NOT CTRPORT_M0B OR NOT CTRPORT_DRAWPATH)
                message(FATAL_ERROR "CTRPORT_LEVER1 is an UNDERTALE Old word with m0b and drawpath")
            endif()
            set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c"
                         APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_LEVER1)
            # A release (CTRPORT_RELEASE_SOURCE_URL) links the wraps but reads no lab key: lever1's fastrow arm is
            # compiled out (diag/ctr_lever1.inc, CTRPORT_LEVER1_RELEASE), and the adapter says the line.
            if(CTRPORT_RELEASE_SOURCE_URL)
                set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS
                             CTRPORT_LEVER1_RELEASE)
            endif()
            target_link_options(ctrport PRIVATE -Wl,--wrap=CtrArgui_chainOverrideBattlesplit,--wrap=CtrDrawpath_ini)
        endif()
    endif()
    # battlesplit17: every layer switch from z_battlesplit.c passes its band clip first (the wrapper is in that file,
    # battlesplit's AAC tenant; CtrRenderer_bsLayer itself stays where it is).
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrRenderer_bsLayer)
    # bsplace (build.sh "bsplace", tests only, never Release): L switches preset A's placement between (b) and (c).
    option(CTRPORT_BS_PLACESWITCH "Test only: L switches the split battle's box placement between (b) and (c)" OFF)
    if(CTRPORT_BS_PLACESWITCH)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" APPEND PROPERTY COMPILE_DEFINITIONS
            CTRPORT_BS_PLACESWITCH)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS
            CTRPORT_BS_PLACESWITCH)
    elseif(CTRPORT_LABGUARD_ON)
        # devsplit (3DS mode on by default in dev builds): every dev
        # build (UNDERTALE, no release source URL) defaults battle_layout to Split when the menu, --ini and settings.ini
        # leave it unset. Nothing else differs from release's Split: per-fight seams (bsSeamB), the same present, no L
        # switch and no seam-crossing log (those stay bsplace's). Release builds never get the define and keep the
        # Original default.
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" APPEND PROPERTY COMPILE_DEFINITIONS
            CTRPORT_BS_DEVSPLIT)
    endif()
endif()

# E1: all new code, constants and state append after S7. Existing short labels
# and sprite bodies remain in place; the text builtin is wrapped before caching.
if(CTRPORT_GAME STREQUAL "undertale")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_errtext_e1.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=Colline14_registerAll,--wrap=CtrBtnprompt_begin,--wrap=CtrBtnprompt_buttonSprite
        -Wl,--wrap=CtrRenderer_chainDisplayInputlate,--wrap=CtrArgui_chainSaveEditsSmalltext,--wrap=Btnprompt_setLabels)
endif()

# Append legacy background dispatch after all existing assembly adapters. The
# runner and builtin compiler bodies remain frozen; only call targets change.
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    # These deliberate unmapped accesses/chunk-header writes exercise crashes.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_argcrash.c" APPEND PROPERTY COMPILE_OPTIONS "-Wno-array-bounds")
elseif(CMAKE_BUILD_TYPE STREQUAL "MinSizeRel")
    # GCC -Os treats distinct flicker.tag/words members as possibly overlapping.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_OPTIONS "-Wno-restrict")
endif()
if(CTRPORT_GAME STREQUAL "undertale")
    get_target_property(gmlstubs_delegate ctrport C_COMPILER_LAUNCHER)
    set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
        "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/gmlstubs_compile.py;${gmlstubs_delegate};--gmlstubs-compiler")
    set_property(SOURCE "${ENGINE_DIR}/src/runner.c" "${ENGINE_DIR}/src/vm_builtins.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/gmlstubs_compile.py")
    target_link_options(ctrport PRIVATE
        "-Wl,--wrap=VMBuiltins_getVariable" "-Wl,--wrap=VMBuiltins_setVariable")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_gmlstubs.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
endif()

# popbot: the overworld's popups follow the dialogue onto the bottom screen (z_popbot.c). All its code and constants
# append after menuborder on its branch (in S8b after papvoice); the dialogue path is only wrapped.
if(CTRPORT_GAME STREQUAL "undertale")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_popbot.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    # Steps 5 and 6 (z_popbot2.c), appended after every other late input; z_popbot.c's wrappers call into it.
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_popbot2.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrDialogue_init,--wrap=CtrDialogue_allowed)
    # Its settings link after keep-lit's (the same call in z_keeplit.c, another target): a popup open when dialogue
    # leaves the bottom screen is closed there.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_keeplit.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrRenderer_chainDisplayInputlate=CtrPopbot_setDisplay")
endif()

# dlgwhite's helper is emitted only by the UNDERTALE renderer's second pass.
if(CTRPORT_GAME STREQUAL "undertale")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_dlgwhite.inc"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_promonotice.inc"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/analysis/promonotice_compile.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/analysis/vine_extract.py")
endif()

# battletouch (UNDERTALE): the stylus in battles (source/z_battletouch.c, all late; DELTARUNE compiles it empty). Only
# call targets change: inputlate's CtrInput_take and Runner_step link (ctr_wrap_chain.h), and screens' calls to
# benchfidLoad, benchfidOverride and CtrDisplay_save (the battle_touch setting). Its options are two rows on the main
# page (tools/buildcache/builderx_compile.py routes optmenu's main-page keys and draw there).
# CTRPORT_TOUCH_TEST (build.sh "touchtest"; test builds only): touchscript.txt in the game folder drives the pen,
# and each stylus frame is logged.
if(CTRPORT_GAME STREQUAL "undertale")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_battletouch.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=CtrInput_take,--wrap=benchfidLoad,--wrap=benchfidOverride,--wrap=CtrDisplay_save)
    # The first-battle hint (split: painted on the top screen's finished frames before their flip): heldslow's wrap of
    # the frames' swap continues (Old) to framelead's (by its link name, bound to CtrFramelead_pacerSwap above), then to
    # Battletouch_pacerSwap, which calls the real swap; on New straight to Battletouch_pacerSwap. A call target only.
    if(CTRPORT_TARGET STREQUAL "o3ds")
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_frame_pacer.c" APPEND PROPERTY COMPILE_DEFINITIONS
            "__real_CtrScreens_pacerSwap=CtrFramelead_link_pacerSwap")
    else()
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_frame_pacer.c" APPEND PROPERTY COMPILE_DEFINITIONS
            "__real_CtrScreens_pacerSwap=Battletouch_pacerSwap")
    endif()
    # metfire: the Mettaton prompt's idle paint counts the consoles' uses (z_battletouch.c, btMfConsoleUsed):
    # every CtrLog_endConsole call from another object, and the log writer's flush of a page it printed on, reach it
    # first. Call targets only.
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrLog_endConsole,--wrap=CtrRgb8_flushPrinted)
endif()
option(CTRPORT_TOUCH_TEST "Test only: touchscript.txt drives the stylus in battles, and stylus frames are logged" OFF)
# A touch-test build is a dev build: its late code fits only with the UNDERTALE Old dev page, which a release source
# URL turns off. Refuse the combination instead of linking a touch test without that page.
if(CTRPORT_TOUCH_TEST AND CTRPORT_RELEASE_SOURCE_URL)
    message(FATAL_ERROR "CTRPORT_TOUCH_TEST is a test build and never a release (no CTRPORT_RELEASE_SOURCE_URL)")
endif()
if(CTRPORT_TOUCH_TEST)
    # runner.c: its default-draw forwarder (drawSelfLook) goes with the menus' code, as the pad is 0 in these builds.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battletouch.c" "${ENGINE_DIR}/src/runner.c" APPEND PROPERTY
                 COMPILE_DEFINITIONS CTRPORT_TOUCH_TEST)
endif()
# The pen log: test builds keep every stylus sample in a ring and write it as one [pen] line a while after
# the pen lifts, so a player's log has the console's samples. Never in a public build (CTRPORT_RELEASE_SOURCE_URL).
# The same switch gives battlesplit's pick log its bottom-screen sampler (z_battlesplit.c).
if(CTRPORT_GAME STREQUAL "undertale" AND NOT CTRPORT_RELEASE_SOURCE_URL)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battletouch.c"
                 "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c"
                 APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_PEN_LOG)
endif()
# warmup (UNDERTALE dev only): keep status-print work bounded independently of completed benchmark windows. Its own
# block, under the same guard: shotpure_build.py patches the pen-log block above as one exact anchor.
if(CTRPORT_GAME STREQUAL "undertale" AND NOT CTRPORT_RELEASE_SOURCE_URL)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_benchmark.c"
                 APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_BENCH_STATUS_ROWS=1)
endif()
# Peak-frame provenance is for UNDERTALE lab sweep logs, never published builds.
if(CTRPORT_GAME STREQUAL "undertale" AND NOT CTRPORT_RELEASE_SOURCE_URL AND NOT CTRPORT_PUBLISH)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_benchmark.c"
                 APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_SWEEP_PEAK_FRAME)
endif()
# Lab coverage sweeps create their screenshot folder at setup, before the first measured Step.
if(NOT CTRPORT_RELEASE_SOURCE_URL)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_benchmark.c"
                 APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_SWEEP_SETUP_MKDIR)
endif()
# benchglobal: the bench's global.X reaches the name's global VARI entry, as PUSHGLB does, not the first
# entry of that name (UNDERTALE's mercy: a monster's first, then the global). ctr_benchmark.c empties its id cache each
# time a data file is loaded. Release objects unchanged.
if(CTRPORT_GAME STREQUAL "undertale" AND NOT CTRPORT_RELEASE_SOURCE_URL)
    set_property(SOURCE "${ENGINE_DIR}/src/bench_script.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_benchmark.c"
                 APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_BENCH_GLOBAL_VARI)
endif()
# benchhid: a scene script's keys also take buttons and TOUCH@x,y, given to the console's own
# input reads (diag/ctr_bench_hid.c says how; engine/src/bench_script.h has the syntax). The benchglobal gate: UNDERTALE
# builds without a release source URL, so no release compiles or links any of it. Builds that would clash leave it
# out, and their scripts refuse the words as bad keys: playtest and fightgal (the tour's and greenswipe's pens,
# hidTouchRead), dimlightdiag (main.c's CtrBench_running). Every link sits beneath the existing wraps: inputlate's
# hidKeysHeld, optmenu's hidKeysUp (and in shots builds ctr_screens.c's hidScanInput) and
# touchquiz's CtrInput_take continue here; only call targets change. main.c's one lab-only line lets the script's SELECT
# open Options; the script's VK keys (bench_script.c) and inputlate's game-key delivery meet in one key state there. The
# lab probe on these reads (audiocap's menusound) is called from the adapter, with no wraps of its own.
if(CTRPORT_GAME STREQUAL "undertale" AND NOT CTRPORT_RELEASE_SOURCE_URL AND NOT CTRPORT_PLAY_TEST AND NOT CTRPORT_FIGHTGAL
   AND NOT CTRPORT_DIMLIGHT_DIAG)
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_bench_hid.c")
    set_property(SOURCE "${ENGINE_DIR}/src/bench_script.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_inputlate.c"
                 "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_BENCH_HID)
    set_property(SOURCE "${ENGINE_DIR}/src/bench_script.c" APPEND PROPERTY COMPILE_DEFINITIONS
                 "RunnerKeyboard_onKeyDown=CtrBenchHid_vkKeyDown" "RunnerKeyboard_onKeyUp=CtrBenchHid_vkKeyUp")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_inputlate.c" APPEND PROPERTY COMPILE_DEFINITIONS
                 "__real_hidKeysHeld=CtrBenchHid_keysHeld"
                 "RunnerKeyboard_onKeyDown=CtrBenchHid_padKeyDown" "RunnerKeyboard_onKeyUp=CtrBenchHid_padKeyUp")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_optmenu.c" APPEND PROPERTY COMPILE_DEFINITIONS
                 "__real_hidKeysUp=CtrBenchHid_keysUp")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_touchquiz.c" APPEND PROPERTY COMPILE_DEFINITIONS
                 "__real_CtrInput_take=CtrBenchHid_take")
    target_link_options(ctrport PRIVATE -Wl,--wrap=hidTouchRead,--wrap=hidKeysDown)
    if(CTRPORT_PLAYER_SHOTS)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_screens.c" APPEND PROPERTY COMPILE_DEFINITIONS
                     "__real_hidScanInput=CtrBenchHid_scanInput")
    else()
        target_link_options(ctrport PRIVATE -Wl,--wrap=hidScanInput)
    endif()
    if(CTRPORT_AUDIO_CAPTURE)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_bench_hid.c"
                     "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_audio_capture.c" APPEND PROPERTY COMPILE_DEFINITIONS
                     BENCHHID_AUDIO_CAPTURE)
    endif()
elseif(CTRPORT_AUDIO_CAPTURE AND DEFINED ENV{CTRPORT_MENUSOUND_PROBE})
    message(FATAL_ERROR "audiocap's menusound probe reads the HID through diag/ctr_bench_hid.c: "
        "UNDERTALE, no release source URL, playtest, fightgal or dimlightdiag")
endif()
# benchfps: a scene script's "fps on" shows the FPS counter during that scene (bench_script.h).
# UNDERTALE builds without a release source URL, so no release compiles or links any of it; dimlightdiag points
# ctr_argui.c's bench checks at its own probe, so it leaves this out. ctr_argui.c's three CtrBench_running calls (its
# paint, the prepared page and the carried counter) call ctr_benchmark.c's CtrBench_hidesOverlays instead, which hides
# them as before unless the running script said "fps on": only the call target changes.
if(CTRPORT_GAME STREQUAL "undertale" AND NOT CTRPORT_RELEASE_SOURCE_URL AND NOT CTRPORT_DIMLIGHT_DIAG)
    set_property(SOURCE "${ENGINE_DIR}/src/bench_script.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_benchmark.c"
                 APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_BENCH_FPS)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_argui.c" APPEND PROPERTY COMPILE_DEFINITIONS
                 "CtrBench_running=CtrBench_hidesOverlays")
endif()
# battletouch: the tap hold's "pace: tap hold bottom" line (ctr_renderer.c), touch-test builds
# only: its code and string sit in the production btswitch AAC input, so a plain dev build must link that
# input as release does (check_devonly_aac rule 1: dev's production end is release's used end).
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TOUCH_TEST)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c"
                 APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_BTH_LOG)
endif()
# menutime (UNDERTALE only): the options menu's open and close timed for the log, and
# its glyphs read in the game's load behind the loading bar so that its first open never reads the card, and the press
# that closes it no longer redraws its page (z_menutime.c). main.c's open, update, save, close, display caps, display
# set-up and frame wait, ctr_optmenu.c's screens' open, vblank waits and Legal mark, z_loadscreen.c's call of the first
# room's set-up (inside its loading-bar wrap) and z_roomplan.c's call of the texture cache's set-up are pointed at it by
# name: the same calls with other targets, so every existing object keeps its code and addresses. Its code (and
# ctr_optmenu.c's appended CtrOptmenu_pressResumes and CtrOptmenu_flushPage), constants and state (in the late data's
# reserve) are appended last.
if(CTRPORT_GAME STREQUAL "undertale")
    # reclaim: move only Old release startup code/constants; dev keeps its placement.
    if(CTRPORT_TARGET STREQUAL "o3ds" AND CTRPORT_RELEASE_SOURCE_URL)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_menutime.c" APPEND PROPERTY
            COMPILE_DEFINITIONS CTRPORT_RECLAIM_MENUTIME)
    endif()
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_menutime.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "Upd1_menuOpen=CtrMenutime_open" "CtrArgui_menuClose=CtrMenutime_close"
        "CtrBtnprompt_saveEdits=CtrMenutime_saveEdits" "CtrRenderer_capsAuditfixh=CtrMenutime_caps"
        "CtrRenderer_setDisplay=CtrMenutime_setDisplay" "CtrRenderer_beginFrame=CtrMenutime_beginFrame"
        "CtrArgui_menuUpdate=CtrMenutime_update")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_optmenu.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrMenu_chainOpenInputlate=CtrMenutime_screensOpen" "gspWaitForEvent=CtrMenutime_wait"
        "CtrLegalui_mark=CtrMenutime_legalMark")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_loadscreen.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "__real_Runner_initFirstRoom=CtrMenutime_initFirstRoom")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_roomplan.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "__real_CtrTextures_init=CtrMenutime_texturesInit")
endif()

# logfix (both games): the audio system's queued log records arrive whole, each ending its
# line (z_logfix.c). ctr_audio_system.c's formatting calls are pointed at CtrLogfix_vsnprintf by name, which marks a
# text that did not fit and keeps its newline; the sound-effect pack's posts go through CtrLogfix_post (its table in
# ctr_adpcm_pack.inc), which splits a record longer than a message slot. The same calls with other targets, so no
# existing code or address moves; the code and constants are appended last in late text.
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_audio_system.c" APPEND PROPERTY COMPILE_DEFINITIONS
    "vsnprintf=CtrLogfix_vsnprintf")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_logfix.c" PROPERTIES
    COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")

# heldslow (UNDERTALE only): a [held] record of each game-screen image that stayed up
# longer than its frames' slots planned (a late frame, a room change's load, a stall), and a [slow] record of each
# frame whose main thread took over 33.4 ms, split at main.c's watchdog marks; printed every [perf] window. The frames'
# swap is wrapped (ctr_argui.c's branch is its only caller); ctr_frame_pacer.c's flips, ctr_gpu_queue.c's display
# transfers, ctr_renderer.c's half-rate skip and main.c's stats call and marks are pointed at the appended code by
# name. No existing code or address moves. movehold: the flips' swaps go by way of
# CtrMovehold_swap (the end of ctr_frame_pacer.c), which counts the picture a screen move kept up, then heldslow's.
option(CTRPORT_DRAWBASE_PMU "Record the Old Split baseline (measurement only)" OFF)
option(CTRPORT_STEP_BENCH "Compare exact Step paths in an Old UNDERTALE drawbasepmu build" OFF)
if(CTRPORT_GAME STREQUAL "undertale")
    set(heldslow_mark CtrHeldslow_mark)
    if(CTRPORT_DRAWBASE_PMU)
        set(heldslow_mark DrawBase_mark)
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_frame_pacer.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "__real_gfxScreenSwapBuffers=CtrMovehold_swap" CTRPORT_HELDSLOW=1)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrPacer_skipSlot=CtrHeldslow_skipSlot")
    # The bottom count (ctr_gpu_queue.c's end): releaseReady asks it, and it asks dlgblank. C3D_FrameEnd's display
    # transfers go by way of the frame's note at its hand-over.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gpu_queue.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "C3D_FrameBufTransfer=CtrHeldslow_transfer" CTRPORT_HELDSLOW=1)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrPacer_logStats=CtrHeldslow_logStats" "CtrWatchdog_mark=${heldslow_mark}" CTRPORT_HELDSLOW=1
        "CtrBench_takeFinished=CtrBench_takeFinishedWithPace"
        # savewarn's (end of this file), which asks CtrBench_wantsBottomScreenWithPace.
        "CtrBench_wantsBottomScreen=CtrSavewarn_wantsBottom")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_heldslow.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrScreens_pacerSwap)
    if(CTRPORT_USE_TREMOR AND TREMOR_INCLUDE_DIR AND TREMOR_LIBRARY AND OGG_LIBRARY)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY COMPILE_DEFINITIONS
            "CtrMidfight_beginFrame=CtrSansMusic_beginFrame")
    endif()
endif()

# Old UNDERTALE Split baseline probe. Leave the ordinary objects and scene list alone.
if(CTRPORT_DRAWBASE_PMU)
    if(NOT CTRPORT_GAME STREQUAL "undertale" OR NOT CTRPORT_TARGET STREQUAL "o3ds"
       OR CTRPORT_RELEASE_SOURCE_URL)
        message(FATAL_ERROR "drawbasepmu requires an Old UNDERTALE measurement build")
    endif()
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_drawbase_pmu.c")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_drawbase_pmu.c" PROPERTIES
        COMPILE_OPTIONS "-Os")
    foreach(source ctr_benchmark ctr_frame_pacer ctr_gpu_queue)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/${source}.c" APPEND PROPERTY
            COMPILE_DEFINITIONS CTRPORT_DRAWBASE_PMU)
    endforeach()
    # asrkick (the L1D row pair): with the composer, its --ini chain hands drawbasepmu the drawbase_pmu_events
    # line (diag/ctr_m0b.inc's CtrM0b_ini, in z_battlesplit.c); every other build's objects are unchanged.
    if(CTRPORT_M0B)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" APPEND PROPERTY COMPILE_DEFINITIONS
            CTR_DRAWBASE_PMU_INI)
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrRenderer_endFrame=DrawBase_endFrame" "CtrBench_endFrameTimed=DrawBase_endFrameTimed")
    # The GX_* entry points: the GX work a frame (drawbase-gx.bin, emulator only; ctr_drawbase_pmu.c).
    # With drawcheck too, GX_ProcessCommandList has one wrapper, the draw check's (diag/ctr_drawcheck.c), whose call
    # of the real entry is drawbasepmu's count (its wrapper's body, named DrawBase_gxList), which then calls the real
    # entry: caller -> the recorder -> the count -> GX_ProcessCommandList. The count is the inner one, so it sees the
    # words that are sent. Neither file's source changes; the post-link check is told the chain.
    set(drawbase_gx_wraps --wrap=GX_ProcessCommandList,)
    set(drawbase_gx_chain "")
    if(CTRPORT_DRAWCHECK)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_drawcheck.c" APPEND PROPERTY COMPILE_DEFINITIONS
            "__real_GX_ProcessCommandList=DrawBase_gxList")
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_drawbase_pmu.c" APPEND PROPERTY COMPILE_DEFINITIONS
            "__wrap_GX_ProcessCommandList=DrawBase_gxList")
        set(drawbase_gx_wraps "") # the draw check's block wraps it
        set(drawbase_gx_chain "-DCHAIN=GX_ProcessCommandList:DrawBase_gxList")
    endif()
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrBench_takeFinishedWithPace,${drawbase_gx_wraps}--wrap=GX_MemoryFill,--wrap=GX_DisplayTransfer,--wrap=GX_TextureCopy,--wrap=GX_FlushCacheRegions)
    # Every call of the five reaches its wrapper, or the ELF is deleted (check_drawbase_gx_wraps.cmake: --wrap misses
    # calls made inside the object that defines the entry, as it did for the first hook on gxCmdQueueAdd).
    set_property(TARGET ctrport APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/check_drawbase_gx_wraps.cmake")
    add_custom_command(TARGET ctrport POST_BUILD
        COMMAND "${CMAKE_COMMAND}" "-DELF=$<TARGET_FILE:ctrport>" "-DNM=${CTRPORT_DKA_BIN}/arm-none-eabi-nm"
                "-DOBJDUMP=${CTRPORT_DKA_BIN}/arm-none-eabi-objdump" ${drawbase_gx_chain}
                -P "${CMAKE_CURRENT_SOURCE_DIR}/check_drawbase_gx_wraps.cmake"
        VERBATIM)
endif()

# dimlightdiag: test-only call redirections; release objects remain untouched.
if(CTRPORT_DIMLIGHT_DIAG)
    if(NOT CTRPORT_GAME STREQUAL "undertale")
        message(FATAL_ERROR "dimlightdiag requires undertale")
    endif()
    # Diagnostic scenes stay in the optional RomFS supplement. No new resident
    # constant or SD override, and no change to the release scene list.
    set(DIMLIGHT_SCENE_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/bench/dimlight_undertale.txt")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${DIMLIGHT_SCENE_SOURCE}")
    file(READ "${DIMLIGHT_SCENE_SOURCE}" dimlight_scenes)
    file(APPEND "${COVERAGE_ROMFS_FILE}" "\n${dimlight_scenes}")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_dimlight.c" APPEND PROPERTY
        COMPILE_DEFINITIONS "CTRPORT_DIMLIGHT_DIAG;svcSendSyncRequest=CtrDimdiag_send")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY
        COMPILE_DEFINITIONS "CtrBench_running=CtrDimdiag_mainRunning;CtrRenderer_endFrame=CtrDimdiag_endFrame")
    # menutime already names main's beginFrame/saveEdits targets in the respin.
    # Keep that outer layer and observe its continuation, avoiding duplicate
    # command-line definitions (and retaining its page-wait bookkeeping).
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/source/z_menutime.c")
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_menutime.c" APPEND PROPERTY
            COMPILE_DEFINITIONS "CtrRenderer_beginFrame=CtrDimdiag_beginFrame;CtrBtnprompt_saveEdits=CtrDimdiag_saveEdits")
    else()
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY
            COMPILE_DEFINITIONS "CtrRenderer_beginFrame=CtrDimdiag_beginFrame;CtrBtnprompt_saveEdits=CtrDimdiag_saveEdits")
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_argui.c" APPEND PROPERTY
        COMPILE_DEFINITIONS "CtrBench_running=CtrDimdiag_paintRunning")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_upd1_options.c" APPEND PROPERTY
        COMPILE_DEFINITIONS "CtrBtnprompt_saveEdits=CtrDimdiag_saveEdits")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY
        COMPILE_DEFINITIONS "CtrDimlight_setDisplay=CtrDimdiag_setDisplay;CtrPacer_frameEnding=CtrDimdiag_frameEnding")
    # The argui assembly branch enters heldslow's wrapper first. In composed
    # trees, redirect only that wrapper's continuation through the diagnostic;
    # the diagnostic then calls the real screen swap. Release has no aliases.
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/source/z_heldslow.c")
        # battletouch's hint swap now follows heldslow's wrap (ctr_frame_pacer.c's define): the diagnostic follows it.
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battletouch.c" APPEND PROPERTY
            COMPILE_DEFINITIONS "__real_CtrScreens_pacerSwap=CtrDimdiag_pacerSwap")
    else()
        # Without heldslow in the build, the diagnostic owns the
        # wrapper here, with the same observer and real-swap continuation.
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_dimlight.c" APPEND PROPERTY
            COMPILE_DEFINITIONS "CtrDimdiag_pacerSwap=__wrap_CtrScreens_pacerSwap")
    endif()
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrScreens_pacerSwap)
    set_property(SOURCE "${ENGINE_DIR}/src/sandbox_file_system.c" APPEND PROPERTY
        COMPILE_DEFINITIONS "CTRPORT_DIMLIGHT_DIAG")
endif()

# dimlight: the renderer's existing utwindow adapter routes its cold LCD operands.
# The outer adapter routes the watcher; it forwards renderer -c to the existing inner adapter.
if(CTRPORT_GAME STREQUAL "undertale")
    get_target_property(dimlight_delegate ctrport C_COMPILER_LAUNCHER)
    set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
        "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/dimlight_compile.py;${dimlight_delegate};--dimlight-compiler")
    foreach(dimlight_source ctr_renderer ctr_rosalina)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/${dimlight_source}.c" APPEND PROPERTY OBJECT_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/dimlight_compile.py")
    endforeach()
endif()

# layout (UNDERTALE): the element layout model, its settings keys (text_place, layout_preset) and the
# stylus's answer to what the bottom screen shows (z_layout.c, ctr_layout.h). ctr_argui.c's three display-settings calls
# are pointed at its links by name, the same size (argui -> layout -> screens); nothing else in it changes. All its
# code, constants and state are late (late_reserve.ld, "layout").
if(CTRPORT_GAME STREQUAL "undertale")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_layout.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_argui.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CtrDisplay_load=CtrLayout_chainLoad CtrDisplay_override=CtrLayout_chainOverride
        CtrDisplay_saveEdits=CtrLayout_chainSaveEdits)
    # A2: the display settings' chain goes errtext's wrap -> game-over lock -> CtrLayout_display18 -> inputlate's link (z_layout.c says
    # why: the battle's move up runs the whole chain before the frame without taking the frame's input).
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_errtext_e1.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "__real_CtrRenderer_chainDisplayInputlate=CtrGameover_display")
    # LAY-1: the beginFrame chain goes inputlate's link -> S4 -> game-over lock -> CtrLayout_chain18 (a Battle layout pick's repick, outside the
    # frame) -> shopsplit's wrap -> battlesplit's chain. inputlate's one call, another target (z_layout.c says why).
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_inputlate.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrRenderer_chainBeginFrameBattlesplit=CtrLayout_chain18")
    # The scene table (S3): build.sh resolves tools/layout/undertale-scenes.json against the player's data.win
    # (tools/layout/build_scenes.py); without one every battle is Original.
    if(CTRPORT_LAYOUT_SCENES_FILE)
        configure_file("${CTRPORT_LAYOUT_SCENES_FILE}" "${CTRPORT_ROMFS_DIR}/layout/undertale.lst" COPYONLY)
        add_custom_command(OUTPUT "${CTRPORT_3DSX_OUTPUT}" APPEND DEPENDS "${CTRPORT_ROMFS_DIR}/layout/undertale.lst")
    else()
        file(REMOVE "${CTRPORT_ROMFS_DIR}/layout/undertale.lst")
    endif()
endif()

# bonegate: utorder keeps its existing symbol names and slots; only its three continuation call targets change.
# The two diagnostic builds install their own tables during Draw, with no gate compiled or linked.
if(CTRPORT_GAME STREQUAL "undertale" AND NOT CTRPORT_HALF_CENSUS AND NOT CTRPORT_ASG_PROBE)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_utorder.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "__real_Runner_drawPre=Bonegate_drawPre" "__real_Runner_drawGUI=Bonegate_drawGUI"
        "__real_Instance_create=Bonegate_instanceCreate")
    target_link_options(ctrport PRIVATE -Wl,--wrap=Runner_addInstanceToObjectLists)
endif()

# ctr_renderer.c's C3D_FrameEnd link (the two blocks below, one per UNDERTALE target): bottompaint's; in a ballast build
# ballast's, which draws its quads and then calls bottompaint's (z_ballast.c). Ballast (build.sh ... ballast, UNDERTALE
# test builds only) also takes main.c's hidKeysUp, CtrRenderer_endFrame and --ini calls (CtrArgui_override, through
# ctr_display.h's redirect), each by name and the same size; hidKeysUp because main.c calls it once, in the main loop
# (hidScanInput is also the fatal and out-of-memory screens' poll, which must never spin); its code and constants go
# in the AAC sections after every production input and its state is the last late .bss line, so every other address
# is the plain build's.
set(CTRPORT_FRAMEEND_LINK CtrBottomPaint_frameEnd)
if(CTRPORT_BALLAST)
    set(CTRPORT_FRAMEEND_LINK CtrBallast_frameEnd)
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_ballast.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_ballast.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_BALLAST)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_BALLAST)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "hidKeysUp=CtrBallast_keysUp" "CtrRenderer_endFrame=CtrBallast_endFrame" "CtrArgui_override=CtrBallast_override")
endif()

# boxcache composition (paintchg): the transfer-kept path, heap state.
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "C3D_FrameBufClear=CtrBoxcache_frameBufClear")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "C3D_FrameEnd=${CTRPORT_FRAMEEND_LINK}")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_rosalina.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrDimlight_rosalinaSleep=CtrPaintchg_rosalinaSleep")
endif()

# Shared idle-bottom contract, both UNDERTALE targets. The new module
# continues through CtrRenderer_chainEndFrameBoxcache on Old, real endFrame on New.
if(CTRPORT_GAME STREQUAL "undertale")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_postkick.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "__real_CtrRenderer_endFrame=CtrBottomPaint_endFrame")
    if(NOT CTRPORT_TARGET STREQUAL "o3ds")
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS
            "C3D_FrameEnd=${CTRPORT_FRAMEEND_LINK}")
    endif()
    foreach(paintchg_writer main ctr_log ctr_argui ctr_optmenu ctr_renderer z_scanout z_loadscreen ctr_rosalina z_pacerflush z_argcrash z_selectland)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/${paintchg_writer}.c" APPEND PROPERTY COMPILE_DEFINITIONS
            "GSPGPU_FlushDataCache=CtrBottomPaint_cpuFlush")
    endforeach()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_dimlight.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrArgui_keepLit=CtrBottomPaint_keepLit")
    foreach(paintchg_entry CtrBlank_yieldBottom CtrDimlight_setDisplay CtrDimlight_noticeClear CtrScreens_screenshotNotice CtrDimlight_rosalinaSleep)
        target_link_options(ctrport PRIVATE "-Wl,--wrap=${paintchg_entry}")
    endforeach()
    # Frame counters serve the lab's skip proof only. The public release path
    # retains every draw/ownership decision without the counter writes/payload.
    if(CTRPORT_RELEASE_SOURCE_URL)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_boxcache.c" APPEND PROPERTY COMPILE_DEFINITIONS
            CTRPORT_PAINTCHG_RELEASE)
    endif()
endif()

# Frame is not a 1.0 feature. Sources remain
# recoverable, but neither an old CMake cache nor a private pack enables it.
if(CTRPORT_GAME STREQUAL "undertale")
    target_compile_definitions(ctrport PRIVATE CTRPORT_NO_BOTTOMFRAME)
endif()
file(REMOVE "${CTRPORT_ROMFS_DIR}/bottomframe.bin")
foreach(retired_frame_area RANGE 0 6)
    file(REMOVE "${CTRPORT_ROMFS_DIR}/bottomframe/${retired_frame_area}.bff")
endforeach()

include("${CMAKE_CURRENT_SOURCE_DIR}/asrholdbenchready.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/bench_scope.cmake")
# noticescroll: original call graphs and frozen bodies compile as before; three clear calls
# are redirected to the appended bulk clear (including its bridge preserving GCC's extra r1 promise).
# Reader edges use resident records and an 8 KiB decode cache, with bounded FILE fallback. Existing close/exit wrappers release both.
if(CTRPORT_GAME STREQUAL "undertale")
    get_target_property(noticescroll_delegate ctrport C_COMPILER_LAUNCHER)
    set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
        "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/noticescroll_compile.py;${noticescroll_delegate};--noticescroll-compiler")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_legal.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_audio_system.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_benchmark.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/noticescroll_compile.py")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_legal.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_noticescroll_cache.inc")
endif()

# Menu copies already own their presentation schedule. Qualify final object relocations
# after the normal layout adapters; leave all original body bytes and other copies alone.
if(CTRPORT_GAME STREQUAL "undertale")
    get_target_property(portmenu_delegate ctrport C_COMPILER_LAUNCHER)
    set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
        "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/portmenu_compile.py;${portmenu_delegate};--portmenu-compiler")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_menuborder.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_scanout.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_file_system.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/portmenu_compile.py")
endif()

# bottomflip (UNDERTALE only): with the game on top, a held bottom-screen flip is presented from
# the bottom's own vblank callback instead of the top's, and both screens' real shown intervals are counted (the late
# code at the end of source/ctr_frame_pacer.c). Link wraps only, so no existing body changes. CtrPacer_init's wrap (the
# state, made before the first frame) is DELTARUNE's pixfix's there; both are never in one build.
if(GAME_WAD_DEFINE STREQUAL "ENABLE_WAD16")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_frame_pacer.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_BOTTOMFLIP)
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=gspPresentBuffer,--wrap=gspIsPresentPending,--wrap=CtrBottomPaint_vblank1Lock,--wrap=CtrGpu_takePaceStats
        -Wl,--wrap=CtrPacer_init)
endif()

# stalecarry (UNDERTALE development builds only, never with a release source URL): each Game
# screen change's carry source, its buffers and an estimate of how long the carried frame shows, on the bench's
# screen-move line (source/z_stalecarry.c, with a reader of bottomflip's counts at the end of source/ctr_frame_pacer.c).
# Call targets
# only: ctr_renderer.c's game screen calls (the two moves only) and console close calls, bottomflip's real present calls
# and z_screenmovestamp.c's log calls go to the probe. Its death flash watch (battle_probe 32, off otherwise) adds
# bottomflip's call of the bottom painter's vblank lock, the GPU queue's frame flips (ctr_gpu_queue.c's
# gfxScreenSwapBuffers calls) and z_battlesplit.c's switch accessor (CTRPORT_STALECARRY).
# A diagnostic build only (build.sh ... stalecarry), off in every default development build and never a release: without
# the word nothing here is compiled, nothing is retargeted, the screen-move line goes to the normal log and battle_probe
# takes 0 to 31. Rows that read the carry fields or the death flash watch (battle_probe 32) need a stalecarry build.
option(CTRPORT_STALECARRY_PROBE "stalecarry: screen-move carry fields and the death flash watch (UNDERTALE diagnostics)" OFF)
if(CTRPORT_STALECARRY_PROBE AND (NOT GAME_WAD_DEFINE STREQUAL "ENABLE_WAD16" OR CTRPORT_RELEASE_SOURCE_URL))
    message(FATAL_ERROR "CTRPORT_STALECARRY_PROBE is an UNDERTALE diagnostic build: never a release "
        "(no CTRPORT_RELEASE_SOURCE_URL)")
endif()
if(CTRPORT_STALECARRY_PROBE)
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_stalecarry.c")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_stalecarry.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_frame_pacer.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CTRPORT_STALECARRY "__real_gspPresentBuffer=CtrStale_present"
        "__real_CtrBottomPaint_vblank1Lock=CtrStale_vblank")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CTRPORT_STALECARRY)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gpu_queue.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "gfxScreenSwapBuffers=CtrStale_gpuSwap")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrPacer_setGameScreen=CtrStale_setGameScreen" "CtrLog_endConsole=CtrStale_endConsole")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_screenmovestamp.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "logInfo=CtrStale_log")
endif() # stalecarry

# touchui step 1: battletouch's weak sample extension supplies the pen/keys and owns the merge; no HID wrapper.
# All new code/constants append after battletouch in the text reserve, with state allocated on the heap.
if(CTRPORT_GAME STREQUAL "undertale")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_touchui.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_touchmute.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    target_link_options(ctrport PRIVATE -Wl,--wrap=VM_registerBuiltin)
    if(CTRPORT_TOUCH_TEST)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_touchui.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_touchmute.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_touchquiz.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_TOUCH_TEST)
    endif()
endif()

# Self-contained touchui lab packages. This changes no Release or normal touchtest
# build, and never replaces the shared sampler. The existing fopen policy keeps
# its body; only its exported name changes so the queue adapter can forward to it.
option(CTRPORT_TOUCH_QUEUE "Test only: read touch tape and bench scenes from this build's RomFS" OFF)
if(CTRPORT_TOUCH_QUEUE)
    if(NOT CTRPORT_TOUCH_TEST OR NOT CTRPORT_GAME STREQUAL "undertale" OR CTRPORT_PACER_CSV_DIAG)
        message(FATAL_ERROR "touchqueue requires UNDERTALE touchtest with the ordinary bench I/O policy")
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_touchqueue.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_TOUCH_QUEUE)
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_touchqueue.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_bench_io.c"
        APPEND PROPERTY COMPILE_DEFINITIONS __wrap_fopen=CtrTouchQueue_originalOpen)
endif()

# Quiz: preserve the shared sampler's GCC call graph and every allocated object
# byte. Route only its physical-input continuation and sample callback operands.
if(CTRPORT_GAME STREQUAL "undertale")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_touchquiz.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    get_target_property(touchquiz_delegate ctrport C_COMPILER_LAUNCHER)
    set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
        "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/touchquiz_compile.py;${touchquiz_delegate};--touchquiz-compiler")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battletouch.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/touchquiz_compile.py")
endif()

# Popup menus reuse touchui's retained scheduler and extend its sample callback.
# Their reader/adapter use AAC slots; only the heap-root pointer is appended BSS.
if(CTRPORT_GAME STREQUAL "undertale")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_touchmenus.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrTouchExt_sample)
endif()

# Overworld: append AAC code and preserve the existing sampler/menu/audio objects.
if(CTRPORT_GAME STREQUAL "undertale")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_touchoverworld.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    if(CTRPORT_TOUCH_TEST)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_touchoverworld.c"
            APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_TOUCH_TEST)
    endif()
    get_target_property(touchoverworld_delegate ctrport C_COMPILER_LAUNCHER)
    set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
        "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/touchoverworld_compile.py;${touchoverworld_delegate};--touchoverworld-compiler")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battletouch.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_touchquiz.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_touchmute.c"
        APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/touchoverworld_compile.py")
endif()

# Naming: append ordinary late code/constants; retain the two qualified edges.
option(CTRPORT_TOUCH_NAME_TRACE "Test only: per-frame naming trace for naming campaigns" OFF)
if(CTRPORT_TOUCH_NAME_TRACE)
    if(NOT CTRPORT_TOUCH_TEST OR NOT CTRPORT_GAME STREQUAL "undertale" OR CTRPORT_RELEASE_SOURCE_URL)
        message(FATAL_ERROR "nametrace requires a private UNDERTALE touchtest naming campaign")
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_touchname.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_TOUCH_NAME_TRACE)
endif()
if(CTRPORT_GAME STREQUAL "undertale")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_touchname.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    if(CTRPORT_TOUCH_TEST)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_touchname.c"
            APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_TOUCH_TEST)
    endif()
    get_target_property(touchname_delegate ctrport C_COMPILER_LAUNCHER)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battletouch.c" APPEND PROPERTY
        COMPILE_DEFINITIONS CTRPORT_STEERED_SCENE_ROUTE)
    set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
        "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/touchname_compile.py;${touchname_delegate};--touchname-compiler")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battletouch.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_touchquiz.c"
        APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/touchname_compile.py")
endif()

# This adapter runs last: earlier layout adapters may emit assembly before producing the final main.o.
# This orders the inner adapters; the outer launchers below delegate through it.
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_RELEASE_SOURCE_URL)
    # Preserve main.c's source revision and its compiled slot. Route its sole stat relocation only.
    get_target_property(p51_delegate ctrport C_COMPILER_LAUNCHER)
    set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
        "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/public_benchfile_compile.py;${p51_delegate};--p51-compiler")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/public_benchfile_compile.py")
endif()

# Settings are stdio, outside the game FileSystem bench sandbox. Retarget only
# these units' fopen operands; read-only opens and non-settings output pass through.
foreach(benchsettings_unit ctr_display ctr_screens ctr_argui ctr_optmenu
        z_smalltext z_smalltext_dr z_crispart z_layout
        z_battlesplit z_battletouch ctr_notice)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/${benchsettings_unit}.c"
        APPEND PROPERTY COMPILE_DEFINITIONS fopen=CtrBenchSettings_fopen)
endforeach()
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_benchsettings.c" PROPERTIES
    COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")

# shopsplit: S3 room admission, existing Text place, shared held targets.
if(CTRPORT_GAME STREQUAL "undertale")
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_shopsplit.c")
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=CtrRenderer_chainBeginFrameBattlesplit,--wrap=CtrRenderer_chainEndFrameBattlesplit)
endif()

# soulland: the runner's after-Create call goes through z_battlesplit.c's soulentry area first (a Split
# encounter's SOUL flies to FIGHT); its code is under ENABLE_WAD16 and CTRPORT_M0B, as this wrap.
if(GAME_WAD_DEFINE STREQUAL "ENABLE_WAD16" AND CTRPORT_M0B)
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrM0b_hgCreated)
endif()


# bootline: consoleInit publishes only its physical console LCD. Retain the SDK
# global-swap definition in its old slot even though its sole caller is wrapped.
if(CTRPORT_GAME STREQUAL "undertale")
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_bootline_console.c")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_bootline_console.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-jump-tables")
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=gfxSwapBuffersGpu,--undefined=gfxSwapBuffersGpu)
endif()

# dlgflash: UNDERTALE routing transitions only; no DR compile/link changes.
if(CTRPORT_GAME STREQUAL "undertale")
    # Filter the base policy before either popup wrapper initialises its metadata.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_popbot2.c" APPEND PROPERTY
        COMPILE_DEFINITIONS "__real_CtrDialogue_init=CtrDlgflash_init")
    get_target_property(dlgflash_delegate ctrport C_COMPILER_LAUNCHER)
    set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
        "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/dlgflash_compile.py;${dlgflash_delegate};--dlgflash-compiler")
    set_property(SOURCE "${ENGINE_DIR}/src/runner.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/dlgflash_compile.py")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_dlgflash.inc"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/sfxlate_object.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/analysis/utwindow_compile.py")
    if(NOT CTRPORT_RELEASE_SOURCE_URL)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY
            COMPILE_DEFINITIONS CTRPORT_DLGFLASH_LOG)
    endif()
endif()

# S4: keep the original frame chain and retarget its real begin-frame call.
# The renderer helper pass supplies the AAC-only implementation.
if(CTRPORT_GAME STREQUAL "undertale")
    # Return S4's loan before battlesplit admits a flight or moves up, before
    # Step. The old inputlate body retains only a changed branch operand.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_inputlate.c" APPEND PROPERTY
        COMPILE_DEFINITIONS "CtrLayout_chain18=CtrDlgtop_frame")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" APPEND PROPERTY
        COMPILE_DEFINITIONS "__real_CtrRenderer_beginFrame=CtrDlgtop_begin")
    # Last links: boxcache delegates twice on Old; bottompaint once on New.
    # Retarget only their real end-frame calls, retaining both existing bodies.
    foreach(dlgtop_end_unit z_boxcache z_bottompaint)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/${dlgtop_end_unit}.c" APPEND PROPERTY
            COMPILE_DEFINITIONS "__real_CtrRenderer_endFrame=CtrDlgtop_end")
    endforeach()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_dlgtop.inc"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_dlgtop_lease.inc"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_dlgtop_buffers.inc"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_dlgtop_birth.inc"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_dlgtop.h")
endif()
# mexdlg: default-on fixed-address native-M writer adapter for dev and release.
include("${CMAKE_CURRENT_SOURCE_DIR}/mexdlg_native_m.cmake")

# Shops/SAVE: an outer continuation, retaining the complete accepted chain.
# New code/constants use underscore sections, after every existing late input.
if(CTRPORT_GAME STREQUAL "undertale")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_touchshops.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-marm;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    target_link_options(ctrport PRIVATE -Wl,--wrap=Nn_sample)
endif()

# fpsghost: bounded telemetry belongs to the non-public dev line, independent of
# the optional player screenshot feature. Public release objects see no define.
# The diagnostic reads GPU registers and logs inside every Options open/close window, so it would skew dev
# timing rows: dev builds compile it only with this opt-in word.
option(CTRPORT_FPSGHOST_DIAG "fpsghost Options-window GPU/log diagnostic, dev opt-in" OFF)
if(CTRPORT_GAME STREQUAL "undertale" AND NOT CTRPORT_RELEASE_SOURCE_URL AND CTRPORT_FPSGHOST_DIAG)
    foreach(fpsghost_unit ctr_fpsbox ctr_optmenu ctr_frame_pacer ctr_argui)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/${fpsghost_unit}.c"
            APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_FPSGHOST_DEV)
    endforeach()
endif()

# fpsghost return: retain the existing teardown slot and append its one-time
# RGB565 reclaim. Other-console and transfer/blank gate instructions stay exact.
if(CTRPORT_GAME STREQUAL "undertale")
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_fpsghost_return.c")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_fpsghost_return.c" PROPERTIES
        COMPILE_OPTIONS "-marm;-Os;-fno-merge-constants;-fno-jump-tables")
    get_target_property(fpsghost_return_delegate ctrport C_COMPILER_LAUNCHER)
    set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
        "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/fpsghost_return_compile.py;${fpsghost_return_delegate};--fpsghost-return-compiler")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gpu_queue.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/fpsghost_return_compile.py")
endif()

# parity: forward body and mandatory package gate.
if(CTRPORT_GAME STREQUAL "undertale")
    get_target_property(parity_motion_delegate ctrport C_COMPILER_LAUNCHER)
    set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
        "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/parity_motion_compile.py;${parity_motion_delegate};--parity-motion-compiler")
    set_property(SOURCE "${ENGINE_DIR}/src/instance.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/parity_motion_compile.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/parity_motion_verify.py"
        "${ENGINE_DIR}/src/parity_motion_body.inc")
    if(CTRPORT_TARGET STREQUAL "o3ds" AND CMAKE_BUILD_TYPE STREQUAL "Release" AND
       NOT CTRPORT_PROFILE AND NOT CTRPORT_HEAP_PROFILE AND NOT CTRPORT_FREEWINS)
        set(step_exact_sources "${ENGINE_DIR}/src/z_step_motion.c" "${ENGINE_DIR}/src/z_step_bbox.c"
            "${ENGINE_DIR}/src/z_step_angle.c")
        target_sources(ctrport PRIVATE ${step_exact_sources})
        set_property(SOURCE ${step_exact_sources} APPEND PROPERTY COMPILE_OPTIONS -fno-fast-math)
        set_property(SOURCE ${step_exact_sources} "${ENGINE_DIR}/src/runner.c" "${ENGINE_DIR}/src/vm_builtins.c" "${ENGINE_DIR}/src/z_utdust.c"
            APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_EXACT_STEP)
        if(CTRPORT_STEP_BENCH)
            if(NOT CTRPORT_DRAWBASE_PMU OR CTRPORT_RELEASE_SOURCE_URL OR CTRPORT_BALLAST OR CTRPORT_SAVEWARN_TEST)
                message(FATAL_ERROR "stepbench requires drawbasepmu without ballast or savefail")
            endif()
            set_property(SOURCE "${ENGINE_DIR}/src/z_step_motion.c" "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_drawbase_pmu.c"
                APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_STEP_BENCH)
            set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c"
                APPEND PROPERTY COMPILE_DEFINITIONS "CtrArgui_override=DrawBase_stepOverride")
            set(step_bench_wired ON)
        endif()
    endif()
    # Always verify before packaging, including incremental builds with no relink.
    # The receipt binds source, adapter and object; the verifier checks linked bytes.
    add_custom_target(parity_motion_release_check ALL
        COMMAND "${CTRPORT_PYTHON_EXECUTABLE}" -X utf8 -I
            "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/parity_motion_verify.py"
            --elf "$<TARGET_FILE:ctrport>"
            --receipt-root "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/ctrport.dir"
            --report "${CMAKE_CURRENT_BINARY_DIR}/parity-motion-verification.json"
        DEPENDS ctrport VERBATIM)
    add_dependencies(ctrport_3dsx parity_motion_release_check)
    add_dependencies(cia parity_motion_release_check)
endif()
if(CTRPORT_STEP_BENCH AND NOT step_bench_wired)
    message(FATAL_ERROR "stepbench requires a standard Old UNDERTALE lab build")
endif()

# Third reviewed outer launcher: dlgflash, fpsghost_return, then sfxlate.
# sfxlate intentionally retargets one main.o call after both passthroughs.
# sfxlate: room-258 fan PCM must be ready before its first pitch-3 play. The
# ordinary object passes every existing adapter first; only appended code and
# one qualified main call relocation are added. Debug/profile builds retain
# their original path (the optimized resolver slot is a Release-only contract).
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds"
   AND CMAKE_BUILD_TYPE STREQUAL "Release"
   AND NOT CTRPORT_PROFILE AND NOT CTRPORT_HEAP_PROFILE AND NOT CTRPORT_FREEWINS
   AND CTRPORT_USE_TREMOR AND TREMOR_INCLUDE_DIR AND TREMOR_LIBRARY AND OGG_LIBRARY)
    get_target_property(sfxlate_delegate ctrport C_COMPILER_LAUNCHER)
    set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
        "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/sfxlate_compile.py;${sfxlate_delegate};--sfxlate-compiler")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_audio_system.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/sfxlate_compile.py;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/sfxlate_object.py;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/portmenu_compile.py;${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_sfxlate_cooler.inc")
endif()

# parity: recovered traversal, appended on the frozen stage.
if(CTRPORT_GAME STREQUAL "undertale")
    target_sources(ctrport PRIVATE "${ENGINE_DIR}/src/z_utlife_collision.c"
        "${ENGINE_DIR}/src/z_utlife_collision_membership.c")
    set_source_files_properties("${ENGINE_DIR}/src/z_utlife_collision.c"
        "${ENGINE_DIR}/src/z_utlife_collision_membership.c" PROPERTIES
        COMPILE_OPTIONS "-Os")
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/fpsghost_hintpage.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/gofps.cmake")

# sfxboost: configure the Old-only audio ceiling before the final dispatcher.
include("${CMAKE_CURRENT_SOURCE_DIR}/sfxlate_boost.cmake")

# Game-over presentation unit, after the ordinary tail. Its renderer helper
# pass adds only named late sections; existing sprite branches keep their size.
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrMenutime_open)
    # gosplit: the dialogue recorder's per-instance answer goes through game over's latch first
    # (ctr_gameoverscreen.inc's __wrap_CtrDlghome_redirects): in a Split Game Over message only its writer is recorded.
    # And main's console question (BLANK_SHOWN, the define below) through the Split Game Over room's hold of the screen
    # without the game (__wrap_CtrGameover_dialogueShown): no stats or log console there while the room has it.
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrDlghome_redirects,--wrap=CtrGameover_dialogueShown)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gameoverscreen.inc"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_stockfade.inc"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/analysis/vine_extract.py")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS
        __real_Runner_handlePendingRoomChange=CtrListfree_pendingRoom)
    # listfree: after a room change, free the per-object instance lists left empty (z_listfree.c,
    # .aacout.text.listfree on both models). Its link sits between game over and utwindow: CtrGameover_pendingRoom ->
    # CtrListfree_pendingRoom -> CtrUtWindow_pendingRoom -> the real function, and it frees after they return.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_listfree.c" APPEND PROPERTY COMPILE_DEFINITIONS
        __real_Runner_handlePendingRoomChange=CtrUtWindow_pendingRoom)
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_listfree.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
endif()

# Dialogue close retirement: a source-level continuation, no compiler adapter
# or new product flag. Menutime's existing open calls this before any painter.
if(CTRPORT_GAME STREQUAL "undertale")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_menutime.c" APPEND PROPERTY
        COMPILE_DEFINITIONS "Upd1_menuOpen=CtrDlgtop_menuOpen")
    # Main's query goes through game over's Bottom owner first (ctr_gameoverscreen.inc's
    # CtrGameover_dialogueShown), which answers the dialogue's own CtrDlgtop_consoleShown unless the hand-back holds it.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY
        COMPILE_DEFINITIONS "CtrBlank_dialogueShown=CtrGameover_dialogueShown")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_dlgtop_retire.inc"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_dlgtop_closeblack.inc"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_dlgtop_admit.inc" "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_dlgtop_wake.inc")
endif()

# Shared standalone overworld speech: reuse utwindow's existing post-compile pass.
if(CTRPORT_GAME STREQUAL "undertale")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_undlg_speech.c" PROPERTIES
        COMPILE_OPTIONS "-O2;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables;-Werror")
    foreach(undlg_source ctr_renderer ctr_dialogue z_popbot2 z_touchui z_roomplan z_undlg_speech)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/${undlg_source}.c" APPEND PROPERTY OBJECT_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/analysis/undlg_routes.py")
    endforeach()
endif()

# Preserve the local layout body and retarget one allocation call.
if(CTRPORT_GAME STREQUAL "undertale")
    get_target_property(shopmove_delegate ctrport C_COMPILER_LAUNCHER)
    set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
        "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/shopmove_compile.py;${shopmove_delegate};--shopmove-compiler")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_layout.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/shopmove_compile.py;${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/portmenu_compile.py")
endif()

# Whole shops use physical placement, never the saved Game-screen byte.
if(CTRPORT_GAME STREQUAL "undertale")
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_shopmove.c")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_shopmove.c" PROPERTIES
        COMPILE_OPTIONS "-marm;-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrScreens_gameBelow,--wrap=CtrLayout_chain18,--wrap=CtrDlgtop_begin,--wrap=CtrLayout_otherText,--wrap=CtrOptbattle_keysOriginal)
endif()

# Outermost launcher: the compile cache once more, around the whole chain (tools/buildcache/compile_cache.py,
# "Launcher results"). For the recipes in its LAUNCHER_RECIPES only (ctr_renderer.c's routed assembly and its
# receipts), it keeps what the chain makes of a compile it runs with -S, checked against every file the chain read and
# every compiler run's preprocessed source. It traces the chain's Python, so it only acts where the dispatcher runs the
# chain in one process (CTRPORT_LAUNCH_DISPATCH, not --processes), and only with the compile cache on (build.sh passes
# its launcher, empty under CTRPORT_CCACHE=0). Development and lab builds only: a build with
# CTRPORT_RELEASE_SOURCE_URL (every public and publish build) runs the chain uncached. Any other
# compile runs its chain as before.
if(CTRPORT_LAUNCH_DISPATCH AND CTRPORT_COMPILE_CACHE_LAUNCHER AND NOT CTRPORT_RELEASE_SOURCE_URL)
    get_target_property(cachewrap_delegate ctrport C_COMPILER_LAUNCHER)
    set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
        "${CTRPORT_COMPILE_CACHE_LAUNCHER};--launcher;${cachewrap_delegate};--launcher-compiler")
endif()

# Last: the launcher dispatcher wraps the finished C_COMPILER_LAUNCHER chain.
include("${CMAKE_CURRENT_SOURCE_DIR}/launch_dispatch.cmake")

# Elevator-only policy lives separately from the fixed renderer compiler graph.
# Keep this new unit's constant pools private for its appended late selector.
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_popup_home.c" PROPERTIES
    COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
# S-3 bench/test screenshots: rendered bottom content has its own epoch.
# Release (including URL-set bench-file builds) retains its exact old path.
if(CTRPORT_GAME STREQUAL "undertale" AND NOT CTRPORT_RELEASE_SOURCE_URL)
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_shotepoch.c")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_shotepoch.c" PROPERTIES
        COMPILE_OPTIONS "-marm;-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    foreach(shotepoch_unit ctr_renderer ctr_frame_pacer)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/${shotepoch_unit}.c"
            APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_SHOT_EPOCH)
    endforeach()
    # The fight sign-off recording (source/z_signoffhash.c): with signoff.txt on the card, a --statehash run
    # hashes the runner state with the renderer's table unwrapped, and the pictures the LCDs show. Plain sections.
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_signoffhash.c")
    target_link_options(ctrport PRIVATE -Wl,--wrap=StateHash_begin,--wrap=StateHash_endFrame)
endif()
# froghint: the Ruins Froggit's 3DS Mode hint in place of the PC fullscreen-key hint (source/z_froghint.c).
# Only new late code and constants. z_utwindow.c's one call to the real Btnprompt_registerAll names this unit, which
# makes that call itself (the same call, another target).
if(CTRPORT_GAME STREQUAL "undertale")
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_froghint.c")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_froghint.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_utwindow.c" APPEND PROPERTY
        COMPILE_DEFINITIONS __real_Btnprompt_registerAll=CtrFroghint_register)
endif()

# The encounter adapter calls the same menu, save and frame entry points as main.
# Preserve those redirects on every model and diagnostic profile.
if(CTRPORT_GAME STREQUAL "undertale")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrOpt3ds_keys,--wrap=CtrOpt3ds_compose)
    set(midfight_source "${CMAKE_CURRENT_SOURCE_DIR}/cold/ctr_midfight.c")
    target_sources(ctrport PRIVATE "${midfight_source}")
    get_source_file_property(midfight_definitions "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" COMPILE_DEFINITIONS)
    list(FILTER midfight_definitions INCLUDE REGEX "^(CtrArgui_menu(Open|Update)|Upd1_menuOpen|CtrBtnprompt_saveEdits|CtrRenderer_(beginFrame|endFlickerProbe|prefetchRoom))=")
    set_source_files_properties("${midfight_source}" PROPERTIES COMPILE_DEFINITIONS "${midfight_definitions}")
endif()

# The composer on the Split route (UNDERTALE; build.sh's word `m0b`, its own build tree). OFF, the default:
# nothing of it is compiled (z_battlesplit.c's hooks are empty) and no pack is in the RomFS. ON: diag/ctr_m0b.inc
# at z_battlesplit.c's end, the composer (engine/src/compose/compose.c, with its own float flags: its answers are
# pinned without fast-math or contraction; compose_extend.c, the geometry of a resolver's extend, is built the same
# way for the same reason), and the pack build.sh made from the player's data as
# romfs:/layout/undertale.cpk. --ini compose_m0b picks compare (1) or compose (2); 0, the default, leaves the route alone
# (3 and 4 are timing arms, and the value's tens turn the hardware counters on: the adapter's head lists them).
option(CTRPORT_M0REC "Record logical operations in the m0b lab build" OFF)
if(CTRPORT_M0REC)
    if(NOT CTRPORT_M0B OR NOT CTRPORT_GAME STREQUAL "undertale" OR CTRPORT_RELEASE_SOURCE_URL)
        message(FATAL_ERROR "CTRPORT_M0REC requires an UNDERTALE m0b lab build")
    endif()
    target_compile_definitions(ctrport PRIVATE ENABLE_M0REC CTRPORT_M0REC)
    target_include_directories(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/diag")
    target_sources(ctrport PRIVATE "${ENGINE_DIR}/src/cli/m0rec.c" "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0rec_sd.c")
    set_source_files_properties("${ENGINE_DIR}/src/cli/m0rec.c" PROPERTIES
        COMPILE_OPTIONS "-fno-fast-math;-ffp-contract=off")
endif()
# With CTRPORT_M0B: vm.c keeps its event marker too, and every read of a draw's site is compared with the marker's
# (engine/src/z_composeevent.h, COMPOSE_EVENT_DUAL). The check of the rule that reads the site with nothing in vm.c.
option(CTRPORT_M0B_DUAL "With CTRPORT_M0B: compare each draw's site with the event marker's (a check build)" OFF)
set(CTRPORT_M0B_PACK_FILE "" CACHE FILEPATH "The composer's pack for the RomFS (build.sh makes it; empty: none)")
# With CTRPORT_M0B: the draw path (build.sh's word `drawpath`), the place-a-piece interface's backend 2
# (source/ctr_drawpath.inc, included at ctr_renderer.c's end). A run picks it: compose_m0b=9, compose_m0b_backend=2.
option(CTRPORT_DRAWPATH "With CTRPORT_M0B: compile in the draw path, backend 2 (test builds)" OFF)
if(CTRPORT_DRAWPATH AND NOT CTRPORT_M0B)
    message(FATAL_ERROR "CTRPORT_DRAWPATH needs CTRPORT_M0B (its producer)")
endif()
if(CTRPORT_PANEL_TRACE AND (NOT CTRPORT_GAME STREQUAL "undertale" OR NOT CTRPORT_DRAWPATH
                            OR CTRPORT_RELEASE_SOURCE_URL OR CTRPORT_PUBLISH))
    message(FATAL_ERROR "paneltrace requires an UNDERTALE drawpath lab build")
endif()
# The draw path brings presentpub: the composed Split route's bottom in libctru's
# spare page, published by the stock per-LCD swaps with the top's transfer first (source/ctr_presentpub.h). It acts
# only on a GX generation the draw path drew whole (compose_m0b=9, backend 2, a split battle): Original, a battle the
# route does not split and the stylus hint keep the stock single page. presentpub = 0 (an --ini or settings.ini line)
# keeps the stock page in the same package (the lab's A arm; a release form reads no such key, ctr_battlesplit.h).
# Builds without the draw path compile none of it. A release with the draw path has it
# (its release-form late text is its own area, .late.text.presentpub in late_reserve.ld).
# With CTRPORT_DRAWPATH: twocam (the two-camera Split; build.sh's word `twocam`), the composed
# Split frame drawn through its camera set (engine/src/twocam/twocam.c, diag/ctr_m0b_twocam.inc,
# source/ctr_drawpath_twocam.inc) when the --ini or settings.ini line compose_twocam = 1 says so; the same binary
# without it draws as the drawpath build. Publish enables the two cameras and uses its own late reserve (.late.twocam);
# the additional pages above are for local diagnostic builds.
option(CTRPORT_TWOCAM "With CTRPORT_DRAWPATH: the two-camera Split display behind compose_twocam" OFF)
if(CTRPORT_TWOCAM AND (NOT CTRPORT_DRAWPATH OR NOT CTRPORT_GAME STREQUAL "undertale"))
    message(FATAL_ERROR "CTRPORT_TWOCAM needs CTRPORT_DRAWPATH (the composed route) in an UNDERTALE build")
endif()
# The release layout: a release may build the composed route (m0b, drawpath, lever1, stripfront). Its
# source is in the release kit (manifest-ut.txt), and in release form (CTRPORT_RELEASE_SOURCE_URL) the adapter's log
# lines carry a code and their arguments, not their text (CTRPORT_M0B_T1, diag/ctr_t1_log.h; tools/compose/t1_codes.py
# turns a log back into the text). The adapter's test words stay lab only: m0rec (above) and m0bdual.
if(CTRPORT_RELEASE_SOURCE_URL AND CTRPORT_M0B_DUAL)
    message(FATAL_ERROR "CTRPORT_M0B_DUAL (m0bdual) is a test build and never a release")
endif()
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_M0B AND CTRPORT_RELEASE_SOURCE_URL)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_M0B_T1)
    # The same release-form test for the renderer: lever1's stars (diag/ctr_lever1_stars.inc and its hooks in
    # ctr_renderer.c, ctr_lever1.inc and ctr_gameoverscreen.inc) stay out of the release form, as their release
    # recipe is unproven; so do the two cameras' H9 lab levers (ctr_renderer.c's ASG_H9
    # block: the release form's adapter reads no compose_twocam_h9, and asgEnd's release slot has no room for them).
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_M0B_T1)
    # And for fbrtall's run entries: in the two cameras' release form they go on to the cameras'
    # own run entries (CtrTcRun_*), which keep the split's wrappers whole; without the cameras nothing reads it there.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_fbrtall.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_M0B_T1)
endif()
if(CTRPORT_GAME STREQUAL "undertale")
    if(CTRPORT_M0B)
        target_compile_definitions(ctrport PRIVATE CTRPORT_M0B)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY OBJECT_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_box.h")
        if(CTRPORT_M0B_DUAL)
            target_compile_definitions(ctrport PRIVATE COMPOSE_EVENT_DUAL)
        endif()
        if(CTRPORT_DRAWPATH)
            target_compile_definitions(ctrport PRIVATE CTRPORT_DRAWPATH CTRPORT_PRESENTPUB)
            if(NOT CTRPORT_RELEASE_SOURCE_URL)
                set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gpu_queue.c"
                    APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_PP_TRACKPAD_LOG)
            endif()
            if(CTRPORT_PANEL_TRACE)
                target_compile_definitions(ctrport PRIVATE CTRPORT_PANEL_TRACE)
            endif()
            if(CTRPORT_TWOCAM)
                target_compile_definitions(ctrport PRIVATE CTRPORT_TWOCAM)
                # The strict numeric region can lend a repeat or submit a whole grid without a loan.
                # Check both the trigger and call: aot=<dir> can supply a stale repeat-only producer.
                if(CTRPORT_TARGET STREQUAL "o3ds" AND CTRPORT_NUMERIC_SOURCES AND NOT CTRPORT_DRAWCHECK
                   AND NOT CTRPORT_PROFILE AND NOT CTRPORT_TYPED_STATS AND NOT CTRPORT_TYPED_STRESS AND NOT CTRPORT_AOT_STRESS)
                    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CTRPORT_AOT_DIR}/aot_utold_regions.c")
                    file(STRINGS "${CTRPORT_AOT_DIR}/aot_utold_regions.c" quick_wiring
                        REGEX "^ +(if \\(CtrQuick_repeat != nullptr|uint32_t quick = CtrQuick_numeric\\()" LIMIT_COUNT 3)
                    list(LENGTH quick_wiring quick_count)
                    if(NOT quick_count EQUAL 2 OR NOT "${quick_wiring}" MATCHES
                       "^ +if \\(CtrQuick_repeat != nullptr \\|\\| CtrQuick_span != nullptr\\) \\{; +uint32_t quick = CtrQuick_numeric\\(")
                        message(FATAL_ERROR "Old two-camera repeat needs exactly one verified span-aware 00B8 producer in aot_utold_regions.c; regenerate the numeric pair")
                    endif()
                    set_property(SOURCE "${CTRPORT_AOT_DIR}/aot_utold_regions.c"
                        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c"
                        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_QUICK_REPEAT)
                    # Its producer's counts (ctr_quick.h) are the lab and -pt forms' alone, as the two files' above: the
                    # release form (CTRPORT_M0B_T1, set for them under the same test) counts nothing in the region either.
                    if(CTRPORT_RELEASE_SOURCE_URL)
                        set_property(SOURCE "${CTRPORT_AOT_DIR}/aot_utold_regions.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_M0B_T1)
                    endif()
                endif()
                # The specials (engine/src/twocamspec/twocamspec.c) are the camera set's two hooks
                # (twocam.h's weak TwoCam_frameHook and TwoCam_drawHook); compose.c's Compose_framePlaces and
                # Compose_specPlace, which they read, compile under the same word.
                target_sources(ctrport PRIVATE "${ENGINE_DIR}/src/twocam/twocam.c" "${ENGINE_DIR}/src/twocamspec/twocamspec.c")
                set_source_files_properties("${ENGINE_DIR}/src/twocam/twocam.c" "${ENGINE_DIR}/src/twocamspec/twocamspec.c"
                    PROPERTIES COMPILE_OPTIONS "-fno-fast-math;-ffp-contract=off")
                set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY OBJECT_DEPENDS
                    "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_drawpath_twocam.inc" "${ENGINE_DIR}/src/twocam/twocam.h"
                    "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_neonx_render.inc" "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_neonx.h"
                    "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_omega_basis.h")
                # A lab cap on the cameras (to compare cap 3 with cap 5 from one package): the
                # environment's CTRPORT_TWOCAM_MAX at configure time (4..8) is twocam.h's TWOCAM_MAX in every unit of
                # the build, and the specials' ini line compose_twocam_cap then picks 0 or 3..that many. Unset: twocam.h's
                # own 3, and nothing here changes a build. Lab builds only: the cap sizes the camera set's structures, and
                # a release form (CTRPORT_RELEASE_SOURCE_URL; publish and publish-twin set the cameras) is rebuilt from its
                # words and URL alone, so an ambient cap would change its objects unrecorded. A release refuses it.
                if(DEFINED ENV{CTRPORT_TWOCAM_MAX})
                    if(CTRPORT_RELEASE_SOURCE_URL OR CTRPORT_PUBLISH)
                        message(FATAL_ERROR "CTRPORT_TWOCAM_MAX (the lab camera cap) is set in the environment, and a "
                            "release form (CTRPORT_RELEASE_SOURCE_URL, publish, publish-twin) keeps twocam.h's own "
                            "cap: unset it for this build")
                    endif()
                    target_compile_definitions(ctrport PRIVATE TWOCAM_MAX=$ENV{CTRPORT_TWOCAM_MAX})
                    message(STATUS "twocam: TWOCAM_MAX=$ENV{CTRPORT_TWOCAM_MAX} (lab cap, CTRPORT_TWOCAM_MAX)")
                endif()
                # asrkick: the kick's code compiles only where its one caller does, the strip run's m0bTcKickEnd
                # (diag/ctr_m0b_twocam.inc, under CTRPORT_STRIPFRONT: UNDERTALE Old with stripfront, set on ctr_renderer.c
                # and z_battlesplit.c above). ctr_gpu_queue.c includes the kick's queue half under the same word, so it
                # gets it here, read from ctr_renderer.c's own definitions. A build without the strip run (every New
                # one) links no kick symbol (tools/compose/twocam_kick_syms.py). The kick's measurement needs the kick,
                # so it sits under the same test: with drawbasepmu (the measurement builds' word) the camera-set hash and
                # margins behind compose_twocam_ksample, and the command ring's cliffs (ctr_gpu_twocam.inc's wraps of
                # the ring's wrap and the early run's split, counted in every frame).
                get_source_file_property(tcRendererDefs "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" COMPILE_DEFINITIONS)
                if("CTRPORT_STRIPFRONT" IN_LIST tcRendererDefs)
                    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gpu_queue.c" APPEND PROPERTY
                        COMPILE_DEFINITIONS CTRPORT_STRIPFRONT)
                    if(CTRPORT_DRAWBASE_PMU)
                        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gpu_queue.c"
                            "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" APPEND PROPERTY COMPILE_DEFINITIONS CTR_TC_MEASURE)
                        target_link_options(ctrport PRIVATE -Wl,--wrap=CtrGpu_wrapCommandBuffer,--wrap=CtrGpu_splitFrame)
                        # The lab: the main thread's waits for the GPU from other objects (K's costs).
                        target_link_options(ctrport PRIVATE -Wl,--wrap=CtrGpu_waitIdle)
                    endif()
                endif()
            endif()
            # Stage 1b's side stream (ctr_drawpath.inc): citro3d's context update and its end of a command list pass
            # through the draw path first, which puts the deferred panel's words in before either.
            target_link_options(ctrport PRIVATE -Wl,--wrap=C3Di_UpdateContext,--wrap=C3Di_SplitFrame)
            set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY OBJECT_DEPENDS
                "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_drawpath.inc" "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_place_piece.h"
                "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_drawpath_emit.h" "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_drawpath_fill.inc"
                "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_drawpath_group.inc"
                "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_drawpath_transform.inc"
                "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_drawpath_alpha.inc"
                "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_drawpath_replay.inc")
        endif()
        target_sources(ctrport PRIVATE "${ENGINE_DIR}/src/compose/compose.c" "${ENGINE_DIR}/src/compose/compose_extend.c")
        set_source_files_properties("${ENGINE_DIR}/src/compose/compose.c" "${ENGINE_DIR}/src/compose/compose_extend.c"
            PROPERTIES COMPILE_OPTIONS "-fno-fast-math;-ffp-contract=off")
        # The port's named probes: the one module the host recorder samples with too (it refuses fast-math itself:
        # its float forms are the split route's), built through diag/ctr_m0b_port.c, which names its code's late
        # section. The adapter's sampler calls it for every name but the lift.
        target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_port.c")
        set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_port.c" PROPERTIES
            COMPILE_OPTIONS "-fno-fast-math;-ffp-contract=off"
            OBJECT_DEPENDS "${ENGINE_DIR}/src/compose/compose_port_probes.c;${ENGINE_DIR}/src/compose/compose_port_probes.h")
        if(CTRPORT_GAME STREQUAL "undertale")
            # G100's default deck is shared by play and no-play. Both adapters admit the probe from the same
            # appended names that the provider compiles; DELTARUNE's catalogs and code stay unchanged.
            set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_port.c"
                "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" "${ENGINE_DIR}/src/play/asg_roll.c"
                APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_UT_WON_PROBE)
            set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" APPEND PROPERTY OBJECT_DEPENDS
                "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_glove.inc"
                "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_words.inc" "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_omegawords.h")
        endif()
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" APPEND PROPERTY OBJECT_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b.inc" "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_rule.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_landed.h" "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_probes.inc" "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_hold.inc"
            "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_fast.inc" "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_box.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_arm.inc" "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_waver.inc"
            "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_hphold.inc" "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_gate.inc"
            "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_cap.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_hgargs.inc" "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_hgargs.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_lever1_stars.inc"
            "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_asrstarship.inc" "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_asrstar_state.inc"
            "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_ptdefault.h" "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_place_piece.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_t1_log.h")
        if(CTRPORT_TWOCAM)
            set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" APPEND PROPERTY OBJECT_DEPENDS
                "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_twocam.inc" "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_twocam_quick.h"
                "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_swipe.inc" "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_swipe.h"
                "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_g45rain.inc"
                "${ENGINE_DIR}/src/twocam/twocam.h"
                "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_neonx_m0b.inc" "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_neonx.h"
                "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_omega_basis.h")
            if(CTRPORT_DRAWPATH)
                target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_swipe.c")
                set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_swipe.c" PROPERTIES
                    COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
                # Only originalDrawUnarmed's BL is wrapped. Every other undefined caller stays on the stock query: a file
                # that starts to ask it is listed here, or check_scanout_hook.cmake refuses the link.
                target_link_options(ctrport PRIVATE -Wl,--wrap=CtrLayout_originalTwin)
                set_property(TARGET ctrport PROPERTY CTRPORT_ONE_CALLER "CtrLayout_originalTwin:z_battlesplit")
                set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c"
                    "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gpu_queue.c"
                    "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battletouch.c" APPEND PROPERTY COMPILE_DEFINITIONS
                    "CtrLayout_originalTwin=__real_CtrLayout_originalTwin")
            endif()
        endif()
        # The passes outside the view go through the adapter's links (diag/ctr_m0b_hold.inc, m0bhWatch), chained the
        # way bonegate's are: only the continuation call targets of the wrappers before them change.
        if(NOT CTRPORT_HALF_CENSUS AND NOT CTRPORT_ASG_PROBE)
            set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_bonegate.c" APPEND PROPERTY COMPILE_DEFINITIONS
                "__real_Runner_drawPre=CtrM0b_drawPre" "__real_Runner_drawGUI=CtrM0b_drawGUI")
            set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_utorder.c" APPEND PROPERTY COMPILE_DEFINITIONS
                "__real_Runner_drawPost=CtrM0b_drawPost")
        else()
            set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_utorder.c" APPEND PROPERTY COMPILE_DEFINITIONS
                "__real_Runner_drawPre=CtrM0b_drawPre" "__real_Runner_drawPost=CtrM0b_drawPost"
                "__real_Runner_drawGUI=CtrM0b_drawGUI")
        endif()
        # The adapter's counts at the start of the run's exit, while the log is open (main's exits call this first).
        target_link_options(ctrport PRIVATE -Wl,--wrap=CtrAptTrace_stop)
        # What main's loop does once a Step and its Draw are done waits out a held pass (diag/ctr_m0b_hold.inc): the
        # keyboard's frame on every pass, and the two that only a test run calls, the state hash and the test's
        # frame end. main.c asks nothing itself.
        if(CTRPORT_TITANDIAG)
            message(FATAL_ERROR "CTRPORT_M0B with CTRPORT_TITANDIAG: both wrap CtrBench_endFrameTimed; chain them first")
        endif()
        target_link_options(ctrport PRIVATE
            -Wl,--wrap=RunnerKeyboard_beginFrame,--wrap=Utsw_stateHashEndFrame,--wrap=CtrBench_endFrameTimed)
        # Frame skip never leaves a held pass unshown: main's two skip setters, given no skip while the input is kept.
        target_link_options(ctrport PRIVATE -Wl,--wrap=CtrRenderer_setFrameSkip,--wrap=CtrRenderer_setHalfRate)
        # The probes arm's scenes (bench/m0b_<game>.txt) follow the coverage scenes in the RomFS supplement, in this
        # build alone: every other build's supplement is as it was. Never in a publish arm, whose lists are empty.
        set(M0B_SCENE_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/bench/m0b_${GAME_DIR_NAME}.txt")
        if(EXISTS "${M0B_SCENE_SOURCE}" AND NOT CTRPORT_PUBLISH)
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${M0B_SCENE_SOURCE}")
            file(READ "${COVERAGE_ROMFS_FILE}" m0b_supplement_text)
            file(READ "${M0B_SCENE_SOURCE}" m0b_scene_text)
            file(WRITE "${COVERAGE_ROMFS_FILE}" "${m0b_supplement_text}
${m0b_scene_text}")
        endif()
    endif()
    if(CTRPORT_M0B AND CTRPORT_M0B_PACK_FILE)
        configure_file("${CTRPORT_M0B_PACK_FILE}" "${CTRPORT_ROMFS_DIR}/layout/undertale.cpk" COPYONLY)
        add_custom_command(OUTPUT "${CTRPORT_3DSX_OUTPUT}" APPEND DEPENDS "${CTRPORT_ROMFS_DIR}/layout/undertale.cpk")
    else()
        file(REMOVE "${CTRPORT_ROMFS_DIR}/layout/undertale.cpk")
    endif()
endif()
# The composer admits declared Split play changes before Step. The 1.0 recipe can opt in independently of
# playtest, which also enables the lab's fault injection and single-fight boot settings.
option(CTRPORT_PLAY_TEST "With CTRPORT_M0B: the declared Split play changes and their table (test builds)" OFF)
if(CTRPORT_PLAY_TEST)
    if(NOT CTRPORT_M0B OR NOT CTRPORT_GAME STREQUAL "undertale" OR CTRPORT_RELEASE_SOURCE_URL)
        message(FATAL_ERROR "CTRPORT_PLAY_TEST (playtest) is an UNDERTALE m0b test build and never a release")
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_PLAY_TEST)
    set_property(SOURCE
        "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_frame_pacer.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_benchmark.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_gpu_queue.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_heldslow.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battletouch.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_inputlate.c"
        APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_PLAY_TEST_BOOT)
    target_compile_definitions(ctrport PRIVATE CTRPORT_SHOPCENTRE_TRACE)
endif()
if(CTRPORT_PLAY OR CTRPORT_PLAY_TEST)
    if(NOT CTRPORT_M0B OR NOT CTRPORT_GAME STREQUAL "undertale")
        message(FATAL_ERROR "Split play changes need the UNDERTALE composer (CTRPORT_M0B)")
    endif()
    if(CTRPORT_PLAY AND NOT CTRPORT_DRAWPATH)
        message(FATAL_ERROR "CTRPORT_PLAY needs the composer draw path (CTRPORT_DRAWPATH)")
    endif()
    if(NOT CTRPORT_AOT_DIR OR NOT EXISTS "${CTRPORT_AOT_DIR}/aot_play.c")
        message(FATAL_ERROR "Split play changes need their play table (${CTRPORT_AOT_DIR}/aot_play.c: tools/aot/prepare.py --compose)")
    endif()
    if(NOT EXISTS "${CTRPORT_SHOPCENTRE_SITES}")
        message(FATAL_ERROR "Split play needs build_shopcentre.py's resolved shop sites")
    endif()
    target_compile_definitions(ctrport PRIVATE CTRPORT_SHOPCENTRE)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "SHOPCENTRE_SITES_FILE=\"${CTRPORT_SHOPCENTRE_SITES}\"")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CTRPORT_SHOPCENTRE_SITES}" "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_shopcentre.inc")
    target_sources(ctrport PRIVATE "${ENGINE_DIR}/src/play/play_change.c" "${ENGINE_DIR}/src/play/play_gate.c"
                   "${CTRPORT_AOT_DIR}/aot_play.c")
    # So Sorry's attack gate (play_gate.c, diag/ctr_m0b_gate.inc): arms the gate encounter at the frame end's decision
    # (Compose_endFrame, whose callers are all composer code in late text) and around each Step (Battletouch_step, whose
    # one caller is CtrM0b_step's tail, late). The VM's call of CtrPlay_holdClose and play_change.c stay as they are.
    target_link_options(ctrport PRIVATE -Wl,--wrap=Compose_endFrame,--wrap=Battletouch_step)
    target_compile_definitions(ctrport PRIVATE CTRPORT_FLIGHT_PLAY)
    target_sources(ctrport PRIVATE "${ENGINE_DIR}/src/play/asg_roll.c" "${ENGINE_DIR}/src/play/asg_drops.c")
    # omegastep: Omega's knife SOUL knives' Step natively, in
    # phase-major runs, and Split's band-aid set-up off the first green Step (engine/src/play/omega_step.c), bound by
    # the knife Step's bytecode at load (play/omega_step_bind.h) and switched at run time by omega_step (ctr_display.c,
    # default 1; 0 is the stock path). Hooks: runner.c's event run, play_change.c's band-aids, main.c's load and the
    # frame after Draw GUI. Its doubles round as the VM's do. Builds without a release URL count and log every knife.
    target_compile_definitions(ctrport PRIVATE CTRPORT_OMEGASTEP)
    target_sources(ctrport PRIVATE "${ENGINE_DIR}/src/play/omega_step.c")
    set_source_files_properties("${ENGINE_DIR}/src/play/omega_step.c" PROPERTIES
        COMPILE_OPTIONS "-fno-fast-math;-ffp-contract=off")
    if(NOT CTRPORT_RELEASE_SOURCE_URL)
        set_property(SOURCE "${ENGINE_DIR}/src/play/omega_step.c" APPEND PROPERTY COMPILE_DEFINITIONS OMEGASTEP_COUNT)
    endif()
    # kkorb: Knight Knight's sun or moon chosen once at the orb's pick in Split, reached
    # by asg_roll.c's create, choose and lifetime wraps and m0bAsgStep. Its comparisons are the game's, so IEEE.
    target_sources(ctrport PRIVATE "${ENGINE_DIR}/src/play/kk_orb.c")
    set_source_files_properties("${ENGINE_DIR}/src/play/kk_orb.c" PROPERTIES
        COMPILE_OPTIONS "-fno-fast-math;-ffp-contract=off")
    # capanchor: the caption's create-at rows at a create (diag/ctr_m0b_cap.c, late text), reached by asg_roll.c's one
    # create wrap after the adapter's own; the adapter's object keeps its bytes.
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_cap.c")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_cap.c" PROPERTIES
        COMPILE_OPTIONS "-fno-fast-math;-ffp-contract=off")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_ASG_ROLL)
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=UtFlames_registerAll,--wrap=CtrM0b_instanceCreated,--wrap=ComposePort_named
        -Wl,--wrap=CtrPlay_reset,--wrap=CtrPlay_enterRoom,--wrap=CtrPlay_detach)
    # asgember (diag/ctr_m0b_twocam.inc's end says what), camera builds only: m0bAsgStep's call of
    # AsgRoll_setSplit goes to the camera adapter's link, which runs look A's fade (z_asgstep.c) after the selector's
    # call; the camera sprite slot holds the ember entry (CtrAsgEmber_drawSprite, in front of m0bTcDrawSprite), and the
    # report's first count clear is source/z_asgembertc.c's (the battle's ember total, then the clear). Only those
    # references' targets change in camera code. The default draw's two sprite routes (runner.c's drawRoomSpriteRoute
    # literals, CtrBattletouch_drawStockSprite and CtrBattletouch_drawTrackpadSprite) link to the adapter's, which take
    # look A's 75 % for a Split G100 ember while the selector is on and are the stock routes otherwise.
    # z_asgembertc.c holds the embers' two log lines (T1 in the release form,
    # as z_battlesplit.c's); ctr_renderer.c gets CTRPORT_ASG_EMBER for the refused set's cause
    # (CtrDrawpath_twocamCustomCause, in source/ctr_drawpath_twocam.inc's .text.asgember).
    if(CTRPORT_TWOCAM)
        target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_asgembertc.c")
        if(CTRPORT_M0B AND CTRPORT_RELEASE_SOURCE_URL)
            set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_asgembertc.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_M0B_T1)
        endif()
        target_link_options(ctrport PRIVATE -Wl,--wrap=AsgRoll_setSplit
            -Wl,--wrap=CtrBattletouch_drawStockSprite,--wrap=CtrBattletouch_drawTrackpadSprite)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_ASG_EMBER)
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_PLAY_ADMISSION)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" APPEND PROPERTY OBJECT_DEPENDS
        "${ENGINE_DIR}/src/play/play_change.h")
endif()

# capanchor in the UNDERTALE m0b recipes without play (m0b, drawpath, m0rec; build.sh gives them the same default
# declaration deck, so the caption's pack): the same create continuation, its unit owning the one create wrap there
# (asg_roll.c owns it in a play recipe, above), and the adapter's named admission listing the caption's two. The play
# recipes (the composed release's) and DELTARUNE compile none of it.
if(CTRPORT_M0B AND CTRPORT_GAME STREQUAL "undertale" AND NOT (CTRPORT_PLAY OR CTRPORT_PLAY_TEST))
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_cap.c")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_m0b_cap.c" PROPERTIES
        COMPILE_OPTIONS "-fno-fast-math;-ffp-contract=off" COMPILE_DEFINITIONS CTRPORT_CAP_CREATE_WRAP)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_CAP_NAMED)
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrM0b_instanceCreated)
endif()

# instpool (source/z_instpool.c says why; UNDERTALE only): freed Instance blocks go to a short list for
# the next instance. Instance_free's callers are all in other files (a link wrap), and instance.c's calloc calls go to
# Instpool_calloc through an asm label forced into that file alone, so every existing function keeps its code; only
# call targets change. UNDERTALE only until DELTARUNE identity can be run on a DELTARUNE test copy: a
# DELTARUNE build compiles neither z_instpool.c nor the redirect, nor links the wrap.
if(CTRPORT_GAME STREQUAL "undertale")
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_instpool.c")
    set_property(SOURCE "${ENGINE_DIR}/src/instance.c" APPEND PROPERTY COMPILE_OPTIONS
        "-include;${CMAKE_CURRENT_SOURCE_DIR}/source/z_instpool_redirect.h")
    set_property(SOURCE "${ENGINE_DIR}/src/instance.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_instpool_redirect.h")
    target_link_options(ctrport PRIVATE -Wl,--wrap=Instance_free)
endif()
# cdtopup (engine/src/colline_gm14.c's cdTopupStep says why; UNDERTALE only, as instpool): after a Step
# that made no instance, the Instance list and the selfVars table pools are filled ahead while the frame has time to
# spare. swkbd's call of the real Runner_step (the last link of UNDERTALE's Step chain) goes to cdTopupStep, which makes
# that call; the pacer gives it this frame's due vblank (CtrPacer_cdtopupClock, appended to ctr_frame_pacer.c); the one
# malloc in colline_gm14.c goes through Cdtopup_malloc (an asm label forced into that file alone), which counts
# selfvars_pool_empty. The pacer stats wrapper prints [pool] after the pacer line. Old main.c reaches it through
# CtrStoryEntry_logLevelStats, which also reports private staging heap refusals. New main.c calls the wrapper directly.
if(CTRPORT_GAME STREQUAL "undertale")
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_cdtopup.c")
    set_property(SOURCE "${ENGINE_DIR}/src/colline_gm14.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_CDTOPUP)
    set_property(SOURCE "${ENGINE_DIR}/src/colline_gm14.c" APPEND PROPERTY COMPILE_OPTIONS
        "-include;${CMAKE_CURRENT_SOURCE_DIR}/source/z_cdtopup_redirect.h")
    set_property(SOURCE "${ENGINE_DIR}/src/colline_gm14.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_cdtopup_redirect.h;${CMAKE_CURRENT_SOURCE_DIR}/source/z_cdtopup.h")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_frame_pacer.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CTRPORT_CDTOPUP)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_frame_pacer.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_cdtopup.h")
    # UNDERTALE Old: the deep pool's copy of the top-up takes this call (cdpool, below).
    if(CTRPORT_TARGET STREQUAL "o3ds")
        set(ctrport_cdtopup_step CdPool_topupStep)
    else()
        set(ctrport_cdtopup_step cdTopupStep)
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_swkbd.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "__real_Runner_step=${ctrport_cdtopup_step}")
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrPacer_logLevelStats)
endif()
# cdpool (source/z_cdpool.c says why; UNDERTALE Old only): the selfVars table pools
# keep 80 tables a size (New 24). colline_gm14.c's three pool functions and its pool statics keep their frozen places,
# sizes and bytes. z_cdpool.c's copies of the three functions, which keep a size's
# tables past the 24th in their own appended overflow, take the calls: createAndInitInstance's create (runner.c),
# Instance_freeContents' free (instance.c) and swkbd's real Runner_step (the top-up, above). colline_gm14.c gives its
# statics' addresses to them under CTRPORT_CDPOOL (global names, no code). The old functions, unreached, stay linked in
# their slots (--undefined), so nothing after them moves. The copy's malloc counts as colline_gm14.c's does.
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds")
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_cdpool.c")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_cdpool.c" APPEND PROPERTY COMPILE_OPTIONS
        "-include;${CMAKE_CURRENT_SOURCE_DIR}/source/z_cdtopup_redirect.h")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_cdpool.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_cdtopup_redirect.h;${CMAKE_CURRENT_SOURCE_DIR}/source/z_cdtopup.h")
    set_property(SOURCE "${ENGINE_DIR}/src/colline_gm14.c" APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_CDPOOL)
    set_property(SOURCE "${ENGINE_DIR}/src/runner.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "cdInstanceCreate=CdPool_instanceCreate")
    set_property(SOURCE "${ENGINE_DIR}/src/instance.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "cdFreeSelfVars=CdPool_freeSelfVars")
    target_link_options(ctrport PRIVATE
        -Wl,--undefined=cdInstanceCreate,--undefined=cdFreeSelfVars,--undefined=cdTopupStep)
endif()
# fightload (source/z_fightload.c says how; UNDERTALE Old only): a fight's entry waits in
# its hidden frame until its music is open, its code read (sized exactly, the 2 MiB heap floor unchanged) and its
# planned sound effects copied and kept for the fight; whatever still loads late is logged. The setting fightload
# (settings.ini or --ini) turns it off (0), keeps the waits alone (1) or also starts the sound copies at the encounter
# (2, the default).
# Plain sections (z_fightload.c added last, so no earlier code moves); hooks behind CTRPORT_FIGHTLOAD in z_utstall.c,
# z_roomload.c, z_utsfx.c, z_btlentry.c, z_benchfid_window.c and ctr_audio_system.c. Loads only: Original's pictures,
# play and state are unchanged.
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds" AND NOT CTRPORT_ROOMPLAN_RECORDER)
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_fightload.c")
    target_compile_definitions(ctrport PRIVATE CTRPORT_FIGHTLOAD)
    # AOT builds already wrap VM_reset above; interpreter builds need the same fight exit boundary.
    if(NOT CTRPORT_AOT_DIR)
        target_link_options(ctrport PRIVATE -Wl,--wrap=VM_reset)
    endif()
endif()

if(CTRPORT_GAME STREQUAL "undertale")
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_saveresult.c")
endif()

# UNDERTALE only (source/z_savewarn.c): a failed save pauses
# the game for its warning while the game has the bottom screen (A goes on), and every Split frame whose bottom panel
# goes to no screen is counted and named (EXPECTED for the test's, else UNEXPECTED). main.c's yield, its SAVE FAILED
# line and its question to the test (heldslow's rename above) go to z_savewarn.c, which makes the calls they made;
# z_inputlate.c's call of the real test's frame start (z_titandiag.c's in a titandiag build) goes there too, so the
# input latch sees the pause; CtrSafeSave_failed's callers are in other files (a link wrap counts each failure). Every
# existing function keeps its code; only call targets change.
if(CTRPORT_GAME STREQUAL "undertale")
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_savewarn.c")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_savewarn.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrBlank_yieldBottom=CtrSavewarn_yield" "CtrOptmenu_saveWarn=CtrSavewarn_line"
        "CtrMidfight_endSession=CtrSavewarn_endSession")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_inputlate.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "__real_CtrBench_beginFrameTimed=CtrSavewarn_beginFrameTimed")
    if(CTRPORT_TITANDIAG)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_titandiag.c" APPEND PROPERTY COMPILE_DEFINITIONS
            "__real_CtrBench_beginFrameTimed=CtrSavewarn_beginFrameTimed")
    endif()
    # A declared hold's passes skip that frame start (z_inputlate.c): they ask savewarn's hand-back settle themselves.
    # Composer builds only; the call is under CTRPORT_M0B.
    if(CTRPORT_M0B)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_inputlate.c" APPEND PROPERTY COMPILE_DEFINITIONS
            "CTR_HELD_SETTLE_INPUTLATE=CtrSavewarn_heldSettle")
    endif()
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrSafeSave_failed)
    # savewarn's call of the bottom loan's next link goes through the renderer's Options-close hand-back
    # (ctr_renderer.c's CtrUiclose_yield), which calls it first.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_savewarn.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrBench_yieldBottom=CtrUiclose_yield")
    # Its menu side: the close (ctr_ctrlui.c's CtrOptbugs_closeMenu, reached from ctr_legal.c) keeps its page instead of
    # a black clear when that hand-back is sure to follow (ctr_renderer.c's __wrap_CtrOptbugs_closeMenu).
    target_link_options(ctrport PRIVATE -Wl,--wrap=CtrOptbugs_closeMenu)
    # Lab only: the GPU costs Auto's levels are given around that hand-back (ctr_renderer.c's __wrap_CtrPacer_levelGpu).
    if(CTRPORT_PLAYER_SHOTS)
        target_link_options(ctrport PRIVATE -Wl,--wrap=CtrPacer_levelGpu)
    endif()
endif()
# savefail (build.sh savefail; UNDERTALE test builds only, never a release): --ini savefail_at=F[,G] shows a test warning
# at frame F (and G) without failing a save. --ini savefail_ack=K dismisses only test warnings after K frames
# (z_savewarn.c's test part, .text_savewarntest). main.c's --ini calls (CtrArgui_override, through ctr_display.h's
# redirect) go to z_savewarn.c, which hands every other line on; ballast takes the same call, so the two don't mix.
option(CTRPORT_SAVEWARN_TEST "Show a save warning without failing a write (savefail test builds)" OFF)
if(CTRPORT_SAVEWARN_TEST)
    if(NOT CTRPORT_GAME STREQUAL "undertale" OR CTRPORT_RELEASE_SOURCE_URL OR CTRPORT_BALLAST)
        message(FATAL_ERROR "savefail is an UNDERTALE test build (not a release, not with ballast)")
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_savewarn.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CTRPORT_SAVEWARN_TEST)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "CtrArgui_override=CtrSavewarn_override")
endif()
# Test and play diagnostics. The default recipe has no registry object or hooks.
option(CTRPORT_FALLSCAN "Record fallback names and the thread census in test/play builds" OFF)
if(CTRPORT_FALLSCAN)
    if(CTRPORT_RELEASE_SOURCE_URL)
        message(FATAL_ERROR "CTRPORT_FALLSCAN (fallscan) is a diagnostic build and never a release")
    endif()
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_fallback.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_fallback_lifecycle.c")
    target_compile_definitions(ctrport PRIVATE CTRPORT_FALLSCAN)
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=CtrPacer_bootAndTrackFiles,--wrap=CtrLog_setFrameTimed,--wrap=CtrRenderer_setHalfRate)
    # Interpose on main's existing calls to keep its retained slot the same size.
    # Forward through any test recipe's existing endFrame adapter.
    set(fallscan_main "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c")
    get_property(fallscan_defines SOURCE "${fallscan_main}" PROPERTY COMPILE_DEFINITIONS)
    set(fallscan_end_frame CtrRenderer_endFrame)
    foreach(definition IN LISTS fallscan_defines)
        if(definition MATCHES "^CtrRenderer_endFrame=(.+)$")
            set(fallscan_end_frame "${CMAKE_MATCH_1}")
            list(REMOVE_ITEM fallscan_defines "${definition}")
        endif()
    endforeach()
    set_property(SOURCE "${fallscan_main}" PROPERTY COMPILE_DEFINITIONS
        ${fallscan_defines} "CtrRenderer_endFrame=CtrFallback_renderEnd"
        "CtrExit_closeFilesLog=CtrFallback_closeFilesLog")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_fallback_lifecycle.c" APPEND PROPERTY
        COMPILE_DEFINITIONS "CTR_FALLSCAN_END_FRAME=${fallscan_end_frame}")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_fallback.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/diag/ctr_fallback_lifecycle.c" PROPERTIES
        COMPILE_OPTIONS "-Os;-fno-merge-constants")
endif()

# scissorwrap (source/z_scissorwrap.c says why; both games): a normal-mode scissor with nothing in it
# that stands on column 0 or the first PICA row (right or bottom 0) is sent as one no pixel passes, where citro3d's
# right - 1 and bottom - 1 wrapped to 1023 and admitted the whole width or height. Every C3D_SetScissor call is
# link-wrapped, so every existing function keeps its code; only call targets change. scissorcensus (build.sh; TEST
# ONLY, never a release) counts and names the repairs in the log.
target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_scissorwrap.c")
target_link_options(ctrport PRIVATE -Wl,--wrap=C3D_SetScissor)
# A/B overrides and counters exist in lab builds of either game only.
option(CTRPORT_REND2_TIMING "UNDERTALE Old lab timing with the release renderer adapters" OFF)
if(CTRPORT_REND2_TIMING AND (CTRPORT_RELEASE_SOURCE_URL OR NOT CTRPORT_GAME STREQUAL "undertale"
   OR NOT CTRPORT_TARGET STREQUAL "o3ds" OR NOT CTRPORT_DRAWPATH OR NOT CTRPORT_FRAMETRACE))
    message(FATAL_ERROR "CTRPORT_REND2_TIMING requires UNDERTALE Old with drawpath and frametrace, without a release source URL")
endif()
if(NOT CTRPORT_RELEASE_SOURCE_URL)
    foreach(rend2_unit ctr_renderer z_benchfid_window)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/${rend2_unit}.c" APPEND PROPERTY
            COMPILE_DEFINITIONS CTRPORT_REND2_LAB)
    endforeach()
endif()
if(CTRPORT_RELEASE_SOURCE_URL OR CTRPORT_REND2_TIMING)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY
        COMPILE_DEFINITIONS CTRPORT_REND2_ROUTED)
endif()
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_renderer.c" APPEND PROPERTY OBJECT_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/analysis/rend2_compile.py"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/analysis/vine_extract.py")
option(CTRPORT_SCISSOR_CENSUS "TEST ONLY: log the empty scissors scissorwrap repairs (build.sh scissorcensus)" OFF)
if(CTRPORT_SCISSOR_CENSUS)
    if(CTRPORT_RELEASE_SOURCE_URL)
        message(FATAL_ERROR "CTRPORT_SCISSOR_CENSUS (scissorcensus) is a test build and never a release")
    endif()
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_scissorwrap.c" APPEND PROPERTY COMPILE_DEFINITIONS
        CTRPORT_SCISSOR_CENSUS)
endif()

# Both games (source/z_gameclock.c): the
# game's clock (current_time, get_timer, delta_time) leaves out every frame main doesn't step and every stretch the app
# is away (HOME Menu, sleep, a library applet), each logged. main.c's input scan (right after its frame start, before
# the menu or a test takes over) and its call of the test's frame start come to z_gameclock.c first (which then makes
# them: hidScanInput's link wraps where a unit has one; inputlate's link wrap of the test's frame start in UNDERTALE,
# the test's own in DELTARUNE), and z_argcrash.c's call of the real CtrWatchdog_watch gives it the runner. Every
# existing function keeps its code; only call targets change.
target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_gameclock.c")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_gameclock.c" PROPERTIES
    COMPILE_OPTIONS "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/main.c" APPEND PROPERTY COMPILE_DEFINITIONS
    "CtrBench_beginFrameTimed=CtrGameclock_beginFrameTimed" "hidScanInput=CtrGameclock_scanInput")
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_argcrash.c" APPEND PROPERTY COMPILE_DEFINITIONS
    "__real_CtrWatchdog_watch=CtrGameclock_watch")
# memreclaim (source/z_memreclaim.c says why; UNDERTALE): memory the models held for nothing.
# The link wraps main.c's gfxInitDefault call (the top screen's buffers at half size: Old and New);
# pcmwait's calls of the real linear allocation and z_loadscreen.c's call of the real VM_create (its boot line; on Old
# the code locals) go to z_memreclaim.c's links by name on both models, and on Old z_loadscreen.c's call of the real
# DataWin_parse and z_utstall.c's call of the real room load too, each call the same size, which make that call (the
# stdio buffer, giant one-shot bytecode). Every existing function keeps its code; only call targets change. The worker
# stacks are z_memreclaim.h's MEMRECLAIM_SMALL_STACKS (Old).
# wide3doff (source/z_wide3doff.c says why): wide (800 px) and 3D
# are not offered in 1.0. Their source stays, built only with CTRPORT_WIDE3D=ON, which no recipe gives. Off (UNDERTALE,
# Old and New): memreclaim's gfxInitDefault wrap asks CtrWide3doff_caps (neither) in place of CtrDisplay_queryCaps, so
# the top screen's buffers are halved on every model, and the calls of the real CtrRenderer_setDisplay (z_inputlate.c's
# link, z_layout.c's CtrLayout_display18) go to CtrWide3doff_setDisplay, which refuses wide and 3D before the renderer.
# The hardware's caps stay everywhere else (the renderer, the backlight). DELTARUNE is unchanged.
option(CTRPORT_WIDE3D "Offer wide (800 px) and 3D with full top screen buffers (not in 1.0: OFF in every recipe)" OFF)
if(CTRPORT_WIDE3D)
    target_compile_definitions(ctrport PRIVATE CTRPORT_WIDE3D=1)
endif()
if(CTRPORT_GAME STREQUAL "undertale")
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_memreclaim.c")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_memreclaim.c" PROPERTIES COMPILE_OPTIONS
        "-Os;-fno-merge-constants;-fno-builtin-printf;-fno-builtin-puts;-fno-builtin-putchar;-fno-builtin-fprintf;-fno-builtin-fputs;-fno-tree-switch-conversion;-fno-jump-tables")
    target_link_options(ctrport PRIVATE -Wl,--wrap=gfxInitDefault)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_audio_system.c" APPEND PROPERTY COMPILE_DEFINITIONS
        __real_CtrMemory_linearAllocOnce=Memreclaim_linearAllocOnce)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_loadscreen.c" APPEND PROPERTY COMPILE_DEFINITIONS
        __real_VM_create=Memreclaim_vmCreate)
    if(CTRPORT_TARGET STREQUAL "o3ds")
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_utstall.c" APPEND PROPERTY COMPILE_DEFINITIONS
            __real_CtrRoomload_prefetchRoom=Memreclaim_prefetchRoom)
    endif()
    if(NOT CTRPORT_WIDE3D)
        target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_wide3doff.c")
        set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/source/z_wide3doff.c" PROPERTIES COMPILE_OPTIONS
            "-Os;-fno-merge-constants;-fno-tree-switch-conversion;-fno-jump-tables")
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_memreclaim.c" APPEND PROPERTY COMPILE_DEFINITIONS
            CtrDisplay_queryCaps=CtrWide3doff_caps)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_inputlate.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_layout.c"
            APPEND PROPERTY COMPILE_DEFINITIONS __real_CtrRenderer_setDisplay=CtrWide3doff_setDisplay)
    endif()
endif()
# roomcache (source/z_roomcache.c says why; UNDERTALE, both models): the last 4 rooms' payload
# bytes in one 64 KB heap arena, so going back to a room doesn't read data.win behind a log write. initRoom's call of
# DataWin_loadRoomPayloadSized, DataWin_loadRoomPayload's call of BinaryReader_beginRoomWindow and the unloads' calls of
# DataWin_free (the kept bytes go with their data.win) are wrapped, so all keep their code; only call targets change.
# A build that wraps the first two names for its own switches leaves this out.
if(CTRPORT_GAME STREQUAL "undertale" AND NOT CTRPORT_ROOMSTALL)
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_roomcache.c")
    target_link_options(ctrport PRIVATE
        -Wl,--wrap=DataWin_loadRoomPayloadSized,--wrap=BinaryReader_beginRoomWindow,--wrap=DataWin_free)
endif()
# musopen (source/z_musopen.c says why; UNDERTALE only): a music file opens with
# fewer SD card calls. ctr_audio_decoder.c's two calls into it are the only call targets that change.
# muskeep (source/z_muskeep.c says why; UNDERTALE only): a song played again within a second of its
# stop starts from its kept decoder.
if(CTRPORT_GAME STREQUAL "undertale")
    target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_musopen.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_muskeep.c")
endif()
# stackpeak (build.sh stackpeak; TEST ONLY, never a release; UNDERTALE Old with the audio arena): every thread's stack
# high-water mark in the log at each room load and at the thread's end, with the full stack sizes (z_memreclaim.c's
# test part, .text_memreclaimtest). The arena's call of the real CtrLab_runThread (ctr_audio_system.c) goes to it.
option(CTRPORT_STACKPEAK "TEST ONLY: log each thread's stack high-water mark (build.sh stackpeak)" OFF)
if(CTRPORT_STACKPEAK)
    if(CTRPORT_RELEASE_SOURCE_URL OR NOT CTRPORT_GAME STREQUAL "undertale" OR NOT CTRPORT_TARGET STREQUAL "o3ds"
       OR CTRPORT_AUDIO_METRICS OR CTRPORT_HEAP_PROFILE OR CTRPORT_BTLENTRY_DIAG OR CTRPORT_BTLENTRY_FAULT)
        message(FATAL_ERROR "stackpeak is an UNDERTALE o3ds test build with the audio arena (never a release)")
    endif()
    target_compile_definitions(ctrport PRIVATE CTRPORT_STACKPEAK)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_audio_system.c" APPEND PROPERTY COMPILE_DEFINITIONS
        __real_CtrLab_runThread=CtrStackpeak_runThread)
endif()

# The G95 Draw's bullet births (g95burst; engine/src/z_g95burst.inc says why): UNDERTALE
# Old camera play builds with the generated code's single table, release included; New 3DS and DELTARUNE never.
# The startup check and parse bind the verified Windows data identity, and the VM certifies its resident bytecode.
# The lease lives with the VM. build.sh's nog95burst (test builds) leaves the front out,
# the stock control arm. Development builds count and log (G95BURST_COUNT).
set(CTRPORT_G95BURST_MODE "ON" CACHE STRING "G95 Draw bullet births: ON or OFF (UNDERTALE Old camera play builds)")
if(NOT CTRPORT_G95BURST_MODE STREQUAL "ON" AND NOT CTRPORT_G95BURST_MODE STREQUAL "OFF")
    message(FATAL_ERROR "CTRPORT_G95BURST_MODE must be ON or OFF, not '${CTRPORT_G95BURST_MODE}'")
endif()
# Without z_g95burst.inc a tree builds with the path off.
if(NOT EXISTS "${ENGINE_DIR}/src/z_g95burst.inc")
    set(CTRPORT_G95BURST_MODE "OFF")
endif()
set(loadscreen_parse_link Memreclaim_dataWinParse)
if(CTRPORT_G95BURST_MODE STREQUAL "ON" AND CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds"
    AND CTRPORT_M0B AND CTRPORT_DRAWPATH AND CTRPORT_TWOCAM AND CTRPORT_LEVER1 AND CTRPORT_PLAY
    AND CTRPORT_AOT_DIR AND NOT CTRPORT_AOT_MODULES AND NOT CTRPORT_AOT_STRESS AND NOT CTRPORT_PROFILE
    AND NOT CTRPORT_M0REC AND NOT CTRPORT_ROOMPLAN_RECORDER)
    set(g95burst_sources "${ENGINE_DIR}/src/vm.c" "${ENGINE_DIR}/src/data_win.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_data_version.c" "${CMAKE_CURRENT_SOURCE_DIR}/source/z_battlesplit.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/source/z_cacheupgrade.c")
    set(loadscreen_parse_link G95Burst_parseVerified)
    set_property(SOURCE ${g95burst_sources} APPEND PROPERTY COMPILE_DEFINITIONS CTRPORT_G95BURST)
    if(NOT CTRPORT_RELEASE_SOURCE_URL)
        set_property(SOURCE ${g95burst_sources} APPEND PROPERTY COMPILE_DEFINITIONS G95BURST_COUNT)
    endif()
endif()
if(CTRPORT_GAME STREQUAL "undertale" AND CTRPORT_TARGET STREQUAL "o3ds")
    # Keep the frozen loadscreen's single call. The G95 link calls Memreclaim before observing the DataWin.
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/z_loadscreen.c" APPEND PROPERTY COMPILE_DEFINITIONS
        __real_DataWin_parse=${loadscreen_parse_link})
endif()

# Check on every build, including an incremental build after generated inputs change.
if(CTRPORT_GAME STREQUAL "undertale")
    get_target_property(scoped_target_sources ctrport SOURCES)
    foreach(scope_list IN ITEMS CTRPORT_LCD_ON_SOURCES CTRPORT_LCD_OFF_SOURCES CTRPORT_GFX_EXIT_SOURCES
                                CTRPORT_GOG_DEFINE_SOURCES)
        foreach(scoped_source IN LISTS ${scope_list})
            # These two readers are intentionally absent from some profiles.
            if((NOT CTRPORT_GOG_COMPAT AND scoped_source STREQUAL "${CMAKE_CURRENT_SOURCE_DIR}/source/z_gogut.c")
               OR (NOT CTRPORT_LABGUARD_ON AND scoped_source STREQUAL "${CMAKE_CURRENT_SOURCE_DIR}/source/z_labguard.c"))
                continue()
            endif()
            if(NOT scoped_source IN_LIST scoped_target_sources)
                message(FATAL_ERROR "${scoped_source} in ${scope_list} is not a source of ctrport")
            endif()
        endforeach()
    endforeach()
endif()
set(scoped_define_aot_args "")
if(CTRPORT_AOT_DIR)
    list(APPEND scoped_define_aot_args --aot "${CTRPORT_AOT_DIR}")
endif()
add_custom_target(ctrport_check_scoped_defines
    COMMAND "${CTRPORT_PYTHON_EXECUTABLE}" -X utf8 -I
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/check_scoped_defines.py"
        --platform "${CMAKE_CURRENT_SOURCE_DIR}" --engine "${ENGINE_DIR}" --build "${CMAKE_CURRENT_BINARY_DIR}"
        ${scoped_define_aot_args}
        --gog ${CTRPORT_GOG_DEFINE_SOURCES} --lcd-on ${CTRPORT_LCD_ON_SOURCES}
        --lcd-off ${CTRPORT_LCD_OFF_SOURCES} --gfx-exit ${CTRPORT_GFX_EXIT_SOURCES}
    VERBATIM)
add_dependencies(ctrport_check_scoped_defines ctrport_build_id)
if(TARGET aotm_hostsyms)
    add_dependencies(ctrport_check_scoped_defines aotm_hostsyms)
endif()
add_dependencies(ctrport ctrport_check_scoped_defines)

if(CTRPORT_PLAIN_S)
    # Apply after all producers (including generated AOT and lab sources) have set their source options.
    ctrport_plain_s_speed(ctrport)
endif()
