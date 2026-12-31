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
| [pcrecomp](https://github.com/sp00nznet/pcrecomp), copyright (c) 2026 sp00nz | `c5ef9775e773f1d6f1c198b97770a3e5230dfa51` | MIT | submodule `pcrecomp/`, changed at build time by `patches/pcrecomp/`. Its translator, ported to C, is in `recomp/`: every file from it says so in its first lines |
| [SDL](https://github.com/libsdl-org/SDL) | 3.4.22 | Zlib | downloaded by CMake, linked into the program |
| [Input Prompts](https://kenney.nl/assets/input-prompts) by Kenney | 1.5A | CC0 | `assets/prompts/` |
| [stb](https://github.com/nothings/stb): stb_image, stb_image_write, stb_truetype, stb_dxt | `21866938dc8288aec83f31bb02e655a0d3847cd7` | MIT or public domain | downloaded by CMake, compiled into the launcher and the program of the game |
| [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN), copyright (c) 2021 Xintao Wang | network `realesr-animevideov3-x4`, release 0.2.5.0 | BSD-3-Clause | `assets/launcher/realesr-animevideov3-x4.ncnn`, licence next to it. `launcher/sharpen.c` runs it and is our own code |
| [Sansita](https://github.com/Omnibus-Type/Sansita) by Omnibus-Type | 1.006, from Google Fonts | OFL-1.1 | `assets/launcher/` and `site/fonts/`, licence next to it. The letters of the logo are cut out of it, and the program of the game holds the bold one for its wheel menu |
| [Capstone](https://www.capstone-engine.org/) | 5.0.9 | BSD-3-Clause | downloaded by CMake, its x86 part is linked into our recompiler. Also a Python package for the tools |
| [pefile](https://github.com/erocarrera/pefile) | 2024.8.26 | MIT | Python package for the tools, not in the repository |
| [LLVM](https://llvm.org/) with Clang and LLD | 23.1.8 | Apache-2.0 with LLVM exception | built by `tools/small_clang.py`, comes with the launcher in `clang/`, licence next to it |
| Headers of [mingw-w64](https://github.com/mingw-w64/mingw-w64) | 14.0.0 | public domain and ZPL-2.1 | downloaded by CMake on Linux and macOS, only the types and numbers of Windows are used |
| Headers of [mingw-w64](https://www.mingw-w64.org/) and helper functions of LLVM, from [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) | 20261215 | see `COPYING.MinGW-w64-runtime.txt`, Apache-2.0 with LLVM exception | come with the launcher in `clang/`, licences next to them |
| [Unicorn](https://www.unicorn-engine.org/) | 2.1.4 | GPL-2.0 | Python package for tests only, never shipped |

## Loaded by the player

The launcher loads these only when the player asks for it, from their makers. They are not part of this project and no package holds
them.

| Project | Version | Licence |
|---|---|---|
| [Real-ESRGAN-ncnn-vulkan](https://github.com/xinntao/Real-ESRGAN-ncnn-vulkan) with [ncnn](https://github.com/Tencent/ncnn), and the model of Real-ESRGAN | 20220424 | MIT, BSD-3-Clause |
| [UltraSharp](https://huggingface.co/Kim2091/UltraSharp) by Kim2091 | `920fe218c211f831b43cb30327f203e2b59f5dab` | CC BY-NC-SA 4.0 |
| Remacri by FoolhardyVEVO, from [Upscayl](https://github.com/upscayl/upscayl) | `a00d55fee90e0f9435d5eaa86e76700df8199af8` | CC BY-NC-SA 4.0 |
| Nomos8kSC by Philip Hofmann, from [Upscayl's models](https://github.com/upscayl/custom-models) | `4b6d2cfa59c7442af115dfc6e50fd8d7d40b96ef` | CC BY 4.0 |
| [ReShade](https://reshade.me/) by Patrick Mours | 6.9.1 | BSD-3-Clause |
| [reshade-shaders](https://github.com/crosire/reshade-shaders) | `fd0022170615ce0d8162d219bff07232fa6dd84f` | see the files |
| [SweetFX](https://github.com/CeeJayDK/SweetFX) by CeeJayDK | `93ddf39b357f5da534ed6d34ba4ec8cc7dcfa361` | MIT |

## Mods by players

[immortalTortilla](https://www.reddit.com/user/immortalTortilla) makes textures for all four games and gave the reason to read files made for TexMod. None of them are in
this project or in a package.

## Material in the pictures of the launcher

The shapes of the landscapes in `assets/launcher/` were drawn from models of [Poly Haven](https://polyhaven.com/), all CC0, with
[Blender](https://www.blender.org/): `jacaranda_tree`, `island_tree_01`, `island_tree_02`, `tree_small_02`,
`fir_sapling_medium`, `grass_medium_01`, `grass_medium_02`, `shrub_03`, `boulder_01` and `namaqualand_boulder_02`.

Everything else in them, the logo, the icons, the ribbon and the pointer were drawn for this project with scripts, see [Made with AI](docs/ai.md).
