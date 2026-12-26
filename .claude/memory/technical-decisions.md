---
name: technical-decisions
description: Decisions in the runtime that are not visible from one file
metadata:
  type: project
---

- Functions of the game are replaced when the translated code is sorted, not in the translator. The translated function
  stays next to ours, so `--original` and `--verify` work.
- Test runs draw through `Direct3DCreate9Ex`, because the plain one does not work on a hidden desktop. Its missing managed
  memory is replaced by us, only there.
- The speed of the horse is kept by us and written after the game's own function, because the game rounds it to fixed steps
  at `0x0044FF90`. A stick needs the values in between.
- The game reads the mouse as a distance and puts the pointer back each time, which trapped it. `pointer.c` answers with
  the distance to the real position instead and only holds the pointer while the camera turns.
- On foot the camera is freed by clearing one field of the player instead of replacing the camera's code. The game then takes
  the way it has for the held right mouse button.
