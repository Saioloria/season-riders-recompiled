---
name: continue
description: Picks up the work where the last session ended and works through the open list on its own, without asking the owner for directions. Use when the owner comes back or wants the work to go on, in English or German, such as "hi, bin wieder da", "bin wieder da", "guten Morgen", "es ist der nächste Morgen", "mach weiter", "weiter geht's", "leg los", "los", "I'm back", "continue".
---

# Continue

The owner writes one short line and then does something else. That line is the whole order: work through the list, one
item after the other, until it is done.

## 1. Where things stand

```
git status -sb
git log --oneline -8
gh issue list --milestone "M5: Autumn playable" --state open
```

Read the order of work in `docs/roadmap.md`, section "Next", and the memory in `.claude/memory/`. Tell the owner in two or three
sentences, in German, what comes first. Then begin, without waiting for an answer.

## 2. Work

- One issue at a time, in the order of the roadmap. Look for the cause before changing anything.
- Test in hidden runs, look at the pictures, update the docs, commit with `Closes #NUMBER` left out of the message (the
  history stays short) and close the issue with a short comment on what was tested.
- Push finished commits for milestone M5 to `main`, the owner allowed that. Everything else waits for their word. Before each push: `git status`, the audit from
  `AGENTS.md`, no game files. The audit always names
  `assets/prompts/` (Kenney, CC0), `assets/launcher/` (our own renders), `docs/design/launcher-sketch.png` (drawn by the
  owner) and `docs/images/` and `site/pictures/` (some show the games, `AGENTS.md` names them, the owner allowed them). These are fine, anything else is not. Tags, releases and making the repository public still need their word.
- Decide small things yourself and name them in the report. Ask only when the work cannot go on otherwise, and go on with the
  next item meanwhile.
- When an item takes too long, write down in its issue what is known, take the next one and come back at the end.
- No window on the owner's screen unless they ask for it. They have to find their computer as they left it.
- Not in this list: a release and the other three games. They begin only when the owner says so. Sharper textures for Autumn
  belong to the list since 2026-12-27.
- Keep the computer quiet while the owner sleeps, see `.claude/memory/feedback-working-alone.md`.

## 3. When the list is done

Write down how Autumn was solved for the other games, as its issue says. Then report briefly in German: what works, what does
not, what was not tested. Offer a visit with the skill `visit`, already prepared.

## Helpers

`build/handover/` holds tools of the last session, outside Git. If it is gone, `docs/development.md` explains how to test without it.
`make clean` deletes it, and the saved games of the owner in `build/visit/` with it, so do not run that. Copy the scripts to
`build/scripts/` first.

| File | What |
|---|---|
| `go.sh SHEET COLUMNS NAME:SECONDS:OPTIONS ...` | builds, plays `build/scripts/NAME.txt` hidden for each name at once, prints the log lines that matter and puts all pictures onto `build/play/SHEET.png` |
| `menus.txt`, `talk.txt`, `ride.txt` | scripts with a controller: loading and menus, talking to Herman and taking the quest, riding |
| `save/` | the saved game these scripts load |
| `fn.py START-END` | lists the game's machine code between two addresses |
| `gamedis.py`, `csa.py`, `sheet.py` | disassembler, reader for the game's archive, contact sheet |

A build or a test that takes longer than two minutes runs in the background.
