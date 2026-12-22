"""Redirect layout's allocation query without changing its compiled body."""

import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from portmenu_compile import inventory

MARKER = '--shopmove-compiler'
TARGET = 'CtrShopmove_places'
TAKE_ALIAS = 'CtrShopmove_takeBase'


def rewrite(data):
    _, sections, symindex, _, symbols, pool, allocated, edges = inventory(data)
    names = [pool[symbol[0]:].split(b'\0', 1)[0].decode() for symbol in symbols]

    selected = [edge for edge in edges if edge[4] == 'lyWantPlaces18' and edge[6] == ['lyWantTwo']]
    assert len(selected) == 1, ('shopmove call inventory', selected)
    edge, = selected
    assert edge[3] in (28, 29) and edge[5] != 0, ('shopmove local helper missing', edge)
    code = sections[edge[1]]
    instruction, = struct.unpack_from('<I', data, code[4] + edge[2])
    assert instruction & 0xfe000000 == 0xea000000, 'shopmove requires an unconditional ARM branch'

    targets = [index for index, name in enumerate(names) if name == TARGET]
    assert len(targets) == 1, ('shopmove target inventory', targets)
    target_index, = targets
    target = symbols[target_index]
    assert target[3] & 15 == 2 and target[5] != 0 and target[1] % 4 == 0, 'shopmove target must be ARM code'

    clones = [index for index, name in enumerate(names)
              if symbols[index][5] != 0 and re.fullmatch(r'lyTake(?:\.isra\.\d+)?', name)]
    assert len(clones) == 1, ('shopmove take clone inventory', clones)
    clone_index, = clones
    clone = symbols[clone_index]
    assert clone[3] & 15 == 2, 'shopmove take must be a function'
    aliases = [index for index, name in enumerate(names) if name == TAKE_ALIAS]
    assert len(aliases) == 1, ('shopmove take alias inventory', aliases)
    alias_index, = aliases
    assert symbols[alias_index][5] == 0, 'shopmove take alias must be undefined'
    alias = (symbols[alias_index][0], clone[1], clone[2], 0x12, clone[4], clone[5])

    out = bytearray(data)
    struct.pack_into('<IIIBBH', out, sections[symindex][4] + 16 * alias_index, *alias)
    struct.pack_into('<I', out, edge[0] + 4, (target_index << 8) | edge[3])

    final = inventory(out)
    assert final[6] == allocated, 'shopmove allocated bytes changed'
    expected_symbols = list(symbols)
    expected_symbols[alias_index] = alias
    assert final[4] == expected_symbols, 'shopmove old defined symbols changed'
    # The alias overlaps the original clone. The caller inventory gains only
    # its additional name and relocations to the alias now resolve in the clone's section.
    actual_edges = [(*entry[:6], [name for name in entry[6] if name != TAKE_ALIAS]) for entry in final[7]]
    expected_edges = [(*entry[:5], clone[5], entry[6]) if entry[4] == TAKE_ALIAS else entry for entry in edges]
    expected_edges[edges.index(edge)] = (*edge[:4], TARGET, target[5], edge[6])
    assert actual_edges == expected_edges, 'shopmove unrelated edge changed'

    return bytes(out), dict(caller='lyWantTwo', old='lyWantPlaces18', new=TARGET,
                            allocated_bytes_changed=0, old_symbols_changed=0, changed_relocations=1,
                            take_alias=TAKE_ALIAS, take_clone=names[clone_index],
                            before_sha256=hashlib.sha256(data).hexdigest(),
                            after_sha256=hashlib.sha256(out).hexdigest())


def main(args):
    split = args.index(MARKER)
    delegate, command = [arg for arg in args[:split] if arg], args[split+1:]
    status = subprocess.run(delegate + command, stdin=subprocess.DEVNULL, timeout=14400).returncode
    if status or '-c' not in command or '-DENABLE_WAD16' not in command or '-DENABLE_WAD17' in command:
        return status
    sources = [arg for arg in command if Path(arg.replace('\\', '/')).name == 'z_layout.c']
    if not sources:
        return status
    assert len(sources) == 1 and command.count('-o') == 1
    output = Path(command[command.index('-o') + 1])
    patched, receipt = rewrite(output.read_bytes())
    output.write_bytes(patched)
    output.with_suffix('.shopmove.json').write_text(json.dumps(receipt, indent=2) + '\n', encoding='utf-8')
    print('Shopmove allocation call: ' + json.dumps(receipt), flush=True)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
