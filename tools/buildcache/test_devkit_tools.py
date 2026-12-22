"""Read-only devkitPro install discovery (devkit_tools) with invented registry records."""
import contextlib
import os
from pathlib import Path
import sys
from types import SimpleNamespace
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))
import devkit_tools  # noqa: E402


def registry(records):
    # Only the read API exists: a write, key creation or broad enumeration fails.
    reg = SimpleNamespace(HKEY_LOCAL_MACHINE=1, KEY_READ=0x20019,
                          KEY_WOW64_32KEY=0x200, KEY_WOW64_64KEY=0x100, REG_SZ=1)
    def open_key(hive, key, reserved, access):
        view = access & 0x300
        value = records.get(view, FileNotFoundError())
        if isinstance(value, OSError):
            raise value
        return contextlib.nullcontext(view)
    reg.OpenKey = mock.Mock(side_effect=open_key)
    reg.QueryValueEx = mock.Mock(side_effect=lambda view, name: records[view])
    return reg


class DevkitProLocationTests(unittest.TestCase):
    def test_both_registry_views_are_read_without_requesting_write_access(self):
        reg = registry({0x200: ('D:/devkitPro', 1), 0x100: ('E:/devkitPro', 1)})
        self.assertEqual(devkit_tools.windows_install_roots(reg), ['D:/devkitPro', 'E:/devkitPro'])
        key = r'Software\Microsoft\Windows\CurrentVersion\Uninstall\devkitProUpdater'
        self.assertEqual(reg.OpenKey.call_args_list, [
            mock.call(1, key, 0, 0x20219), mock.call(1, key, 0, 0x20119)])
        self.assertEqual(reg.QueryValueEx.call_args_list, [
            mock.call(0x200, 'InstallLocation'), mock.call(0x100, 'InstallLocation')])

    def test_missing_or_unreadable_record_does_not_hide_the_other_view(self):
        for error in (FileNotFoundError(), PermissionError()):
            reg = registry({0x200: error, 0x100: ('D:/devkitPro', 1)})
            self.assertEqual(devkit_tools.windows_install_roots(reg), ['D:/devkitPro'])

    def test_only_absolute_drive_paths_in_string_values_are_candidates(self):
        for value, kind in (('', 1), ('relative/path', 1), ('D:relative', 1), ('/opt/devkitpro', 1),
                            ('C:/broken\0path', 1), (45, 1), ('D:/devkitPro', 4)):
            with self.subTest(value=value, kind=kind):
                self.assertEqual(devkit_tools.windows_install_roots(registry({0x200: (value, kind)})), [])

    def test_user_override_then_recorded_location_then_default_and_unix_unchanged(self):
        with mock.patch.object(devkit_tools, 'windows_install_roots', return_value=['D:/devkitPro']) as read:
            self.assertEqual(devkit_tools.candidate_roots({'DEVKITPRO': 'C:/custom'}, 'win32'),
                             [os.path.normpath(p) for p in ('C:/custom', 'D:/devkitPro', 'C:/devkitPro')])
            self.assertEqual(devkit_tools.candidate_roots({'DEVKITPRO': '/opt/devkitpro'}, 'win32')[0],
                             os.path.normpath('D:/devkitPro'))
            read.reset_mock()
            self.assertEqual(devkit_tools.candidate_roots({}, 'linux'), [os.path.normpath('/opt/devkitpro')])
            read.assert_not_called()


if __name__ == '__main__':
    unittest.main()
