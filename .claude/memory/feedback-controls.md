---
name: feedback-controls
description: How the owner wants the game to play with controller and keyboard, decided on 2026-12-26
metadata:
  type: feedback
---

- A controller is hooked into the game's own functions. Translating it to keys was built first and turned down.
- A jumps, since 2026-12-29, because games usually do it that way. B still does too. Only the right stick turns the camera. The right trigger sprints on foot.
- Since 2027-01-02 B gets off the horse in halt. A only gets on, talks and uses, so that one button does not do both.
- Since 2027-01-02: changing between keyboard, mouse and controller has to be smooth everywhere, and the first press already counts.
- On the horse, since 2026-12-29: the right trigger makes it one step faster, the left one one step slower, X stops hard or
  rears when it stands. The left stick only steers. Setting the speed with the stick was turned down.
- In halt the left stick turns the horse on the spot. The owner asked for it, tried it on 2026-12-29 and finds it unnatural: the horse should
  start to walk instead. That and the other ideas of that day are wishes in `docs/roadmap.md`, not to be built before the owner says so.
- The camera was much too fast. Controller, mouse and trackpad each have a sensitivity of their own, and the usual value is calm.
- The camera stays calm while the pointer goes to the edge for the Dock.
- The controller vibrates when the gait changes, when the horse rears and when it stops hard out of a gallop.
- The A at the own horse does not stay on the screen while riding or walking.
- A trackpad turns the camera with two fingers. Only a real wheel changes the gait.
- On a Mac the player chooses between borderless and fullscreen, and whether the Dock comes when the pointer stays at the edge.
- The way through the windows, the map and the equipment has to feel natural. The owner left its design to us.
- The pointer is not moved with a controller. Menus are walked through entry by entry, as in a console game, and the button
  to press stands to the right of the chosen entry. It also stands on a person in reach and in a dialogue that goes on. The pointer is not visible meanwhile.
- The controller is recognised by itself, and its own button pictures appear. Keys get pictures too wherever the game names
  them in a text.
- The button pictures are white and never cover a text. They never lie on a button, a switch or a thing either, they stand beside or above it. Menus move with the left stick as well as with the directional pad.
- In a question it is always the bottom button, for whichever answer is chosen, and a white frame shows which one that is. One button for Yes and another for No was not wanted.
- Holding a button skips a dialogue, as in Hogwarts Legacy, and it may not stutter.
- Models for the handling are Red Dead Redemption 2 and, for skipping, Hogwarts Legacy. Handhelds come first.
- At the end of work on the controller a fresh agent plays as a player and says what bothers it. It gets none of our opinions.
- Every screen is looked at in a window and in fullscreen before it counts as done.
- Walking stays walking. Sprinting has a key of its own.
- The camera never moves by itself on foot and can be turned while walking.
- The mouse is never trapped in the window. Since 2027-01-02 the pointer stays inside while a controller is used, because Steam moves it with the stick. A real mouse stays free.
- Since 2027-01-02, after trying a real Steam Controller: the camera has to stop where the finger or the stick stops and turns equally fast on foot and on the horse. A touchpad may not need a hard press.
  In menus the left touchpad works like the directional pad, step by step, and the right one only confirms. Strong vibration on this controller felt odd.
- Hints may not come again and again, and a button has to switch them off on the spot. Before a button loses its use, the game asks.
- Since 2027-01-02: the Steam Controller gets support of its own, above all for its touchpads. What has only a key on the keyboard stays without a button on the
  controller, but can be given one, so that the buttons at the back are free for the player.

**Why:** the owner tried the first versions and found them annoying to play. The game should feel like one made for a
controller.
**How to apply:** modern behaviour is the default, `--original` brings the old one back. New controls are tried by the owner
with the skill `visit` before they count as done.
