#!/usr/bin/env python3
"""The guide's own sharing check (docs/SHARING.md), for CI where there is no
game data (core/tools/dev/check_sharing.py needs data/<set>/*.bin; run it too on
the maintainer's machine, over the built site: `core/tools/dev/check_sharing.py build/guide-site`).

Under guide/docs:
1. only text and drawings we make: .md .svg .css .js (no screenshots, no
   other pictures: game pictures are linked from the media branch);
2. no long runs of hex digits (16 bytes or more written out), as
   check_sharing.py looks for, all reported here: CI cannot tell game bytes
   from ours, so the guide holds none;
3. no line shaped like a disassembly listing (an address, then a 32-bit word).

Prints a few lines; exit status 1 when anything is found.
Usage: tools/dev/check_guide.py   (from the project folder)
"""
import os, re, sys

ROOT = "guide/docs"
ALLOWED = {".md", ".svg", ".css", ".js"}
HEXRUN = re.compile(r"(?:[0-9A-Fa-f]{2}[ ,]?(?:0x)?){16,}")
LISTING = re.compile(r"^\s*(?:0x)?[0-9A-Fa-f]{5,8}:\s+[0-9A-Fa-f]{8}\b")


def main():
    bad = files = 0
    for top, _, names in os.walk(ROOT):
        for n in sorted(names):
            path = os.path.join(top, n)
            files += 1
            if os.path.splitext(n)[1].lower() not in ALLOWED:
                print(f"FOUND {path}: not a kind of file the guide holds")
                bad += 1
                continue
            for i, line in enumerate(open(path, encoding="utf-8"), 1):
                for m in HEXRUN.finditer(line):
                    digits = re.sub(r"0x|[ ,]", "", m.group())
                    if len(set(digits)) > 4:
                        print(f"FOUND {path}:{i}: a run of {len(digits) // 2} bytes in hex")
                        bad += 1
                if LISTING.match(line):
                    print(f"FOUND {path}:{i}: a line like a disassembly listing")
                    bad += 1
    print(f"guide: {files} files looked through, {bad} found")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
