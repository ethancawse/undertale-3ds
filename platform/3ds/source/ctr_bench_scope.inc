// Compiled by the scope adapter solely to append the benchmark parse wrappers.
#include "ctr_benchmark.c"

extern __typeof__(bench) scopeBench __asm__("bench");
extern BenchScript* __real_BenchScript_parse(const char*, char**);
extern BenchRef* __real_BenchRef_parse(const char*);
extern bool BenchScope_check(BenchScript*, Runner*, const char*, char**);
extern bool BenchScope_checkRef(BenchRef*, Runner*);

#define BENCH_SCOPE_CODE __attribute__((noipa, used, optimize("Os"), section(".text_varscopebench")))

BENCH_SCOPE_CODE BenchScript* __wrap_BenchScript_parse(const char* text, char** error) {
    BenchScript* script = __real_BenchScript_parse(text, error);
    if (script != nullptr && !BenchScope_check(script, scopeBench.session.runner, text, error)) {
        BenchScript_free(script);
        return nullptr;
    }
    return script;
}

BENCH_SCOPE_CODE BenchRef* __wrap_BenchRef_parse(const char* text) {
    BenchRef* ref = __real_BenchRef_parse(text);
    if (ref != nullptr && !BenchScope_checkRef(ref, scopeBench.session.runner)) {
        BenchRef_free(ref);
        return nullptr;
    }
    return ref;
}
