"""Route z_loadscreen.c's two loading-swap calls to the startup cover."""
from pathlib import Path
import re
import subprocess
import sys

MARKER = '--loadgame-compiler'


def run(command):
    return subprocess.run(command, stdin=subprocess.DEVNULL, timeout=14400).returncode


def main(args):
    split = args.index(MARKER)
    delegate, command = [a for a in args[:split] if a], args[split+1:]
    sources = [a for a in command if a.replace('\\', '/').endswith('/z_loadscreen.c')]
    if (not sources or '-DNDEBUG' not in command or '-DENABLE_WAD16' not in command
            or '-DCTRPORT_NO_BOTTOMFRAME' in command):
        return run(delegate+command)
    assert len(sources) == 1 and command.count('-o') == 1 and '-c' in command
    source = sources[0]
    output = Path(command[command.index('-o')+1])
    original, routed = output.with_suffix('.loadgame0.s'), output.with_suffix('.loadgame1.s')
    emit = list(command)
    emit[emit.index('-c')] = '-S'
    emit[emit.index('-o')+1] = str(original)
    status = run(delegate+emit)
    if status:
        return status
    with routed.open('w', encoding='utf-8', newline='\n') as stream:
        stream.write(route_startup_cover(original.read_text(encoding='utf-8')))
    assemble, index = [command[0]], 1
    while index < len(command):
        arg = command[index]
        if arg in ('-MF', '-MT', '-MQ', '-o'):
            index += 2
            continue
        if arg not in ('-MD', '-MMD', '-MP', '-c') and arg != source:
            assemble.append(arg)
        index += 1
    return run(assemble+['-Wa,--fatal-warnings', '-x', 'assembler', '-c', str(routed), '-o', str(output)])


def route_startup_cover(text):
    """Only two decoded call operands in the loading-swap body change."""
    body = list(re.finditer(r'^Loadgame_swap:\n.*?^\s*\.size\s+Loadgame_swap,[^\n]*', text, re.M | re.S))
    assert len(body) == 1, 'startup cover caller inventory'
    original = body[0][0]
    routed = original
    for old, new in (('__real_gfxScreenSwapBuffers', 'CtrLoadscreen_coverTopSwap'),
                     ('CtrScreens_pacerShow', 'CtrLoadscreen_coverBottomSwap')):
        assert re.search(r'(?m)^' + new + ':$', text), 'missing startup cover adapter'
        pattern = r'(?m)^([ \t]+b(?:l)?(?:eq|ne|cs|cc|mi|pl|vs|vc|hi|ls|ge|lt|gt|le|al)?[ \t]+)' + old + r'((?:\(PLT\))?[ \t]*)$'
        routed, count = re.subn(pattern, lambda m: m[1] + new + m[2], routed)
        assert count == 1, ('startup cover call inventory', old, count)
    restored = routed.replace('CtrLoadscreen_coverTopSwap', '__real_gfxScreenSwapBuffers').replace(
        'CtrLoadscreen_coverBottomSwap', 'CtrScreens_pacerShow')
    assert restored == original, 'non-operand startup cover change'
    return text[:body[0].start()] + routed + text[body[0].end():]


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
