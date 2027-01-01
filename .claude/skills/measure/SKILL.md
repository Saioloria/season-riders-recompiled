---
name: measure
description: Measures how fast the game runs and which functions take the time, with nothing else running. Use when the owner asks whether the game stutters or wants something faster, in English or German, such as "ruckelt", "zu langsam", "miss mal", "wie viele FPS", "frame time", "stutters".
---

# Measure

## Nothing else runs

- No build, no other test run, no second game of ours, and not the owner's own game.
- One measurement at a time, and each one twice when the numbers matter.

## Commands

Add `profile` to a script where the measurement begins and `profile stop` where it ends, then:

```
.venv\Scripts\python tools\play.py SCRIPT --release --seconds 75
.venv\Scripts\python tools\play.py SCRIPT --release --seconds 75 --original
```

`python tools/places.py build/play/NAME/log.txt.places` then names the functions that took the most time, and for time in the driver who called it. Add `--speed`, or the pauses between two
frames are measured too. `--load --ride --saves FOLDER` begins in a saved game. A function of ours that replaces one of the game is also run
once with `--verify`, which compares the results.

For stutter use `--real-pace` instead: frames come as a player gets them, with VSync. Then read the lines with `stutter:` in the log. Each names the place and the reason.

## Limits

- Test runs draw on a hidden desktop. Compare test runs only with test runs.
- `--verify` runs everything twice. Its times say nothing.

## Report

Give both numbers, before and after, with the place in the game and the build. Say what ran beside it, if anything did.
