"""Path and response-file reads shared by build observation and configured diagnostics."""

import hashlib
import os
from pathlib import Path


TARGET_DIR = 'CMakeFiles/ctrport.dir'


class ReadError(Exception):
    pass


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def native(path, base=None):
    """Resolve a native launcher path without consulting the host's SDK installation."""
    path = Path(path)
    if path.is_absolute():
        return Path(os.path.normpath(path))
    if path.anchor or base is None:
        raise ReadError(f'path {path} is not native and absolute or relative to the build')
    return Path(os.path.normpath(Path(base) / path))


def same(a, b):
    return os.path.normcase(str(a)) == os.path.normcase(str(b))


def inside(path, root):
    try:
        Path(os.path.normcase(str(path))).relative_to(os.path.normcase(str(root)))
        return True
    except ValueError:
        return False


def rsp_words(text):
    """GCC's response-file splitting (libiberty buildargv): whitespace separates, quotes group, backslash escapes."""
    words, cur, have, quote, i = [], [], False, None, 0
    while i < len(text):
        c = text[i]
        if c == '\\':
            # GCC discards a dangling escape. Reject incomplete evidence as link_receipt does:
            # retaining it literally would hide a final .o from the configured link reader.
            if i + 1 == len(text):
                raise ReadError('trailing backslash in a response file')
            cur.append(text[i + 1])
            have, i = True, i + 2
            continue
        if quote:
            if c == quote:
                quote = None
            else:
                cur.append(c)
        elif c in '\'"':
            quote, have = c, True
        elif c in ' \t\n\r\v\f':  # libiberty splits bytes, not Unicode whitespace inside filenames
            if have:
                words.append(''.join(cur))
                cur, have = [], False
        else:
            cur.append(c)
            have = True
        i += 1
    if quote:
        raise ReadError('unterminated quote in a response file')
    if have:
        words.append(''.join(cur))
    return words


def expand_responses(args, build, bound, depth=0, chain=(), *, resolve=native):
    """args with every @file expanded in place, recursively, as GCC does; each file read is added to bound."""
    out = []
    for a in args:
        if not a.startswith('@'):
            out.append(a)
            continue
        path = resolve(a[1:], build)
        key = os.path.normcase(str(path))
        if key in chain:
            raise ReadError('response file %s includes itself' % a)
        if depth >= 8:
            raise ReadError('response files nested deeper than 8 at %s' % a)
        if not path.is_file():
            raise ReadError('response file %s is missing (GCC would pass it on literally)' % a)
        bound.add(path)
        out += expand_responses(rsp_words(path.read_text(encoding='utf-8', errors='strict')), build, bound,
                                depth + 1, chain + (key,), resolve=resolve)
    return out
