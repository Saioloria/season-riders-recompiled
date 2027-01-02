# Map of the menus

"Both" means game and launcher. A wish is not built before the owner says so.

## Pages, in this order

| Page | German | Rows |
|---|---|---|
| Graphics | Grafik | Both: style (Original, Nostalgia, Remastered, Remastered+), effects (auto, light, medium, high, ultra, own choice), textures, quality, resolution of the picture, smooth edges. Below it "Each effect" with the nine of the world, and "Filter and weather" with filter, its strength, rain, bloom, sun rays, vignette and depth of field. Launcher: distant textures, measuring the computer, comparing the ways to play, graphics API, ReShade |
| Display | Anzeige | Both: mode (window, fullscreen, on a Mac also borderless), aspect ratio (automatic, original 4:3), FPS limit, FPS display. Launcher: size of the window, VSync, window of the launcher. Mac: Dock |
| Sound | Ton | Both: music, effects |
| Controls | Steuerung | Both: modern or original, sensitivity for controller, mouse and trackpad, invert camera, left-handed sticks, dead zone, vibration, button pictures and colours. Launcher: when the camera swings back, every key and button |
| Keybinds | Tastenbelegung | Game: keyboard, controller for riding, controller for menus, controller for extras (what has a key but no button at first), each a page. In the launcher they stand below Controls |
| Game | Spiel | Both: language, autosave, bar in the game, bar with a controller, larger texts, lettering of the speech bubbles, hints. Launcher: how to play (recommended, own, original), language of the launcher, logos, title pictures, Discord, updates, everything beside the program (only packaged) |
| Mods | Mods | Launcher only: add mods, the list of the mods (switch, move, delete), save sounds and texts, texture packs (choosing one also stands on Graphics), make textures with an AI, looks for ReShade on Windows, folders. In the game F8 loads the textures again |
| Collection, About | Sammlung, Über | Launcher only |

| Style | Picture | Textures |
|---|---|---|
| Original | coarse, as it used to be | of the disc |
| Nostalgia | sharp, no effects | of the disc |
| Remastered | sharp, no effects | a pack, the first one that is there if none is chosen |
| Remastered+ | sharp, with the effects | a pack, as above |

Remastered+, all effects and "Filter and weather" wait: the launcher shows their rows in grey with "coming", as the owner wants it, and the game leaves them out until `try_effects = on`, see the [plan](../../../../docs/effects-plan.md#how-an-effect-gets-to-the-players).
With it they show only where the renderer can do them (`effects_possible`). F4 changes between Original and Remastered, with that line also Remastered+, and keeps the textures that are chosen. Nostalgia is for players who love the old games and want them only sharper, so it
keeps its place in the menu.

## What each effect costs

In Autumn at 1920x1080 on a GeForce RTX 4070 SUPER, 2026-12-30. The [plan](../../../../docs/effects-plan.md) says how much a preset may cost at most:

| Cost | Effects |
|---|---|
| a lot | shadows and light from "high" on, grass with "ultra" |
| some | grass with "high", rain, air in Autumn |
| hardly any | everything else |

All effects of a preset together at the first stable of each game, 500 pictures a second in Autumn and 220 to 370 in the others, fewer pictures a second: light 2 to 8 %, medium 8 to 13 %, high 13 to 25 %. A filter costs up to 3 %, rain 3 to 6 %. The processor sets the limit there, not the graphics card.

## Usual in other games

| Setting | Here |
|---|---|
| Master volume, dialogue, interface | the sound code only tells music and effects apart |
| Choice of the monitor, brightness | missing, would fit into Display |
| Sharpening, FSR | missing, would fit into Graphics. FSR 1 first, see the roadmap |
| DLSS | a wish. Never in our packages, the launcher would fetch it from NVIDIA at the press of a button and only show it with an RTX card, see the roadmap |
| XeSS | not looked into |
| Strength of the vibration | missing, would fit into Controls |
| Size of the texts | "Larger texts" on the page Game |
| Colours for colour-blind players | missing |
| Distance of the camera, field of view | a wish in the roadmap |
| Subtitles | the dialogues are text anyway |
| Motion blur, camera shake, film grain | the games do not have them, so there is nothing to switch off |
| Aim assist, crosshair, damage numbers, difficulty, voice chat, server status | not in these games |
| Safe mode | "How to play: original" in the launcher, and a graphics API that fails is replaced at the next start |

## Where the ideas come from

Written for this project, with ideas from [game-ui-ux](https://github.com/gamedev-skills/awesome-gamedev-agent-skills)
and [Claude-Code-Game-Studios](https://github.com/Donchitos/Claude-Code-Game-Studios). Both are made for Godot, Unity and Unreal, so
nothing was copied. For the launcher: text of at least 18 pixels at 1080p and a contrast of 4.5 to 1, from the
[Xbox Accessibility Guidelines](https://learn.microsoft.com/en-us/xbox/accessibility/guidelines).
