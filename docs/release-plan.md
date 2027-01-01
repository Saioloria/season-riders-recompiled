# Plan for the first stable version

For people who loved these four games as children. They put their old disc in, and the game is there again: the same pictures, the same music, the same
story, only sharp, fast and without the old faults, on Windows, Linux and macOS, at a desk or on a handheld. Whoever wants more takes larger textures or
mods. Nothing else is promised.

[Effects and shaders of our own](effects-plan.md) are a project of their own and are not touched here.

## Contents

| | Step | What the player notices | State |
|---|---|---|---|
| 1 | [Effects out of the way](#1-effects-out-of-the-way) | nothing unfinished in the menus | done |
| 2 | [Widescreen](#2-widescreen) | the picture fits the screen | done, 21:9 and wider as an experiment |
| 3 | [Rules for gaps and places](#3-rules-for-gaps-and-places) | menus look tidy | |
| 4 | [Controller](#4-controller) | plays like a game made for it | begun |
| 5 | [Handheld](#5-handheld) | can be read and played on a small screen | |
| 6 | [Speed and the FPS display](#6-speed-and-the-fps-display) | no stutter, and if there is one, it can be seen | done, the real window at 120 Hz waits |
| 7 | [The computer is measured](#7-the-computer-is-measured) | the right settings from the start | done, only tried on this Mac |
| 8 | [Three ways to play](#8-three-ways-to-play) | Original, Nostalgia or Remastered | done |
| 9 | [Mods](#9-mods) | textures, files and looks of one's own | done, ReShade waits for Windows |
| 10 | [Original is the original](#10-original-is-the-original) | the game of 2007, unchanged | done, comparing with the real game waits for Windows |
| 11 | [Remastered everywhere](#11-remastered-everywhere) | larger textures on Linux and macOS too | |
| 12 | [Every game to its end](#12-every-game-to-its-end) | no quest that cannot be finished | |
| 13 | [For people who love old games](#13-for-people-who-love-old-games) | the small things | begun |
| 14 | [No known fault](#14-no-known-fault) | issues at zero | |
| 15 | [The first hour](#15-the-first-hour) | from the disc to the first ride without a question | |
| 16 | [Release](#16-release) | version 1 of the stable line | |

## How the work goes

1. One step after the other, in this order. A step has a goal, points with a number, and a proof.
2. A point is ticked only when it was seen working in all four games. "Built" is not "done".
3. The next step begins when the proof of the last one is there. When a proof fails: find the cause, repair it, run the same proof again. After three
   attempts the way itself is questioned.
4. What only a person or another computer can prove goes to [What waits](#what-waits), and the work goes on.
5. At the end of each step comes a look with the eyes of a player:
   - Is the thing where one would look for it, or is it in the way there? This is asked for every picture of a button.
   - Are the gaps even, and does nothing touch or cover a text?
   - Does it work with the mouse, the keyboard and the controller, in a window, in fullscreen and at 1280x800?
   - What happens when it is switched off, pressed twice, or stopped in the middle?
   - Would somebody who knows the game from their childhood like it, or does it get in the way of the old feeling?
6. Every finished part is committed on its own. Nothing is pushed or closed before the owner says so.

## What others do

Looked up on 2026-12-31. Taken over is only what fits these games.

| From | What | Here |
|---|---|---|
| [Red Dead Redemption 2](https://shacknews.com/article/108118/xbox-one-controls-red-dead-redemption-2) | on the horse a tap changes the speed, holding keeps it, the left shoulder button opens a wheel, a button of its own gets on and off | wheel and triggers are there. Sprinting without holding is 4.3. Calling the horse and feeding it from the directional pad are ideas for [later](#later) |
| [Hogwarts Legacy](https://progameguides.com/hogwarts-legacy/how-to-skip-dialogue-in-hogwarts-legacy/) | one button skips what is said, and the hint stands at the edge | 4.2 |
| [Steam Deck](https://partner.steamgames.com/doc/steamdeck/compat) | everything with the controller, also in a launcher and when typing a name; no pictures of keys while a controller is used; letters of at least 9 pixels at 1280x800, better 12 | 4.5, 4.8, 5.1 |
| Xbox, [text](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/101) and [input](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/107) | lines 1.5 apart in texts to read, larger texts as a choice, nothing has to be held for long | 3.1, 4.3, 5.2 |
| [Android](https://developer.android.com/games/sdk/game-controller/recommended-practices) | pictures of buttons beside what they do, always those of the controller in the hand | 3.3 |
| [Proximity](https://www.nngroup.com/articles/gestalt-proximity/) | what belongs together stands closer than what does not | 3.1 |
| [Hero's Tail Recompiled](https://github.com/fthomys/heros-tail-recompiled) | measures the computer in the real game and compares both looks; everything in one folder; skipping by holding | 7, 8.2, 15.5, 4.2 |
| [Unleashed Recompiled](https://github.com/hedge-dev/UnleashedRecomp) | hints can be switched off; what does not fit the old game is left to mods; known faults are listed openly | 13.4, 9, 15.4 |
| [Zelda 64: Recompiled](https://github.com/Zelda64Recomp/Zelda64Recomp) | mods are dropped onto the window; dead zone of the sticks; little delay | 9.3, 4.9, 6.5 |

## 1. Effects out of the way

- [x] 1.1 They are grey in the launcher, missing in the game, and an old settings file does not turn them on

## 2. Widescreen

Goal: 16:9 and 16:10 are supported. 21:9 and wider is offered as an experiment, because nobody can try it on a real screen.

- [x] 2.1 Menu, scene, dialogue, seven windows, world and pause in 4:3, 16:9, 16:10 and 21:9, all four games
- [x] 2.2 The horse that waits beside the new rider no longer shows at the edge
- [x] 2.3 The settings call everything wider than 16:9 an experiment
- [x] 2.4 32:9 in Spring: fence, horse, trees and ground in the distance are missing. Written into the known faults, not repaired

## 3. Rules for gaps and places

Goal: whatever we draw follows the same few rules, so that nobody has to decide it anew.

- [x] 3.1 A skill `spacing` with the owner's rules: 100 % between two objects, 150 % between the lines of a text to read. Beside them the rule of
  proximity: a button and its word are one object and stand closer together
- [x] 3.2 Named sizes in the code instead of a number at each place, for the game and the launcher
- [x] 3.3 All places in the game that draw a picture of a button or a text of ours follow them
- [x] 3.4 The launcher: every page at 1280x800 and in full size, in German and English

Proof: pictures before and after of every page, looked at one by one. Nothing touches, nothing covers a text.

## 4. Controller

Goal: from the logo to the last quest without mouse and keyboard, and nobody has to think about it.

- [x] 4.1 Start finishes the page for a new rider from anywhere
- [x] 4.2 The right button held skips a dialogue and stops at a question. The hint stands below the window
  - [x] no frame takes longer than two usual ones while a whole dialogue is skipped
  - [x] a question is never answered by it, and a button that was held before the dialogue does nothing
  - [x] the same with the space bar held
- [x] 4.3 Pressing the left stick keeps sprinting until the rider stands. The button can be changed in the game and in the launcher
- [x] 4.4 No pictures of buttons on a page that fades out or loads
- [x] 4.5 Every page once with the controller only: main menu, load, options, question, shop, bag, rider, horse, quests, medals, help, map, wheel, pause,
  competition ([#19](https://github.com/Saioloria/season-riders-recompiled/issues/19))
- [x] 4.6 In a question a white frame shows the chosen answer, and the bottom button stands above it, whichever answer it is
- [x] 4.7 The tutorials speak of the buttons, not of clicking and the cursor, in all seven languages
- [x] 4.8 The launcher can be used with the controller alone. Only the window that asks for a disc or a file belongs to the system
- [x] 4.9 A choice for the dead zone of the sticks: normal, large for a stick that rests off the middle, and small
- [x] 4.10 A controller that is pulled out opens the pause, and one that is plugged in works at once
- [x] 4.11 At the end somebody who did not build it plays all four games with the controller only, looks at layout and handling as a player does, and writes
  down what bothers them. An agent without our opinion did it: 34 points. Five are the same in the original and stay, two are for the owner to decide, the others are repaired

Proof: a new game from the logo to the first ride, with the controller only, at 1280x800, in all four games, at 60 and 200 FPS, with the resting stick of the
owner's controller.

## 5. Handheld

Goal: readable at arm's length and calm on the battery.

- [x] 5.1 Every font measured at 1280x800. The smallest letter has 9 pixels, better 12
- [x] 5.2 "Larger texts" as a setting, chosen by itself on a small screen
- [x] 5.3 "Bottom bar: hidden with a controller" as a choice. The wheel has everything it has
- [x] 5.4 A computer that went to sleep in the game goes on where it was, without a jump in time
- [x] 5.5 In the background and in the pause the game draws fewer pictures, to save the battery

Proof: pictures of all pages at 1280x800, with the height of the letters measured.

## 6. Speed and the FPS display

Goal: 60 FPS on every computer that can run the launcher, as many as the monitor shows on a good one, and no stutter.

- [x] 6.1 The number is green at the goal, yellow below it, red far below it. The goal is the frame rate that was chosen
- [x] 6.2 A small curve of the last seconds beside it. A slow frame is a red spike
- [x] 6.3 The slowest hundredth of the frames beside the average, because the average hides a stutter
- [x] 6.4 Every [stutter](graphics.md#stutter) stands in the log, with what the game was doing: loading, dialogue, saving, a new shader
- [x] 6.5 The delay between [button and picture](graphics.md#from-the-button-to-the-picture) is measured: the game answers in the very next picture. What the screen adds needs a real window
- [x] 6.6 Four minutes of riding through each game without a red spike after the loading

Proof: an artificial brake makes one spike, and it shows at the right place. Without the brake there is none in 6.6.

## 7. The computer is measured

Goal: before the first ride the launcher knows what this computer can do, and shows it. Hero's Tail does it the
[same way](https://github.com/fthomys/heros-tail-recompiled/blob/main/docs/launcher/window.md#measuring). What is there already stands in the [plan for speed](speed-plan.md#computer-test).

- [x] 7.1 The measurement as a command without a window, in the real game, where a new game begins, always the same way. The dearest places of four minutes of
  riding need up to 1.6 times as much, so a reserve is kept for them
- [x] 7.2 A round that does not count, then the steps from cheap to dear, halving the rest. The chosen one has to do it twice
- [x] 7.3 It decides resolution, smooth edges and frame rate, separately for the graphics card and the processor. No effects
- [x] 7.4 It measures every way to play: Original, Nostalgia, and Remastered if there is a pack
- [x] 7.5 The launcher runs it by itself after the first game is set up, before the first ride, in a box over the page: a small film out of the game, beside it a list
  in which each step gets its tick, with resolution, smooth edges and FPS. A minute at most
- [x] 7.6 It can be cancelled. Then everything stays as it was, and it comes again with the next start
- [x] 7.7 "Measure this computer" in the graphics settings of the launcher. Not in the game, because it would have to leave the place where the player is
- [x] 7.8 A choice of the player is never replaced, and no saved game is read or written
- [x] 7.9 One result for all four games. On this Mac each of them came to the same step at 120 FPS, give or take one

Proof: three rounds in a row differ by one step at most. With an artificial brake for the card, and one for the processor, a lower step comes out.

## 8. Three ways to play

Goal: one question at the first start, and everything fits.

| Way | Picture | Controls | Our repairs |
|---|---|---|---|
| **Original** | as in 2007, 4:3 | as in 2007 | all. The untouched game stays `--original` |
| **Nostalgia** | the old textures and the old light, in the full resolution, smooth edges, whole screen | of today | all |
| **Remastered** | the same with larger textures | of today | all |

- [x] 8.1 The question comes in the launcher right after the measurement. Whoever starts a game without the launcher gets it in the game. All seven languages, with mouse
  and controller, in the launcher with the keyboard too
- [x] 8.2 The same ride in the player's own game plays there as a video in two ways, with a line between them that is moved with the mouse, the keys or the stick. It can be
  stopped to look closely. It is recorded on the player's computer while it is measured, so nothing of the games is shipped
- [x] 8.3 Below each way stands what this computer manages: "120 FPS at 2560x1440", and which one we recommend
- [x] 8.4 Each way sets everything that belongs to it, and leaves nothing behind when it is changed later
- [x] 8.5 Remastered without a pack says how to get one, and looks like Nostalgia until then
- [x] 8.6 The styles have the same names everywhere. "Original+" becomes "Nostalgia"
- [x] 8.7 The comparison can be opened again later, from the graphics settings
- [x] 8.8 The menus of the game listen to the arrow keys, Enter and Escape too. The old games only knew the mouse there. In the list of saved games more than two
  can be reached, which was a fault with the controller too

Proof: each way started from an empty folder in all four games, then changed to the two others and back, with the settings file compared.

## 9. Mods

Goal: textures, files and looks of one's own, without a tool and without touching the game.

- [x] 9.1 A folder for each mod, with files that have the names of those in the archive. The game reads them instead, and the archive is never changed
- [x] 9.2 The launcher lists them, switches each on and off, and sorts them. When two change the same file, the lower one counts, and that is shown
- [x] 9.3 A folder, a ZIP or a `.tpf` can be dropped onto the launcher
- [x] 9.4 Texture packs stand on the same page
- [ ] 9.5 Looks for ReShade can be added and chosen. Windows only, because ReShade does not exist for the others. Built, and its files are checked by a test. Still to be seen in a game on Windows
- [x] 9.6 A broken mod does not stop the game. What was replaced stands in the log
- [x] 9.7 `--original` reads none
- [x] 9.8 A page that explains how to make one, and that it must not contain files of the games

Proof: a text and a texture replaced in all four games, in both forms, seen in the picture, and gone when switched off. Done for text and texture in all four games, sounds in Autumn. How it works: [Mods](mods.md).

## 10. Original is the original

- [x] 10.1 In all four games from the menu to the first ride with `--original`, on this Mac, in a window and in fullscreen
- [ ] 10.2 The same places beside the real game, for Winter, Spring and Summer too
- [x] 10.3 Everything from the steps 3 to 9 is off there: with every setting changed, a controller and a mod the pictures are the same as without, in all four games

## 11. Remastered everywhere

- [x] 11.1 A pack can be made on macOS, seen with all four games. Linux [waits](#what-waits) ([#42](https://github.com/Saioloria/season-riders-recompiled/issues/42))
- [x] 11.2 No texture looks worse than before. The bad ones are found by comparing and stay as they were
- [x] 11.3 Memory and loading times with a pack are measured in all four games

## 12. Every game to its end

What was played and what was only set to done stands under [played](game-notes/played.md).

- [x] 12.1 Autumn once more after all these changes, by script: the end is reached, 62 quests are played
- [ ] 12.2 Winter: every quest is really done by script, not only set to done. The end is reached, 68 of 113 are played
- [ ] 12.3 Spring, the same. The end is reached, 63 of 102 are played
- [ ] 12.4 Summer, the same. The end is reached, 74 of 104 are played
- [ ] 12.5 Every competition and every shop. Summer has every course, Winter all three shops. Missing are above all the races with fences in Spring
- [x] 12.6 The values of the horse before and after loading, in all four games, also with `--original` ([#43](https://github.com/Saioloria/season-riders-recompiled/issues/43)): the same
- [x] 12.7 All seven languages: nothing runs out of its window, seen in Autumn, Winter and Summer at 800x600

## 13. For people who love old games

- [x] 13.1 A small disk blinks when the game saves by itself, without a text. "Game saved" stands there only after saving by hand
- [x] 13.2 Saved games of the old installation are found and offered
- [x] 13.3 A picture without the bar and the map at the press of a key, for sharing memories
- [x] 13.4 The hints of ours can be switched off
- [x] 13.5 A page "What is different from the original", so that everybody can trust it
- [x] 13.6 The logos and the opening scene can be seen in full, and skipped
- [x] 13.7 The speech bubbles can be read in normal letters, with small ones and capitals as each language writes them. A choice in the game and in the launcher, the old lettering stays the usual one

## 14. No known fault

- [x] 14.1 The [known faults](roadmap.md#known-faults) are repaired or say why they may stay
- [x] 14.2 `--verify` no longer crashes: 16 gallops in all four games without a crash and without a different value. The physics are only compared by the 32-bit tool, which [waits](#what-waits) for Windows ([#37](https://github.com/Saioloria/season-riders-recompiled/issues/37))
- [x] 14.3 The options do not flicker ([#52](https://github.com/Saioloria/season-riders-recompiled/issues/52)): every possible cause that can be found without the real window. Filmed at 120 Hz in all four games, out of the main menu and out of the world, with shaders made slow on purpose: the picture changes once, and nothing touches the window. The real window [waits](#what-waits)
- [x] 14.4 "Reduce motion" of macOS ([#49](https://github.com/Saioloria/season-riders-recompiled/issues/49)): with the answer yes from the system the launcher stands still and changes at once
- [x] 14.5 Long runs without a crash: two hours in Autumn, Winter and Spring, 99 minutes in Summer. More is not needed, decided by the owner on 2027-01-01
- [ ] 14.6 The faults the owner saw while playing Spring with a controller on a Mac on 2027-01-01. They will name them later

## 15. The first hour

- [x] 15.1 Disc or ISO, translation, first start: tried on a clean folder, with every message read as somebody who knows nothing about computers
- [x] 15.2 A disc that is interrupted, too little space, a wrong disc
- [x] 15.3 The README in five sentences: what it is, what one needs, how it begins
- [x] 15.4 A page with the known faults, and one that says what is stored and what is sent
- [x] 15.5 Everything in one folder beside the program, as a choice, for a stick or a handheld
- [ ] 15.6 Packages for all three systems, built and opened

## 16. Release

- [ ] 16.1 The text for players, with what was not tested
- [ ] 16.2 The owner has played each game for a while and says yes
- [ ] 16.3 Version, tag and packages, with the skill `release`

## What waits

For a person, a real screen or another computer. Everything else goes on without it.

| What | For which point |
|---|---|
| a real controller, best of Xbox, PlayStation and Switch, and a Steam Deck | 4, 5, [#16](https://github.com/Saioloria/season-riders-recompiled/issues/16) |
| Windows: `--verify` with the 32-bit tool, a few gallops in Autumn | 14.2 |
| a slow computer, and a card of AMD, Intel and NVIDIA | 7 |
| Windows: ReShade, the real game beside ours, the package on a computer without tools | 9.5, 10.2, 15.6 |
| the real window on a Mac: size, options, "Reduce motion" | [#48](https://github.com/Saioloria/season-riders-recompiled/issues/48), [#49](https://github.com/Saioloria/season-riders-recompiled/issues/49), [#52](https://github.com/Saioloria/season-riders-recompiled/issues/52) |
| a minute of play in the real window at 120 Hz, then a look at the lines with `stutter` in its log. An older version had one of 21 to 25 ms every few seconds there, hidden runs have none | 6.4, 6.5 |
| a saved game of a real old installation, on Windows and out of Wine | 13.2 |
| everything beside the program, with a real package on Windows, macOS and Linux | 15.5 |
| a PC with Linux and a graphics card, to make a texture pack | 11.1 |
| the first start of the downloaded app on a Mac, with "Open Anyway" in the System Settings | 15.1 |
| the quests that were only set to done, by hand or with more time for the simulated player | 12.2 to 12.5 |
| the sound by ear | 16.2 |
| somebody who speaks Swedish, Norwegian, Finnish, Czech or Hungarian | 4.7, 8.1 |

## Issues to zero

New ideas become a line in the [roadmap](roadmap.md#wishes), not an issue.

| Issue | What closes it |
|---|---|
| [#12](https://github.com/Saioloria/season-riders-recompiled/issues/12), [#25](https://github.com/Saioloria/season-riders-recompiled/issues/25), [#35](https://github.com/Saioloria/season-riders-recompiled/issues/35), [#41](https://github.com/Saioloria/season-riders-recompiled/issues/41) | can be closed as soon as the owner agrees: repaired, or a list whose rest stands here, in the roadmap or in the [plan for the effects](effects-plan.md) |
| [#6](https://github.com/Saioloria/season-riders-recompiled/issues/6), [#36](https://github.com/Saioloria/season-riders-recompiled/issues/36) | ideas that are a line in the roadmap already. They come after the release |
| [#3](https://github.com/Saioloria/season-riders-recompiled/issues/3) | step 9 |
| [#19](https://github.com/Saioloria/season-riders-recompiled/issues/19), [#16](https://github.com/Saioloria/season-riders-recompiled/issues/16) | step 4 and a real controller |
| [#42](https://github.com/Saioloria/season-riders-recompiled/issues/42) | step 11 |
| [#43](https://github.com/Saioloria/season-riders-recompiled/issues/43) | can be closed when the owner agrees: no value is lost, only the bars look wrong until the rider is beside the horse |
| [#37](https://github.com/Saioloria/season-riders-recompiled/issues/37), [#48](https://github.com/Saioloria/season-riders-recompiled/issues/48), [#49](https://github.com/Saioloria/season-riders-recompiled/issues/49), [#52](https://github.com/Saioloria/season-riders-recompiled/issues/52) | step 14, and a look at the real window on a Mac |

## Later

Not in the first version. The [wishes](roadmap.md#wishes) have the details.

- Effects and shaders of our own
- Ideas from other games: call the horse, feed and brush it from the directional pad, a light on the controller in the colour of the season, the map on the
  touchpad of a PlayStation controller
- Photo mode, music box, ghost horse, one game with all four seasons, the six lost races, fast travel
- Models and scripts of one's own, new quests, translations into more languages by mods
- Surround sound, RecompLauncher, more kinds of disc images

## Limits

- The original behaviour stays available, and `--original` has none of this.
- What does not fit the old game is left to mods.
- No nightly before Linux and macOS are fully supported.
- What was not tested is said, also in the text of the release.
