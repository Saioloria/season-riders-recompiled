# Plan for the effects

How the effects of the style Remastered+ are built anew, one after the other. The owner said yes on 2026-12-30. What is there today
stands in [Graphics](graphics.md#looks). When a step is done, its description moves there and its row here gets a tick.

**Not offered to players since 2026-12-31.** The effects are built, but the owner found too many faults in them. The [first release](release-plan.md) comes without them, and then they come back one after the other.

## How an effect gets to the players

What is built stays and is the goal. The next steps are done together with the owner, one effect at a time, the easy ones first:

| Order | Effects | Why here |
|---|---|---|
| 1 | vignette, bloom, the filters | they only change the finished picture and touch nothing in the world |
| 2 | light, wind, water | they change what is there already |
| 3 | lamps, air, sun rays, depth of field | they add something, but nothing on the ground |
| 4 | tracks, snow, grass, shadows, rain | they lie on the ground, where most faults were found |

For each of them:

1. Look at it in all four games at several places, standing, riding and with the camera turning, and repair what is seen.
2. Show the owner before and after, side by side, with what it costs. The skill [`compare`](../.claude/skills/compare/SKILL.md) says how.
3. The owner tries it in the real window and says whether they like it and where a fault is left. Only their yes counts.
4. Then this effect alone is offered to players: its row in the launcher is no longer grey, and the game shows it too.

Until then `try_effects = on` in `controls.ini` brings all of them back, for work on them only. Test runs take `--setting try_effects=on`. No menu shows this line, and the line `unfinished_effects` of older versions is not read.

## What the owner wants

- All present effects go. Each comes back alone, is checked, made faster, checked again, and only then the next one follows.
- Nothing flickers, nothing changes when the camera turns away and back, nothing lies on the wrong ground, such as grass on stone.
- Each effect has its own strength: off, light, medium, high, ultra. Presets mix them, so "light" may have no shadows at all.
- Everything is off at first. F4 or the menu turns Remastered+ on, and then the game picks what suits the computer. What a player chose alone stays.
- Rain is off even then and has its own switch. The colour filters are no part of Remastered+ and have their own switch too: one that fits the season, one for nostalgia.
- It has to run well, also on older computers. The game itself has to become faster.
- It still looks like the old games. Other games and today's Star Stable Online are for inspiration only: no code, no pictures, no textures of theirs.

## The way

| Way | For | Against |
|---|---|---|
| Repair the present effects | quickest | eleven came at once, so nobody knows which one causes a fault |
| **Take all out, keep the frame, build one after the other** | each fault has one possible cause | takes longest |
| Leave it to [ReShade](reshade.md) | nothing to build | Windows only, lies over the menus too, knows no ground, sun or roof |

The second one is the owner's choice. The frame that stays: styles, strengths and menu rows, the order of a frame in `render9_draw.c`, the list of what casts a shadow, what a surface is
[made of](graphics.md#what-a-surface-is-made-of), and the script commands `looks`, `compare`, `film`, `kinds` and `measure`.

## What was found on 2026-12-30

Each effect alone at full strength, at the first stable of each game, Windows, Vulkan, GeForce RTX 4070 SUPER. Water, riding and other places were not looked at.

| Part | Seen |
|---|---|
| Shadows | good in Winter. In Autumn and Summer mostly the whole yard gets darker. Hardly visible in Spring |
| Traced light | weak. In Winter a dark line in the snow with nothing above it |
| Smoother light, glow, fine surfaces | hardly visible |
| Season colours | hardly visible |
| Grass | grows out of the paving in Autumn ([#45](https://github.com/Saioloria/season-riders-recompiled/issues/45)), while the meadow behind it stays thin |
| Lamps | colour horse and ground orange in daylight in Summer. One light for all lanterns in Autumn ([#46](https://github.com/Saioloria/season-riders-recompiled/issues/46)) |
| Snow | grey, in blocks, and it hides the path ([#44](https://github.com/Saioloria/season-riders-recompiled/issues/44)) |
| Falling leaves in Autumn | there, but hardly visible |
| Standing still | no flicker in Autumn and Summer. Flakes disturb the measurement in Winter |
| Turning away and back | ground and walls stay the same, only what moves anyway differs |

Speed at 1920x1080 with `--speed`, 20 seconds each, one run each:

| | Without effects | All effects | Processor, without effects |
|---|---|---|---|
| Autumn | 404 FPS | 306 FPS | 2.4 ms a frame |
| Winter | 160 FPS | 144 FPS, a single value | 6.2 ms a frame |

- Winter is slow without any effect, and there the processor is what holds it back.
- With effects a frame of about a quarter of a second follows when they are turned on. The pipelines are made at their first use.
- DirectX 12 has no effects only because their shaders were never compiled for it. `tools/shaders.py` can do it, `fxc` is here, `glslc` and `spirv-cross` are missing.
- ReShade makes the game take DirectX 12. So ReShade and Remastered+ exclude each other today.
- F7 meant two things: winter mood, and the next look of ReShade.

## The steps

Before each step, and whenever a long check has run: look for new or changed pull requests and issues, and whether they touch the same files or name a fault that matters here. What does is dealt with first.

Every step ends with the [check](#the-check) and a commit. The steps below were built that way on 2026-12-30 without waiting for the owner. What comes next goes [another way](#how-an-effect-gets-to-the-players).

### 0. Groundwork

- [x] Install `glslc` and `spirv-cross` with the Vulkan SDK. Players do not need it
- [x] Two equal test runs have to give equal pictures, so that one build can be compared with the next: `--repeatable`, see [Scripts](development.md#scripts)
- [x] Take all present effects out, with their shaders and menu rows
- [x] Compile every shader for Vulkan, DirectX 12 and Metal from the first one on. The sentence "needs Vulkan or a Mac" goes from the launcher when the first effect runs with DirectX 12
- [x] DirectX 12 is a goal of its own: every effect has to run there and look the same as with Vulkan. No effect has ever run there, so more than the missing shaders may turn up. What fails is repaired, not left out. Found so far: SDL wrote past the end of a table and the driver ended the program now and then, repaired in `patches/sdl/`
- [x] Make all pipelines before they are needed, on another processor core, so that neither F4 nor the first ride stands still. Turning the effects on took 180 to 210 ms, now about 30, and F4 ten times in a row showed no pause.
  SDL has no place to store them, the graphics driver does that by itself. A message on the screen is not needed
- [x] A new tool for the check: every combination, all games, a table and a sheet of pictures. A script command that holds everything that moves by itself, such as wind, clouds, flakes and figures
- [x] Four fixed places for each game beside the first stable, in `tools/check_effects.py`
- [x] Find out why Winter needs so much of the processor, with `profile` and the number of draws in a frame, and make it faster: from 164 to 246 FPS, see [Speed](graphics.md#speed)

### 1. Light and sun

- [x] Light for each pixel, from the same direction as the sun painted on the sky
- [x] Light from the sky from above, soft darkness in corners and below things
- [x] The dark line in the snow of Winter came from the old shader: it followed the sun through the depth picture and took an edge for a wall. That part is gone

### 2. Shadows

- [x] Sun shadows whose maps move only in steps of a whole texel, so edges stay calm while the camera moves
- [x] The low sun must not darken a whole yard: shadows treat it as at least 40 degrees high
- [x] No place gets dark twice where the makers painted shade. The round shadows of the game go only while ours are there

### 3. Grass

- [x] First the ground: paving, sand, earth, rock, meadow and snow told apart without a fault at every test place. Tracks and snow need the same
- [x] Blades take their colour from the ground at the foot, with lighter tips, and lie in tufts at different angles
- [x] "As before" beside the strengths: tufts in the manner of the old ones, drawn by us. No texture of the game goes into the repository
- [x] The name of a texture often does not say whether grass belongs there. So every place is judged by its picture, its colour and what lies around it: a meadow without grass is as wrong as grass on stone. What is found by eye goes into a list for each game
- [x] Collectibles and jumps stay free

### 4. Movement

- [x] Wind for grass, bushes and trees, one gust for all. Trunk and crown never come apart, shadows move along

### 5. Tracks

- [x] Prints of hoofs and feet in sand, earth and snow, never on stone, wood or in water
- [ ] The games bring pictures for steps (`HorseStepDecal`, `CharacterStepDecal`). Find out where they show, so that nothing appears twice
- [x] Own row: off, fade, stay. "Fade" is the usual one: after 15 seconds a print begins to close slowly, the oldest first, so the trail follows the horse and its end runs after it. That also saves time and memory

### 6. Snow

- [x] A smooth surface with bluish shade and few, clear sparkles, no grain. Paths stay visible
- [x] Real thickness: off, thin, medium, thick. A fine mesh around the camera, pressed down by the tracks, further away only colour
- [x] Everything around the horse is pressed flat, not only below the hoofs, and closes like the tracks: after 15 seconds, from the end of the trail. With "stay" it remains as long as the game runs, if the check of the speed allows it
- [x] Snow never hides anything to collect

### 7. Water and puddles

- [x] Small waves, a calm mirror, glitter in the sun, a soft shore. Puddles belong to the rain

### 8. Lamps and windows

- [x] Lamps shine by day too, more than in the game: bright glass and a glow around it, each lantern its own. How far they colour what stands near them depends on how dark it is there, so no horse turns orange in the sun. A warm lamp in cold snow is the picture to reach

### 9. Air and weather

- [x] Petals in Spring, as they are liked today
- [x] Leaves in Autumn that clearly fall from the trees
- [x] Snow from the sky in Winter, together with the flakes the game already has
- [x] Mist, dust and breath
- [x] Rain: off, light, medium, strong. Never below a roof, with wet ground, rings on water and puddles from step 7. The games bring pictures of rain (`ParticleRain`), find out whether it rains anywhere. The sound needs a free recording that the owner chooses

### 10. Filters and the finished picture

- [x] One filter for each game: fresh in Spring, warm and bright in Summer, orange in Autumn, cool in Winter. Off, light, medium, high. It works with every style except the original controls and picture of `--original`, and leaves menus, map and bar alone
- [x] A second filter, "Nostalgia", for all four games: as Star Stable Online of 2014 and 2015 is remembered. What makes it is the soft, milky glow around everything bright, above all white horses and clouds. With it yellowish light, olive green, warm brown ground, a deep blue sky, slightly soft edges and somewhat darker corners. Snow turns a little beige, an evening orange. It brings its glow along, whatever the row "Bloom" says
- [x] White horses and snow glow but keep their drawing, faces and texts stay readable
- [x] Two rows in the menu: which filter (off, season, nostalgia) and how strong (light, medium, high)
- [x] The winter mood goes into the season filter, its tracks into step 5. F7 switches the filter in all four games, ReShade takes F9
- [x] Bloom, sun rays, vignette, depth of field. The last two are off in every preset

ReShade stays what it is, an extra of its own for those who know it. Our filter works on every system and leaves the menus alone, ReShade can do neither. If both are on, the launcher says so.

### 11. All together

- [x] A test of the computer: when Remastered+ is chosen for the first time, the game draws a few seconds with different strengths, measures the time and picks the preset. A row in the menu runs it again. Its base, the measuring, comes in step 0, so that every step uses the same numbers
- [x] The automatic choice until the test has run: each [quality](controls.md#quality) level gets a preset. Below 42 pictures a second the dearest effect goes down first, not all of them. The menu says what was chosen, such as "Automatic (high)"
- [x] The menu: style, effects and textures under Graphics, single effects on a page below, "Filter and weather" as a page of its own. The same in the game and the launcher, in seven languages, with mouse, keyboard and controller
- [ ] FSR 1 as in the [roadmap](roadmap.md), if older computers need it
- [x] Play each game for ten minutes with everything on, two with Vulkan and two with DirectX 12: no crash. Memory grew by 20 to 34 MB a minute while changing places, with and without effects alike. That was no effect and is [repaired](development.md#libraries-and-patches)
- [x] Not an effect, and last of all: F11 changes between fullscreen and window, beside Alt and Enter, and the menu names both. A Mac uses F11 for itself, so it keeps its own way
- [x] Remove `unfinished_effects`, update Graphics, Controls, Launcher and [Made with AI](ai.md)
- [ ] Close #40, #44, #45 and #46 when this is on GitHub, and bring #41 up to date

### 12. Mac and Linux

- [ ] Look for the pull request from the Mac, read it, and check whether it and the effects get in each other's way. The owner makes a second one after testing by hand. If one arrives during the work, it is taken in between two steps
- [ ] Mac with Metal, then Linux with Vulkan. Only after both work fully comes the next nightly

## Strengths

Numbers are where the work begins. The check decides where it ends.

| | Light | Medium | High | Ultra |
|---|---|---|---|---|
| Light | for each pixel | and light of the sky | and soft corners, half size | corners in full size |
| Shadows | soft, 25 m | clearer, 50 m | sharp, 90 m | sharp, 150 m |
| Grass | few tufts | more tufts | tufts and blades | dense single blades |
| Movement | a breeze for trees, bushes and grass | more | windy | strong |
| Snow | thin | medium | thick | thick, more sparkles |
| Air | few | some | many | many, further away |

| Preset | Light | Shadows | Grass | Movement | Tracks | Snow | Water | Lamps | Air |
|---|---|---|---|---|---|---|---|---|---|
| Light | light | off | as before | light | fade | light | light | off | light |
| Medium | medium | light | light | medium | fade | medium | medium | light | medium |
| High | high | high | high | high | stay | high | high | high | medium |
| Ultra | ultra | ultra | ultra | ultra | stay | ultra | ultra | ultra | high |

An effect that is off is not drawn and not worked out, so it costs nothing.

## The check

After every change to an effect the short check, before the end of a step the full one.

| | Short | Full |
|---|---|---|
| Games | the one worked on | all four |
| Places | one | every fixed place |
| Combinations | alone, and everything finished together | alone, with each finished effect in a pair, everything together |
| Strengths | the one worked on | all, and switching between them |
| Interfaces | Vulkan | Vulkan and DirectX 12, Metal when a Mac is at hand |

So light is checked alone. Then shadows alone and with light. Then grass alone, with light, with shadows, and all three. After steps 5 and 10 every pair is checked once more, because a later step may have broken an
earlier one.

| What | How | Good when |
|---|---|---|
| Flicker | film while standing, everything that moves by itself is held | no more pixels jump and come back than without the effect |
| Left and right | turn a quarter to each side and once around, then back | the picture is the same as before |
| Riding | film in walk and gallop, looked at in full size | no crawling edges, nothing pops up close by |
| Wrong ground | compare with the picture of `kinds` | nothing on paving, wood, water or below a roof |
| Switching | F4 and each strength ten times | no frame above 50 ms |
| Old look | style Remastered and `--original` | not one pixel differs from before |
| Speed | `--speed`, twice, nothing else runs | see below |
| Eye | pictures side by side in full size, at the end the owner in the real window | it fits the old game and nothing looks odd |

**Speed:** all effects of a preset together may cost at most 5 % of the pictures a second in Light, 15 % in Medium, 30 % in High. Ultra has no limit. The slowest hundredth may not fall by a larger share. If a step breaks this,
it is made faster before the next one begins.

If the same fault comes back after three tries, the work on it stops and the way it is built is questioned.

**Computers:** every step is checked on the owner's Windows computer (Ryzen 7 9800X3D, GeForce RTX 4070 SUPER). Later the owner tests a computer with an Intel processor, one with an Intel processor and a GeForce GTX 1060, a MacBook Air and
a MacBook Pro. Until then the limits for weaker ones are estimates. There is no graphics card of AMD to test.

## Inspiration

Read for ideas, never copied. Our code is written by us.

| For | From |
|---|---|
| Look | pictures of the official [blog](https://www.starstable.com/article/blog-december-2025) and [news](https://www.starstable.com/en/news) of Star Stable Online: grass that grows out of the colour of the ground, smooth snow with blue and violet shade, warm lamps against it |
| Nostalgia | pictures of the older game in two [reviews](https://www.themanequest.com/blog/2020/3/3/revisiting-star-stable-online-a-flawed-but-lovable-game-experience) of [2019 and 2020](https://www.themanequest.com/blog/2019/1/20/star-stable-online-review-much-variety-little-depth) and in the official [blog](https://starstable.com/blog/november-2024). The owner sent pictures from 2014 and 2015, of today's fan filters too. Those filters are somebody's work and partly sold: no preset is loaded, and none of their values are used |
| Calm shadows | [A Sampling of Shadow Techniques](https://therealmjp.github.io/posts/shadow-maps), [Common Techniques to Improve Shadow Depth Maps](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/common-techniques-to-improve-shadow-depth-maps) |
| Grass | the talk [Procedural Grass in Ghost of Tsushima](https://gdcvault.com/play/1027214/contactUs), of which only summaries were read |
| Snow | [Rendering Techniques in Rise of the Tomb Raider](https://history.siggraph.org/wp-content/uploads/2022/10/2015-Talks-Michels_Labs-R_D-Rendering-Techniques-in-Rise-of-the-Tomb-Raider.pdf), [Deformable Snow in Batman: Arkham Origins](https://www.slideshare.net/colinbb/gdc2014-deformable-snow-rendering-in-batman-arkham-origins) |
| Rain | [Artist-Directable Real-Time Rain Rendering](https://advances.realtimerendering.com/s2006/Chapter3-Artist-Directable_Real-Time_Rain_Rendering_in_City_Environments.pdf), [Making wet environments](https://www.fxguide.com/?p=43362) |
| Settings | [PC graphics options explained](https://www.pcgamer.com/pc-graphics-options-explained) |
