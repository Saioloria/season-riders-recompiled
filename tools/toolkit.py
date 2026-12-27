import hashlib
import io
import os
import shutil
import subprocess
import sys
import tarfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SUBMODULE = ROOT / "pcrecomp"
PATCHES = ROOT / "patches" / "pcrecomp"
COPY = ROOT / "build" / "pcrecomp"
STAMP = "patched.key"


def git(*arguments, folder=ROOT, **options):
    environment = {**os.environ, "GIT_CEILING_DIRECTORIES": str(Path(folder).parent)}
    return subprocess.run(["git", *map(str, arguments)], cwd=folder, env=environment, text=True, capture_output=True,
                          **options)


def current_key(patches):
    commit = git("rev-parse", "HEAD", folder=SUBMODULE, check=True).stdout.strip()
    digest = hashlib.sha256(commit.encode())
    for patch in patches:
        digest.update(patch.name.encode() + patch.read_bytes().replace(b"\r\n", b"\n"))
    return digest.hexdigest()


def is_packaged():
    return (SUBMODULE / STAMP).exists()


def folder():
    if is_packaged():
        return SUBMODULE
    if not (SUBMODULE / "tools").is_dir():
        sys.exit("pcrecomp is missing, run: git submodule update --init")
    changes = git("status", "--porcelain", folder=SUBMODULE, check=True).stdout
    if changes:
        sys.exit(f"pcrecomp has changes of its own, move them to patches/pcrecomp/:\n{changes}")
    patches = sorted(PATCHES.glob("*.patch"))
    key = current_key(patches)
    stamp = COPY / STAMP
    if stamp.exists() and stamp.read_text() == key:
        return COPY
    fresh = COPY.with_name(f"pcrecomp-{os.getpid()}")
    shutil.rmtree(fresh, ignore_errors=True)
    fresh.mkdir(parents=True)
    archive = subprocess.run(["git", "-c", "core.autocrlf=false", "-c", "core.eol=lf", "archive", "HEAD"],
                             cwd=SUBMODULE, capture_output=True, check=True).stdout
    with tarfile.open(fileobj=io.BytesIO(archive)) as files:
        files.extractall(fresh, filter="data")
    for patch in patches:
        result = git("apply", "--whitespace=nowarn", "--ignore-whitespace", patch, folder=fresh)
        if result.returncode:
            shutil.rmtree(fresh)
            sys.exit(f"{patch.name} does not apply:\n{result.stderr}")
    (fresh / STAMP).write_text(key)
    if COPY.exists():
        shutil.rmtree(COPY)
    fresh.rename(COPY)
    return COPY


if __name__ == "__main__":
    print(folder())
