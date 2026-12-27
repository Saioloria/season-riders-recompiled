import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import release_notes


class ReleaseNotesTest(unittest.TestCase):
    def read(self, text):
        with tempfile.TemporaryDirectory() as folder, mock.patch.object(release_notes, "ROOT", Path(folder)):
            (Path(folder) / "CHANGELOG.md").write_text(text, encoding="utf-8")
            return release_notes.sections()

    def test_our_changelog_can_be_read(self):
        release_notes.sections()

    def test_versions_and_their_text(self):
        known = self.read("# Changelog\n\n## v0.2.0 (2027-01-02)\n\n- Two\n\n## v0.1.0 (2027-01-01)\n\n- One\n")
        self.assertEqual(known, {"v0.2.0": "- Two", "v0.1.0": "- One"})

    def test_a_wrong_heading_is_an_error(self):
        with self.assertRaises(SystemExit):
            self.read("## 0.1.0\n\n- One\n")

    def test_links_and_lines(self):
        self.assertEqual(release_notes.unwrap("- one\n  goes on\n- two"), "- one goes on\n- two")
        self.assertEqual(release_notes.absolute("[a](docs/a.md)", "main"), f"[a]({release_notes.REPOSITORY}/blob/main/docs/a.md)")


if __name__ == "__main__":
    unittest.main()
