# 8b. The arcade look, PREPARE, the logo

## What you will learn

- How the menus come to look like the game's own screens without
  shipping a pixel of it: the font, the logo and a title picture, all made
  on the player's machine from their ROMs.
- Where the game keeps its 8x16 font, and how two small tools found it in
  a snapshot of the tile generator.
- How a 3D logo is cut out with no alpha channel to read: draw it twice,
  over black and over white.
- What PREPARE is, why the first start waits for the font, and what stands
  in until then.
- A few things the maintainer's first look on the 780M PC changed.

It builds on [5a](../5-picture/5a-tile-generator.md) (the tile generator),
[5c](../5-picture/5c-vulkan.md) (the renderer) and [8a](8a-menus.md)
(the menus).

## How the game behaves

Nothing of the game may be in our program (chapter
[0a](../0-start/0a-what-cab603-is.md)), but the game itself draws
everything a menu needs, every time it runs:

- **A font.** All through the attract, the tile generator's RAM holds an
  8x16 ASCII font, upper and lower case, digits and punctuation: amber
  with a dark outline. Character c is the tile word `0x1e60 + c` for its
  top half and the same with bit 15 set for its bottom half (PE, COUNTRY
  JAPAN). Only two colour indices are used, 1 the outline and 2 the body,
  so one palette entry recolours it. A few codes hold other glyphs: `#` is
  a colon, `}` and `~` are ◀ and ▶, `|` an END mark, `@ ^ _` and the
  backquote are blank.
- **A logo.** At frame 4400 after power on the attract shows the title:
  flames and a chequered band on the tile layers, and the logo itself as
  3D models.
- **Pictures.** The attract's race has good frames: at 1990 two cars side
  by side.

Scud Race Plus has **the same font**, pixel for pixel, at another place
(`0x0130 + c`); its logo is tile layers, not 3D (chapter
[12a](../12-scud/12a-scud-on-the-core.md)).

## How we found it out

From snapshots. `cab603_headless --dump-3d` writes a `.pic`: the board's
video memories at one frame. Two small tools of ours read it:

- `core/tools/dev/pic_tilemap.py F.pic` prints each tile-map row that holds
  more than a few tiles, as 16-bit words. The attract's `CREDIT(S) 0` line
  (layer 0, rows 45-46) gave C = `1ea3`, R = `1eb2`, `(` = `1e88`, 0 =
  `1e90`, space `1e80`: the letters in ASCII order, `0x1e60` on. The words
  come out in pairs swapped against the screen's order.
- `core/tools/dev/pic_font.py F.pic OUT.ppm [BASE]` draws codes 0x20-0x7f from
  that base with their palette: the whole font, and which codes hold odd
  glyphs.

The title pictures came from drawing a frame's memories again with the
four tile layers switched off (the `.pic`'s last 16 bytes): the 3D alone,
sharp at 1920x1080, the sides filled in widescreen. The maintainer chose
the frame and the crop.

## Our design and code

**The pieces, made once** (`core/src/core/ui/game_font.*`, `core/src/core/ui/title_picture.*`,
`core/src/core/ui/logo.*`). A board of its own (`ui::run_to_logo`, a background
thread; the game's hooks and the SINGLE step are `cab::logo_board`) powers the game on from a new EEPROM made SINGLE, with no inputs
and the clock fixed at 2000-01-01, and runs it to the title frame:

- at frame **1990** it keeps the 3D scene and the two texture sheets as
  `data/<set>/title.scene` (deflated with miniz, ~4 MB; the AM Annex
  emblem's viewport emptied);
- at frame **2000** it cuts the font into `font.png`: 128x96, 16 columns
  of 8x16, the outline black, the body white, the rest clear, so the
  menu's tint colours the body;
- at the title frame (4400 Daytona, 4300 Scud) it makes `logo.png`.

The fixed clock matters: with the real one the attract went another way
from run to run. Fixed, two runs write the same files byte for byte.

**The logo** has no alpha channel to read: the renderer draws only the
logo's 3D, zoomed out to 0.6 (the "2" runs off the arcade's screen), once
over black and once over white. A pixel the logo covers looks the same
over both:

```cpp
// core/src/core/ui/logo.cpp, make_logo: per channel, then averaged
al += 1.0f - (wh - b);   // alpha: 1 where white and black agree
c[i * 3 + k] = b;        // colour: what is over black (divided by alpha later)
```

Cut to its box, with a thin white outline (alpha widened by a disc of
radius width/180). Scud's is cut from its tile layers instead.

**The title picture** is drawn by our renderer from `title.scene` at
1.2x the window's size, widescreen, with the player's lighting and
filtering (Scud's plain, so its yellow car's stickers read), cropped
across at the maintainer's centre (0.568 for Daytona), and drawn again
only when the window's size changes. On the HD 620 that is about 70 ms at
960x540.

**The menus in the game's look** (`core/src/core/ui/frontend.cpp`
`draw_arcade_menu`, `draw_game_rows`; `Canvas::game_text`):

- a chequered band across the top with a coloured line under it, the
  page's name on a black box over it (MAIN MENU, PAUSE, SETTINGS...),
  the logo top right;
- two panels: the menu's rows on the left (upper case at 3x the font,
  amber; the chosen row on a bar with ▶), on the right the page that is
  open or a preview of the one the row opens; the hint and the keys under
  them;
- sizes in **whole multiples** of the font's 8x16, so the pixels stay
  square at any window size; laid out in the 16:9 middle of any shape;
- **Menu colour** (yellow, blue, red) sets the bar and the band's line;
  the text stays the game's amber;
- the pause **greys the race** under it (`UiFrame::game_desat`, 60 %
  towards each pixel's luma in the game's own shaders, bloom included);
- a list that scrolls is **cut at its panel's edge** (`Canvas::clip_y`,
  on the CPU, each quad's corners moved with their UVs);
- **glyphs of our own** for what the font lacks or holds elsewhere
  (`# $ @ ^ ` | { } ~`, arrows, a middle dot, a "?" block for anything
  else), drawn in the font's style in a 7th row of its sheet;
  `game_plain` turns "…", dashes and accented letters into ASCII.

**PREPARE** (`core/src/core/ui/prepare.*`) lists what is made once on this machine
(each game's logo, font and title; the dome; Scud's packs) and runs the
jobs in the background; "Continue in the background" goes on to the game
meanwhile. On the **first start** the ROMs screen stays while the zips are
unpacked and the starting game's font is made ("making the menus from
Daytona USA 2... N%"); the starting game's job goes first. Until the font
exists, Outfit (the menus' old typeface) stands in, centred in the font's
cells, `>` and `<` for its triangles.

**The logo's pop.** When a logo has just been made and appears, a short
bubble pop plays: made in code (a sine rising 700 to 2200 Hz over 30 ms,
a 1.5 ms click of noise at its start), nothing to license, on its own
SDL stream because the first start runs before the game's sound opens.

## Try it

In chapter 1b's folder `try`, with the save folder `s` of chapter 3a and
the save folder `m` of [8a](8a-menus.md).

**The pieces, without a window.** `--arcade-pieces` makes what PREPARE
makes and draws the title from the file:

```sh
M3_LOG_TITLE=1 ../build/cab603_headless --data data/dayto2pe --arcade-pieces pieces --gpu 960x540
```

```text
title: frame 1990 (board 1990)
font: pieces/font.png
title: pieces/title.scene (65301+7812 vertices), pieces/title.png 960x540; run 16.3 s, drawn in 70 ms
```

`pieces/title.png` is the two cars side by side. If the window has made
its own, they are the same files: `cmp pieces/font.png
data/dayto2pe/font.png`, and the same for `title.scene`. The font holds
three colours only:

```sh
python3 -c "
from PIL import Image; import numpy as np
a = np.array(Image.open('pieces/font.png').convert('RGBA'))
print(a.shape, np.unique(a.reshape(-1, 4), axis=0).tolist())"
```

```text
(96, 128, 4) [[0, 0, 0, 0], [8, 8, 8, 255], [255, 255, 255, 255]]
```

**The logo.**

```sh
../build/cab603_headless --data data/dayto2pe --logo logo.png
python3 -c "
from PIL import Image; import numpy as np
im = Image.open('logo.png'); a = np.array(im)
print(im.size, 'clear', round((a[..., 3] == 0).mean(), 3), 'solid', round((a[..., 3] == 255).mean(), 3))"
```

27 s on our laptop; `(1047, 802) clear 0.281 solid 0.445`.

**The font in the tile RAM.** A snapshot at frame 2000, the `CREDIT(S)`
line's words, and the font drawn from them:

```sh
../build/cab603_headless --frames 2000 --shot 2000 --dump-3d --out p2000 --save s --no-sound
python3 ../core/tools/dev/pic_tilemap.py p2000/f02000.pic | grep '^0 4[56] '
python3 ../core/tools/dev/pic_font.py p2000/f02000.pic font_sheet.ppm
```

Row 45 begins, after the blanks, `1eb2 1ea3 1ea4 1ea5 1eb4 1ea9`: swap
each pair and it is `C R E D I T` from `0x1e60`. Row 46 is the
same words with bit 15 set, the bottom halves. `font_sheet.ppm` is the font
in amber on its outline.

**The pause in the arcade look, in blue.** With the menu colour set to
blue in `m`'s settings:

```sh
sed -i 's/^menu_colours = .*/menu_colours = 1/' m/settings.ini
mkdir -p ps
M3_UI_SCRIPT="3:Return,4:Return,5:Return,11:Escape,12.5:Down" M3_UI_SHOTS="10.5,11.8,13.5" \
timeout 30 ../build/cab603 --save m --size 960x540 --unthrottled --shot-dir ps
```

(The first Return sends PREPARE to the background, if it is up.)
`ps/ui_011.8.png` is PAUSE over the attract greyed, RESUME on a blue bar,
a blue line under the band; `ps/ui_013.5.png` has SETTINGS chosen and its
preview on the right.

## What went wrong

!!! example "The font that moved"
    Writing this chapter, the snapshot above was first taken from a save
    left on COUNTRY EXPORT by chapter 8c's last run. Row 45 then read
    `1d62 1d53 ...`: the same font, at `0x1d10 + c`. Back on JAPAN it was
    at `0x1e60` again (`pic_font.py F.pic OUT.ppm 1d10` draws the export
    one, the same glyphs). The window is safe: the logo's run starts from a
    new EEPROM, which the game fills with JAPAN, whatever the player chose.

!!! example "Squished rows on the first start"
    On the 780M PC's first start PREPARE's rows lay on top of each other.
    The font's cell sizes were computed only once the font existed, so
    before it every cell was 16 pixels high; and setting the logo had
    zeroed the menu's scale until the next layout. The layout now sets the
    cells from the scale always, and setting an image only marks the atlas
    stale.

!!! example "The title that went back to the old look"
    On the Pixel 3 the old-style title flashed up after the logo finished:
    loading the logo dropped the title picture, and drawing it again took
    775 ms there. It is kept now when it is the same game's, and with the
    font made the title and main menu are the arcade ones always, on black
    until the picture is ready.

!!! example "A panel too thin over a race"
    At 72 % black, the paused race's own HUD (AUTO DRIVE, ROLLING START!!)
    read through the pause's rows. Over a race the panels are 88 % black
    now; over the title picture they stay at 72 %.

!!! note "Checked, and not"
    The menus were checked at 960x540, 800x600, 1920x540 (32:9),
    1920x1080, on the first start, under Wine for Windows and on the
    Pixel 3. Not checked by us: the lobby and the mouse in the arcade
    look.

## Where the detail is

TECHNICAL.md 10c, from "The game's own font and the attract's pictures for
the menus" to "The logo's pop" and "The font's place depends on COUNTRY";
10 "The logo" for how the logo is cut. Scud's pieces: 10c "Scud Race Plus:
the same font, its own title picture".
