# Credits

Everything from other projects gets a row here in the same commit.

| Project | Commit or version | Licence | Files |
|---|---|---|---|
| [pcrecomp](https://github.com/sp00nznet/pcrecomp), copyright (c) 2026 sp00nz | `c5ef9775e773f1d6f1c198b97770a3e5230dfa51` | MIT | submodule `pcrecomp/`, changed at build time by `patches/pcrecomp/` |
| [SDL](https://github.com/libsdl-org/SDL) | 3.4.22 | Zlib | downloaded by CMake, linked into the program |
| [Capstone](https://www.capstone-engine.org/) | 5.0.9 | BSD-3-Clause | Python package, not in the repository |
| [pefile](https://github.com/erocarrera/pefile) | 2024.8.26 | MIT | Python package, not in the repository |
| [Unicorn](https://www.unicorn-engine.org/) | 2.1.4 | GPL-2.0 | Python package for tests only, never shipped |

## Models for this project

- [pcrecomp](https://github.com/sp00nznet/pcrecomp): the translator this project starts from
- [The Found Expedition](https://github.com/fthomys/the-found-expedition): structure of the repository, how libraries are
  downloaded and patched, and the launcher
- [ReSettlered4](https://github.com/fthomys/ReSettlered4): recompiler and Windows layer in C
