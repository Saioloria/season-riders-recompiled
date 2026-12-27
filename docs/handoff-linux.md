# Handoff: Linux, then macOS

For the next session, on a computer with Linux. Written on 2026-12-27 on the Windows computer. Read `AGENTS.md` first, its rules hold here too. When a step
is done, change this page, and delete it when the port is finished.

## What the owner wants, in this order

1. The port to Linux, in a session of its own on the computer with Linux. The owner tries the package there first and says what does not work
2. The port to macOS. The nightly makes a package for it meanwhile, so the Mac can be tried while the work on Linux goes on. It may have an ARM processor
3. Then the rest of the open issues, mods first

The repository is public, and the nightly for Windows must never wait for the other two. No official release yet.

## Where it stands

| Part | Windows | Linux and macOS |
|---|---|---|
| Recompiler `recomp/` | runs | compiles as 64-bit, reads and translates a disc. `code.dll` is not built there |
| Launcher | runs | compiles. It reads discs and then says that the game cannot be played yet |
| Game | runs | not begun, see below |
| Package | setup and ZIP | AppImage and disk image, made by `tools/package_elsewhere.py`. The app is not signed by Apple, so a Mac asks before it opens it |

`cmake/Elsewhere.cmake` builds what works off Windows. `.github/workflows/build.yml` has the jobs `linux` and `macos`, and `nightly-more` adds their packages to the nightly when they succeed. Both jobs
start the launcher for some seconds and keep its pictures and its log as "look linux" and "look macos".

What a part takes from the system stands in one place: `launcher/platform.h` with `platform_windows.c` and `platform_posix.c`, and `runtime/system.h` with the few names of Windows that our C code uses.
`launcher/alone.c` answers for the parts of the runtime that need the game.

## What is where

- The translator makes C. That C is the same for every processor, so the translator does not have to change for ARM. What changes is the layer below it:
  window, graphics, sound, files, threads.
- On Windows that layer is `native32` of pcrecomp, which calls the real Windows. On Linux and macOS it is `win32hle` of pcrecomp, which answers the calls
  itself with POSIX and SDL3. Read `build/pcrecomp/runtime/win32hle/README.md` after the first run of `tools/toolkit.py`.
- `runtime/` is our own code around the game. `code_host.c` and `code_part.c` load translated code as a library, see
  [development](development.md#the-program-for-players).

## What is ready

- All four games run on Windows. The translated code also compiles with Clang without an error and calculates like the original.
- `runtime/shaders/` and `runtime/scene_shaders.h`: one pair of shaders of our own for everything the games draw, compiled for Vulkan, Metal and Direct3D 12.
- [What the games ask of Direct3D 9](game-notes/graphics.md). It is little.

## What is missing

### Windows functions

The three executables import 149 functions. These have no answer in `win32hle`. The list comes from comparing names, so a function that is there may still do too
little.

| Library | Missing |
|---|---|
| `kernel32` | `GetDateFormatW`, `GetTimeFormatW`, `TerminateThread` |
| `user32` | `IsIconic` |
| `comdlg32` | `GetOpenFileNameA`, `GetSaveFileNameA` |
| `shell32` | `SHGetSpecialFolderPathA` |
| `d3d9` | `Direct3DCreate9` |
| `d3dx9_28` | all 15: `D3DXAssembleShader`, `ComputeBoundingBox`, `CreateEffect`, `CreateEffectFromFileA`, `CreateRenderToSurface`, `CreateTexture`, `CreateTextureFromFileExA`, `CreateTextureFromFileInMemoryEx`, `IntersectTri`, `MatrixInverse`, `MatrixMultiply`, `MatrixReflect`, `MatrixTranspose`, `SaveTextureToFileA`, `SaveTextureToFileInMemory` |

`DirectInput8Create` and `DirectSoundCreate8` are answered by our own `input.c` and `sound_device.c` on Windows. They already use SDL3 inside, so take ours, not
those of `win32hle`.

### The renderer

[It is there](graphics.md#our-own-renderer) and draws all four games on Windows. What it still takes from Windows:

- the interfaces come from `d3d9.h`. Another system needs a small header of our own with the same structures and numbers
- the game calls them as `stdcall` through tables of functions. A 64-bit host needs a layer that turns the guest's arguments into calls of these functions
- `CRITICAL_SECTION`, `Interlocked...`, `HWND` and the modes of the screen, all of which SDL has too
- the 15 functions of D3DX from the list above, which come from Microsoft's library on Windows

### Our own code that still needs Windows

- `runtime/`: these include Windows headers directly: `api`, `code_host`, `controls`, `direct3d`, `display`, `engine`, `focus`, `font_pictures`, `game_fixes`, `graphics`, `hash`,
  `hook_animate`, `hook_controls`, `hud`, `imports`, `input`, `interact`, `letters`, `log`, `main`, `menu_extras`, `notice`, `original`, `pace`, `pages`, `pointer`, `profile`, `quality`, `reshade`, `saving`,
  `settings_menu`, `sound`, `sound_device`, `start`, `steady_heap`, `test_run`, `view`, `vtable`, `wheel`. Many only want `GetTickCount`, `min` or `MAX_PATH`, others get them through our headers
- Not needed off Windows: `api`, `reshade`, `steady_heap`, `original` (`--verify` runs the machine code of the original), `trace9`, and `profile` in its present form
- `setup/`: `main`, `system_windows`. Only Windows needs it
- `recomp/` and `launcher/` are portable. Taking `d3dx9_28.dll` from the disc is only for Windows
- `tools/`: `.exe` in the names of `build.py`, `play.py`, `match.py`, `package.py`. `lift.py`, `toolkit.py`, `smoke.py`, `story.py` have nothing of Windows in them. None of them has been
  run on Linux
- `CMakeLists.txt` is for Windows, `cmake/Elsewhere.cmake` for the others. It has no target for the game yet

## Suggested order

1. Read a disc with the launcher and look at its log. Then compile the generated C with Clang or GCC
2. A **32-bit** program first (`-m32`, `RECOMP_FLAT_MEMORY`). There an address of the game is an address of the program, as on Windows, so the pointers in `runtime/` stay
   right. Get to the first log lines, then to a window
3. The renderer on Linux, until the main menu is there, then the first village
4. Sound, controllers, saving, all four games
5. A **64-bit** program with the game's memory as one block (`RECOMP_MEM_BASE`). Every `(uintptr_t)MEM32(...)` in `runtime/` has to go through `ADDR` for that. macOS runs only 64-bit
   programs and ARM needs it too, so this step is the Mac port, made and tested on Linux
6. A compiler for the package, as [on Windows](packages.md#the-small-clang), and the game in both packages

## Set up the computer

Not in the repository, copy by hand from the Windows computer: `work/` (1.3 GB, the four discs) and `build/story/` (20 MB, saved games for tests). `orig/` and `gen/` are made
again from `work/`.

```sh
git clone --recursive https://github.com/Saioloria/season-riders-recompiled.git
cd season-riders-recompiled
python3 -m venv .venv
.venv/bin/pip install -r requirements.txt
.venv/bin/python tools/unpack.py
.venv/bin/python tools/lift.py 2007-12
```

Needed besides Python 3.11 or newer: Git, Clang or GCC with 32-bit support, CMake 3.28, Ninja, the development packages that SDL3 asks for, 32-bit Vulkan drivers for
step 2, and `glslc` and `spirv-cross` to change a shader. `tools/shaders.py` also wants `fxc` of the Windows SDK. Without it leave the Direct3D 12 part as it is and make it again
on Windows. Say what is missing before installing it.

## Rules that look different on Linux

- Never open the game on the owner's screen and never play sound. Test runs go to a display of their own, such as `Xvfb`, with `SDL_AUDIO_DRIVER=dummy`
- The lint of the owner: no comments in code, documents in English, chat in German, one commit for each finished step, no line about a co-author
- Never commit discs, unpacked games, translated code, screenshots or saved games
- A nightly may hold our programs, but never translated code

## Known and open

- `--verify` crashes now and then ([#37](https://github.com/Saioloria/season-riders-recompiled/issues/37)), only the tool for developers
- Tested on one computer only, with a graphics card of NVIDIA. Real controllers and the sound have not been checked by a person
