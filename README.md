<p align="center">
  <img src="docs/images/banner.jpg" alt="Season Riders Recompiled: four painted landscapes, autumn, winter, spring and summer" width="100%">
</p>

<p align="center">
  The four single-player Star Stable games, Autumn, Winter, Spring and Summer Riders (Windows, 2007 to 2009),<br>
  as native programs with one launcher.
</p>

> [!IMPORTANT]
> **No game files are included.** You need your own copy of each game.
>
> **This is an unofficial fan project.** It is not affiliated with or endorsed by Star Stable Entertainment AB
> ([legal notes](LEGAL.md)).

## Play the old games on today's Windows

![The launcher: the four seasons side by side, with the menu for Autumn Riders on the right](docs/images/launcher.jpg)

The games' own code is translated to C and runs without an emulator. On top of it come:

- **Controllers**: Xbox, PlayStation 4 and 5 and Switch, with the matching buttons on the screen
- **Your own controls**: every key and every button can be changed
- **Modern picture**: fullscreen without a border and widescreen formats
- **More comfort**: sprinting on a key of its own, past dialogues to read again, a question before you leave without saving
- **Saves**: continue the newest one from the launcher, choose another or back one up
- **The original**: one switch turns every improvement off

## Status

There is no download yet. The first version for players will be 1.0.

| Game | Read its disc | Play |
|---|---|---|
| Autumn Riders | yes | yes, still being tested |
| Winter Riders | yes | planned |
| Spring Riders | yes | planned |
| Summer Riders | yes | planned |

A script has completed every quest and competition of Autumn. Nobody has played it from beginning to end by hand yet, and
most controller tests used a simulated one. Windows comes first, Linux and macOS later. The
[roadmap](docs/roadmap.md) has every step.

## Try it

For now you build it yourself, with your own discs as ISO or ZIP files in the folder `work/`:

```powershell
git clone --recurse-submodules https://github.com/Saioloria/season-riders-recompiled.git
cd season-riders-recompiled
make setup
make unpack
make lift
make launcher
```

[Development](docs/development.md) explains what you need and what each command does. The [launcher](docs/launcher.md) and the
[controls](docs/controls.md) have their own pages.

## How it works

1. The recompiler reads the game's program from your copy and turns each of its functions into C.
2. That code is compiled together with our runtime, which connects it to today's Windows.
3. Improvements are added on top, and each can be switched off.

The translated code comes from the game, so it stays on your computer and is never part of this repository. The same goes for
pictures: the launcher reads the title pictures from your disc and sharpens them on your computer. Until then it shows
landscapes of its own, like the ones on this page.

## Take part

Report a [bug](https://github.com/Saioloria/season-riders-recompiled/issues?q=is%3Aissue+label%3Abug) or look through the
[ideas](https://github.com/Saioloria/season-riders-recompiled/issues?q=is%3Aissue+label%3Aidea). Please never attach game files,
screenshots or translated code. The [rules](AGENTS.md) say how the project works, and [KICKSTART.md](KICKSTART.md) (German)
holds what is known about the games.

## Thanks and licence

A huge thanks goes to [fthomys](https://github.com/fthomys), whose recompilations made this one possible. Everyone else is in the
[credits](CREDITS.md).

The project's own code is under the [GPL-3.0-or-later](LICENSE). The licence does not cover the games.
