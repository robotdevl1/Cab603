# 12c. Scud's scenery packs

## What you will learn

- Where Scud Race Plus keeps a course's scenery: one block of **culling
  RAM** loaded at the race start, and **boot-loaded models** placed each
  frame (yachts, torches, planes, toys).
- How the dome's pack ([10a](../10-dome/10a-dome.md)) became general: one
  maker for Battle on the Edge's dome and Scud's five courses, recorded
  by running **Scud itself** on our board.
- How the **objects** outside the course's block are recorded without
  Scud's cars, and told apart as still or moving.
- Why a pack keeps **one light**, a **sky strip** for SUPER BEGINNER's
  windows, and how the window makes and loads packs while the player
  waits.

It builds on [5b](../5-picture/5b-scene-walk.md) (culling RAM, nodes,
viewports), [10a](../10-dome/10a-dome.md) (the dome: samples, the 12
nearest, the playhead) and [12b](12b-graft.md) (Scud's road in Daytona's
program). The graft copies Scud's road unchanged, so Daytona's camera
already moves through Scud's world: a piece of Scud's scenery recorded
with its matrix relative to Scud's camera, drawn under Daytona's, stands
where Scud put it.

## How the hardware behaves

The Real3D draws what the program's scene graph reaches
([5b](../5-picture/5b-scene-walk.md)): nodes in culling RAM with
matrices, models in polygon RAM or VROM, under a viewport. Scud fills
culling RAM in two steps:

| When | Words | What |
|---|---|---|
| boot (frame 190) | `0x30000-0x4C6CE` | the cars, the HUD, and things shared by all courses: the far backdrop, the sea's tiles, and many **object models** |
| the race start (BEGINNER DAY: frame 2591) | `0x50000-...` | **the course**: road, buildings, tunnels, sky (BEGINNER DAY 294 KB) |

Hide the course's block and the road is gone; what stays is the cars, a
dark sea and big panels with sky on them, which are boot-loaded sections
drawn under the cars' viewport.

**Objects.** A great deal more than the course block is drawn: on
BEGINNER DAY yachts, palms, rocks, the bridge's cables; MEDIUM's
waterfalls, trees, torches, statues; BEGINNER NIGHT's planes, a train,
cranes; SUPER BEGINNER's pins, toy tank, cat, teddy bear. They are models
in the boot blocks, placed by **per-frame display-list nodes**, each with
its own matrix. No address range separates them from the cars: hiding
`0x30000-0x40000` takes the yachts and the train but also the cars'
textures, and leaves the palms.

**Some things only Scud's program knows**:

- MEDIUM's temple has its own viewport whose **sun turns round** every
  ten frames or so (a fire's flicker, we guess), while the rest of the
  course has a steady one.
- The temple's flames are **switched on by place**: none before the
  tunnel into the hall, 9-14 after.
- SUPER BEGINNER's living-room windows are see-through: behind them is
  **tile layer 2**, a strip of clouds that Scud scrolls with the camera's
  heading, x = -heading x 1536 / 360 degrees, mod 512 (the strip goes
  three times round a turn). In Daytona's race layer 2 is a flat blue.

## How we found it out

1. **Which nodes are the course.** `M3_SECTIONS` lists the culling ranges
   a frame's walk reached, `M3_DMA_LOG` when blocks arrive. Hiding ranges
   (`M3_HIDE=LO-HI`) and picking pixels (`M3_PICK=X,Y` on a `--dump-3d`
   frame: every triangle there, its node and model) sorted out the
   course block, the backdrop and the sea.
2. **What was missing.** The maintainer's report after the first packs:
   no night planes, no face over MEDIUM's tunnel, no sea life, no pins.
   `M3_PACK_DUMP=200` saves the pack run's 3D memories every 200 frames;
   each drawn again with the pack's ranges hidden showed everything the
   recording left out: the objects.
3. **The face** that was still missing hung under a node with a 4-entry
   **LOD table** whose entries are nodes; our walk took the first as a
   model. Its texture sat in texture RAM all race but no walked polygon
   used it; the VROM polygons that did led to the table
   ([5b](../5-picture/5b-scene-walk.md)).
4. **The light, the flames and the sky** each came from a report of the
   maintainer's, looked at with a debug print of what the pack drew
   (`M3_PRINT_DOME`, `M3_PRINT_REC_LIGHT`, `M3_PRINT_OBJ_RANGE`) beside
   Scud's own frame of the same place.

## Our design and code

```mermaid
flowchart LR
  subgraph make["once per course, on the player's machine (about 45 s)"]
    S["Scud on our board:<br/>new EEPROM, SINGLE,<br/>the wheel at the course"] --> R["each frame from 2600:<br/>course sections + objects,<br/>matrices to the camera"]
    R --> P["cache/scudplus/sceneryN.bin:<br/>memories at 3000,<br/>instances, samples, light, sky"]
  end
  subgraph race["Daytona's race on the grafted course"]
    W["Daytona's walk"] --> D["the pack's substitute:<br/>nearest samples<br/>+ the playhead"]
  end
  P --> D
```

**One maker for both** (`src/games/daytona/dome.*`): a `ScenerySource` says
which set, the board's step, the culling ranges, the presses, and when to
record and keep the memories; `bote_dome_source()` and
`scud_course_source(N)` fill it in, `make_scenery_pack` runs it.

- **Scud's run**: a new EEPROM poked SINGLE (LINK ID at +18, as
  Daytona's), coin, start, the wheel held at the course's place while the
  gas decides ([12a](12a-scud-on-the-core.md)), the gas held, and from
  2600 our steering keeping Scud's car on its own AI line, then through
  its pit lane and round once more on the racing line (so a lap's every
  place, the pit included, is seen; unsteered, it left blue gaps where
  Scud's camera never passed). Recorded from 2600; memories kept at
  3000. Ranges: the course `0x50000-0x100000`, the backdrop and
  the sea from the boot block.
- **Objects** (`SectionRecord::objects`): every static node reached
  **outside** the ranges, with its parent's matrix and its place in the
  world. Those within 8 units of any of **Scud's 40 cars** are dropped
  (the cars, their sparks and smoke), and so is Scud's pit crew at its
  box. An object stays one instance while its matrix stays within a
  small tolerance.
- **Still or moving**, decided at the making: an object seen in under 8
  samples, or one whose neighbours of the same node are never drawn with
  it (a rocking toy's poses), is **moving** and drawn from the playhead's
  sample; still ones from the 12 nearest samples (the course's own sections
  from up to 200 units further too). Flipbooks (waterfalls, flames) are
  moving too, worked out on load.
- **One light**: each viewport's sun is followed through the run; one
  that moves more than 0.05 a frame is **animated** and passed over; of
  the steady ones, the one with the most sections lights the pack.
- **The sky strip** (`ScenerySource::sky_layer`, SUPER BEGINNER only):
  tile layer 2 kept whole at the snapshot; in the race our camera's
  heading scrolls it by Scud's rule into the layers below the 3D
  (`m3::draw_sky`).

Per course, about 30-70 thousand object instances; packs of 24-36 MB,
about 45-55 s each. The pack holds Scud's memories: made from the player's
ROMs, never shared.

**In the window** (`src/games/scud/scenery_packs.*`): one worker thread. The
PREPARE screen makes missing packs, several at once
([8b](../8-front-end/8b-arcade-look.md)). Picking a course on our select
([12d](12d-course-select.md)) asks for its pack at once; if it is not
ready, the course is held on a black screen with its name and the
worker's progress until it is. One pack is loaded at a time, held by a
shared pointer so a scene still showing the last one keeps it alive.

## Try it

In chapter 1b's folder `try`, both games imported, with the save folders
`s` (chapter 3a) and `sc` ([12a](12a-scud-on-the-core.md)).

**What the course block is.** Scud's own BEGINNER DAY race at frame
3600, then again with the pack's ranges hidden:

```sh
P=1300:coin,1400:start,1500-1720:a0=80,1700-1710:gas,1900-1910:gas,2100-2110:gas,2300-2310:gas,2500-3600:gas
../build/cab603_headless --data data/scudplus --save sc --frames 3600 --shot 3600 \
  --gpu 496x384 --out hid0 --no-sound --press $P > /dev/null 2>&1
M3_HIDE=50000-100000,41620-41820,4c100-4c6d0 ../build/cab603_headless --data data/scudplus \
  --save sc --frames 3600 --shot 3600 --gpu 496x384 --out hid --no-sound --press $P > /dev/null 2>&1
magick hid0/f03600.png hid/f03600.png +append hide_scud.png
```

On the left the harbour road, the CG tower, the stadium and a sailing
ship; on the right, black where the course was, and what is left: the
cars, palms along the road, a yacht, the ship, rocks: **the objects**.

**Two packs made**, MEDIUM and SUPER BEGINNER:

```sh
../build/cab603_headless --make-scenery 4 2>&1 | tr '\r' '\n' | grep written
../build/cab603_headless --make-scenery 1 2>&1 | tr '\r' '\n' | grep written
```

```text
written: cache/scudplus/scenery4.bin (55.3 s)
written: cache/scudplus/scenery1.bin (46.6 s)
```

**Raced in Daytona.** `--scud-course N` grafts course N at Daytona's
course select and draws its pack, as the window does; the autopilot
steers:

```sh
P=1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-7000:gas
for n in 1 4; do
  rm -rf s_c$n && cp -r s s_c$n
  M3_PRINT_FLIPBOOK=1 ../build/cab603_headless --scud-course $n --drive 3000 --save s_c$n \
    --frames 7000 --shot 3700,4400,5600,7000 --gpu 496x384 --out c$n --no-sound --press $P > c$n.txt 2>&1 &
done
wait
grep -hE '^dome: [0-9]|flipbook frames|grafted in' c1.txt c4.txt
for n in 1 4; do magick c$n/f0{3700,4400,5600,7000}.png +append c$n/row.png; done
magick c1/row.png c4/row.png -append packs.png
```

```text
dome: flipbook frames: 0 sections, 529 objects
dome: 97171 sections, 9407 camera positions
frame 1326: Scud course 1 grafted in, 30 cells where its road passes over itself
dome: flipbook frames: 0 sections, 449 objects
dome: 40493 sections, 8109 camera positions
frame 1326: Scud course 4 grafted in
```

In `packs.png`, Daytona's car on Scud's courses. MEDIUM: the ruins and
palms at the start, the rock tunnel, the temple hall with its braziers
lit at 5600, LAP 2/3 by 7000. SUPER BEGINNER: the toy room's START arch,
the toy bus with a bowling score on the tile layer (FRAME 1, SCORE 7:
[12f](12f-super-beginner.md)), the toy tank, LAP 3/6 by 7000.

## What went wrong

!!! example "MEDIUM's mountains pulsing"
    Coming out of the temple's first tunnel, the mountains went light and
    dark. The pack kept the light of the viewport of the first section
    met, which was the temple's turning one wherever it had any, and one
    light lights the whole pack. Now the animated viewport is passed over
    and the steady one with the most sections chosen. Lost: the temple's
    own flicker.

!!! example "MEDIUM's flames came on late"
    At the hairpin near the lap's end the flames lit only once the car was
    in the corner. Scud lights them by place, and the pack records exactly
    that; but the playhead, stepping one sample a frame, lagged behind
    Daytona's slightly faster car by up to 120 samples. It now jumps to
    the nearest sample when it is more than 6 units off. This fixed the
    dome's playhead too ([10a](../10-dome/10a-dome.md)).

!!! example "MEDIUM's flames jumped coming to the line"
    A flame on a pillar went out and a big one came on lower down, in one
    frame. Near the line the recording's second lap leaves the racing
    line for the pit lane, where Scud's pit state lights other flames;
    the playhead, searching only its own lap, took the lane's samples. If
    its lap has nothing within 12 units, it now takes the nearest sample
    of the whole recording.

!!! example "Flames and bridge lamps sliding"
    In the window, BEGINNER DAY's bridge lamps slid across the road and
    MEDIUM's flames floated between braziers. The pictures between two
    game frames ([5e](../5-picture/5e-smoothing.md)) match each model with
    the same model in the next frame; many lamps share one model, and the
    temple's flipbook shows each brazier one step on from the next, so the
    match crossed between them. Pairs are now matched by nearest place,
    and a pair that moved more than 12 world units in a frame is taken as
    two things.

!!! example "Waterfalls solid, as in the dome"
    MEDIUM's waterfalls are a ring of ten nodes, one drawn a frame. Taken
    as still, the 12 nearest samples stacked them into opaque white. The
    flipbook rule of [10a](../10-dome/10a-dome.md) came from here. (The
    dome's fill for holes in a flipbook's recording is not used for Scud's
    packs: some of Scud's own flipbooks blink every other frame in the
    arcade.)

!!! example "The water skipped off the racing line"
    The playhead keeps up with our car by jumping when we drive on another
    line than the recording's, and MEDIUM's water and flags jumped with it.
    Scud draws them by its frame counter: pose 3 of 9 is in samples 3, 12,
    21 and so on, for the whole recording. Poses at one place that keep such
    a phase, with none missing, are now a ring that steps once a picture.
    The flames keep no phase, so they stay with the playhead.

!!! example "Scud's pit crew in Daytona's pit"
    In EXPERT's pit, four of Scud's wheels moved towards Daytona's car
    through the whole pit stop. They were Scud's crew's wheels, nodes in
    the sea's recorded range drawn only during Scud's own pit, and the
    crew stood at its box before Scud's car arrived, too far from any car
    to be dropped. The four nodes are left out of the ranges, and objects
    near Scud's pit box are dropped as those near a car.

!!! example "SUPER BEGINNER's flat blue windows"
    The living room's tall windows showed saturated blue where Scud shows
    clouds. The window pane is see-through; behind it Scud has tile layer
    2, Daytona a blue fill. The pack keeps the layer and our camera's
    heading scrolls it as Scud does; checked against Scud's own frame at
    the same heading.

!!! example "A race before its pack was made"
    SUPER BEGINNER raced once in blue sky and Daytona's pieces: the pack
    was asked for when the course was picked, and the car select (about
    10 s) is shorter than a pack (45-90 s), with other courses' packs
    queued first. The game now waits on the course's name and a progress
    bar until its pack is loaded.

## Where the detail is

TECHNICAL.md 15: "Scud's scenery round the graft", "Scud's culling RAM",
"The pack is the dome's, made general", "Scenery packs in the window",
"A race before its pack is made", "Scud's objects", "The objects recorded
and drawn", "MEDIUM's face: a LOD table of nodes", and the reports
"Scud's pit crew in the packs", "Scud MEDIUM's pulsing light", "Scud
MEDIUM's flames come on late", "MEDIUM's flames jump coming to the line",
"Flames sliding in the smoothing", "The bridge lamps flicker", "SB's sky
through the windows"; `src/games/daytona/dome.*` (`ScenerySource`,
`scud_course_source`, `make_scenery_pack`, `choose`), `core/src/core/video/scene.cpp`
(`Scene::record`), `src/games/scud/scenery_packs.*`.
