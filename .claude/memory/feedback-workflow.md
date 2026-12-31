---
name: feedback-workflow
description: Tips on working with Claude Code that the owner passed on, and what they mean here
metadata:
  type: feedback
---

- Check every change end to end and try to break it: skill `verify`.
- The owner says what they want in one sentence. Working out the steps, tests and edge cases is our part.
- Take on whole problems instead of small pieces, and involve the owner only in the decisions that shape the project.
- Work stays on this computer. The owner does not want cloud sessions now.
- Workflows, plans and skills for larger work have the form of the two the owner sent on 2026-12-31, now the skills `shaders` and `compare`. In this order:
  1. The goal in two or three sentences, and that nothing else is part of it
  2. "First: what is there": get the newest state, read, then a short table with there, partly or missing and the file for each point
  3. "How it should be": a table of when and what happens, as the player sees it
  4. "How it is built": a few numbered steps
  5. "How it is checked": also the hard case, such as a computer that has never seen the shaders, and before and after as a table
  6. "Limits": what must not change
  7. "Done when": boxes to tick, the last one says what was not tested
  8. "Good to know": traps, numbers from other projects, an example to read
- They are short sentences without technical words where the owner reads them, and nothing is built twice.
- What gets better in the picture is always shown as before and after, with a measurement. The owner likes that most.

**Why:** on 2026-12-26 the owner passed on tips by the creator of Claude Code, to improve how we work.
**How to apply:** when a fault slips through to the owner, add the check that would have found it to the skill `verify`.
