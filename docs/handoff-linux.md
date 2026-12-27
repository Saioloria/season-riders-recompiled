# Handoff: Linux, then macOS

Written on 2026-12-27, changed on the same day after the first session on Linux. Read `AGENTS.md` first, its rules hold here too. When a step is done, change this page, and delete it when the
port is finished.

## What the owner wants, in this order

1. The games on Linux. The first session is done, see below. Now the owner plays there and says what does not work
2. The games on macOS. Its processor may be ARM
3. Then the rest of the open issues, mods first

GitHub builds all systems in one matrix. If one fails, there is no nightly. So a push that breaks Windows, Linux or macOS is noticed at once. No official release yet.

## Where it stands

| Part | Windows | Linux and macOS |
|---|---|---|
| Launcher | runs | runs on Linux, with X11 and Wayland |
| Recompiler | runs | runs on Linux, with the Clang of the [package](packages.md#linux-and-macos) and with an installed `gcc`. For macOS GitHub compiles and loads a made-up program with it |
| Game | all four run as 64-bit programs | all four run on Linux. On macOS it has never been started |
| Package | setup and ZIP | AppImage and one disk image for each processor, with everything a player needs |

The program has 64 bits everywhere, and the layer between game and system is the same everywhere: read [that part of the development page](development.md#the-layer-between-game-and-system) before
anything else. A fault on one system only is most likely in what differs there:

| Part | File | What may go wrong |
|---|---|---|
| Functions of Windows for our own code | `runtime/host/elsewhere/system.c` | locks, clocks, texts |
| Loading the code | `runtime/code_host.c`, `recomp/compile.c` | `code.so` takes its names from the program. `runtime/code_names.def` lists them, without them it does not load |
| Window | `runtime/host/window.c`, `runtime/mouse.c` | a window of Wayland appears with its first picture, and the game draws only when it has the focus. So `render9_window` shows a black one at once. Wayland knows no position of a window, and the pointer cannot be moved freely, so the camera turns with SDL's relative mode |
| Large screens | `density()` in `window.c`, `scale_of_picture()` in `mouse.c` | SDL counts in points, the game in pixels |
| Renderer | `runtime/render9*.c` | the same Vulkan as on Windows. Tried with a card of NVIDIA only |
| Files | `runtime/host/paths.c`, `hle_path.c` of pcrecomp | upper and lower case. The game's names go through a search that ignores it, files of our own such as `languages/` do not |
| Crash reports | `runtime/crash.c` | signals instead of the exceptions of Windows |
| Memory | `guest_mem.c` of pcrecomp | the block of 4 GB has to lie at `0x100000000000` |

macOS draws with Metal (`runtime/api.c`). `runtime/four.h` replaces the instructions for four numbers at once on ARM.

## Tried on Linux

On Bazzite 45 with KDE and a GeForce GTX 1060, in hidden runs, so nobody has heard or played it yet:

| What | Result |
|---|---|
| All four games, patched form | main menu, new game, first steps in the world |
| All four games, form from the CD | `make smoke` with and without a disc, up to the main menu |
| Riding, saving, loading, wheel menu, simulated controller | Autumn |
| Real mouse and keyboard, on X11 and on Wayland at 100 and 150 percent, there also in fullscreen | Autumn: pointer, camera, riding |
| `make check` in the container | 40 functions of Autumn, no difference |
| AppImage | launcher on X11 and Wayland. It read Winter in an empty Ubuntu without a compiler, and that game runs |

## Suggested order

1. The owner plays: sound, real controllers, fullscreen, several screens
2. Quests, races and trading on Linux with `tests/scripts/finish-game.txt`, and the saved games of `tools/story.py`
3. A graphics card of AMD or Intel
4. macOS

The tests `launcher`, `settings`, `texts`, `device`, `discord`, `prompts`, `game-fixes` and `tools` still use folders and functions of Windows and run only there.

## Set up the computer

Not in the repository, copy by hand from the Windows computer: `work/` (1.3 GB, the four discs) and `build/story/` (20 MB, saved games for tests). `orig/` and `gen/` are made again from `work/`.

```sh
git clone --recursive https://github.com/Saioloria/season-riders-recompiled.git
cd season-riders-recompiled
make setup
make unpack
make lift
make build RELEASE=1
make smoke RELEASE=1
```

What it needs, and how a system that cannot be changed builds in a container, is in [Development](development.md#on-linux). The hidden displays for test runs are [there](development.md#test-runs) too.

## Rules that look different on Linux

- Never open the game on the owner's screen and never play sound. `tools/play.py` and `tools/smoke.py` make a hidden display by themselves. A test run without them only starts
  with `SEASON_RIDERS_HIDDEN=1`, which says that it has a display of its own. Set `SDL_AUDIO_DRIVER=dummy` too
- The lint of the owner: no comments in code, documents in English, chat in German, one commit for each finished step, no line about a co-author
- Never commit discs, unpacked games, translated code, screenshots or saved games
- A nightly may hold our programs, but never translated code

## Known and open

- Tested on one computer with Windows and one with Linux, both with a graphics card of NVIDIA. Real controllers and the sound have not been checked by a person
- The log of Linux often says `free of a block this heap did not hand out`, mostly when the game ends. Nothing follows from it so far, and nobody has looked whether Windows says it too
- `--verify` belongs to the 32-bit program for comparing and crashes there now and then ([#37](https://github.com/Saioloria/season-riders-recompiled/issues/37))
