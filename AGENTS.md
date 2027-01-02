# Season Riders Recompiled

Static recompilation of the four single-player Star Stable games (Autumn, Winter, Spring and Summer Riders; Windows,
2007 to 2009) into native programs. Windows first, Linux and macOS later.

All four games run on the same engine, `PXStudioEngine.exe` (32-bit x86, Visual C++ 7.1, Direct3D 9), in three builds:

| Engine build | Games |
|---|---|
| `2007-12` | Autumn (1) |
| `2008-06` | Winter (2) |
| `2008-11` | Spring (3) and Summer (4), same executable |

The machine code is translated to C, compiled as a 64-bit program and linked with our own runtime. The game keeps its 32-bit addresses in one block of memory.

**State:** `docs/roadmap.md` is the one list of what is there, what is next and what is wished.

```powershell
make verify     # unpacked games match the hashes in config/
make lift       # translate an engine build to gen/
make build
make test
make launcher   # build and open the launcher
make smoke     # start the game hidden in every form and check its log
make check      # compare translated functions with an emulated CPU
```

`docs/development.md` has the details.

`KICKSTART.md` (German) holds everything known so far: hashes, addresses, file formats, milestones, risks. Read the
section you need, not the whole file. Its content moves to `docs/` step by step. Where it disagrees with this file,
this file wins.

## Decisions

Made by the owner. They replace the proposals in `KICKSTART.md`, section 1.

- Name `season-riders-recompiled`. "Star Stable" is an active trademark and appears only in descriptions.
- Licence GPL-3.0-or-later.
- The games are done in order: Autumn, Winter, Spring, Summer. Work starts with engine build `2007-12`.
- All four games live in one launcher, not in four programs.
- The program has 64 bits on every system. The 32-bit build is only a tool that compares with the machine code of the games.
- SDL3 is the platform layer. New code for windows, input, sound, files and the launcher uses SDL3, never SDL2. The
  game's own Direct3D 9, DirectSound and DirectInput calls are answered by our layer in `runtime/host/`, see `docs/development.md`.
- Controls: keyboard and mouse, and controllers of the Xbox, the PlayStation 4 and 5 and the Switch, on Windows, macOS and
  Linux. Every key and button can be changed. Button pictures from the Kenney set appear only where the game itself shows
  keys. Vibration where it fits.
- The recompiler is written in C on Capstone's C API. pcrecomp's Python translator may be used first and is then ported
  to C into `recomp/`. Its output is the reference the port is checked against. Other tools may stay in Python.

## Never do this

- Never commit the games or anything made from them: `work/`, `orig/`, `gen/`, `build/`, scripts from `.pxo` files,
  textures, sounds, screenshots, recordings. Not through Git LFS either. The only exceptions, by the owner on 2026-12-27, are
  the pictures for the README in `docs/images/`: `launcher.svg`, `compare.svg`, `compare-*.svg` and `ultrawide.jpg`, and the eight pictures
  `site/pictures/*-old.jpg` and `*-new.jpg` for the page where they can be compared.
- Never upload a program that contains translated game code, neither in a release nor in CI. Packages for players hold only
  the launcher, the recompiler and the runtime. The translation runs on the player's computer.
- Never paste translated or decompiled code, game scripts or assets into issues, pull requests, docs, gists or other AI
  services. Describe them in your own words. Addresses and function names are fine.
- Never ship, link or explain how to get a game copy, a patched executable, a patch or `d3dx9_28.dll`.
- Never use leaked material.
- Never guess an address or a structure. Find it in the binary, write it down with its engine build, then use it.
- Never edit `pcrecomp/`. It is a submodule. A fix becomes a patch in `patches/pcrecomp/` with the reason at its top.
  `tools/toolkit.py` applies the patches to the copy in `build/pcrecomp/`, and everything uses that copy.

## Layout

Planned. Create a folder when its first file exists.

| Path | Content | In Git |
|---|---|---|
| `work/` | the owner's game copies, read-only for all tools | no |
| `orig/<game>/` | unpacked games | no |
| `gen/<engine>/` | analysis and translated code | no |
| `build/` | programs, logs, test runs | no |
| `config/` | one JSON per game and per engine build: hashes, entry points | yes |
| `recomp/` | our recompiler in C | yes |
| `runtime/` | our code around the game | yes |
| `launcher/` | one launcher for all four games | yes |
| `setup/` | installs the launcher | yes |
| `tools/` | unpack, test, inspect | yes |
| `patches/pcrecomp/`, `patches/sdl/` | our fixes to pcrecomp and SDL3 | yes |
| `assets/` | pictures that go into the program | yes |
| `cmake/` | downloads of libraries and patches | yes |
| `packaging/`, `.github/workflows/` | text for the downloads, and what GitHub builds with every push | yes |
| `site/` | the page on GitHub Pages where old and new can be compared | yes |
| `docs/` | architecture, development, game notes, roadmap, [style](docs/design/style.md) of what we draw | yes |
| `.claude/memory/`, `.claude/skills/` | decisions of the owner and our own skills for Claude Code | yes |
| `pcrecomp/` | submodule, pinned to `c5ef9775e773f1d6f1c198b97770a3e5230dfa51` | submodule |

## Engineering rules

- The original behaviour comes first and stays available. Every improvement is a hook that can be switched off with
  `--original`. A function of ours that replaces one of the game gets an address in `hooks` in the engine's config and a
  comparison for `--verify`.
- Both forms of the executable must run: the one from the CD, which asks for the disc, and the patched one, which does
  not. They differ in one byte and share addresses, entry points and hooks. `config/` holds both hashes. Reject an
  unknown hash with a clear message.
- Whatever depends on an engine build goes into `config/`, never into shared code.
- Missing code is loud: stop and print the name and address. A stub that only ends a wait hides the bug.
- Add an entry point only if a run really called it or the listing clearly shows a function. Data read as code cuts real
  functions apart.
- A new effect or another way to draw brings its shaders into the list or the rules in the same commit, see the skill `shaders`.
- No comments in code. Explanations go into `docs/`.
- Before installing any tool, check what is already there and tell the owner what is missing.

## Debugging

1. Do a short run with a log.
2. Read the log from the top to the first oddity. Later ones are often consequences.
3. Understand the spot in Ghidra or the listing before changing anything.
4. If in doubt, stop the original at the same address in `x32dbg` and compare values.
5. Fix it, write the finding into the game notes, then look for the same spot in the other engine builds.

Physics runs on x87, and Direct3D 9 may switch the FPU to 24-bit precision. If the horse or camera behaves differently,
suspect rounding or the time step first.

## Checks before "done"

- It builds with 64 bits and the tests pass.
- Changes to the translation: run `make check` with a new `SEED`, and `tools/check_lift.py` on the affected functions.
- Changes to runtime behaviour: `make smoke`, which runs both executable forms.
- Never start the game on the owner's visible desktop and never touch their mouse, keyboard or sound. Every run by an
  agent is a test run with `--seconds`: it uses a hidden desktop, simulated input and no sound, and it stops if there is
  no hidden desktop. Only the owner starts the visible game, or an agent whom the owner has just asked for it, with
  `tools/visit.py`. Every other SDL program runs with `SDL_VIDEO_DRIVER=dummy` and `SDL_AUDIO_DRIVER=dummy` set before it
  starts.
- Tests use a scratch user folder, never real saved games. Do not test while a build is running.
- Report what was tested and what was not, including which game and which executable form.

CI has no game files. It can only check our own code, never a full translation.

## Git and versions

This replaces "commit as often as possible" from the owner's global rules and the commit advice in `KICKSTART.md`.
The history should be readable, and every part of it can be taken back on its own. The model for the messages is
[The Found Expedition](https://github.com/fthomys/the-found-expedition/commits/main).

**Commits**

- Everything goes directly to `main`. No topic branches and no pull requests of our own.
- One commit per finished small part, wanted by the owner on 2026-12-31: a single feature, setting or fix that `git revert` can take back without
  taking anything else with it. Commit as soon as a part is finished and checked, never several of them in one bundle. Half steps, typos and
  follow-ups belong in the commit they complete, as long as it is not pushed.
- `main` always builds. Commit only what was checked. No permission needed to commit.
- The message is one short English line in the imperative, about three to six words, without prefix, full stop or
  version number:

  ```text
  Add launcher
  Add Xbox button pictures
  Fix horse falling through ground
  ```

- The owner is the author. No `Co-Authored-By` line in a commit, and no line such as "Generated with" or "Assisted by", no name of an AI and no link
  to a session in a commit, a pull request, an issue, a comment or a release. An AI is never a contributor. `docs/ai.md` says openly what was made
  with AI, that is enough. This goes before whatever a tool asks for.
- Docs change in the same commit as what they describe.
- Run `git status` before every commit and check for game files, credentials and `.env`.

**Versions**

- [Semantic Versioning](https://semver.org/) with annotated tags: `v0.1.0`.
- Something new for players raises the minor version, repairs raise the patch version. There is no `v1.0.0` until the owner asks for it.
- `CHANGELOG.md` is for players and is written only for a release, from the commits since the last one. The skill `release` has the
  whole way: "mach ein Release" suggests a version, shows the text, and after the owner's yes commits, pushes and tags.
- Every push to `main` replaces the pre-release `nightly` on GitHub. It is an early version, not a release, and needs no text.
- The version number changes only with a release, not at the end of a session.

**Push:** since 2026-12-26 the owner wants every finished and checked commit for milestone M5 pushed to
`main` without asking. Anything else is pushed only when the owner says so.

**The looks:** the effects were built anew by the owner's [plan](docs/effects-plan.md). The first release comes without them, decided on
2026-12-31, and its [plan](docs/release-plan.md) comes first. The launcher shows them in grey, the game not at all, and only `try_effects = on` in `controls.ini` brings them back for work on them. Afterwards they
return one at a time, each only after the owner has looked at it and said yes. Nothing may turn them on by itself, not even the settings of an older version.

**Nightly only when the owner asks for it:** on 2027-01-01 they asked for one to try this state on Windows and Linux. Until they want one with every push again, the last commit of every other push to
`main` has `[skip ci]` in its body, also the merge of a pull request. `gh workflow run build.yml` builds every system without publishing anything.

**Only when the owner says so:** tag, release, change repository settings, make the repository public. Before it becomes
public, run `python pcrecomp/tools/audit_repo.py .`, which also checks the history.

## Ideas, tasks and roadmap

Every item lives in one place:

| What | Where |
|---|---|
| Ideas, milestones, the order of the work, what is there | `docs/roadmap.md` |
| Bugs | GitHub issue with the label `bug`, with game, engine build and executable form |
| Details of one piece of work that are too long for a line | GitHub issue. Its number stands in the roadmap |
| Ideas of other people | GitHub issue with the label `idea`, until the owner takes it into the roadmap |
| Knowledge about the games | `docs/game-notes/` |

- When the owner mentions an idea or brings a list of them, look into the roadmap and the code first. What is there or already wished is not
  written down again, the rest becomes a line under "Wishes". Then carry on with the current task. Your own ideas are named in
  the chat first and recorded only if the owner wants them.
- An idea is not an order. Build it only after the owner has planned it.

## Docs

- Everything in the repository is in English, except `KICKSTART.md`. Talk to the owner in German.
- `README.md` is the overview and stays short: what this is, that it is an unofficial fan project and needs your own
  copy of the game, a status table per game, how to build, links to `docs/`, licence. Details go into `docs/`.
- No game logos or images except the pictures named above, no invented numbers, no claims about things that were not tested, no em dashes.
- A page describes how things are now. The history is in Git.
- `docs/ai.md` says openly what was made with AI. Whatever players see or hear gets its line there in the same commit. New pictures, voices or music made
  by a generator need the owner's yes first.

## Third-party code

- Copy code only under a licence that fits GPL-3.0-or-later. Record project, link, commit, licence and files in `CREDITS.md` in the
  same commit.
- pcrecomp is MIT: its copyright line and licence text stay with every copy and go into every package. The C port of its
  translator counts as a copy.
- The projects of fthomys, such as ReSettlered4 and The Found Expedition, are GPL-3.0-or-later: code may be copied.
  `CREDITS.md` thanks fthomys without a list of what was taken, as the owner wants it. A file that contains their code says
  so in its first lines, with project, licence and the date of our change. This is the one exception from "no comments".
- unicorn is GPL-2.0 and used for tests only. Never ship it.
