# Changelog

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), the versions follow
[Semantic Versioning](https://semver.org/).

## [Unreleased]

### Added

- Project rules, roadmap, licence and issue templates
- `tools/unpack.py` unpacks and checks all four games, with both forms of the executable and all seven languages
- 32-bit Windows program with build presets and tests
- `tools/lift.py` translates the whole Autumn executable to C, and the result compiles
- `tools/check_lift.py` compares translated functions with an emulated x86 CPU
- Autumn starts with both forms of the executable. A new game can be started, and the rider walks and jumps in the first
  village, with mouse, keyboard and sound
- Controllers of the Xbox, the PlayStation 4 and 5 and the Switch through SDL3, built into walking, riding and the camera.
  Every key and button can be changed in `controls.ini`
- Menus, lists, dialogues and people work with a controller, with the button to press shown in white to the right of the
  choice, in the look of the controller touched last
- A trembling mouse or a program that doubles the controller as keys no longer takes the controls away from it
- No crash when a newly built program changes the size of its window during its very first start
- Button pictures stay when another program resets Direct3D's functions
- Sprinting has a key of its own, and the camera on foot stays where the player turned it. `--original` brings the old
  behaviour back
- The mouse can leave the window at any time
- Physics calculates with the 24 bits that the original has while it runs
- Faster character animation of our own. `--original` switches back to the game's code
- `make smoke` starts the game on a hidden desktop, without sound or real input, and checks the log
- SDL3 3.4.22 as the platform layer, downloaded and built by CMake. pcrecomp's SDL2 code for Windows games is patched to
  SDL3
- `tools/play.py` plays a script in a hidden test run and saves pictures
- `--load` loads the first saved game by itself and `--ride` then sits on the horse, for trying something in the middle of
  the game
- A window that installs, updates and removes the launcher, in the look of the launcher. For macOS and Linux only the look is there
- The launcher can be borderless, in a window or in fullscreen. Borderless is new and the usual choice, because screenshots work
  with it
- Button pictures no longer lie on each other or on a word, wait until a menu has faded in, and stand next to the chosen saved
  game. The keys I, R, H, J, K and F5 work again after a menu was used with the controller
- `--verify` also compares the physics with the machine code of the original. There is no difference
- Mouse and sound go through SDL3 as well. The sound follows when another device is chosen in Windows, and uses all
  speakers. `--original` keeps DirectSound
- Getting on and off the horse with a controller
- The questions before leaving the game and before a new game can save first
- The menu key works after loading a game, and leads back from the menu to the game
- The program no longer stands still now and then while a game loads, and no longer crashes when a new game begins out of a
  running one
- A keyboard on the screen to name the rider with a controller. Down leads to the name first and then to OK, the letters stand evenly,
  they arrive after the face was changed too, and the keyboard goes away as soon as the mouse or the real keyboard is used
- Map, clothes, bag, horse, quests, medals and help with a controller. Things can be put on, moved, used on the horse and
  thrown away
- The quest window shows whole dialogues again, also of completed quests
- Tutorials show pictures of the keys that are set or of the controller's buttons instead of naming keys
- Shops, tutorials and messages of the phone with a controller
- The first start asks for original or modern controls
- The middle and side buttons of the mouse can be used like keys
- Settings in the main menu: original or modern controls, speed and direction of the camera, vibration, fullscreen, volume of
  music and effects, and every key and button. In all seven languages
- Pressing the right stick turns the camera behind the rider or the horse, and the controller ticks when the horse changes its
  gait
- Fullscreen without a border in the size of the screen, also in wide formats. Alt and Enter change between it and a window
  while the game runs, and the window can have any size
- Makefile for all common steps
- A launcher for all four games: four landscapes side by side, of which the chosen one opens. It reads discs, starts Autumn with
  the newest or any other save, backs saves up and changes every setting, key and button, with mouse, keyboard or
  controller, in German and English
- Landscapes of our own that paint themselves while a disc is read. Afterwards the launcher shows the title picture of the game
  from the player's own disc, sharpened on the player's computer, with a medal that swings on its ribbon
- The map of Jorvik and the gold medals of the games that have been read, on the page "Extras" of the launcher
- A logo, icons and a pointer of our own. `tools/icons.py` draws the icons
- Button pictures in white or in colour, for the launcher and the game
- The launcher can unload a game and put it back, to try the loading of a disc
- "Save" in the menu of a running game, and an autosave every five minutes in a place of its own
- The saved game before the last one is kept as a copy
- The title of the quest window says which quests it shows, the current or the completed ones
- Map, bag, clothes, horse and quests open with a controller in Spring and Summer too, and the shops of all four games are known
- "Save" stands in its own line of the pause menu in Winter and Spring
- People call the rider by the right name again after an autosave was loaded, without "(auto)"
- A stick that is still held from walking no longer moves the choice in the bottom row
- Continuing from the launcher skips the logos and is in the game in half the time. A setting skips them always
- The camera on the horse can return after one second, after four, or only with a key
- The launcher shows the size of a texture pack and deletes it into the recycle bin
- Vertical synchronisation can be combined with a fixed frame rate
- Mistakes of the original games are corrected: Steeplechase Training in Autumn can be ridden, medals and trainings in Autumn,
  Spring and Summer give what was won, and three competitions in Summer no longer give gold for any number of points.
  `--original` keeps the mistakes, `docs/game-notes/bugs.md` lists them
- Winter, Spring and Summer start. A new game begins, the rider walks and rides, saving, settings and all improvements work as in
  Autumn. Nobody has played them through yet
- `tools/match.py` finds the addresses of one engine build in another, `tools/where.py` names the functions in a crash report
- Texture packs. The launcher makes them on the graphics card from the player's disc, with one of four AI models. Own packs with
  pictures of your own work too. F6 changes the pack in the game, F8 loads it again
- About two and a half times as many FPS where the processor holds the game back, measured in the first village of Autumn: 319
  instead of 128. The picture and the physics are the same, down to the last bit
- One finished program that loads the translated code of all four games, and `tools/compile.py`, which compiles that code with Clang instead of Visual Studio.
  This is what players will use
- The programs no longer need the Visual C++ libraries
- Vulkan and DirectX 12 can be chosen next to DirectX 9 under "Graphics API" in the launcher. Automatic takes Vulkan if a test picture works, and
  DirectX 9 comes back by itself when Vulkan shows nothing. DXVK 3.2.1 comes with the launcher
- Loading no longer stands still on a computer with a single processor core
- FPS can be set, up to unlimited. F3 shows them in the top left corner, a second time with details about the picture and the computer
- The settings of the launcher can be searched
- ReShade: the launcher loads it, sets it up with three looks and switches it on and off
- Settings that fit the computer: graphics card, processor, memory and screen choose the quality and the size of the window, and the
  quality goes down by itself when the game is too slow
- The resolution of the picture can be lower than the window, for old computers, or up to twice as high
- The pointer grows with the picture and hits the right place at every resolution, also when the resolution was chosen by itself
- F4 changes between the picture of the original and ours
- Mouse and controller each have a camera speed of their own
- The launcher also runs with OpenGL 3.0, and shows a plain window without it
- A report when the game crashes, which the launcher offers to open. The log of the start before is kept
- Keys for the bag, the rider, the horse, quests, medals, help, quick saving and the camera
- Smooth edges, up to 8x, chosen by the graphics card, and a ground that stays clear in the distance
- Textures no longer become grainy after changing between window and fullscreen
- A wheel menu for controllers: map, quests, horse, medals, main menu, help, saving and the rider
- The language can be changed inside the game, and the look of the button pictures chosen
- `tools/story.py` makes saved games at six points of the story
- `--row` loads another save of the list than the first one
