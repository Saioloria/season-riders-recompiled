# Setup

The window that installs the launcher on Windows. It takes a few things from the launcher's settings: the black side with the torn edge, the rows with
their arrows, the icons and the font. On the black side stands the horseshoe. It fills with silver from below while the files are written.

`tools/package.py` puts a ZIP behind the program, see [packages](packages.md).

## What it does

| Page | Content |
|---|---|
| Install | the folder, an entry in the Start menu, an icon on the desktop. It says "Update" if the launcher is there |
| Installing | how far it is, and a way to stop |
| Ready | open the launcher or close |
| Remove | asks first. Saves and settings stay |

With `--update FOLDER` it begins at once and opens the launcher at the end. That is how the launcher [updates](updates.md) itself.

- It installs for one user, into `%LOCALAPPDATA%\Programs\Season Riders Recompiled`, so Windows asks for no permission. Any other
  folder can be chosen.
- Every file is unpacked and its checksum compared before one of them replaces an old one. After stopping, a damaged download or a full
  drive nothing is left behind.
- `installed.txt` in the folder lists the files. Removing deletes exactly these, so what the player put there stays.
- Windows lists it under the installed apps. The way out from there is the setup program itself, which lies in the folder without its ZIP.

Games that were read lie in `%LOCALAPPDATA%\Season Riders Recompiled` and stay when the launcher is removed, with saves and settings.

## macOS and Linux

`--look macos` shows how it is meant for a Mac: the horseshoe is dragged from the black side into the folder with the applications. A Mac
gets a disk image instead, see [packages](packages.md#linux-and-macos), so nothing is installed here, and the window says so at the end. Linux gets an AppImage, which needs no setup.

## How it is built

| File in `setup/` | Content |
|---|---|
| `main.c` | options, window |
| `front.c`, `words.c` | the pages and their texts in German and English |
| `install.c` | writes, updates and removes the files |
| `system_windows.c` | folders, shortcuts and the list of installed apps |

Everything else comes from the [launcher](launcher.md).

With `--seconds N --user FOLDER` it runs like a test run of the launcher: on a hidden desktop, with a script, and with shortcuts and
registry inside FOLDER.
