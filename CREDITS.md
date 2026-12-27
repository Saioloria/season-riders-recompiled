# Credits

A huge thanks to my friend [fthomys](https://github.com/fthomys). Without his recompilations this one would not exist. Go
and look at them:

- [The Found Expedition](https://github.com/fthomys/the-found-expedition): Pitfall: The Lost Expedition
- [ReSettlered4](https://github.com/fthomys/ReSettlered4): The Settlers IV Gold
- [ReSettlered II](https://github.com/fthomys/ReSettlered2): The Settlers II Gold Edition
- [Hero's Tail Recompiled](https://github.com/fthomys/heros-tail-recompiled): Spyro: A Hero's Tail

## Libraries and tools

| Project | Commit or version | Licence | Files |
|---|---|---|---|
| [pcrecomp](https://github.com/sp00nznet/pcrecomp), copyright (c) 2026 sp00nz | `c5ef9775e773f1d6f1c198b97770a3e5230dfa51` | MIT | submodule `pcrecomp/`, changed at build time by `patches/pcrecomp/` |
| [SDL](https://github.com/libsdl-org/SDL) | 3.4.22 | Zlib | downloaded by CMake, linked into the program |
| [Input Prompts](https://kenney.nl/assets/input-prompts) by Kenney | 1.5A | CC0 | `assets/prompts/` |
| [stb](https://github.com/nothings/stb): stb_image, stb_truetype, stb_dxt | `21866938dc8288aec83f31bb02e655a0d3847cd7` | MIT or public domain | downloaded by CMake, compiled into the launcher, stb_truetype also into the program of the game |
| [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN), copyright (c) 2021 Xintao Wang | network `realesr-animevideov3-x4`, release 0.2.5.0 | BSD-3-Clause | `assets/launcher/realesr-animevideov3-x4.ncnn`, licence next to it. `launcher/sharpen.c` and `sharpen_gpu.c` run it and are our own code |
| [Sansita](https://github.com/Omnibus-Type/Sansita) by Omnibus-Type | 1.006, from Google Fonts | OFL-1.1 | `assets/launcher/`, licence next to it. The letters of the logo are cut out of it, and the program of the game holds the bold one for its wheel menu |
| [Capstone](https://www.capstone-engine.org/) | 5.0.9 | BSD-3-Clause | Python package, not in the repository |
| [pefile](https://github.com/erocarrera/pefile) | 2024.8.26 | MIT | Python package, not in the repository |
| [Unicorn](https://www.unicorn-engine.org/) | 2.1.4 | GPL-2.0 | Python package for tests only, never shipped |

## Material in the pictures of the launcher

The shapes of the landscapes in `assets/launcher/` were drawn from models of [Poly Haven](https://polyhaven.com/), all CC0, with
[Blender](https://www.blender.org/): `jacaranda_tree`, `island_tree_01`, `island_tree_02`, `tree_small_02`,
`fir_sapling_medium`, `grass_medium_01`, `grass_medium_02`, `shrub_03`, `boulder_01` and `namaqualand_boulder_02`.

Everything else in them, the logo, the icons, the ribbon and the pointer were drawn for this project.
