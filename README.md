# Season Riders Recompiled

The four single-player Star Stable games (Autumn, Winter, Spring and Summer Riders; Windows, 2007 to 2009) as native
programs in one launcher. The games' own code is translated to C and runs without an emulator.

> [!IMPORTANT]
> **No game files are included.** You need your own copy of each game.
>
> **This is an unofficial fan project.** It is not affiliated with or endorsed by Star Stable Entertainment AB
> ([more](LEGAL.md)).

## Status

Autumn runs, with a launcher, saves and controllers. A script has completed all of its quests and competitions, but nobody has
played it from beginning to end by hand yet. There is nothing to download.

| Game | Engine build | Status |
|---|---|---|
| Autumn Riders | `2007-12` | runs, still being tested |
| Winter Riders | `2008-06` | planned |
| Spring Riders | `2008-11` | planned |
| Summer Riders | `2008-11` | planned |

Windows comes first, Linux and macOS later. The [roadmap](docs/roadmap.md) has every step.

## How it works

1. The recompiler reads the game's program from your own copy and turns every function into C.
2. That code is compiled together with our runtime, which connects it to today's Windows.
3. Improvements such as widescreen or controllers are added on top, and each can be switched off.

The translated code comes from the game, so it stays on your computer and is never part of this repository.

## Build

```powershell
git clone --recurse-submodules https://github.com/Saioloria/season-riders-recompiled.git
cd season-riders-recompiled
make setup
make unpack      # with your own copies in work/
make lift
make launcher
```

[Development](docs/development.md) explains what you need and every step.

## More

- [Launcher](docs/launcher.md) and [controls](docs/controls.md)
- [Roadmap](docs/roadmap.md) and [changelog](CHANGELOG.md)
- [Ideas](https://github.com/Saioloria/season-riders-recompiled/issues?q=is%3Aissue+label%3Aidea) and
  [bugs](https://github.com/Saioloria/season-riders-recompiled/issues?q=is%3Aissue+label%3Abug)
- [Rules for working on the project](AGENTS.md)
- [What is known about the games](KICKSTART.md) (German)
- [Credits](CREDITS.md) and [legal notes](LEGAL.md)

## Licence

[GPL-3.0-or-later](LICENSE). It covers this project's code, not the games.
