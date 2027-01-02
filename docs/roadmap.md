# Roadmap

The one list of this project: what is next, what has to be tried, what is wished and what is there. Everything stands here once. A number leads to the
[issue](https://github.com/Saioloria/season-riders-recompiled/issues) with the details.

- A wish is not an order. It is built after the owner has planned it.
- Whatever changes a game can be switched off, and the old look and mood stay. A sharper picture is fine, another style is not.
- What was made with AI is [named](ai.md).
- What is done moves to [What is there](#what-is-there) or is deleted here.

## Next

In this order, set by the owner:

1. The first release, without new effects: the [plan](release-plan.md). Its steps come before everything below
2. Linux, as a part of it: the owner plays and says what does not work. See [the handoff](handoff-linux.md)
3. macOS, as a part of it: all four games start with Metal in both forms, with a new game up to the opening scene, in hidden runs. Autumn was played for three minutes. The original mode loads, walks and rides in all four games, in a window and in fullscreen, also in hidden runs
4. After the release the effects, [one after the other](effects-plan.md#how-an-effect-gets-to-the-players), each together with the owner. With them no stutter from new shaders, a computer test that fits every computer, and before and after side by side: the [plan](speed-plan.md)
5. The rest of the [mods](#mods), then the other wishes

## Milestones

Each finished one becomes a version. There is no release yet.

| | Version | Goal | Missing |
|---|---|---|---|
| M0 to M4 | `v0.1.0` to `v0.5.0` | Groundwork, translation, start, first picture, controls and sound | nothing |
| M5 | `v0.6.0` | Autumn playable | a person who plays it, see [below](#to-be-tried-by-a-person) |
| M6 | `v0.7.0` | All four games | the quests that were [only set to done](game-notes/played.md), and a person who plays |
| M7 | `v0.8.0` | For players | a try on a Windows computer without tools for developers |
| M8 | open | Better than before | the [wishes](#wishes) |
| M9 | open | Linux and macOS | macOS |

## To be tried by a person

Built and tested in hidden runs, but nobody has confirmed it on a real screen or with a real device:

- [ ] All four games from the beginning to the end by hand. A simulated player has reached the end of each and [played](game-notes/played.md) 267 of 473 quests, and the owner has played one quest on a Mac with an Xbox controller
- [ ] A screen wider than 16:9, and one in 4K ([#4](https://github.com/Saioloria/season-riders-recompiled/issues/4), [#12](https://github.com/Saioloria/season-riders-recompiled/issues/12))
- [ ] The rest of a real Steam Controller. The owner has tried the touchpads, the camera on the horse, the menus and the vibration on Windows. Missing are the camera on foot without trembling, riding backwards after a short press, the buttons at the back, and Linux and macOS
- [ ] Real controllers of the PlayStation 4 and 5, the Switch and the Steam Deck ([#9](https://github.com/Saioloria/season-riders-recompiled/issues/9)), and one of the Xbox on Windows, because it was last used on a Mac: button pictures ([#16](https://github.com/Saioloria/season-riders-recompiled/issues/16)), questions
  ([#17](https://github.com/Saioloria/season-riders-recompiled/issues/17)), bag, map and equipment ([#19](https://github.com/Saioloria/season-riders-recompiled/issues/19))
- [ ] On a Mac, and on Linux too if possible: open the options for the first time after the start. All rows lay on top of each other for one picture. Fixed on 2027-01-02 and gone on Windows, nobody has looked on the other systems yet
- [ ] The sound. It was only measured
- [ ] Saves of an old installation, saves taken to another system, and saves after an update
- [ ] Reading a disc that is interrupted, for example because the computer is switched off
- [ ] An old computer, and a graphics card of AMD or Intel
- [ ] Our texts in Swedish, Norwegian, Finnish, Czech and Hungarian, by somebody who speaks the language

## Known faults

- [ ] Pictures wider than 16:9 are an experiment, because nobody has tried them on a real screen
- [ ] Making [texture packs](textures.md) with an AI works on Windows and on a Mac. Nobody has tried it on Linux, and for Linux on ARM the makers offer no program ([#42](https://github.com/Saioloria/season-riders-recompiled/issues/42))
- [ ] Found on a Mac:
  - [ ] On a Retina screen a window of the game was half as wide and half as high as meant. Fixed, but nobody has seen it in a real window yet ([#48](https://github.com/Saioloria/season-riders-recompiled/issues/48))
  - [ ] The launcher named Vulkan and DirectX 12 instead of Metal, a resolution in points and Ctrl+F, and ignored "Reduce motion". Fixed, but nobody has seen it on a Mac yet ([#49](https://github.com/Saioloria/season-riders-recompiled/issues/49))

## Wishes

"Partly" says what is there already. The rest has not been started.

### Mods

| Wish | There or to be known |
|---|---|
| Put files of one's own in the place of those of the game, without a tool such as TexMod ([#3](https://github.com/Saioloria/season-riders-recompiled/issues/3)) | partly: [sounds, texts, textures, models and scenes with their scripts](mods.md) replace those of the game, seen for all of them except models. Missing: a tool to make one |
| Models of one's own, for horses, clothes and people | the format of models is [partly known](game-notes/files.md#models-pme) |
| Simple tools for new colours of horses, courses and whole quests | comes after the two above |

### Playing

| Wish | There or to be known |
|---|---|
| Less repetition: more variety, and chores in the stable that can be made shorter | as a choice. New quests can come from mods |
| The six races Autumn never got ([#36](https://github.com/Saioloria/season-riders-recompiled/issues/36)) | names, dialogues, rewards and medals are in the game. Courses and people are missing |
| A ghost horse in races | |
| Map with zoom and own waypoints, and quests and races that are easy to see | partly: the small round map of the game has a zoom |
| Fast travel between stables that were found | must not skip anything a quest waits for |
| One game with all four seasons, or the horse and the clothes taken along into the next one | not known: whether the games have the same horses and clothes, and how their saves differ |
| Photo mode, music box, album of horses | partly: the launcher shows the medals |
| The cheats of the game, and the test scenes of its developers ([#6](https://github.com/Saioloria/season-riders-recompiled/issues/6)) | partly: test runs use the hidden developer menu. Players on Reddit ask for money and for a way past the invisible walls. The FPS display with details already shows the place in the world |

### Controls and camera

| Wish | There or to be known |
|---|---|
| Riding that feels less stiff: smoother change between the gaits, above all the western competitions in Summer | How the western competitions steer has not been looked at |
| Softer collisions with fences and obstacles | changes the physics, which match the original exactly. Not in competitions, or times can no longer be compared |
| The horse returns to its gait after a sprint | it keeps the gait by itself |
| Steering in halt makes the horse walk instead of turning it on the spot | turning on the spot is [there](controls.md), but the owner finds it unnatural |
| Hold the right trigger to get faster and faster, as a choice | partly: each press makes the horse one step faster |
| Get off with Y and from the wheel menu, and no button picture that stays while the horse only stands there | partly: B gets off in halt, and its picture goes after three seconds |
| Getting on and off the horse as it felt in the original | the movements are those of the game, but the owner finds that it feels different with the buttons of today |
| A short line when the horse cannot go faster because its wellbeing is too low | the limits are [known](game-notes/program.md#graphics-and-sound). Players do not know why the fastest gallop is missing |
| Ticks of the right touchpad of a Steam Controller in the world, but not in menus | Steam makes them for its desktop and knows no menus. They would have to be switched off there, and the game would make its own |
| Turn the camera with the mouse without holding a button | the pointer is then held in the window, which the owner did not want. So only as a choice |
| Choose how far away the camera is, and how fast running and jumping are | |
| Hide the bottom bar while a controller is used | there: "HUD bar with a controller", off |

### Picture and sound

| Wish | There or to be known |
|---|---|
| Younger faces for the rider and the people | made with AI, because nobody paints them by hand. A [texture pack](textures.md) of one's own can do it already. One to share must not come from the pictures of the game |
| Longer view, fog further away, more detail in the distance, nothing that pops up | which objects appear late, and at which distance, has to be found first |
| Moving shadows for horse and rider | built, but [not offered yet](effects-plan.md#how-an-effect-gets-to-the-players). Still to be measured on a handheld |
| Softer light, such as a sunset, and sharpness, glow and colours that leave the menus alone | filters are built, but [not offered yet](effects-plan.md#how-an-effect-gets-to-the-players). [ReShade](reshade.md), on Windows, lies over the menus too |
| FSR and DLSS, for more frames with the [looks](graphics.md#looks) | in this order: FSR 1, a shader under the MIT licence that needs only the finished picture and runs on every card. Then the renderer works out how each point moved since the last picture, which the later FSR and DLSS both need. DLSS does not go into our packages, because its licence does not fit the GPL. The launcher fetches the file from NVIDIA when the player presses a button, as it does with ReShade, and offers it only with an RTX card. [Recompia](https://github.com/Dittobyte/Recompia), also under the GPL, does it that way. SDL_GPU does not hand out the device of Vulkan or DirectX that DLSS needs, so SDL needs a patch. Both help only where the graphics card is the limit, such as in 4K or on a handheld |
| Better water | built, but [not offered yet](effects-plan.md#how-an-effect-gets-to-the-players). Still to be measured on a handheld |
| Leaves, pollen, dust and puddles that fit the season | built, but [not offered yet](effects-plan.md#how-an-effect-gets-to-the-players). Still to be measured on a handheld |
| Surround sound, and reverb that fits the place | |
| Small sounds when an entry is chosen with a controller | the owner chooses them. Where they come from goes into the [credits](../CREDITS.md) or on the [page about AI](ai.md) |
| Rain as an extra, a colour filter for each season and one for nostalgia, snow with thickness, tracks that stay, grass in the manner of the old tufts, bloom, vignette and depth of field | built, but [not offered yet](effects-plan.md#how-an-effect-gets-to-the-players) |
| Larger texts | there: [small screens](controls.md#small-screens) |

### Launcher and start

| Wish | There or to be known |
|---|---|
| Read more kinds of disc images: `.ccd` with `.img`, `.cue` with `.bin`, `.mdf` | partly: a drive, an ISO, a ZIP and a folder. The others hold larger sectors, and nothing reads those yet |
| Settings for one game alone, with a way back | partly: one set for all four |
| Discord shows more: making the rider, the main menu, the place in the world, a race, the quest at hand | partly: [the game and whether the rider is in the menu, on foot or on the horse](discord.md) |
| Choose how much the log holds | |
| Set up and start the games through RecompLauncher | |

## What is there

| Part | |
|---|---|
| Systems | 64-bit programs without an emulator or wrapper, on Windows 10 and 11 and on Linux. [Packages](packages.md) with everything in them, also for macOS, and a nightly with [updates](updates.md) |
| Games | all four start in both forms, with a new game, walking, riding, saving and loading. On Linux riding and saving were only tried in Autumn. The form from the CD still asks for its disc, as in the original |
| [Launcher](launcher.md) | all four games in one. It reads the disc, translates it on the player's computer and needs no virtual drive for an ISO. It [measures the computer](launcher.md#measuring-the-computer) and compares the ways to play. Continue, new game, medals, search in the settings, Discord |
| Saves | autosave with a sign that blinks, saving from the menu and before leaving, backups, import and export for another computer |
| [Picture](controls.md#quality) | any size and shape of the screen, borderless, 30 to 240 FPS or unlimited, smooth edges, a clear ground, a quality that fits the computer, original and remastered at the press of a key. Riding speed and jumps were the same from 30 to 400 FPS |
| [Textures](textures.md) | packs made with an AI (on Windows) or by hand, mods made for TexMod, changed while playing |
| [Controls](controls.md) | keyboard, mouse and controllers, every key can be changed, wheel menu, vibration, pictures of keys and buttons, separate speeds for mouse and stick, modern or original walking |
| In the game | settings, seven languages, past dialogues, FPS display, modern bar, turning the new rider |
| Repairs | [mistakes of the originals](game-notes/bugs.md), such as races that could not be won |
| The original | one switch turns every change off |

## Will not come

| Wish | Why |
|---|---|
| A download with the games in it, on Steam, GOG or here | the games belong to somebody else. Everybody needs their own copy |
| The old regions and competitions in Star Stable Online | that is another game, and only its makers can change it |
| DirectX 9, DXVK | our own [renderer](graphics.md#our-own-renderer) took their place |
| Other places for getting on, using and jumping on the controller | the owner decided them. Every button can be changed |
