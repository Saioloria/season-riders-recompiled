import re
import struct
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import compile as player

def program(stamp):
    return b"MZ" + bytes(58) + struct.pack("<I", 64) + b"PE\0\0" + bytes(4) + struct.pack("<I", stamp)


MAP = """ Address         Publics by Value              Rva+Base       Lib:Object
 0001:00000000       _hook_animate              20001510 f   hook_animate.obj
 0003:00000bc4       _g_eax                     20520bc4     native32.obj
 0003:00000b40       _code_setjmp               2050fb40     code_host.obj
"""


class CompileTest(unittest.TestCase):
    def write(self, names):
        with tempfile.TemporaryDirectory() as folder:
            host, output = Path(folder) / "game.exe", Path(folder) / "host.s"
            host.with_suffix(".map").write_text(MAP)
            host.write_bytes(program(0x1234ABCD))
            player.write_symbols(output, names, host)
            return output.read_text()

    def test_names_get_the_addresses_of_the_program(self):
        text = self.write(["_g_eax", "__imp___setjmp3"])
        self.assertIn(".set _g_eax, 0x20520bc4", text)
        self.assertIn(".set __imp___setjmp3, 0x2050fb40", text)

    def test_the_code_knows_its_program(self):
        self.assertIn(".set _season_riders_host, 0x1234abcd", self.write(["_season_riders_host"]))
        with tempfile.TemporaryDirectory() as name:
            folder = Path(name)
            host = folder / "game.exe"
            host.write_bytes(program(7))
            self.assertFalse(player.is_current(folder, host))
            (folder / "code.dll").touch()
            (folder / player.KEY).write_text("00000007")
            self.assertTrue(player.is_current(folder, host))
            host.write_bytes(program(8))
            self.assertFalse(player.is_current(folder, host))

    def test_a_missing_name_is_an_error(self):
        with self.assertRaisesRegex(player.CompileError, "_other"):
            self.write(["_g_eax", "_other"])

    def test_hooks_are_the_same_in_both_lists(self):
        hooks = re.search(r"HOOKS = \((.*?)\)", (ROOT / "tools" / "lift.py").read_text(), re.S)[1]
        listed = re.findall(r"X\((\w+)\)", (ROOT / "runtime" / "hook_list.h").read_text().split("\\\n", 1)[1])
        self.assertEqual(re.findall(r'"(\w+)"', hooks), listed)


if __name__ == "__main__":
    unittest.main()
