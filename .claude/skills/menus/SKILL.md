---
name: menus
description: Use when a setting, page, row, preset, explanation or key is added, moved, renamed or removed in the menu of the game or in the settings of the launcher, when a menu is rebuilt or looks messy, when text runs out of a row, or when a list of "standard game settings" is to be fitted to these games.
---

# Menus

A player looks for a setting where every other game has it, reads in one line what it does and what it costs, and always
gets back to where they were. The game and the launcher show the same pages with the same names in the same order.

## Where things are

| | Game | Launcher |
|---|---|---|
| Pages and rows | `rows`, `branches`, `item_text`, `change_item` in `runtime/settings_menu.c` | `draw_*` in `launcher/book.c` |
| Texts | `runtime/words.c`, seven languages, order of `word_t` | `launcher/phrases.c`, German and English, order of `phrase_t` |
| Search | none | `also` in `launcher/book.c`: every row gets its other names there |
| Look | the game's own font and buttons, nothing drawn on top | own look, see the skill `style` |

Both write the same `controls.ini` through `runtime/settings.c`. Old files must keep their meaning: a missing line is the
usual value, and a value that is no longer offered is read as the nearest one.

## 1. Find the place

Look into [references/menu-map.md](references/menu-map.md): all pages, their rows, what each look costs, and what other games
have but these do not need. A setting stands in one place only. New things follow the map, and the map changes in the same commit.

- Options, then the page, then at most one page below it.
- At most 13 rows on a page of the game, with "Apply" and "Back". More get smaller and closer than the game's own.
- On a page: the choice that changes most comes first, single values follow, pages below come last, then "Apply", then "Back".
- A row shows only while it does something here: no Dock on Windows, no empty page, no "coming soon". One exception, by the owner: effects that players cannot choose yet stay in the launcher as grey rows (`closed_row`), and only there. What needs
  the shaders of the looks is hidden when `effects_possible()` says no.

## 2. Write the row

| Part | Rule |
|---|---|
| Name | what the player sees, not the technique: "Shade in corners", not "Traced light". Check first whether the name is taken: `settings.sharpness` is distant textures |
| Length in the game | name, colon and longest value together at most 28 characters, in all seven languages. More runs out of the picture at 800x600. Older rows that break this are shortened when their page is touched |
| Value | a word. Levels are off, light, medium, high and ultra, never percent: the owner finds that nobody knows what 70 % of a lantern is. Loudness and sensitivity may keep numbers. What has only two states says on and off. "automatic" names in brackets what it chose, if that fits into the 28 characters |
| Explanation in the launcher | two short sentences below the row: what changes, and what it costs: "Costs a lot of speed.", "Costs some speed." or "Costs hardly any speed." The cost comes from the script command `measure`, never from a guess |
| Preset | the style sets the coarse picture, whether the effects are on, and the textures. "Effects" sets the thirteen effects, the quality sets resolution, smooth edges and distant textures. Changing an effect shows "Own choice". Every other row stays as it is |

## 3. Decide when a change counts

| Page | Game | Launcher |
|---|---|---|
| Graphics, Display | with "Apply", except what has to be seen while it is chosen, such as brightness | at once |
| Sound, Controls, Game | at once, because the player has to hear or feel it | at once |

"Apply" in the game, wanted by the owner. `runtime/draft.c` holds the changes that wait: a new setting of these two pages has to be added to `take` and `give` there.

- Rows show the new value, the picture changes only with "Apply". Then it is saved, and the row says so for a moment.
- The row is there only while something differs from what is in use.
- Going back with open changes asks "Apply the changes?" with Yes and No. The answer begins at Yes.
- F4 and F6 always work at once.

A countdown that takes changes back is not needed: fullscreen is a window without a border, so no choice can leave the screen
black. If a real change of the monitor's mode is ever added, it gets one of 15 seconds.

## 4. Mouse, keyboard, controller

- One entry is chosen as soon as a page opens. Going back chooses the entry the player came from.
- Up and down choose, left and right change the value, the bottom button takes the next value or opens, the right button goes back.
- With the mouse a click takes the next value and starts again at the end. Only numbers have `<` and `>` behind them, the owner turned down arrows at every row.
- Everything works without a pointer, and the button to press stands next to the chosen entry only.

## 5. Check before "done"

Hidden runs, and every picture looked at in full size:

- [ ] 800x600, 1024x768, 1920x1080 and 2560x1080
- [ ] `--language de`, `hu` and `fi` one after the other, because each run makes its own copy of the game. They have the longest words
- [ ] all three engine builds, both forms with `make smoke`
- [ ] once with the mouse only, once with the controller only, with `controller elite`
- [ ] out of the main menu and out of a running game
- [ ] a `controls.ini` from before the change: same picture, same keys
- [ ] the launcher in German and English, the search for the new and the old name, with `--root` set to a scratch folder, because in the
      project folder it starts to translate the games, and "Language of the games" copies texts into `orig/`
- [ ] `docs/controls.md`, `docs/launcher.md` and the map

`object SettingsEntry` opens the options in a script, `object SettingsRow00` clicks the first row. A test run logs every row that is too long:
`menu: 29 letters are too many`. Give a new row to its page in `groups` in `runtime/settings.c` too, or "Reset this page" leaves it out.
