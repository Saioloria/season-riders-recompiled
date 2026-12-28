---
name: trailer
description: Plans, records, cuts and checks videos of Season Riders Recompiled - trailers, teasers, clips that compare old and new, videos for a release, short upright clips, loops. Films the real launcher and the real games in hidden runs, cuts from a storyboard in the project's own style and never publishes anything. Use when the owner wants a video, a trailer, a teaser or a clip, wants to show the project to somebody in motion, has an example video or recordings of their own to work with, or wants an existing video changed, in English or German, such as "mach mir einen Trailer", "Video für Discord", "zeig alt gegen neu als Video", "kurzer Clip vom Schnee", "Teaser", "sowas wie in dem Video hier". Not for single pictures and icons, use style for those.
---

# Trailer

After the skill showcase-video of [fthomys](https://github.com/fthomys/skills) (MIT, see `LICENSE`), changed for this project.

A trailer shows the real thing doing what is claimed, in as little time as possible. Talk German with the owner. Texts in the video are English,
because the repository is, unless they want another language.

## Rules that come first

| Rule | What it means here |
|---|---|
| Recordings show the games | clips, pictures and finished videos never go into Git, a release, the page in `site/`, an issue or another AI service. Everything is made in `build/film/NAME/` |
| Publishing is the owner's step | never upload or post. Before they do, say in one line what in the video belongs to the makers of the games: pictures, music, voices |
| Music and voices of the games | not in a video that is to be published, unless the owner decides it knowing that it can be blocked |
| The name | "Star Stable" appears only in a description, never as a title, logo or thumbnail |
| The end card | always says "Unofficial fan project. You need your own copy of each game." |
| Only true things | what is claimed stands in `README.md` or under "What is there" in `docs/roadmap.md`. What stands under "To be tried by a person" is only claimed after the owner has said that they saw it work. While there is no release, write "nightly" and no date |
| Nobody notices the work | hidden runs only, as `AGENTS.md` says. No window, no sound, and at most two cores while the owner is at the computer |

If the owner worries about the rights, offer the version that needs nothing of the games: launcher, landscapes, logo and icons are ours, see
[scenes](references/scenes.md#a-teaser-with-nothing-of-the-games).

## Where to start

| The owner has | Start with |
|---|---|
| one sentence, such as "mach mir einen Trailer" | the plan in [scenes](references/scenes.md). It is made for this. Change it to what is new |
| an example video | take it apart first, [example](references/example.md) |
| recordings of their own | `analyse.py video`, look at all sheets, plan around the best ones |
| a finished video to change | name what is weak, with the time it happens, and change that |
| a precise order | follow it |

## 1. Brief

These are known, do not ask for them:

| | |
|---|---|
| Name | Season Riders Recompiled |
| Logo | `assets/launcher/logo.png`, the horseshoe alone is `docs/design/logo/3-horseshoe.png` |
| Font, colours, shapes | `docs/design/style.md`. The scripts here use them by themselves |
| Address | github.com/Saioloria/season-riders-recompiled |
| Not wanted | what stands under "Turned down" in `docs/design/style.md` and in `.claude/memory/feedback-launcher.md`: nothing that looks like a toy, no soft gradients, no second push in the middle of a movement |

Ask at most three questions, in one go, each with a recommended answer, and only if a wrong guess would cost a recording round: where it will be shown,
which music, what must not appear. If the owner is away or says "mach einfach", take the defaults and list them at the end: 16:9 in 2560x1440 with 60 frames a
second, about 45 seconds, no music of the games, no end of any story.

## 2. Story

Write a table before recording: time, what is seen, text, how it is recorded. Show it in a few lines if the video is longer than about 20 seconds.

- **The first three seconds** show the strongest picture, not the logo. Here that is the line between old and new, or a gallop.
- **One statement for each scene**, at most seven words, in the words of a player.
- **Show, then say.** Every claim is visible in the same moment.
- **Calm, fast, calm.** Longer scenes explain, a run of short ones shows how much there is, the end card stays for five seconds or more.
- **All four seasons**, not only Autumn, but only what was really tried in each game.
- **No scene twice.**

## 3. Record

Read [recording](references/recording.md) before the first run. In short:

- The launcher films by itself, every picture, with the script command `film`.
- The games save single pictures. Filming every picture of a game needs a small addition to the test runs, described there. Look first whether it has been
  made: `docs/development.md` then lists `film` among the script commands.
- Small first: 1280x720, a sheet of 16 pictures, correct the ride, then full size.
- Look at the free space. A minute in 2560x1440 is 53 GB as single pictures and well below 1 GB as a clip.

```powershell
.venv\Scripts\python .claude\skills\trailer\scripts\clip.py build\film\NAME\shots build\film\NAME\clips\ride.mp4
```

makes a clip out of the pictures, checks that none is missing, saves a sheet beside it and deletes the pictures.

## 4. Cut

One JSON file describes everything, the [storyboard](references/storyboard.md).

```powershell
$cut = ".claude\skills\trailer\scripts\showcase.py"
uv run .claude\skills\trailer\scripts\analyse.py beat MUSIC.wav    # tempo and first beat, before planning lengths
uv run $cut check STORYBOARD.json                                 # what is missing, too short, too wide or too brief to read
uv run $cut stills STORYBOARD.json LOOK.jpg
uv run $cut render STORYBOARD.json DRAFT.mp4 --draft
uv run $cut render STORYBOARD.json TRAILER.mp4
uv run $cut thumbnail STORYBOARD.json THUMBNAIL.jpg
uv run $cut fit TRAILER.mp4 FOR-DISCORD.mp4 --mb 20
```

- `uv` fetches Pillow and numpy by itself. Without it: `.venv\Scripts\python -m pip install pillow numpy` and that Python instead. ffmpeg has to be there. If
  something is missing, tell the owner before installing it.
- Drawing runs one scene at a time with the lowest priority. `--jobs 6 --fast` is for when nobody is at the computer. Nothing is recorded or built meanwhile.
- **Lengths in beats.** With `beat` set, scenes last whole beats, and big changes fall on the first beat of a bar. Without music, use whole and half seconds.
- Each scene names its `season`. The brush stroke, the line of a comparison and pressed keys then have its colour.
- Text stays off faces and off the horse.

## 5. Sound

- Hooves and wind make it real, music carries it. Record them apart, see [recording](references/recording.md#sound).
- Music that may be published: the owner's own, bought, or under a licence that allows it, such as CC0 or CC BY with the name on the screen or in the
  description. Keep the licence text beside the file. Always say which music is in the video and whether it may be published.
- You cannot hear. Measure loudness, silence and beat, and say that nobody has listened to it yet.

## 6. Check

Look at the finished file, not at the plan:

1. A sheet with a picture every second. Read each text for spelling, cut edges and contrast.
2. Around each cut: no black picture, no old scene for one frame, no menu, no loading screen, no pointer that was not meant.
3. No name of a saved game, no path, no FPS display, no message of the autosave.
4. Each claim against `README.md` and the roadmap, addresses letter by letter.
5. The rules at the top, one after the other.
6. Length, size, frame rate, loudness about -14 LUFS.
7. `git status` shows nothing of it.

Repair and render again rather than hand over with excuses.

## 7. Hand over

- `make clean` deletes `build/`. So copy the finished video, thumbnail, storyboard and scripts of the runs to a folder outside the repository, such as
  `Season Riders\NAME` in the owner's folder for videos. The clips go with them if there is room.
- Say in a few lines, in German: where it is, how long it is, which defaults you took, which music is in it, what nobody has checked.
- Offer a version that fits where it will be sent, a title and a description. The description names the four games, says that this is an unofficial fan project
  that brings no game files, and links the repository.
- If a video ends up in the README or on the page after all, the owner has to say so for exactly this one. Then `AGENTS.md`, `LEGAL.md` and `docs/ai.md` change in the same commit.
