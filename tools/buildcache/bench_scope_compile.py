"""Append the UNDERTALE bench resolver while retaining its interpreter slots."""

import hashlib
import os
import re
from pathlib import Path
import subprocess
import sys
import tempfile


MARKER = '--bench-scope-compiler'
# Windows MAX_PATH is 260 and devkitARM's as cannot open a longer path (the build fails with RC=2 at 262
# characters). The intermediates are a few characters longer than the object, so when the object's
# absolute path leaves too little room they go under a short per-object folder in the temp directory instead.
LONG_PATH = 240
SECTIONS = {'.text_varscopebench', '.rodata_varscopebench'}
# External functions supplied by the engine, libc, or the existing link wraps.
# A symbol defined in the helper assembly must survive extraction even if its
# name appears here.
LINK_TARGETS = {
    '__assert_func', '__real_BenchRef_parse', '__real_BenchScript_parse',
    'abort', 'free', 'memcpy', 'memset', 'strchr', 'strcmp', 'strdup', 'strlen', 'strncmp', 'strtol',
    'BenchRef_free', 'BenchScope_check', 'BenchScope_checkRef', 'BenchScript_free',
    'GMLArray_decRef', 'GMLArray_incRef', 'Instance_structDecRef', 'Instance_structIncRef',
    'IntRValueHashMap_getOrInsertUndefined', 'VM_getOrAllocateVarID', 'VM_setArrayElementInSlot',
    'VMBuiltins_getVariable', 'VMBuiltins_resolveBuiltinVarId', 'VMBuiltins_setVariable',
    'logError', 'stbds_arrgrowf', 'stbds_hmget_key',
}
# GCC can outline this static inline in a size-optimized helper build. Its
# body already follows the same ABI as the call that GCC emitted.
CARRIED = {'GMLArray_getOnArrayRef': ('.text.GMLArray_getOnArrayRef', 'benchScopeArrayRead')}
ENTRIES = {'readVariable': 'BenchScope_read', 'writeVariable': 'BenchScope_write'}
CALLS = {
    'BenchScript_parse': ('parseOp', 'BenchScope_parseOp'),
    'BenchScript_runNow': ('runOp', 'BenchScope_runOp'),
    'BenchScript_tick': ('runOp', 'BenchScope_runOp'),
}


def route(original):
    """Retain each function's instructions and extent except for its declared ARM edge."""
    result = original
    for caller in (*ENTRIES, *CALLS):
        found = re.search(rf'(?ms)^{caller}:\n(.*?)(?=^[ \t]*\.size[ \t]+{caller},)', result)
        if not found:
            raise ValueError(f'Missing retained benchmark function {caller}')
        body = found[1]
        if caller in ENTRIES:
            # The first instruction is a register-only ARM instruction. Replace
            # its word with a tail branch, leaving the rest of the old slot intact.
            first = re.search(r'(?m)^[ \t]+([a-z][a-z0-9]*)(?:[ \t]+([^\n]*))?$', body)
            if not first or first[1] not in ('push', 'stmfd', 'mov', 'cmp', 'str', 'sub') or not first[2]:
                raise ValueError(f'Unexpected ARM entry for {caller}')
            if any(ch in first[2].partition('@')[0] for ch in ('.', ':', '=')):
                raise ValueError(f'Entry might carry a relocation in {caller}')
            updated = body[:first.start()] + f'\tb\t{ENTRIES[caller]}' + body[first.end():]
        else:
            old, new = CALLS[caller]
            pattern = rf'(?m)^([ \t]+bl?[ \t]+){old}(?=(?:\(PLT\))?[ \t]*(?:@.*)?$)'
            updated, count = re.subn(pattern, lambda match: match[1] + new, body)
            if count != 1:
                raise ValueError(f'Expected one {caller} -> {old} edge, found {count}')
        result = result[:found.start(1)] + updated + result[found.end(1):]
    return result


def labels(asm):
    return set(re.findall(r'(?m)^[ \t]*([\w.$]+):', asm))


def branch_targets(asm):
    branch = re.compile(r'^\s*(b(?:l|lx|x)?(?:eq|ne|cs|hs|cc|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le|al)?'
                        r'(?:\.[nw])?|cbz|cbnz)\s+(.+)$')
    targets = set()
    for line in asm.splitlines():
        match = branch.fullmatch(line.partition('@')[0].strip())
        if not match:
            continue
        opcode, operand = match.groups()
        target = operand.rsplit(',', 1)[-1].strip().removesuffix('(PLT)')
        if opcode.startswith(('bx', 'blx')) and re.fullmatch(r'r(?:1[0-5]|[0-9])|ip|lr|sp|pc', target):
            continue
        if target == '.':
            continue
        if not re.fullmatch(r'[A-Za-z_.$][\w.$]*', target):
            raise ValueError(f'Unrecognized appended benchmark branch: {line.strip()}')
        targets.add(target)
    return targets


def sections(asm, wanted):
    selected = False
    lines = []
    for line in asm.splitlines():
        section = re.match(r'\s*\.section\s+([^,\s]+)', line)
        if section:
            selected = section[1] in wanted
        elif re.match(r'\s*\.(?:text|data|bss)\b', line):
            selected = False
        if re.match(r'\s*\.(?:pushsection|popsection|previous)\b', line) and selected:
            raise ValueError('Unexpected section stack in appended benchmark code')
        if selected and not re.match(r'\s*\.(?:file|loc|cfi_\w+)\b', line):
            lines.append(line)
    return '\n'.join(lines) + '\n'


def append_sections(asm, original):
    body = sections(asm, SECTIONS)
    retained = {symbol for symbol in labels(original) if not symbol.startswith('.L')}
    needed = branch_targets(body) - retained - labels(body)
    carry = {symbol: CARRIED[symbol] for symbol in needed & CARRIED.keys()}
    if carry:
        body = sections(asm, SECTIONS | {section for section, _ in carry.values()})
        for section, _ in carry.values():
            body = re.sub(rf'(?m)^([ \t]*\.section[ \t]+){re.escape(section)}(?=[,\s]|$)',
                          r'\g<1>.text_varscopebench', body)
    symbols = labels(body)
    unresolved = branch_targets(body) - retained - symbols
    missing_targets = unresolved - (LINK_TARGETS - labels(asm))
    if missing_targets:
        raise ValueError(f'Appended benchmark code has missing branch targets: {sorted(missing_targets)}')
    declarations = [line for line in asm.splitlines() if
                    (match := re.match(r'\s*\.(?:global|type)\s+([\w.]+)(?:\s|,|$)', line)) and match[1] in symbols]
    if not symbols:
        raise ValueError('Missing appended benchmark sections')
    locals_used = set(re.findall(r'(?<![\w.])\.L[\w.]+', body))
    missing = locals_used - symbols
    if missing:
        # Inlined engine helpers can refer to compiler-pooled diagnostic
        # strings. Copy just those literal records to the new read-only section.
        literals = []
        for match in re.finditer(r'(?ms)^\s*\.section\s+\.rodata\.str1\.([1248])\b[^\n]*\n(.*?)(?=^[ \t]*\.section\b|\Z)', asm):
            for literal in re.finditer(r'(?m)^(\.LC\d+):\n((?:[ \t]+\.ascii[ \t]+[^\n]+\n)+)', match[2]):
                if literal[1] in missing:
                    missing.remove(literal[1])
                    literals.append(f'\t.balign {match[1]}\n{literal[0]}')
        if missing:
            raise ValueError(f'Appended benchmark code refers to discarded labels: {sorted(missing)}')
        body += '\t.section .rodata_varscopebench\n' + ''.join(literals)
    appended = '\n'.join(declarations) + '\n' + body
    for symbol, (_, private_name) in carry.items():
        # The linked image can already contain another translation unit's
        # copy of this static function. Preserve its existing symbol count.
        if private_name in retained or private_name in symbols:
            raise ValueError(f'Carried benchmark symbol already defined: {private_name}')
        appended = re.sub(rf'(?<![\w.$]){re.escape(symbol)}(?![\w.$])', private_name, appended)
    return re.sub(r'(?<![\w.])\.L([\w.]+)', r'.LBenchScope_\1', appended)


def run(command):
    return subprocess.run(command, stdin=subprocess.DEVNULL, timeout=14400).returncode


def without_dependencies(command):
    command = list(command)
    for flag in ('-MF', '-MT', '-MQ'):
        if flag in command:
            i = command.index(flag)
            del command[i:i + 2]
    return [arg for arg in command if arg not in ('-MD', '-MMD', '-MP')]


def intermediates(output):
    """The object path whose suffix the .s intermediates replace: the object itself, or the same name in a short
    folder keyed on the object's absolute path when the intermediates would pass LONG_PATH characters."""
    absolute = os.path.abspath(output)
    if len(absolute) + len('.scope-original.s') < LONG_PATH:
        return output
    folder = Path(tempfile.gettempdir()) / 'bsc' / hashlib.sha1(absolute.encode('utf-8')).hexdigest()[:16]
    folder.mkdir(parents=True, exist_ok=True)
    return folder / output.name


def main(args):
    split = args.index(MARKER)
    delegate, command = [a for a in args[:split] if a], args[split + 1:]
    sources = [a for a in command if not a.startswith('-') and
               Path(a).name in ('bench_script.c', 'ctr_benchmark.c')]
    if not sources or '-DENABLE_WAD16' not in command:
        return run(delegate + command)
    assert len(sources) == command.count('-o') == 1 and ('-S' in command) != ('-c' in command)
    source = sources[0]
    output = Path(command[command.index('-o') + 1])
    base = list(command)
    compiling = '-c' in command
    original_file = intermediates(output).with_suffix('.scope-original.s') if compiling else output
    if compiling:
        base[base.index('-c')] = '-S'
        base[base.index('-o') + 1] = str(original_file)
    status = run(delegate + base)
    if status:
        return status

    helpers = without_dependencies(base)
    helper_file = intermediates(output).with_suffix('.scope-helpers.s')
    helpers[helpers.index('-o') + 1] = str(helper_file)
    is_engine = Path(source).name == 'bench_script.c'
    if not is_engine:
        i = helpers.index(source)
        helpers[i:i + 1] = ['-x', 'c', str(Path(source).with_name('ctr_bench_scope.inc'))]
    status = run(helpers + ['-DCTRPORT_BENCH_SCOPE_HELPERS', '-fno-section-anchors', '-fno-jump-tables', '-fno-tree-switch-conversion'])
    if status:
        return status
    original = original_file.read_text(encoding='utf-8')
    if is_engine:
        original = route(original)
    target = intermediates(output).with_suffix('.scope-final.s') if compiling else output
    appended = append_sections(helper_file.read_text(encoding='utf-8'), original)
    target.write_bytes((original + '\n' + appended).encode('utf-8'))
    if not compiling:
        return 0
    assemble = without_dependencies(command)
    i = assemble.index('-o')
    del assemble[i:i + 2]
    assemble.remove(source)
    return run(assemble + ['-x', 'assembler', str(target), '-o', str(output)])


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
