# Controls

Keyboard and controllers of the Xbox, the PlayStation 4 and 5, the Switch and the [Steam Controller](#steam-controller) work at the same time. A controller can be
plugged in while the game runs.

| Function | In `controls.ini` | Keyboard and mouse | Controller |
|---|---|---|---|
| Walk and ride | `forward`, `back`, `left`, `right`, second keys `forward_2` to `right_2` | W, S, A, D or the arrow keys | left stick. On the horse it only steers, and in halt it turns the horse on the spot |
| Ride faster, one gait at a time | `faster` | W | right trigger, goes on while it is held |
| Ride slower, one gait at a time. Pressed again in halt: backwards | `slower` | S | left trigger, stops at a halt while it is held. Backwards as long as it is held, a short press is one step back. The right trigger then only stops |
| Sprint on foot | `sprint` | Left Shift | right trigger |
| Keep sprinting until the rider stands | `keep_sprint` | | press the left stick |
| Jump | `jump`, `jump_2` | Space, 0 on the number pad | [bottom button](#jumping-and-using), right button |
| Stop hard. In halt the horse rears | `brake`, `brake_2` | X, 1 on the number pad | left button: X, Square or Y |
| Turn the camera | `camera` | right mouse button and mouse, on a Mac also two fingers on the trackpad | right stick |
| Camera behind the rider or the horse | `behind` | C | press the right stick |
| Menu, and back to the game | `menu` | Escape | Start, Options or + |
| Fullscreen or window | | F11, or Alt and Enter. On a Mac only Alt and Enter, because the system uses F11 itself. A function that you put on F11 comes first | |
| Choose in menus | | mouse, or arrow keys and Enter | directional pad or left stick |
| Confirm, talk, use | `click` | left mouse button | bottom button: A, Cross or B |
| Go back, close | `cancel` | | right button: B, Circle or A |
| Map | `map` | M | View, Create or - |
| Windows: rider, horse, quests, medals, help | `windows` | | top button: Y, Triangle or X |
| Wheel menu | `wheel` | | hold the left shoulder button |
| Bag, rider, horse, quests, medals, help | `bag`, `rider`, `horse`, `quests`, `medals`, `help` | I, R, H, J, K, F1 | |
| Quick save | `save` | F5 | |
| Next [texture pack](textures.md) | `textures` | F6 | |
| Load the texture pack again | `reload_textures` | F8 | |
| Next picture: Original, Remastered | `old_picture` | F4 | |
| FPS display: off, FPS, details | `show_frame_rate` | F3 | |
| [Picture](#a-picture-without-the-bar) without the bar and the map | `photo` | F12 | |
| Next [filter](graphics.md#filter-and-rain), [not offered yet](effects-plan.md#how-an-effect-gets-to-the-players) | `filter` | F7 | |
| Turn the pages | `previous`, `next` | | shoulder buttons |

Buttons are named by their place, because the letters differ between controllers. A controller does not press keys: its
sticks and buttons go straight into the game's functions for walking, riding and the camera. On the horse the left stick
steers and the triggers change the gait, which stays until the next press. Behind another window the game reads no controller.

The pointer disappears while a controller or the arrow keys are used in a menu and comes back when the mouse moves by 12 pixels within 0.3 seconds, a
mouse button is held or a key is pressed. A trembling mouse and programs that turn the controller into keys or mouse
movements, such as Steam, do not count: what arrives together with the controller is ignored. The pointer can leave the
window at any time and is only held while the right mouse button turns the camera. One exception: while a controller is used, and for 1.5 seconds after that, the pointer stays in the window.
Steam can move it with a stick or a touchpad, and a click beside the window would put another program in front.

Keyboard, mouse and controller can change at any moment. A stick counts as soon as it leaves the dead zone. A window that was opened with a key or the mouse goes on with the controller at once,
and the first press already counts. In a menu the controller goes on at the entry below the pointer if the mouse was moved last.

### Jumping and using

The bottom button jumps, on the horse from the trot on and on foot. Where its picture stands next to a person, a horse or a thing, it
uses that instead, also from a galloping horse, but not in a competition. In an open window it confirms. The right button jumps too, and in halt it gets off the horse, but not during a competition. When the
button for using is changed, jumping follows it. Next to a faint picture the bottom button does nothing, so nobody jumps by accident in front of a person.
For 0.4 seconds after a window or the menu has closed neither of them jumps.

The space bar only jumps, from the trot on. In the original it also lets the horse rear in halt and stop in slow gaits, as X does. With the original controls it still does.

### Turning in halt

While the horse stands, the left stick or A and D turn it on the spot. It does not walk until it is told to ride faster. The camera
comes along, unless it was just turned by hand or is set never to return.

### Vibration

The controller vibrates when the horse changes its gait, rears, stops hard, jumps and lands. It does not vibrate while the keyboard or the
mouse is used.

### Trackpad

On a Mac two fingers on the trackpad turn the camera, as the mouse does with the right button held. In lists and windows they scroll. The
gait changes only with a real mouse wheel. The Magic Mouse counts as a trackpad.

### Steam Controller

The Steam Controller of 2026 has two touchpads and four buttons at the back. It is used directly, without a layout in Steam.

| | In the world | In menus, windows and dialogues |
|---|---|---|
| Right touchpad | swiping turns the camera, pressing puts it behind the rider | pressing confirms. In windows such as the quests swiping scrolls long texts |
| Left touchpad | pressing an edge is the directional pad | the same, one entry with each press. Swiping chooses too |
| Either one, while the wheel is open | the place of the finger chooses | |
| L4, L5, R4, R5 | nothing at first, see [extras](#buttons-for-extras) | |

- A finger has to go over about a sixth of the touchpad for the next entry.
- The camera stops where the finger stops. Swiping over the whole touchpad turns it by about half a circle, on foot and on the horse.
- A light press is enough, far less than the click of the touchpad needs. A finger that is moving presses nothing.
- It vibrates half as strongly as other controllers, because its motors feel harder.
- In menus and windows the touchpads are kept still, because Steam lets them tick for a pointer that is not there. In the world they may tick.
- Only swiping counts as using the controller. Resting a thumb on a stick, a grip or a touchpad does not take over from the keyboard.
- Left-handed sticks change the two touchpads too. "Trackpad sensitivity" sets how far a swipe turns the camera.
- Steam can send keys and mouse clicks at the same time as the controller. Return, Escape, Tab, the space bar, Backspace, the arrow keys, Page Up, Page Down, Shift, Ctrl, Alt and
  the buttons of the mouse do nothing when they arrive within 0.25 seconds of the controller. On Windows a pointer that another program moves never takes over from the controller, a real mouse does at once.
- Steam goes on using its layout for the desktop while the game is in front, and holding X opens a keyboard. No program can switch that off, but Steam can, in its settings for the controller, "Edit Desktop Layout".
- Its gyroscope is not used.

### Buttons for extras

Bag, rider, horse, quests, medals, help, saving, the picture without the bar, changing the picture and the FPS display have a key but no button. "Keybinds", "Controller: extras" gives them one,
such as L4 or a button that is not needed. The same button once more takes it away, and a function that had it before gets it back. "Reset this page" empties only this page. A row without a button says so. If the button has a use already, a question names it first. "Use it anyway" takes it away from there, except for
the buttons for confirming, going back and the menu: these keep their use as well, because nothing could be chosen without them. A button for a window also closes it, or changes to it from another window.

### Sensitivity

Controller, mouse and trackpad each have a value from 1 to 10 for the camera, and 5 is usual. With 5 the stick turns the camera by about 155
degrees in a second, with 10 by about 310, on foot and on the horse. With `--original` the mouse is as fast as it was.

### Fullscreen on a Mac

| Choice | Menu bar and Dock |
|---|---|
| borderless | come as soon as the pointer touches the upper or lower edge |
| fullscreen, Dock at the edge on | come after the pointer has stayed at the edge for 0.8 seconds |
| fullscreen, Dock at the edge off | never come |

Meanwhile the pointer of the system shows and that of the game is away, so that another program can be opened. It goes 0.7 seconds after it has left the edge.

In the original the camera tilts while the pointer lies within 10 pixels of the upper or lower edge. In fullscreen on a Mac it stays calm
there, unless the Dock never comes or the controls are set to original.

### Dead zone

A stick that does not rest exactly in the middle moves the rider or the camera by itself. "Dead zone" says how far it has to be moved before it counts: normal 15 % of the way, large 25 %, small 10 %.

### A controller that is pulled out

The game opens its pause. A controller that is plugged in works at once.

## Menus and people with a controller

- Menus are walked through entry by entry. The button to press stands in white to the right of the chosen entry, in the
  look of the controller that was touched last. Grey entries are skipped.
- In windows no picture of a button lies on a button or a thing. It stands beside or above what is chosen, and a white frame shows which one that is.
- Questions such as accepting a quest begin at Yes. The bottom button gives the answer with the white frame, whichever that is, and the right button says No.
- In the window after a race the right button presses OK, also when the race can be tried again.
- The scene at the end of the story begins at the button that returns to the game, and the right button presses it too. Once it is pressed, "Quit" cannot be chosen any more.
- While the logos are shown (`logos = shown`), the bottom or right button, the space bar, Return, Escape or a click goes to the main menu. For a second after that nothing is pressed there, so that pressing twice does not start a new game.
- Holding the right button or the space bar for half a second skips a dialogue. It stops at a question and never answers one. The hint stands below the window.
- The scene at the start of a new game is skipped with the bottom or right button, or by holding the space bar. The hint stands beside the button of the game.
- Start finishes the page of a new rider from anywhere.
- The questions before leaving the game and before a new game have a button that saves first, for the mouse too. A
  controller begins there.
- Lists choose a line, and the bottom button then does what the list is for, such as loading the chosen game. The looks of
  the rider change with left and right. When a person has several quests, up and down only choose one, the bottom button takes it and the right button closes the list.
- The main menu begins at "Load Game" when there are saved games. Coming back from a page chooses the entry it was opened from.
- A new game needs a name. The bottom button on the name or on OK opens a keyboard on the screen, with the letters in the
  places of the own keyboard. The right button deletes, the top button changes between large and small, Start, Options or +
  is done. Without a name the rider is called "Rider".
- The left stick and the directional pad both move the choice, also in questions while the game goes on.
- In the world the button appears on a person, a horse or a thing that can be used. A person or a board without a quest to give or to take back says nothing, so there is no button. It is faint while the rider is too far
  away (on foot 2.7 meters from a person and 2 meters from a thing always count as near enough), and hidden while the rider moves, as is the one on the own horse. If several things are near, the one in the middle of the picture and the nearest counts, and people come before things. On the horse the right button stands at the saddle for three seconds after the horse has stopped, and gets
  off. It does so later too.
- The directional pad reaches the buttons and windows at the edge of the screen while riding or walking, the right button
  leaves them again.
- A green sign for a new tutorial or a ringing phone has the lower arm of the directional pad next to it. Pressing down
  opens it at once.
- A window with nothing but OK can be closed with the right button too. For a moment after a window has closed the bottom
  button does nothing, and not before it rests for that long, so that pressing through a dialogue starts no new one. Then it talks and picks up at once, also while the
  message about a finished quest stands there. After the main menu the world is dark for about two and a half seconds, and until then nothing can be used.

### Hints

Some buttons are named on the screen the first time they are of use, each until it has been pressed or nine seconds have passed, and then never again. After the third one, and then at most every five minutes, a button below it
switches all of them off, the right shoulder button as long as it has no other use in the world.
"Hints" on the page "Game" switches them off, with the one for the wheel menu. Switched on again they all come once more. None comes during a competition, where the game
shows its own texts at the same place:

| When | Hint |
|---|---|
| on the horse, or when the left stick is pushed forward in halt | right trigger faster, left trigger slower |
| on foot | sprinting |
| after the camera was turned | camera behind the rider |
| after a while in the world | the map |
| with a thing in the hand | top button for the bag, as long as it is held, also with the hints off |

## Wheel menu

Holding the left shoulder button shows a wheel with the map, quests, horse, medals, main menu, help, saving and the rider, from
the top clockwise. The right stick or the directional pad chooses, letting go of the shoulder button opens. Without a choice, or
with the right button, nothing happens. The left stick goes on walking and riding meanwhile.

A line on the screen names the button for the wheel. It shows for ten seconds in the first new game with a controller, after the
rider is made, and never again. It does not show in a loaded game, or once the wheel has been opened.

## Windows with a controller

- The top button opens the windows, the shoulder buttons turn the pages, the right button closes. The rider stands still
  meanwhile, because the left stick moves the choice.
- The pages of the rider and of the horse show the bag next to them. The bottom button takes a thing, and the choice goes to the place where it
  belongs. Pressed again it puts the thing there, and the choice comes back. The directional pad chooses another place, the right button puts the thing back.
  The four places at the bottom of the screen belong to the bag.
- The picture of the bottom button shows only where it does something, so not at an empty place or at clothes that are worn.
- Clothes go onto the place of the old ones, which move into the bag. As in the original, nothing can be taken off without a replacement.
- To use a thing, take it and close the windows with the top button. The button then appears where the thing fits, such as
  at the horse's mouth for an apple.
- Before a thing is thrown away the game asks, and the answer begins at No.
- A shop opens with the bag next to it. To buy, press the bottom button on a thing, once more to put it into the bag, and once more for Yes. A thing out of
  the bag goes onto the $ in the same way, to sell it. The game asks before both.
- A page without quests says so. The original leaves it empty.
- Windows that were opened with the mouse are taken over by the controller when it is used.
- The bar with the time or the score of a competition is no window, the rider goes on riding below it.
- Start closes the windows and opens the menu.
- The right stick scrolls long texts of quests and of the help.

## Keys and buttons in texts

The game's tutorials name keys and the mouse. In their place stand pictures: of the keys that are set, or of the buttons
of the controller touched last. They change at once, in all seven languages. Sentences about moving the cursor and dragging are worded so that they are true for both, such as "take it" instead
of "turn it into the cursor". Only that the names of the bars show below the mouse, and that the map has a + and a -, still speaks of the mouse.

## Quests

Below the short text of a quest the quest window shows the whole dialogue again. The title bar says which
quests are shown. A click on it, or the left button of a controller (X, Square or Y), changes between the current quests and the completed ones, which have their first
and last dialogue. The window always opens with the current ones.

## First start

The first start asks how you want to play. Each answer sets everything that belongs to it, and all of it can be changed in the settings at any time.

| Answer | Picture | Controls |
|---|---|---|
| Original | as in 2007, in 4:3 | [as in 2007](#different-from-the-original), with the bar of the original |
| Nostalgia | the old textures, sharp and on the whole screen | modern |
| Remastered | the same with a [texture pack](textures.md). It is offered only if there is one | modern |

The [launcher](launcher.md#measuring-the-computer) asks the same and shows the pictures side by side. Whoever answered there is not asked again. Another style
in the settings takes the controls and the shape of the answer "Original" away again.

Even with the answer "Original" our repairs stay. The untouched game is `--original`, or "Original" under "How to play" in the launcher.

## Settings in the game

"Options" in the main menu, also out of a running game:

| Page | Setting | Values |
|---|---|---|
| Graphics | Style | Original, Nostalgia or Remastered, see [there](graphics.md#styles). Remastered needs a [texture pack](textures.md) |
| | Textures | those of the disc or a [texture pack](textures.md) |
| | Quality | automatic, low, medium, high or very high, see [below](#quality). Changing it sets the next two back to automatic |
| | Resolution | automatic, or 0.5x to 2x the size of the window. More than 1x is upscaling: the game draws a larger picture and shrinks it, which is calmer and sharper |
| | Smooth edges | automatic, off, 2x, 4x or 8x, as far as the graphics card can |
| Display | Mode | [window or fullscreen](#window). On a Mac also [borderless](#fullscreen-on-a-mac) |
| | Aspect ratio | [automatic or original 4:3](#window) |
| | Dock at the edge | only on a Mac: on or off |
| | FPS limit | like the monitor, 30, 60, 90, 120, 144, 240 or unlimited |
| | FPS display | off, only the FPS, or [details](#fps-display) |
| Sound | Music volume, effects volume | 0 to 10. Effects are everything but music. Changing them plays two beats of a hoof, as loud as hooves are in the world, because the world can hardly be heard in a menu |
| Controls | Controls | modern or original: walking and the camera on foot, see below |
| | Sensitivity of the controller, the mouse and, on a Mac or with a Steam Controller, the trackpad | 1 to 10, how fast each turns the [camera](#sensitivity) |
| | Dead zone | normal, large or small, see [above](#dead-zone) |
| | Invert camera, left-handed sticks, vibration | on or off. Left-handed sticks change places: the right one steers, the left one moves the camera |
| | Buttons | whose buttons the pictures show: automatic, Xbox, PlayStation, Switch or Steam |
| | Button colours | white or coloured |
| Keybinds | Keyboard, Controller: riding, Controller: menus, [Controller: extras](#buttons-for-extras) | a page with every function that can be changed. A changed key shows its usual one in brackets, and "Reset this page" brings all of them back |
| Game | Language | every language whose texts are there. Menus, windows and dialogues change at once, names of quests that are already listed with the next loaded game |
| | Autosave | on or off, see below |
| | HUD bar | the bar of the original or the [modern one](#the-modern-bar) |
| | HUD bar with a controller | on or off. Off keeps the picture free while a controller is used: the bar comes with the directional pad, with the wheel and with windows |
| | Larger texts | automatic, on or off, see [below](#small-screens) |
| | Speech bubbles | comic, as in the original, or normal: small and capital letters as they are usually written |
| | Hints | on or off, see [above](#hints) |

"Graphics" and "Display" show a changed value at once but use it only after "Apply", which appears as soon as something differs. Going back with open
changes asks whether to apply them. The right button, Escape and Start say No there. "Reset this page" brings back the usual values of the page and also waits for "Apply". The other pages count at once.
The [launcher](launcher.md) has the same pages and writes the same file, so each shows what was chosen in the other.

Left and right change a value, a click, Enter or the bottom button takes the next one. Sensitivity and loudness have `<` and `>` behind them for the mouse. On the pages for keys and buttons, choose a
function and then press the new key or button. The middle and side buttons of the mouse count as keys. If another function had it, the two change places. Without an answer the
choice ends after eight seconds, and Escape or Start, Options or + ends it at once.

What counts is saved in `controls.ini`. The texts are in all seven languages of the game. Swedish, Norwegian,
Finnish, Czech and Hungarian have not been read by a native speaker yet.

### Small screens

"Larger texts" draws windows, dialogues and questions 1.2 times as large as the game does. "Automatic" does so up to 800 lines, such as on a Steam Deck, where a capital letter
of a dialogue has 13 pixels instead of 11. A window never grows beyond the picture. The coarse picture of the style Original and `--original` keep their size.

### Battery and standby

| When | Pictures a second at most |
|---|---|
| the window is minimised | 10 |
| another window is in front | none, see below |
| a menu has been open for a moment, on battery | 60, or 30 with a controller |

Behind another window the picture stands still, as in the original, and the game waits. A line at the top says so and how to go on: with a click or a touch into the
window. That click does nothing else in the game.

The automatic quality does not judge the speed meanwhile, and these pictures do not count as stutter.

A computer that slept in the middle of the game goes on where it was: a gap of more than five seconds between two pictures does not count as time in the game.

### FPS display

It stands in the top left corner of the picture: the FPS of the last second and those of the slowest hundredth of the last frames. A number is green from nine tenths of what the FPS limit or the monitor asks for, yellow below, and
red below 40, or below half on a monitor of 60. The curve beside it shows the last five seconds. A picture that came late is a red spike in it, so a stutter can be seen after it has passed.

Details adds the time for a frame, how the picture is drawn, the graphics card, the size of the window with the factor of the resolution such as "1920 x 1080 (1.5x)", smooth edges, processor, memory, the place in the world, the texture pack and the version.

## Window

| Mode | |
|---|---|
| Window | as large as the launcher says. It can be pulled to any size, and the picture follows. On a Retina screen the size counts in points, so the window is as large as on another screen and has more pixels |
| Fullscreen | without a border, in the size of the screen |

A double click on the title bar fills the screen and leaves the title bar there, a second one brings the old size back. The next start remembers that. Alt and
Enter change between fullscreen and the window.

Everything wider than 16:9 is an experiment: it was looked at in hidden runs, but nobody has tried it on a real screen. The settings say so.

The aspect ratio "original 4:3" shows the picture as wide as in 2007: a window begins with 800 x 600, and in fullscreen or in a wide window black bars stay at the sides. In fullscreen the pointer stops at the edge of the picture when the mouse goes on into the bars. The real game opened a window of 800 x 600 and then changed to fullscreen: 1024 x 768, or on a monitor wider than 1.4 to 1 a wide mode with 768 lines.

## Quality

"Automatic" looks at the graphics card, processor and memory when the game starts and picks a level. The log names it.

| Level | From | Smooth edges | Distant textures | Lines of the picture |
|---|---|---|---|---|
| low | everything below | off | blurred as in the original | at most 900 |
| medium | 480 MB on the graphics card, or 4 cores and 6 GB of memory | 2x | 4x | at most 1440 |
| high | 1.8 GB and 4 cores | 4x | 16x | as many as the window |
| very high | 3 GB and 6 cores | 8x | 16x | one and a half times the window, up to a window of 1440 lines |

If the game still stays below 42 pictures a second for 16 seconds, "automatic" goes down one level. If that does not help, it goes back,
because then the graphics card is not the reason. The result is kept until the computer changes or somebody chooses a quality.
On low, texture packs stay off. `quality.c` holds the numbers. They are estimates: nobody has tried it on an old computer yet.

## Two pictures with F4

| Picture | What it shows |
|---|---|
| Original | the [style](graphics.md#styles) Original |
| Remastered | the full resolution with smooth edges, and the [textures](textures.md) that are chosen: those of the disc or a pack |

- F4 goes to the next one, and a line at the top names it. It starts from the picture that the settings give.
- F4 never brings a texture pack that was not chosen. Without one the line says "Textures: original".
- Nothing is saved: the next start shows what the settings say. "Apply" in the menu goes back to the settings, F6 chooses another pack.
- F4 does not reach ReShade.

## A picture without the bar

F12 saves what the game shows as a PNG file, in the folder "Season Riders Recompiled" in the pictures of the computer. A line at the top says so. In the world the bar, the map, the pointer
and our button pictures are left out. In a menu, a dialogue, or with a window such as the bag open they stay, because they are what one wants to show then. The picture
is as large as the one of the game, without black bars at the side. No button of a controller does this at first, one can be [chosen](#buttons-for-extras).
`runtime/photo.c` leaves the interface out for one frame and writes the file in a thread of its own. `--original` has no such key.

## Saving

- The menu of a running game has "Save". It writes the same saved game as a save point. After saving by hand "Game saved" stands on the screen for a moment, or that saving is not possible now, as in a competition or a dialogue.
- Autosave writes every five minutes, for the first time ten seconds after arriving in the world at the earliest. It waits
  while a menu, a window or a dialogue is open and while the horse jumps.
- While it saves by itself, a small disk blinks in the bottom right corner, without a text.
- An autosave has a place of its own in the list, named after the rider with "(auto)" behind it. It never replaces a save of
  the player. Whoever loads it and then saves writes into the usual place again.
- Before a saved game is written, the one before is copied to `Backup\` next to it, as "NAME before the last save.sav".
- During a competition neither of them saves, and the entry is hidden.

## Different from the original

| | Original, with `--original` | Ours |
|---|---|---|
| Walking | turns into running after 0.8 seconds | stays a walk, sprinting has its own key |
| Camera on foot | swings behind the rider with every step | stays where the player turned it, and the rider walks as seen from it |
| Horse in halt | cannot turn | turns on the spot |
| Camera on the horse | swings back at once after turning it | waits a second first, or four, or until a key asks for it |
| Rider in a new game | stands still | turns with the mouse while the right button is held |

The rider of a new game turns back while the page fades out, so the game still begins with the view it always had (`runtime/figure.c`).

The horse already waits beside the rider on that page. Up to 16:9 it is outside the picture, in a wider one it would show at the right
edge, cut off. So everything in 3D on this page is drawn only as far as 16:9 reaches.

The original finds people and things with a narrow feeler in front of the rider. With a controller everything within one
and a half metres counts too, because turning exactly is harder than with a mouse.

`--original` also turns the controller off.

## The file `controls.ini`

The first start writes `controls.ini` into the folder for settings: the one given with `--user`, otherwise
`%APPDATA%\Season Riders Recompiled\`. `make run` uses `build\user\`. Here each function takes up to four keys and four
buttons, separated by commas. Deleting the file brings the standard back. A mistake is reported in the log with its line.

- Keys have [SDL's names](https://wiki.libsdl.org/SDL3/SDL_Scancode), such as `W`, `Space`, `Left Shift` or `Keypad 0`.
  They mean the place on a US keyboard.
- Buttons: `south`, `east`, `west`, `north`, `back`, `start`, `left_stick`, `right_stick`, `left_shoulder`,
  `right_shoulder`, `left_trigger`, `right_trigger`, `dpad_up`, `dpad_down`, `dpad_left`, `dpad_right`, `touchpad`, and at the back `left_back_1`, `left_back_2`, `right_back_1`, `right_back_2`.
- `swap_sticks = on` walks with the right stick and turns the camera with the left one.
- `vibration = off` turns [vibration](#vibration) off.
- `layout = 2` says that the file already knows jumping with the bottom button. Without it a file that still has `jump = east` alone gets it once.
- The part `[game]` holds the other settings: `controls` (`modern` or `original`), `controls_chosen` (`no` asks again at
  the next start), `camera_speed`, `mouse_speed`, `trackpad_speed`, `dead_zone` (`normal`, `large` or `small`), `camera_return` (`soon`, `later` or `never`), `invert_camera`,
  `fullscreen`, `menu_bar` (`reachable` or `hidden`) and `dock_at_edge` for a Mac, `button_pictures` (`white` or `coloured`), `buttons` (`automatic`, `xbox`, `playstation`, `switch` or `steam`), `language`
  (`installed` or a code such as `de`), `autosave`, `larger_texts` (`automatic`, `on` or `off`), `speech_bubbles` (`comic` or `normal`), `bar_with_controller` (`shown` or `hidden`), `hints` (`on` or `off`), `hints_known` (a number, 0 shows all [hints](#hints) again), `quality` (`automatic`, `low`,
  `medium`, `high` or `highest`), `resolution` (`automatic` or a percentage), `distant_textures`, `smooth_edges`
  (`automatic`, `off`, `2x`, `4x` or `8x`), `frame_rate` (`monitor`, a number or `unlimited`), `vsync` (always on with `monitor`), `logos` (`skipped` by default, or `shown`), `graphics` (`automatic`, `directx9`, `directx12` or `vulkan`), `hud` (`off`, `fps` or `details`), `texture_pack` (`original` or the
  name of a folder), `reshade`, `music` and `effects`. `measured`, `measured_rows` and `measured_rate` hold what the [launcher measured](launcher.md#measuring-the-computer): the step, the lines of the screen and the FPS. The lines of the effects, the filter and the rain stand under [Looks](graphics.md#looks) and count only with `try_effects = on`.

- The middle and the two side buttons of the mouse are the keys `Mouse 3`, `Mouse 4` and `Mouse 5`. The left button always
  clicks and the right one always turns the camera.

## The modern bar

The setting "Bar" in the game's menu under "Picture", and "Bar in the game" in the launcher, choose between the game's own bar and one in the style of the launcher. The original is the default,
and `--original` never shows the modern one.

| Place | What it shows |
|---|---|
| Bottom left | well-being, and below it rest, cleanliness, food and water |
| Middle, only on the horse | the speed, and with a small mark the speed that was asked for |
| Bottom right | the four quick slots and a button that folds out help, bag, medals, quests, rider, horse and main menu |
| Along the bottom | experience |
| Top left, only in Autumn | the level. The other three games show it themselves |

`runtime/bar.c` moves the game's own bar out of the picture and only its buttons and quick slots to their new places. They stay the buttons of the game, so pointer, sound and items work as before. The game collects everything flat in a list and draws it later, sorted. The hook `draw_entry` leaves out the pictures of the old buttons and draws the bar before the first of them, so windows
and the pointer lie above it. The places are not written into saved games.
