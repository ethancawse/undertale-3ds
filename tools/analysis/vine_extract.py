"""Keep main's renderer assembly and add only the retention late sections.

The ordinary pass sees no retention C code. A second pass supplies types and
inline context to ctr_flowery_late.inc; *none* of that pass's original bodies
or ordinary data sections is retained. Existing calls/pointers are routed to
late dispatchers after GCC, preserving all original instruction counts.
The full-layout and original-text byte gates independently verify the result.
"""
from pathlib import Path
import hashlib
import json
import re
import subprocess
import sys

ENTRIES = ('drawSurfaceImpl', 'clearBoundTarget', 'flushLazy', 'deferSurfaceFree',
           'skipRecOp', 'skipSync', 'ctrSurfaceSetPixels', 'skipClearScreen', 'CtrTextures_destroy')
PREFIX = 'Flowery_dispatch_'
WRAPPER = 'Flowery_wrap_'
CONDITION = r'(?:eq|ne|cs|cc|mi|pl|vs|vc|hi|ls|ge|lt|gt|le|al)?'
LATE = re.compile(r'^\.(?:text|rodata|data|bss)\.late\.perfflowery$')
LATE_LANES = {'dlgtop4': re.compile(r'^\.aacout\.(?:text|rodata)\.dlgtop4$|^\.text\.late\.dlgtop4$|^\.bss\.dlgtop4$|^\.text_dlgretire_late$|^\.text_dlgcloseblack_late$|^\.aacout\.text\.latereclaim_dlg$'),
              'splitall_g100_corner': re.compile(r'^\.text_splitall_g100_corner$|^\.text_splitall_undyne_corner$|^\.text_splitall_undyne_guard$|^\.bss_splitall_g100_corner$'),
              'stockfade': re.compile(r'^\.(?:text_stockfade|text_touchorig_stockfade)$'),
              'dlgflash': re.compile(r'^\.text_dlgflash$|^\.rodata\.dlgflash_in_text$|^\.data_dlgflash$'),
              'dlgwhite': re.compile(r'^\.text_dlgwhite$'),
              'promonotice': re.compile(r'^\.text_promonotice$'),
              'neonx': re.compile(r'^\.text\.hot\.neonx$|^\.text\.neonx_cold$|^\.(?:rodata|data|bss)\.neonx$'),
              # smoothold's call wrappers and their table (ctr_renderer.c's end; utwindow_compile.py's route_smoothold).
              'smoothold': re.compile(r'^\.text_smoothold$|^\.data_smoothold$'),
              'textship': re.compile(r'^\.(?:text|rodata)_textship$|^\.bss\.textship_late$'),
              # smartcompact E2 (ctr_renderer.c's helper-only CtrSmartcompact_outside); utwindow_compile.py checks it.
              'smartcompact': re.compile(r'^\.text_smartcompact$'),
              # seamavg: ctr_renderer.c's helper-only CtrSeamavg_ensureTilesBut; utwindow_compile.py's route_seamavg checks it.
              'seamavg': re.compile(r'^\.text_seamavg$'),
              'rend2': re.compile(r'^\.text_rend2$'),
              # smartgate: ctr_renderer.c's helper-only CtrSmartgate_thinruleAveraged; route_smartgate checks it.
              'smartgate': re.compile(r'^\.text_smartgate$'),
              'magicrow': re.compile(r'^\.(?:(?:text|rodata)_magicrow|text_undynecrisp|rodata_undynecrisp_in_text)$'),
              # asgsmart's fold (ctr_gameoverscreen.inc's UT_COLD_TEXT(asgfuse): .aacout.text.asgfuse on Old,
              # .text_asgfuse on New) comes with the game-over unit's sections; utwindow_compile.py checks and installs it.
              # deathheart: .text_gameoverlate / .rodata_gameoverlate, the unit's appended late section.
              # gosplit: .text_gosplit / .rodata_gosplit / .bss_gosplit, the Split Game Over's post-camera area.
              'gameoverscreen': re.compile(r'^\.(?:text|rodata|bss)_gameoverscreen$|^\.(?:text|bss)_gameoverwait$|^\.(?:text|rodata)_gameoverlate$|^\.text_touchorig_gameover$|^\.text_utfix1130$|^\.text_asgfuse$|^\.aacout\.text\.asgfuse$|^\.(?:text|rodata|bss)_gosplit$'),
              'perfflowery': re.compile(r'^\.(?:text|rodata|data|bss)\.late\.perfflowery$|^\.text\.drpix_late$'),
              # DELTARUNE New's tower face retention (vine_new_retain.inc), its own late sections, and the
              # Azahar-only free of the tower textures there (cnTowerFree, its own line in late_reserve.ld), the
              # tower cuts, their test words and tshare (the shared depth texture's wait for VRAM; all on their own
              # lines, last in late_reserve.ld), and the lazy surface hand-off splits (vine_titancpu.inc) and the
              # typed regions' draw_surface_part repeats, on their own lines too, and sharebuf
              # (ctr_renderer_sharebuf.inc, built with CTRPORT_SHAREBUF only) and the _g2_ sections, then
              # the draw_surface_part_ext session (Knight_stripDrawExt), last in late_reserve.ld, then
              # the clears line logged once a room visit (sbLogClearsRoom and its state).
              'flowergpu': re.compile(r'^\.(?:text|rodata|data|bss)\.late\.flowergpu$|^\.text\.climbnoise_late$'
                                      r'|^\.text\.flowerhw_late$|^\.rodata\.flowerhw_late$|^\.bss\.flowerhw_late$'
                                      r'|^\.text_flowerhw_tail$|^\.(?:text|rodata|bss)\.tshare_late$'
                                      r'|^\.(?:text|bss)\.titancpu_late$|^\.text\.titancpu_tail$'
                                      r'|^\.(?:text|rodata|bss)\.sharebuf(?:_g2)?_late$'
                                      r'|^\.text_knightgpu_dspe$|^\.(?:text|bss)_titancpu_g2log$'
                                      r'|^\.text_flowerhw_vrgen$|^\.text_titancpu_lf$')}
sha = lambda text: hashlib.sha256(text.encode()).hexdigest()


_SECTION_PREFIXES = ('.section', '.pushsection', '.popsection', '.text', '.data', '.bss')
_SECTION_DIRECTIVE = re.compile(r'\.(pushsection|section)\s+([^,\s]+)')
_POPSECTION = re.compile(r'\.popsection\b')
_PLAIN_SECTION = re.compile(r'\.(?:text|data|bss)\b')
_DEBUG_DIRECTIVE = re.compile(r'\.(?:file|loc|cfi_\w+)\b')
_DECLARATION = re.compile(r'\s*\.(?:global|weak|type)\s+([\w.]+)(?:\s|,|$)')


_SECTION_NAMES = re.compile(r'(?m)^[ \t]*\.(?:push)?section[ \t]+([^,\s]+)')
_LABEL = re.compile(r'(?m)^[ \t]*([\w.]+):')
_FUNCTION_SECTION = re.compile(r'\.text\.(?:(?:unlikely|startup|exit|hot)\.)?(.+)')
_COLD_PART = re.compile(r'\.cold(?:\.\d+)?$')


def dropped_code(code, labels, ordinary):
    """Find dropped code the ordinary pass doesn't supply, by function label or explicit section name."""
    known_sections = set(_SECTION_NAMES.findall(ordinary)) | {'.text', '.data', '.bss'}
    known_labels = set(_LABEL.findall(ordinary))
    lost = []
    for name in code:
        fn = _FUNCTION_SECTION.fullmatch(name)
        if fn and any(_COLD_PART.sub('', label) == fn[1] for label in labels.get(name, ())):
            # A GCC function section (including a cold fragment) may move or disappear in the ordinary pass.
            # Its section name alone is not evidence that the ordinary pass emitted the function.
            if fn[1] in known_labels:
                continue
        elif name in known_sections:
            continue
        lost.append(name)
    return sorted(lost)


def late_sections(text, lane='perfflowery', *, ordinary=None, where=''):
    """Take only explicit late sections, without colliding local GCC labels.

    If given the ordinary pass's assembly, fail by name on dropped code that it does not supply.
    """
    output, selected, stack, kinds = [], False, [], set()
    current, code, labels = '.text', set(), {}
    for line in text.splitlines():
        directive = line.lstrip()
        if not directive.startswith('.'):
            if selected:
                output.append(line)
            elif ordinary is not None:
                if directive.endswith(':'):
                    labels.setdefault(current, set()).add(directive[:-1])
                elif directive and not directive.startswith('@'):
                    code.add(current)
            continue
        # Debug directives and ordinary labels cannot change the section.
        if directive.startswith(_SECTION_PREFIXES):
            section = _SECTION_DIRECTIVE.match(directive)
            if section:
                if section[1] == 'pushsection':
                    stack.append((selected, current))
                current = section[2]
                selected = bool(LATE_LANES[lane].fullmatch(section[2]))
                if selected:
                    kinds.add(section[2])
            elif _POPSECTION.match(directive):
                assert stack, 'Unbalanced helper section stack'
                old = selected
                selected, current = stack.pop()
                if old:
                    output.append(line)
                continue
            elif _PLAIN_SECTION.match(directive):
                selected = False
                current = _PLAIN_SECTION.match(directive)[0]
        if selected and not _DEBUG_DIRECTIVE.match(directive):
            output.append(line)
    if ordinary is not None:
        lost = dropped_code(code, labels, ordinary)
        assert not lost, ('%s: the %s pass would drop code in %s: neither kept by LATE_LANES[%r] nor in the ordinary '
                          'pass' % (where, lane, ', '.join(lost), lane))
    assert not stack and ('.text.hot.neonx' if lane == 'neonx' else '.aacout.text.dlgtop4' if lane == 'dlgtop4' else '.text_'+lane if lane in ('dlgwhite','dlgflash','gameoverscreen','promonotice','smoothold','textship','smartcompact','seamavg','smartgate','splitall_g100_corner','magicrow','stockfade','rend2') else '.text.late.'+lane) in kinds
    result = '\n'.join(output)+'\n'
    # GCC can emit .global/.type immediately before switching to an object's
    # section. Preserve declarations for retained definitions wherever they
    # appeared, without importing declarations for discarded definitions.
    labels = set(_LABEL.findall(result))
    declarations = []
    for line in text.splitlines():
        declared = line.lstrip().startswith('.') and _DECLARATION.match(line)
        if declared and declared[1] in labels:
            declarations.append(line)
    result = '\n'.join(declarations)+'\n'+result
    # A reference to an ordinary rodata/debug label is not silently retained.
    # Give it an explicit late declaration in C instead.
    definitions = set(re.findall(r'(?m)^(\.L[\w.]+):', result))
    # GCC section anchors use .set rather than label syntax. Accept only
    # definitions already retained inside a named late section; references
    # to anchors in ordinary sections must still fail below.
    definitions.update(re.findall(r'(?m)^\s*\.(?:set|equ)\s+(\.L[\w.]+)\s*,', result))
    references = set(re.findall(r'(?<![\w.])(\.L[\w.]+)\b', result))
    assert references <= definitions, ('Late code references excluded local labels', sorted(references-definitions))
    # A function-scope object (triedFrame.120) has a pass-local number: one left in an ordinary section is dropped
    # here, and its retained reference is then undefined or binds to an unrelated object of the ordinary pass.
    # Give it its own late section in C.
    named = re.compile(r'(?m)^(\w+\.\d+):')
    dropped = set(named.findall(text)) - set(named.findall(result))
    dropped &= set(re.findall(r'(?<![\w.])(\w+\.\d+)(?![\w.])', result))
    assert not dropped, ('Late code references function-scope objects outside its sections', sorted(dropped))
    prefix = '.LNeonX_' if lane == 'neonx' else '.LDlgtop4_' if lane == 'dlgtop4' else '.LDlgflash_' if lane == 'dlgflash' else '.LSmoothold_' if lane == 'smoothold' else '.LRend2_' if lane == 'rend2' else '.LFlowery_'
    result = re.sub(r'(?<![\w.])\.L([\w.]+)', lambda m: prefix + m[1], result)
    # GCC's function-scope objects (message.42, logged.43, ...) can have the
    # same assembly name as an unrelated object in the independent pass.
    objects = set(re.findall(r'(?m)^\s*\.type\s+([\w.]+),\s*%object', result))
    for name in objects:
        if '.' in name:
            result = re.sub(r'(?<![\w.])'+re.escape(name)+r'(?![\w.])', 'FloweryLocal_'+name, result)
    assert not re.search(r'(?m)^drawSurfaceImpl:', result), 'Original draw body must never be copied'
    return result, sorted(kinds)


def route(text):
    counts = {}
    for name in ENTRIES:
        if name != 'CtrTextures_destroy':
            assert len(re.findall(r'(?m)^'+name+r':$', text)) == 1, ('Missing entry', name)
            assert not re.search(r'(?m)^'+name+r'\.(?:constprop|isra|part)\.', text), ('Clone', name)
        target = PREFIX+name
        pattern = r'(?m)^([ \t]+b(?:l)?'+CONDITION+r'[ \t]+)'+name+r'(\(PLT\))?([ \t]*(?:@[^\n]*)?)$'
        text, branches = re.subn(pattern, lambda m: m[1]+target+(m[2] or '')+m[3], text)
        pattern = r'(?m)^([ \t]+\.word[ \t]+)'+name+r'([ \t]*)$'
        text, pointers = re.subn(pattern, lambda m: m[1]+target+m[2], text)
        assert branches+pointers, ('No entry uses', name)
        counts[name] = dict(branches=branches, pointers=pointers)
    return text, counts


def dispatchers():
    text = '\n.pushsection .text.late.perfflowery,"ax",%progbits\n.balign 4\n'
    for name in ENTRIES:
        target = PREFIX+name
        text += (f'.global {target}\n.type {target}, %function\n{target}:\n'
                 'ldr ip, 1f\nldr ip, [ip]\ncmp ip, #0\n'
                 f'beq {name}\nb {WRAPPER+name}\n1: .word floweryHookSwitch\n'
                 f'.size {target}, .-{target}\n')
    return text+'.popsection\n'


def run(command):
    return subprocess.run(command, stdin=subprocess.DEVNULL, timeout=14400).returncode


def main():
    args = sys.argv[1:]
    split = args.index('--')
    delegate, command = [x for x in args[:split] if x], args[split+1:]
    sources = [a for a in command if a.replace('\\', '/').endswith('/ctr_renderer.c')]
    if not sources or '-DCTRPORT_TARGET_N3DS' not in command:
        return run(delegate+command)
    assert len(sources) == 1 and '-c' in command and command.count('-o') == 1
    assert not any('CTRPORT_FLOWERY_COMPILE_LATE' in a for a in command)
    output = Path(command[command.index('-o')+1])
    files = {kind: output.with_suffix('.flowery-'+kind+'.s') for kind in ('original', 'helper', 'linked')}
    assembly = list(command)
    assembly[assembly.index('-c')] = '-S'
    assembly[assembly.index('-o')+1] = str(files['original'])
    print('Flowery: original renderer assembly pass', flush=True)
    rc = run(assembly)
    if rc:
        return rc
    helper = list(assembly)
    helper[helper.index('-o')+1] = str(files['helper'])
    # Keep the original dependency file and -MT target from the first pass.
    for option in ('-MF', '-MT', '-MQ'):
        while option in helper:
            at = helper.index(option)
            del helper[at:at+2]
    helper = [a for a in helper if a not in ('-MD', '-MMD', '-MP')]
    helper += ['-DCTRPORT_FLOWERY_COMPILE_LATE']
    print('Flowery: late helper assembly pass', flush=True)
    rc = run(helper)
    if rc:
        return rc
    original = files['original'].read_text(encoding='utf-8')
    extra, sections = late_sections(files['helper'].read_text(encoding='utf-8'))
    routed, counts = route(original)
    linked = routed+'\n'+extra+dispatchers()
    with files['linked'].open('w', encoding='utf-8', newline='\n') as stream:
        stream.write(linked)
    assemble = [command[0]]
    i = 1
    while i < len(command):
        arg = command[i]
        if arg in ('-MF', '-MT', '-MQ', '-o'):
            i += 2
            continue
        if arg in ('-MD', '-MMD', '-MP', '-c') or arg in sources:
            i += 1
            continue
        assemble.append(arg)
        i += 1
    assemble += ['-x', 'assembler', '-c', str(files['linked']), '-o', str(output)]
    rc = run(assemble)
    output.with_suffix('.flowery-routing.json').write_text(json.dumps(dict(
        entries=counts, sections=sections, compiler_command=command, helper_command=helper,
        assembly_command=assemble, files={k: str(v) for k, v in files.items()},
        original_assembly_sha256=sha(original), retained_helper_assembly_sha256=sha(extra),
        linked_assembly_sha256=sha(linked), exit=rc), indent=2)+'\n', encoding='utf-8')
    print('Flowery late entry dispatch: '+json.dumps(counts), flush=True)
    return rc


if __name__ == '__main__':
    sys.exit(main())
