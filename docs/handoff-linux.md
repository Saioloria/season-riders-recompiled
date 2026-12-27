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
| Game | runs | begun: 72 of 75 files in `runtime/` compile as a 32-bit Linux program. Nothing links or starts yet, see [the plan](#the-plan-for-the-32-bit-game) |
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

- the interfaces come from `d3d9.h`. The one of mingw-w64 works on Linux
- the game calls them as `stdcall` through tables of functions. A 32-bit program can do that too, a 64-bit one needs a layer that turns the guest's arguments into calls of these functions
- `CRITICAL_SECTION`, `Interlocked...`, `HWND` and the modes of the screen, all of which SDL has too
- the 15 functions of D3DX from the list above, which come from Microsoft's library on Windows

### Our own code that still needs Windows

- Not needed off Windows: `api`, `reshade`, `steady_heap`, `original` (`--verify` runs the machine code of the original), `trace9`, and `profile` in its present form
- `setup/`: `main`, `system_windows`. Only Windows needs it
- `recomp/` and `launcher/` are portable. Taking `d3dx9_28.dll` from the disc is only for Windows
- `tools/`: `.exe` in the names of `build.py`, `play.py`, `match.py`, `package.py`. `lift.py`, `toolkit.py`, `smoke.py`, `story.py` have nothing of Windows in them. None of them has been
  run on Linux
- `CMakeLists.txt` is for Windows, `cmake/Elsewhere.cmake` for the others. It has no target for the game yet

## The plan for the 32-bit game

Worked out on Windows, where only compiling could be checked. Nothing of it has run.

**What is there.** `runtime/elsewhere/` lets our files include the open Windows headers of mingw-w64 on Linux, so Direct3D, DirectSound and DirectInput keep their structures and numbers and our
own `d3d9.h` is not needed. The define `SR_GAME_ELSEWHERE` switches it on. This checks one file:

```sh
gcc -m32 -std=gnu17 -fsyntax-only -fshort-wchar -fms-extensions -msse2 -mfpmath=sse -DSR_GAME_ELSEWHERE -DRECOMP_FLAT_MEMORY -DRECOMP_LOCAL_REGS \
  -DRECOMP_X87_RING -DRECOMP_X87_LOCAL -DRECOMP_RESOLVE_CACHE=16384 -DSR_VERSION='"test"' -Iruntime/elsewhere -Iruntime -Irecomp \
  -isystem build/pcrecomp/runtime/recomp32 -isystem build/pcrecomp/runtime/native32 -isystem build/deps/sdl3-src/include -isystem build/deps/stb \
  -idirafter /usr/i686-w64-mingw32/include runtime/view.c
```

The folder after `-idirafter` belongs to the headers of mingw-w64 (`mingw-w64-i686-dev` on Debian and Ubuntu). Checked with Clang 32-bit for Linux, not with GCC. Three files are left:

- `code_host.c` wants `__acrt_iob_func` and the stamp of a Windows program
- `render9.c` wants `_controlfp_s`, which can be left out
- `trace9.c` is not needed

`fopen`, `remove` and `rename` become `file_open_here`, `file_remove_here` and `file_rename_here`. They are declared and not written yet: they turn a path of the game into one of Linux, best with
`hle_host_path`.

**What to write**, in this order:

1. **Calls from the game to our code.** On 32-bit x86 our functions stay real `stdcall` functions. The game calls them through a small piece of assembly, as `native_bridge` does in
   `native32.c`: copy 24 words of the game's stack, call, and see how many the function took away. The objects of the renderer, the sound and the input then work as they are
2. **`host_lite.c` of `win32hle`** needs a patch in `patches/pcrecomp/`: `recomp_lookup` asks `code_find`, `recomp_lookup_manual` is ours, `recomp_lookup_import` takes the way above for every address outside the
   game, and `mach_release` and `mach_reacquire` exist. Inside `hle_block_begin` a nested `mach_enter` does not take the lock, so these two have to put the depth to 0 and back
3. **The names of `native32`** that `main.c` and `imports.c` use: `native32_init`, `map`, `bind`, `redirect`, `call_guest`, `hold_image`, `headless`, `set_command_line`. Loading and binding are in
   `pe_loader.c` and `host.c`
4. **Windows functions for our own code.** Where `win32hle` has one, a wrapper of one line does it: `hle_call_guest(hle_resolve("CreateFileA"), 7, arguments)`. So a file handle is the same for the game and for us.
   The rest is small: locks, clocks, threads, `GetTickCount`
5. **The window.** The games use 25 functions of `user32` and one window. A file of our own on SDL is simpler than `user32.c` of `win32hle`, which also wants fonts. The game can run on the main thread there, which
   macOS needs anyway. `window_of`, `mouse.c` and `display.c` hold the parts that touch the real window. Without DirectInput, `input.c` needs a keyboard and a mouse that answer with nothing, because SDL reads both
6. **D3DX.** The matrices, `ComputeBoundingBox`, `IntersectTri` and `CreateTexture` are plain. Loading and saving pictures can use `stb` and `texture_file.c`. `CreateEffect` can fail, no run has needed it.
   `AssembleShader` is the odd one: `shader_create` in `render9_resource.c` knows the four ground shaders by the sum of their assembled code, so either assemble the few instructions or
   recognise them by their text. All of it can be tried on Windows against the real library
7. **`code.so`.** Link the program with `-rdynamic`, compile the game's code without `-fPIC` and link it with `-shared -z notext`. It then finds our names by itself, so the map file of Windows is not
   needed. The headers it includes are few: `stdio`, `stdlib`, `string`, `math`, `setjmp`. `compile.c` names `i686-w64-mingw32`, `code.dll` and `.exe`
8. **Discs.** The form from the CD asks for the disc: `logical_drives` and `drive_type` in `imports.c` have to name a drive that stands for the folder where Linux has it

`RaiseException` ends the program in `win32hle`, except for C++ exceptions with `eh32.c`. Whether the games throw one in normal play is not known.

After that: the first log lines, a window, the main menu, the first village, then sound, controllers, saving and all four games.

**Then 64 bits**, with the game's memory as one block (`RECOMP_MEM_BASE`). Every `(uintptr_t)MEM32(...)` in `runtime/` has to go through `ADDR` for that. macOS runs only 64-bit programs and ARM needs it too, so this
step is the Mac port, made and tested on Linux. Last comes a compiler for the package, as [on Windows](packages.md#the-small-clang), and the game in both packages.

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

Needed besides Python 3.11 or newer: Git, Clang or GCC with 32-bit support, CMake 3.28, Ninja, the headers of mingw-w64 for 32 bits, the development packages that SDL3 asks for, also in 32 bits, 32-bit Vulkan drivers for
the 32-bit program, and `glslc` and `spirv-cross` to change a shader. `tools/shaders.py` also wants `fxc` of the Windows SDK. Without it leave the Direct3D 12 part as it is and make it again
on Windows. Say what is missing before installing it.

## Rules that look different on Linux

- Never open the game on the owner's screen and never play sound. Test runs go to a display of their own, such as `Xvfb`, with `SDL_AUDIO_DRIVER=dummy`
- The lint of the owner: no comments in code, documents in English, chat in German, one commit for each finished step, no line about a co-author
- Never commit discs, unpacked games, translated code, screenshots or saved games
- A nightly may hold our programs, but never translated code

## Known and open

- `--verify` crashes now and then ([#37](https://github.com/Saioloria/season-riders-recompiled/issues/37)), only the tool for developers
- Tested on one computer only, with a graphics card of NVIDIA. Real controllers and the sound have not been checked by a person
