import hashlib
import io
import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import unpack

CD = b"cd program"
PATCHED = b"patched program"
DATA = b"archive"


def digest(data):
    return hashlib.sha256(data).hexdigest()


def record(name, extent, size, directory=False):
    length = 33 + len(name) + (len(name) + 1) % 2
    data = bytearray(length)
    data[0] = length
    struct.pack_into("<I", data, 2, extent)
    struct.pack_into("<I", data, 10, size)
    data[25] = 2 if directory else 0
    data[32] = len(name)
    data[33:33 + len(name)] = name
    return bytes(data)


def build_iso():
    size = unpack.SECTOR
    root = record(b"\0", 18, size, True) + record(b"\1", 18, size, True)
    root += record(b"DATA1.HDR;1", 20, 5) + record(b"SUB", 19, size, True)
    sub = record(b"\0", 19, size, True) + record(b"\1", 18, size, True) + record(b"FILE.TXT;1", 21, 4)
    descriptor = bytearray(size)
    descriptor[:6] = b"\x01CD001"
    entry = record(b"\0", 18, size, True)
    descriptor[156:156 + len(entry)] = entry
    sectors = [bytes(size)] * 16 + [bytes(descriptor), bytes(size), root, sub, b"hello", b"text"]
    return b"".join(sector.ljust(size, b"\0") for sector in sectors)


class IsoTest(unittest.TestCase):
    def test_lists_files_with_offset_and_size(self):
        files = unpack.iso_files(io.BytesIO(build_iso()))
        self.assertEqual(files, {"data1.hdr": (20 * 2048, 5), "sub/file.txt": (21 * 2048, 4)})

    def test_rejects_other_images(self):
        with self.assertRaisesRegex(unpack.UnpackError, "not an ISO 9660"):
            unpack.iso_files(io.BytesIO(bytes(40 * 2048)))

    def test_installer_files_only(self):
        names = ["data2.cab", "data1.hdr", "engine32.cab", "data1.cab", "sub/data3.cab"]
        self.assertEqual(unpack.installer_names(names), ["data1.cab", "data1.hdr", "data2.cab"])


class FolderTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        base = Path(temporary.name)
        self.source, self.output, self.config = base / "source", base / "output", base / "config"
        self.source.mkdir()
        self.config.mkdir()
        self.write_config("engine-a", {"exe_sha256": {"cd": digest(CD), "patched": digest(PATCHED)}})
        self.write_config("engine-b", {"exe_sha256": {"cd": digest(b"other"), "patched": digest(b"other patched")}})
        self.write_config("first", {"engine": "engine-a", "data_sha256": digest(DATA), "languages": ["en"]})
        (self.source / unpack.ARCHIVE).write_bytes(DATA)
        (self.source / unpack.EXE).write_bytes(CD)

    def write_config(self, name, data):
        (self.config / f"{name}.json").write_text(json.dumps(data), encoding="utf-8")

    def unpack(self, force=False):
        return unpack.unpack(self.source, self.output, self.config, force)

    def test_cd_form(self):
        result = self.unpack()
        self.assertEqual((result["game"], result["engine"], result["forms"]), ("first", "engine-a", ["cd"]))
        self.assertEqual((self.output / "first" / unpack.EXE).read_bytes(), CD)

    def test_patched_form_gets_its_own_name(self):
        (self.source / unpack.EXE).write_bytes(PATCHED)
        self.assertEqual(self.unpack()["forms"], ["patched"])
        self.assertTrue((self.output / "first" / unpack.PATCHED_EXE).exists())
        self.assertFalse((self.output / "first" / unpack.EXE).exists())

    def test_unknown_executable(self):
        (self.source / unpack.EXE).write_bytes(b"something else")
        with self.assertRaisesRegex(unpack.UnpackError, "unknown PXStudioEngine.exe"):
            self.unpack()
        self.assertEqual(list(self.output.iterdir()), [])

    def test_unknown_archive(self):
        (self.source / unpack.ARCHIVE).write_bytes(b"something else")
        with self.assertRaisesRegex(unpack.UnpackError, "unknown data.csa"):
            self.unpack()

    def test_archive_of_another_engine(self):
        (self.source / unpack.EXE).write_bytes(b"other")
        with self.assertRaisesRegex(unpack.UnpackError, "belongs to first"):
            self.unpack()

    def test_icon_from_the_title_file(self):
        (self.source / unpack.INIT).write_bytes(b"\r\nFirst Game\r\nFirst.ico\r\n")
        (self.source / "First.ico").write_bytes(b"icon")
        self.unpack()
        self.assertTrue((self.output / "first" / "First.ico").exists())

    def test_texts_stay_in_the_data_folder(self):
        (self.source / "Data").mkdir()
        (self.source / "Data" / unpack.TEXTS).write_bytes(b"texts")
        self.unpack()
        self.assertEqual((self.output / "first" / "Data" / unpack.TEXTS).read_bytes(), b"texts")

    def test_missing_languages_are_reported(self):
        self.assertEqual(self.unpack()["missing"], ["en"])

    def test_existing_game_is_kept_without_force(self):
        self.unpack()
        with self.assertRaisesRegex(unpack.UnpackError, "already exists"):
            self.unpack()
        self.assertEqual(self.unpack(force=True)["game"], "first")

    def test_empty_folder(self):
        (self.source / unpack.ARCHIVE).unlink()
        with self.assertRaisesRegex(unpack.UnpackError, "no ISO"):
            self.unpack()


class ConfigTest(unittest.TestCase):
    def test_every_game_has_an_engine_with_both_forms(self):
        engines, games = unpack.load_config(ROOT / "config")
        self.assertEqual(set(games), {"autumn", "winter", "spring", "summer"})
        for game in games.values():
            self.assertEqual(set(engines[game["engine"]]["exe_sha256"]), {"cd", "patched"})
            self.assertEqual(set(game["languages"]), set(unpack.LANGUAGE_GROUPS.values()))


if __name__ == "__main__":
    unittest.main()
