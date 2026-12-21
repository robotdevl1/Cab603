# 2a. Model 3 Step 2.1: chips, memory map, devices

## What you will learn

- What is on a Model 3 Step 2.1 board, chip by chip, and which of them
  the game talks to.
- Where each one sits in the main CPU's memory: the memory map every
  later chapter refers to.
- How the player's ROM chips become the files in `data/<set>/`, and why
  most of them are mapped from disk rather than read in.
- How our board (`core/src/core/board/model3.*`) is built, and how we checked it
  answers everything the game asks.

It needs only [0a](../0-start/0a-what-cab603-is.md)'s glossary; the Try it
uses [1b](../1-use/1b-import-and-play.md)'s import and
[1c](../1-use/1c-headless.md)'s tool.

## The board in one picture

A Model 3 cabinet holds one main board with several smaller boards
plugged into it. The main CPU runs the game; everything else is a device
it writes to and reads from at fixed addresses, or a board with a CPU of
its own that it sends commands to.

```mermaid
flowchart TB
  cpu["PowerPC 603<br/>166 MHz<br/>the game"]
  ram["work RAM<br/>8 MB"]
  crom["program ROMs<br/>8 MB fixed +<br/>banked windows"]
  cpu --- ram
  cpu --- crom
  cpu --> r3d["Real3D<br/>3D scene, polygons,<br/>textures (VROM)"]
  cpu --> tile["tile generator<br/>2D layers, palette"]
  cpu --> sec["315-5881<br/>decodes data"]
  cpu <--> io["I/O board 315-5649<br/>wheel, pedals,<br/>buttons, coins"]
  io <--> drive["drive board<br/>Z80: the wheel's motor"]
  cpu --> uart["serial line"]
  uart --> snd["sound board<br/>68000 + two SCSPs<br/>effects, voice"]
  uart --> dsb["DSB2<br/>68000 + MPEG<br/>music"]
  cpu <--> comm["comm board<br/>links cabinets"]
  cpu --- small["EEPROM, backup RAM,<br/>clock (RTC), IRQs"]
```

- **The CPU.** An IBM PowerPC 603R ("603ev") at 166 MHz, on a 66 MHz
  bus. It runs the whole game: physics, the AI cars, the scene for the
  3D, the HUD, and the commands to every other board. Parts 3 and 4 are
  about running its code.
- **Memory.** 8 MB of work RAM. The game copies its code from ROM into
  RAM at boot and runs it there (which is why `fn.py` dumps the RAM to
  show a routine).
- **The program ROMs ("CROM").** 8 MB at the top of the address space,
  always visible: the boot code and the game's program. Behind that,
  64 MB of data (Power Edition; more in Battle on the Edge) seen through
  two **banked windows** of 8 MB each: the game writes a bank number and
  the window shows that part.
- **The Real3D.** The 3D chips. The game builds a scene in their memories
  (a tree of culling nodes, lists of polygons, textures uploaded from the
  texture ROMs, "VROM") and starts them once a frame. Part 5.
- **The tile generator.** The 2D chip: layers of 8x8 tiles over and under
  the 3D, with a palette. The HUD, the boot screens and every text are
  drawn here (chapter 5a).
- **The 315-5881.** A security chip: the game writes an address and a key
  to it and reads back decoded data. Some of the game's tables reach the
  CPU only this way.
- **The I/O board (315-5649).** The wheel, pedals, buttons, coin slots,
  and the line to the drive board (chapter 7a, 7b).
- **The sound side.** The CPU sends bytes over a serial line (an i8251
  UART). The **sound board** (a 68000 with two SCSP sound chips) plays
  the effects and the announcer; the **DSB2** music board (another 68000
  and an MPEG decoder) hears the same bytes and plays the music
  (chapter 6a).
- **The comm board.** A 68000 board with shared memory, for linked
  cabinets (part 11).
- **Small devices.** A 128-byte EEPROM (the operator's settings, chapter
  8c), 128 KB of battery-backed RAM (records, rankings), a real-time
  clock, the interrupt controller (a vertical blank once a frame, another
  on each of the other lines, the sound board's), and a JTAG port through
  which the boot code checks the Real3D's chips.

Step 2.1 is a revision of the board, not a different machine. Our board
began as Sega Bass Fishing's (Step 1.0, our own earlier project); what
Step 2.1 changed is small and listed under "Our code" below. Scud Race
Plus runs on Step 1.5 (a 100 MHz CPU); part 12.

## The memory map

The CPU sees each device at a fixed range of addresses. This is the map
of `dayto2pe` and `daytona2`, from MAME's `model3.cpp` and checked by
running the game (below):

| Addresses | What |
|---|---|
| `0x00000000-0x007FFFFF` | work RAM, 8 MB |
| `0x84000000` | Real3D status |
| `0x88000000` | Real3D command (a write ends a frame's scene) |
| `0x8E000000` | Real3D culling RAM (the scene's tree) |
| `0x98000000` | Real3D polygon RAM |
| `0xC0000000-0xC003FFFF` | comm board |
| `0xC2000000` | Real3D DMA: copies blocks of RAM into the 3D memories |
| `0xC3000000-0xC37FFFFF` | second banked ROM window; its bank is written at `0xC3800000` |
| `0xF0040000` | I/O board 315-5649 (inputs, drive board) |
| `0xF0080000` | serial line to the sound board and DSB2 |
| `0xF00C0000` | backup RAM, 128 KB |
| `0xF0100000` | system registers: interrupts, JTAG |
| `0xF0140000` | real-time clock |
| `0xF0180000`, `0xF01A0000` | 315-5881: its input RAM, its registers |
| `0xF1000000` | tile generator: character RAM |
| `0xF10F8000` | tile generator: tile maps |
| `0xF1100000` | tile generator: palette |
| `0xF1180000` | tile generator: video registers |
| `0xF8FFF000`, `0xFEC00000`, `0xFEE00000` | MPC106 bridge: its registers, PCI configuration address and data |
| `0xFF000000-0xFF7FFFFF` | first banked ROM window |
| `0xFF800000-0xFFFFFFFF` | the fixed program ROM, 8 MB (the CPU starts at `0xFFF00100`) |

Two things about this map surprise newcomers:

- **The 3D chips are memory, not commands.** The game does not call
  "draw a triangle". It fills tables at `0x8E000000` and `0x98000000`
  (mostly by DMA from its RAM) and writes once to `0x88000000`. What the
  Real3D draws is whatever those tables hold at that moment, which is
  why a frame's 3D can be dumped and drawn again without the game
  (chapter 1c, `--dump-3d`).
- **The board's bytes are big-endian**, as the PowerPC is; our hosts are
  little-endian. Each device decides how it swaps: the Real3D's DMA has a
  register for it.

## From chips to files

The player's zip for Power Edition holds 47 chips. The board does not see
chips: it sees regions, each made of several chips interleaved. The four
program chips of the fixed ROM, for example, are 16 bits wide each and
sit side by side to make a 64-bit bus: two bytes from the first chip,
two from the second, and so on. The importer (chapter 13a) finds each
chip by its CRC-32 and lays the regions out once, into `data/<set>/`:

| File | What the board sees |
|---|---|
| `crom.bin` | the fixed program ROM, 8 MB |
| `crom_bank.bin` | the banked data ROMs, 16 banks of 8 MB |
| `vrom.bin` | the textures (VROM), 64 MB, already in the order the Real3D reads |
| `snd_prog.bin`, `snd_samples.bin` | the sound board's 68000 program and the SCSPs' samples |
| `dsb_prog.bin`, `dsb_mpeg.bin` | the DSB2's program and its MPEG music |
| `drive_prog.bin` | the drive board's Z80 program |
| `romset.json` | the set, the board's step, CPU speed, the 315-5881's key, each file's size and checksum |

The board then needs nothing from MAME and nothing from the zips. The
large files are **mapped**, not read: `crom_bank.bin`, `vrom.bin`, the
samples and the music are opened as read-only views of the file
(`mmap` on Linux and Android, `MapViewOfFile` on Windows), so only the
pages the game touches come into memory, and the system can drop them
again instead of swapping. `crom.bin` alone is read in: a few of the program's instructions are
changed as it loads (`src/games/daytona/d2_patches.h`, each only where the word
there is the one expected), and Scud's graft writes into it (part 12).

## How we found it out

- **MAME's driver** (`ref/mame-src/src/mame/sega/model3.cpp`) is the map:
  the machine configurations name the CPU and its speed, the address map
  names every device, and the `ROM_START` blocks say which chip goes where
  and how. A small script (`core/tools/dev/mame_romsets.py`) reads the latter
  into `tools/romsets.json`: facts about the board, no ROM data.
- **Our regions were checked against MAME's.** A MAME Lua script
  (`core/tools/mame/region_samples.lua`) reads 50,000 bytes from every region
  of each set as MAME loaded it, and `core/tools/dev/check_regions.py`
  compares them with ours: all equal, for all three games.
- **The game itself was asked.** Our board counts every read or write
  that reaches no device. From power-on through the attract, a coin, the
  course and car select and into a race, the count is zero.
- **The boot screens say what they see**: the CPU's version (MPU
  VER.0007 REV.1202, the 603R), the bridge's, and the bus clock the
  boot measured. Ours show the same as MAME's (chapter 2b).

## Our code

`core/src/core/board/model3.h` declares the board: the CPU, the Real3D, the I/O
board, EEPROM, clock, JTAG port, 315-5881, comm board, sound board, DSB2
(or Scud's DSB1), drive board, and the RAM and ROM regions. Reads and
writes the CPU makes outside RAM and ROM go to `Model3::read*` /
`write*` in `model3.cpp`, which choose the device by address.

What a set needs comes from its `romset.json` (`m3::Config::load`): the
step, the CPU's speed, the 315-5881's key, whether it has the second ROM
window, which music board. One board class serves every step. What
Step 2.1 changed from Bass's Step 1.0:

- **The CPU's speed** (166 MHz on a 66 MHz bus): 6806 instructions per
  line of the screen, 424 lines a frame, 57.52 frames a second. The time
  base register ticks once per ten instructions, as on the hardware.
- **The CPU's version** register: Step 2.x has the 603R.
- **The MPC106 bridge** instead of the MPC105, and the Real3D's PCI ID.
- **The JTAG chip IDs**, which the boot code checks.
- **Real3D DMA** at `0xC2000000` in place of Step 1.0's SCSI chip: a
  source, a destination, a length that starts the copy; busy for a
  while, then an interrupt.
- **The 315-5881** (`core/src/core/board/sega5881.*`), adapted from MAME's
  `315-5881_crypt.cpp` with its credit kept (`THIRD_PARTY.md`).
- **The second banked window** at `0xC3000000`, which also moves the
  first.
- **The sound board's sample banks**, wider for Daytona 2's 16 MB.
- **The clock** runs on the board's own time, to the instruction, not
  the host's (chapter 2b says why).

## Try it

In chapter 1b's folder (with `data/dayto2pe/`) and a new save folder.
Run to the attract and read the summary's first lines:

```sh
mkdir -p s
../build/cab603_headless --frames 700 --shot 180 --out o1 --save s --no-sound
```

The first line names the board: `step 21, CPU 166 MHz, 6806 instructions
per line, 315-5881 key ...`. The second counts the devices' work:

```
700 frames in 5.4 s (...); 3D frames 924 ...; Real3D DMA runs 12420, ...;
315-5881 reads 23344; unknown reads 0, writes 0
```

`unknown reads 0, writes 0` is the check of the memory map above: nothing
the game touched went unanswered. `o1/f00180.png` is the boot's system
screen: the CPU's version, the bus clock (66.399 MHz), COMMUNICATION
BOARD: DOWNLOADED, BACKUP RAM OK, RTC OK.

**The files.** `data/dayto2pe/romset.json` is plain text: the step, the
CPU's speed and each file's size and CRC. Compare the sizes with the
table above.

**An address that answers nothing.** The game never reads outside the
map, so to see what happens if it did, the board keeps a list: a run
with an unknown access prints the pages touched at the end of the
summary, each with the instruction that touched it. That list is how
each device was found missing while the board was being built.

## What went wrong

!!! example "The boot that never ended"
    The first Step 2.1 boot stopped on the system screen. The boot code
    times the CPU against the real-time clock: it waits for the clock's
    seconds to change, counting. Our clock moved only once a frame, so
    the count came out wrong (65.794 MHz); with a clock that did not move
    at all, the boot waited forever. The clock now runs on the board's
    own time, worked out from the CPU's cycles at each read, and the
    boot measures 66.399 MHz (MAME 66.400).

!!! example "A negative scan"
    With a new EEPROM (LINK ID MASTER) and no comm board, the game said
    "NETWORK BOARD NOT PRESENT" and started again; on its second pass a
    JTAG scan ran with a length of -3 and walked through memory past
    8 MB. It looked like the board needed more memory. It was a sign of
    a broken state: with the comm board modelled, the game shows THIS IS
    MASTER CONTROLLER and waits for linked cabinets, as MAME does. A
    wrong-looking access is a symptom first, and a missing device second.

## Where the detail is

TECHNICAL.md section 1 (the ROM sets, each chip and how it loads, the
files of `data/<set>/` and how they were checked), section 2 "The board,
Step 2.1" and its 2a "Our board", and 2e "The ROMs mapped from their
files" (the memory saved, the platforms).
