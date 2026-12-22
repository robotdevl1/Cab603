# 13a. The import and what may ship

## What you will learn

- What is inside the player's zips: which chips each game has, and the
  memories the board makes of them (program, banks, textures, sound,
  music, drive board).
- How the program lays the chips out from MAME's own tables, finding them
  by checksum in any zip, and how that was checked against MAME.
- Why an import cut short is never taken as made, and how the program
  finds zips other emulators keep.
- The rule that lets Cab603 be shared, what may and may not go into the
  repository and the packages, and the checks that prove it.

It builds on [1b](../1-use/1b-import-and-play.md) (the import as the
player sees it: the ROMs screen, the folders) and
[2a](../2-board/2a-board-map.md) (where each memory sits on the board).

## How the hardware behaves

A Model 3 board holds its game in a few dozen mask ROM and EPROM chips.
The board does not see chips: it sees **memories** made from them, often
from several chips side by side:

| Memory | What | Built from (Power Edition) |
|---|---|---|
| CROM, 8 MB | the fixed program, at the top of the CPU's addresses | four 2 MB chips, each giving 16 bits of every 64 |
| CROM0-3, banked | more program and data, seen through an 8 MB window by bank | four groups of four 4 MB chips, the same way |
| VROM, 64 MB | the 3D chip's textures | two halves of eight chips, 16 bits each, interleaved |
| sound program and samples | the sound board's 68000 and its SCSP | one 128 KB chip; four 4 MB chips |
| music board | the DSB2's 68000 (Daytona) or the DSBZ80's Z80 (Scud), and its MPEG audio | one program chip; four sample chips |
| drive board | the force feedback's Z80 | one 64 KB chip |

The three games differ in size and in boards: Battle on the Edge has 8 MB
chips for CROM0 and CROM1; Scud Race Plus is a Step 1.5 board (100 MHz CPU,
another PCI bridge, no 315-5881 security chip) with a DSBZ80 music board,
half the VROM, and its banks at other places. The two Daytonas share six
chips (the music board's and the drive board's).

A MAME zip holds each chip as a file. Scud Race Plus is a **clone**: its
zip holds only the chips it does not share with `scud.zip`, its parent,
and both are needed. (The program chips in `scud.zip` are the Australian
version's, so MAME calls `scud` itself bad; Scud Race Plus uses only its
shared chips.)

## How we found it out

1. **The layout is MAME's.** `model3.cpp` lists every chip of every set
   with its CRC-32, size, region and load method (`ROM_LOAD`,
   `ROM_LOAD16_WORD_SWAP`, `ROM_LOAD64_WORD_SWAP`, `ROM_LOAD_VROM`,
   `ROM_COPY`). `core/tools/dev/mame_romsets.py` reads those tables into
   `tools/romsets.json`: facts about the boards, no ROM data, credited to
   MAME (BSD-3). Each load method is the same three numbers: bytes per
   group, whether a group is reversed, bytes skipped after it.
2. **Byte order.** Our files keep MAME's regions in their *as-loaded*
   order, before MAME swaps big-endian regions to the host's: the program
   and the 68000 programs are big-endian bytes, as on the chips. The VROM
   is the one memory we store as MAME's board sees it (little-endian
   32-bit words, its two halves interleaved), since the renderer reads it
   that way.
3. **Checked against MAME.** `core/tools/dev/check_regions.py` runs MAME 0.289
   on each set with a Lua script that samples 50,000 bytes of every region
   and compares them with ours: all 400,000 per set equal (Power Edition,
   Battle on the Edge, Scud Race Plus), and our fast VROM interleave equals
   MAME's own loop on 200,000 groups. The reset code in each `crom.bin`
   was then read with `unidasm` to see the boards' PCI bridges, as MAME's
   two inits say.
4. **The import in the program** was written as a port of
   `core/tools/romtool.py` (the Python tool we started with) and is checked
   against it byte for byte, all 27 files of the three sets.

## Our design and code

**The import** (`core/src/core/board/romset_import.*`; zips read with miniz,
MIT):

- **By checksum, not by name.** `scan` reads only the directory of each
  zip given (or each `*.zip` in a folder given) and notes every entry whose
  CRC-32 and size are a chip of a known set. Split sets, merged sets,
  renamed zips and chips in the "wrong" zip all work.
- `status` counts each set's chips. A set is "N chips missing" only when
  chips **of its own** were found: the two Daytonas share six, so Power
  Edition alone does not report Battle on the Edge as broken.
- `write_set` reads each chip, checks its CRC, lays the regions out by the
  table and writes the files of [the table below](#the-files) to
  `<root>/<set>.part/`; then moves them into `<root>/<set>/` one by one,
  **`romset.json` last**. `roms::made` is "`romset.json` exists", so an
  import killed at any point is never taken as a game. Files of ours
  already in `<set>/` (the logo, Scud's course pictures) stay.
- **The table is the game's.** The core knows no set by name: the game
  hands it its table at the start (`GameModule::romsets()`, Cab603's
  `tools/romsets.json` built into the program; `roms::use_table`).
- `romset.json` holds the set, the board (step, CPU speed, music board,
  the 315-5881's key, where the 53C810 sits) and each file's size and checksum, written the way
  Python's `json.dump(indent=1)` writes it, so the two tools' files match.
- `Job` runs the import on a thread for the window's ROMs screen.

**Other programs' folders** (`roms::common_folders`): after `roms/` and
any zips chosen or dropped, the import looks in the folders emulator
front ends keep arcade zips in: EmuDeck's `~/Emulation/roms/` and
RetroDECK's `~/retrodeck/roms/` (their `model3`, `supermodel`, `mame` or
`arcade` subfolders, in any case), the same on SD cards and drives under
`/run/media` and `/media`, and MAME's own `roms` folders; on Windows the
same names on every drive. There only zips **named** as one of our sets
or a parent are opened, so a collection of thousands of zips costs
nothing. Chips found first win, so `roms/` comes first. (The Windows
folder names are a guess not checked on a real install.)

### The files

| File | Size | What |
|---|---|---|
| `crom.bin` | 8 MB | the fixed program |
| `crom_bank.bin` | 128 MB | the banks, 8 MB each (Daytona: CROM0-3 at banks 0, 4, 8, 12; Scud: 0, 2, 4, 6) |
| `vrom.bin` | 64 MB | the textures (Scud fills only the upper half) |
| `snd_prog.bin`, `snd_samples.bin` | 512 KB, 16 or 12 MB | the sound 68000's program, the SCSP's samples |
| `dsb_prog.bin`, `dsb_mpeg.bin` | 128 KB, 16 or 8 MB | the music board's program and MPEG audio |
| `drive_prog.bin` | 64 KB | the drive board's Z80 program |
| `romset.json` | | the set and its board; written last |

Unloaded parts are zero, as in MAME.

**What may ship.** Cab603 is shared as source and as packages, and the
rule that allows it is simple: **the program holds no part of any game.**
Everything made from the ROMs (`data/`), the recompiler's translated code
(`cache/`), the logos, pictures and scenery packs, the saves, all are made
on the player's machine from the player's zips. The game's code is never
translated at build time.

| May be in the repository | Never |
|---|---|
| our code (MIT), third-party code with its notice (MAME's 315-5881 and MPEG decoder, Musashi, the Z80 core, miniz, stb, fonts) | ROMs, or anything decoded, extracted or translated from them |
| MAME's ROM list (`tools/romsets.json`: names, sizes, CRCs, keys, as MAME publishes them) | disassembly listings |
| maps of the program: addresses and our own notes (`tools/dev/program_map.csv`, the patch places) | ROM bytes, or hashes of whole regions |
| our own patches: single PowerPC instructions, put in only where the word already there is the one expected | screenshots of the game (they live on the `media` branch, never merged) |

**The checks** (`docs/SHARING.md` keeps the last results):

- `core/tools/dev/check_sharing.py`, on a machine with the sets made: a
  32-byte piece of every made game file every 4 KB (73,593 pieces; fills
  and counting runs left out) looked for **at every offset** of every
  tracked file, the built programs and the Android APK (opened, every
  file inside; a file in it named like game data is reported too). Any
  copy of 4 KB or more is found. Long runs of hex digits in tracked text
  (16 bytes or more written out) are listed and looked for in the game
  files too, so a dump written as text is found. Given folders, it looks
  through them instead of the programs (the guide's built site).
- `tools/build_ubuntu24.sh` and `core/tools/build_windows.sh --package` refuse
  a package with `data/`, `cache/` or any `.bin` in it, or with 64-byte
  pieces of a program ROM inside the program.
- CI has no game files: the release workflow checks that nothing in the
  APK is named like game data; the guide's workflow runs
  `tools/dev/check_guide.py` (only text and our drawings under
  `guide/docs`, no hex runs, no lines shaped like a disassembly listing).
- The project's own name: Cab603 holds no game's or company's name; the
  games are named only to say what it runs.

## Try it

In a folder `try` beside `build/` with all four zips (`dayto2pe`,
`daytona2`, `scud`, `scudplus`) in `try/roms/`.

**The import against the Python tool**, byte for byte:

```sh
../build/cab603_headless --import imp roms
python3 ../tools/romtool.py -o py roms/*.zip > /dev/null
n=0; for f in imp/*/*; do cmp -s $f py/${f#imp/} && n=$((n+1)) || echo "differs: $f"; done; echo "$n files the same"
```

```text
dayto2pe  Daytona USA 2: Power Edition: 47/47 chips
          -> imp/dayto2pe/
daytona2  Daytona USA 2: Battle on the Edge (Revision A): 47/47 chips
          -> imp/daytona2/
scudplus  Scud Race Plus / Sega Super GT Plus - Twin/DX (Revision A): 45/45 chips
          -> imp/scudplus/
6.3 s
27 files the same
```

**MAME's table**: the first chips of Power Edition's program region,
each as (offset, bytes per group, reversed, skipped):

```sh
python3 - <<'E'
import json
s = json.load(open('../tools/romsets.json'))['sets']['dayto2pe']
for r in s['regions'][:1]:
    print(r['tag'], hex(r['size']), 'big-endian' if r['big_endian'] else '')
    for op in r['ops'][:6]:
        print(' ', op['op'], op.get('name', ''), hex(op['offset']), op.get('group'), op.get('reverse'), op.get('skip'))
E
```

```text
user1 0x8800000 big-endian
  load epr-21178.17 0x6 2 True 6
  load epr-21179.18 0x4 2 True 6
  load epr-21180.19 0x2 2 True 6
  load epr-21181.20 0x0 2 True 6
  load mpr-21182.1 0x800006 2 True 6
  load mpr-21183.2 0x800004 2 True 6
```

Four chips, each 16 bits of every 64, the last one first: the CROM.
What the board is, from the made set:

```sh
python3 -c "import json; j=json.load(open('imp/scudplus/romset.json')); print({k:v for k,v in j.items() if not isinstance(v,(dict,list))})"
```

```text
{'step': '1.5', 'cpu_mhz': 100, 'security': None, 'music': 'dsbz80', 'rombank2': False, 'description': 'Scud Race Plus / Sega Super GT Plus - Twin/DX (Revision A)', 'parent': 'scud', 'key_5881': None, 'scsi': 'c1000000', 'set': 'scudplus'}
```

**A clone without its parent, and zips by any name:**

```sh
../build/cab603_headless --import s1 roms/scudplus.zip | grep scudplus
mkdir -p odd && cp roms/scud.zip odd/my-games.zip && cp roms/scudplus.zip odd/sp.zip
../build/cab603_headless --import s2 odd | grep -A1 scudplus
```

```text
scudplus  Scud Race Plus / Sega Super GT Plus - Twin/DX (Revision A): 11/45 chips
scudplus  Scud Race Plus / Sega Super GT Plus - Twin/DX (Revision A): 45/45 chips
          -> s2/scudplus/
```

**An import cut short**: killed after about two seconds (the files there
depend on the machine), then run again:

```sh
timeout -s KILL 2.1 ../build/cab603_headless --import cut roms/dayto2pe.zip > /dev/null
find cut
../build/cab603_headless --import cut roms/dayto2pe.zip | grep -A1 dayto2pe
find cut -maxdepth 1
```

```text
cut
cut/dayto2pe.part
cut/dayto2pe.part/crom_bank.bin
cut/dayto2pe.part/crom.bin
cut/dayto2pe.part/vrom.bin
dayto2pe  Daytona USA 2: Power Edition: 47/47 chips
          -> cut/dayto2pe/
cut
cut/dayto2pe
```

Nothing called `cut/dayto2pe/` existed until the second run finished, so
neither the window nor `cab603_headless` would have taken the first for a
game.

**Other programs' folders**: a scratch home laid out as EmuDeck's, Power
Edition under `model3/` and Battle on the Edge renamed under `mame/`,
imported from a folder with no `roms/`:

```sh
mkdir -p home/Emulation/roms/model3 home/Emulation/roms/mame
cp roms/dayto2pe.zip home/Emulation/roms/model3/
cp roms/daytona2.zip home/Emulation/roms/mame/renamed.zip
mkdir -p e && cd e
HOME=$PWD/../home ../../build/cab603_headless --import cf
cd ..
```

```text
also (by name): /…/try/e/../home/Emulation/roms/model3
also (by name): /…/try/e/../home/Emulation/roms/mame
dayto2pe  Daytona USA 2: Power Edition: 47/47 chips
          -> cf/dayto2pe/
daytona2  Daytona USA 2: Battle on the Edge (Revision A): 6/47 chips
scudplus  Scud Race Plus / Sega Super GT Plus - Twin/DX (Revision A): 0/45 chips
2.3 s
```

`renamed.zip` was not opened: only the six chips Battle on the Edge shares
with Power Edition were seen.

**The sharing check**, from the project folder with the sets made in
`data/` (42 s on the laptop):

```sh
core/tools/dev/check_sharing.py | grep -v '^hex  '
```

```text
73593 pieces from 24 game files
pieces: 244 tracked files, 4 programs and 1 Android packages looked through, 0 found
hex runs of 16+ bytes: 29 (0 in game files)
```

(The 29 runs are the 315-5881's decompression trees, MAME's, in
`core/src/core/board/sega5881.cpp`.) And that it finds what it should: 8 KB of
the program put after 70,000 random bytes, in a folder of its own:

```sh
mkdir -p out/plant && head -c 70000 /dev/urandom > out/plant/fake.dat
dd if=data/dayto2pe/crom.bin bs=1 skip=1048576 count=8192 status=none >> out/plant/fake.dat
core/tools/dev/check_sharing.py out/plant | grep FOUND
```

```text
FOUND out/plant/fake.dat +0x11170: data/dayto2pe/crom.bin +0x100000
FOUND out/plant/fake.dat +0x12170: data/dayto2pe/crom.bin +0x101000
```

Both pieces, at offset 70,000 (0x11170) and 4 KB on, and where they came
from.

**The package**: the portable Linux build (an Ubuntu 24.04 container;
56 s here) checks itself before it is done:

```sh
tools/build_ubuntu24.sh | grep check
tar tzf dist/Cab603.tar.gz
```

```text
[check] no game data in the package
Cab603/
Cab603/cab603
Cab603/OFL-Outfit.txt
Cab603/cab603.sh
Cab603/roms/
Cab603/PLAY.txt
Cab603/cab603-log.sh
```

The program, its launcher (and one that logs the picture's times), the player's notes, the font's licence and an
empty `roms/`: 3.4 MB.

## What went wrong

!!! example "A counting run in the fonts"
    The first sharing audit found a piece of Scud's program in all four
    of our fonts and in the program. It was a run of 16-bit numbers
    counting up by one, a table both happen to hold. Pieces that count
    (by 8, 16 or 32 bits, either byte order) and fills of a few values are
    now left out: they say nothing about where bytes came from.

!!! example "MAME's Lua and 64-bit reads"
    In MAME's Lua, a region's `read_u64` fails on values of 2^63 and over
    ("misrepresented in lua"), so the region check samples bytes with
    `read_u8`. Those come in the as-loaded order (`read_u32(0)` of the
    program region is the first four bytes of our `crom.bin` as a
    big-endian word): the order our files keep.

!!! example "Scud's parent called bad"
    MAME's verify calls `scud.zip` bad: its program chips are the
    Australian version's, not those of MAME's `scud`. The import never
    looks at them for Scud Race Plus, which uses only the parent's shared
    chips, so a "bad" parent zip is the right one.

!!! example "No roms/ folder"
    `cab603_headless --import ROOT` with no paths looks in `roms/` and then
    in the other programs' folders. Run where there was no `roms/` (this
    chapter's test of the folders), it said "not a zip: roms" before
    importing. A missing `roms/` is now passed over in silence.

The ROMs screen's own troubles (the menu drawn at scale 0, Scud's first
start on Daytona's EEPROM) are in [1b](../1-use/1b-import-and-play.md).

## Where the detail is

TECHNICAL.md 1 "The ROM sets" (1a the chips, 1b `data/<set>/`), 16 "The
import" (the ROMs screen, the shareable package, the sharing audit),
"The common ROM folders", "Making a release"; `docs/SHARING.md`;
`core/src/core/board/romset_import.*`, `core/tools/romtool.py`,
`core/tools/dev/mame_romsets.py`, `core/tools/dev/check_regions.py`,
`core/tools/dev/check_sharing.py`, `tools/dev/check_guide.py`.
