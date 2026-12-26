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
- Of five proposals the tack room was chosen on 2026-12-26. Liked in it: medals, the bridle for the controls, the horse head,
  the lantern that lights up, the flight out of the window. Liked in others: medals that are finished while a disc is read,
  the season that wipes across.
- No shift between near and far when the mouse moves. It broke the picture at the edges.
- Enlarging a picture is no camera ride and was turned down. The way through the window is rendered.
- Every game that cannot be started yet is grey, also when its disc has been read. It keeps the look of its medal.
- Look at moving pictures in full size, moment by moment. A sheet of small pictures hid that the first ride was smeared.
- The owner can unload a game, to try the loading again.
- Each medal has the material of its season, winter with frost. Hooks and nails sit evenly.
- Only what can be clicked lights up, and the light glides from one thing to the next.
- Plain words: "Beenden" on a clear button instead of a key that locks the door. Loading a disc has a place of its own and
  offers to read it again.
- The button of the controller stands only next to the chosen thing, so the room does not fill up.
- Menus are calm: one board with tabs and a short fade. A clipboard that swings in was too much.

**Why:** on 2026-12-26 two rounds were turned down, the first because it was drawn and looked childish. The owner then
showed the launcher of The Found Expedition.
**How to apply:** the tack room is in `launcher/`, described in `docs/launcher.md`. The Blender scripts for its pictures and
the sources of the other proposals are in `build/handover/launcher-own/`, outside Git.
