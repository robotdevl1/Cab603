# 12d. Our course select

## What you will learn

- How a player chooses one of Scud Race's five courses in Daytona USA 2:
  **our select drawn over Daytona's own**, which keeps running underneath
  with its timer, digit, panel and intro.
- What of Daytona's select is hidden (cards, lap badges, the red bracket,
  the checker and the turning car) and how the pieces were found, layer by
  layer and node by node.
- How Scud's **course pictures** (photos and cards) are made from the
  player's ROMs, and how the lit course's photo fills the picture behind.
- How the wheel lights a course **by its place**, as Daytona's select reads
  it, and how the pick passes Daytona's select on BEGINNER.
- What follows the pick: "course decided", the **map** that flies to the
  car select's corner, Daytona's announcer calling the Scud course, and
  Scud's select tune.

It builds on [12b](12b-graft.md) (the graft, made onto Daytona's BEGINNER),
[12c](12c-scenery-packs.md) (the packs, made while the player waits),
[8a](../8-front-end/8a-menus.md) (the window's modes and the Game row) and
[8b](../8-front-end/8b-arcade-look.md) (the game's font).

## How the hardware behaves

Daytona USA 2: Power Edition's course select is mode **0x0d / 0x0a**, from
about frame 1325 after a coin at 1300 (325 after a coin at 300, once the
attract has begun). Its pieces, found by turning each tile layer off and by
hiding culling-RAM ranges:

| Piece | Where |
|---|---|
| "COURSE SELECT", the countdown digit, three lap badges (8 / 4 / 2, game y 112-127) | tile layer 0 |
| the instruction panel's frame and caption | layer 1 |
| the four cards (BEGINNER, MEDIUM, EXPERT, MIX), the panel's black box, the best-time line | layer 2 |
| the cards' map halves, only while they drop in | layer 3 |
| the checker background (node `0x3030C`) and a big pale turning car (`0x30208-0x302EE`) | 3D, under the layers |
| the red corner bracket round the lit card (node `0x7A202`, moved by its matrix) | 3D, priority-3 viewport |
| the panel's wheel-and-pedals icon | 3D, priority-3 viewport |

- **The timer** is a 32-bit word at `0x105008`, one less each frame: 570
  (0x23A) after the intro's fade, 0 about ten seconds later. The digit is
  about timer / 60. At 0 Daytona decides the lit card itself.
- **The wheel lights a card by its place**, and only on the right half:
  course byte `0x105fc5` is BEGINNER up to 0x8E, MEDIUM from 0x8F, EXPERT
  from 0xAC, MIX from 0xC8. **The accelerator decides** (the caption: choose
  with the wheel, decide with the accelerator); START does nothing here. No
  decision is taken before about frame 1409 (the intro).
- **After the decision**: mode 0x0b for one frame, then 0x0c ("course
  decided", the cards all grey) with the timer set to 89 for a wait. The
  decided course's **map flies**, turning, from its card to the car
  select's top right corner (one textured quad, node `0x5F9D2`, a
  128x128 picture in texture sheet 0 at 1664,256), where the car select
  shows it as a 40x40 **badge on layer 1** at (376,16).
- **Sound**: the select's music is the DSB2's stream 0A. The announcer is
  the SCSP's, asked for over the board's serial line (UART) to the sound
  boards: `A0 14 37` "please select a race course" at the start, then at
  the decision `A0 14 3B` BEGINNER, `3C` MEDIUM or `3D` EXPERT.

**Scud's own select** is all tile layers over a 3D picture: layer 2 a
full-screen photo of the lit course (496x384, the screen's size), layer 0
the title, **five cards** (88x184 at x 8, 106, 204, 302, 400; y 62-250) and
the instructions. The lit card's map blinks white. Scud's index: 0 BEGINNER
DAY, 1 MEDIUM, 2 BEGINNER NIGHT, 3 EXPERT, 4 SUPER BEGINNER; left to right
on the screen SB, BD, BN, MEDIUM, EXPERT.

## How we found it out

1. **Layer by layer.** A `--dump-3d` of the select drawn again by
   `M3_LAYERS=1 --from-3d`, once with each layer's scroll word zeroed,
   named each layer's contents. Scud's five cards fit the row of PE's four:
   turn layer 2 off and draw Scud's cards at the game's pixels, and they
   look native.
2. **Node by node.** `M3_PICK=X,Y` on the dumped frames named the bracket,
   the checker and the car; `M3_HIDE=LO-HI` showed what each range was
   (hide the checker and only the corners went black: the car is most of
   the background).
3. **The timer and modes** by `M3_PRINT_MODE` and `M3_RAM_WATCH=105000,16`;
   the wheel's edges by holding channel 0 at each value for 12 frames and
   reading `0x105fc5`.
4. **The intro** (the cards dropping in and bouncing) from the scroll
   registers (`M3_PRINT_SCROLL`) and `pic_tilemap.py` on a sheet of frames
   every 3: layer 3's y scroll runs 126, 91, 25, 14, 18, 0, 5, 4, 1.
5. **The map flight**: a one-off print of the quad's texture under
   `M3_BLUE_MODEL` gave its place in texture sheet 0.
6. **The announcer**: `M3_LOG_UART=1` on Daytona's own select with the
   wheel held at 0x80, 0xA0 and 0xB8 gave the three calls; every Scud
   course was called "Beginner" because the graft always decides BEGINNER.
7. **Scud's photos**: Scud's own select on our board, the wheel held at
   five places, layer 2 taken whole once the lit card was the only white
   one.

## Our design and code

```mermaid
flowchart TB
  D["Daytona's select runs on<br/>(neutral inputs, its timer)"] --> H["hidden each frame:<br/>layers 2-3, layer 0's badges,<br/>checker, car, bracket"]
  D --> T["its timer -> our time;<br/>held 24 frames before 0"]
  O["ours at the game's pixels:<br/>Scud's five cards, bracket,<br/>panel lines"] --> P["the pick"]
  W["wheel by place / keys / START held: MIRROR"] --> O
  P --> G["graft (next frame),<br/>gas pulsed: BEGINNER decided"]
  G --> C["'course decided': ours dimmed;<br/>Scud's map flies, badge on car select"]
```

- **The pictures** (`src/games/scud/course_pictures.*`, `cab603_headless
  --course-pictures DIR`): Scud's own select run once on our board, the
  wheel held 60 frames at each of 0x20, 0x80, 0xAC, 0xC0, 0xE8; written
  `course<N>.png` (the photo) and `course<N>_card.png` (the card), N in
  Scud's index, into `data/scudplus/` the first time the select is wanted.
  Made on the player's machine from their ROMs; the same bytes every run.
- **The hook** (`scud_graft::Hook`): with `ask` set (Game: Daytona USA 2 +
  Scud, not in linked play) it raises `asking` at Daytona's select and
  passes neutral inputs, so Daytona's select never moves or decides; the
  window runs the board on and publishes its timer once it is seen
  **counting down** (in the intro the word holds a leftover value). The
  board **holds** at 24 frames before Daytona's 0 until a pick arrives
  (and while the pick's scenery pack is made: the panel reads "PREPARING
  THE COURSE nn%"). `choose(n)` sets the course; the graft goes in on the
  next frame; then the gas is pulsed 4 frames off, 4 on, so Daytona
  decides BEGINNER with Scud's course already in its place.
- **What is hidden** while ours is up: `Scene::hide` ranges
  `0x30200-0x30310` (checker and car) and `0x7A200-0x7A210` (bracket),
  `TileSrc::layers_off` bits 2 and 3, and `TileSrc::cut` on layer 0 (x
  64-328, y 112-128: the lap badges; the "4" badge crosses a gap between
  Scud's cards, so it must go, not only be covered).
- **Ours** (`cab::CourseSelect::draw`) draws at the game's 496x384
  inside the window (`Canvas::game_area`), so at 4:3 or 32:9 it sits in
  line with Daytona's title and panel: Scud's cards raw at x 8 + 98 k,
  y 72, the unlit ones tinted 0.55; red brackets measured from PE's (5 px
  outside, 7 thick, arms 23); the panel's two lines in the game's font
  (amber "SCUD RACE  <course>", white "<length> COURSE x <laps> LAPS");
  "MIRROR" while START is held ([12g](12g-special-cars.md)). The cards
  **drop in with PE's intro**: each frame the game thread reports which of
  PE's parts hold tiles and layers 2 and 3's scroll, and our headers and
  bodies follow them, bounce included.
- **The photo**: the lit course's photo is written into the below-3D
  tile image wherever the layers leave it clear; with the checker and car
  hidden it shows whole. Wide, it is scaled to the layers' width and
  cropped top and bottom.
- **The wheel** (`CourseSelect::course_wheel`): the steering's place as
  channel 0, with Daytona's edges and **BEGINNER DAY in the middle**: SB at
  0x70 and below (PE's first step mirrored), BD to 0x8E, BN from 0x8F,
  MEDIUM from 0xAC, EXPERT from 0xC8, +-2 hysteresis; it takes over once
  the wheel has moved 0.3 from where it rested. Keys and the D-pad step
  one card; Return, pad A or the accelerator picks; nothing touched, the
  timer's end races BEGINNER DAY.
- **After the pick**: ours stays over "course decided", every card
  dimmed and no bracket, as PE dims its own. The map: the card's map band
  on white in 128x128 is written into **our copy** of texture sheet 0
  where Daytona's flying map is (the board's texture RAM untouched, so
  the board stays exact), and the car select's badge is replaced by the
  same picture at 40x40.
- **Sound**: while ours asks, the DSB2 plays Daytona's select stream
  silent (`Dsb2::swap_select`) and Scud's select tune (its DSBZ80's tune 6)
  is mixed in at the stream's level; Daytona's announcer still speaks
  (the SCSP). `D2Board::course_call` turns the decision's `A0 14 3B` into
  `3C` for Scud's MEDIUM and `3D` for EXPERT ("Beginner" fits SB, BD, BN).

## Try it

In chapter 1b's folder `try`, both games imported, with the save folder
`s` (chapter 3a) and the packs of [12c](12c-scenery-packs.md).

**Scud's course pictures.** Made from Scud's own select in about 3
seconds:

```sh
mkdir -p pics
../build/cab603_headless --data data/scudplus --course-pictures pics
for f in pics/*; do cmp -s $f data/scudplus/$(basename $f) && echo same || echo differs; done | uniq -c
magick pics/course{4,0,2,1,3}_card.png -background '#404040' -splice 10x0 +append cards.png
```

```text
written: pics/course0..4[_card].png (2.9 s)
     10 same
```

`cards.png`: SUPER BEGINNER (very short, an oval), BEGINNER DAY (short,
a sun), BEGINNER NIGHT (short, a moon), MEDIUM, EXPERT (long). The ten
files are the same bytes the window made in `data/scudplus/`.

**Our select in the window.** A save folder `w` with the Game set to
Daytona USA 2 + Scud, a coin at frame 300 and START at 350 (`--press`
skips the menus), Right twice and Return by the keyboard, pictures by
frame:

```sh
rm -rf w && mkdir -p w wshots && cp s/eeprom.bin w/
printf 'game = dayto2pe\nscud_courses = 1\n' > w/settings.ini
M3_UI_SCRIPT="8:Right,8.6:Right,9.2-9.6:Return" \
timeout 34 ../build/cab603 --save w --size 960x540 --press 300:coin,350:start \
  --shot-at 420,500,560,620,700,760,820,900 --shot-dir wshots > w.txt 2>&1
grep -E 'course|tune' w.txt
magick montage wshots/f000*.png -tile 3x -geometry 480x270+2+2 -background black wsheet.png
```

```text
Scud course 0's scenery: making it (about a minute, once)
music: Scud's selects tune carried over Daytona's selects (frame 375, 5.6 s)
our course select: Scud Race's 1
Scud course 1's scenery: loaded
our course select: course 1's scenery ready
course: Scud Race's 1
```

(The first line appears only when BEGINNER DAY's pack is missing: the
lit course's pack is asked for at once.) The run is at the arcade's pace,
not `--unthrottled`: the keys are timed in seconds, the select by frames.

| Frame | What |
|---|---|
| 420 | Scud's card headers dropped in under "COURSE SELECT", BEGINNER DAY's photo behind |
| 500 | the five cards, BEGINNER DAY lit in red brackets, digit 8; "SCUD RACE BEGINNER DAY", "SHORT COURSE x 4 LAPS" |
| 560 | MEDIUM lit after two Rights, its photo behind, digit 7 |
| 620 | "course decided": every card dimmed, no bracket, "MEDIUM COURSE x 3 LAPS" |
| 700 | the car select coming in, its badge right of "CAR SELECT" already Scud's MEDIUM map |
| 760-900 | the car select, the badge beside its timer (MEDIUM's outline on white); then the race on Scud's MEDIUM |

**The announcer's call.** The graft decides BEGINNER; the call is swapped
on the way to the sound boards:

```sh
for n in 1 3 0; do
  rm -rf s_u && cp -r s s_u
  M3_LOG_UART=1 ../build/cab603_headless --scud-course $n --save s_u --frames 700 \
    --no-sound --press 300:coin,350:start 2>&1 | grep -E 'course call|chosen'
done
```

```text
uart: the course call sent as 3c (frame 435)
frame 325: Daytona's course select: Scud course 1 chosen
uart: the course call sent as 3d (frame 435)
frame 325: Daytona's course select: Scud course 3 chosen
frame 325: Daytona's course select: Scud course 0 chosen
```

(The "chosen" lines go to standard output, which is flushed later: they
come out after the call though they happen first.)

Course 1 (MEDIUM) is called as Daytona's MEDIUM, 3 (EXPERT) as EXPERT;
for 0 (BEGINNER DAY) nothing is swapped: Daytona's "Beginner".

**The wheel by its place.** With the virtual wheel of
[7a](../7-controls/7a-inputs.md) bound in a save folder, held at five
places in turn:

```sh
rm -rf ww && mkdir -p ww wwshots && cp s/eeprom.bin ww/
cat > ww/settings.ini <<'EOF'
game = dayto2pe
scud_courses = 1
pad_steer_left = jaxis0-@Cab603 virtual wheel
pad_steer_right = jaxis0+@Cab603 virtual wheel
pad_accel = jaxis2~-@Cab603 virtual wheel
pad_brake = jaxis3~-@Cab603 virtual wheel
EOF
SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS=1 M3_UI_SHOTS="7.8,8.8,9.8,10.8,12" ../core/tools/dev/vwheel.py \
  --press "8.6-9.6:steer=-0.5,9.6-10.6:steer=0.25,10.6-11.6:steer=0.45,11.6-12.6:steer=0.7,13.5-14:gas" \\
  -- timeout 18 ../build/cab603 --save ww --size 960x540 \
  --press 300:coin,350:start --shot-dir wwshots > ww.txt 2>&1
grep -E '^(our|course)' ww.txt
magick montage wwshots/ui_*.png -tile 5x -geometry 320x180+2+2 -background black wwsheet.png
```

```text
our course select: Scud Race's 0
our course select: course 0's scenery ready
course: Scud Race's 0
```

The wheel's times are from the script's launch, the pictures' from the
window's, about 1.3 s later; on our laptop `wwsheet.png` read, in order:
SUPER BEGINNER lit at -0.5 (digit 7), BEGINNER NIGHT at 0.25, MEDIUM at
0.45, EXPERT at 0.7, and BEGINNER DAY with the wheel back in the middle;
the accelerator at 13.5 s then picked BEGINNER DAY (Scud's 0). Each
course's photo follows the lit card.

## What went wrong

!!! example "Daytona's select after ours, the gas dead"
    The first hook pulsed START to pass Daytona's select and held the
    pedals at 0. PE's select ignores START (it decides on the accelerator),
    so the player saw Daytona's select after ours, their own gas lost,
    until its timer ran out. The early tests had passed only because their
    scripts pressed the gas or waited for the timer. The hook now pulses
    the gas, released first so the graft is in before the decision.

!!! example "A leftover timer"
    The window took the timer word for Daytona's countdown as soon as it
    was under 570, but in the intro the word holds a leftover value (2693
    was seen, and smaller ones). It is now trusted only once seen counting
    down, one less than the frame before.

!!! example "PE's cards showing in the gaps"
    For about a second during the intro, the edges of PE's wider cards
    showed between Scud's. Their map halves are on layer 3, empty once the
    select has settled, so the first study, made on a settled frame,
    never saw it. Layer 3 is now off too while ours is up.

!!! example "Every Scud course called \"Beginner\""
    The graft always passes Daytona's select on BEGINNER, its course slot,
    and the announcer's call follows the decision. The call byte is now
    swapped for MEDIUM and EXPERT; checked by the swapped byte and by the
    sound: 1.5 s from the call correlates 0.998-0.999 with Daytona's own
    MEDIUM / EXPERT call, 0.86-0.93 with the others.

!!! example "BEGINNER's green oval on the car select"
    With a Scud course grafted, the map flying to the car select and the
    badge there were Daytona BEGINNER's. Both are now Scud's map, written
    into our copy of the texture sheet only (the board's own texture RAM
    untouched).

!!! example "The autopilot deciding MIX"
    The test autopilot (`--drive`) steered over the hook's centred wheel at
    a later select, so Daytona decided MIX with the graft in. It is off
    while the hook asks or passes.

!!! example "Scud's tune at a linked select"
    A select opened before a link (ours up, then Link play) left the DSB2's
    select swap on, so the linked selects played Scud's tune over a silent
    stream. Every board restart now clears the swaps and the course call.

!!! example "A second select with the row turned off"
    Found by reading: with the Game no longer Daytona USA 2 + Scud (or a
    linked race) the hook still held its last pick and grafted it at the
    next select without asking. It now forgets the pick whenever it is not
    asking; a race already on a Scud course keeps it to the attract.

## Where the detail is

TECHNICAL.md 15: "Our select in place of Daytona's", "What follows the
select", "Scud's course pictures", "Our course select in the window",
"The photo behind Daytona's select, \"course decided\" shown", "Scud's map
on Daytona's course decided and car select", "Daytona's voice at our
select", "The announcer calls the Scud course", "Our select steered as
Daytona's", "Our course select checked", "PE's course select, layer by
layer", "PE's course select: nodes, timer, badges, the car select's map",
"A second select, the row turned off"; `src/games/scud/scud_graft.*`
(`Hook::ask`, `choose`, `inputs`, `unseen`), `src/games/scud/course_select.*`
(`CourseSelect::draw`, `course_wheel`), `src/games/scud/course_pictures.*`,
`src/games/cab_module.cpp` (`frame_start`: the flow), `src/games/cab_race.cpp` (`hold`, `publish`: `select_anim`; `below`: the course photo), `core/src/core/app/run.cpp` (`select_over`, mode `SCREEN`).
