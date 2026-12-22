# 1b. Import the ROMs, the window, its menus

## What you will learn

- How the program turns the player's zips into games it can run, and why
  it finds the chips by checksum rather than by name.
- What the window does on its first start: the ROMs screen, then
  PREPARE, then the title.
- Where the window keeps its files, and the menus and `settings.ini` in
  outline (chapter 8a has the detail).

It builds on [1a](1a-build.md): a built `build/cab603` and
`build/cab603_headless`.

## The problem: chips in zips

An arcade game's ROMs are dozens of chips. A MAME zip holds each chip as a
file, but the file names, the zip's name and even which zip a chip is in
differ between collections: a *split* set keeps only the chips a game does
not share with its parent, a *merged* one holds the clones too. What does
not change is each chip's CRC-32, written in the zip's own directory.

So the import works from checksums. MAME's table of each set (which chips,
their CRCs, how they are laid out on the board) is built into the program
(`tools/romsets.json`, made from MAME by `core/tools/dev/mame_romsets.py`).
The import reads the directory of every zip it is given, picks out the
chips it knows by CRC, reads and checks them, and writes each complete
game to `data/<set>/`:

```mermaid
flowchart LR
  z1["roms/*.zip"] --> crc["each zip's directory:<br/>chips by CRC-32"]
  z2["zips chosen or dropped"] --> crc
  z3["other programs' ROM folders<br/>(zips named as a known set)"] --> crc
  crc --> lay["laid out by MAME's table<br/>(crom.bin, vrom.bin, sound ROMs)"]
  lay --> part["data/&lt;set&gt;.part/"]
  part -- "file by file,<br/>romset.json last" --> made["data/&lt;set&gt;/"]
```

A set counts as made when `data/<set>/romset.json` exists, and that file
is moved in last, so an import cut short is never taken as made.
`romset.json` also tells the board what it is: the step, the CPU's speed,
the music board, the security chip's key.

Power Edition and Battle on the Edge share six chips. A game is reported
as missing chips only when chips of its own were found; otherwise it is
simply not there.

## Our code

- `core/src/core/board/romset_import.*`: the import (zips read with miniz, CRCs
  checked). It is a port of `core/tools/romtool.py`, the Python tool we started
  with, and writes the same files byte for byte.
- `roms::common_folders`: the folders other programs keep arcade zips in
  (EmuDeck's and RetroDECK's `roms/model3`, `mame`, `arcade`; MAME's own
  `roms`). In those, only zips **named** as one of our sets are opened, so
  a collection of thousands of zips is not read. Chips found in `roms/`
  win, as it is looked in first.
- `core/src/core/app/run.cpp`, `core/src/core/app/roms_screen.cpp` and `FrontEnd::show_roms`: the window's ROMs screen. With
  no game made, the window opens before the board and shows only this
  screen; the import runs on a thread of its own.
- `core/src/core/ui/prepare.*`: the PREPARE screen ("Preparing your games"), which
  makes what the menus and the extras need by running the game: each
  game's logo, the arcade font and title picture, the dome pack, and Scud's
  course packs when asked for (chapter 8b).

## The window's files

The window works in the folder it is started from (the packages start it
next to their `roms/`):

| Folder | What | Made from the ROMs? |
|---|---|---|
| `roms/` | the player's zips | they *are* the ROMs |
| `data/<set>/` | the import's output, then the logo, font, title picture, packs | yes: never share |
| `cache/<set>/` | the recompiler's block list and kept code | yes: never share |
| `save/` | `settings.ini`, each game's EEPROM and backup RAM in `save/<set>/`, state dumps | the saves hold game state |

`save/settings.ini` is plain text with a comment over most lines. The
window writes it whenever a setting changes in the menus; `game =` is the
game played last, which the next start opens.

## The menus in outline

The main menu: **Play** (left and right on it pick Daytona USA 2, Scud
Race Plus, or Daytona USA 2 + Scud's courses), **Link play**, **Settings**
(display and sound; its first row, Quality, sets the picture for your graphics card in one go), **Game options** (the arcade's own settings, kept in
its EEPROM), **Controls**, **ROMs** (the same screen as the first start's:
add games later), **Credits**, **Quit**. Holding Start (Esc on a keyboard)
in a race opens the pause menu. Chapter 8a is the menus' own chapter.

## Try it

**The import alone**, in an empty folder with one zip:

```sh
mkdir -p try/roms && cp /path/to/dayto2pe.zip try/roms/
cd try
../build/cab603_headless --import data roms
```

It lists each set it knows with the chips found (`dayto2pe ... 47/47
chips -> data/dayto2pe/`; `daytona2 ... 6/47 chips`, the shared ones) and
took 2.2 s on our laptop. `data/dayto2pe/` then holds `crom.bin`,
`vrom.bin`, the sound boards' ROMs and `romset.json`. With no paths after
`data`, it looks in the common ROM folders instead. The Python tool says
the same without writing anything:

```sh
python3 ../tools/romtool.py --list roms/*.zip
```

**The first start**, in a second empty folder:

```sh
mkdir -p first/roms && cp /path/to/dayto2pe.zip first/roms/
cd first
../build/cab603 --size 960x540
```

The ROMs screen comes up at once and lists the three games: Power
Edition "Found", the others "Not found". The import runs, then a row
"making the menus from Daytona USA 2" counts up while the game runs unseen
to make its font and title picture (36% at 12 s on the laptop), then the
title. After it the folder holds `data/`, `cache/` and `save/` with
`settings.ini`. Choose **Choose zips…** to add the other zips, or drop them
on the window. To see the screen without a window manager in the way, the
test switches `M3_UI_SHOTS_ROMS=0.8` and `M3_UI_SHOTS_PREPARE=12` with
`--shot-dir shots` save it as pictures.

## What went wrong

!!! example "The scale that went to zero"
    After the first start's ROMs screen the main menu was drawn in a heap
    in the top left corner, on the 780M PC and in our own pictures. Setting
    the logo marks the menu's texture atlas stale, and the scale reads 0
    until the next layout. Once the board was loaded after the window,
    the logo came after the last layout; an ordinary start was saved by a
    resize event, the first start not. The layout now follows the logo,
    and the rule stands for every such image: lay out after setting it.

!!! example "Scud's first start booted Daytona's EEPROM"
    Choosing Scud Race Plus for the first time looped its boot screen,
    "CANCELLED". The save folder had no EEPROM for Scud, and loading kept
    whatever the board held: Daytona's, valid by its mark and checksum. The
    program's "make a new EEPROM SINGLE" step saw a valid one and did
    nothing, and Scud wrote its defaults, LINK ID MASTER, over it. A
    missing file now means a blank memory, and the window puts a saved link
    ID back to SINGLE at every start (chapter 8c).

## Where the detail is

TECHNICAL.md section 16, "The import" (the ROMs screen, the shareable
package, the sharing audit); "The common ROM folders"; "One preparing
step". Chapter 13a covers what may be shared.
