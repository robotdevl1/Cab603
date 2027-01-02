# 5f. The modern look: lighting, shadows, bloom

## What you will learn

- What "kept close to the arcade" means: each improvement is a setting
  beside the arcade's own look, and the arcade's look stays exact.
- Per-pixel light and the Real3D's own specular highlight; texture
  filtering with the game's own mipmaps; anti-aliasing with alpha to coverage.
- The light study: what the games themselves do with light, found on our
  board against Supermodel, and the rules we took from it.
- Light we add: the player car's shadow, light baked along Scud's
  courses, flame light, and bloom.

It builds on [5c](5c-vulkan.md) (the renderer and its shaders). Scud's
courses, where most of the added light lives, are part 12.

## The problem

The arcade's picture is 496x384, its textures filtered bilinear, lit
at the vertices. Drawn at 1080p or 4K it is sharp at the edges and noisy
in the distance: crowds and fences shimmer, far road stripes break into
dots. The maintainer asked, after a look on the 780M PC, for better
lighting and a more HD picture, "not crazy"; then for darker tunnels and
halls, shadows and better cars.

The rule we kept: **find out what the board does first**, follow it
where the board has it (even where MAME lacks it), and add only what
the board cannot have, each as a setting that can be turned off to give
the earlier picture to the pixel.

## The arcade's look, improved

All in the fragment shader (`core/src/core/video/shaders/model.frag`) unless named;
settings in Settings, Display (kept in `save/settings.ini`).

- **Lighting: Enhanced** (`lighting = 1`, the default). Arcade (0): the
  sun's diffuse light worked out at the vertices and interpolated, as MAME
  does. Enhanced: the same light per pixel from the interpolated normal,
  plus the **Real3D's own specular highlight**, which MAME leaves out. The
  polygon's header holds it: an enable bit, a coefficient and a
  shininess (the fields as Supermodel's renderer reads them; our own
  code). The cars' roofs, sides, headlights and windscreens catch the sun;
  the track and scenery ask for none and are unchanged.
- **Textures: Smooth** (`texture_filter = 1`, the default). The
  graphics card cannot make mipmaps here: the sheets hold raw 16-bit
  texels whose format only the polygon knows (5c). So the shader measures the pixel's footprint in
  texels (`dFdx` / `dFdy` of the texel coordinates) and, past 2
  texels, averages up to 16 point samples spread over it, weighted by
  alpha. The crowd is less noisy, the fence wires join, the grass is
  smooth; near textures are unchanged.
  At first that was all, until a player reported a sign
  of lamps whose far letters fell apart. The **game brings its own
  mipmaps**: each texture is uploaded with halved copies beside it on the
  sheet, and the sign's are drawn without the lamps' grid. The shader now
  reads the copy that fits the pixel's short side, and averages along the
  long one. To see both: `M3_MIPS=0` is the full size only.
- **Textures: Sharp** (`texture_filter = 2`): Smooth, and where a texel
  covers 2 pixels or more, a Catmull-Rom bicubic over the 4x4 texels
  round the point, held within the nearest 2x2's range (no rings). Decals
  and digits are crisper at 1080p; it costs 1.8-1.9x the drawing, so it
  is an option, not the default.
- **Anti-aliasing** (`msaa`, default 4). The game's pass draws into a
  multisampled target; alpha-tested polygons (fences, flags) use **alpha
  to coverage**: the test against 0.97 becomes a ramp a pixel wide, the
  share of samples drawn. The 2D layers are unchanged.

## The light study

Before adding any light, we found out what the games do with theirs, on
our board and against Supermodel's picture (read and run, never copied).

- **Supermodel's picture can be captured** on a private rootful X server
  (its window reads back black under GNOME Wayland), and its races
  driven by a virtual game pad of ours (`core/tools/dev/vpad.py`, uinput),
  replaying our test autopilot's steering. Found on the way: Supermodel
  runs at 60 Hz unless told `-true-hz`, and starts a race ~17 frames
  after ours for the same presses.
- **The light per viewport** (`M3_PRINT_VPL=1`): Scud's sun is the same
  everywhere, and **the cars keep ambient 0.6 in tunnels and halls**:
  Scud does not darken its cars indoors. Darker cars there would be ours
  to add.
- **Supermodel's light rules we lacked**: on Step 1.5 boards (Scud) the
  light is not capped at 1 ("brightness beyond 100%"), and polygons
  without lighting are drawn 1.5 times brighter. With them Scud's night
  race and airport came within a few grey levels of Supermodel's (night
  race: ours 48, now 71, Supermodel 75), and MEDIUM's hall came out
  bright. **The maintainer's decision: follow Supermodel; the hall stays
  bright**, the designers' intent. Daytona 2 (Step 2.1) is unchanged.
- **The spotlight**: the Real3D can add a lit ellipse per viewport.
  Both games use it for the **sparks of a wall scrape** (a yellow burst
  for four frames) and PE also during the start count. MAME's notes
  name the words; we draw it in the shader, through the viewport's own
  4:3 scale so it stays on the sparks in widescreen.

## Light we add

- **The player car's shadow.** Daytona already draws a flat dark shape
  under every AI car (a model under the car's body, its matrix the body's
  with its height row times 0.1) and **none under the player's car**
  (MAME shows none either). We once drew the same shape under the
  player's car too; its hard edges looked wrong, and live shadows (below)
  took its place.
- **Light along the track** (Scud's courses only, chapter 12c). When a
  course's scenery pack is made on the player's machine
  (`src/games/daytona/light_bake.*`), its still triangles go into a box tree and
  five probes across the road at each sample of the course count the
  sky they see (64 rays up) and the sun (8 rays round its direction).
  A car looks up the probes at its place and darkens in the hall, the
  temple, tunnels and under bridges. Self-lit polygons (tail lights) are
  untouched. The walk asks the game for this light at each car
  (`car_light` in `src/games/daytona/race_extras.cpp`).
- **Baked light on the scenery**: the same tree, from each vertex of each
  still polygon (16 rays about its face, 4 toward the sun), stored in the
  pack: the hall darkens smoothly under its roof. Rays come in a fixed
  fan per face direction, so vertices shared by polygons of one plane
  agree and no seams show. About 6-10 s a course on our laptop.
- **Flame light** (MEDIUM's 38 torches and braziers, the maintainer's
  idea): the 8 flames nearest to a point a little ahead of the eye become point lights, warm and
  each flickering on its own; a car lights up as it passes a torch. Each
  polygon carries a mask of the lights that can reach it, so the shader
  walks only those.
- **Bloom** (Settings, off by default since 2026-12-22): a
  glow round the brightest things. The shader writes a glow mask as a
  second output: self-lit polygons by their brightness, lit ones by the
  light *beyond white* (the uncapped Step 1.5 sun, sparks, flames,
  glints), less in fog. Only full-width viewports glow (the small 3D
  speedometer once glowed as one white blob). The mask is shrunk to a
  quarter, halved four times, and added back up (`core/src/core/video/bloom.cpp`).
  Daylight courses barely change; Scud's night and its flames glow.

- **Ambient occlusion** (Settings, off by default): soft shade where
  little light gets in: under the cars, along walls and kerbs. After the
  opaque polygons, before glass and smoke, the renderer reads the depth
  back and asks at each pixel how high the things around it rise along a
  few lines. The answer is noisy, so it is averaged over 4x4 pixels, then
  multiplied onto the picture. Lamps and signs are left out by a mask, and
  fog fades it. Low and Medium work at half size, High at full
  (`core/src/core/video/ao.cpp`, `ao.frag`).

- **HDR** (Settings, off by default, shown only when the screen is in HDR
  mode): lamps, flames, bright clouds and glints go past the white of
  the dials. The picture is kept in 16-bit floats, so light that used
  to be cut off at white survives; self-lit polygons are raised a little
  more by bloom's glow measure. A last pass turns the result into real
  brightness: white at 200 nits (a setting), a soft bend up to 1000,
  then HDR10's own curve. The HUD and the menus never pass white
  (`core/src/core/video/hdr.cpp`, `hdr.frag`).

- **Reflections** (Settings; off by default): the course mirrored in the cars'
  paint and windows, without ray tracing. The world is drawn once more, small
  (320 by 180) and without the cars, and each pixel of paint looks up the way
  its mirrored view goes, as if everything were far away. That is cheap and
  holds up on a curved body at speed, but a car never sees another car, and
  what was never drawn has to be made up: above the picture's top edge a plain
  blue sky stands in, which is wrong under a roof
  (`core/src/core/video/reflect.cpp`).

- **Full sunlight** (Settings; on by default): not an effect but a correction.
  On the later boards sun and ambient light together may pass 100%, and
  Daytona 2's road is lit that way. We held it at 100% at first, and a
  player noticed: the asphalt was half as bright as Supermodel's. Off brings the
  darker look back, for those who had come to like it. The same report
  turned up the microtexture, a fine grain the board mixes into a near road,
  which we had never drawn (`core/src/core/video/scene.cpp`, `texel.glsl`).

- **Wet road** (Settings; off by default): the track mirrors what stands over
  it. The game never says which polygons are road, so they are found: nearly
  level, seen from above, not part of a car, and grey or blue rather than green
  or brown. Each such pixel's mirrored view is then followed across the picture
  that is already drawn, by its depth, until it meets something. So it needs no
  second drawing of the world, and it can only mirror what is on the screen:
  past the edge a sky colour takes over. Real water reflects far less at the
  chase camera's angle, so it is exaggerated on purpose
  (`core/src/core/video/wet.cpp`, `wet.frag`).

- **Headlights** (Settings; off by default; Scud Race's courses): the torches
  were already lights that reach the polygons near them, so a headlight is one
  more, with a direction. Each car's heading comes from the game's own memory,
  and how dark it is from the light baked along the track, so the lamps come on
  by themselves in a tunnel. The first try drew the light over the finished
  picture, and failed: a floor drawn nearly black has no colour left to
  brighten. Light has to go in before the texture
  (`core/src/core/video/shaders/model.frag`, `point_lights`).

- **Motion blur** (Settings; off by default): the road and the scenery streak
  past with speed. Smooth motion already pairs each model with itself in the
  picture before, so the camera's motion and each car's own are known. The
  depth tells where each pixel of still scenery was a picture ago; the cars'
  polygons are drawn over that with their own motion; then the picture is
  averaged along each pixel's way. What is in front may smear over what is
  behind, never the other way about, so your car keeps a clean edge against a
  streaking road. Sparks are left still: each picture's are new, so they have
  no known motion, and they are drawn as streaks already. The HUD is drawn afterwards, and stays sharp
  (`core/src/core/video/mblur.cpp`, `mblur.frag`).

- **Live car shadows** (Settings, Car shadow: Live, or Live, high; off by
  default): each car casts its own shape on the road. The cars are drawn
  once more as seen from the sun, keeping only their depth; then each lit
  pixel asks whether a car stands between it and the sun. The game never says
  "this is a car": its flat shadow model sits at exactly the car's place,
  so it points the car out, and is then left undrawn. That flat shape had also
  been hiding something: the game draws its cars 0.15 units above the road. With
  a true shadow on the road below they seemed to float, so with live shadows on
  each car is set down first, and the road right under it gets a soft dark
  patch, as a real car's shadow is darkest where it nearly touches. The
  picture leaves out a car's far sides, which the eye cannot see, but the sun can:
  they are kept for the shadow alone, or it would lack a piece. Only cars cast, because
  the scene holds only what the camera sees: a building behind you
  could not cast, and its shadow would pop in and out
  (`core/src/core/video/shadow.cpp`; which are cars,
  `src/games/daytona/race_extras.cpp`).

  Paint on the road (the start line) is drawn as glowing glass laid over
  it, as smoke is; what tells them apart is that paint lies flat.

- **Cars drawn at any distance, with one model** (always on). Daytona swaps each
  computer car through four models as it nears, the farthest a box of 16
  polygons in plain bright colours, and takes detail off the far cars when
  many are near: right for the arcade board, but seen today as cars that
  change colour in the distance. Past a limit, or where a table of the course
  says the camera cannot see them, it leaves cars out: they appeared half way
  round BEGINNER's banked corner. We change 18 words of the program as it is
  loaded, so that every car ahead is drawn with its best model, while to the
  program's own rules the same cars are out of sight as before
  (`src/games/daytona/d2_patches.h`, `d2_patch_far_cars`).

**Off draws the picture of before.** Bloom off and the car shadow off
were checked against the build before them: 0 pixels different (`magick
compare`). Away from Scud's packs the baked light's scales are exactly 1,
the old arithmetic. (The far cars have no setting: `M3_NO_FAR_CARS=1`.)

## Try it

In chapter 1b's folder `try`, with the save folder `s` of chapter 3a.
The attract's race demo kept as a snapshot, then drawn the arcade's way
and today's:

```sh
../build/cab603_headless --frames 1850 --shot 1850 --gpu 992x768 --dump-3d --out look \
  --save s --no-sound
P=look/f01850.pic
../build/cab603_headless --from-3d $P --gpu 992x768 --bloom --out l_now
M3_LIGHTING=0 M3_TEX_FILTER=0 M3_MSAA=1 ../build/cab603_headless --from-3d $P --gpu 992x768 \
  --no-bloom --out l_arc
magick l_arc/f00000.png l_now/f00000.png +append -resize 70% look_sheet.png
```

In `look_sheet.png` (the arcade's left, ours right) the cars' roofs and
rear windows catch the sun, the road's grain far off is smoother, and the
cars' outlines are anti-aliased. `M3_LIGHTING`, `M3_TEX_FILTER` and
`M3_MSAA` are the headless tool's debug switches for the three settings.

**What it costs**: `M3_DRAW_REPEAT=N` draws the same picture N times and
prints the mean:

```sh
M3_LIGHTING=0 M3_TEX_FILTER=0 M3_MSAA=1 M3_DRAW_REPEAT=40 ../build/cab603_headless \
  --from-3d $P --gpu 1920x1080 --no-bloom --out rep
M3_DRAW_REPEAT=40 ../build/cab603_headless --from-3d $P --gpu 1920x1080 --no-bloom --out rep
M3_DRAW_REPEAT=40 ../build/cab603_headless --from-3d $P --gpu 1920x1080 --bloom --out rep
```

On our laptop's HD 620 at 1080p: 12.1 ms a picture the arcade's way, 20.3
ms with enhanced light, smooth textures and 4x MSAA, 22.8 ms with bloom
too (read back included). And bloom by itself on a daylight course:

```sh
../build/cab603_headless --from-3d $P --gpu 992x768 --no-bloom --out l_nobloom
magick compare -metric AE -fuzz 3% l_now/f00000.png l_nobloom/f00000.png null:
```

about 1,100 pixels of 760,000: the glints on the cars. Scud's night
course and MEDIUM's flames (part 12) are where it shows.

## What went wrong

!!! example "The hall that was meant to be bright"
    The grafted MEDIUM's hall looked brighter than we expected, and the
    lighting plan's first guess was that the pack lit it with the wrong
    viewport's light. Drawing Scud's own frames with every viewport given
    one steady light changed nothing. The cause was the board's own rule:
    Step 1.5 light is not capped at 1. Supermodel's hall is bright too;
    the maintainer chose to keep it.

!!! example "A dark square with the tyre smoke"
    With the player car's shadow on, a see-through dark square appeared
    in the tyre smoke. The smoke's puffs are placed at the car as rigid
    nodes like the body, and the walk took the first puff for the body:
    the shadow was drawn flattened at the puff's camera-facing matrix.
    Found with `M3_PICK` (a 60-vertex model with the puff's matrix, its
    height times 0.1). A body draws thousands of vertices, a puff six: the
    shadow now waits for a node that drew at least 600.

!!! example "The stone head turned grey"
    The maintainer saw MEDIUM's stone head in the START hall dull and
    grey in Daytona, warm and bright in Scud's own race. `M3_PICK` on it:
    a shade of 1.1-1.3 in Scud's frame, about 0.4 in ours, and 1.37 with
    the baked light off. The bake saw the head deep under the hall's
    roof, with no sky and no sun, and scaled its light to a third. The
    head is now left out of the baked light; the rest of the hall keeps
    it.

!!! note "What we tried and dropped"
    **An xBR pass** (pixel-art corner cutting) on top of Sharp: on this
    painted, soft-edged art it speckled the outlines and blotted the road.
    **AI upscaling of the textures** was judged not worth it: nothing of
    the game may ship, so the net would run on the player's machine over
    textures the game uploads while it runs, with a decoded copy of 256 MB.
    **Bloom's levels summed at full strength** washed the flames white; a threshold of 0.6 for self-lit polygons hazed
    BEGINNER NIGHT's pale building whole (0.75 keeps it to its lamps).

!!! note "Shade where there was none"
    The first ambient occlusion turned the whole road a few percent grey:
    rounding a step to a pixel lifts it a hair over the road's own plane, and
    that counted as something in the way. It also drew a halo round
    the lettering on a car close by, because those decals are polygons that
    float just off the body. Now a thing must stand 0.02 units off a
    surface to shade it.

!!! note "Most of the work was empty road"
    The first live shadows cost 7 ms a picture on our laptop, 15 at the high level:
    every pixel of road near the cars averaged 36 or 64 points of an empty
    map. The program already knows where the cars are on it, so it now hands the
    shader a grid of 64 x 64 yes-or-no squares to look at first: the same
    picture to the byte for 1-2 ms.

## Where the detail is

TECHNICAL.md 5c: "Lighting: Enhanced", "Textures: Smooth", "Textures:
Sharp", "Anti-aliasing", "The headless tool's pictures"; 5d: "Supermodel's
picture can be captured", "Driving Supermodel's races", "Viewport light
along a course", "MEDIUM's hall", "Supermodel's light rules we lack",
"Step 1.5+ light, made real", "The spotlight", "The spotlight drawn",
"The player's car shadow", "Light along the track", "Flame light", "Baked
light on the scenery", "The head left out of the baked light", "Flame
light's cost cut", "Bloom", "Cost now". The core's TECHNICAL.md 5j: "Ambient occlusion"; 5k: "Live shadows"; 5m: "HDR output"; 5t: "Motion blur".
