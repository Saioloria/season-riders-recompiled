---
name: shaders
description: Use when the picture stands still because something is drawn for the first time, when the log says "one that was not prepared", when a new effect, style or level of smooth edges brings shaders or pipelines, or when the preparing in the launcher or at the start of the game is built or changed, in English or German, such as "Shader vorbereiten", "ruckelt beim ersten Mal", "Shader-Liste", "shader stutter".
---

# Shaders

The game never stands still because a shader is needed for the first time. Everything it draws with is made before: beside the launcher, and the rest just before the game begins. Only that, nothing else.

It holds for all four games, all three engine builds and every graphics API. `AGENTS.md` comes first.

## First: what is there

1. Get the newest state (`git fetch`, then `git pull --ff-only`) before reading anything. If that does not go smoothly, say why instead of overwriting something.
2. Read [Preparing the shaders](../../../docs/graphics.md#preparing-the-shaders), `runtime/render9_ways.c`, `runtime/loading.c` and the [plan](../../../docs/speed-plan.md#shaders), which says what is there, partly there and missing.
3. Check the rows of the plan that the work touches against the code, and show the owner the table in German with the file for each row.

The effects and their shaders are made only with `--setting try_effects=on`, so every run that checks or lists them needs it.

What works stays. Build nothing twice, only close the gaps.

## How it should be

| When | What happens |
|---|---|
| The launcher is open | At every start it has all shaders made in the background, because the driver may be new. The player sees how far it is and never has to wait for it |
| Somebody clicks Play | The launcher stops, the game goes on from there |
| The game starts | It waits only for the shaders that were really seen while playing. If that takes longer than half a second, a bar with percent appears. Any key skips it |
| While playing | What only follows from the rules is finished on the side |
| Something unknown turns up | It is made on the side and the game goes on. It goes into the log and is kept for the next start |
| Smooth edges, resolution, style or graphics API change | What is missing for that is prepared. The old picture stays until then |
| The computer is measured | Nothing is made on the side, or the numbers are wrong |

Texts stand in seven languages in `runtime/words.c`, for the launcher in German and English in `launcher/phrases.c`, in the look of each.

## How it is built

**1. The list.** `runtime/known_ways.h` holds every combination the games draw with: vertex format, fill mode, culling, depth, blending, stride, kind of target, variant of the shader. It comes from test runs, never by hand: `ways NAME` in a script writes what a run used, `tools/ways.py` adds it.

**2. The rules.** Test runs never see everything. `want_others` in `render9_ways.c` works out what else follows from a find. Look there first when something is missing, and add the rule, not only the find:

- with and without light, fog, alpha and shadows
- every level of smooth edges that can be chosen
- every style, and every effect on and off

**3. The run without a window.** The game's program gets an option that only makes shaders and then ends. The launcher starts exactly that program with the same settings, because some drivers keep a cache for each program. All shaders are ours, so this run needs no game and no `code.dll`, and players have one `season-riders-game` for all four games. Check on each system that the game really starts faster afterwards.

**4. Several threads**, but one stays free. Nothing in the launcher may stutter.

**5. The player's file.** The user folder holds only what the list lacked. It has a version number, and an old or broken file is thrown away without a crash. When somebody reports stutter, `tools/ways.py` reads that file and adds to the list, and you look for the rule behind it.

## When something is missing all the same

- A part of the world may be missing for one to three frames. Do not show such a frame, keep the last one for at most a tenth of a second. Otherwise it flashes, for example when the sky comes late.
- Menus, letters and everything that is drawn into a texture are waited for.

## New effects

Whoever adds grass, water, shadows or anything else puts its shaders into the list or the rules in the same commit: a new part goes into `EFFECT_PARTS`, a new way to draw the world becomes a variant, and test runs record it with smooth edges at 8x.

## How it is checked

1. **Cold.** In the second run the driver has everything in its cache, and every test passes. `--cold-shaders MS` makes the shaders look new to the driver and each one slower by so many milliseconds. Being slower alone is not enough: check that the interface you test is one for which it also makes them look new.
2. **An empty user folder**, never that of the owner. `tools/play.py` makes one for each run.
3. **Runs through every place** of each game. The rider does everything: walk, run, jump, ride in every gait, talk, open map, bag and menus, race. Light and effects often change the shaders of all that stands near.
4. **Proof:** after a run the player's file is empty, the log has no `one that was not prepared`, and no frame waited for a shader.
5. **Before and after** as a table: frames that waited, longest frame, time at the first and at the second start.

`--speed` logs every frame above 25 ms. Hidden runs only, and none while a build runs.

## Limits

- The picture stays the same, pixel by pixel, with every style and with `--original`.
- The list holds only settings. Code or shaders of the games never go into the repository.
- A player's file is never published.
- If the preparing fails, the game starts all the same.

## Done when

- [ ] the launcher prepares at every start and shows how far it is
- [ ] Play works at any time, also in the middle of it
- [ ] the bar comes only when it really takes long, and can be skipped
- [ ] a cold run through each game and each place finds nothing missing, with every style
- [ ] changing style and smooth edges does not stand still
- [ ] the second start is through in about a second
- [ ] `docs/graphics.md`, `docs/launcher.md` and the plan are true
- [ ] the owner knows what was not tested, above all which systems and graphics cards

## Good to know

- Shaders that are compiled in advance are not enough. The driver translates them again for its card, together with blending, depth and samples. That is the stutter.
- SDL_GPU cannot store finished pipelines. Only the driver does, and after an update it starts anew.
- All this brings no more frames per second. It only takes away the pauses when something is seen for the first time.
- In another game about 2400 combinations were recorded, and on a handheld 42 were missing all the same, all of them known parts in a new mix. Rules made it 17200, and one player still lacked 52. So the list is never quite finished. Ours is far shorter, because one pair of shaders draws everything.
- The example is [Hero's Tail Recompiled](https://github.com/fthomys/heros-tail-recompiled) (GPL-3.0-or-later): `docs/architecture/renderer.md`, section "Shaders ahead of the game", `runtime/gpu/known_shaders.c`, `runtime/gpu/shader_list.c`, `runtime/shader_screen.c`. Take the idea, not the numbers and addresses.
