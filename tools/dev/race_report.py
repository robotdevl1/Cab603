#!/usr/bin/env python3
"""How a race was driven, from M3_RACE_LOG files (src/games/daytona/race_log.h):
frames on the wall, crashes, contacts, distance, and the cleanest stretches.
Our code (MIT).
usage: tools/dev/race_report.py RACE.txt... [--clean SECONDS] [--from FRAME]"""
import argparse
HZ = 125000 / 2173


def load(p):
    rows = []
    for l in open(p):
        w = l.split()
        if len(w) >= 22:
            rows.append([int(w[0]), *map(float, w[1:5]), int(w[5]), int(w[6]), float(w[7]), float(w[8]), int(w[9], 16), *map(int, w[10:16]), *map(float, w[16:20]), int(w[20]), int(w[22]) if len(w) > 22 else 0])
    return rows


def faults(rows):
    """Per frame: 'w' touching a wall, 'c' a crash or its clip, 'h' in contact with a car, '' clean."""
    out, dmg = [], None
    for r in rows:
        hit, d = r[11], r[12]
        k = 'c' if hit or r[9] & 0x18000000 else 'w' if r[20] else 'h' if dmg is not None and d > dmg and r[16] < 9 else ''
        out.append(k)
        dmg = d
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("files", nargs="+")
    ap.add_argument("--from", dest="first", type=int, default=3700)
    ap.add_argument("--clean", type=float, default=0, help="list fault-free stretches at least this long")
    a = ap.parse_args()
    for p in a.files:
        rows = [r for r in load(p) if r[0] >= a.first]
        if not rows:
            print(p, "no race"); continue
        k = faults(rows)
        runs = lambda c: sum(1 for i, x in enumerate(k) if x == c and (i == 0 or k[i - 1] != c))
        dist = sum(r[4] for r in rows)
        print(f"{p.split('/')[-2]:8s} {len(rows)} frames, {dist / len(rows) * 216:4.0f} km/h mean, places {rows[-1][21] - rows[0][21]:+3d}; wall {k.count('w'):4d} frames in {runs('w'):2d}, "
              f"crashes {runs('c'):2d} ({k.count('c')} frames), car contact {k.count('h'):3d} frames in {runs('h'):2d}, damage {rows[-1][12]}")
        if a.clean:
            start = 0
            for i in range(len(k) + 1):
                if i == len(k) or k[i]:
                    if i - start > a.clean * HZ:
                        print(f"    clean {rows[start][0]}-{rows[i - 1][0]} ({(i - start) / HZ:.1f} s)")
                    start = i + 1


if __name__ == "__main__":
    main()
