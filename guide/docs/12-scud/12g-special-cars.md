# 12g. Special cars and the mirror courses

## What you will learn

- Two of Scud Race Plus's hidden extras, found by the maintainer's memory
  of the arcade and then in Scud's program: START held at the course
  select gives a course in **mirror**, and on SUPER BEGINNER START held at
  the car select gives a **special car** (a bus, a tank, a cat or a
  rocket car).
- That Scud's "reverse" is a **mirror** of the picture and the steering,
  not a reversed course, and how we mirror Daytona's race the same way.
- How the specials became Daytona's: the toy drawn for the player's car,
  Scud's chase camera, and each special's **START action** (the rocket's
  boost, the tank's shell, the bus's horn, the cat's meow), measured in
  Scud and rebuilt with Daytona's own crash flip.

It builds on [12d](12d-course-select.md) (our select), [12f](12f-super-beginner.md)
(the toys recorded by the pack) and [12e](12e-race.md).

## How the hardware behaves

**Mirror.** On Scud's course select, START held as the accelerator
decides sets a flag (`0x1051A4`; routine `0x2BB30`), cleared at the race
start's reset. A run with it and one without, side by side:

- **The world is unchanged**: the cars stand at the same places at the
  same frames, the grid, the AI and the times all the same.
- **The picture is mirrored** left to right, the player's car and the
  HUD's course map too; the HUD's text is not. On the select only the
  five course maps flip.
- **The steering is turned round** (`0x230B0` negates the wheel's word),
  so a right turn on screen is a right turn on screen.
- Other readers swap some left / right sounds and mirror SB's pin map.
  Scud's second time bonus (`0x1051AC`) is **not** this mode's.

**Special cars.** On SB, START held through the car select's decision:
the 911 card gives the **bus**, the F40 the **tank**, the VIPER the
**cat**, the McLaren the **rocket car** (the select hides the car's
picture and shows "?"). The player's car block holds it: byte `+5` 0 bus,
1 cat, 2 tank, 3 rocket, with `+1` set. The bus, tank and rocket are the
AI toys' own models; the cat is the room cat's running poses, scaled
down, stepped by distance. Scud's chase camera sits farther back for the
bigger ones (the bus 4.2 up, 7.9 behind).

**START in the race** (Scud's program, START pressed against a run
without):

| Special | START | Scud's code |
|---|---|---|
| rocket | a boost: 3 a race, 171 frames each, the drive force doubled; a flame from the nozzle | `0x1C2A0`, flame `0x31994` |
| tank | a shell: one at a time, 57 frames' reload and life, ~2.41 units a frame ahead, a little gravity; the hit car flips; hit counters by kind in the HUD's bottom row | `0x4EA9C`-`0x4EEC4`; reach by kind at `0x7E910` |
| bus | the horn, every 57 frames while held | `0x34AC4` |
| cat | a meow, likewise | `0x34AC4` |

The boost is **acceleration**, not a higher top speed. Sound commands go
to Scud's sound board as `A0 XX XX` (horn `A0 12 18`, meow `A0 11 70`,
fire `A0 12 26`, hit `A0 12 27`, boost `A0 12 23`).

**Daytona's crash flip**, used for the tank's hit: a car's place stays on
the road; the flight is one of 26 **canned clips** (lift and three angles
a frame) played over the car's drawing. A hard wall hit (car `+0` bit
`0x08000000`) at 150 km/h or more starts a flip with smoke and a crash
sound; AI cars drive on after it.

## How we found it out

1. **The maintainer's report** (START with the accelerator on the course
   select; START on SB's car select) gave the places to look.
2. **Runs with and without START**, main RAM saved (`M3_RAM_AT`) and
   compared, gave the flag and the car block's bytes; a whole-program
   listing searched for the flag's address (`-0x2E5C(r13)`) gave its
   readers; `--gpu` shots showed what each does.
3. **The specials' models**: the pack's recorder run with START held at
   each card, the player's car recorded as a toy (`M3_PRINT_SPECIAL_MEM`,
   `M3_PRINT_SPECIAL_CAM` for the chase camera).
4. **The actions**: RAM compared over the press, `M3_RAM_WATCH` on the
   changed bytes, `fn.py --set scudplus` on the routines
   (`tools/dev/program_map.csv`); Scud's sound board run alone
   (`M3_SOUND_ALONE`) to hear each command.
5. **The flip**: Daytona's attract demo, where a car hits the oval's wall
   and turns over, watched frame by frame.

## Our design and code

**Mirror** (`Hook::choose(n, mirror)`, `Hook::mirrored()`, `Scene::mirror`):

- On our select START held at the pick picks mirrored; while held, the
  cards' map bands flip and the panel reads MIRROR. START never picks by
  itself.
- The race underneath is the same race: `Hook::inputs()` turns the wheel
  round (0x100 - a) before Daytona reads it.
- The renderer negates x in the projection for the world's viewports
  (priority under 3) and turns layer 0 below the 3D round (SB's sky
  too); of the HUD's viewports only the course map flips, about its own
  middle; Daytona's HUD text and our pin map's letters stay readable (the
  pin map's columns turn round).
- The window swaps left and right in the board's sound for the race
  (Scud swaps only a few effects; for headphones the whole mix).

**Specials** (`Hook::special`, `special_now`, `special_drawn`):

- START held on the last frame of Daytona's car select, on SB grafted:
  EASY the bus, NORMAL the tank, HARD the cat, SPECIAL the rocket (Scud's
  left-to-right order). The car select's red frame turns **blue** while
  START is held (our sign that something is asked).
- SB's pack records each special from four more Scud runs (one per card),
  the cat's poses as a cycle, Scud's chase camera per special, and from
  the tank's and rocket's runs the **shell** and the **flame**.
- The walker draws the player's car as the special (on the node with
  its own matrix at the car, so once), hides Daytona's body and wheels,
  and in chase views moves the eye to Scud's place for that special.
  After GOAL! Daytona's orbit is widened for the special's size.
- **The actions** (`Hook::specials`, each frame after the board's): the
  rocket adds 0.0025 a frame to the speed with the velocity scaled alike
  (three boosts, up to 350 km/h); the tank's shell flies by Scud's numbers
  and a hit sets Daytona's flip bit on the AI car (its speed halved four
  frames later), counted by the toy the car is drawn as, with Scud's
  reach per kind (the bus 5 units); horn and meow every 57 frames. Each
  sends Scud's command to **Scud's own sound board**, run alone beside
  Daytona's (`D2Board::special_sounds`) and mixed at the effects' volume.
- The tank's hit counters: Scud's row (icons, digits, "10 X", "5 X",
  "1 X") recorded from the tank's own run, drawn with our counts once
  the race view is up.
- In the window, the action **Special** (pad X) holds the cabinet's
  START during a race.

## Try it

In chapter 1b's folder `try`, with the save folder `s` (chapter 3a) and
packs 0 and 4 ([12c](12c-scenery-packs.md)).

**A mirrored race.** `--mirror` picks the course mirrored:

```sh
P=1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-4000:gas
for m in plain mirror; do
  rm -rf s_$m && cp -r s s_$m; f=""; [ $m = mirror ] && f=--mirror
  M3_DRIVE_EVERY=500 ../build/cab603_headless --scud-course 0 --drive 3000 $f --save s_$m \
    --frames 4000 --shot 3600 --gpu 496x384 --out mi_$m --no-sound --press $P > mi_$m.txt 2>&1 &
done; wait
grep -h '^drive 3500' mi_plain.txt mi_mirror.txt | cut -c1-55
magick mi_plain/f03600.png mi_mirror/f03600.png +append mirror.png
```

```text
drive 3500: (157.3, 18.5, 384.3) 274 km/h point 333/366
drive 3500: (157.3, 18.5, 384.3) 274 km/h point 333/366
```

The same place and speed: the same race underneath. In `mirror.png` the
bridge, the buildings, the car (its SCORPIO lettering backwards) and the
course map are flipped; LAP, POSITION and the speed read normally.

**The four specials.** START held from 1500 through the car select, the
wheel at four places:

```sh
for w in 00 80 b0 ff; do
  rm -rf s_sp$w && cp -r s s_sp$w
  ../build/cab603_headless --scud-course 4 --drive 3000 --save s_sp$w --frames 3800 --shot 3800 \
    --gpu 496x384 --out sp$w --no-sound \
    --press 1300:coin,1400:start,1500-1560:start,1500-2100:start,1900-2100:a0=$w,2200-2260:start,2900-3800:gas \
    > /dev/null 2>&1 &
done; wait
magick sp{00,80,b0,ff}/f03800.png +append specials.png
```

`specials.png`: the bus (faces in its back window, AM2 on its plate),
the tank (its driver in a helmet, and the hit counters' row along the
bottom: three icons, 00 00 00), the cat running, the rocket car; each
framed from behind as Scud frames it.

**The tank firing.** START pressed every 60 frames in the race;
`M3_PRINT_SHELL=1` prints the shells and hits:

```sh
S=$(for f in $(seq 3400 60 4800); do printf ',%d-%d:start' $f $((f + 3)); done)
rm -rf s_t && cp -r s s_t
M3_PRINT_SHELL=1 ../build/cab603_headless --scud-course 4 --drive 3000 --save s_t --frames 4900 \
  --shot 4900 --gpu 496x384 --out tk --no-sound \
  --press "1300:coin,1400:start,1500-1560:start,1500-2100:start,1900-2100:a0=80,2200-2260:start,2900-4900:gas$S" > tk.txt 2>&1
grep -c 'shell from' tk.txt; grep 'hit car' tk.txt
```

```text
24
special f3653: shell hit car 2 at 268 km/h, 2.06 away
special f3717: shell hit car 3 at 271 km/h, 3.78 away
special f3761: shell hit car 3 at 44 km/h, 0.60 away
special f3881: shell hit car 1 at 292 km/h, 1.20 away
special f4330: shell hit car 8 at 269 km/h, 4.43 away
special f4373: shell hit car 8 at 43 km/h, 2.76 away
```

24 shells, 6 hits. Cars 3 and 8 are buses (hit up to 4.4 units away: a
bus's reach is 5), car 2 a tank. `tk/f04900.png` shows the row: rocket
cars 00, tanks 01, buses 04; car 1's kind is not one Scud counts.

## What went wrong

!!! example "\"Reverse\" was a guess"
    The maintainer remembered START on the select as Scud's reverse
    courses, and Scud's second time bonus, given only after a backward
    crossing of the line, looked like its sign. Two runs side by side showed
    the world, the cars and the times unchanged, and only the picture and
    the steering mirrored: no reverse tables exist. The bonus is something
    else.

!!! example "START could not be held into a select"
    In the window the pad's Start was a short pulse when tapped and opened
    the pause menu when held, so neither extra could be reached. On a
    select (PE's game mode `0x0D`) a Start pressed is now held until the
    button comes up, with no pause ([7a](../7-controls/7a-inputs.md)). On
    our select, a tap of START
    picking a course confused players: only the accelerator, Enter, A or
    the time picks.

!!! example "The special drawn twice"
    The rocket car showed a second one at a right angle, the cat too: three
    display-list nodes sit at the player's car (the body, one placed by a
    translation alone, one beside it), and whichever came first carried
    the special. It now goes only on a node with its own matrix within 0.2
    of the car's place.

!!! example "Toys lost in the flip and after the finish"
    A car hit by a shell turned back into Daytona's stock car while it
    flew: the toy was matched within 2 units of height and the flip lifts
    the body 3.6. The match now reaches 8 above. And past the line the
    player's special became Daytona's car: the race modes ended at GOAL!;
    the special is now drawn to the attract.

!!! example "The hit counters over the GENTLEMEN screen"
    The tank's row showed from the car pick. It now waits for the race
    view's first frame (PE's mode 0x0f, submode 6).

!!! example "The buses' hit boxes too small"
    The shell took one reach for every car. Scud keeps one per kind: a bus
    5 units, a tank 2.5, the rocket car 1.5, the cat 1. Taken from Scud's
    table, the buses are hit as the maintainer expected.

!!! example "The camera inside the bus after the finish"
    After GOAL! Daytona's camera circles its car 1.6-5 units away; the bus
    is 9.6 long. Our in-car rule (nothing drawn within 3) and the chase
    rule (Scud's place, from 3 to 12) made it vanish and jump. After the
    race the eye is now pushed out along its line, never nearer than the
    special's own chase distance.

## Where the detail is

TECHNICAL.md 15: "Scud's reverse courses and special cars", "Scud's
'reverse' is a mirror", "The mirror race in the graft", "SB's special
cars in the graft", "SB's special drawn twice", "SB's special: the car
select's frame blue", "The specials' START actions", "Daytona's crash
flip: a recorded clip drawn over the car", "The specials in Daytona's
terms", "The specials' START actions built", "The specials' checks",
"The goal's orbit round a special car", "The rocket's flame and the
tank's shell recorded", "The tank's hit counters", "Toys kept in the flip
and after the finish", "The tank's hit counters wait for the race", "The
shell's reach by the hit toy"; `src/games/scud/scud_graft.cpp`
(`Hook::specials`, `choose`, `mirrored`), `src/games/daytona/race_extras.cpp`
(`RaceExtras::draw_toy`), `src/games/daytona/dome.cpp` (`ToyRecorder`).
