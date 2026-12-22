"""Route qualified port-menu and save-barrier branches in the compiled objects.

Keep all normal compiler/layout launchers, then append an undefined helper symbol
and retarget the qualified function's one branch relocation. Other memcpy callers,
including preview composition and diagnostic captures, keep their original edges.
The save route instead uses three defined helpers and retains the source call graph
that GCC uses to order the filesystem's sections.
"""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys

MARKER = '--portmenu-compiler'
TARGET = 'CtrPortmenu_copy'
# Dev's Options path paints its thicker border before the final memcpy. Route
# that final copy, preserving both optCopyShown and the complete border painter.
CALLERS = {'z_menuborder.c': 'CtrMenuborder_copy', 'z_scanout.c': 'CtrScanout_noticeScan'}
SAVE_SOURCE = 'ctr_file_system.c'
SAVE_CALL = 'CtrFileSystem_flush'
SAVE_ROUTES = {
    # Keep deletion and alias resolution on the original drain. They are
    # not open, rename or directory samples. queueSave can tail-call it.
    'ctrDeleteFile': None,
    'queueSave': None,
    'readQueued': None,
    'ctrFileExists': None,
    'ctrBinaryOpen': 'CtrPerf_flushSaveOpen',
    'ctrRenameFile': 'CtrPerf_flushSaveRename',
    'ctrDirectoryExists': 'CtrPerf_flushSaveDir',
    'ctrCreateDirectory': 'CtrPerf_flushSaveDir',
    'ctrDeleteDirectory': 'CtrPerf_flushSaveDir',
    'ctrListDirectory': 'CtrPerf_flushSaveDir',
}


def inventory(data):
    assert data[:7] == b'\x7fELF\x01\x01\x01', 'expected little-endian ELF32'
    header = struct.unpack_from('<16sHHIIIIIHHHHHH', data)
    assert header[1:3] == (1, 40), 'expected relocatable ARM object'
    sections = [struct.unpack_from('<10I', data, header[6] + header[11]*i) for i in range(header[12])]
    strings = sections[header[13]]
    names = data[strings[4]:strings[4]+strings[5]]
    def name(pool, offset):
        return pool[offset:].split(b'\0', 1)[0].decode()
    tables = [i for i, s in enumerate(sections) if s[1] == 2]
    assert len(tables) == 1, 'expected one symbol table'
    symindex = tables[0]
    symbols = sections[symindex]
    assert symbols[9] == 16
    strindex = symbols[6]
    strings = sections[strindex]
    pool = data[strings[4]:strings[4]+strings[5]]
    syms = [struct.unpack_from('<IIIBBH', data, off) for off in range(symbols[4], symbols[4]+symbols[5], 16)]
    allocated, edges = {}, []
    for s in sections:
        if s[2] & 2:
            key = name(names, s[0])
            assert key not in allocated
            allocated[key] = (s[1], s[2], s[3], s[5], s[8], data[s[4]:s[4]+s[5]] if s[1] != 8 else b'')
        if s[1] != 9:
            continue
        assert s[6] == symindex and s[9] == 8
        for off in range(s[4], s[4]+s[5], 8):
            address, info = struct.unpack_from('<II', data, off)
            symbol = syms[info >> 8]
            functions = [name(pool, f[0]) for f in syms if f[3] & 15 == 2 and f[5] == s[7]
                         and f[1] <= address < f[1]+f[2]]
            edges.append((off, s[7], address, info & 255, name(pool, symbol[0]), symbol[5], functions))
    return header, sections, symindex, strindex, syms, pool, allocated, edges


def rewrite(data, caller):
    h, sections, symindex, strindex, syms, pool, allocated, edges = inventory(data)
    selected = [e for e in edges if e[4] == 'memcpy' and any(n == caller or n.startswith(caller+'.') for n in e[6])]
    assert len(selected) == 1, ('unqualified menu copy inventory', caller, selected)
    edge, = selected
    assert edge[3] in (28, 29) and edge[5] == 0, ('unexpected menu copy relocation', edge)
    code = sections[edge[1]]
    instruction, = struct.unpack_from('<I', data, code[4]+edge[2])
    assert instruction & 0xfe000000 == 0xea000000, 'menu copy is not an unconditional ARM branch'
    assert TARGET.encode()+b'\0' not in pool, 'menu copy already routed'
    out = bytearray(data)
    # Append non-allocated tables rather than inserting into any existing section.
    newpool = pool + TARGET.encode()+b'\0'
    newpooloff = len(out)
    out.extend(newpool)
    out.extend(b'\0' * (-len(out) % 4))
    newsoff = len(out)
    symbols = sections[symindex]
    out.extend(data[symbols[4]:symbols[4]+symbols[5]])
    out.extend(struct.pack('<IIIBBH', len(pool), 0, 0, 0x10, 0, 0))
    struct.pack_into('<I', out, edge[0]+4, (len(syms) << 8) | edge[3])
    struct.pack_into('<I', out, h[6]+h[11]*strindex+16, newpooloff)
    struct.pack_into('<I', out, h[6]+h[11]*strindex+20, len(newpool))
    struct.pack_into('<I', out, h[6]+h[11]*symindex+16, newsoff)
    struct.pack_into('<I', out, h[6]+h[11]*symindex+20, symbols[5]+16)
    final = inventory(out)
    assert final[6] == allocated, 'allocated object bytes changed'
    expected = [(*e[:4], TARGET, 0, e[6]) if e == edge else e for e in edges]
    assert final[7] == expected, 'unqualified relocation changed'
    assert final[4][:-1] == syms, 'pre-existing symbols changed'
    return bytes(out), dict(caller=edge[6], old='memcpy', new=TARGET, relocation=edge[3],
                            allocated_bytes_changed=0, before_sha256=hashlib.sha256(data).hexdigest(),
                            after_sha256=hashlib.sha256(out).hexdigest())


def route_save_barriers(data):
    _, sections, _, _, syms, pool, allocated, edges = inventory(data)
    names = [pool[s[0]:].split(b'\0', 1)[0].decode() for s in syms]
    targets = {}
    for name in set(SAVE_ROUTES.values()) - {None}:
        indices = [i for i, symbol_name in enumerate(names) if symbol_name == name]
        assert len(indices) == 1, ('save barrier helper inventory', name, indices)
        index, = indices
        symbol = syms[index]
        assert symbol[3] == 0x12 and symbol[5] and symbol[1] % 4 == 0, ('save barrier helper ABI', name, symbol)
        targets[name] = index

    out = bytearray(data)
    expected = list(edges)
    counts = {caller: 0 for caller, target in SAVE_ROUTES.items() if target is not None}
    for i, edge in enumerate(edges):
        if edge[4] != SAVE_CALL:
            continue
        assert len(edge[6]) == 1, ('ambiguous save barrier caller', edge)
        caller, = edge[6]
        assert caller in SAVE_ROUTES, ('unexpected save barrier caller', edge)
        target = SAVE_ROUTES[caller]
        if target is None:
            continue
        instruction, = struct.unpack_from('<I', data, sections[edge[1]][4] + edge[2])
        assert edge[3] == 28 and edge[5] and instruction == 0xebfffffe, ('invalid save barrier branch', edge)
        index = targets[target]
        struct.pack_into('<I', out, edge[0] + 4, (index << 8) | edge[3])
        expected[i] = (*edge[:4], target, syms[index][5], edge[6])
        counts[caller] += 1

    assert all(counts.values()), ('missing save barrier call', counts)
    final = inventory(out)
    assert final[6] == allocated and final[4] == syms, 'save barrier changed allocated bytes or symbols'
    assert final[7] == expected, 'save barrier changed an unrelated relocation'
    return bytes(out), counts


def main(args):
    split = args.index(MARKER)
    delegate, command = [a for a in args[:split] if a], args[split+1:]
    status = subprocess.run(delegate+command, stdin=subprocess.DEVNULL, timeout=14400).returncode
    if status or '-c' not in command or '-DENABLE_WAD16' not in command or '-DENABLE_WAD17' in command:
        return status
    sources = [a for a in command if a.replace('\\', '/').rsplit('/', 1)[-1] in (*CALLERS, SAVE_SOURCE)]
    if not sources:
        return status
    assert len(sources) == 1 and command.count('-o') == 1
    output = Path(command[command.index('-o')+1])
    source = sources[0].replace('\\', '/').rsplit('/', 1)[-1]
    if source == SAVE_SOURCE:
        patched, counts = route_save_barriers(output.read_bytes())
        output.write_bytes(patched)
        print('Save barrier branches: ' + json.dumps(counts), flush=True)
        return 0
    patched, receipt = rewrite(output.read_bytes(), CALLERS[source])
    output.write_bytes(patched)
    output.with_suffix('.portmenu.json').write_text(json.dumps(receipt, indent=2)+'\n', encoding='utf-8')
    print('Port menu copy: '+json.dumps(receipt), flush=True)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
