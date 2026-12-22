# The original objects go through the existing launchers before the benchmark
# scope helpers are appended. DELTARUNE uses its existing shared-id path.
if(CTRPORT_GAME STREQUAL "undertale")
    set(bench_scope_adapter "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/buildcache/bench_scope_compile.py")
    get_target_property(bench_scope_delegate ctrport C_COMPILER_LAUNCHER)
    set_property(TARGET ctrport PROPERTY C_COMPILER_LAUNCHER
        "${CTRPORT_PYTHON_EXECUTABLE};-X;utf8;-I;${bench_scope_adapter};${bench_scope_delegate};--bench-scope-compiler")
    set_property(SOURCE "${ENGINE_DIR}/src/bench_script.c" APPEND PROPERTY OBJECT_DEPENDS
        "${ENGINE_DIR}/src/bench_scope.inc" "${bench_scope_adapter}")
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_benchmark.c" APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/source/ctr_bench_scope.inc" "${bench_scope_adapter}")
    # omegahold: bench_script.c drops its scope index at each of the bench's sandbox switches, and builds it on a switch on.
    target_link_options(ctrport PRIVATE -Wl,--wrap=BenchScript_parse,--wrap=BenchRef_parse,--wrap=SandboxFileSystem_setEnabled)
endif()
