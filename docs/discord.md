# Discord

While a game runs, the player's Discord profile can show which one it is, and whether the rider is in the menu, on foot or on the horse. The program talks only to
the Discord app on the same computer (`runtime/discord.c`). Without the app nothing happens. The switch is in the launcher under "General", and `--original` and
test runs stay silent.

## Still missing: the number of our application

Discord shows a name and a picture only for an application that somebody has registered. Until then `SR_DISCORD_APPLICATION` is empty and the program does not try.

1. Open the [developer portal](https://discord.com/developers/applications), "New Application", name `Season Riders Recompiled`
2. Under "Rich Presence", "Art Assets", upload the horseshoe with the name `horseshoe`, at least 512 x 512 pixels
3. Copy the "Application ID". It is public and not a secret. It goes into `SR_DISCORD_APPLICATION` in `CMakeLists.txt`

## Test

`tests/test_discord.c` takes the place of the Discord app on a pipe of its own, named by `SR_DISCORD`. Nobody's profile changes.
