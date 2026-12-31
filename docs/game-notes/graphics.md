# What the games ask of Direct3D 9

Recorded with `tools/play.py --trace-graphics` on 2026-12-27, about 40 seconds in the first village of each game with its windows open, all three engine builds.
Races, shops, the ends of the games and effects such as heavy snow were not part of it. A renderer has to say loudly when it meets something else.

| Part | Used |
|---|---|
| Vertices | seven formats: `XYZ` with `TEX1`; the same with `NORMAL`, with `DIFFUSE`, or with both; `XYZRHW DIFFUSE TEX1`; `XYZ DIFFUSE TEX2`; `XYZ NORMAL TEX4` for the ground |
| Drawing | triangle lists and strips, with and without 16-bit indices, and strips from memory. About 2,200 draws a frame in the village of Autumn |
| Vertex shaders | none |
| Pixel shaders | two or three, made with `D3DXAssembleShader`, only for the ground: one or two mask textures blend three or seven ground textures, times the light |
| Light | one directional light, a material, no specular, no ambient state |
| Fog | linear, calculated for each vertex, with the distance as range |
| Texture stages | take one argument or multiply texture, diffuse and texture factor. Stage 0 also has `BUMPENVMAP` for water, whose stage 1 projects a texture with the position in front of the camera |
| Alpha | test greater or equal, blending with the source's alpha onto one or inverse alpha |
| Clip plane | one, for reflections |
| Textures | `DXT1`, `DXT3`, `A8R8G8B8`, `X8R8G8B8`, `V8U8`, and one target of 512x512 |
| Fill mode | solid. One kind of drawing asks for wireframe, `0x00413F48` in `2008-11`. Summer uses it for a moment at the end of the opening scene, behind the white fade |
| Never | stencil, scissor, vertex shaders, cube and volume textures, point sprites, sRGB, separate alpha blending |

The calls of our own hooks are in the recording too, such as `StretchRect` for screenshots.

## Fewer trees without NVIDIA or AMD

From engine `2008-06` on, the game asks for the maker of the graphics card before it creates the device (0x004103DC). Unless it is `0x10DE` (NVIDIA) or `0x1002` (ATI, now AMD),
the game turns its detail down: large trees are missing, and the reflection in the water has 512x256 points instead of 512x512. `2007-12` does not ask. So cards of Intel still get the poorer
picture with Direct3D 9. Our own renderer names itself NVIDIA, so that everybody gets the full one.
