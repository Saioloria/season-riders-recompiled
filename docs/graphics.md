# Graphics API and speed

## Choose the API

Launcher, Settings, page "Picture", "Graphics API". It counts from the next start of the game.

| Choice | What draws |
|---|---|
| automatic | Vulkan, if that does not work DirectX 12. With [ReShade](reshade.md) DirectX 12 first |
| DirectX 12, Vulkan | this one first, the other one if it does not work |

Our own renderer draws in every case, also with `--original`. A graphics card without Vulkan and DirectX 12 cannot play. The older way with the card's own DirectX 9 only exists in the
[32-bit program for comparing](development.md#the-32-bit-program-for-comparing).

## Our own renderer

The game only speaks Direct3D 9. Our renderer answers: it offers the same objects and draws with
[SDL_GPU](https://wiki.libsdl.org/SDL3/CategoryGPU), so the same code runs with Vulkan, DirectX 12 and later with Metal.

| File in `runtime/` | Content |
|---|---|
| `render9.c` | Direct3D and the device: takes every call and keeps the state |
| `render9_resource.c` | textures, surfaces, buffers, the ground's pixel shaders, kept states |
| `render9_draw.c` | collects the draws of a frame and gives them to the graphics card |
| `shaders/scene.vert`, `shaders/scene.frag` | one pair of shaders for everything the games draw. `tools/shaders.py` compiles them into `scene_shaders.h` |
| `window.c` | the game's window for SDL, shared with keyboard and mouse |
| `api.c` | the choice above |

It knows only [what the games ask for](game-notes/graphics.md). Anything else stops the program with a message in the log and a
[crash report](launcher.md#when-the-game-crashes), and the next start tries the other way.

- Draws are collected and handed over at the end of a frame, because loading has to happen before drawing starts. A buffer that changes after it was drawn goes into a second
  one for this frame. A texture that changes after it was drawn sends off what was collected so far.
- What is loaded passes through three sets of buffers in turn. SDL would make new ones for every frame and never give them back, which fills the memory within seconds.
- The game calls our functions without giving up its lock between threads. Only showing a frame gives it up.

Compared with DirectX 9 on 2026-12-27 in all four games at the same place at 1920x1080, with 8 samples: the mean difference of a colour is 0.7 to 2.3 of 255. Two runs of DirectX 9 differ by
0.8, because flowers, clouds, snow and breathing are never the same. Windows, map, riding, fullscreen, other resolutions, a texture pack and about 70 seconds of quests in each game were looked at too.
Tested on one computer with a card of NVIDIA only.

## When it does not work

`runtime/api.c` decides at every start of the game. If SDL finds no driver, it takes the next way in the same start. If the game shows fewer than 60 frames after that and does not
end by itself, or if the renderer stops, a note in the folder `graphics` next to the settings names the graphics card, its driver and our version, and the next starts take another way. A new driver,
another card, a new version or choosing the entry again in the launcher tries it once more. If no way is left, the notes do not count.

## Speed

The game is held back by the processor, hardly by the graphics card. Measured in the first village of Autumn at 1920x1080 with DirectX 9, on a Ryzen 7 9800X3D:

| Step | FPS |
|---|---|
| before | 128 |
| registers in local variables, the x87 stack as a ring, no base address for memory (`CMakeLists.txt`) | 203 |
| methods of Direct3D are called without giving up the lock between threads (`patches/pcrecomp/0006`) | 248 |
| vertex buffers are found in a table and handed over whole (`runtime/shadow.c`) | 266 |
| matrices calculate four numbers at once (`runtime/hook_math.c`) | 319 |

Our renderer reaches 366 FPS with Vulkan and 332 with DirectX 12 at the same place where DirectX 9 reaches 384, all with the code compiled by Clang. The slowest hundredth of the frames is faster with it, 256
against 231, and it takes less of the processor, 2.9 ms a frame against 4.0.

All of this was measured with the 32-bit program. At one place in Autumn at 800x600 the 64-bit program needs 2.7 to 3.0 ms for a frame where the 32-bit one, built by Visual Studio, needs 4.0 to 4.2, both with Vulkan.

Nothing of this changes a result. With `--verify` every matrix, every animated vertex and every fifth step of the physics is compared with the game's own
code. In all four games there was no difference, down to the last bit.

## Measure

```powershell
.venv\Scripts\python tools\play.py SCRIPT --release --load --speed --setting graphics=vulkan
```

`--speed` really shows the frames, as fast as possible, and logs FPS, the slowest hundredth and every frame that took more than 25 ms.
`--setting` sets any line of [`controls.ini`](controls.md#the-file-controlsini).

## Winter mood

An extra for Winter that is off by default: tracks in the snow, a light haze and colours that fit together. The key F7, the snowflake in the [modern bar](controls.md#the-modern-bar) and "Winter mood" in the
launcher turn it on. It works with Vulkan and DirectX 12.

| Part | How |
|---|---|
| Tracks | `runtime/snow.c` keeps a map of 1024 by 1024 cells of 4 cm around the camera. The renderer knows every corner of the ground and of each animated figure. What touches the ground presses the snow in, so other horses and people leave tracks too. In about two minutes a track is full again |
| Snow | the shader for the ground looks into the tracks at an angle, darkens them and lights their edges. It does so only where the ground is white, so paths, rocks and floors stay as they are |
| Haze and colours | every part of the world gets them while it is drawn. Menus, map and bar are drawn apart and stay clear |

The tracks are only drawn into the ground, its shape stays flat. Where the camera has moved more than 20 metres away, they are gone. On the development PC a ride through the forest at 1920x1080 ran at 117 FPS
instead of 127.

Techniques of this kind are described openly, for example [snow trails](https://www.kodeco.com/5760-creating-snow-trails-in-unreal-engine-4) with a picture that remembers them and
[parallax occlusion mapping](https://advances.realtimerendering.com/s2006/Chapter5-Parallax_Occlusion_Mapping_for_detailed_surface_rendering.pdf). The code is our own.
