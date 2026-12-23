# 9a. 4:3 to 32:9 and the HUD spread

## What you will learn

- What a 4:3 arcade picture gives a wide window for free (the 3D) and what
  has to be made (the 2D layers' sides).
- How the race HUD is taken apart into pieces and spread to the window's
  edges, both its 2D and its 3D parts.
- How the car select's turntable is spread out, and the chequered
  backdrop drawn again beside itself.
- How whole pictures (GENTLEMEN START YOUR ENGINES, the title, photos)
  get sides that were never drawn, and why a word must not repeat there.
- Why ROLLING START!! is the one thing drawn across the whole window.

It builds on [5a](../5-picture/5a-tile-generator.md) (the tile layers, line
scroll and the stencil) and [5c](../5-picture/5c-vulkan.md) (viewports and
the renderer). The bugs this work met are [9b](9b-case-studies.md).

## How the hardware behaves

The arcade draws 496 by 384 pixels on a 4:3 monitor. Two kinds of picture
are laid over each other:

- **The 3D**, in **viewports**: rectangles, each with its own camera and a
  priority (which comes over which). The main view is one full-screen
  viewport. A wider window can simply show it with the same scale at the
  centre and more at the sides.
- **The 2D tile layers**, two below the 3D and two above. Each is a map
  512 pixels wide, scrolled; only 16 columns are hidden at 4:3. Past them
  a wider picture **wraps**: the map's other side comes back in. Per line
  the layers can be moved (line scroll), and a **stencil** of 16 columns
  of 32 pixels says which layer shows where.

What the game shows is made from both. Its race HUD is 2D in the above
layers (lap, times, the speed digits, POSITION, CONDITION, messages) and
3D in small **priority-3 viewports**: the position counter (about 110 by
57 at x 375), the condition car (80 by 80 at 398,118), and three
full-screen viewports for the rev counter's dial, its needle and the
course map. A time attack has no position counter: a chronograph, one
more full-screen viewport, stands in its place, so either of the two is
the sign that a race is on.

Does the game hide what is outside its 4:3 view? A model left out of the
next scene is "gone"; counted by how far out its origin was, the gone
models fall off smoothly from the centre to three times the 4:3 width,
with no rise at the 4:3 edge. The game does not cull to its picture, so
nothing pops in at a wide window's sides.

## How we found it out

- **Which piece is which**: a frame kept with `--dump-3d` and drawn again
  with `--from-3d`, one viewport at a time (`M3_ONLY_VP`), with each
  viewport's rectangle and priority printed (`M3_PRINT_VP`), and the
  layers alone (`M3_LAYERS`); all three are debug switches.
- **Line scroll**: ROLLING START!! came out cut in two. Three readings of
  the line table were tried against two pictures, the banner and car
  select's NORMAL badge (lines moved by -22). MAME's reading (the line
  moved by twice the value) put the badge 22 pixels off its plate, as
  MAME's own snapshot does; Supermodel's (the value replaces the layer's
  x, wrapping at 512; the stencil fixed to the screen) put the badge on
  its plate and gave one whole banner sliding across, as MAME's
  snapshots show it. We took Supermodel's (read only, never copied).
- **The banner is a marquee**: its lines' value climbs 5 a frame and
  wraps at 512, so the banner (456 pixels of the map) comes round again
  and again. At 4:3 the stencil opens a window that follows one copy.
- **Culling**: `M3_PRINT_VANISH` (debug) prints every main-view model
  that is gone in the next scene, by its origin's x over w (1 is the 4:3
  edge): 287 thousand over a BEGINNER race.

## Our design and code

**The 3D.** Full-screen viewports fill the window's width with the 4:3
scale; sub-rectangle viewports keep their place. The 2D layers are drawn
`layer_width()` wide. Settings' **Picture width** (`max_aspect`) can stop
the picture at 16:9 or 21:9 with black bars beyond.

**The race HUD** (`src/games/daytona/hud_spread.*`: Cab603's `WideLayout`,
the renderer's hook in `core/src/core/video/wide_layout.h`), only while the position
counter's viewport is there (Scud Race: its course map):

- The picture is cut in thirds of the 496. A piece wholly in the left
  third (ending before x 169) moves to the left edge, wholly in the right
  third (starting after 327) to the right edge, by the width the window
  adds on that side. The rest stays: the dial and its digits, the
  countdown, messages across the middle.
- 2D pieces are the above layer's 8 by 8 cells with anything in them,
  joined to their neighbours; the layer is written again with the pieces
  moved.
- 3D: a sub-rectangle viewport moves by its rectangle; a full-screen one
  is judged by where its polygons land and moved by a shift in clip space
  (a push constant to the vertex shader). Full-screen ones use a wider
  band (start after 288, end before 208): [9b](9b-case-studies.md) tells
  why.

**Car select and AT/MT select** (`select_spread*`): every car there is its
own priority-3 viewport of full height and part width. When two or more
such viewports are seen, each piece moves to its distance from the middle
times k = 1 + 0.75 x (side / 248), side being the arcade pixels added a
side: 1.28 at 16:9, 1.56 at 21:9, 2.3 at 32:9. Plates, frames and labels
that overlap are moved as one group, so a badge stays on its plate.

**The chequered backdrop** of the selects is 3D, not a layer: one flat
model of coloured squares as wide as the 4:3 picture and a little more.
A model whose every vertex sits at one depth, facing the camera and
covering the 4:3 picture, is drawn again beside itself out to the edges
(`backdrop_width` in `vk_renderer.cpp`).

**The layers' sides** (`core/src/core/video/tilegen.cpp`), made per layer:

- `cover_sides` (`core/src/core/video/wide_layout.cpp`): a layer covering 99% of the picture (SEGA PRESENTS on
  black, the white flash, fades) is drawn its whole width, its lines'
  end pixels carried out, so the 3D does not show beside it.
- The map's 16 hidden columns sit just outside the 4:3 edges. When they
  look nothing like the picture's own edge, the layer is drawn again
  wrapping at 496 instead of 512.
- `picture_sides`: a whole picture whose hidden columns are odd gets its
  sides made line by line. A **chequered band** is found by its two
  commonest light colours, its cell size voted (16 to 64 pixels: 48 for
  GENTLEMEN), a true chequer fitted to the votes and carried out (none
  when it fits less than half of them); other
  lines take one colour that fills half the edge, or are mirrored (the
  flames). A picture of 2000 colours or more is a **photo** (Scud Race's
  course select) and every line is mirrored. A **card**, words on bars
  over a photograph (700 colours or more, no chequer), has its bars
  carried out and only the photograph's outer edge mirrored, so no word
  shows backwards.
- `wide_sides`: words must not repeat. The map being only 16 columns
  wider than the picture, the sides would show the picture's other half
  (THE HEAT IS had EAT and THE beside it). Per line, what joins the edge
  is kept until a gap of 32 background pixels; past it, background.
- **Marquees** (`MarqueeTrack`): a line moved by the same step 12 times
  running is a marquee. Wide, it is drawn without its stencil, the map's
  512 repeating across the whole window: one ROLLING START!! banner
  sliding the full width. Its jumps (the game puts it back to 0 at the
  camera cut) are taken up, and at its end it stops with a copy centred.
  At 4:3 everything is drawn as the arcade does.

The layers cost 4.8 ms a picture at 960 by 540 on the development laptop,
on the picture thread; the game is not held up.

## Try it

In chapter 1b's folder `try`, with the save folder `s` of chapter 3a. One
run to a BEGINNER race keeping three frames' memories (the car select,
GENTLEMEN, the race):

```sh
P=300:coin,350:start,500-560:start,1200-1260:start,1900-3400:gas
../build/cab603_headless --frames 3400 --shot 1500,2100,3400 --dump-3d \
  --out w0 --save s --no-sound --press $P
```

**The race at 4:3, then 21:9 without and with the spread.**
`M3_NO_SPREAD` (debug) leaves the HUD where the arcade draws it:

```sh
../build/cab603_headless --from-3d w0/f03400.pic --gpu 512x384 --out w1
M3_NO_SPREAD=1 ../build/cab603_headless --from-3d w0/f03400.pic --gpu 896x384 --wide --out w2
M3_PRINT_SPREAD=1 ../build/cab603_headless --from-3d w0/f03400.pic --gpu 896x384 --wide --out w3 \
  2>&1 | grep -E 'spread|hud vp'
```

```text
spread 1, select 0.00, layer_w 868, moving 384
hud vp 11 0,0 496x384 full: x -100.7-219.7 shift 0
hud vp 12 380,17 110x57: x 380.0-489.8 shift 186
hud vp 13 0,0 496x384 full: x 167.9-245.7 shift 0
hud vp 14 398,118 80x80: x 398.0-477.8 shift 186
hud vp 15 0,0 496x384 full: x 321.3-469.3 shift 186
```

`w2` shows the 3D wider but the HUD in a 4:3 box in the middle; in `w3`
lap and time sit at the left edge, POSITION, CONDITION and the map at the
right, the dial in the middle. The first line says the spread is on, the
select's factor unused, the layers drawn 868 wide; then each priority-3 viewport:
the counter (12) and the condition car (14) by their rectangles, the two
full-screen parts of the dial (11, 13) that stay, and the map (15),
moved by 186 arcade pixels, half of the 372 the window adds to the 496.

**32:9, and stopped at 16:9** (`M3_MAX_ASPECT`, debug, is Settings'
Picture width):

```sh
../build/cab603_headless --from-3d w0/f03400.pic --gpu 1366x384 --wide --out w4
M3_MAX_ASPECT=1.778 ../build/cab603_headless --from-3d w0/f03400.pic --gpu 1366x384 --wide --out w5
```

**The car select spread**:

```sh
../build/cab603_headless --from-3d w0/f01500.pic --gpu 512x384 --out w6
../build/cab603_headless --from-3d w0/f01500.pic --gpu 896x384 --wide --out w7
```

At 4:3 the four cars overlap; at 21:9 they stand apart, each badge on its
plate, the chequer out to the left edge.

**GENTLEMEN's sides made**, at 32:9:

```sh
M3_PRINT_SIDES=1 ../build/cab603_headless --from-3d w0/f02100.pic --gpu 1366x384 --wide --out w8 \
  2>&1 | grep sides
```

```text
sides: 353 colours
sides: repeat 16 agrees 0.19
sides: repeat 24 agrees 0.22
sides: repeat 32 agrees 0.22
sides: repeat 48 agrees 0.81
sides: repeat 64 agrees 0.30
sides: chequer fits 23836 of 24106
```

353 colours: not a photo. The chequer's repeat is 48 (squares of 24),
and the fitted chequer agrees with 99% of the band's light pixels; the
flames above and below are mirrored. `w8/f00000.png` has chequer and
flames from edge to edge.

## What went wrong

!!! example "The banner cut in two"
    ROLLING START!! came out as ROLL and the rest elsewhere. Our first
    reading of line scroll counted the stencil by map column; MAME's
    moves a line by twice its value. Car select's NORMAL badge, on lines
    moved by -22, settled it: only Supermodel's reading put the badge on
    its plate, and the banner then slid across whole.

!!! example "THE HEAT IS had EAT and THE at its sides"
    Wide, the layer's sides showed the map's other half. `wide_sides` now
    keeps only what joins the picture's edge and stops after a gap of 32
    background pixels; dense backgrounds go on, separate words stop.

!!! example "White bars beside a photo"
    Scud Race's course photo has empty hidden columns, so `picture_sides`
    made its sides, and its light sky lines became one-colour bars.
    Counting colours told photos apart: at most 353 in Power Edition's
    pictures, 285 in Battle on the Edge's attract, 2438 in Scud's photo.
    From 2000 colours every line is mirrored.

!!! example "The doubled badge that was the game's"
    On the car select, for a few frames after the wheel moves, the new
    badge's big plate grows over its small one, whose label shows beside
    it. It looked like the spread's fault; it is the same at 4:3 and in
    MAME, snapshots every 3 frames. The game's own transition, left as it
    is. (A real doubling, by our marquee rule, is in
    [9b](9b-case-studies.md).)

!!! example "SB's pin map torn by the banner"
    Super Beginner's bowling map (ours, drawn into the game's layer) was
    cut by ROLLING START!!'s lines, which are copied whole. It is now
    drawn into a layer of its own and spread on its own rule.

## Where the detail is

TECHNICAL.md 11 "Widescreen" (every rule above with its numbers);
`src/games/daytona/hud_spread.*`, `core/src/core/video/wide_layout.*`, `core/src/core/video/tilegen.cpp` (`picture_sides`,
`wide_sides`, `MarqueeTrack`), `core/src/core/video/vk_renderer.cpp`
(`backdrop_width`, the viewports' shifts).
