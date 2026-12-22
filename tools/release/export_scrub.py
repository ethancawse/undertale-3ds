"""What no public export may carry (refuse_sources: undecodable files, misplaced HANDPORT markers), and which parts of
a source file are written for people (editable_spans). Every export carries our sources byte for byte.
"""
import ast
import codecs
from pathlib import PurePosixPath
import re

import check_kit_hygiene as hygiene


# Hand ports (the project's correctness rules, "Hand ports"). The public source carries
# them: a hand port is a whole file whose first line carries the HANDPORT marker, exported like any other source and
# held to the release source policy's front rules (release_source.scan_front; check_release applies it). HANDPORT_FILES
# are the hand ports' file names, past and present, matched case-folded on a member and on its #map source: a file
# with one of them must carry the marker on its first line, so a hand port never loses the tag its check keys on.
# This is the one definition; check_release.py and release_source.py read it from here.
HANDPORT_FILES = frozenset({
    'z_dodgefront.c', 'z_textfront.c', 'z_itemfront.c', 'z_writerfront.c', 'z_writerfirst.c', 'z_trailfront.c',
    'z_stripfront.c',
    'z_asgstep.c', 'z_g95burst.inc', 'omega_step.c',
})
HANDPORT_MARKER = re.compile(
    r'\bhand[\s_/*#-]*port[\s/*#]*:|\brun\W+as\W+hand\W+code\b', re.IGNORECASE,
)
TEXT_BOMS = (
    (codecs.BOM_UTF32_LE, 'utf-32'), (codecs.BOM_UTF32_BE, 'utf-32'),
    (codecs.BOM_UTF16_LE, 'utf-16'), (codecs.BOM_UTF16_BE, 'utf-16'),
    (codecs.BOM_UTF8, 'utf-8-sig'),
)


def front_name(path):
    """Whether a path's file name is a hand port's (HANDPORT_FILES), in any case, trailing dots and spaces ignored."""
    return PurePosixPath(path.replace('\\', '/')).name.rstrip(' .').casefold() in HANDPORT_FILES


def flat_text(data):
    """The raw bytes as text with NULs dropped, so no wide encoding hides the marker."""
    return data.replace(b'\0', b'').decode('latin-1')


def hand_port(data):
    """Whether the file is a hand port, whose first line carries the HANDPORT marker."""
    return bool(HANDPORT_MARKER.search(flat_text(data).split('\n', 1)[0]))


def misplaced_marker(text, port):
    """Whether the text has the HANDPORT marker where none may be: anywhere in a file that is not a hand port, or below
    a hand port's first line (a second marker has no defined extent either)."""
    return bool(HANDPORT_MARKER.search(text.split('\n', 1)[1] if '\n' in text else '') if port
                else HANDPORT_MARKER.search(text))


def marked_below(data):
    """misplaced_marker in the raw bytes or in any text encoding they may be, so no encoding hides one."""
    port = hand_port(data)
    if misplaced_marker(flat_text(data), port):
        return True
    for encoding in text_encodings(data):
        try:
            if misplaced_marker(data.decode(encoding), port):
                return True
        except UnicodeDecodeError:
            continue
    return False


def refuse_sources(files, sources):
    """Refuse what no export may carry: an undecodable file, the HANDPORT marker anywhere but a hand port's first line
    (a marked block has no defined end), and a hand port's file name without the marker on its first line."""
    blocked = []
    for name, data in sorted(files.items()):
        source = sources.get(name, name)
        if not hand_port(data) and (front_name(name) or front_name(source)):
            reason = 'a hand port\'s file name without the HANDPORT marker on its first line'
        else:
            reason = source_reason(name, data)
            if reason is None:
                continue
        label = name if source == name else f'{name} (from {source})'
        blocked.append(f'{label} ({reason})')
    if blocked:
        raise ValueError('Public export refused source: ' + '; '.join(blocked))


def text_encodings(data):
    for bom, encoding in TEXT_BOMS:
        if data.startswith(bom):
            return (encoding,)
    if b'\0' not in data:
        return ('utf-8',)
    # A BOM-less wide encoding of source text has more zero bytes in
    # the higher byte positions of each code unit than in the lowest position. Try all layouts that fit.
    encodings = []
    for width in (4, 2):
        if len(data) % width:
            continue
        zeros = [data[lane::width].count(0) for lane in range(width)]
        if min(zeros[1:]) > zeros[0]:
            encodings.append(f'utf-{width * 8}-le')
        if min(zeros[:-1]) > zeros[-1]:
            encodings.append(f'utf-{width * 8}-be')
    return encodings


def source_reason(name, data):
    port = hand_port(data)
    below = 'HANDPORT marker below the first line'
    # Scan the raw bytes before inferring a text encoding. A stray NUL can
    # make an otherwise UTF-8 file look like BOM-less wide text.
    if misplaced_marker(flat_text(data), port):
        return below
    suffix = PurePosixPath(name).suffix.casefold()
    if ((suffix == '.png' and data.startswith(b'\x89PNG\r\n\x1a\n'))
            or (suffix == '.wav' and data[:4] == b'RIFF' and data[8:12] == b'WAVE')):
        return None
    readable = False
    for encoding in text_encodings(data):
        try:
            decoded = data.decode(encoding)
        except UnicodeDecodeError:
            continue
        if '\0' in decoded:
            continue
        readable = True
        if misplaced_marker(decoded, port):
            return below
    return None if readable else 'undecodable file'


def editable_spans(name, data):
    """Comments/docstrings and literal argparse help, never executable strings."""
    suffix = PurePosixPath(name).suffix.lower()
    if suffix == '.rsf':
        return hygiene.comment_spans(name + '.txt', data)
    if suffix in ('.md',):
        # These documentation files are not compiler inputs. Fenced examples
        # remain protected, including examples that happen to look like prose.
        spans = []
        offset = 0
        fence = None
        for line in data.splitlines(keepends=True):
            marker = re.match(rb'\s*(```+|~~~+)', line)
            if marker:
                token = marker.group(1)[:1]
                fence = None if fence == token else token
            elif fence is None:
                spans.append((offset, offset + len(line)))
            offset += len(line)
        return spans
    if suffix == '.py':
        spans = hygiene.comment_spans(name, data)
        lines = data.splitlines(keepends=True)
        offsets = [0]
        for line in lines:
            offsets.append(offsets[-1] + len(line))
        tree = ast.parse(data)
        for node in ast.walk(tree):
            if not isinstance(node, ast.Call):
                continue
            method = node.func.attr if isinstance(node.func, ast.Attribute) else ''
            if method not in ('add_argument', 'ArgumentParser'):
                continue
            for keyword in node.keywords:
                value = keyword.value
                if keyword.arg in ('help', 'description', 'epilog') and isinstance(value, ast.Constant) and isinstance(value.value, str):
                    spans.append((offsets[value.lineno - 1] + value.col_offset,
                                  offsets[value.end_lineno - 1] + value.end_col_offset))
        return sorted(set(spans))
    if suffix in ('.cmake', '.ld', '.sh', '.txt', '.ps1') or PurePosixPath(name).name == 'CMakeLists.txt':
        # A small lexical scanner protects quoted/bracket strings and shell
        # heredocs. Only actual hash comments can authorize an edit.
        text = data.decode('utf-8')
        spans = []
        i = 0
        heredoc = None
        while i < len(text):
            if heredoc is not None:
                end = text.find('\n', i)
                end = len(text) if end < 0 else end + 1
                if text[i:end].strip() == heredoc:
                    heredoc = None
                i = end
                continue
            if text.startswith('<<', i) and suffix == '.sh':
                match = re.match(r"<<-?\s*['\"]?([A-Za-z_][A-Za-z_0-9]*)['\"]?[^\n]*\n", text[i:])
                if match:
                    heredoc = match.group(1)
                    i += match.end()
                    continue
            bracket = re.match(r'\[(=*)\[', text[i:]) if text[i] == '[' else None
            if bracket:
                end = text.find(']' + bracket.group(1) + ']', i + bracket.end())
                if end < 0:
                    raise ValueError('Unclosed bracket string: ' + name)
                i = end + len(bracket.group(1)) + 2
                continue
            if text[i] in ('"', "'", '`'):
                quote = text[i]
                i += 1
                while i < len(text):
                    if text[i] == '\\':
                        i += 2
                    elif text[i] == quote:
                        i += 1
                        break
                    else:
                        i += 1
                continue
            if text[i] == '#' and (i == 0 or text[i - 1].isspace()):
                end = text.find('\n', i)
                end = len(text) if end < 0 else end
                spans.append((len(text[:i].encode('utf-8')), len(text[:end].encode('utf-8'))))
                i = end
            else:
                i += 1
        return spans
    return hygiene.comment_spans(name, data)
