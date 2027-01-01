# Plan for shaders and the computer test

Two pieces of work the owner ordered on 2026-12-31, each with a way of its own: the skills [`shaders`](../.claude/skills/shaders/SKILL.md) and [`compare`](../.claude/skills/compare/SKILL.md)
say how it should be, how it is built and when it is done. This page says what is there. When a row is done, it moves to [Graphics](graphics.md).

They come after the [first release](release-plan.md), together with the effects, which are [not offered yet](effects-plan.md#how-an-effect-gets-to-the-players). Checked in the code on 2026-12-31.

## Shaders

The effects themselves stay as they were [built anew](effects-plan.md) on 2026-12-30.

| Wanted | State | Where |
|---|---|---|
| A list of every way to draw, made from test runs, with a tool that adds to it | there, 61 ways | `runtime/known_ways.h`, `tools/ways.py`, script command `ways` |
| Rules that work out what else follows | partly: a new way brings the same with other smooth edges, with effects and from above | `want_others` in `runtime/render9_ways.c` |
| Everything on the list is made before the game starts, on several threads, one stays free | there | `ways_prepare`, `ways_start` |
| A bar with percent, in seven languages | there, after 0.3 seconds | `runtime/loading.c`, `runtime/words.c` |
| Any key skips the bar | missing | |
| The game waits only for what was seen while playing, the rest is made on the side | missing: it waits for the whole list | `loading_shaders` |
| The launcher prepares at every start and shows how far it is, Play ends that | missing | |
| A run of the game's program that only makes shaders | missing | |
| Something unknown is made on the side and the game goes on | missing: the picture waits for it. It goes into the log | `ways_find` |
| It is kept for the next start in a file of the player | missing | |
| Changing style or smooth edges prepares what is missing, and the old picture stays | partly: it is prepared, but the bar is on black | `loading_shaders` after a reset |
| Nothing is made on the side while the computer is measured | missing: the test does not ask whether all shaders are ready | `runtime/trial.c` |
| A cold test | partly: `--cold-shaders` makes each shader slower everywhere, but new to the driver only with Vulkan, not with DirectX 12 and Metal | `never_seen` in `runtime/effects.c` |
| Runs through every place with all the rider can do | partly: four places for each game | `tools/check_effects.py` |
| A new effect brings its shaders in the same commit | there, a rule | `AGENTS.md` |

## Computer test

| Wanted | State | Where |
|---|---|---|
| "Computer test" in the graphics settings, in the game and in the launcher | there. In the launcher it counts from the next ride on | `ITEM_TRIAL` in `runtime/settings_menu.c`, `SAY_TRIAL` in `launcher/book.c` |
| It comes by itself the first time | partly: only with Remastered+ | `trial_frame` in `runtime/trial.c` |
| It sets resolution, smooth edges and distant textures too | there for the ways to play without effects, see [measuring the computer](graphics.md#measuring-the-computer). The effects still have their own short test | `runtime/measure.c` |
| Each style has its own result | there for Original, Nostalgia and Remastered. Remastered+ has one for the effects alone | `found` in `runtime/measure.c`, `effects_found` |
| An own choice is never overwritten | there | `own_effects` in `runtime/settings.c` |
| Always the same way at the dearest place, without a saved game of the player | partly: always the first place of a new game, without a save of the player. The effects are measured wherever the player happens to be | `runtime/measure.c`, `runtime/trial.c` |
| Warm up, all shaders ready before | partly: 0.9 seconds at the beginning, 0.35 before each step | `runtime/trial.c` |
| Halve the steps, run close ones again, the chosen one twice | there without effects, missing for them | `find_best` in `runtime/measure.c` |
| Card, processor and the slowest tenth, told apart | there without effects, missing for them | `try_picture` in `runtime/measure.c` |
| Limits for 60 and 120 FPS | there without effects. With them 55 % of a frame for 60 to 100 FPS, whoever is the limit | `card_fits` in `runtime/measure.c`, `time_to_spend` |
| Window with film, steps and result, can be cancelled | there | `launcher/trial_page.c` |
| Both styles with a line to move | there in the launcher, as a video of the same ride | `launcher/rides.c`, `runtime/clip.c` |
| One step down when it stays too slow | there, after 16 seconds below 42 FPS. It cannot be switched off | `judge` in `runtime/quality.c` |
| Before and after for the owner: pictures | partly: `compare NAME` saves a picture without and with effects | `runtime/test_run.c` |
| Before and after for the owner: film | partly: `film SECONDS` | `runtime/film.c` |
| Before and after for the owner: the table in turns A, B, A, B | partly: `measure NAME` lets the effects take turns, only for the card | `measure` in `runtime/test_run.c` |
| A page on the owner's computer with the line to move | there: the comparison in the launcher | `launcher/trial_page.c` |
| A switch that makes the computer look slower | there: `--as-if CARD,PROCESSOR` for the measurement, `slow MS` while playing | `runtime/measure.c`, `quality_test_slow` |

### Why it matters

On a Mac with an M5 Pro, at 3456x2168 in the yard of the first stable of Autumn, on battery, the test took twice on 2026-12-31:

| | Without effects | Light | Medium | High | Ultra | Allowed | Chosen |
|---|---|---|---|---|---|---|---|
| First | 5.37 ms | 5.71 | 6.28 | 8.89 | 13.87 | 5.50 | light |
| Second | 5.32 ms | 5.68 | 6.17 | 8.91 | 13.87 | 5.50 | light |

It repeats well but chooses too little: because the screen shows 120 pictures a second, a frame may only take 5.5 ms, and even the picture without effects just fits. By the limits of the skill it would be
high for 60 FPS (9.2 ms) and medium for 120 (7.5 ms).

## Order

1. [ ] Shaders: a key skips the bar, the test waits for the shaders, the cold test counts with DirectX 12 and Metal too
2. [ ] Shaders: something unknown is made on the side, the player's file, more rules, runs through every place
3. [ ] Shaders: the run without a window and the launcher
4. [ ] The measurement as a command, always the same way, card and processor apart
5. [ ] Before and after for the owner, shown with one effect that is there
6. [ ] The window with film and line in the launcher, and "Computer test" there
