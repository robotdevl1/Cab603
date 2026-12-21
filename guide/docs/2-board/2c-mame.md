# 2c. MAME as the reference

## What you will learn

- Why MAME is our reference for how the board behaves, and where it is
  not.
- How to get a Daytona 2 game in MAME past its first boot, which waits
  for ever.
- How to script MAME: inputs at frames, snapshots, and waiting for what
  is on the screen rather than for a frame number.
- How to compare its pictures with ours when its runs never repeat.

It builds on [2b](2b-boot.md) (the screens named here). You need MAME
(0.289 is the version we use) and its Lua scripting, which is built in.

## Why MAME

Cab603 is written clean room (chapter 0a): from how the hardware
behaves, not from anyone's port of these games. MAME's Model 3 driver
is the best description of that hardware there is: its source names
every chip, address and ROM layout, and it is under the BSD-3 licence,
so a part of it may be adapted with its credit kept (the 315-5881, chapter
2a). And it runs: for a question the source does not settle, we run the
same moment in MAME and in our board and compare.

But `dayto2pe`, `daytona2` and `scudplus` are marked **NOT WORKING** in
MAME. It runs them well enough to compare the boot, the menus, the
attract and a race, but it is slow (about a third of real speed on our
laptop in 3D) and some of its pictures are wrong. So MAME is read as evidence, not as the answer: where
ours differs, we find out which one the hardware agrees with before
changing anything. Supermodel, a Model 3 emulator under the GPL, is the
second witness: run and read, never copied.

## How MAME behaves with these games

- **The first boot waits for ever.** A new EEPROM has LINK ID MASTER,
  so the game shows THIS IS MASTER CONTROLLER and waits for linked
  cabinets (we watched 90 s). It must be set to SINGLE once, in the TEST
  menu, and the NVRAM folder kept.
- **The TEST menu** is reached with the TEST button (MAME's input
  "Service Mode") and moved with SERVICE ("Service 1"); after it opens,
  it reads no input for about 300 frames. LINK ID steps MASTER, SLAVE,
  LIVE, SINGLE.
- **Runs do not repeat.** The real-time clock reads the host's time, so
  each run drifts by a few frames from the last. Scripts therefore wait
  for what is on the screen (a white pixel where the menu's arrow should
  be), and pictures are matched by what they show, not by frame number.
  Ours do repeat: our clock runs on the board's time (chapter 2b).
- **The system screen** reads MPU PROCESSOR CLOCK 66.400 MHz; ours
  66.399. Not looked into: nothing the game does afterwards has shown a
  difference from it.
- **The attract**, about 150 s long: the flagman, SEGA PRESENTS, a race
  demo, the SEGA logo, the title, a play demo with hint text, the
  RANKING tables. MAME draws some of the hint panels as grey boxes: its
  own fault, in the tile generator's stencil (chapter 5a).

## How we use it

Our MAME scripts are in `core/tools/mame/` (the core's, for any Model 3
game) and `tools/mame/` (Cab603's, which know Daytona 2's menus and RAM:
`link_single.lua`, `testmenu.lua`, `drive_replay.lua`), each a Lua file
given to MAME's `-autoboot_script`, with its settings in the environment:

| Script | What it does |
|---|---|
| `link_single.lua` | opens the TEST menu, sets LINK ID to SINGLE, leaves, takes a snapshot and exits |
| `shots.lua` | snapshots at frames (`SHOTS=a,b,c` or `SHOT_EVERY=N`), and inputs held over frame ranges (`PRESS`) |
| `testmenu.lua` | presses in the TEST menu timed from its opening, with snapshots |
| `drive_replay.lua` | plays our autopilot's wheel into MAME and logs the car each frame (to compare the physics) |
| `trace.lua` | a trace of the main CPU, an instruction a line (needs MAME's debugger: `-debug -debugger none`) |
| `region_samples.lua` | samples every ROM region as MAME loaded it (chapter 2a) |

Inputs in `PRESS` are `FROM-UNTIL:PORT:FIELD`, with `=VALUE` for an
analog one: `1300-1305:IN0:Coin 1`, `2900-7000:AN1:P1 Pedal 1=255`.
MAME keeps an input's value until it is set again, so when two presses
share an input in one frame `shots.lua` combines them before setting it
once (an earlier version let an idle press undo an active one).

MAME is slow and its runs are long: we run it in the background and look
at one contact sheet of its snapshots, never at each picture.

## Try it

From chapter 1b's folder, with your zips in `~/roms` (MAME wants
`segabill.zip` there too: the cabinet's billboard, which it insists on and
we never use). First the SINGLE EEPROM, made once (a few minutes):

```sh
mame dayto2pe -rompath ~/roms -video none -sound none -nothrottle \
  -nvram_directory nv -cfg_directory cfg -snapshot_directory snap \
  -snapname 'single/f%i' -noplugins \
  -autoboot_script PATH/TO/Cab603/tools/mame/link_single.lua
```

It prints each step as it sees it on the screen (the test menu, GAME
ASSIGNMENTS, ...) and leaves `nv/dayto2pe/eeprom` and `backup`. Keep
`nv` and run from a copy of it, so every run starts the same.

Then three moments of the boot (about 30 s):

```sh
cp -r nv nv-run
SHOTS=180,250,600 mame dayto2pe -rompath ~/roms -video none -sound none \
  -nothrottle -seconds_to_run 12 -nvram_directory nv-run -cfg_directory cfg \
  -snapshot_directory snap -snapname 'boot/f%i' -noplugins \
  -autoboot_script PATH/TO/Cab603/core/tools/mame/shots.lua
```

Snapshots are numbered by shot, not by frame: `snap/boot/f0000.png` is
frame 180 (the system screen), `f0001` 250 (the WARNING), `f0002` 600
(the flagman), and the last is taken as MAME exits. Ours at the same
moments, from the same EEPROM and backup RAM. The EEPROM file is the
same in both; MAME's backup RAM file holds the board's 64-bit words in
the host's byte order, ours in the board's, so each 8 bytes are turned
round:

```sh
mkdir -p s && cp nv/dayto2pe/eeprom s/eeprom.bin
python3 -c "import sys; a=open(sys.argv[1],'rb').read(); open(sys.argv[2],'wb').write(b''.join(a[i:i+8][::-1] for i in range(0,len(a),8)))" nv/dayto2pe/backup s/backup.bin
../build/cab603_headless --frames 600 --shot 180,250 --out ours --save s --no-sound
../build/cab603_headless --frames 600 --shot 600 --gpu 496x384 --out ours3d --save s --no-sound
```

The system screens agree line for line but for the clock's last digit;
the WARNING is the same; the flagman stands the same, a moment apart
(MAME's run has drifted).

## What went wrong

!!! example "Only the last press worked"
    Our first `shots.lua` set each press in turn every frame: a press
    outside its range set its input to 0, a press inside set it to 1. With
    two presses of the same input (a coin, then a second coin), the idle
    one undid the active one, so only the last-listed press of each input
    ever reached the game. The fix combines all presses of an input
    first. The same script had been copied into our earlier Sega
    Bass Fishing project, and was fixed there too.

!!! example "Grey boxes that were MAME's"
    In MAME's attract some panels of the hint text are grey boxes, and
    ours, which had taken MAME's reading of the tile generator's per-line
    stencil, drew the same. Read the other way round (bit 15 the leftmost
    column, not bit 0) the stencil's masks fit the text and its frame
    exactly; MAME's order also cuts COURSE SELECT, the lap counter and
    Scud Race Plus's AM2 badge, which ours draws whole. Matching MAME is
    not the goal: here MAME was wrong.

!!! example "BACKUP RAM: BROKEN DATA"
    Writing this chapter's Try it, our board started from MAME's whole
    NVRAM folder for the first time, and its system screen said BACKUP
    RAM : BROKEN DATA HAS DETECTED. CLEAR.. where MAME's said OK. The
    bytes were all there, in another order: MAME keeps that RAM as
    64-bit words in the host's (little-endian) order and saves it so;
    ours keeps the board's big-endian bytes. Turned round 8 bytes at a
    time, MAME's file boots OK in ours. Our tests had always copied the
    EEPROM alone, so the game cleared the backup RAM quietly and the
    difference never showed.

## Where the detail is

TECHNICAL.md section 3, "MAME as the reference", the skill
`.claude/skills/mame-reference/` (the commands, the inputs of each
game), and chapter 5a for the stencil.
