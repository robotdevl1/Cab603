# 8c. The operator's settings in the EEPROM

## What you will learn

- Where an arcade board keeps the operator's settings: a 128-byte serial
  EEPROM, with a mark, a checksum and the settings twice.
- How we mapped that record without reading the program: one setting
  changed at a time in the game's own TEST menu, and the bytes compared.
- How the window's **Game options** become the game's own settings, and
  why a new save starts on free play.
- One change we make to the program as it loads: the VOCAL setting obeyed
  outside Japan.

It builds on [1c](../1-use/1c-headless.md) (`--press`) and
[7a](../7-controls/7a-inputs.md) (the TEST menu by scripted presses).
The menus that show these settings are [8a](8a-menus.md).

## How the hardware behaves

The board's settings live in a 93C46: 64 words of 16 bits, read and
written one bit at a time over a serial line (MAME and our board both
emulate it; we save it as `eeprom.bin` in the save folder). The game reads
it at power on and writes it only **when the TEST menu itself is left**
(its EXIT), not when one of its screens is.

As bytes, each word high byte first:

| Bytes | What |
|---|---|
| 0-5 | `M3SEGA` |
| 6-7 | a CRC-16 of bytes 12-69 (polynomial 0x1021, start 0, no reflection, high byte first) |
| 12-69 | the settings record, 58 bytes |
| 70-127 | the same record again (not in the CRC) |

In the record, counted from byte 12:

| Offset | Setting |
|---|---|
| +4 | 1 once the coin setting was changed |
| +11 | COIN/CREDIT SETTING #1-#27; **#27 is FREE PLAY** on both chutes |
| +12 | COUNTRY: 0 international, 1 Japan, 2 USA, 3 export, 4 Australia |
| +18 | LINK ID: 0 single, 1 master, 2 slave, 3 live ([11a](../11-linked-play/11a-linked-play.md)) |
| +19 | CAR NUMBER, minus 1 |
| +20 | cabinet type (twin, special) |
| +21 | difficulty: 0 easy, 1 normal, 2 hard, 3 hardest |
| +22 | sound in the attract, 1 / 0 |
| +23 | game mode: 0 normal (sprint), 1 grand prix, 2-6 100-500 miles |
| +26 | motor power ([7b](../7-controls/7b-drive-board.md)) |
| +27 | VOCAL: 1 Mitsuyoshi, 0 Dennis |
| +31, +32, +33 | laps of BEGINNER (8-16), ADVANCED (4-12), EXPERT (2-8), normal mode only |

Not mapped: the ADDITIONAL SETTING (credits to start, laps added per
credit). Scud Race Plus keeps the same frame (mark, CRC, the record twice)
and most of the same places; its own differences are in `d2_eeprom.h`.

**COUNTRY** changes more than a word on the screen. Outside Japan the TEST
menu hides VOCAL, the game's words turn English (STEER TO SELECT, GAS TO
ACCEPT; MIX becomes CHALLENGE) and USA adds an age-rating screen. MAME's
source says these program chips hold Japan, USA and Export.

## How we found it out

With `cab603_headless --press`, the TEST menu is a script: TEST opens it
with the cursor on EXIT, each SERVICE press moves down one row, TEST
picks. GAME ASSIGNMENTS is 8 presses down, COIN ASSIGNMENTS 9. We changed
one setting, left the TEST menu by its EXIT so the game wrote the EEPROM,
and compared the file with the one before. One byte moved in each copy of
the record, and two in the header: the checksum. A CRC-16 with 0x1021
and start 0 over bytes 12-69 matched every EEPROM the game had made, so
our code can write settings the game accepts.

COUNTRY was found the other way round, from the bytes left unmapped.
A debug switch,
`M3_EEPROM_POKE="OFF=VAL"`, writes a record byte into both copies and makes
the CRC again; poking each unmapped byte and reading GAME ASSIGNMENTS at
boot found it at +12.

**VOCAL outside Japan.** With COUNTRY on export, VOCAL set to Mitsuyoshi
still gave Dennis. A watch on the record's VOCAL byte in RAM
(`M3_RAM_WATCH`, chapter [2b](../2-board/2b-boot.md)) found three readers: the record's CRC and two
routines that both take Mitsuyoshi only when COUNTRY is Japan **and**
VOCAL is 1. Look at them with:

```sh
core/tools/dev/fn.py 199b4
core/tools/dev/fn.py 500e0
```

The first picks the voices' table, the second a flag for the music.

## Our design and code

- **`src/games/daytona/d2_eeprom.h`**: the record's offsets, `crc`, `valid` (the
  mark and the CRC), `set` (a byte into both copies, the CRC made again),
  and `D2Settings` / `ScudSettings` with `get` and `set` functions. A new
  EEPROM holds nothing yet (the game writes its defaults on its first
  boot), so `d2_set_settings` writes only to a valid one. The coin setting
  also sets the +4 mark, as the game's own screen does.
- **Game options** in the window keep the settings in `settings.ini`
  (`difficulty`, `game_mode`, `laps_*`, `vocal`, `country`,
  `attract_sound`, `coin_setting`) and write them into the EEPROM **before
  every power on**. With none in `settings.ini` yet, they are read from the
  EEPROM. Changed on the main menu, the board starts again behind the menu
  when the page is left; changed in the pause menu, they apply at MAIN MENU.
- **Free play by default.** The first time a game's settings are taken
  from its EEPROM (no `coin_setting` in `settings.ini`), `coin_setting`
  becomes 27 and goes back into the EEPROM, for Daytona 2 and Scud Race
  Plus alike. The Play row then says "on free play: press start". A saved
  choice is kept.
- **A new EEPROM** is LINK ID MASTER, which waits for a link forever; our
  board makes it SINGLE 400 frames into its first boot
  (`Model3::single_if_new`, chapter [2b](../2-board/2b-boot.md)).
- **`src/games/daytona/d2_patches.h`**: the "not Japan" branch of each VOCAL
  reader becomes a no-op in the program image as it loads, only where the
  word there is that branch and only for `dayto2pe`. `M3_NO_PATCH=1`
  leaves the program as it is. The recompiler's cache compares each
  block's words ([4b](../4-recompiler/4b-threads-memory-kept.md)), so
  patched code is never run from an unpatched translation.

## Try it

In chapter 1b's folder `try`, with the save folder `s` of chapter 3a. Keep
a copy of its EEPROM, since every run below writes it:

```sh
cp s/eeprom.bin s/eeprom.orig
```

**The game's own screen.** TEST, eight SERVICE presses, TEST:

```sh
P="600:test"; for k in $(seq 0 7); do P="$P,$((700+k*40)):service"; done
../build/cab603_headless --frames 1100 --save s --no-sound --shot-every 1100 --out ga0 \
  --press "$P,1040:test"
```

`ga0/f01100.png` is GAME ASSIGNMENTS: COUNTRY JAPAN, LINK ID SINGLE,
DIFFICULTY NORMAL, VOCAL MITSUYOSHI, GAME MODE NORMAL(SPRINT) with 8, 4 and
2 laps, MOTOR POWER 80%.

**Settings written before power on.** The debug switch
`M3_GAME_SETTINGS="difficulty,game_mode,coin"` goes through
`d2_set_settings`, as the window does:

```sh
cp s/eeprom.orig s/eeprom.bin
M3_GAME_SETTINGS="3,4,27" ../build/cab603_headless --frames 1100 --save s --no-sound \
  --shot-every 1100 --out ga1 --press "$P,1040:test" | grep 'game settings'
```

It prints `game settings: written`, and `ga1/f01100.png` reads DIFFICULTY
HARDEST, GAME MODE 300 MILES, and no laps rows (they show only in normal
mode).

**Read the file.** The file keeps each 16-bit word low byte first (as
MAME's do), so swap each pair back before reading it:

```sh
cat > ee.py <<'EOF'
import sys
r = open(sys.argv[1], 'rb').read()
b = bytes(r[i ^ 1] for i in range(128))   # the file keeps each word low byte first
rec = b[12:70]
c = 0
for x in rec:
    c ^= x << 8
    for _ in range(8):
        c = ((c << 1) ^ 0x1021) & 0xffff if c & 0x8000 else (c << 1) & 0xffff
print(b[:6], 'crc stored %04x made %04x' % (b[6] << 8 | b[7], c), 'copies equal:', rec == b[70:128])
print('coin', rec[11], 'country', rec[12], 'difficulty', rec[21], 'game mode', rec[23],
      'vocal', rec[27], 'laps', list(rec[31:34]))
EOF
python3 ee.py s/eeprom.orig
python3 ee.py s/eeprom.bin
```

```text
b'M3SEGA' crc stored b278 made b278 copies equal: True
coin 1 country 1 difficulty 1 game mode 0 vocal 1 laps [8, 4, 2]
b'M3SEGA' crc stored e92d made e92d copies equal: True
coin 27 country 1 difficulty 3 game mode 4 vocal 1 laps [8, 4, 2]
```

**COUNTRY.** Poke export (+12 = 3) and look again:

```sh
cp s/eeprom.orig s/eeprom.bin
M3_EEPROM_POKE="12=3" ../build/cab603_headless --frames 1100 --save s --no-sound \
  --shot-every 1100 --out ga3 --press "$P,1040:test"
```

`ga3/f01100.png` says COUNTRY EXPORT, and the VOCAL row is gone. Put the
copy back when done: `cp s/eeprom.orig s/eeprom.bin`.

## What went wrong

!!! example "The file read the wrong way round"
    Writing this chapter's script, the first read of `eeprom.bin` printed
    `3MESAG` and a checksum that did not match. The record is defined in
    16-bit words, high byte first, and that is how our code and this
    chapter count bytes; but the file on disk (ours, as MAME's) stores each
    word low byte first. The script swaps each pair before reading.

!!! example "Dennis whatever we chose"
    With COUNTRY selectable in Game options, VOCAL set to Mitsuyoshi gave
    Dennis's voice anywhere outside Japan: the program checks both. We let
    VOCAL count everywhere, with the two one-instruction changes above. Checked:
    export with VOCAL 1 then sounds, over 45 seconds of selects and race
    start, bit for bit as Japan with VOCAL 1.

## Where the detail is

TECHNICAL.md 10b "The operator settings in the EEPROM"; 10 "After the
SER8's first look" for free play by default; `src/games/daytona/d2_eeprom.h`,
`src/games/daytona/d2_patches.h`.
