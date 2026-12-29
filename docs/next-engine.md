# From Autumn to the next game

**State:** Winter, Spring and Summer start in every form and on a real screen. In each of them a script has set every quest of the story to
done one after the other, up to the closing scene, without a crash or a missing function. New game, walking, riding, saving, loading and
the pages for controllers work. Nobody has done the tasks of the quests, ridden the competitions or used the shops there yet.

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

`tools/match.py` finds the addresses of one build in another one:

```powershell
.venv\Scripts\python tools\match.py 2008-11                       # everything in the config of 2007-12
.venv\Scripts\python tools\match.py 2008-11 --old 2008-06 --offsets  # also distances inside objects that moved
```

It pairs functions that are the same except for addresses, follows their calls and tables of methods from there, and lets every pair
vote on where the data went. Of Autumn's 5456 functions it finds 4996 in `2008-06` and 4986 in `2008-11`. A line says how alike two
functions are and how often the address was seen.

What it cannot see:

- Functions that only a list in the data names. Both later builds have 25 or 26 of them, called at the very start, and `2008-11` has a
  method right behind a table of jumps, `0x00414E60`. They are in `extra_entries`.
- Numbers of messages. In both later builds the ones above `0x100` are one lower, up to about `0x1FF`. That is
  `missing_messages`. The program registers each script function with its number, which shows it.
- Fields of objects in functions that changed. `offsets` in the config holds those we use: the picture of a texture, the vertices
  of a skin and of a buffer, and whether the camera follows the rider. A crash report names the place, see `tools/where.py`.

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

The distances inside the game's objects stand as `#define` in the runtime. All of them are the same in the three builds, except those in
`offsets`.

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
| `draw_picture` | the first call after `pointer_shown` draws the pointer, which has to grow with the picture. While the camera turns the game leaves the pointer out, and the first call draws something else. Only the pointer has its place in the stack frame of the function that asked |
| `draw_entry` | draws one entry of the list that `draw_picture` fills. The modern bar goes in before the first quick slot |
| `run_script` | buttons of our own with scripts that begin with `recomp`, and [corrected scripts](game-notes/bugs.md) |
| `multiply`, `transform`, `distance`, `insert_sorted` | faster versions of our own, see [graphics](graphics.md#speed) |
| `find_object` | objects a script looks for in vain, in the log of a test run, and limits that races lack |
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
