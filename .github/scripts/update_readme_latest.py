#!/usr/bin/env python3
"""Set README's `**Latest:** vX.YYY` to the highest release tag in the repo.

Run by .github/workflows/readme-latest.yml on every published release (and by
hand); prints what changed. No-op when README already carries that version.
"""
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
README = os.path.join(ROOT, "README.md")
LINE = re.compile(r"(\*\*Latest:\*\* )v(\d+)\.(\d+)")


def latest_version():
    tags = subprocess.run(["git", "tag", "--list", "v*"], cwd=ROOT, capture_output=True,
                          text=True, check=True).stdout.split()
    best = None
    for t in tags:
        m = re.match(r"^v(\d+)\.(\d+)-[a-z0-9]+$", t)   # release tags: vX.YYY-<slug>
        if m:
            key = (int(m.group(1)), int(m.group(2)))
            best = key if best is None or key > best else best
    return f"v{best[0]}.{best[1]}" if best else None


def main():
    want = latest_version()
    if not want:
        print("[readme-latest] no release tags found — nothing to do")
        return 0
    s = open(README, encoding="utf-8").read()
    m = LINE.search(s)
    if not m:
        print("[readme-latest] ERROR README has no '**Latest:** vX.YYY' line")
        return 1
    have = f"v{m.group(2)}.{m.group(3)}"
    if have == want:
        print(f"[readme-latest] README already at {want}")
        return 0
    s2 = s[:m.start()] + f"{m.group(1)}{want}" + s[m.end():]
    open(README, "w", encoding="utf-8").write(s2)
    print(f"[readme-latest] {have} -> {want}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
