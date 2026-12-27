# Style

How everything looks that we draw ourselves: launcher, icons, pictures in the docs, and menus of our own. What belongs to a
game's own menus keeps the game's look.

![Horseshoe with the title, twelve icons and the pointer](launcher-set.png)

## Shapes

- Only straight cut edges. A circle is a ring of 8 to 18 corners.
- Everything tilts to the left by the same 7 degrees and grows a little to the right. The word "Season Riders" is the one thing
  that stands straight.
- Solid shapes with cuts through them. A cut is about 2.8 of 64 units wide, so it survives at 28 pixels.
- One motif for each icon, without frame, outline, shadow or background.

## Colours

| Use | Colour |
|---|---|
| Ground | black `#000000`, in the settings `#151a2c` |
| Text | white `#ffffff`, second line `#b4bccb` |
| Silver, from top to bottom | `#ffffff`, at 36 % `#b3bccb`, at 49.5 % `#6f7990`, at 53 % `#7b859b`, at 70 % `#b4bccb`, `#f6f8fb` |
| Brush stroke below a choice | Autumn `#3fbf8a`, Winter `#9a5cf5`, Spring `#ff86bd`, Summer `#ff5a26` |

An upper edge has a thin white shine of 1.4 units. Colour belongs to the seasons, never to logo, icons or pointer. What is not
there yet is grey or faded to 38 %.

The modern bar is the exception: its five meters keep the colours of the game's own bar, because players know them. The line for experience
has the colour of the season.

## Type and movement

- The only font is Sansita, bold for entries and extra bold for titles.
- Edges between pictures are torn, not straight.
- One movement at a time, with a soft start and end. No jump and no second push in the middle. If Windows shows no
  animations, nothing moves.

## Icons

`tools/icons.py` holds every icon as a list of points on a grid of 64 by 64. It needs nothing but Python.

```powershell
py tools\icons.py --sheet build\icons.png     # all icons in one picture, to look at
py tools\icons.py                             # write them for the launcher and the docs
```

It writes `assets/launcher/icons.png` for the launcher, the wheel menu of the game into `assets/wheel/`, the icons of the modern bar into `assets/bar/`, and `docs/images/icons/` for the docs, there on a black plate, and with
`-soon` in the name faded.

For a new icon add a function that draws and cuts shapes, put it into `ICONS`, and look at it large and at 28 pixels next to
the others. If the launcher needs it too, add its name to the end of `LAUNCHER`, because the launcher finds icons by their place.

## Turned down

Coloured gradients, pixel art, 3D, soft line marks, contour lines inside a shape, wood, soft gradients behind text, pictures
of riders in our own landscapes.
