---
name: release
description: Makes a release of Season Riders Recompiled. Suggests the version, writes its section of CHANGELOG.md from the commits since the last tag, shows both to the owner, and after their yes commits, pushes and tags, so that the CI publishes it. Use when the owner asks for a release, a new version, a tag or the changelog, in English or German, such as "mach ein Release", "mach Release", "neue Version", "Changelog schreiben", "create a release" or "tag 0.7.0". Not for the nightly, which every push to main makes by itself.
---

# Release

After [The Found Expedition](https://github.com/fthomys/the-found-expedition) by fthomys.

The owner only has to say "mach ein Release" and later "ja". They do not need to know what a tag is, so do not ask them about Git, and
explain nothing about it unless they ask. Talk German with them.

A pushed tag publishes for everybody. So nothing is committed, pushed or tagged before the owner has seen the version and the whole text and
has said yes to exactly these. The request for a release starts the work and is not that yes.

## 1. Where things stand

```
git fetch --tags
git status -sb
git describe --tags --match 'v*' --abbrev=0
gh run list --branch main --limit 1
```

- The branch is `main`, clean and not behind `origin/main`.
- No `v*` tag means that this is the first release.
- The CI of the last commit is green. If it still runs, wait for it. If it is red, repair that first.
- If the repository is still private, nobody but the owner sees the release. Tell them.

## 2. The version

Suggest one with the reason in one sentence.

| Change since the last release | Example |
|---|---|
| something new for players, or a milestone of `docs/roadmap.md` | v0.8.0 |
| only repairs | v0.7.1 |
| to be tried first | v0.8.0-rc1, a pre-release |

Never suggest v1.0.0 or higher. The owner decides alone when the project is that far.

## 3. The text

The messages of the commits are only a few words, so read what each one changed:

```
git log --reverse --stat v0.7.0..HEAD
```

Write the section for `CHANGELOG.md`, above all others:

```
## v0.7.1 (2027-01-31)

- The horse no longer stops at the bridge in Winter Riders.
- **FPS** in the settings shows the frame rate at the top left.
```

- For players: what they see, can do now, or no longer run into. Name the game if it is only about one. Name buttons and pages as they are
  called on the screen.
- Leave out what players do not notice: tests, tools, the CI, docs, rearranged code, and a fault that was never in a release.
- New things first, then repairs. Several commits about one thing are one item.
- Say what has to be done by hand or takes time.
- Only what is true and was tested. No numbers that nobody measured. No praise, no dashes but the hyphen.
- For the first release describe what the program does, from `README.md` and the ticked items of `docs/roadmap.md`. The notes that were kept
  until then are in `git show beb8544:CHANGELOG.md`.
- The file is English. Show it to the owner with a German version below it.

## 4. Show and ask

Put version, reason and the whole section into the chat, with what is still open. Then ask for the yes. Change it until they are content.

## 5. Commit, push, tag

After the yes, without further questions:

```
python tools/release_notes.py v0.7.1
git add CHANGELOG.md CMakeLists.txt
git commit -m "Add changelog v0.7.1"
git push origin main
gh run watch
git tag -a v0.7.1 -m v0.7.1
git push origin v0.7.1
```

- `project(... VERSION ...)` in `CMakeLists.txt` gets the same number. The commit holds nothing else, and the tag goes onto it.
- The CI has to be green before the tag. If it is not, say so and stop.

## 6. Look at the result

```
gh run list --limit 1
gh release view v0.7.1
```

The release has the setup, the ZIP and the source, and its notes begin with the changelog. Tell the owner the address and what was not
checked. If the CI fails before there is a release, find the cause and tell the owner. A tag is moved or deleted only with their yes, and
never once the release is out: the repair becomes the next version.
