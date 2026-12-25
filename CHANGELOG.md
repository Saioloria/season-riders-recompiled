# Changelog

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), the versions follow
[Semantic Versioning](https://semver.org/).

## [Unreleased]

### Added

- Project rules, roadmap, licence and issue templates
- `tools/unpack.py` unpacks and checks all four games, with both forms of the executable and all seven languages
- Empty 32-bit Windows program with build presets and tests
- `tools/lift.py` translates the whole Autumn executable to C, and the result compiles
- `tools/check_lift.py` compares translated functions with an emulated x86 CPU
- Makefile for all common steps
