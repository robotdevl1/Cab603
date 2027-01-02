# 9b. Widescreen case studies

## What you will learn

Three bugs of the wide picture, each reported from the 780M PC and each
in a rule of [9a](9a-widescreen.md) that was right for most frames:

- a course map that jumped between two places, because a line was drawn
  through the middle of where it turns;
- flames that flickered with chequer, and later with single white lines,
  at the sides of GENTLEMEN START YOUR ENGINES;
- a word that landed off centre and a badge that showed twice, because
  anything moved by line scroll was taken for a marquee.

Each comes with how it was found, the fix and what was checked. Every
command below runs in chapter 1b's folder `try`, with the save folder `s`
of chapter 3a.

## The course map jumped during ROLLING START

**Seen**: on Scud Race's courses the map at the bottom right sometimes
jumped between its 4:3 place and its wide place until the banner went.

**Why**: the map is a full-screen viewport, so the spread judges it by
where its polygons land, against the right third's line (x 327 of 496).
The map turns with the car (heading up). On the start straight its left
end wandered across that line: x 322.8 to 361.9 over frames 2600-3400 of
Scud's first course, so on some frames it moved and on others not. Not
the banner's doing, and not Scud's alone: Power Edition's BEGINNER map
crosses the line too.

**Fix**: full-screen viewports get a wider band than the small ones: right
if they start after x 288, left if they end before 208. The rev counter's
two full-screen parts end at 219.7 and 245.7 and still stay.

**Try it.** `M3_PRINT_SPREAD` prints each priority-3 viewport's extent
and shift. Eighty-one frames of a BEGINNER start, small pictures:

```sh
P=300:coin,350:start,500-560:start,1200-1260:start,1900-3400:gas
M3_PRINT_SPREAD=1 ../build/cab603_headless --frames 3400 --shot $(seq -s, 2600 10 3400) \
  --gpu 320x135 --wide --out map --save s --no-sound --press $P 2>&1 | grep 'full:' > map.txt
awk '{x = $8; sub(/-.*/, "", x)
      if (x + 0 > 250) { n++; if (min == "" || x + 0 < min) min = x + 0; if ($10 > 0) m++ }
      else { k++; if ($10 > 0) s++ } }
     END {print n, "maps,", m, "moved, nearest start", min "; dial parts", k ",", s + 0, "moved"}' map.txt
```

```text
81 maps, 81 moved, nearest start 316; dial parts 162, 0 moved
```

The map starts as far left as x 316: under the old 327 line it would have
stayed on those frames. With the 288 band it moves on every frame, and
the dial on none.

## GENTLEMEN's flames flickered at the sides

**Seen**: wide, on GENTLEMEN START YOUR ENGINES, the flames' white base
flickered in all four corners, flame and chequer in patches.

**Why**: `picture_sides` finds the chequered band by lines with two light
colours over 3% each. On some frames a few lines of the flames' light base
passed that test; the lines round them then took their chequer (a line
with no fill of its own takes the band's within 8 lines), and a pale
chequer strip came and went.

**Fix**: `drop_strays` keeps a chequer line only in a run of 16 or more
band lines (gaps of 2 allowed, where words cover the band).

**And again, smaller** (found writing this chapter): a single white line
still came and went at the flames' edge, on a few frames of each turn
of the flames' 64-frame loop, on lines 314-319 and 67-69. Those lines' edge strip had
one colour over half of it, a flame's blue, which is not light; the rule
for that case is meant for a word's dark outline, so it took the white
fill of a line within 8 lines. Now only a grey or black colour (its three
channels within 0x20) borrows a neighbour's fill; a coloured one is
mirrored. The title screen's right side had the same stray line.

**Try it.** Every fourth frame of the screen at 21:9, then a count of
side lines that are one light colour just outside the white base:

```sh
P=300:coin,350:start,500-560:start,1200-1260:start,1900-2300:gas
../build/cab603_headless --frames 2240 --shot $(seq -s, 2076 4 2240) --gpu 1008x384 --wide \
  --out gent --save s --no-sound --press $P
python3 - <<'EOF'
import glob
import numpy as np
from PIL import Image
bad = 0
for f in sorted(glob.glob('gent/f0*.png')):
    a = np.asarray(Image.open(f).convert('RGB')).astype(int)
    for x0, x1 in ((0, 240), (768, 1008)):
        for y in list(range(60, 70)) + list(range(314, 330)):
            line = a[y, x0:x1]
            if line.std(axis=0).max() < 3 and line.mean() > 200:
                bad += 1
print('stray light lines:', bad)
EOF
```

It prints `stray light lines: 0` (the build before the fix: 18, in 9 of
the 42 frames).

**A third time** (found by playing): two thin white lines straight across
the side chequer, on lines 215 and 220, in every frame this time. The
chequer is trusted line by line, by how much of it shows at the picture's
edges. Line 220 is the white outline along the top of ENGINES, and its
white outweighs the chequer there; line 215 is a soft line of the art
between two rows of squares. Both were put outside the band and filled
white. Now up to 8 such lines with chequer above and below them take the
nearest chequer line's colours. The count above had looked only at the
flames' edge, never inside the band.

## Only marquees are drawn whole: BACK and car select's plates

**Seen**: (1) in the attract, BACK of THE HEAT IS BACK did not land
centred; (2) at car select, moving the cursor, the plate above the car
showed a copy of itself to its right. Both wide only.

**Why**: the marquee rule of [9a](9a-widescreen.md) then took every line
moved by line scroll for a marquee: drawn without its stencil (so the map's
next plate showed) and every change off its step taken as a jump, added to
an offset. BACK slides in by steps of 48, then shakes as it lands (a
frame each at 8, 5, 8, 11, 8 ...): each turn of the shake pushed it
about 3 pixels right, and it landed some 125 pixels off. The plates jump
to 6, ease out by steps 8 down to 1, then ease back.

**Fix**: a line is a marquee only after **12 changes in a row by exactly
the same step** (or 2 or 3 times it, for pictures the window skipped).
ROLLING START!! moves by exactly 5 for about 174 frames a pass; a slide,
an easing or a shake never qualifies, and is drawn as at 4:3, through its
stencil.

**Again after many moves**: the first fix allowed steps within 2 of each
other, and a move caught while the plate was still sliding (5, 5, 5, 5, 4,
4, 4, 3) counted as 8 equal steps. Found after hovering back and forth
over the cars; the first check had too few moves. Now exactly the step,
and 12 in a row.

**Try it.** The marquee tracker needs the layers drawn on every frame,
and headless draws them only on frames it shoots, so shoot every frame:

```sh
../build/cab603_headless --frames 1130 --shot $(seq -s, 1050 1130) --gpu 640x360 --wide \
  --out back --save s --no-sound
```

`back/f01060.png` onwards: BACK slides in under THE HEAT IS, shakes, and
from about 1090 rests below it, as at 4:3. (The words are italic: BACK
looks a little left of THE HEAT here, at 4:3, in MAME and in Supermodel
alike.)

## Where the detail is

TECHNICAL.md 11: "The course map jumped during ROLLING START",
"GENTLEMEN's flames flickered with chequer at the sides", "Only marquees
are drawn whole: BACK and car select's plates", and "The marquee's skip"
and "The marquee's end" for the tracker itself. Code:
`src/games/daytona/hud_spread.cpp` (`hud_viewport_shifts`),
`core/src/core/video/tilegen.cpp` (`picture_sides`, `drop_strays`, `MarqueeTrack`).
