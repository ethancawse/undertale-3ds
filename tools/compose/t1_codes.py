"""T1, the M0b adapter's log lines in release form (the release layout): the code table and the decoder.

A release build of the composed route (CTRPORT_M0B_T1: m0b with CTRPORT_RELEASE_SOURCE_URL) writes each of the
adapter's log lines as its call's file and line and its arguments, without the format's text (platform/3ds/diag/
ctr_t1_log.h):
    T1 ctr_m0b.inc:1101 -3 45 s9:no layers d3ff8000000000000 7
This tool rebuilds the table of every such call from the source at the build's commit (its file, its line as the
compiler numbers it, honouring #line, its level and format, and the M0B_ name a fallback line carries with its class
from the names table, tools/analysis/m0b-names-table.tsv), and turns a release log back into the lab's text, line for
line, so the lab's readers (fallscan, the names table) read it as a lab log.

    py -3 tools/compose/t1_codes.py table [--root DIR] [--tsv]    the codes (code, level, args, name, class, format)
    py -3 tools/compose/t1_codes.py decode LOG [--root DIR]       the log with every T1 line as the lab's text
    py -3 tools/compose/t1_codes.py check OBJECT [--root DIR]     no adapter format's text in the release build's
                                                                  z_battlesplit.c object (exit 1 if any)

A fallback's class is read from its code alone (table): a numeric line tells an expected fallback from an unexpected
one without decoding; an expected-under-condition line is graded on its decoded text, as in a lab log.
"""
import argparse
import io
import os
import re
import struct
import subprocess
import sys
import tarfile
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
NAMES_TABLE = 'tools/analysis/m0b-names-table.tsv'
# The adapter's head: its T1 macros are defined at this marker, and the head below it and every file it includes
# after it write T1 lines; the head's lines above it keep their text.
HEAD = 'platform/3ds/diag/ctr_m0b.inc'
MARKER = '#include "ctr_t1_log.h"'
INCLUDER = 'platform/3ds/source/z_battlesplit.c'
INCLUDER_LINE = '#include "../diag/ctr_m0b.inc"'
INCLUDE_DIRS = ('platform/3ds/diag', 'platform/3ds/source', 'engine/src')
# Release log sources compiled as their own objects (not included by the head), each writing T1 lines under its own
# file name with its own T1 printer: asgember's embers, whose lines are outside z_battlesplit.c so that
# the cameras' local statics keep their numbers.
OWN_SOURCES = ('platform/3ds/source/z_asgembertc.c',)
LEVELS = {'logInfo': 'info', 'logWarn': 'warn', 'logError': 'error'}
CALL = re.compile(r'\b(logInfo|logWarn|logError)\s*\(')
SPEC = re.compile(r'%([-+ #0]*)(\*|\d+)?(?:\.(\*|\d*))?(hh|h|ll|l|z|j|t|L)?([diouxXeEfFgGcsp%])')
LINE_DIRECTIVE = re.compile(r'^\s*#\s*line\s+(\d+)(?:\s+"([^"]*)")?')
INCLUDE = re.compile(r'^\s*#\s*include\s+"([^"]+)"', re.M)
CONDITIONAL = re.compile(r'^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b(.*)$')
# A block the release form (CTRPORT_M0B_T1) never compiles: `#ifndef CTRPORT_M0B_T1` or an #if that requires
# !defined(CTRPORT_M0B_T1) (labkeys' lab readers; lever1's stars, rcjoin r15), and the playtest's own blocks
# (`#ifdef CTRPORT_PLAY_TEST`, or an #if that is a conjunction with defined(CTRPORT_PLAY_TEST): CMake refuses a
# playtest release; twocamspec's -pt default, rcjoin r15). A file included only there writes no T1 line, and a call
# there has no code.
NOT_T1 = re.compile(r'!\s*defined\s*\(?\s*CTRPORT_M0B_T1\b')
PLAY_TEST = re.compile(r'(?<!!)\bdefined\s*\(?\s*CTRPORT_PLAY_TEST\b')


def never_release(kind, rest):
    """Whether the #if branch of this conditional (#if/#ifdef/#ifndef and its text) is one the release form skips."""
    cond = rest.split('//')[0].strip()
    if kind == 'ifndef':
        return cond == 'CTRPORT_M0B_T1'
    if kind == 'ifdef':
        return cond == 'CTRPORT_PLAY_TEST'
    return NOT_T1.search(cond) is not None or ('||' not in cond and PLAY_TEST.search(cond) is not None)


def release_form_skipped_lines(text):
    """The physical lines (1-based) inside a conditional block the release form never compiles (never_release's #if
    branch; its #else is compiled)."""
    stack, out = [], set()
    for number, line in enumerate(text.split('\n'), 1):
        m = CONDITIONAL.match(line)
        if m is not None:
            kind, rest = m.group(1), m.group(2)
            if kind in ('if', 'ifdef', 'ifndef'):
                stack.append(never_release(kind, rest))
            elif kind in ('elif', 'else') and stack:
                stack[-1] = False
            elif kind == 'endif' and stack:
                stack.pop()
        if any(stack):
            out.add(number)
    return out


def release_form_skips(body, pos):
    """Whether the text at pos sits in a conditional block the release form never compiles."""
    return body.count('\n', 0, pos) + 1 in release_form_skipped_lines(body[:pos])


# ARM's widths (the 3DS's): int, long, size_t and pointers are 32 bits.
WIDTH = {'hh': 8, 'h': 16, '': 32, 'l': 32, 'z': 32, 'j': 64, 't': 32, 'll': 64, 'L': 64}


class T1Error(Exception):
    pass


def mask(text):
    """The text with comments' and literals' insides blanked (newlines kept), so calls and commas are found in code."""
    out = list(text)
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if text.startswith('//', i):
            j = text.find('\n', i)
            j = n if j < 0 else j
            for k in range(i, j):
                out[k] = ' '
            i = j
        elif text.startswith('/*', i):
            j = text.index('*/', i) + 2
            for k in range(i, j):
                if text[k] != '\n':
                    out[k] = ' '
            i = j
        elif c in '"\'':
            j = i + 1
            while text[j] != c:
                j += 2 if text[j] == '\\' else 1
            for k in range(i + 1, j):
                if text[k] != '\n':
                    out[k] = ' '
            i = j + 1
        else:
            i += 1
    return ''.join(out)


def compiler_lines(text):
    """For each physical line (1-based index), (the file name the compiler reports, the line number), from #line."""
    numbers = [None]
    name, number = None, 1
    for physical in text.split('\n'):
        numbers.append((name, number))
        m = LINE_DIRECTIVE.match(physical)
        if m:
            number = int(m.group(1))
            if m.group(2):
                name = os.path.basename(m.group(2))
        else:
            number += 1
    return numbers


def split_args(text, masked, start):
    """The call's arguments: text[start] follows its '('. Commas and brackets are read in the masked text."""
    depth, args, begin = 0, [], start
    for i in range(start, len(text)):
        c = masked[i]
        if c in '([{':
            depth += 1
        elif c in ')]}':
            if depth == 0:
                args.append(text[begin:i].strip())
                return args
            depth -= 1
        elif c == ',' and depth == 0:
            args.append(text[begin:i].strip())
            begin = i + 1
    raise T1Error('an unterminated call')


def literal(arg):
    """A format argument's text: adjacent string literals joined, escapes left as written; None if not literals."""
    if not re.fullmatch(r'(?:\s*"(?:[^"\\\n]|\\.)*"\s*)+', arg, re.S):
        return None
    return ''.join(re.findall(r'"((?:[^"\\\n]|\\.)*)"', arg))


def unescape(body):
    return body.encode('latin-1', 'backslashreplace').decode('unicode_escape')


def conversions(fmt):
    """The format's conversions that take an argument, in order: (flags, width, precision, length, kind)."""
    out = []
    for m in SPEC.finditer(fmt):
        flags, width, precision, length, kind = m.groups()
        if kind == '%':
            continue
        if width == '*':
            out.append(('', None, None, '', '*'))
        if precision == '*':
            out.append(('', None, None, '', '*'))
        out.append((flags, width, precision, length or '', kind))
    return out


def files(root):
    """The adapter files that write T1 lines: the head and every local file first included after the marker, in
    order, then those of OWN_SOURCES the tree has (an older tree has none of them, so none of their lines). A file
    z_battlesplit.c or the head included before the marker is left out: its include guard keeps its calls as they
    were (the engine's headers, utils.h's among them)."""
    def resolve(name, at):
        for base in (os.path.dirname(at),) + tuple(os.path.join(root, d) for d in INCLUDE_DIRS):
            path = os.path.normpath(os.path.join(base, name))
            if os.path.isfile(path):
                return path
        return None

    def walk(path, body, order):
        for m in INCLUDE.finditer(body):
            if release_form_skips(body, m.start()):
                continue
            found = resolve(m.group(1), path)
            if found is None or os.path.normcase(found) in seen:
                continue
            seen.add(os.path.normcase(found))
            if order is not None:
                order.append(found)
            with open(found, encoding='utf-8') as f:
                walk(found, f.read(), order)

    head = os.path.join(root, HEAD)
    with open(head, encoding='utf-8') as f:
        text = f.read()
    at = text.index(MARKER) + len(MARKER)
    seen = {os.path.normcase(head)}
    includer = os.path.join(root, INCLUDER)
    with open(includer, encoding='utf-8') as f:
        before = f.read()
    walk(includer, before[:before.index(INCLUDER_LINE)], None)
    walk(head, text[:at], None)
    order = [head]
    walk(head, text[at:], order)
    own = [os.path.normpath(os.path.join(root, rel)) for rel in OWN_SOURCES]
    return order + [path for path in own if os.path.isfile(path)]


def table(root=ROOT):
    """Every T1 call: {code: entry}, the code 'file:line' as ctrT1Say writes it, for every call the release form
    compiles (release_form_skipped_lines). Raises T1Error on any such call the decoder could not read back (a format
    that is not literals, a count that does not match, two calls on one code)."""
    out = {}
    for path in files(root):
        with open(path, encoding='utf-8') as f:
            text = f.read()
        masked = mask(text)
        numbers = compiler_lines(text)
        skipped = release_form_skipped_lines(text)
        rel = os.path.relpath(path, root).replace(os.sep, '/')
        start = text.index(MARKER) if rel == HEAD else 0  # the head's calls above its macros keep their text
        for m in CALL.finditer(masked, start):
            line_start = masked.rfind('\n', 0, m.start()) + 1
            if masked[line_start:m.start()].lstrip().startswith('#'):
                continue  # a macro of the name (#define logInfo ...), not a call
            if re.search(r'\bvoid\s*$', masked[line_start:m.start()]):
                continue  # the declaration (log.h)
            physical = text.count('\n', 0, m.start()) + 1
            if physical in skipped:
                continue  # the release form never compiles it: no T1 line, so no code
            args = split_args(text, masked, m.end())
            fmt = literal(args[0])
            if fmt is None:
                raise T1Error('%s:%d: the format is not a literal' % (rel, physical))
            convs = conversions(fmt)
            if len(convs) != len(args) - 1:
                raise T1Error('%s:%d: %d conversions, %d arguments' % (rel, physical, len(convs), len(args) - 1))
            name, number = numbers[physical]
            code = '%s:%d' % (name or os.path.basename(path), number)
            if code in out:
                raise T1Error('%s:%d: code %s is also %s' % (rel, physical, code, out[code]['site']))
            names = re.findall(r'\bM0B_[A-Z_]+\b', fmt)
            out[code] = {'code': code, 'site': '%s:%d' % (rel, physical), 'level': LEVELS[m.group(1)],
                         'format': fmt, 'args': len(args) - 1, 'name': names[-1] if names else ''}
    classes = census_classes(root)
    for entry in out.values():
        if not entry['name']:
            entry['class'] = ''
        elif classes is None:
            entry['class'] = 'unclassed: no %s in this tree' % NAMES_TABLE
        else:
            entry['class'] = classes.get(entry['name'], 'unclassed: not in %s' % NAMES_TABLE)
    return out


def table_at(commit, repo=ROOT, scratch=None):
    """table() of a commit's tree, from the repository's objects: a log's codes are its own build's."""
    env = {k: v for k, v in os.environ.items() if not k.startswith('GIT_')}
    tar = subprocess.run(['git', '-C', str(repo), 'archive', commit, 'platform/3ds', 'engine/src'], env=env,
                         stdin=subprocess.DEVNULL, capture_output=True, timeout=60, check=True)
    with tempfile.TemporaryDirectory(prefix='t1-codes-', dir=scratch) as root:
        with tarfile.open(fileobj=io.BytesIO(tar.stdout)) as t:
            t.extractall(root, filter='data')
        return table(root)


def census_classes(root):
    """Each M0B_ name's class, from the names table (the census's --table output, which test_fallback_scan.py holds to
    tools/compose/test_m0b_names.py): name -> class. None in a tree without the table: the release source export
    leaves tools/analysis out (it names game objects), so there a fallback's class is the checkout's to read."""
    path = os.path.join(root, NAMES_TABLE)
    if not os.path.isfile(path):
        return None
    with open(path, encoding='utf-8') as f:
        rows = [line.rstrip('\n').split('\t') for line in f if line.strip()]
    return {row[0]: row[3] for row in rows}


def parse_args(rest, count):
    """The first count arguments of a T1 line's remainder: [(kind, value)], and whatever follows them."""
    values, i = [], 0
    for _ in range(count):
        if i >= len(rest) or rest[i] != ' ':
            raise T1Error('the line has fewer arguments than its call')
        i += 1
        if rest.startswith('s-', i):
            values.append(('s', None))
            i += 2
        elif rest.startswith('s', i):
            m = re.match(r's(\d+):', rest[i:])
            if not m:
                raise T1Error('a string without its length')
            size = int(m.group(1))
            i += m.end()
            if i + size > len(rest):
                raise T1Error('a string cut short')
            values.append(('s', rest[i:i + size]))
            i += size
        elif rest.startswith('d', i):
            m = re.match(r'd([0-9a-f]{16})', rest[i:])
            if not m:
                raise T1Error('a double without its 16 hex digits')
            values.append(('f', struct.unpack('>d', bytes.fromhex(m.group(1)))[0]))
            i += m.end()
        else:
            m = re.match(r'-?\d+', rest[i:])
            if not m:
                raise T1Error('an argument the line cannot read')
            values.append(('i', int(m.group(0))))
            i += m.end()
    return values, rest[i:]


def render(fmt, values):
    """The format with its arguments, as the 3DS's printf writes it."""
    pieces, at, k = [], 0, 0
    body = unescape(fmt)
    for m in SPEC.finditer(body):
        pieces.append(body[at:m.start()])
        at = m.end()
        flags, width, precision, length, kind = m.groups()
        length = length or ''
        if kind == '%':
            pieces.append('%')
            continue
        if width == '*':
            width, k = str(values[k][1]), k + 1
        if precision == '*':
            precision, k = str(values[k][1]), k + 1
        sort, value = values[k]
        k += 1
        spec = '%' + flags + (width or '') + ('.' + precision if precision is not None else '')
        if kind in 'diouxXc':
            if sort != 'i':
                raise T1Error('%%%s given a %s' % (kind, 'string' if sort == 's' else 'double'))
            bits = WIDTH[length]
            value &= (1 << bits) - 1
            if kind in 'di' and value >= 1 << (bits - 1):
                value -= 1 << bits
            # %c writes its int as an unsigned char.
            pieces.append(chr(value & 0xff) if kind == 'c' else (spec + ('d' if kind in 'diu' else kind)) % value)
        elif kind in 'eEfFgG':
            if sort != 'f':
                raise T1Error('%%%s given a non-double' % kind)
            pieces.append((spec + kind) % value)
        elif kind == 's':
            if sort != 's':
                raise T1Error('%s given a number')
            pieces.append((spec + 's') % ('(null)' if value is None else value))
        else:  # p
            pieces.append('0x%x' % (value & 0xFFFFFFFF))
    pieces.append(body[at:])
    if k != len(values):
        raise T1Error('the format reads %d arguments, the line has %d' % (k, len(values)))
    return ''.join(pieces)


T1_LINE = re.compile(r'T1 ([^\s:]+:\d+)')


def decode_line(line, codes):
    """A log line with its T1 part turned back into the lab's text; any other line as it is."""
    m = T1_LINE.search(line)
    if not m:
        return line
    entry = codes.get(m.group(1))
    if entry is None:
        return line.rstrip('\n') + '  [T1: code %s is not in this source]\n' % m.group(1)
    try:
        values, rest = parse_args(line[m.end():], entry['args'])
        text = render(entry['format'], values)
    except T1Error as e:
        return line.rstrip('\n') + '  [T1: %s]\n' % e
    # The device wrote the T1 text and a newline; the lab's text has its own (or none, when a line was built from
    # several calls): the decoded line keeps what followed the arguments (the log's stamp) before its newline.
    newline = rest.endswith('\n')
    rest = rest[:-1] if newline else rest
    if text.endswith('\n'):
        return line[:m.start()] + text[:-1] + rest + '\n'
    return line[:m.start()] + text + rest + ('\n' if newline else '')


def decode(lines, codes):
    return [decode_line(line, codes) for line in lines]


def check_object(path, codes):
    """What an object or ELF holds that a release build's must not (check_bytes, over the file's bytes)."""
    with open(path, 'rb') as f:
        return check_bytes(f.read(), codes)


def check_bytes(data, codes):
    """What an object's or ELF's bytes hold that a release build's must not: each adapter format whose longest run of
    plain text (12 bytes or more) is in it, as (code, text), and each file its T1 calls name ("T1 <name>", one string
    per file) that the table's walk does not read, as (name, why). A release build's z_battlesplit.c object has
    neither; its lab twin's has every format (the check's control). tools/release/lab_absence.py reads a release
    link's bytes once and passes them here."""
    found = []
    for entry in codes.values():
        runs = [unescape(p) for p in SPEC.split(entry['format']) if p]
        plain = max((r for r in runs if r and '%' not in r), key=len, default='')
        if len(plain) >= 12 and plain.encode('utf-8') in data:
            found.append((entry['code'], plain))
    tabled = {code.rsplit(':', 1)[0] for code in codes}
    for name in sorted(set(re.findall(rb'T1 ([\w.+-]+)\0', data))):
        if name.decode('ascii') not in tabled:
            found.append((name.decode('ascii'), 'T1 lines from a file outside the table'))
    return found


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--root', default=ROOT)
    sub = parser.add_subparsers(dest='what', required=True)
    t = sub.add_parser('table')
    t.add_argument('--tsv', action='store_true')
    d = sub.add_parser('decode')
    d.add_argument('log')
    c = sub.add_parser('check')
    c.add_argument('object')
    args = parser.parse_args(argv)
    codes = table(args.root)
    if args.what == 'table':
        for entry in codes.values():
            row = (entry['code'], entry['level'], str(entry['args']), entry['name'], entry['class'], entry['site'],
                   entry['format'])
            print('\t'.join(row) if args.tsv else '%s %s args %s %s %s (%s): %s' % row)
        return 0
    if args.what == 'decode':
        with open(args.log, encoding='utf-8', errors='surrogateescape', newline='') as f:
            text = ''.join(decode(f.readlines(), codes))
        sys.stdout.buffer.write(text.encode('utf-8', 'surrogateescape'))
        return 0
    found = check_object(args.object, codes)
    for code, plain in found:
        print('%s: %r is in the object' % (code, plain))
    print('%d of %d adapter formats have text in %s' % (len(found), len(codes), args.object))
    return 1 if found else 0


if __name__ == '__main__':
    sys.exit(main())
