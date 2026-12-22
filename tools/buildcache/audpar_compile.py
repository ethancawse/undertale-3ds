"""Append ctr_audio_system.c's Sans music and sound duplicate bodies and route their calls.

Every other instruction stays as GCC emitted it. Unexpected or ambiguous compiler
output fails before assembly.
"""
import json
from pathlib import Path
import re
import subprocess
import sys

MARKER = '--audpar-compiler'


def run(command):
    return subprocess.run(command, stdin=subprocess.DEVNULL, timeout=14400).returncode


def selected(command):
    sources = [arg for arg in command if arg.replace('\\', '/').endswith('/ctr_audio_system.c')]
    return len(sources) == 1 and all(arg in command for arg in (
        '-DENABLE_WAD16', '-D__3DS__', '-DNDEBUG', '-O2'))


def route_sfx_duplicate(text, packed):
    """Replace instructions only at the confirmed rejection path."""
    bodies = list(re.finditer(r'^usInstall:\n.*?^\s*\.size\s+usInstall,[^\n]*\n', text, re.M | re.S))
    assert len(bodies) == 1, 'expected one sound-plan install body'
    body, = bodies
    instructions = list(re.finditer(r'^\t([a-z]+)\t([^\n]+)$', body[0], re.M))
    sequence = [(m[1], m[2]) for m in instructions]
    discard = [('ldr', 'r0, [r5, #28]'), ('bl', 'linearFree'), ('ldr', 'r3, [r6, #2220]'),
               ('add', 'r3, r3, #1'), ('str', 'r3, [r6, #2220]')]
    sites = [i for i, op in enumerate(sequence) if op == ('bl', 'linearFree')]
    assert len(sites) == 1 and sites[0] > 0, 'expected one WAV discard'
    start = sites[0] - 1
    assert sequence[start:start + len(discard)] == discard, 'WAV discard register or counter changed'
    edits = [(instructions[start], 'mov\tr0, r5'), (instructions[start + 1], 'bl\tCtrSfxdup_freeWav'),
             (instructions[start + 3], 'add\tr3, r3, r0')]
    pack_sites = [i for i, op in enumerate(sequence) if op == ('bl', 'apFinish')]
    assert len(pack_sites) == int(packed), 'unexpected sound-pack install call inventory'
    if packed:
        edits.append((instructions[pack_sites[0]], 'bl\tCtrSfxdup_finishPack'))
    for instruction, replacement in reversed(sorted(edits, key=lambda edit: edit[0].start())):
        start, end = body.start() + instruction.start(1), body.start() + instruction.end()
        text = text[:start] + replacement + text[end:]
    return text


def append_sans_music(text, raw, *, sound_duplicates=False):
    """Append the new ARM bodies and route only the original call operands.

    The same assembler resolves the late bodies' references to the original
    private audio symbols.
    """
    from importlib.util import module_from_spec, spec_from_file_location
    spec = spec_from_file_location('sfxlate_object', Path(__file__).with_name('sfxlate_object.py'))
    module = module_from_spec(spec)
    spec.loader.exec_module(module)
    allowed = {'.text_sansmusic', '.rodata_sansmusic_in_text'}
    if sound_duplicates:
        allowed.update({'.text_sfxdup', '.rodata_sfxdup'})
    late = module.selected_assembly(raw, allowed)
    # Both compiles number their temporary labels independently.
    late = re.sub(r'(?<![\w.])\.L(\w+)', r'.LsansMusic_\1', late)

    routes = (
        (('openStream',), ('CtrDecoder_startReadAhead',), 'CtrSansMusic_streamReadAhead'),
        (('beginStreamVoice', 'startStream'), ('castnextPublish',), 'CtrSansMusic_publish'),
        (('flowhitchShed',), ('flowendSongDrop',), 'CtrSansMusic_shedSongs'),
        (('CtrAudioSystem_chainStopFlowhitch',), ('__real_CtrReadAhead_shutdown',), 'CtrSansMusic_shutdownRings'),
        (('CtrRenderer_chainFlowhitch',), ('Thinart_slotPrefetch', 'CtrBottomframe_prefetchRoom',
                                          '__real_CtrRenderer_prefetchRoom'), 'CtrSansMusic_room'),
        (('__wrap_CtrDecoder_openFile',), ('flowendSongTake',), 'CtrSansMusic_take'),
        (('CtrAudioSystem_chainNoteLater',), ('loadclassAhead',), 'CtrSansMusic_ahead'),
    )
    found = []
    for callers, targets, new in routes:
        callers = '|'.join(map(re.escape, callers))
        targets = '|'.join(map(re.escape, targets))
        body = re.compile(r'^(' + callers + r'):\n.*?^[ \t]*\.size[ \t]+\1,[^\n]*\n', re.M | re.S)
        branch = re.compile(r'^([ \t]*b(?:l)?[ \t]+)(' + targets + r')([ \t]*)$', re.M)
        matches = [(m, b) for m in body.finditer(text) for b in branch.finditer(m[0])]
        assert len(matches) == 1, ('unqualified Sans music call', new, len(matches))
        m, b = matches[0]
        start, end = m.start() + b.start(2), m.start() + b.end(2)
        text = text[:start] + new + text[end:]
        found.append((m[1], b[2], new))
    return text + '\n' + late, found


def main(args):
    split = args.index(MARKER)
    delegate, command = [arg for arg in args[:split] if arg], args[split+1:]
    if not selected(command):
        return run(delegate+command)
    assert '-c' in command and command.count('-o') == 1
    source = next(arg for arg in command if arg.replace('\\', '/').endswith('/ctr_audio_system.c'))
    output = Path(command[command.index('-o')+1])
    original, routed = output.with_name('audpar0.s'), output.with_name('audpar1.s')
    emit = list(command)
    emit[emit.index('-c')] = '-S'
    emit[emit.index('-o')+1] = str(original)
    status = run(delegate+emit)
    if status:
        return status
    text, receipt = original.read_text(encoding='utf-8'), {}
    if {'-DCTRPORT_SANS_MUSIC_FROZEN', '-DCTRPORT_HAVE_TREMOR'} <= set(command):
        sans_raw = output.with_name('sansmusic0.s')
        sans_emit = list(emit)
        sans_emit[sans_emit.index('-o') + 1] = str(sans_raw)
        sans_emit = [arg for arg in sans_emit if arg not in ('-MD', '-MMD')]
        for flag in ('-MF', '-MT', '-MQ'):
            if flag in sans_emit:
                index = sans_emit.index(flag)
                del sans_emit[index:index + 2]
        status = run(sans_emit + ['-DCTRPORT_SANS_MUSIC_BODY', '-DCTRPORT_SFXDUP_BODY', '-g0', '-fno-section-anchors',
                                  '-fno-jump-tables', '-fno-tree-switch-conversion'])
        if status:
            return status
        text = route_sfx_duplicate(text, '-DCTRPORT_ADPCM_SFXPACK' in command)
        text, receipt['sans_music_routes'] = append_sans_music(
            text, sans_raw.read_text(encoding='utf-8'), sound_duplicates=True)
        receipt['sound_duplicate_route'] = True
    if '-DCTRPORT_AUDIOBOOST' in command:
        import importlib.util
        helper = Path(__file__).with_name('sfxlate_boost_destroy.py')
        spec = importlib.util.spec_from_file_location('sfxlate_boost_destroy', helper)
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        text = module.retarget_system_free(text)
        receipt['boost_destroy_target'] = 'CtrAudioBoost_free'
    with routed.open('w', encoding='utf-8', newline='\n') as stream:
        stream.write(text)
    assemble, index = [command[0]], 1
    while index < len(command):
        arg = command[index]
        if arg in ('-MF', '-MT', '-MQ', '-o'):
            index += 2
            continue
        if arg not in ('-MD', '-MMD', '-MP', '-c') and arg != source:
            assemble.append(arg)
        index += 1
    status = run(assemble+['-Wa,--fatal-warnings', '-x', 'assembler', '-c', str(routed), '-o', str(output)])
    receipt.update(exit=status)
    output.with_name('audpar.json').write_text(json.dumps(receipt, indent=2)+'\n')
    print('audpar call routes: '+json.dumps(receipt), flush=True)
    return status


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
