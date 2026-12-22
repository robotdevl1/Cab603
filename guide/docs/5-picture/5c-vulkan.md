# 5c. The Vulkan renderer

## What you will learn

- How a scene of view-space triangles becomes a picture: the projection,
  the depth buffer, the passes per priority.
- How the Real3D's 16-bit texels are kept raw on the GPU and decoded in
  the shader.
- The order rules the board's picture depends on: depth ties, contour
  polygons, the two translucency layers; each found from a picture that
  was wrong.
- How one renderer runs on Vulkan 1.3 and on 1.1 (older phones).

It builds on [5a](5a-tile-generator.md) (the 2D layers) and
[5b](5b-scene-walk.md) (the scene the walker builds). The window's threads
are [5d](5d-threads.md); the modern look (lighting, filtering, bloom),
[5f](5f-modern-look.md).

## How the hardware behaves

The Real3D draws each priority's viewports over the last, with a fresh
depth buffer per priority (5b). Within a priority:

- **Opaque polygons** are drawn with the depth test.
- **Contour polygons** are alpha-tested: a texel passes or is not drawn
  (a wire fence, a decal's letters). Every pixel that passes writes depth.
- **Translucent polygons** go to one of **two layers**, chosen by a bit of
  the polygon's header. In each layer only the **nearest** translucent
  polygon of a pixel is kept; the two are then laid over the opaque
  picture. So a car's rear glass hides the car's own shadow seen through
  it, instead of darkening the picture twice.
- **Textures** sit in two sheets of 2048 x 1024 16-bit texels, in eight
  formats: colour with a 1-bit alpha, colour with 4-bit alpha, and
  several luminance and alpha forms of 4 or 8 bits.

The 2D layers are drawn under the 3D and over it (5a).

## How we found it out

Each rule above was found from a picture that was wrong, most of them
reported by the maintainer while playing:

- **`--dump-3d` and `--from-3d`**: the wrong frame kept, drawn again in
  a second with a switch turned (chapter 1c).
- **`M3_PICK=x,y`** lists every triangle over one pixel, nearest first,
  with its viewport, model, texture and depth: the question "what is
  drawn here, and in front of what?" answered from the scene itself.
- **MAME frame for frame** in the attract (5b) and **Supermodel's source,
  read only**, for how the board orders its passes; our own code written
  from it.
- **`magick compare -fuzz`** between the build before and after, on a
  set of frames from all three games: a new rule must change only what
  it was meant to.

## Our code

`core/src/core/video/vk_renderer.cpp` (about 1,700 lines), `vk_passes.cpp` (the
Vulkan 1.1 path) and the shaders in `core/src/core/video/shaders/`.

- **The projection** (`model.vert`): the walker gives view-space
  positions; the vertex shader scales x and y by the viewport's frustum
  and sets `w = -z`, as the Real3D does. Depth is **reversed** (near is
  1.0, far 0.0, in a float buffer), which keeps precision with the near
  plane at 0.001.
- **The texture sheets** are one Vulkan image of four layers of
  2048 x 1024 `R16_UINT` (the game's two pages, and two for the dome's
  and Scud's scenery, chapters 10 and 12). Only the rows the game changed
  are uploaded each frame. The fragment shader fetches raw texels and
  decodes the polygon's format itself (`decode` in `model.frag`), then
  filters them: the hardware's filtering cannot know a 16-bit word's
  format.
- **The passes.** For each priority: clear the depth, then six passes
  over all its viewports:

```mermaid
flowchart LR
  o["1 opaque"] --> c["2 contour<br/>(blend, write depth)"]
  c --> d0["3 layer 0:<br/>depth only"] --> c0["4 layer 0:<br/>colour where<br/>it is nearest"]
  c0 --> d1["5 layer 1:<br/>depth only"] --> c1["6 layer 1:<br/>colour where<br/>it is nearest"]
```

Translucent polygons are drawn last to first (MAME's order). A
"nearest only" layer is drawn twice: once writing depth alone, then its
colour with the depth test passing only where it equals that depth
(`invariant gl_Position` in `model.vert`, so both passes compute the same
depth).

- **The 2D** layers are drawn by the tile generator on the CPU, uploaded
  as two pictures (under and over), and drawn as full-screen quads before
  and after the 3D (`layer.frag`).
- **The 3D's own resolution** (Settings > 3D resolution; `scale.cpp`,
  `scale.frag`): the world can be drawn smaller or larger than the
  picture, then brought to its size. The HUD's dials and map are 3D too
  (the last priority), so they are drawn after that, at full size, each
  in a pass over its own box; the HUD layer and the menus come last.
- **Headless** draws into an offscreen picture of any size and reads it
  back to a PNG; the window draws the same picture to the swapchain.
- **Vulkan 1.3 or 1.1.** The drawing code is written for dynamic
  rendering (1.3). On a GPU with only 1.1 (or `M3_VK11=1`), the same
  calls make and keep a render pass and framebuffer for each set of
  attachments instead (`vk_passes.cpp`); shaders are built for 1.1
  throughout.

## Try it

In chapter 1b's folder `try`, with the save folder `s` of chapter 3a. The
attract's last corner, through a fence rail right before the camera:

```sh
../build/cab603_headless --frames 3740 --shot 3740 --gpu 496x384 --dump-3d --out pic \
  --save s --no-sound
../build/cab603_headless --from-3d pic/f03740.pic --gpu 496x384 --out plain
M3_LAYER0_ALL=1 ../build/cab603_headless --from-3d pic/f03740.pic --gpu 496x384 --out l0all
magick compare -metric AE -fuzz 3% plain/f00000.png l0all/f00000.png null:
```

`M3_LAYER0_ALL=1` blends every polygon of translucency layer 0, as we did
before the rule: about 900 pixels change, and in `l0all/f00000.png` the
cars' skid marks show through the white rail, where the board keeps
only the rail (MAME, which blends every translucent polygon, shows them
faintly). `M3_TRANS_LAYERS=0` turns both layers' rule off.

**The Vulkan 1.1 path against 1.3**, the same snapshot:

```sh
M3_VK11=1 ../build/cab603_headless --from-3d pic/f03740.pic --gpu 496x384 --out vk11
magick compare -metric AE plain/f00000.png vk11/f00000.png null:
```

The run's first line says `(Vulkan 1.1: render passes)`; `compare`
prints `0`: not a pixel differs.

## What went wrong

!!! example "Cars through the fence"
    In the attract, cars were drawn in front of a fence and a pillar
    right before the camera. The fence is contour polygons whose texture
    alpha counts, so we had put them in the translucent pass, which
    writes no depth: the cars, in a later viewport of the same priority,
    covered them. The board writes depth for every contour pixel that
    passes. Contour polygons now have a pass of their own (2) that blends
    and writes depth.

!!! example "The bars that lost a tie"
    The play demo's TIPS TO WIN panel showed no gas and brake bars: the
    bars and the grey box behind them are at the same depth, the bars
    first in the display list, and with a "greater or equal" test the box
    drawn after won the tie. A strict "greater" brought the bars back and
    lost the player's car's scratches, drawn after the body at the same
    depth. The rule that keeps both: ties go to the later polygon within
    a model, to the earlier model between models; each viewport's opaque
    models are uploaded last to first.

!!! example "The driver over the glass"
    Through the player's rear glass, the driver's arms showed in front of
    it. The glass and the driver are in different viewports of the same
    priority, and we drew each viewport's opaque and translucent polygons
    before the next viewport's. The board draws every viewport's opaque
    polygons of a priority first, then the translucent ones: the passes
    above run over all of a priority's viewports, not one viewport at a
    time.

!!! example "A seam in the sky"
    The maintainer's 780M PC showed a one-pixel line down the BEGINNER
    sky: the sky is panels side by side, and our bilinear filter wrapped
    round each texture, taking the last half-texel from its other edge.
    Texel centres are now at +0.5, and the filter blends across a
    texture's edge only when the polygon's header asks it to (repeat
    against clamp).

## Where the detail is

TECHNICAL.md 5: "Texture filtering at a texture's edge", "Contour depth",
"Depth ties", "Decals: the 4-bit formats under contour", "Translucent
polygons after every viewport's opaque ones", "Translucency layers"
(both), "The AI cars' windows"; TECHNICAL 17 "Phase 2: the Vulkan 1.1
path".
