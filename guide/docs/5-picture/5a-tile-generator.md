# 5a. The tile generator

## What you will learn

- What the Model 3's 2D chip draws: four layers of 8x8 tiles, under and
  over the 3D.
- How its memories are laid out: patterns, tile maps, the palette, the
  scroll and stencil words.
- How we draw it in software, and why one bit order took the course
  select's title apart.

It builds on [2a](../2-board/2a-board-map.md) (where the chip sits in the
memory map) and [1c](../1-use/1c-headless.md) (the headless pictures,
which are this chip's layers alone). The 3D comes next, in
[5b](5b-scene-walk.md).

## How the hardware behaves

Every picture the board makes is 496 x 384 pixels: the 3D from the Real3D
with the **tile generator**'s layers around it. The tile generator draws
text, the HUD, the menus' frames and cards, and backdrops:

- **Four layers**, each a map of 64 x 64 tiles (512 x 512 pixels, more
  than the screen: the screen is a window on it, moved by scrolling).
- **Tiles** are 8 x 8 pixels, 4 bits a pixel (16 colours) or 8 bits a
  pixel (256), chosen per layer. Their pixel patterns live in **character
  RAM** (1 MB at `0xF1000000`), which the game fills at the start of each
  screen.
- **Tile maps** (`0xF10F8000`): one 16-bit word a tile, naming its
  pattern and its colour bank.
- **The palette** (`0xF1100000`): 32,768 colours of 15 bits (5 each of red,
  green, blue) and a transparency bit. A transparent pixel lets what lies
  under it show.
- **Registers** (`0xF1180000`): each layer's enable bit and x, y scroll;
  which layers are 4 bits a pixel; which layers go **under** the 3D and
  which **over** it.
- **Line scroll**: a layer can take a different x scroll on each line,
  from a table in character RAM (a banner sliding in line by line).
- **The stencil**: a table of one 32-bit word per line. Each half (one
  per pair of layers) has a bit per 32-pixel column: a cleared bit hides
  that column of the layer on that line. The second layer of each pair
  takes the inverse, so two layers can share the screen column by
  column. The game uses it to cut text and panels to shape.

```mermaid
flowchart LR
  A["layers under the 3D<br/>(back to front)"] --> B["the Real3D's 3D"] --> C["layers over the 3D<br/>(text, HUD)"]
```

The game writes these memories byte-reversed: each is read as
little-endian 32-bit words, though the CPU is big-endian (chapter 3a).

## How we found it out

- **Our own Sega Bass Fishing port** (`../SegaBassNative`, on Step 1.0)
  had the tile generator already: we started from it. Its formats came
  from MAME's description of the chip, read and written again in our own
  code.
- **Layer by layer.** `M3_LAYERS=1` writes each layer alone beside the
  picture; with each layer complete and the picture wrong, the fault is
  in how they are combined, not drawn.
- **The stencil's bit order.** MAME reads the stencil's bit 0 as the
  leftmost column. On the play demo's hint panel (TIPS TO WIN) the text
  was cut at x 128-159, with a stray bracket and grey boxes. Each layer
  alone was whole. The text rows' stencil half was `8011` and the frame
  rows' `fff1`: read from bit 15 as the leftmost column, they open
  exactly the columns of the sentence and of the frame. Read MAME's way,
  COURSE SELECT, CAR SELECT and the race's lap counter break; ours draws
  them all whole. Scud Race Plus (Step 1.5) agrees, on its attract's AM2
  badge.

## Our code

`core/src/core/video/tilegen.cpp` and `.h` (about 730 lines; most of it for
widescreen, chapter 9).

- **`TileSrc`** is what a picture is drawn from: the three memories and
  the registers, read from the board or from a copy the game thread hands
  to the picture thread (chapter 5d).
- **`make_palette`** turns the 32,768 palette words into RGBA once a
  picture (transparent as 0), so each pixel is a table lookup.
- **`draw_layer`** walks the 384 lines: the line's y in the map (scroll,
  wrapping at 512), its x scroll (the register's, or the line table's
  with line scroll on), its stencil half (inverted for the odd layer).
  Then runs of pixels: a run ends at a tile's edge or a stencil column's,
  so the tile's map word and pattern row are fetched once a run, and a
  column the stencil hides is skipped whole.
- **`TileGen::draw`** draws the layers of one side of the 3D in MAME's
  order: under it 3, 2, 1, 0; over it 3, 2, 0, 1. The headless tool
  without `--gpu` calls it for both sides over black; the renderer puts
  the 3D between (chapter 5c).

The stencil's bit, in our code:

```cpp
uint32_t m = le32(chars + 0xf7000 + 4 * (y & 0x1ff));
uint16_t rowmask = uint16_t((layer & 2) ? m : (m >> 16));
if (layer & 1) rowmask ^= 0xffff;
...
int col = mx >> 5;
if (!(rowmask & (1 << (mask_mame ? col : 15 - col)))) { dx += run; continue; }
```

## Try it

In chapter 1b's folder `try`, with the save folder `s` of chapter 3a.
The course select after a coin and START, as tile layers, then with the
stencil read MAME's way:

```sh
../build/cab603_headless --frames 1600 --shot 1600 --out tiles --save s --no-sound \
  --press 1300:coin,1400:start
M3_MASK_MAME=1 ../build/cab603_headless --frames 1600 --shot 1600 --out tiles_mame --save s \
  --no-sound --press 1300:coin,1400:start
```

`tiles/f01600.png` has COURSE SELECT whole; `tiles_mame/f01600.png`
reads "COU  E SELECT": the columns 96-159 hidden, the stencil bits taken
from the wrong end. Between the cards and frames the picture is black:
there the 3D goes (the chequered backdrop and the red corners round
BEGINNER are 3D).

**Each layer alone.** Keep the picture's memories with `--dump-3d` and
draw it again (chapter 1c):

```sh
../build/cab603_headless --frames 1600 --shot 1600 --gpu 496x384 --dump-3d --out sel \
  --save s --no-sound --press 1300:coin,1400:start
M3_LAYERS=1 ../build/cab603_headless --from-3d sel/f01600.pic --gpu 496x384 --out layers
```

`layers/` holds `f00000_layer0.png` to `_layer3.png` beside the whole
picture: layer 0 the title and the timer, layer 1 the hint box and its
line, layer 2 the four cards and the best time, layer 3 empty.

## What went wrong

!!! example "COU  E SELECT"
    Our first Step 2.1 pictures (stage 2) had the course select's title
    with a gap in it, as MAME's have. It was the stencil's bit order,
    copied from MAME. It was understood only later, on another screen
    (the hint panel), where the stencil words could be read against the
    picture column by column; the course select then came right too.

!!! example "The line scroll MAME doubles"
    With line scroll on, MAME moves each line by twice the table's value
    and does not wrap; the car select's badge landed 22 pixels off its
    box. Each line's value replaces the register's x scroll and wraps at
    512 like it (Supermodel's reading, read only). The table keeps stale
    values once line scroll is off: the register's bit 15 says whether to
    use it at all (chapter 9b).

## Where the detail is

TECHNICAL.md 5 "The tile generator's stencil", 2 (the memory map), 10c
(the game's font in character RAM) and 11 (the layers made wide); the
formats word by word in the comment at the top of `core/src/core/video/tilegen.cpp`.
