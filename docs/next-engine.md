# From Autumn to the next game

How engine build `2007-12` became playable, as a path for `2008-06` (Winter) and `2008-11` (Spring and Summer). What is
known about the program itself is in [program](game-notes/program.md), the tools are in [development](development.md).

## Order

1. **Unpack.** `tools/unpack.py` knows all four games. Hashes and entry points of the other two builds are already in
   `config/`.
2. **Translate.** `make lift ENGINE=2008-06`. Read `gen/<engine>/report.json`: `errors` and `unimplemented` have to be empty.
3. **Compare.** `make check ENGINE=2008-06` with several seeds. Autumn has six known differences. Each has its reason in the
   config, and the same functions will appear again.
4. **Start.** A hidden run without hooks and addresses, in both forms. A missing entry stops with its address. Autumn needs
   none of its own in `extra_entries`.
5. **Hooks and addresses**, see below. Each works on its own, so add them one by one and look at the pictures after each.
6. **Everything around it**: controls, menus, windows, settings. This code is shared and only needs the addresses.
7. **Play it through by script**, then by hand.

## Addresses

`config/engine-<build>.json` holds them. A field that is missing is 0, and most of the code then leaves its feature out.

Most functions did not change between the builds. This compares the first 40 instructions, with addresses and jump targets
left open and everything else exact, so a hit also means the same offsets inside that function:

| Name | 2007-12 | 2008-06 | 2008-11 |
|---|---|---|---|
| `find_object` | `0x00427000` | `0x00427110` | `0x00427100` |
| `copy_object` | `0x0041CC20` | `0x0041CD20` | `0x0041CD10` |
| `run_script` | `0x00428560` | `0x00428670` | `0x00428660` |
| `walk_input` | `0x00480FA0` | `0x00481500` | `0x004814F0` |
| `pointer_shown` | `0x00410B50` | `0x00410B70` | `0x00410B60` |
| `draw_picture` | `0x004196D0` | open | open |
| `horse_obeys` | `0x00450160` | `0x00450350` | `0x00450340` |
| `facing` | `0x00424DE0` | `0x00424EF0` | `0x00424EE0` |
| `vector_angle` | `0x004070E0` | `0x004070D0` | `0x004070D0` |
| `camera_angle` | `0x0043C1D0` | `0x0043C2E0` | `0x0043C2D0` |
| `draw_text` | `0x004DED80` | `0x004E0040` | `0x004E00D0` |
| `measure_line` | `0x004DE230` | `0x004DF4F0` | `0x004DF580` |
| `measure_text` | `0x004DE570` | `0x004DF830` | `0x004DF8C0` |
| `fill_text` | `0x0040DBC0` | `0x0040DB90` | `0x0040DB90` |

These are candidates. Nothing of the other two builds has run with them yet.

Still to be found:

| Name | Why, and how it was found in Autumn |
|---|---|
| `action_value`, `action_pressed`, `action_released` | methods of nearly every object, in about 97 tables. Each only jumps on to the engine, so the pattern has four hits. `walk_input` calls `action_value` as method `0x94` of the rider |
| `assign_text` | two hits. In Autumn 208 places call it, the other one can be told apart by that |
| `horse_input`, `quest_message`, `animate` | they changed. `horse_input` calls `horse_obeys` and asks for the actions 0 and 1. `quest_message` is the message function of the class named `Quest`. `animate` was found by measuring, as the function that takes the most time |
| `engine_object`, `renderer`, `screen_size`, `fullscreen` | data. Find the same instruction in a function both builds share and read its address |
| `pointer`, `pointer_base`, `pointer_area`, `hovered`, `carried`, `modal_window`, `quest_text` | data, in the same way |

Helpful ways that worked:

- The program names its script functions. The place that registers `SetQuestState` gives the message number, and the number
  leads to the code. A message to ask is one higher than the message to set.
- Windows functions are a way in: who calls `GetCursorPos`, `SetVolume` or `ReadFile`.
- Print the object tree with the command `tree` of a test script.
- Text in the archive `data.csa` shows the names of windows and buttons and what they do when clicked.
- Never trust a guess that fits by chance. Bit `0x20` of an object looked like "can be used" for days, but only says that its
  place is known.

`load_texts` was found through the text `Word.pxw`: the function that names it calls the loader right after.

Without any address work: smooth edges, the clear ground, sharper textures, the wheel menu's pictures and the look of the
buttons. Sharper textures are recognised by their content, so the launcher can make them for every game now.

## Offsets in the code

The distances inside the game's objects stand as `#define` in the runtime. They are those of `2007-12`. For the next build
each one is either confirmed or moves into the config.

| File | Objects |
|---|---|
| `view.c`, `view.h`, `engine.c` | objects, views, windows, classes, methods, messages |
| `focus.c`, `pages.c` | lists, selectors, scrolled texts |
| `hook_controls.c` | the horse and the walking rider |
| `display.c` | size and views of engine and renderer |
| `font_pictures.c` | fonts, glyphs, materials, textures |
| `sound.c` | the sound that plays |
| `quest_log.h`, `hook_quest.c` | quests and lines of their list |
| `hook_animate.c` | meshes and their buffers |

`start.c`, `settings_menu.c`, `menu_extras.c`, `quest_log.c`, `pages.c` and `interact.c` also name windows and buttons of the
game, such as `MainMenu` or `QuestWindow`.

## Hooks and their reasons

| Hook | Reason |
|---|---|
| `animate` | took about 70 % of a frame |
| `action_value`, `action_pressed`, `action_released`, `walk_input`, `horse_input` | controllers, sprinting, the camera, original or modern controls |
| `pointer_shown` | no pointer while a controller is used |
| `draw_picture` | the first call after `pointer_shown` draws the pointer, which has to grow with the picture |
| `run_script` | buttons of our own with scripts that begin with `recomp` |
| `draw_text`, `measure_line`, `measure_text` | pictures of keys and buttons in texts |
| `quest_message` | dialogues and completed quests |

## Faults that cost time

| Sign | Cause |
|---|---|
| The program stands still while a game loads | a call into Windows has to let go of the lock on the machine on every level (`patches/pcrecomp/0003-release-every-level.patch`) |
| Crash when a new game begins out of a running one | the world and everything in it is made anew. Never keep the address of an object from one frame to the next |
| Crash at the very first start of a new program | `apphelp.dll` finds Direct3D's functions by the address of its table. Replace entries, never the table |
| Changing the size fails with `8876086C` | plain Direct3D 9 refuses it while buffers exist. `Direct3DCreate9Ex` does not |
| Menus are out of place after changing the size | hidden parts do not follow. Show them for that moment |
| A click lands somewhere else | the real mouse moves meanwhile. `device.c` decides who has the controls |
| Umlauts are wrong | the game reads texts in the code page of Windows |
| The physics drifts | Direct3D lowers the FPU to 24 bits |
| A debug build ends with `LNK1235` | incremental linking, which is off now |

## Before calling it playable

- `make test`, `make smoke`, `make check` with several seeds.
- Every window of the game with a controller and with the mouse, in a window and in fullscreen, in all seven languages. The
  scripts in the archive name them all: search for `.Start()`.
- Every competition, every horse, buying and selling.
- A run like `tests/scripts/finish-game.txt` with the quests of that game, then load what it saved.
- The owner plays it. Only that shows the real window, the real controller and the sound.
