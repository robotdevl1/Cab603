# 5b. The Real3D scene walk

## What you will learn

- How the Real3D is told what to draw: not triangles, but a tree of
  viewports, nodes with matrices, and models, in its own memories.
- How our walker reads that tree each frame into lists of triangles for
  the GPU.
- Which fields of the formats differ between Model 3 steps, and the five
  bits and numbers that moved Daytona 2's 3D into place.

It builds on [2a](../2-board/2a-board-map.md) (the Real3D's memories and
its DMA) and [5a](5a-tile-generator.md) (the 2D around the 3D). The GPU
side is [5c](5c-vulkan.md).

## How the hardware behaves

The Real3D (the board's 3D chips, chapter 2a) draws a **scene graph**
that the game keeps in the board's 3D memories, written by the CPU and by DMA:

- **Display list RAM** holds the **viewports**: a linked list of nodes,
  each a rectangle of the screen with its own projection (the frustum),
  its sun and ambient light, fog, and a **priority** (0-3). Each
  viewport's root points into the tree.
- **Culling RAM** holds the **culling nodes**: each has a transform (a
  matrix from a table, or a plain translation), a child and a sibling.
  Children may be lists of nodes, level-of-detail tables, or models.
- **Polygon RAM** and **VROM** (the game's 3D ROM, 64 MB in PE) hold the
  **models**: polygons of 3 or 4 vertices, each with a 7-word header
  (colour, texture, translucency, flags) and vertices of fixed-point
  x, y, z, a normal packed in their low bytes, and texture coordinates.
  A polygon may reuse vertices of the one before.
- **Texture RAM**: two sheets of 2048 x 1024 16-bit texels, filled
  by the game in uploads; a polygon names a rectangle of it and a format.

```mermaid
flowchart TD
  vp1["viewport (priority, frustum, light, fog)"] --> vp2["viewport ..."]
  vp1 --> n1["culling node: matrix"]
  n1 -- child --> l["list of nodes"]
  n1 -- sibling --> n2["culling node"]
  l --> n3["node: car"] --> m1["model: body"]
  n3 --> m2["model: wheels"]
  n2 --> m3["model: the track"]
```

The game redraws by changing a few matrices and links a frame; most of
the tree stays. Viewports are drawn by priority: each priority starts
with a cleared depth buffer, so a priority-1 viewport (the cockpit) is
always over priority 0 (the world), whatever the depths.

## How we found it out

- **The formats** come from MAME's description of the Real3D, written
  down in our own words for our Sega Bass Fishing port (its TECHNICAL
  section 8), and from what Supermodel's renderer does, read but not
  copied.
- **Snapshots.** `--dump-3d` keeps a picture's whole 3D state (the
  memories and registers) in a `.pic` file; `--from-3d` draws it again
  with no game run, in a second. `--variants` draws each viewport alone
  and the scene with back faces kept: most faults show in one viewport.
- **MAME frame for frame.** The PE attract runs the same in MAME and in
  ours up to about frame 3600 (chapter 2c): a picture that differs is a
  fault on one side, and the debug prints say where.
- **Numbers from the screen.** The course select's red corners are a 3D
  model drawn round the card: MAME and we drew them 1.19 times too far
  out. That ratio led to the frustum (below).

## Our code

`core/src/core/video/scene.cpp` and `.h`: the `Walker` reads the board's memories
(or a snapshot's) into a `Scene`.

- **`Walker::viewport`** follows the linked list, keeps the viewports of
  the priority asked for, and reads their rectangle, frustum, light and
  fog into a `SceneViewport`; then walks the root.
- **`Walker::block`** is a culling node: it pushes its matrix on a stack
  (row vectors: `p = v * M`), walks its child, pops, then goes on to its
  sibling. `link` sends an address to the right reader by its top byte
  (node, model, list). Guards stop a tree that loops (depth, a node
  budget).
- **`Walker::model_polys`** reads a model's polygons, turns each vertex
  into view space by the stack's matrix, and appends triangles
  (`SceneVertex`: position, texture coordinates, light, colour, the
  texture's place and format, flags) to the viewport's opaque or
  translucent list. A `SceneInstance` remembers each model drawn, for
  motion smoothing (chapter 5e).
- **The walk knows no game.** What a game adds comes through hooks
  (`core/src/core/video/scene_extras.h`, a `SceneExtras` object set on the
  scene): a node replaced by other scenery, a car's node left out or drawn
  over, the eye moved, a viewport's light, its cars' light and its point
  lights. Daytona's are in `src/games/daytona/race_extras.*` (the dome,
  Scud's courses, SUPER BEGINNER's toys, the car shadow, the light along
  the track). The hooks are asked once a node, a viewport or a picture,
  never once a polygon.
- The CPU does the walk and the transform; the GPU only projects
  (chapter 5c). The scene is built on a thread of its own (chapter 5d).

**What Step 2.1 changed**, and what moved Daytona 2's 3D into place:

| Finding | Before | After |
|---|---|---|
| Culling nodes from Step 1.5 have two more words; positions are 13.11 fixed point (17.7 on Step 1.0) | no 3D at all in the attract | the attract's 3D |
| The near plane: the cockpit's dashboard is 0.07-0.4 units from the eye | near at 1.0 clipped it; the car's shell showed black from inside | near at 0.001 |
| The frustum: viewport words 12-19 are the side planes' normals; their ratio is each side's tangent at unit depth | MAME's half-angle reading drew the 40-degree views 15% too wide, 9% too tall | the course select's corners frame their cards; the attract's 3D wheel sits in its 2D frame |
| Off-centre frustums: left and right tangents differ in the selects' small viewports | every viewport drawn centred; AT/MT's plate beside its label ("AUTOMATIC TIC") | the picture's centre where word 11 puts it |
| Culling node word 0 bit 0x80: back to the viewport's rotation, keeping place and scale | hint panels and cockpit cameras turned | as MAME's pictures (Supermodel's reading; MAME lacks it) |
| A list entry with bit 24 set is an empty slot, even the last (bit 25) | a sheet of car textures over Battle on the Edge's CAR SELECT | gone (Supermodel's reading; MAME shows it too) |
| Back faces culled on opaque polygons only | the windscreen, seen from inside, missing | there |
| A level-of-detail table holds models only when the child pointer has bit 24; else nodes | Scud's MEDIUM lost whole subtrees | walked (chapter 12) |

## Try it

In chapter 1b's folder `try`, with the save folder `s` of chapter 3a. The
attract's cockpit view at frame 3000, kept as a snapshot:

```sh
../build/cab603_headless --frames 3000 --shot 3000 --gpu 496x384 --dump-3d --out pic \
  --save s --no-sound
../build/cab603_headless --from-3d pic/f03000.pic --gpu 496x384 --variants --out var 2>&1 \
  | grep priority
```

It lists ten viewports: five at priority 0 (the track and sky with
~19,000 opaque triangles, the stands and fences, the far cars, ...), four
at priority 1 (the cockpit: ~9,400) and one at priority 3 (the AM2 badge
in the corner, 99 x 54 pixels, 6 triangles: the badge is 3D too). `var/f00000_vp0.png` to
`_vp9.png` show each alone.

**The frustum.** `M3_PRINT_FRUSTUM=1` prints each viewport's tangents and
words 8-11:

```sh
M3_PRINT_FRUSTUM=1 ../build/cab603_headless --from-3d pic/f03000.pic --gpu 496x384 --out x 2>&1 \
  | grep '^frustum' | sort | uniq -c
```

The cockpit's are left and right 1.1917, top and bottom 0.9225; word 8
is 0.4196, which is 1 / (1.1917 + 1.1917): the same frustum written
twice.

**The near plane.** Draw the snapshot with the old near plane:

```sh
M3_NEAR=1 ../build/cab603_headless --from-3d pic/f03000.pic --gpu 496x384 --out near1
```

`near1/f00000.png` has no cockpit: the dashboard and the roll cage are
clipped, and the car's roof shows from inside as a black shape.

## What went wrong

!!! example "The red corners 1.19 times too far out"
    On the course select, four red brackets (one 3D model) should frame
    the chosen card; MAME's and ours sat off the card, by the same
    ratio. A ratio, not an offset, points at the projection. MAME took
    the angle of each clip plane's normal and then the tangent of half
    of it; the normal's two parts already give the tangent. With the
    tangents the corners frame their cards, and every other 3D picture
    widened a little: all of them had been wrong the same way.

!!! example "AUTOMATIC TIC"
    The maintainer saw the AT/MT select's badge doubled: the 3D plate's
    "AUTOMATIC" beside the 2D label, the end showing twice. The plates'
    small viewports have unequal left and right tangents (word 11 0.383
    and 0.617: where the eye looks across the viewport). We drew every
    viewport centred. MAME does too; its label landed on the plate only
    because a stale line scroll, applied doubled, moved it the same way
    (chapter 5a).

## Where the detail is

TECHNICAL.md 5 "The picture" (step-dependent formats, the near plane,
the frustum, off-centre frustums, back faces, the culling node bits,
level-of-detail tables), and Reel603's TECHNICAL 8 for the
formats word by word.
