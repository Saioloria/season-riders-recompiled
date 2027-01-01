# Mods

A mod puts files of its own in the place of those of the game: sounds, texts, textures, models. The game itself is never changed. Switch the mod off, and
everything is as before. No tool is needed.

Larger or repainted textures alone are a [texture pack](textures.md). It loads any size and changes while the game runs. A mod counts
from the next start of the game.

## Add a mod

Drop a folder, a ZIP, a `.tpf` or single files onto the window of the launcher, or choose them on the page "Mods" in the settings. The launcher looks
at every file and puts it where it belongs:

| File | Goes to |
|---|---|
| a name that is in the archive of the game, or an ending that the game reads | the mod |
| `texts.txt` | the mod |
| a picture with the name of a texture | a [texture pack](textures.md) of the same name |
| `.tpf`, made for TexMod | a texture pack |
| a look or an effect of ReShade | [ReShade](reshade.md), on Windows |
| `.txt`, `.md` | stays beside the rest, for the name of the author and the licence |
| everything else, and files that are the same as on the disc | left out |

If nothing fits the open game, the launcher tries the other three.

## Switch, sort, delete

Every mod has a row on the page "Mods". Open it to see how many files it has and to move or delete it. When two mods change the same file, the lower one in the
list counts, and the row of the other one says so. Deleting asks once more and puts the mod into the recycle bin.

If the game stops while it reads a file of a mod, that mod is switched off, and the launcher says why the game ended. Switch it on again to try
once more.

## Make one

1. Choose "Save sounds and texts of the game" on the page "Mods". The folder `Sounds and texts of the game` then holds every sound, and the texts of each language.
2. Make a folder. Its name is the name of the mod.
3. Put your own files into it, with the names of those they replace, such as `MainTheme.wav`.
4. Drop the folder onto the launcher and start the game.

Subfolders are for order only. Files with new names can be added too, but the game loads them only if another file or a script asks for them.

| Ending | What it is | What it has to be |
|---|---|---|
| `.wav` | sound and music | PCM or MS ADPCM, one or two channels |
| `.pte`, `.tga` | texture | the format of the game. For pictures a texture pack is easier |
| `.pme`, `.psm`, `.pan`, `.pmt`, `.pso`, `.pco`, `.pfo` | models, movement, materials and what belongs to them | the format of the game, see [files](game-notes/files.md) |
| `.pxo` | scenes with their scripts | the format of the game |
| `.ter`, `.tei` | ground | exactly as large as the one of the game |

A file that the game could not read is left out before it starts. The reason stands in the log, in the lines that begin with `mods:`, together with
everything that was replaced.

### Texts

`texts.txt` holds only the lines that change, saved as UTF-8:

```text
# a note
SOME_NAME = Counts in every language

[de]
SOME_NAME = Gilt nur auf Deutsch
OTHER_NAME = First line\nSecond line
```

The names are in the saved files. Languages are `en`, `de`, `sv`, `no`, `fi`, `cs` and `hu`.

## Before you publish one

- A mod must hold only what you made yourself or what its maker allows. Files of the games, also changed ones, belong to their owners. That goes for
  the saved sounds and texts too: they are for looking up names and never belong into a mod.
- Add a `readme.txt` with your name, the licence and the game it is for.

This project does not ship or link any mods.

## How it works

The game reads all its data from one archive, `data.csa`, and only with four functions of Windows. `runtime/mods.c` answers them. It lays a changed
table of contents over the real one, and the files of the mods behind its end. The archive itself is opened for reading only. So no address of the game is
needed, and all three engine builds behave alike. Without mods the game reads the archive directly, as it does with `--original`.

| Place | Content |
|---|---|
| `orig/<game>/mods/<name>/` | one mod. In an installed launcher `orig` lies in its folder for games |
| `orig/<game>/mods/order.txt` | the order, one line for each: `on NAME`, `off NAME` or `broken NAME`. The lower one counts. A mod that is not in it comes last and is on |

At most 32 mods are read. Mods and texture packs stay when a disc is read again and when a game is unloaded.

`runtime/mod_files.c` finds and sorts the mods for the game and the launcher. `launcher/mod_list.c` is the list on the page, `launcher/pack_add.c` tells the
files apart, `launcher/game_files.c` saves sounds and texts. `tests/test_mods.c` and `tests/test_adding.c` check all of it with made-up files.
`tools/play.py --mods FOLDER` plays a hidden run with the mods in that folder.
