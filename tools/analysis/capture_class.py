"""Fail closed before comparing LCD screenshots from different capture epochs.

Keep each shot's original frame/screen name and its log.txt, either beside the
shot or one directory above (files/ and sNN/ collectors). Application shot_*
pictures do not use the LCD reader and are outside this reference class.

Panel provenance: an ordinary top_/right_/bottom_ shot (az.py --shots, a scene's own
shot step, a console row; a release build logs no epoch at all) is its own per-screen read, the game screen from its
render target and the other from its last shown page, except a Bottom whose render target the last frame end sent
(copied from that target; a page read instead logs why, `own <why>` on a lab line).
Shots of both screens with one frame number are separate observations with no known common epoch. Only a displayed
pair (az.py --pairs: pairs.json binds both screens' files
to one settled present and both publications) shows what the two LCDs showed together. Its receipt also records each
page's raw format and the RGB565 decoder of its BMP. A capture without that record is legacy: format unknown, and a
guest BMP of an RGB565 page is shift-decoded (0xFFFF reads 248,252,248). It never compares with a recorded one.
"""
from pathlib import Path, PureWindowsPath
from functools import lru_cache
import hashlib
import json
import re
import threading

NAME = re.compile(r'^(top|right|bottom)_(\d+)(?:\D.*)?\.(?:bmp|png)$', re.I)
LINE = re.compile(r'\[shotepoch\] frame (\d+) screen (top|right|bottom) '
                  r'source (target|shown) class ([\w-]+)(?=\s|$)')
RECEIPT = re.compile(r'(?: file ([^/\\]+?\.bmp))? own ([\w-]+)( buffering restored)?(?=\s|$)')
SOURCES = {'render-target-v1': 'target', 'render-target-v2': 'target', 'legacy-target-v0': 'target',
           'legacy-shown-v0': 'shown', 'shown-oom-v1': 'shown'}
ASSERTIONS = ('lcd', 'painter', 'hint', 'render-target')
MODE = re.compile(r'\b(?:bottom_mode|other_screen)=([012])(?=\s|$)')
PLACEMENT = re.compile(r'^Renderer: the game shows on the (top|bottom) screen\b')
DISPLAY = re.compile(r'^Display: top (.*?), drawing .*?, bottom (Off|Stats and log|the game|Text magnifier)\b')
CLASS_DESCRIPTION = {
    'render-target-v1': 'GPU render target; excludes CPU framebuffer painters (idle hint/counter, Tap hint, log text); not scanned-out LCD',
}
CLASS_DESCRIPTION['render-target-v2'] = CLASS_DESCRIPTION['render-target-v1'] + '; draw-stamped Split content'

PIXEL_DEVICE = 'NVIDIA GeForce RTX 3060 Ti'
GPU_API = re.compile(r'\bRenderer_GraphicsAPI:[ \t]*(\w+)')
GPU_DEVICE = re.compile(r'\bVK_DEVICE:[ \t]*([^\r\n]*)')
AMD = re.compile(r'\bAMD\b|Radeon|R9700', re.I)


class PixelCardUnproven(ValueError):
    def __init__(self, detail):
        self.detail = detail
        super().__init__(f'UNPROVEN: {detail}; rerun on NVIDIA or Software')


def pixel_boot(text):
    """Qualify the boot's recorded device, including conflicting AMD evidence."""
    apis = set(GPU_API.findall(text))
    devices = {name.strip() for name in GPU_DEVICE.findall(text)}
    for device in devices:
        if AMD.search(device):
            raise PixelCardUnproven(f'Azahar log names {device}')
    if len(apis) > 1 or len(devices) > 1:
        raise PixelCardUnproven('Azahar log has conflicting renderer or device lines')
    device = next(iter(devices), None)
    if apis:
        return pixel_device(apis.pop(), device)
    # Some harnesses retain only VK_DEVICE from the boot log.
    return pixel_device('Vulkan', device) if devices else None


def pixel_device(api, device):
    """Return the renderer class for a witnessed API/device pair."""
    if api == 'Software' and not device:
        return 'Software'
    if api == 'Vulkan' and device == PIXEL_DEVICE:
        return PIXEL_DEVICE
    raise PixelCardUnproven(f'Azahar renderer {api or "unknown"}, device {device or "unknown"}')


class Evidence:
    """A single verdict's sidecar reads, shared by all consumers of the same files."""

    def __init__(self):
        self._facts = {}

    def once(self, rule, path, read):
        key = rule, Path(path).resolve()
        if key not in self._facts:
            self._facts[key] = read()
        return self._facts[key]

    def read(self, path):
        # Archived console logs/settings belong to the open zip, not the filesystem.
        if not isinstance(path, Path):
            return path.read_bytes()
        return self.once(Path.read_bytes, path, path.read_bytes)

    def is_file(self, path):
        return self.once(Path.is_file, path, path.is_file)

    def digest(self, path):
        def read():
            with path.open('rb') as stream:
                return hashlib.file_digest(stream, 'sha256').hexdigest()
        return self.once(Evidence.digest, path, read)


_JUDGED_LOCK = threading.Lock()


def judged(cache, paths, judge, limit=16, *, read=Path.read_bytes):
    """judge(contents) of these files' bytes, read once now. A result is reused only for the same files with
    byte-identical content (SHA-256), never by size or time; cache keeps the last limit results, never the bytes.
    A judge that raises is asked again next time."""
    contents = [read(path) for path in paths]
    key = tuple((str(path), hashlib.sha256(data).digest()) for path, data in zip(paths, contents))
    with _JUDGED_LOCK:
        if key in cache:
            return cache[key]
    result = judge(contents)
    with _JUDGED_LOCK:
        cache[key] = result
        while len(cache) > limit:
            del cache[next(iter(cache))]
    return result


def text(data, encoding='utf-8-sig'):
    """As Path.read_text: errors replaced, universal newlines (line anchors read the same)."""
    return data.decode(encoding, errors='replace').replace('\r\n', '\n').replace('\r', '\n')


_PIXEL_LOGS = {}  # an Azahar log's boot renderer
_LOG_INDEXES = {}  # a game log's [shotepoch] declaration index, never the multi-megabyte log


def pixel_renderer(path, *, required=False, evidence=None):
    """Read Azahar evidence beside a run or its pictures. A requested card alone proves no boot."""
    root = Path(path).resolve()
    if root.is_file():
        root = root.parent
    evidence = evidence if evidence is not None else Evidence()
    renderer = evidence.once(_pixel_renderer, root, lambda: _pixel_renderer(root, evidence))
    if required and renderer is None:
        raise PixelCardUnproven(f'{path}: no boot device or Software witness')
    return renderer


def _pixel_renderer(root, evidence):
    folders = (root, root.parent) if (root.name in ('shots', 'pairs', 'files', 'screens', 'images')
                                      or re.fullmatch(r's\d+', root.name)) else (root,)
    renderers = set()
    azahar = False
    for folder in folders:
        paths = [folder / name for name in ('azahar_log.txt', 'azahar-log.txt', 'azahar.log',
                                             'renderer-before-init.log')]
        paths.append(folder.parent / f'{folder.name}.azahar.log')
        paths.append(folder / 'azahar-evidence/user/log/azahar_log.txt')
        for log in paths:
            if evidence.is_file(log):
                azahar = True
                boot = judged(_PIXEL_LOGS, [log], lambda contents: pixel_boot(text(contents[0], 'utf-8')), 64,
                              read=evidence.read)
                if boot is None:
                    raise PixelCardUnproven(f'{log} names no boot renderer')
                renderers.add(boot)
        for name in ('boot.json', 'renderer.json', 'renderer-boot.json', 'gpu.json', 'run.json', 'manifest.json'):
            receipt = folder / name
            if not evidence.is_file(receipt):
                continue
            try:
                meta = evidence.once(json.loads, receipt, lambda: json.loads(evidence.read(receipt)))
                boot = meta.get('boot', meta)
                if any(AMD.search(str(record.get(key, ''))) for record in (boot, meta)
                       for key in ('card', 'device', 'renderer')) or any(
                           AMD.search(PureWindowsPath(str(record.get('icd', ''))).name)
                           for record in (boot, meta)):
                    raise PixelCardUnproven(f'{receipt} names AMD')
                if name == 'manifest.json':
                    azahar |= 'graphics_api' in meta
                elif name == 'gpu.json':
                    azahar = True
                    if 'device' in boot or 'renderer' in boot:
                        renderers.add(pixel_device(boot.get('renderer', 'Vulkan'), boot.get('device')))
                elif name != 'run.json':
                    azahar = True
                    renderers.add(pixel_device(boot.get('renderer', boot.get('api')), boot.get('device')))
                elif isinstance(meta.get('renderer'), dict):
                    azahar = True
                    observed = meta['renderer']
                    renderers.add(pixel_device(observed.get('renderer', observed.get('api')), observed.get('device')))
                elif 'card' in meta:
                    azahar = True
            except PixelCardUnproven:
                raise
            except (ValueError, AttributeError, OSError) as error:
                raise PixelCardUnproven(f'{receipt} has unreadable renderer evidence') from error
        azahar |= evidence.is_file(folder / 'shots.json')
    if len(renderers) == 1:
        return renderers.pop()
    if azahar:
        detail = 'conflicting boot renderers' if renderers else 'no boot device or Software witness'
        raise PixelCardUnproven(f'{root}: {detail}')
    return None


def pixel_pair(*paths, required=True):
    """One renderer across every Azahar arm of a pixel comparison."""
    evidence = Evidence()
    require_same_renderer(pixel_renderer(path, required=required, evidence=evidence) for path in paths)


def require_same_renderer(renderers):
    if len({renderer for renderer in renderers if renderer is not None}) > 1:
        raise PixelCardUnproven('the Azahar arms have different renderers')


def target_stamp(line):
    """Validate content attribution before admitting a v2 picture declaration."""
    values = {}
    for key in ('frame','claim','request','draw','renderer','serial','yielded','lent','owner','placement',
                'lcd_format','transfer','native_bytes','buffer_bytes'):
        matches = re.findall(r'\b' + key + r' (\d+)(?=\s|$)', line)
        if len(matches) != 1:
            raise ValueError('UNQUALIFIED target stamp: missing/ambiguous ' + key)
        values[key] = int(matches[0])
    if (values['draw'] != values['claim'] or values['frame'] != values['claim'] or
            values['request'] + 1 != values['claim'] or
            not values['serial'] or not values['renderer'] or values['yielded'] or
            values['lent'] != 1 or values['owner'] not in (1,2) or values['placement'] != 1):
        raise ValueError('UNQUALIFIED target stamp: stale, yielded, unlent or mislabelled picture')
    screen = LINE.search(line)[2]
    expected_bytes = 153600 if screen == 'bottom' else 288000
    if values['native_bytes'] != expected_bytes or values['buffer_bytes'] < expected_bytes:
        raise ValueError('UNQUALIFIED target stamp: native picture extent differs')
    return values


def key(path):
    match = NAME.fullmatch(Path(path).name)
    return (match[1].lower(), int(match[2])) if match else None


def index_log(text):
    result = {}
    other_off = None
    game_below = False
    for line in text.splitlines():
        if line.startswith('Remote: launch arguments '):
            other_off, game_below = None, False
            for number in MODE.findall(line):
                other_off = number != '2'
        elif line.startswith('Remote: setting '):
            setting = MODE.match(line, len('Remote: setting '))
            if setting:
                other_off = setting[1] != '2'
        elif display := DISPLAY.match(line):
            game_below = display[2] == 'the game'
            other = display[1] if game_below else display[2]
            if other in ('Off', 'Text magnifier'):
                other_off = True
            else:
                other_off = False if other == 'Stats and log' else None
        elif placement := PLACEMENT.match(line):
            game_below = placement[1] == 'bottom'
        match = LINE.search(line)
        if match:
            if match[4] == 'render-target-v2':
                target_stamp(line)
            wanted = match[2], int(match[1])
            receipt = RECEIPT.search(line, match.end())
            file, owner, _ = receipt.groups() if receipt else (None, None, None)
            if file is not None and key(file) != wanted:
                raise ValueError(f'UNQUALIFIED capture class: {file}: screen/frame differs from [shotepoch] metadata')
            bottom_off = False if game_below else other_off
            result.setdefault(wanted, set()).add((match[3], match[4], bottom_off, file, owner))
    return result


def from_index(path, index, assertion=None):
    """Read the declared class, never infer a legacy class from absent metadata."""
    wanted = key(path)
    if wanted is None:
        return None
    values = set()
    stem = Path(path).stem.casefold()  # a PNG conversion retains the captured file's stem
    for source, reference_class, bottom_off, file, owner in index.get(wanted, ()):
        if file is not None and file[:-4].casefold() != stem:
            continue
        if SOURCES.get(reference_class) != source:
            raise ValueError(f'UNQUALIFIED capture class: {path}: invalid source/class declaration')
        if wanted[0] == 'bottom' and source == 'target':
            if owner not in (None, 'sent'):
                raise ValueError(f'UNQUALIFIED capture class: {path}: Bottom target ownership is {owner}')
            # Other Off can coexist with a live Split or dialogue panel. Only a positive transfer receipt overrides it;
            # old unstamped declarations still need the panel mode in effect at capture time.
            if file is None or owner != 'sent':
                if bottom_off:
                    raise ValueError(f'UNQUALIFIED capture class: {path}: panel-off; need a shown framebuffer')
                if bottom_off is None and reference_class != 'render-target-v2':
                    raise ValueError(f'UNQUALIFIED capture class: {path}: bottom panel mode unknown')
        if wanted[0] == 'bottom' and source == 'shown' and bottom_off and assertion == 'render-target':
            raise ValueError(f'UNQUALIFIED capture assertion: {path}: panel-off; {reference_class} is a shown framebuffer')
        values.add(reference_class)
    if len(values) != 1:
        reason = 'missing' if not values else 'ambiguous'
        raise ValueError(f'UNQUALIFIED capture class: {path}: {reason} [shotepoch] metadata; retake reference')
    return values.pop()


def from_text(path, text):
    return from_index(path, index_log(text))


def log_index(path, *, evidence=None):
    """The declaration index of the log a capture's class is read from ({}: no log, every class missing)."""
    evidence = evidence if evidence is not None else Evidence()
    folder = Path(path).parent
    return evidence.once(_log_index, folder, lambda: _log_index(path, folder, evidence))


def _log_index(path, folder, evidence):
    logs = [folder/'log.txt', folder.parent/'log.txt']
    if folder.name == 'shots' and evidence.is_file(folder/'shots.json'):
        # Drawcheck's normalized names and their source saves are bound to the run log.
        logs = [folder.parent/'log.txt']
    elif folder.name == 'files':
        # Returned hardware rows name the log after the console.
        row_logs = [p for p in folder.parent.glob('*.log')
                    if re.fullmatch(r'[on][23]ds(?:xl)?', p.stem)]
        if len(row_logs) > 1:
            raise ValueError(f'UNQUALIFIED capture class: {path}: ambiguous hardware logs')
        logs = row_logs + logs
    for log in logs:
        if evidence.is_file(log):
            return judged(_LOG_INDEXES, [log], lambda contents: index_log(text(contents[0])), read=evidence.read)
    return {}


def saved_name(path, data=None, *, evidence=None):
    """Use the guest's filename for a normalized Azahar shot only when its receipt binds these bytes.

    az.py's receipt names asked shots under `shots` and the scene's own shots copied beside them under `scene_shots`
    (per screen, by `file`); either binds the picture to its saved source."""
    path = Path(path)
    if path.parent.name != 'shots':
        return path.name
    evidence = evidence if evidence is not None else Evidence()
    receipt = path.parent / 'shots.json'
    if not evidence.is_file(receipt):
        return path.name
    try:
        shots = evidence.once(saved_name, receipt, lambda: _receipt_entries(json.loads(evidence.read(receipt))))
        entry = shots[path.name]
        if entry is None:
            raise ValueError('shot receipt names this picture twice with different sources')
        screen, frame = key(path)
        source = entry['source']
        if (entry['screen'] != screen or entry['frame'] != frame or entry['game_frame'] != frame + 1 or
                not NAME.fullmatch(source) or Path(source).name != source or key(source) != (screen, frame + 1)):
            raise ValueError('shot receipt does not bind the requested frame to a saved screen')
        if hashlib.sha256(data if data is not None else evidence.read(path)).hexdigest() != entry['sha256']:
            raise ValueError('picture bytes differ from the shot receipt')
    except (OSError, AttributeError, KeyError, TypeError, ValueError) as exc:
        raise ValueError(f'UNQUALIFIED capture class: {path}: {exc}') from exc
    return source


def _receipt_entries(receipt):
    """shots.json's pictures by their name in shots/: asked shots and scene shots copied there (not shots/scene/).

    Merge in place on the freshly decoded receipt. Conflicting claims stay unbound regardless of their order."""
    entries = receipt['shots']
    if not isinstance(entries, dict):
        raise ValueError('shots must be a mapping of filenames to receipts')
    for screen, scene in receipt.get('scene_shots', {}).items():
        if screen == 'why':
            continue
        for entry in scene:
            name = entry['file']
            if '/' in name:
                continue
            if entry.setdefault('screen', screen) != screen:
                raise ValueError('scene shot disagrees with its screen group')
            other = entries.setdefault(name, entry)
            if other is not entry and other is not None and any(
                    other[k] != entry[k] for k in ('screen', 'frame', 'game_frame', 'source', 'sha256')):
                entries[name] = None
    return entries


def read(path, assertion=None):
    if key(path) is None:
        return None
    evidence = Evidence()
    return from_index(saved_name(path, evidence=evidence), log_index(path, evidence=evidence), assertion)


def require_assertion(reference_class, where, assertion='lcd'):
    """Matching target images cannot witness a layer that neither copy contains."""
    if assertion not in ASSERTIONS:
        raise ValueError(f'UNQUALIFIED capture assertion: {where}: unknown assertion {assertion!r}')
    if reference_class in ('render-target-v1','render-target-v2') and assertion != 'render-target':
        raise ValueError(f'UNQUALIFIED capture assertion: {where}: {reference_class} cannot prove {assertion}; '
                         + CLASS_DESCRIPTION[reference_class])
    return reference_class


def buffering_perturbations(text):
    """Legacy shown-bottom reads could enable double buffering persistently; newer reads declare restoration."""
    events = []
    for number, line in enumerate(text.splitlines(), 1):
        match = LINE.search(line)
        if match and match[2] == 'bottom' and match[3] == 'shown' and match[4] in ('legacy-shown-v0', 'shown-oom-v1'):
            receipt = RECEIPT.search(line, match.end())
            if receipt and receipt[1] and receipt[3] and key(receipt[1]) == ('bottom', int(match[1])):
                continue
            events.append(dict(line=number, frame=int(match[1]), capture_class=match[4],
                               effect='bottom double buffering enabled from this frame onward'))
    return events


def require_same(values, where, assertion='lcd'):
    """A missing or mixed declaration is input failure, even for equal pixels."""
    classes = set(values)
    if None in classes or len(classes) != 1:
        raise ValueError(f'UNQUALIFIED capture class: {where}: mixed or missing classes {sorted(map(str, classes))}')
    return require_assertion(classes.pop(), where, assertion)


def require_pair(left, right, assertion='lcd'):
    if key(left) is None and key(right) is None:
        return None
    return require_same([read(left, assertion), read(right, assertion)], f'{left} vs {right}', assertion)


def require_runs(folders, assertion='lcd'):
    """Also revalidate cached compose verdicts; an old PASS is not class proof."""
    declared = {}
    for folder in map(Path, folders):
        directories = [folder] + [p for p in [folder/'files', *folder.glob('s[0-9]*')] if p.is_dir()]
        for directory in directories:
            for path in directory.iterdir():
                if path.is_file() and key(path) is not None:
                    item = path.relative_to(folder).with_suffix('').as_posix()
                    declared.setdefault(item, []).append(read(path, assertion))
    return {item: require_same(values, item, assertion) for item, values in declared.items()}


# Displayed pairs (az.py collect_pairs, z_shotepoch.c's shotpair mode) and the panel pixel conventions.
PAIRS_RECEIPT = 'pairs.json'
PAIR_NAME = re.compile(r'^q(\d+)_f(\d+)_(top|bottom)\.bmp$', re.I)
DISPLAYED_PAIR, SEPARATE = 'displayed-pair', 'separate'
REP565 = 'rep565'  # RGB565 to 8 bits by bit replication: R/B (v<<3)|(v>>2), G (v<<2)|(v>>4); 0xFFFF is 255,255,255
SHIFT565 = 'shift565'  # the older writers' shift-only expansion: 0xFFFF reads 248,252,248
LEGACY_PIXELS = 'legacy-unknown'
PIXELS = {
    'rgb8': 'BGR8 page, bytes unmodified',
    'rgb565-' + REP565: 'RGB565 page, expanded by bit replication (0xFFFF is 255,255,255)',
    LEGACY_PIXELS: 'raw panel format not recorded; a guest BMP of an RGB565 page is shift-decoded '
                   '(0xFFFF reads 248,252,248)',
}
SEPARATE_NOTE = ('separate per-screen observations with no known common epoch: the same frame number is not a '
                 'displayed pair (az.py --pairs saves one)')


def pixels(record):
    """The pixel convention of a receipt's screen record (format, decoder); no recorded format is legacy."""
    fmt, decoder = record.get('format'), record.get('decoder')
    if fmt is None and decoder in (None, SHIFT565):
        return LEGACY_PIXELS
    if fmt == 'rgb8' and decoder == REP565:
        return 'rgb8'
    if fmt == 'rgb565' and decoder == REP565:
        return 'rgb565-' + REP565
    raise ValueError(f'UNQUALIFIED pixel convention: format {fmt!r} decoder {decoder!r}')


@lru_cache(maxsize=4)
def _pairs(text):
    # Reuse the parse across a window, never a verdict based on file size and time.
    return json.loads(text)


def settled_pair(entry):
    """Only an explicit second sample can attest observation on both sides of the copy."""
    post = entry.get('settled_v2')
    if not isinstance(post, dict) or set(post) != {'pub', 'seen'}:
        return False
    polls = entry.get('polls')
    if type(polls) is not int or not 0 <= polls <= 60 or entry.get('size') != dict(top=[400, 240], bottom=[320, 240]):
        return False
    pub = entry.get('pub')
    return all(isinstance(pair, list) and len(pair) == 2 and
               all(type(x) is int and 0 <= x <= 0xffffffff for x in pair) and pair == pub
               for pair in (pub, entry.get('seen'), post['pub'], post['seen']))


def _admission(entry, folder, modern, asked, evidence):
    """Why a pairs.json entry is no displayed pair, or None. az.py admitted it with no problems; a receipt that
    records the run's complete/problems (modern) must say admitted: true and give each screen a decoder, while only a
    receipt from before both (no complete key) is judged on the same evidence alone. Each screen's slot names exactly
    this present's picture of that screen (q<seq>_f<frame>_<screen>.bmp, the entry's own seq and frame), beside the
    receipt with the bytes it hashed, now; both publication counters were logged; both screens have a format record
    or neither has. asked: (name, sha256) of the bytes a caller read of one of the two panels, judged instead of
    reading that file again."""
    admitted = entry.get('admitted', None if modern else True)
    if admitted is not True or entry.get('problems'):
        return 'az.py did not admit it: ' + '; '.join(map(str, entry.get('problems') or ['no admission recorded']))
    pub, seq, frame = entry.get('pub'), entry.get('seq'), entry.get('frame')
    if not (isinstance(pub, list) and len(pub) == 2 and all(type(v) is int and v >= 0 for v in pub)):
        return 'it has no publication counter for each screen'
    legacy = set()
    for screen in ('top', 'bottom'):
        record = entry.get(screen)
        name = record.get('file') if isinstance(record, dict) else None
        if type(seq) is not int or type(frame) is not int or name != f'q{seq:06d}_f{frame:05d}_{screen}.bmp':
            return f'its {screen} slot does not name this present\'s {screen} picture ({name})'
        if modern and record.get('decoder') is None:
            return f'its {screen} picture has no page format decoder record'
        try:
            if asked is not None and asked[0] == name:
                same = asked[1] == record.get('sha256')
            else:
                same = evidence.digest(folder / name) == record.get('sha256')
        except OSError:
            same = False
        if not same:
            return f'its {screen} picture {name} is missing or changed'
        legacy.add(pixels(record) == LEGACY_PIXELS)
    if len(legacy) != 1:
        return 'one screen has a page format record and the other none'
    if 'settled_v2' in entry and (not modern or True in legacy or not settled_pair(entry)):
        return 'invalid settled-v2 observation'
    return None


def displayed_pair(path, data=None, *, evidence=None):
    """The az.py --pairs receipt's facts for a pair picture (q<seq>_f<frame asked>_<screen>.bmp), or None for any
    other name. A pair-named picture is refused unless its pairs.json binds these bytes to an admitted, complete pair
    (_admission): never a pair by name, nor by one surviving side. first: the frame's pair (pairs.json frames), as
    --shots keeps a frame's first save. run_complete: the run's whole collection passed (None: a receipt before it
    was recorded); admission is per pair, so a failed run's admitted pairs still bind their own presents.
    data: the picture's bytes as the caller read them (to decode): those bytes are what the receipt must bind."""
    path = Path(path)
    match = PAIR_NAME.fullmatch(path.name)
    if match is None:
        return None
    seq, frame, screen = int(match[1]), int(match[2]), match[3].lower()
    receipt_path = path.parent / PAIRS_RECEIPT
    try:
        evidence = evidence if evidence is not None else Evidence()
        receipt = evidence.once(_pairs, receipt_path, lambda: _pairs(evidence.read(receipt_path).decode('utf-8')))
        entries = [e for e in receipt['pairs'] if e.get('seq') == seq and e.get('frame') == frame]
        entry = entries[0] if len(entries) == 1 else {}
        record = entry.get(screen) or {}
        bound = record.get('file') == path.name  # _admission hashes both named panels, once each.
        first = receipt['frames'].get(str(frame)) == seq
        complete = receipt.get('complete')
        modern = 'complete' in receipt
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as error:
        raise ValueError(f'UNQUALIFIED displayed pair: {path}: unreadable {PAIRS_RECEIPT} ({error})') from error
    if not bound:
        raise ValueError(f'UNQUALIFIED displayed pair: {path}: its {PAIRS_RECEIPT} does not bind these bytes')
    asked = None if data is None else (path.name, hashlib.sha256(data).hexdigest())
    if (reason := _admission(entry, path.parent, modern, asked, evidence)) is not None:
        raise ValueError(f'UNQUALIFIED displayed pair: {path}: {reason}')
    result = dict(seq=seq, frame=frame, screen=screen, pub=entry['pub'].copy(), first=first, pixels=pixels(record),
                  run_complete=complete)
    if 'settled_v2' in entry:
        result['settled_v2'] = {key: sample.copy() for key, sample in entry['settled_v2'].items()}
    return result


def observation(path, data=None, *, evidence=None):
    """Provenance of a validated pair, a separate panel picture, or neither (application or desktop capture)."""
    pair = displayed_pair(path, data, evidence=evidence)
    if pair is not None:
        return dict(kind=DISPLAYED_PAIR, seq=pair['seq'], pub=pair['pub'], pixels=pair['pixels'],
                    run_complete=pair['run_complete'])
    if key(path) is None:
        return None
    return dict(kind=SEPARATE, pixels=LEGACY_PIXELS)


def require_comparable(left, right, a, b):
    """A displayed pair's picture compares only with another pair's, and a recorded pixel convention never with a
    legacy one (its RGB565 pages may be shift-decoded). Ordinary shots keep comparing with ordinary shots.
    a, b: left's and right's observation() of the bytes compared."""
    if DISPLAYED_PAIR not in ((a or {}).get('kind'), (b or {}).get('kind')):
        return
    if a is None or b is None or a['kind'] != b['kind']:
        raise ValueError(f'UNQUALIFIED capture provenance: {left} vs {right}: a displayed pair against a separate '
                         'observation')
    if (a['pixels'] == LEGACY_PIXELS) != (b['pixels'] == LEGACY_PIXELS):
        raise ValueError(f'UNQUALIFIED pixel convention: {left} vs {right}: {a["pixels"]} against {b["pixels"]}; '
                         'a capture without a recorded format cannot be compared under the recorded convention')
