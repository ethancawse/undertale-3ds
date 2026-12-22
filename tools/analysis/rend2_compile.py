"""Route the qualified ARM calls without resizing any ordinary renderer code."""
import hashlib
import re

import vine_extract


CALL = re.compile(r'^\s*bl\s+([\w.]+)$')


def scope(text, name):
    matches = list(re.finditer(rf'(?ms)^{re.escape(name)}:\n(.*?)^[ \t]*\.size\s+{re.escape(name)},[^\n]*$', text))
    if len(matches) != 1:
        raise ValueError((name, 'bodies', len(matches)))
    return matches[0]


def lines(body):
    for match in re.finditer(r'[^\n]+', body):
        line = ' '.join(match[0].split('@', 1)[0].split())
        if line and not line.startswith(('.LV', '.LB', '.LCF', '.loc ', '.cfi_', '.file ')):
            yield line, match.start()


def expect(actual, expected):
    if actual != expected:
        raise ValueError((actual, expected))


def require(condition, message):
    if not condition:
        raise ValueError(message)


def call_indices(code, wanted):
    calls = [(i, match[1]) for i, line in enumerate(code) if (match := CALL.fullmatch(line)) and match[1] in wanted]
    expect([name for _, name in calls], wanted)
    return [i for i, _ in calls]


def bind(code, *, titan=False):
    flush, split, spill = call_indices(code, ['flushBatch', 'splitFrame', 'splitFrame'])
    expect(code[flush - 1], 'mov r0, r7')
    expect(code[flush + 1:flush + 3], ['ldr r3, [r4, #3536]', 'cmp r3, #0'])
    expect(code[split - 4:split - 2], ['ldr r3, [r4, #3512]', 'cmp r3, #0'])
    expect(code[split - 1], 'mov r0, r7')
    expect(code[split - 2].replace('blt ', 'b ', 1), code[split + 1])
    expect(code[spill - 1], 'str r0, [sp, #4]')
    routes = {flush: 'CtrRend2_rebind'}
    if not titan:
        routes[split] = 'CtrRend2_leaveTarget'
    return routes


def clear(code):
    whole, _, _, _, split = call_indices(code, ['flushBatch'] * 4 + ['splitFrame'])
    expect(code[whole - 1], 'mov r0, r6')
    expect(code[whole + 1:whole + 3], ['ldrb r3, [r10, #622]', 'cmp r3, #0'])
    require(code[whole + 3].startswith('bne .L'), 'Expected quad-clear branch')
    expect(code[whole + 4], 'ldrb r3, [r5, #3540]')
    expect(code[split - 1], 'mov r0, r6')
    return {whole: 'CtrRend2_clearWhole'}


# Per-file GCC label serials: branch labels (.L<n>), function debug bounds (.LFB/.LFE), constants (.LC) and section
# anchors (.LANCHOR). Any function added earlier in ctr_renderer.c renumbers them. lines() already drops the debug
# labels (.LVL/.LBB/.LBE/.LCFI and .loc/.cfi_/.file). Renumber each kind in first-use order, with one shared map for
# .LFB and .LFE so the begin/end pairing survives. Instructions, registers, immediates and anchor offsets stay exact.
SERIAL = re.compile(r'(?<![\w.])\.L(FB|FE|C|ANCHOR)?(\d+)\b')


def fingerprint(code):
    labels = {}

    def local(match):
        kind = match[1] or ''
        serials = labels.setdefault('F' if kind in ('FB', 'FE') else kind, {})
        return f'.L{kind}{serials.setdefault(match[2], len(serials))}'

    canonical = [SERIAL.sub(local, line) for line in code]
    return hashlib.sha256('\n'.join(canonical).encode()).hexdigest()


# The bind adapters read the callers' r6/r8 pair. The packet adapters take the
# renderer from fp, a register reused further down flushBatch. Qualify whole
# bodies so an added predecessor, use or register write fails closed.
# Keep a separate whole-body pin for each recipe that differs in an instruction or operand.
# - bindTarget.part.0: one body in every profile and recipe.
# - clearBoundTarget, UNDERTALE: the once-flag's anchor changes with the other statics. In both composed
#   releases only its ldrb/strb pair moved (Old #992 -> #1202, New #912 -> #1118; plain #-1500 -> #-2542).
#   GOG matches Steam.
#   Old's quick repeat moves both references to logged_.48 again (#1202 -> #1205); same .LANCHOR26.
#   Old routes the frame-buffer clear through CtrBoxcache_frameBufClear; New calls it directly.
# - clearBoundTarget, DELTARUNE: retaining bindSurface on Old moves only the once-flag's
#   ldrb/strb pair from #-2542 to #-1500. New keeps the original body.
BIND = '2dd9044881a479ab9c34a2d96210a9778cc8c5ff96625998d2a623c3769e8a96'
UT_OLD_COMPOSED_CLEAR = '2567470a55dc21fe55d19cee477d93e820abfd5368522b3234d712885ac8893d'
UT_OLD_CLEAR = {'e8fea94f92e52c5b4cc34191121823c9d1ab3edefc7c2da53ebd75a630cfd28e',   # plain
                UT_OLD_COMPOSED_CLEAR,
                '86925fecf4a858ffaf327762706ca005c6d56961f95edebd91d41d9f111d898c'}  # composed with quick repeat
QUALIFIED = {
    'undertale': {'bindTarget.part.0': {BIND}, 'clearBoundTarget': UT_OLD_CLEAR},
    'undertale-gog': {'bindTarget.part.0': {BIND}, 'clearBoundTarget': UT_OLD_CLEAR},
    'undertale-new': {
        'bindTarget.part.0': {BIND},
        'clearBoundTarget': {'1e1c6b03dabbb4ebc593f785eb1aaba5e4488d978c0d6a8a4df2eadb6f02ea37',   # plain
                             'de42d1c8b0904ecc7526468247146747a0058ad822d1c3f3e0a21d1a71149044'},  # composed
    },
    'undertale-timing': {
        'bindTarget.part.0': {BIND},
        'clearBoundTarget': {UT_OLD_COMPOSED_CLEAR},
    },
    'deltarune': {
        'bindTarget.part.0': {BIND},
        'clearBoundTarget': {'8a4822abfc01711eb360bcb1cc1869cf4392458a82dfb4946b49c8d11f4ea49a'},
    },
    'deltarune-new': {
        'bindTarget.part.0': {BIND},
        'clearBoundTarget': {'1e1c6b03dabbb4ebc593f785eb1aaba5e4488d978c0d6a8a4df2eadb6f02ea37'},
    },
}


def route(text, profile):
    titan = profile == 'deltarune-new'
    edits = []
    fingerprints = {}
    routes = [('bindTarget.part.0', bind), ('clearBoundTarget', clear)]
    for name, qualify in routes:
        body = scope(text, name)
        code, offsets = map(list, zip(*lines(body[1])))
        fingerprints[name] = fingerprint(code)
        require(fingerprints[name] in QUALIFIED[profile][name],
                ('REND2 unqualified caller', profile, name, fingerprints[name], sorted(QUALIFIED[profile][name])))
        if qualify is bind:
            # DELTARUNE New's launcher still routes the first split to Titan.
            selectors = bind(code, titan=titan)
        else:
            selectors = qualify(code)
        for i, destination in selectors.items():
            start = body.start(1) + offsets[i]
            instruction = text[start:text.index('\n', start)]
            old, = re.findall(r'^\s*bl?\s+([\w.]+)', instruction)
            rel = instruction.index(old)
            edits.append((start + rel, old, destination))
    routed = text
    for at, old, new in sorted(edits, reverse=True):
        expect(routed[at:at + len(old)], old)
        routed = routed[:at] + new + routed[at + len(old):]
    expect(len(edits), 2 if titan else 3)
    return routed, dict(fingerprints=fingerprints, branches=[new for _, _, new in edits])


REBIND_SHIM = '''
    .pushsection .text_rend2,"ax",%progbits
    .align 2
    .arm
    .global CtrRend2_rebind
    .type CtrRend2_rebind, %function
CtrRend2_rebind:
    mov r1, r6
    mov r2, r8
    b CtrRend2_flushRebind
    .size CtrRend2_rebind, .-CtrRend2_rebind
'''
LEAVE_SHIM = '''
    .global CtrRend2_leaveTarget
    .type CtrRend2_leaveTarget, %function
CtrRend2_leaveTarget:
    mov r1, r6
    mov r2, r8
    b CtrRend2_exitSplit
    .size CtrRend2_leaveTarget, .-CtrRend2_leaveTarget
'''
def retain(helper, *, titan=False):
    extra, sections = vine_extract.late_sections(helper, 'rend2')
    expect(sections, ['.text_rend2'])
    definitions = set(re.findall(r'(?m)^([A-Za-z_]\w*):$', extra))
    expected = {'CtrRend2_flushRebind', 'CtrRend2_clearWhole'}
    if not titan:
        expected.add('CtrRend2_exitSplit')
    expect(definitions, expected)
    return extra + REBIND_SHIM + ('' if titan else LEAVE_SHIM) + '    .popsection\n'
