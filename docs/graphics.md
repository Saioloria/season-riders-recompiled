# Graphics API and speed

## Choose the API

Launcher, Settings, page "Picture", "Graphics API". It counts from the next start of the game.

| Choice | What draws |
|---|---|
| automatic | Vulkan if this computer can do it, otherwise DirectX 9. With [ReShade](reshade.md) always DirectX 9 |
| DirectX 9 | the graphics card's own driver for DirectX 9, as in the original |
| DirectX 12 | a layer of Windows 10 and 11 that turns DirectX 9 into DirectX 12 |
| Vulkan | [DXVK](https://github.com/doitsujin/dxvk) 3.2.1, which turns DirectX 9 into Vulkan. It comes with the launcher |

The game itself only speaks DirectX 9. A renderer of our own on top of SDL3, without a layer in between, is planned for Linux and macOS, where
only Vulkan will be offered.

## When Vulkan does not work

`runtime/api.c` decides at every start of the game. It never leaves the player without a picture:

1. Before the first use a second, invisible process draws a small picture with Vulkan and reads it back. DXVK ends its whole process when there is
   no Vulkan, so this must not happen inside the game. If it fails, the game uses DirectX 9 in the same start.
2. If the game shows fewer than 60 frames after that and does not end by itself, the next start uses DirectX 9 and stays with it.

The result is kept in the folder `DXVK` next to the settings, together with the name of the graphics card, its driver and the version of DXVK. A new
driver or another card is tried again. So does choosing "Vulkan" again in the launcher.

Tested by making Vulkan fail on purpose: no driver, a card that DXVK does not accept, a missing `vulkan-1.dll`, a library that creates no
device, and a game that was stopped before its first picture. All five end in DirectX 9.

## Shader cache

On a first start with an empty cache loading takes about 0.7 seconds longer. In a gallop through the first village no frame took more than 25 ms,
neither in the first nor in the second run. Measured on a GeForce RTX 4070 SUPER.

## Speed

The game is held back by the processor, hardly by the graphics card. Measured in the first village of Autumn at 1920x1080 with DirectX 9, on a Ryzen 7 9800X3D:

| Step | FPS |
|---|---|
| before | 128 |
| registers in local variables, the x87 stack as a ring, no base address for memory (`CMakeLists.txt`) | 203 |
| methods of Direct3D are called without giving up the lock between threads (`patches/pcrecomp/0006`) | 248 |
| vertex buffers are found in a table and handed over whole (`runtime/shadow.c`) | 266 |
| matrices calculate four numbers at once (`runtime/hook_math.c`) | 319 |

With two processor cores and the lowest quality DirectX 9 reaches 420 FPS, DirectX 12 362 and Vulkan 474.

Nothing of this changes a result. With `--verify` every matrix, every animated vertex and every fifth step of the physics is compared with the game's own
code. In all four games there was no difference, down to the last bit. That comparison needs the room that Vulkan takes, so it always runs with DirectX 9.

## Measure

```powershell
.venv\Scripts\python tools\play.py SCRIPT --release --load --speed --setting graphics=vulkan
```

`--speed` really shows the frames, as fast as possible, and logs FPS, the slowest hundredth and every frame that took more than 25 ms.
`--setting` sets any line of [`controls.ini`](controls.md#the-file-controlsini).
