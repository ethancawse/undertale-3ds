"""Prove bounded WAD16 array traversals before specializing their text lookups.

Evaluate the small integer control flow at build time. Keep array reads, calls
and observable stores symbolic. Both outcomes of an invariant comparison must
finish, and every observed lookup must feed a distinct output cell in order.
"""
from collections import Counter
from dataclasses import dataclass, field, replace
import struct

import gmlaot as g
from draw_loop import Unsupported, require


@dataclass(frozen=True)
class Term:
    kind: str
    args: tuple


def term(kind, *args):
    return Term(kind, args)


def payload(t):
    return t.args[0] if t.kind == 'weak' else t


@dataclass
class Trace:
    arrays: list = field(default_factory=list)
    reads: list = field(default_factory=list)
    conversions: list = field(default_factory=list)
    lookups: list = field(default_factory=list)
    fields: dict = field(default_factory=dict)
    scripts: dict = field(default_factory=dict)
    condition: object = None
    steps: int = 0


def slot(fn, ins, form, scope):
    index = ins.var_index()
    require(ins.var_type() == form and index < len(fn.dw.vars))
    var = fn.dw.vars[index]
    require(var['instanceType'] == scope and var['varID'] >= 0)
    return var['varID']


def interpret(fn, trace, choice, resolve, verified, depth=0):
    """Inline effect-only calls with fresh locals and the same instance fields."""
    require(fn.dw.wad == 16 and not fn.entry['offset'] and not fn.stubs and depth <= 2)
    stack, locals_ = [], {}
    pc = 0
    while pc != len(fn.blob):
        require(pc in fn.instrs and trace.steps < 2048)
        trace.steps += 1
        ins = fn.instrs[pc]
        word, pc = ins.word, ins.next
        if word >> 16 in (0x840f, 0xc00f):
            stack.append(term('int', ins.inst))
        elif word == 0xc0060000:
            data = fn.dw.strg(ins.extra)
            require(data is not None and b'\0' not in data)
            stack.append(term('literal', ins.extra))
        elif word in (0xc005ffff, 0xc005fff9, 0xc105fff9, 0xc205fffb):
            key = slot(fn, ins, g.VT_NORMAL, ins.inst)
            if ins.inst == g.GLOBAL:
                stack.append(term('global', key))
            else:
                source = locals_ if ins.inst == g.LOCAL else trace.fields
                require(key in source)
                stack.append(term('weak', payload(source[key])))
        elif word in (0x4525fff9, 0x4525ffff, 0x4555fff9, 0x4555ffff):
            key = slot(fn, ins, g.VT_NORMAL, ins.inst)
            require(stack)
            rhs = stack.pop()
            if ins.t2 == g.T_INT32:
                require(rhs.kind == 'int')
                rhs = term('real', *rhs.args)
            if ins.inst == g.SELF:
                require(payload(rhs).kind in ('real', 'sum', 'element'))
            (locals_ if ins.inst == g.LOCAL else trace.fields)[key] = rhs
        elif word == 0x07250000:
            require(stack and payload(stack[-1]).kind in ('int', 'real', 'sum'))
            stack.append(term('int', *payload(stack.pop()).args))
        elif word in (0xc0050000, 0x45550000):
            key = slot(fn, ins, g.VT_ARRAY, g.GLOBAL)
            require(len(stack) >= 2)
            index = stack.pop()
            require(index.kind == 'int' and stack.pop() == term('int', g.GLOBAL))
            if word == 0xc0050000:
                element = term('element', key, *index.args)
                trace.reads.append(element)
                stack.append(element)
            else:
                require(stack)
                trace.arrays.append((key, index.args[0], stack.pop()))
        elif word in (0x0c520000, 0x15520100, 0x15520300, 0x0c650000):
            require(len(stack) >= 2)
            right, left = payload(stack.pop()), payload(stack.pop())
            if word == 0x0c650000:
                require(left.kind == 'literal' and right.kind == 'digits')
                result = term('key', left.args[0], *right.args)
            elif word == 0x15520300 and left.kind == 'global' and right.kind == 'int':
                predicate = (left.args[0], right.args[0])
                require(trace.condition in (None, predicate))
                trace.condition = predicate
                result = term('bool', choice)
            else:
                require(left.kind in ('real', 'sum') and right.kind == 'int')
                a, b = left.args[0], right.args[0]
                if word == 0x0c520000:
                    require(abs(a + b) < 1 << 20)
                    result = term('sum', a + b)
                else:
                    result = term('bool', a < b if word == 0x15520100 else a == b)
            stack.append(result)
        elif ins.op in (g.OP_BT, g.OP_BF, g.OP_B):
            require(not word & 0x800000)
            if ins.op == g.OP_B:
                pc = ins.target()
            else:
                require(stack and stack[-1].kind == 'bool')
                if stack.pop().args[0] == (ins.op == g.OP_BT):
                    pc = ins.target()
        elif ins.op == g.OP_CALL:
            require(word >> 16 == 0xd902 and ins.extra < len(fn.dw.funcs))
            func = ins.extra
            if ins.inst == 1 and fn.dw.funcs[func]['name'] == 'string':
                require(stack and payload(stack[-1]).kind == 'element')
                element = payload(stack.pop())
                trace.conversions.append((func, element))
                stack.append(term('digits', func, element))
            else:
                child = resolve(func)
                trace.scripts[func] = child.entry['index']
                if child.entry['index'] in verified:
                    require(ins.inst == 1 and stack and stack[-1].kind == 'key')
                    lookup = term('lookup', func, *stack.pop().args)
                    trace.lookups.append(lookup)
                    stack.append(lookup)
                else:
                    require(ins.inst == 0)
                    interpret(child, trace, choice, resolve, verified, depth+1)
                    stack.append(term('unused'))
        elif word == 0x9e050000:
            require(stack and stack.pop() == term('unused'))
        elif word == 0x9d000000:
            break
        else:
            raise Unsupported('unhandled array traversal operation')
    require(not stack)


@dataclass(frozen=True)
class MapArm:
    source: int
    destination: int
    count: int
    prefix: int
    convert: int
    lookup: int
    copies: bool
    fields: tuple


def map_arm(trace):
    """Fold the observed independent cell assignments into one dense traversal."""
    n = len(trace.arrays)
    require(0 < n <= 32 and len(trace.reads) == len(trace.conversions) == len(trace.lookups) == n)
    dst, _, first = trace.arrays[0]
    result = payload(first)
    require(result.kind == 'lookup')
    lookup, prefix, convert, element = result.args
    src = element.args[0]
    require(src != dst)
    copied = first.kind == 'weak'
    for i, (array, index, rhs) in enumerate(trace.arrays):
        cell = term('element', src, i)
        expected = term('lookup', lookup, prefix, convert, cell)
        require((array, index, payload(rhs), rhs.kind == 'weak') == (dst, i, expected, copied))
        require((trace.reads[i], trace.conversions[i], trace.lookups[i]) == (cell, (convert, cell), expected))
    fields = []
    for key, rhs in trace.fields.items():
        if rhs.kind == 'sum':
            fields.append((key, 'real', rhs.args[0]))
        else:
            source = payload(rhs)
            require(source.kind == 'element' and source.args[0] == src and 0 <= source.args[1] < n)
            fields.append((key, 'element', source.args[1]))
    return MapArm(src, dst, n, prefix, convert, lookup, copied, tuple(fields))


def analyze(fn, resolve, verified):
    paths = []
    for choice in (False, True):
        trace = Trace()
        interpret(fn, trace, choice, resolve, verified)
        arm = map_arm(trace)
        paths.append((trace, arm))
        if trace.condition is None:
            break
    trace, arm = paths[0]
    alternate = arm.prefix
    if len(paths) == 2:
        other, selected = paths[1]
        require(trace.condition == other.condition and trace.scripts == other.scripts)
        require(replace(selected, prefix=arm.prefix) == arm)
        alternate = selected.prefix
    return arm, trace.condition, alternate, trace.scripts

def discover(dw):
    """Nominate bounded scripts by their array load and backward branch."""
    verified = getattr(dw, 'verified_lookups', {})
    if not verified:
        return []
    scripts = [e for e in dw.code if e and e['name'].startswith('gml_Script_') and not e['offset']]
    names = Counter(e['name'] for e in dw.code if e)
    functions = {}

    def function(entry):
        key = entry['index']
        if key not in functions:
            begin = entry['abs']
            functions[key] = g.Function(dw, entry, bytes(dw.data[begin:begin + entry['length']]))
        return functions[key]

    def resolve(index):
        name = dw.funcs[index]['name']
        possible = [n for n in (name, 'gml_Script_' + name) if names[n]]
        require(len(possible) == 1 and names[possible[0]] == 1)
        return function(dw.code_by_name[possible[0]])

    found = []
    read = struct.pack('<I', 0xc0050000)
    for entry in scripts:
        begin, size = entry['abs'], entry['length']
        if size < 4 or size > 2048 or names[entry['name']] != 1:
            continue
        if dw.data[begin+size-1] != g.OP_B or dw.data.find(read, begin, begin+size) < 0:
            continue
        try:
            fn = function(entry)
            arm, condition, alternate, bindings = analyze(fn, resolve, verified)
            getter = resolve(arm.lookup)
            args = verified[getter.entry['index']]
            arg, mapping, language, exception, find = args
            require(dw.vars[arg]['name'] == 'argument' and dw.vars[arg]['varID'] == g.VARIABLE_BUILTIN)
            require(all(dw.vars[i]['instanceType'] == g.GLOBAL and dw.vars[i]['varID'] >= 0
                        for i in (mapping, language)))
            require(dw.funcs[find]['name'] == 'ds_map_find_value')
            # The verified lookup compares a substring against a string literal.
            # Recover that literal from its call result's equality test.
            markers = set()
            instructions = sorted(getter.instrs.values(), key=lambda i: i.addr)
            for call, literal, cmp in zip(instructions, instructions[1:], instructions[2:]):
                if (call.word == 0xd9020003 and dw.funcs[call.extra]['name'] == 'string_copy'
                        and literal.word == 0xc0060000 and cmp.word == 0x15560300):
                    markers.add(literal.extra)
            require(len(markers) == 1)
            marker, = markers
            delimiter = dw.strg(marker)
            require(delimiter and len(delimiter) == 2 and all(0 < c < 128 for c in delimiter))
            require(all(0 <= len(dw.strg(i)) <= 128 for i in (arm.prefix, alternate)))
            if condition:
                require(condition[0] != arm.destination)
            refs = [fn] + [function(dw.code[k]) for k in bindings.values()]
            found.append((fn, arm, condition, alternate, bindings, refs, args, marker))
        except (g.Reject, Unsupported):
            continue
    return found


def emit(dw, maps):
    """Emit the operands, final self stores and dependency checks for these roots."""
    entries, bindings, variables, literals, builtins = {}, {}, set(), set(), set()
    lines, targets = [], []
    for ordinal, (fn, arm, condition, alternate, calls, refs, args, marker) in enumerate(maps):
        bindings.update(calls)
        for ref in refs:
            entries[ref.entry['index']] = ref
            for ins in ref.instrs.values():
                if ins.op in (g.OP_PUSHBLTN, g.OP_PUSHLOC, g.OP_PUSHGLB, g.OP_POP) or (
                        ins.op == g.OP_PUSH and ins.t1 == g.T_VAR):
                    variables.add(ins.var_index())
                if ins.word == 0xc0060000:
                    literals.add(ins.extra)
                if ins.op == g.OP_CALL and ins.extra not in calls:
                    builtins.add(ins.extra)
        arg, mapping, lang, exception, find = args
        prefix = str(arm.prefix)
        body = [f'static AM_CODE RValue amEntry{ordinal}(VMContext* ctx) {{',
                '    if (!amReady(ctx)) return aotx_executeLoop(ctx);']
        if arm.fields:
            body.append('    if (!amInstance(ctx)) return aotx_executeLoop(ctx);')
            for key, _, _ in arm.fields:
                body.append(f'    if (!amField(ctx, {key})) return aotx_executeLoop(ctx);')
        if condition:
            var, test = condition
            body += [f'    int equal = amEquals(ctx, {var}, {test});',
                     '    if (equal < 0) return aotx_executeLoop(ctx);']
            prefix = f'equal ? {alternate} : {arm.prefix}'
        max_prefix = max(len(dw.strg(i)) for i in (arm.prefix, alternate))
        stack_type = 'GML_TYPE_STRING' if arm.copies else 'GML_TYPE_VARIABLE'
        body += [f'    char key[{max_prefix + 12}];', f'    char* texts[{arm.count}];',
                 f'    AmBatch batch = {{.count={arm.count}, .texts=texts, .key=key}};',
                 f'    if (!amArrays(ctx, &batch, {arm.source}, {arm.destination}) ||',
                 f'        !amLookup(ctx, &batch, {prefix}, {dw.vars[mapping]["varID"]}, '
                 f'{dw.vars[lang]["varID"]}, {exception}, {find}, {dw.strg(marker)[0]}, {dw.strg(marker)[1]}))',
                 '        return aotx_executeLoop(ctx);',
                 f'    amPublish(&batch, {stack_type});']
        for key, kind, index in arm.fields:
            if kind == 'real':
                body.append(f'    amStore(ctx, {key}, (RValue){{.real={index}, .type=RVALUE_REAL, .gmlStackType=GML_TYPE_VARIABLE}});')
            else:
                body.append(f'    amStore(ctx, {key}, amWeak(&batch.input[{index}]));')
        body += ['    return aotx_scriptFallthroughReturnValue(ctx);', '}']
        lines.extend(body)
        targets.append(f'    {{{fn.entry["index"]}, amEntry{ordinal}}},')

    raw, metadata = bytearray(), ['#define AM_GENERATED 1', '#ifndef AM_DECLARE_ONLY']
    metadata.append('static const AmCode amCodes[] AM_META = {')
    for k, fn in sorted(entries.items()):
        raw.extend(fn.entry['name'].encode() + b'\0' + fn.blob)
        metadata.append(f'    {{{k}, {len(fn.blob)}}},')
    metadata.append('};')
    for name, ids in [('Vars', variables), ('Literals', literals), ('Builtins', builtins)]:
        width = 'uint16_t' if max(ids) < 65536 else 'uint32_t'
        metadata.append(f'static const {width} am{name}[] AM_META = {{' + ', '.join(map(str, sorted(ids))) + '};')
        for i in sorted(ids):
            if name == 'Vars':
                v = dw.vars[i]
                raw.extend(struct.pack('<ii', v['instanceType'], v['varID']) + v['name'].encode() + b'\0')
            elif name == 'Literals':
                raw.extend(dw.strg(i) + b'\0')
            else:
                raw.extend(dw.funcs[i]['name'].encode() + b'\0')
    metadata.append('static const AmCall amCalls[] AM_META = {')
    for i, code in sorted(bindings.items()):
        raw.extend(dw.funcs[i]['name'].encode() + b'\0')
        metadata.append(f'    {{{i}, {code}}},')
    metadata.extend(['};', f'#define AM_DIGEST UINT64_C(0x{g.fnv1a64(raw):016x})'])
    return '\n'.join([*metadata, *lines, 'static const AmTarget amTargets[] AM_META = {', *targets, '};', '#endif', ''])
