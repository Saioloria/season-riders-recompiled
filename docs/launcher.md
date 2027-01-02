# Launcher

One program for all four games: four landscapes side by side, one for each season. The chosen one opens, the menu stands
to the right of them.

![All four discs are read: Autumn is open with its medal, the other three stand beside it, the menu has Ride, Saves, Disc, Settings and Quit](images/launcher.svg)

```powershell
make launcher                     # build and open it
```

The program is `season-riders-launcher.exe`. Its pictures and fonts lie next to it in the folder `launcher/`, copied from
`assets/launcher/` by the build. It starts without a border over the whole screen.

## What it does

| Entry | What it is for |
|---|---|
| Ride | continue the newest save or start a new game. The picture unfolds over the whole screen, then the game takes over |
| New game | goes straight to the choice of a rider, past the logos and the main menu. It is there as soon as a game has a save. The program starts with `--new` |
| Saves | continue any of them, import and export them, back up the newest, open the folder, or go to the game's main menu |
| Disc | load a disc from a drive, an ISO, a ZIP or a folder, read it again, or unload it |
| Settings | one set of pages for all games, see below |
| Quit | asks once more, also while a disc is being read |

Saved games lie in the folder the original uses, `%LOCALAPPDATA%\Star Stable 1\SaveGame` for Autumn, up to `Star Stable 4` for
Summer. Whoever has played before finds the old saves in the list.
On Linux and macOS these folders lie in the one of the launcher, `~/.local/share/Season Riders Recompiled` and `~/Library/Application Support/Season Riders Recompiled`.

**An old installation.** At the start and after a disc was read the launcher looks for saves in other places: on Windows in `Windows.old`, with other users and in the folders of Windows XP on every
fixed drive, elsewhere in the folders of Wine, CrossOver, Steam, Lutris, Heroic, Bottles and PlayOnMac or PlayOnLinux. It only counts what is not in the list yet. "2 old ones found" stands below "Saves" as long as the game has none of its own, and
"Take over 2 old ones" on that page copies them with their dates. The old files stay where they are. Tried with made-up folders on a Mac, not yet with a real old installation. On another disk or stick "Import" takes them.

**Everything beside the program.** This choice stands on the page Game of a packaged launcher, for a stick or a handheld. Saves, settings and the games that were read then lie in the folder
`Season Riders Files`: on Windows in the folder of the launcher, on macOS beside the app, on Linux beside the AppImage. It counts from the next start of the launcher. The settings are copied, the saves of the other
place are offered like those of an old installation, and each game has to be read there once. Photos still go to the pictures of the computer. Nothing is moved or deleted. Switching it off writes `off.txt` into the folder, and the usual folders count again.
The row is missing where nothing can be written beside the program, and on a Mac as long as the app was not moved after the download, because macOS then starts it from a passing place.
Tried on a Mac with a made-up package, the places of the Mac app and the AppImage only by the test.

**Another computer.** Export writes the saves of all four games into one ZIP file, without the backups. Import takes such a file on Windows, Linux or
macOS, and single `.sav` files too, such as those of an old installation. A saved game holds no folders and nothing about
the computer, and the game writes it the same way on every system. So far only Windows has been tried.

- The launcher sees from the content which game a file belongs to, see [files](game-notes/files.md#saved-games-sav). The disc of that
  game has to be read first, because the name of its folder comes from there.
- Nothing is overwritten. The same save is not taken twice, and another one of the same name becomes "NAME 2".
- The date stays, so "Ride" still continues with the newest one.

The strip of a game tells its state:

- **No disc**: a landscape of our own at night. While the disc is read, it paints itself in the colours of day
- **Read**: the title picture of the game, from the player's disc. It is grey until the game can be played or its strip is open. After an update all games are prepared again, one after the other. Those whose
  turn has not come yet say that they wait. One that could not be prepared does not hold up the others
- **Playable**: the title picture in colour, with a medal of the game on a ribbon

Ctrl+F or the field above the pages searches all settings, also by words such as "fullscreen" or "upscaling".

| Page in the settings | Content |
|---|---|
| Graphics | [style](graphics.md#styles), [texture pack](textures.md), [quality](controls.md#quality), resolution, smooth edges, sharpness far away, [comparing the ways to play and measuring the computer](#measuring-the-computer), [graphics API](graphics.md), [effects with ReShade](reshade.md) |
| Display | game in fullscreen or in a window, [aspect ratio](controls.md#window), size of the game's window (automatic: the largest that fits the screen well), FPS limit, VSync, FPS display, on a Mac [borderless and the Dock at the edge](controls.md#fullscreen-on-a-mac), window of the launcher |
| Sound | music and effects |
| Controls | walking and camera, sticks, vibration, white or coloured button pictures, every key and button |
| Game | how to play: the original (`--original`), recommended or your own choice, back to the recommended settings, language of the games and of the launcher (German or English), autosave, bar in the game, larger texts, comic or normal letters in speech bubbles, hints, Discord, updates, everything beside the program, the logos at the start (skipped by default), the title pictures sharpened or as on the disc |
| Mods | [mods](mods.md): add, switch, sort and delete them, save sounds and texts of the game. [Texture packs](textures.md): choose one, make one with an AI. [Looks for ReShade](reshade.md) on Windows |
| Collection | the map of Jorvik and the gold medals of the games that have been read |
| About | folder with the settings, crash reports, log, licence and thanks |

Grey rows with "coming" stand for what is still being worked on: Remastered+, each [effect](graphics.md#looks), [filter and weather](graphics.md#filter-and-rain), and the key for the next filter. They can be reached and found by the search, but nothing
happens when they are chosen. With `try_effects = on` in `controls.ini` they work, see the [plan](effects-plan.md#how-an-effect-gets-to-the-players).

Graphics, Display, Sound and Controls have "This page: reset" at their end as soon as something differs from the usual values. It asks once more and leaves keys and buttons alone.

![The settings: pages with icons on the left, the page for the controls on the right](images/settings.jpg)

Entries that say "coming" do nothing yet.

A mouse, the keyboard and a controller all reach everything, and the line at the bottom shows what to press, in the look of the
controller that was touched last. On a Steam Controller swiping over a touchpad chooses and pressing it confirms. As in the game, keys and mouse movements that arrive together with the controller are
ignored, because programs such as Steam double it.

| | Mouse | Keyboard | Controller |
|---|---|---|---|
| Choose an entry | point at it, click | arrow keys or W, A, S, D, then Enter or Space | directional pad or left stick, then the bottom button |
| Change the game | click its strip | left and right, Q and E | left and right, shoulder buttons |
| Change a value | arrows, or drag the bar | left and right | left and right |
| Change the page of the settings | click it | up and down, Q and E | up and down, shoulder buttons |
| Back | "Back" or the right button | Escape or Backspace | right button |
| Fullscreen | | F11, Alt and Enter | |

If Windows is set to show no animations, the launcher does not move either.

In fullscreen the graphics card may send the picture straight to the screen, past Windows. A tool for screenshots then only sees
the first picture. So borderless is the usual choice, and its window is one row higher than the screen, which keeps the graphics card
from treating it as fullscreen.

The launcher draws with OpenGL 3.3, on older graphics cards with 3.0. Without either it only asks in a plain window whether to ride, and
the settings are in the game. `SEASON_RIDERS_OPENGL=3.0` and `none` try both on any computer.

## Settings

Everything that belongs to a game is read from and written to `controls.ini` with the code of the runtime, so the launcher
and the settings inside the game always agree. [Controls](controls.md) describes the file. What only the launcher needs is in
`launcher.ini` in the same folder, and `launcher.log` there tells what the last start did.

Inside the project folder both files and the saves are in `build/user/`, as with `make run`. In the package for players they
are where the games keep them. `--user FOLDER` takes another folder.

## Measuring the computer

Before the first ride the launcher finds out what the computer can do. It comes by itself as soon as a game can be played, takes 25 to 35 seconds on our Mac and
180 at most, and "Later" ends it. Then nothing changes, and it comes again with the next start.

- The real game runs without a window and without sound, with a folder of its own. It starts a new game there, so no save of the player is touched.
- A box shows a small film out of it and a list. Each step gets a tick and its FPS.
- It tries steps from 50 % of the size without smooth edges to 200 % with 8x, in the size of the screen, and looks at the graphics card and the
  processor apart. The step it takes has to pass twice, with a reserve, because other places are dearer. On a screen of more than 1440 lines it stops at 100 %.
- At last it rides the same way once in each style and films it: 4 seconds with 60 pictures a second, about 1600 pixels wide, as JPEG files. They stay in the folder for settings below `measure/last/`,
  about 120 MB, until the next measurement. Nothing of them leaves the computer, and nothing like it is in our packages.
- "Automatic" for quality, resolution and smooth edges then means this step. With the FPS limit "monitor" a computer that is too slow for a fast monitor is
  held at 60. What the player chose is never changed.

After that comes "How do you want to play?" with the three [ways to play](controls.md#first-start). The ride plays there as a video in two of them at the same time, with a
line between them that is moved with the mouse, Q and E, the shoulder buttons or the right stick. P or the top button stops it, to look closely, also while changing to another way. With animations switched off in the system it stands still at first.

Below each stands how many FPS it reaches and in which size, and which one we recommend. The size is always that of the monitor, with the factor of the upscaling behind it if there is one, and the line at the bottom says the same in words. No number is
ever larger than the monitor, because nobody recognised it as their own.

"Compare the ways to play" and "Measure this computer" on the page Graphics open both again.

## When the game crashes

The launcher comes back and offers the report and another start. Reports lie in the folder `Crash reports` next to the settings,
the newest six are kept. A report is a text file and stays on the computer until somebody passes it on. It holds:

- version, engine build, form of the executable, what happened and at which address
- the function of the game, its registers and the last calls
- Windows, processor, memory and graphics card
- the settings and the last 80 lines of the log, without folders and without the names of saved games

The log of the last start is `<game>.log`, the one before `<game>-previous.log`.

## Reading a disc

The launcher starts `season-riders-recomp.exe install` in the background, which prints one line for each step:

1. Read: take the game out of the disc into `orig/`. A game that is there is only replaced once the new copy is complete and known.
2. Translate, if there is no code for this engine and this program yet.
3. Build `code.dll` for `season-riders-game.exe`, see [packages](packages.md).

**Unload** takes a game out of the launcher, to try how loading looks. It moves `orig/<game>/` to `orig/.unloaded/<game>/`
and touches nothing else: saves, the translation and the program stay. Until the game is loaded again, "Put the unloaded one
back" brings it back at once. After loading, the old copy is deleted. While a game is unloaded, the other tools do not find it
either.

Spring and Summer share an engine, so the second of them needs only the first step. Inside the project folder the
code goes to `build/code/`, and the compiler comes from `tools/player_tools.py`.

The [setup](setup.md) installs the launcher, and it [updates](updates.md) itself.

## Pictures from the games

The launcher ships none. After a disc has been read, it takes these from `orig/<game>/data.csa` on the same computer:

- the title picture, 512 x 512 pixels, stored narrower than it is shown
- the gold medals, 128 x 128 pixels. A flood from the outside removes the shadow that is painted around them
- the map of Jorvik with the region of the game in gold

A small neural network makes the title picture and one medal four times as large (`sharpen.c`). It is Real-ESRGAN's
`realesr-animevideov3`, 18 layers, and runs on the processor. The launcher keeps the result in
`orig/<game>/launcher.pictures`, so it moves and disappears together with the copy of the game. Never publish that file.
The owner allowed a few pictures that show the games, `AGENTS.md` names them. No other one is published.

## How it is built

| File in `launcher/` | Content |
|---|---|
| `main.c` | the way to the game and back |
| `window.c`, `events.c` | window, pointer, mouse, keys and controller |
| `scene.c`, `shaders/sky.frag` | the four strips, our landscapes, painting while a disc is read, unfolding |
| `ribbon.c` | the medal that falls in and swings |
| `menu.c`, `column.c`, `book.c` | the way through the pages, the menu, the settings |
| `parts.c`, `ui.c` | how an entry looks, what is chosen, soft scrolling |
| `draw.c`, `gl.c`, `pictures.c` | text and shapes, OpenGL 3.3, reading pictures |
| `archive.c`, `artwork.c`, `medals.c`, `sharpen.c`, `grid.c` | pictures from the player's disc |
| `textures.c`, `pack_maker.c`, `enlarge.c` | [texture packs](textures.md) with an AI |
| `pack_add.c` | adds what is dropped or chosen, and tells [mods](mods.md), texture packs and looks for ReShade apart |
| `mod_list.c` | the list of the mods: switching, sorting, deleting, and who covers whom |
| `game_files.c` | saves the sounds and texts of a game as a start for mods |
| `reshade_setup.c` | loads and sets up [ReShade](reshade.md) |
| `downloads.c`, `package.c` | loads files and checks their hash, reads ZIP files |
| `games.c`, `work.c`, `preferences.c` | games, saves and starting, reading a disc, `launcher.ini` |
| `saves.c`, `old_saves.c` | importing and exporting saves, and finding those of an old installation |
| `beside.c` | the folder beside the program: where it can be, and whether it counts |
| `trial.c`, `trial_page.c` | [measuring the computer](#measuring-the-computer): starting the hidden game and reading its result, and the two boxes |
| `rides.c` | plays the rides beside each other: threads decode a few pictures ahead, and both sides always show the same moment. If the computer is too slow for that, it shows every second or fourth picture |
| `phrases.c`, `script.c` | texts in both languages, test runs |
| `platform_windows.c`, `platform_posix.c` | what differs between Windows and the others: folders, drives, downloads, other programs |

Our landscapes are painted live by one shader. The files `autumn.png` to `summer.png` only hold black and white shapes: what
stands in front, leaves and snow, and the line of hills. They were drawn from free models, see [credits](../CREDITS.md).
Nothing in them comes from the games.

In a closed strip every rider has the same size and height. `arts` in `scene.c` holds where the rider sits in each picture. An
open strip shows the whole picture as in the game's own menu.

Logo, icons and pointer are ours too. [Design](design/launcher.md) shows them.

## Test runs

With `--seconds N` the launcher runs like a test run of the game: on a hidden desktop, on macOS with a hidden window and without sound, with simulated input, and it ends
after N seconds. It opens no folder, no web page and no window that asks for a file. A game that is started from it runs there too, for six seconds.

```powershell
season-riders-launcher.exe --seconds 10 --script FILE --shots FOLDER --user FOLDER --log FILE
```

Each line of a script has the time in seconds, a command and its values. X and Y count from 0 to 1280 and 720, whatever the
size of the window is. `size` needs `display = 1` in `launcher.ini`.

| Command | Effect |
|---|---|
| `move X Y`, `click X Y`, `press X Y`, `release X Y`, `wheel N` | the pointer |
| `key NAME` | presses a key, with SDL's name |
| `pad NAME`, `pad NAME VALUE`, `controller NAME` | presses a button of a simulated controller, moves a stick such as `rightx` from -1 to 1, changes its kind to `xbox`, `playstation`, `switch` or `steam` |
| `finger SIDE X Y`, `finger SIDE up` | puts a finger on the `left` or `right` touchpad of `controller steam`, from 0 to 1, or lifts it |
| `size W H` | size of the window |
| `trial`, `trial show`, `trial first` | measures the computer, opens the comparison, or lets the measurement come by itself as it does for players |
| `source PATH`, `import PATH`, `export PATH` | reads a disc, takes saves, writes all saves, without the window that asks for the file |
| `pack PATH` | adds mods, several with a vertical bar between them |
| `drop over`, `drop PATH`, `drop end` | holds files over the window, drops one after the other, and lets go |
| `speed` | writes the time for a frame to the log |
| `shot NAME` | saves a picture |
| `film SECONDS` | saves every picture for this long, as `film-0000.bmp` and so on. Between two of them always lies a sixtieth of a second, however long saving takes |

`--root FOLDER` takes another project folder. It needs `config/` and `runtime/code_part.c`, so a made-up one can stand
in for discs and games. If its `data.csa` files hold nothing, the launcher shows only our landscapes. The pictures in
`docs/images/` were made that way, except those that show the games.

`tests/test_launcher.c` checks the logic, reading an archive, cleaning a medal and the sharpening, all with made-up files.
`tests/test_old_saves.c` checks finding saves of an old installation. `tests/test_beside.c` checks where the folder beside the program is and when it counts. `tests/test_adding.c` checks adding mods, packs and looks, and that they stay when a disc is read again. `tests/test_prepare.c` checks reading a disc.
