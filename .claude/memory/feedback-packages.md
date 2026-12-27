---
name: feedback-packages
description: What the owner wants from packages, the installer, nightlies and releases, and the order of the work since 2026-12-27
metadata:
  type: feedback
---

- The repository is public since 2026-12-27. The owner knows that the address of their mail is in the commits and chose that.
- A nightly comes out with every push, as in the repositories of fthomys (the surname is Thomys). There is no v1.0.0 for now.
- GitHub builds all systems in one matrix, as in the repositories of fthomys. If one fails, there is no nightly, and that is what the owner wants (2026-12-27). It replaces the older wish that Windows
  must not wait.
- The names of the downloads say system and processor: `-windows-x86_64-setup.exe`.
- "Mach ein Release": suggest a version, show the text of the changelog, and only after the yes commit, push and tag. They do not want to know how it works.
- No Python in the package. The recompiler and everything that reads a disc become C, as in ReSettlered4. The package should be small.
- The installer has the style of the launcher but must not look like it. No opened season in it. Windows has a setup, macOS a disk image, Linux an AppImage.
- README: all four games, not only one. Old and new inside the game with a line that moves, from the middle. Not only title pictures.
- Order after that: small compiler, our own renderer on Windows, what can be done for Linux and macOS without such a computer, then all open issues.

**Why:** the owner said so on 2026-12-27, partly after seeing the first versions.
**How to apply:** `docs/packages.md`, `docs/setup.md` and the skill `release` describe what is there.
