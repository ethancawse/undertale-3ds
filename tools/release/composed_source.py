"""The composed UNDERTALE release recipe's sources (Old 'drawpath lever1 play', New 'drawpath play'): the UNDERTALE
export lists every one (manifest-ut.txt), this module included, and publishes DECLARATIONS as project_member projects
them. project_member is idempotent: projecting a projected declaration gives the same bytes, so the exported checker
(check_release.declaration_hits) verifies the export's own declarations."""

import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import sys


PLAY = 'tools/layout/play/undertale-play.json'
DIRECTIONS = 'tools/layout/compose/hazard-directions.json'
DISPOSITIONS = 'tools/layout/undertale-split-original.json'
SCENES = 'tools/layout/compose/'
CODE = (
    'engine/src/play/asg_drops.c',
    'engine/src/play/asg_roll.c',
    'engine/src/play/asg_roll.h',
    'engine/src/play/hinge_transit.h',
    'engine/src/play/hinge_transit.inc',
    'engine/src/play/kk_orb.c',
    'engine/src/play/kk_orb.h',
    'engine/src/play/maddummy_cotton.h',
    'engine/src/play/maddummy_cotton.inc',
    'engine/src/play/play_change.c',
    'engine/src/play/shot_life.inc',
    'engine/src/play/shot_stretch.h',
    'engine/src/play/shot_stretch.inc',
    'platform/3ds/diag/ctr_m0b_waver.inc',
    'tools/aot/flight_play.py',
    'tools/aot/playchange.py',
    'tools/layout/build_split_original.py',
    'tools/layout/compose_code.py',
    'tools/layout/compose_native_timing.py',
    'tools/layout/compose_pack.py',
    'tools/layout/compose_phases.py',
    'tools/layout/compose_texels.py',
)
CATALOGS = ('asgore', 'asriel', 'entry', 'every', 'glyde', 'knightknight', 'lemonbread', 'lesserdog', 'maddummy',
            'mettaton', 'muffet', 'napstablook', 'ordinary', 'original', 'pyrope', 'rooms', 'sans', 'sosorry', 'undyne')
DECLARATIONS = (PLAY, DIRECTIONS, DISPOSITIONS, *(f'{SCENES}undertale-{name}.json' for name in CATALOGS))
SOURCES = (*CODE, *DECLARATIONS)
DIRECTION_FIELDS = ('group', 'object', 'criterion', 'motion', 'phase_scope', 'created_by', 'resolver',
                    'stream_play', 'incoming_top')
DISPOSITIONS_FIELDS = ('by_design_original', 'legacy_original_until_new_renderer')
# The authored evidence lives in the checkout. Its labels retain equality for the declaration pins. Which texts are
# labelled is compose_pack's position table (PLAY_PIN_ANNOTATIONS, PLAY_RULING): the play number's own.
LABELS = {'case': 'Declared placement', 'ruling': 'Declared change', 'witness': 'Reviewed declaration'}


def catalog_path(name):
    path = PurePosixPath(name)
    return (str(path.parent) + '/' == SCENES and path.match('undertale-*.json')
            and not path.name.endswith(('.cases.json', '.info.json', '.play.json')))


def compose_pack():
    """tools/layout/compose_pack.py, the builder whose play number, annotation positions and case ids the projection
    keeps."""
    sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'layout'))
    try:
        import compose_pack as module
    finally:
        sys.path.pop(0)
    return module


def playchange():
    """tools/aot/playchange.py, the play builder a public build checks the plays' pins with."""
    saved_path = tuple(sys.path)
    sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'aot'))
    try:
        import playchange as module   # (it puts its own folders on the path too)
    finally:
        sys.path[:] = saved_path
    return module


def project_label(key, value):
    """The opaque label for an authored prose value: its kind and the first 16 hex digits of its SHA-256. A "case"
    that opens with a case id (compose_pack.PLAY_CASE_ID, which the m0rec top edge's listed actors match) keeps it
    before the label, and one that is its case id alone stays. A label already in that form is kept, so a projected
    declaration projects to itself."""
    prefix = ''
    if key == 'case':
        found = compose_pack().PLAY_CASE_ID.match(value)
        if found:
            if not value[found.end():].strip():
                return value
            prefix = found.group(0) + ' '
    if re.fullmatch(re.escape(prefix + LABELS[key]) + ' [0-9a-f]{16}', value):
        return value
    return f'{prefix}{LABELS[key]} {hashlib.sha256(value.encode("utf-8")).hexdigest()[:16]}'


def labelled(position, value):
    """A text at an annotation position (compose_pack.play_texts / scene_texts), as published: project_label by the
    position's key, a blank text as it is."""
    return project_label(position[-1], value) if value.strip() else value


def unique_keys(pairs):
    node = {}
    for key, value in pairs:
        if key in node:
            raise ValueError('duplicate declaration key: ' + key)
        node[key] = value
    return node


def select_fields(doc, fields, omitted):
    if not isinstance(doc, dict) or set(doc) - set(fields) - set(omitted):
        raise ValueError('unexpected field in composed source projection')
    return {key: doc[key] for key in fields if key in doc}


def project_member(name, data):
    """The archived bytes. Keep operational fields and use opaque labels where the builder requires prose."""
    if name in CODE:
        return data
    if name not in DECLARATIONS:
        raise ValueError('unexpected composed source: ' + name)
    doc = json.loads(data, object_pairs_hook=unique_keys)
    if name == DIRECTIONS:
        projected = select_fields(doc, ('rows', 'fixed_geometry'), ('scope', 'rules', 'criteria'))
        for key in projected:
            projected[key] = [select_fields(row, DIRECTION_FIELDS,
                                            ('direction', 'geometry', 'instance_y', 'reason', 'rule'))
                              for row in projected[key]]
    elif name == DISPOSITIONS:
        projected = select_fields(doc, ('format', 'game', *DISPOSITIONS_FIELDS), ('about',))
        for key in DISPOSITIONS_FIELDS:
            projected[key] = [dict(select_fields(row, ('room', 'group'), ('why', 'pending')),
                                   why='Declared Original disposition') for row in doc[key]]
    elif name == PLAY:
        projected = select_fields(doc, ('format', 'game', 'plays'), ('about',))
        projected['plays'] = [compose_pack().play_texts(play, labelled) for play in projected['plays']]
    else:
        projected = select_fields(doc, ('format', 'game', 'scenes'), ('about',))
        projected['scenes'] = [compose_pack().scene_texts(scene, (), labelled) for scene in projected['scenes']]
    return (json.dumps(projected, indent=1, ensure_ascii=False, allow_nan=False) + '\n').encode('utf-8')


def play_declarations(original, projected):
    """The plays' exact projected digests (compose_pack.play_digest), for the rebuild recipe, so a rebuild refuses an
    edited declaration. The projection must keep every play's number (compose_pack.play_semantic_digest reads no
    annotation it rewrites): refused, plays that differ in membership or order, or in number. Every export runs it
    (check_release.assemble_export_files)."""
    pack = compose_pack()
    before, after = (json.loads(data)['plays'] for data in (original, projected))
    if not before or [p['id'] for p in before] != [p['id'] for p in after]:
        raise ValueError('projected play declarations differ in membership or order')
    changed = [raw['id'] for raw, clean in zip(before, after)
               if pack.play_semantic_digest('undertale', raw) != pack.play_semantic_digest('undertale', clean)]
    if changed:
        raise ValueError('the projection changes a play number: ' + ', '.join(changed))
    digests = sorted({pack.play_digest('undertale', clean) for clean in after})
    if len(digests) != len(after):
        raise ValueError('duplicate play declarations in the publish rebuild recipe')
    return digests


def public_plays(files):
    """Every play's pins and absent paths resolve in the export's own projected declarations as a public build's play
    builder reads them (tools/aot/playchange.py check_declaration, on `files`: the export's members). Refused: a
    projection that leaves a pin, a selector or a pin's scene pointing at a text it relabelled.
    Every export runs it (check_release.assemble_export_files)."""
    module = playchange()
    scenes = [(PurePosixPath(name).name, scene) for name in sorted(files) if catalog_path(name)
              for scene in json.loads(files[name]).get('scenes', []) if isinstance(scene, dict)]
    try:
        module.check_declaration(json.loads(files[PLAY]), 'undertale', scenes)
    except module.Refuse as exc:
        raise ValueError('a public play does not rest on the projected scenes: %s' % exc) from exc
