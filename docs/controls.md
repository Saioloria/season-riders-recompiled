# Controls

Keyboard and controllers of the Xbox, the PlayStation 4 and 5 and the Switch work at the same time. A controller can be
plugged in while the game runs.

| Function | In `controls.ini` | Keyboard and mouse | Controller |
|---|---|---|---|
| Walk and ride | `forward`, `back`, `left`, `right`, second keys `forward_2` to `right_2` | W, S, A, D or the arrow keys | left stick, without steps from walking to a gallop |
| Sprint on foot | `sprint` | Left Shift | right trigger |
| Jump | `jump`, `jump_2` | Space, 0 on the number pad | right button: B, Circle or A |
| Stop the horse | `brake`, `brake_2` | X, 1 on the number pad | right trigger |
| Turn the camera | `camera` | right mouse button and mouse | right stick |
| Menu | `menu` | Escape | Start, Options or + |
| Fullscreen or window | | Alt and Enter | |
| Choose in menus | | mouse | directional pad or left stick |
| Confirm, talk, use | `click` | left mouse button | bottom button: A, Cross or B |
| Go back in menus | `cancel` | | right button: B, Circle or A |

Buttons are named by their place, because the letters differ between controllers. A controller does not press keys: its
sticks and buttons go straight into the game's functions for walking, riding and the camera. On the horse the left stick
sets the speed, and the horse stops when it is let go. Behind another window the game reads no controller.

The pointer disappears while a controller is used and comes back when the mouse moves by 12 pixels within 0.3 seconds, a
mouse button is held or a key is pressed. A trembling mouse and programs that turn the controller into keys or mouse
movements, such as Steam, do not count: what arrives together with the controller is ignored. The pointer can leave the
window at any time and is only held while the right mouse button turns the camera.

## Menus and people with a controller

- Menus are walked through entry by entry. The button to press stands to the right of the chosen entry, in the look of
  the controller that was touched last. Grey entries are skipped.
- Questions such as accepting a quest begin at Yes. The right button stands next to No and answers with it.
- Lists choose a line, and the bottom button then does what the list is for, such as loading the chosen game. The looks of
  the rider change with left and right.
- A new game needs a name. Without a keyboard the game calls the rider "Rider".
- In the world the button appears on a person, a horse or a thing as soon as it is close enough. On the horse it appears at
  the saddle when the horse stands still, and gets off.
- The directional pad reaches the buttons and windows at the edge of the screen while riding or walking, the right button
  leaves them again.

Not possible yet: naming the rider letter by letter and moving things around in the inventory.

## Different from the original

| | Original, with `--original` | Ours |
|---|---|---|
| Walking | turns into running after 0.8 seconds | stays a walk, sprinting has its own key |
| Camera on foot | swings behind the rider with every step | stays where the player turned it, and the rider walks as seen from it |
| Camera on the horse | swings back at once after turning it | waits a second first |

`--original` also turns the controller off.

## Changing keys and buttons

The first start writes `controls.ini` into the folder for settings: the one given with `--user`, otherwise
`%APPDATA%\Season Riders Recompiled\`. `make run` uses `build\user\`. Each function takes up to four keys and four
buttons, separated by commas. Deleting the file brings the standard back. A mistake is reported in the log with its line.

- Keys have [SDL's names](https://wiki.libsdl.org/SDL3/SDL_Scancode), such as `W`, `Space`, `Left Shift` or `Keypad 0`.
  They mean the place on a US keyboard.
- Buttons: `south`, `east`, `west`, `north`, `back`, `start`, `left_stick`, `right_stick`, `left_shoulder`,
  `right_shoulder`, `left_trigger`, `right_trigger`, `dpad_up`, `dpad_down`, `dpad_left`, `dpad_right`, `touchpad`.
- `swap_sticks = on` walks with the right stick and turns the camera with the left one.
- `vibration = off` turns vibration off. The controller vibrates when the horse jumps, lands and brakes.

The mouse buttons themselves cannot be changed yet.
