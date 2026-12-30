# 12b. The graft: Scud courses in Daytona

## What you will learn

- How Daytona USA 2 keeps a course: **14 tables** reached through one
  **directory entry**: the road as quads on a grid, the AI lines, the
  segments, the sections.
- That Scud Race Plus keeps its courses **the same way**: one engine's two
  formats, so a Scud course can be handed to Daytona's program.
- What the **graft** changes on the way: the road grid made bigger, the
  cell lists rebuilt with neighbour links, the surface kinds renamed, the
  section numbers squeezed, Daytona's pit zone moved out of the way.
- How a study tool (`scud_course.py`) became code in the program
  (`scud_graft`), byte for byte the same, put in and taken out while the
  game runs.

It builds on [2a](../2-board/2a-board-map.md) (the program ROM and work
RAM), [12a](12a-scud-on-the-core.md) (Scud on our board) and
[15c](../15-testing/15c-debugging-tools.md) (the RAM watch and the
autopilot). Drawing Scud's scenery round the road is the next chapter,
[12c](12c-scenery-packs.md).

## How the hardware behaves

Nothing here is hardware: it is how two programs by the same team keep
their data. Both games run the same kind of car physics over the same
kind of course.

**The course directory.** Daytona's program ROM begins with four entries
of 0x40 bytes, one per course (entry 1 BEGINNER, 2 MEDIUM, 3 EXPERT); each
holds 14 pointers. At the race start a routine copies them into work RAM,
and from then on the game reaches the course only through those copies.
Scud keeps five such entries at `0xFFA00000`, in its course index's order.

| Slot | What it holds | Daytona | Scud |
|---|---|---|---|
| e0 | segment count, cell count, then the segment of each road cell | | the same |
| e1 | the **AI lines**: points of x, y, z, the AI's target speed, the cell | 8 lines | **4** lines |
| e5 | the **road grid**: one halfword per grid cell, where its list starts | 64 x 64 cells of 16 units | **128 x 128** |
| e6 | one byte per quad: its surface kind | empty | the kinds |
| e7 | the cells' **lists** of quads | 8-byte entries with neighbour links | 4-byte entries, no links |
| e8 | the **road quads**, 0x40 bytes each: four corners, their heights, the centre, an attribute | the kind in the attribute | the attribute 0 |
| e9 | four corner normals per quad | | the same |
| e10 | a **section** number per quad | | the same, more sections |
| e11 | which cars each camera section may see | | the same |
| e12 | each **segment's** four corners | | the same |
| e13 | pointers to tables after it | | the same |
| e2-e4 | not known | | |

```mermaid
flowchart LR
  D["directory entry<br/>(14 pointers)"] --> C["work RAM copy<br/>at the race start"]
  C --> G["e5 grid: cell of (x, z)"] --> L["e7 list of quads"] --> Q["e8 quad: corners,<br/>heights, kind"]
  C --> A["e1 AI lines:<br/>points, target speed"]
  C --> S["e10 section per quad"] --> T["the program's own<br/>per-section tables"]
```

**Finding the road under a wheel** (about 900 times a frame in Daytona:
every car's wheels): the wheel's x and z pick a grid cell; the cell's list
gives the quads that reach into it; each quad's edges are tested; where
quads overlap (a bridge) the one nearest the car's height wins. The
quad's attribute gives its **surface kind** as a bit: road, kerb, run-off,
wall. Daytona's routine walks the neighbour links in its lists; Scud's
works out the cell with its grid's size written into the code. Daytona's
reads its grid's size from a header at the start of e7, so a bigger grid
needs only another header.

**The segments** cut the lap into slices; the cars' places in the race
are their segments, and laps count when a car passes from the last
segment to 0. **Sections** are what the scenery hangs on: each quad's
section number indexes the program's own per-section tables.

**The pit entry** is not in the directory: it is a zone of four corners
per course in a table of the program, tested every frame against each
car's place.

Routines, for a look:

```sh
core/tools/dev/fn.py 0x34bdc                 # Daytona: the road under a wheel
core/tools/dev/fn.py 0x246d8 --set scudplus  # Scud: the same
core/tools/dev/fn.py 0x23874 --set scudplus  # Scud: the cell of (x, z)
core/tools/dev/fn.py 0x21dcc                 # Daytona: is the car in the pit zone?
```

## How we found it out

1. **The cars first.** In Daytona's BEGINNER race, RAM dumps a few
   frames apart showed 40 blocks of 0x1000 bytes: each car's x, y, z at
   +0x1C, its lap, its segment. `M3_RAM_WATCH` on the segment led to the
   routine that sets it, and that to the AI lines and the cells.
2. **The tables.** Each table found was followed back to its pointer in
   work RAM, and that to the routine copying the pointers at the race
   start: the directory at the start of the program ROM.
3. **Scud the same way**, with `M3_ROM_WATCH` (made for this: who reads
   which ROM). Its cars are 0x300-byte blocks, its directory at
   `0xFFA00000`, its tables laid out as Daytona's, slot for slot.
4. **The lists exactly.** `scud_course.py selftest` rebuilds Daytona's
   BEGINNER grid and cell lists from its own quads and compares: equal byte
   for byte. Only then was the format known well enough to write it for
   Scud's quads.
5. **The first graft**: a test ROM, Daytona's entry 1 pointed at Scud's
   BEGINNER DAY tables placed in two unused runs of Daytona's program ROM.
   The rolling start drove Scud's road. At the green light **every car's
   position turned NaN**.
6. **Where the NaN is born.** `M3_NAN_FROM` (a debug hook: the first
   instruction from a frame on that makes a NaN) pointed at a division in
   the car's bicycle model. That was a consequence. Running the graft and
   Daytona side by side with `--pc-hist` and `M3_RAM_WATCH` found the
   cause: Scud's BEGINNER DAY has **421 sections**, Daytona's BEGINNER 283;
   past 283, the program read wild pointers from its own per-section table
   and wrote garbage over memory the car physics uses.
7. **Scud's SUPER BEGINNER**, the oval (180 sections, in range), raced and
   counted laps from the start, but the player was sent into the pits at
   the green. `--break` on the car's pit flag found the pit zone test
   against **Daytona's BEGINNER pit zone**, which Scud's oval passes
   through.
8. **Surface kinds** were matched by where the quads lie: widths and
   places of each kind on both games' courses (road, kerb strips, the
   outer band, run-off).

## Our design and code

```mermaid
flowchart LR
  subgraph study["study: tools/dev/scud_course.py"]
    T["a test ROM in a<br/>--data folder"]
  end
  subgraph prog["the program: src/games/scud/scud_graft.*"]
    M["make: the ROM ranges<br/>to change, per course"] --> A["apply at Daytona's<br/>course select"]
    A --> U["undo at the attract:<br/>ROM as before"]
  end
  study -.->|"byte for byte<br/>the same"| M
```

**The graft** (`scud_graft::make`; the tool's `graft`, which came first):

- Daytona's directory **entry 1 (BEGINNER)** is pointed at the Scud
  course's tables, placed in Daytona's two unused runs of the program
  ROM and over BEGINNER's own tables it replaces (MEDIUM's are big enough
  to need both).
- e0, e2-e4, e9-e12 copied; e13's pointers moved with its tables.
- Scud's **four AI lines used twice** for Daytona's eight.
- The quads get Daytona's attribute: 0x80 | the kind, through a table of
  Scud kind to Daytona kind (road 1 -> 0x81, kerb 8 -> 0x88, the outer
  band 5 -> 0x95, grass 2 -> 0x92, Daytona's
  own, which slows a car, paved run-off 10 -> 0x8A, and so on).
- e5 and e7 **rebuilt in Daytona's form** for a 128 x 128 grid: a header
  saying so, then per cell a count, the cell's number and 8-byte entries
  with each edge's neighbour.
- **Sections scaled** into Daytona's count (each number times 283 / the
  course's count).
- **The pit zone** of BEGINNER pointed at Daytona's dummy entry (far away
  at 10000, 10000): no pit is entered by chance. Scud's own pits came
  later ([12e](12e-race.md)).

**In the program** (`scud_graft::Hook`). The program runs from its RAM
copy of the ROM, so the board's ROM data can be changed while the game
runs. Each frame after the board's, the hook looks at Daytona's game mode:
at the **course select** it applies the chosen course's ranges (and the
pit table's RAM copy, made at boot); back at the **attract** it undoes
them, last patch first, and the program ROM is **Daytona's again, byte
for byte**. The course select itself is ours: [12d](12d-course-select.md).

## Try it

In chapter 1b's folder `try`, with both games imported and the save
folder `s` of chapter 3a.

**The format, exactly.** The tool rebuilds Daytona's own BEGINNER lists
and compares; then the graft of SUPER BEGINNER, once by the tool and once
by the program:

```sh
../tools/dev/scud_course.py selftest
../tools/dev/scud_course.py graft --course 4 --out graft4 | head -1
../build/cab603_headless --data data/dayto2pe --scud-graft 4 g4.bin | tail -1
cmp g4.bin graft4/dayto2pe/crom.bin && echo same
```

```text
header (0, 512.0, 1024.0, 64.0, 16.0, 6, 63, 4) cells with lists 503
grid same: True  lists same: True (39512 bytes)
course 4: 900 quads, 376 cells with lists, lists 0x5990 bytes; free left ['0x550d0', '0x650e0', '0x4', '0x0', '0x520', '0x17ec0', '0x680', '0x2a0', '0xfe0']
course 4: 19 ranges written to g4.bin
same
```

The header is Daytona's grid: offset 512, 64 cells of 16 units, a row
shift of 6, a mask of 63. `graft4/dayto2pe` is a whole `--data` folder
(Daytona's files linked, the changed program ROM written): never share it.

**Scud's roads in Daytona's scenery**, and what each fix is for: BEGINNER
DAY and SUPER BEGINNER grafted as they are, and each with one fix left
out (`--sections` keeps Scud's section numbers, `--pit` keeps BEGINNER's
pit zone). The autopilot (`--drive 3000`, [15c](../15-testing/15c-debugging-tools.md))
steers along the AI line:

```sh
../tools/dev/scud_course.py graft --course 0 --out graft0 > /dev/null
../tools/dev/scud_course.py graft --course 0 --sections --out graft0sec > /dev/null
../tools/dev/scud_course.py graft --course 4 --pit --out graft4pit > /dev/null
P=1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-9000:gas
for g in graft0 graft0sec graft4 graft4pit; do
  rm -rf s_$g && cp -r s s_$g
  ../build/cab603_headless --data $g/dayto2pe --save s_$g --frames 9000 --shot 3700,4300,7200,9000 \
    --gpu 496x384 --out r_$g --no-sound --drive 3000 --press $P > r_$g.txt 2>&1 &
done
wait
for g in graft0 graft0sec graft4 graft4pit; do
  echo "$g: unknown reads $(sed -n 's/.*unknown reads \([0-9]*\).*/\1/p' r_$g.txt)"
  magick r_$g/f0{3700,4300,7200,9000}.png +append r_$g/row.png
done
magick r_graft0/row.png r_graft0sec/row.png r_graft4/row.png r_graft4pit/row.png -append grafts.png
```

```text
graft0: unknown reads 0
graft0sec: unknown reads 9546
graft4: unknown reads 0
graft4pit: unknown reads 0
```

In `grafts.png`, a row per graft, frames 3700, 4300, 7200 and 9000:

| Row | What you see |
|---|---|
| BEGINNER DAY | Daytona's sky and stands in the wrong places, blue gaps where Daytona has no scenery, but the car races Scud's road: LAP 2/8 by 7200, 3/8 by 9000 |
| BEGINNER DAY, `--sections` | the car black, then gone: every car's position NaN from the green; the HUD's speed and clock run on. The unknown reads are the wild section pointers |
| SUPER BEGINNER | Scud's oval in Daytona's scenery: LAP 4/8 by 9000 |
| SUPER BEGINNER, `--pit` | at 4300 the car thrown on its side by Daytona's pit path, AUTO DRIVE, and still 40th at 9000 |

## What went wrong

!!! example "NaN at the green light"
    The first BEGINNER DAY graft drove the rolling start and then every
    car's position went NaN at once. The division where it was born was
    innocent: every car's heading had jumped a quarter turn some 60
    frames before. Side by side with Daytona's own race, the graft read
    hundreds of wild pointers from frame 3460 on: Scud's section numbers
    past Daytona's 283 indexed off the end of a per-section table, and
    the counts read there wrote words over memory the car physics uses.
    Squeezing the numbers into Daytona's count fixed it. The rolling
    start's length, the first suspect, was not it: both games' segments
    are about the same length.

!!! example "PIT IN at the start"
    SUPER BEGINNER raced, but the player was sent into the pit at the
    green and thrown over. Not the surface (every kind mapped to road
    still did it) and not the unknown slots e2-e4: Daytona's pit entry is
    a fixed zone per course, and Scud's oval passes through BEGINNER's.
    The graft points BEGINNER's zone at the dummy entry.

!!! example "MEDIUM did not fit"
    MEDIUM's tables need 0xD3000 bytes; Daytona's two unused runs hold
    0xB61B0. The graft also uses the room of BEGINNER's own tables, which
    it replaces anyway. On the way three tables were found cut short at
    0x8000 bytes; they now take their full size.

## Where the detail is

TECHNICAL.md 15 "Scud courses in Daytona 2: the study" (the cars, the
directory, the road surface, Scud's tables, the graft, the NaN, the pit
zone, the surface kinds, "The graft in the program");
`tools/dev/scud_course.py`, `src/games/scud/scud_graft.*` (`make`, `apply`,
`undo`, `Hook`), `tools/dev/program_map.csv` (the routines named here).
