# Texture packs

The textures on the discs are small. A pack holds larger ones, and the game shows them instead. The launcher makes packs with an AI
on the player's graphics card, and everybody can make their own.

| In the game | |
|---|---|
| F6 | next pack, after the last one the textures of the disc |
| F8 | loads the pack again, for example after changing a picture |
| Options, Picture | the same two as entries |

"Delete the pack" in the launcher shows how many pictures and how much space the chosen pack has. It asks once more and puts the
pack into the recycle bin.

## Make a pack in the launcher

Settings, page "Textures". The first time needs the internet, 44 to 76 MB for each model.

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
all models turn soft clouds into steps. On a GeForce RTX 4070 SUPER with UltraSharp:

| Game | Textures | Minutes | Size |
|---|---|---|---|
| Autumn | 928 | 7 | 1.5 GB |
| Winter | 1181 | 10 | 1.8 GB |
| Spring | 1295 | 10 | 1.9 GB |
| Summer | 1435 | 11 | 2.1 GB |

The other three models have not been run on a whole game yet.

The upscaler is `realesrgan-ncnn-vulkan`, `pack_maker.c` runs it on 64 textures at a time. `enlarge.c` gives each picture a border
first, taken from the opposite side if the texture repeats, so that no seams appear. Transparency is enlarged on its own.

It needs a 64-bit Windows and a graphics card with Vulkan. The launcher
checks each download against a hash and keeps it in the folder `Upscaler` next to the settings. Nothing is sent anywhere.

## Make your own pack

1. "Save all textures as pictures" writes every texture as PNG to `orig/<game>/Textures of the game/`.
2. "Folder for your own packs" opens `orig/<game>/packs/`. Create a folder there. Its name is the name of the pack.
3. Put changed pictures into it, with the name they had. DDS, PNG, JPG, TGA and BMP work, in any size and in subfolders.
   Only what is in the folder is replaced.
4. Press F6 in the game until the name appears. After each change F8 shows the new state.

A texture that was only made larger or painted over still comes from the game. Do not publish such a pack.

## How it works

`textures.names` next to `data.csa` holds a fingerprint of the content of each texture and its name. The launcher writes it.
`runtime/packs.c` calculates the same fingerprint for every texture that the game creates, so no address of the game is needed. If
the pack has a picture of that name, it is loaded in the background, and until then the old one is drawn. DDS files are the
fastest, all other formats are packed while they load.

The game draws many textures without transparency from pictures whose alpha channel is empty. `texture_file.c` takes those as
solid.

With `--original` and on cards with too little memory there are no packs.
