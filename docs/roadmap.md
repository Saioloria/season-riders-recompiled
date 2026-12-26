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
| M7 | `v1.0.0` | For players |
| M8 | `v1.x` | Better than before |
| M9 | open | Linux and macOS |

## M0: Groundwork

- [x] pcrecomp is a submodule, pinned to one commit
- [x] All four games unpack from `work/`, and the hashes match for both forms of the executable
- [x] An empty program builds as x86

## M1: Translate

- [x] pcrecomp turns the whole Autumn executable into C, and the C compiles
- [x] Every instruction that is not translated is known and explained
- [ ] The translator is ported to C in `recomp/` and gives the same result as pcrecomp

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
- [ ] The mouse comes from SDL3 instead of Windows
- [x] Controllers through SDL3, tested with a simulated one
- [ ] Tested with real controllers of the Xbox, the PlayStation 4 and 5 and the Switch
- [x] Every key and every button of a controller can be changed in `controls.ini`
- [ ] The mouse buttons can be changed too, and everything in the launcher
- [ ] Button pictures of the device in use, only where the game shows pictures of keys itself. Autumn seems to have none, it
  names its keys in texts. Winter, Spring and Summer have not been checked
- [ ] Vibration where it fits
- [ ] Sound goes through SDL3 instead of DirectSound

## M5: Autumn playable

- [ ] Riding, quests, races, saving and loading work
- [x] The animation of the characters no longer takes most of a frame, see [program](game-notes/program.md)
- [ ] The x87 precision follows Direct3D as in the original, see [program](game-notes/program.md)
- [ ] A comparison with the original shows no difference in the physics

## M6: All four games

- [ ] Winter runs like the original
- [ ] Spring runs like the original
- [ ] Summer runs like the original
- [ ] All seven languages work

## M7: For players

- [ ] One launcher holds all four games, after the [sketch](design/launcher.md)
- [ ] The translation runs on the player's computer, from their own copy
- [ ] Packages and CI

## M8: Better than before

Improvements from the [ideas](https://github.com/Saioloria/season-riders-recompiled/issues?q=is%3Aissue+label%3Aidea),
each of them switchable.

## M9: Linux and macOS

- [ ] pcrecomp's layer for Linux and macOS runs with SDL3 (`patches/pcrecomp/0002`)
- [ ] Our own layer for Direct3D 9
- [ ] A 64-bit program
