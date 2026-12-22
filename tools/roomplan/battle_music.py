"""Derive the first external music play in each UNDERTALE battle dispatcher case."""
from dataclasses import dataclass
from functools import lru_cache
import hashlib
import json
import os

from build_sfxplan import FLAG_COMPRESSED, FLAG_EMBEDDED, FLAG_REGULAR
from codeclose import CMP_EQUAL, GLOBAL_INSTANCE, HUBS, VARTYPE_ARRAY, VARTYPE_NORMAL, g
from observed_art import DATA_SHA256

BATTLER_SIGNATURE = 'ae9928decb6e3219121937538dfb952fdcd4dce6'
BATTLE_ROOM_SIGNATURE = '49101919164246b0e1d98514ee0dc59341dbadc6'
# The route-level check has no audio side effects in the two audited data files.
ROUTE_CHECK_SIGNATURE = '88d817b253bd7cf7b57873cba5cbf478684262f6'


@dataclass
class Plan:
    digest: bytes
    battler: int
    room: int
    flag_var: int
    rules: dict
    refusals: dict


def instructions(dw, entry):
    code = dw.code[entry]
    blob = dw.data[code['abs']:code['abs'] + code['length']]
    result = []
    at = 0
    while at < len(blob):
        ins = g.Instr(blob, at)
        result.append(ins)
        at = ins.next
    return result


def named_resource(dw, chunk, digest):
    at, _ = dw.chunks[chunk]
    matches = []
    for i in range(dw.u32(at)):
        p = dw.u32(at + 4 + 4 * i)
        if p and hashlib.sha1(dw.string(dw.u32(p)).encode()).hexdigest() == digest:
            matches.append((i, p))
    if len(matches) != 1:
        raise ValueError(f'{chunk}: expected one resource with signature {digest}')
    return matches[0]


def dispatch(code, group_var):
    start = next((i for i, ins in enumerate(code) if ins.op == g.OP_PUSHGLB
                  and ins.var_index() == group_var), None)
    if start is None:
        raise ValueError('dispatcher does not read the battle group')
    cases = {}
    i = start + 1
    while code[i].op == g.OP_DUP:
        dup, value, cmp, branch = code[i:i + 4]
        if (value.op != g.OP_PUSHI or cmp.op != g.OP_CMP or (cmp.word >> 8) & 255 != CMP_EQUAL
                or branch.op != g.OP_BT or value.inst in cases or value.inst < 0):
            raise ValueError(f'unrecognized battle case at {dup.addr:#x}')
        cases[value.inst] = branch.target()
        i += 4
    if len(cases) != 112 or code[i].op != g.OP_B or len(set(cases.values())) != len(cases):
        raise ValueError('expected 112 distinct battle case targets and one default')
    end = code[i].target()
    if not code[i].addr < min(cases.values()) <= max(cases.values()) < end:
        raise ValueError('case targets lie outside the dispatcher')
    stops = sorted(cases.values()) + [end]
    return {group: (at, stops[stops.index(at) + 1], end) for group, at in cases.items()}


def read_songs(dw):
    at, _ = dw.chunks['SOND']
    names = {}
    for i in range(dw.u32(at)):
        p = dw.u32(at + 4 + 4 * i)
        flags = dw.u32(p + 4)
        file = dw.string(dw.u32(p + 12))
        if (not file or not file.startswith('mus_') or not file.endswith('.ogg')
                or flags & (FLAG_REGULAR | FLAG_COMPRESSED | FLAG_EMBEDDED) != FLAG_REGULAR
                or dw.u32(p + 28) != 0):
            continue
        name = ('music/' + file[4:]).encode()
        if name in names:
            raise ValueError('duplicate music path in SOND')
        names[name] = i
    return names


def select_case(dw, code, offsets, group, flag_index, music_var, songs, audited):
    start, limit, end = offsets
    index = {ins.addr: i for i, ins in enumerate(code) if start <= ins.addr < limit}
    functions = [f['name'] for f in dw.funcs]
    external_ids = frozenset(songs.values())

    def global_music(ins):
        return (ins.t1 == g.T_VAR and ins.var_index() == music_var
                and ins.inst == GLOBAL_INSTANCE and ins.var_type() == VARTYPE_NORMAL)

    def stable_test(i):
        # Only the capture-history flag is audited from battler creation to
        # dispatcher entry; this flag is the only relevant transition state.
        source, cell, read, bound, cmp = code[i - 5:i]
        return (audited and group == 27 and source.op == cell.op == bound.op == g.OP_PUSHI
                and source.inst == GLOBAL_INSTANCE and cell.inst == 67 and bound.inst == 0
                and read.op == g.OP_PUSH and read.t1 == g.T_VAR and read.var_index() == flag_index
                and read.var_type() == VARTYPE_ARRAY
                and cmp.op == g.OP_CMP and (cmp.word >> 8) & 255 == 1)  # CMP_LT

    @lru_cache(maxsize=None)
    def walk(at, song):
        while at in index:
            i = index[at]
            ins = code[i]
            at = ins.next
            if ins.op in (g.OP_B, g.OP_BT, g.OP_BF):
                target = ins.target()
                if target <= ins.addr:
                    raise ValueError('loop before first music play')
                if ins.op == g.OP_B:
                    at = target
                    continue
                yes, no = (target, at) if ins.op == g.OP_BT else (at, target)
                a, b = walk(yes, song), walk(no, song)
                if a == b:
                    return a
                if not stable_test(i) or len(a) != 1 or len(b) != 1:
                    raise ValueError('first music play depends on an unaudited condition')
                return ((67, a[0][1]), b[0])
            if ins.op == g.OP_CALL:
                call = functions[ins.var_index()]
                if call in ('caster_loop', 'caster_play'):
                    last = code[i - 1]
                    if last.op != g.OP_PUSHGLB or not global_music(last) or song is None:
                        raise ValueError('play uses an unresolved sound operand')
                    return ((0, song),)
                if call == 'caster_load':
                    literal, conv = code[i - 2:i]
                    store = code[i + 1]
                    if (literal.op != g.OP_PUSH or literal.t1 != g.T_STRING or conv.op != g.OP_CONV
                            or store.op != g.OP_POP or not global_music(store)):
                        raise ValueError('load has a computed path or destination')
                    song = songs.get(dw.strg(literal.extra))
                    if song is None:
                        raise ValueError('load has no unique external music resource')
                    at = store.next
                elif call == 'caster_free':
                    song = None
                elif not (audited and hashlib.sha1(call.encode()).hexdigest() == ROUTE_CHECK_SIGNATURE):
                    raise ValueError(f'{call} precedes the first proved music play')
            elif ins.op == g.OP_POP and global_music(ins):
                value = code[i - 1]
                if value.op != g.OP_PUSHI or value.inst not in external_ids:
                    raise ValueError('music global is assigned a computed or non-external resource')
                song = value.inst
            elif ins.op in (g.OP_CALLV, g.OP_RET, g.OP_EXIT, g.OP_PUSHENV, g.OP_POPENV):
                raise ValueError('control leaves the case before a proved music play')
        if at != end:
            raise ValueError('control leaves the case before its exit')
        raise ValueError('case exits without a direct music play')

    return walk(start, None)


def extract(path):
    dw = g.DataWin(path)
    digest = hashlib.sha256(dw.data).digest()
    dw.patch_operands()
    # Use the recorded hub name already shared by the room-plan code closure.
    entry = dw.code_by_name['gml_Script_' + HUBS[0]]['index']
    code = instructions(dw, entry)
    references = {}
    globals_ = {}
    for i, var in enumerate(dw.vars):
        if var['instanceType'] == GLOBAL_INSTANCE and var['varID'] >= 0:
            references[var['name']] = i
            globals_[var['name']] = var['varID']
    cases = dispatch(code, references['battlegroup'])
    songs = read_songs(dw)
    rules, refusals = {}, {}
    for group, bounds in cases.items():
        try:
            rules[group] = select_case(dw, code, bounds, group, references['flag'], references['batmusic'], songs,
                                       digest.hex() in DATA_SHA256)
        except ValueError as error:
            refusals[group] = str(error)
    battler, _ = named_resource(dw, 'OBJT', BATTLER_SIGNATURE)
    room, _ = named_resource(dw, 'ROOM', BATTLE_ROOM_SIGNATURE)
    return Plan(digest, battler, room, globals_['flag'], rules, refusals)


def write_header(path, out, expected_digest):
    plan = extract(path)
    if plan.digest.hex() != expected_digest:
        raise ValueError('game data changed while building its room plan')
    entries = []
    for group, rules in sorted(plan.rules.items()):
        for flag, song in rules:
            if not 0 <= group < 512 or not 0 <= flag < 128 or not 0 <= song < 65534:
                raise ValueError(f'battle music rule out of range in group {group}')
            entries.append(f'    {{{group | (flag << 9)}, {song}}},')
    if not entries:
        raise ValueError('battle music plan contains no opening plays')
    with open(out + '.tmp', 'w', encoding='ascii', newline='\n') as header:
        header.write('// Generated by tools/roomplan/battle_music.py.\n')
        header.write(f'enum {{ MusicBattler = {plan.battler}, MusicRoom = {plan.room}, MusicFlag = {plan.flag_var} }};\n')
        header.write('static const uint8_t musicDigest[32] MUSIC_DATA = {' +
                     ', '.join(map(str, plan.digest)) + '};\n')
        header.write('static const uint16_t musicRules[][2] MUSIC_DATA = {\n' + '\n'.join(entries) + '\n};\n')
        header.write('static const uint16_t musicRefusals[] MUSIC_DATA = {' +
                     ', '.join(map(str, sorted(plan.refusals))) + '};\n')
    os.replace(out + '.tmp', out)
    receipt = out + '.json'
    with open(receipt + '.tmp', 'w', encoding='utf-8', newline='\n') as output:
        json.dump({'data_sha256': plan.digest.hex(), 'planned_groups': len(plan.rules),
                   'refusals': plan.refusals}, output, indent=2, sort_keys=True)
        output.write('\n')
    os.replace(receipt + '.tmp', receipt)
    print(f'Battle music: {len(plan.rules)} planned, {len(plan.refusals)} refused, '
          f'{4 * len(entries) + 2 * len(plan.refusals) + 32} B of rules, refusals and data binding')
    for group, reason in sorted(plan.refusals.items()):
        print(f'Battle music: group {group} fallback ({reason})')
