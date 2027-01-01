# 10a. The dome: Battle on the Edge's scenery in PE

## What you will learn

- Why Power Edition's BEGINNER can be raced under Battle on the Edge's
  glass dome at all: both games put the track in the same world
  coordinates, and a loaded course is static data.
- How the dome's **pack** is made on the player's machine: Battle on the
  Edge run on our board to its own BEGINNER race, the sections it draws
  recorded with the camera.
- How the pack is drawn in Power Edition's race: PE's own course left
  out, the sections BotE drew nearest our camera walked in its place, and
  the moving things (birds, waterfalls) played back in time.
- How holding VIEW on the course select picks the other scenery, with
  blue corners round the card to show it.

It builds on [5b](../5-picture/5b-scene-walk.md) (the culling trees and
the scene walk) and [5c](../5-picture/5c-vulkan.md) (texture sheets). The
same pack, made general, carries Scud Race's courses in part 12.

## How the hardware behaves

The Real3D draws what the program's **culling trees** point to: nodes
with a matrix or a translation, a child and a sibling, and at the leaves
models in VROM or polygon RAM ([5b](../5-picture/5b-scene-walk.md)). A
race frame of either game is about 1950 models from VROM and 20 from
polygon RAM (the cars).

A course is not drawn by one tree. It is many **sections**: static nodes
in culling RAM, loaded from ROM, each placed by a translation in the node
itself. Each frame the program writes a short list in display-list RAM
naming the sections in view, and each viewport's first node points to that
list. So:

- the course's shape, models and textures are fixed once it is loaded;
- only the **choice** of sections follows the camera, and the program
  makes it.

What differs between the two games:

| | Power Edition | Battle on the Edge |
|---|---|---|
| Course sections loaded | at boot, fixed (culling RAM words 0x9000A-0x95794 the course and sky, 0x6369A-0x7A89C the fences) | with the course: two blocks, words 0xB7D5E-0xD09A8 |
| Viewports | 1 course and sky, 2 fences, 4 cars | 3 the roof, 4 course, 5 fences and trees, 6 a layer showing nothing alone, 9 cars |
| Textures | lists copied from VROM (DMA to 0x90) | mostly texture data from banked ROM through the FIFO |

The two games share cars and much of their look, but not bytes: a model
holds its textures' places in its header, so a texture moved on the sheet
changes every model that uses it. Comparing the ROMs cannot say "this is
the same course"; the games themselves have to.

## How we found it out

1. **The ROMs, compared** (1 KB blocks hashed): at equal offsets almost
   nothing matches; anywhere in PE, some banked CROM regions of BotE are
   found whole, others not at all; almost no VROM block (0-6%).
2. **What reaches the Real3D**: `M3_DMA_LOG` (every DMA with its source)
   showed that in a race almost everything comes from RAM, and that VROM
   holds textures as well as models. `M3_CROM_LOG` (the first frame each
   page of banked ROM is read) found a 2.6 MB stream at the race's start;
   `M3_CROM_WHO` put it in a routine filling the tile generator
   (`core/tools/dev/fn.py 0xb6c8`): the start banners, not the course.
3. **BotE on our board**: it boots with `--data data/daytona2` and races
   BEGINNER in its dome from PE's own scripted inputs. Its settings record
   has LINK ID at the same place as PE's (record +18; [8c](../8-front-end/8c-eeprom.md)),
   so a SINGLE EEPROM is made by poking that byte.
4. **The trees**: `M3_PRINT_TREE=N` prints every node holding at least N
   models, with its viewport. That gave each game's viewports (the table
   above), and the lists made each frame.
5. **A graft by hand**: `M3_GRAFT` drew one of PE's race frames
   (`--from-3d`) with BotE's lists, walked in BotE's memories, at PE's
   course node. BotE's dome stood round PE's cars in the right places: the
   track is in the same world coordinates.
6. **Which sections are which**: `M3_SECTIONS` (every static node reached
   over a race, per viewport) and `M3_HIDE=LO-HI` (sections in a range not
   drawn) split each game's culling RAM into course, fences and shared
   things (cars, the speedometer's needle, the course map). Try it below.
7. **No matrix table**: `M3_PRINT_MATS` showed BotE's course sections take
   no matrix from the table; a copy of its memories after the course load
   holds the whole dome.

## Our design and code

```mermaid
flowchart LR
  subgraph make["once, on the player's machine (about a minute)"]
    B["BotE on our board:<br/>new EEPROM, SINGLE,<br/>coin, start, gas"] --> R["each frame from 3050:<br/>the sections drawn,<br/>matrix to the camera"]
    R --> P["cache/daytona2/dome.bin:<br/>memories at 3400,<br/>instances, samples"]
  end
  subgraph race["each frame of PE's BEGINNER"]
    W["PE's walk"] -->|"its course or fences"| D["the pack's substitute:<br/>12 nearest samples<br/>+ the playhead"]
    D --> V["BotE's sections in BotE's<br/>memories under PE's camera"]
  end
  P --> D
```

**The pack** (`src/games/daytona/dome.*`, `make_dome_pack`; `cab603_headless
--make-dome`; in the window the PREPARE screen's job, [8b](../8-front-end/8b-arcade-look.md)):

- BotE runs on our board from a new EEPROM (400 frames to write its
  defaults), LINK ID poked SINGLE (the CRC made again), power on again;
  coin 1300, start 1400, 1500-1560 and 2200-2260, the gas held 2900-7700:
  three laps scraping the walls.
- From frame 3050 the walker **records** instead of drawing
  (`Scene::record`): every static node in BotE's course range reached from
  display-list RAM, with its matrix **relative to the camera**. One sample a
  frame: the camera's place and which instances were drawn.
- An **instance** is a node with a matrix. BotE places some sections itself
  through nodes with matrices (the waterfalls, a ring of copies round the
  roof, birds); drawn without them, parts were missing.
- Culling RAM, polygon RAM and the texture sheets are kept as they are at
  frame 3400 (the course loaded by 3086, its textures by about 3200).
- The pack is about 31 MB, made from the player's ROMs: never shared. Its
  version is in the file; an older pack is made again.

**The swap** (`Scene::extras`: the pack's `at_node` and `substitute`, walked by the core's `draw_substitute`): in PE's race, the
first section of PE's BEGINNER course range and every later one, and its
fences once the course was seen in the frame, are not drawn (in the attract a narrower range:
its flag, its burning car and the turning logo lie among the fences). At the first,
the pack's chosen instances are walked in BotE's memories, under PE's
camera times their matrices. Their textures are on **sheet layers 2-3**
(the game's are 0-1), and their smoothing keys are kept apart from PE's
([5e](../5-picture/5e-smoothing.md)).

**The choice** (`DomePack::choose`):

- **Still things**: the union of what BotE drew at the **12 recorded camera
  places nearest** PE's camera. The rolling start and the held gas drive
  both games along nearly the same path. A still thing drawn without a
  break from some place to the recording's end counts for the places
  before it too: BotE leaves the roof's 24 white panels out under its
  rolling start's camera, and where a player's line came nearest to those
  first places, the roof went bare in the corner after the waterfalls.
  In those first places BotE's roof is still closing, 63 nodes of 24 panels
  one after the other; they are left out, or the roof closed again over the
  closed one whenever the playhead (below) came there.
  And all samples up to 200 units further than the nearest count too: BotE
  switches pieces on where its own car first sees them, and from another
  line, in widescreen, they were seen popping in.
- **The waterfalls**: five rings of 16 frames, one drawn a picture, by a
  clock of their own.
- **Moving things**, worked out on load: a node with more than 20
  instances, each drawn on average for under 12 frames (60 bird nodes,
  about 21000 instances; a spinning thing, the same matrix again every 120
  frames), and **flipbooks** (an instance seen in 8 or more samples, in
  runs averaging under 1.5: the waterfalls, 103 sections). Under the union
  the birds stood as frozen trails and every frame of a waterfall's ring
  was stacked into one white sheet.
- These are drawn from **one sample, a playhead**: it steps one recorded
  frame a frame while that sample's camera stays within 120 units of ours,
  kept within 6 units by looking a little back or ahead; else it goes to
  the nearest sample with at least 300 after it (the finish line is near
  the start). It never takes sample 0, which has no waterfall rings.

**VIEW on the course select** (`DomeChoice` in `dome.h`). Each frame after
the board's, if the game mode is the select (0x0d, step 0x0a), the course
is BEGINNER and any VIEW button is held, the game is flipped; the last
frame of the select decides. The select's corners are a 3D model with its
own colour (VROM 0x72E40B, red); while flipped the scene draws it blue.
The attract clears the flip. The race is in the dome when the "Beginner
course" setting (Outdoor / The dome; `beginner =` in `settings.ini`)
differs from the flip. The course byte and the game mode were found by RAM
dumps at the four wheel positions and `M3_RAM_WATCH`; the routine that
makes the choice: `core/tools/dev/fn.py 0xaded0`.

## Try it

In chapter 1b's folder `try`, with the save folder `s` of chapter 3a, and
`daytona2.zip` imported (chapter 1b) so that `data/daytona2` exists.

**Make the pack.** BotE races three laps on our board, not shown:

```sh
time ../build/cab603_headless --make-dome
```

```text
written: cache/daytona2/dome.bin (30.2 s)
real	0m30.167s
```

On our laptop (i7-7600U) 30 s; 53 s the first time, while BotE's code is
also translated into `cache/daytona2`. The file is 31.6 MB, and the same
bytes every time it is made (`cmp` two of them, made with
`M3_PACK_OUT=FILE`).

**A race outdoor and in the dome**, the same frame, side by side, with the
pack's flipbooks listed:

```sh
P=300:coin,350:start,500-560:start,1200-1260:start,1900-3000:gas
../build/cab603_headless --frames 3000 --shot 3000 --gpu 496x384 --out outdoor \
  --save s --no-sound --press $P > /dev/null 2>&1
M3_PRINT_FLIPBOOK=1 ../build/cab603_headless --frames 3000 --shot 3000 --gpu 496x384 \
  --dome --out dome --save s --no-sound --press $P 2>&1 | grep '^dome'
magick outdoor/f03000.png dome/f03000.png +append both.png
```

```text
dome: sections drawn from some sample to the end, put in those before too: 24
dome: flipbook hole 822-828 (period 16, 16 frames)
dome: flipbook hole 2324-2330 (period 16, 16 frames)
dome: rings by our own clock: 5
dome: flipbook holes filled: 14 samples
dome: flipbook frames: 103 sections, 0 objects
dome: 24102 sections, 4410 camera positions
```

In `both.png`, on the left the sky, the helicopter and PE's stands; on the
right the glass roof's frame, the rock with its palms, BotE's hoardings
and stands. The cars, the road's tyre marks, the HUD and the course map
are the same in both.

**Which sections are PE's course and fences.** `M3_HIDE` (debug) leaves
out the sections in culling RAM word ranges:

```sh
for h in 9000a-95794 6369a-7a89c; do
  M3_HIDE=$h ../build/cab603_headless --frames 3000 --shot 3000 --gpu 496x384 \
    --out hide$h --save s --no-sound --press $P > /dev/null 2>&1
done
magick hide9000a-95794/f03000.png hide6369a-7a89c/f03000.png +append hide.png
```

Left: the road, sky and stands gone, only the fences and the cars over the
clear colour, blue. Right: the fences gone, the rest as before. These are
the ranges the swap leaves out.

**VIEW on the course select.** The select opens soon after start and
runs out on its own about 600 frames later, so VIEW is held to frame 950.
`--dome-outdoor` loads the pack with the setting at Outdoor:

```sh
for v in "" ",370-950:view"; do
  d=w$([ -n "$v" ] && echo 1 || echo 0)
  ../build/cab603_headless --frames 3000 --shot 450,3000 --gpu 496x384 --dome-outdoor \
    --out $d --save s --no-sound --press $P$v > /dev/null 2>&1
done
python3 - w0 w1 <<'EOF'
import sys
from PIL import Image
import numpy as np
for d in sys.argv[1:]:
    a = np.asarray(Image.open(f"{d}/f00450.png").convert("RGB")).astype(int)
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    red = ((r > 200) & (g < 60) & (b < 60)).sum(); blue = ((b > 200) & (r < 60) & (g < 60)).sum()
    c = np.asarray(Image.open(f"{d}/f03000.png").convert("RGB")).astype(int)[:60]
    print(d, "corners: red", red, "blue", blue, "| race, top 60 lines' mean blue", round(c[..., 2].mean()))
EOF
```

```text
w0 corners: red 2632 blue 0 | race, top 60 lines' mean blue 182
w1 corners: red 880 blue 1752 | race, top 60 lines' mean blue 166
```

With VIEW held, about 1750 pixels of the corners turn from red to blue
(the red left is the cards' own), and the race's top is the dome's roof,
not PE's blue sky. Held only to frame 800, the corners are blue while it
is held but the race is outdoor: the select's last frame decides.

**How near the recording PE's camera stays.** `M3_PRINT_DOME` (debug)
prints, each frame of the walk, the camera, the nearest samples and the
playhead:

```sh
M3_PRINT_DOME=1 ../build/cab603_headless --frames 4000 --shot 4000 --gpu 160x120 --dome \
  --out pd --save s --no-sound --press 300:coin,350:start,500-560:start,1200-1260:start,1900-4000:gas \
  2>&1 | grep '^dome' > pd.txt
grep -c 'to the nearest' pd.txt
grep 'nearest samples' pd.txt | sed 's/.*nearest samples [0-9]* (\([0-9.]*\)).*/\1/' | sort -n |
  awk '{a[NR]=$1} END {print NR, "frames; nearest sample: median", a[int(NR/2)], "95%", a[int(NR*0.95)], "max", a[NR]}'
```

```text
3
1736 frames; nearest sample: median 0.2 95% 2.6 max 31.8
```

Over 1736 frames of race the camera is usually within a fifth of
a unit of a place BotE's camera passed; the playhead went to the nearest
sample three times, the first at the race's start.

## What went wrong

!!! example "Thin blue strips beside the road"
    The first dome had blue strips below the waterfalls. MAME's BotE
    showed a turquoise water surface there: our blue was the clear colour
    showing through. `M3_PICK=X,Y` (every triangle over a point, nearest
    first) found none. The walker counted a node's **sibling** as one
    level deeper and stopped at depth 48; BotE's course has longer sibling
    chains, and the water was past the cut. Siblings now keep their node's
    depth (a limit of 400000 nodes a frame guards against a chain that
    loops). The pack is recorded through the same walk, so it was made
    again.

!!! example "A pack made twice was not the same"
    Writing this chapter, the pack made a second time held 24099
    instances, not 24104. The cameras and the samples matched; the birds
    and the other cars (in polygon RAM) did not. Our headless runs fix
    the board's clock at 2000-01-01 so they repeat; the pack maker's
    board read the computer's clock, and the birds and rivals followed
    it. Both pack makers now fix the clock too: the dome and Super
    Beginner's pack, each made twice, came out byte for byte the same.

!!! example "Birds frozen in the air"
    Under the 12-nearest union, every bird BotE drew near a place was
    drawn at once: trails of birds standing still. Birds come with BotE's
    time, not its place. They now play from the playhead; a stopped car
    sees them start again every hundred frames or so, which BotE never
    shows.

!!! example "Waterfalls white and solid"
    MAME and BotE itself show rock through the waterfalls; our dome drew
    them opaque. A waterfall is a flipbook: a ring of frames at one place,
    one drawn a frame, each in almost every sample. Taken as still, the
    union stacked a dozen translucent layers. Flipbook frames now count as
    moving.

!!! example "The waterfall that went out"
    Reported from the window: on some laps the big waterfall vanished for
    a moment, and then on every lap after. Two causes. The recording has
    two seven-sample **holes** where BotE drew less of its course; a
    flipbook's hole of under one period, with frames on both sides, now
    takes the frames one period before (the 14 samples filled above). And
    on a line wide of the recording's first lap, the playhead's nearest
    sample was **sample 0**, which has no waterfall rings: it stepped to 1,
    found 0 nearer and went back, seven frames running. The playhead now
    never takes sample 0. Found by replaying the maintainer's
    `M3_PRINT_DOME` log through the playhead's rules.

## Where the detail is

TECHNICAL.md 12 "The dome" (the study and the first version, with every
number), and in TECHNICAL.md 15 "The pack is the dome's, made general",
"Waterfalls look solid" and "The waterfall goes out";
`src/games/daytona/dome.*` (`make_dome_pack`, `bote_dome_source`, `choose`,
`find_moving`, `DomeChoice`, `at_node`, `substitute`), `src/games/daytona/race_extras.*`
(`RaceExtras`, which hands the walk's questions to the pack),
`core/src/core/video/scene_extras.h`, `core/src/core/video/scene.cpp` (`draw_substitute`, the
recorder), `src/games/cab_prepare.cpp` (the window's job, run by `core/src/core/ui/prepare.cpp`).
