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
- Nothing from the games is shipped with the launcher, no models, textures or pictures. That also keeps it fit for a release.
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
- On 2026-12-27 the owner asked for a second version and keeps the first. The model is the launcher of Hero's Tail Recompiled,
  for its menu and not for the scene behind it: a typical game menu, one list on a board at the left, pages with tabs. It
  should combine that with what is there.
- The first round for it was turned down the same day: no wood, no green, no 3D meadows, no desert that looks dead, no castle of
  ours, no soft gradients behind text, no Marcellus. Of its three layouts the one with four seasons side by side was liked best.
- It should look like the games themselves: their main menus with a painted sky, black silhouettes and pure black behind the
  menu, set in Cambria. Caladea is the free font with the same measures.
- Riders only now and then, as a silhouette along a hill. A medal may swing when it is chosen, but not hang in the air.
- Before a disc is read the launcher shows pictures of our own. Once it is read, it may show the pictures of that game from the
  player's own disc. They are never shipped with the launcher.
- The README shows the launcher with all four discs read, title pictures included. The owner decided that on 2026-12-27, knowing
  that it stays in the history of Git. It counts for this one picture only.
- Reading a disc needs a really good animation. The second round is in `build/handover/launcher-v3/`.
- On 2026-12-27 "Vier Himmel" was chosen and built: four strips side by side, the chosen one opens, the torn edges and the drawn
  look stay. What the owner wants of it, and what was turned down on the way:
  - The menu always stands at the same place, right of the fourth strip, as in the games. A trial with it on the left was shown,
    the owner has not asked for it.
  - An open strip shows the whole title picture as in the game's own menu, nothing cut off. In closed strips all riders have the
    same size and height, which the owner loves.
  - The medal stays, hangs in the black part of the open picture and has its ribbon behind it, without a loop through an eyelet.
  - The logo stands alone at the top of the menu. Next to the medal or below the menu it looked crowded.
  - The map belongs to the extras. In the title picture it looked lost, with and without a frame.
  - Our own landscapes are fine. The big autumn tree was hated, a signpost with a raven and a stone circle replaced it.
  - A chosen entry has a brush stroke below it in the colour of the game, all text has one colour. Pointing at a tab does not open it.
  - Everything works with mouse, keys and controller. Going back has a button to click, and its key stands next to it.
  - Few pages in the settings, one set for all games, without a picture of a game. Lists scroll softly, only a little.
  - Riding out unfolds the picture from the far left to the far right and comes closer, in one single movement. The first version
    unfolded, stopped and zoomed, which the owner called jerky.
  - Once a disc is read, nothing flies through the picture. No rider in our own pictures, mist only in autumn.
  - Launcher and game start in fullscreen. The only font is Sansita.
- Logo, icons and pointer: straight cut edges, one silver gradient, all tilted to the left by the same angle, the title itself is
  not tilted. Turned down: coloured gradients, pixel art, 3D, smooth line marks, contour lines inside a shape. The horseshoe opens
  upwards, "so that the luck stays in". White, grey and black only for the pointer. The signpost and the picture frame are the
  owner's favourites among the icons.
- A game that cannot be started yet is grey in its closed strip and gets its colours when it is opened. That was our decision.

**Why:** on 2026-12-26 two rounds were turned down, the first because it was drawn and looked childish. The owner then
showed the launcher of The Found Expedition.
**How to apply:** `docs/launcher.md` describes the launcher, `docs/design/launcher.md` shows logo and icons. The tack room, the
first launcher, is in Git before the commit that added the four strips. Icons come from `tools/icons.py`, see
the skill `style`. The scripts for landscapes and logo are in `build/handover/launcher-own/skies/`, outside Git, and both
launchers as a page for the browser in `build/handover/launcher-web/` and `launcher-vergleich/`. Proposals with pictures of the games are in `build/handover/launcher-v*/` and
must never be published.
