# Handoff: Linux, then macOS

For the next session, on a computer with Linux. Written on 2026-12-27 on the Windows computer. Read `AGENTS.md` first, its rules hold here too. When a step
is done, change this page, and delete it when the port is finished.

## What the owner wants, in this order

1. A port to Linux and macOS. The owner sets up a computer with Linux first, the Mac comes after that and may have an ARM processor
2. A nightly build, made by GitHub Actions. No official release and no version tag yet
3. The repository becomes public. The owner has said yes to that for the time after the port. Before it, run
   `python pcrecomp/tools/audit_repo.py .`, which also checks the history, and tell the owner what it finds

Later: a modern interface as an option ([#39](https://github.com/Saioloria/season-riders-recompiled/issues/39)).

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
  **Nothing uses them yet, and no picture has been drawn with them.**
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

Plan, not written yet, for `runtime/render9.c`:

- It implements the interfaces of Direct3D 9 that the games and our own hooks use (`IDirect3D9Ex`, device, texture, surface, vertex and index buffer, state block) on
  top of SDL_GPU. Our `prompts.c`, `packs.c`, `caption.c` and `direct3d.c` then keep working.
- Textures and buffers keep a copy in memory that the game can write into. Changed parts are uploaded before the next draw that needs them.
- SDL_GPU wants uploads outside of a render pass. So the draws of a frame are collected with their state and recorded at `Present`, at a change of target, or when a
  picture is read back. A buffer that changes after it was drawn in the same frame goes into a stream buffer.
- Pipelines are kept by vertex format, blending, depth, culling, samples and target format.
- The ground's pixel shaders are recognised by a hash of what the game passes in and become the numbers 1 to 4 in `scene.frag`. The shader text of the game never
  goes into the repository.
- Direct3D 9 puts the middle of a pixel half a pixel away from where SDL_GPU has it. `screen.xy` in `scene.vert` is there for that.
- Whatever it does not know stops the program with a message. No silent guess.

It can be written and compared on Windows, as a fourth choice of "Graphics API", picture by picture against DirectX 9. On Linux and macOS it is the only way to a
picture, there the setting offers only Vulkan or Metal.

### Our own code that still needs Windows

- `runtime/`: these include Windows headers directly: `api`, `code_host`, `controls`, `direct3d`, `display`, `engine`, `focus`, `font_pictures`, `game_fixes`, `graphics`, `hash`,
  `hook_animate`, `hook_controls`, `hud`, `imports`, `input`, `interact`, `letters`, `log`, `main`, `menu_extras`, `notice`, `original`, `pace`, `pages`, `pointer`, `profile`, `quality`, `reshade`, `saving`,
  `settings_menu`, `sound`, `sound_device`, `start`, `steady_heap`, `test_run`, `view`, `vtable`, `wheel`. Many only want `GetTickCount`, `min` or `MAX_PATH`, others get them through our headers
- Not needed off Windows: `api`, `reshade`, `steady_heap`, `original` (`--verify` runs the machine code of the original), `trace9`, and `profile` in its present form
- `launcher/`: `downloads` (WinHTTP), `games`, `main`, `pack_files` (recycle bin), `pack_maker`, `window`, `work`. `setup/`: `main`, `system_windows`
- `tools/`: `install.py` (`msvcrt`, `ctypes`, `taskkill`), and `.exe` in the names of `build.py`, `compile.py`, `play.py`, `match.py`, `package.py`. `lift.py`, `toolkit.py`, `smoke.py`,
  `story.py` have nothing of Windows in them. `unpack.py` should work, it only names the game's `.exe`. None of them has been run on Linux
- `CMakeLists.txt` stops when pointers are not 4 bytes wide and uses options of Visual Studio

## Suggested order

1. Tools and translation: `unpack.py`, `lift.py`, then compile the generated C with Clang or GCC
2. A **32-bit** program first (`-m32`, `RECOMP_FLAT_MEMORY`). There an address of the game is an address of the program, as on Windows, so the pointers in `runtime/` stay
   right. Get to the first log lines, then to a window
3. The renderer, until the main menu is there, then the first village
4. Sound, controllers, saving, all four games
5. A **64-bit** program with the game's memory as one block (`RECOMP_MEM_BASE`). Every `(uintptr_t)MEM32(...)` in `runtime/` has to go through `ADDR` for that. macOS runs only 64-bit
   programs and ARM needs it too, so this step is the Mac port, made and tested on Linux
6. The launcher, packages, GitHub Actions for Windows, Linux and macOS, the nightly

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
- For players the package still lacks Python and the compiler, and the launcher still needs the project folder, see [roadmap](roadmap.md#m7-for-players). Until then a nightly
  shows the launcher, but nobody can play with it alone
- Tested on one computer only, with a graphics card of NVIDIA. Real controllers and the sound have not been checked by a person
