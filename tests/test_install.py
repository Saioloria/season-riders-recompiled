import io
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import install


class InstallTest(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.path = Path(self.folder.name)
        self.out = io.StringIO()
        self.report = install.Report(self.out)

    def tearDown(self):
        self.folder.cleanup()

    def fail_reading(self, source):
        with self.assertRaises(install.Failure) as caught:
            install.read(source, self.path / "orig", ROOT / "config", self.report)
        return caught.exception.reason

    def test_steps_stay_between_0_and_1(self):
        self.report.step("read", -1)
        self.report.step("read", 0.5)
        self.report.step("read", 7)
        self.assertEqual(self.out.getvalue().splitlines(), ["step read 0.000", "step read 0.500", "step read 1.000"])

    def test_nothing_there(self):
        self.assertEqual(self.fail_reading(self.path / "missing.iso"), "nothing")
        empty = self.path / "empty"
        empty.mkdir()
        self.assertEqual(self.fail_reading(empty), "nothing")

    def test_broken_files(self):
        for name in ("broken.zip", "broken.iso"):
            path = self.path / name
            path.write_bytes(b"nothing useful")
            self.assertEqual(self.fail_reading(path), "broken")

    def test_unknown_disc(self):
        with zipfile.ZipFile(self.path / "other.zip", "w") as archive:
            archive.writestr("PXStudioEngine.exe", b"something else")
        self.assertEqual(self.fail_reading(self.path / "other.zip"), "nothing")
        self.assertEqual(install.reason_of(Exception("unknown data.csa (sha256 00)")), "unknown")

    def test_a_failed_disc_leaves_nothing_behind(self):
        (self.path / "broken.iso").write_bytes(b"nothing useful")
        self.fail_reading(self.path / "broken.iso")
        self.assertEqual(list((self.path / "orig").iterdir()), [])

    def test_translation_is_skipped_when_it_is_there(self):
        key = install.translator_key("2007-12", ROOT / "config")
        for folder in ("2007-12", "2007-12-patched"):
            (self.path / folder / "src").mkdir(parents=True)
            (self.path / folder / "src" / "engine_info.c").touch()
            (self.path / folder / install.TRANSLATED).write_text(key)
        install.translate("2007-12", ["cd", "patched"], self.path, self.path, ROOT / "config", self.report)
        self.assertEqual(self.out.getvalue(), "step translate 1.000\n")

    def test_another_translator_translates_again(self):
        (self.path / "src").mkdir()
        (self.path / "src" / "engine_info.c").touch()
        (self.path / install.TRANSLATED).write_text("older")
        self.assertFalse(install.is_translated(self.path, install.translator_key("2007-12", ROOT / "config")))

    def test_a_game_that_is_gone_cannot_be_built_again(self):
        with self.assertRaises(install.Failure) as caught:
            install.look_again("autumn", self.path, ROOT / "config", self.report)
        self.assertEqual(caught.exception.reason, "broken")


if __name__ == "__main__":
    unittest.main()
