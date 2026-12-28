"""Give a test run a display of its own, so that nothing appears on the desktop of the player.

On Windows the game does that itself with a hidden desktop, on macOS with a hidden window. On Linux this starts a display server without a screen around the game:

gamescope   X11 on the real graphics card, the usual one
kwin        Wayland on the real graphics card, with the window manager of KDE
xvfb        X11 without a graphics card, Vulkan needs lavapipe there
"""
import os
import shlex
import shutil
import signal
import subprocess
import sys
import tempfile
from pathlib import Path

HIDDEN = "SEASON_RIDERS_HIDDEN"
SCREENS = {"gamescope": "gamescope", "kwin": "kwin_wayland", "xvfb": "xvfb-run"}
OUTER = ("DISPLAY", "WAYLAND_DISPLAY", "XAUTHORITY")
DEFAULT_SIZE = (1920, 1080)
PRIVATE_BUS = """<busconfig><type>session</type><listen>unix:tmpdir=/tmp</listen><auth>EXTERNAL</auth><policy context="default">
<allow send_destination="*" eavesdrop="true"/><allow eavesdrop="true"/><allow own="*"/></policy></busconfig>
"""
OUTPUT = "output.Virtual-0.scale"
SYSTEM_PYTHON = "/usr/bin/python3"
KEEP_CODE = 'code=$1; shift; "$@"; echo $? > "$code"'


def choose(wanted=None):
    names = [wanted] if wanted else ["gamescope", "xvfb"]
    found = next((name for name in names if shutil.which(SCREENS[name])), None)
    if not found:
        sys.exit(f"a test run needs a display of its own, install {' or '.join(SCREENS[name] for name in names)}")
    return found


def around(name, size, rate, folder):
    width, height = map(str, size)
    if name == "gamescope":
        return ["gamescope", "--backend", "headless", "-W", width, "-H", height, "-w", width, "-h", height, "-r", str(rate), "--"]
    if name == "kwin":
        return ["dbus-run-session", "--config-file", str(folder / "bus.conf"), "kwin_wayland", "--virtual", "--no-lockscreen", "--no-global-shortcuts", "--width", width, "--height", height, "--socket", f"season-riders-{os.getpid()}-{folder.name}",
                "--exit-with-session"]
    return ["xvfb-run", "--auto-servernum", "--server-args", f"-screen 0 {width}x{height}x24"]


def without_sdl(environment):
    return {name: value for name, value in environment.items() if not name.startswith("SDL_")}


def run_group(command, timeout, environment):
    with subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env=environment, start_new_session=True) as process:
        try:
            return process.wait(timeout)
        except subprocess.TimeoutExpired:
            os.killpg(process.pid, signal.SIGKILL)
            raise


def helper(name, value, complaints):
    return "NO_AT_BRIDGE=1 " + shlex.join([SYSTEM_PYTHON, str(Path(__file__).with_name(name)), str(value)]) + f" 2>> {shlex.quote(str(complaints))} &"


def desktop_script(inner, scale, hand, panel, complaints):
    lines = ["#!/bin/sh"]
    if scale:
        lines.append(f"kscreen-doctor {OUTPUT}.{scale} >/dev/null 2>&1; sleep 0.5")
    if panel:
        lines += [helper("panel.py", panel, complaints), "sleep 1.5"]
    if hand:
        lines.append(helper("hand.py", hand, complaints))
    return "\n".join([*lines, "exec " + shlex.join(inner)]) + "\n"


def run(command, timeout, wanted=None, size=None, rate=60, scale=None, hand=None, panel=None):
    """The exit code of the command. Raises subprocess.TimeoutExpired."""
    command, environment = [str(part) for part in command], without_sdl(os.environ)
    if os.name == "nt":
        return subprocess.run(command, capture_output=True, timeout=timeout, env=environment).returncode
    environment["SDL_AUDIO_DRIVER"] = "dummy"
    if (environment.get(HIDDEN) or sys.platform == "darwin") and not wanted:
        return subprocess.run(command, capture_output=True, timeout=timeout, env=environment).returncode
    if sys.platform != "linux":
        sys.exit(f"there is no hidden display for a test run on this system, see {HIDDEN} in docs/development.md")
    name = choose(wanted)
    if (scale or hand or panel) and name != "kwin":
        sys.exit("a scale, a hand and a panel need --screen kwin")
    environment = {key: value for key, value in environment.items() if key not in OUTER}
    environment |= {HIDDEN: name, "SDL_VIDEO_DRIVER": "wayland" if name == "kwin" else "x11"}
    with tempfile.TemporaryDirectory(prefix="screen-") as temporary:
        folder = Path(temporary)
        code = folder / "code"
        inner = ["sh", "-c", KEEP_CODE, "sh", str(code), *command]
        if name == "kwin":
            script = folder / "start.sh"
            script.write_text(desktop_script(inner, scale, hand, panel, folder / "complaints"))
            script.chmod(0o755)
            inner = [str(script)]
            environment |= {f"XDG_{kind}_HOME": str(folder / kind.lower()) for kind in ("CONFIG", "CACHE", "STATE")}
            environment["XDG_RUNTIME_DIR"] = str(folder / "runtime")
            (folder / "runtime").mkdir(mode=0o700)
            (folder / "bus.conf").write_text(PRIVATE_BUS)
        run_group([*around(name, size or DEFAULT_SIZE, rate, folder), *inner], timeout, environment)
        complaints = folder / "complaints"
        if complaints.exists() and (text := complaints.read_text()):
            print(text, file=sys.stderr)
            return 1
        return int(code.read_text()) if code.exists() else 1
