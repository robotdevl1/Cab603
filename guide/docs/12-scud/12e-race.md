# 12e. The race on a Scud course: laps, AI, pits

## What you will learn

- What Daytona's race needs beyond the road ([12b](12b-graft.md)) to race
  well on a Scud course: **the map** on the HUD, **the light** by place,
  **the laps and the start** (rolling or standing), **checkpoints and
  time**, Scud's **race tune**, and **the pit**.
- How Scud's pit lane, found in Scud's own program, became Daytona's pit
  tables, and how the pit **mends the car**.
- How a **test autopilot** (`--drive`) drove thousands of laps to find
  holes in the road lookup, walls in the wrong places and AI cars that
  stopped, crashed or smoked; each case was measured before and after.

It builds on [12b](12b-graft.md) (the graft: Scud's road, AI lines and
sections in Daytona BEGINNER's tables) and [12c](12c-scenery-packs.md)
(the packs), and uses the drive report of [7a](../7-controls/7a-inputs.md).

## How the hardware behaves

Both games run a race the same way in outline; the graft fills Daytona's
tables with Scud's numbers, and some rules are rewritten each frame by
the hook while a Scud course is in.

**The HUD map.** Daytona's map is one culling node with three models **in
world coordinates**; routine `0x64780` places it from a per-course record
at RAM `0xCF950` (scale, centre: the road's bounding box), turned by the
car's heading. Scud's map is the same idea, one node per course in its
boot block (BEGINNER DAY `0x413A4`, MEDIUM `0x4152A`, BEGINNER NIGHT
`0x41318`, EXPERT `0x41458`, SUPER BEGINNER `0x483C6`).

**Light.** Both games keep the sun in eye space, worked out each frame.
Daytona's BEGINNER has one light for the whole course; Scud **changes its
light along a course** (BEGINNER NIGHT even has places with a flat yellow
fog tint).

**Laps and the start.** Daytona's laps for a normal race come from a
byte per course (`0x105FCD` for BEGINNER: 8). Its rolling start is a flag
in a per-course record at `0xC24AC` (only BEGINNER rolls); its grids are
8-byte records per car at `0xD9D2C` (AI line, segment from the line).
Scud's SUPER BEGINNER, BEGINNER DAY and NIGHT start rolling (6, 4, 4
laps); MEDIUM and EXPERT **stand** (3, 2, 1 from 0 km/h; 3 laps).

**Checkpoints and time.** Frames left are a word (Daytona `0x105010`,
Scud `0x104010`). A per-course record holds a checkpoint table: road
segments; a car passing one has the timer added to. Daytona works one
amount out at the race start from (start, per-lap); Scud keeps a list per
race length and difficulty. On a normal race MEDIUM starts at 3420
frames and adds 812 at each of its three checkpoints (two mid-lap and the
line); BEGINNER DAY adds 1672 at the line.

**The pit.** Scud has working pits on four courses: a lane beside the
start straight (Scud's road kind 10), a **bar across its mouth** (kind
9: a wheel on it is the pit-in), a pit wall (kind 6) on BEGINNER DAY and
NIGHT, eight boxes 24 units apart, each with a path of points (x, z,
target speed) that brakes the car to its box, and an exit line. Daytona's
own pit is tables too: an entry zone (four corners), a lane path of
Hermite points, the boxes, exit paths, local paths into and out of a box,
and the lane's direction along z. Daytona hands the car back to the
player as the exit path's **last segment** begins. At the end of PIT WORK
routine `0x86DD8` clears the player's whole damage block.

**AI cars.** An AI line point's fourth float is **the target speed**.
Daytona decides per car each frame whether to draw it, through a
visibility table (`e11`: a row per road segment, a bit per camera
section). Damage is points in car `+0x352`, from car-to-car contact; the
first damage stage is the smoking engine.

**The music.** Daytona's BEGINNER plays DSB2 stream 06; Scud's race
tunes are its DSBZ80's (BD 3, MEDIUM 1, BN 2, EXPERT 5, SB 4).

## How we found it out

1. **The test autopilot** (`--drive F`, `src/games/daytona/drive.h`): from frame F
   it steers player 1 toward a point of AI line 0 ahead; `M3_DRIVE_EVERY=N`
   prints place, speed, lap, segment, pit phase, damage and the frames
   left; `M3_DRIVE_STATE=1` adds every AI car; `M3_DRIVE_OFFSET=U` aims U
   units aside (into walls on purpose); `M3_DRIVE_VIA=x,z;...` with
   `M3_DRIVE_VIA_FROM=F` takes a detour (into a pit lane).
2. **Measure, fix, measure again**: hits (an AI car's speed down more
   than 0.2 in 5 frames), stops (under 20 km/h over 60 frames), drawn
   car-frames, nearest recorded camera; every course, before and after.
3. **Watching RAM**: `M3_RAM_WATCH` on a car's height, wheels, damage
   or timer found who writes them; `fn.py` named the routines
   (`tools/dev/program_map.csv`: `race_timer`, `checkpoint_*`,
   `course_records`, the pit routines).
4. **Scud itself** on our board answered "what should happen": its own
   pit run, its own walls (the pack run steered off the line), its own
   AI speed, its own LED board.
5. **MAME** replayed our autopilot's steering for the Hornet's handling
   (`tools/mame/drive_replay.lua`).

## Our design and code

All in `src/games/scud/scud_graft.cpp` (and the same in `tools/dev/scud_course.py`
where it is part of the graft: byte-equal on all five courses), and
undone with the graft.

- **The map**: the graft writes BEGINNER's map record (scale 3000 /
  the Scud road's diagonal, its centre); our walker draws Scud's map node
  from the pack's culling RAM in place of Daytona's (`DomePack::map_node`).
  Daytona's flag and arrow land on Scud's line, and the wide HUD moves it
  with the rest.
- **The light**: the pack records each sample's viewport light;
  the pack's `substitute` gives the nearest sample's into the scenery's viewport. Cars
  keep Daytona's car light (close to Scud's).
- **Laps and the start** (`rules()`, each frame): `0x105FCD` = the
  course's laps (Scud's by default; the window's Scud laps settings); on
  MEDIUM and EXPERT, unless **Scud start: Rolling** (`--scud-rolling`),
  BEGINNER's start record is made ADVANCED's (standing) and the grid's 40
  records rewritten to Scud's pattern. With Rolling on EXPERT, the grid
  is moved after the last bend.
- **Time**: the graft places Scud's four start times and its checkpoint
  table and points BEGINNER's record at them; each frame the hook writes
  Scud's amount for the difficulty into `0x106254`, so it is exact at any
  lap count.
- **The tune**: a DSBZ80 of its own (`D2Board::race_music`) loaded from
  Scud's sound ROMs; a DSB2 play of BEGINNER's stream is muted and the
  course's tune played at the DSB2 player's volume (so Daytona's fades
  follow).
- **The pit** (`pit_tables`): the entry zone is the kind 9 bar's outline
  grown 1.5 units (Scud tests a wheel, Daytona the car's centre); the lane
  path is Scud's box 7 path, then a walk on down the lane past Scud's
  exit line, joining the AI line; the boxes are the stops of Scud's eight
  paths; the local paths are BEGINNER's turned to the lane and narrowed
  to its room (BEGINNER NIGHT's lane is 8.5 units wide); **eight exit
  paths**, one per box, give ~3 s of AUTO DRIVE out of the box up to 156
  km/h. Kinds: 9 (the bar) and 10 (paved ground:
  the lane's floor, strips beside the road) `0x8A`, which does not slow a car, 6
  (the pit wall) a wall `0x95`. SUPER BEGINNER has no pit.
- **The road lookup**: cell lists completed (every quad touching a cell
  added after Scud's own entries), triangles flagged as Daytona's, MEDIUM's
  bridge cells kept in both orders and chosen each frame for the nearest
  car's height.
- **The AI** (each frame): MEDIUM's AI a little faster (`AI_PACE`); a car
  in Daytona's "scrape" mode 4 keeps it at most 20 frames
  (`scrape_hold`); AI cars keep 25% of the damage points they gain
  (`keep_ai_damage`). The visibility table is rebuilt at Daytona's width.
- **The LED board** over BEGINNER NIGHT's line: the pack's recorded board
  pieces are replaced each frame by Scud's choice for Daytona's lap
  count (START, n LAPS TO GO, FINAL LAP, GOAL), lit 8 frames, dark 8.
- **After GOAL! in the lane** (`finish_in_lane`): a car that finishes in
  the pit lane, with no wall between it and the lane's middle, is kept
  down the lane's middle until its end. A car that finishes elsewhere with
  a wall between it and its line (BEGINNER NIGHT's apron between the lane
  and the road) is held parallel while that wall lies across its way, and
  leaves through the next opening.

## Try it

In chapter 1b's folder `try`, with the save folder `s` (chapter 3a) and
packs 0-3 made (`--make-scenery N`, [12c](12c-scenery-packs.md); about 45 s
each). `--scud-course N` grafts Scud's course N at Daytona's select;
`--drive 3000` steers from frame 3000 and prints a line every
`M3_DRIVE_EVERY` frames; the last field, `time`, is the race's frames
left.

**MEDIUM: a standing start and three checkpoints.**

```sh
P=1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-7000:gas
rm -rf s_m && cp -r s s_m
M3_DRIVE_EVERY=10 ../build/cab603_headless --scud-course 1 --drive 3000 --save s_m \
  --frames 7000 --shot 3150,3290,4400,6990 --gpu 496x384 --out m1 --no-sound --press $P > m1.txt 2>&1
awk '/^drive/{t=$NF; if (p != "" && t + 0 > p + 0) print $2, p, "->", t; p = t}' m1.txt
```

```text
4390: 2336 -> 3138
5080: 2458 -> 3260
6560: 1790 -> 2592
```

Three times 812 frames added (less the 10 frames between two lines): two
mid-lap checkpoints and the line. In the pictures: at 3150 the car stands
at 0 km/h under the temple's START arch, "3" counting, LAP 1/3; at 3290
still standing; 4400 the rock tunnel at 315 km/h, Scud's MEDIUM map on
the HUD, the flag and arrow on its line; 6990 LAP 2/3 on the cliff road.

**BEGINNER DAY's pit.** A detour into the lane from frame 5500:

```sh
P=1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-8000:gas
rm -rf s_p && cp -r s s_p
M3_DRIVE_EVERY=25 M3_DRIVE_VIA="172,330;186,262;186,200;188,150" M3_DRIVE_VIA_FROM=5500 \
  ../build/cab603_headless --scud-course 0 --drive 3000 --save s_p --frames 8000 \
  --shot 5600,5900,6200,6500 --gpu 496x384 --out p0 --no-sound --press $P > p0.txt 2>&1
grep '^drive' p0.txt | sed 's/ via$//' | awk '{k = $22 " " $28; if (k != lk) print $2, $6 " km/h",
  "lap", $18, "pit", $22, "dmg", $26, "stage", $28, $29, "time", $31; lk = k}'
```

```text
3000: 31361 km/h lap 65535 pit 0 dmg 0 stage 0 (000000) time 3420
4125: 313 km/h lap 0 pit 0 dmg 38 stage 1 (010000) time 2933
5650: 185 km/h lap 0 pit 1 dmg 147 stage 1 (020200) time 1476
5825: 0 km/h lap 1 pit 7 dmg 147 stage 1 (020200) time 3148
5850: 0 km/h lap 1 pit 2 dmg 147 stage 1 (020200) time 3148
6150: 31 km/h lap 1 pit 4 dmg 147 stage 0 (000000) time 3148
6300: 37 km/h lap 1 pit 5 dmg 147 stage 0 (000000) time 3142
6475: 154 km/h lap 1 pit 6 dmg 147 stage 0 (000000) time 2967
6925: 127 km/h lap 1 pit 6 dmg 147 stage 1 (020200) time 2517
```

(Frame 3000's speed is the rolling start's leftover.) Pit phase 1 is the
lane, 7 and 2 the box and the work, 4 out of the box, 5 the AUTO DRIVE
of the exit path, 6 the player's again. The line lies in the lane before
box 0, so the lap and Scud's 1672 frames come as the car stops; the
timer stands still at the box. At the end of the work the damage bytes
go to 00 and the stage to 0: **mended** (`dmg`, the AI's kind of
points, is not what the pit clears). The car is handed back at 154
km/h. The pictures: 5600 down the lane at 258 km/h; 5900 the crew
changing wheels, BEST LAP; 6200 backing out at 30 km/h on Scud's bridge;
6500 AUTO DRIVE at 155 km/h. (By 6925 the autopilot has scraped the lane
wall: the test tool's, not the game's.)

**BEGINNER NIGHT's LED board.** A first run finds the frames where the
lap count turns:

```sh
P=1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-9000:gas
rm -rf s_n && cp -r s s_n
M3_DRIVE_EVERY=2 ../build/cab603_headless --scud-course 2 --drive 3000 --save s_n \
  --frames 9000 --no-sound --press $P > n1.txt 2>&1
grep '^drive' n1.txt | awk '{if ($18 != l) print $2, "lap", $18; l = $18}'
```

```text
3000: lap 65535
3620: lap 0
5440: lap 1
7324: lap 2
```

Then pictures 60 and 52 frames before each:

```sh
rm -rf s_n && cp -r s s_n
../build/cab603_headless --scud-course 2 --drive 3000 --save s_n --frames 7300 \
  --shot 3500,3508,5380,5388,7264,7272 --gpu 496x384 --out n2 --no-sound --press $P > /dev/null 2>&1
magick n2/f0{3500,5380,7264}.png +append a.png; magick n2/f0{3508,5388,7272}.png +append b.png
magick a.png b.png -append board.png
```

In `board.png` the board over the line reads START (lit at 3508), "3 LAPS
TO GO" (lit at 5380) and "2 LAPS TO GO" (lit at 7264), dark in the other
picture of each pair: Scud's blink, naming the lap about to begin.

## What went wrong

!!! example "Cars stopping dead: triangles"
    Daytona's road walk tests a quad's third edge only when its attribute's
    bit 0 is clear; all of Daytona's triangles, and only they, have it. The
    graft wrote the same byte everywhere, so on a Scud triangle the walk
    left through the empty edge, the lookup failed and the car dropped and
    stopped. Triangles now get Daytona's bit.

!!! example "MEDIUM's bridge"
    MEDIUM's road passes over itself (road at y 95-100 over road at 0-3),
    and Daytona's flat walk takes the first island in a cell's list that
    holds the point: with Scud's order the car fell from the bridge, with
    the upper first it crashed under it. The graft keeps those cells' lists
    in both orders and writes, each frame, the order for the car nearest
    the cell.

!!! example "AI cars stopping: holes in the road lookup"
    At EXPERT's kink, stuck AI cars' heights jumped by 18 frame to frame: a
    car's y is the mean of its four wheels, and a wheel whose lookup fails
    gets -0.1. The wheels stood on quad 217, but Scud's list for that cell
    did not hold it: Scud's cell lists are not complete covers (Scud's own
    walk copes; Daytona's has no fallback). Every quad touching a cell is
    now added after Scud's own entries. EXPERT's stops: 34 to 8.

!!! example "The AI cars blinking"
    Near cars appeared and vanished. The visibility table was Scud's,
    copied as it was, but its rows were read at Daytona's width after the
    graft had scaled the section numbers: askew from row 1 on. The rows are
    now made again at Daytona's width (only more cars drawn, never fewer).
    Car-frames drawn near the player on MEDIUM: 1421 to 15122.

!!! example "No run-off; then a pit wall driven through"
    Every Scud kind but road and kerb was first made Daytona's wall:
    nowhere to run wide. Scud itself, its pack run steered off the line,
    showed kinds 2 and 10 as run-off (about 100 km/h) and kind 5 a wall;
    they became `0x8A` and `0x95`. Kind 6 went with the run-off too, until
    the maintainer drove through BEGINNER NIGHT's pit wall: Scud holds its
    car there, so 6 is a wall again.

!!! example "The grass that did not slow, and a table too short"
    A player found the run-off did nothing: 342 km/h held with four wheels
    on it. `0x8A` was the wrong kind; Daytona's grass is `0x92`. That one
    had hung MEDIUM when first tried, and was left. The hang was a
    BEGINNER-only effect looking a car's segment up in a table of one-byte
    limits that ends at 200: MEDIUM has 534 segments, so the walk never
    ended (`core/tools/dev/fn.py 0x470d4`). The graft now takes the effect
    out on Scud's courses, and kind 2 is grass. Kind 10 was made grass with
    it, until the maintainer was called off the road on BEGINNER NIGHT's
    strip beside the pit lane: Scud's own car speeds up there, so 10 is
    paved, `0x8A`, everywhere.

!!! example "The blue gaps"
    The first packs' runs held the gas without steering; Scud's car hit the
    walls and crawled, under one lap. Daytona's camera was hundreds of
    units from any recorded sample and the scenery all blue. The pack runs
    are now steered round Scud's own AI line ([12c](12c-scenery-packs.md)).

!!! example "Yellow streaks"
    See-through yellow panels and a white beam beside the road were Scud's
    **sun flare**, drawn in priority-3 viewports over everything, recorded
    as scenery. The recorder now takes nothing from a priority-3 viewport.

!!! example "Laps and the start"
    Every course rolled 8 laps, Daytona BEGINNER's. With MEDIUM and EXPERT
    made standing by ADVANCED's start record, ADVANCED's grid held only 20
    cars: the other 20 sat on them, Daytona's push between two cars made
    the player's place NaN, and the NaN passed the pit zone's test (PIT
    WORK at the green). The grid is now written to Scud's pattern for 40
    cars.

!!! example "Out of time"
    On a Scud course the player ran out of time: Daytona added its own
    BEGINNER amount at its own checkpoints. The graft now carries Scud's
    times and checkpoints, and the hook writes Scud's amount each frame.
    (Scud has a second bonus, set only after the line is crossed
    backwards; Daytona's cars cross it forwards, so it is not copied. It is
    not the mirror mode's either: [12g](12g-special-cars.md).)

!!! example "Pit: spinning in the lane, AUTO DRIVE on and on, walls at the box"
    The first graft had no pit zone: the car entered the lane at 270 km/h
    and hit its wall. With the tables in place, AUTO DRIVE ran ~500 units
    past the lane's end (Daytona hands back only at the path's last
    segment): the exit path was cut short. Then the hand-back at 4 km/h left
    the player spinning the wheels; at the maintainer's request, eight exit
    paths now give ~3 s of AUTO DRIVE. On BEGINNER NIGHT the car hit the
    walls going into its box: BEGINNER's local paths swing 5-6.6 units
    across, its lane has 6 of room: they are scaled to it.

!!! example "Daytona's pit lane on the final lap"
    Finishing a race in the pit lane (BEGINNER DAY's line lies in it),
    the car was drawn sideways through the pit wall onto the road: after
    GOAL! Daytona eases the car back to the AI line, which on its own
    course is open ground. A car finishing on lane ground is now kept down
    the lane's middle to its end.

!!! example "BEGINNER NIGHT: scraping the pit wall after GOAL!"
    BEGINNER NIGHT's pit has a narrow walled lane and, between it and the
    road, a wide apron of the same ground, then the wall that separates
    the pit from the road. A car finishing on the apron was taken for one
    in the lane and steered at the lane through the wall between, while a
    car finishing beside the pit-to-road wall was eased into that wall by
    the game. Both scraped along it at 75-100 km/h. Now the lane is only taken
    with no wall in the way, and a car with a wall between it and its line
    runs parallel to the pit exit's opening (`M3_PRINT_LANE` prints when).

!!! example "The LED board's letters broken, then a lap behind"
    BEGINNER NIGHT's board blinks in Scud, lit 8 frames and dark 8; both
    were kept as still objects and drawn together, fighting in depth. Blinking
    nodes are now found on load and played by the playhead. Then the board
    read "2 LAPS TO GO" as the last lap began: it showed the recorded run's
    lap. Scud's own rule (laps done, plus one past half a lap) now chooses
    the pieces for Daytona's count, FINAL LAP and GOAL included, which the
    recording never had.

!!! example "AI cars at EXPERT's last corner, and its second crash place"
    With Scud start: Rolling, every AI car hit the wall of the bend into the
    Bull Ring before the green: the rolling grid sat before the bend. It now
    starts after it. Elsewhere on EXPERT the whole field crashed at one
    left-hander each lap: a wheel on a wall polygon put each car in
    Daytona's "scrape" mode, where its wheel turns at most 3 a frame, and it
    ran straight on. The mode is now held at most 20 frames: hits 51 to 17
    a run.

!!! example "MEDIUM's AI slow; AI cars smoking"
    MEDIUM's AI was as fast as Scud's own, but Daytona's car is faster on
    Scud's courses than Scud's car: tops, targets and gain raised a little
    on MEDIUM only. On EXPERT many AI cars smoked: Daytona's damage from
    car-to-car contact, made frequent by a crowded field. AI cars now keep
    25% of the points they gain.

!!! example "The player's car floating down a hill"
    Where BEGINNER DAY's road falls steeply the player's body hung far over
    its wheels. Daytona keeps the sprung body within a limit of the road,
    but takes the road's height from the frame before: harmless on its own
    gentle courses, 0.4 units on Scud's fall. The graft applies the same
    limit again after each frame, against the road the car is on now
    (`hold_body`). `M3_DRIVE_SPRINGS=1` with `--drive` prints the springs.

!!! example "EXPERT's blue block before the line"
    For ~20 frames a lap a band of flat blue crossed the street's far end:
    MEDIUM and EXPERT start standing past the line, and the pack run left
    for the pit before passing that stretch on the racing line. Their runs
    now go round once more after the pit.

!!! example "MEDIUM's spin at the wall"
    Brushing the wall before the temple stopped the car and spun it round:
    Daytona's car-body test had graded it a hard crash. A wall polygon's
    attribute says which of its edges is the face (a bit per edge that
    borders only walls); the graft wrote none, and where Scud's wall steps
    back, in a fan of triangles, the test took the wrong edge for the wall
    line. Each wall polygon now gets the face bits Daytona's own walls
    follow (checked on all of PE's).

!!! example "Signs the car drove through"
    Scud's roadside signs are loose bodies that every car knocks about. The
    scenery pack had only recorded them, as Scud's own cars left them: the
    player's car went through, and some flew off by themselves, in silence.
    `src/games/scud/scud_signs.*` now reads their places and shapes from the
    player's Scud ROM when the course is grafted, moves them as rigid bodies
    against Daytona's cars, and plays Scud's own three hit sounds.

!!! example "The Hornet"
    PE's special car showed only wheels and driver on Scud's courses: its
    body hangs in PE's fence range, which a pack drops; viewports holding
    the player's car now keep it. Its tyre smoke and hard steering were
    checked against MAME, replaying our autopilot's steering: the game's
    own, on Daytona's courses as on Scud's.

## Where the detail is

TECHNICAL.md 15: "The HUD map", "Lighting and fog", "Laps, with a test
autopilot", "The blue gaps", "Yellow streaks", "Seen in the window", "The
AI cars blinking", "Off the road: Scud's run-off was made a wall", "Where
Scud's odd kinds lie", "Kind 6 is a wall", "AI cars stopping", "What
stopped them: holes in the road lookup", "Scud's own race tune",
"Checkpoints and time", "Scud's second time bonus", "Scud's pits",
"Daytona's pit, and the graft's pit for Scud's courses", "The pit mends
the car", "Daytona's pit lane on the final lap", "Laps and the start on
Scud's courses", "The START board", "The lap board follows Daytona's
laps", "AI cars at EXPERT's last corner", "MEDIUM's AI cars slow",
"EXPERT's second crash place", "EXPERT's blue block before the line",
"MEDIUM's spin at the wall before the line", "AI cars smoking on EXPERT",
"The cars lift over Scud's bumps",
"The Hornet's body on Scud's courses", "The Hornet's handling is the
game's own"; `src/games/scud/scud_graft.cpp` (`rules`, `pit_tables`,
`complete_cells`, `levels`, `scrape_hold`, `hold_body`, `keep_ai_damage`,
`finish_in_lane`, `lap_board`), `src/games/daytona/drive.h`.
