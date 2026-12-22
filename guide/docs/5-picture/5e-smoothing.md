# 5e. Motion smoothing

## What you will learn

- Why a 57.52 Hz game judders on a 60 Hz screen, and how the window
  draws pictures *between* two of the board's frames.
- How the same object is found in two consecutive scenes (the instance
  key), and how its matrix is blended part way.
- The rules that keep the in-between picture whole: parts that only
  turned, things new in a frame, camera cuts, and things that only look
  alike.

It builds on [5b](5b-scene-walk.md) (the scene and its models) and
[5d](5d-threads.md) (the threads: the picture thread draws at the
screen's rate).

## The problem

The board makes 57.52 pictures a second. A 60 Hz screen shows one a
refresh, so about once every 0.4 s a picture is shown twice: the beat
between the two rates is a judder, plain at 300 km/h. A 120 or 144 Hz
screen shows each picture two or three times, unevenly.

Our scene keeps every model in view space with its own matrix (5b), so a
picture can be drawn for any moment between two frames by moving each
model part way. Nothing changes in the game: only what the window shows.

## Our design and code

`scene_between` in `core/src/core/video/scene.cpp`; the timing in `core/src/core/app/run.cpp`.

**Each model drawn is an instance** (`Scene::instances`): a key (the
viewport's address and priority, the culling node that holds the model,
the model's address), its model-to-view matrix and its vertex ranges.
The game keeps its culling nodes in place from frame to frame, so the
node's address names an object: between consecutive race scenes the keys
match almost wholly (1912 of 1936 in one pair we counted).

**A picture a fraction t from scene A to B.** Each instance of B found
in A has its vertices (already in view space) moved by
inverse(M<sub>B</sub>) &middot; lerp(M<sub>A</sub>, M<sub>B</sub>, t).
Lighting, colours, textures and the viewports stay B's. Then the rules:

- **A jump** (the translation changed by over 35% of its distance from
  the eye) is not blended; when over half a viewport's matched instances
  jump, it is a camera cut and the whole viewport is drawn as B.
- **A part that only turned too far** (its 3x3 part changed by over 35%,
  its place not: a tyre spinning up to ~250 degrees a frame) keeps B's
  rotation, but its place is still blended, so it stays on its car.
- **New or jumped instances are placed by the camera's motion.** For
  still scenery inverse(M<sub>B</sub>) &middot; M<sub>A</sub> is the
  camera's motion, the same for every instance of a viewport. The commonest
  one among a viewport's matched instances (sampled, used only when over
  half agree) gives each new instance its place in the frame before, and
  it is then moved part way like the rest.
- **A key drawn more than once** (four wheels of one model, a row of
  lamps) is matched to the nearest instance of the same key in A; then,
  for keys drawn 2 to 8 times, again by where each would have been if it
  moved with the nearest thing drawn once in both frames (a car's body).
- **A pair that moved more than 12 world units in a frame** is two
  things, not one: it is left unmatched (and placed by the camera).

**When** (`Settings::smooth`, "Smooth motion", on by default): the
picture thread keeps the last three different scenes with the time each
arrived, draws at every refresh, and shows the moment one board frame
(1/57.52 s) before now, between the two scenes either side of it. The 2D
layers are drawn only when a new frame comes. On our laptop at 60 Hz the
game time shown per picture had a spread (standard deviation) of 6.3 ms
without smoothing and 3.0 ms with it, most of what is left being the
draw clock's own jitter. The cost is about a frame of delay; the board's
speed does not change. Smoothing is off with `--unthrottled` and in the
headless tool, where `M3_SMOOTH_T=t` draws each shot that fraction of the
way from the frame before, to look at one in-between picture.

## Try it

In chapter 1b's folder `try`, with the save folder `s` of chapter 3a.
The attract's race, just after the green flag, drawn half way between
frames with the matching of today and the older one
(`M3_SMOOTH_NO_REMATCH=1`, a debug switch):

```sh
M3_SMOOTH_T=0.5 ../build/cab603_headless --frames 1770 --shot 1730,1740 --gpu 496x384 \
  --out sm_new --save s --no-sound
M3_SMOOTH_T=0.5 M3_SMOOTH_NO_REMATCH=1 ../build/cab603_headless --frames 1770 --shot 1730,1740 \
  --gpu 496x384 --out sm_old --save s --no-sound
magick compare -metric AE sm_new/f01730.png sm_old/f01730.png null:
magick \( sm_new/f01730.png -crop 160x80+170+180 \) \( sm_old/f01730.png -crop 160x80+170+180 \) \
  -append -scale 400% wheels.png
```

`compare` prints about 213 pixels. In `wheels.png` the yellow #41 has
its two wheels on top; below, with the old matching, a third tyre stands
between them over the number: the next case box. With `M3_PRINT_SMOOTH=1` added,
each in-between picture prints its counts; at frame 1730:

```text
smooth: 1995 of 2025 instances matched (prev 2025), 37 turned too far (place only)
smooth: 5 pairs moved too far in the world (unpaired)
smooth: 53 new or jumped placed by their viewport's camera motion; 2.218 ms in all
```

**In the window**, at the arcade's pace, smoothing on and then off:

```sh
../build/cab603 --save s --size 960x540 --frames 1200
M3_NO_SMOOTH=1 ../build/cab603 --save s --size 960x540 --frames 1200
```

At exit the first prints `motion smoothing: 765 pictures drawn between
the board's` (of 1062 on our 60 Hz screen), the second `0`.
`M3_PRINT_SMOOTH_T=1` prints, for each picture, the fraction it was
drawn at.

## What went wrong

!!! example "Wheels in front of the body"
    The maintainer saw the cars' wheels drawn in front of their bodies,
    in parts. The tyres spin so fast that their matrices count as a jump,
    and a jump was drawn as the new frame while its car was drawn part
    way: the tyre sat up to a frame's motion off the car, over the sill.
    A part that only *turned* too far now keeps the new rotation but has
    its place blended with the car. Found with `M3_SMOOTH_T=0.5` on the
    attract race against the build before; the plain frames were checked
    against MAME's every 10-20 frames, wheels and bodies agreeing.

!!! example "Shards in the road"
    On Scud's courses (chapter 12), thin pieces of road blinked out for a
    moment, the sky showing through. A road section new in a frame (just
    come into the list, a level of detail switched) was drawn where the
    new frame put it, while its matched neighbours were drawn part way:
    the road parted for one refresh. Reproduced headless with
    `M3_SMOOTH_T=0.5` on Scud's MEDIUM (blue bars across the road in 3
    of 60 frames); fixed by placing new instances by the camera's motion
    (above). `M3_SMOOTH_NO_PLACE=1` draws them the old way.

!!! example "Flames sliding between braziers"
    On MEDIUM, flames in the temple slid from one brazier to the next.
    The flames are a flipbook of small models, and each brazier shows
    the flipbook one step on from its neighbour, so the same model (one
    key) is drawn 32-60 units away in the next frame; matched by key and
    nearest place, the in-between picture drew each flame half way
    between two braziers. A new print (`M3_PRINT_SMOOTH_FAR=1`: each
    pair's move in the world, beyond the camera's) showed cars and smoke
    under 9 units a frame and the flames 32-60: pairs over 12 are now
    two things (`M3_SMOOTH_SLIDE=N` to try another limit).

!!! example "Far cars warping"
    Cars in a distant corner now and then jumped for one refresh. The game
    itself leaves cars past about 120 units out of its list for a few frames;
    with two cars of one model there, the one that stayed was paired with the
    place of the one that left. The 12-unit limit above should have caught it,
    but it needs the camera's motion, told by still scenery, and the cars'
    viewports hold none. They now borrow the scenery's: a pair over 4 units
    apart is paired again by its place in the world
    (`M3_SMOOTH_NO_BORROW=1`: the old way).

!!! example "The player car's wheels swapped"
    In the attract, just after the green flag, the player's car seen
    from the side had a second tyre by its front wheel, flickering. Its
    wheels are one model per side, drawn twice (front, rear); matched by
    nearest place on the screen with the camera passing the car, the
    front wheel was paired with the rear one, one wheelbase away (under
    the 12-unit limit), and the in-between picture drew a wheel between
    the axles. Repeated keys are now matched again by where each would
    be if it moved with the car's body. Checked over the attract every
    100 frames: 24 of 28 pictures identical with and without, the other 4
    differing only at that car's wheels. The Try it above shows it.

## Where the detail is

TECHNICAL.md 5b: "Each model drawn is an instance", "A picture a
fraction t from scene A to B", "A part that only turned too far",
"Shards in the road", "Smoothing: the player car's wheels swapped",
"When"; TECHNICAL 16 "Flames sliding in the smoothing".
