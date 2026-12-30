#!/usr/bin/env python3
"""Stage 11 (B) study: a Scud Race Plus course in Daytona USA 2's program
(developer tool; TECHNICAL 15). Reads the player's unpacked ROMs and writes
a test copy of Daytona 2's program ROM under out/ (never shared).

    tools/dev/scud_course.py selftest            # rebuild Daytona's own BEGINNER
                                                 # cell lists, compare with its ROM
    tools/dev/scud_course.py graft [--course 0] [--out out/graft] [--data data]
        # Daytona's directory entry 1 (BEGINNER) pointed at Scud's course
        # (0 BEGINNER DAY .. 4 SUPER BEGINNER), its tables placed in Daytona's
        # unused ROM and BEGINNER's own replaced tables (MEDIUM needs both);
        # out/graft/dayto2pe/ then works as a --data folder (both paths from
        # where it is run).

Both games keep a course as 14 table pointers (TECHNICAL 15). Most tables
are laid out alike and are copied; e5 / e7 (the road grid and its cell
lists) are rebuilt in Daytona's form: a header (offset, size, cells, cell
size, row shift, mask, cell shift), then per cell a count, the cell's
number and 8-byte entries (quad, the neighbour's edge per edge as nibbles,
the neighbour's entry per edge; F / FF none). The quads' attribute (+0x3C)
is Daytona's kind for Scud's per-quad kind (e6), KINDS below.
"""
import argparse, math, os, struct, sys

DATA = "data"   # --data: the unpacked sets (relative to where it is run, as --out)
BASE = 0xFF800000
# Scud's quad kind (e6) -> Daytona's attribute high byte, matched by where
# the quads lie (TECHNICAL 15): 1 road (with a cell), 8 the 0.5-wide kerb
# strips, 5 the outer 8-wide band and 6 the pit wall on BD / BN (Daytona's
# 0x95: walls in both games); 2 / 10 run-off Scud's cars drive on (0x92,
# Daytona's grass, slows a car; 0x8A does not; 0x95 had made them walls); 9 the pit-in bar across the pit
# lane's mouth (TECHNICAL 15 "Scud's pits"; driven over, the lane's own 0x8A)
KINDS = {1: 0x81, 8: 0x88, 5: 0x95, 2: 0x92, 6: 0x95, 9: 0x8A, 10: 0x92}
PIT_ZONES = 0xFFEC0638   # program RAM 0xC0638: per course (0x105FC4) a pointer to the pit-entry zone, four (x, z) corners; course 0's never reached
FREE = [(0xFFDAAF30, 0x550D0), (0xFFF3AF20, 0x650E0)]   # runs of 0xFF in dayto2pe's program ROM
# Daytona's pit (TECHNICAL 15 "Scud's pits"): program RAM tables, boot copies of ROM + 0xFFE00000, per
# course (0x105FC4) a pointer: the path (0x18-byte Hermite points), the boxes (12 bytes each, 8; the
# linked variant's list too), the exit paths, and a halfword: the lane's direction along z
PIT_PATHS, PIT_BOXES, PIT_BOXES_LINKED, PIT_SIDE = 0xFFEE1884, 0xFFEE18B4, 0xFFEE18C8, 0xFFEE1910
PIT_EXITS, PIT_EXITS_B = 0xFFEE1894, 0xFFEE18A4   # the exit path from the boxes, by the box's flag half (+8)
PIT_AUTO = 70.0   # units of AUTO DRIVE from 40 past the box (scud_graft.cpp's too)
# per course a list (by car +0xF56) of local paths into a box and out of it, in world axes about the box
# (x mirrored by the box's flag bit 0): BEGINNER's run +z with the boxes on +x
PIT_INTO, PIT_OUTOF = 0xFFEE18DC, 0xFFEE18EC
PE_BOXES_BEGINNER = 0xFFEE19F0
PE_RAM_ROM = 0xFFE00000
# Scud's (program RAM, ROM + 0xFFF10000): per course a pointer to eight box paths (16-byte points:
# x, z, speed, height; the stop the first of speed 0), and per course the exit line (x, mode)
SCUD_RAM_ROM, SCUD_PIT_PATHS, SCUD_PIT_EXIT = 0xFFF10000, 0x62DCC, 0x64FB4


def u32(c, a): return struct.unpack(">I", c[a - BASE:a - BASE + 4])[0]
def entry(c, dir_at, k): return [u32(c, dir_at + 0x40 * k + 4 * i) for i in range(14)]


def corners(c, q_at, q):
    o = q_at - BASE + q * 0x40
    v = struct.unpack(">8f", c[o:o + 32])
    return [(v[0], v[1]), (v[2], v[3]), (v[4], v[5]), (v[6], v[7])]


def daytona_lists(c, e5, e7):
    """{cell: [quad, ..]} and the raw lists of a Daytona course."""
    hdr = struct.unpack(">IfffffII", c[e7 - BASE:e7 - BASE + 32])
    hdr = (hdr[0], hdr[1], hdr[2], hdr[3], hdr[4], u32(c, e7 + 0x14), u32(c, e7 + 0x18), u32(c, e7 + 0x1C))
    n = (hdr[6] + 1) ** 2
    grid = struct.unpack(">%dH" % n, c[e5 - BASE:e5 - BASE + 2 * n])
    cells = {}
    for cell, v in enumerate(grid):
        if v:
            cnt = u32(c, e7 + v * 8)
            cells[cell] = [struct.unpack(">H", c[e7 + v * 8 + 8 + 8 * i - BASE:e7 + v * 8 + 10 + 8 * i - BASE])[0] for i in range(cnt)]
    return hdr, grid, cells


def scud_lists(c, e5, e7):
    """{cell: [quad, ..]} of a Scud course (128 x 128; lists of 4-byte entries)."""
    grid = struct.unpack(">16384H", c[e5 - BASE:e5 - BASE + 0x8000])
    cells = {}
    for cell, v in enumerate(grid):
        if v:
            a = e7 + 4 * v
            cnt = u32(c, a)
            cells[cell] = [u32(c, a + 4 + 4 * i) & 0xFFFF for i in range(cnt)]
    return cells


def overlap_area(poly, x0, z0, x1, z1):
    """Area of a convex quad clipped to the box [x0, x1) x [z0, z1) (doubles; scud_graft.cpp the same)."""
    for ax, edge, keep in ((0, x0, 1.0), (0, x1, -1.0), (1, z0, 1.0), (1, z1, -1.0)):
        out = []
        for i in range(len(poly)):
            a, b = poly[i - 1], poly[i]
            ia, ib = (a[ax] - edge) * keep >= 0, (b[ax] - edge) * keep >= 0
            if ia != ib:
                t = (edge - a[ax]) / (b[ax] - a[ax])
                out.append((a[0] + t * (b[0] - a[0]), a[1] + t * (b[1] - a[1])))
            if ib: out.append(b)
        poly = out
        if not poly: return 0.0
    s = 0.0
    for i in range(len(poly)):
        s += poly[i - 1][0] * poly[i][1] - poly[i][0] * poly[i - 1][1]
    return abs(s) / 2


def complete_cells(cells, corner_of, nq):
    """Scud's cell lists miss quads that reach into a cell (by up to ~5 square
    units; its cell rule truncates before the offset): Daytona's walk then finds
    no road there and the wheel drops (EXPERT's AI cars stuck, TECHNICAL 15).
    Every quad overlapping a cell of Daytona's grid (16 units from -1024) is
    added after Scud's own entries, by quad number."""
    for q in range(nq):
        c = corner_of(q)
        xs, zs = [p[0] for p in c], [p[1] for p in c]
        for cz in range(max(0, int(min(zs) + 1024) >> 4), min(127, int(max(zs) + 1024) >> 4) + 1):
            for cx in range(max(0, int(min(xs) + 1024) >> 4), min(127, int(max(xs) + 1024) >> 4) + 1):
                cell = cx + (cz << 7)
                if q in cells.get(cell, ()): continue
                if overlap_area(c, cx * 16.0 - 1024, cz * 16.0 - 1024, cx * 16.0 - 1008, cz * 16.0 - 1008) > 1e-6:
                    cells.setdefault(cell, []).append(q)
    return cells


def build(cells, corner_of, side, shift):
    """Daytona's e5 (side x side halfwords) and e7 (header + lists)."""
    half = side * 8.0
    out = bytearray(struct.pack(">Iffff", 0, half, 2 * half, float(side), 16.0) + struct.pack(">III", shift, side - 1, 4))
    grid = [0] * (side * side)
    for cell in sorted(cells):
        qs = cells[cell]
        grid[cell] = len(out) // 8
        out += struct.pack(">II", len(qs), cell)
        cs = [corner_of(q) for q in qs]
        for a, ca in enumerate(cs):
            nib, link = [], []
            for k in range(4):
                p0, p1 = ca[k], ca[(k + 1) % 4]
                hit = None
                if p0 != p1:
                    for b, cb in enumerate(cs):
                        if b == a: continue
                        for j in range(4):
                            if cb[j] == p1 and cb[(j + 1) % 4] == p0: hit = (b, j); break
                        if hit: break
                nib.append(hit[1] if hit else 0xF)
                link.append(hit[0] if hit else 0xFF)
            out += struct.pack(">HBB4B", qs[a], nib[0] << 4 | nib[1], nib[2] << 4 | nib[3], *link)
        if len(grid) and grid[cell] > 0xFFFF: sys.exit("lists too long for halfword indexes")
    return struct.pack(">%dH" % len(grid), *grid), bytes(out)


def selftest():
    d = open(os.path.join(DATA, "dayto2pe/crom.bin"), "rb").read()
    e = entry(d, BASE, 1)
    hdr, grid, cells = daytona_lists(d, e[5], e[7])
    print("header", hdr, "cells with lists", len(cells))
    g, l = build(cells, lambda q: corners(d, e[8], q), 64, 6)
    rom_g = d[e[5] - BASE:e[5] - BASE + len(g)]
    rom_l = d[e[7] - BASE:e[7] - BASE + len(l)]
    print("grid same:", g == rom_g, " lists same:", l == rom_l, "(%d bytes)" % len(l))
    if l != rom_l:
        i = next(i for i in range(len(l)) if l[i] != rom_l[i])
        print("first difference at +0x%x: ours %s rom %s" % (i, l[i & ~7:(i & ~7) + 16].hex(), rom_l[i & ~7:(i & ~7) + 16].hex()))


def sq(v): return v * v
def fbits(v): return struct.unpack(">f", struct.pack(">f", v))[0]   # a double rounded to a float, as stored


AI_TARGET = (1.0, 1.12, 1.0, 1.0, 1.0)   # the lines' target speeds times this, by course (scud_graft.cpp AI_PACE)
AI_LAT, AI_COAST = 0.0, 0.0026   # as scud_graft.cpp fit_ai_speeds: off (0) by default (TECHNICAL 15 "AI cars at EXPERT's last corner")
def fit_ai_speeds(b, at, n, lat=AI_LAT, coast=AI_COAST):
    """the AI's target speeds (a point's 4th float) at most sqrt(lat / curvature), then lowered
    ahead of a slower point by coast a unit; only lowered; the line loops"""
    if n < 5: return
    rd = lambda o: struct.unpack(">f", bytes(b[o:o + 4]))[0]
    x = [rd(at + i * 0x1C) for i in range(n)]
    z = [rd(at + i * 0x1C + 8) for i in range(n)]
    v = [rd(at + i * 0x1C + 12) for i in range(n)]
    nv = list(v)
    for i in range(n):
        a, c = (i + n - 2) % n, (i + 2) % n
        ux, uz, wx, wz = x[i] - x[a], z[i] - z[a], x[c] - x[i], z[c] - z[i]
        cross = abs(ux * wz - uz * wx)
        l = math.sqrt(ux * ux + uz * uz) * math.sqrt(wx * wx + wz * wz) * math.sqrt((x[c] - x[a]) * (x[c] - x[a]) + (z[c] - z[a]) * (z[c] - z[a]))
        if l <= 0 or cross <= 0: continue
        cap = math.sqrt(lat / (2 * cross / l))
        if nv[i] > cap: nv[i] = cap
    for _ in range(2):
        for i in range(n - 1, -1, -1):
            j = (i + 1) % n
            lim = nv[j] + coast * math.sqrt((x[j] - x[i]) * (x[j] - x[i]) + (z[j] - z[i]) * (z[j] - z[i]))
            if nv[i] > lim: nv[i] = lim
    for i in range(n):
        if nv[i] < v[i]: b[at + i * 0x1C + 12:at + i * 0x1C + 16] = struct.pack(">f", nv[i])

def hull(pts):
    """Convex hull of (x, z) points, counter-clockwise in (x, z), collinear points dropped (monotone chain)."""
    pts = sorted(set(pts))
    if len(pts) < 3:
        return pts
    cross = lambda o, a, b: (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    lo, hi = [], []
    for p in pts:
        while len(lo) >= 2 and cross(lo[-2], lo[-1], p) <= 0:
            lo.pop()
        lo.append(p)
    for p in reversed(pts):
        while len(hi) >= 2 and cross(hi[-2], hi[-1], p) <= 0:
            hi.pop()
        hi.append(p)
    return lo[:-1] + hi[:-1]


def in_quad(c, x, z):
    """(x, z) inside a convex quad (corners in order; a triangle's repeated corner skipped)."""
    pos = neg = False
    for k in range(4):
        (ax, az), (bx, bz) = c[k], c[(k + 1) & 3]
        if ax == bx and az == bz:
            continue
        v = (bx - ax) * (z - az) - (bz - az) * (x - ax)
        pos |= v > 0
        neg |= v < 0
    return not (pos and neg)


def hermite(pts):
    """Daytona's path points (x, z, tangent, length to the next, last flag): the tangent the chord
    across each point, as long as the shorter segment beside it"""
    seg = [math.sqrt(sq(pts[i + 1][0] - pts[i][0]) + sq(pts[i + 1][1] - pts[i][1])) for i in range(len(pts) - 1)]
    path = b""
    for i, (x, z) in enumerate(pts):
        a, c = pts[max(i - 1, 0)], pts[min(i + 1, len(pts) - 1)]
        tx, tz = c[0] - a[0], c[1] - a[1]
        tl = math.sqrt(tx * tx + tz * tz)
        m = min(seg[max(i - 1, 0)], seg[min(i, len(seg) - 1)])
        last = i == len(pts) - 1
        path += struct.pack(">fffffI", x, z, tx / tl * m, tz / tl * m, 0.0 if last else seg[i], 0xFFFF0000 if last else 0)
    return path


LANE_HALF = 10   # a pit lane's floor: quads this near its middle (scud_graft.cpp's too)
def pit_tables(s, se, course, nq):
    """Daytona's pit for Scud's course: (zone, path, boxes, side) as bytes, or None (no pit in Scud).
    The same work as scud_graft.cpp's pit_tables (byte-equal)."""
    sram = lambda a: u32(s, SCUD_RAM_ROM + a)
    sramf = lambda a: struct.unpack(">f", struct.pack(">I", sram(a)))[0]
    ex, mode = sramf(SCUD_PIT_EXIT + 8 * course), sram(SCUD_PIT_EXIT + 8 * course + 4)
    if mode > 1:
        return None
    kinds = s[se[6] - BASE:se[6] - BASE + nq]
    quads = [corners(s, se[8], i) for i in range(nq)]
    # the entry: the kind 9 bar's outline (Scud's pit-in: a wheel on it), counter-clockwise in (x, z) as Daytona's BEGINNER zone
    bar = hull([p for i in range(nq) if kinds[i] == 9 for p in quads[i]])
    if len(bar) != 4:
        return None
    # grown 1.5 units out from its middle: Scud tests a wheel on the bar, Daytona the car's centre
    mx, mz = sum(p[0] for p in bar) / 4, sum(p[1] for p in bar) / 4
    grow = []
    for x, z in bar:
        gl = math.sqrt(sq(x - mx) + sq(z - mz))
        grow.append((x + (x - mx) / gl * 1.5, z + (z - mz) / gl * 1.5))
    zone = b"".join(struct.pack(">ff", x, z) for x, z in grow)
    # Scud's eight box paths: the stops are the boxes; box 7's points at full speed the lane
    table = sram(SCUD_PIT_PATHS + 4 * course)
    boxes, lane = [], []
    for b in range(8):
        p = sram(table + 4 * b)
        for i in range(32):
            x, z, v = sramf(p + 16 * i), sramf(p + 16 * i + 4), sramf(p + 16 * i + 8)
            if b == 7 and v >= 150 and (not lane or lane[-1] != (x, z)):
                lane.append((x, z))
            if v == 0:
                boxes.append((x, z))
                break
        else:
            return None
    if len(lane) < 2:
        return None
    # on along the lane (its kind 10 ground) from past the last box: each step 8 units on, moved
    # toward the lane's middle (sampled every 0.5 units out to 24 each side) by at most 2 units, the
    # direction halfway to the new one; a point kept every other step. It ends past Scud's exit line
    # once the way to the AI line ahead is open ground (no wall: kinds 5 and 9 are walls here), or
    # where the lane does
    on_lane = [i for i in range(nq) if kinds[i] == 10]
    ground = [i for i in range(nq) if kinds[i] not in (5, 9)]
    bbox = [(min(p[0] for p in q), max(p[0] for p in q), min(p[1] for p in q), max(p[1] for p in q)) for q in quads]
    def inside(which, x, z):
        for i in which:
            b = bbox[i]
            if b[0] <= x <= b[1] and b[2] <= z <= b[3] and in_quad(quads[i], x, z):
                return True
        return False
    lp, ln = u32(s, se[1]), u32(s, se[1] + 4)
    ai = [struct.unpack(">fff", s[lp + 0x1C * k - BASE:lp + 0x1C * k + 12 - BASE]) for k in range(ln)]
    def nearest(x, z):
        return min(range(ln), key=lambda k: sq(ai[k][0] - x) + sq(ai[k][2] - z))
    def on(k, x, z, d):    # the AI line's first point from k on at least d units from (x, z)
        for j in range(ln):
            if sq(ai[(k + j) % ln][0] - x) + sq(ai[(k + j) % ln][2] - z) >= d * d:
                return (k + j) % ln
        return k
    def join(x, z):        # where the car joins the AI line: 40 units on from its nearest point
        n = nearest(x, z)
        return on(n, ai[n][0], ai[n][2], 40.0)
    def target(x, z):
        k = join(x, z)
        return ai[k][0], ai[k][2]
    def clear(x, z, tx, tz):
        n = int(math.sqrt(sq(tx - x) + sq(tz - z))) + 1
        return all(inside(ground, x + (tx - x) * j / n, z + (tz - z) * j / n) for j in range(n + 1))
    (ax, az), (bx, bz) = lane[-2], lane[-1]
    dl = math.sqrt(sq(bx - ax) + sq(bz - az))
    dx, dz = (bx - ax) / dl, (bz - az) / dl
    # past the last box: as far along the lane as box 7 is, then 16 more
    lx, lz = boxes[7]
    t7 = (lx - bx) * dx + (lz - bz) * dz
    px, pz = bx + dx * (t7 + 16), bz + dz * (t7 + 16)
    ox, oz, odx, odz = px, pz, dx, dz   # the walk's start and the lane's direction there
    walk = [(px, pz)]
    out = lambda x: x < ex if mode == 1 else x > ex
    for step in range(120):
        if out(px) and clear(px, pz, *target(px, pz)):
            break
        qx, qz = px + dx * 8, pz + dz * 8
        nx, nz = -dz, dx
        l = r = 0.0
        while l < 24 and inside(on_lane, qx + nx * (l + 0.5), qz + nz * (l + 0.5)):
            l += 0.5
        while r < 24 and inside(on_lane, qx - nx * (r + 0.5), qz - nz * (r + 0.5)):
            r += 0.5
        if l == 0 and r == 0 and not inside(on_lane, qx, qz):
            break                      # the lane has ended: on to the line
        sh = max(-2.0, min(2.0, (l - r) / 2))
        cx, cz = qx + nx * sh, qz + nz * sh
        cl = math.sqrt(sq(cx - px) + sq(cz - pz))
        ux, uz = dx + (cx - px) / cl, dz + (cz - pz) / cl
        ul = math.sqrt(ux * ux + uz * uz)
        dx, dz = ux / ul, uz / ul
        px, pz = cx, cz
        if step % 2 == 1:
            walk.append((px, pz))
    if walk[-1] != (px, pz):
        walk.append((px, pz))
    # the end on the AI line: the join, then 40 and 80 units further (Daytona hands the car back as its
    # last segment starts: so on the road, along it)
    k = join(px, pz)
    k2 = on(k, ai[k][0], ai[k][2], 40.0)
    k3 = on(k2, ai[k2][0], ai[k2][2], 40.0)
    pts = lane + walk + [(ai[k][0], ai[k][2]), (ai[k2][0], ai[k2][2]), (ai[k3][0], ai[k3][2])]
    pts = [(fbits(x), fbits(z)) for x, z in pts]
    # the lane itself: kind 10 lies all round the course, most of it run-off. Its quads whose middle is
    # near the line from the bar along the lane to the join
    mid = [(mx, mz)] + pts[:-2]
    floor = set()
    for i in on_lane:
        x, z = sum(p[0] for p in quads[i]) / 4, sum(p[1] for p in quads[i]) / 4
        for (ax, az), (bx, bz) in zip(mid, mid[1:]):
            dx, dz = bx - ax, bz - az
            l2 = sq(dx) + sq(dz)
            t = min(max(((x - ax) * dx + (z - az) * dz) / l2, 0.0), 1.0) if l2 > 0 else 0.0
            if sq(x - (ax + dx * t)) + sq(z - (az + dz * t)) <= LANE_HALF * LANE_HALF:
                floor.add(i)
                break
    path = hermite(pts)
    # the boxes, with BEGINNER's own boxes' flag words; the lane's direction along z (0x88E88 makes it
    # (0, +-30); Daytona's local paths into and out of a box turn with it): BEGINNER's +1 runs +z
    flags = [u32(s_pe[0], PE_BOXES_BEGINNER + 12 * b + 8) for b in range(8)]
    bx_ = b"".join(struct.pack(">ffI", x, z, flags[b]) for b, (x, z) in enumerate(boxes))
    # the exit paths, one per box (the program points Daytona's at the box of the car leaving one): from
    # 40 units past the box along the lane, PIT_AUTO units on along the walk, then a last segment of 16
    # straight on; Daytona drives the car (AUTO DRIVE) to the last segment's start and hands it back
    # there, at speed (scud_graft.cpp's comments). No segment longer than 16.
    exits = []
    for k in range(8):
        t = (boxes[k][0] - ox) * odx + (boxes[k][1] - oz) * odz + 40
        line = [(ox + odx * t, oz + odz * t)]
        if t < 0:
            line.append(walk[0])
        line += walk[1:]
        q = [line[0]]
        left, ux, uz = PIT_AUTO, odx, odz
        broke = False
        for i in range(1, len(line)):
            sx, sz = line[i][0] - q[-1][0], line[i][1] - q[-1][1]
            sl = math.sqrt(sx * sx + sz * sz)
            if sl <= 0:
                continue
            ux, uz = sx / sl, sz / sl
            if sl >= left:
                broke = True
                break
            left -= sl
            q.append(line[i])
        if not broke:
            left = 0               # the walk ends first: the hand-back there
        end = (q[-1][0] + ux * left, q[-1][1] + uz * left)
        if left > 0:
            q.append(end)
        q.append((end[0] + ux * 16, end[1] + uz * 16))
        fine = [q[0]]
        for j in range(1, len(q)):
            sx, sz = q[j][0] - q[j - 1][0], q[j][1] - q[j - 1][1]
            n = int(math.ceil(math.sqrt(sx * sx + sz * sz) / 16 - 1e-9))
            for m in range(1, n):
                fine.append((q[j - 1][0] + sx * m / n, q[j - 1][1] + sz * m / n))
            fine.append(q[j])
        exits.append(hermite([(fbits(x), fbits(z)) for x, z in fine]))
    side = 1 if boxes[7][1] > boxes[0][1] else -1
    # Daytona's local paths into and out of a box (BEGINNER's three of each) turned to the lane: z by
    # its direction, x by that and by which side of it the boxes are (BEGINNER's: right of +z, as
    # Daytona's -z course has them turned round)
    # narrowed by the room beside the boxes across the lane (its wider side, up to 13 units, to a wall
    # or no ground) / 13: BEGINNER's moves swing the car up to 6.6 units across (BN's lane: 0.5)
    room = 13.0
    for bx0, bz0 in boxes:
        best = 0.0
        for sd in (-1.0, 1.0):
            r = 0.0
            while r < 13 and inside(ground, bx0 - odz * sd * (r + 0.5), bz0 + odx * sd * (r + 0.5)):
                r += 0.5
            best = max(best, r)
        room = min(room, best)
    sz = float(side)
    sx = (sz if -side * (boxes[0][0] - lane[-1][0]) < 0 else -sz) * room / 13
    local = []
    for tab in (PIT_INTO, PIT_OUTOF):
        lst = PE_RAM_ROM + u32(s_pe[0], tab + 4)
        paths = []
        for k in range(3):
            p = PE_RAM_ROM + u32(s_pe[0], lst + 4 * k)
            pts = b""
            for i in range(16):
                x, z, tx, tz, ln_, fl = struct.unpack(">fffffI", s_pe[0][p + 24 * i - BASE:p + 24 * i + 24 - BASE])
                pts += struct.pack(">fffffI", x * sx, z * sz, tx * sx, tz * sz, ln_, fl)
                if fl >> 31:
                    break
            paths.append(pts)
        local.append(paths)
    return zone, path, bx_, struct.pack(">h", side), exits, local, floor


s_pe = [None]   # PE's ROM, for BEGINNER's box flags


def graft(course, out, flat=False, keep=(), pit=False, keep_sections=False, keep_lists=False):
    d = bytearray(open(os.path.join(DATA, "dayto2pe/crom.bin"), "rb").read())
    s = open(os.path.join(DATA, "scudplus/crom.bin"), "rb").read()
    sdir = 0xFFA00000
    se = entry(s, sdir, course)
    starts = sorted({a for k in range(5) for a in entry(s, sdir, k)} | {0xFFC2BBA0, 0xFFD00000})
    size = lambda a: next(b for b in starts if b > a) - a
    nq = (se[9] - se[8]) // 0x40
    dn = u32(d, u32(d, 0xFF800040 + 40))   # Daytona BEGINNER's section count (e10), read before its tables are reused
    free = [list(f) for f in FREE]
    # BEGINNER's own tables are replaced: their room is free too (MEDIUM needs it)
    dstarts = sorted({a for k in range(4) for a in entry(d, BASE, k)})
    de = entry(d, BASE, 1)
    for a in sorted({de[i] for i in range(14) if i not in keep}):
        n = next(b for b in dstarts if b > a) - a
        if len(free) > len(FREE) and free[-1][0] + free[-1][1] == a:
            free[-1][1] += n
        else:
            free.append([a, n])

    def place(blob):
        n = (len(blob) + 15) & ~15
        for f in sorted(free, key=lambda f: f[1]):   # best fit
            if f[1] >= n + ((f[0] + 15) & ~15) - f[0]:
                at = (f[0] + 15) & ~15
                d[at - BASE:at - BASE + len(blob)] = blob
                f[1] -= n + (at - f[0]); f[0] = at + n
                return at
        sys.exit("no room for a table of 0x%x bytes" % len(blob))

    blob = lambda a, n: bytes(s[a - BASE:a - BASE + n])
    new = [0] * 14
    for i in (0, 2, 4, 9, 10, 11, 12):
        n = nq * 0x30 if i == 9 else size(se[i])
        if n > 0x40000:        # the last course's last tables: no next address (e12 sits before e13's eight pointers and tables)
            n = size(se[13]) - 0x20 if i == 12 else 0x8000
        t = bytearray(blob(se[i], n))
        if flat and i == 9:    # normals straight up
            for j in range(nq * 12):
                t[4 * j:4 * j + 4] = struct.pack(">f", 1.0 if j % 3 == 1 else 0.0)
        sn = u32(s, se[10])    # Scud's section count
        if i == 11 and not keep_sections and sn > dn:
            # e11: a row per segment, a bit per camera section that sees a car there (0x54B9C), rows
            # (count // 32 + 1) words wide; with e10's sections scaled, the rows made again at Daytona's
            # width, a bit set where any Scud section scaled onto it had one (TECHNICAL 15)
            sw, dw = (sn >> 5) + 1, (dn >> 5) + 1
            rows = len(t) // (4 * sw)
            r = bytearray(rows * dw * 4)
            for row in range(rows):
                for v in range(sn):
                    if t[4 * (row * sw + (v >> 5)) + 3 - ((v & 31) >> 3)] >> (v & 7) & 1:
                        nv = v * dn // sn
                        r[4 * (row * dw + (nv >> 5)) + 3 - ((nv & 31) >> 3)] |= 1 << (nv & 7)
            t = r
        if i == 10 and not keep_sections:   # e10: a section per quad, after the section count; Daytona's
            # per-section tables (scenery lists, 0x105F88) hold its count only (dn)
            sn = struct.unpack(">I", t[:4])[0]
            if sn > dn:
                for j in range(4, len(t) - 1, 2):
                    v = struct.unpack(">H", t[j:j + 2])[0]
                    if v != 0xFFFF:
                        t[j:j + 2] = struct.pack(">H", v * dn // sn)
                t[:4] = struct.pack(">I", dn)
        new[i] = place(bytes(t))
    new[3] = place(blob(se[3], 4))
    # e1: Scud's four AI lines (pointer, count) used twice for Daytona's eight
    pairs = [(u32(s, se[1] + 8 * i), u32(s, se[1] + 8 * i + 4)) for i in range(4)]
    stride = pairs[1][0] - pairs[0][0]
    ptsb = bytearray(blob(pairs[0][0], stride * 4))
    if flat:
        for j in range(len(ptsb) // 0x1C):
            ptsb[j * 0x1C + 4:j * 0x1C + 8] = bytes(4)
    lat = float(os.environ.get("M3_AI_LAT") or AI_LAT)   # (tuning: as the program's debug variable; 0 keeps Scud's)
    if lat > 0:
        for p, n in pairs:
            fit_ai_speeds(ptsb, p - pairs[0][0], n, lat, float(os.environ.get("M3_AI_COAST") or AI_COAST))
    scale = float(os.environ.get("M3_AI_SCALE") or AI_TARGET[course])   # as scud_graft.cpp AI_PACE's target
    if scale != 1.0:
        for p, n in pairs:
            for j in range(n):
                o = p - pairs[0][0] + j * 0x1C + 12
                ptsb[o:o + 4] = struct.pack(">f", struct.unpack(">f", bytes(ptsb[o:o + 4]))[0] * scale)
    pts = place(bytes(ptsb))
    new[1] = place(b"".join(struct.pack(">II", pts + (p - pairs[0][0]), n) for p, n in pairs * 2))
    # e13: eight pointers to tables right after them
    e13 = bytearray(blob(se[13], size(se[13])))
    e13_at = place(bytes(e13))
    for i in range(8):
        p = u32(s, se[13] + 4 * i)
        e13[4 * i:4 * i + 4] = struct.pack(">I", e13_at + p - se[13])
    d[e13_at - BASE:e13_at - BASE + len(e13)] = e13
    new[13] = e13_at
    # the pit (TECHNICAL 15 "Scud's pits"): Daytona's own, on Scud's lane and boxes; none where Scud has none
    s_pe[0] = d
    pit_t = None if pit else pit_tables(s, se, course, nq)
    lane_floor = pit_t[6] if pit_t else ()
    # e8: the quads, Daytona's attribute from Scud's kind; the pit lane's floor does not slow a car
    kinds = s[se[6] - BASE:se[6] - BASE + nq]
    q = bytearray(blob(se[8], nq * 0x40))
    for i in range(nq):
        # low byte 0x04, | 1 on a triangle (corner 3 = corner 2): Daytona's walk 0x34FF4 skips
        # the third edge's test only then; without it the lookup fails there (TECHNICAL 15)
        tri = q[i * 0x40 + 16:i * 0x40 + 24] == q[i * 0x40 + 24:i * 0x40 + 32]
        q[i * 0x40 + 0x3C:i * 0x40 + 0x3E] = struct.pack(">BB", 0x8A if i in lane_floor else KINDS.get(kinds[i], 0x95), 0x05 if tri else 0x04)
    # a wall's faces, as Daytona marks them: bit 0x10 << k of the low byte set when edge k (corner k to
    # k + 1) borders no polygon that is not a wall; the body's wall test (0x33504) takes a wall
    # triangle's face from them (TECHNICAL 15, bug 11)
    corner = lambda i, k: bytes(q[i * 0x40 + 8 * (k % 4):i * 0x40 + 8 * (k % 4) + 8])
    edge = lambda i, k: frozenset((corner(i, k), corner(i, k + 1)))
    open_edges = {edge(i, k) for i in range(nq) if q[i * 0x40 + 0x3C] != 0x95 for k in range(4) if corner(i, k) != corner(i, k + 1)}
    for i in range(nq):
        if q[i * 0x40 + 0x3C] == 0x95:
            for k in range(4):
                if corner(i, k) == corner(i, k + 1) or edge(i, k) not in open_edges: q[i * 0x40 + 0x3D] |= 0x10 << k
    if flat:   # test: heights and centre y 0
        for i in range(nq):
            q[i * 0x40 + 0x20:i * 0x40 + 0x30] = bytes(16)
            q[i * 0x40 + 0x34:i * 0x40 + 0x38] = bytes(4)
    new[8] = place(bytes(q))
    # e5 / e7 in Daytona's form, 128 x 128
    cells = scud_lists(s, se[5], se[7])
    if not keep_lists:
        complete_cells(cells, lambda n: corners(s, se[8], n), nq)
    if os.environ.get("SCUD_UPPER_FIRST"):   # experiment: each cell's quads highest first
        cy = lambda n: struct.unpack(">f", s[se[8] - BASE + n * 0x40 + 0x34:se[8] - BASE + n * 0x40 + 0x38])[0]
        cells = {k: sorted(v, key=lambda n: -cy(n)) for k, v in cells.items()}
    g, l = build(cells, lambda n: corners(s, se[8], n), 128, 7)
    new[5] = place(g)
    new[7] = place(l)
    new[6] = new[7]            # Daytona's e6 is empty (== e7)
    # the time (TECHNICAL 15 "Checkpoints and time"): Scud's start and checkpoint time by difficulty
    # (its record at program RAM 0x40D0C + 0x80 course, ROM +0x710000) and its checkpoints, in
    # BEGINNER's record (PE program RAM 0xDA19C, ROM 0xFFEDA19C): +8 the pairs, +0xC the checkpoints
    sram = lambda a: u32(s, 0xFFF10000 + a)
    srec = 0x40D0C + 0x80 * course
    row, cp = sram(sram(srec + 8)), sram(srec + 12)
    count = sram(cp)
    pairs = b""
    for j in range(4):
        lst = sram(row + 4 * j)
        start, ext = sram(lst), sram(lst + 4)
        pairs += struct.pack(">II", start, ext * count + (start - ext + 7) // 8)
    rec = struct.pack(">II", place(pairs), place(b"".join(struct.pack(">I", sram(cp + 4 * k)) for k in range(count))))
    # the pit's tables
    pit_at = [place(b) for b in pit_t[:3]] if pit_t else None
    if pit_t:                  # the eight exit paths; box 0's in the tables
        pit_at.append([place(b) for b in pit_t[4]][0])
    if pit_t:                  # the local paths, each once, then each list of three pointers
        for paths in pit_t[5]:
            done = {}
            for pb in paths:
                if pb not in done:
                    done[pb] = place(pb)
            pit_at.append(place(b"".join(struct.pack(">I", done[pb]) for pb in paths)))
    for i in keep:             # test: Daytona's own table in that slot
        new[i] = u32(d, 0xFF800040 + 4 * i)
    o = PIT_ZONES - BASE
    if pit_at:                 # BEGINNER's pit pointers to Scud's
        d[o + 4:o + 8] = struct.pack(">I", pit_at[0])
        for tab, at in ((PIT_PATHS, pit_at[1]), (PIT_BOXES, pit_at[2]), (PIT_BOXES_LINKED, pit_at[2]),
                        (PIT_EXITS, pit_at[3]), (PIT_EXITS_B, pit_at[3]), (PIT_INTO, pit_at[4]), (PIT_OUTOF, pit_at[5])):
            d[tab + 4 - BASE:tab + 8 - BASE] = struct.pack(">I", at)
        d[PIT_SIDE + 2 - BASE:PIT_SIDE + 4 - BASE] = pit_t[3]
    elif not pit:              # no pit: BEGINNER's pit-entry zone (x -140..-118, z -62..-52) would send the car in
        d[o + 4:o + 8] = d[o:o + 4]
    for i, a in enumerate(new):
        d[0x40 + 4 * i:0x44 + 4 * i] = struct.pack(">I", a)
    d[0xFFEDA19C + 8 - BASE:0xFFEDA19C + 16 - BASE] = rec
    folder = os.path.join(out, "dayto2pe")
    os.makedirs(folder, exist_ok=True)
    src = os.path.abspath(os.path.join(DATA, "dayto2pe"))
    for f in os.listdir(src):
        if f != "crom.bin" and not os.path.exists(os.path.join(folder, f)):
            os.symlink(os.path.join(src, f), os.path.join(folder, f))
    open(os.path.join(folder, "crom.bin"), "wb").write(d)
    print("course %d: %d quads, %d cells with lists, lists 0x%x bytes; free left %s" %
          (course, nq, len(cells), len(l), [hex(f[1]) for f in free]))
    print("directory entry 1:", " ".join("%08x" % a for a in new))


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("what", choices=["selftest", "graft"])
    ap.add_argument("--course", type=int, default=0)
    ap.add_argument("--out", default="out/graft")
    ap.add_argument("--data", default="data", help="the unpacked sets (dayto2pe, scudplus)")
    ap.add_argument("--flat", action="store_true", help="test: heights, AI y and normals flat (e12 kept); stalls at the start (TECHNICAL 15)")
    ap.add_argument("--keep", default="", help="test: slots that keep Daytona's own table, e.g. 2,3,4")
    ap.add_argument("--pit", action="store_true", help="test: keep BEGINNER's pit-entry zone (TECHNICAL 15)")
    ap.add_argument("--sections", action="store_true", help="test: keep Scud's section numbers (e10), past Daytona's count (TECHNICAL 15)")
    ap.add_argument("--lists", action="store_true", help="test: keep Scud's cell lists as they are (quads missing from cells they reach into; TECHNICAL 15)")
    ap.add_argument("--kinds", default="", help="test: Scud kind = Daytona attribute high byte, e.g. 8=0x81,5=0x81 (over KINDS)")
    a = ap.parse_args()
    DATA = a.data
    for kv in filter(None, a.kinds.split(",")):
        k, v = kv.split("=")
        KINDS[int(k, 0)] = int(v, 0)
    selftest() if a.what == "selftest" else graft(a.course, a.out, a.flat, [int(k) for k in filter(None, a.keep.split(","))], a.pit, a.sections, a.lists)
