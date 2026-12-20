# 12f. SUPER BEGINNER's bowling and toys

## What you will learn

- What makes Scud Race Plus's SUPER BEGINNER more than a road: a
  **bowling game** played with the car (a lap is a ball), a **toy room**
  with a cat chasing a rat, and **toy opponents** (tanks, buses, a rocket
  car) in place of race cars.
- How each was found in Scud's program and memories, and rebuilt **in
  Daytona's race**: the bowling ours (our physics and scoring, Scud's pin
  map), the cat and rat played on the game's clock, the toys recorded by
  the pack and drawn where Daytona's AI cars are.
- Why some of it needed care: a toy taking a smoke puff's matrix, a car
  Daytona leaves out of a picture, a tune carried over the selects.

It builds on [12c](12c-scenery-packs.md) (the packs: objects, playhead,
moving and still) and [12e](12e-race.md) (the race on a grafted course).

## How the hardware behaves

**The bowling game** (Scud's program; addresses in `program_map.csv` as
`sb_*`):

- Ten pins, model node `0x4A518`, in a triangle at x -127.5 .. -136.5,
  z 130-160 (3 units across, 10 along), across the road on the oval's
  straight. A pinsetter holds them up (drawn at y 22.9) and lowers them to
  the floor as the player's car comes near, lifts them after.
- Each pin has a record (`0x151000`, 0x5C bytes: state, position,
  velocity, angles, a rotation). The hit test: six spheres per pin against
  a sphere at the car's place; a hit pushes the pin.
- **Each lap is one ball**, two laps a bowling frame: pins hit are counted;
  ten is a STRIKE, else "PIN LEFT n"; a ten-frame score with strikes'
  and spares' bonuses. Only while the lap is at most 20.
- A **pin map** on tile layer 1 (9x9 tiles at column 1, row 32: a lane
  picture, a ring tile for each pin standing), shown only from about 190
  frames before the pins are reached to a few hundred after.
- After a strike, six nodes, the letters **S T R I K E**, hop and turn over
  the lane for about 1430 frames.

**The room's animals.** A **rat** (8 poses, one a frame) and a **cat** (24
poses), running one path round the whole room, on and off the road, the
cat about 30 frames behind the rat. They are on **the game's clock**, not
the player's: steer elsewhere and they run the same path frame for frame,
crossing in front of the player only when the two meet.

**Toy opponents.** Scud's car block byte `+5` is the car's kind: 4 the
player, 8 a tank (11 cars), 9 a bus (5 cars), 0x0A the rocket car (19),
and three small cars (0x0C, 0x0E, 0x0F). Each game draws a car as a few
display-list nodes under one viewport, with the car's world matrix:
Daytona its stock car body, wheels and a flattened shadow; Scud the toy's
parts. Scud places the bus by its front axle.

**The music.** SB's race tune is Scud's tune 4 on its DSBZ80.

## How we found it out

1. **The pins**: Scud's steered pack run of SB, main RAM saved at frames
   (`M3_PACK_RAM_AT=F,..`), a node's objects' world places
   (`M3_PRINT_NODE`), `M3_RAM_WATCH` and `fn.py --set scudplus` on the pin
   records.
2. **The strike's letters**: a strike forced in Scud's own run (debug
   `M3_PACK_POKE`: the ten pin states set to "down" before Scud counts the
   ball) and the objects listed near the deck (`M3_PRINT_NEAR=X,Z,R`): six
   nodes seen only then.
3. **The pin map**: a `.pic` of the pack run and `M3_PRINT_TILE` (the
   frames where a block of a tile map changes) gave its tiles and when
   Scud shows it.
4. **The cat and rat**: a per-node summary of the moving objects
   (`M3_PRINT_OBJECTS`, with each node's x / y / z range) and
   `M3_PRINT_NEAR`; a second run with the player steered 10 units off
   gave the same path frame for frame: the game's clock.
5. **The toys**: `M3_PRINT_PATH` (the display-list nodes above a static
   node) on frames of both games; Scud's kinds from the car blocks.

## Our design and code

**The bowling** (`src/games/scud/scud_bowling.*`, our own code modelled on
Scud's behaviour; the AI cars pass through as in Scud):

- Pins drawn from the pack's memories at our own world matrices
  (`RaceExtras::objects`), the pack's recorded pins hidden.
- Physics: a pin is 3 spheres on its axis and a ring of 4 at its foot;
  gravity, 4 steps a board frame, impulses with friction against the
  deck, between pins and against Daytona's car (3 spheres along its
  heading). An arcade touch: a hit pin leaves at least 1.1x the car's
  speed.
- The pinsetter: pins lowered as the car comes within 110 units; the
  ball ends when the car is 60 away and the pins still; pins not upright
  or moved 2 units are down; then the standing ones lifted and the fallen
  swept away.
- Ten-pin scoring (`score_of`, 14 cases tested), and our overlay
  (`draw_hud`): Scud's own pin map art (kept in the pack at the making),
  FRAME and SCORE beside it, "STRIKE!", "SPARE!", "n PINS LEFT",
  "GUTTER" or "MISS" in the middle, shown only from the pins lowering to
  their lifting, inside the arcade's 496 columns so the wide HUD moves it
  with the rest.
- STRIKE in 3D: the six letter nodes from the pack's memories, hopping
  every 55 frames, facing the coming car.

**The cat and rat** (`ScenerySource::track`, `DomePack::track_*`): the
pack run records their nodes and world matrices every frame as a
**track**, near cars too; on load the track's loop is found (frames 122 and
6170 stand at the same places); each board frame adds the track's frame
to the scene, wherever the camera is.

**The toys** (`ToyRecorder` in `dome.cpp`; `RaceExtras` in `race_extras.cpp`):

- Recording: each frame each object goes to the nearest Scud car within
  5 units; for a car in view and alone, its parts' matrices relative to
  its body are kept as its kind's, the nearest sighting to the camera
  winning (a hopping toy taken on the ground). SB's pack run brakes to a
  stop from frame 9000 to 10800 so the leaders come round past it.
- Drawing (only on SB): a display-list node whose matrix puts it at one of
  Daytona's AI cars is not walked; at its body's node, the toy of Scud's
  car with the same number is walked from the pack, each part at its
  recorded matrix times Daytona's car's. A toy goes where Daytona's car
  goes, with its turns, its level of detail and its visibility. The
  player's car stays Daytona's (or a special: [12g](12g-special-cars.md)).
  Daytona's physics and sizes are unchanged.

**The music**: Scud's tune 4 for the race ([12e](12e-race.md)); the graft
also silences Daytona's selects stream, and the window carries our
select's Scud tune over Daytona's car and AT/MT selects at that stream's
level.

## Try it

In chapter 1b's folder `try`, with the save folder `s` (chapter 3a) and
SUPER BEGINNER's pack (`--make-scenery 4`, [12c](12c-scenery-packs.md)).

**Balls bowled by the autopilot.** `M3_PRINT_BOWLING=1` prints each
ball:

```sh
P=1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-9000:gas
rm -rf s_b && cp -r s s_b
M3_PRINT_BOWLING=1 ../build/cab603_headless --scud-course 4 --drive 3000 --save s_b \
  --frames 9000 --no-sound --press $P 2>&1 | grep bowling
```

```text
bowling frame 3499: ball 1, 7 down, 3 left
bowling frame 4499: ball 2, 0 down, 3 left
bowling frame 6053: ball 3, 4 down, 6 left
bowling frame 7189: ball 4, 0 down, 6 left
bowling frame 8661: ball 5, 4 down, 6 left
```

The first ball comes in the rolling start. The autopilot follows AI line
0, which passes beside the edge pins on a second ball: those zeros are
real gutters. The same numbers come every run.

**The game on screen**, and a strike: `M3_BOWLING_KNOCK=1` (debug) knocks
every pin over as it lands:

```sh
rm -rf s_b && cp -r s s_b
../build/cab603_headless --scud-course 4 --drive 3000 --save s_b --frames 4000 \
  --shot 3200,3440,3480,3540,3800 --gpu 496x384 --out b4 --no-sound --press $P > /dev/null 2>&1
rm -rf s_k && cp -r s s_k
M3_PRINT_BOWLING=1 M3_BOWLING_KNOCK=1 ../build/cab603_headless --scud-course 4 --drive 3000 \
  --save s_k --frames 4400 --shot 3540,3700,4000,4400 --gpu 496x384 --out k4 --no-sound \
  --press $P 2>&1 | grep bowling
magick b4/f0{3200,3440,3480,3540,3800}.png +append r1.png
magick k4/f0{3540,3700,4000,4400}.png +append r2.png
magick r1.png r2.png -gravity west -append sb.png
```

```text
bowling frame 3505: ball 1, 10 down, 0 left
```

In `sb.png`, top row: AUTO DRIVE in the rolling start with Scud's pin map
(ten rings), FRAME 1, SCORE 0 at the left; the lane, the count 3 and 2
over the kitchen; after the ball, SCORE 7 and three rings left; at 3800,
the lap on, the overlay gone. Bottom row: "STRIKE!" and SCORE 10; the
toy room's START arch; the piano; a bus with faces in its windows beside
the car and FRAME 2 as the deck comes round.

**The cat and rat**, met on the left straight:

```sh
rm -rf s_c && cp -r s s_c
M3_PRINT_TRACK=1 ../build/cab603_headless --scud-course 4 --drive 3000 --save s_c \
  --frames 4300 --shot 4215,4230,4245,4260 --gpu 496x384 --out cr --no-sound --press $P > cr.txt 2>&1
grep -m1 '^track:' cr.txt
magick cr/f0{4215,4230,4245,4260}.png +append cr.png
```

```text
track: 8109 frames, loop 122-6170 (ends 0.0 apart)
```

In `cr.png`: at 4215 the cat ahead by the staircase, a toy tank and a
bus, the white rocket car on the left; at 4230 the rat running across in
front of the car; at 4245 the cat leaping over it; at 4260 gone, the tank
and bus ahead.

## What went wrong

!!! example "The cat never crossed the road"
    The maintainer saw the cat only far off, running round the house. The
    pack dropped objects within 8 units of a car (the rat crossing in front
    of Scud's cars was taken for one), and moving objects were played by
    the playhead, tied to where Scud's car was, not by the clock. They are
    now a track of their own, played by the board's frame.

!!! example "Buses popping in and out"
    A recorded Scud bus came and went: Scud's own toys near the road were
    objects in the pack. With the toys drawn on Daytona's cars, a near toy
    still vanished for 1-5 pictures six times a race: Daytona leaves a car
    out of its display list when its middle is just behind the eye or at
    the view's edge, where a stock car is unseen but a long bus is not. A
    toy now stays at its car's place for up to 8 pictures within 40 units.
    Kind 9, the bus, was at first recorded as scenery: its nodes lie inside
    the sea's culling range, and SB has no sea; the range is left out of
    SB's run.

!!! example "Toys turning and jumping"
    Some toys flicked between two headings or jumped a unit in height for a
    picture. The toy went on the first rigid display-list node near the
    car, and Daytona's smoke and dust puffs are rigid nodes near the car,
    often listed before the body. Only a node within 0.08 of the car's
    place (the player's 0.13: its body shakes) and at its body's height
    carries the toy now: yaw jumps over 15 degrees in a race, 531 to 0.

!!! example "Daytona's tune over the selects"
    A "Daytona-sounding" tune from our select through the race start was
    Daytona's own selects stream, started before the graft and playing on.
    The graft now swaps that stream silent too, and our select's Scud tune
    is carried over the car and AT/MT selects at the stream's own level.

!!! example "The pin map from the select on"
    Our overlay showed at the selects and all lap long. It is now shown
    only from the pins lowering to their lifting, as Scud shows its own.

!!! example "SB's slow second race"
    Twice the maintainer's second SUPER BEGINNER race fell to single-digit
    frame rates. Not SB at all: the recompiler kept its compiler's working
    data, ~340 KB a block, 20 GB after 16 minutes, and it showed on
    whatever course was raced once enough code was translated. Found from
    the maintainer's F10 dumps ([4b](../4-recompiler/4b-threads-memory-kept.md)); the
    slow-play report (`<save>/slow.log`) came out of it.

!!! example "AI toys passing through each other"
    Seen with buses and karts. Daytona's AI cars pass through each other on
    its own courses too, unnoticed between identical stock cars. Left as
    the game's (the maintainer's decision).

## Where the detail is

TECHNICAL.md 15: "SUPER BEGINNER's bowling game in Scud's program", "The
bowling game in Daytona", "SUPER BEGINNER's cat, bus, music", "SUPER
BEGINNER's music", "SUPER BEGINNER's pin map", "SUPER BEGINNER's cat and
rat", "Packs ready are loaded at once", "Toys kept", "Do the toys
collide?", "The toys turning and jumping", "Toy sizes", "SUPER BEGINNER's
toy opponents", "SB's slow second race and the slow-play report";
`src/games/scud/scud_bowling.*`, `src/games/daytona/dome.cpp` (`ToyRecorder`,
`find_track_loop`), `src/games/daytona/race_extras.cpp` (`RaceExtras`: the toys drawn in the
cars' place, `viewport_end` the toys kept).
