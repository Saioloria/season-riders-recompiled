# Discord

While a game runs, the player's Discord profile can show which one it is, and whether the rider is in the menu, on foot or on the horse. The program talks only to
the Discord app on the same computer (`runtime/discord.c`). Without the app nothing happens. The switch is in the launcher under "General", and `--original` and
test runs stay silent.

## Our application at Discord

Name and pictures come from an application that the owner registered in the [developer portal](https://discord.com/developers/applications). Its number is public and stands
in `CMakeLists.txt` as `SR_DISCORD_APPLICATION`. The picture is in the portal under "Rich Presence", "Art Assets", and has to be called `horseshoe`.

## Test

`tests/test_discord.c` takes the place of the Discord app on a pipe of its own, named by `SR_DISCORD`. Nobody's profile changes.
