---
name: verify
description: Checks a change to the runtime by playing the game in hidden runs and trying to break it. Use before every commit that changes what the game does, such as controls, menus, drawing, loading or saving, and before saying that something works. Not for docs or tools alone.
---

# Verify

Passing tests are not enough. Two faults reached the owner because hidden runs differed from the real window: they ran at
60 frames a second, with a mouse that never moved and without other programs drawing in the same device.

## 1. Build and test

`make build RELEASE=1` for playing, `make build` for the tests. Nothing runs while a build is running. Then `make test`
and `make smoke`, which may run at the same time.

## 2. Play the change

```
.venv\Scripts\python tools\play.py SCRIPT --release --load --saves SAVES --folder build\play\NAME --seconds 40
```

- `--load` is in the world after about 20 seconds, `--ride` sits on the horse. `--saves` starts with a copy of saved games,
  so the original stays as it is.
- Several runs with different folders can run side by side, up to four. Keep each below a minute.
- Begin a script with `3 move 390 300`, before the world shows. A pointer in the corner turns the camera.
- Let buttons go with `pad a 0`, triggers with `pad righttrigger -1`. A button with -1 stays pressed.
- Look at every picture yourself. A line in the log does not show that something is in the wrong place.

## 3. Try to break it

Pick what the change can touch, not everything:

| Try | How |
|---|---|
| a fast monitor | `--frame-rate 200`. What turns or moves has to be as fast as with 60 and 30, on foot and on the horse: with `--watch` both can be compared |
| a controller that goes on sending behind another window | `focus 0`, move a stick for a while, `focus 1`, then a key, the controller and `close` |
| a restless mouse | `tremble 1` in the script |
| the owner's controller | `controller elite` in the script, then `pad leftx 0.046` and `pad lefty 0.048`, because its stick rests there |
| another controller | `controller playstation` in the script |
| fullscreen, for everything that is drawn | the same script with `--fullscreen`, both pictures side by side |
| a button pressed quickly, held, or pressed twice | short and long `pad` lines |
| on foot and on the horse, early and late in the game | another folder for `--saves`, with and without `--ride` |
| rare faults, when our code calls functions of the game | the same short run ten times or more, and look for `no frames` in the logs |
| loading, a new game out of a running one, picking something up | anything that removes objects while we look at them |
| the camera turned with the mouse, then a look at the bar and the small map | `down 1`, `move`, `up 1`, then `shot` |
| the pointer at all four edges, for a few seconds | `move`, then `horse: camera` in the log, which has the angle and the height |
| the horse in halt | `pad leftx 1`. The heading in the log changes, the place does not |
| the bottom button with and without its picture in sight | on foot next to the horse and far away from it, while riding, in halt, in a dialogue |
| a trackpad | `swipe 100 0`, in the world and in a list |
| another window in front | `focus 0` and `focus 1` |
| without our changes | `--original` |
| both forms | `--form cd` |

When a fault is found, first make a run that shows it, then fix it, then repeat the same run.

## 4. Report

Say what was run and what it showed, with game, engine build and form. Say what only the real window can show: overlays,
real controllers, fullscreen, sound. An issue about these stays open until the owner has tried it.
