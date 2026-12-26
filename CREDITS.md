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
| [stb](https://github.com/nothings/stb): stb_image, stb_truetype | `21866938dc8288aec83f31bb02e655a0d3847cd7` | MIT or public domain | downloaded by CMake, compiled into the launcher |
| [Marcellus](https://github.com/google/fonts/tree/main/ofl/marcellus) by Brian J. Bonislawsky | Google Fonts | OFL-1.1 | `assets/launcher/` |
| [Alegreya Sans](https://github.com/huertatipografica/Alegreya-Sans) by Huerta Tipografica | Google Fonts | OFL-1.1 | `assets/launcher/` |
| [Capstone](https://www.capstone-engine.org/) | 5.0.9 | BSD-3-Clause | Python package, not in the repository |
| [pefile](https://github.com/erocarrera/pefile) | 2024.8.26 | MIT | Python package, not in the repository |
| [Unicorn](https://www.unicorn-engine.org/) | 2.1.4 | GPL-2.0 | Python package for tests only, never shipped |

## Material in the pictures of the launcher

The room, the medals and the landscapes in `assets/launcher/` were built and rendered in [Blender](https://www.blender.org/).
Models, textures and skies from [Poly Haven](https://polyhaven.com/), all CC0, were used in them:

- Room: `Lantern_01`, `cassette_player`, `vintage_binocular`, `postcard_set_01`, `horse_head`, `wooden_bowl_01`,
  `food_apple_01`, and the textures `weathered_planks`, `rough_wood`, `wood_table`, `kitchen_wood`, `brown_leather`
- Landscapes: `jacaranda_tree`, `island_tree_01`, `island_tree_02`, `fir_sapling_medium`, `quiver_tree_01`, `quiver_tree_02`,
  `grass_medium_01`, `grass_medium_02`, `periwinkle_plant`, `modular_fort_01`, `namaqualand_cliff_02`,
  `namaqualand_boulder_02`, `rock_face_02`, the textures `leafy_grass`, `snow_02`, `red_laterite_soil_stones`,
  `aerial_grass_rock`, `rocky_terrain_02`, `rock_face_03`, and the skies `belfast_sunset_puresky`,
  `qwantani_dusk_2_puresky`, `kloppenheim_06_puresky`, `qwantani_sunset_puresky`

The rider is shaped after "The Horse in Motion" by Eadweard Muybridge, 1878, which is in the public domain.
