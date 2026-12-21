# 5d. The window's threads

## What you will learn

- Which threads the window runs, what each one owns, and how a frame
  passes from one to the next without the board ever waiting on the GPU.
- Why the 3D scene is built on a thread of its own, and how only the
  pages of the Real3D's memories that changed are copied to it.
- How to see the threads at work: the window's time line at exit and the
  F10 state dump's table.

It builds on [5b](5b-scene-walk.md) (the scene walk) and
[5c](5c-vulkan.md) (the renderer). The recompiler's own threads are
[4b](../4-recompiler/4b-threads-memory-kept.md); smoothing the pictures between
frames is [5e](5e-smoothing.md).

## The problem

The arcade board makes 57.52 frames a second; a screen refreshes at 60,
120 or 144 Hz. In one program the two clocks fight: if the board waits for
the screen, the game slows; if the screen waits for the board, pictures
stutter. And a frame has three heavy parts: the board itself (the CPU,
the devices), building the 3D scene from the Real3D's memories (5b), and
drawing (the tile layers on the CPU, then Vulkan). On a laptop with two
cores, or a phone, they do not fit in one thread's 17.4 ms.

So the window splits them: the board runs on its own clock, the
pictures on the screen's, and what passes between them is a finished
frame.

## Our design and code

All in `core/src/core/app/run.cpp` (`app::run`), unless named; the scene thread is `app::SceneWorker` (`core/src/core/app/scene_worker.h`).

```mermaid
flowchart LR
  subgraph game["game thread (57.52 Hz)"]
    B["board frame<br/>(CPU, devices)"] --> J["display list ended:<br/>copy changed pages"]
  end
  subgraph scene["scene thread"]
    S["build the Scene<br/>(5b's walk)"]
  end
  subgraph snd["sound thread"]
    A["last frame's<br/>sound boards"]
  end
  subgraph main["main thread (the screen's rate)"]
    T["tile layers (CPU)"] --> R["renderer draw<br/>and present"]
  end
  J -- "one-job mailbox" --> S
  S -- "newest built scene" --> P
  B -- "UART bytes" --> A
  P["publish: scene + tile memories<br/>(triple buffer)"] --> T
  game --> P
```

- **The game thread** (`game`) runs board frames at 57.52 Hz: it sleeps
  when ahead, and when it falls 0.25 s behind it drops the time rather
  than racing to catch up. Each frame it copies the inputs in (a
  `--press` script over them), hands the sound its bytes, copies the
  texture sheets (8 MB, under a lock, only when the game changed them)
  and the tile memories (1.2 MB), and publishes them with the newest
  built 3D scene through a **triple buffer**: one slot being written, one
  ready, one being drawn, so neither side ever waits for the other.
- **The scene thread** (`scene`): when a display list ends, the game
  thread fills the `Scene`'s own fields from the board (the dome, objects,
  the mirror) and brings a **copy of the Real3D's memories** up to date,
  then leaves both in a **one-job mailbox**: a newer job replaces one not
  yet taken. The scene thread builds the scene (5b's walk) and leaves it
  for the game thread to publish with the next frame's tiles. So the 3D
  trails the 2D layers by one board frame (17 ms); we have not seen it in
  a picture.
- **Only the changed pages are copied.** `Real3D` (`core/src/core/board/real3d.*`)
  keeps a stamp per 4 KB page of its culling, display list and polygon
  memories, raised at the board's four places that write them (the CPU's
  writes and the DMA). `refresh_from(live)` copies only the pages whose
  stamps differ from the copy's: about 100 KB a frame in a race instead of
  megabytes. The board never reads the stamps, so the board is as exact as
  before (the recompiler checked against the interpreter, chapter
  [4a](../4-recompiler/4a-blocks-to-mir.md)).
  Copies come from a pool and go back to it when nobody holds them.
- **The sound thread** (`sound`, `Model3::SoundWorker` in
  `core/src/core/board/model3.cpp`): the sound boards run the frame before, line by
  line, while the main CPU runs the next one (chapter [6a](../6-sound/6a-sound.md)).
- **The main thread** (named after the program) polls the window's events
  and keys, takes the newest published frame (none new: it waits 1 ms, or
  with smoothing draws between the last two, 5e), draws the tile layers
  from the copy (`TileGen::draw`), and has the renderer draw and present.
- **At a restart** (power on, another game) the game thread waits for the
  scene thread to be idle and drops its job and its newest scene, so no
  scene of the old board is drawn over the new one.

Every thread is named with `plat::name_thread` (`core/src/core/platform/threads.*`),
so `top -H` and the state dump show `game`, `scene`, `sound`,
`jit 0`, `pack maker` and the rest by name. Each of the main ones can be
kept on chosen cores for a test: `M3_GAME_CPU`, `M3_SCENE_CPU`,
`M3_SOUND_CPU`, `M3_MAIN_CPU`, `M3_JIT_CPU` (a list such as `2,3`;
Linux and Android).

**The tile layers, made faster.** Drawing the four tile layers on the
CPU once took ~8 ms a picture at 960x540 on our laptop. The palette made
into an RGBA table once per draw, each tile's word and pattern row fetched
once per 8 pixels, and rows with an empty stencil skipped brought it to
~2.2 ms, pixel for pixel the same pictures.

## Try it

In chapter 1b's folder `try`, with the save folder `s` of chapter 3a. A
window opens for about half a minute each time; `--unthrottled` runs the
board as fast as it goes, and `--drive` steers for you from frame 1900:

```sh
P="300:coin,400:start,500-560:start,1200-1260:start,1900-4200:gas"
../build/cab603 --save s --size 960x540 --unthrottled --frames 4200 --drive 1900 --press "$P"
M3_SCENE_INLINE=1 ../build/cab603 --save s --size 960x540 --unthrottled --frames 4200 --drive 1900 --press "$P"
```

The first run in a new folder also translates the game's code and makes
the menus' logo: run each twice and keep the second. At exit the window
prints where the time went. On our laptop (i7-7600U, two cores):

```text
time: game thread: board 27.4 s, 3D scene 0.2 s, hand-over 0.8 s; picture thread: tile layers 12.1 s, renderer 14.8 s; ...
scene thread: building 16.0 s; the game thread's copies 445.9 MB (in its 3D scene time), 27 scenes replaced before they were built
4200 game frames in 28.4 s (257.0% of arcade speed)
```

and with `M3_SCENE_INLINE=1` (the scene built on the game thread, as before):

```text
time: game thread: board 24.7 s, 3D scene 12.0 s, hand-over 0.8 s; ...
4200 game frames in 37.5 s (194.5% of arcade speed)
```

The 12 s of scene building leave the game thread for the scene thread,
and the copies that replace them cost 0.2 s. The "replaced before they
were built" scenes are the mailbox at work: when the board runs ahead,
the scene thread skips to the newest.

**The threads by name.** F10 in the window writes a state dump (chapter
[15c](../15-testing/15c-debugging-tools.md)) under the save folder; at the arcade's pace, during the race:

```sh
M3_UI_SCRIPT="36:F10" ../build/cab603 --save s --size 960x540 --frames 2600 --drive 1900 --press "$P"
head -9 s/dumps/*/threads.txt
```

`threads.txt` lists each thread's share of a core over the 3 s after the
key. Ours:

```text
  cpu%       id  name             state core    total s  waits in
  68.6  1121684  cab603               S    2       16.2  drm_syncobj_array_wait_timeout...
  22.7  1121811  game                 S    1       10.6  hrtimer_nanosleep
  10.0  1121812  sound                S    3        2.7  futex_do_wait
   7.3  1121810  scene                S    0        3.4  futex_do_wait
```

At the arcade's pace the game thread sleeps most of each frame
(`hrtimer_nanosleep`); the main thread, drawing at every refresh with
smoothing (5e), is the busiest, and waits on the GPU.

## What went wrong

!!! example "The phone that could not keep up"
    On a Pixel 3 the game thread built the scene itself, and a race ran
    37-44 board frames a second instead of 57.5: building took 4.5-6.2 ms
    of every frame. With the scene thread the same 7000-frame race ran at
    55.6-57.5, time dropped for being slow fell from 33 s to 3 s, and the
    board's own time per frame even fell (from ~21 ms to 17.5 ms late in
    the race, with the scene off its core; why is a guess). The copy of
    only the changed pages was what made it pay: copying the memories
    whole each frame would have cost more than the building saved.

!!! example "A scene of the old board"
    The board is restarted when it is powered on again or the game is
    changed. A scene still being built from the old board's memories
    could then be published over the new board's first frames. The game
    thread now waits for the scene thread to be idle and drops both its
    job and its newest scene before the board restarts.

## Where the detail is

TECHNICAL.md 5a: "The game thread", "The main thread", "The tile layers,
faster", "Measured", "The scene thread", "Profiling"; TECHNICAL 17
"Phase 5b: the scene off the game thread" (the Pixel 3's numbers);
TECHNICAL 6 "The sound on its own thread"; TECHNICAL 9b3 "The state dump".
