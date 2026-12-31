# Plan for the first release

The first version that everybody can use: all four games, with a picture and controls that do what their names say. Ordered by the owner on 2026-12-31.
New light, grass, weather and filters are not part of it. They come later, [one after the other](effects-plan.md#how-an-effect-gets-to-the-players).

## What a player gets

| | What it has to do |
|---|---|
| Original | the picture of its time. "How to play: original" also switches off every other change of ours |
| Original+ | the same, only sharp, and as wide as the screen |
| Remastered | Original+ with larger textures |
| Widescreen | from 4:3 to 32:9 and 4K, in a window and in fullscreen. Nothing is cut off, moved or stretched |
| Controller | everything from the main menu to the last quest without mouse and keyboard |
| Systems | Windows, Linux and macOS, with nothing else to install |

## What is there

| Point | State | Where it stands |
|---|---|---|
| Effects are off and grey in the launcher | there | `try_effects` in `runtime/settings.c`, `closed_row` in `launcher/book.c` |
| Original | partly: compared with the real game in Autumn. The original mode on a Mac was tried in Autumn only | [Styles](graphics.md#styles) |
| Original+ and widescreen | partly: works in hidden runs, nobody has looked at it on a wide screen | [Window](controls.md#window) |
| Remastered | partly: all four games have been enlarged on Windows. Linux and macOS cannot make a pack | [Texture packs](textures.md) |
| Controller | partly: map, windows, dialogues and riding work in hidden runs. Shops and things from real quests are untested | [Controls](controls.md) |
| Autumn from beginning to end | partly: a script did it, no person | `tests/scripts/finish-game.txt` |
| Winter, Spring and Summer from beginning to end | missing: a script has only set the quests to done | [The next engine](next-engine.md) |
| Packages | partly: Windows and Linux were tried, the one for macOS was not | [Packages](packages.md) |

## The steps

In this order. Claude does everything up to the last column alone. A step is done when both have their tick.

| | Step | What is done | What the owner looks at |
|---|---|---|---|
| 1 | Effects out of the way | they cannot be chosen, an old settings file does not turn them on, and the picture is the same as without them | the grey rows in the launcher |
| 2 | Original is the original | the same places in all four games, the real game beside ours, and the original mode on every system | the pictures side by side |
| 3 | Widescreen | menu, world, dialogue, every window and the closing scene in 4:3, 16:9, 16:10, 21:9 and 32:9, in all four games | fullscreen and a window on a real screen |
| 4 | Controller | a whole way through each game with the simulated controller only: shop, bag, quest, competition | the same with a real one |
| 5 | Remastered | packs can be made on Linux and macOS, one pack for each game, and no texture that looks worse than before | which model is the usual one |
| 6 | Every game to its end | all quests, competitions and shops of Winter, Spring and Summer, as in Autumn, then all seven languages | plays Autumn, then whatever they like |
| 7 | Known faults | those that are left in the [roadmap](roadmap.md#known-faults) | |
| 8 | Small things | the sign for the autosave, and what the steps before bring up | the sign |
| 9 | Packages | a computer without tools for developers, a disc that is interrupted, saved games after an update | installs it once on Windows and on the Mac |
| 10 | Release | the version and the text for the players, with the skill `release` | says yes to both |

## Issues to zero

| Issue | What closes it |
|---|---|
| [#12](https://github.com/Saioloria/season-riders-recompiled/issues/12), [#48](https://github.com/Saioloria/season-riders-recompiled/issues/48) | step 3, once the owner has seen it on a real screen |
| [#16](https://github.com/Saioloria/season-riders-recompiled/issues/16), [#19](https://github.com/Saioloria/season-riders-recompiled/issues/19) | step 4, once the owner has tried a real controller |
| [#42](https://github.com/Saioloria/season-riders-recompiled/issues/42) | step 5 |
| [#43](https://github.com/Saioloria/season-riders-recompiled/issues/43) | step 6: train a horse, save, load and compare, in all four games |
| [#37](https://github.com/Saioloria/season-riders-recompiled/issues/37), [#49](https://github.com/Saioloria/season-riders-recompiled/issues/49), [#52](https://github.com/Saioloria/season-riders-recompiled/issues/52) | step 7 |
| [#6](https://github.com/Saioloria/season-riders-recompiled/issues/6) | a start option, small |
| [#25](https://github.com/Saioloria/season-riders-recompiled/issues/25), [#35](https://github.com/Saioloria/season-riders-recompiled/issues/35) | two collections. Most of it is there. What is left gets a line of its own in the roadmap, unless it has one |
| [#3](https://github.com/Saioloria/season-riders-recompiled/issues/3), [#36](https://github.com/Saioloria/season-riders-recompiled/issues/36), [#41](https://github.com/Saioloria/season-riders-recompiled/issues/41) | mods, the six races of Autumn and the effects. Large, so they are suggested for after the release. The owner has not decided that yet |

## How it is checked

- Each step has hidden runs in all four games and both forms, and every picture is looked at.
- The hard cases: a computer without tools for developers, a settings file of an older version, a slow graphics card, and a screen that is much wider than high.
- What changes in the picture is shown as before and after.

## Limits

- Nothing new is built besides these steps. New ideas go into the [roadmap](roadmap.md#wishes).
- No nightly before Linux and macOS are fully supported, and no release before the owner has said yes to its version and text.

## Done when

- [ ] Steps 1 to 9 have their ticks
- [ ] No bug is open
- [ ] The owner has decided about the ideas that are left
- [ ] The text of the release names what was not tested
