# 1c. The headless tool

## What you will learn

- What `cab603_headless` is for: the whole board with no window, run as
  fast as the machine allows, the same way every time.
- How to drive it: scripted inputs by frame, pictures, sound, a save folder.
- How to stop the game at an instruction, look at one of its routines, and
  draw a frame of 3D again without running the game.
- How to read its summary.

It builds on [1a](1a-build.md) and [1b](1b-import-and-play.md): a built
program and an imported game. Most later chapters' "Try it" use it.

## Why a program without a window

An emulator is checked by running it, and a window is a poor laboratory:
it runs at the game's pace, it waits for a person, and what it shows is
gone a frame later. `cab603_headless` runs the same board, CPU, recompiler
and sound as the window, but:

- **frame by frame, repeatably**: the same inputs give the same frames
  every run, so two builds can be compared picture for picture (MAME's
  Model 3 runs, by comparison, do not repeat exactly);
- **faster than real time**: about three to six times on our laptop,
  so a race is a few seconds away;
- **scripted**: inputs are given as frame ranges, so a run to the race is
  one command;
- **observable**: pictures at chosen frames, the mixed sound as a WAV, RAM
  dumps, a stop at an instruction, traces, and a summary at the end.

```mermaid
flowchart LR
  press["--press<br/>inputs by frame"] --> board["the board<br/>(same code as the window)"]
  save["--save DIR<br/>EEPROM, backup RAM"] <--> board
  board --> shots["--shot / --shot-every<br/>pictures"]
  board --> wav["--wav<br/>the sound"]
  board --> pic["--dump-3d<br/>a frame's 3D memories"]
  board --> sum["the summary"]
  pic --> again["--from-3d --gpu<br/>drawn again, no game"]
```

## Our code

`core/src/core/tools/headless.cpp` is the program (the core's `app::headless`,
started by `src/headless_main.cpp`): it parses the options, makes the
board (`core/src/core/board/model3.*`), runs it for `--frames` frames and writes what
was asked for. The inputs come from `core/src/core/tools/press.h`: a script of
`FROM-UNTIL:NAME` items, where a name is `coin`, `start`, `gas`, `brake`,
`left`, `right`, `view1`..`view4`, `gear1`..`gear4`, `test`, `service`.
The games' own options (the dome, Scud's courses, the pack makers, `--link`,
`--drive`) and their steps in each frame are Cab603's part,
`src/games/cab_headless.cpp` (`cab::Headless`, the core's `app::HeadlessGame`).
The window takes the same `--press` scripts, so a bug seen in a headless run
can be watched in the window with the same inputs.

Pictures are the **2D tile layers only** unless `--gpu WxH` is given: then
the Vulkan renderer draws the 2D and the 3D into an image of its own, on
the GPU, with no window on the desktop (`--wide` for widescreen).

## The summary

Every run ends with lines like these (a race on our laptop, the kept code
already there from an earlier run):

```
2700 frames in 13.7 s (344% of real time); pc ...; 3D frames 4880 ...
recompiler: 98.7% of the instructions run translated; blocks asked 26, ready 8752, ...
poll loops skipped: ...
DSB2: serial bytes ..., plays ..., stops ...
comm board: host accesses ..., 68000 held in reset, ...
```

- the speed against the arcade's 57.52 frames a second;
- `recompiler:` how much of the game ran as translated code, how many
  blocks were asked for and how many came ready from the kept code
  (chapters 4a, 4b), and why the rest ran in the interpreter;
- `poll loops skipped`: the CPU time saved where the game waits in a loop
  (chapter 3b);
- one line per board: the music board's commands, the comm board's state.

The first run in a new folder is slower: the same race took 17.5 s, with
79.8% translated, as the recompiler compiled its blocks while the game ran.
The second found them kept in `cache/` and ran 98.7% translated.

## Try it

In the folder of chapter 1b's import (it has `data/dayto2pe/`), with a new
save folder. A new EEPROM is made SINGLE at frame 400 (chapter 8c), then a
coin, START, START through the menus, and the gas from frame 1900:

```sh
mkdir -p s
P=300:coin,350:start,500-560:start,1200-1260:start,1900-2700:gas
../build/cab603_headless --frames 2700 --shot 2600 --out out1 --save s --no-sound --press $P
```

`out1/f02600.png` is the rolling start's HUD on blue: the tile layers
alone, 496 by 384 as the arcade draws them. The same frame with the 3D,
widescreen:

```sh
../build/cab603_headless --frames 2700 --shot 2600 --gpu 960x540 --wide --out out2 --save s --no-sound --press $P
```

**A frame's 3D, drawn again.** `--dump-3d` writes the Real3D's memories
beside each picture (`f02600.pic`); `--from-3d` draws that frame again
without the game, in about three seconds here. This is how the renderer is
worked on (part 5). A `.pic` holds game data: keep it on your machine.

```sh
../build/cab603_headless --frames 2600 --shot 2600 --dump-3d --out out3 --save s --no-sound --press $P
../build/cab603_headless --from-3d out3/f02600.pic --gpu 960x540 --out out4
```

**Stop at an instruction.** `--break ADDR` stops the first time the CPU
reaches the address and prints the registers (`--watch` prints them each
time, up to 40, and goes on; `ADDR:r3>HEX` adds a condition; quote it, as
`>` is the shell's). Power Edition's road lookup, which turns a car's
position into a cell of the road's grid, is first reached in the attract:

```sh
../build/cab603_headless --frames 2700 --break 34bdc --save s --no-sound
```

It prints `break at 00034bdc`, the registers, `stopped in frame 268`, and a
summary of the 269 frames run. With a break set every instruction goes
through the interpreter (0% translated), so that the stop is exact.

**Look at a routine.** `core/tools/dev/fn.py` runs the game to a frame once,
keeps its RAM in `out/ram/`, and prints one routine through MAME's
disassembler with every call to it (a few dozen lines; run it from the
project folder, with your games in its `data/`):

```sh
core/tools/dev/fn.py 0x34bdc
```

What we learn this way goes into `tools/dev/program_map.csv` as an address
and our own note.

**Sound.** `--wav FILE` writes the mixed sound (44.1 kHz stereo; leave out
`--no-sound`).

**A clip.** `--pipe FROM-UNTIL "COMMAND"` sends those frames' pictures, raw,
into a command (`{size}`, `{rate}` and `{from}` filled in), so ffmpeg makes a
clip with no pictures on the disk between.
`core/tools/video/make_video.py` builds a whole video from a list of such clips.

## What went wrong

!!! example "A summary that counted the frames asked for"
    Writing this chapter, the `--break` run above said "2700 frames in
    11.1 s" though it had stopped at frame 268: the summary printed the
    `--frames` given, and its speed was worked out from it, ten times too
    high. It now counts the frames run. The same week the `recompiler:`
    line had printed 213% translated after a power on, as its counts
    ran on from before the board was powered on again. A tool's
    numbers are findings too, and are checked like any other.

## Where the detail is

TECHNICAL.md section 4, "The headless tool" (every option, the renderer's
debug switches, `--variants`, `--pc-hist`, `--break` and stack walking),
and the appendices of this guide: the tools, the `M3_*` switches, the
commands.
