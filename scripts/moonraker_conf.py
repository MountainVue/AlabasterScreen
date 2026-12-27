#!/usr/bin/env python3
"""Adds AlabasterScreen's update section to moonraker.conf, or removes it.

    moonraker_conf.py add <moonraker.conf> <repo path> <origin> <branch>
    moonraker_conf.py remove <moonraker.conf>

A section that is already there is left alone, except that its branch follows
the one that is checked out. The previous file is kept as a backup beside it.
Prints "changed" or "unchanged".
"""

import pathlib
import re
import shutil
import sys

NAME = "update_manager AlabasterScreen"
SECTION = f"""[{NAME}]
type: git_repo
path: {{path}}
origin: {{origin}}
primary_branch: {{branch}}
managed_services: AlabasterScreen
system_dependencies: scripts/system-dependencies.json
"""


def find(lines):
    """The section's first line, and the line after its last option."""
    header = re.compile(rf"^\[\s*{re.escape(NAME)}\s*\]")
    start = next((i for i, line in enumerate(lines) if header.match(line)), None)
    if start is None:
        return None
    end = start + 1
    while end < len(lines) and not lines[end].startswith("["):
        end += 1
    while end > start + 1 and (not lines[end - 1].strip() or lines[end - 1].startswith("#")):
        end -= 1
    return start, end


def add(text, path, origin, branch):
    lines = text.splitlines(keepends=True)
    found = find(lines)
    if found is None:
        if text and not text.endswith("\n"):
            text += "\n"
        return text + ("\n" if text.strip() else "") + SECTION.format(path=path, origin=origin, branch=branch)
    for i in range(*found):
        lines[i] = re.sub(r"^(primary_branch\s*[:=]\s*)[^\r\n]*", lambda m: m.group(1) + branch, lines[i])
    return "".join(lines)


def remove(text):
    lines = text.splitlines(keepends=True)
    found = find(lines)
    if found is None:
        return text
    start, end = found
    while start > 0 and not lines[start - 1].strip():
        start -= 1
    return "".join(lines[:start] + lines[end:])


def main():
    action, file = sys.argv[1], pathlib.Path(sys.argv[2])
    with file.open(encoding="utf-8", newline="") as stream:
        before = stream.read()
    after = add(before, *sys.argv[3:6]) if action == "add" else remove(before)
    if after == before:
        print("unchanged")
        return
    shutil.copy2(file, file.with_name(file.name + ".before-AlabasterScreen"))
    with file.open("w", encoding="utf-8", newline="") as stream:
        stream.write(after)
    print("changed")


if __name__ == "__main__":
    main()
