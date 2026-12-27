import argparse
import concurrent.futures
import contextlib
import hashlib
import io
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

import toolkit

ROOT = Path(__file__).resolve().parent.parent
SECTOR = 2048
EXE = "PXStudioEngine.exe"
PATCHED_EXE = "PXStudioEngine.patched.exe"
ARCHIVE = "data.csa"
DIRECT3D = "d3dx9_28.dll"
DIRECT3D_CABINET = "directx/dec20052.cab"
INIT = "init.txt"
TEXTS = "Word.pxw"
HELP = "Help.mht"
DEFAULT_LANGUAGE = "en"
LANGUAGE_GROUPS = {
    "DataEnglish": "en",
    "DataGerman": "de",
    "DataSwedish": "sv",
    "DataNorwegian": "no",
    "DataFinnish": "fi",
    "DataCzech": "cs",
    "DataHungarian": "hu",
}


class UnpackError(Exception):
    pass


def sha256(path):
    with open(path, "rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def load_config(folder):
    engines = {}
    games = {}
    for path in sorted(Path(folder).glob("*.json")):
        data = json.loads(path.read_text(encoding="utf-8"))
        (engines if path.stem.startswith("engine-") else games)[path.stem] = data
    return engines, games


def identify_exe(digest, engines):
    for name, engine in engines.items():
        for form, known in engine["exe_sha256"].items():
            if known == digest:
                return name, form
    raise UnpackError(f"unknown {EXE} (sha256 {digest}). Only the known CD and patched forms are supported")


def identify_game(digest, engine, games):
    for name, game in games.items():
        if game["data_sha256"] == digest:
            if game["engine"] != engine:
                raise UnpackError(f"{ARCHIVE} belongs to {name}, but {EXE} is {engine} instead of {game['engine']}")
            return name
    raise UnpackError(f"unknown {ARCHIVE} (sha256 {digest})")


def iso_files(f):
    f.seek(16 * SECTOR)
    descriptor = f.read(SECTOR)
    if len(descriptor) < SECTOR or descriptor[:6] != b"\x01CD001":
        raise UnpackError("the image is not an ISO 9660 image with 2048-byte sectors")
    files = {}
    pending = [(struct.unpack_from("<I", descriptor, 158)[0], struct.unpack_from("<I", descriptor, 166)[0], "")]
    seen = set()
    while pending:
        extent, size, prefix = pending.pop()
        if extent in seen:
            continue
        seen.add(extent)
        f.seek(extent * SECTOR)
        data = f.read(size)
        pos = 0
        while pos < len(data):
            length = data[pos]
            if length == 0:
                pos = (pos // SECTOR + 1) * SECTOR
                continue
            start, count = struct.unpack_from("<I", data, pos + 2)[0], struct.unpack_from("<I", data, pos + 10)[0]
            flags = data[pos + 25]
            name = data[pos + 33:pos + 33 + data[pos + 32]]
            pos += length
            if name in (b"\0", b"\1"):
                continue
            path = prefix + name.decode("latin-1").split(";")[0].rstrip(".").lower()
            if flags & 2:
                pending.append((start, count, path + "/"))
            else:
                files[path] = (start * SECTOR, count)
    return files


def installer_names(names):
    return sorted(n for n in names if n == "data1.hdr" or re.fullmatch(r"data\d+\.cab", n))


def copy_installer_from_iso(image, target):
    with open(image, "rb") as f:
        files = iso_files(f)
        names = installer_names(files)
        if "data1.hdr" not in names:
            raise UnpackError(f"no installer (data1.hdr) in {image.name}")
        for name in names:
            offset, size = files[name]
            f.seek(offset)
            with open(target / name, "wb") as out:
                while size:
                    block = f.read(min(size, 1 << 20))
                    if not block:
                        raise UnpackError(f"{image.name} ends in the middle of {name}")
                    out.write(block)
                    size -= len(block)
    return target


def copy_direct3d(image, target):
    with open(image, "rb") as file:
        offset, size = iso_files(file).get(DIRECT3D_CABINET, (0, 0))
        file.seek(offset)
        data = file.read(size)
    extract_direct3d(data, target)


def extract_direct3d(data, target):
    expand = Path(os.environ.get("SystemRoot", "C:/Windows")) / "System32" / "expand.exe"
    if not data or not expand.exists():
        return
    with tempfile.TemporaryDirectory(dir=target) as name:
        cabinet = Path(name) / "direct3d.cab"
        cabinet.write_bytes(data)
        subprocess.run([str(expand), str(cabinet), f"-F:{DIRECT3D}", name], capture_output=True, creationflags=subprocess.CREATE_NO_WINDOW)
        if (Path(name) / DIRECT3D).is_file():
            os.replace(Path(name) / DIRECT3D, target / DIRECT3D)


def open_cabinet(folder):
    sys.path.insert(0, str(toolkit.folder() / "tools" / "assets"))
    from isextract import ISCabinet
    sys.path.pop(0)
    entries = {p.name.lower(): p for p in Path(folder).iterdir()}
    if "data1.cab" not in entries:
        raise UnpackError(f"data1.cab is missing next to data1.hdr in {folder}")
    with contextlib.redirect_stdout(io.StringIO()):
        return ISCabinet(str(entries["data1.hdr"]), str(entries["data1.cab"]))


def cabinet_groups(cabinet):
    data = cabinet.hdr_data
    base = cabinet.common.cab_descriptor_offset
    range_offset = 0x4C if cabinet.major_version <= 5 else 0x16
    groups = {}
    for offset in cabinet.cab_desc.file_group_offsets:
        if offset:
            name_offset, group_offset = struct.unpack_from("<II", data, base + offset)
            end = data.index(b"\0", base + name_offset)
            name = data[base + name_offset:end].decode("latin-1")
            groups[name] = struct.unpack_from("<II", data, base + group_offset + range_offset)
    return groups


def extract_cabinet_file(cabinet, index, target):
    entry = cabinet.files[index]
    if not entry.is_compressed or entry.is_split or entry.is_invalid:
        raise UnpackError(f"{entry.name} is stored in a way that is not supported yet")
    target.parent.mkdir(parents=True, exist_ok=True)
    messages = io.StringIO()
    with open(cabinet.volume_for(index), "rb") as volume, contextlib.redirect_stdout(messages):
        cabinet._extract_compressed(volume, entry, str(target))
    if messages.getvalue().strip():
        raise UnpackError(messages.getvalue().strip())


def icon_name(folder):
    lines = (folder / INIT).read_text(encoding="latin-1").splitlines()
    return next((line.strip() for line in lines if line.strip().lower().endswith(".ico")), "")


def unpack_installer(folder, target):
    cabinet = open_cabinet(folder)
    groups = cabinet_groups(cabinet)
    for name in (EXE, ARCHIVE, INIT):
        found = [i for i, entry in enumerate(cabinet.files) if entry.name.lower() == name.lower()]
        if len(found) != 1:
            raise UnpackError(f"expected {name} once in the installer, found it {len(found)} times")
        extract_cabinet_file(cabinet, found[0], target / name)
    for index, entry in enumerate(cabinet.files):
        if entry.name.lower() == icon_name(target).lower():
            extract_cabinet_file(cabinet, index, target / entry.name)
    for group, language in LANGUAGE_GROUPS.items():
        if group not in groups:
            continue
        first, last = groups[group]
        for index in range(first, last + 1):
            name = cabinet.files[index].name
            if name.lower() in (TEXTS.lower(), HELP.lower()):
                extract_cabinet_file(cabinet, index, target / "languages" / language / name)
    for name in (TEXTS, HELP):
        default = target / "languages" / DEFAULT_LANGUAGE / name
        if default.exists():
            (target / "Data").mkdir(exist_ok=True)
            shutil.copyfile(default, target / "Data" / name)


def find_file(folder, name):
    return next((p for p in sorted(folder.rglob("*")) if p.is_file() and p.name.lower() == name.lower()), None)


def unpack_folder(folder, target, temporary):
    image = next((p for p in sorted(folder.rglob("*")) if p.is_file() and p.suffix.lower() == ".iso"), None)
    header = find_file(folder, "data1.hdr")
    archive = find_file(folder, ARCHIVE)
    if image:
        installer = temporary / "installer"
        installer.mkdir()
        unpack_installer(copy_installer_from_iso(image, installer), target)
        copy_direct3d(image, target)
    elif header:
        unpack_installer(header.parent, target)
        cabinet = find_file(folder, Path(DIRECT3D_CABINET).name)
        extract_direct3d(cabinet.read_bytes() if cabinet else b"", target)
    elif archive:
        icon = icon_name(archive.parent) if (archive.parent / INIT).is_file() else ""
        for name in filter(None, (ARCHIVE, INIT, icon, f"Data/{TEXTS}", f"Data/{HELP}")):
            source = archive.parent / name
            if source.is_file():
                (target / name).parent.mkdir(exist_ok=True)
                shutil.copyfile(source, target / name)
    else:
        raise UnpackError("no ISO, no installer (data1.hdr) and no data.csa found")
    return find_file(folder, EXE)


def unpack_zip(path, target, temporary):
    content = temporary / "zip"
    content.mkdir()
    with zipfile.ZipFile(path) as archive:
        for entry in archive.infolist():
            name = Path(entry.filename).name
            if not entry.is_dir() and (name.lower().endswith(".iso") or name.lower() == EXE.lower()):
                with archive.open(entry) as source, open(content / name, "wb") as out:
                    shutil.copyfileobj(source, out, 1 << 20)
    return unpack_folder(content, target, temporary)


def place_loose_exe(loose, target, engines):
    if not loose:
        return
    engine, form = identify_exe(sha256(loose), engines)
    destination = target / (PATCHED_EXE if form == "patched" else EXE)
    if not destination.exists():
        shutil.copyfile(loose, destination)


def check_game(folder, engines, games):
    forms = {}
    for name, expected in ((EXE, "cd"), (PATCHED_EXE, "patched")):
        if (folder / name).exists():
            engine, form = identify_exe(sha256(folder / name), engines)
            if form != expected:
                raise UnpackError(f"{name} is the {form} form")
            forms[form] = engine
    if not forms:
        raise UnpackError(f"no {EXE} found")
    if len(set(forms.values())) != 1:
        raise UnpackError(f"the executables belong to different engine builds: {forms}")
    engine = next(iter(forms.values()))
    game = identify_game(sha256(folder / ARCHIVE), engine, games)
    languages = sorted(p.parent.name for p in folder.glob(f"languages/*/{TEXTS}"))
    missing = sorted(set(games[game]["languages"]) - set(languages))
    return {"game": game, "engine": engine, "forms": sorted(forms), "languages": languages, "missing": missing}


def unpack(source, output, config, force=False):
    source = Path(source)
    output = Path(output)
    engines, games = load_config(config)
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".unpack-", dir=output) as name:
        temporary = Path(name)
        target = temporary / "game"
        target.mkdir()
        if source.is_dir():
            loose = unpack_folder(source, target, temporary)
        elif source.suffix.lower() == ".zip":
            loose = unpack_zip(source, target, temporary)
        elif source.suffix.lower() == ".iso":
            installer = temporary / "installer"
            installer.mkdir()
            unpack_installer(copy_installer_from_iso(source, installer), target)
            copy_direct3d(source, target)
            loose = next((p for p in source.parent.iterdir() if p.name.lower() == EXE.lower()), None)
        else:
            raise UnpackError("expected a ZIP, an ISO, a CD drive or a folder")
        place_loose_exe(loose, target, engines)
        result = check_game(target, engines, games)
        destination = output / result["game"]
        if destination.exists():
            if not force:
                raise UnpackError(f"{destination} already exists, use --force to replace it")
            shutil.rmtree(destination)
        os.replace(target, destination)
    return result


def describe(result):
    text = f"{result['game']}: {result['engine']}, forms {', '.join(result['forms'])}, " \
           f"languages {', '.join(result['languages']) or 'none'}"
    if result["missing"]:
        text += f", missing {', '.join(result['missing'])}"
    return text


def is_game_copy(path):
    if path.suffix.lower() == ".zip":
        with zipfile.ZipFile(path) as archive:
            return any(name.lower().endswith(".iso") for name in archive.namelist())
    return path.is_dir() or path.suffix.lower() == ".iso"


def run(label_and_call):
    label, call, arguments = label_and_call
    try:
        return True, "ok     " + describe(call(*arguments))
    except (UnpackError, OSError, zipfile.BadZipFile) as error:
        return False, f"failed {label}: {error}"


def main():
    parser = argparse.ArgumentParser(description="Unpack your own copies of the games into orig/ and check them.")
    parser.add_argument("sources", nargs="*", type=Path, help="ZIP, ISO, CD drive or folder (default: all in work/)")
    parser.add_argument("--output", type=Path, default=ROOT / "orig")
    parser.add_argument("--config", type=Path, default=ROOT / "config")
    parser.add_argument("--force", action="store_true", help="replace games that are already unpacked")
    parser.add_argument("--check", action="store_true", help="only check the games that are already unpacked")
    arguments = parser.parse_args()
    if arguments.check:
        engines, games = load_config(arguments.config)
        folders = [arguments.output / game for game in games if (arguments.output / game).is_dir()]
        jobs = [(folder.name, check_game, (folder, engines, games)) for folder in folders]
    else:
        work = ROOT / "work"
        sources = arguments.sources or (sorted(p for p in work.iterdir() if is_game_copy(p)) if work.is_dir() else [])
        jobs = [(source.name or str(source), unpack, (source, arguments.output, arguments.config, arguments.force))
                for source in sources]
    if not jobs:
        print("nothing found, put your own copies into work/")
        return 1
    with concurrent.futures.ProcessPoolExecutor(max_workers=min(4, len(jobs))) as pool:
        results = list(pool.map(run, jobs))
    for _, message in results:
        print(message)
    return 0 if all(ok for ok, _ in results) else 1


if __name__ == "__main__":
    sys.exit(main())
