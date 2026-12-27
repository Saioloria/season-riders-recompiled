# Packages, nightly and releases

## What a player gets

```powershell
.venv\Scripts\python tools\package.py --version test     # build/package/
```

This makes a [setup](setup.md) and a ZIP with the same content, which runs from any folder:

| Part | Content |
|---|---|
| `season-riders-launcher.exe`, `launcher/` | the launcher with its pictures, and DXVK |
| `season-riders-game.exe`, `.map` | the [program for players](development.md#the-program-for-players), and the addresses the translated code is linked against |
| `tools/`, `config/`, `runtime/`, `pcrecomp/` | what reads and translates a disc, and the headers for the translated code |
| `python/`, `clang/` | a part of Python and of Clang, by address and checksum in `tools/player_tools.py` |

There is never translated code or a file of a game in it. `package.py` stops when it sees one, and `tests/test_setup.py` checks that too.

## On the player's computer

The launcher takes the packed tools when `python/python.exe` lies next to it, otherwise the project folder. Then:

1. `tools/install.py` unpacks the disc, translates the engine and compiles it to `code.dll`. Everything goes to `%LOCALAPPDATA%\Season Riders Recompiled`, about
   500 to 700 MB for each game. The folder of the launcher is never written to
2. `d3dx9_28.dll`, which the games need and Windows does not have, is taken from the DirectX setup on the player's own disc
3. `code.dll` fits exactly one build of `season-riders-game.exe`. It carries the time stamp of that program, and `code.key` next to it does too. After an update
   the launcher sees that they differ and builds the games again by itself, with `install.py --again GAME`

## Nightly

`.github/workflows/build.yml` builds, tests and packs with every push. A push to `main` then replaces the pre-release `nightly` on GitHub. It holds the setup, the
ZIP and the source with the submodule. It shows its date and commit as version, in the launcher under "About".

GitHub has no game, so a translation is never tested there. That is what `make smoke` is for, before a push.

## Release

A tag `v*` makes a release. Its text is the version's section of [CHANGELOG.md](../CHANGELOG.md) and then `packaging/release-notes.md`. A tag without a section stops
before the build. `tools/release_notes.py` puts the text together. The whole way is the skill `release`: the owner says "mach ein Release", sees version and text, and says yes.
