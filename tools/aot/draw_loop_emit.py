"""C emission for a WAD16 Draw loop with verified string slices."""
import struct

import gmlaot as g
from draw_loop import QUERY_TYPES, Unsupported, Value, cull_guard, draw_loop, forwarding_call, require, value


def children(node):
    return [x for x in node.operands if isinstance(x, Value)]


class Expressions:
    """Evaluate each expression once within its dominating C scope."""

    def __init__(self, plan, lines, literals):
        self.plan = plan
        self.lines = lines
        self.literals = literals
        self.cache = {}
        self.indent = '    '
        self.serial = 0
        self.guarded = set()
        self.can_decline = True

    def line(self, code):
        self.lines.append(self.indent + code)

    def number(self, node):
        op, args = node.op, node.operands
        if op == 'int':
            return str(args[0])
        if op == 'real':
            require(args[0].op == 'int')
            return f'(GMLReal){args[0].operands[0]}'
        if op == 'arg':
            require(self.plan.args.get(args[0]) == 'n')
            return f'rdNumber(arg{args[0]})'
        if op == 'builtin':
            require(args == ('application_surface',))
            return '(GMLReal)runner->applicationSurfaceId'
        if op == 'index':
            require(node == value('index', 'view_wview', value('int32', value('builtin', 'view_current'))))
            return '(GMLReal)camera->viewWidth'
        if op == 'carried':
            return f'carry{args[0]}'
        if node in self.cache:
            return self.cache[node]
        if op == 'query':
            index, arg = args
            name = self.plan.builtins[index]
            require(name in QUERY_TYPES)
            expr = f'rdQuery(ctx, {index}, {self.box(arg, QUERY_TYPES[name])})'
        else:
            require(op in ('*', '/', '+', '-'))
            # VM add/sub/mul wraps two int32s. Admit only arithmetic that
            # necessarily has a real operand; Div always returns a real.
            require(op == '/' or any(self.real(x) for x in args))
            a, b = (self.number(x) for x in args)
            if op == '/' and args[1] not in self.guarded:
                denominator = args[1]
                if denominator.op == 'real':
                    denominator, = denominator.operands
                if denominator.op == 'int':
                    require(denominator.operands[0] != 0)
                else:
                    require(self.can_decline and not depends_on_piece(denominator))
                    self.line(f'if ({b} == 0) return aotx_executeLoop(ctx);')
                    self.guarded.add(args[1])
            expr = f'{a} {op} {b}'
        local = f'number{self.serial}'
        self.serial += 1
        self.line(f'GMLReal {local} = {expr};')
        if op != 'query':
            self.line(f'RD_ROUND_BARRIER({local});')
        self.cache[node] = local
        return local

    def real(self, node):
        if node.op == 'carried':
            return self.real(self.plan.initial[node.operands[0]])
        return node.op in ('real', 'query', '/', '+', '-', '*', 'builtin', 'index')

    def string(self, node):
        if node.op == 'string':
            data, = node.operands
            return self.literals.setdefault(data, f'rdLiteral{len(self.literals)}')
        if node.op == 'arg':
            require(self.plan.args.get(node.operands[0]) == 's')
            return f'arg{node.operands[0]}->string'
        require(node.op in ('input_text', 'prefix'))
        return 'remaining' if node.op == 'input_text' else 'piece'

    def box(self, node, kind):
        if node.op == 'arg':
            index, = node.operands
            require(self.plan.args.get(index) == kind)
            return f'*arg{index}'
        if kind == 's':
            return f'rdString({self.string(node)})'
        if node.op == 'int':
            return f'rdInt({node.operands[0]})'
        return f'rdReal({self.number(node)})'

    def draw(self, node):
        index, *args = node.operands
        kinds = 'nnsnnn'
        require(len(args) == len(kinds))
        guard = cull_guard(node, self.plan.builtins)
        outer = dict(self.cache)
        if guard:
            conditions = [f'rdSmall((float)({self.number(guard.anchor)}), 20)']
            if guard.divisor is not None:
                conditions.append(f'{self.number(guard.divisor)} == (GMLReal)1')
            conditions.append(f'rdOutside(runner->renderer, {self.string(guard.text)}, '
                              f'{self.number(guard.y)}, {self.number(guard.yscale)})')
            self.line('if (!(' + ' && '.join(conditions) + ')) {')
            self.indent += '    '
        boxed = [self.box(v, kind) for v, kind in zip(args, kinds)]
        self.line('RValue drawArgs[] = {' + ', '.join(boxed) + '};')
        self.line(f'((BuiltinFunc)ctx->funcCallCache[{index}].builtin)(ctx, drawArgs, 6);')
        if guard:
            self.indent = self.indent[:-4]
            self.line('}')
        self.cache = outer


def emit(plan, forwarding):
    """Both entry adapters share the same loop. A decline interprets the original entry."""
    lines, literals = [], {}
    ex = Expressions(plan, lines, literals)
    positions = sorted(plan.args)
    require(positions == list(range(plan.minimum)))
    parameters = ', '.join(f'const RValue* arg{i}' for i in positions)
    lines.append(f'static RD_BODY RValue rdLoop(VMContext* ctx, {parameters}) {{')
    ex.line('Runner* runner = ctx->runner;')
    guards = ['runner == NULL']
    for i in positions:
        guards.append(f'!vmIsPlainNumber(arg{i}->type)' if plan.args[i] == 'n' else
                      f'(arg{i}->type != RVALUE_STRING || arg{i}->string == NULL)')
    ex.line('if (' + ' || '.join(guards) + ') return aotx_executeLoop(ctx);')
    text = ex.string(plan.text_arg)
    delimiter, = plan.delimiter
    ex.line(f'const char* remaining = {text};')
    ex.line(f'const char* end = strchr(remaining, {delimiter});')
    ex.line(f'if (end && !rdSliceable(remaining, {delimiter})) return aotx_executeLoop(ctx);')
    ex.line('GMLCamera* camera = Runner_getCameraForView(runner, runner->viewCurrent);')
    ex.line('if (camera == NULL || camera->viewWidth == 0) return aotx_executeLoop(ctx);')
    ex.guarded.add(value('index', 'view_wview', value('int32', value('builtin', 'view_current'))))
    for slot, initial in plan.initial.items():
        require(ex.real(initial) and ex.real(plan.update[slot]))
        ex.line(f'GMLReal carry{slot} = {ex.number(initial)};')
    # Values needed only after a delimiter (e.g. a line advance) are computed
    # once, guarded by the first search. Keep the tail-only path free of them.
    def hoist(node):
        if node in ex.cache:
            return
        if depends_on_piece(node):
            for child in children(node):
                hoist(child)
            return
        if node.op not in ('+', '-', '/', '*', 'query'):
            return
        ex.line(f'GMLReal invariant{ex.serial} = 0;')
        local = f'invariant{ex.serial}'
        ex.line('if (end != NULL) {')
        ex.indent += '    '
        outer = dict(ex.cache)
        ex.line(f'{local} = {ex.number(node)};')
        ex.indent = ex.indent[:-4]
        ex.line('}')
        ex.cache = outer
        ex.cache[node] = local

    ex.can_decline = False
    for update in plan.update.values():
        hoist(update)
    outer = dict(ex.cache)
    ex.line('char piece[RD_PIECE_CAPACITY];')
    ex.line('while (end != NULL) {')
    ex.indent += '    '
    ex.line('size_t size = (size_t)(end - remaining) + 1;')
    ex.line('memcpy(piece, remaining, size);')
    ex.line("piece[size] = '\\0';")
    ex.draw(plan.prefix)
    next_values = {s: ex.number(v) for s, v in plan.update.items()}
    for slot, val in next_values.items():
        ex.line(f'GMLReal next{slot} = {val};')
    for slot in next_values:
        ex.line(f'carry{slot} = next{slot};')
    ex.line('remaining = end + 1;')
    ex.line(f'end = strchr(remaining, {delimiter});')
    ex.indent = ex.indent[:-4]
    ex.line('}')
    ex.cache = outer
    ex.draw(plan.tail)
    ex.line('return aotx_scriptFallthroughReturnValue(ctx);')
    lines.append('}')
    _, actuals, minimum = forwarding
    require(len(actuals) == plan.minimum)
    for entry, args, argc in [('rdForward', actuals, minimum),
                              ('rdDirect', tuple(value('arg', i) for i in positions), plan.minimum)]:
        lines.append(f'static RD_BODY RValue {entry}(VMContext* ctx) {{')
        ex.line(f'if (ctx->scriptArgs == NULL || ctx->scriptArgCount < {argc}) return aotx_executeLoop(ctx);')
        constants = {}
        pointers = []
        for arg in args:
            if arg.op == 'int':
                if arg not in constants:
                    constants[arg] = f'constant{len(constants)}'
                    ex.line(f'const RValue {constants[arg]} = rdInt({arg.operands[0]});')
                pointers.append('&'+constants[arg])
            else:
                require(arg.op == 'arg')
                pointers.append(f'&ctx->scriptArgs[{arg.operands[0]}]')
        ex.line('return rdLoop(ctx, ' + ', '.join(pointers) + ');')
        lines.append('}')
    declarations = [f'static const char {name}[] RD_LITERAL = {{' + ', '.join(str(x) for x in data+b'\0') + '};'
                    for data, name in literals.items()]
    return '\n'.join(declarations + lines) + '\n'


def depends_on_piece(node):
    return node.op in ('carried', 'prefix', 'input_text') or any(depends_on_piece(x) for x in children(node))


def generate(dw, root):
    """Select a root by name, then follow its references in this player's file."""
    def function(name):
        entries = [e for e in dw.code if e and e['name'] == name]
        require(len(entries) == 1)
        entry, = entries
        require(entry['offset'] == 0)
        return g.Function(dw, entry, bytes(dw.data[entry['abs']:entry['abs']+entry['length']]))

    wrapper = function(root)
    forwarding = forwarding_call(wrapper)
    index = forwarding[0]
    callee_name = dw.funcs[index]['name']
    names = [n for n in (callee_name, 'gml_Script_'+callee_name) if n in dw.code_by_name]
    require(len(names) == 1)
    direct = function(names[0])
    plan = draw_loop(direct)
    body = emit(plan, forwarding)
    entries = [(wrapper, 0xffff), (direct, index)]
    for ref, (name, digest) in sorted(plan.scripts.items()):
        target = function(name)
        require(g.fnv1a64(target.blob) == digest)
        entries.append((target, ref))

    # Combine immutable CODE bytes, entry names, referenced STRG, VARI and
    # FUNC definitions into one digest. The C validator walks the same order.
    raw, variables, strings = bytearray(), set(), set()
    definitions = []
    for fn, ref in entries:
        entry = fn.entry
        require(entry['index'] < 65535 and (ref < 65535 or fn is wrapper))
        definitions.append(f"    {{{entry['index']}, {ref}, {len(fn.blob)}}},")
        raw.extend(entry['name'].encode()+b'\0'+fn.blob)
        for ins in fn.instrs.values():
            if ins.op in (g.OP_PUSHBLTN, g.OP_PUSHLOC, g.OP_POP) or (ins.op == g.OP_PUSH and ins.t1 == g.T_VAR):
                variables.add(ins.var_index())
            if ins.word == 0xc0060000:
                strings.add(ins.extra)

    indices = []
    for name, ids in [('Variables', variables), ('Strings', strings), ('Builtins', plan.builtins)]:
        ids = sorted(ids)
        require(ids and max(ids) < 65535)
        indices.append(f'static const uint16_t rd{name}[] RD_META = {{' + ', '.join(map(str, ids)) + '};')
        for i in ids:
            if name == 'Variables':
                var = dw.vars[i]
                raw.extend(struct.pack('<ii', var['instanceType'], var['varID']) + var['name'].encode()+b'\0')
            elif name == 'Strings':
                raw.extend(dw.strg(i)+b'\0')
            else:
                raw.extend(dw.funcs[i]['name'].encode()+b'\0')
    for _, ref in entries[1:]:
        raw.extend(dw.funcs[ref]['name'].encode()+b'\0')
    targets = [f"    {{{fn.entry['index']}, {native}}},"
               for fn, native in ((wrapper, 'rdForward'), (direct, 'rdDirect'))]
    return '\n'.join(['#define RD_GENERATED 1', 'static const RdEntry rdEntries[] RD_META = {',
                      *definitions, '};', *indices, f'#define RD_DIGEST UINT64_C(0x{g.fnv1a64(raw):016x})',
                      body, 'static const RdTarget rdTargets[] RD_META = {', *targets, '};', ''])


def discover(dw):
    """Find calls to a verified loop. Fast byte filters only nominate candidates."""
    def code(entry):
        return bytes(dw.data[entry['abs']:entry['abs']+entry['length']])

    scripts = [e for e in dw.code if e and e['offset'] == 0 and e['name'].startswith('gml_Script_')]
    draws = [struct.pack('<II', 0xd9020006, i) for i, f in enumerate(dw.funcs)
             if f['name'] == 'draw_text_transformed']
    searches = [struct.pack('<II', 0xd9020002, i) for i, f in enumerate(dw.funcs) if f['name'] == 'string_pos']
    targets = {}
    for entry in scripts:
        blob = code(entry)
        if any(d in blob for d in draws) and any(s in blob for s in searches):
            targets[entry['name'].removeprefix('gml_Script_')] = entry
    func_ids = {i for i, f in enumerate(dw.funcs) if f['name'].removeprefix('gml_Script_') in targets}
    found = []
    for entry in scripts:
        blob = code(entry)
        # A forwarding wrapper ends with Call, Popz and optionally Exit.
        tail = len(blob) - (16 if blob.endswith(struct.pack('<I', 0x9d000000)) else 12)
        if tail < 0:
            continue
        op, index, discard = struct.unpack_from('<III', blob, tail)
        if op >> 16 != 0xd902 or index not in func_ids or discard != 0x9e050000:
            continue
        try:
            found.append(generate(dw, entry['name']))
        except Unsupported:
            continue
    require(len(found) == 1)
    return found[0]
