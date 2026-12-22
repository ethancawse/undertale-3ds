"""Branch the original RNG and movement entries to late corrections.

DR assembly passes through without entry rewrites. The four numeric entries
become one branch and keep the replaced body's labels for its debug data.
UNDERTALE's action_move keeps all its bytes after the first ARM instruction.
"""
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys

MARKER = '--rngexact-compiler'
NUMERIC = ('random', 'random_range', 'irandom', 'irandom_range')
GM14_ENTRIES = {
    'builtin_move_snap': 'MoveSnap_move',
    'builtin_action_snap': 'MoveSnap_action',
    'builtin_merge_color': 'Gm14_mergeColor',
    'builtin_draw_healthbar': 'Gm14_drawHealthbar',
}
GM14_CALLS = {
    'moveBounceCommon': ('round', 'Gm14_round'),
    'builtin_draw_path': ('roundf', 'Gm14_roundf'),
}
GM14_PARTICLE_LOOPS = {
    'particleSpawnAt': 1,
    'builtin_part_type_colour2': 1,
    'Particles_drawSystem': 2,
}


def redirect_arm_entry(text, symbol, target):
    # Match only an ARM entry with a one-word push, after any debug directives.
    entry = re.compile(
        r'(?m)^[ \t]*\.arm\n'
        rf'[ \t]*\.type[ \t]+{symbol},[ \t]*%function\n'
        rf'{symbol}:\n'
        r'(?:[ \t]*(?:\.L[\w.]+:|\.(?:file|loc)[ \t]+[^\n]*|\.cfi_startproc|@[^\n]*)[ \t]*\n)*'
        r'(?P<push>[ \t]+push[ \t]+\{(?:r\d+,[ \t]*)+lr\}[ \t]*)$')
    matches = list(entry.finditer(text))
    assert len(matches) == 1, f'expected one ARM push in the {symbol} entry'
    match = matches[0]
    start, end = match.span('push')
    receipt = dict(bytes=4, branch=target, original_instruction=match['push'].strip())
    return text[:start] + '\tb ' + target + text[end:], receipt


def redirect_arm_call(text, symbol, callee, target):
    body = re.compile(rf'(?ms)^{symbol}:\n.*?^[ \t]*\.size[ \t]+{symbol},')
    matches = list(body.finditer(text))
    assert len(matches) == 1, f'expected one {symbol} body'
    match = matches[0]
    call = re.compile(rf'(?m)^([ \t]*bl[ \t]+){callee}([ \t]*(?:@[^\n]*)?)$')
    rewritten, count = call.subn(rf'\g<1>{target}\g<2>', match[0])
    assert count == 1, f'expected one call to {callee} in {symbol}'
    return text[:match.start()] + rewritten + text[match.end():], dict(bytes=4, call=callee, target=target)


def round_particle_channels(text, symbol, expected_count):
    # Keep GCC's original inlined loops. Only the half-up bias and
    # conversion change. The main thread's FPSCR uses round-to-nearest-even.
    bodies = list(re.finditer(rf'(?ms)^{symbol}:\n.*?^[ \t]*\.size[ \t]+{symbol},', text))
    assert len(bodies) == 1, f'expected one {symbol} body'
    body = bodies[0]
    instructions = list(re.finditer(r'(?m)^([ \t]+)([a-z][a-z0-9.]*)[ \t]+([^\n@]+)', body[0]))
    edits = []
    for i in range(len(instructions) - 6):
        pair = instructions[i:i + 2]
        if {ins[2] for ins in pair} != {'vadd.f64', 'vsub.f64'}:
            continue
        mla, convert, transfer, clamp, pack = instructions[i + 2:i + 7]
        if tuple(ins[2] for ins in (mla, convert, transfer, clamp, pack)) != (
                'vmla.f64', 'vcvt.s32.f64', 'vmov', 'usat', 'orr'):
            continue
        add, sub = sorted(pair, key=lambda ins: ins[2])
        operands = lambda ins: re.split(r',\s*', ins[3].strip())
        accumulator, first, bias = operands(add)
        delta, _, minuend = operands(sub)
        single, value = operands(convert)
        integer, transferred = operands(transfer)
        assert operands(mla)[:2] == [accumulator, delta] and minuend == first, symbol
        assert value == accumulator and single == transferred, symbol
        assert operands(clamp) == [integer, '#8', integer], symbol
        _, _, packed, shift = operands(pack)
        assert packed == integer and shift.startswith('lsl '), symbol
        assert all(re.fullmatch(r'd\d+', reg) for reg in (accumulator, first, bias, delta)), symbol
        low = 2 * int(bias[1:])
        aliases = {bias, f's{low}', f's{low + 1}'}
        load = next((ins for ins in reversed(instructions[:i]) if operands(ins)[0] in aliases), None)
        assert load is not None and load[2] == 'vldr.64', ('unqualified particle bias load', symbol)
        literal = re.fullmatch(r'(\.L\d+)(?:\+(\d+))?', operands(load)[1])
        assert literal, ('unqualified particle bias operand', symbol)
        pool = re.search(rf'(?m)^{re.escape(literal[1])}:\n((?:[ \t]*\.word[ \t]+[^\n]+\n)+)', body[0])
        offset = int(literal[2] or 0)
        assert pool and offset % 4 == 0, ('unqualified particle bias pool', symbol)
        words = re.findall(r'(?m)^[ \t]*\.word[ \t]+([^\n]+)$', pool[1])
        assert words[offset // 4:offset // 4 + 2] == ['0', str(0x3fe00000)], ('particle bias is not 0.5', symbol)
        move = f'vmov.f64\t{accumulator}, {first}'
        edits.append((add.start(2), add.end(3), move))
        edits.append((convert.start(2), convert.end(2), 'vcvtr.s32.f64'))

    assert len(edits) == 2 * expected_count, f'expected {expected_count} particle channel loops in {symbol}'
    for start, end, replacement in sorted(edits, reverse=True):
        start += body.start()
        end += body.start()
        text = text[:start] + replacement + text[end:]
    return text, dict(loops=expected_count, bytes=4 * len(edits))


def rewrite(text, undertale=False):
    receipt = {}
    for name in NUMERIC:
        symbol = 'builtin_' + name
        pattern = re.compile(r'(?ms)^' + symbol + r':\n.*?^[ \t]*\.size[ \t]+' + symbol + r',[ \t]*\.-' + symbol + r'[ \t]*$')
        matches = list(pattern.finditer(text))
        assert len(matches) == 1, ('missing/duplicate RNG entry', symbol)
        match = matches[0]
        body = match[0]
        assert not re.search(r'(?m)^\s*\.(?:pushsection|section)\b', body), ('nested RNG section', symbol)
        labels = re.findall(r'(?m)^(\.L[\w.]+):[^\n]*$', body)
        assert len(labels) == len(set(labels)), ('duplicate local label', symbol)
        views = sorted(set(re.findall(r'\bview\s+(\.LVU\w+)', body)))
        # The labels are only for DWARF and the removed body, never live instructions.
        replacement = symbol + ':\n\tb RNGExact_' + name + '\n'
        replacement += ''.join(label + ':\n' for label in labels)
        replacement += ''.join('.set ' + view + ', 0\n' for view in views)
        replacement += '\t.size ' + symbol + ', .-' + symbol
        text = text[:match.start()] + replacement + text[match.end():]
        receipt[symbol] = dict(bytes=4, branch='RNGExact_' + name,
            original_sha256=hashlib.sha256(body.encode()).hexdigest(),
            retained_labels=len(labels))
    if undertale:
        text, receipt['builtin_action_move'] = redirect_arm_entry(text, 'builtin_action_move', 'RNGExact_action_move')
    return text, receipt


def run(command):
    return subprocess.run(command, stdin=subprocess.DEVNULL, timeout=14400).returncode


def main(args):
    split = args.index(MARKER)
    delegate, command = [a for a in args[:split] if a], args[split+1:]
    sources = [a for a in command if a.replace('\\', '/').endswith('/vm_builtins.c')]
    release = '-DCTRPORT_LAYERFIX_RELEASE_LAYOUT' in command
    if len(sources) != 1 or not release:
        # Target-wide launcher: only a builtin compile can lose the RNG fix.
        if sources:
            print('RNG entry adapter: delegated without rewrite '
                  '(release_define=%s, vm_builtins_sources=%d)' % (release, len(sources)),
                  file=sys.stderr, flush=True)
        return run(delegate + command)
    assert '-c' in command and command.count('-o') == 1
    source = sources[0]
    output = Path(command[command.index('-o') + 1])
    undertale = '-DENABLE_WAD16' in command
    assert undertale or '-DENABLE_WAD17' in command
    original = output.with_name('rng0.s')
    emit = list(command)
    emit[emit.index('-c')] = '-S'
    emit[emit.index('-o') + 1] = str(original)
    status = run(delegate + emit)
    if status:
        return status
    before = original.read_text(encoding='utf-8')
    text, entries = before, {}
    if undertale:
        text, entries = rewrite(text, undertale=True)
        for symbol, target in GM14_ENTRIES.items():
            text, entries[symbol] = redirect_arm_entry(text, symbol, target)
        for symbol, (callee, target) in GM14_CALLS.items():
            text, entries[symbol] = redirect_arm_call(text, symbol, callee, target)
        for symbol, count in GM14_PARTICLE_LOOPS.items():
            text, entries[symbol] = round_particle_channels(text, symbol, count)
    patched = output.with_name('rng1.s')
    with open(patched, 'w', encoding='utf-8', newline='\n') as handle:  # write_text(newline=) needs Python 3.10
        handle.write(text)
    assemble, index = [command[0]], 1
    while index < len(command):
        arg = command[index]
        if arg in ('-MF', '-MT', '-MQ', '-o'):
            index += 2
            continue
        if arg not in ('-MD', '-MMD', '-MP', '-c') and arg != source:
            assemble.append(arg)
        index += 1
    assemble += ['-x', 'assembler', '-c', str(patched), '-o', str(output)]
    status = run(assemble)
    receipt = dict(exit=status, entries=entries, source=source,
        original_sha256=hashlib.sha256(before.encode()).hexdigest(),
        patched_sha256=hashlib.sha256(text.encode()).hexdigest())
    output.with_name('rngexact.json').write_text(json.dumps(receipt, indent=2)+'\n')
    print('RNG entries: ' + json.dumps(receipt), flush=True)
    return status


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
