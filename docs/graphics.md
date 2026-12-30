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
| `shaders/scene.vert`, `shaders/scene.frag` | one pair of shaders for everything the games draw. `tools/shaders.py` compiles them into `scene_shaders.h` |
| `looks*.c`, `shaders/looks/` | [looks](#looks), compiled into `look_shaders.h` |
| `window.c` | the game's window for SDL, shared with keyboard and mouse |
| `api.c` | the choice above |

It knows only [what the games ask for](game-notes/graphics.md). Anything else stops the program with a message in the log and a
[crash report](launcher.md#when-the-game-crashes), and the next start tries the other way.

- Draws are collected and handed over at the end of a frame, because loading has to happen before drawing starts. A buffer that changes after it was drawn goes into a second
  one for this frame. A texture that changes after it was drawn sends off what was collected so far.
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

## Measure

```powershell
.venv\Scripts\python tools\play.py SCRIPT --release --load --speed --setting graphics=vulkan
```

`--speed` really shows the frames, as fast as possible, and logs FPS, the slowest hundredth and every frame that took more than 25 ms.
`--setting` sets any line of [`controls.ini`](controls.md#the-file-controlsini).

## Looks

**Not finished, so nobody can choose them:** the style Remastered+ stands in grey in the launcher and is missing in the game and on F4. `unfinished_effects = on` in `controls.ini`
turns it on for work on it. Their faults are collected in [#41](https://github.com/Saioloria/season-riders-recompiled/issues/41).

Effects for all four games, called "effects" in the menus and "looks" in the code. They belong to the style Remastered+. Each can be off, light, medium, high or ultra, and "Effects" sets all of them at once. Softer light is only on
or off. 

What a level means for an effect stands in one table, `amounts_of` in `runtime/settings.c`, from 0 to 10. The menus and `controls.ini` only know the names of the levels, so the shaders can be
tuned without touching either. A number in an older `controls.ini` becomes the nearest level.

### Styles

| Style | Picture | Textures |
|---|---|---|
| Original | the picture of its time: 768 lines as in the real game on today's monitors, enlarged smoothly, no smooth edges, blurred ground. `pixels = original` in `controls.ini` | of the disc |
| Original+ | full resolution, smooth edges, sharp ground | of the disc |
| Remastered | the same | a [pack](textures.md), the first one that is there if none is chosen |
| Remastered+ | the same with the effects, not offered yet | as chosen |

New players start with Original+.

`looks = off` in `controls.ini` keeps the strengths of the effects while another style is used.

Original draws 768 lines and stretches them over the window. A window of fewer lines is drawn as it is. The game asks for plain filters only (linear, without a bias or anisotropy), and so does this style.
Only the picture changes. `--original` also brings back the original controls and everything else.

In `controls.ini` they are `shadows`, `traced_light`, `smooth_light`, `glow`, `lamps`, `season_mood`, `grass`, `surfaces`, `trees`, `water` and `season_effects`: `off`, `light`, `medium`, `high` or `ultra`.
On a computer that gets the [quality](controls.md#quality) "low", the strength light draws none of them. Whoever sets a strength there gets it. [F4](controls.md#three-pictures-with-f4) changes between three pictures.
They start when the player is in the game: the menus, the choice of the figure and the loading screen look as they always did.

| Part | How |
|---|---|
| Sun shadows | everything solid is drawn once more as seen from the sun, into three maps of 2048 by 2048 around the camera. A place that the sun does not reach keeps the game's own ambient light, so shade is never black. The games let the sun stand very low, our shadows treat it as at least 25 degrees high |
| Things behind the camera | the games leave them out. What stood still for a few frames is remembered while its buffers stay the same, so its shadow does not vanish when the camera turns |
| Traced light | rays run through a depth picture of half the size: around each point for corners and the ground, and a short way towards the sun for small things. This is not ray tracing by the graphics card, which SDL_GPU does not offer |
| Sky light | belongs to traced light: what faces up gets a little of the colour of the sky, which is the colour of the game's fog, what faces down a little of the earth |
| Smoother light | the game's own light is worked out for each pixel instead of each corner, with the same direction, colours and strength |
| Glow and sun rays | a faint glow around bright things, and rays from the place in the sky where the game's light comes from. The sun painted on the sky stands there too |
| Lamps | the black lanterns and the lamps of the stables cast a warm light 14 m far, their glass shines, and so do lit windows. The place of a lamp is the middle of the corners that show glass. The eight nearest ones count, up to 46 m away, and fade in |
| Season colours | warm in Autumn, clear and cool in Winter, fresh in Spring, bright in Summer, in one step without a curve |
| Grass | blades on the meadows of Autumn, Spring and Summer, see below. None in Winter |
| Fine surfaces | rock, earth, sand, paving, bark and wood get a fine structure up close, see below |
| Trees in the wind | trees and bushes sway, crowns look round, the sun shines through leaves, see below |
| Water | small waves, a calmer mirror, glitter in the sun and a soft shore, see below |
| Season effects | leaves, mist, petals, puddles, dust and fireflies, and much more snow in Winter, see below |
| Left alone | sky, water, markers, distant flat trees, menus, map and bar. The games' own round shadows below horse and people go while the sun shadows are on |

### Season effects

All of them are sparse on purpose: the landscape comes first. The strength sets how many there are and how strong they look.

| Game | What | How |
|---|---|---|
| Autumn | Falling leaves | ten in the air below each crown that is not green, up to 24 crowns within 45 m. Their colour is the average of the crown's own texture |
| Autumn | Leaves on the ground | up to 300 around each of these trees, on grass, earth and paving, never on water or below a roof. A gallop through them throws some up |
| Autumn | Mist | thin, in the valleys, from the level of the water up to 2.6 m above it |
| Spring | Petals and pollen | 260 petals and 1300 grains in a box around the camera |
| Spring | Wet ground | up to 3.4 m above the water the earth gets darker, stones along the shore shine, and puddles that mirror the sky lie in the hollows of a noise |
| Summer | Old Swamp | low mist and up to 170 fireflies. The game does not name the place, so three trees with the bark of the swamp within 60 m decide |
| Summer | Sea breeze | the gusts over the [grass](#grass) are stronger |
| Autumn, Spring, Summer | Hoof marks | in earth and sand, with the map of the [tracks](#snow-in-winter). They fade within two minutes |
| Autumn, Spring, Summer | Dust behind the horse | from 3 m/s on, in the colour of the ground below the hoof. None on grass, in water or where the horse walks |
| Winter | Snow dust, breath, blowing snow | the dust flies from the hoofs, not below a roof. Horses and people breathe out, a horse at the foremost corner of the upper half of its body. Now and then a wisp of snow drifts over open ground |
| All four | Haze | far things fade a little into the colour of the game's own fog. The sky just above the horizon gets the same, because distant flat trees are not in the depth picture |

- `looks_season.c` draws leaves, dust and mist, `looks_air.c` what floats around the camera. Everything moves by the clock of the game and stands still while it is paused.
- All water of the four games lies at the height 20. The renderer reads it from the water it draws, nothing is written down.
- In Spring and Summer the game moves the corners of a figure twice for each picture. `snow.c` counts only the first, or no hoof would ever stand still and leave a mark.

### Snow in Winter

"Season effects" lays snow over the world of Winter. The strength sets how much: at 40 % the paths stay brown, at 100 % only some patches of earth are left.

| Part | How |
|---|---|
| Snow on the ground | grows from the places where the ground is white already, in patches of noise that are fixed in the world. Steep ground stays bare |
| Snow on roofs, fences, stones and wells | lies on what faces up, on everything that stands still and is larger than 0.7 m. Horses, people and small things such as collectibles get none |
| Snow on trees | on leaves and twigs, in patches |
| Dry below a roof | a depth picture of 1024 by 1024 from straight above, 128 m wide, drawn anew every 30 frames or after 8 m. No snow lies and none falls where something is above |
| Tracks | the map of the winter mood, with smaller prints. A corner of a figure presses only while it stands, slower than 1.1 m/s, so a hoof leaves a print and no furrow. The prints are up to 20 cm deep, have a raised edge, a lit and a dark side, and fill within two minutes |
| Glitter | single grains that light up when the camera moves, in the sun only, up to 40 m |
| Falling snow | up to 9000 flakes in a box around the camera, without any data from the processor. They stand still while the game is paused |

- Patterns fade where a pixel is wider than they are, so nothing shimmers far away.
- The winter mood can be on at the same time. It adds its haze, the snow and tracks are the new ones.
- `looks_air.c` draws the flakes after the last draw of the world, before glow and colours.

### Grass

| Part | How |
|---|---|
| Where | each frame the ground is drawn once more from straight above, 70 m wide, into two pictures of 768 by 768: its colour with light and shadow, and how much of it is grass. Grass is a layer [made of grass](#what-a-surface-is-made-of) whose own colour is green too, so paths, painted stones and rocks stay bare |
| Kept free | whatever solid touches the ground clears its outline, a collectible a ring of half a metre around it, jumps, checkpoints and arrows two metres. Slopes above about 40 degrees stay bare |
| Blades | up to 260 a square metre in tufts of five, thinner and wider towards 34 m, where they end. The vertex shader works out all of them from the number of the blade, so there is no model and no texture. Each has a fixed place in the world |
| Colour | of the ground below it, a little yellower in Autumn |
| Movement | gusts roll over the meadow. Horses and people press the blades down, with the map of the [tracks](#snow-in-winter), and they rise again within two minutes. All stands still while the game is paused |

### Fine surfaces

`looks_detail.c` makes six patterns of 256 by 256 out of noise when a look is first turned on: sand, earth, rock, paving, bark, wood. Nothing comes from the games' textures. A pattern holds a height and its slope, and its
middle is neutral, so the colour of a surface stays the same on average.

| Part | How |
|---|---|
| Size | two at once: one repeats every 1.25 m and ends at 55 m, the finer one every 45 cm and ends at 20 m |
| Light | the slope turns the surface towards or away from the sun |
| Place | rock, earth, sand and paving take it from the place in the world, from the side where the ground is steep. Two parts of the pattern alternate, so it does not repeat visibly. Bark and wood take it from the texture, along the grain: `KIND_PLANK` is wood with its grain across the texture |
| Left out | green parts, because they are moss or grass. Paving gets less, so its joints stay clear |

### Trees in the wind

- Trunk and crown of a tree are two objects with the same origin, so `runtime/shaders/parts/wind.glsl` bends both by the same amount: little near the ground, more towards the top. Leaves also flutter. Grass
  uses the same gusts.
- Each crown is lit as one round volume: brighter on the side of the sun, darker inside. Towards the sun the leaves glow. The shadows sway with the tree.
- Far away the small versions of a leaf picture lose their edges, and the crown would get holes. The shader makes them a little denser there.
- `runtime/kinds.h` names the leaves, so hair, fences and signs stay still. The flat pictures the games use for trees far away stay as they are.

### Water

- The games already mirror the landscape in lakes and rivers. The look keeps that picture and its colours, but moves it with finer waves.
- At a flat angle the mirror is stronger, as on real water. The sun glitters where a wave turns it towards the player, and not in the shade.
- The depth picture says how deep the water is, so the edge at the shore gets soft and has a little foam.

### What a surface is made of

`runtime/kinds.h` says for 206 textures of the world whether they are lamp, lit window, water, grass, sand, paving, earth, rock, bark, wood, planks, a thing to collect or part of a course. A texture is known by the fingerprint of the original, so a
[pack](textures.md) changes nothing about it. `tools/kinds.py` writes the list from the names in the games' own files: `python tools/kinds.py`. The script command `kinds 1` colours the world by it.

### How the looks work

- With all at 0 the old shaders draw, and no pixel differs. The script command `compare NAME` saves the same frame without and with the looks.
- The light of a corner is already mixed into the picture that arrives in the shader for the ground: the alpha of its mask holds the shade painted by the makers. Our shadows are weaker there, so nothing gets dark twice.
- The low sun of the games hardly lights flat ground, so taking it away hardly shows. A shadow on the ground therefore darkens to 56 to 68 % at least. The ground itself casts none, because the makers painted
  the shade of hills.
- A frame is collected before it is drawn, so `render9_draw.c` knows the last draw of the world: the last one with perspective, depth and the whole picture. `looks_finish.c` works between it and the first draw of
  the bar, on the picture with its edges already smoothed. Glow and colours also reach markers that stand in the world.
- The ground, the things on it and the water have their own version of the shader, made from `scene.frag` with `EARTH`, `LOOKS` and `WATER`. One shader for all of them is too long: the compiler of Metal gives up on it.
- A pixel's depth needs one sample, so the looks draw their own depth picture instead of using the one with smooth edges.
- The first time a look is turned on, the game stands still for up to a second while the graphics driver prepares the shaders. The driver keeps them, so this happens once for each version.
- They work with Vulkan and Metal. For DirectX 12 `tools/shaders.py` has to run on Windows once, until then the log says "not possible here".
- The script command [`measure`](development.md#scripts) says what each look costs. On a Mac with an M5 Pro at 1920x1080 with 4 samples, on 2026-12-28, each alone at 100 %, in milliseconds a frame.
  Part of it comes with the first look that is on, whichever it is:

| Look | Autumn, River House | Winter, first stable | Summer, Old Swamp |
|---|---|---|---|
| Without looks | 1.7 | 2.7 | 0.9 |
| Sun shadows | 0.7 | 1.1 | 1.1 |
| Traced light | 0.4 | 0.5 | 0.5 |
| Smoother light | 0.2 | 0.4 | 0.3 |
| Glow and sun rays | 0.3 | 1.1 | 0.5 |
| Lamps | 0.2 | 0.4 | 0.4 |
| Season colours | 0.2 | 0.6 | 0.4 |
| Grass | 1.2 | 0.5 | 1.0 |
| Fine surfaces | 0.3 | 0.7 | 0.4 |
| Trees in the wind | 0.2 | 0.4 | 0.3 |
| Water | 0.2 | 0.5 | 0.4 |
| Season effects | 0.5 | 1.1 | 0.6 |
| All together, on top | 2.7 | 2.2 | 3.3 |

On Windows with Vulkan, a GeForce RTX 4070 SUPER at 1920x1080 with 4 samples, on 2026-12-30, at the place where a saved game near the first stable begins:

| | Autumn | Winter | Spring | Summer |
|---|---|---|---|---|
| Without looks, milliseconds a frame | 1.2 | 3.0 | 2.1 | 1.5 |
| All together at 100 %, on top | 1.1 | 0.9 | 1.3 | 1.4 |

Not measured on a handheld.

## Winter mood

An extra for Winter that is off by default: tracks in the snow, a light haze and colours that fit together. The key F7, the snowflake in the [modern bar](controls.md#the-modern-bar) and "Winter mood" in the
launcher turn it on. It works with Vulkan and DirectX 12. Like the looks it starts when the player is in the game.

| Part | How |
|---|---|
| Tracks | `runtime/snow.c` keeps a map of 1024 by 1024 cells of 4 cm around the camera. The renderer knows every corner of the ground and of each animated figure. What touches the ground presses the snow in, so other horses and people leave tracks too. In about two minutes a track is full again |
| Snow | the shader for the ground looks into the tracks at an angle, darkens them and lights their edges. It does so only where the ground is white, so paths, rocks and floors stay as they are |
| Haze and colours | every part of the world gets them while it is drawn. Menus, map and bar are drawn apart and stay clear |

The tracks are only drawn into the ground, its shape stays flat. Where the camera has moved more than 20 metres away, they are gone. On the development PC a ride through the forest at 1920x1080 ran at 117 FPS
instead of 127.

Techniques of this kind are described openly, for example [snow trails](https://www.kodeco.com/5760-creating-snow-trails-in-unreal-engine-4) with a picture that remembers them and
[parallax occlusion mapping](https://advances.realtimerendering.com/s2006/Chapter5-Parallax_Occlusion_Mapping_for_detailed_surface_rendering.pdf). The code is our own.
