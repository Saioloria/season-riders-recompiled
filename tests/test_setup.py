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
        own = [name for name in files if name.endswith((".exe", ".dll")) and not name.startswith("clang/")]
        self.assertEqual(own, [package.PROGRAM, package.GAME, package.RECOMP, package.DXVK])
        self.assertEqual(package.forbidden(files), [])
        for path in files.values():
            parts = path.relative_to(ROOT).parts if path.is_absolute() else path.parts
            self.assertFalse({"work", "orig", "gen"} & set(parts))

    def test_notices_what_belongs_to_a_game(self):
        names = ["season-riders-2007-12-patched.exe", "gen/code.dll", "orig/data.csa", "PXStudioEngine.exe", "x/D3DX9_28.dll", "src/recomp_0001.c", "tools/lift.py"]
        self.assertEqual(package.forbidden(names), names[:-1])

    def test_holds_the_licences(self):
        files = package.contents(Path("made-up"))
        for name in ("LICENSE", "CREDITS.md", "LEGAL.md", "launcher/Sansita-OFL.txt", "launcher/RealESRGAN-LICENSE.txt",
                     "launcher/dxvk/DXVK-LICENSE.txt"):
            self.assertIn(name, files)

    def test_can_be_read_behind_a_program(self):
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder) / "one.txt"
            source.write_bytes(b"hay" * 1000)
            whole = Path(folder) / "setup.exe"
            whole.write_bytes(b"MZ made-up program" + package.pack({"launcher/one.txt": source}))
            with zipfile.ZipFile(whole) as read:
                self.assertEqual(read.read("launcher/one.txt"), source.read_bytes())


class LibraryTest(unittest.TestCase):
    def test_dxvk_is_checked_and_named(self):
        cmake = (ROOT / "cmake" / "Dependencies.cmake").read_text()
        licence = (ROOT / "assets" / "launcher" / "dxvk" / "DXVK-LICENSE.txt").read_text(encoding="utf-8")
        self.assertRegex(cmake, r"dxvk-3\.2\.1\.tar\.gz\"\s+EXPECTED_HASH SHA256=[0-9a-f]{64}")
        self.assertRegex(cmake, r"dxvk_hash STREQUAL \"[0-9a-f]{64}\"")
        for part in ("DXVK 3.2.1", "zlib/libpng license", "MIT License", "dxbc-spirv", "libdisplay-info"):
            self.assertIn(part, licence)
        self.assertIn("DXVK", (ROOT / "CREDITS.md").read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
