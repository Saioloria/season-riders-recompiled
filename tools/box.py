"""Run a command in a container that holds everything for building, on a Linux where nothing can or should be installed.

python tools/box.py                    opens a shell in the project folder
python tools/box.py COMMAND ...        runs this command there

Fedora Silverblue, Bazzite, SteamOS and others keep their system read-only. Podman comes with most of them, Docker works too. tools/build.py uses the box by itself
when a tool is missing, or always with --box. Programs built in the box are started outside of it, where the graphics card is.
"""
import argparse
import hashlib
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RECIPE = ROOT / "tools" / "box" / "Containerfile"
CONTENT = (RECIPE, ROOT / "tools" / "box" / "packages.txt", ROOT / "requirements.txt")
NAME = "season-riders-box"
TOOLS = ("cmake", "ninja", "clang")
INSIDE = "SEASON_RIDERS_BOX"


def missing_tools():
    return [name for name in TOOLS if not shutil.which(name)] if sys.platform == "linux" else []


def find_engine():
    return next(filter(None, map(shutil.which, ("podman", "docker"))), None)


def is_podman(engine):
    return Path(engine).name == "podman"


def image():
    digest = hashlib.sha256()
    for path in CONTENT:
        digest.update(path.read_bytes().replace(b"\r\n", b"\n"))
    return f"{NAME}:{digest.hexdigest()[:12]}"


def prepare(engine):
    name = image()
    if subprocess.run([engine, "image", "inspect", name], capture_output=True).returncode:
        print(f"making the box {name}, once, about 2 GB", flush=True)
        if subprocess.run([engine, "build", "--tag", name, "--file", str(RECIPE), str(ROOT)]).returncode:
            sys.exit("the box could not be made, see above")
    return name


def prefix(interactive=False):
    engine = find_engine()
    if not engine:
        sys.exit("neither Podman nor Docker is installed. One of them, or the packages in docs/development.md, is needed to build")
    user = ["--userns=keep-id"] if is_podman(engine) else ["--user", f"{os.getuid()}:{os.getgid()}"]
    return [engine, "run", "--rm", *user, "--security-opt", "label=disable", "--volume", f"{ROOT}:{ROOT}", "--workdir", str(ROOT), "--env", "HOME=/tmp", "--env", f"{INSIDE}=1",
            "--env", "SDL_VIDEO_DRIVER=dummy", "--env", "SDL_AUDIO_DRIVER=dummy", *(["--interactive", "--tty"] if interactive else []), prepare(engine)]


def is_wanted(asked):
    if os.environ.get(INSIDE) or sys.platform != "linux":
        return False
    missing = missing_tools()
    if missing and not asked:
        print(f"{', '.join(missing)} not found, building in a container", flush=True)
    return asked or bool(missing)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", nargs=argparse.REMAINDER)
    command = parser.parse_args().command
    if sys.platform != "linux":
        sys.exit("the box is for Linux")
    return subprocess.run([*prefix(sys.stdin.isatty()), *(command or ["bash"])]).returncode


if __name__ == "__main__":
    sys.exit(main())
