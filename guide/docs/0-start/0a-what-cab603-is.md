# 0a. What Cab603 is, the rules, a glossary

## What you will learn

- What Cab603 is, and what it runs.
- The two rules every part of the project follows: the program holds no
  part of any game, and our code is our own (clean room).
- The words the rest of the guide uses, in one glossary.

This chapter needs nothing before it. Chapter [1a](../1-use/1a-build.md)
builds the program.

## What Cab603 is

Cab603 is a native port of **Daytona USA 2: Power Edition**, a Sega arcade
racing game of 1998, to the PC (Linux and Windows) and to Android phones.
The arcade machine was a cabinet built round Sega's **Model 3** board, whose
main processor is a PowerPC 603. The name says both: a *cab*inet and the
*603*.

It is not a remake: the game that runs is the arcade's own program, from
the player's own ROMs. What Cab603 adds is the machine round it:

- our own emulation of the board, written from how the hardware behaves;
- a **recompiler** that translates the game's PowerPC code into the host's
  machine code, on the player's machine (part 4);
- a modern renderer (Vulkan) for the board's 3D chips, with true widescreen
  from 4:3 to 32:9 and the HUD spread to the edges (parts 5 and 9);
- linked play over a local network, in place of the cabinets' cables
  (part 11);
- a front end: menus, settings, wheels and pads with force feedback (parts 7
  and 8).

Two more games share the core. **Battle on the Edge**, the original Daytona
USA 2, lends its indoor dome to Power Edition's beginner course (part 10).
**Scud Race Plus**, an earlier Model 3 racing game, runs on its own and lends
its courses to Daytona (part 12).

```mermaid
flowchart LR
  zips["the player's zips"] --> imp["the import<br/>(chapter 1b)"]
  imp --> data["data/&lt;set&gt;/<br/>the ROMs laid out"]
  data --> board["our Model 3 board<br/>(parts 2, 3, 6, 7, 11)"]
  board --> rec["the recompiler<br/>(part 4)"]
  rec --> board
  board --> vk["the renderer<br/>(parts 5, 9)"]
  board --> snd["the sound<br/>(part 6)"]
  vk --> win["the window"]
  snd --> win
```

## The two rules

### The program holds no part of any game

Cab603 can be shared because nothing in it comes from the games. The
player brings their own ROM zips; everything made from them is made on
their machine:

- the ROMs unpacked and laid out (`data/<set>/`);
- the recompiler's translated code (`cache/<set>/`);
- the menu's logo, font and title picture, drawn by running the game;
- the scenery packs (the dome, Scud's courses).

The game's code is **never translated at build time**: the build makes
only our programs (chapter 1a). The repository follows the same rule:
no ROMs, nothing decoded or extracted from them, no screenshots. A map of
the game's program may name addresses with our own notes, never its bytes.
This guide follows it too: where a chapter points at a routine in the
game, it gives the address and the command to look at it with your own
ROMs (`core/tools/dev/fn.py`, chapter 1c), never the instructions themselves.
Chapter 13a shows how a release is checked for game bytes.

### Clean room

Our code is our own, written from how the hardware behaves and from the
game's program studied with our own tools. Two references are used:

- **MAME** (BSD-3 licence): read, run and compared against; small parts
  may be adapted, with the credit kept (`THIRD_PARTY.md`). Chapter 2c shows
  how we use it. MAME does not run these three games fully, so it is judged
  by what it shows.
- **Supermodel** (GPL-3): read and run, never copied or translated; what we
  learn from it is written in our own words and checked.

Other people's ports or recompilations of Model 3 games are not used: not
their code, tools, documents or layouts, and their builds are not run.

## A glossary

**Model 3**
:   Sega's arcade board of 1996-1999: a PowerPC 603 main CPU, the Real3D
    chips for 3D, a 2D tile generator, a sound board. Its revisions are
    called *steps*.

**Step 2.1**
:   The revision the Daytona 2 games run on: a 166 MHz PowerPC 603
    (IBM's 603R), and the security chip that goes with the game's ROMs.
    Scud Race Plus runs on Step 1.5 (100 MHz). Formats of the 3D data differ by step
    (chapter 5b).

**PE, BotE, Scud**
:   The three games, by their MAME set names: `dayto2pe` (Daytona USA 2:
    Power Edition, the main game), `daytona2` (Battle on the Edge) and
    `scudplus` (Scud Race Plus, which also needs `scud.zip`).

**ROM set, `data/<set>/`**
:   The chips of one game, found in the player's zips by their checksums
    and laid out as the board sees them (`crom.bin` the program and data,
    `vrom.bin` the textures, the sound boards' own ROMs).

**Real3D**
:   The 3D chip set (Real3D Pro-1000): the game writes a scene into its
    memories (culling nodes, polygons, textures) and it draws them. We walk
    that scene and draw it with Vulkan (chapters 5b, 5c).

**Tile generator**
:   The 2D chip: the layers of tiles and text over and under the 3D (the
    HUD, the game's own screens and text; chapter 5a).

**315-5881**
:   The security chip that goes with the ROMs: some of the game's data reaches the
    CPU only through it, decoded.

**SCSP**
:   Sega's sound chip (Yamaha's YMF292): two on the sound board, driven by
    a 68000. Engines, crashes, the announcer.

**DSB**
:   The Digital Sound Board, a separate music board playing MPEG audio:
    the DSB2 (a 68000) in Daytona 2, the DSBZ80 (a Z80) in Scud.

**Comm board**
:   The board that links cabinets for linked races. We run it over the
    network (part 11).

**Drive board**
:   The board that drives the wheel's motor (force feedback), with its own
    Z80. We run its program and send what it does to wheels and pads
    (chapter 7b).

**EEPROM**
:   A small memory (128 bytes) that keeps the operator's settings: laps,
    difficulty, the link ID, the country. A new one says LINK ID MASTER and
    waits forever for other cabinets, so the program makes it SINGLE
    (chapter 8c).

**Interpreter**
:   Our PowerPC 603 that runs the game's code one instruction at a time:
    the reference, and the fallback (chapter 3a).

**Block, recompiler, MIR**
:   The recompiler cuts the game's code into blocks, writes each as C, and
    compiles the C with MIR, a small compiler built into the program
    (chapter 4a).

**Kept code**
:   The recompiler's machine code saved to `cache/<set>/`, so the next
    start need not compile it again (chapter 4b).

**Pack**
:   Scenery made from the player's ROMs and kept on disk: the dome pack
    (Battle on the Edge's dome for PE) and Scud's course packs (parts 10, 12).

**Headless**
:   `cab603_headless`, the program without a window: tests, pictures,
    traces, tools (chapter 1c).

**Frame**
:   One of the board's pictures: 57.52 a second. Scripted inputs and
    pictures are timed in frames.

## Where the detail is

TECHNICAL.md: "The project's name: Cab603"; the repository's README (what
the player sees), PROGRESS.md (the features and the plan),
`docs/SHARING.md` (what may be shared).
