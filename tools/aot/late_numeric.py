"""Experimental WAD16 numeric entries, generated only by an explicit caller.

The ordinary generated function and its caches stay byte-for-byte intact.
Only the selected table's function pointer changes. The caller and numeric
regions are separate translation units: only the regions require strict math.
All output derives from player data and belongs in a private build directory.
Normal generation never invokes this experiment without --late-numeric.
"""
import re


def late_copy(original, candidate, regions, k):
    """Return the unchanged original and a separately named guarded copy.

    Refuse inline script bindings for now: those have their own invalidation
    data, which this experiment does not duplicate. A full linked-byte gate
    must still prove placement of every new symbol inside existing reserves.
    """
    if candidate[1:] != original[1:]:
        raise ValueError('Numeric generation changed the entry ABI or bindings')
    body = candidate[0]
    if not regions or re.search(r'\baoti[cd]_\d+\b', body):
        raise ValueError('Expected numeric regions without inline script bindings')
    head = 'RValue aotf_%d(VMContext* ctx) {' % k
    if body.count(head) != 1:
        raise ValueError('Expected exactly one generated entry')
    # New caches belong to the copy. The original declarations and physical
    # lines are never changed, including __LINE__ literals in later functions.
    names = {'aotf_%d' % k: 'aotul_%d' % k,
             'aotlv_%d' % k: 'aotulv_%d' % k,
             'aotls_%d' % k: 'aotuls_%d' % k,
             'aotlc_%d' % k: 'aotulc_%d' % k}
    rename = re.compile(r'\b(' + '|'.join(map(re.escape, names)) + r')\b')
    body = rename.sub(lambda m: names[m[0]], body)
    # Force zeroed cache storage into reserved initialized data. The original
    # function's ordinary BSS must stay the same size and at the same address.
    body = re.sub(r'^static (uint32_t aotuls_|AotLocalCache aotulc_)',
                  r'static __attribute__((section(".data.late.utoldloop"))) \1', body, flags=re.M)
    numeric = '\n\n'.join(t[2] for t in regions)
    numeric = 'extern bool Utold_scalarPartIsBuiltin(BuiltinFunc);\nextern RValue Utold_scalarPart(VMContext*, GMLReal, GMLReal, GMLReal, GMLReal,\n                              GMLReal, GMLReal, GMLReal, GMLReal);\n' + numeric
    # Region symbols are private to this generated entry family too.
    region_name = re.compile(r'\baot([ts])_' + str(k) + r'_([0-9A-Fa-f]+)\b')
    body = region_name.sub(r'aotul\1_' + str(k) + r'_\2', body)
    numeric = region_name.sub(r'aotul\1_' + str(k) + r'_\2', numeric)
    new_head = 'RValue aotul_%d(VMContext* ctx) {' % k
    # This reference retains the original body and all of its caches. No
    # effects or local resolution happen before the ordinary fallback.
    guard = ('\n    if (ctx->currentInstance == nullptr ||\n'
             '        ((Instance*)ctx->currentInstance)->objectIndex == STRUCT_OBJECT_INDEX)\n'
             '        return aotf_%d(ctx);' % k)
    body = ('RValue aotf_%d(VMContext* ctx) AOT_FN_DECL;\n' % k
            + body.replace(new_head, new_head + guard, 1))
    declaration = 'RValue aotf_%d(VMContext* ctx) AOT_FN_DECL;' % k
    if original[1].count(declaration) != 1:
        raise ValueError('Expected one table declaration')
    table = original[1].replace(declaration, declaration +
                               ' RValue aotul_%d(VMContext* ctx);' % k, 1)
    pointer = ' aotf_%d,' % k
    if original[2].count(pointer) != 1:
        raise ValueError('Expected one table function pointer')
    entry = original[2].replace(pointer, ' aotul_%d,' % k, 1)
    return dict(original=original[0], caller=body, regions=numeric,
                table=table, entry=entry, instruction_count=original[3])


_QUICK_GUARD = '''#if defined(CTRPORT_QUICK_REPEAT) && defined(__3DS__) && defined(ENABLE_WAD16) \\
    && !defined(ENABLE_WAD17) && defined(CTRPORT_TARGET_O3DS) && defined(CTRPORT_TWOCAM) \\
    && !defined(CTRPORT_DRAWCHECK) && !defined(CTRPORT_TYPED_STATS) \\
    && !defined(CTRPORT_TYPED_STRESS) && !defined(CTRPORT_AOT_STRESS) \\
    && !defined(ENABLE_VM_TRACING) && !defined(ENABLE_VM_GML_PROFILER)
'''
_QUICK_ENTRY = '    TYPED_EVENT(aottag_, 0);'
_QUICK_WB = ' '.join(f'if (dz{i}) TYPED_WB(p{i}, v{i});' for i in (0, 2, 3, 4))
_QUICK_STACK = 'ctx->stack.top = (int32_t) (S - ctx->stack.slots) + '


def _quick_handover(condition, operands, depth, ip, status):
    return (f'    if (__builtin_expect({condition}, 0)) {{ {_QUICK_WB} {operands}'
            f'{_QUICK_STACK}{depth}; TYPED_HANDOVER(aottag_, 0x@{ip}@u); '
            f'return 0x@{status}@u; }}')


def _quick_stress(site):
    return _quick_handover('TYPED_STRESS_HIT()', '', 0, site + '_ip', site + '_status')


# Recognize the complete typed lowering, not the script's name, table slot,
# a digest, or a bag of literals. In particular the four writebacks, tag of
# each stored value, and BOTH arithmetic store operands must match their
# dataflow below. Only a build that consumes the repeat requires the specialization.
_QUICK_SHAPE = '''uint32_t aotult_@entry@_00B8(VMContext* ctx, RValue* S, RValue* p0, RValue* p1, RValue* p2, RValue* p3, RValue* p4) {
#define aottag_ @tag@
    TYPED_PREAMBLE();
    Instance* const self_ = (Instance*) ctx->currentInstance;
    if (self_ == nullptr || self_->objectIndex == STRUCT_OBJECT_INDEX) TYPED_FAIL();
    const BuiltinFunc fb@builtin@ = (BuiltinFunc) ctx->funcCallCache[@builtin@].builtin;
    if (fb@builtin@ == nullptr) TYPED_FAIL();
    if (!Utold_scalarPartIsBuiltin(fb@builtin@)) TYPED_FAIL();
    RValue v0 = *p0;
    RValue v1 = *p1;
    RValue v2 = *p2;
    RValue v3 = *p3;
    RValue v4 = *p4;
''' + ''.join(f'    if ((v{i}.type != RVALUE_REAL && v{i}.type != RVALUE_INT32) || '
              f'v{i}.assetRefType != 0) TYPED_FAIL();\n' for i in (0, 1, 4)) + '''    const GMLReal sf_y = (GMLReal) self_->y;
    RValue w1 = v1; w1.ownsReference = false; w1.gmlStackType = 5;
    const GMLReal nw1 = AOT_NUM(&w1);
    const GMLReal sf_imageIndex = (GMLReal) self_->imageIndex;
    const GMLReal sf_spriteIndex = (GMLReal) self_->spriteIndex;
    bool dz0 = false;
    bool dz2 = false;
    bool dz3 = false;
    bool dz4 = false;
    bool mz0 = false; GMLReal mr0 = 0;
''' + _QUICK_ENTRY + '\nT_00B8: ;\n' + _quick_stress('head') + '''
    RValue t1 = v0; t1.ownsReference = false; t1.gmlStackType = 5;
    const int32_t t2 = vmCmpHolds(vmCmpOrder(AOT_NUM(&t1) - (GMLReal) ((int32_t) @groups@)), 1);
    if (!(t2 != 0)) { goto X_@exit_label@; }
    const GMLReal t4 = sf_y + nw1;
    v2 = TYPED_KR(t4, 5); dz2 = true;
    const GMLReal t5 = (GMLReal) ((int32_t) 0);
    v3 = TYPED_KR(t5, 0); dz3 = true;
T_@row_label@: ;
''' + _quick_stress('row') + '''
    const GMLReal t6 = v3.real;
    const int32_t t7 = vmCmpHolds(vmCmpOrder(t6 - (GMLReal) ((int32_t) @rows@)), 1);
    if (!(t7 != 0)) { goto T_@advance_label@; }
    const GMLReal t8 = v2.real;
    RValue t9 = v4; t9.ownsReference = false; t9.gmlStackType = 5;
    if (__builtin_expect(!mz0, 0)) { ctx->ip = 0x@width_ip@;  mr0 = typedBuiltinArrayReal(ctx, @width_var@u, -1); mz0 = true; }
    const GMLReal t11 = mr0;
    RValue t14; { ctx->ip = 0x@draw_ip@; t14 = Utold_scalarPart(ctx, sf_spriteIndex, sf_imageIndex, (GMLReal) ((int32_t) @source_left@), nw1, t11, (GMLReal) ((int32_t) @source_height@), AOT_NUM(&t9), t8);  t14.gmlStackType = 5; }
''' + _quick_handover('TYPED_EXCEPTION_PENDING()', 'S[0] = t14; ', 1, 'draw_ip', 'draw_status') + '''
    if (t14.ownsReference) RValue_free(&t14);
    const GMLReal t15 = v2.real;
    const GMLReal t16 = t15 + (GMLReal) ((int32_t) @dy@);
    v2 = TYPED_KR(t16, 5); dz2 = true;
    const GMLReal t17 = v3.real;
    const GMLReal t18 = t17 + (GMLReal) ((int32_t) 1);
    v3 = TYPED_KR(t18, 5); dz3 = true;
    goto T_@row_label@;
T_@advance_label@: ;
''' + _quick_stress('advance') + '''
    RValue t19 = v4; t19.ownsReference = false; t19.gmlStackType = 5;
    RValue t20 = t19; { const RValue b_ = TYPED_KI(((int32_t) @dx@), 15); (void) vmArithNumbers(&t20, &b_, VM_ARITH_ADD, 5); }
    v4 = t20; dz4 = true;
    RValue t21 = v0; t21.ownsReference = false; t21.gmlStackType = 5;
    RValue t22 = t21; { const RValue b_ = TYPED_KI(((int32_t) 1), 15); (void) vmArithNumbers(&t22, &b_, VM_ARITH_ADD, 5); }
    v0 = t22; dz0 = true;
    goto T_00B8;
X_@exit_label@:
''' + '\n'.join('    ' + line + ';' for line in _QUICK_WB.rstrip(';').split('; ')) + '''
    TYPED_EVENT(aottag_, 3);
    return 0x@exit_status@u;
#undef aottag_
}'''


def _quick_pattern():
    seen = set()
    parts = re.split(r'@([a-z_]+)@', _QUICK_SHAPE)
    for i in range(1, len(parts), 2):
        name = parts[i]
        if name in seen:
            parts[i] = f'(?P={name})'
        else:
            seen.add(name)
            if name == 'tag':
                value = r'"(?:[^"\\\n]|\\[^\n])*"'
            elif name.endswith(('_ip', '_status', '_label')):
                value = r'[0-9A-F]{1,8}'
            else:
                value = r'(?:0|-?[1-9][0-9]{0,9})' if name in ('dx', 'dy', 'source_left') else r'(?:0|[1-9][0-9]{0,9})'
            parts[i] = f'(?P<{name}>{value})'
    return re.compile(''.join(re.escape(part) if i % 2 == 0 else part for i, part in enumerate(parts)))


def _quick_region(text, k):
    """Specialize a single verified grid. Refusal leaves the typed text intact."""
    head = f'uint32_t aotult_{k}_00B8('
    if text.count(head) != 1:
        return text
    before, rest = text.split(head, 1)
    end = rest.find('\n}')
    if end < 0:
        return text
    region, after = head + rest[:end + 2], rest[end + 2:]
    # These trailing diagnostic comments do not participate in typed operands.
    shape = re.sub(r' +/\* (?:[^*\n]|\*(?!/))* \*/$', '', region, flags=re.M)
    match = _quick_pattern().fullmatch(shape)
    if match is None:
        return text
    fields = match.groupdict()
    ops = {name: int(value, 16 if name.endswith(('_ip', '_status', '_label')) else 10)
           for name, value in fields.items() if name != 'tag'}
    if not (ops['head_ip'] == 0xB8 < ops['row_ip'] == ops['row_label']
            < ops['width_ip'] < ops['draw_ip'] < ops['advance_ip'] == ops['advance_label']
            < ops['exit_label'] <= 0x7fffffff):
        return text
    if (any(ops[site + '_status'] != ops[site + '_ip'] << 1
            for site in ('head', 'row', 'draw', 'advance'))
            or ops['exit_status'] != ((ops['exit_label'] << 1) | 1)
            or not all(-0x80000000 <= ops[name] <= 0x7fffffff for name in
                       ('dx', 'dy', 'source_left', 'source_height', 'width_var', 'builtin'))
            or min(ops['groups'], ops['rows'], ops['source_height']) <= 0
            or ops['groups'] * ops['rows'] > 0xffffffff):
        return text
    hook = _QUICK_GUARD + '''    if (CtrQuick_repeat != nullptr || CtrQuick_span != nullptr) {{
        static const CtrQuickNumeric spec = {{
            .grid = {{.groups = {groups}u, .rows = {rows}u, .ip = {draw_ip}u, .dx = {dx}, .dy = {dy}}},
            .builtin = {builtin}u, .width_var = {width_var}u, .width_ip = {width_ip}u,
            .exit_ip = {exit_label}u, .left = {source_left}, .height = {source_height},
        }};
        uint32_t quick = CtrQuick_numeric(ctx, S, p0, p1, p2, p3, p4, &spec);
        if (quick != 0) return quick;
    }}
#endif
'''.format(**ops)
    return (before + _QUICK_GUARD + '#include "ctr_quick_numeric.h"\n#endif\n'
            + region.replace(_QUICK_ENTRY, hook + _QUICK_ENTRY, 1) + after)


def generate(G, dw, name, k, report):
    """Generate one late entry, restoring every experimental compiler switch.

    WAD17 is rejected before generation, rather than admitting UT code into
    chapter modules. Ordinary --typed configurations remain independent.
    """
    if dw.wad != 16:
        raise ValueError('Late numeric experiment requires WAD16')
    import typed as T
    T.bind(G)
    old_mod, old_selection, old_flag = G.typed_mod, G.TYPED, T.NUMERIC_SPRITE_LOOPS
    old_texts, old_bindings = list(G.TYPED_TEXTS), list(G.TYPED_BIND)
    keep_texts, keep_bindings = old_texts, old_bindings
    try:
        original = G.generate_function(dw, name, k, [])
        original_texts, original_bindings = list(G.TYPED_TEXTS), list(G.TYPED_BIND)
        G.typed_mod, G.TYPED = T, {('root', name)}
        G.TYPED_TEXTS[:], G.TYPED_BIND[:] = [], []
        T.NUMERIC_SPRITE_LOOPS = True
        candidate = G.generate_function(dw, name, k, report)
        regions = list(G.TYPED_TEXTS)
        if original is None or candidate is None:
            raise ValueError('Entry was not generated')
        if not all(t[0] == name and t[1] == k for t in regions):
            raise ValueError('Unexpected region family')
        result = late_copy(original, candidate, regions, k)
        # The same numeric files also feed camera-off and instrumented builds.
        # CMake requires one emitted call only when enabling its consumer.
        if G.TARGET == 'o3ds' and sum(not t[3] and t[4] == 0xB8 for t in regions) == 1:
            hooked = _quick_region(result['regions'], k)
            if hooked != result['regions']:
                result['regions'] = hooked
                report.append('late numeric %s: quick repeat producer in aotult_%d_00B8' % (name, k))
        keep_texts, keep_bindings = original_texts, original_bindings
        return result
    finally:
        G.typed_mod, G.TYPED = old_mod, old_selection
        T.NUMERIC_SPRITE_LOOPS = old_flag
        G.TYPED_TEXTS[:], G.TYPED_BIND[:] = keep_texts, keep_bindings
