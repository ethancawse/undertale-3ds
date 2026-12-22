"""Lower bounded GameMaker 1 history shifts with a numeric draw tail.

The input is decoded bytecode. The supported form is a local countdown, one
or more independent self-array shifts, and straight-line array writes and
discarded calls. The ordinary compiled entry remains the fallback for all
runtime guard failures. The recognizer takes no game identifiers or digests.
"""


class Unsupported(Exception):
    pass


class Reader:
    def __init__(self, g, fn):
        self.g = g
        self.fn = fn
        self.pos = fn.entry['offset']

    @property
    def next(self):
        return self.fn.instrs.get(self.pos)

    def take(self, op, t1=0, t2=0, operand=0):
        ins = self.next
        form = op << 24 | t2 << 20 | t1 << 16
        if ins is None or ins.word & 0xffff0000 != form or (operand is not None and ins.inst != operand):
            raise Unsupported
        self.pos = ins.next
        return ins

    def integer(self, number=None, allow_push=False):
        g = self.g
        op = self.next.op if allow_push and self.next and self.next.op == g.OP_PUSH else g.OP_PUSHI
        return self.take(op, g.T_INT16, operand=number).inst

    def var(self, op, scope, form, type2=0, expected=None):
        ins = self.take(op, self.g.T_VAR, type2, scope)
        if ins.var_type() != form or ins.var_index() >= len(self.fn.dw.vars):
            raise Unsupported
        if expected is not None and expected != ins.var_index():
            raise Unsupported
        return ins.var_index()

    def branch(self, op, target=None):
        ins = self.next
        if ins is None or ins.op != op or ins.word & 0x800000:
            raise Unsupported
        dest = ins.target()
        if target is not None and dest != target:
            raise Unsupported
        self.pos = ins.next
        return dest


def shifted_arrays(g, reader):
    limit = reader.integer()
    if not 1 <= limit < 32000:
        raise Unsupported
    local = reader.var(g.OP_POP, g.LOCAL, g.VT_NORMAL, g.T_INT32)
    if reader.fn.dw.vars[local]['instanceType'] != g.LOCAL:
        raise Unsupported
    head = reader.pos
    reader.var(g.OP_PUSHLOC, g.LOCAL, g.VT_NORMAL, expected=local)
    reader.integer(0)
    reader.take(g.OP_CMP, g.T_INT32, g.T_VAR, 0x600)  # >
    tail = reader.branch(g.OP_BF)
    arrays = {}
    while reader.next and reader.next.op == g.OP_PUSHI:
        reader.integer(g.SELF)
        reader.var(g.OP_PUSHLOC, g.LOCAL, g.VT_NORMAL, expected=local)
        reader.integer(1)
        reader.take(g.OP_SUB, g.T_INT32, g.T_VAR)
        reader.take(g.OP_CONV, g.T_VAR, g.T_INT32)
        src = reader.var(g.OP_PUSH, 0, g.VT_ARRAY)
        reader.integer(g.SELF)
        reader.var(g.OP_PUSHLOC, g.LOCAL, g.VT_NORMAL, expected=local)
        reader.take(g.OP_CONV, g.T_VAR, g.T_INT32)
        reader.var(g.OP_POP, 0, g.VT_ARRAY, g.T_VAR, src)
        var = reader.fn.dw.vars[src]
        if var['instanceType'] != g.SELF or var['varID'] < 0 or var['varID'] in arrays.values():
            raise Unsupported
        arrays[src] = var['varID']
    reader.var(g.OP_PUSH, g.LOCAL, g.VT_NORMAL, expected=local)
    reader.integer(1, allow_push=True)
    reader.take(g.OP_SUB, g.T_INT32, g.T_VAR)
    reader.var(g.OP_POP, g.LOCAL, g.VT_NORMAL, g.T_VAR, local)
    reader.branch(g.OP_B, head)
    if reader.pos != tail or not arrays:
        raise Unsupported
    return limit, arrays


# The declared argument counts are part of each builtin's contract. By source
# audit these calls, including their renderer callbacks, touch no GML variables.
DRAW_CALLS = {'draw_set_color': 1, 'draw_line_width': 5}


def draw_tail(g, reader, limit, arrays):
    cells = {var: f'cells_{i}' for i, var in enumerate(arrays)}
    stack, body, calls = [], [], {}
    while reader.next:
        op = reader.next.op
        if op == g.OP_PUSHI:
            value = reader.integer()
            if value == g.SELF and reader.next and reader.next.op == g.OP_PUSHI:
                cell = reader.integer()
                if not 0 <= cell <= limit:
                    raise Unsupported
                write = reader.next and reader.next.op == g.OP_POP
                index = reader.var(g.OP_POP if write else g.OP_PUSH, 0, g.VT_ARRAY, g.T_VAR if write else 0)
                if index not in cells:
                    raise Unsupported
                expr = ('cell', f'&{cells[index]}[{cell}]')
                if write:
                    if len(stack) != 1:
                        raise Unsupported
                    body.append(assign(expr[1], stack.pop()))
                else:
                    stack.append(expr)
            else:
                reader.take(g.OP_CONV, g.T_INT32, g.T_VAR)
                stack.append(('int32', str(value)))
        elif op in (g.OP_PUSH, g.OP_PUSHBLTN):
            index = reader.var(op, g.SELF, g.VT_NORMAL)
            var = reader.fn.dw.vars[index]
            field = g.SELF_FIELDS.get(var['name'])
            if var['varID'] != g.VARIABLE_BUILTIN or field is None:
                raise Unsupported
            stack.append(('real', f'(GMLReal) self->{field}'))
        elif op == g.OP_CALL:
            ins = reader.take(g.OP_CALL, g.T_INT32, operand=None)
            count = len(stack)
            if ins.extra >= len(reader.fn.dw.funcs):
                raise Unsupported
            name = reader.fn.dw.funcs[ins.extra]['name']
            if count != ins.inst or DRAW_CALLS.get(name) != count or g.builtin_audit().get(name, False) is not None:
                raise Unsupported
            reader.take(g.OP_POPZ, g.T_VAR)
            calls[ins.extra] = name
            body.extend(assign(f'&args[{i}]', value) for i, value in enumerate(reversed(stack)))
            body.append(f'arrayShiftCall(ctx, call_{ins.extra}, args, {count});')
            stack.clear()
        elif op == g.OP_EXIT:
            reader.take(g.OP_EXIT, g.T_VAR)
            break
        else:
            raise Unsupported
    if stack or reader.pos != len(reader.fn.blob):
        raise Unsupported
    return calls, body


def assign(dst, value):
    kind, expr = value
    if kind == 'cell':
        return f'vmWeakCopyInto({dst}, {expr});'
    rvtype = 'RVALUE_INT32' if kind == 'int32' else 'RVALUE_REAL'
    return f'*({dst}) = (RValue) {{ .{kind} = {expr}, .type = {rvtype}, .gmlStackType = GML_TYPE_VARIABLE }};'


def generate(g, fn, k):
    if fn.dw.wad != 16 or fn.entry['offset'] != 0 or fn.stubs:
        return None
    reader = Reader(g, fn)
    try:
        limit, arrays = shifted_arrays(g, reader)
        calls, body = draw_tail(g, reader, limit, arrays)
    except Unsupported:
        return None
    count = len(arrays)
    out = [f'RValue aotf_{k}(VMContext* ctx);', f'RValue aotsh_{k}(VMContext* ctx);',
           f'RValue aotsh_{k}(VMContext* ctx) {{',
           '#if !defined(CTRPORT_AOT_STRESS) && !defined(ENABLE_VM_GML_PROFILER)',
           '    Instance* self = ctx->currentInstance;',
           '    if (self == nullptr || self->objectIndex == STRUCT_OBJECT_INDEX) goto generic;']
    for index, name in calls.items():
        out += [f'    static ArrayShiftBinding binding_{index};',
                f'    BuiltinFunc call_{index} = arrayShiftBuiltin(ctx, &binding_{index}, {index}, {g.c_string(name)});',
                f'    if (call_{index} == nullptr) goto generic;']
    for i, var_id in enumerate(arrays.values()):
        out += [f'    RValue* slot_{i} = IntRValueHashMap_findSlot(&self->selfVars, {var_id});',
                f'    GMLArray* arr_{i} = arrayShiftWritable(slot_{i}, {limit + 1});',
                f'    if (arr_{i} == nullptr) goto generic;']
        out += [f'    if (arr_{i} == arr_{j}) goto generic;' for j in range(i)]
        out.append(f'    RValue* cells_{i} = arr_{i}->legacy.rows[0].data;')
    for i in range(count):
        out.append(f'    if (!arrayShiftPlain(cells_{i}, {limit + 1})) goto generic;')
    for i in range(count):
        out += [f'    if (arr_{i}->owner == nullptr) arr_{i}->owner = slot_{i};',
                f'    for (int32_t i = {limit}; i > 0; i--) vmWeakCopyInto(&cells_{i}[i], &cells_{i}[i - 1]);']
    if calls:
        out.append(f'    RValue args[{max(DRAW_CALLS[name] for name in calls.values())}];')
    out += ['    ' + line for line in body]
    out += ['    return aotx_scriptFallthroughReturnValue(ctx);', 'generic:', '#endif',
            f'    return aotf_{k}(ctx);', '}']
    return '\n'.join(out)


HELPERS = '''
#if !defined(CTRPORT_AOT_STRESS) && !defined(ENABLE_VM_GML_PROFILER)
typedef struct {
    uint32_t epoch;
    VMContext* vm;
    BuiltinFunc builtin;
} ArrayShiftBinding;

static inline BuiltinFunc arrayShiftBuiltin(VMContext* ctx, ArrayShiftBinding* binding, uint32_t index,
                                            const char* name) {
    if (__builtin_expect(ctx->funcCallCache == nullptr || index >= ctx->funcCallCacheCount, 0)) return nullptr;
    if (__builtin_expect(binding->epoch != aotEpoch || binding->vm != ctx, 0)) {
        binding->builtin = VM_findBuiltin(ctx, name);
        binding->epoch = aotEpoch;
        binding->vm = ctx;
    }
    BuiltinFunc call = (BuiltinFunc)ctx->funcCallCache[index].builtin;
    return call == binding->builtin ? call : nullptr;
}

static inline GMLArray* arrayShiftWritable(RValue* slot, int32_t length) {
    GMLArray* arr = slot != nullptr && slot->type == RVALUE_ARRAY ? slot->array : nullptr;
    if (arr == nullptr || arr->type != GML_LEGACY_ARRAY || arr->legacy.rowCount == 0 ||
        arr->legacy.rows[0].length < length || (arr->refCount > 1 && arr->owner != slot)) return nullptr;
    return arr;
}

static inline bool arrayShiftPlain(RValue* cells, int32_t length) {
    for (int32_t i = 0; i < length; i++) {
        if (!vmIsPlainNumber(cells[i].type) || cells[i].ownsReference) return false;
    }
    return true;
}

static NOINLINE void arrayShiftCall(VMContext* ctx, BuiltinFunc call, RValue* args, int32_t count) {
    RValue result = call(ctx, args, count);
    if (result.ownsReference) aotFreeCopy(&result);
}
#endif
'''
