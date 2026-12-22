"""Shared devkitPro discovery for the host-side compiler/assembler tests and the lab tools.

It owns the install-root lookup the frozen builder's toolchain.py also has (tools/release/builder/FROZEN.md), so no
kept tool imports the builder.
"""
import ntpath
import os
from pathlib import Path
import re
import shutil
import sys
import unittest

REQUIRE = 'REQUIRE_DEVKITARM'


def windows_install_roots(registry=None):
    """Read the official installer's location, never modify its registry record.

    v3.0.3 nsis/devkitPro.nsi writes HKLM's devkitProUpdater uninstall key,
    InstallLocation=$INSTDIR; DEVKITPRO itself is only /opt/devkitpro.
    Read both views so detection works from either width of Python.
    """
    if registry is None:
        try:
            import winreg as registry
        except ImportError:
            return []
    locations = []
    key = r'Software\Microsoft\Windows\CurrentVersion\Uninstall\devkitProUpdater'
    for view in (registry.KEY_WOW64_32KEY, registry.KEY_WOW64_64KEY):
        try:
            with registry.OpenKey(registry.HKEY_LOCAL_MACHINE, key, 0, registry.KEY_READ | view) as handle:
                value, kind = registry.QueryValueEx(handle, 'InstallLocation')
            if (kind == registry.REG_SZ and isinstance(value, str) and '\0' not in value
                    and re.fullmatch(r'[A-Za-z]:', ntpath.splitdrive(value)[0]) and ntpath.isabs(value)):
                locations.append(value)
        except OSError:
            continue
    return locations


def candidate_roots(env=None, platform=sys.platform):
    """DEVKITPRO (a native path on Windows), the installer's recorded location, then the standard root."""
    env = os.environ if env is None else env
    out = []
    v = env.get('DEVKITPRO', '')
    if platform == 'win32':
        # The installer sets DEVKITPRO=/opt/devkitpro (an MSYS2 path), so a Windows path there is a user override.
        if v and not v.startswith('/'):
            out.append(v)
        out.extend(windows_install_roots())
        out.append('C:/devkitPro')
    else:
        if v:
            out.append(v)
        out.append('/opt/devkitpro')
    return list(dict.fromkeys(os.path.normpath(p) for p in out))


def arm_tools(*names):
    """DEVKITARM, DEVKITPRO, the install roots, then a sibling tool set on PATH.

    Skip if absent unless REQUIRE_DEVKITARM is set.
    """
    names = names or ('as', 'objcopy')
    suffix = '.exe' if os.name == 'nt' else ''
    roots = [Path(os.environ['DEVKITARM']) / 'bin'] if os.environ.get('DEVKITARM') else []
    if os.environ.get('DEVKITPRO'):
        roots.append(Path(os.environ['DEVKITPRO']) / 'devkitARM/bin')
    roots.extend(Path(root) / 'devkitARM/bin' for root in candidate_roots())
    for folder in roots:
        tools = [folder / ('arm-none-eabi-' + name + suffix) for name in names]
        if all(tool.is_file() for tool in tools):
            return list(map(str, tools))
    first = shutil.which('arm-none-eabi-' + names[0])
    if first:
        tools = [Path(first).with_name('arm-none-eabi-' + name + suffix) for name in names]
        if all(tool.is_file() for tool in tools):
            return list(map(str, tools))
    message = ('devkitARM ' + ', '.join(names) + ' are not available through DEVKITARM, DEVKITPRO, '
               'the standard devkitPro install locations or PATH')
    if os.environ.get(REQUIRE):
        raise AssertionError(message)
    raise unittest.SkipTest(message)
