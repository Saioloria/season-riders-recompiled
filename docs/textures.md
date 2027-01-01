# Texture packs

The textures on the discs are small. A pack holds larger ones, and the game shows them instead. The launcher makes packs with an AI
on the player's graphics card, and everybody can make their own.

| In the game | |
|---|---|
| F6 | next pack, after the last one the textures of the disc |
| F8 | loads the pack again, for example after changing a picture |
| Options, Graphics | chooses a pack too |

"Delete the pack" on the page "Mods" of the launcher shows how many pictures and how much space the chosen pack has. It asks once more and puts the
pack into the recycle bin.

## Add mods of other players

Settings, page "Mods", "Add mods", or drop the files onto the window. The launcher makes one pack of them. Sounds, texts and models that lie beside the pictures become a [mod](mods.md):

| File | What is taken |
|---|---|
| `.tpf`, made for the tool TexMod | every texture that is on one of the discs. The pack is added to all games that have been read and know a texture of it |
| `.zip` | pictures with the names of the textures, for the open game |

"Add a folder" does the same with a folder. Pictures that fit no texture are left out and counted. If two files change the
same texture, the last one counts. TexMod itself is not needed.

The launcher shows who made a pack: TexMod writes the author into the file, and it is kept as `credit.txt` in the pack.
[immortalTortilla](https://www.reddit.com/user/immortalTortilla) has made faces, eyes, hair, a colourful map and a blue interface for all four games.
This project ships none of them.

## Make a pack in the launcher

Settings, page "Mods". The first time needs the internet: 44 to 50 MB for the program, and 32 MB for each model except Real-ESRGAN, which comes with the program.

1. Choose a model. The line below says what it is good at, who made it and under which licence.
2. "Load and test" fetches the upscaler and the model and tries them on a test picture. If the graphics card cannot do it, the page
   says why.
3. "Upscale now" goes through all textures and shows how long it takes. It can be stopped and goes on from there the next time.

| Model | Licence |
|---|---|
| UltraSharp by Kim2091 | CC BY-NC-SA 4.0, not for commercial purposes |
| Remacri by FoolhardyVEVO | CC BY-NC-SA 4.0, not for commercial purposes |
| Nomos8kSC by Philip Hofmann | CC BY 4.0 |
| Real-ESRGAN by Xintao Wang | BSD-3-Clause |

Every texture becomes four times as wide and high, but at most 2048 pixels. Left out are fonts, buttons, the masks that mix the ground, and the sky, because
all models turn soft clouds into steps. With UltraSharp on a GeForce RTX 4070 SUPER, and on a Mac with an M5 Pro while other test runs were going on:

| Game | Textures | Minutes, GeForce | Minutes, Mac | Size |
|---|---|---|---|---|
| Autumn | 928 | 7 | 30 | 1.5 GB |
| Winter | 1181 | 10 | 39 | 1.8 GB |
| Spring | 1295 | 10 | 53 | 1.9 GB |
| Summer | 1435 | 11 | 60 | 2.1 GB |

All 4839 pictures of the Mac were compared with the old ones, brought back to their size and with their transparency. On average a point differs by about 1 % of the way from black to white,
and no picture has another colour or another outline. The most different ones and a random choice, 72 in all, were looked at one by one, and none looks worse.

A pack does not make loading a saved game longer, because its pictures come in the background. On the Mac at 1920x1080, half a minute after loading:

| Game | Loading without and with a pack | Memory without and with a pack |
|---|---|---|
| Autumn | 7.8 and 7.6 s | 335 and 428 MB |
| Winter | 7.9 and 7.8 s | 323 and 496 MB |
| Spring | 7.5 and 7.6 s | 342 and 561 MB |
| Summer | 8.8 and 9.1 s | 345 and 436 MB |

The other three models have not been run on a whole game yet.

The upscaler is `realesrgan-ncnn-vulkan`, `pack_maker.c` runs it on 64 textures at a time. `enlarge.c` gives each picture a border
first, taken from the opposite side if the texture repeats, so that no seams appear. Transparency is enlarged on its own.

It needs a 64-bit Windows, a Mac, or a PC with a 64-bit Linux, and a graphics card with Vulkan. On a Mac it comes with what it needs for Metal. On Linux
it uses `libvulkan.so.1` and `libgomp.so.1` of the system. The makers offer nothing for Linux on ARM, so the page says there that it is missing. Linux has not been tried yet. The launcher
checks each download against a hash and keeps it in the folder `Upscaler` next to the settings. Nothing is sent anywhere.

## Make your own pack

1. "Save all textures as pictures" writes every texture as PNG to `orig/<game>/Textures of the game/`.
2. "Folder for your own packs" opens `orig/<game>/packs/`. Create a folder there. Its name is the name of the pack.
3. Put changed pictures into it, with the name they had. DDS, PNG, JPG, TGA and BMP work, in any size and in subfolders.
   Only what is in the folder is replaced.
4. Press F6 in the game until the name appears. After each change F8 shows the new state.

A texture that was only made larger or painted over still comes from the game. Do not publish such a pack.

## How it works

TexMod names a texture by a checksum of its largest level: CRC-32 with all bits turned around. A `.tpf` is a ZIP with a fixed password whose bytes are masked in turn
with `A4` and `3F`. `package.c` reads it, `pack_add.c` compares the checksums with those of `data.csa` and saves each picture under the name of its
texture. This was checked with six files of immortalTortilla: all 68 textures in them are on the discs.

`textures.names` next to `data.csa` holds a fingerprint of the content of each texture and its name. The launcher writes it.
`runtime/packs.c` calculates the same fingerprint for every texture that the game creates, so no address of the game is needed. If
the pack has a picture of that name, it is loaded in the background, and until then the old one is drawn. DDS files are the
fastest, all other formats are packed while they load.

The game draws many textures without transparency from pictures whose alpha channel is empty. `texture_file.c` takes those as
solid.

With `--original` and on cards with too little memory there are no packs.
