"""Change only screenshot-notice operands in the frozen UNDERTALE frame body.

The original compile pass is unchanged. Its two C dirty assignments compile to
three ARM stores (success/failure/expiry). NOPs retain their instruction slots.
The existing game-over guard remains first; only its terminal delegation goes
to the new notice dispatcher. No other dirty writer or configure caller changes.
"""
import re


def renderer_files(text):
    """The .file numbers that name ctr_renderer.c: GCC gives the main file one or two, depending on the path options."""
    return {m[1] for m in re.finditer(r'(?m)^\s*\.file\s+(\d+)\s+"([^"]*)"\s*$', text)
            if re.split(r'[\\/]', m[2])[-1] == 'ctr_renderer.c'}


def notice_store_lines(source):
    """Resolve the request and expiry assignments to the renderer's GCC line numbers."""
    frame = list(re.finditer(r'(?ms)^void CtrRenderer_beginFrame\(Renderer\* renderer\) \{\n.*?^}', source))
    assert len(frame) == 1, ('promonotice C frame scope', len(frame))
    lines = []
    for condition in ('r->screenshotRequested', 'r->screenshotNoticeUntil != 0 && osGetTime() >= r->screenshotNoticeUntil'):
        branch = list(re.finditer(r'(?ms)^    if \(' + re.escape(condition) + r'\) \{\n(.*?)^    }', frame[0][0]))
        assert len(branch) == 1, ('promonotice C notice branch', condition, len(branch))
        stores = list(re.finditer(r'(?m)^        r->displayDirty = true;[ \t]*$', branch[0][1]))
        assert len(stores) == 1, ('promonotice C notice store', condition, len(stores))
        prefix = source[:frame[0].start() + branch[0].start(1) + stores[0].start()]
        # The renderer restores logical locations after layout-sensitive edits with #line.
        directives = list(re.finditer(r'(?m)^#[ \t]*line[ \t]+(\d+)[ \t]*\n', prefix))
        lines.append(int(directives[-1][1]) + prefix.count('\n', directives[-1].end()) if directives
                     else 1 + prefix.count('\n'))
    assert lines[0] != lines[1], ('promonotice ambiguous C notice sites', lines)
    return lines


def route(text, source, timing=False):
    name = 'CtrRenderer_beginFrame'
    scopes = list(re.finditer(r'(?ms)^' + name + r':\r?\n.*?^\s*\.size\s+' + name +
                             r',\s*\.-' + name + r'\s*$', text))
    assert len(scopes) == 1, ('promonotice frame scope', len(scopes))
    scope = scopes[0]
    body = scope[0]
    # offsetof(displayDirty) == 12288 + 540, asserted by the helper pass.
    # Release, freewins and render timing now share the same allocation. Qualify every
    # address formation, not just one surviving add when another path changed base.
    request, expiry = notice_store_lines(source)
    files = renderer_files(text)
    value = 'r9'
    stores = list(re.finditer(r'(?m)^([ \t]+)strb\s+(\w+), \[r5, #540\][ \t]*(?:@[^\n]*)?$', body))
    assert len(stores) == 3, ('promonotice dirty stores', len(stores))
    # The private shotpure adapter requires just the expiry store and an unconditional
    # read address. In the ordinary body the no-notice path forms that address on EQ.
    archive = len(stores) == 1
    bases = re.findall(r'(?m)^[ \t]+(add\w*)\s+r5, (\w+), #12288[ \t]*$', body)
    assert bases == [('add' if archive else 'addeq', 'r6')] + [('add', 'r6')] * len(stores), bases
    # The zero test must skip the guard, not just use the expected condition code.
    # Keep compiler branch labels; ignore only debug labels, directives and comments.
    ops = '\n'.join(' '.join(line.split('@', 1)[0].split()) for line in body.splitlines()
                    if re.match(r'(?:[ \t]+[a-z]|\.L\d+:)', line))
    assert len(re.findall(r'(?m)^ldrb\w* \w+, \[r5, #540\]', ops)) == 1
    guard = re.findall(r'(?m)^strb r3, \[r5, #540\]\n(\.L\d+):\nmov r0, r6\n'
                       r'bl CtrGameover_configure(?:\(PLT\))?\n(b )?(\.L\d+)(:?)$', ops)
    assert len(guard) == 1, ('promonotice guard block', guard)
    configure, jump, resume, colon = guard[0]
    assert configure != resume and (jump, colon) == (('b ', '') if archive else ('', ':')), guard
    read = 'ldrb r3, [r5, #540]\ncmp r3, #0\n'
    if archive:
        assert f'add r5, r6, #12288\n{read}bne {configure}\n{resume}:\n' in ops
    else:
        targets = re.findall(r'(?m)^addeq r5, r6, #12288\nbeq (\.L\d+)$', ops)
        assert len(targets) == 1 and f'\n{targets[0]}:\n{read}beq {resume}\nb {configure}\n' in ops, targets
    sites = []
    for store in stores:
        locations = re.findall(r'(?m)^\s*\.loc\s+(\d+)\s+(\d+)\s+\d+[^\n]*$', body[:store.start()])
        assert locations, 'promonotice store has no source location'
        file, line = locations[-1][0], int(locations[-1][1])
        assert file in files and line in (request, expiry), ('promonotice non-notice dirty store', file, line)
        sites.append((line, store[2]))
    assert sorted(sites) == sorted([(request, value), (request, value), (expiry, 'r3')]), ('promonotice source sites', sites)
    for store in reversed(stores):
        body = body[:store.start()] + store[1] + 'nop\t@ promonotice: keep real displayDirty' + body[store.end():]
    calls = re.findall(r'(?m)^\s*bl\s+CtrGameover_configure(?:\(PLT\))?\s*$', body)
    assert len(calls) == 1, ('promonotice existing game-over guard', len(calls))
    receipt = dict(stores=3, warm_calls_changed=0, gameover_guard_calls=1, source_lines=[line for line, _ in sites])
    if timing:
        receipt['shape'] = 'render-timing'
    return text[:scope.start()] + body + text[scope.end():], receipt


def route_configure(text):
    name = 'CtrGameover_configure'
    scopes = list(re.finditer(r'(?ms)^' + name + r':\r?\n.*?^\s*\.size\s+' + name +
                             r',\s*\.-' + name + r'\s*$', text))
    assert len(scopes) == 1, ('promonotice guarded delegation scope', len(scopes))
    scope = scopes[0]
    body, calls = re.subn(r'(?m)^([ \t]+b(?:l)?[ \t]+)configureScreens(\(PLT\))?([ \t]*(?:@[^\n]*)?)$',
                         lambda m: m[1]+'CtrPromonotice_configure'+(m[2] or '')+m[3], scope[0])
    assert calls == 1, ('promonotice guarded delegation', calls)
    return text[:scope.start()] + body + text[scope.end():]
