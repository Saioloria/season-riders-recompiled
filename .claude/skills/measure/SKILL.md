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

The log then holds the functions that took the most time. A function of ours that replaces one of the game is also run
once with `--verify`, which compares the results.

## Limits

- Test runs draw through `Direct3DCreate9Ex` on a hidden desktop, players through `Direct3DCreate9`. Compare test runs only
  with test runs.
- `--verify` runs everything twice. Its times say nothing.

## Report

Give both numbers, before and after, with the place in the game and the build. Say what ran beside it, if anything did.
