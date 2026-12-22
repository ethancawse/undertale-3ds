#!/usr/bin/env python3
"""Resolve the dedicated shop Draw calls for an UNDERTALE play or playtest build."""

import argparse
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from compose_code import CALL_BYTES, Facts, _leading


SHARED = {
    'scr_shop_draw_infobox': 'BUY_INFO',
    'scr_shop_draw_window': 'WINDOW',
    'scr_shop_draw_topmenu': 'MAIN',
    'scr_shop_draw_talktitle': 'TALK',
    'scr_shop_draw_talkmenu': 'TALK',
    'scr_shop_draw_status': 'STATUS',
}

# These events draw shopkeeper animation and effects behind the window.
ART_OBJECTS = ('obj_shopmouth1', 'obj_shopkeeper2', 'obj_shopkeeper_catty', 'obj_shopkeeper_bratty',
               'obj_burgerpants_body')

# Each direct draw is declared with its instruction index and call name. The
# independent call census also checks for a newly reachable draw in the event.
DIRECT = {
    'obj_shop1': {
        'ART': {'draw_sprite': (26, 58), 'draw_sprite_ext': (45,)},
        'BUY': {'draw_text': (339, 353), 'draw_sprite': (458,)},
        'BUY_CONFIRM': {'draw_text': (538, 553, 565, 575, 585), 'draw_sprite': (609,)},
    },
    'obj_shop2': {
        'BUY': {'draw_text': (273, 287), 'draw_sprite': (436,)},
        'BUY_CONFIRM': {'draw_text': (512, 527, 537, 547), 'draw_sprite': (571,)},
    },
    'obj_shop3': {
        'WINDOW': {'ossafe_fill_rectangle': (147, 166)},
        'BUY': {'draw_text': (455, 527, 541), 'draw_sprite': (661,)},
        'BUY_CONFIRM': {'draw_text': (794, 809, 819, 829), 'draw_sprite': (853,)},
    },
    'obj_shop4': {
        'BUY': {'draw_text': (320, 346, 389, 402), 'draw_text_transformed': (375,), 'draw_sprite': (643,)},
        'BUY_CONFIRM': {'draw_text': (744, 759, 769, 779), 'draw_sprite': (803,)},
    },
    'obj_shop5': {
        'BUY': {'draw_text': (518, 533, 547, 571, 588, 603, 612), 'draw_sprite': (707,)},
        'BUY_CONFIRM': {'draw_text': (785, 800, 810, 820), 'draw_sprite': (844,)},
        'SELL': {'draw_sprite': (1905, 1942, 1956),
                 'draw_text': (2204, 2209, 2264, 2325, 2330, 2389, 2407, 2420),
                 'draw_text_transformed': (2243, 2366)},
        'SELL_CONFIRM': {'draw_text': (2561, 2582, 2590, 2598, 2625), 'draw_sprite': (2612,)},
    },
    'obj_shop5_body': {
        'ART': {'draw_sprite': (33, 45, 72, 94, 116, 295, 321, 343, 374, 396, 421, 553, 578,
                                616, 648, 738, 768, 833, 866, 881, 1049, 1087, 1101, 1506),
                'draw_sprite_ext': (453, 680, 800)},
        'SELL': {'draw_text': (1301, 1331, 1345, 1357, 1406, 1414, 1422, 1447), 'draw_sprite': (1435,)},
    },
}


def derive(facts):
    sites = []
    for obj, roles in DIRECT.items():
        entry = f'gml_Object_{obj}_Draw_0'
        if entry in facts.ambiguous:
            raise ValueError(f'ambiguous event {entry}')
        code = facts.entry_ids[entry]
        fn = facts.fn(entry)
        own, under, _ = _leading(facts, entry)
        if under:
            raise ValueError(f'{entry} draws for other objects')
        expected = set(own)
        declared = {}
        for role, calls in roles.items():
            for name, indices in calls.items():
                for i in indices:
                    if i >= len(fn.ins) or fn.ins[i][:2] != ('call', name) or i in declared:
                        raise ValueError(f'{entry} instruction {i} is not a unique {name} call')
                    declared[i] = role
        covered = set()
        shared = set()
        for i, ins in enumerate(fn.ins):
            if ins[0] != 'call':
                continue
            at = fn.addr[i] + CALL_BYTES
            name = ins[1]
            # The port's platform-safe rectangle is also a visible draw.
            if name == 'ossafe_fill_rectangle':
                expected.add(at)
            role = declared.get(i, SHARED.get(name))
            if role is None:
                continue
            if at not in expected:
                raise ValueError(f'{entry} instruction {i} ({name}) no longer draws')
            if name in SHARED:
                shared.add(name)
            covered.add(at)
            sites.append((code, at, role))
        if covered != expected:
            raise ValueError(f'{entry} unclassified draw addresses {sorted(expected - covered)}')
        if obj != 'obj_shop5_body' and shared != SHARED.keys():
            raise ValueError(f'{entry} missing shared draws {sorted(SHARED.keys() - shared)}')
    writer = 'gml_Object_obj_base_writer_Draw_0'
    if writer in facts.ambiguous or not _leading(facts, writer)[0]:
        raise ValueError(f'{writer} does not resolve unambiguously to a Draw event with visible calls')
    return sorted(sites), facts.entry_ids[writer]


def format_sites(sites, writer, art):
    if not all(0 <= v <= 0xFFFF for v in (writer, *art)):
        raise ValueError('shop event ID exceeds uint16_t range')
    if not sites or not all(0 <= code <= 0xFFFF and 0 <= at <= 0xFFFF for code, at, _ in sites):
        raise ValueError('missing shop draw sites or code ID or offset exceeds uint16_t range')
    rows = '\n'.join(f'    {{{code}, {at}, SHOP_DRAW_{role}}},' for code, at, role in sites)
    return (f'enum {{ SHOP_WRITER_CODE = {writer} }};\n'
            f'static const uint16_t shopArtEvents[] SHOP_RO = {{{", ".join(map(str, art))}}};\n'
            f'static const ShopDrawSite shopDrawSites[] SHOP_RO = {{\n{rows}\n}};\n')


def run():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', required=True, type=Path)
    parser.add_argument('--out', required=True, type=Path)
    args = parser.parse_args()
    try:
        facts = Facts.from_data_win(str(args.data))
        if facts is None:
            raise ValueError('unsupported data.win')
        sites, writer = derive(facts)
        art = []
        for obj in ART_OBJECTS:
            entry = f'gml_Object_{obj}_Draw_0'
            own, under, _ = _leading(facts, entry)
            if entry in facts.ambiguous or not own or under:
                raise ValueError(f'{entry} does not resolve to a shopkeeper Draw event')
            art.append(facts.entry_ids[entry])
        output = format_sites(sites, writer, art)
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.out.write_text(output, encoding='utf-8', newline='\n')
    except (KeyError, OSError, ValueError) as exc:
        parser.exit(1, f'SHOPCENTRE SITES FAIL {exc}\n')
    print(f'SHOPCENTRE SITES PASS {len(sites)} draw sites, one writer event')


if __name__ == '__main__':
    run()
