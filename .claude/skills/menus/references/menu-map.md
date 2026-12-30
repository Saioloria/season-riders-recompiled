# Map of the menus

"Both" means game and launcher. A wish is not built before the owner says so.

## Pages, in this order

| Page | German | Rows |
|---|---|---|
| Graphics | Grafik | Both: style (Original, Original+, Remastered, Remastered+), effects (light, medium, high, ultra, own choice), textures, quality, resolution of the picture, smooth edges, each effect of Remastered+ on a page below. Launcher: distant textures, graphics API, winter mood, ReShade |
| Display | Anzeige | Both: mode (window, fullscreen), aspect ratio (automatic, original 4:3), FPS limit, FPS display. Launcher: size of the window, VSync, window of the launcher. Mac: Dock |
| Sound | Ton | Both: music, effects |
| Controls | Steuerung | Both: modern or original, sensitivity for controller, mouse and trackpad, invert camera, left-handed sticks, vibration, button pictures and colours. Launcher: when the camera swings back, every key and button |
| Keybinds | Tastenbelegung | Game: keyboard, controller, each a page. In the launcher they stand below Controls |
| Game | Spiel | Both: language, autosave, bar in the game. Launcher: how to play (recommended, own, original), language of the launcher, logos, title pictures, Discord, updates |
| Mods | Mods | Launcher only: add mods, make textures with an AI, folders. In the game F8 loads the textures again |
| Collection, About | Sammlung, Über | Launcher only |

| Style | Picture | Textures |
|---|---|---|
| Original | coarse, as it used to be | of the disc |
| Original+ | sharp, no effects | of the disc |
| Remastered | sharp, no effects | a pack, the first one that is there if none is chosen |
| Remastered+ | sharp, with the effects | a pack, as above |

Remastered+ is switched off until its effects are finished (`settings.unfinished`): grey in the launcher, missing in the game. F4 changes between the others, without Original+. Original+ is for players who love the old games and want them only sharper, so it
keeps its place in the menu.

## What each effect costs

In Autumn at 1920x1080 on a GeForce RTX 4070 SUPER, 2026-12-30. The [plan](../../../../docs/effects-plan.md) says how much a preset may cost at most:

| Cost | Effects |
|---|---|
| a lot | shadows and light from "high" on, grass with "ultra" |
| some | grass with "high" |
| hardly any | light up to "medium", shadows "light", grass "as before" to "medium", wind, tracks, snow up to "medium" |

On a wide meadow in Autumn all finished effects of a preset together: light 4 %, medium 5 %, high 13 %, ultra 36 % fewer pictures a second. In the deep snow of Winter light 6 %, medium 8 %, high and ultra 16 to 20 %.

## Usual in other games

| Setting | Here |
|---|---|
| Master volume, dialogue, interface | the sound code only tells music and effects apart |
| Choice of the monitor, brightness | missing, would fit into Display |
| Sharpening, FSR | missing, would fit into Graphics. FSR 1 first, see the roadmap |
| DLSS | a wish. Never in our packages, the launcher would fetch it from NVIDIA at the press of a button and only show it with an RTX card, see the roadmap |
| XeSS | not looked into |
| Dead zone of the sticks, strength of the vibration, sprint by pressing once | missing, would fit into Controls. The dead zone is fixed at 15 % |
| Size of the texts, colours for colour-blind players | missing. Together with the row above they would be a page "Accessibility" of its own |
| Distance of the camera, field of view | a wish in the roadmap |
| Subtitles | the dialogues are text anyway |
| Motion blur, camera shake, film grain, depth of field | the games do not have them, so there is nothing to switch off |
| Aim assist, crosshair, damage numbers, difficulty, voice chat, server status | not in these games |
| Safe mode | "How to play: original" in the launcher, and a graphics API that fails is replaced at the next start |

## Where the ideas come from

Written for this project, with ideas from [game-ui-ux](https://github.com/gamedev-skills/awesome-gamedev-agent-skills)
and [Claude-Code-Game-Studios](https://github.com/Donchitos/Claude-Code-Game-Studios). Both are made for Godot, Unity and Unreal, so
nothing was copied. For the launcher: text of at least 18 pixels at 1080p and a contrast of 4.5 to 1, from the
[Xbox Accessibility Guidelines](https://learn.microsoft.com/en-us/xbox/accessibility/guidelines).
