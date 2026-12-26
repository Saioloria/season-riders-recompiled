# Files in the archive

What is known about the files in `data.csa`, checked on 2026-12-26 with the archives of all four games. The archive itself
and its list of files are in [KICKSTART.md](../../KICKSTART.md), section 4. All numbers are little endian. A text is its
length as 32 bits, followed by that many characters.

Textures, materials and models begin alike: two 32-bit numbers, the name, a number, and the path of the file it was made
from.

## Textures, `.pte`

After the beginning follow a few fields that are not known, and then a whole picture file. Search for its first bytes:

| First bytes | Picture | How many |
|---|---|---|
| `DDS ` | DDS, either DXT or uncompressed with 32 bits a pixel as blue, green, red, alpha | all others |
| `FF D8 FF` | JPEG, 4000x3000 | one in Winter, Spring and Summer: `E2_Loadscreen` |

`E1_Menu` to `E4_Menu` are the pictures of the main menu, 512x512, one for each game. The right part is black, because
the entries of the menu are drawn there. Each game also holds the pictures of the ones before it.

## Materials, `.pmt`

They name their textures as file names that end in `.tga`. The texture has the same name with `.pte`.

Files of the same name differ between the games. `StableHouse_Stonewall_03`, for example, shows another texture in Winter
than in Autumn.

## Models, `.pme`

A model has several parts. Each one has a name, the name of its material, and then:

| Size | Content |
|---|---|
| 4 bytes | kind of primitive as in Direct3D: 4 is a list of triangles |
| 4 bytes | vertex format as in Direct3D. `0x112` in every part looked at: position, normal, one pair of texture coordinates |
| 4 bytes | number of vertices |
| 4 bytes | number of indices |
| 2 bytes each | indices |
| 32 bytes each | vertices: three floats for the position, three for the normal, two for the texture |

The Y axis points up. Between the parts lie fields that are not known. In some horses the saddle and the bridle are stored
in other units than the body, so they are moved by their bones.

The other kinds of files have not been looked at yet.
