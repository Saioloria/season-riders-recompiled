# Made with AI

A lot of this project was made with the help of an AI, and it says so. This page names every part.

## Who does what

**The owner** works as a graphic designer. They decide what is built and how it looks and feels: the first sketch of the launcher, the choice among the proposals, the style, the controls. Several finished versions were turned down on the
way, and what counts as good is their call.

**A helper** at their side is trained in IT, in system integration, and writes programs as a hobby.

**Claude**, an AI by Anthropic, wrote the code, the tests and these pages in the program Claude Code. No image generator was used for our pictures. Logo, icons and landscapes are scripts too: Claude wrote them, and the owner chose, corrected
and turned down the results.

## Not made blindly

- The translated code is compared with the machine code of the original. In test rides through Autumn every number of the [physics](game-notes/program.md#physics) was the same, down to the last bit
- A [nightly](packages.md) only comes out when the build and its tests succeed on Windows, Linux and macOS
- The owner tries the games in the real window. Faults that no test had shown were found there, such as a [broken fullscreen](https://github.com/Saioloria/season-riders-recompiled/issues/12) and
  [missing button pictures](https://github.com/Saioloria/season-riders-recompiled/issues/16)
- What nobody has tried yet is written down in the [roadmap](roadmap.md#to-be-tried-by-a-person)

## The parts

| Part | How it was made | On or off |
|---|---|---|
| The games: story, people, voices, music, models, textures | by their makers, from 2007 to 2009. Their pictures, voices and music are only replaced if the player asks for it | |
| Translation of a game | an ordinary program without AI. The same disc always gives the same result. Claude wrote the program | |
| [Changes to the games](controls.md#different-from-the-original): controls, picture, saving, repairs | code by Claude | "How to play" in the launcher, settings, page "Game", switches all of them off |
| [Modern bar](controls.md#the-modern-bar) | code by Claude, icons as below | off until it is chosen |
| [Filter and rain](graphics.md#filter-and-rain) | code by Claude, no AI runs in it | [not offered yet](effects-plan.md#how-an-effect-gets-to-the-players), nobody can turn them on in the menus |
| [Looks](graphics.md#looks): light, shadows, grass, wind, tracks, snow, water, lamps, air, bloom, sun rays, vignette and depth of field | code by Claude, no AI runs in it | [not offered yet](effects-plan.md#how-an-effect-gets-to-the-players), nobody can turn them on in the menus |
| [Texture packs](textures.md) | an AI enlarges the textures and invents details while it does. It runs on the player's own computer, and no package holds such a pack | off until the player makes one and chooses it |
| Title pictures and medals in the launcher | from the player's disc, made larger by a small neural network | "Title pictures", page "Game". The original mode turns it off too |
| Logo, icons, pointer, wheel menu | drawn by `tools/icons.py` and other scripts by Claude, in the [style](design/style.md) of the owner | |
| Landscapes in the launcher and in the README | designed by Claude with directions from the owner, drawn by scripts and in Blender after free models of Poly Haven. Colours and mood follow the main menus of the games, nothing in them is copied | shown only until the disc of a game has been read |
| Two beats of a hoof when the loudness of the effects is changed | worked out by a program that was written with AI (`runtime/knock.c`), no recording and no generator | |
| Pictures of the games in the README | real pictures of the games. The new ones show a texture pack | |
| Our texts in the games and the launcher | written and translated by Claude. Nobody who speaks Swedish, Norwegian, Finnish, Czech or Hungarian has read them yet | |
| Pictures of keys and buttons, font | by Kenney and Omnibus-Type, see the [credits](../CREDITS.md) | |

No AI runs while a game is played. There are no new voices and no new music. The two beats of a hoof are the only new sound. The programs send nothing to an AI service, neither pictures nor saves.
