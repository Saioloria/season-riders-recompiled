---
name: technical-decisions
description: Decisions in the runtime that are not visible from one file
metadata:
  type: project
---

- Functions of the game are replaced when the translated code is sorted, not in the translator. The translated function
  stays next to ours, so `--original` and `--verify` work.
- Player and test runs both draw through `Direct3DCreate9Ex`. The plain one works neither on a hidden desktop nor with a
  change of size, and different ways hid faults from the tests. Its missing managed memory is replaced by us. Only
  `--original` uses the plain one.
- Fullscreen is a window without a border. The game's own exclusive mode knows only two old sizes.
- The speed of the horse is kept by us and written after the game's own function, because the game rounds it to fixed steps
  at `0x0044FF90`. A stick needs the values in between.
- The game reads the mouse as a distance and puts the pointer back each time, which trapped it. `pointer.c` answers with
  the distance to the real position instead and only holds the pointer while the camera turns.
- On foot the camera is freed by clearing one field of the player instead of replacing the camera's code. The game then takes
  the way it has for the held right mouse button.
- Vulkan and DirectX 12 are drawn by our own renderer through SDL3, as in ReSettlered4. The owner wanted no translator such as DXVK in between. It was
  in the package for one day and was taken out on 2026-12-27.
- The owner wants the graphics API to be a choice in the launcher: automatic, DirectX 12 or Vulkan. Linux has only Vulkan, macOS only Metal.
- 64 bits everywhere since 2026-12-27, by the owner: macOS no longer runs 32-bit programs, and ReSettlered4 does it too. DirectX 9 went with it, because its driver hands out memory
  that the game cannot address. The 32-bit build stays only to compare with the machine code of the games.
- Windows uses the same layer as Linux and macOS, so that most of it can be tested on the Windows computer.
