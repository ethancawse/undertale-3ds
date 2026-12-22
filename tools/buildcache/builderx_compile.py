"""Keep original menu, settings and chapter slots while routing to appended helpers.

Call routes change only named operands. Retired settings entries replace one ARM instruction with a tail branch.
Full layout and decoded-call audits verify the emitted result independently.
"""
from pathlib import Path
import json
import re
import subprocess
import sys

MARKER = '--builderx-compiler'
CONDITION = r'(?:eq|ne|cs|cc|mi|pl|vs|vc|hi|ls|ge|lt|gt|le|al)?'


def route(text, source, chapter_prefix='BxN'):
    aliases, counts = [], {}
    if source == 'ctr_optmenu.c':
        rows = re.findall(r'(?m)^(optRowMain(?:\.constprop\.\d+)?):$', text)
        assert len(rows) == 1, ('Unqualified options-row ABI', rows)
        assert not re.search(r'(?m)^optRowMain\.(?:isra|part)\.', text), 'Row ABI changed'
        entries = [(rows[0], 'Bx_menuRow', 'Bx_menuRowOriginal'),
                   ('optActivate', 'Bx_menuActivate', 'Bx_menuActivateOriginal'),
                   # The main page's keys and draw go through the 3DS Options page (CtrOpt3ds_*, z_battletouch.c's end),
                   # which calls the originals; optRow and the menu's state by name only.
                   ('optKeys', 'CtrOpt3ds_keys', 'CtrOptbattle_keysOriginal'),
                   ('optCompose', 'CtrOpt3ds_compose', 'CtrOptbattle_composeOriginal'),
                   ('optRow', None, 'CtrOptbattle_row'),
                   ('opt', None, 'CtrOptbattle_state')]
    elif source == 'main.c':
        assert chapter_prefix in ('BxN', 'BxO')
        entries = [('CtrChapters_init', chapter_prefix + '_init', None),
                   ('Runner_create', chapter_prefix + '_create', None),
                   ('CtrChapters_takeGameChange', chapter_prefix + '_change', None)]
    else:
        assert source == 'z_builderx_chapters.c'
        entries = [('CtrDataVersion_check', 'Bx_preflightCheck', None)]
    for name, target, alias in entries:
        if alias:
            assert len(re.findall(r'(?m)^' + re.escape(name) + r':$', text)) == 1, name
            aliases.append('\t.global ' + alias + '\n\t.set ' + alias + ', ' + name)
        if target is None:
            continue
        pattern = r'(?m)^([ \t]+b(?:l)?' + CONDITION + r'[ \t]+)' + re.escape(name) + r'(\(PLT\))?([ \t]*(?:@[^\n]*)?)$'
        text, count = re.subn(pattern, lambda m: m[1] + target + (m[2] or '') + m[3], text)
        assert count == 1, ('Unexpected cold caller count', name, count)
        counts[name] = dict(target=target, calls=count)
    return text + '\n' + '\n'.join(aliases) + '\n', counts


def run(command):
    return subprocess.run(command, stdin=subprocess.DEVNULL, timeout=14400).returncode


def emit_assembly(delegate, command, output, old_guard):
    if old_guard and any(arg.replace('\\', '/').endswith('/vine_old_observer_compile.py') for arg in delegate):
        # The Old renderer launcher needs its normal -c input so it can generate and route assembly itself.
        # Compose our three redirects after that pass, preserving all of its settings/renderer operands.
        linked = output.with_suffix('.vine-linked.s')
        receipt = output.with_suffix('.vine-routing.json')
        linked.unlink(missing_ok=True)
        receipt.unlink(missing_ok=True)
        result = run(delegate + command)
        if result:
            return result, None
        metadata = json.loads(receipt.read_text(encoding='utf-8'))
        assert metadata['exit'] == 0 and not metadata['helper_command'], 'Expected Old main assembly pass'
        assert Path(metadata['files']['linked']).resolve() == linked.resolve(), 'Wrong delegate assembly'
        return 0, linked.read_text(encoding='utf-8')
    original_file = output.with_suffix('.builderx-original.s')
    original = list(command)
    original[original.index('-c')] = '-S'
    original[original.index('-o') + 1] = str(original_file)
    result = run(delegate + original)
    return result, None if result else original_file.read_text(encoding='utf-8')


def main(args):
    split = args.index(MARKER)
    delegate, command = [arg for arg in args[:split] if arg], args[split + 1:]
    candidates = [arg for arg in command if arg.replace('\\', '/').endswith(
        ('/ctr_optmenu.c', '/z_builderx_chapters.c', '/main.c', '/z_smalltext.c'))]
    new_guard = bool(candidates and candidates[0].replace('\\', '/').endswith('/main.c') and
                     '-DENABLE_WAD17' in command and '-DCTRPORT_TARGET_N3DS' in command)
    old_guard = bool(candidates and candidates[0].replace('\\', '/').endswith('/main.c') and
                     '-DENABLE_WAD17' in command and '-DCTRPORT_TARGET_O3DS' in command)
    if (not candidates or ('-DENABLE_WAD17' in command and not (new_guard or old_guard)) or
            (candidates[0].replace('\\', '/').endswith('/main.c') and not (new_guard or old_guard)) or
            ('-DENABLE_WAD16' in command and candidates[0].replace('\\', '/').endswith('/z_builderx_chapters.c'))):
        return run(delegate + command)
    assert len(candidates) == 1 and '-c' in command and command.count('-o') == 1
    output = Path(command[command.index('-o') + 1])
    original_file = output.with_suffix('.builderx-original.s')
    routed_file = output.with_suffix('.builderx-routed.s')
    result, original_text = emit_assembly(delegate, command, output, old_guard)
    if result:
        return result
    if old_guard:
        with original_file.open('w', encoding='utf-8', newline='\n') as stream:
            stream.write(original_text)
    source = Path(candidates[0]).name
    if source == 'z_smalltext.c':
        assert '-DENABLE_WAD16' in command, 'Smoothing settings route is UNDERTALE-only'
        text, counts = route_smoothing_settings(original_text)
    else:
        text, counts = route(original_text, source, 'BxO' if old_guard else 'BxN')
    if ('-DENABLE_WAD16' in command and '-DENABLE_WAD17' not in command
            and Path(candidates[0]).name == 'ctr_optmenu.c'):
        text, counts['optbugs'] = route_optbugs(text)
        text, counts['smoothing'] = route_smoothing_menu(text)
    with routed_file.open('w', encoding='utf-8', newline='\n') as stream:
        stream.write(text)
    assemble, i = [command[0]], 1
    while i < len(command):
        arg = command[i]
        if arg in ('-MF', '-MT', '-MQ', '-o'):
            i += 2
            continue
        if arg not in ('-MD', '-MMD', '-MP', '-c') and arg not in candidates:
            assemble.append(arg)
        i += 1
    assemble += ['-x', 'assembler', '-c', str(routed_file), '-o', str(output)]
    result = run(assemble)
    output.with_suffix('.builderx-routing.json').write_text(json.dumps(dict(source=candidates[0],
        calls=counts, exit=result, original=str(original_file), routed=str(routed_file)), indent=2) + '\n')
    print('Builder cold call operands: ' + json.dumps(counts), flush=True)
    return result


def route_optbugs(text):
    """Two Options-only operands; leave the original call graph and pools intact."""
    rows = re.findall(r'(?m)^(optRowSmooth(?:\.constprop\.\d+)?):$', text)
    assert len(rows) == 1 and not re.search(r'(?m)^optRowSmooth\.(?:isra|part)\.', text), 'smoothing row ABI changed'
    edges = (('optRow', rows[0], 'CtrOptbugs_smoothRow', 'CtrOptbugs_smoothOriginal'),
             ('optCompose', 'optPreview', 'CtrOptbugs_preview', 'CtrOptbugs_previewOriginal'))
    mapped = ('CtrOptmenu_smoothingRow', 'CtrOptmenu_smoothingPreview')
    present = tuple(bool(re.search(r'(?m)^' + name + r':$', text)) for name in mapped)
    assert present in ((False, False), (True, True)), 'incomplete Smoothing row mapping'
    if all(present):
        edges = tuple((caller, old, new, alias) for (caller, old, _, alias), new in zip(edges, mapped))
    before, edits = text, []
    for caller, old, new, alias in edges:
        originals = list(re.finditer(r'(?ms)^' + re.escape(old) + r':\n(.*?)^\s*\.size\s+' + re.escape(old) + r',', text))
        assert len(originals) == 1, ('smoothing original inventory', old)
        # Both originals call an ordinary external function, so callers cannot
        # rely on extra scratch-register preservation from a private leaf clone.
        contract = 'CtrSmooth_get' if caller == 'optRow' else 'CtrSmooth_preview'
        assert re.search(r'(?m)^\s*bl\s+' + contract + r'(?:\(PLT\))?\s*$', originals[0][1]), 'smoothing scratch ABI changed'
        if caller == 'optRow':
            assert re.search(r'(?m)^\s*cmp\s+r0,\s*#4\s*$', originals[0][1])
            assert re.search(r'(?m)^\s*mov\s+r\d+,\s*r1\s*$', originals[0][1])
        bodies = list(re.finditer(r'(?ms)^' + caller + r':\n.*?^\s*\.size\s+' + caller + r',[^\n]*', text))
        assert len(bodies) == 1, ('smoothing caller inventory', caller)
        body = bodies[0]
        calls = list(re.finditer(r'(?m)^([ \t]+b(?:l)?' + CONDITION + r'[ \t]+)(?P<target>' +
                                 re.escape(old) + r')(?:\(PLT\))?[ \t]*$', body[0]))
        assert len(calls) == 1, ('smoothing call inventory', caller, old)
        call = calls[0]
        edits.append((body.start() + call.start('target'), body.start() + call.end('target'), old, new))
    for start, end, old, new in sorted(edits, reverse=True):
        text = text[:start] + new + text[end:]
    restored = text
    for start, end, old, new in sorted(edits):
        assert restored[start:start + len(new)] == new
        restored = restored[:start] + old + restored[start + len(new):]
    assert restored == before, 'non-operand smoothing assembly change'
    aliases = ['\t.global ' + alias + '\n\t.set ' + alias + ', ' + old for _, old, _, alias in edges]
    return text + '\n' + '\n'.join(aliases) + '\n', dict(calls=2, aliases=2,
        edges=[dict(caller=c, old=o, new=n, alias=a) for c, o, n, a in edges])


def assembly_body(text, name):
    pattern = r'(?ms)^' + re.escape(name) + r':\n.*?^\s*\.size\s+' + re.escape(name) + r',.*?$'
    bodies = list(re.finditer(pattern, text))
    assert len(bodies) == 1, ('Smoothing function inventory', name, len(bodies))
    return bodies[0]


def route_smoothing_menu(text):
    """Keep the compiled graph while redirecting Smoothing at its live call sites."""
    edges = (
        ('fpsghostActivate', 'Bx_menuActivate', 'CtrOptmenu_smoothingActivate'),
        ('mfActivate', 'Bx_menuActivate', 'CtrOptmenu_smoothingActivate'),
        ('CtrMidfight_markSubpage', 'mfPendingSubpage', 'optSmoothingPending'),
        ('CtrOptmenu_helpText', 'optRecommendedHelp', 'optRecommendedNumbers'),
        ('optHoldTick', 'optHoldMoves', 'optSmoothingHoldMoves'),
    )
    for caller, old, target in edges:
        assembly_body(text, target)
        body = assembly_body(text, caller)
        pattern = (r'(?m)^([ \t]+b(?:l)?' + CONDITION + r'[ \t]+)' + re.escape(old) +
                   r'(?=(?:\(PLT\))?[ \t]*(?:@[^\n]*)?$)')
        patched, count = re.subn(pattern, lambda call: call[1] + target, body[0])
        assert count == 1, ('Smoothing call inventory', caller, old, count)
        text = text[:body.start()] + patched + text[body.end():]
    return text, [dict(caller=caller, old=old, target=target) for caller, old, target in edges]


def route_smoothing_settings(text):
    """Retarget the frozen ARM entries without changing their instruction count or pools."""
    assert re.search(r'(?m)^\s*\.arm\s*$', text) and not re.search(r'(?m)^\s*\.thumb\s*$', text)
    entries = (
        ('stResolve', 'stResolveNumbers'),
        ('CtrArgui_chainSaveEditsSmalltext', 'stSaveEditsNumbers'),
        ('CtrSmooth_get', 'stGetNumbers'),
        ('CtrSmooth_set', 'stSetNumbers'),
    )
    for old, target in entries:
        assembly_body(text, target)
        body = assembly_body(text, old)
        first = re.search(r'(?m)^[ \t]+([a-z][a-z0-9.]*)(?:[ \t]+[^\n]*)?$', body[0])
        assert first and first[1] == 'push', ('Smoothing ARM entry changed', old)
        start, end = body.start() + first.start(), body.start() + first.end()
        text = text[:start] + '\tb\t' + target + text[end:]
    return text, {old: dict(target=target, instructions=1) for old, target in entries}


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
