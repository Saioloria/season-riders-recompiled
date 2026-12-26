# Launcher

One program for all four games: a tack room at night, with the season of the chosen game behind the window.

```powershell
make launcher                     # build and open it
```

The program is `season-riders-launcher.exe`. Its pictures and fonts lie next to it in the folder `launcher/`, copied from
`assets/launcher/` by the build.

## What it does

| Thing in the room | What it is for |
|---|---|
| Four medals | choose a game. Only a game that can be started has its colours, the others hang there in grey. While a disc is read the colour rises from the bottom |
| Sign below the window | ride: continue the newest save. Without a disc it loads one |
| Leather book | saves: continue any of them, back one up, open the folder, or go to the game's main menu |
| Disc | load a disc, read one again, or unload one |
| Binoculars | picture: fullscreen, size of the window, the game's own behaviour (`--original`) |
| Cassette player | volume of music and effects |
| Bridle | controls: walking and camera, sticks, vibration, every key and button |
| Postcards | language of the games and of the launcher (German or English) |
| Lantern | light on or off |
| Horse head | about |

A mouse, the keyboard and a controller all reach everything. The button to press stands next to the chosen thing, in the
look of the controller that was touched last, and only there. The first press shows where the choice is. As in the game, keys
and mouse movements that arrive together with the controller are ignored, because programs such as Steam double it.

| | Keyboard | Controller |
|---|---|---|
| Walk | arrow keys or W, A, S, D, Tab | directional pad or left stick |
| Choose | Enter or Space | bottom button |
| Back | Escape | right button |
| Previous and next page of the menu | Q and E, Page Up and Page Down | shoulder buttons |
| Fullscreen | F11, Alt and Enter | |

If Windows is set to show no animations, the launcher does not move either.

## Settings

Everything that belongs to a game is read from and written to `controls.ini` with the code of the runtime, so the launcher
and the settings inside the game always agree. [Controls](controls.md) describes the file. What only the launcher needs is in
`launcher.ini` in the same folder, and `launcher.log` there tells what the last start did.

Inside the project folder both files and the saves are in `build/user/`, as with `make run`. Without a project folder they
are where the games keep them. `--user FOLDER` takes another folder.

## Reading a disc

The launcher starts `tools/install.py` in the background, which prints one line for each step:

1. Read: unpack the disc with `tools/unpack.py` into `orig/`. A game that is there is only replaced once the new copy is
   complete and known.
2. Translate with `tools/lift.py`, if this engine is not translated yet.
3. Build the program of that engine.

**Unload** takes a game out of the launcher, to try how loading looks. It moves `orig/<game>/` to `orig/.unloaded/<game>/`
and touches nothing else: saves, the translation and the program stay. Until the game is loaded again, "Put the unloaded copy
back" brings it back at once. After loading, the old copy is deleted. While a game is unloaded, the other tools do not find it
either.

Steps 2 and 3 happen only for engines whose config has `addresses`, so for Autumn at the moment. The other games are read
and then wait for their program. All of this needs the project folder after `make setup`. For players it will be done by
our own recompiler (M1 and M7).

## How it is built

| File in `launcher/` | Content |
|---|---|
| `main.c` | window, input, the way to the game and back |
| `scene.c`, `shaders/` | the room, the window, the landscapes and the rider |
| `flight.c` | the ride of the camera through the window when a game starts |
| `room.c`, `panel.c`, `ui.c` | labels in the room, the board with the menu, focus and walking |
| `draw.c`, `gl.c`, `pictures.c` | text and shapes, OpenGL 3.3, reading pictures |
| `games.c`, `work.c`, `preferences.c` | games, saves and starting, reading a disc, `launcher.ini` |
| `phrases.c`, `places.c` | texts in both languages, where things are |
| `script.c` | test runs |

The room is a rendered picture for each source of light: sky, sun, lantern and a soft fill. The shader mixes them live, so
a season, the flickering lantern and the light of the chosen thing need no new pictures. `room-mask.png` says which pixel
belongs to which thing. Pictures of light are stored as `(x / (1 + x)) ^ (1 / 2.2)`, which `decode` in `common.glsl` undoes.

The camera stands still until a game starts. Then it really moves: `assets/launcher/flight/` holds 54 rendered pictures, 30 for
each second, in which the window opens and the camera goes through it. `room-NN.jpg` is the light of the room, `day-NN.jpg`
has the light of sky and sun in red and green and what covers the window in blue, so season, lantern and grey medals work here
too. Between two pictures the shader moves both onto the present place of the camera, which keeps the ride smooth on fast
monitors, and blurs them along the way. The pictures themselves are sharp: rendered blur made the denoiser smear the medals.
They are read while they are needed. The landscape behind them is drawn live.

The pictures were made with Blender from our own models and free material, see [credits](../CREDITS.md). Nothing in them
comes from the games. The Blender scripts are not in the repository yet.

## Test runs

With `--seconds N` the launcher runs like a test run of the game: on a hidden desktop, with simulated input, and it ends
after N seconds. A game that is started from it runs there too, for six seconds.

```powershell
season-riders-launcher.exe --seconds 10 --script FILE --shots FOLDER --user FOLDER --log FILE
```

Each line of a script has the time in seconds, a command and its values. X and Y count from 0 to 1280 and 720, whatever the
size of the window is.

| Command | Effect |
|---|---|
| `move X Y`, `click X Y` | the pointer |
| `key NAME` | presses a key, with SDL's name |
| `pad NAME`, `controller NAME` | presses a button of a simulated controller, changes its kind to `xbox`, `playstation` or `switch` |
| `size W H` | size of the window |
| `source PATH` | reads a disc, without the window that asks for the file |
| `speed` | writes the time for a frame to the log |
| `shot NAME` | saves a picture |

`--root FOLDER` takes another project folder. It needs `config/`, `tools/install.py` and `.venv/`, so a made-up one can stand
in for discs and games. `tests/test_launcher.c` does this for the logic, `tests/test_install.py` checks the tool.
