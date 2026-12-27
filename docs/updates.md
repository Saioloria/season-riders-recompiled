# Updates

At every start the launcher asks GitHub in the background whether there is a newer version. If so, "Update" stands on the first page below the game, with its date. Nothing is loaded before the
player chooses it. `launcher/updates.c` does this. It comes from The Found Expedition.

Only a package looks: the version of a program built from the source is neither a nightly nor a release.

| Channel | Release on GitHub |
|---|---|
| Nightly | the pre-release `nightly`, made anew with every push to `main`. Where a nightly starts |
| Stable | the latest release. Where a tag `v*` without a hyphen starts |
| Off | nothing is asked |

The channel is chosen in the settings under "General".

## What is newer

The notes of each release end with a line that the CI writes: `<!-- build sha=abc1234 time=1766248061 version=... -->`. Newer is what was committed later than this program, so changing the channel never goes
back to an older version. `SR_COMMITTED` holds that time and comes from Git when CMake configures.

## What is trusted

The file must be the setup of a release of this repository, by its address, and must have the SHA-256 that GitHub names. An answer or a file that does not fit is left alone, and the log says so.
GitHub sees the address of the computer, as with every visit. Nothing about the player or the games is sent.

## How it is put in place

1. The setup goes to `update/` in the folder of the settings
2. The launcher starts it with `--update FOLDER` and ends. The setup waits up to 20 seconds for that, shows how far it is, replaces the files as [always](setup.md#what-it-does) and opens the launcher again
3. The launcher removes `update/` and builds the games again when that is needed, see [packages](packages.md#on-the-players-computer)

If that does not work, the old version stays and the setup says why. For the ZIP, which no setup put there, "Update" opens the page of the release instead. While the launcher reads a disc or makes
a texture pack, it asks to wait.

## Tests

`tests/test_launcher.c` reads made-up answers. In a test run (`--seconds`) `SR_UPDATE_TEST` names a folder that stands in for GitHub, with `release.json` and the setup in it. The setup then runs as
a test too, so shortcuts and registry stay untouched.

For the whole way with the real GitHub, build an old version, install it and let it look:

```powershell
cmake -S . -B build/oldnight -A Win32 -D SR_VERSION=nightly-20261201-0000000 -D SR_COMMITTED=1766000000
```
