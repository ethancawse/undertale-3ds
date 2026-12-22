"""A sprite's texels, read for the one question the composer's builder asks of them: is every frame one colour?

A cover that goes to a fill gives up its geometry: the fill paints one colour over the game rectangle. From a
rectangle that is the call's colour. From a sprite it is right only when the frame drawn is one colour, every texel
the same, alpha included; a flash that scales a white pixel over the view is, a picture that happens to cover the
view is not. So the builder proves it here before it lets a sprite call take a fill (compose_pack.py, `fill_rows`).

Two sources give the same frames: a data.win's texture pages (`Pages`: GameMaker 1.x sprites and 8-bit RGB or RGBA
PNG pages, what UNDERTALE ships) and the tests' plain lists (`from_lists`). A frame is
    (bounding width, bounding height, x, y, w, h, texels)
with the texels w * h RGBA quads in rows, placed at (x, y) of the bounding box; the rest of the box is clear.
Only the rows a frame needs are unfiltered: a page is megabytes and a flash is four texels.
"""
import struct
import zlib

PNG = b'\x89PNG\r\n\x1a\n'


class Unread(ValueError):
    """The texels cannot be read: nothing is proved about them."""


def _paeth(a, b, c):
    pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
    return a if pa <= pb and pa <= pc else b if pb <= pc else c


class Page:
    """One PNG page. rows(y0, y1, x1) gives rows [y0, y1) as RGBA bytes of pixels [0, x1)."""

    def __init__(self, d, p):
        if bytes(d[p:p + 8]) != PNG:
            raise Unread('a texture page is not a PNG')
        o, idat, head = p + 8, [], None
        while True:
            if o + 12 > len(d):
                raise Unread('a texture page ends early')
            ln = struct.unpack_from('>I', d, o)[0]
            kind = bytes(d[o + 4:o + 8])
            if kind == b'IHDR':
                head = struct.unpack_from('>IIBBBBB', d, o + 8)
            elif kind == b'IDAT':
                idat.append(bytes(d[o + 8:o + 8 + ln]))
            elif kind == b'IEND':
                break
            o += 12 + ln
        if head is None or head[2] != 8 or head[3] not in (2, 6) or head[6] != 0:
            raise Unread('a texture page is not an 8-bit RGB or RGBA PNG without interlace')
        self.w, self.h, self.ch = head[0], head[1], 4 if head[3] == 6 else 3
        self.stride = self.w * self.ch
        try:
            self.raw = zlib.decompress(b''.join(idat))
        except zlib.error:
            raise Unread('a texture page does not inflate')
        if len(self.raw) < (self.stride + 1) * self.h:
            raise Unread('a texture page is short')
        self.done = {}   # row: its first bytes, unfiltered

    def _row(self, y, n):
        """Row y's first n bytes, unfiltered. A filter that reads the row above needs that row's first n bytes too;
        one that does not (none, or left only) starts the chain."""
        need = []
        while y >= 0 and len(self.done.get(y, b'')) < n:
            need.append(y)
            if self.raw[y * (self.stride + 1)] in (0, 1):
                break
            y -= 1
        ch = self.ch
        for y in reversed(need):
            at = y * (self.stride + 1)
            f, line = self.raw[at], bytearray(self.raw[at + 1:at + 1 + n])
            up = self.done.get(y - 1, bytes(n)) if y else bytes(n)
            if f == 1:
                for x in range(ch, n):
                    line[x] = (line[x] + line[x - ch]) & 255
            elif f == 2:
                for x in range(n):
                    line[x] = (line[x] + up[x]) & 255
            elif f == 3:
                for x in range(n):
                    line[x] = (line[x] + (((line[x - ch] if x >= ch else 0) + up[x]) >> 1)) & 255
            elif f == 4:
                for x in range(n):
                    line[x] = (line[x] + (_paeth(line[x - ch], up[x], up[x - ch]) if x >= ch else up[x])) & 255
            elif f != 0:
                raise Unread('a texture page has a filter this does not read')
            self.done[y] = bytes(line)
        return self.done[y if not need else need[0]]

    def rect(self, x, y, w, h):
        """The w * h texels at (x, y), as RGBA bytes in rows."""
        if w <= 0 or h <= 0 or x < 0 or y < 0 or x + w > self.w or y + h > self.h:
            raise Unread('a frame lies outside its texture page')
        out, ch = bytearray(), self.ch
        for row in range(y, y + h):
            line = self._row(row, (x + w) * ch)[x * ch:(x + w) * ch]
            out += line if ch == 4 else b''.join(line[i:i + 3] + b'\xff' for i in range(0, len(line), 3))
        return bytes(out)


class Pages:
    """A data.win's sprites and texture pages. `dw` is tools/aot/gmlaot's DataWin."""

    def __init__(self, dw):
        self.dw, self.pages = dw, {}
        self.sprites, self.textures = self._table('SPRT'), self._table('TXTR')

    def _table(self, chunk):
        start, size = self.dw.chunks.get(chunk, (0, 0))
        if not size:
            return ()
        return struct.unpack_from('<%dI' % self.dw.u32(start), self.dw.data, start + 4)

    def frames(self, sprite):
        dw, d = self.dw, self.dw.data
        try:
            out = []
            for t in self.frame_offsets(sprite):
                sx, sy, sw, sh, tx, ty, tw, th, bw, bh, page = struct.unpack_from('<11H', d, t)
                if (sw, sh) != (tw, th):
                    raise Unread('a frame is stored at another scale')
                if not 0 <= page < len(self.textures):
                    raise Unread('a frame names no texture page')
                if page not in self.pages:
                    self.pages[page] = Page(d, dw.u32(self.textures[page] + 4))
                out.append((bw, bh, tx, ty, tw, th, self.pages[page].rect(sx, sy, sw, sh)))
            return out
        except (struct.error, IndexError):
            raise Unread('the sprite table is not in the form this builder reads')

    def frame_offsets(self, sprite):
        if not 0 <= sprite < len(self.sprites) or not self.sprites[sprite]:
            raise Unread('the data has no sprite %d' % sprite)
        p = self.sprites[sprite]
        count = self.dw.u32(p + 56)
        if not 0 < count < 0x10000:
            raise Unread('a sprite with no frames, or in a form this builder does not read')
        return struct.unpack_from('<%dI' % count, self.dw.data, p + 60)

    def frame_items(self, sprite):
        """The original TPAG index of each stored frame rectangle."""
        try:
            ids = {offset: index for index, offset in enumerate(self._table('TPAG'))}
            return [ids[offset] for offset in self.frame_offsets(sprite)]
        except (KeyError, struct.error, IndexError) as exc:
            raise Unread('a sprite frame names no original texture item') from exc


def opaque_frames(frames):
    """Frame indices whose entire stored (possibly trimmed) rectangle has alpha 255."""
    return [i for i, (_, _, _, _, w, h, texels) in enumerate(frames)
            if w > 0 and h > 0 and len(texels) == 4 * w * h and texels[3::4].count(b'\xff') == w * h]


def from_lists(frames):
    """The tests' frames: each a list of rows of 0xRRGGBBAA numbers (the whole bounding box), or
    {"size": [bw, bh], "at": [x, y], "rows": [...]} for a frame stored trimmed."""
    out = []
    for f in frames:
        rows = f['rows'] if isinstance(f, dict) else f
        h, w = len(rows), len(rows[0]) if rows else 0
        if any(len(r) != w for r in rows):
            raise Unread('ragged rows')
        x, y = f.get('at', (0, 0)) if isinstance(f, dict) else (0, 0)
        bw, bh = f.get('size', (w, h)) if isinstance(f, dict) else (w, h)
        out.append((bw, bh, x, y, w, h, b''.join(struct.pack('>I', v) for r in rows for v in r)))
    return out


def not_one_colour(frames):
    """None when every frame is one colour (its every texel the same four bytes, and the texels fill its bounding
    box); or what is wrong with the first frame that is not. The frames may differ from each other: a draw shows
    one."""
    if not frames:
        return 'it has no frames'
    for n, (bw, bh, x, y, w, h, texels) in enumerate(frames):
        if w <= 0 or h <= 0 or len(texels) != 4 * w * h:
            return 'frame %d has no texels' % n
        if (x, y, w, h) != (0, 0, bw, bh):
            return 'frame %d is stored trimmed: part of its box is clear' % n
        if texels != texels[:4] * (w * h):
            at = next(i for i in range(w * h) if texels[4 * i:4 * i + 4] != texels[:4])
            return 'frame %d is not one colour (the texel at %d, %d is not the one at 0, 0)' % (n, at % w, at // w)
    return None
