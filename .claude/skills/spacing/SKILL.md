---
name: spacing
description: Use when a button picture, hint, text, box, row or page of the game or the launcher is placed, moved or looks crowded, when something touches or covers something else, or when it is unclear where the picture of a button belongs, in English or German, such as "Abstände", "zu eng", "klebt aneinander", "wo gehört der Button hin", "Zeilenhöhe", "Layout".
---

# Spacing

Whatever we draw follows the same few gaps, so that nobody has to decide it anew. It holds for the game and for the launcher. The look itself is in the skill `style`,
the rows of a menu are in the skill `menus`.

## The gaps

A gap is measured from edge to edge, in heights of the smaller of the two things. The edge is the one that can be seen: a picture has an empty rim, a button of the game a much wider box than its
word. `prompts_edges` knows the rim of each picture, `font_pictures_width` the width of a word.

| Between | Gap | Name in `runtime/spacing.h` |
|---|---|---|
| two objects | 100 % | `GAP_BETWEEN` |
| a button picture and its own word, because both are one object | 50 % | `GAP_INSIDE` |
| the edge of a plate and the text on it | 100 % of the letters | `GAP_BETWEEN` |
| lines of a text that is read | 150 % line height | `LINE_HEIGHT` |
| lines of a list or a menu | as in the game's own menus | |

The owner set 100 % and 150 %. The 50 % follow from [proximity](https://www.nngroup.com/articles/gestalt-proximity/): what stands closer to the wrong neighbour is read as belonging to it.
A `Y` that touches the letter L and is far from "aA" says the wrong thing.

## Where the picture of a button stands

| What | Place |
|---|---|
| an entry of a menu | to the right of the word, not of its invisible box. `font_pictures_width` knows the width of the word |
| a button in a window, such as Accept | to the left of it, outside the button |
| a thing in a slot, a row of a list | outside the window, at the height of the thing or the row. A white frame shows which one it is. Not at an empty list, there is nothing to press |
| the button that closes a window | to the right of the window, beside its X |
| the X above a list, such as the quest log | above its label |
| the small map and what lies on it | below the whole map, never on it |
| the answers of a question | above or beside the chosen answer, always the bottom button, with a white frame around the answer |
| a dialogue | in a row below the window: going back or skipping on the left, going on at the right |
| several windows that close together | once, at the window furthest to the right |
| something in the world | beside it, never outside the picture |
| a page that fades or loads | none |

- One button, one place. The same button twice on a page is one too many.
- No picture of a button for a mouse while a controller is used, and the other way round. The arrows `< >` belong to the mouse.
- Never on a text, a button, a switch or a thing. The owner finds that silly, and it hides what the player has to see. If there is no room beside it, it goes outside the window.

## How it is checked

1. Play the page in a hidden run with `controller elite`, at 1280x800 and 800x600.
2. Look into the log. Every test run reports by itself what is wrong: `prompts: ... stands too close to ...`, `... lies on ...`, `... leaves the picture`.
3. Look at every picture yourself, in full size, with these questions:
   - Would I look for it there?
   - Which word does it belong to at first glance?
   - Is it in the way?
4. The longest language: `--language hu` and `fi`, at 800x600, with the longest value of each row chosen. There a text can be wider than its button.
5. Before and after side by side for the owner.

## Good to know

- A button of the game has an invisible box that is often much wider than its word. In the menus the word stands in the middle of it.
- Letters for people who sit away from the screen: at least 9 pixels high at 1280x800, better 12, says [Valve](https://partner.steamgames.com/doc/steamdeck/compat).
- [Microsoft](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/101) wants line spacing of 1.5 in texts too, and at most 80 letters in a line.
