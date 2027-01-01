# Recording

- [What is there](#what-is-there)
- [The launcher](#the-launcher)
- [Single pictures of a game](#single-pictures-of-a-game)
- [Every picture of a game](#every-picture-of-a-game)
- [A ride worth filming](#a-ride-worth-filming)
- [Old and new](#old-and-new)
- [Sound](#sound)
- [Into clips](#into-clips)

Paths to addresses, options and script commands are explained in `docs/development.md`. If something here disagrees with it, it wins.

## What is there

| To film | How | State on 2026-12-28 |
|---|---|---|
| Launcher | script command `film SECONDS` | works, frame by frame |
| A game, single pictures | script command `shot NAME`, `tools/play.py` | works |
| A game, every picture | script command `film SECONDS`, see [below](#every-picture-of-a-game) | works |
| Sound of a game | `tools/play.py --sound` | works, in a run of its own |
| The old side | `--original` | works |
| Places and points of the story | saved games of `tools/story.py` | Autumn only |

Before each session: is a build or another run going, how much space is free, are ffmpeg and ffprobe there.

## The launcher

```powershell
build\x64\Release\season-riders-launcher.exe --seconds 12 --script ride-out.txt --shots build\film\NAME\shots --user build\film\NAME\user --log build\film\NAME\log.txt
```

The commands stand in `docs/launcher.md` under "Test runs". A script for the strips, one season after the other:

```text
0.5 size 2560 1440
3 film 6
4.5 key Right
6 key Right
7.5 key Right
```

- `--user` is always a scratch folder. `size` needs `display = 1` in the `launcher.ini` in there.
- One `film` in each run. The numbers of the pictures go on through a second one, and the clip would jump.
- `--root FOLDER` with a made-up project shows only our own landscapes. That is the way to a video without anything of the games. `docs/launcher.md` says what the folder needs.
- Without a disc a landscape is shown at night. It gets the colours of day while a disc is read.
- If Windows shows no animations, the launcher does not move either, also in a film. Look at that setting if nothing moves, and leave it as it is: the owner changes it.
- `source PATH` films how a disc is read. The path never shows on the screen, but look at the pictures anyway.
- On Linux a test run needs a display of its own, as `tools/screen.py` makes it.

## Single pictures of a game

`shot` is enough for a thumbnail, for a comparison that stands still, and for a slow `zoom` in the storyboard:

```powershell
.venv\Scripts\python tools\play.py build\film\NAME\ride.txt --release --load --ride --saves build\story\valdale --size 2560x1440 --seconds 45 --folder build\film\NAME\new --setting quality=highest
```

The log names the size of each picture. If it is smaller than asked for, the hidden desktop is, so film in the size that it has.

## Every picture of a game

`shot` cannot do it: it waits for each picture, and the game goes on by the real clock while a picture is saved. The script command `film SECONDS` can. While it runs, time goes on by exactly one frame for each picture, for the game and
for our own animations (`runtime/film.c`). The pictures are in `shots/film/` as `film-00000.bmp` and so on, a second film of the same run goes on with the numbers. `tools/play.py` leaves them as they are:

```powershell
.venv\Scripts\python .claude\skills\trailer\scripts\clip.py build\film\NAME\new\shots\film build\film\NAME\clips\ride.mp4
```

Checked on 2026-12-28 in Autumn on macOS: five seconds are 300 pictures, and the horse ends where it ends without a film. Windows and `--verify` were not tried.

Traps:

- `key CODE MS` holds a key by the real clock. In a film use `press` and `release`.
- A thread that loads something still works in real time. Film places where everything has been loaded, two seconds after arriving at the earliest.
- `--frame-rate 240` with `clip.py --rate 240 --plays 60` is slow motion. Riding speed and jumps were the same from 30 to 400 FPS.
- `quality=auto` does not change while a film runs, so set the quality anyway.

## A ride worth filming

- Begin with `move 390 300`. `--load` is in the world after about 20 seconds.
- A simulated controller rides more softly than keys: `controller xbox`, then `pad lefty -0.6`. The pointer disappears with it too.
- The camera needs a second or two to settle after getting on or after a jump to another place. Right after `SetOrientationByObject` it is below the ground, so take a saved game of `tools/story.py` instead where there is one.
- The pointer turns the camera when it is near the edge of the window. Put it a little inside, and cut it off later or use a controller.
- Go to a place, ride a few steps, and go there again before filming. The first visit shows "You've discovered".
- Open ground for eight seconds of gallop, straight ahead after `SetOrientationByObject`:

  | Game | Object | What is there |
  |---|---|---|
  | Autumn | `global/WarpPoints/ScarecrowHill` | meadow up to red and yellow trees |
  | Winter | `global/WarpPoints/CapePoint_Stable` | snow field between hills |
  | Spring | `global/E3_Race_05/Race/StartPos` | flowers below trees, a fence after seven seconds |
  | Summer | `global/E4_Race_04/Race/StartPos` | meadow above a valley, free for ten seconds |

- A script holds 256 lines, in the order of time.
- No loading screen, no dialogue, no save point in the picture.

| `--setting` | For |
|---|---|
| `quality=highest`, `graphics=vulkan` | the best picture, and the same in every run |
| `autosave=off`, `hud=off`, `discord=off` | no messages, no numbers, nobody is told about it |
| `texture_pack=NAME` | sharper textures. Say in the end card or the description that an AI enlarged them |
| `interface=modern` | the slim bar |
| `try_effects=on` with `remastered_plus=on`, `effects_choice=own`, `filter=nostalgia`, `rain=light` | the effects, a filter, rain. Players cannot choose them yet, so a video shows them only if the owner asks for it |
| `button_pictures=coloured`, `buttons=playstation` | other buttons |
| `language=de` | texts in another language |

The bar at the bottom cannot be hidden yet. The modern one is smaller, or a small `zoom` in the storyboard cuts it off.

## Old and new

Both sides come from the same script, the same saved game and the same frame numbers.

| | Old | New |
|---|---|---|
| Options | `--original --size 800x600` | `--size 2560x1440 --setting quality=highest --setting texture_pack=NAME` |
| Input | keys only, `--original` turns the controller off | the same keys |
| Walking and camera on foot | as it was | add `--setting controls=original`, or both sides walk different ways |
| In the storyboard | `"scaling": "neighbor"`, tag "Original" | tag "Recompiled" |

- W is `0x11`, A `0x1E`, S `0x1F`, D `0x20`, Space `0x39`.
- Compare the place of the horse in both logs. A difference that grows means that something still goes by the real clock.
- Flowers, clouds, snow and breathing are never the same in two runs, also in the original. That is fine.
- The old side is the original as it was: 800 x 600, its own textures. Do not make it worse. Its frame rate was not limited to 30, so never show it as if it were.

## Sound

Sound needs real time, so it gets a second run with the same script, without `film`:

```powershell
.venv\Scripts\python tools\play.py build\film\NAME\ride.txt --release --load --ride --saves build\story\valdale --seconds 45 --folder build\film\NAME\sound --sound --setting music=0
```

- `music=0` leaves only effects, `effects=0` only music. Voices belong to the effects.
- The recording begins at the line "SDL plays the sound" of the log. The number in front of each line is in milliseconds, so the place of a step in `sound.wav` is the difference between both lines. Check it with a sound that can be seen, such as
  a landing after a jump, and move it with `from` or `at`.
- `analyse.py level sound.wav` shows whether anything is in it.
- Some recordings of the gallop crackle on the disc already.

## Into clips

`scripts/clip.py` turns the pictures of a run into one clip, nearly without loss and quick to cut, and makes a sheet. Look at the sheet, then at the clip in full size, moment by moment: a sheet of small pictures has hidden a smeared ride before.

One folder for each video:

```text
build/film/NAME/
  storyboard.json
  runs/       scripts of the runs and the commands they were made with
  clips/      one file for each clip, with its sheet
  sound/      effects, music and its licence
```
