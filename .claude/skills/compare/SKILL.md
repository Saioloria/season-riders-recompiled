---
name: compare
description: Use when something in the picture is to look better or run faster, such as grass, water, light, shadows, trees, snow or textures, when the owner wants to see before and after, asks what an effect costs, or when the computer test for players is built or changed, in English or German, such as "schöneres Gras", "vorher nachher", "vergleich mal", "was kostet der Effekt", "neu messen", "Computertest", "benchmark".
---

# Compare

Two things that use the same measurement:

- **For players:** the graphics settings have "Computer test". The game tries the computer, sets what fits and shows the difference in the picture.
- **For the owner:** when something in the picture is to get better, measure before and after, show both side by side, and the owner decides.

It holds for all four games. `AGENTS.md` comes first. How to find the function that takes the time is in the skill `measure`.

## First: what is there

1. Get the newest state (`git fetch`, then `git pull --ff-only`) before reading anything. If that does not go smoothly, say why instead of overwriting something.
2. Read [As much as the computer can do](../../../docs/graphics.md#as-much-as-the-computer-can-do), [Quality](../../../docs/controls.md#quality), `runtime/trial.c`, `runtime/quality.c` and the [plan](../../../docs/speed-plan.md#computer-test), which says what is there, partly there and missing.
3. Check the rows of the plan that the work touches against the code, and show the owner the table in German with the file for each row.

Effects wait for the owner's yes, one at a time, and need `--setting try_effects=on` in every run: [how an effect gets to the players](../../../docs/effects-plan.md#how-an-effect-gets-to-the-players).

What works stays. Build on it and keep the names players know: the four styles, "Quality" from low to very high, "Effects" from light to ultra.

# Part 1: the computer test, for players

## How it goes

1. The first time it comes by itself, later only with "Computer test" in the graphics settings, in the launcher and in the game.
2. A window shows that the computer is measured: a small film out of the game, beside it each step with resolution, smooth edges and result.
3. Then the same place stands there in two styles, Nostalgia and Remastered+, with a line between them that is moved with mouse, keys and controller.
4. Below it stands what the computer manages with each style, and what we recommend. The player chooses.
5. The result is kept as "automatic".

It takes at most a minute and can be cancelled. Then everything stays as it was.

## The profiles

- "Automatic", the fixed levels and the style Original. A level sets resolution, smooth edges and distant textures together, "Effects" sets the effects.
- Whoever changes a single thing gets "Own choice". It is never overwritten, unless somebody starts the computer test.
- Each style has its own result, and changing the style brings the one that fits.
- Texture packs are always the player's choice. The test never turns one on or off.

## How it is measured

- **In the real game**, without a visible window, at the dearest place: much land, water, grass and people. The main menu is too cheap and promises too much.
- **Always the same:** the rider goes the same way each time, and each frame counts for the same time in the game, however long it takes. `--repeatable` does that.
- **Warm up first:** the first pass does not count. All [shaders](../shaders/SKILL.md) are ready before counting begins.
- **Search quickly:** order the steps from cheap to dear and halve the rest each time.
- **Check again:** what was only a little too slow runs once more. The chosen step has to do it twice, or the one below it counts.
- **Tell card and processor apart.** A larger picture costs only the card. When the processor is the limit, as in most places of these games, a smaller resolution does not help.
- No saved game of a player is loaded, and none is written.
- Measure each of the four games, or show the owner with numbers that one is enough. Winter needs most of the processor.

## When a step is fast enough

Values to begin with, which held in another game. They say how much of the time of a frame may be used. Check them for these games.

| Goal | The card is the limit | The processor is the limit | Slowest tenth of the frames |
|---|---|---|---|
| 60 FPS | 55 % | 85 % | 95 % |
| 120 FPS | 90 % | 100 % | 150 % |

- The card needs room, because it gets warm and then slower.
- 120 only when the screen can do it and the picture stays about as sharp as the screen. Otherwise 60 and sharper. More than 120 is set by the player.
- If it is not enough for all effects, try them once at their lowest level before advising against the whole style.

## While playing

If "automatic" stays clearly below its goal for some seconds and the card is the reason, it goes down one step and stays there. Loading does not count. This can be switched off.

# Part 2: before and after, for the owner

This holds for every improvement of the picture.

## The way

1. **Keep the state before**, before anything is changed: pictures at three fixed places at least, near and far, and the time for a frame. Keep the program too, so that both can take turns later.
2. **Show ways.** Build two or three ways as quick tries at the same place. Show them side by side and wait for the choice. If the owner has ordered to work alone, choose yourself, go on, and show the others at the end.
3. **Make it good.** Then the same places once more, and a short film in motion.
4. **Measure**, with exactly the measurement of part 1.
5. **Show the owner** and wait for their word. Until then the part is off for players.

## What the owner gets

- **A picture:** before on the left, after on the right, with titles. Same place, same camera, same moment, and the world stands still. Only the improvement differs. `compare NAME` in a script saves both. If possible also a page where the owner moves the line: copy `site/compare.js` and `site/style.css` to `build/compare/`.
- **A film** of at most ten seconds when something moves: `film SECONDS`.
- **This table**, one row for each place and setting:

| Place | Setting | Before, ms | After, ms | More, ms | Slowest tenth before / after | FPS before / after |
|---|---|---|---|---|---|---|

- **One plain sentence:** is it worth it, and for which computers not.
- **What changes for "automatic":** which level does it choose now, and which one before.
- **What was not tested.**

All of it in German. Pictures and films of the games stay in `build/` on the owner's computer and never go into the repository, an issue or a pull request.

## Measure honestly

- Before and after take turns directly (A, B, A, B), because the computer gets warm. Plugged in, not on battery.
- Nothing else runs: no build, no second game.
- The same way, compared frame by frame. Another view alone changes the time by a millisecond.
- Milliseconds, not only FPS. From 400 to 300 FPS is less than a millisecond, from 60 to 45 more than five.
- Measure the dearest place too, not only a pretty one.
- If two equal runs differ more than before and after, say so. The result is then "not measurable", not "free".
- A hidden window on a Mac shows no more than the frames of its screen. Compare milliseconds there, never FPS, and only with other runs on that Mac.

## Limits for every improvement

- Switched off it costs nothing, and the picture is the same as before, pixel by pixel. `--original` never has it.
- It has a setting of its own with levels, built with the skill `menus`.
- At most 1 ms more for a frame on the owner's computer in the owner's usual settings, and all effects together within the shares of the [plan for the effects](../../../docs/effects-plan.md#the-check). If it gets more, tell the owner before going on.
- Its shaders are prepared with all others, see the skill `shaders`.
- If Remastered+ gets clearly dearer, suggest whether all players should be measured once more. Do not decide that yourself.
- It still looks like the old games. A sharper picture is fine, another style is not.

# At the end

## Order

1. The measurement itself, as a command without a window, with a log that names each step.
2. The comparison for the owner (part 2). Show it with something that is there: one effect off and on.
3. The window in the launcher and "Computer test" (part 1). Show pictures of every state.

## How it is checked

- With a switch that makes the computer look slower, once the card and once the processor. `slow MS` in a script slows the processor only.
- Measure three times in a row: the result may move by one step at most.
- Cancel, close the window, and click Play in the middle of it.
- Always with a test folder, never with settings or saved games of a player.

## Done when

- [ ] "Computer test" stands in the graphics settings and is through in less than a minute
- [ ] the right profile is chosen afterwards, and an own choice was never lost
- [ ] the line moves with mouse, keyboard and controller
- [ ] the texts are there in seven languages, in the launcher in German and English
- [ ] the owner has got picture, film, table and advice for one effect
- [ ] `docs/graphics.md`, `docs/controls.md`, `docs/launcher.md` and the plan are true
- [ ] the owner knows what was not tested, above all which systems and graphics cards

## Good to know

- Launcher and game share the card. If the launcher draws its whole page anew while measuring, that alone costs a step. Leave the page and change only the small picture. Record the film before measuring.
- A screen does not always tell the truth. On handhelds the system sometimes says 60 although it can do 120. Measure it with your own window.
- Drawn frames are not shown frames. With a slow card finished frames can pile up, and only every third arrives. Count both.
- The question about the style comes after measuring. Before that there is no picture out of the player's own copy, and we ship none.
- The example is [Hero's Tail Recompiled](https://github.com/fthomys/heros-tail-recompiled) (GPL-3.0-or-later): `docs/architecture/runtime.md`, section "Graphics profiles", `docs/launcher/window.md`, sections "Measuring" and "The style", `runtime/measure.c`, `runtime/profiles.c`, `runtime/launcher/measure_box.c`, and for part 2 `tools/compare_styles.py`. Take the idea, not the numbers and addresses.
