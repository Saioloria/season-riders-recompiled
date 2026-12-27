# Setup

The window that installs the launcher. It looks like the launcher: the four seasons sleep and paint themselves in the colours of day,
one after the other, while the files are written. There is no release yet, so this is only built by hand.

```powershell
python tools\package.py           # build/package/season-riders-setup.exe
```

`tools/package.py` puts a ZIP behind the program. It holds the launcher, its pictures and fonts, and the licences. Programs with
translated code never go in, `tests/test_setup.py` checks that.

## What it does

| Page | Content |
|---|---|
| Install | the folder, an entry in the Start menu, an icon on the desktop. It says "Update" if the launcher is there |
| Installing | how far it is, and a way to stop |
| Ready | open the launcher or close |
| Remove | asks first. Saves and settings stay |

- It installs for one user, into `%LOCALAPPDATA%\Programs\Season Riders Recompiled`, so Windows asks for no permission. Any other
  folder can be chosen.
- Every file is unpacked and its checksum compared before one of them replaces an old one. After stopping, a damaged download or a full
  drive nothing is left behind.
- `installed.txt` in the folder lists the files. Removing deletes exactly these, so what the player put there stays.
- Windows lists it under the installed apps. The way out from there is the setup program itself, which lies in the folder without its ZIP.

The installed launcher shows everything, but reading a disc still needs the project folder. That changes with M7.

## macOS and Linux

`--look macos` and `--look linux` show the window as it is meant for these systems: on macOS the horseshoe is dragged into the folder with
the applications, on Linux it is an entry with the other programs. There is no program for them yet, so nothing is installed, and the
window says so at the end.

## How it is built

| File in `setup/` | Content |
|---|---|
| `main.c` | options, window |
| `front.c`, `words.c` | the pages and their texts in German and English |
| `package.c` | reads the ZIP behind the program |
| `install.c` | writes, updates and removes the files |
| `system_windows.c` | folders, shortcuts and the list of installed apps |

Everything else comes from the [launcher](launcher.md).

With `--seconds N --user FOLDER` it runs like a test run of the launcher: on a hidden desktop, with a script, and with shortcuts and
registry inside FOLDER.
