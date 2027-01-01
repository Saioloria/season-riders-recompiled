# Packages, nightly and releases

## What a player gets

```powershell
.venv\Scripts\python tools\package.py --version test     # build/package/
```

This makes a [setup](setup.md) and a ZIP with the same content, which runs from any folder. The names end with system and processor, such as `-windows-x86_64-setup.exe`:

| Part | Content |
|---|---|
| `season-riders-launcher.exe`, `launcher/` | the launcher with its pictures |
| `season-riders-game.exe` | the [program for players](development.md#the-program-for-players) |
| `season-riders-recomp.exe`, `config/` | reads and translates a disc, and what is known about the games |
| `clang/`, `runtime/`, `pcrecomp/` | a part of Clang, by address and checksum in `tools/player_tools.py`, and the headers for the translated code |

There is never translated code or a file of a game in it. `package.py` stops when it sees one, and `tests/test_setup.py` checks that too.

### The small Clang

`tools/small_clang.py` builds Clang and LLD 23.1.8 as one program that knows only the processor it runs on, on Windows 70 MB instead of 133 MB. That takes about an hour, so
`.github/workflows/compiler.yml` does it on GitHub for every system whenever the recipe changes, and keeps the results in the cache, where the nightly finds them. If the cache is empty, start the
workflow "Compiler" by hand and then the build again. On Windows a package works without the small one too: `player_tools.py` takes the larger one of llvm-mingw, so a package always works. To use the small one here,
download "small clang" with the name of your system from the last run into `build/small-clang/output`. On Linux make `bin/llvm` executable afterwards.

It compiles an engine in about 13 seconds instead of 7 on the development PC. The code it makes was compared with the original in Autumn and Winter, without a difference.

## Linux and macOS

There `package.py` makes an AppImage or a disk image, one for each processor (`tools/package_elsewhere.py`). They hold the small Clang too, so nothing has to be
installed to read a disc. That matters on Bazzite, SteamOS and other systems that cannot be changed. The AppImage has read Winter in an empty Ubuntu without a compiler, and that game runs. On a Mac with
a chip by Apple the app has read all four games in an empty home folder, without the tools of a developer in reach, each in about a minute. The app is not signed by Apple, so macOS refuses it at first. The [text for the downloads](../packaging/release-notes.md) says how to open it.

A fresh Linux or macOS has no headers of C, and those of Apple may not be passed on. `runtime/bare/` holds our own, with just what the translated code uses. The size of `jmp_buf` in there has to be
that of the system, `code_host.c` does not compile otherwise. `libSystem.tbd` only tells the linker the name of the library of macOS. The functions themselves come from `season-riders-game` when it
loads `code.so`. `runtime/code_names.def` lists the ones of ours, so that the linker keeps them in the program. Without a small Clang the recompiler takes an installed `clang` or `gcc` with the headers of the system.

`tools/try_compiler.py` tries a package without a game: its compiler builds the made-up program of `tests/test_recomp.c`, with no other compiler in reach, and `season-riders-game --version` has to take
the result. GitHub does this on every system. On Linux and macOS the launcher of the package then opens a file that is no disc: it has to find all its
folders and reject the file. To go the whole way with a real disc, start the package with `--seconds` and a [script](launcher.md) with `source FILE`, in a hidden display.

## On the player's computer

When the folder `clang/` lies next to the launcher, it is a package, otherwise it uses the project folder. Then:

1. `season-riders-recomp.exe install` unpacks the disc, translates the engine and compiles it to `code.dll`. Everything goes to `%LOCALAPPDATA%\Season Riders Recompiled`, about
   400 to 650 MB for each game. The folder of the launcher is never written to, unless the player wants [everything beside the program](launcher.md)
2. `code.dll` fits exactly one build of `season-riders-game.exe`. It carries a sum over that program, and `code.key` next to it does too. After an update
   the launcher sees that they differ and builds the games again by itself, with `install --again GAME`

## Nightly

`.github/workflows/build.yml` builds, tests and packs with every push, one job of a matrix for each system. A push to `main` then replaces the pre-release `nightly` on GitHub. It holds the packages of
all systems and the source with the submodule. If one system fails, there is no new nightly. It shows its date and commit as version, in the launcher under "About".

GitHub has no game, so a translation is never tested there. That is what `make smoke` is for, before a push.

## Release

A tag `v*` makes a release. Its text is the version's section of [CHANGELOG.md](../CHANGELOG.md) and then `packaging/release-notes.md`. A tag without a section stops
before the build. `tools/release_notes.py` puts the text together. The whole way is the skill `release`: the owner says "mach ein Release", sees version and text, and says yes.
