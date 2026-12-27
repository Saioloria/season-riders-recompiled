# Roadmap

The games are done in order. Up to M5 the work is on Autumn only, which runs on engine build `2007-12`. Each finished
milestone becomes a version.

| | Version | Goal |
|---|---|---|
| M0 | `v0.1.0` | Groundwork |
| M1 | `v0.2.0` | Translate |
| M2 | `v0.3.0` | Start |
| M3 | `v0.4.0` | First picture |
| M4 | `v0.5.0` | Controls and sound |
| M5 | `v0.6.0` | Autumn playable |
| M6 | `v0.7.0` | All four games |
| M7 | `v0.8.0` | For players |
| M8 | open | Better than before |
| M9 | open | Linux and macOS |

## M0: Groundwork

- [x] pcrecomp is a submodule, pinned to one commit
- [x] All four games unpack from `work/`, and the hashes match for both forms of the executable
- [x] An empty program builds as x86

## M1: Translate

- [x] pcrecomp turns the whole Autumn executable into C, and the C compiles
- [x] Every instruction that is not translated is known and explained
- [x] The translator is ported to C in `recomp/` and gives the same result as pcrecomp

## M2: Start

- [x] The C library and `WinMain` run with both forms of the executable
- [x] `init.txt` and `data.csa` are opened
- [x] The window appears

## M3: First picture

- [x] The Direct3D device works
- [x] The menu is visible

## M4: Controls and sound

- [x] Mouse, keyboard and sound work like in the original
- [x] A new game starts

## SDL3 for input and sound

Decided by the owner: this comes before the rest of M5.

- [x] The keyboard comes from SDL3 instead of DirectInput
- [x] The mouse comes from SDL3 instead of Windows
- [x] Controllers through SDL3, tested with a simulated one
- [ ] Tested with real controllers of the Xbox, the PlayStation 4 and 5 and the Switch
- [x] Every key and every button of a controller can be changed in `controls.ini`
- [x] The middle and side buttons of the mouse can be used like keys
- [x] Every key and button can be changed in the launcher
- [ ] Button pictures of the device in use, only where the game shows pictures of keys itself. Autumn seems to have none, it
  names its keys in texts. Winter, Spring and Summer have not been checked
- [x] Vibration where it fits
- [x] Sound goes through SDL3 instead of DirectSound. Nobody has listened to it yet, only measured it

## M5: Autumn playable

In this order, set by the owner on 2026-12-26:

- [ ] Button pictures are visible in the real window ([#16](https://github.com/Saioloria/season-riders-recompiled/issues/16))
- [ ] Questions such as accepting a quest work with a controller ([#17](https://github.com/Saioloria/season-riders-recompiled/issues/17))
- [x] A visit starts on the horse in the middle of the game ([#23](https://github.com/Saioloria/season-riders-recompiled/issues/23))
- [x] The right trigger sprints ([#18](https://github.com/Saioloria/season-riders-recompiled/issues/18))
- [ ] Fullscreen works in the menu and in the game ([#12](https://github.com/Saioloria/season-riders-recompiled/issues/12))
- [ ] Window and borderless fullscreen ([#4](https://github.com/Saioloria/season-riders-recompiled/issues/4))
- [ ] Everything can be reached with a controller: bottom row, map, inventory, equipment ([#19](https://github.com/Saioloria/season-riders-recompiled/issues/19))
- [x] Settings inside the game, with every key and button ([#20](https://github.com/Saioloria/season-riders-recompiled/issues/20))
- [x] Leaving the game asks to save ([#21](https://github.com/Saioloria/season-riders-recompiled/issues/21))
- [x] The menu key works after loading by itself ([#13](https://github.com/Saioloria/season-riders-recompiled/issues/13))
- [x] A game saved on the horse loads ([#14](https://github.com/Saioloria/season-riders-recompiled/issues/14))
- [x] Texts show pictures of keys and buttons ([#22](https://github.com/Saioloria/season-riders-recompiled/issues/22))
- [x] The current task and past dialogues can be seen again ([#10](https://github.com/Saioloria/season-riders-recompiled/issues/10))
- [x] The first start asks for original or modern controls ([#11](https://github.com/Saioloria/season-riders-recompiled/issues/11))
- [ ] Controllers work everywhere in the game ([#9](https://github.com/Saioloria/season-riders-recompiled/issues/9))
- [ ] Quests, races, jumping, trading, saving and loading work from the beginning to the end. A script has gone through all of
  it, nobody has played it by hand yet
- [ ] The open points of [SDL3](#sdl3-for-input-and-sound): real controllers
- [x] The animation of the characters no longer takes most of a frame, see [program](game-notes/program.md)
- [x] The x87 precision follows Direct3D as in the original, see [program](game-notes/program.md)
- [x] A comparison with the original shows no difference in the physics, see [program](game-notes/program.md)
- [x] The way to a playable Autumn is written down for the other games ([#24](https://github.com/Saioloria/season-riders-recompiled/issues/24))

Added by the owner on 2026-12-27, in this order:

- [x] Jump to different points of the story for testing ([#34](https://github.com/Saioloria/season-riders-recompiled/issues/34))
- [x] A wheel menu for the controller ([#28](https://github.com/Saioloria/season-riders-recompiled/issues/28))
- [x] Save from the menu while playing ([#29](https://github.com/Saioloria/season-riders-recompiled/issues/29))
- [x] Autosave ([#30](https://github.com/Saioloria/season-riders-recompiled/issues/30))
- [x] Change the language inside the game ([#31](https://github.com/Saioloria/season-riders-recompiled/issues/31))
- [x] Choose the look of the button pictures ([#32](https://github.com/Saioloria/season-riders-recompiled/issues/32))
- [x] Sharper textures, made on the player's computer ([#7](https://github.com/Saioloria/season-riders-recompiled/issues/7))
- [x] Smooth edges and a ground that stays clear in the distance. The view distance is as in the original ([#8](https://github.com/Saioloria/season-riders-recompiled/issues/8))
- [x] Good settings for the computer at the first start ([#33](https://github.com/Saioloria/season-riders-recompiled/issues/33))
- [x] A modern bar as a choice, and the level also in Autumn ([#39](https://github.com/Saioloria/season-riders-recompiled/issues/39))
- [ ] What else a player would miss, from the [collected ideas](https://github.com/Saioloria/season-riders-recompiled/issues/25)

The launcher came early, because the owner asked for it. After M5 the other three games follow, when the
owner says so.

## M6: All four games

- [x] All four start, a new game begins, and the rider walks, saves and rides
- [ ] Winter runs like the original
- [ ] Spring runs like the original
- [ ] Summer runs like the original
- [ ] All seven languages work

## M7: For players

- [ ] One [launcher](launcher.md) holds all four games. It is there and starts Autumn, the other games follow with M6
- [ ] The translation runs on the player's computer, from their own copy
  - [x] One finished program for all four games, which loads the translated code
  - [x] The code is compiled with Clang, without Visual Studio, and calculates like the original
  - [x] The compiler is in the package
  - [x] The launcher uses them and needs no project folder
  - [x] The recompiler in C instead of Python
  - [x] A smaller compiler
  - [ ] Tried on a computer without any tools for developers
- [x] The programs need no Visual C++ libraries
- [x] [Packages](packages.md) for Windows, and a nightly from GitHub with every push
- [x] Packages for Linux (AppImage) and macOS
- [x] A compiler in them, so that nothing has to be installed

## M8: Better than before

Improvements from the [ideas](https://github.com/Saioloria/season-riders-recompiled/issues?q=is%3Aissue+label%3Aidea),
each of them switchable.

## M9: Linux and macOS

- [x] One [layer](development.md#the-layer-between-game-and-system) between game and system for Windows, Linux and macOS. On Windows all four games run on it
- [x] It runs on Linux. All four games start and walk, Autumn also rides and saves. Real controllers and the sound have not been checked by a person
- [ ] It runs on macOS
- [x] Our own [renderer](graphics.md#our-own-renderer) instead of Direct3D 9. It runs on Windows and Linux, macOS comes next
- [x] A 64-bit program
