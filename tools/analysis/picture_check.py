"""Byte-level facts about benchmark pictures, for any claim that a picture is missing a layer or is black.

    py -3 -I tools/analysis/picture_check.py <result dir or picture> ... [--ref DIR ...] [--azahar] [--json out.json]
        [--black-level 16] [--strict]

Inputs are 3DS result directories (a `files/` folder inside one is used when the pictures are there, as in
`dist/remote/<row>/`), Azahar harness folders, or single pictures: `top_`, `right_`, `shot_` and `bottom_`
captures, BMP (what the console writes) or PNG (what the Azahar harness keeps). No packages are needed.

For each picture:
- md5 of the file, and its size;
- non-black share: the percentage of pixels with any channel above --black-level (default 16);
- for a top (or right-eye) capture with a `shot_` of the same frame: how the application surface sits in it, as the
  renderer's present() places it, and the share of the top's pixels in that rectangle that differ from it.
  `1:1` is Native drawing: the surface centred at floor((topW - w) / 2), floor((240 - h) / 2), which is the 40 px
  margin in Standard (400 px) and 240 px in Wide (800 px). `scaled` is Full drawing (topScale; Wide doubles the horizontal scale), compared by
  sampling the first texel of each block: approximate, as the detail-keeping shrink can take the second texel and
  smoothing averages. Zoom mode's 1:1 crop (retired) is not recognised: an old Zoom capture reads as
  `scaled` with a large mismatch.
- against every --ref directory (the other model, a repeat, the desktop runner): the matching frame's pixel-diff
  count, peak channel delta and bounding box. A reference without a 3DS prefix (the desktop runner's
  --screenshot pattern) counts as the application capture of the last number in its name. A reference that is
  an integer multiple of the picture's size is sampled at the first pixel of each block (labelled `sampled`).

Identical bytes with opposite verdicts mean the verdict is wrong (docs/3ds-hardware.md): a "missing layer" needs
a byte check before it counts. A real missing layer is a pixel difference from a reference; a black
top is a non-black share near zero.

Saved-settings leaks in inputs or references refuse either picture verdict (exit 2).
Missing SD settings evidence makes the verdict UNKNOWN (exit 2), with byte diagnostics retained.
Legacy missing native settings evidence is listed as UNVERIFIED.
Native picture comparisons with bound SD evidence require identical settings.ini bytes, expected settings and accepted pins.
Exit code: 0 on success; with --strict, 1 when a 1:1 top differs from its application capture or a
reference differs on the top, right, application image or either panel of a displayed pair. Separate
lab bottom_ captures are left out. Exit 2 on invalid or incomparable evidence. Release --strict
counts file bytes on both screens: changing Stats and log text on the bottom screen makes a release pair differ.

LCD references (top/right/bottom) require matching [shotepoch] classes in
log.txt beside the pictures or one directory above, or the console log of a
hardware row. A bottom-Off capture requires the shown framebuffer. Missing/mixed classes are
UNQUALIFIED input (exit 2), even for equal bytes. LCD assertions are the default;
--assertion render-target explicitly compares GPU targets and excludes CPU painters.

Panel provenance (capture_class): an ordinary top_/right_/bottom_ picture is a separate per-screen observation with no
known common epoch, of legacy pixels (format unrecorded; a guest BMP shift-decodes RGB565, 0xFFFF reading 248,252,248).
Each row and the notes at the table's end say so. A displayed pair (az.py --pairs: a run folder's pairs/, or that
folder, with q<seq>_f<frame>_<screen>.bmp bound by pairs.json) is listed as its screen of the frame asked (the frame's
pair; the frame's other presents with suffix _q<seq>), with its present and recorded pixel convention. A pair picture
compares only with another pair's at the same size, and a recorded convention never with a legacy one (exit 2).
Displayed pairs show LCD output, not render targets. In strict mode a reference must cover every selected panel and
present; a one-file selection compares only that panel. Without a reference the report is inventory, not equality.

Release screen output uses only Azahar `--shots` guest BMPs, as numbered by the harness, and compares
only with release screen output. Pass the run directory, its `shots/` folder, or an original shot file.
Keep the original `run.json`, `log.txt` and `shots/shots.json` plus the unchanged `manifest.json`
from `milestone.py run` or `milestone.py unit` at the Azahar run root. The run's ELF/3DSX digests
must match one composed UNDERTALE release arm in that manifest. Keep the boot's `settings.ini`:
its bytes, the guest's bench launch and accepted settings, the boot stamp, the requested frames,
the guest save log and the shot receipt must agree with the run. Lab keys and shot epochs refuse
the verdict. This compares guest screen output, not LCD scanout, GPU targets or framebuffer
painters; PNGs are not original guest shots. Use `--source REPO` if the guest build's source
commit is not available in this checkout.
"""
import argparse
import hashlib
import json
import os
import re
import struct
import sys
import zlib
from pathlib import Path
from typing import NamedTuple

# -I removes the script directory; resolve only this repository's sibling helpers.
sys.path.insert(0, str(Path(__file__).resolve().parent))
import capture_class
try:
    import settings_leak  # checkout-only capture evidence: settings receipts and release-arm binding
except ModuleNotFoundError:
    settings_leak = None

TOP_H = 240
NAME = re.compile(r'^(top|right|shot|bottom)_(\d+)(.*)$')
KIND_ORDER = {'top': 0, 'right': 1, 'shot': 2, 'bottom': 3}
RELEASE_AZAHAR = 'release-azahar-v1'
RELEASE_ASSERTION = 'release-screen-output'


class _Binding(NamedTuple):
    release_digest: str | None = None
    observation: dict | None = None
    declarations: dict | None = None
    renderer: str | None = None
    renderer_problem: str | None = None
    declaration_name: str | None = None


class Picture:
    """An RGB picture: rows of bytes, three per pixel, top row first."""

    def __init__(self, width, height, rows, md5='', size=0, path=''):
        self.width, self.height, self.rows = width, height, rows
        self.md5, self.size, self.path = md5, size, path
        # load()'s _bind of the bytes these rows came from; a picture with no path claims nothing, and one with a path
        # that load() did not read cannot be graded (its claims would describe other bytes).
        self.bound = None if path else _Binding()


def read_bmp(data):
    if data[:2] != b'BM' or len(data) < 54:
        raise ValueError('not a BMP')
    off = struct.unpack_from('<I', data, 10)[0]
    w, h = struct.unpack_from('<ii', data, 18)
    bits = struct.unpack_from('<H', data, 28)[0]
    comp = struct.unpack_from('<I', data, 30)[0]
    if bits not in (24, 32) or comp not in (0, 3):
        raise ValueError('BMP with %d bits, compression %d: only 24/32-bit uncompressed' % (bits, comp))
    step = bits // 8
    stride = (abs(w) * step + 3) & ~3
    w, bottom_up, h = abs(w), h > 0, abs(h)
    if off + stride * (h - 1) + w * step > len(data):
        raise ValueError('BMP truncated')
    rows = []
    for y in range(h):
        sy = h - 1 - y if bottom_up else y
        r = data[off + sy * stride: off + sy * stride + w * step]
        out = bytearray(w * 3)
        out[0::3], out[1::3], out[2::3] = r[2::step], r[1::step], r[0::step]
        rows.append(bytes(out))
    return w, h, rows


def _paeth(a, b, c):
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    return a if pa <= pb and pa <= pc else (b if pb <= pc else c)


def read_png(data):
    if data[:8] != b'\x89PNG\r\n\x1a\n':
        raise ValueError('not a PNG')
    p, idat, palette, ihdr = 8, [], None, None
    while p + 8 <= len(data):
        n, kind = struct.unpack_from('>I4s', data, p)
        body = data[p + 8:p + 8 + n]
        if kind == b'IHDR':
            ihdr = struct.unpack('>IIBBBBB', body)
        elif kind == b'PLTE':
            palette = body
        elif kind == b'IDAT':
            idat.append(body)
        elif kind == b'IEND':
            break
        p += 12 + n
    if ihdr is None:
        raise ValueError('PNG without IHDR')
    w, h, depth, ctype, _, _, interlace = ihdr
    channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}.get(ctype)
    if depth != 8 or channels is None or interlace != 0 or (ctype == 3 and palette is None):
        raise ValueError('PNG depth %d, colour type %d, interlace %d: only 8-bit non-interlaced' % (depth, ctype, interlace))
    raw = zlib.decompress(b''.join(idat))
    bpp, st = channels, w * channels
    if len(raw) < (st + 1) * h:
        raise ValueError('PNG image data truncated')
    prev, rows = bytearray(st), []
    for y in range(h):
        f = raw[y * (st + 1)]
        line = bytearray(raw[y * (st + 1) + 1:(y + 1) * (st + 1)])
        if f == 1:
            for i in range(bpp, st):
                line[i] = (line[i] + line[i - bpp]) & 255
        elif f == 2:
            for i in range(st):
                line[i] = (line[i] + prev[i]) & 255
        elif f == 3:
            for i in range(st):
                line[i] = (line[i] + (((line[i - bpp] if i >= bpp else 0) + prev[i]) >> 1)) & 255
        elif f == 4:
            for i in range(st):
                line[i] = (line[i] + _paeth(line[i - bpp] if i >= bpp else 0, prev[i], prev[i - bpp] if i >= bpp else 0)) & 255
        elif f != 0:
            raise ValueError('PNG filter %d' % f)
        prev = line
        if ctype == 2:
            rows.append(bytes(line))
        elif ctype == 6:
            out = bytearray(w * 3)
            out[0::3], out[1::3], out[2::3] = line[0::4], line[1::4], line[2::4]
            rows.append(bytes(out))
        elif ctype in (0, 4):
            g = bytes(line[0::channels])
            out = bytearray(w * 3)
            out[0::3] = out[1::3] = out[2::3] = g
            rows.append(bytes(out))
        else:
            rows.append(b''.join(palette[i * 3:i * 3 + 3] for i in line))
    return w, h, rows


def _bind(path, data, evidence):
    """Read all grading evidence with the bytes; against() must not relabel them later."""
    digest = index = renderer = problem = declaration_name = None
    if settings_leak is not None and (root := settings_leak.release_run(path, evidence=evidence)) is not None:
        digest = settings_leak.release_shot_digest(path, root, data, evidence)
    elif (shot := capture_class.key(path)) is not None:
        index = capture_class.log_index(path, evidence=evidence)
        declaration_name = capture_class.saved_name(path, data, evidence=evidence)
        if shot[0] == 'bottom':
            capture_class.from_index(declaration_name, index)
    observed = capture_class.observation(path, data, evidence=evidence)
    try:
        renderer = capture_class.pixel_renderer(Path(path).parent, required=digest is not None, evidence=evidence)
    except capture_class.PixelCardUnproven as error:
        if digest is not None:
            raise  # release loads already require a qualified renderer
        problem = error.detail  # still usable as raw pixels, not as a verdict
    return _Binding(digest, observed, index, renderer, problem, declaration_name)


def _bound(pic):
    if pic.bound is None:
        raise ValueError(f'UNQUALIFIED capture class: {pic.path}: not read by load(), so nothing binds its pixels')
    return pic.bound


def _capture_class(pic, assertion=None):
    binding = _bound(pic)
    if binding.release_digest is not None:
        return RELEASE_AZAHAR
    if binding.declarations is not None:
        return capture_class.from_index(binding.declaration_name, binding.declarations, assertion)
    return None


def _renderer(pic, required):
    binding = _bound(pic)
    if binding.renderer_problem is not None:
        raise capture_class.PixelCardUnproven(binding.renderer_problem)
    if required and binding.renderer is None:
        raise capture_class.PixelCardUnproven(f'{pic.path}: no boot device or Software witness')
    return binding.renderer


def _require_release_assertion(where, assertion):
    if assertion != 'lcd':
        raise ValueError(f'UNQUALIFIED capture assertion: {where}: {RELEASE_AZAHAR} is only a screen-output comparison')


def load(path, *, evidence=None):
    with open(path, 'rb') as f:
        data = f.read()
    evidence = evidence if evidence is not None else capture_class.Evidence()
    bound = _bind(path, data, evidence)  # bind the very bytes decoded and reported
    if data[:2] == b'BM':
        w, h, rows = read_bmp(data)
    elif data[:8] == b'\x89PNG\r\n\x1a\n':
        w, h, rows = read_png(data)
    else:
        raise ValueError('%s: neither BMP nor PNG' % path)
    pic = Picture(w, h, rows, hashlib.md5(data).hexdigest(), len(data), path)
    pic.bound = bound
    return pic


def nonblack_share(pic, level=16):
    """Percentage of pixels with any channel above level."""
    table = bytes(1 if v > level else 0 for v in range(256))
    lit = 0
    for r in pic.rows:
        t = r.translate(table)
        n = len(t) // 3
        if n == 0:
            continue
        a = int.from_bytes(t[0::3], 'big') | int.from_bytes(t[1::3], 'big') | int.from_bytes(t[2::3], 'big')
        lit += a.to_bytes(n, 'big').count(1)
    return 100.0 * lit / (pic.width * pic.height) if pic.width and pic.height else 0.0


def crop(pic, x0, y0, w, h):
    return Picture(w, h, [r[x0 * 3:(x0 + w) * 3] for r in pic.rows[y0:y0 + h]])


def sample(pic, w, h, src_x, src_y):
    """A w x h picture whose pixel (x, y) is pic's (src_x(x), src_y(y))."""
    xs = [src_x(x) for x in range(w)]
    rows = []
    for y in range(h):
        r = pic.rows[src_y(y)]
        out = bytearray(w * 3)
        for i, sx in enumerate(xs):
            out[i * 3:i * 3 + 3] = r[sx * 3:sx * 3 + 3]
        rows.append(bytes(out))
    return Picture(w, h, rows)


def diff(a, b):
    """Pixel-diff count, peak channel delta and bounding box (x0, y0, x1, y1 inclusive) of two equal-size pictures."""
    if (a.width, a.height) != (b.width, b.height):
        raise ValueError('sizes differ: %dx%d vs %dx%d' % (a.width, a.height, b.width, b.height))
    count, peak, box = 0, 0, None
    for y, (ra, rb) in enumerate(zip(a.rows, b.rows)):
        if ra == rb:
            continue
        for x in range(a.width):
            i = x * 3
            if ra[i:i + 3] != rb[i:i + 3]:
                count += 1
                peak = max(peak, abs(ra[i] - rb[i]), abs(ra[i + 1] - rb[i + 1]), abs(ra[i + 2] - rb[i + 2]))
                if box is None:
                    box = [x, y, x, y]
                else:
                    box = [min(box[0], x), min(box[1], y), max(box[2], x), max(box[3], y)]
    return {'pixels': count, 'share': 100.0 * count / (a.width * a.height) if a.width and a.height else 0.0,
            'peak_delta': peak, 'bbox': box}


def top_vs_app(top, shot):
    """How the application capture sits in the top capture (renderer present()), and the mismatch there."""
    top_w = top.width
    if shot.width <= top_w and shot.height <= TOP_H:
        x0, y0 = (top_w - shot.width) // 2, (TOP_H - shot.height) // 2
        d = diff(crop(top, x0, y0, shot.width, shot.height), shot)
        return dict(d, method='1:1', x=x0, y=y0, w=shot.width, h=shot.height)
    # Full drawing: topScale.
    scale = min(400.0 / shot.width, float(TOP_H) / shot.height)
    if scale >= 1.0:
        scale = float(int(scale))
    sx = scale * 2.0 if top_w == 800 else scale
    w, h = int(shot.width * sx), int(shot.height * scale)
    x0, y0 = (top_w - w) // 2, (TOP_H - h) // 2
    if w <= 0 or h <= 0 or w > top_w or h > TOP_H:
        return {'method': 'none', 'note': 'application capture does not fit the top'}
    shrunk = sample(shot, w, h, lambda x: min(shot.width - 1, int(x / sx)), lambda y: min(shot.height - 1, int(y / scale)))
    d = diff(crop(top, x0, y0, w, h), shrunk)
    return dict(d, method='scaled', x=x0, y=y0, w=w, h=h)


def _displayed_pair(observation):
    return observation is not None and observation['kind'] == capture_class.DISPLAYED_PAIR


def _require_displayed_assertion(path, assertion):
    if assertion == 'render-target':
        raise ValueError(f'UNQUALIFIED capture assertion: {path}: a displayed pair shows LCD output, not a render target')


def against(pic, ref, assertion='lcd', *, azahar=False):
    """Diff of pic against a same-frame reference; only ordinary pictures allow integer resampling."""
    capture_class.require_same_renderer((_renderer(pic, azahar), _renderer(ref, azahar)))
    a, b = _bound(pic), _bound(ref)
    capture_class.require_comparable(pic.path, ref.path, a.observation, b.observation)
    pair = f'{pic.path} vs {ref.path}'
    if _displayed_pair(a.observation):
        _require_displayed_assertion(pair, assertion)
        if (pic.width, pic.height) != (ref.width, ref.height):
            raise ValueError(f'UNQUALIFIED displayed pair: {pair}: panel dimensions differ '
                             f'({pic.width}x{pic.height} vs {ref.width}x{ref.height})')
    values = [_capture_class(p, assertion) for p in (pic, ref)]
    reference_class = None if values == [None, None] else capture_class.require_same(values, pair, assertion)
    release = reference_class == RELEASE_AZAHAR
    if release:
        _require_release_assertion(pair, assertion)
        if capture_class.key(pic.path) != capture_class.key(ref.path):
            raise ValueError(f'UNQUALIFIED capture class: {pair}: different release screen or frame')
    out = {'ref': ref.path, 'ref_md5': ref.md5, 'identical_bytes': pic.md5 == ref.md5}
    if reference_class is not None:
        out['capture_class'] = reference_class
        out['assertion'] = RELEASE_ASSERTION if release else assertion
    if release:
        out['ref_sha256'] = b.release_digest
        out['identical_bytes'] = a.release_digest == b.release_digest
    if (ref.width, ref.height) == (pic.width, pic.height):
        out.update(diff(pic, ref), method='same size')
        return out
    if not release:
        kx, ky = ref.width // pic.width if pic.width else 0, ref.height // pic.height if pic.height else 0
        if kx >= 1 and ky >= 1 and kx * pic.width == ref.width and ky * pic.height == ref.height:
            out.update(diff(pic, sample(ref, pic.width, pic.height, lambda x: x * kx, lambda y: y * ky)),
                       method='sampled 1/%dx1/%d' % (kx, ky))
            return out
    out.update(method='size differs', note='%dx%d vs %dx%d' % (pic.width, pic.height, ref.width, ref.height))
    return out


def picture_key(path, desktop=False, *, evidence=None, assertion='lcd'):
    """(kind, frame, suffix) from a capture's file name. A displayed pair's picture (bound by its pairs.json) is its
    screen of the frame asked, suffix _q<seq> unless it is that frame's pair; a desktop picture is the application
    capture of its last number."""
    pair = capture_class.displayed_pair(path, evidence=evidence)
    if pair is not None:
        _require_displayed_assertion(path, assertion)
        return pair['screen'], pair['frame'], '' if pair['first'] else '_q%06d' % pair['seq']
    stem = os.path.splitext(os.path.basename(path))[0]
    m = NAME.match(stem)
    if m:
        return m.group(1), int(m.group(2)), m.group(3)
    if desktop:
        nums = re.findall(r'\d+', stem)
        if nums:
            return 'shot', int(nums[-1]), ''
    return None


def list_pictures(path, desktop=False, *, evidence=None, assertion='lcd'):
    """{(kind, frame, suffix): file} for a run directory or a single picture."""
    evidence = evidence if evidence is not None else capture_class.Evidence()
    if os.path.isfile(path):
        k = picture_key(path, True, evidence=evidence, assertion=assertion)
        return {k: path} if k else {}
    found = {}
    directories = [path, os.path.join(path, 'files')]
    if evidence.is_file(Path(path) / 'shots/shots.json'):
        directories.append(os.path.join(path, 'shots'))
    if evidence.is_file(Path(path) / 'pairs' / capture_class.PAIRS_RECEIPT):
        directories.append(os.path.join(path, 'pairs'))
    for d in directories:
        if not os.path.isdir(d):
            continue
        for name in sorted(os.listdir(d)):
            if os.path.splitext(name)[1].lower() not in ('.bmp', '.png'):
                continue
            k = picture_key(os.path.join(d, name), desktop, evidence=evidence, assertion=assertion)
            if k and k not in found:
                found[k] = os.path.join(d, name)
        if found:
            break
    return found


def settings_path(path, pictures):
    """What a run's settings are judged on: the az.py shots/ or pairs/ folder list_pictures took its pictures from
    (settings_leak.run_output binds it to the run, or leaves it unbound), else path itself."""
    folder = os.path.dirname(next(iter(pictures.values()), ''))
    if os.path.isdir(path) and folder in (os.path.join(path, name) for name in settings_leak.RUN_OUTPUTS):
        return folder
    return path


def _unbound(folder, evidence):
    """A shots/ or pairs/ folder from before collection_id: settings_leak.run_output names no run for it."""
    try:
        return settings_leak.run_output(Path(folder), evidence) is None
    except (OSError, ValueError, KeyError, TypeError, AttributeError):
        return False  # a broken binding is already FAIL


class PictureVerdictRefused(ValueError):
    """Settings evidence prevents a picture verdict; byte diagnostics are in report."""

    def __init__(self, report):
        self.report = report
        reasons = [settings_leak.summary(p, s) for p, s in setting_reports(report).items()
                   if s['verdict'] in ('NOT ISOLATED', 'FAIL', 'UNKNOWN')]
        conflicts = comparison_issues(report)
        label = ('REFUSED: ' + '; '.join(conflicts) if conflicts
                 else 'REFUSED: settings leak' if any(e['picture_verdict'] == 'REFUSED' for e in report)
                 else 'UNKNOWN: incomplete SD settings evidence')
        super().__init__(f'picture verdict {label}; ' + '; '.join(reasons))


def check(inputs, refs=(), level=16, source=None, assertion='lcd', *, azahar=False):
    """Byte report in picture order; raise PictureVerdictRefused on settings leaks.

    The exception retains .report for inspection. UNVERIFIED evidence is reported
    without refusing, for both library callers and the CLI. Set azahar=True
    for an Azahar-only verdict, which requires a boot witness for every arm.
    """
    if settings_leak is None:
        raise RuntimeError('No picture verdict: settings_leak.py (the settings-leak check) is not in this copy')
    evidence = capture_class.Evidence()
    ref_sets = [(r, list_pictures(r, desktop=True, evidence=evidence, assertion=assertion)) for r in refs]
    input_sets = {src: list_pictures(src, evidence=evidence, assertion=assertion) for src in inputs}
    pictures = {**dict(ref_sets), **input_sets}
    renderers = {p: capture_class.pixel_renderer(p, required=azahar, evidence=evidence) for p in (*inputs, *refs)}
    for src in inputs:
        capture_class.require_same_renderer(renderers[p] for p in (src, *refs))
    release_runs = {p: settings_leak.release_run(p, evidence=evidence) for p in (*inputs, *refs)}
    targets = {p: root or settings_path(p, pictures[p]) for p, root in release_runs.items()}
    settings = {str(p): settings_leak.check_path(targets[p], repo=(source or settings_leak.REPO) if root else source,
                                                reference=p in refs, evidence=evidence)
                for p, root in release_runs.items()}
    # A run root whose pictures are an unbound collection: the pictures keep that reading, but the run's own settings
    # still refute a match between such roots (negative only: agreement proves nothing).
    runs = {str(p): settings_leak.check_path(p, repo=source, reference=p in refs, evidence=evidence)
            for p, root in release_runs.items()
            if root is None and targets[p] != p and _unbound(targets[p], evidence)}
    cache = {}

    def get(p):
        if p not in cache:
            cache[p] = load(p, evidence=evidence)
        return cache[p]

    report = []
    for src in inputs:
        pics = input_sets[src]
        if not pics:
            raise ValueError('%s: no top_/right_/shot_/bottom_ pictures' % src)
        compared = {str(p): settings[str(p)] for p in (src, *refs)}
        conflict = settings_leak.comparison_issue(compared)
        if conflict is None and runs.keys() & compared.keys():
            refuted = settings_leak.settings_conflict({p: runs.get(p, s) for p, s in compared.items()})
            if refuted:
                conflict = f"{refuted} (the runs' own settings; their pictures are not bound to them)"
        for key in sorted(pics, key=lambda k: (k[1], k[2], KIND_ORDER[k[0]])):
            kind, frame, suffix = key
            pic = get(pics[key])
            _renderer(pic, azahar)
            reference_class = _capture_class(pic, assertion)
            if reference_class == RELEASE_AZAHAR:
                _require_release_assertion(pic.path, assertion)
            else:
                capture_class.require_assertion(reference_class, pic.path, assertion)
            entry = {'input': src, 'file': pics[key], 'kind': kind, 'frame': frame, 'suffix': suffix, 'md5': pic.md5,
                     'bytes': pic.size, 'width': pic.width, 'height': pic.height,
                     'nonblack_share': round(nonblack_share(pic, level), 3)}
            entry['settings'] = compared
            if conflict:
                entry['settings_conflict'] = conflict
            entry['picture_verdict'] = ('REFUSED' if conflict or any(s['verdict'] in ('NOT ISOLATED', 'FAIL') for s in entry['settings'].values())
                                        else 'UNKNOWN' if any(s['verdict'] == 'UNKNOWN' for s in entry['settings'].values())
                                        else 'UNVERIFIED' if any(s['verdict'] == 'UNVERIFIED' for s in entry['settings'].values())
                                        else 'AVAILABLE')
            if reference_class is not None:
                report_assertion = RELEASE_ASSERTION if reference_class == RELEASE_AZAHAR else assertion
                entry.update(capture_class=reference_class, assertion=report_assertion)
            if pic.bound.observation is not None:
                entry['observation'] = pic.bound.observation
            if reference_class == RELEASE_AZAHAR:
                entry['sha256'] = pic.bound.release_digest
            if kind in ('top', 'right') and ('shot', frame, suffix) in pics:
                entry['top_vs_app'] = top_vs_app(pic, get(pics[('shot', frame, suffix)]))
            entry['refs'] = []
            for rdir, rpics in ref_sets:
                rp = rpics.get(key)
                if rp is None:
                    if reference_class == RELEASE_AZAHAR or release_runs[rdir] is not None:
                        raise ValueError(f'UNQUALIFIED capture class: {rdir}: missing release frame {kind}_{frame}')
                    entry['refs'].append({'ref_dir': rdir, 'missing': True})
                else:
                    entry['refs'].append(dict(against(pic, get(rp), assertion, azahar=azahar), ref_dir=rdir))
            report.append(entry)
        cache.clear()
    if any(e['picture_verdict'] in ('REFUSED', 'UNKNOWN') for e in report):
        raise PictureVerdictRefused(report)
    return report


def _ref_text(r):
    if r.get('missing'):
        return 'no frame'
    if 'pixels' not in r:
        return r['method'] + ' ' + r.get('note', '')
    if r['identical_bytes']:
        return 'identical sha256' if 'ref_sha256' in r else 'identical md5'
    if r['pixels'] == 0:
        return 'same pixels, different file bytes' if 'ref_sha256' in r else 'same pixels'
    b = r['bbox']
    return '%d px (%.2f%%) peak %d box %d,%d-%d,%d%s' % (r['pixels'], r['share'], r['peak_delta'], b[0], b[1], b[2], b[3],
                                                         '' if r['method'] == 'same size' else ' ' + r['method'])


def _tva_text(t):
    if t is None:
        return '-'
    if t['method'] == 'none':
        return t['note']
    s = '%s @%d,%d %dx%d: ' % (t['method'], t['x'], t['y'], t['w'], t['h'])
    if t['pixels'] == 0:
        return s + 'match'
    b = t['bbox']
    return s + '%d px (%.2f%%) peak %d box %d,%d-%d,%d' % (t['pixels'], t['share'], t['peak_delta'], b[0], b[1], b[2], b[3])


def format_table(report):
    lines = []
    for path, settings in setting_reports(report).items():
        lines.append(settings_leak.summary(path, settings))
    for e in report:
        name = os.path.basename(e['file'])
        digest = f"{e['sha256']} {RELEASE_ASSERTION}" if 'sha256' in e else e['md5'][:10]
        lines.append('%-24s %s %3dx%-3d lit %5.1f%% | top/app %s%s' % (name, digest, e['width'], e['height'],
                                                                    e['nonblack_share'], _tva_text(e.get('top_vs_app')),
                                                                    _observation_text(e.get('observation'))))
        for r in e['refs']:
            lines.append('    vs %-40s %s' % (str(r['ref_dir'])[-40:], _ref_text(r)))
    lines += panel_notes(report)
    return '\n'.join(lines)


def _observation_text(o):
    if o is None:
        return ''
    if _displayed_pair(o):
        return ' | displayed pair q%06d pub %s, %s' % (o['seq'], '/'.join(map(str, o['pub'])), o['pixels'])
    return ' | separate, %s' % o['pixels']


def panel_notes(report):
    """What a reader must not assume of the listed panels: one epoch for an input's top and bottom pictures of one
    frame that are separate observations, colours of legacy pixels, and a whole --pairs run (every asked frame, a
    window without a gap) when its collection failed: each listed pair is only its own admitted present."""
    notes, panels = [], {}
    for e in report:
        o = e.get('observation')
        if o is not None and o['kind'] == capture_class.SEPARATE:
            panels.setdefault((e['input'], e['frame'], e['suffix']), set()).add(e['kind'])
    if any({'top', 'bottom'} <= kinds for kinds in panels.values()):
        notes.append('note: top_/bottom_ pictures here are ' + capture_class.SEPARATE_NOTE)
    if any(e.get('observation', {}).get('pixels') == capture_class.LEGACY_PIXELS for e in report):
        notes.append(f'note: pixels {capture_class.LEGACY_PIXELS}: {capture_class.PIXELS[capture_class.LEGACY_PIXELS]}')
    if any(_displayed_pair(e.get('observation')) and not e['refs'] for e in report):
        notes.append('note: displayed pairs without a reference are inventory only; no equality verdict')
    if any(e.get('observation', {}).get('run_complete') is False for e in report):
        notes.append('note: displayed pairs from a --pairs run whose collection failed (pairs.json problems): each is '
                     'one admitted present; no claim covers the asked frames or window as a whole')
    return notes


def failed(report):
    if conflicts := comparison_issues(report):
        raise ValueError('picture verdict REFUSED: ' + '; '.join(conflicts))
    if any(s['verdict'] in ('NOT ISOLATED', 'FAIL') for s in setting_reports(report).values()):
        raise ValueError('picture verdict refused: settings leak or source failure')
    if any(s['verdict'] == 'UNKNOWN' for s in setting_reports(report).values()):
        raise ValueError('picture verdict UNKNOWN: incomplete SD settings evidence')
    changed = False
    for e in report:
        if e.get('capture_class') == RELEASE_AZAHAR:
            changed |= any(not r['identical_bytes'] for r in e['refs'])
        elif _displayed_pair(e.get('observation')):
            for r in e['refs']:
                if r.get('missing'):
                    raise ValueError(f'UNQUALIFIED displayed pair: {r["ref_dir"]}: no matching panel for {e["file"]}')
                changed |= r['pixels'] != 0
        elif e['kind'] != 'bottom':  # Separate Bottom captures (including console text) stay informational.
            t = e.get('top_vs_app')
            changed |= bool(t and t['method'] == '1:1' and t['pixels']) or any(r.get('pixels') for r in e['refs'])
    return changed


def setting_reports(report):
    return {p: s for e in report for p, s in e.get('settings', {}).items()}


def comparison_issues(report):
    return list(dict.fromkeys(e['settings_conflict'] for e in report if 'settings_conflict' in e))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('inputs', nargs='+', help='result directories or pictures')
    ap.add_argument('--ref', action='append', default=[], help='reference directory or picture (repeatable)')
    ap.add_argument('--json', help='write the full report here')
    ap.add_argument('--source', type=Path, help='explicit source override for the settings check (recorded in output)')
    ap.add_argument('--black-level', type=int, default=16, help='a pixel is lit when any channel exceeds this (16)')
    ap.add_argument('--strict', action='store_true',
                    help='exit 1 on a qualified difference (both panels of displayed pairs; both file digests for '
                         'release shots); given --ref, exit 2 if a selected displayed panel has no comparable match')
    ap.add_argument('--azahar', action='store_true', help='require a compatible boot renderer for every arm')
    ap.add_argument('--assertion', choices=capture_class.ASSERTIONS, default='lcd',
                    help='LCD by default; render-target excludes CPU framebuffer painters and scanout claims')
    a = ap.parse_args(argv)
    try:
        report = check(a.inputs, a.ref, a.black_level, source=a.source, assertion=a.assertion, azahar=a.azahar)
    except PictureVerdictRefused as e:
        report = e.report  # still print/write the byte evidence, then return refusal
    except (OSError, ValueError, zlib.error) as e:
        print('picture_check: %s' % e, file=sys.stderr)
        return 2
    print(format_table(report))
    if a.json:
        with open(a.json, 'w', encoding='utf-8') as f:
            json.dump(report, f, indent=1)
    if conflicts := comparison_issues(report):
        print('picture verdict REFUSED: ' + '; '.join(conflicts))
        return 2
    if any(s['verdict'] in ('NOT ISOLATED', 'FAIL') for s in setting_reports(report).values()):
        print('picture verdict REFUSED: settings leak or source failure; neither a red nor a green call is valid')
        return 2
    if any(s['verdict'] == 'UNKNOWN' for s in setting_reports(report).values()):
        print('picture verdict UNKNOWN: incomplete SD settings evidence')
        return 2
    if a.strict:
        try:
            return int(failed(report))
        except ValueError as e:
            print('picture_check: %s' % e, file=sys.stderr)
            return 2
    return 0


if __name__ == '__main__':
    sys.exit(main())
