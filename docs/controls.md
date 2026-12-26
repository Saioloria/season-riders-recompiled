# Controls

Keyboard and controllers of the Xbox, the PlayStation 4 and 5 and the Switch work at the same time. A controller can be
plugged in while the game runs.

| Function | In `controls.ini` | Keyboard | Controller |
|---|---|---|---|
| Walk and ride: forward or faster, back or slower, left, right | `forward`, `back`, `left`, `right` | W, S, A, D | left stick or directional pad |
| Jump | `jump` | Space | left button: X, Square or Y |
| Stop the horse | `brake` | X | right button: B, Circle or A |
| The game's second keys for riding | `forward_2` to `brake_2` | arrow keys, 0 and 1 on the number pad | |
| Escape key | `menu` | Escape | Start, Options or + |
| Move the pointer | | mouse | right stick |
| Left mouse button | `click` | | bottom button: A, Cross or B, or the right trigger |
| Right mouse button, held to turn the camera | `camera` | | left trigger |

Buttons are named by their place, because the letters differ between controllers.

## Changing keys and buttons

The first start writes `controls.ini` into the folder for settings: the one given with `--user`, otherwise
`%APPDATA%\Season Riders Recompiled\`. `make run` uses `build\user\`. Each function takes up to four keys and four
buttons, separated by commas. Deleting the file brings the standard back. A mistake is reported in the log with its line.

- Keys have [SDL's names](https://wiki.libsdl.org/SDL3/SDL_Scancode), such as `W`, `Space`, `Left Shift` or `Keypad 0`.
  They mean the place on a US keyboard.
- Buttons: `south`, `east`, `west`, `north`, `back`, `start`, `left_stick`, `right_stick`, `left_shoulder`,
  `right_shoulder`, `left_trigger`, `right_trigger`, `dpad_up`, `dpad_down`, `dpad_left`, `dpad_right`, `touchpad`,
  `left_stick_up`, `left_stick_down`, `left_stick_left`, `left_stick_right`.
- `vibration = off` turns vibration off. The game does not use vibration yet.

The mouse buttons themselves cannot be changed yet.
