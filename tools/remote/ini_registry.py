"""The 3DS settings catalog, from the C parsers and the lab-only registrations below."""
from dataclasses import dataclass, field
import re
import struct

BALLAST_KEY = "ballast"
BALLAST_FIELDS = ("heap_kb", "linear_kb", "cpu_units", "gpu_quads")
BALLAST_TAG = "BALLAST test build (B10.2, never a release)"


def c_strings(text):
    return re.findall(r'"((?:[^"\\]|\\.)*)"', text)


def c_function(text, name):
    """Body of a named definition in the settings sources (their outer closing brace is at column zero)."""
    match = re.search(r"\b" + re.escape(name) + r"\([^;{}]*\)\s*\{(.*?)\n\}", text, re.S)
    return match[1] if match else ""


def optional_source(read, path):
    try:
        return read(path)
    except FileNotFoundError:
        return ""


INI_FORMAT = re.compile(r"\s*(\w+)\s*=\s*%[du]")
# The CFGU_GetSystemModel IDs match the argument order of BS_HINGE6.
HINGE_MODELS = ("o3ds", "o3dsxl", "n3ds", "o2ds", "n3dsll", "n2dsxl")


@dataclass(frozen=True)
class LabSetting:
    word: str
    signature: bytes  # NUL-terminated parser token in the executable's loaded segments
    value: str = r"[+]?[0-9]+"
    bounds: tuple[int, int] | None = None
    formats: tuple[bytes, ...] = ()  # the parser's other NUL-terminated tokens, linked beside the signature

    def package_problem(self, key, data, recipe, segments):
        if recipe != "lab" or segments is None or any(data.find(token, *segments) < 0
                                                      for token in (self.signature, *self.formats)):
            return f"{key} requires a lab package that enables {self.word}"
        return ""

    def value_problem(self, key, value):
        if not re.fullmatch(self.value, value) or (self.bounds and not self.bounds[0] <= int(value) <= self.bounds[1]):
            return f"{key}={value}: invalid value for the {self.word} lab setting"
        return ""


# Register a new lab override here with its enabling build word and actual parser token (not a log line or
# package name). Branch-only spikes have no extra build.sh word; their source branch is the recipe. A lab
# parser found on the launch path of the build's own source goes in Settings.lab instead (drawbase_window below).
LAB = {
    "roomstall_cache": LabSetting("roomstall", b"roomstall_cache=\0", bounds=(0, 4)),
    "roomstall_flush": LabSetting("roomstall", b"roomstall_flush=\0", bounds=(0, 600)),
    "roomstall_logfile": LabSetting("roomstall", b"roomstall_logfile=\0", bounds=(0, 32)),
    "bootfast": LabSetting("bootfast", b"bootfast\0", bounds=(0, 255)),
    "rend2_off": LabSetting("the default no-release-URL build", b"rend2_off=\0", r"(?:[0-9]|0[0-9]|1[0-5])"),
    "rend2_clear_bound": LabSetting("the default no-release-URL build", b"rend2_clear_bound=\0", r"[01]"),
    "gameunder": LabSetting("the lab/gameunder recipe", b"gameunder=\0", r"[0-7](?::(?:[5-7][0-9]|80))?"),
    "omegashed": LabSetting("the lab/omegashed recipe", b"omegashed=\0", r"[0-3]"),
    "flowdraw25_probe": LabSetting("the flowdraw25 probe", b" flowdraw25_probe = 1 %n\0", r"1"),
    "savefail_at": LabSetting("savefail", b"savefail_at=\0", r"[+]?[0-9]+(?:,[+]?[0-9]+)?"),
    "savefail_ack": LabSetting("savefail", b"savefail_ack=\0", bounds=(1, 30000)),
    BALLAST_KEY: LabSetting("ballast", BALLAST_TAG.encode() + b"\0", r"[+]?[0-9]+(?:,[+]?[0-9]+){3}"),
}


def known_ini(settings, key):
    return key in settings.ini or key in settings.ini_file_only or key in LAB or key in settings.lab


def lab_setting(settings, key):
    """key's lab registration: LAB's, or the one this source's launch path links (Settings.lab), else None."""
    return LAB.get(key) or settings.lab.get(key)


def lab_line_problems(keys):
    """[problem] for a reserved key (SOURCE_LAB) given more than once in a launch, even with the same value, or beside
    a key its parser refuses with it. keys: every line's key, in order."""
    keys = list(keys)
    problems = []
    for key, excludes in SOURCE_LAB.items():
        count = keys.count(key)
        if count > 1:
            problems.append(f"{key} is given {count} times: the build takes one {key} line")
        if count:
            problems += [f"{key} with {other}: the build refuses the pair in either order and records nothing"
                         for other in excludes if other in keys]
    return problems


def late_file_keys(settings, launch, file_keys):
    """The settings-file keys a launch reads late or never. With --ini battle_layout the guest needs no file for the
    layout, so z_battlesplit.c first opens settings.ini at bsProbe, once an ordinary Split battle is latched: as late as
    45.7 s into a run, and never in Omega's room 294, where a picture arm would run with its lab switch off.
    launch, file_keys: the keys given on each side."""
    launch = set(launch)
    if "battle_layout" not in launch:
        return []
    return [key for key in file_keys if key in settings.ini_split_file and key not in launch]


LATE_FILE_KEY = "is read from the file only once a Split battle starts, or never, beside --ini battle_layout; pass it with --ini"


def source_lab_claim(line):
    """The reserved key (SOURCE_LAB) whose parser takes this settings line in the guest, else None: as DbWin_key, the
    key after spaces and tabs, then anything but a lower-case letter or '_' (the line's end too)."""
    rest = line.lstrip(" \t")
    return next((key for key in SOURCE_LAB if rest.startswith(key) and not re.match("[a-z_]", rest[len(key):])), None)


def c_code(text):
    """text without its comments: a commented-out call is no call (no other preprocessing)."""
    return re.sub(r"//[^\n]*|/\*.*?\*/", " ", text, flags=re.S)


# drawbasepmu's window line (diag/ctr_drawbase_pmu.c DrawBase_windowIni, its parse in diag/ctr_drawbase_window.h
# DbWin_take): `drawbase_pmu_window=<801|1113>,<scene>,<turn>`, the value kept only when printing it back gives the same
# bytes. Recognised only when the source has exactly this parse (whitespace aside) on the launch path, so another
# parse stays unknown; the SAME pins keep every later application of one launch line (the boot applies each --ini
# line two or three times) a no-op. The value pattern is that parse: no sign, zero padding, spaces or other bytes.
DBWIN_KEY = "drawbase_pmu_window"
# The keys of source-gated lab parsers (Settings.lab), reserved whether or not a source links one: a launch word
# given once, never a settings-file line, and never beside the keys listed, which its parser refuses with it.
SOURCE_LAB = {DBWIN_KEY: ("drawbase_pmu_events",)}
DBWIN_FORMAT = "%u,%31[a-z_0-9],%d"
DBWIN_VALUE = r"(?:801|1113),[a-z_0-9]{1,31},[1-9][0-9]{0,2}"
DBWIN_CALL = "unsigned p = 0; if (DrawBase_windowIni(line)) return true;"
# The launch path up to DrawBase_ini as reviewed (the same at v1, v2b and M19), comments stripped and whitespace
# collapsed: the Split override whole, so its one BS_M0B_INI dispatch is reachable and comes before the fallback;
# BS_M0B_INI variants in order (only the non-composer fallback is empty); ctr_m0b.inc's definitions: the lab one led
# by its one DrawBase_ini call, any other exactly the release adapter.
DBWIN_SPLIT = ("int8_t v = bsParse(line); int p; #ifdef CTRPORT_BS_PLACESWITCH if (v == 0 && sscanf(line, bsPlaceFmt, "
               "&p) == 1) { bsPlaceC = p != 0 ? 2 : 1; return true; } #endif if (v == 0 && sscanf(line, bsProbeFmt, &p) "
               "== 1 && p >= 0 && BS_PROBE_END > p) { bsState.probe = (int8_t) p; return true; } if (v == 0) return "
               "BS_M0B_INI(line) __real_CtrArgui_override(settings, line, caps); bsState.given = v; return true;")
DBWIN_CHAIN = "CtrM0b_ini(line) ? true :"
DBWIN_DRAWPATH = DBWIN_CHAIN + " CtrDrawpath_ini(line) ? true :"
DBWIN_VARIANTS = (DBWIN_CHAIN, "", DBWIN_DRAWPATH, DBWIN_DRAWPATH + " CtrGpu_presentpubIni(line) ? true :", DBWIN_CHAIN)
DBWIN_M0B = "#ifdef CTR_DRAWBASE_PMU_INI if (DrawBase_ini(line)) return true; #endif"
DBWIN_M0B_RELEASE = 'return m0bReleaseLine(line, "--ini", true);'
# DrawBase_windowIni, comments stripped and whitespace collapsed, is exactly one of two known shapes. Both count the
# arrival, take nothing once refused, refuse on BAD without committing, and commit only on TAKEN (never SAME), once:
# v1 says the line as it takes it; v2b says it at the first arrival with the log open
# (winSay, which must be exactly DBWIN_SAY: logging alone). Any other body (added or moved control flow, a changed
# guard, another take or commit) is no window parser.
_DBWIN_ARRIVE = (f'if (!DbWin_key(line, "{DBWIN_KEY}", nullptr)) return false; '
                 'if (win == nullptr && (win = calloc(1, sizeof(WinState))) == nullptr) { trace.dumped = true; '
                 'logWarn("drawbasepmu: WINDOW_REFUSED (unexpected): no room for the window; nothing is recorded\\n"); '
                 'return true; } win->block.lines++;')
_DBWIN_TAKE = 'const char* why = nullptr; DbWinResult r = DbWin_take(&win->line, line, trace.eventsGiven, &why);'
_DBWIN_COMMIT = ('const DbWinLine* w = &win->line; memcpy(win->block.magic, "DBWINDW1", 8); '
                 'memcpy(win->block.scene, w->scene, sizeof(win->block.scene)); win->block.turn = w->turn; '
                 'trace.events[0] = (uint8_t) (w->events / 100u), trace.events[1] = (uint8_t) (w->events % 100u); '
                 'trace.eventsGiven = true;')
DBWIN_INI = (
    f'{_DBWIN_ARRIVE} if (win->refused) return true; {_DBWIN_TAKE} if (r == DBWIN_BAD) winRefuse(why); '
    f'if (r != DBWIN_TAKEN) return true; {_DBWIN_COMMIT} logInfo("drawbasepmu: window %s: counted events %u '
    '(register 0) and %u (register 1); %s from the wait before enemy " "turn %d to its measured end, then %u frames of '
    'flips\\n", w->value, w->events / 100u, w->events % 100u, w->scene, w->turn, (unsigned) WIN_DRAIN_STEPS); '
    'return true;',
    f'{_DBWIN_ARRIVE} if (!win->refused) {{ {_DBWIN_TAKE} if (r == DBWIN_BAD) {{ winRefuse(why); }} '
    f'else if (r == DBWIN_TAKEN) {{ {_DBWIN_COMMIT} }} }} winSay(); return true;',
)
DBWIN_SAY = ('const DbWinLine* w = &win->line; DbWinSay say = DbWin_say(winLogOpen(), w->taken, win->refused, '
             'win->refusalSaid, win->saidAt); if (say == DBWIN_SAY_REFUSED) { win->refusalSaid = true; '
             'logWarn("drawbasepmu: WINDOW_REFUSED (unexpected): %s; no drawbase-pmu-window.bin written (said at '
             'arrival %lu " "of the line, the first with the log open)\\n", win->why, (unsigned long) win->block.lines); '
             '} else if (say == DBWIN_SAY_TAKEN) { win->saidAt = win->block.lines; logInfo("drawbasepmu: window %s: '
             'counted events %u (register 0) and %u (register 1); %s from the wait before " "enemy turn %d to its '
             'measured end, then %u frames of flips (said at arrival %lu of the line, the first " "with the log open)\\n", '
             'w->value, w->events / 100u, w->events % 100u, w->scene, w->turn, (unsigned) WIN_DRAIN_STEPS, '
             '(unsigned long) win->saidAt); }')
DBWIN_TAKE = (f'if (!DbWin_key(line, "{DBWIN_KEY}", &v)) return DBWIN_OTHER;',
              "char value[48] = {0}, scene[32] = {0}, canonical[48] = {0};",
              f'ok = ok && sscanf(value, "{DBWIN_FORMAT}", &events, scene, &turn) == 3 && '
              "(events == 801 || events == 1113) && turn >= 1 && 1000 > turn;",
              'if (ok) snprintf(canonical, sizeof(canonical), "%u,%s,%d", events, scene, turn);',
              "if (!ok || strcmp(value, canonical) != 0) {",
              "if (strcmp(w->value, value) == 0) return DBWIN_SAME;")


def c_bodies(text, name):
    """Every definition of name (a space before its '(' too), its body normalized: c_function's outer-brace rule."""
    bodies = []
    # Count each opening independently. A one-line duplicate must not disappear for lack of a column-zero close.
    for m in re.finditer(rf"\b{re.escape(name)}\s*\([^;{{}}]*\)\s*\{{", text):
        end = text.find("\n}", m.end())
        if end < 0:
            return []
        bodies.append(" ".join(text[m.end():end].split()))
    return bodies


def c_calls(text, name):
    return len(re.findall(rf"\b{re.escape(name)}\s*\(", text))


def drawbase_window(split, split_h, m0b, pmu, window_h):
    """The window line's LabSetting when the uncommented code of z_battlesplit.c (split), ctr_battlesplit.h, ctr_m0b.inc,
    ctr_drawbase_pmu.c and ctr_drawbase_window.h hands launch lines to exactly this parser, else None."""
    if "DrawBase_windowIni" not in pmu:
        return None
    split, split_h, m0b, pmu, window_h = map(c_code, (split, split_h, m0b, pmu, window_h))
    body = lambda text, name: " ".join(c_function(text, name).split())
    # No preprocessor: the reviewed shapes above, each found once, else no window parser.
    # A define not spelled BS_M0B_INI(line) (an object-like macro, say) is no variant either.
    defines = re.findall(r"(?m)^[ \t]*#[ \t]*define[ \t]+BS_M0B_INI\b(.*)$", split_h)
    chain = tuple(" ".join(d[len("(line)"):].split()) for d in defines if d.startswith("(line)"))
    m0b_defs = c_bodies(m0b, "CtrM0b_ini")
    lab = [b for b in m0b_defs if b != DBWIN_M0B_RELEASE]
    if (len(chain) != len(defines) or chain != DBWIN_VARIANTS or len(m0b_defs) > 2
            or c_bodies(split, "CtrArgui_chainOverrideBattlesplit") != [DBWIN_SPLIT] or c_calls(split, "BS_M0B_INI") != 1
            or len(lab) != 1 or not lab[0].startswith(DBWIN_M0B) or c_calls(lab[0], "DrawBase_ini") != 1):
        return None
    # A substring can sit after a return, in a disabled branch, or beside a second call. Both reviewed
    # launchers dispatch once, immediately after the local declaration. Never pick one of two definitions.
    dispatch = body(pmu, "DrawBase_ini")
    if not dispatch.startswith(DBWIN_CALL) or dispatch.count("DrawBase_windowIni") != 1:
        return None
    ini, take = body(pmu, "DrawBase_windowIni"), body(window_h, "DbWin_take")
    definitions = re.findall(r"\b(DrawBase_ini|DrawBase_windowIni|winSay)\s*\([^;{}]*\)\s*\{", pmu)
    if (definitions.count("DrawBase_ini") != 1 or definitions.count("DrawBase_windowIni") != 1
            or definitions.count("winSay") != (ini == DBWIN_INI[1])):
        return None
    if ('#include "ctr_drawbase_window.h"' not in pmu or ini not in DBWIN_INI
            or (ini == DBWIN_INI[1] and body(pmu, "winSay") != DBWIN_SAY)
            or len(re.findall(r"\bDbWin_take\s*\(", pmu)) != 1 or pmu.count('"DBWINDW1"') != 1
            or not all(pin in take for pin in DBWIN_TAKE)):
        return None
    return LabSetting("drawbasepmu's window parser", DBWIN_KEY.encode() + b"\0", DBWIN_VALUE,
                      formats=(DBWIN_FORMAT.encode() + b"\0",))


def ini_formats(text):
    for literal in c_strings(text):
        match = INI_FORMAT.fullmatch(literal)
        if match:
            yield match[1], literal


def load_ini_wrappers(s, read, display, consts):
    """Read legacy settings only from handlers on the launch path."""
    src = "platform/3ds/source/"
    if "CtrInputMap_iniKey(" in c_function(display, "applyMapLine") and "applyMapLine(" in c_function(display, "applyLine"):
        mapping = optional_source(read, src + "ctr_input_map.h")
        for key in c_strings(c_function(mapping, "CtrInputMap_iniKey")):
            if key:
                s.ini[key] = (None, None)

    screens = optional_source(read, src + "ctr_screens.c")
    if "screensLine(" in c_function(screens, "__wrap_CtrDisplay_override"):
        if 'LATE_STR(gameKey, "game_screen")' in screens:
            s.ini["game_screen"] = (0, 1)
        if 'LATE_STR(otherKey, "other_screen")' in screens and "BOTTOM_MODE_COUNT" in consts:
            s.ini["other_screen"] = (0, consts["BOTTOM_MODE_COUNT"] - 1)

    smalltext = optional_source(read, src + "z_smalltext.c")
    if "stParse(" in c_function(smalltext, "CtrArgui_chainOverrideSmalltext"):
        parser = c_function(smalltext, "stParse")
        for table in ("stKeyFmt", "stOldPartFmt"):
            decl = re.search(r"\b" + table + r"\[\w+\]\[(\d+)\][^=]*=\s*\{([^}]+)\}", smalltext)
            if not decl or f"{table}[" not in parser:
                continue
            formats = list(ini_formats(decl[2]))
            width = int(decl[1])
            # These arrays are the very formats stParse indexes. Check the compiled array, including
            # its NUL terminators and padding, so a lone format elsewhere cannot stand in for it.
            if not formats or len(formats) != len(c_strings(decl[2])) or any(len(fmt) >= width for _, fmt in formats):
                continue
            signature = b"".join(fmt.encode().ljust(width, b"\0") for _, fmt in formats)
            for key, _ in formats:
                s.ini[key] = (0, 1)
                s.ini_evidence[key] = signature

    touch = optional_source(read, src + "z_battletouch.c")
    if "sscanf(line, tourTrackpadFmt," in c_function(touch, "btDrOverride"):
        formats = dict(ini_formats(next((line for line in touch.splitlines() if "tourTrackpadFmt[]" in line), "")))
        if fmt := formats.get("tour_trackpad"):
            s.ini["tour_trackpad"] = (1, 2)
            s.ini_evidence["tour_trackpad"] = fmt.encode() + b"\0"

    split = optional_source(read, src + "z_battlesplit.c")
    if split.count("bsHingeLine(") == 2 and "bsHingeLine(" in c_function(split, "CtrBattlesplit_hingeLoad"):
        s.ini_file_only.add("hinge_rows")
        table = re.search(r"^#define BS_HINGES BS_HINGE6\(([\d, ]+)\)$", split, re.M)
        if table:
            rows = [int(value) for value in table[1].split(",")]
            if len(rows) == len(HINGE_MODELS):
                s.hinge_defaults = dict(zip(HINGE_MODELS, rows))
    override = c_function(split, "CtrArgui_chainOverrideBattlesplit")
    for name in ("bsProbeFmt", "bsPlaceFmt"):
        if re.search(rf"sscanf\(line,\s*{name}\b", override):
            definition = re.search(rf'\b{name}\[\][^=]*=\s*"[^"]+";', split)
            for key, fmt in ini_formats(definition[0] if definition else ""):
                s.ini[key] = (None, None)
                s.ini_evidence[key] = fmt.encode() + b"\0"
                s.ini_split_file.add(key)
    if "BS_M0B_INI(line)" in override:
        diag = "platform/3ds/diag/"
        m0b_text = optional_source(read, diag + "ctr_m0b.inc")
        m0b = c_function(m0b_text, "CtrM0b_ini")
        header = optional_source(read, src + "ctr_battlesplit.h")
        chain = "\n".join(re.findall(r"(?m)^#define BS_M0B_INI\(line\) (.*)$", header))
        handlers = [m0b]
        pmu = optional_source(read, diag + "ctr_drawbase_pmu.c")
        # Follow the actual dispatch chain, not a second list of settings names. The compiled format
        # remains the evidence that a particular package contains the optional parser.
        for caller, call, text, handler in (
            (chain, "CtrDrawpath_ini(line)", lambda: optional_source(read, src + "ctr_drawpath.inc"), "CtrDrawpath_ini"),
            (m0b, "DrawBase_ini(line)", lambda: pmu, "DrawBase_ini"),
            (m0b, "m0baIni(line)", lambda: optional_source(read, diag + "ctr_m0b_arm.inc"), "m0baIni"),
        ):
            if call in caller:
                handlers.append(c_function(text(), handler))
        if "CtrGpu_presentpubIni(line)" in chain:
            gpu = optional_source(read, src + "ctr_gpu_queue.c")
            if re.search(r"sscanf\(line,\s*ppKey\b", c_function(gpu, "CtrGpu_presentpubIni")):
                key = re.search(r'\bppKey\[\][^=]*=\s*"[^"]+";', gpu)
                if key:
                    handlers.append(key[0])
        for body in handlers:
            for key, fmt in ini_formats(body):
                s.ini[key] = (0, None) if fmt.endswith("%u") else (None, None)
                s.ini_evidence[key] = fmt.encode() + b"\0"
                s.ini_split_file.add(key)
        window = drawbase_window(split, header, m0b_text, pmu, optional_source(read, diag + "ctr_drawbase_window.h"))
        if window is not None:
            s.lab[DBWIN_KEY] = window

    options = optional_source(read, src + "ctr_optmenu.c")
    wrapper = c_function(options, "__wrap_CtrArgui_override")
    formats = dict(re.findall(r'OPT_STR\((\w+), "([^"]+)"\)', options))
    for handler, bounds in (("optParse", (0, 1)), ("optProbeBuiltin", (1, 3)), ("optLegacyParse", (None, None))):
        if f"{handler}(line)" in wrapper:
            for name in re.findall(r"sscanf\(line,\s*(\w+)\s*,", c_function(options, handler)):
                fmt = formats.get(name, "")
                match = INI_FORMAT.fullmatch(fmt)
                if match:
                    s.ini[match[1]] = bounds
                    s.ini_evidence[match[1]] = fmt.encode() + b"\0"

    frametrace = optional_source(read, src + "z_frametrace.c")
    for handler, symbol, key, bounds in (
        ("CtrFt_btlentryPaused", "ftPauseKey", "ft_btlentry_pause", (0, 1)),
        ("CtrFt_btlentrySlowTile", "ftSlowKey", "ft_btlentry_slowtile", (0, None)),
    ):
        body = c_function(frametrace, handler)
        if f'"{key}="' in frametrace and "CtrBenchIo_launch()" in body and f"strncmp(a->ini[i], {symbol}," in body:
            s.ini[key] = bounds
            s.ini_evidence[key] = key.encode() + b"=\0"
            s.ini_direct.add(key)

    # Special launch protocols consume these themselves, not through the display override and its settings echo.
    for file, handler, symbol, bounds in (
        ("z_argcrash.c", "__wrap_CtrLaunchArgs_parse", "strIniCrashtestEq", (1, 9)),
        ("z_leavekeep.c", "__wrap_CtrLab_crashTest", "lkKey", (-600, 600)),
        ("ctr_audio_system.c", "usProvoke", "usProvokeKey", (None, None)),
    ):
        text = optional_source(read, src + file)
        marker = re.search(rf'\b{symbol}\b[^"\n]*"(\w+)="', text)
        if marker and symbol in c_function(text, handler):
            key = marker[1]
            s.ini[key] = bounds
            s.ini_evidence[key] = key.encode() + b"=\0"
            s.ini_direct.add(key)

    loadscreen = optional_source(read, src + "z_loadscreen.c")
    if 'LS_STR(lsOnKey, "loading_screen")' in loadscreen and loadscreen.count("lsOnKey") == 2:
        s.ini_file_only.add("loading_screen")

    # Other linked wrappers whose override handlers call a shared settings parser.
    for filename, override, parser, key, bounds in (
        ("z_layout.c", "CtrLayout_chainOverride", "lyLine", "layout_preset", (None, None)),
        ("z_crispart.c", "CtrArgui_chainOverrideCrispart", "caParse", "crisp_art", (0, 1)),
        ("z_benchfid_window.c", "benchfidOverride", "settleLine", "bench_settle_frames", (None, None)),
        ("z_benchfid_window.c", "benchfidOverride", "codeaheadLine", "codeahead", (0, 1)),
        ("z_benchfid_window.c", "benchfidOverride", "fightloadLine", "fightload", (0, 2)),
        ("z_benchfid_window.c", "benchfidOverride", "storyfillLine", "storyfill", (0, 1)),
        ("z_benchfid_window.c", "benchfidOverride", "songaheadLine", "songahead", (0, 1)),
        ("ctr_frame_pacer.c", "CtrFramelead_override", "flLine", "frame_lead_ms", (None, None)),
        ("z_bottomframe_settings.c", "CtrBottomframe_override", "bfSetting", "free_bottom_screen", (0, 1)),
    ):
        source = optional_source(read, src + filename)
        formats = dict(ini_formats(source))
        if f"{parser}(" in c_function(source, override) and (key in c_strings(source) or key in formats):
            s.ini[key] = bounds
            s.ini_evidence[key] = formats.get(key, key).encode() + b"\0"

    touch = optional_source(read, src + "z_battletouch.c")
    if '"stylus_scheme"' in touch and "btDrSettingsRead(" in c_function(touch, "btDrLoad"):
        s.ini_file_only.add("stylus_scheme")
    notice = optional_source(read, src + "ctr_notice.c")
    if '"notice_dismissed = "' in notice:
        s.ini_file_only.add("notice_dismissed")
    if _touch_hint_on_launch(touch):
        s.ini["touch_hint"] = (0, 1)


def _touch_hint_on_launch(touch):
    touch = c_code(touch)
    caller = c_function(touch, "__wrap_benchfidOverride")
    if not re.search(r"\breturn\s+Battletouch_hintOverride\(settings,\s*line,\s*caps\);", caller):
        return False

    # Recognize complete assembler aliases, not a prefix, comment, or unrelated string.
    aliases = {
        (name, target)
        for block in re.findall(r'__asm__\s*\(\s*((?:"(?:[^"\\]|\\.)*"\s*)+)\)', touch)
        for name, target in re.findall(r"(?:^|\\n)\.set[ \t]+(\w+)\s*,\s*(\w+)[ \t]*(?=\\n|$)",
                                       "".join(c_strings(block)))
    }
    outer = {target for name, target in aliases if name == "Battletouch_hintOverride"}
    inner = {target for name, target in aliases if name == "Battletouch_hintOverride0"}
    wrapped = outer == {"btDrOverride"} and inner == {"btHintOverride"}
    if outer != {"btHintOverride"} and not (wrapped and re.search(
            r"\bif\s*\(\s*tap\s*==\s*-1\s*\)\s*return\s+Battletouch_hintOverride0\(settings,\s*line,\s*caps\);",
            c_function(touch, "btDrOverride"))):
        return False

    parser = c_function(touch, "btHintOverride")
    return ("sscanf(line, btKeyFmt, key, &v)" in parser
            and "strcmp(key, btHintKey)" in parser
            and bool(re.search(r'\bbtHintKey\[\][^=]*=\s*"touch_hint";', touch)))


def c_defines(text):
    out = {}
    for name, value in re.findall(r"(?m)^\s*#define\s+(\w+)\s+(0x[0-9A-Fa-f]+|\d+)\b", text):
        out[name] = int(value, 0)
    for name, value in re.findall(r'(?m)^\s*#define\s+(\w+)\s+"([^"]*)"', text):
        out[name] = value
    return out


def c_enum_counts(text):
    """NAME_COUNT -> its value, for enums whose members take no explicit values before it."""
    counts = {}
    for body in re.findall(r"typedef\s+enum\s*\{(.*?)\}", text, re.S):
        body = re.sub(r"//[^\n]*|/\*.*?\*/", "", body, flags=re.S)
        members = [m.strip() for m in body.split(",") if m.strip()]
        value = 0
        for member in members:
            name, _, explicit = (s.strip() for s in member.partition("="))
            if explicit:
                try:
                    value = int(explicit, 0)
                except ValueError:
                    break
            counts[name] = value
            value += 1
    return counts

def loaded_segments(data):
    """The three 3DSX loaded segments, before relocations, SMDH and RomFS."""
    if len(data) < 32 or data[:4] != b"3DSX":
        return None
    header, reloc, _, _, code, rodata, size, bss = struct.unpack_from("<HHIIIIII", data, 4)
    start = header + 3 * reloc
    end = start + code + rodata + size - bss
    if header < 32 or reloc != 8 or bss > size or end > len(data):
        return None
    return start, end


@dataclass(kw_only=True)
class Settings:
    ini: dict = field(default_factory=dict)
    ini_evidence: dict = field(default_factory=dict)
    ini_file_only: set = field(default_factory=set)
    hinge_defaults: dict = field(default_factory=dict)
    ini_direct: set = field(default_factory=set)
    ini_split_file: set = field(default_factory=set)  # read from settings.ini by z_battlesplit.c's reader (late_file_keys)
    lab: dict = field(default_factory=dict)  # key -> LabSetting: lab parsers found on this source's launch path
    ballast: dict = field(default_factory=dict)
    bench_io: bool = False
    limits: dict = field(default_factory=dict)

    @classmethod
    def from_source(cls, root):
        registry = cls()
        registry.read_settings(lambda path: (root / path).read_text(encoding="utf-8", errors="replace"))
        return registry

    def read_settings(self, read):
        s = self
        src = "platform/3ds/source/"
        policy = optional_source(read, src + "ctr_bench_io.c")
        s.bench_io = '"bench_io="' in policy
        if s.bench_io:
            s.ini["bench_io"] = (0, 2)
            s.ini_evidence["bench_io"] = b"bench_io=\0"
        s.limits = c_defines(read(src + "ctr_launch_args.h"))
        # --ini keys: applyLine's "strcmp(key, ...)" chain, with the range each one checks.
        display = read(src + "ctr_display.c")
        header = read(src + "ctr_display.h")
        consts = dict(c_enum_counts(header))
        consts.update({k: v for k, v in c_defines(header).items() if isinstance(v, int)})
        line_fn = c_function(display, "applyLine")
        if not line_fn:
            raise ValueError("Unrecognized ctr_display.c applyLine")
        number = lambda word: int(word, 0) if word[0].isdigit() else consts.get(word)
        for key, cond in re.findall(r'strcmp\(key, "(\w+)"\) == 0([^)]*)\)', line_fn):
            lo = hi = None
            m = re.search(r"&&\s*(\w+)\s*<=\s*value", cond)
            if m:
                lo = number(m.group(1))
            m = re.search(r"&&\s*(\w+)\s*(>=|>)\s*value", cond)
            if m and number(m.group(1)) is not None:
                hi = number(m.group(1)) - (1 if m.group(2) == ">" else 0)
            s.ini[key] = (lo, hi)
        load_ini_wrappers(s, read, display, consts)
        # The argui wrapper accepts these before falling through to applyLine. Older commits lack it.
        try:
            argui = read(src + "ctr_argui.c")
        except FileNotFoundError:
            argui = ""
        if argui:
            formats = dict(re.findall(r'ARGUI_STR\((\w+), "(\s*\w+\s*=\s*%d)"\)', argui))
            table = re.search(r'arguiCfgFmts\[\d+\][^=]*=\s*\{([^}]+)\}', argui)
            upper = re.search(r'\(uint32_t\)\s*value\s*<=\s*(\d+)u\s*-\s*\(i\s*>>\s*(\d+)\)', argui)
            if table and upper:
                base, shift = map(int, upper.groups())
                for i, name in enumerate(table.group(1).split(",")):
                    fmt = formats[name.strip()]
                    key = INI_FORMAT.fullmatch(fmt)[1]
                    s.ini[key] = (0, base - (i >> shift))
                    s.ini_evidence[key] = fmt.encode() + b"\0"
        # Optional release wrappers. Read the build's source, as for applyLine;
        # a header alone is not evidence that a parser is installed.
        for filename, key, marker, header_name, enum_name, inclusive in (
            ('z_battlesplit.c', 'battle_layout', 'CtrArgui_chainOverrideBattlesplit',
             'ctr_battlesplit.h', 'CTR_BATTLE_LAYOUT_COUNT', False),
            ('z_battletouch.c', 'battle_touch', '__wrap_benchfidOverride',
             'ctr_battletouch.h', 'CTR_BATTLETOUCH_MENUS_SOUL', True),
        ):
            try:
                wrapper, enum = read(src + filename), read(src + header_name)
            except FileNotFoundError:
                continue
            upper = re.search(r'\b' + enum_name + r'\s*=\s*(\d+)', enum)
            formats = dict(ini_formats(wrapper))
            if marker in wrapper and (key in c_strings(wrapper) or key in formats) and upper:
                s.ini[key] = (0, int(upper[1]) - (not inclusive))
                s.ini_evidence[key] = formats.get(key, key).encode() + b"\0"
        # Layout's installed override parser, not just a declaration in a header.
        try:
            layout = read(src + "z_layout.c")
        except FileNotFoundError:
            layout = ""
        if 'CtrLayout_chainOverride' in layout and '"text_place"' in layout and 'lyLine' in layout:
            s.ini["text_place"] = (0, 1)
        # The ballast test build's key (z_ballast.c, build.sh ... ballast): its blKey format and blMax table. Older
        # commits lack the file.
        try:
            ballast = read(src + "z_ballast.c")
        except FileNotFoundError:
            ballast = ""
        key = re.search(r"blKey\[\][^=]*=\s*\" (\w+) =%n\";", ballast)
        highs = re.search(r"blMax\[BL_KEYS\][^=]*=\s*\{([^}]*)\}", ballast)
        # (A z_ballast.c without blKey is a trial from before the one key: its rows fail closed, s.ballast stays empty.)
        if key:
            his = [int(v) for v in re.findall(r"\d+", highs.group(1))] if highs else []
            if key.group(1) != BALLAST_KEY or len(his) != len(BALLAST_FIELDS):
                raise ValueError("Unrecognized z_ballast.c key or value table")
            s.ballast = {name: (0, hi) for name, hi in zip(BALLAST_FIELDS, his)}
        # A reserved key (SOURCE_LAB) is known only through its own parser (Settings.lab), never a stray format.
        for key in SOURCE_LAB:
            s.ini.pop(key, None), s.ini_evidence.pop(key, None)
            s.ini_file_only.discard(key), s.ini_direct.discard(key)
