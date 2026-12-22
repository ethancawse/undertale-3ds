// Included from bench_script.c. The 3DS compiler adapter appends these functions
// to the original object and keeps the existing interpreter's slots and ABI.
#ifdef CTRPORT_BENCH_SCOPE_HELPERS
#define SCOPE_CODE __attribute__((noipa, used, optimize("O2"), section(".text_varscopebench")))
#define SCOPE_CONST __attribute__((section(".rodata_varscopebench")))
#define BASE_ALIAS(alias, function) extern __typeof__(function) alias __asm__(#function)
BASE_ALIAS(baseParseOp, parseOp);
BASE_ALIAS(baseParseValue, parseValue);
BASE_ALIAS(baseNextToken, nextToken);
BASE_ALIAS(baseFreeOp, freeOp);
BASE_ALIAS(baseRunOp, runOp);
BASE_ALIAS(baseFormatString, formatString);
#else
#define SCOPE_CODE static
#define SCOPE_CONST
#undef runOp
#define baseParseOp parseOp
#define baseParseValue parseValue
#define baseNextToken nextToken
#define baseFreeOp freeOp
#define baseRunOp runOp
#define baseFormatString formatString
#endif

enum { BENCH_DECLARE = sizeof(opNames) / sizeof(opNames[0]), BENCH_SLOT = 1, BENCH_MARKER = 2 };
static const char declareWord[] SCOPE_CONST = "declare";
static const char badDeclaration[] SCOPE_CONST = "line %d: declare needs one global.name (up to 255 characters)";
static const char gameName[] SCOPE_CONST = "line %d: '%s' is a game variable";
static const char badRef[] SCOPE_CONST = "line %d: no variable '%s.%s'";
static const char globalName[] SCOPE_CONST = "global";
static const char bindingFormat[] SCOPE_CONST = "%c%ld";
static const char markerFormat[] SCOPE_CONST = "%c%s";
static const char sweepWord[] SCOPE_CONST = "sweep";
static const char pinWord[] SCOPE_CONST = "pin";
static const char labelWord[] SCOPE_CONST = "label";
static const char stateWord[] SCOPE_CONST = "state";
static const char transitionWord[] SCOPE_CONST = "transition";
static const char endWord[] SCOPE_CONST = "end";
static const char followWord[] SCOPE_CONST = "follow";
static const char partyWord[] SCOPE_CONST = "party";
static const char atWord[] SCOPE_CONST = "at";

SCOPE_CODE bool BenchScope_parseOp(const char* line, int32_t number, Op* op, char** error) {
    const char* p = line;
    while (*p == ' ' || *p == '\t') p++;
    size_t length = sizeof(declareWord) - 1;
    if (strncmp(p, declareWord, length) != 0 || (p[length] != ' ' && p[length] != '\t'))
        return baseParseOp(line, number, op, error);

    *op = (Op){ .kind = (OpKind) BENCH_DECLARE, .line = number };
    p += length;
    char* word;
    bool quoted;
    if (baseNextToken(&p, &word, &quoted)) {
        bool array = strchr(word, '[') != nullptr;
        Value ref = baseParseValue(word, quoted);
        arrput(op->args, ref);
        if (ref.kind == VALUE_REF && ref.global && !array && strlen(ref.text) <= 255) {
            if (!baseNextToken(&p, &word, &quoted)) return true;
            free(word);
        }
    }
    *error = baseFormatString(badDeclaration, number);
    return false;
}

SCOPE_CODE int32_t benchScopeVari(VMContext* ctx, const char* name, int32_t scope) {
    const DataWin* data = ctx->dataWin;
    for (uint32_t i = 0; i < data->vari.variableCount; i++) {
        const Variable* var = &data->vari.variables[i];
        if (var->instanceType == scope && var->varID >= 0 && var->name != nullptr && strcmp(var->name, name) == 0)
            return var->varID;
    }
    return -1;
}

SCOPE_CODE char* benchScopePrivateKey(const char* name) {
    return baseFormatString(markerFormat, BENCH_MARKER, name);
}

SCOPE_CODE bool benchScopeBind(Value* ref, Runner* runner, char** declarations, bool live) {
    VMContext* ctx = runner->vmContext;
    if (!ref->global) {
        const DataWin* data = runner->dataWin;
        for (uint32_t i = 0; i < data->objt.count; i++) {
            const char* name = data->objt.objects[i].name;
            if (name != nullptr && strcmp(name, ref->objectName) == 0) {
                ref->objectIndex = (int32_t) i;
                break;
            }
        }
        if (ref->objectIndex < 0) return false;
        if (VMBuiltins_resolveBuiltinVarId(ref->text) != BUILTIN_VAR_UNKNOWN) return true;
    }
    int32_t id = BenchScope_vari(ctx, ref->text, ref->global ? INSTANCE_GLOBAL : INSTANCE_SELF);
    if (id >= 0) {
        char* slot = baseFormatString(bindingFormat, BENCH_SLOT, (long) id);
        free(ref->text);
        ref->text = slot;
        return true;
    }
    if (!ref->global) return false;

    char* key = benchScopePrivateKey(ref->text);
    bool declared = live && shgeti(ctx->varNameMap, key) >= 0;
    for (ptrdiff_t i = 0; !declared && i < arrlen(declarations); i++)
        declared = strcmp(declarations[i], key) == 0;
    if (!declared) {
        free(key);
        return false;
    }
    free(ref->text);
    ref->text = key;
    return true;
}

SCOPE_CODE bool benchScopeBindOp(Op* op, Runner* runner, char** declarations, bool live, char** error) {
    if (op->inner != nullptr) return benchScopeBindOp(op->inner, runner, declarations, live, error);
    for (ptrdiff_t i = 0; i < arrlen(op->args); i++) {
        Value* ref = &op->args[i];
        if (ref->kind != VALUE_REF || benchScopeBind(ref, runner, declarations, live)) continue;
        *error = baseFormatString(badRef, op->line, ref->global ? globalName : ref->objectName, ref->text);
        return false;
    }
    return true;
}

SCOPE_CODE bool benchScopeCheckSweep(const char* text, Runner* runner, char** declarations, char** error) {
    int32_t number = 0;
    for (const char* s = text; *s != '\0';) {
        const char* end = strchr(s, '\n');
        if (end == nullptr) end = s + strlen(s);
        const char* p = s;
        while (*p == ' ' || *p == '\t') p++;
        size_t length = end - p;
        s = *end == '\0' ? end : end + 1;
        number++;
        if (length <= sizeof(sweepWord) || strncmp(p, sweepWord, sizeof(sweepWord) - 1) != 0 ||
            p[sizeof(sweepWord) - 1] != ' ') continue;
        char line[512];
        if (length >= sizeof(line)) length = sizeof(line) - 1;
        if (length > 0 && p[length - 1] == '\r') length--;
        memcpy(line, p, length);
        line[length] = '\0';
        p = line + sizeof(sweepWord);
        char* word;
        bool quoted;
        if (!baseNextToken(&p, &word, &quoted)) continue;
        bool at = strcmp(word, atWord) == 0;
        size_t count = 0;
        if (strcmp(word, labelWord) == 0) count = SIZE_MAX;
        else if (strcmp(word, partyWord) == 0) count = 2;
        else if (strcmp(word, pinWord) == 0 || strcmp(word, stateWord) == 0 || strcmp(word, transitionWord) == 0 ||
                 strcmp(word, endWord) == 0 || strcmp(word, followWord) == 0) count = 1;
        free(word);
        Op op = { .line = number };
        if (at && baseNextToken(&p, &word, &quoted)) {
            free(word);
            baseParseOp(p, number, &op, error);
        }
        for (size_t i = 0; i < count && baseNextToken(&p, &word, &quoted); i++) {
            Value ref = baseParseValue(word, quoted);
            arrput(op.args, ref);
        }
        bool valid = *error == nullptr && benchScopeBindOp(&op, runner, declarations, false, error);
        baseFreeOp(&op);
        if (!valid) return false;
    }
    return true;
}

SCOPE_CODE bool BenchScope_check(BenchScript* script, Runner* runner, const char* text, char** error) {
    char** declarations = nullptr;
    bool valid = true;
    for (ptrdiff_t i = 0; valid && i < arrlen(script->ops); i++) {
        Op* op = &script->ops[i];
        if ((int) op->kind != BENCH_DECLARE) {
            valid = benchScopeBindOp(op, runner, declarations, false, error);
            continue;
        }
        Value* ref = &op->args[0];
        if (shgeti(runner->vmContext->varNameMap, ref->text) >= 0 ||
            benchScopeVari(runner->vmContext, ref->text, INSTANCE_GLOBAL) >= 0) {
            *error = baseFormatString(gameName, op->line, ref->text);
            valid = false;
            continue;
        }
        char* key = benchScopePrivateKey(ref->text);
        free(ref->text);
        ref->text = key;
        arrput(declarations, key);
    }
    if (valid) valid = benchScopeCheckSweep(text, runner, declarations, error);
    arrfree(declarations);
    return valid;
}

SCOPE_CODE bool BenchScope_checkRef(BenchRef* ref, Runner* runner) {
    return benchScopeBind(&ref->value, runner, nullptr, true);
}

SCOPE_CODE StepResult BenchScope_runOp(BenchScript* script, Op* op, Runner* runner) {
    if ((int) op->kind == BENCH_DECLARE) {
        VM_getOrAllocateVarID(runner->vmContext, op->args[0].text);
        return STEP_DONE;
    }
    if (op->line == 0 && !benchScopeBindOp(op, runner, nullptr, true, &script->error)) return STEP_FAILED;
    return baseRunOp(script, op, runner);
}

SCOPE_CODE int32_t benchScopeSlot(VMContext* ctx, Instance* inst, const char* key) {
    if (key[0] == BENCH_SLOT) return (int32_t) strtol(key + 1, nullptr, 10);
    if (key[0] == BENCH_MARKER && inst == ctx->globalScopeInstance) {
        ptrdiff_t found = shgeti(ctx->varNameMap, key);
        return found < 0 ? -1 : ctx->varNameMap[found].value;
    }
    // Untagged global reads are the engine's own encounter-probe names.
    return inst == ctx->globalScopeInstance ? benchScopeVari(ctx, key, INSTANCE_GLOBAL) : -1;
}

SCOPE_CODE RValue BenchScope_read(VMContext* ctx, Instance* inst, const char* key, int32_t index) {
    if (inst != ctx->globalScopeInstance && key[0] != BENCH_SLOT) {
        int16_t builtin = VMBuiltins_resolveBuiltinVarId(key);
        if (builtin != BUILTIN_VAR_UNKNOWN) return VMBuiltins_getVariable(ctx, inst, builtin, key, index);
    }
    int32_t id = benchScopeSlot(ctx, inst, key);
    RValue* slot = id < 0 ? nullptr : IntRValueHashMap_findSlot(&inst->selfVars, id);
    if (slot == nullptr) return RValue_makeUndefined();
    if (index >= 0) return RValue_makeIndependent(GMLArray_getOnArrayRef(slot, index));
    RValue weak = *slot;
    weak.ownsReference = false;
    return RValue_makeIndependent(weak);
}

SCOPE_CODE void BenchScope_write(VMContext* ctx, Instance* inst, const char* key, int32_t index, RValue value) {
    if (inst != ctx->globalScopeInstance && key[0] != BENCH_SLOT) {
        int16_t builtin = VMBuiltins_resolveBuiltinVarId(key);
        if (builtin != BUILTIN_VAR_UNKNOWN) {
            VMBuiltins_setVariable(ctx, inst, builtin, key, value, index);
            return;
        }
    }
    int32_t id = benchScopeSlot(ctx, inst, key);
    if (id < 0) return;
    if (index < 0) Instance_setSelfVar(inst, id, value);
    else VM_setArrayElementInSlot(ctx, IntRValueHashMap_getOrInsertUndefined(&inst->selfVars, id), index, value);
}
