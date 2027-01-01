# Graphics API and speed

## Choose the API

Launcher, Settings, page "Graphics", "Graphics API". It counts from the next start of the game.

| Choice | What draws |
|---|---|
| automatic | Vulkan, if that does not work DirectX 12. With [ReShade](reshade.md) DirectX 12 first |
| DirectX 12, Vulkan | this one first, the other one if it does not work |

Our own renderer draws in every case, also with `--original`. A graphics card without Vulkan and DirectX 12 cannot play. The older way with the card's own DirectX 9 only exists in the
[32-bit program for comparing](development.md#the-32-bit-program-for-comparing).

## Our own renderer

The game only speaks Direct3D 9. Our renderer answers: it offers the same objects and draws with
[SDL_GPU](https://wiki.libsdl.org/SDL3/CategoryGPU), so the same code runs with Vulkan, DirectX 12 and later with Metal.

| File in `runtime/` | Content |
|---|---|
| `render9.c` | Direct3D and the device: takes every call and keeps the state |
| `render9_resource.c` | textures, surfaces, buffers, the ground's pixel shaders, kept states |
| `render9_draw.c` | collects the draws of a frame and gives them to the graphics card |
| `render9_ways.c`, `known_ways.h` | the pipelines, and the list of those that are [prepared before the game starts](#preparing-the-shaders) |
| `loading.c` | the picture with a bar while that takes longer than a moment |
| `curve.c` | the [gamma curve](#gamma) of the original mode in fullscreen |
| `shaders/scene.vert`, `shaders/scene.frag` | one pair of shaders for everything the games draw. `tools/shaders.py` compiles them into `scene_shaders.h` |
| `effects*.c`, `shaders/effects/`, `shaders/parts/` | [looks](#looks), compiled into `effect_shaders.h` |
| `window.c` | the game's window for SDL, shared with keyboard and mouse |
| `api.c` | the choice above |

It knows only [what the games ask for](game-notes/graphics.md). Anything else stops the program with a message in the log and a
[crash report](launcher.md#when-the-game-crashes), and the next start tries the other way.

- Draws are collected and handed over at the end of a frame, because loading has to happen before drawing starts. A buffer that changes after it was drawn goes into a second
  one for this frame, and so does one that changes in every frame. A texture that changes after it was drawn sends off what was collected so far.
- What is loaded passes through three sets of buffers in turn. SDL would make new ones for every frame and never give them back, which fills the memory within seconds.
- The game calls our functions without giving up its lock between threads. Only showing a frame gives it up.

Compared with DirectX 9 on 2026-12-27 in all four games at the same place at 1920x1080, with 8 samples: the mean difference of a colour is 0.7 to 2.3 of 255. Two runs of DirectX 9 differ by
0.8, because flowers, clouds, snow and breathing are never the same. Windows, map, riding, fullscreen, other resolutions, a texture pack and about 70 seconds of quests in each game were looked at too.
Tested on one computer with a card of NVIDIA only.

## When it does not work

`runtime/api.c` decides at every start of the game. If SDL finds no driver, it takes the next way in the same start. If the game shows fewer than 60 frames after that and does not
end by itself, or if the renderer stops, a note in the folder `graphics` next to the settings names the graphics card, its driver and our version, and the next starts take another way. A new driver,
another card, a new version or choosing the entry again in the launcher tries it once more. If no way is left, the notes do not count.

## Speed

The game is held back by the processor, hardly by the graphics card. Measured in the first village of Autumn at 1920x1080 with DirectX 9, on a Ryzen 7 9800X3D:

| Step | FPS |
|---|---|
| before | 128 |
| registers in local variables, the x87 stack as a ring, no base address for memory (`CMakeLists.txt`) | 203 |
| methods of Direct3D are called without giving up the lock between threads (`patches/pcrecomp/0006`) | 248 |
| vertex buffers are found in a table and handed over whole (`runtime/shadow.c`) | 266 |
| matrices calculate four numbers at once (`runtime/hook_math.c`) | 319 |

Our renderer reaches 366 FPS with Vulkan and 332 with DirectX 12 at the same place where DirectX 9 reaches 384, all with the code compiled by Clang. The slowest hundredth of the frames is faster with it, 256
against 231, and it takes less of the processor, 2.9 ms a frame against 4.0.

All of this was measured with the 32-bit program. At one place in Autumn at 800x600 the 64-bit program needs 2.7 to 3.0 ms for a frame where the 32-bit one, built by Visual Studio, needs 4.0 to 4.2, both with Vulkan.

On 2026-12-30 the 64-bit program was measured with `--speed` and `profile` at the first stable of each game, 1920x1080, Vulkan, 8 samples, one run each. Winter draws 2817 parts for a frame there, Autumn 1072. More than 2000 of those in
Winter are single flat trees far away.

| Step | Autumn | Winter |
|---|---|---|
| before | 400 | 164 |
| the place in the sorted list of see-through things is found by halving, not by walking along it (`hook_insert_sorted`) | | 189 |
| no pause of "0" seconds after each frame, which took half a millisecond on Windows, and what changes in every frame goes to the graphics card in one block (`stream` in `render9_draw.c`) | 554 | 246 |

Spring reached 332 and Summer 388 after that.

On a Mac with an M5 Pro, on battery, with Metal, the 64-bit program and hidden runs held at 110 FPS, on 2026-12-30, the paddock twice and the opening scenes once:

| Place | Size | A frame needs |
|---|---|---|
| Autumn, saved game in a paddock | 800x600 | 1.5 to 1.7 ms |
| Autumn, saved game in a paddock | 3456x2234 | 1.4 to 1.6 ms |
| Opening scene, Autumn and Summer | 3456x2234 | 2.3 and 2.7 ms |
| Opening scene, Winter and Spring | 3456x2234 | 5.3 ms, at most 18.8 |

So the processor decides there too, and the size of the picture hardly counts. With `--speed` a hidden window on the Mac shows no more than the 120 FPS of its screen, so FPS from there cannot be compared
with those of Windows. Whether "unlimited" goes above that in a real window has not been tried.

Nothing of this changes a result. With `--verify` every matrix, every animated vertex and every fifth step of the physics is compared with the game's own
code. In all four games there was no difference, down to the last bit.

### Stutter

A frame that takes twice as long as the ones before it, and at least 20 ms, stands in every log, for players too:

```text
stutter: 34 ms instead of 8, 0 of them waiting, in the world, in a window or dialogue, the game is saved
```

After the times come the place (outside the world, on foot, on the horse, in a window or dialogue) and the reason: a file or a saved game is loaded, the game is saved, a shader is
made for the first time, new pictures go to the graphics card, a picture of a pack arrives, the screen or the graphics card was not ready, or the game itself took that long. The same frames are the red spikes of
the [FPS display](controls.md#fps-display).

On 2026-12-31 all four games ran at 120 FPS in 3456x2234 on a Mac with an M5 Pro, with `--real-pace`: 45 seconds with a saved game, walking and opening pages, and 58 seconds with a new game, the opening
scene skipped and the first dialogue. The only stutters were a world being loaded, its first picture, and the saving after the opening scene with 22 to 34 ms. The main menu of Autumn had none in 30 seconds.

### From the button to the picture

In all four games the camera and the first step answer in the very next picture, and so does the choice in the menu of Autumn. That was counted with the script command `film`, whose pictures have the
number that the log names beside each step. How long that picture then waits for the screen cannot be measured in a hidden window.

## Preparing the shaders

The program brings its shaders compiled, but the driver of the graphics card translates each one again for its own card, together with the way it is used. On an old card this can take a tenth of a second and more, and in the middle of
a ride the picture stands still for that long. So it happens before the game starts:

- `runtime/known_ways.h` lists every way in which the four games draw, with and without effects. When the Direct3D device is made, and again when smooth edges, size or style change, everything on the list that is still missing is prepared,
  on as many threads as the processor has cores, but not more than six.
- `want_others` in `runtime/render9_ways.c` adds what follows from the list by rules: light, fog and see-through parts on and off, and the same surface seen from its other side.
- If that takes longer than 0.3 seconds, a picture with a bar shows how far it is. The driver keeps what it has translated, so the bar comes only at the first start and after a new driver.
- Without `try_effects = on` neither the shaders of the effects nor their ways are made.
- F4, F7 and the levels of the effects find everything ready, because the ways of the other styles are on the list too.
- A way that is not on the list is made when it is needed. The log then says `shaders: one that was not prepared took ... ms`.

What is still missing stands in the [plan](speed-plan.md#shaders). The list comes from test runs. `ways NAME` in a [script](development.md#scripts) writes what a run has used, those of the effects only with `--setting try_effects=on`, and `tools/ways.py` adds it to the list. Record with `--setting smooth_edges=8x`, because that tells the picture of the window from
smaller ones. `--cold-shaders MS` lets a test run behave like a computer that has never seen these shaders and needs so many milliseconds more for each.

## Measuring the computer

`--measure` starts the run behind [the launcher's measurement](launcher.md#measuring-the-computer), `runtime/measure.c`. It prints one line for each step, and the launcher reads them.

| Part | How |
|---|---|
| The way there | a new game, from the logos into the world with a simulated controller. The clock counts pictures, not seconds, so a slow computer does the same |
| A step | 96 pictures while the camera turns, after 14 to settle. The middle time of the card and of the processor count apart, and the slowest tenth of the card too |
| Which step | the steps are halved, close ones are tried again, and the one that is taken passes twice. On the card a picture may take 55 % of its time for 60 FPS, 65 % for 120, the processor 75 % |
| The ride | horse and rider are put to an open place that every game has, once without a camera, then once in each style. The random numbers start from the same seed, so horse, camera and trees move alike. The rectangles of the game's own display are left out |
| The film | the graphics card makes the picture small, `clip.c` cuts out half of its height and writes JPEG files in six threads |

`tools/play.py SCRIPT --measure` runs it without the launcher. `--as-if 8,1` pretends that the card needs eight times as long and the processor as long as it does.

## Gamma

In real fullscreen, which only the original mode uses, the games set a gamma curve once: `(i * 1.1 - 5) * 256` for each of the 256 steps. That is a little more contrast than in a window. With DirectX 9 the graphics card applies it, our renderer
does the same with `curve.c` in the last step to the window. Pictures of test runs are taken before that step, as with DirectX 9, so they do not show it.

## Measure

```powershell
.venv\Scripts\python tools\play.py SCRIPT --release --load --speed --setting graphics=vulkan
```

`--speed` really shows the frames, as fast as possible, and logs FPS, the slowest hundredth and every frame that took more than 25 ms.
`--real-pace` shows them the way a player gets them, with VSync and the limit of the settings. On a Mac a hidden window follows the rate of the screen, so this
finds the stutter of a fast monitor without a visible window.
`--setting` sets any line of [`controls.ini`](controls.md#the-file-controlsini).

## Looks

They are not offered to players yet. The launcher shows them in grey, the game not at all, and only `try_effects = on` in `controls.ini` brings them back, see the [plan](effects-plan.md#how-an-effect-gets-to-the-players). What follows describes them with that line.

Effects for all four games, called "effects" in the menus and "looks" or "scene" in the settings. They belong to the style Remastered+. Each has its own strength, and "Effects" sets all of them at once from a table of
presets, `presets` in `runtime/settings.c`. A row appears in the menus when its effect is built (`built` there).

### Styles

| Style | Picture | Textures |
|---|---|---|
| Original | the picture of its time: 768 lines as in the real game on today's monitors, enlarged smoothly, no smooth edges, blurred ground. `pixels = original` in `controls.ini` | of the disc |
| Nostalgia | full resolution, smooth edges, sharp ground | of the disc |
| Remastered | the same | a [pack](textures.md), the first one that is there if none is chosen |
| Remastered+, not offered yet | the same with the effects | as above |

New players start with Nostalgia unless they [choose another way](controls.md#first-start), and everything new is off. In `controls.ini` it is `remastered_plus = on`. A file of an older version never turns it on: its line `looks` counts no more.

### As much as the computer can do

"Effects" stands on "auto" until the player chooses a strength or changes a single effect. Then `effects_choice` is `own`, and nothing changes it any more.

- Before anything was measured, the [quality](controls.md#quality) that was found for the computer decides: light, medium or high.
- When the player rides with Remastered+ for the first time, the computer test runs, `runtime/trial.c`. For about five seconds the game draws as fast as it can, without effects and with each of the four presets, and takes the strongest one whose
  time on the graphics card fits into 55 % of a frame. A frame is as long as the FPS limit or the monitor says, between 60 and 100 FPS. "Computer test" in the menu runs it again.
- If the game stays below 42 pictures a second for 16 seconds, the dearest effect goes down one step, `lower_dearest` in `runtime/settings.c`. The quality follows only when none is left.

Original draws 768 lines and stretches them over the window. A window of fewer lines is drawn as it is. The game asks for plain filters only (linear, without a bias or anisotropy), and so does this style.
Only the picture changes. `--original` also brings back the original controls and everything else.

In `controls.ini` they are `light`, `shadows`, `grass`, `wind`, `tracks`, `snow`, `water`, `lamps`, `air`, `bloom`, `sun_rays`, `vignette` and `depth_of_field`: `off`, `light`, `medium`, `high` or `ultra`. Grass also knows `as_before`, tracks are `off`, `fade` or `stay`.
They start when the player is in the game: the menus, the choice of the figure and the loading screen look as they always did.

| Effect | Light | Medium | High | Ultra |
|---|---|---|---|---|
| Light | worked out for each pixel instead of each corner, with the game's own direction, colours and strength | and what faces up gets a little of the colour of the sky, what faces down a little of the earth | and soft darkness in corners, below roofs and at the ground, from a depth picture of half the size | the same in full size |
| Shadows | soft, 25 m far | clearer, 50 m | sharp, 90 m | sharp, 150 m |
| Wind | a breeze | more | windy | strong |
| Tracks | "fade" or "stay" instead of strengths | | | |
| Water | calm | more | lively | strong |
| Lamps | 55 % | 75 % | 90 % | 100 % |
| Air | little | more | much | very much |
| Bloom, sun rays, vignette, depth of field | little | more | much | very much |
| Snow | 6 cm, 18 m far | 12 cm, 24 m | 20 cm, 30 m | 27 cm, 36 m, more sparkles |
| Grass, and "as before": few, higher tufts in the manner of the old ones | tufts, 26 m far | more tufts, 32 m | tufts and blades, 36 m | dense blades and some tufts, 42 m |

### Light and shadows

- `effects_sun.c` lays one to three maps around the camera, seen from the sun. They move only in steps of a whole texel, so edges stay calm while the camera moves, and at its rim one map fades into the next.
- The games let the sun stand very low. Shadows treat it as at least 40 degrees high, or a single house would darken a whole yard.
- A place without sun keeps the light of the game that comes from everywhere. The ground hardly gets sun in the games, so its shade is set: 60 to 72 %, and weaker where the makers painted shade themselves.
- The ground itself casts no shadow, because the makers painted the shade of hills. The games' round shadows below horse and people go while ours are on.
- The games leave out what is behind the camera. `effects_things.c` remembers what stood still for a few frames while its buffers stay the same, so its shadow does not vanish when the camera turns.
- `effects_corners.c` draws the depth of the picture once more and looks around each point within 1.5 m. Leaves are left out.
- An earlier version also followed the sun a short way through that depth picture. At edges it invented shadows, such as a dark line in the snow of Winter, so this one does not.

### Wind

- `shaders/parts/wind.glsl` holds one wind for everything: gusts that roll over the land in one direction. The strength of the effect sets how strong it blows.
- Trunk and crown of a tree are two objects with the same origin, so both bend by the same amount: little near the ground, more towards the top. Leaves also flutter, and shadows sway along.
- The games' own flowers and tufts bend from their foot, which is the lower edge of their picture. Grass leans with the gusts.
- `runtime/kinds.h` names leaves, trunks and plants, so hair, fences and signs stay still. The flat pictures the games use for trees far away stay as they are.
- All stands still while the game is paused.

### Grass

- **Where it grows** is seen, not guessed from names alone. `effects_ground.c` draws the ground once more from straight above into two pictures of 1024 by 1024: its colour, and how much of it is grass, soft or hard. Grass is what looks
  green and is not known as paving, rock, sand or earth. Then everything that lies on the ground, up to 70 cm above it, covers it: the yard of the first stable in Autumn is a thing of its own on a meadow, and the old grass grew
  through it. Water covers it too, collectibles and jumps clear a ring around them. The script command `kinds 2` colours the world by this map: red is grass, green soft, blue hard.
- When the game loads a texture in the middle of a frame, the frame is drawn in two parts. The second part adds to the map.
- The map is drawn again when the camera has moved a metre or turned by two degrees, at the latest after ten frames.
- **How it looks:** the foot of each tuft and blade has the colour of the ground below it, the tip a lighter one that fits the season. That keeps the colours of the old games, also with a [texture pack](textures.md).
- The tufts are painted by `effects_grass.c` when the program starts, nothing comes from the games. Each tuft and blade has a fixed place in the world, worked out from its number, so nothing jumps while the camera moves.
- Meadows of dry straw, as at the end of Summer, stay without: the games call them earth and planted flowers there themselves.

### Tracks

- `effects_tracks.c` keeps a map of 1024 by 1024 cells of 3 cm around the camera. It knows the height of the ground and every corner of each animated figure. Corners near the ground that hardly move form a foot, and a foot that
  stands for 30 ms leaves one print: a horseshoe for horses, a sole for people, turned the way the figure goes. Other horses and people leave tracks too.
- Prints show on sand, earth and snow, by the same rule that says [where grass grows](#grass), and never on paving, rock, wood or things that lie on the ground.
- "Fade": after 15 seconds a print begins to close and is gone about 12 seconds later, the oldest first, so the end of the trail runs after the horse. "Stay": nothing closes, and what lies outside the map is kept in tiles of
  2 m, at most 6144 of them, until the game ends.
- Below and beside each foot everything is pressed flat, which the grass follows.

### Snow

Only in Winter. `effects_snow.c` lays a surface of its own over the ground around the camera, as thick as the strength says. Further away the ground of the game takes over, in the same tone.

- It lies where the [map of the ground](#grass) is white, and ends softly, over about half a metre, at paths, water and things. Collectibles and jumps stay free. Only what really lies on the ground counts as a thing: the large trees have
  roots just below it, which first cut holes into the snow.
- It is smooth, with gentle drifts and a bluish shade. Few crystals sparkle, depending on where the sun and the eye are.
- With [tracks](#tracks) on, feet press it flat in a lane, with a wall at each side and the prints at its bottom. A thin layer always stays, or the ground of the game would show through.

### Water

- Four layers of swell run over it at different speeds, the finest only near the eye. They rock the mirror picture of the game, and at a flat angle the water mirrors more.
- The sun glitters up to 55 m away, further out it would flicker.
- The [map of the ground](#grass) says how deep the water is: at the shore it becomes clear, with a little foam.

### Lamps

- `effects_things.c` finds every lantern by the triangles that show the glass of its picture, also when a whole village is one thing. Each gets its own light, the eight nearest within 60 m light up what stands around them and the 24 nearest have a halo. One fades before another takes its place.
- The glass glows, a halo lies around it, as large as the lantern, and warm light falls 9 m far. The brighter a place already is, the less of it is seen, so nobody turns orange in the sun.
- Winter draws its lanterns without light and without normals. They take part all the same.
- The halos are drawn after the last thing of the world and before the menus, by the same step that will draw petals, snowfall and the filters.

### Air

- **Autumn**: leaves fall from the trees. `effects_things.c` takes up to 48 points out of the leaves of every tree, each point drops a leaf again and again. A leaf has the colour of its tree, drifts with the wind, lands on the ground or on a
  roof, lies there for some seconds and fades.
- **Winter**: snow falls, together with the flakes of the game.
- **Spring**: petals and pollen. **Summer**: fluffy seeds and pollen.
- Nothing falls below a roof: a map from above, 84 m wide, holds the height of everything except trees. It is drawn again after 4 m or a second.
- Fast hooves throw up dust on soft ground and lumps of snow in snow, nothing on stone and grass. In Winter horses and people breathe.
- Mist lies over water in Autumn and Winter. All water of a game is one large thing, so only the height above it counts.

### The finished picture

`effects_finish.c` works on the picture after the last thing of the world and before the menus, so menus, map and bar stay as they are.

- **Bloom**: the bright parts are made smaller six times and put together again. The brighter the whole picture, the less is added, and white itself takes less than what lies around it. So snow and white horses keep their drawing.
- **Sun rays** come from the sky around the painted sun, where nothing stands in front of it.
- **Vignette** and **depth of field** are off in every preset.

### What a surface is made of

`runtime/kinds.h` says for 206 textures of the world whether they are lamp, lit window, water, grass, sand, paving, earth, rock, bark, wood, planks, a thing to collect or part of a course. A texture is known by the fingerprint of the original, so a
[pack](textures.md) changes nothing about it. `tools/kinds.py` writes the list from the names in the games' own files: `python tools/kinds.py`. The script command `kinds 1` colours the world by it.

### How they work

- With all of them off the plain shaders draw, and no pixel differs. `runtime/shaders/scene.frag` and `scene.vert` hold both: with `EFFECTS` they become `world` and `ground` in `effect_shaders.h`. The parts in `shaders/parts/` are included there.
- Every shader exists for Vulkan, DirectX 12 and Metal. `python tools/shaders.py` makes them on Windows and needs the Vulkan SDK and the Windows SDK. The plain ones changed on 2026-12-30, when the old Winter mood was taken out of them. The pictures stayed the same.
- A pixel's depth needs one sample, so the corners draw their own depth picture instead of using the one with smooth edges.
- The last step reads a copy of the picture, never the one it draws into. A Mac shows pink squares otherwise, as soon as the step looks at the pixels beside its own.
- `render9_ways.c` keeps every way to draw (vertices, blending, smooth edges, shader), see [Preparing the shaders](#preparing-the-shaders).
- What nobody needs is not done: without shadows and corners nothing in the world is remembered.
- `python tools/check_effects.py light=3 shadows=3 --saves FOLDER` draws every combination in all four games and looks for flicker, see the [plan](effects-plan.md#the-check).

What they cost stands in the [menu map](../.claude/skills/menus/references/menu-map.md#what-each-effect-costs) as a share of the pictures a second. The processor sets the limit, not the graphics card.

## Filter and rain

Both wait like the [looks](#looks) and need `try_effects = on`. With it they are off by default and work with every style, not only with Remastered+. Only `--original` has none of them. The key F7 goes to the next filter.

| Setting | |
|---|---|
| `filter = season` | fresh in Spring, warm and bright in Summer, orange in Autumn, cool in Winter |
| `filter = nostalgia` | a soft, milky glow around everything bright, yellowish light, olive green, warm brown ground, a deep blue sky, slightly soft edges and darker corners. It brings its own glow, whatever "Bloom" says. The look is our own, drawn from memories and pictures of Star Stable Online from 2014 to 2017, no code and no values were taken |
| `filter_strength` | `light`, `medium` or `high` |
| `rain` | `off`, `light`, `medium` or `strong` |

Rain falls nowhere below a roof. The ground gets dark, puddles stand in hollows of soft ground and paving and mirror the sky, drops leave rings in them and on water, and the light turns grey. In Winter it takes the place of the snowfall.
It has no sound yet.

The Winter mood of older versions is gone: its colours became the filter of the season, its tracks the [tracks](#tracks). `winter_mood = on` in an old file is read as `filter = season`.
