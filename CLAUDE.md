@AGENTS.md

@.claude/memory/MEMORY.md

## Claude Code

`AGENTS.md` holds the project rules for every coding agent. Only add something here if it concerns Claude Code alone.

- `.claude/memory/` holds decisions and wishes of the owner that are not in `AGENTS.md` or `docs/`. Write new ones there, in
  English and without private details, and change them when they no longer hold. `.claude/skills/` holds our own skills. A new one has the
  form of `shaders` and `compare`, see [Workflow](.claude/memory/feedback-workflow.md).
- The owner's global website and design rules apply only to the launcher (M7). The browser check at several widths does
  not apply to this project; use "Checks before done" instead.
- On "hi, bin wieder da" or a similar line: use the skill `continue` and work through the list without further questions. Here
  this replaces the summary on "hallo" from the owner's global rules.
- On "ende": check `docs/` against the real state and give a short report. No version bump.
- "Mit Neon": send only our own code from `runtime/`, `tools/` and `config/`, never anything from `work/`, `orig/`,
  `gen/` or `build/`.

Load a skill only when the task needs it, once per session:

| Task | Skill |
|---|---|
| New component or rework | `superpowers:brainstorming`, then `superpowers:writing-plans` |
| Crash, wrong behaviour | `superpowers:systematic-debugging` |
| Recompiler and runtime in C/C++ | `fullstack-dev-skills:cpp-pro` |
| Python tools | `fullstack-dev-skills:python-pro` |
| The owner is back, the work goes on | `continue` |
| The owner wants to see or play the game | `visit` |
| The game stutters or should be faster | `measure` |
| Something stands still when it is drawn for the first time, or new shaders come in | `shaders` |
| Something in the picture is to look better, or before and after are wanted | `compare` |
| A change to the runtime is ready | `verify` |
| The owner wants a release, a new version or a changelog | `release` |
| Add, move or rename a setting, rebuild a menu page | `menus` |
| Draw an icon, a button, a menu or a picture | `style` |
| Place a button picture, a hint, a text or a box, or something looks crowded | `spacing` |
| Before saying "done" | `superpowers:verification-before-completion` |
| README and docs | `writing-guidelines` |
| This file or `AGENTS.md` | `claude-md-improver` |
