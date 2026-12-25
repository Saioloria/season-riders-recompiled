# Development

## What you need

- Windows 10 or 11
- Visual Studio or the Visual Studio Build Tools with "Desktop development with C++" (tested with Build Tools 2026).
  CMake and Ninja come with it
- Python 3.11 or newer (tested with 3.15)
- GNU Make: `winget install -e --id ezwinports.make`
- Only for `make check`: a 64-bit GCC, for example `mingw-w64-ucrt-x86_64-gcc` from MSYS2. It is found in
  `C:\msys64`, on the `PATH` or through `RECOMP_CC`
- Your own copies of the games

```powershell
git clone --recurse-submodules https://github.com/Saioloria/season-riders-recompiled.git
cd season-riders-recompiled
make setup
```

`make setup` creates `.venv/` with the Python packages from `requirements.txt`. `make` alone lists all commands.

## Unpack the games

Put your copies into `work/`, then:

```powershell
make unpack                       # everything in work/
make verify                       # check the unpacked games again
py tools\unpack.py D:\            # a CD drive, an ISO, a ZIP or a folder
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

## Translate

```powershell
make lift                         # ENGINE=2007-12 is the default
```

`tools/lift.py` drives pcrecomp and writes everything to `gen/<engine>/`:

| File | Content |
|---|---|
| `functions.json` | all functions the analysis found. It is reused until the executable or the entry points change |
| `src/` | the translated code, one C function for each function of the game |
| `report.json` | errors, instructions without a translation, and gaps in the code |

The command fails if a function has an error or an instruction has no translation. A function the analysis missed goes
into `extra_entries` in `config/engine-<version>.json`.

## Build and test

```powershell
make build                        # RELEASE=1 for the optimised program
make test
make run
```

The program is always 32 bit, like the games. CMake comes from the `PATH` or from Visual Studio. Translated engines are
built as libraries if `gen/` has them.

## Check the translation

```powershell
make check                        # SAMPLE=300 SEED=1
.venv\Scripts\python tools\check_lift.py 00480F00
```

`tools/check_lift.py` runs the original bytes of a function in an emulated CPU and the translated function natively, with
the same random inputs, and compares registers, flags, the x87 stack and memory. Another `SEED` picks other functions.
Details are in `gen/<engine>/check.log`.

| Result | Meaning |
|---|---|
| `same` | no difference |
| `flags` | only flags differ where the function returns or calls. Compiled code does not read them there |
| `status word` | only x87 bits differ that the translation does not keep: stack position and exception flags |
| `full x87 stack` | differs only if the caller already has a value on the x87 stack and the function needs all eight places |
| `fragment` | a piece of a larger function that cannot run without its stack |
| `needs runtime` | uses exception handling, which this test does not have |
| `known` | explained in `known_differences` in the engine's config |
| `different`, `error`, `missing` | has to be looked at. The command fails |
