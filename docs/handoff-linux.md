# Handoff: Linux, then macOS

For the next session, on a computer with Linux. Written on 2026-12-27 on the Windows computer. Read `AGENTS.md` first, its rules hold here too. When a step is done, change this page, and delete it when the
port is finished.

## What the owner wants, in this order

1. The games on Linux, in a session of its own on that computer. The owner tries the package first and says what does not work
2. The games on macOS. Its processor may be ARM
3. Then the rest of the open issues, mods first

GitHub builds all systems in one matrix. If one fails, there is no nightly. So a push that breaks Windows, Linux or macOS is noticed at once. No official release yet.

## Where it stands

| Part | Windows | Linux and macOS |
|---|---|---|
| Launcher | runs | runs, tried by the owner on Linux |
| Recompiler | runs | reads and translates a disc, tried on Linux. The package brings its own Clang, see [packages](packages.md#linux-and-macos). GitHub compiles and loads a made-up program with it. The code of a game was compiled for Linux and macOS on Windows, without an error, but never loaded |
| Game | all four run as 64-bit programs | the same code compiles and links. It has never been started |
| Package | setup and ZIP | AppImage and one disk image for each processor, now with the game |

The program has 64 bits everywhere, and the layer between game and system is the same everywhere: read [that part of the development page](development.md#the-layer-between-game-and-system) before
anything else. On Windows it passes all tests with all four games. So a fault on Linux is most likely in what differs there:

| Part | File | What may go wrong |
|---|---|---|
| Functions of Windows for our own code | `runtime/host/elsewhere/system.c` | locks, clocks, texts |
| Loading the code | `runtime/code_host.c`, `recomp/compile.c` | `code.so` takes its names from the program (`-rdynamic`). Without them it does not load |
| Window | `runtime/host/window.c`, `runtime/mouse.c` | Wayland knows no position of a window and no pointer outside of it. `mouse_place` uses both, so try X11 first (`SDL_VIDEO_DRIVER=x11`) |
| Renderer | `runtime/render9*.c` | the same Vulkan as on Windows, but only tried with a card of NVIDIA |
| Files | `runtime/host/paths.c`, `hle_path.c` of pcrecomp | upper and lower case. The game's names go through a search that ignores it, files of our own such as `languages/` do not |
| Crash reports | `runtime/crash.c` | signals instead of the exceptions of Windows |
| Memory | `guest_mem.c` of pcrecomp | the block of 4 GB has to lie at `0x100000000000` |

macOS draws with Metal (`runtime/api.c`). `runtime/four.h` replaces the instructions for four numbers at once on ARM.

## Suggested order

1. Build it, start the launcher, read a disc and look at its log
2. Start one game from `gen/` with a script (`tools/play.py`) and get to the first picture
3. The first village, then sound, controllers, saving, all four games and both forms. The form from the CD wants a disc: `--disc FOLDER` shows a folder as one, and
   `paths.c` finds discs that the system has mounted
4. Wayland, high resolution screens, fullscreen
5. macOS

The tests `launcher`, `settings`, `texts`, `device`, `discord`, `prompts`, `game-fixes` and `tools` still use folders and functions of Windows and run only there.

## Set up the computer

Not in the repository, copy by hand from the Windows computer: `work/` (1.3 GB, the four discs) and `build/story/` (20 MB, saved games for tests). `orig/` and `gen/` are made again from `work/`.

```sh
git clone --recursive https://github.com/Saioloria/season-riders-recompiled.git
cd season-riders-recompiled
python3 -m venv .venv
.venv/bin/pip install -r requirements.txt
.venv/bin/python tools/unpack.py
.venv/bin/python tools/lift.py 2007-12
.venv/bin/python tools/build.py build --release
SEASON_RIDERS_HIDDEN=1 xvfb-run -a .venv/bin/python tools/play.py SCRIPT --release --load --saves build/story/firgrove
```

Needed: Python 3.11 or newer, Git, Clang, CMake 3.28, Ninja, the development packages that SDL3 asks for, see the job in
`.github/workflows/build.yml`, and a Vulkan driver. The headers of mingw-w64 are downloaded by CMake. Say what is missing
before installing it.

## Rules that look different on Linux

- Never open the game on the owner's screen and never play sound. A test run only starts with `SEASON_RIDERS_HIDDEN=1`, which says that it has a display of its own, such as `Xvfb`. Set
  `SDL_AUDIO_DRIVER=dummy` too
- The lint of the owner: no comments in code, documents in English, chat in German, one commit for each finished step, no line about a co-author
- Never commit discs, unpacked games, translated code, screenshots or saved games
- A nightly may hold our programs, but never translated code

## Known and open

- Tested on one Windows computer only, with a graphics card of NVIDIA. Real controllers and the sound have not been checked by a person
- `--verify` belongs to the 32-bit program for comparing and crashes there now and then ([#37](https://github.com/Saioloria/season-riders-recompiled/issues/37))
