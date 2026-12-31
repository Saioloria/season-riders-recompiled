# Your data

Season Riders has no account and counts nothing. Nobody of us learns that you play, what you play or how far you are. Saves, settings and games stay on your computer.

## What leaves your computer

| When | Who is asked | What they learn | How to stop it |
|---|---|---|---|
| each start of the launcher | GitHub, whether there is a newer version | the internet address of your computer, as with every website | Game, Updates: off |
| you choose "Update" | GitHub, for the new version | the same | do not choose it |
| you make a texture pack for the first time | GitHub, and Hugging Face for the model UltraSharp | the same | do not make one |
| you choose ReShade, only on Windows | reshade.me and GitHub | the same | do not choose it |

Nothing about you, your computer or your games is sent with it. What was loaded is used only when it matches the checksum that the launcher knows.

**Discord.** If the Discord app runs on the same computer, the game tells it which game you play and whether you are in the menu, on foot or on the horse. Your friends see that in your profile, and Discord gets it from its app. "Show
on Discord what you play" on the page Game turns it off. Without the app nothing happens.

The games do not use the internet. Reading a disc, translating and making textures happen on your computer.

## What is stored

| What | Windows | macOS | Linux |
|---|---|---|---|
| saves, with a folder `Backup` | `%LOCALAPPDATA%\Star Stable 1\SaveGame` to `Star Stable 4`, like the original | `~/Library/Application Support/Season Riders Recompiled` | `~/.local/share/Season Riders Recompiled` |
| settings, logs, crash reports, measured rides, the AI for textures | `%APPDATA%\Season Riders Recompiled` | the same folder | the same folder |
| the games that were read, their texture packs and mods | `%LOCALAPPDATA%\Season Riders Recompiled` | the same folder | the same folder |
| photos | `Season Riders Recompiled` in your pictures | the same | the same |

A game that was read takes 400 to 650 MB, a texture pack of the AI 1.4 to 2.1 GB, and the measured rides about 130 MB. With [everything beside the program](launcher.md) all of it but the photos lies in one folder.

Removing the launcher leaves these folders where they are. Whoever wants to be rid of everything deletes them by hand.

## Crash reports and logs

After a crash a report is written into the folder `Crash reports`. It holds the version, the place in our program, the kind of computer and graphics card, the settings and the last lines of the log. Folders and
the names of saves are taken out. It is not sent. You decide whether to attach it to a [report of a fault](https://github.com/Saioloria/season-riders-recompiled/issues).

The logs, such as `launcher.log` and `autumn.log`, do hold the names of your folders, and often your name on the computer is one of them. Look into a log before you give it to somebody.
