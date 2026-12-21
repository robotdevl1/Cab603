# 12a. Scud Race Plus on the core

## What you will learn

- What makes **Scud Race Plus** (1997, `scudplus`) a different Model 3
  from Power Edition: a **Step 1.5** board with another PCI bridge, its
  SCSI chip at another address, and a music board with a **Z80 and an MPEG
  decoder** (the DSBZ80) in place of the DSB2.
- The two small board fixes that made it boot, and why the comm board
  has to answer even in a single-player game.
- How Scud's course select reads the **wheel's position**, where it keeps
  the course, and its music list.
- How the window plays both games on one board: the Game row, each set's
  own saves, settings and logo.
- How we compared our Scud with MAME's, frame for frame.

It builds on [2a](../2-board/2a-board-map.md) (the board's memory map),
[2c](../2-board/2c-mame.md) (MAME as the reference),
[6a](../6-sound/6a-sound.md) (the sound board and the DSB2) and
[8c](../8-front-end/8c-eeprom.md) (the EEPROM's settings record).

## How the hardware behaves

The CPU, the tile generator, the Real3D, the SCSP sound board and the
I/O board are the ones of chapters 2-7. What differs (MAME's
`model3.cpp`, the `scud` machine and `init_scudplus`):

| | Power Edition (Step 2.1) | Scud Race Plus (Step 1.5) |
|---|---|---|
| CPU | PowerPC 603e, 166 MHz | PowerPC 603e, 100 MHz |
| PCI bridge | MPC106 | **MPC105**, its registers at `0xF8FFF000` |
| 53C810 (a SCSI chip used as the Real3D's DMA engine) | none: Step 2's DMA is the board's own | **`0xC1000000`** (the original Scud: `0xF9000000`) |
| 315-5881 decryption | yes | none |
| music board | DSB2: a 68000 and MPEG | **DSBZ80**: a Z80 and MPEG |
| devices at `0xF0xxxxxx` | | also seen at `0xFExxxxxx`: the program reads the I/O board at `0xFE040000` |

**The DSBZ80** hears the same serial bytes as the sound board. Its Z80
runs the first 32 KB of the music ROM, with RAM above. A serial chip at
ports `0xF0` / `0xF1` interrupts it for each byte; the MPEG player is a
handful of ports: play once or loop, a start and an end address in the
stream, a loop start and end written while it plays, the volume (the
program fades with it) and stereo or one side.

**The game's music**: the bytes `AF 6F nn` start tune *nn*. Nine tunes
(1-9) loop for good. Six are placed:

| Tune | Where |
|---|---|
| 1 | MEDIUM's race |
| 2 | BEGINNER NIGHT's race |
| 3 | BEGINNER DAY's race |
| 4 | SUPER BEGINNER's race |
| 5 | EXPERT's race |
| 6 | the course and car selects |

**The course select follows the wheel's place**, not steps: the wheel
held at a position highlights the course under it, and the **accelerator**
decides (START does not). From left to right: SUPER BEGINNER, BEGINNER
DAY, BEGINNER NIGHT, MEDIUM, EXPERT; centre is BEGINNER DAY. The course is
kept in work RAM as an index, in the game's own order:

| Index | Course | Laps (default) |
|---|---|---|
| 0 | BEGINNER DAY | 4 |
| 1 | MEDIUM | 3 |
| 2 | BEGINNER NIGHT | 4 |
| 3 | EXPERT | 3 |
| 4 | SUPER BEGINNER | 6 |

**The EEPROM** is framed as Daytona 2's (the `M3SEGA` header, the same
CRC over the record, the record twice: [8c](../8-front-end/8c-eeprom.md))
and most settings sit at the same offsets: LINK ID +18, CAR NUMBER +19,
COUNTRY +12 (but 0 JAPAN, 1 USA, 2 EXPORT), COIN/CREDIT setting +11 (#27
is FREE PLAY), DIFFICULTY +21, GAME MODE +23, MOTOR POWER +26, and the
five courses' laps at +28..+32 in the index order above. Japan ignores
the laps (they show only outside Japan). With COUNTRY USA the game boots
as **Sega Super GT**, its American name.

## How we found it out

1. **It hung at once.** The boot ROM's first act is a PCI configuration
   read of the bridge; it wants the MPC105's vendor and device numbers and
   otherwise loops for ever. Our board had always answered as an MPC106.
   MAME's `mpc105_init` gave the values; Step 1.x boards now get them.
2. **No 3D.** The program wrote its DMA requests to `0xC1000000`, where
   our board had no 53C810. MAME places it there for every Step 1.5 set
   but the original Scud.
3. **Frozen at the first settings screen.** A new EEPROM is LINK ID
   MASTER, so the program sends the comm board mailbox commands and spins
   until the board answers. Our simulated board answered only when a link
   was set up. Now it always answers; the link itself still needs a
   link ([11a](../11-linked-play/11a-linked-play.md)). The spin:
   `core/tools/dev/fn.py 0xc0b4 --set scudplus`.
4. **The course select.** Steering seemed to do nothing, because every
   test let the wheel go back to the centre before the accelerator, and
   centre is BEGINNER DAY. RAM dumps (`--dump-ram`) with the wheel held at
   different places found the index byte and the thresholds.
5. **The music board** was checked against MAME by a Lua script logging
   the Z80's port writes (`core/tools/mame/dsbz80_ports.lua`): the same writes
   at the same times, the same stream addresses and loops. The tune list
   came from playing the board alone, every *nn* from 0 to 255
   (`--dsb-track nn`), and `M3_LOG_DSB=1` in a race on each course.
6. **The settings** were mapped as Daytona's were: our own board through
   the TEST menu, one change a run, the saved EEPROMs compared.

**Compared with MAME** (both from a SINGLE EEPROM, the same presses, a
shot every 300 frames to 9000): the two runs **agree frame for frame
through a race**: the selects with the same countdowns, the same course,
the same race timer, speeds and places at every shot, RESULT and GAME OVER
on the same shots. (In MAME Scud's accelerator is the input called *Pedal
1*; *Accelerator Pedal* does nothing.) The differences:

- MAME's whole 3D is about **1.25x larger**. Scud's world viewports clip
  at 50 degrees; MAME's frustum formula magnifies that. Its course map
  shows which is right: in MAME the map runs off both sides of its own
  viewport, in ours it fits with a margin
  ([5b](../5-picture/5b-scene-walk.md)).
- The AM2 badge in the attract shows in ours, not in MAME: a stencil of
  tile layer 1 read in our bit order puts it exactly over the badge,
  in MAME's over empty columns ([2c](../2-board/2c-mame.md)).
- The aquarium tunnel's glass is see-through in ours, opaque blue in
  MAME (which marks Scud NOT WORKING); not looked into.

## Our design and code

**The board** (`core/src/core/board/model3.*`): `Config` per set says the step, the
bridge, `scsi_base` and the music board, all from the set's `romset.json`
(`scsi_base` is its `"scsi"`, read from the set's init function in MAME by
`core/tools/dev/mame_romsets.py`; a folder made before that field asks the
game's table). Loading a set clears the page
map and unloads the other music board's program, so one `Model3` runs
either game.

**The DSBZ80** (`core/src/core/sound/dsbz80.*`, from MAME's `dsbz80.cpp`, BSD-3): a
Z80 core (superzazu/z80, MIT, fetched at build time) at 4 MHz (MAME's
guess), the serial chip, and and the MPEG player, with the same MPEG decoder as the DSB2 (`mpeg_audio.h`).
Its streams are resampled to 44.1 kHz and mixed with the sound board's
output under the Music volume.

**The window** (`core/src/core/app/run.cpp` with Cab603's `cab::Module`, `src/games/cab_module.*`, `cab_race.cpp`; menus in [8a](../8-front-end/8a-menus.md)):

- The main menu's **Game** row loads the other set on the same board at
  its next restart (about half a second); the recompiler's cache is per
  set, and so are the saves (`<save>/<set>/`).
- **Game options** for Scud: game mode, the five courses' laps,
  difficulty, free play, region, attract sound; written into Scud's own
  EEPROM offsets (`ScudSettings`, `scud_get_settings` /
  `scud_set_settings` in `d2_eeprom.h`) and kept as `scud_*` lines in
  `settings.ini`.
- Daytona-only parts stay with Daytona: the dome, the HUD spread (Scud
  has its own, [9a](../9-widescreen/9a-widescreen.md)).
- The menu's music for Scud is a second DSBZ80 of the menu's own playing
  `scud_menu_music` (1-9, default 1).
- **Scud's logo** is cut from its tile layers at attract frame 4300 (its
  title has no 3D): [8b](../8-front-end/8b-arcade-look.md).

## Try it

In chapter 1b's folder `try`, with Scud Race Plus imported. A new save
folder `sc`: the board makes the new EEPROM SINGLE, as for Daytona.

**A race on BEGINNER DAY**: a coin, START, the wheel held at the centre
(`a0=80`) while the accelerator decides, then the gas taps through the
car and mission selects and the gas held:

```sh
mkdir -p sc
P=1300:coin,1400:start,1500-1720:a0=80,1700-1710:gas,1900-1910:gas,2100-2110:gas,2300-2310:gas,2500-4200:gas
../build/cab603_headless --data data/scudplus --save sc --frames 4200 --shot 1350,1600,2400,4200 \
  --gpu 496x384 --out scr --no-sound --press $P | grep 'frames in' | sed 's/; pc.*//'
magick scr/f01350.png scr/f01600.png scr/f02400.png scr/f04200.png +append scud.png
```

```text
4200 frames in 18.6 s (393% of real time)
```

In `scud.png`: the course select with its timer at 15, then at 10 with
BEGINNER DAY framed in red; the mission select (BEGINNER / AUTOMATIC
chosen); and the race, LAP 1/4, the yellow 911 at 101 km/h on the harbour
road, 39th of 40, the course map bottom right. The menus are Japanese:
the new EEPROM's COUNTRY is JAPAN.

**The wheel picks the course.** The same presses with the wheel at
`E8` (far right), the RAM dumped at the end, and the music bytes logged
(the sound runs here, so no `--no-sound`):

```sh
for c in 80 E8; do
  ../build/cab603_headless --data data/scudplus --save sc --frames 4000 --out sc$c --no-sound \
    --dump-ram sc$c/ram.bin --press ${P//a0=80/a0=$c} > /dev/null 2>&1
  python3 -c "d=open('sc$c/ram.bin','rb').read(); print('$c: course index', d[0x10FAA4])"
done
M3_LOG_DSB=1 ../build/cab603_headless --data data/scudplus --save sc --frames 3200 --out scm \
  --press ${P//a0=80/a0=E8} 2>&1 \
  | awk '/rx/ {b[++n]=$3; t[n]=$4} END {for(i=1;i<n-1;i++) if(b[i]=="af"&&b[i+1]=="6f") print "music", b[i+2], "at", t[i+2] " s"}' \
  | tr -d '('
```

```text
80: course index 0
E8: course index 3
music 00 at 13.858 s
music 06 at 22.762 s
music 05 at 46.818 s
```

Centre is BEGINNER DAY (0), far right EXPERT (3). The music: 0 (stop) after
the warning screen, 6 for the selects, 5 for EXPERT's race.

**The comm board's mailbox spin** that froze the first runs:

```sh
../tools/dev/fn.py 0xc0b4 --set scudplus | head -4
```

It reads the mailbox register and loops while bit 15 is set: a board
that never answers keeps it there for ever.

## What went wrong

!!! example "A loop in the boot ROM"
    The very first Scud run sat in the boot ROM a few instructions in. Its
    first act reads the PCI bridge's identity; Scud's board has an
    MPC105, and ours reset the bridge as an MPC106 on every step. The
    bridge now takes the values of the board's step.

!!! example "Steering did nothing on the course select"
    Every scripted test picked BEGINNER DAY, wherever it steered. The
    select reads the wheel's position at the moment the accelerator is
    pressed, and the tests let the wheel return to centre first. Holding
    the wheel through the accelerator press (`1500-1720:a0=C0`) picks
    MEDIUM. In the window a pad's stick or a wheel works as the cabinet's;
    the keyboard's eased steering reaches the end courses easily, the
    middle ones by holding a part turn.

!!! example "The menu wrote Daytona's settings into Scud's EEPROM"
    The window's Game options wrote Daytona's offsets, which in Scud's
    record are partly other settings. Scud's options now have their own
    rows and their own writer; Daytona-only parts (the dome chooser, the
    operator settings) are kept to Daytona's sets.

!!! example "MAME's race stood still"
    MAME's Scud sat at 0 km/h with the accelerator held. Its input is
    called *Pedal 1*, not *Accelerator Pedal*; a Lua script naming the
    wrong one changes nothing without an error.

Not done: the SCSP's effects not yet listened to by ear in Scud.

## Where the detail is

TECHNICAL.md 14 "Scud Race Plus" (the board fixes, the DSBZ80 and its
ports, the music list, the course select, the EEPROM and settings, the
window, the logo, the comparison with MAME); `core/src/core/board/model3.*`
(`Config`, the MPC105), `core/src/core/sound/dsbz80.*`, `src/games/daytona/d2_eeprom.h`
(`ScudSettings`), `core/src/core/app/run.cpp` (the Game row),
`core/tools/mame/dsbz80_ports.lua`.
