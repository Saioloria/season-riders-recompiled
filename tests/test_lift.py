import struct
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import check_lift
import lift

CODE_START, CODE_END = 0x401000, 0x56F000


def is_code(address):
    return CODE_START <= address < CODE_END


class GapTest(unittest.TestCase):
    def kind(self, data):
        return lift.classify_gap(data, CODE_START, CODE_END)

    def test_padding(self):
        self.assertEqual(self.kind(b"\xCC" * 12 + b"\x90" * 8), "padding")

    def test_table_at_any_alignment(self):
        table = struct.pack("<3I", 0x401234, 0x402345, 0x403456)
        self.assertEqual(self.kind(table), "table")
        self.assertEqual(self.kind(b"\x90\x90\x90" + table), "table")

    def test_code(self):
        self.assertEqual(self.kind(bytes.fromhex("558bec8b45085dc3") * 3), "code")


class ClassifyTest(unittest.TestCase):
    def kind(self, *differences, body=""):
        return check_lift.classify(list(differences), body, is_code)

    def test_wrong_register_is_never_harmless(self):
        self.assertEqual(self.kind(("eax", "00000001", "00000002")), "different")
        self.assertEqual(self.kind(("eax", "00000001", "00000002"), ("CF", "0", "1")), "different")

    def test_wrong_memory_is_never_harmless(self):
        self.assertEqual(self.kind(("[10000000]", "00000001", "00000002"), body="fnstsw"), "different")

    def test_flags_only(self):
        self.assertEqual(self.kind(("OF", "0", "1"), ("SF", "1", "0")), "flags")

    def test_status_word_only_with_the_instruction(self):
        difference = ("eax", "00000100", "00003900")
        self.assertEqual(self.kind(difference, body="fnstsw ax"), "status word")
        self.assertEqual(self.kind(difference), "different")
        self.assertEqual(self.kind(("eax", "10000000", "10003804"), body="fnstsw ax"), "status word")
        self.assertEqual(self.kind(("eax", "00000100", "00000400"), body="fnstsw ax"), "different")
        self.assertEqual(self.kind(("eax", "00010100", "00000100"), body="fnstsw ax"), "different")

    def test_exception_frame(self):
        self.assertEqual(self.kind(("stop", "FFFFFFFF", "00559864")), "needs runtime")

    def test_return_into_nowhere(self):
        self.assertEqual(self.kind(("stop", "ret", "10003FD8")), "fragment")
        self.assertEqual(self.kind(("stop", "ret", "00402560")), "different")

    def test_infinity_is_not_nan(self):
        self.assertTrue(check_lift.is_nan(0xFFFFFFFF) and check_lift.is_nan(0x7FC00000))
        self.assertFalse(check_lift.is_nan(0x7F800000) or check_lift.is_nan(0xFF800000))


if __name__ == "__main__":
    unittest.main()
