"""Checked writer dispatch for M stores and terminal choice events.

The existing walk still performs complete read-only admission before its run.
Only a verified unsupported-escape dispatch enters the adapter: other reject
edges (bad numeric bounds, bad face globals, percent) do not reach it.
"""
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
import sys
import tempfile

MARKER = '--mexdlg-native-compiler'
WRITER_SHA256 = '2b9d7709c6d32e0585694891a8103dc919f4859890a3df09b15c24e3e0354db3'
DV8U6_WRITER_SHA256 = 'e0016f1cc126275a80510fef97f0cf3530b895e8f6bd86dc229e53cc6e489426'
DV8U19_D4_WRITER_SHA256 = 'ad32a699499e59dedfe8f9cfee5668f10241454dd8da30a017a3732634ff1548'
# D4 with its comments cleaned for the published source: code and line numbers unchanged, so its walk compiles to
# D4's reviewed walk digest. The export cleanup leaves these bytes as they are (tools/release/export_pins.py).
D4_CLEAN_WRITER_SHA256 = '2dde8b5b0d6632ec70508279b853da34282debfa33cced4316eca76ac6ea90b2'
# D4 with the private source marker in its header. The original line numbers and walk are preserved.
D4_PRIVATE_WRITER_SHA256 = 'f775c8bbc7285f8b3f9a84d388f3b5ccb6771d2e6a2907c6db315e79082b34b1'
# D4 with the hand-port marker's line 1 reworded for the release source archive. Line numbers and
# walk are preserved.
D4_HANDPORT_WRITER_SHA256 = '7e79eca5dfa58e1aa7d72e4be96406fd2394cb4cef3a0eb824f59f481d93d402'
# D4 with deferred decline counting. The 23 walk labels each advance by 52; their uses and the instructions agree.
D4_PERFSIGNALS_WRITER_SHA256 = '722c0e7b9649af8c385d19673695295520066c3e317230e00363961cdaf74e4e'
# Textship appends two helpers. The existing writer listing is unchanged after label renumbering.
TEXTSHIP_WRITER_SHA256 = '8d0c7252e5da827d43290de0c6aa35688aa4218980a7b3f23342cb7222779d53'
# Choice appends its own C routines. The D4 walk differs only in local label numbers.
CHOICE_WRITER_SHA256 = 'f8b339348582bfa10987043fb424bfce34341ac3f69c1874412d24d26f45f5aa'
CHOICE_CALLBACK_ASM = 'f34c9b2a95d6ab985a34b29417830fc2142acf92088e5f6f7f9a664044145028'
D12_WRITERS = (DV8U6_WRITER_SHA256, DV8U19_D4_WRITER_SHA256, D4_CLEAN_WRITER_SHA256, D4_PRIVATE_WRITER_SHA256,
               D4_HANDPORT_WRITER_SHA256, D4_PERFSIGNALS_WRITER_SHA256, TEXTSHIP_WRITER_SHA256, CHOICE_WRITER_SHA256)
# Exact pre-patch wfWalk scopes from the reviewed Old compiler listings.
# A future source pin also needs its independently qualified walk digest:
# the helper assumes fixed frame slots and register roles, beyond the seam.
WRITER_WALK_SHA256 = {
    WRITER_SHA256: 'f10114740844d9f4016212c2d480984c62e4ccaba0c69f165415975d3c01a0c0',
    DV8U6_WRITER_SHA256: 'df23d3abd7bd60eadc47b98aad10c23d2f62f1c876dbc7b182c837125c567165',
    DV8U19_D4_WRITER_SHA256: '914babd2688f90f881e3bf4659db905156eff4371f6c6b80cf29f81ee1c8db73',
    D4_CLEAN_WRITER_SHA256: '914babd2688f90f881e3bf4659db905156eff4371f6c6b80cf29f81ee1c8db73',
    D4_PRIVATE_WRITER_SHA256: '914babd2688f90f881e3bf4659db905156eff4371f6c6b80cf29f81ee1c8db73',
    D4_HANDPORT_WRITER_SHA256: '914babd2688f90f881e3bf4659db905156eff4371f6c6b80cf29f81ee1c8db73',
    D4_PERFSIGNALS_WRITER_SHA256: '43c2b6edd54ecb7298ff6262b0ffc6bbe1fd4769387bd5ccc28ed48471d6faa6',
    TEXTSHIP_WRITER_SHA256: '1787f01b7af7cbc04d522df6db193e69d5f7d3156848d8b63bd26f607f4b147b',
    CHOICE_WRITER_SHA256: 'c7e0191acfd20e86a224bc38bfaa9514772bd285966c2827dfe8274ef372d312',
}
HELPER = 'Mexdlg_nativeM'


def check_walk_assembly(walk, writer_sha256):
    expected = WRITER_WALK_SHA256.get(writer_sha256)
    assert expected is not None, 'Unpinned writer walk source: ' + writer_sha256
    actual = hashlib.sha256(walk.encode()).hexdigest()
    assert actual == expected, ('Unpinned writer walk assembly for ' + writer_sha256 +
        ': expected ' + expected + ', got ' + actual)


def helper_assembly(normal, reject, mask):
    return f'''
 .pushsection .text_mexdlg,"ax",%progbits
 .balign 4
 .arm
 .global {HELPER}
 .type {HELPER}, %function
{HELPER}:
 cmp r4, #77
 bne .Lmexdlg_other
 push {{r0-r12, lr}}
 vmrs r0, FPSCR
 push {{r0, ip}}
 vpush {{d0-d15}}
 mov r0, r9
 ldr r1, [sp, #312]
 add r2, r8, #2
 bl wfAt
 sub r1, r0, #48
 cmp r1, #9
 bhi .Lmexdlg_refuse
 mov r1, r0
 ldr r0, [sp, #208]
 mov r2, r5
 bl Mexdlg_flag
 cmp r0, #0
 beq .Lmexdlg_refuse
 mov r0, r7
 mov r1, r7
 ldr r2, .Lmexdlg_one
 mov r3, #0
 bl wfOp
 vpop {{d0-d15}}
 pop {{r0, ip}}
 vmsr FPSCR, r0
 pop {{r0-r12, lr}}
 vldr d8, [sp, #24]
 b {normal}
.Lmexdlg_refuse:
 vpop {{d0-d15}}
 pop {{r0, ip}}
 vmsr FPSCR, r0
 pop {{r0-r12, lr}}
 b {reject}
.Lmexdlg_other:
 ldr r3, .Lmexdlg_mask
 bx lr
 .balign 4
.Lmexdlg_one:
 .word wfK+80
.Lmexdlg_mask:
 .word {mask}
 .size {HELPER}, .-{HELPER}
 .popsection
 .global Mexdlg_writerCode
 .set Mexdlg_writerCode, wfCode
 .global Mexdlg_writerCall
 .set Mexdlg_writerCall, wfCall
'''


def route(text, *, writer_sha256=WRITER_SHA256):
    assert writer_sha256 == WRITER_SHA256, 'Wrong source for plain writer route'
    scopes = list(re.finditer(r'(?ms)^wfWalk\.constprop\.0:\n.*?^\s*\.size\s+wfWalk\.constprop\.0,\s*\.-wfWalk\.constprop\.0[^\n]*\n', text))
    assert len(scopes) == 1, 'Expected the dv8q plain writer walk'
    scope = scopes[0]
    old = scope[0]
    check_walk_assembly(old, writer_sha256)
    pattern = re.compile(r'(?m)^(\tldr\tr3, ([^\n]+))\n\ttst\tip, r3\n\tbeq\t(\.L\d+)\n(\.L\d+):\n\tmov\tr5, #0\n')
    sites = list(pattern.finditer(old))
    assert len(sites) == 1, 'Unknown unsupported-escape dispatch'
    site = sites[0]
    # The current source/flags and linked gate pin every instruction. This
    # literal resolves the original mask; no condition or other edge changes.
    literal = re.fullmatch(r'(\.L\d+)\+(\d+)', site[2])
    assert literal, site[2]
    pool = old[old.index('\n' + literal[1] + ':\n'):]
    words = re.findall(r'^\s*\.word\s+([^\n]+)', pool, re.M)
    mask = words[int(literal[2]) // 4]
    assert int(mask, 0) == 0x8021, mask
    lr_lines = [line.strip() for line in old.splitlines() if re.search(r'\blr\b', line)]
    assert len(lr_lines) == 4 and lr_lines[:2] == [
        'push\t{r4, r5, r6, r7, r8, r9, r10, fp, lr}', 'mov\tlr, #1'], lr_lines
    assert re.fullmatch(r'ands\tr0, r0, lr, (?:asl|lsl) r1', lr_lines[2]), lr_lines
    assert lr_lines[3] in ('mov\tip, lr, asl r1', 'lsl\tip, lr, r1'), lr_lines
    changed = old[:site.start()] + '\tbl\t' + HELPER + old[site.start() + len(site[1]):]
    assert changed.replace('\tbl\t' + HELPER, site[1]) == old
    result = text[:scope.start()] + changed + text[scope.end():]
    result += helper_assembly(site[3], site[4], mask)
    return result, dict(original_walk_assembly_sha256=hashlib.sha256(old.encode()).hexdigest(),
        normal=site[3], reject=site[4], mask=mask, modified_existing_instructions=1,
        adapter_spill_bytes=192, persistent_state_bytes=0, heap_bytes=0)


def d12_helper_assembly(normal, reject, mask):
    # D1+D2's allocation differs from the archived plain-writer profile.
    # Keep that profile intact for the offline and historical proofs.
    text = helper_assembly(normal, reject, mask)
    registers = {'r4': 'r8', 'r5': 'r6', 'r7': 'r5', 'r8': 'r7'}
    text = re.sub(r'\br[0-9]+\b', lambda m: registers.get(m[0], m[0]), text)
    assert text.count('ldr r0, [sp, #208]') == text.count('mov r2, r6') == 1
    text = text.replace('ldr r0, [sp, #208]', 'ldr r0, [sp, #212]')
    # The walk carries a WfRun pointer; the checked store takes an ABI bool.
    return text.replace('mov r2, r6', 'cmp r6, #0\n movne r2, #1\n moveq r2, #0')


def d12_route(text, *, writer_sha256):
    assert writer_sha256 in D12_WRITERS, 'Wrong source for D1+D2 writer route'
    scopes = list(re.finditer(r'(?ms)^wfWalk\.constprop\.0:\n.*?^\s*\.size\s+wfWalk\.constprop\.0,\s*\.-wfWalk\.constprop\.0[^\n]*\n', text))
    assert len(scopes) == 1, 'Expected exact D1+D2 walk'
    scope = scopes[0]
    old = scope[0]
    check_walk_assembly(old, writer_sha256)
    pattern = re.compile(r'(?m)^(\tldr\tr3, ([^\n]+))\n\ttst\tr0, r3\n\tbeq\t(\.L\d+)\n(\.L\d+):\n\tmov\tr8, #0\n')
    sites = list(pattern.finditer(old))
    assert len(sites) == 1, 'Unknown D1+D2 unsupported-escape dispatch'
    site = sites[0]
    literal = re.fullmatch(r'(\.L\d+)\+(\d+)', site[2])
    assert literal, site[2]
    pool = old[old.index('\n' + literal[1] + ':\n'):]
    words = re.findall(r'^\s*\.word\s+([^\n]+)', pool, re.M)
    mask = words[int(literal[2]) // 4]
    assert int(mask, 0) == 0x8021, mask
    lr_lines = [line.strip() for line in old.splitlines() if re.search(r'\blr\b', line)]
    assert lr_lines == ['push\t{r4, r5, r6, r7, r8, r9, r10, fp, lr}'], lr_lines
    changed = old[:site.start()] + '\tbl\t' + HELPER + old[site.start() + len(site[1]):]
    assert changed.replace('\tbl\t' + HELPER, site[1]) == old
    return text[:scope.start()] + changed + text[scope.end():] + d12_helper_assembly(site[3], site[4], mask), dict(
        original_walk_assembly_sha256=hashlib.sha256(old.encode()).hexdigest(),
        normal=site[3], reject=site[4], mask=mask, modified_existing_instructions=1,
        adapter_spill_bytes=192, persistent_state_bytes=0, heap_bytes=0, d1d2=True)


def writer_route(source):
    digest = hashlib.sha256(Path(source).read_bytes()).hexdigest()
    if digest in D12_WRITERS:
        return d12_route
    assert digest == WRITER_SHA256, 'Unpinned writer source'
    return route


def route_smooth_emit(text):
    assert re.search(r'(?m)^CtrSmoothWriter_emit:$', text), 'Missing late Smooth writer entry'
    branch = '\tbl\twfEmit\n'
    assert text.count(branch) == 2, 'Expected two buffered writer emit calls'
    for caller in ('wfGlyph', 'wfRunDraw.constprop.0'):
        name = re.escape(caller)
        scope = re.search(rf'(?ms)^{name}:\n.*?^\t\.size\t{name},[^\n]*\n', text)
        assert scope and scope[0].count(branch) == 1, 'Unknown writer emit caller: ' + caller
        routed = scope[0].replace(branch, '\tbl\tCtrSmoothWriter_emit\n')
        text = text[:scope.start()] + routed + text[scope.end():]
    return text


ARM_CONDITION = r'(?:eq|ne|cs|hs|cc|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le|al)?'
ARM_BRANCH = r'b(?:lx?|x)?' + ARM_CONDITION


def check_choice_references(name, body):
    # The only permitted indirect call is the post-qualification event_user
    # dispatch. Pin its entire routine, not just the register at the call.
    if name == 'Mexdlg_choice':
        labels = {}
        canonical = re.sub(r'\.L\d+', lambda m: labels.setdefault(m[0], '.L' + str(len(labels))), body)
        assert hashlib.sha256(canonical.encode()).hexdigest() == CHOICE_CALLBACK_ASM, 'Unpinned choice callback'
        body, count = re.subn(r'(?m)^\s*blx\s+r8[ \t]*$', '', body)
        assert count == 1, 'Missing choice callback'
    # Conditional returns have no external dependency. Scan conditional B,
    # BL, BX and BLX too; never admit an unlisted register or literal target.
    body = re.sub(r'(?m)^\s*bx' + ARM_CONDITION + r'\s+lr[ \t]*(?:@[^\n]*)?$', '', body)
    refs = re.findall(r'(?m)^\s*(?:' + ARM_BRANCH + r'\s+|\.word\s+)([A-Za-z_]\w*)\b', body)
    allowed = {'wfCheck', 'wcPin', 'wcEvent', 'DataWin_loadCodeBytes', 'VM_findBuiltin',
               'CtrSmoothWriter_emit', 'IntRValueHashMap_findSlot', 'strlen'}
    assert set(refs) <= allowed, ('Unexpected choice reference', set(refs) - allowed)


def route_choice(text, receipt):
    for name in ('wcPin', 'wcEvent', 'Mexdlg_choiceCheck', 'Mexdlg_choice', 'WriterFront_bind'):
        pattern = rf'(?ms)^{name}:\n.*?^\s*\.size\s+{name},\s*\.-{name}[^\n]*\n'
        scopes = re.findall(pattern, text)
        assert len(scopes) == 1, ('Unknown choice scope', name)
        body = scopes[0]
        if name == 'WriterFront_bind':
            original = '\tbl\twfCheck\n'
            assert body.count(original) == 1, 'Unknown writer bind site'
            text = text.replace(body, body.replace(original, '\tbl\tMexdlg_choiceCheck\n'))
        else:
            check_choice_references(name, body)
    assert text.count('\tbl\tMexdlg_nativeM\n') == 1, 'Unknown choice dispatch'
    text = text.replace('\tbl\tMexdlg_nativeM\n', '\tbl\tMexdlg_choiceAdapter\n')
    receipt.update(modified_existing_instructions=2, adapter_spill_bytes=200, choice_callback=CHOICE_CALLBACK_ASM)
    # D4: r7 is the backslash index, r9 the string, r4 the slots, r6 the
    # optional run. Pass &saved_r9, &length and ctx from the pinned frame.
    return text + f'''
 .pushsection .text,"ax",%progbits
 .balign 4
 .arm
 .type Mexdlg_choiceAdapter,%function
Mexdlg_choiceAdapter:
 cmp r8, #67
 bne Mexdlg_nativeM
 push {{r0-r12,lr}}
 vmrs r0, FPSCR
 push {{r0,ip}}
 vpush {{d0-d15}}
 sub sp,sp,#8
 add r0,sp,#180
 str r0,[sp]
 add r0,sp,#320
 str r0,[sp,#4]
 ldr r0,[sp,#220]
 mov r1,r4
 mov r2,r6
 add r3,r7,#1
 bl Mexdlg_choice
 cmp r0,#0
 add sp,sp,#8
 beq .Lwc_refuse
 vpop {{d0-d15}}
 pop {{r0,ip}}
 vmsr FPSCR,r0
 pop {{r0-r12,lr}}
 vldr d8,[sp,#24]
 b {receipt['normal']}
.Lwc_refuse:
 vpop {{d0-d15}}
 pop {{r0,ip}}
 vmsr FPSCR,r0
 pop {{r0-r12,lr}}
 b {receipt['reject']}
 .size Mexdlg_choiceAdapter,.-Mexdlg_choiceAdapter
 .popsection
'''


def run(argv):
    return subprocess.run(argv, stdin=subprocess.DEVNULL, timeout=14400).returncode


def check_only(source, flags):
    """Replay a finished UT Old arm's exact writer flags before submitting it."""
    source = Path(source).resolve()
    assert source.name == 'z_writerfront.c' and source.parent.parts[-3:] == ('platform', '3ds', 'source')
    text = Path(flags).read_text(encoding='utf-8')
    common = []
    for name in ('C_DEFINES', 'C_INCLUDES', 'C_FLAGS'):
        entries = re.findall(rf'(?m)^{name} = (.*)$', text)
        assert len(entries) == 1, f'Expected one {name} in flags.make'
        common.extend(shlex.split(entries[0]))
    roots = [arg[2:].removesuffix('/platform/3ds/source') for arg in common
             if arg.startswith('-I') and arg.endswith('/platform/3ds/source')]
    assert len(roots) == 1, 'Cannot locate the recorded source root in flags.make'
    for label, suffix, prefix in (('defines', 'DEFINES', '-D'), ('options', 'OPTIONS', '')):
        entries = re.findall(rf'(?m)^# Custom {label}: .*?/z_writerfront(?:\.c)?\.o_{suffix} = (.*)$', text)
        assert len(entries) == 1, f'Expected writer-specific {label} in flags.make'
        common.extend(prefix + value for value in entries[0].split(';') if value)
    local = source.parents[3].as_posix()
    common = [arg.replace(roots[0], local).replace('/opt/devkitpro', 'C:/devkitPro') for arg in common]
    with tempfile.TemporaryDirectory(prefix='mexdlg-check-') as tmp:
        return main([MARKER, 'C:/devkitPro/devkitARM/bin/arm-none-eabi-gcc.exe', *common,
                     '-c', str(source), '-o', str(Path(tmp) / 'writer.o')], check=True)


def main(args, *, check=False):
    if args[:1] == ['--check-only']:
        if len(args) != 3:
            raise ValueError('usage: --check-only SOURCE FLAGS')
        return check_only(*args[1:])
    index = args.index(MARKER)
    delegate, command = [a for a in args[:index] if a], args[index + 1:]
    names = ('z_writerfront.c', 'z_mexdlg_native.c')
    sources = [a for a in command if Path(a.replace('\\', '/')).name in names]
    if len(sources) != 1 or '-DCTRPORT_TARGET_O3DS' not in command or '-DENABLE_WAD16' not in command:
        assert not check, 'Check-only requires UNDERTALE Old writer flags'
        return run(delegate + command)
    assert '-c' in command and command.count('-o') == 1
    source = sources[0]
    output = Path(command[command.index('-o') + 1])
    writer = Path(source.replace('\\', '/')).name == 'z_writerfront.c'
    if writer:
        selected_route = writer_route(source)
        writer_sha256 = hashlib.sha256(Path(source).read_bytes()).hexdigest()
        assert '-Os' in command and '-fno-tree-switch-conversion' in command and '-fno-jump-tables' in command
    original = output.with_name(output.stem + '_mexdlg0.s')
    emit = list(command)
    emit[emit.index('-c')] = '-S'
    emit[emit.index('-o') + 1] = str(original)
    # Debug directives do not affect machine code; omit them to keep the
    # instruction-pattern guard independent of source-file path spellings.
    if run(delegate + emit + ['-g0']):
        return 1
    text = original.read_text(encoding='utf-8')
    if writer:
        text, receipt = selected_route(text, writer_sha256=writer_sha256)
        if writer_sha256 in (TEXTSHIP_WRITER_SHA256, CHOICE_WRITER_SHA256):
            text = route_smooth_emit(text)
            receipt['smooth_writer_emit_calls'] = 2
        if writer_sha256 == CHOICE_WRITER_SHA256:
            text = route_choice(text, receipt)
        receipt['writer_source_sha256'] = writer_sha256
    else:
        # This new object has no old placement. Keep even a compiler-created
        # literal or outlined inline helper out of warm text and constants.
        text = re.sub(r'(?m)^(\s*\.section\s+)\.rodata[\w.]*', r'\1.rodata_mexdlg', text)
        text = re.sub(r'(?m)^(\s*\.section\s+)\.text[\w.]*', r'\1.text_mexdlg', text)
        text = re.sub(r'(?m)^\s*\.text\s*$', '\n .section .text_mexdlg,"ax",%progbits', text)
        receipt = dict(new_object=True, heap_bytes=0)
    if check:
        print('MEXDLG WRITER CHECK PASS')
        return 0
    patched = output.with_name(output.stem + '_mexdlg1.s')
    with patched.open('w', encoding='utf-8', newline='\n') as stream:
        stream.write(text)
    assemble, n = [command[0]], 1
    while n < len(command):
        arg = command[n]
        if arg in ('-MF', '-MT', '-MQ', '-o'):
            n += 2
            continue
        if arg not in ('-MD', '-MMD', '-MP', '-c') and arg != source:
            assemble.append(arg)
        n += 1
    status = run(assemble + ['-Wa,--fatal-warnings', '-x', 'assembler', '-c', str(patched), '-o', str(output)])
    receipt.update(exit=status, source=source, patched_assembly_sha256=hashlib.sha256(text.encode()).hexdigest())
    output.with_name(output.stem + '_mexdlg.json').write_text(json.dumps(receipt, indent=2) + '\n')
    return status


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
