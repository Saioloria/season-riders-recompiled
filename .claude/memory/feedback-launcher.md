---
name: feedback-launcher
description: How the launcher should look and feel, what the owner turned down, and what its pictures may be made from
metadata:
  type: feedback
---

- The bar is the launcher of The Found Expedition: a scene with real light, things or places instead of plain menus, and
  an animation when the game starts. It has to feel finished, not like a sketch.
- It looks serious and modern. Drawn pictures of our own and anything that looks like a toy were turned down.
- The sketch in `docs/design/` says what the launcher can do, not how it looks.
- Look at the game first and take the ideas from it. Then build our own scenes with Blender, shaders and light.
- Nothing from the games goes into them, no models, textures or pictures. That also keeps them fit for a release.
- Material under CC0 or in the public domain is fine and gets a line in `CREDITS.md` once it is in the repository.
- The owner wants to click through proposals in the browser, several in tabs, before one is built for real.

**Why:** on 2026-12-26 two rounds were turned down, the first because it was drawn and looked childish. The owner then
showed the launcher of The Found Expedition.
**How to apply:** five proposals were made that day: a tack room, a ride through landscapes, four sculptures, a shelf and
an island. Their sources are in `build/handover/launcher-own/`, outside Git. The owner has not chosen one yet. Only the
chosen one is built with SDL3 in `launcher/`.
