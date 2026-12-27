import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import package


class PackageTest(unittest.TestCase):
    def test_holds_no_translated_program(self):
        files = package.contents(Path("made-up"))
        self.assertEqual([name for name in files if name.endswith((".exe", ".dll"))], [package.PROGRAM])
        for path in files.values():
            parts = path.relative_to(ROOT).parts if path.is_absolute() else path.parts
            self.assertFalse({"work", "orig", "gen"} & set(parts))

    def test_holds_the_licences(self):
        files = package.contents(Path("made-up"))
        for name in ("LICENSE", "CREDITS.md", "LEGAL.md", "launcher/Sansita-OFL.txt", "launcher/RealESRGAN-LICENSE.txt"):
            self.assertIn(name, files)

    def test_can_be_read_behind_a_program(self):
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder) / "one.txt"
            source.write_bytes(b"hay" * 1000)
            whole = Path(folder) / "setup.exe"
            whole.write_bytes(b"MZ made-up program" + package.pack({"launcher/one.txt": source}))
            with zipfile.ZipFile(whole) as read:
                self.assertEqual(read.read("launcher/one.txt"), source.read_bytes())


if __name__ == "__main__":
    unittest.main()
