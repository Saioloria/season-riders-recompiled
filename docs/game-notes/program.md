# Program

All numbers are for engine build `2007-12`, translated with pcrecomp `c5ef977`.

## Translation

- 13,542 entry points: 7,837 translated functions and 5,705 further entries into them.
- 435,797 instructions. All of them have a translation.
- The patched executable gives the same code except for `0x00403BF0`, the function with the changed byte. Six pieces of
  code behind it become entries of their own.

## Code that is not translated

Between the functions there are gaps. Most hold jump tables. Five hold code that nothing in the program refers to, all of
it from the C library: `0x0055999E` is a helper of the exception handling, `0x0055DDAA`, `0x0055DFD3` and `0x0055E0B5`
are helpers of the maths functions, and `0x0055E77A` is the 64-bit multiplication. The patched form has one more,
`0x00403FEC`, which it can no longer reach.

If a run reaches one of them, the program stops with its address, and it goes into `extra_entries`.

## x87

- The translation calculates in `double` and rounds each result to the precision that the control word asks for. The C library
  sets 53 bits at the start. The game creates its Direct3D device without `D3DCREATE_FPU_PRESERVE` (the flags are `0x44`), so
  Direct3D lowers it to 24 bits on that thread, and so do we. It stays that way: the control word is `0x003F` while
  playing. On the development PC a frame in the first village takes 5.9 ms with it instead of 5.2 ms.
- A result that is stored as `float` at once needs no rounding of its own. `tools/lift.py` leaves out 6,306 of 20,522.
- The position of the x87 stack and the exception flags in the status word are not kept. 3,481 places read the status
  word into `ax`, and all but one of those that use it test only the result of a comparison, which is kept. The exception
  is `0x0055E09C` in the C library, which tests the flag for an inexact result. Two more functions of the C library,
  `0x005626BA` and `0x005626C3`, read all exception flags.

## Start

`WinMain` is `0x00403BF0`. In this order:

1. It reads the title and the name of the icon from `init.txt` and creates an 800x600 window. The flag at `0x00594180`
   chooses between full screen (1, the default) and a window (0).
2. The CD form looks on every CD drive for the icon file and shows "Insert Star Stable 1 CD" until it finds it. Cancel ends
   the game. The patched form skips the result of this search.
3. It opens `data.csa` and creates `<local application data>\<title>\SaveGame\`.
4. It creates the Direct3D device with hardware vertex processing and for several threads, reads `Data\Word.pxw` and
   loads `Global.pxo` from the archive.

Direct3D 9 refuses to work on a desktop that is not visible. `Direct3DCreate9Ex` works there, but it has no managed
resources, so we create those as dynamic ones, for the player and in test runs.

Direct3D 9 keeps the function table of a device in the device itself and restores it at every `BeginStateBlock`, no
matter who calls it. Functions we put into that table are gone afterwards. We therefore give the device a table of our
own. It has to be larger than the documented one, because Direct3D keeps functions of its own behind it.

### Window and size

The game knows a window of 800x600 and an exclusive fullscreen mode of 800x600 or 1024x768. `0x00410070` looks for the mode: with pixel shaders 2.0 it wants 768 lines, and
if the desktop is wider than 1.4 to 1 (`0x0056F9FC`) it takes the first mode with 768 lines that is as wide. On a monitor of 2560x1440 this is 1280x768. The window of 800x600 is always there first. Our program always uses the window
and makes it as large as the screen for fullscreen. The game draws every size correctly if it starts with it. When the
size changes later, it only resets Direct3D and goes on with the old numbers, so `runtime/display.c` writes the new ones:

| Address (2007-12) | What |
|---|---|
| `0x005B496C` | width and height for Direct3D, set by the game itself at `0x0040FFE0` |
| engine object `+0x2E0`, `+0x2E4`, `+0x2F4` | width, height and their ratio |
| renderer at `0x005BA148`, `+0x54`, `+0xE4`, `+0x718`, `+0xAC` | three viewports and the ratio, filled once at `0x0041ACB0` |
| `0x005BA084` | left, top, right and bottom limit of the pointer |
| window `+0x26C` | layout: 0 has the size of the screen, 1 is 768 high and as wide as the screen, 3 is a dialogue |

A window calculates its scale once when it starts (`0x0050E9D0`), so all windows are laid out again.

Three things do not fit large or wide screens by themselves, and `view_arrange` in `runtime/view.c` corrects them. The menus are drawn
for a width of 1024 from the left edge, some of their parts hang on the right one. Our program keeps them together in the
middle and leaves only the picture on the left. Free windows have their place in pixels for 1024x768, so it is converted,
and questions stand in the middle. Every picture is moved by half a point, as Direct3D 9 needs it, but before the window is made larger: at 3456x2168 that is
1.4 pixels. The black bars of the opening scenes ended too early below and at the right, so the window with `BottomBorder` in it is moved back by the difference.

The game holds three dynamic vertex buffers and a render target. The usual Direct3D 9 refuses a reset while they exist, and
the picture stays black. `Direct3DCreate9Ex` allows it. The player's window and the test runs both use it, only
`--original` keeps the old one.

### What the camera sees

The game draws only what touches the view. `view_limits` in the engine's config (`0x00418CC0` in `2007-12`, `0x00418E00` in `2008-06`, `0x00418DF0` in `2008-11`, the same code) turns the camera into five
matrices whenever it moves: one for near and far, and one for each side of the picture. A test right before it (`0x00418C00`, `0x00418D40`, `0x00418D30`) puts a ball around a thing through them. People, buildings,
trees and the pieces of the ground all pass it.

The limits at the left and right stand at angle x ratio x 0.55 from the middle. The angle is 80 degrees from top to bottom in all four games (renderer `+0xA8`), the ratio is that of the picture (`+0xAC`). That
grows in a straight line, but what the picture really shows does not:

| Picture | Shown to each side | Kept by the game | Kept by us |
|---|---|---|---|
| 4:3 | 48 degrees | 59 | 59 |
| 16:9 | 56 | 78 | 78 |
| 21:9 (3440x1440) | 64 | 75 | 75 |
| 32:9 | 72 | 24 | 82 |

Beyond 90 degrees both limits lie behind the camera, and what they have in common gets narrower again. From about 2.6 to 1 on, things inside the picture were missing. Where less
than 10 degrees are left beside the picture, `hook_view.c` puts the limits 10 degrees outside of it, about as far as in 4:3. Up to 21:9 nothing changes, and `--original` keeps the limits of the game.

## Input

- The mouse comes from Windows: the game reads how far the pointer moved, puts it back to the same place in the window and
  moves its own pointer. The buttons and the wheel come as window messages, text as `WM_CHAR`.
- The game reads the whole keyboard from DirectInput 8 once a frame (`0x00411834`). `0x004123E0` onwards fills a table with
  two keys for each action. W, A, S, D and the arrow keys work on foot and on the horse.
- The only text field found in the four games is the name of the rider, `/Menu/NewGameMenu/Selections/PlayerNameEdit`. `input.c` asks
  the system for text input only while it is shown. An input method of the desktop may otherwise keep the keys: Plasma
  Keyboard opens a list of accents when a key is held, and after that the game gets no key at all.
- The same code can read joysticks, up to eight axes and 32 buttons each, but nothing has been found that opens one. We do
  not use it: `runtime/controls.c` turns every device into the keys the game expects, so it works for all engine builds.
- The right mouse button turns the camera quickly. Everything is in the game's own help, `Data\Help.mht`.

### Windows

Everything the player clicks is an object in a tree that begins at the engine object. `runtime/view.c` reads it, and the
script command `tree` lists it.

| Offset (2007-12) | What |
|---|---|
| `+0x04`, `+0x08`, `+0x28`, `+0x30` | class, name, parent, first and last child |
| `+0x6C` | `0x1` active, `0x20` enabled, `0x2000` visible |
| `+0x84` | left, top, right and bottom around the object's own position |
| methods `0x6C`, `0xF4`, `0xFC` | matrix with the position in pixels, width and height |

Sizes count in units of a screen 768 high. Classes: `0x27` Cursor, `0x29` Window, `0x2A` Button, `0x2B` Edit, `0x2F`
TableView, `0x5F` TextDialogView, `0x66` PlayerItemSelectionView, `0x75` PlayerItemView, `0x7D` a person, `0x7E` a horse.
A click on a button is event `0x2914`. A TableView moves its choice by the number written to `+0x43C`, and `0x004FDF18` does it. `+0x434` then holds the row before the step, only after a click the chosen one, and `+0x438` is no row. `+0x258` is how far it is scrolled: negative after the mouse, positive after `+0x43C`. We therefore choose the row and scroll ourselves, the way the mouse does. The Cursor holds the
object below the pointer at `+0x84` and its picture at `+0x344`. The size at `+0x358` is 0.5 when it is too far away.

A list asks its owner (`+0x240`) with message `0x2E12` for the number of rows and tells it with `0x2E15` which row is
chosen. Event `0x2E11` reports the choice. The Cursor learns one to two frames later what is below a new position.

Lists come in two kinds: some have rows of their own objects of class `0x39`, others ask their owner. The number of rows is
the height at `+0x260` divided by the height of a row at `+0x3E4`. `+0x258` is how far a list or a text is scrolled,
negative numbers go down.

Messages `0x13F` and `0x140` open and close a window. Its scripts call them `Start` and `Stop`. The windows are
`CharacterSheet`, `HorseSheet`, `InventoryWindow`, `QuestWindow`, `MedalWindow`, `HelpWindow` and `MapWindow`.

`0x0041CC20` copies an object with its look and scripts. A copy can be clicked and lights up only after it was switched on
with message `0xFE`, because the game keeps a list of what is below the pointer. Message `0x2755` sets a text. An object's
scripts are at `+0x64`, 0x44 bytes each, with the event at `+0x3C`.

Texts go through `0x0040C440`, which reads them in the code page of Windows (`GetACP`). `imports.c` answers with UTF-8 while
we set a text, so all seven languages look right on every computer. `Data\Word.pxw` holds the game's words: a header of 16
bytes, then for each word two numbers, the length of its key, the key, the length of the text and the text.

A hidden object does not follow when its window changes its size, and stays out of place when it is shown again. So
everything hidden is shown for the moment of the change.

Bit `0x20` at `+0x6C` of an object only says that its place has been calculated. Whether a view can be used is the answer to
message `0x2711`.

Scripts are plain text. `0x00428560` runs one for an object and writes into the text while it does, so the text must not be
a constant. The game saves with the script function `SaveHack` of `/Mission`, also from the main menu.

`0x00416CA0` of `2007-12` unloads what nobody uses any more. It deletes single objects as if they were arrays and reads the four bytes in front of them as a count. Windows has data of its heap there, never zero, and then the destructor runs
once. With a zero there it runs never, and the object stays in memory with its textures.

A new game removes the whole world at once, and things in it can disappear at any time. Never keep the address of an object
of the world from one frame to the next. Looking through the whole tree takes 0.2 ms on the development PC.

The words are a table at `+0x3B8` of the engine object. `0x0041BCA0`, a method of it, throws the old ones away and reads a file, so
the language can change while the game runs. A view replaces the key of its text at once and forgets it. `engine_translate_views`
therefore asks every view for its text with message `0x2756`, looks it up among the old words and sets the new one.

### Places

`global/WarpPoints` holds 20 places all over the island, for the developers' hidden menu `WarpToLocation`. The script
`global/Horse.SetOrientationByObject("global/WarpPoints/Valdale");` takes the horse with its rider there. Right after it the camera
is below the ground, in the saved game everything is in its place.

A competition shows `CompetitionWindow` or `CompetitionWindowDressage`, and `global/RaceResultWindow` after it. Each of the first two is a window with a view of the same name in it. `global/CompetitionWindow` finds the view, and that one stays started when the competition is over, in all three
engine builds and in the original too. Only its parent, the window, is stopped. So `engine_in_competition` asks both.

### People and things

| What (2007-12) | Where |
|---|---|
| picture for the pointer and 0.5 if too far away | message `0x1AF` to the object |
| does it take the carried thing | method `0xBC` with the place the thing comes from |
| in reach | `+0x130` of a person, `+0x1A4` of a thing. Set at `0x0048A602` when the rider's feeler enters its area |
| answers at all | message `0x38A9` gives bit 0 of `+0xE4`. It is 0 for a thing whose task is not open, such as the hay in the stable, although it can be seen and has a picture for the pointer |
| may be clicked | message `0x38AC` with `0x20` when the feeler enters, `0x38AD` with `0x20` when it leaves (`0x0048A5F0`, `0x0048A591`; people `0x00488105`, `0x004880DE`). The mark above only changes the picture for the pointer: without the message a click does nothing. The numbers are the same in all three builds |
| place a carried thing comes from | `0x005BA1E4`, 0 if nothing is carried |
| quests of a person | `+0x138` to `+0x13C`, eight bytes each: the quest and its role, 2 gives it, 4 takes it back. A click (`0x00489080`, in `2008-06` `0x00489890`, in `2008-11` `0x00489880`) looks for one in state 1 that the person gives, or in state 2 or 3 that it takes back. Without one it does nothing, although the pointer shows the balloon |
| kinds of things it takes | `+0x15C` of the thing, compared with `+0xDC` of the item. `+0x1FC` bit 2 of the item allows using it |

The saddle does not come into reach while the rider wears the first cap, `Hat_D` (`0x0048A5C6`).

### Places for things

The places of the bag, the shop, the clothes and the quick slots are views of class `0x75`. The offsets are the same in all three builds:

| What | Where |
|---|---|
| kind: 0 bag, 1 shop, 2 clothes, 3 waste bin, 4 sale | `+0x26C` of the place |
| kinds of things it takes | `+0x274`, compared with `+0xDC` of the thing |
| thing in it | `+0x2B4`, 0 if it is empty |
| flags: 1 gives its thing, 2 takes one, 4 locked | `+0x2B8` |
| the thing belongs to the player | `+0xD4` of the thing. Something new needs an empty place, something owned may change places with another |
| the thing can be sold and thrown away | bit 1 of `+0x1FC` of the thing |

A thing is put down by method `0x28C` of the place: `0x004F57A0` in 2007-12, `0x004F9040` in 2008-06, `0x004F90D0` in 2008-11.

### Quests

A quest is an object of class `0x7B` below `global/Quests`, such as `E1_Quest_L01_003`. Its words have the same name with
`_Name`, `_Text` for the quest window, `_Giver`, `_Incomplete` and `_Complete` for the dialogues.

| What (2007-12) | Where |
|---|---|
| state | `+0x74`: 0 not yet, 1 can be taken, 2 taken, 3 conditions met, 4 completed |
| messages to a quest | `0x00486E30`. `0x2796` asks for its line in the quest window, only states 2 and 3 answer. `0x2E15` means that it was chosen |
| text field of the quest window | `0x005BA5A8` |
| puts names into a text, such as that of the rider | `0x0040DBC0`, for wide letters. Its buffer holds 4096 of them |

Taking a quest runs its script, which also starts the 11 competitions of `E1_Races.pxo`. Seven quests want a competition that
exists only in the developers' `QuestWorld_1.pxo`, which the game does not load, so nothing starts for them: `L00_024`, `L00_045`,
`L01_007`, `L02_012`, `L03_008`, `L05_004` and `L07_005`. Whether anybody in the game offers them is not known.

### Menu key

In a game that was loaded the game's own menu key does nothing: `0x00479763` looks for `/Inventory/FadeDownGoToMenu`, which
these data do not have. `focus_menu_key` presses the menu button of the bottom row instead if the game has not opened the
menu by itself. `--original` keeps the old behaviour.

### Horse and saving

- The rider gets on and off through the object `HorseSaddleItem`. It can be clicked only after the quest `E1_Quest_L01_010`,
  and the rider needs a helmet. The horse has more such objects for cleaning, feeding and watering.
- The object `Mount` in the game's hidden developer menu finishes the quests up to that point and sits on the horse.
- A save point opens `SaveDialog` with the buttons `SaveAndContinue`, `SaveAndRestButton` and `SaveAndQuitButton`. A game saved
  on the horse loads with the rider on the horse.

### Actions

An object asks for an action by number. Keys are `0xFF` plus the DirectInput code, so W (`0x11`) is `0x110`.

| Address (2007-12) | What |
|---|---|
| `0x0041C5D0`, `0x0041C5E0`, `0x0041C5F0` | value of an action, pressed in this frame, let go in this frame |
| 0 and 1, 2 and 3 | walking sideways and forward, turning the camera sideways and up |
| `0x80`, `0x81` | left and right mouse button |
| `0x00480FA0` | reads the keys on foot. `+0xAC` and `+0xB0` hold the direction: 0.5 walks, more than 0.8 runs |
| `+0xC0` of the player | the direction, as an angle. The body follows it in every frame, so the script command `SetRotationY` has no effect. The same in all three builds (`0x00480B08`, `0x00481033`, `0x00481023`). It is stored in a new saved game |
| `+0xC8` of the player | time spent walking. After 0.8 seconds the check at `0x00484577` runs instead |
| `+0x3E8` of the player | 1 while the camera swings behind the player (`0x00484138`) and A and D steer. 0 walks as seen from the camera |
| `+0x114`, `+0x124` of the player | 1 while standing still, when the camera does not swing by itself; the camera |
| `0x00424DE0`, `0x004070E0`, `0x0043C1D0` | direction an object faces, angle of a direction, angle of a camera. The camera is behind an object when its angle is that of the opposite direction |
| `0x00450500` | reads the keys on the horse, `0x00450A50` updates it |
| `+0xD8` of the horse | 0 stands, 1 to 5 the gaits, 6 goes backwards, 7 jumps, 10 and 11 brake |
| `+0x74`, `+0x8C` of the horse | the steering from -1 to 1, and the direction as an angle. The steering is added to the direction in `0x00451A10`, `0x00451CF0` and `0x00451CE0`, with the same offsets in all three builds. In halt the direction stays as it is |
| `+0xE8`, `+0xF4`, `+0xFC` of the horse | the speed asked for, the speed now, the fastest |
| `+0x26C`, `+0x270`, `+0x274` of a bar (class `0x2D`) | least, most and present value, the same in all three builds. The message `0x2BFA` sets it |
| `global/PlayerLevel` | the level. The message `0x58F2` reads such a value |
| `+0x208`, `+0x210` of the horse | the camera, and the seconds since it was turned. After 1 second it swings back, from 4 seconds on at full speed (`0x00450BD3`). In halt the seconds stay at 0 |
| `0x00410B50` | asked before the pointer is drawn |
| `0x00415940` | draws one entry of the list of a frame. The entry begins with its kind, followed by a matrix. The table at `0x00416794` leads to the code of each kind: 1, 2, 4 and 13 are things in the world, 5 is a picture in pixels, 6, 7 and 9 belong to the world too, 10 lets an object draw itself, such as the ground. 3, 8, 11 and 12 draw nothing |
| `0x004196D0` | puts into that list a picture into a rectangle in pixels, the pointer among them, which is always 32 pixels wide |
| `0x0040D200` | finds the element below the pointer and stores it at `0x005D6848` |

### Fonts

| What (2007-12) | Where |
|---|---|
| draws a text | `0x004DED80`, a method of the font. The text is the second argument, the scale the seventh and eighth |
| measures a text, one line and all | `0x004DE230`, `0x004DE570` |
| height, last letter | `+0x88`, `+0x98` of the font |
| glyph number of each letter, glyphs | `+0x9C`, `+0xA4`, with their count at `+0xA0` |
| a glyph | 24 bytes: place in the picture as four numbers from 0 to 1, then distance, width and step to the next letter |
| place of a text in its button | `+0x1D4`: `0x04` in the middle, `0x08` on the right, `0x02` on the left, `0x20` and `0x10` for the height. The same in all three engine builds |
| text of a button | `+0x184`, the same in all three engine builds |
| side of the window a view keeps its distance to, read at `0x0050BEEB` | `+0xB4`: `0x02` left, `0x04` right, `0x08` top, `0x10` bottom, none of a pair the middle |
| picture of the font | first texture (`+0x90`) of the material at `+0xBC`. The Direct3D texture is at `+0x88` of it, in DXT3 for `Arial_11` and `Arial_14` |

The fonts have Greek and Cyrillic letters, which the game never shows. `font_pictures.c` takes nine of the Greek glyphs for
pictures of keys and buttons. It replaces the font's texture with one of twice the height and paints the pictures into the
lower half, in the size they have on the screen. In the texts they are the letters U+0531 to U+0539. `texts.c` puts them
there while the game reads `Data\Word.pxw`, by handing it a changed copy that Windows deletes when it is closed.

The texts of all languages are written with small and capital letters. Speech bubbles show only capitals because their font, `CCJoeMad_SW_12`, draws both alike. With "Speech bubbles: normal"
`hook_text.c` hands the engine `Arial_14` instead, which every game brings along. `load_font` in `config/` gets a font by its name: a method of the object at `resources`, with the name and three
zeros. It gives back a font that is already there and counts it once more, so it stays when a saved game is loaded. The caller puts the picture of its own font into the first stage before a text
is drawn, so ours is put there for as long as that takes.

## Physics

The game uses the Open Dynamics Engine 0.7 with its OPCODE for meshes. `0x00407FA0` moves the world on by one step, `0x00513C80`
or `0x00513C10` behind it are the engine's two ways to do that. `0x004080D0` and `0x004080E0` look for collisions, and
`0x004ABBC0` takes every contact. The world update around them ends at `0x004D92FF`.

In a test run with `--verify` every fifth of these calls runs twice from the same state: once our translation, once the machine code of the
original, which lies at its old addresses in the same process. Then every number both of them wrote is compared. At three
places of the story, riding, jumping, sprinting and walking, 2,832 calls wrote 60,690 numbers, and none was different, down to
the last bit.

Between the two the memory is put back page by page. All other threads of the program stand still meanwhile, or what they write into the same page would be lost. Files that are just being
read are read to their end first, because Windows cannot read into a page that is locked. `stop_others` in `original.c` does both.

What the game itself calculates around that, such as the way the horse steers, is only covered by `make check`.

### Time between two pictures

A gap of more than 0.1 seconds between two pictures counts as 1/60 of a second, so the game does not jump after a pause.

| What | 2007-12 | 2008-06 | 2008-11 |
|---|---|---|---|
| limit | `0x0056F5D8` | `0x005735E8` | `0x005735E8` |
| comparison | `0x004D794D` | `0x004D900D` | `0x004D909D` |

## Files

Found in 2007-12. The game asks one object for every file, its address stands in the global `0x005941B4`, which `0x00404BA0` sets.

| What | Where |
|---|---|
| files on the disk | object of `0x00404B90` with the table `0x0056F4A8` |
| archive `data.csa` | opened by `0x00405750`, object at `0x00595E38` with the table `0x0056F520` |
| open a file of the archive | `0x004053D0`, the same address in all three builds |
| size and place of a file | `0x00405510`, `0x004055B0` |

A name that is not in the archive is not found, whatever lies beside it on the disk.

## Graphics and sound

- The game sets its texture filters once at the start, for eight stages, and never again. A reset of Direct3D forgets them, so our
  `reset` in `runtime/direct3d.c` sets them again. `0x0040FFE0` resets, called for `WM_SIZE`, with the parameters at `0x005B496C`.
- It asks for a back buffer that can be locked but never locks it. Smooth edges need one that cannot be locked.
- Once a frame it draws into a texture of 512x512. With smooth edges the usual depth buffer does not fit that one, so it gets its
  own.
- Alpha to coverage makes leaves softer, but the clouds get steps and the grass becomes transparent. So it is off.
- Our program asks for the sharpest filter the graphics card has, up to 16 samples, which keeps the ground clear in the distance.
- Vertex buffers are created in Direct3D's managed pool without flags, so reading them is fast. The game relies on that:
  `0x004E7850` animates the characters on the processor, directly in the locked buffer, and reads its own results back.
- In the game's own code that function and the vector functions `0x00405BB0`, `0x00405C60` and `0x00405CE0` take about
  70 % of the time in the first village. Our version in `runtime/hook_animate.c` calculates four numbers at once and in
  single precision. On the development PC a frame there takes 5.9 ms instead of 17.4 ms. 265 million values of a test run
  were compared with the game's own code, the largest difference was 0.0000014.
- The mouse wheel changes the gait: one step up is the action `0xA0` and rides faster as `0x110` does, one step down is `0xA1` and rides
  slower as `0x11E` does. A step changes the wanted speed by 20, slow gaits by 10.
- The camera tilts as long as the pointer lies within 10 pixels of the upper or lower edge, measured on the horse in `2007-12` with 600 and 1200 lines. At
  the lower edge it rises, at the upper one it sinks. The code for it has not been looked up.
- The wellbeing of the horse, the yellow bar, is the mean of the other four and stands at `+0x38C` in `2008-11`. Each picture `0x004510E0` lowers the wanted speed by it: below 75 % from more than 95 to 70, below 50 % from more than 80 to
  70, below 25 % from more than 60 to 50. From 90 a further step went to 100 and was thrown back to 70, so that
  riding faster made the horse slower. `hook_controls.c` lets no step count that the wellbeing does not allow, and the horse stays at its fastest. The help of the game names the limit too. The offset is the same in all three builds.
- A thing that takes something, with a number at `+0x15C`, does nothing without it, such as a well without a bucket. `interact.c` shows no button there until a fitting thing is carried.
- When the rider gets on or off, the place of the figure changes by 1.75 at the end of the movement, and sometimes the pose follows one picture later. In between the figure is drawn that much too low or too high. `rider.c` notices the change, and `direct3d.c` leaves
  the picture before it on the screen for this one. Seen in `2008-11`, the others work the same way.
- On foot the game turns the camera with the time of the picture before, not of this one.
- On the horse the values for turning the camera count once for each picture, on foot for the time that has passed. At 200 pictures a second a stick turned the horse's camera more than three times as fast as at 60. `hook_controls.c`
  multiplies them with the time of the picture, so that it is always as fast as on foot. This is the same in all three builds.
- `0x0044F3E0` sets the state of the horse in `2007-12`. 0 stands, 1 to 5 are the gaits from walking to a fast gallop, 6 goes backwards, 7 jumps, 10
  rears and 11 stops hard. Stopping leads from the gallop to 11, from slower gaits to 10. The jump action in halt leads to 10 too.
- The game uses little of DirectSound: buffers with volume, pan, frequency and a position in the world, and one listener. It
  sets positions as deferred, and `0x0040F9A0` moves the listener and applies them all at once. Two sounds next to the camera are
  already louder than the limit, which is cut off in DirectSound and made softer in `mixer.c`.
- The main loop from `0x00404470` draws only when no message waits, the window is not minimized and `GetFocus` names it. Behind another window the picture stands still and the loop
  only asks for messages. This is the same in all three builds. Controllers go on sending meanwhile, and SDL drops everything new once 65,535 events wait, also that the
  window is in front again. That is why `pump` in `runtime/host/window.c` takes every kind of event out, those of controllers too.
- Without focus the original is silent, because none of its buffers asks to play in the background. Ours does the same.
- Some recordings of the gallop on the disc crackle by themselves.
- Sound is DirectSound 8 with 3D buffers. The first village loads 186 sounds. Long ones are read piece by piece into a buffer
  of 65,152 bytes. `0x004E9A70` starts a sound, and `+0xA0` of it is the reader, with the sound's object at `+0x78`. Its name
  begins with `MU_` or `MainTheme` for music.
