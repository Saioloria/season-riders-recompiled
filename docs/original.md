# What is different from the original

The aim is the game you remember, in the resolution of your screen and without its faults. This page names everything that is not as it was, and where to turn it off.

Story, quests, texts, voices, music and horses come from your own disc and are not changed. The code of the game is translated function by function and still runs the world, the
quests and the competitions. Points and prizes are the old ones too, apart from the [faults](#repaired-faults) we repair.

## As much of the original as you like

| You want | Do this |
|---|---|
| the game as on the disc, with nothing of ours | "Original" under "How to play" in the launcher, or start the program with `--original`. No controller, 800 x 600, and the faults of the game are there too |
| the old picture and the old controls, with our repairs | "Original" at the [first start](controls.md#first-start) |
| the old textures, sharp and on the whole screen | "Nostalgia" at the first start. This is what most of this page describes |
| new textures as well | "Remastered", after a [texture pack](textures.md) was made |

All of it can be changed at any time, and each row below on its own.

## Picture

| What | How it was | Turn it off with |
|---|---|---|
| fills wide screens and shows more at the sides | 4:3 | Display, Aspect ratio: original 4:3 |
| draws as many points as the screen has | a small, coarse picture | Graphics, Style: Original |
| smooth edges, and a ground that stays sharp in the distance | rough edges, blurred ground | Graphics, Style: Original |
| slows down on battery | always at full speed | only with `--original` |
| says that it waits while another window is in front | stands still without a word | only with `--original` |

Wider than 16:9 is experimental. The game was never made for it.

Our own renderer draws in every case, because the Direct3D 9 of the games does not exist on every system.

## Controls

| What | How it was | Turn it off with |
|---|---|---|
| the rider walks as seen from the camera, and sprinting has its own key | walking turned into running by itself, and the camera swung behind the rider with every step | Controls, Controls: original |
| the horse turns on the spot | it could not turn in halt | Controls, Controls: original |
| the space bar only jumps | it also let the horse rear and stop | Controls, Controls: original |
| controllers of every kind, with their buttons in the picture | none | they appear only when one is used |
| holding a key skips a dialogue and the opening scene | a click for every page | nothing happens unless you hold it |

## Menus and hints

| What | How it was | Turn it off with |
|---|---|---|
| the logos are skipped | shown at every start | Game, "Skip the logos at the start": off, in the launcher. A press still ends them |
| small hints on what a button does | none | Game, Hints: off |
| windows and dialogues are larger on small screens | always the same | Game, Larger texts: off |
| "Options" has more pages | a few settings | only with `--original` |
| the quest window shows the whole dialogue again, and the quests that are done | a short text | only with `--original` |

The bar at the bottom and the comic lettering in the speech bubbles are those of the game. A modern bar and normal letters exist, but only for those who choose them.

## Saving

| What | How it was | Turn it off with |
|---|---|---|
| the game saves by itself every five minutes, in a place of its own | only at save points | Game, Autosave: off |
| "Save" in the menu | only at save points | nobody has to use it |
| the save before the last one is kept in the folder `Backup` | overwritten | only with `--original` |

An autosave never replaces a save of yours. Saved games lie in the folder of the original, and old ones are found there.

## Repaired faults

The original has mistakes that stop a competition from starting, give no prize or lose the things of a quest. We repair those we know. The [list of them](game-notes/bugs.md) says what was wrong and how it was
found. They are off only with `--original`.

What looks like a mistake but was meant that way stays. If something plays differently and is neither on this page nor among the [known faults](known-faults.md), it is a fault of ours: please
[tell us](https://github.com/Saioloria/season-riders-recompiled/issues).
