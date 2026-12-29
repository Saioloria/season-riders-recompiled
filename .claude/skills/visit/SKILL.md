---
name: visit
description: Opens the game in a visible window for the owner to try something, such as a controller, riding or a menu, and reads the log afterwards. Use only when the owner asks to see or play the game, in English or German, such as "öffne mir das Spiel", "mach mir ein Fenster auf", "ich will den Controller testen", "setz mich aufs Pferd", "open the game".
---

# Visit

The game opens on the owner's screen, with sound and their real mouse and controller. Test runs never do that. This is the
exception, and only when the owner has asked for it.

## 1. Before

- Go the same way first in a hidden run with `tools/play.py`, up to the place the owner should see. A window that is
  broken at the first step wastes their time.
- Build with `RELEASE=1`. No other game of ours runs meanwhile.

## 2. Open

Start it in the background, it waits until the window is closed:

```
.venv\Scripts\python tools\visit.py --load --ride --fullscreen
```

| Option | What |
|---|---|
| none | continues with the saved games of the last visit |
| `--load` | loads the first saved game by itself, so nobody has to walk through the menu |
| `--ride` | sits the rider on the horse after `--load`. F9 does it again |
| `--saves FOLDER --fresh` | throws the last visit away and starts with a copy of these saved games. Ask first if the owner played there. `build/handover/riding` has the quests for riding done, `build/story/` has later points of the story, `docs/development.md` says how to make both again |
| `--fullscreen` | fills the screen. Always, unless the owner asks for a window: without it the game opens in 800 x 600 |
| `--original` | the game without our changes |

On a Mac the game waits until its window is clicked, because the terminal stays in front. Check that the process runs and responds. Then tell the owner in a few lines: what to click to get there, the keys and
buttons that matter, what to look at, and what is known to be broken.

## 3. While it runs

- Do not touch the window, the mouse or the keyboard, and never close it for the owner. The only exception is a fault that
  blocks their computer, such as a trapped mouse. Say so when it happens.
- Building is fine, the visit runs a copy of the program. Do not measure times.

## 4. After

Read `build/visit/log.txt` from the top to the first oddity. Say what is new and what was not tried. Wishes and faults the
owner names go into issues or get fixed, as `AGENTS.md` says.
