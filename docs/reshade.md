# ReShade

[ReShade](https://reshade.me/) lays effects over the finished picture: sharpness, colours, light, film looks. The launcher fetches
it and switches it on and off: settings, page "Graphics", "Effects with ReShade". Nothing has to be installed before.

| Key in the game | |
|---|---|
| F9 | next look. It was F7 in older versions, and a ReShade that is already there keeps that key |
| F10 | effects on and off |
| Home | opens the menu of ReShade, where every effect can be changed |

Three looks are there from the start: `1 Clear`, `2 Rich` and `3 Evening`. New ones made in ReShade's menu belong into the
folder `Presets`.

Looks of other players are added on the page "Mods", or by dropping them onto the window of the launcher: `.ini` files with a look go to `Presets`, `.fx` and `.fxh` files to
`Shaders`. The same page chooses the look the game starts with. ReShade exists only for Windows, so there is nothing of it on the other systems.

## What is loaded

| | From |
|---|---|
| ReShade 6.9.1, the 64-bit version without add-on support | reshade.me |
| its standard effects | [crosire/reshade-shaders](https://github.com/crosire/reshade-shaders) |
| SweetFX | [CeeJayDK/SweetFX](https://github.com/CeeJayDK/SweetFX) |

The launcher checks each file against a hash. If the maker replaces a version, loading fails until we have looked at the new one.
Everything lies in the folder `ReShade` next to the settings, not in the folder of the game. Deleting that folder
removes it completely. ReShade's own log is `ReShade.log` there.

## How it works

`runtime/reshade.c` loads `ReShade64.dll` before our renderer starts and tells it its folder. The game then takes DirectX 12, which ReShade
finds by itself. The effects lie over everything, also over menus and button pictures. With `--original` ReShade stays
off.

Effects that need depth, such as shadows in corners, have not been tried.
