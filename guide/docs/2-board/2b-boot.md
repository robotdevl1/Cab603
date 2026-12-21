# 2b. The boot

## What you will learn

- What the board does from power-on to the attract, screen by screen,
  and at which frame.
- How to tell from the game's own RAM where it is (the game mode byte).
- Why the boot needs a clock that runs on the board's time.
- How the window gets through the boot in a third of the time without
  changing a single frame.

It builds on [2a](2a-board-map.md) (the devices named here) and
[1c](../1-use/1c-headless.md) (the tool used to look).

## How the boot behaves

At power-on the CPU starts in the fixed program ROM, at `0xFFF00100`.
The **boot ROM**, the same Model 3 system program in every game of this
step, tests the board and then hands over to the game, which runs its own
first screens. In Power Edition, frames at 57.52 a second, with an
EEPROM already set to SINGLE:

```mermaid
flowchart LR
  a["0-50<br/>black"] --> b["~60-160<br/>header line;<br/>JTAG scans of<br/>the Real3D"]
  b --> c["~170-180<br/>system screen:<br/>CPU, clock,<br/>comm board,<br/>backup RAM, RTC"]
  c --> d["~190-225<br/>GAME<br/>ASSIGNMENTS"]
  d --> e["~230-255<br/>WARNING<br/>(Japan)"]
  e --> f["259 on<br/>the attract:<br/>flagman, SEGA<br/>PRESENTS, title"]
```

- **The tests.** For the first frames the screen is black; then RAM, then the Real3D's chips through the JTAG port, with
  only the header line ("MODEL3 SYSTEM PROGRAM ... VER.2.0a") on the
  screen.
- **The system screen.** What the boot found: the CPU's version (MPU
  VER.0007 REV.1202, the 603R), the bridge's, the processor and bus
  clock it measured, "COMMUNICATION BOARD : DOWNLOADED.", BACKUP RAM
  OK, RTC OK.
- **GAME ASSIGNMENTS.** The game's first own screen: the operator's
  settings read from the EEPROM (LINK ID, cabinet type, country,
  difficulty, laps, ...; chapter 8c).
- **WARNING.** "THIS GAME IS TO BE USED ONLY IN JAPAN ..." (the country
  the EEPROM holds).
- **The attract.** From frame 259 the game draws 3D: the flagman, SEGA
  PRESENTS, a race demo, the title, the rankings, round again until a
  coin comes.

Battle on the Edge's boot is longer (the attract from frame 539) and Scud
Race Plus's longer still (630).

**A new EEPROM** says LINK ID MASTER: the game then shows THIS IS MASTER
CONTROLLER and waits for the other cabinets of a linked set, for ever.
Our board, finding a new EEPROM, first runs the game 400 frames out of
sight (the game writes its settings), sets LINK ID to SINGLE and powers
on again from frame 0 (`Model3::single_if_new`; chapter 8c), so the
frames above hold for a new save folder too.

## The game mode byte

The game keeps one byte that says what it is doing: at `0x105005` in
RAM in both Daytona 2 games (`0x104005` in Scud Race Plus):

| Value | When |
|---|---|
| 0, 1 | the boot's screens (boot ROM, system screen, GAME ASSIGNMENTS, WARNING) |
| 2 to 0x0B | the attract |
| 0x0C | a START pressed |
| 0x0D | course and car select |
| 0x0E to 0x11 | the race |
| 0x16 to 0x19 | after the race |

Our window reads it to know when a race is on (a pad's Start pauses at
once), when the selects are on (a pad's Start is then the cabinet's
START), and when the boot is over (below). It is in `tools/dev/program_map.csv` with the
game's other known addresses.

## How we found it out

- **Pictures every few frames** from `cab603_headless`, put side by side
  (one contact sheet, not many pictures), give the screens and their
  frames; MAME's snapshots at the same frames show the same screens
  (chapter 2c).
- **The mode byte** was found by watching the game's writes to RAM over
  a whole game, from the attract through a race and back
  (`M3_RAM_WATCH`, a switch of our board's): one byte stepped with every
  change of screen, and a byte beside it counts the steps within each
  mode.
- **The clock.** The boot ROM measures the CPU's speed against the
  real-time clock: it counts while it waits for the clock's seconds to
  change. With a clock that moved once a frame the boot read
  65.794 MHz; with a clock frozen at a start date (for repeatable
  runs) it never left the system screen. The clock must run on the
  board's own time, to the instruction.

## Our code

- **The clock** (`Rtc72421` in `core/src/core/board/devices.h`): each read works
  out the time from the CPU's cycles so far (`cpu.cycles / cpu_hz`), from
  a start date: the host's time in the window, a fixed one with
  `--rtc EPOCH` for tests. The boot now reads 66.399 MHz (MAME 66.400).
- **The boot run fast** (`core/src/core/app/run.cpp`; when the boot is over: `cab::Module::booted`). The window runs the board
  unthrottled, as fast as the machine allows, from each power on until the
  game mode byte first reaches 2, whether the boot screens are on view or
  behind the menu. The board's frames are the same; only the wall clock
  changes. On our laptop, to the attract: Scud 11.0 s to 3.0 s, Battle on
  the Edge 9.4 s to 3.5 s, Power Edition 4.5 s to 3.2 s. The flag latches
  off, so a later return to mode 0 or 1 is not sped up, and a linked
  race (every PC in lock-step) is never sped up. Sound is queued only up
  to an eighth of a second meanwhile, so it does not pile up.

## Try it

In chapter 1b's folder, with a save folder whose EEPROM is SINGLE (a new
folder `s` will do: the board sets it, as above). Pictures every 20 frames to the attract, as one contact sheet:

```sh
../build/cab603_headless --frames 300 --shot-every 20 --out boot --save s --no-sound
magick montage boot/f*.png -tile 5x -geometry 248x192+2+2 boot.png
```

The sheet shows black, the header line, the system screen at 180,
GAME ASSIGNMENTS at 200-220, the WARNING at 240, then black: the
attract's first frames are 3D only, and these pictures are the tile
layers. With `--gpu 496x384` at frame 600 the flagman is there.

**Watch the mode byte.** `--dump-ram FILE` writes the 8 MB of RAM at
the end of the run, in the board's byte order:

```sh
for f in 230 258 259 270; do
  ../build/cab603_headless --frames $f --dump-ram r$f.bin --save s --no-sound > /dev/null
  echo "$f: $(xxd -s 0x105005 -l 1 -p r$f.bin)"
done
```

It prints `230: 01`, `258: 01`, `259: 02`, `270: 05`: the attract
begins at frame 259.

## What went wrong

!!! example "A note that missed a screen"
    Our notes said Power Edition's boot had no WARNING screen, only
    Battle on the Edge and Scud. The contact sheet above, made to write
    this chapter, shows one at frame 240, and MAME's snapshot at 250
    shows it too: the notes were corrected. A note is a finding, and a
    finding is checked when it is used.

!!! example "Twice as many 3D frames as frames"
    The headless summary counts more 3D frames than video frames: 924 in
    the first 700, though the first 259 have no 3D at all. It looked like the scene
    being built twice. It is the count of writes that end a batch of
    DMA to the Real3D: the game sends its scene in several batches a
    frame, as Sega Bass Fishing does, and the picture is built once.
    Not a fault, but a number to read with care.

## Where the detail is

TECHNICAL.md section 2b "The boot, as cab603_headless sees it", "The
boot run fast", 2a's note on the clock, and `tools/dev/program_map.csv`
(the mode byte).
