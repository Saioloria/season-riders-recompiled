# The storyboard

One JSON file. Paths count from its folder, with `repo:` in front from the repository. Times are in seconds from the beginning of the scene, `x`, `y` and heights are parts of the picture (0 to 1), sizes of text are for a
picture 1440 high and grow with it. Fonts and colours are those of `docs/design/style.md` without writing them down.

```json
{
  "size": [2560, 1440], "fps": 60, "beat": 0.5, "loudness": -14,
  "music": {"file": "sound/music.wav", "from": 41.1, "fade_out": 2},
  "thumbnail": {"season": "autumn", "video": {"file": "clips/ride-new.mp4", "from": 5.2, "speed": 0},
                "logo": {"file": "repo:assets/launcher/logo.png", "height": 0.18, "y": 0.2}},
  "scenes": [
    {"name": "old and new", "beats": 12, "season": "autumn",
     "video": {"file": "clips/ride-new.mp4"}, "before": {"file": "clips/ride-old.mp4", "scaling": "neighbor"},
     "reveal": "left", "line": [[0, -0.03], [2, -0.03], [3.2, 1.03]], "tags": ["Original", "Recompiled"]},
    {"name": "logo", "beats": 6, "season": "autumn", "video": {"file": "clips/ride-new.mp4", "from": 6}, "blur": [[0, 0], [0.4, 1]], "dim": [[0, 0], [0.4, 0.6]],
     "logo": {"file": "repo:assets/launcher/logo.png", "height": 0.22}},
    {"name": "keys", "beats": 8, "season": "winter", "video": {"file": "clips/forest.mp4"},
     "captions": [{"title": "Every key can be changed", "place": "top"}], "keys": {"show": ["W", "Space"], "labels": {"W": "Ride", "Space": "Jump"}, "pressed": [["W", 0, 4], ["Space", 1.5, 1.8]]}},
    {"name": "end", "beats": 10, "colour": "plate",
     "logo": {"file": "repo:assets/launcher/logo.png", "height": 0.24, "y": 0.36},
     "texts": [{"text": ["Unofficial fan project. You need your own copy of each game.", "github.com/Saioloria/season-riders-recompiled"], "y": 0.72, "size": 44}]}
  ]
}
```

## The whole

| Key | Meaning |
|---|---|
| `size`, `fps` | of the video. For social media `[1080, 1920]` or `[1080, 1080]` |
| `beat` | seconds a beat lasts, 60 divided by the tempo. Scenes then have `beats` in place of `seconds` |
| `season` | `autumn`, `winter`, `spring` or `summer`. Its colour becomes the `accent`: the brush stroke below titles, the glow of the line, pressed keys. A scene can have another one. Without it the accent is silver |
| `style` | only to change something. Names of colours for use elsewhere: `text`, `second`, `accent`, `edge` round text, `plate`, `settings`, and the four seasons. `#RRGGBB` works too |
| `music` | one or a list: `file`, `from` in the file, `at` and `until` in the video, `gain` in dB, `fade_in`, `fade_out`, `muffle_until` for a sound like an old television until then |
| `thumbnail` | a scene of its own for the preview picture, see below |
| `loudness` | LUFS of the finished video, -14 fits the usual sites |

## A scene

| Key | Meaning |
|---|---|
| `beats` or `seconds` | how long |
| `video` | what is seen: a video or a picture, see below. Without it the colour `colour` |
| `before`, `line`, `reveal` | a comparison. `line` is where the line stands, 0 left and 1 right. The new side is right of it, with `"reveal": "left"` left of it |
| `tags`, `tags_y` | small plates, two for a comparison (old, new), one in the middle otherwise. The new one has the brush stroke |
| `shape` | the visible shape, such as `[[0, 1.333], [2, 1.333], [2.6, 2.333]]`. Record as wide as the widest |
| `captions` | list: `title`, `line`, `at`, `until`, `fade`, `place` (`bottom`, `bottom-left`, `top`, `middle`), `size`, `line_size`, `colour`, `side` (`before`, `after`, `all`). `"stroke": false` leaves out the brush stroke below the title |
| `texts` | list for cards: `text` (one line or several), `y`, `x`, `size`, `font` (`title_font`, `text_font`), `colour`, `at`, `until`, `fade`. With `icon`, a name in `tools/icons.py`, the silver icon stands in front of the line and `x` is where the text begins |
| `logo` | one or a list of pictures with transparency that jump in: `file`, `height`, `x`, `y`, `at`, `glow`. Also good for panels, devices, icons |
| `keys` | `show` (names in their order), `labels` (what each does, one word), `pressed` as `[[name, from, until]]`, `place`, `y`. A name is a key such as `W`, `Shift` or `Space`, drawn in the silver of our icons, or `gamepad`: then `pressed` and `labels` use `stick` (up) and `north`, `east`, `south`, `west`. Always give labels, because nobody knows a bare key. A file in `assets/prompts/` without its ending, such as `mouse_left`, shows the picture of the game on a plate |
| `blur`, `dim`, `dim_colour` | how far the picture is out of focus and darkened, 0 to 1, for text on top |
| `fade_in`, `fade_out` | from and to black |
| `blend` | seconds in which this scene comes softly over the one before, which goes on underneath, so its clip has to be that much longer. Without it the cut is hard |
| `sound` | one or a list: `file`, `from`, `at`, `until`, `gain`, `muffled` |

## `video` and `before`

| Key | Meaning |
|---|---|
| `file`, `from` | a video, or a PNG, JPEG or WebP |
| `fit` | `contain` with borders in the colour `back`, or `cover` |
| `speed` | 0.5 is half as fast |
| `hold` | shows only every so many pictures: 4 makes 60 a second out of 240 |
| `zoom`, `x`, `y` | a number or keyframes, and the point it goes to |
| `grade` | brightness, contrast and colour as three factors, such as `[1.2, 1.05, 1.1]` |
| `scaling` | `bicubic`, `bilinear` for old pictures as a television showed them, `neighbor` for pixel art, `lanczos` |

Whatever says "keyframes" takes a number or `[[second, value], ...]` with a smooth way in between.

A clip recorded at 240 frames a second and saved as a file with 60 plays at a quarter of the speed by itself.

## The thumbnail

Written like a scene, usually one frame of a clip (`"from": 5.2, "speed": 0`) with the logo and two or three words. `thumbnail` saves it as a picture, and `render` makes it the first frame of the
video, because messengers and folders take their preview from there.

- Choose the moment with the clearest action, such as a jump, not the prettiest landscape. Try three or four and look at them 400 pixels wide, as small as they will be seen.
- Our own logo, not the one of the games.
- Leave the middle free of what matters: the play button lies there. Logo to one side, action to the other.
- Two or three words at most, larger than any caption. `grade` helps dark scenes, as thumbnails are seen small and often on a dark ground.
- Without `fade_in` in the first scene, or the picture is followed by a black flash.

## Sending it

`fit VIDEO.mp4 OUT.mp4 --mb 20` makes it as good as the limit allows and lowers the resolution where that looks better. Limits change, so look them up when it matters. Late in 2026 Discord takes 20 MB
without Nitro, 50 MB with Nitro Basic and 1 GB with Nitro.

## Good to know

- `check` finds missing files, clips that end too early, text that is too wide or too short to read. Run it after each change.
- `stills` with the seconds just before and after a cut shows whether the right pictures meet there.
- Text needs about a quarter of a second a word and half a second to be noticed.
- `--jobs` sets how many scenes are drawn at once, one without it. With the lowest priority the computer stays usable meanwhile.
- More than ten scenes: write the storyboard with a small script, then moving one scene does not mean recomputing the others.
- If the storyboard cannot do something, add it to `showcase.py` here and describe it on this page.
