# Development

## What you need

- Windows 10 or 11
- Visual Studio or the Visual Studio Build Tools with "Desktop development with C++" (tested with Build Tools 2026).
  CMake and Ninja come with it
- Python 3.11 or newer (tested with 3.15)
- Your own copies of the games

Run all commands in the "Developer PowerShell for VS", so that `cmake` is found.

```powershell
git clone --recurse-submodules https://github.com/Saioloria/season-riders-recompiled.git
cd season-riders-recompiled
```

## Unpack the games

Put your copies into `work/`, then:

```powershell
py tools\unpack.py                # everything in work/
py tools\unpack.py D:\            # a CD drive, an ISO, a ZIP or a folder
py tools\unpack.py --check        # check the unpacked games again
```

Each game lands in `orig/<game>/`. The tool recognises the game and the form of the executable by the hashes in
`config/` and rejects everything it does not know. `--force` replaces a game that is already there.

| File | Content |
|---|---|
| `PXStudioEngine.exe` | the executable from the CD |
| `PXStudioEngine.patched.exe` | the patched executable, if there was one next to the ISO |
| `data.csa`, `init.txt` | game data and title |
| `Word.pxw` | the English texts |
| `languages/<code>/` | texts and help in each language |

An installed game holds only one language, so the tool lists the others as missing.

## Build and test

```powershell
cmake --preset x86
cmake --build --preset debug
ctest --preset debug
```

Use `release` instead of `debug` for the optimised program. The program is always 32 bit, like the games.
