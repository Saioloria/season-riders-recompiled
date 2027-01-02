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

`make setup` creates `.venv/` with the Python packages from `requirements.txt`. `make` alone lists all commands. On macOS it brings CMake and Ninja too, and the compiler is the one of
Apple (`xcode-select --install`).

### On Linux

The same commands work. Examples on this page that start with `.venv\Scripts\python` are `.venv/bin/python` there, and programs have no `.exe`. Building needs Clang, CMake 3.28,
Ninja and the packages in `tools/box/packages.txt` (names of Ubuntu), running needs a driver for Vulkan.

**Bazzite, Silverblue, SteamOS and other systems that cannot be changed.** Nothing has to be installed there. If a build tool is missing and Podman or Docker is there, `make build` and
`make test` compile in a container by themselves. `tools/box/Containerfile` describes it, an Ubuntu 24.04 with everything in it, and it is built once, on the first use. The project lies at the same path
inside, so everything ends up in `build/` as usual. Only the compiler and `ctest` run in the container, the games run outside of it, with the real graphics card.

```sh
make build RELEASE=1 JOBS=4       # JOBS leaves the other cores free
make build RELEASE=1 BOX=1        # take the container although the tools are there
make box                          # a shell in it
```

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
| `data.csa`, `init.txt`, `*.ico` | game data, title and icon. The CD form looks for the icon on the disc |
| `Data/` | texts and help in English, where the game looks for them |
| `languages/<code>/` | texts and help in each language |

An installed game holds only one language, so the tool lists the others as missing.

## Translate

```powershell
make lift                         # ENGINE=2007-12 is the default
```

`tools/lift.py` drives pcrecomp and translates both forms of the executable, into `gen/<engine>/` and
`gen/<engine>-patched/`:

| File | Content |
|---|---|
| `functions.json` | all functions the analysis found. It is reused until the executable or the entry points change |
| `src/` | the translated code, one C function for each function of the game |
| `src/engine_info.c` | hash, entry point and addresses from `config/` for the runtime |
| `report.json` | errors, instructions without a translation, and gaps in the code |

The command fails if a function has an error or an instruction has no translation. A function the analysis missed goes
into `extra_entries` in `config/engine-<version>.json`. The other way round, a table that was read as code goes into `tables`.
Each build has such places because of short texts in the program: `ZAF`, the name of a country in its C library, has the same bytes as the address `0x0046415A`, and the analysis takes it for a pointer.

## Build and test

```powershell
make build                        # RELEASE=1 for the optimised program
make test
```

The program has 64 bits. The game keeps its 32 bits: its whole memory is one block of 4 GB at a fixed address, and `runtime/guest.h` turns its addresses into pointers. CMake and Ninja come from the
`PATH` or from Visual Studio, the compiler (Clang of llvm-mingw) is fetched once to `build/deps/compiler/`. Linux and macOS use their own. There is one program for
each engine build and form in `gen/`, for example `season-riders-2007-12-patched.exe`. It accepts only the executable it
was made from. `--help` lists its options.

`make launcher` builds and opens the [launcher](launcher.md).

`make run` starts the visible game in a window (`GAME=autumn FORM=patched`) and keeps its saved games in `build/user/`.

Besides the tools, the tests check parts of the runtime. `tests/test_settings.c` saves and loads `controls.ini` and
lets keys and buttons change places. `tests/test_texts.c` replaces names of keys in made-up texts of each language. `tests/test_device.c` checks when the controller gives way to
mouse and keyboard, and which keys count as doubled by Steam. `tests/test_touch.c` moves a finger over a touchpad. `tests/test_prompts.c` draws button pictures in a window that is never shown, as the player, a
test run and `--original` do, after another program has reset Direct3D's functions and the size has changed. It is skipped where our renderer finds no graphics card.
`tests/first_start.cmake` runs it once more as a file that Windows has never seen. These four still use functions of Windows and run only there, and so do `launcher`, `discord`, `game-fixes` and `tools`.

## The layer between game and system

The same code runs on Windows, Linux and macOS (`cmake/Game.cmake`). What the game asks of Windows is answered by `win32hle` of pcrecomp and by `runtime/host/`:

| File in `runtime/host/` | Answers |
|---|---|
| `machine.c` | loads the executable, gives every import an answer and starts the game |
| `guest.c` | memory, calls into the game, and stand-ins for our objects: the game holds an address of 32 bits, behind it is the pointer |
| `shim.h` | the macros for one function that the game calls |
| `objects.c`, `sound_objects.c`, `input_objects.c` | the methods of Direct3D, DirectSound and DirectInput, each passed on to `render9*.c`, `sound_device.c` and `input.c` |
| `pictures.c` | the 15 functions of Microsoft's D3DX: matrices, loading and saving DDS, the ground's shaders |
| `window.c` | the one window, its messages and the mouse, on SDL |
| `mac.c` | what SDL does not offer on a Mac: hiding the pointer of the system for certain, and telling a trackpad from a wheel. Empty elsewhere |
| `imports.c`, `paths.c` | files, folders, drives, text and dates. The game sees `G:` for its folder, `U:` for the player's data and `R:` for a disc |
| `elsewhere/` | the few functions of Windows that our own code uses, for Linux and macOS. The types come from the headers of mingw-w64 |

A method nobody has written stops the program with its name. `names.h` gives our code the window functions of `window.c` under their Windows names.

### The 32-bit program for comparing

`cmake --preset x86` and `cmake --build --preset compare` build the older 32-bit program with Visual Studio. It runs on the real functions of Windows, can draw with the card's own Direct3D 9 and has
what needs the machine code of the games: `--trace-graphics`, and `--verify` where it compares with that code. `SR_BUILD=x86` lets the tools use it. Players never get it, and it wants `d3dx9_28.dll` in the unpacked game.
GitHub does not build it, so a change in `runtime/` can break it without anybody noticing.

## The program for players

A download must not hold translated code, and players have no Visual Studio. So there is a second way to build, which runs on
their computer:

- `season-riders-game.exe` is finished and the same for all four games. It holds the runtime and no code of a game.
- `season-riders-recomp.exe` reads a disc, translates the engine and compiles it with Clang into `code.dll`. Nothing else is needed, no Windows SDK and no C
  library. On Windows program and code lie at fixed addresses, and `compile.c` links the code against the names the program exports (`runtime/code_names.def`). On Linux and macOS the system does that,
  when it loads the code.
- The program loads the code with `--code FILE`. `code_host.c` is its side, `code_part.c` the side of the code.

```powershell
.venv\Scripts\python tools\player_tools.py      # once, fetches the compiler to build/player
build\x64\Release\season-riders-recomp.exe compile gen\2007-12-patched --compiler build\player\clang --toolkit build\pcrecomp --runtime runtime
$env:SR_PLAYER = "1"      # tools/play.py then starts the game this way
```

On the development PC the small Clang compiles an engine in about 13 seconds. [Packages](packages.md) says how this reaches players.

## The recompiler in C

`recomp/` is the translator of pcrecomp in C, with everything around it that a player's computer needs. It writes the same files as `tools/lift.py`, byte for byte, in
less than a second instead of about 53. `tools/lift.py` stays the reference: a change to the translation is made in both, and this compares them for every engine and form:

```powershell
.venv\Scripts\python tools\compare_recomp.py
```

| Files in `recomp/` | Content |
|---|---|
| `program.c`, `decode.c`, `catalog.c`, `function.c`, `misplaced.c`, `tracer.c`, `frames.c` | read the executable and find its functions |
| `body.c`, `lift*.c`, `output.c`, `translate.c` | write them as C |
| `source.c`, `cabinet.c`, `inflate.c`, `digest.c`, `known.c` | read a ZIP, an ISO, a drive or a folder, take the game out of its installer and recognise it |
| `compile.c` | compile and link with Clang |
| `install.c`, `main.c` | the commands, see `season-riders-recomp` without options |

What our engines never use, such as MMX or a program with exports, stops the translation with an address and a message.

## Libraries and patches

CMake downloads SDL3 in a fixed version, checks its SHA-256 and links it statically (`cmake/Dependencies.cmake`). It stays
in `build/deps/`, which `make clean` keeps. To change the version, change the address and the hash there.

| Folder | Patches for | Applied by |
|---|---|---|
| `patches/pcrecomp/` | the submodule | `tools/toolkit.py`, to the copy in `build/pcrecomp/` |
| `patches/sdl/` | SDL3 | CMake, after the download |

A patch is a file from `git diff` with the reason above it. The number at the start of its name gives the order. The
submodule itself stays unchanged, and the tools refuse to run if it is not.

The patches so far:

| Patch | State |
|---|---|
| `0001-present-with-sdl3.patch` | drawing, keyboard, mouse and gamepad tested with SDL's dummy driver |
| `0002-win32hle-with-sdl3.patch` | the layer for Linux and macOS. All four games run with it on Linux and macOS |
| `0003-release-every-level.patch` | our own functions no longer stop the threads of the game, tested with 45 starts in which two of fifteen hung before |
| `0004-read-nan-of-msvc.patch` | `make check` can compare functions whose result is not a number |
| `0009-no-zero-before-a-heap-block.patch` | the game frees what it no longer needs. 44 changes of place in Autumn took 275 MB before, now about 20. Tested in all four games on Windows |

pcrecomp's code for DOS, NeXTSTEP and consoles still uses SDL2. It is not part of this project's build.

## Test runs

```powershell
make smoke                        # GAME=autumn
```

`--seconds N` turns a start into a test run. It uses a hidden desktop, simulated input and no sound, answers message boxes
with Cancel and stops after N seconds. Without a hidden desktop it does not start. If a picture is missing because the game shows no frames, the log
says which function it is in. `make smoke` runs the CD form without
and with a disc and the patched form this way and checks the logs, also whether a mouse click arrives in the game. The disc is simulated with `--disc`, which works only
in test runs. Logs and pictures are in `build/smoke/`. The pictures show the game, so they stay out of Git.

Every test run checks the pictures of buttons while they are drawn. The log says when one leaves the picture or lies on another
one, and with each `shot` it lists them with their places.

`tools/play.py --watch` and `tools/visit.py --watch` write a line for every picture into `watch.csv`: the place of the rider, angle and height of the camera, sticks, touchpads with their pressure, and the pointer of the mouse.
With it a camera that behaves oddly can be measured, also from a visit of a player.

`tools/play.py --sound` saves everything a run would play as `sound.wav`, without playing it. `tests/test_mixer.c` checks where
a sound is heard, how loud it is and that nothing clicks when that changes.

On Linux a test run gets a display of its own from `tools/screen.py`. Nothing of it appears on the desktop, and it knows neither the desktop's address nor its settings.

| `--screen` of `tools/play.py` | What it is |
|---|---|
| `gamescope` | X11 on the real graphics card. It is taken first |
| `xvfb` | X11 without a graphics card, for computers without gamescope. Vulkan needs lavapipe there |
| `kwin` | Wayland on the real graphics card, with the window manager of KDE |

Simulated input hides faults: a simulated window always has the focus. So `--hand FILE` moves a real mouse and presses real keys inside the hidden KWin (`tools/hand.py` lists the commands), and
`--scale 1.5` makes everything larger as a high resolution screen does. This turns the camera and rides a few steps:

```sh
.venv/bin/python tools/play.py --screen kwin --scale 1.5 --hand tests/hands/turn-camera.txt --release --load --saves FOLDER --seconds 32
```

`tests/hands/walk.txt` holds W, D, A, S and the arrow key long enough for the list of accents of Plasma Keyboard, which runs in the hidden KWin as well. All five have to move
the rider.

`--panel 74` takes away room at the bottom, as the panel of a desktop does (`tools/panel.py`). A window gets that smaller size before it is fullscreen, so the log has to show the full
height at `Direct3D device`.

These need `kscreen-doctor`, libei, GTK 3 with its layer shell and the Python packages `dbus` and `gi` of the system. Bazzite has them.

### Try something in a window

```powershell
.venv\Scripts\python tools\visit.py --load --ride
```

This opens the release build in a visible window, with sound and real input, and shows the log when it is closed. Saved
games stay in `build/visit/user/` for the next visit. `--load` loads the first saved game by itself (`--row 2` the second in the list), and with `--ride` the
rider then sits on the horse. F9 does that again at any time. `--saves FOLDER --fresh` starts with a copy of other saved
games.

A game in which the horse can be ridden needs some quests first. `tests/scripts/ready-to-ride.txt` makes one out of any
saved game: it presses a button of the game's own developer menu, which finishes these quests, gets off the horse and
saves.

```powershell
.venv\Scripts\python tools\play.py tests\scripts\ready-to-ride.txt --release --load --keep-user --seconds 40 --folder FOLDER
```

`tests/scripts/looks.txt` visits ten places of Autumn and saves each one with and without [the looks](graphics.md#looks), in the same moment. It needs such a game too, with `--load --ride --seconds 54`.

`tests/scripts/finish-game.txt` takes and completes all 146 quests one after the other, in 99 seconds, and saves at the end.
It needs a game in which the horse can be ridden. The command `script global/E1_Quest_L00_009.SetQuestState(2);` starts a
single quest, here a jumping competition.

`tools/story.py` makes six more, each with all earlier chapters done, the first quest of the next one taken and the horse at
another place. They are in `build/story/`, for `--saves`:

| Folder | Chapter | Place |
|---|---|---|
| `hillcrest` | 2 | Hillcrest |
| `valdale` | 4 | Valdale |
| `lighthouse` | 6 | first lighthouse |
| `marsh` | 8 | island in the marsh lake |
| `firgrove` | 10 | Firgrove |
| `end` | 11 | Jorvik stables |

```powershell
.venv\Scripts\python tools\story.py                 # those that are missing, about a minute each
.venv\Scripts\python tools\play.py SCRIPT --release --load --saves build\story\marsh
```

The saved games are read from and written to `user` in that folder. `--row 2` loads the second one of the list. `--load` and `--ride` work in `tools/play.py` too, and so do `--size 1920x1080` and
`--fullscreen`. `--language de` plays a copy of the game with the texts of another language. `--mods FOLDER` plays with the [mods](mods.md) in that folder. Each run makes its own copy and deletes it at the end, so several can run side by side.
Test runs do not ask how to play unless they have `--first-start`.

### Our own versions of functions

`hooks` in the engine's config names functions of the game that we replace. `make lift` builds the replacement in and keeps
the translated function next to it. `--original` runs the translated one. In a test run `--verify` runs both and compares
the results; `tools/play.py` passes both options on. The first five values that differ stand in the log. Numbers below 1.2e-38 do not count, because a `float` cannot hold them exactly.

### Scripts

A script plays the game in a test run:

```powershell
.venv\Scripts\python tools\play.py tests\scripts\first-steps.txt --release --seconds 75
```

Each line has the time in seconds since the start, a command and its values. Pictures and the log go to `build/play/`. A test run
shows 60 frames a second, or as many as `--frame-rate` says, and logs how long the game itself needs for a frame.

With `--repeatable` two equal runs give almost equal pictures, also from two builds, and a run takes as long as the computer needs, not as long as the clock says. Use it with `--load --ride`:

- Until the world appears the clock is the usual one, because the game loads beside its pictures. With the first picture of the world the clock jumps to a fixed time, moves by one frame with each picture from
  there on, and the random numbers of the game start from a fixed seed. `repeat.c` finds the function that sets it by its code, so no address is kept.
- The times of the script count from that moment. The game waits for the script before each picture.
- Begin with `0 move 640 300`. The pointer lies in the corner at first, and there the camera tilts.
- What is left: the camera is off by less than a pixel, and the flakes of Winter fall differently. In two games 0.05 to 0.07 % of the pixels differed by more than 24 of 255.

| Command | Effect |
|---|---|
| `move X Y` | puts the pointer at X, Y in the window |
| `drag X Y` | moves the mouse by X, Y |
| `click`, `down`, `up` | left mouse button, with `1` the right one |
| `wheel N` | turns the mouse wheel by N steps, away from the player with positive numbers |
| `swipe X Y` | two fingers on a trackpad by X, Y points, right and up with positive numbers |
| `key CODE [MS]` | presses a key for 100 or MS milliseconds. CODE is a DirectInput code such as `0x1C` for Enter |
| `press CODE`, `release CODE` | holds a key down and lets it go |
| `window_key CODE [MS]` | sends a key to the window as Windows does. CODE is a Windows code such as `0x57` for W |
| `pad NAME VALUE` | moves a simulated controller. NAME is SDL's name such as `a`, `dpup`, `lefty` or `lefttrigger`. A trigger is released with -1, a button with 0 |
| `finger SIDE X Y`, `finger SIDE X Y PRESSURE`, `finger SIDE up` | puts a finger on the `left` or `right` touchpad of `controller steam`, X and Y from 0 to 1 and down with larger numbers, or lifts it. PRESSURE is usually 0.1. Press `pad misc2` for the right or `pad touchpad` for the left one once with a pressure, afterwards half of it counts as a press too |
| `controller NAME` | plugs in a simulated controller: `xbox`, `elite` for the Elite 2, `playstation`, `switch` or `steam`. `off` pulls it out. `pad` moves the one plugged in last |
| `tremble VALUE` | 1 moves the pointer to and fro by one pixel all the time, 0 ends it |
| `size WIDTH HEIGHT` | gives the window another size |
| `fullscreen VALUE` | 1 fills the hidden screen, 0 goes back to the window |
| `title` | a double click on the title bar of the window |
| `shape VALUE` | 1 shows the picture in 4:3, 0 in the shape of the window |
| `focus VALUE` | 0 lets the game believe that another window is in front, 1 ends it. With 0 pictures go on, so that `shot` works. With 2 the game stands still, as it does in a real window |
| `close` | closes the window as the player does. The game then takes everything down itself, which the end of a test run skips |
| `battery VALUE` | 1 lets the game believe that the computer runs on its battery, 0 that it does not |
| `object NAME` | clicks on an object of the game by its name, even if it is not shown |
| `script TEXT` | runs a script of the game, such as `global/Horse.HorseBreak();` |
| `choose NAME` | moves the choice of the controller to an entry with this name |
| `mount` | sits the rider on the horse, as soon as no window such as a tutorial is open. Below an open one she would sit backwards |
| `tree`, `tree NAME` | lists all visible windows and what is below the pointer, or every object below the one with this name. `tree global` lists the whole world, with the place of each object and `hidden` for what is not drawn |
| `quests` | writes every task whose state changed since the last question: 0 not yet, 1 can be taken, 2 taken, 3 done and not yet told, 4 finished. It also names what is chosen in the open window, or `nothing` |
| `listen` | from here on the run also does what is added to the file `SCRIPT.more`, one command in each line and without a time, so that a program can look at the log and decide what comes next. `end` closes the game |
| `type TEXT` | types text |
| `shot NAME` | saves a picture |
| `compare NAME` | saves the same frame twice, `NAME-before` without [the looks](graphics.md#looks) and `NAME` with them |
| `film SECONDS` | saves every picture for this long into the folder `film` below the pictures. Between two of them always lies a sixtieth of a second, or what `--frame-rate` says, however long saving takes. The clock of the game and of our animations stands still meanwhile, `runtime/film.c` makes it. 64-bit program only |
| `looks TEXT` | sets the [looks](graphics.md#looks), effects only with `--setting try_effects=on`: a style (`original`, `original_plus`, `remastered`) or Remastered+ in a strength (`modern_light`, `modern_medium`, `modern`), a name from `controls.ini` with the number of its level, or several of them, such as `looks original_plus shadows 3 lamps 4 filter 2 filter_strength 1 rain 2`. Naming a style switches everything else off |
| `trial` | with `--setting try_effects=on`: runs the [computer test](graphics.md#as-much-as-the-computer-can-do), which test runs never start by themselves. The log names the times |
| `kinds VALUE` | 1 colours the world by [what it is made of](graphics.md#what-a-surface-is-made-of), 2 by [where grass grows](graphics.md#grass), 0 ends it |
| `measure NAME` | with `--setting try_effects=on`: writes into `NAME.csv` how many milliseconds the graphics card needs for a frame: without looks, with each one alone and with all of them. Nothing else may run meanwhile, and the camera must stand still. The looks take turns in 13 rounds of 20 frames, because the clock of a card changes all the time; `more` compares within a round, `least` and `most` hold the middle half of the rounds. It takes about 35 seconds, without a limit for the frame rate |
| `draws NAME` | writes every draw of the next frame with its states, textures and light into `NAME.csv` |
| `ways NAME` | writes every way to draw that the run has used so far into `NAME.csv`, for [the list](graphics.md#preparing-the-shaders) of what is prepared |
| `quality N`, `resolution N` | changes the setting, by its place in the list |
| `slow MS` | makes every picture slower, to see the quality go down |
| `stutter MS` | holds one picture back, to see the red spike in the FPS display |
| `crash` | crashes on purpose, to look at the report |
| `profile` | measures from here on where the time goes, `profile stop` ends it. The 32-bit program writes the result into the log, the 64-bit one into `log.txt.places`, and `python tools/places.py` names the functions and who called the driver. Only on Windows |

| File in `runtime/` | Task |
|---|---|
| `main.c` | start, check of the executable, stop at unknown addresses and crashes |
| `hook_*.c` | our own versions of functions of the game. `hook_controls.c` walks, rides and turns the camera with a controller |
| `mouse.c` | the mouse through SDL3. Messages of Windows no longer reach the game, it gets those made from SDL's events |
| `pointer.c` | the mouse pointer: free to leave the window, held only while the camera turns |
| `dock.c` | when the menu bar and the Dock of a Mac come and go in fullscreen |
| `view.c`, `focus.c` | reads the game's windows and walks through them with a controller |
| `interact.c` | finds people and things near the rider for a controller and aims at their place on the screen |
| `pages.c` | opens the game's windows as pages for a controller |
| `saving.c` | saving from the menu and by itself |
| `words.c`, `texts.c` | our words in seven languages, the language, pictures of keys in the game's texts |
| `graphics.c`, `quality.c` | what the computer can do, and the [quality](controls.md#quality) that fits |
| `settings_menu.c`, `draft.c` | the pages below "Options", and the changes that wait for "Apply" |
| `mods.c`, `mod_files.c` | [mods](mods.md): their files in place of those in the archive |
| `packs.c`, `texture_file.c`, `texture_key.c`, `images.c` | [texture packs](textures.md) in place of the game's textures |
| `pace.c`, `hud.c`, `notice.c` | the frame rate, its display with details, and short messages on the picture |
| `reshade.c` | loads [ReShade](reshade.md) |
| `crash.c` | writes a report when the game crashes |
| `effects.c`, `effects_things.c`, `effects_sun.c`, `effects_corners.c`, `effects_ground.c`, `effects_grass.c`, `effects_tracks.c`, `effects_snow.c`, `effects_halo.c`, `effects_air.c`, `effects_puffs.c`, `effects_finish.c` | the [looks](graphics.md#looks): what they share, what is remembered of the world, the sun and its maps, darkness in corners, the ground from above, grass, tracks, snow, the halos of lamps, what is in the air, what hooves throw up, and the finished picture with its filters |
| `film.c` | the one clock of the game and of our own code, and how it stands still for the script command `film` |
| `draw_list.c` | the list of draws for the script command `draws` |
| `measure.c`, `clip.c` | [measuring the computer](graphics.md#measuring-the-computer) for the launcher, and the films of a ride it makes |
| `photo.c` | the [picture without the bar](controls.md#a-picture-without-the-bar) |
| `trial.c` | the [computer test](graphics.md#as-much-as-the-computer-can-do) that chooses the strength of the effects |
| `bar.c`, `paint.c` | the [modern bar](controls.md#the-modern-bar), and shapes, icons and text drawn while the game draws |
| `wheel.c`, `caption.c` | the wheel menu for controllers, and lettering of our own in the font Sansita |
| `letters.c` | the keyboard on the screen, made of copies of the game's own buttons |
| `settings.c`, `settings_menu.c` | the settings, and their pages in the main menu, made of copies of the entry "Credits" |
| `words.c` | our own words in the seven languages, and the game's words from `Data\Word.pxw` |
| `menu_extras.c` | our additions to the game's menus. Their scripts begin with `recomp` and reach us through `hook_script.c` |
| `repeat.c` | the fixed start of a run with `--repeatable` |
| `start.c` | loads a saved game by itself for `--load` |
| `device.c` | decides whether the controller or mouse and keyboard are in use, and logs every change |
| `quest_log.c` | whole dialogues and completed quests in the quest window |
| `texts.c`, `font_pictures.c` | pictures of keys and buttons inside the game's texts. `hook_text.c` calls them before text is measured or drawn |
| `prompts.c` | draws the pictures of buttons from `assets/prompts/` |
| `game_fixes.c` | corrects [mistakes of the original games](game-notes/bugs.md). `hook_script.c` calls it for scripts and for objects that are missing |
| `engine.c` | finds objects of the game by name and sends them messages |
| `guest.h`, `host/` | [the layer between game and system](#the-layer-between-game-and-system) |
| `machine_flat.c`, `guest_flat.c`, `imports.c`, `input_direct.c` | the same for the 32-bit program for comparing |
| `touch.c` | turns a finger on a touchpad into a way, steps, a press or a direction |
| `watch.c` | writes camera and controller of every picture into a file |
| `input.c`, `controls.c`, `gamepad.c` | keyboard and controllers through SDL3. Keys reach the game as DirectInput keys, controllers through `hook_controls.c`. See [controls](controls.md) |
| `direct3d.c` | Direct3D: passed through, watched in test runs |
| `sound_device.c`, `mixer.c` | the part of DirectSound the game uses, on top of SDL3, and the mixer behind it |
| `sound.c`, `knock.c` | volume of music and effects, watched in test runs, and the two beats of a hoof for the setting of the effects |
| `display.c` | window and fullscreen, and the size of the picture while the game runs |
| `code_host.c`, `code_part.c`, `code_static.c`, `hook_list.h` | the [program for players](#the-program-for-players) and the code it loads |
| `api.c` | chooses [DirectX 12 or Vulkan](graphics.md) and takes the other one when it does not work |
| `render9.c`, `render9_resource.c`, `render9_draw.c`, `window.c` | [our own renderer](graphics.md#our-own-renderer) on top of SDL3 |
| `hook_math.c` | matrices, distances and the list sorted by depth, calculated faster |
| `hook_view.c` | sets the limits of [what the camera sees](game-notes/program.md#what-the-camera-sees) in very wide pictures |
| `shadow.c` | keeps the vertex buffers in normal memory, because reading them from the graphics card is slow |
| `discord.c` | shows the game on the player's [Discord](discord.md) profile |
| `trace9.c` | counts every call to Direct3D and its values, with `--trace-graphics` |
| `profile.c` | measures where the time goes |
| `original.c`, `hook_physics.c`, `steady_heap.c` | runs the original machine code beside ours and compares what both write, for `--verify`. For that the game gets memory whose addresses do not depend on chance |
| `test_run.c` | scripts and the end of a test run |
| `options.c`, `log.c`, `hash.c`, `hidden.c`, `computer.c` | command line, log, SHA-256, the hidden desktop of a test run, processor and memory |

## Read a crash report

```powershell
.venv\Scripts\python tools\where.py "crash.txt" build\x64\Release\season-riders-2007-12-patched.map
```

The build writes a `.map` next to each program with 64 bits. With the one of the same build the tool puts the name of our function behind every call.

## Check the translation

```powershell
make check                        # SAMPLE=300 SEED=1
.venv\Scripts\python tools\check_lift.py 00480F00
```

`tools/check_lift.py` runs the original bytes of a function in an emulated CPU and the translated function natively, with
the same random inputs, and compares registers, flags, the x87 stack and memory. Another `SEED` picks other functions.
Both sides calculate with 24 bits as the game does while it runs, `--precision 53` is the setting before Direct3D starts.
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
