# 15c. Debugging tools: state dump, switches

## What you will learn

- What the state dump is: one key (F10, or both sticks held on a pad)
  that writes what the program was doing when play turned slow, on the
  player's own machine.
- What each file of a dump says, and how to read one: the last ten
  minutes second by second, each thread's share of the CPU, where the
  game thread's time goes, and where the game's CPU spends its time.
- The slow-play report that goes with it: a line every 5 s that a race
  runs late.
- The `M3_*` switches: what kinds there are, how the program reads them,
  how to set one on a phone, and a few that are used all the time.

It builds on [1c](../1-use/1c-headless.md) (the headless tool and its
options), [3b](../3-cpu/3b-poll-skip.md) (the poll-loop skip),
[5d](../5-picture/5d-threads.md) (the threads, and their names) and
[4b](../4-recompiler/4b-threads-memory-kept.md) (the recompiler's
threads and memory). Every switch is listed in the appendix,
[`M3_*` switches](../appendix/switches.md).

## How the hardware behaves

The "hardware" in this chapter is the player's machine, as it runs us.

- **Slow play often has its cause outside the game.** Cab603 runs several
  threads at once (5d): the game, the 3D scene, the sound, the picture,
  and at times a maker (a dome, a Scud pack, a logo) with its own
  recompiler. Another program on the machine, a core shared, memory
  running out, or a CPU or GPU slowed by heat each shows as the same
  thing: frames late.
- **What a moment was like is gone after it.** A slowdown that comes once
  in an hour cannot be asked to come back. The only record is the one
  taken at that moment, on that machine.
- **The operating system keeps count for us.** On Linux (and Android)
  `/proc/self/task/*/stat` gives each thread's CPU time, its state and
  the core it last ran on, and `wchan` what it waits on in the kernel;
  `/sys` gives each core's clock, the temperatures and, for AMD's GPUs,
  how busy the GPU is. Windows has no such files: there the dump leaves
  the thread table out.
- **The game's CPU waits most of the time.** In the arcade the PowerPC
  finishes a frame's work early and spins in a few short loops until the
  next interrupt (3b). Where it is, sampled often, shows both how much it
  waits and where its work is.

## How we found it out

1. **A bug that would not come back** (bug 18). Twice, on the 780M PC,
   SUPER BEGINNER's frame rate fell to single digits partway through a
   second race. Headless runs of the same races (laps poked short,
   specials fired, wall time every 100 frames) never slowed. Something
   only the window did, only on that machine, only after a while.
2. **First, a line in a log.** The slow-play report: each 5 s of play,
   the game thread counts frames run more than two frames late, and
   writes a line if over a quarter were; the picture thread writes one
   if it drew under half the board's rate. On the console and in
   `<save>/slow.log`.
3. **Then the dump.** A line says *that* it was slow, not *why*; the
   maintainer's next sighting needed more. F10 was made the same day to
   write everything we could think of asking, and the maintainer pressed
   it on the next slow race.
4. **The answer was in the first dumps.** After 16 minutes of play the
   process held 20 GB of the machine's 24 (the history's memory column
   climbing all the way), the machine was swapping, and the GPU, which
   shares that memory, sat at its lowest clock. `game.txt` showed 58,073
   blocks translated: the recompiler kept every block's compiler data
   (about 340 KB a block). Not SB's at all: any course, once enough code
   was translated. Fixed in the recompiler (4b), found with one key press.
5. **The switches came with the work.** Each part of the program got its
   own `M3_*` switches as it was written: a print, a part turned off, a
   value tried. They stay, so that the next question about that part
   starts from a tool and not from nothing.

## Our design and code

### The state dump

F10 in the window (on a pad: both sticks pressed in, L3 and R3, held one
second; the phone's app too) makes
`<save>/dumps/YYYYMMDD-HHMMSS/` and fills it from three threads, so that
writing it does not stop the game:

| File | Written by | What |
|---|---|---|
| `info.txt` | the picture thread, at once | set, window mode, frames, pictures, GPU, window and drawn size, MSAA, bloom, widescreen, smoothing; each thread's time so far |
| `history.csv` | the picture thread, at once | a row a second for the last ten minutes: board and picture rates, ms a frame and a picture, process CPU, frames late, game mode, course, special, a Scud pack being made, memory (RSS and malloc's heap) |
| `threads.txt` | a thread of its own, 3 s | each thread's CPU % over 3 s, state, core, kernel wait; the machine before and after: load, memory, clocks against their maximum, governor, temperatures, the GPU's busy % (AMD) |
| `game.txt`, `ram.bin` | the game thread | the work RAM at the key; then 288 frames (5 s) measured: ms a frame by board part, the scene thread, game state, PREPARE's jobs under way, the last scene's size, the recompiler's counts and their growth, the main CPU's 40 busiest places |
| `picture.png` | the picture thread | the next picture drawn |
| `settings.ini`, `slow.log` | copied | the settings in use, the slow-play lines so far |

The window's title names the folder for 8 s, and a line goes to the
console and `slow.log`. `ram.bin` and `picture.png` come from the game:
a dump stays on the machine that made it, like any capture.

```mermaid
flowchart LR
  K["F10 / L3+R3"] --> P["picture thread: info.txt, history.csv"]
  K --> T["'state dump' thread: threads.txt (3 s)"]
  K --> G["game thread: ram.bin, then 5 s measured: game.txt"]
  K --> N["next picture: picture.png"]
```

- **The history is always kept.** The picture thread adds one row a
  second from the start (`ui::StateDump::add`, at most 600 rows): when
  the key is pressed, the minutes *before* it are already there. That is
  how bug 18's memory climb was seen.
- **Threads have names.** `plat::name_thread` names each of ours (`game`,
  `scene`, `sound`, `jit N`, `dome maker`, `pack maker`, `logo maker`,
  `state dump`, ...), so the table says which part is busy.
- **The CPU's places.** While `game.txt` is measured, the board pushes
  the main CPU's PC at the end of every run slice (about one a raster
  line) into a list; the dump counts them. The same list is the headless
  tool's `--pc-hist`. Look an address up with `core/tools/dev/fn.py`.

### The slow-play report

Only at the arcade's pace (an `--unthrottled` window has no pace to
miss), and not in the boot's first 1200 frames (its code is being
translated). Each line holds what was found to matter: ms a frame, the
longest frame, the sound thread's share, the game mode, course,
special, a Scud pack being made, and PREPARE's jobs under way. At most
200 lines a run.

### The switches

An `M3_*` environment variable turns on a print, turns off a part, or
sets a value to try. About 250 of them; by kind:

| Kind | Examples | What |
|---|---|---|
| `M3_PRINT_*` (about 95) | `M3_PRINT_MODE`, `M3_PRINT_MODELS`, `M3_PRINT_SMOOTH` | print what a part does, as it does it |
| `M3_NO_*` | `M3_NO_JIT`, `M3_NO_POLL_SKIP`, `M3_NO_FLIPBOOK` | a part off, to see what it changes |
| `M3_LOG_*` | `M3_LOG_GPU_TIME`, `M3_LOG_PAD`, `M3_LOG_LATE` | the window's running logs |
| values | `M3_MSAA=4`, `M3_SMOOTH_T=0.5`, `M3_AI_DAMAGE=25` | a number tried without a rebuild |
| RAM | `M3_RAM_AT`, `M3_RAM_POKE`, `M3_RAM_WATCH` | the game's memory saved, written, watched |
| scripts | `M3_UI_SCRIPT`, `M3_UI_SHOTS` | keys pressed and pictures taken in the window, by time |

- **Read once.** A switch is read when its part starts, or at its first
  use into a `static const` (`getenv` is slow on Windows; never in a
  per-frame or per-polygon path).
- **On the phone**, an app has no environment of its own: `--env
  NAME=VALUE` on the command line sets one before anything reads it
  ([14b](../14-android/14b-app.md)).
- **Exact by default.** A switch that only prints changes nothing the
  game sees: a run with it gives the same frames as without (our runs
  repeat frame for frame; [15a](15a-tests.md)).

### The files

| File | What |
|---|---|
| `core/src/core/ui/state_dump.h`, `.cpp` | the history, the folder, `threads.txt` (threads and the machine) |
| `core/src/core/app/run.cpp` (`dump_now`, the game thread's dump part, the slow-play report; the game's lines: `cab::Module::dump`, `dump_state`, `slow_status`), `core/src/core/app/slow_log.h` | `info.txt`, `game.txt`, `ram.bin`, the picture; the slow lines |
| `core/src/core/platform/threads.*` | thread names, the process's CPU time, a thread's core |
| `core/src/core/ui/prepare.*` (`Preparer::making`) | PREPARE's jobs under way, for the report and the dump |
| `core/src/core/board/model3.h` (`pc_samples`) | the PC at each run slice's end |

## Try it

**Setting up.** In the folder of chapter 1b's import (`data/dayto2pe/`),
with a new save folder each run; a new EEPROM is made SINGLE by the
program (8c). The script is 1c's, to the rolling start:

```sh
P=300:coin,350:start,500-560:start,1200-1260:start,1900-4000:gas
```

The window runs need a desktop; they open a small window for about a
minute. Numbers are from the laptop (i7-7600U, four threads).

**A dump at the rolling start.** `M3_UI_SCRIPT` presses F10 at 55 s of
the window's clock; the game runs at the arcade's pace:

```sh
mkdir a && M3_UI_SCRIPT="55:F10" timeout 70 ../build/cab603 --save a --size 960x540 --frames 4000 --press $P > a.log
grep 'slow game' a.log | tail -1
```

This was the first run in this folder: the dome (chapter 10a) was not
made yet, so PREPARE made it in the background, beside the race. The
report saw it (shortened):

```text
slow game: 140 of 167 frames late in 5.0 s; board 29.5 ms a frame (max 52.0; ...); frame 3078, mode 11, ...,
  Scud pack being made no, preparing Battle on the Edge's dome (Beginner's other scenery)
```

The dump says the same from three sides:

```sh
D=$(ls -d a/dumps/*/)
grep -E 'frames a second|^ms a frame|preparing' $D/game.txt
sed -n 3,8p $D/threads.txt
cut -d, -f1,2,4,9,12 $D/history.csv | tail -3
```

```text
the game thread over 288 frames from 2777, 8.41 s of wall time (...); 34.2 frames a second (the arcade's 57.52)
ms a frame: board 28.58 (main CPU 26.84, sound board 13.09, music boards 2.99, ...), 3D scene 0.15, hand-over 0.48; the arcade's frame 17.38
preparing: Battle on the Edge's dome (Beginner's other scenery)
  cpu%       id  name             state core    total s  waits in
  70.6   121605  dome maker           R    1       48.5
  68.9   121603  game                 R    2       38.1
  44.0   121477  cab603               R    0       26.7
  35.6   121602  scene                R    3       14.9
  35.3   121606  jit 0                R    3       16.8
```

34 frames a second, where the arcade runs 57.5; the dome maker and its
recompiler (`jit 0`, the second of that name) take most of two of the
laptop's four threads. Another program (not ours) was using most of a
core during this run too, which `threads.txt`'s machine part shows as
the load. Then the dome alone, once (about 3 minutes here), and the same
run in a new folder:

```sh
../build/cab603_headless --make-dome
mkdir a2 && M3_UI_SCRIPT="55:F10" timeout 70 ../build/cab603 --save a2 --size 960x540 --frames 4000 --press $P > a2.log
grep -cE 'slow (game|pictures)' a2.log; grep -E 'frames a second|^ms a frame|preparing' a2/dumps/*/game.txt
```

```text
0
the game thread over 288 frames from 2563, 5.01 s of wall time (...); 57.5 frames a second (the arcade's 57.52)
ms a frame: board 7.40 (main CPU 6.92, sound board 2.93, music boards 0.65, ...), 3D scene 0.03, hand-over 0.17; the arcade's frame 17.38
preparing: nothing
```

No slow lines; the board takes 7.4 ms of each 17.4 ms frame, and
`threads.txt` shows the game thread asleep between frames
(`hrtimer_nanosleep`). `picture.png` is the rolling start, as the
window drew it.

**Where the game's CPU is.** The end of `game.txt` is the main CPU's
busiest places:

```sh
sed -n '/busiest/,+4p' a2/dumps/*/game.txt
```

The first three addresses together hold about 60% of the samples. One
routine; look at it:

```sh
cd .. && core/tools/dev/fn.py 0x4ca2c; cd try
```

It is the wait loop that chapter 3b skips (`tools/dev/program_map.csv`
names it `wait_dec_reload`): the CPU waiting for an interrupt handler.
The next group is the wait for the Real3D's DMA. So in the game's own
time the CPU had most of each frame to spare; when the board ran slow
above, the cause was the host's cores, not the game's work.

**The same headless.** Switches print as the game runs; `--pc-hist`
gives the same list as the dump; `M3_RAM_AT` writes the RAM at a frame
as `ram.bin` does:

```sh
mkdir s && M3_PRINT_MODE=1 M3_RAM_AT=2600 ../build/cab603_headless --frames 2700 --out sw --save s \
  --no-sound --press $P --pc-hist 2000 > sw.log
grep -E '^mode (308|1903|2060|2276) ' sw.log; grep -E 'frames in|poll loops' sw.log
xxd -s 0x105005 -l 2 sw/ram02600.bin; xxd -s 0x105005 -l 2 a/dumps/*/ram.bin
```

```text
mode 308 0c 00
mode 1903 0d 0d
mode 2060 0e 00
mode 2276 0f 06
2700 frames in 30.4 s (154% of real time); ...
poll loops skipped: 76.9% of the CPU's cycles
00105005: 0f06
00105005: 0f06
```

`M3_PRINT_MODE` prints the game's mode and sub-mode (the two bytes at
`0x105005`) each time they change: 0x0c the coin, 0x0d the selects,
0x0f the race's start (sub-modes 0-5 the GENTLEMEN screen, 6 the rolling
start); the dumps above, later in the race, say mode 11. The headless RAM at frame
2600 and the window's dump hold the same two bytes there. With the
poll-loop skip turned off by its switch, the same frames take four times
as long:

```sh
M3_NO_POLL_SKIP=1 ../build/cab603_headless --frames 2700 --out sw2 --save s --no-sound --press $P | grep -E 'frames in|poll'
```

```text
2700 frames in 119.1 s (39% of real time); ...
poll loops skipped: 0.0% of the CPU's cycles
```

**On a pad and on the phone**: hold both sticks pressed in for a second.
The dump goes under the app's save folder; chapter 14c's 22-minute test
took dumps at 10 and 22 minutes to see its memory stay steady and its
pace.

## What went wrong

!!! example "Twenty gigabytes, found by one key"
    Bug 18 looked like SUPER BEGINNER's: the second race slowed. The
    maintainer's dumps showed the process holding 20 GB of 24 after 16
    minutes, rising in `history.csv` from the start, and 58,073 blocks
    translated in `game.txt`. The recompiler kept its compiler's data for
    every block it ever made; it showed on whatever course was raced
    once enough code had been translated. Fixed in the recompiler
    (TECHNICAL 8 "The recompiler's memory"); without the history's
    memory column the climb would not have been seen.

!!! example "A slow line that did not name the cause"
    Written for this chapter, the first Try it run was slow, and the
    report said "Scud pack being made no": it knew only of Scud's packs.
    The cause, the dome being made, was only in `threads.txt`'s table.
    The slow-play line and `game.txt` now name PREPARE's jobs under way
    (`Preparer::making`).

!!! example "No slow lines when racing unthrottled"
    An `--unthrottled` window at 39 frames a second wrote no slow lines:
    the report checks frames against the arcade's pace, which an
    unthrottled window has not got. Its dump still shows the speed.
    Test the report at the arcade's pace.

## Where the detail is

TECHNICAL.md 9b3 "The state dump", 4 "The headless tool" (`--pc-hist`
and the other options), 7 (the poll-loop skip and the wait loops), 8
"The recompiler's memory", and the bug 18 note "SB's slow second race
and the slow-play report"; the appendix's [`M3_*`
switches](../appendix/switches.md); `core/src/core/ui/state_dump.*`.
