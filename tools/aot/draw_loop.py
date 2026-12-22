"""Read WAD16 draw-script blocks for specialization outside the primary AOT table.

Block inputs are VM locals. Values refer to their definition, so a later store
cannot change an earlier call's arguments. Keep every call in execution order,
including unused results. A consumer must account for their effects before it
can substitute or remove any call.
"""
from dataclasses import dataclass
import re

import gmlaot as g


class Unsupported(ValueError):
    """Leave this entry on its ordinary execution path."""


@dataclass(frozen=True)
class Value:
    op: str
    operands: tuple


def value(op, *operands):
    return Value(op, operands)


@dataclass
class Block:
    steps: list
    stores: dict
    terminator: str
    result: object
    successors: tuple


def require(condition):
    if not condition:
        raise Unsupported("unhandled instruction or operand")


def variable(fn, ins, form):
    require(ins.var_type() == form and ins.var_index() < len(fn.dw.vars))
    return fn.dw.vars[ins.var_index()]


def pushed(fn, ins, stack, stores):
    if ins.op == g.OP_PUSHI and ins.word >> 16 == 0x840f:
        return value('int', ins.inst)
    if ins.word == 0xc0060000:
        literal = fn.dw.strg(ins.extra)
        require(literal is not None and b'\0' not in literal)
        return value('string', literal)
    if ins.word in (0xc105fff9, 0xc005fff9):
        var = variable(fn, ins, g.VT_NORMAL)
        require(var['instanceType'] == g.LOCAL and var['varID'] >= 0)
        slot = var['varID']
        return stores.get(slot, value('local', slot))
    if ins.word == 0xc305ffff:
        var = variable(fn, ins, g.VT_NORMAL)
        require(var['varID'] == g.VARIABLE_BUILTIN or var['instanceType'] == g.BUILTIN)
        match = re.fullmatch(r'argument(\d|1[0-5])', var['name'])
        if match:
            return value('arg', int(match[1]))
        return value('builtin', var['name'])
    if ins.word == 0xc0050000:
        var = variable(fn, ins, g.VT_ARRAY)
        require(var['varID'] == g.VARIABLE_BUILTIN and len(stack) >= 2)
        index = stack.pop()
        require(stack.pop() == value('int', g.SELF))
        return value('index', var['name'], index)
    raise Unsupported("unsupported value source")


def read_block(fn, start, end):
    stack, steps, stores = [], [], {}
    pos = start
    while pos < end:
        ins = fn.instrs[pos]
        pos = ins.next
        op = ins.op
        if op in (g.OP_PUSH, g.OP_PUSHI, g.OP_PUSHBLTN, g.OP_PUSHLOC):
            stack.append(pushed(fn, ins, stack, stores))
        elif op == g.OP_POP and ins.word == 0x4555fff9:
            var = variable(fn, ins, g.VT_NORMAL)
            require(stack and var['instanceType'] == g.LOCAL and var['varID'] >= 0)
            stores[var['varID']] = stack.pop()
        elif op == g.OP_CONV:
            require(stack and ins.inst == 0)
            if (ins.t1, ins.t2) in ((g.T_INT32, g.T_VAR), (g.T_STRING, g.T_VAR)):
                continue  # the dynamic value stays the same
            require((ins.t1, ins.t2) in ((g.T_INT32, g.T_DOUBLE), (g.T_VAR, g.T_INT32)))
            stack.append(value('real' if ins.t2 == g.T_DOUBLE else 'int32', stack.pop()))
        elif op in (g.OP_MUL, g.OP_ADD, g.OP_DIV, g.OP_SUB, g.OP_CMP):
            require(len(stack) >= 2 and ins.t1 in (g.T_VAR, g.T_DOUBLE, g.T_INT32)
                    and ins.t2 in (g.T_VAR, g.T_DOUBLE, g.T_INT32))
            rhs, lhs = stack.pop(), stack.pop()
            if op == g.OP_CMP:
                require(ins.inst in (0x100, 0x200, 0x300, 0x400, 0x500, 0x600))
                stack.append(value('cmp', ins.inst >> 8, lhs, rhs))
            else:
                require(ins.inst == 0)
                require(op != g.OP_DIV or (ins.t1, ins.t2) != (g.T_INT32, g.T_INT32))
                symbol = {g.OP_MUL: '*', g.OP_ADD: '+', g.OP_DIV: '/', g.OP_SUB: '-'}[op]
                stack.append(value(symbol, lhs, rhs))
        elif op == g.OP_CALL:
            require(ins.word >> 16 == 0xd902 and 0 <= ins.inst <= len(stack)
                    and ins.extra < len(fn.dw.funcs))
            args = tuple(stack.pop() for _ in range(ins.inst))
            call = value('call', ins.addr, ins.extra, *args)
            stack.append(call)
        elif ins.word == 0x9e050000:
            require(stack)
            stack.pop()
        elif op in (g.OP_B, g.OP_BT, g.OP_BF):
            require(pos == end and not ins.word & 0x800000)
            if op == g.OP_B:
                require(not stack)
                return Block(steps, stores, 'next', None, (ins.target(),))
            require(len(stack) == 1)
            yes, no = (ins.target(), pos) if op == g.OP_BT else (pos, ins.target())
            return Block(steps, stores, 'branch', stack.pop(), (yes, no))
        elif ins.word in (0x9c050000, 0x9d000000):
            require(pos == end and len(stack) == int(op == g.OP_RET))
            return Block(steps, stores, 'return', stack.pop() if stack else None, ())
        else:
            raise Unsupported("unsupported operation")
        if op not in (g.OP_POP, g.OP_POPZ) and stack[-1] not in steps:
            steps.append(stack[-1])
    require(not stack)
    if end == len(fn.blob):
        return Block(steps, stores, 'return', None, ())
    return Block(steps, stores, 'next', None, (end,))


def blocks(fn):
    require(fn.dw.wad == 16 and not fn.stubs and fn.instrs)
    starts = {fn.entry['offset']}
    for ins in fn.instrs.values():
        if ins.op in (g.OP_B, g.OP_BT, g.OP_BF):
            starts.add(ins.target())
        if ins.op in (g.OP_B, g.OP_BT, g.OP_BF, g.OP_RET, g.OP_EXIT) and ins.next in fn.instrs:
            starts.add(ins.next)
    starts.discard(len(fn.blob))
    starts = sorted(starts)
    require(all(start in fn.instrs and fn.depth[start] == 0 for start in starts))
    graph = {}
    for start in starts:
        pos = start
        while True:
            ins = fn.instrs[pos]
            pos = ins.next
            if pos in starts or ins.op in (g.OP_B, g.OP_BT, g.OP_BF, g.OP_RET, g.OP_EXIT) or pos == len(fn.blob):
                break
            require(pos in fn.instrs)
        graph[start] = read_block(fn, start, pos)
    return graph


def forwarding_call(fn):
    """A discarded script call with only positional arguments and integer literals.

    Downstream lowering requires a verified callee and guards each value it
    consumes. Include argument reads even if an unused local captured one.
    """
    graph = blocks(fn)
    require(len(graph) == 1)
    block = graph[fn.entry['offset']]
    calls = [step for step in block.steps if step.op == 'call']
    require(block.terminator == 'return' and block.result is None and len(calls) == 1)
    call = calls[0]
    operands = call.operands[2:]
    require(all(v.op in ('arg', 'int') for v in operands))
    # Inspect all reads, including those that disappear through copies or Popz.
    minimum, initialized = 0, set()
    instructions = sorted(fn.instrs.values(), key=lambda ins: ins.addr)
    call_at = call.operands[0]
    tail = [ins.word for ins in instructions if ins.addr > call_at]
    require(tail in ([0x9e050000], [0x9e050000, 0x9d000000]))
    for ins in instructions:
        if ins.addr >= call_at:
            break
        if ins.op == g.OP_PUSHBLTN:
            arg = pushed(fn, ins, [], {})
            require(arg.op == 'arg')
            minimum = max(minimum, arg.operands[0] + 1)
        elif ins.word in (0xc105fff9, 0xc005fff9, 0x4555fff9):
            slot = variable(fn, ins, g.VT_NORMAL)['varID']
            if ins.op == g.OP_POP:
                initialized.add(slot)
            else:
                require(slot in initialized)
        else:
            require(ins.word >> 16 == 0x840f or ins.word == 0x07520000)
    return call.operands[1], operands, minimum


# These queries only read VM/renderer state for arguments of the marked types.
# Runtime admission must also verify their builtin bindings. A transformed draw
# is an effect even if the script discards its return value.
QUERY_TYPES = {'round': 'n', 'surface_get_width': 'n', 'string_width': 's',
               'string_height': 's'}


@dataclass
class LinePath:
    minimum_arguments: int
    arguments: dict
    builtins: dict
    absent: tuple
    draws: tuple


@dataclass(frozen=True)
class CullGuard:
    anchor: Value
    divisor: object
    text: Value
    y: Value
    yscale: Value


def cull_guard(draw, builtins):
    """Prove a per-draw whole-x guard from its live horizontal expression.

    A rounded offset has integral x. A subsequent division retains that proof
    only at unit scale. Keep the finite-anchor check of the view test and only
    accept an upright draw whose width measurement is of the very same text.
    The renderer must still prove an entire untouched line outside its view.
    """
    _, x, y, text, _, yscale, angle = draw.operands
    if angle != value('int', 0):
        return None
    divisor = None
    if x.op == '/':
        x, divisor = x.operands
    if x.op != 'query' or builtins[x.operands[0]] != 'round':
        return None
    offset = x.operands[1]
    if offset.op == '*' and divisor is not None and offset.operands[1] == divisor:
        offset = offset.operands[0]
    if offset.op != '-':
        return None
    anchor, width = offset.operands
    if anchor.op != 'arg':
        return None
    if width.op == '/':
        width, by = width.operands
        if by.op != 'real' or by.operands[0].op != 'int' or by.operands[0].operands[0] <= 0:
            return None
    if width.op == '*':
        width, scale = width.operands
        if scale != draw.operands[4]:
            return None
    if width.op == 'query' and builtins[width.operands[0]] == 'string_width' and width.operands[1] == text:
        return CullGuard(anchor, divisor, text, y, yscale)
    return None


def no_separator_path(fn):
    """Symbolically execute the path where constant string searches return zero.

    Keep a guard for each such substitution. Every argument type, coordinate,
    scale, string literal and called function is taken from the decoded code.
    Unknown effects anywhere on the selected path invalidate the specialization.
    """
    graph = blocks(fn)
    arguments, builtins, absent, draws = {}, {}, [], []
    locals_in, seen, read_args = {}, set(), set()

    def check(v, kind):
        if v.op == 'arg':
            index, = v.operands
            require(arguments.setdefault(index, kind) == kind)
        elif kind == 's':
            require(v.op == 'string')
        else:
            require(v.op in ('int', 'real', 'int32', 'builtin', 'index', '+', '-', '*', '/', 'query'))

    pc = fn.entry['offset']
    while pc != len(fn.blob):
        require(pc not in seen and pc in graph)
        seen.add(pc)
        block = graph[pc]
        resolved = {}

        def evaluate(node):
            if node in resolved:
                return resolved[node]
            op = node.op
            args = tuple(evaluate(x) if isinstance(x, Value) else x for x in node.operands)
            result = value(op, *args)
            if op == 'local':
                require(args[0] in locals_in)
                result = locals_in[args[0]]
            elif op == 'builtin':
                require(args[0] in ('application_surface', 'view_current'))
            elif op == 'index':
                require(args == ('view_wview', value('int32', value('builtin', 'view_current'))))
            elif op in ('*', '/', '-', '+', 'int32', 'real'):
                for operand in args:
                    check(operand, 'n')
                if op == 'int32':
                    require(args[0] == value('builtin', 'view_current'))
            elif op == 'cmp':
                kind, a, b = args
                require(a.op == b.op == 'int')
                x, y = a.operands[0], b.operands[0]
                result = value('int', int((x < y, x <= y, x == y, x != y, x >= y, x > y)[kind-1]))
            elif op == 'call':
                _, index, *operands = args
                name = fn.dw.funcs[index]['name']
                builtins[index] = name
                if name == 'string_pos':
                    require(len(operands) == 2 and operands[0].op == 'string' and operands[1].op == 'arg')
                    needle, = operands[0].operands
                    require(len(needle) == 1 and 0 < needle[0] < 128)
                    check(operands[1], 's')
                    absent.append((needle, operands[1]))
                    result = value('int', 0)
                else:
                    types = 'nnsnnn' if name == 'draw_text_transformed' else QUERY_TYPES.get(name)
                    require(types is not None and len(operands) == len(types))
                    for operand, kind in zip(operands, types):
                        check(operand, kind)
                    if name == 'draw_text_transformed':
                        draws.append(value('draw', index, *operands))
                        result = value('undefined')
                    else:
                        result = value('query', index, *operands)
            elif op == 'arg':
                read_args.add(args[0])
            else:
                require(op in ('int', 'string'))
            resolved[node] = result
            return result

        for step in block.steps:
            evaluate(step)
        next_locals = {slot: evaluate(expr) for slot, expr in block.stores.items()}
        condition = evaluate(block.result) if block.result is not None else None
        locals_in.update(next_locals)
        if block.terminator == 'return':
            require(condition is None)
            break
        if block.terminator == 'branch':
            require(condition.op == 'int')
            pc = block.successors[0 if condition.operands[0] else 1]
        else:
            pc, = block.successors
    require(absent and draws)
    return LinePath(max(read_args, default=-1) + 1, arguments, builtins, tuple(dict.fromkeys(absent)), tuple(draws))


@dataclass(frozen=True)
class Count:
    """constant + left*i + right*j. i and j independently range over nonnegative integers."""
    constant: int
    left: int = 0
    right: int = 0

    def combine(self, other, sign):
        result = Count(self.constant + sign*other.constant, self.left + sign*other.left,
                       self.right + sign*other.right)
        # With a preflight of at most 2**20 ASCII bytes all arithmetic used in
        # the substitution is exact even for binary32 VM numbers.
        require(abs(result.constant) <= 32768 and abs(result.left) + abs(result.right) <= 8)
        return result

    def compare_zero(self, comparison):
        lo = self.constant if min(self.left, self.right) >= 0 else float('-inf')
        hi = self.constant if max(self.left, self.right) <= 0 else float('inf')
        if hi < 0:
            order = -1
        elif lo > 0:
            order = 1
        elif hi == lo == 0:
            order = 0
        else:
            # An interval can touch zero and still decide a non-strict bound.
            if lo >= 0 and comparison in (1, 5):
                return comparison == 5
            if hi <= 0 and comparison in (2, 6):
                return comparison == 2
            raise Unsupported("input-dependent slice branch")
        return (order < 0, order <= 0, order == 0, order != 0, order >= 0, order > 0)[comparison - 1]


@dataclass
class SliceBindings:
    # Require each script target and body, and each canonical builtin, at bind time.
    scripts: dict
    builtins: dict


def slice_result(fn, args, text_length, bindings, active):
    """Evaluate reachable slice helper code with symbolic integer bounds."""
    graph = blocks(fn)
    pc = fn.entry['offset']
    seen, slots = set(), {}
    while pc in graph and pc not in seen:
        seen.add(pc)
        block = graph[pc]
        memo = {}

        def evaluate(node):
            if node in memo:
                return memo[node]
            op = node.op
            operands = tuple(evaluate(x) if isinstance(x, Value) else x for x in node.operands)
            if op == 'local':
                require(operands[0] in slots)
                result = slots[operands[0]]
            elif op == 'arg':
                require(0 <= operands[0] < len(args))
                result = args[operands[0]]
            elif op == 'index':
                name, index = operands
                require(name == 'argument' and isinstance(index, Count) and index == Count(index.constant)
                        and 0 <= index.constant < len(args))
                result = args[index.constant]
            elif op == 'builtin' and operands == ('argument_count',):
                result = Count(len(args))
            elif op == 'int':
                result = Count(*operands)
            elif op == 'string':
                result = node
            elif op in ('+', '-', 'cmp'):
                a, b = operands[-2:]
                require(isinstance(a, Count) and isinstance(b, Count))
                result = a.combine(b, 1 if op == '+' else -1)
                if op == 'cmp':
                    result = result.compare_zero(operands[0])
            elif op == 'call':
                _, index, *call_args = operands
                name = fn.dw.funcs[index]['name']
                if name in ('string_length', 'string_copy'):
                    bindings.builtins[index] = name
                    require(call_args and call_args[0] == value('input_text'))
                    if name == 'string_length':
                        require(len(call_args) == 1)
                        result = text_length
                    else:
                        require(len(call_args) == 3 and all(isinstance(n, Count) for n in call_args[1:]))
                        result = value('slice', *call_args[1:])
                else:
                    names = (name, 'gml_Script_' + name)
                    entries = [e for e in fn.dw.code if e and e['name'] in names]
                    require(len(entries) == 1 and len(active) < 8)
                    entry, = entries
                    require(entry['name'] not in active)
                    blob = bytes(fn.dw.data[entry['abs']:entry['abs'] + entry['length']])
                    bindings.scripts[index] = (entry['name'], g.fnv1a64(blob[entry['offset']:]))
                    result = slice_result(g.Function(fn.dw, entry, blob), call_args, text_length,
                                          bindings, active | {entry['name']})
            else:
                raise Unsupported("unsupported expression in a text slice")
            memo[node] = result
            return result

        for step in block.steps:
            evaluate(step)
        stores = {s: evaluate(v) for s, v in block.stores.items()}
        result = evaluate(block.result) if block.result is not None else None
        slots.update(stores)
        if block.terminator == 'return':
            return result
        if block.terminator == 'branch':
            require(isinstance(result, bool))
            pc = block.successors[0 if result else 1]
        else:
            pc, = block.successors
    raise Unsupported("slice must return a value on every admitted path")


def delimiter_slice(fn, actuals):
    """Identify a prefix through a delimiter or its remaining suffix, from call operands.

    The outer compiler supplies 'input_text' and 'position' for a proven
    successful one-byte delimiter search. Consumers must admit only ASCII
    strings of at most 2**20 bytes to use this proof.
    """
    text = value('input_text')
    position = Count(1, 1)
    bindings = SliceBindings({}, {})

    def argument(v):
        if v == text:
            return text
        if v == value('position'):
            return position
        if v.op == 'int':
            require(-32768 <= v.operands[0] < 32768)
            return Count(*v.operands)
        require(v.op in ('+', '-'))
        a, b = map(argument, v.operands)
        require(isinstance(a, Count) and isinstance(b, Count))
        return a.combine(b, 1 if v.op == '+' else -1)

    args = tuple(map(argument, actuals))
    possible = {'prefix', 'suffix'}
    # Witness domains partition *all* suffix lengths: empty, or 1+j bytes.
    for suffix in (Count(0), Count(1, 0, 1)):
        length = position.combine(suffix, 1)
        found = slice_result(fn, args, length, bindings, {fn.entry['name']})
        if found != value('slice', Count(1), position):
            possible.discard('prefix')
        tail = value('slice', position.combine(Count(1), 1), suffix)
        if found != tail and not (suffix == Count(0) and found == value('string', b'')):
            possible.discard('suffix')
    require(len(possible) == 1)
    return possible.pop(), bindings


@dataclass
class DrawLoop:
    delimiter: bytes
    text_arg: Value
    initial: dict
    update: dict
    prefix: Value
    tail: Value
    builtins: dict
    scripts: dict
    args: dict
    minimum: int


def draw_loop(fn):
    """Lower a delimiter traversal with one Draw per piece and a final Draw.

    Recognize the induction over the remaining string at the backedge. All
    numeric loop-carried values, their initializers and the two Draws still
    come from the block expressions. Reject effects that this loop can't emit.
    """
    straight = no_separator_path(fn)
    graph = blocks(fn)
    setup = graph[fn.entry['offset']]
    require(setup.terminator == 'next' and len(graph) == 4 and len(straight.absent) == 1)
    header_pc, = setup.successors
    require(header_pc in graph)
    header = graph[header_pc]
    require(header.terminator == 'branch' and not header.stores and header.result.op == 'cmp')
    cmp, search, zero = header.result.operands
    require(cmp in (3, 4) and search.op == 'local' and zero == value('int', 0))
    require(all(v.op in ('local', 'int', 'cmp') for v in header.steps))
    body_pc, tail_pc = header.successors if cmp == 4 else reversed(header.successors)
    require(body_pc in graph and tail_pc in graph)
    body, tail = graph[body_pc], graph[tail_pc]
    require(body.terminator == 'next' and body.successors == (header_pc,) and
            tail.terminator == 'return' and tail.result is None)
    needle, text_arg = straight.absent[0]
    pos_slot, = search.operands
    searches = [s for s in setup.steps if s.op == 'call' and fn.dw.funcs[s.operands[1]]['name'] == 'string_pos']
    require(len(searches) == 1 and setup.stores.get(pos_slot) == searches[0]
            and searches[0].operands[2:] == (value('string', needle), text_arg))
    data_slots = [s for s, v in setup.stores.items() if v == text_arg and s in body.stores]
    require(len(data_slots) == 1)
    text_slot, = data_slots
    pos = value('position')
    text = value('input_text')
    builtins, scripts, args = {}, {}, dict(straight.arguments)
    reads = set()

    def typed(node, kind):
        if node.op == 'arg':
            require(args.setdefault(node.operands[0], kind) == kind)
        elif kind == 's':
            require(node.op in ('string', 'prefix', 'input_text', 'suffix'))
        else:
            require(node.op in ('query', 'int', 'real', 'int32', 'carried', 'search', 'position',
                                'builtin', 'index', '+', '-', '*', '/'))

    def lower(block, incoming):
        memo, draws = {}, []

        def visit(v):
            if v in memo:
                return memo[v]
            op = v.op
            operands = tuple(visit(x) if isinstance(x, Value) else x for x in v.operands)
            result = value(op, *operands)
            if op == 'local':
                require(operands[0] in incoming)
                result = incoming[operands[0]]
            elif op == 'call':
                _, index, *actuals = operands
                name = fn.dw.funcs[index]['name']
                if name in QUERY_TYPES:
                    require(len(actuals) == 1)
                    typed(actuals[0], QUERY_TYPES[name])
                    result = value('query', index, *actuals)
                elif name == 'draw_text_transformed':
                    require(len(actuals) == 6)
                    for arg, kind in zip(actuals, 'nnsnnn'):
                        typed(arg, kind)
                    draws.append(value('draw', index, *actuals))
                    result = value('undefined')
                elif name == 'string_pos':
                    require(len(actuals) == 2 and actuals[0] == value('string', needle))
                    typed(actuals[1], 's')
                    result = value('search', actuals[1])
                else:
                    entries = [e for e in fn.dw.code if e and e['name'] in (name, 'gml_Script_'+name)]
                    require(len(entries) == 1)
                    entry, = entries
                    blob = bytes(fn.dw.data[entry['abs']:entry['abs']+entry['length']])
                    kind, nested = delimiter_slice(g.Function(fn.dw, entry, blob), actuals)
                    scripts[index] = (entry['name'], g.fnv1a64(blob[entry['offset']:]))
                    scripts.update(nested.scripts)
                    builtins.update(nested.builtins)
                    result = value(kind)
                if index not in scripts:
                    builtins[index] = name
            elif op == 'arg':
                reads.add(operands[0])
            elif op == 'builtin':
                require(operands[0] in ('application_surface', 'view_current'))
            elif op == 'index':
                require(result == value('index', 'view_wview', value('int32', value('builtin', 'view_current'))))
            else:
                require(op in ('int', 'real', 'int32', 'string', '+', '-', '*', '/'))
                if op in ('real', 'int32', '+', '-', '*', '/'):
                    for operand in operands:
                        typed(operand, 'n')
            memo[v] = result
            return result

        for step in block.steps:
            visit(step)
        return {s: visit(v) for s, v in block.stores.items()}, draws

    before, effects = lower(setup, {})
    require(not effects and before[pos_slot] == value('search', text_arg))
    carried = sorted((before.keys() & body.stores.keys()) - {pos_slot, text_slot})
    initial = {s: before[s] for s in carried}
    incoming = dict(before)
    incoming.update({s: value('carried', s) for s in carried})
    incoming.update({pos_slot: pos, text_slot: text})
    after, effects = lower(body, incoming)
    require(len(effects) == 1 and after[text_slot] == value('suffix') and
            after[pos_slot] == value('search', value('suffix')))
    prefix, = effects
    # The exit edge knows that the final search returned zero.
    incoming[pos_slot] = value('int', 0)
    _, effects = lower(tail, incoming)
    require(len(effects) == 1 and prefix.operands[3] == value('prefix') and effects[0].operands[3] == text)
    return DrawLoop(needle, text_arg, initial, {s: after[s] for s in carried}, prefix, effects[0],
                    builtins, scripts, args, max(reads)+1)
