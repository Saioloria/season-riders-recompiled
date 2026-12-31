---
name: style
description: Draws icons, buttons, menus and pictures in the project's own style, silver, cut from straight edges, tilted to the left. Use for every new icon, for the wheel menu, launcher pages, pictures in the README and docs, and before showing the owner anything drawn.
---

# Style

1. Read `docs/design/style.md`. It has shapes, colours, font and movement.
2. An icon is a function in `tools/icons.py`. Look there first, one of the 24 may fit.
3. Draw it, then look at the sheet: `py tools\icons.py --sheet FILE`. Compare it with signpost and picture frame, the owner's
   favourites. Look at 28 pixels too.
4. Write the files with `py tools\icons.py`, build the launcher and look at a picture of a hidden run.
5. In the docs an icon stands on its plate: `<img src="docs/images/icons/NAME.svg" width="56" height="56" alt="">`. What is
   still coming uses `NAME-soon.svg`.

Where it stands and how much room it gets is in the skill `spacing`.

Pictures in the repository never show a game. Menus that belong to a game use its own windows and font, see
`.claude/memory/feedback-game-look.md`. The wheel menu is ours and uses this style.
