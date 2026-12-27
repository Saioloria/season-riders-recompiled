# From The Found Expedition by fthomys, https://github.com/fthomys/the-found-expedition
# License: GPL-3.0-or-later. Changed for this project on 2026-12-27.
"""Print the notes of a release: its section of CHANGELOG.md, then how to install it.

    python tools/release_notes.py v1.0.0               as the CI publishes them
    python tools/release_notes.py --install            only how to install, for the nightly
    python tools/release_notes.py --check              whether CHANGELOG.md can be read

A version without a section is an error, so that the CI stops before it builds. Only a
pre-release, with a hyphen in its name such as v1.1.0-rc1, needs none.
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REPOSITORY = "https://github.com/Saioloria/season-riders-recompiled"
VERSION = re.compile(r"v\d+\.\d+\.\d+(-[0-9A-Za-z.]+)?")
HEADING = re.compile(r"^## (\S+) \((\d{4}-\d{2}-\d{2})\)$", re.MULTILINE)
OWN_LINE = re.compile(r"\s*([-*+] |\d+[.)] |#|\||>|<!--)")


def sections():
    text = (ROOT / "CHANGELOG.md").read_text(encoding="utf-8")
    headings = list(HEADING.finditer(text))
    others = [line for line in text.splitlines() if line.startswith("## ") and not HEADING.match(line)]
    if others:
        raise SystemExit(f'CHANGELOG.md: "{others[0]}" is not "## v1.2.3 (2026-12-31)"')
    ends = [heading.start() for heading in headings[1:]] + [len(text)]
    return {heading[1]: text[heading.end():end].strip() for heading, end in zip(headings, ends)}


def unwrap(text):
    lines, code = [], False
    for line in text.splitlines():
        fence = line.lstrip().startswith("```")
        goes_on = (lines and lines[-1].strip() and line.strip() and not code and not fence
                   and not OWN_LINE.match(line) and not re.match(r"\s*(#|\||<!--|```)", lines[-1]))
        if goes_on:
            lines[-1] += " " + line.strip()
        else:
            lines.append(line)
        code ^= fence
    return "\n".join(lines)


def absolute(text, version):
    return re.sub(r"\]\((?![a-z]+:|#)([^)]+)\)", rf"]({REPOSITORY}/blob/{version}/\1)", text)


def install_part(version):
    return absolute(unwrap((ROOT / "packaging" / "release-notes.md").read_text(encoding="utf-8")), version).strip()


def main():
    sys.stdout.reconfigure(encoding="utf-8", newline="\n")
    arguments = sys.argv[1:]
    known = sections()
    if arguments == ["--check"]:
        print(f"CHANGELOG.md: {len(known)} versions" + (f", the newest {next(iter(known))}" if known else ""))
        return
    if arguments == ["--install"]:
        print(install_part("main"))
        return
    if len(arguments) != 1 or not VERSION.fullmatch(arguments[0]):
        sys.exit(__doc__)
    version = arguments[0]
    changes = known.get(version)
    if not changes and "-" not in version:
        sys.exit(f'CHANGELOG.md has no section "## {version} (date)". It belongs into the commit before the tag.')
    print("## Changes\n")
    print(absolute(unwrap(changes), version) if changes else "A pre-release, not in the changelog yet.")
    print()
    print(install_part(version))


if __name__ == "__main__":
    main()
