# Roadmap

The one list of this project: what is next, what has to be tried, what is wished and what is there. Everything stands here once. A number leads to the
[issue](https://github.com/Saioloria/season-riders-recompiled/issues) with the details.

- A wish is not an order. It is built after the owner has planned it.
- Whatever changes a game can be switched off, and the old look and mood stay. A sharper picture is fine, another style is not.
- What was made with AI is [named](ai.md).
- What is done moves to [What is there](#what-is-there) or is deleted here.

## Next

In this order, set by the owner:

1. Linux: the owner plays and says what does not work. See [the handoff](handoff-linux.md)
2. macOS: all four games start with Metal in both forms, with a new game up to the opening scene, in hidden runs. Autumn was played for three minutes. The original mode was only tried in Autumn and runs there only in a window ([#47](https://github.com/Saioloria/season-riders-recompiled/issues/47))
3. [Mods](#mods), then the other wishes

## Milestones

Each finished one becomes a version. There is no release yet.

| | Version | Goal | Missing |
|---|---|---|---|
| M0 to M4 | `v0.1.0` to `v0.5.0` | Groundwork, translation, start, first picture, controls and sound | nothing |
| M5 | `v0.6.0` | Autumn playable | a person who plays it, see [below](#to-be-tried-by-a-person) |
| M6 | `v0.7.0` | All four games | in Winter, Spring and Summer the tasks of the quests, the competitions and the shops. So far a script has only set their quests to done, up to the closing scene. Then all seven languages |
| M7 | `v0.8.0` | For players | a try on a Windows computer without tools for developers |
| M8 | open | Better than before | the [wishes](#wishes) |
| M9 | open | Linux and macOS | macOS |

## To be tried by a person

Built and tested in hidden runs, but nobody has confirmed it on a real screen or with a real device:

- [ ] Autumn from the beginning to the end by hand. A script has gone through all quests and competitions, and the owner has played one quest on a Mac with an Xbox controller
- [ ] Fullscreen, window and a wide or 4K screen ([#4](https://github.com/Saioloria/season-riders-recompiled/issues/4), [#12](https://github.com/Saioloria/season-riders-recompiled/issues/12))
- [ ] Real controllers of the Xbox, the PlayStation 4 and 5, the Switch and the Steam Deck ([#9](https://github.com/Saioloria/season-riders-recompiled/issues/9)): button pictures ([#16](https://github.com/Saioloria/season-riders-recompiled/issues/16)), questions
  ([#17](https://github.com/Saioloria/season-riders-recompiled/issues/17)), bag, map and equipment ([#19](https://github.com/Saioloria/season-riders-recompiled/issues/19))
- [ ] The sound. It was only measured
- [ ] The effects of [Remastered+](graphics.md#looks), the filters and the rain in the real window, on other graphics cards and on a Mac ([#41](https://github.com/Saioloria/season-riders-recompiled/issues/41))
- [ ] Saves of an old installation, saves taken to another system, and saves after an update
- [ ] Reading a disc that is interrupted, for example because the computer is switched off
- [ ] An old computer, and a graphics card of AMD or Intel
- [ ] Our texts in Swedish, Norwegian, Finnish, Czech and Hungarian, by somebody who speaks the language

## Known faults

- [ ] The [looks](graphics.md#looks), switched off until they are finished ([#41](https://github.com/Saioloria/season-riders-recompiled/issues/41)). They are to be built anew by [a plan](effects-plan.md). Faults so far:
  - [ ] Winter: the snow on the ground is made of blocks with hard edges ([#44](https://github.com/Saioloria/season-riders-recompiled/issues/44))
  - [ ] Autumn: grass grows out of the paving at the first stable ([#45](https://github.com/Saioloria/season-riders-recompiled/issues/45))
  - [ ] Autumn: the lanterns at the first stable share one light between them ([#46](https://github.com/Saioloria/season-riders-recompiled/issues/46))
  - [ ] DirectX 12: no looks at all, because their shaders have not been compiled on Windows yet
- [ ] The comparison with `--verify` crashes now and then. Only for developers ([#37](https://github.com/Saioloria/season-riders-recompiled/issues/37))
- [ ] On Linux and macOS the launcher cannot make [texture packs](textures.md) with an AI: what it loads for that is a program for Windows ([#42](https://github.com/Saioloria/season-riders-recompiled/issues/42))
- [ ] Found on a Mac:
  - [ ] All four games end at the start with `--original` in fullscreen. Probably on every system ([#47](https://github.com/Saioloria/season-riders-recompiled/issues/47))
  - [ ] On a Retina screen a window of the game was half as wide and half as high as meant. Fixed, but nobody has seen it in a real window yet ([#48](https://github.com/Saioloria/season-riders-recompiled/issues/48))
  - [ ] The launcher names Vulkan and DirectX 12 instead of Metal, a resolution in points and Ctrl+F, and ignores "Reduce motion" ([#49](https://github.com/Saioloria/season-riders-recompiled/issues/49))
  - [ ] The options flicker when they are opened for the first time. Hidden runs do not show it ([#52](https://github.com/Saioloria/season-riders-recompiled/issues/52))
- [ ] A player on Reddit says that the values of the horse are reset after loading ([#43](https://github.com/Saioloria/season-riders-recompiled/issues/43)). Not seen in hidden runs of all four games, the game and the values are not known

## Wishes

"Partly" says what is there already. The rest has not been started.

### Mods

| Wish | There or to be known |
|---|---|
| Put files of one's own in the place of those of the game, without a tool such as TexMod ([#3](https://github.com/Saioloria/season-riders-recompiled/issues/3)) | partly: textures, also from files made for TexMod, see [texture packs](textures.md). Missing: scenes, scripts, sounds and texts. Mods must not contain original files |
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
| Sprint by pressing once instead of holding | |
| Steering in halt makes the horse walk instead of turning it on the spot | turning on the spot is [there](controls.md), but the owner finds it unnatural |
| Hold the right trigger to get faster and faster, as a choice | partly: each press makes the horse one step faster |
| Get off with Y and from the wheel menu, and no button picture that stays while the horse only stands there | partly: A gets off in halt, and its picture stays |
| Questions such as yes or no: the chosen answer lights up, and the button is always A | partly: the button picture stands at the chosen answer, and the way back shows B |
| Turn the camera with the mouse without holding a button | the pointer is then held in the window, which the owner did not want. So only as a choice |
| Choose how far away the camera is, and how fast running and jumping are | |
| Hide the bottom bar while a controller is used | partly: the [modern bar](controls.md#the-modern-bar) is smaller |

### Picture and sound

| Wish | There or to be known |
|---|---|
| Younger faces for the rider and the people | made with AI, because nobody paints them by hand. A [texture pack](textures.md) of one's own can do it already. One to share must not come from the pictures of the game |
| Longer view, fog further away, more detail in the distance, nothing that pops up | which objects appear late, and at which distance, has to be found first |
| Moving shadows for horse and rider | [there](graphics.md#looks). Still to be measured on a handheld |
| Softer light, such as a sunset, and sharpness, glow and colours that leave the menus alone | [there](graphics.md#filter-and-rain) as filters. [ReShade](reshade.md), on Windows, lies over the menus too |
| FSR and DLSS, for more frames with the [looks](graphics.md#looks) | in this order: FSR 1, a shader under the MIT licence that needs only the finished picture and runs on every card. Then the renderer works out how each point moved since the last picture, which the later FSR and DLSS both need. DLSS does not go into our packages, because its licence does not fit the GPL. The launcher fetches the file from NVIDIA when the player presses a button, as it does with ReShade, and offers it only with an RTX card. [Recompia](https://github.com/Dittobyte/Recompia), also under the GPL, does it that way. SDL_GPU does not hand out the device of Vulkan or DirectX that DLSS needs, so SDL needs a patch. Both help only where the graphics card is the limit, such as in 4K or on a handheld |
| Better water | [there](graphics.md#water). Still to be measured on a handheld |
| Leaves, pollen, dust and puddles that fit the season | [there](graphics.md#air). Still to be measured on a handheld |
| Surround sound, and reverb that fits the place | |
| Small sounds when an entry is chosen with a controller | the owner chooses them. Where they come from goes into the [credits](../CREDITS.md) or on the [page about AI](ai.md) |
| Rain as an extra, a colour filter for each season and one for nostalgia, snow with thickness, tracks that stay, grass in the manner of the old tufts, bloom, vignette and depth of field | steps 3 to 10 of the [plan for the effects](effects-plan.md) |
| Larger texts | |

### Launcher and start

| Wish | There or to be known |
|---|---|
| Read more kinds of disc images: `.ccd` with `.img`, `.cue` with `.bin`, `.mdf` | partly: a drive, an ISO, a ZIP and a folder. The others hold larger sectors, and nothing reads those yet |
| A few questions at the first start, in the game itself, that choose the settings: all as it used to be, sharper with the old textures, with new textures, or with shadows and light too. Many players come for the memory of the old games | partly: the game asks at the first start [how to play](controls.md#first-start), but only about the controls |
| Settings for one game alone, with a way back | partly: one set for all four |
| Discord shows more: making the rider, the main menu, the place in the world, a race, the quest at hand | partly: [the game and whether the rider is in the menu, on foot or on the horse](discord.md) |
| Choose how much the log holds | |
| Set up and start the games through RecompLauncher | |

## What is there

| Part | |
|---|---|
| Systems | 64-bit programs without an emulator or wrapper, on Windows 10 and 11 and on Linux. [Packages](packages.md) with everything in them, also for macOS, and a nightly with [updates](updates.md) |
| Games | all four start in both forms, with a new game, walking, riding, saving and loading. On Linux riding and saving were only tried in Autumn. The form from the CD still asks for its disc, as in the original |
| [Launcher](launcher.md) | all four games in one. It reads the disc, translates it on the player's computer and needs no virtual drive for an ISO. Continue, new game, medals, search in the settings, Discord |
| Saves | autosave, saving from the menu and before leaving, backups, import and export for another computer |
| [Picture](controls.md#quality) | any size and shape of the screen, borderless, 30 to 240 FPS or unlimited, smooth edges, a clear ground, a quality that fits the computer, three pictures from original to remastered at the press of a key. Riding speed and jumps were the same from 30 to 400 FPS |
| [Textures](textures.md) | packs made with an AI (on Windows) or by hand, mods made for TexMod, changed while playing |
| [Controls](controls.md) | keyboard, mouse and controllers, every key can be changed, wheel menu, vibration, pictures of keys and buttons, separate speeds for mouse and stick, modern or original walking |
| In the game | settings, seven languages, past dialogues, FPS display, modern bar, effects, filters and rain, turning the new rider |
| Repairs | [mistakes of the originals](game-notes/bugs.md), such as races that could not be won |
| The original | one switch turns every change off |

## Will not come

| Wish | Why |
|---|---|
| A download with the games in it, on Steam, GOG or here | the games belong to somebody else. Everybody needs their own copy |
| The old regions and competitions in Star Stable Online | that is another game, and only its makers can change it |
| DirectX 9, DXVK | our own [renderer](graphics.md#our-own-renderer) took their place |
| Other places for getting on, using and jumping on the controller | the owner decided them. Every button can be changed |
