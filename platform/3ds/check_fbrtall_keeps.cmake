# bstall's strip and fine runs (UNDERTALE): a fine run's later draw is handed back to the full way
# exactly when z_battlesplit.c's CtrBattlesplit_tallKeeps says the strip keeps it, and the run entries record a draw
# for the strip with the same function. That holds by construction only while one compiled copy serves them all, so
# this post-link check proves it on every UNDERTALE link that has them and deletes the ELF otherwise:
#   1. where the fine runs' gate CtrBattlesplit_stripOn is linked (UNDERTALE Old, not the forced split's test builds):
#      one each of it, CtrFbrTall_plainAt and CtrFbrTall_plainBatch, and each of the two wrappers calls the gate once
#      and CtrBattlesplit_tallKeeps once, each by a bl, with no other reference;
#      and one each of CtrBattlesplit_runMoves and CtrBattlesplit_tallRecord, each run entry (__wrap_CtrUtk_plainAt,
#      __wrap_CtrUtk_plainBatch) calling its gate, CtrBattlesplit_tallKeeps and the record once, each by a bl;
# An inlined or per-site copy would let -ffast-math order the two sides' float operations differently, and a fine run
# could then keep a draw the strip keeps, so the build stops instead.
#   cmake -DELF=... -DNM=...-nm -DOBJDUMP=...-objdump -P check_fbrtall_keeps.cmake
foreach(var ELF NM OBJDUMP)
    if(NOT DEFINED ${var})
        message(FATAL_ERROR "check_fbrtall_keeps.cmake: -D${var}= is required")
    endif()
endforeach()

function(fbrtall_fail why)
    file(REMOVE "${ELF}")
    message(FATAL_ERROR "fbrtall keeps check: ${why}. ${ELF} deleted: the fine run wrappers and run entries must call one "
                        "copy of CtrBattlesplit_tallKeeps (z_battlesplit.c); see tools/analysis/test_fbrtall_keeps.py.")
endfunction()

execute_process(COMMAND "${NM}" -S --defined-only "${ELF}" OUTPUT_VARIABLE symbols RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
    fbrtall_fail("could not read the symbols")
endif()
string(REPLACE "\r" "" symbols "${symbols}")

# One sized text symbol of the name, and no other symbol whose name starts with it and a dot (a GCC clone).
function(fbrtall_one name out_start out_end)
    string(REGEX MATCHALL "[0-9a-f]+ [0-9a-f]+ [tT] ${name}\n" found "${symbols}")
    list(LENGTH found n)
    if(NOT n EQUAL 1)
        fbrtall_fail("${n} ${name} symbols (expected 1)")
    endif()
    string(REGEX MATCHALL "[ \n]${name}\\.[^\n]*" clones "${symbols}")
    list(LENGTH clones c)
    if(NOT c EQUAL 0)
        string(STRIP "${clones}" clones)
        fbrtall_fail("${name} has ${c} clone symbols (${clones})")
    endif()
    string(REGEX MATCH "([0-9a-f]+) ([0-9a-f]+) [tT] ${name}\n" m "${symbols}")
    math(EXPR start "0x${CMAKE_MATCH_1}" OUTPUT_FORMAT HEXADECIMAL)
    math(EXPR end "0x${CMAKE_MATCH_1} + 0x${CMAKE_MATCH_2}" OUTPUT_FORMAT HEXADECIMAL)
    set(${out_start} "${start}" PARENT_SCOPE)
    set(${out_end} "${end}" PARENT_SCOPE)
endfunction()

# caller's references to callee: exactly one, a bl to its start.
function(fbrtall_calls caller callee)
    fbrtall_one("${caller}" start end)
    execute_process(COMMAND "${OBJDUMP}" -d --no-show-raw-insn "--start-address=${start}" "--stop-address=${end}" "${ELF}"
                    OUTPUT_VARIABLE text RESULT_VARIABLE rc)
    if(NOT rc EQUAL 0)
        fbrtall_fail("objdump failed on ${caller}")
    endif()
    string(REPLACE ";" "@" text "${text}")
    string(REPLACE "\r" "" text "${text}")
    string(REPLACE "\n" ";" lines "${text}")
    set(count 0)
    foreach(line IN LISTS lines)
        if(line MATCHES "<${callee}[>+.]")
            if(NOT line MATCHES "^ *[0-9a-f]+:[ \t]+bl[ \t]+[0-9a-f]+ <${callee}>$")
                string(STRIP "${line}" line)
                fbrtall_fail("${caller} refers to ${callee} other than by a bl to it: '${line}'")
            endif()
            math(EXPR count "${count} + 1")
        endif()
    endforeach()
    if(NOT count EQUAL 1)
        fbrtall_fail("${caller} calls ${callee} ${count} times (expected 1)")
    endif()
endfunction()

if(NOT symbols MATCHES " [tT] CtrBattlesplit_stripOn\n")
    message(STATUS "fbrtall keeps check: no fine run wrappers in this link")
    return()
endif()
fbrtall_one(CtrBattlesplit_tallKeeps keeps_start keeps_end)
fbrtall_one(CtrBattlesplit_stripOn gate_start gate_end)
foreach(wrapper CtrFbrTall_plainAt CtrFbrTall_plainBatch)
    fbrtall_calls(${wrapper} CtrBattlesplit_stripOn)
    fbrtall_calls(${wrapper} CtrBattlesplit_tallKeeps)
endforeach()
# L2: the run entries in front of the split's run wrappers ask the gate CtrBattlesplit_runMoves once, the same
# CtrBattlesplit_tallKeeps once and keep with CtrBattlesplit_tallRecord once, each by a bl.
fbrtall_one(CtrBattlesplit_runMoves moves_start moves_end)
fbrtall_one(CtrBattlesplit_tallRecord record_start record_end)
foreach(entry __wrap_CtrUtk_plainAt __wrap_CtrUtk_plainBatch)
    fbrtall_calls(${entry} CtrBattlesplit_runMoves)
    fbrtall_calls(${entry} CtrBattlesplit_tallKeeps)
    fbrtall_calls(${entry} CtrBattlesplit_tallRecord)
endforeach()
message(STATUS "fbrtall keeps check: one CtrBattlesplit_tallKeeps at ${keeps_start}, called once each by "
               "CtrFbrTall_plainAt, CtrFbrTall_plainBatch, __wrap_CtrUtk_plainAt, __wrap_CtrUtk_plainBatch")
