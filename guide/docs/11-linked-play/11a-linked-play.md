# 11a. The comm board over TCP, lock-step, beacon, lobby

## What you will learn

- What a Model 3 **comm board** is, and what Daytona USA 2 asks of it to
  link cabinets: a mailbox, a self-test, a phase word and a ring of data
  blocks in shared RAM.
- Why we do not run the board's own 68000, and what our **simulated
  board** answers in its place.
- How the blocks cross the network: a **star over TCP** in which every
  cabinet waits for every other one each frame (**lock-step**), a **UDP
  beacon** to find the host, and the **same Cab603 version** on every PC.
- How a player hosts and joins a race from the window's **Link play**
  menu, and what happens when someone pauses or leaves.

It builds on [2a](../2-board/2a-board-map.md) (the board's memory map) and
[8c](../8-front-end/8c-eeprom.md) (the EEPROM's settings record, where
LINK ID and CAR NUMBER live).

## For players: a linked race

Every PC needs its own copy of the game (its own zips, imported as in
[1b](../1-use/1b-import-and-play.md)) and **the same Cab603 version**: the
Link play page shows this PC's ("This PC: Cab603 0.1.12").

1. On one PC: **Main menu > Link play > Host a race**. It says "Hosting:
   waiting for another PC to join…". This PC is the main cabinet: its
   **Game options** (laps, difficulty, game mode) are everyone's.
2. On each other PC: **Main menu > Link play**. Races on the network are
   listed by address and how many PCs are in them ("192.168.1.10 · 1 PC");
   choose one. If none is heard (another network, a firewall), type the
   host's address under **By address** (`192.168.1.20`, or `name:port`)
   and choose **Join this address**. A host running another version is
   listed as a note, "needs the same version", and cannot be joined.
3. On the host, once the others show as joined: **Start the race**. Every
   PC powers on its board together; each player then puts in a coin and
   starts as usual. Up to 8 PCs.

Good to know:

- The ports are **TCP 9178** (the race) and **UDP 9179** (the beacon the
  list is made from). A firewall that blocks UDP only hides the race from
  the list: joining by address still works.
- **Pausing** does not stop the race for the others: your board keeps
  running with no inputs and no sound.
- **Leaving** (Main menu from the pause, or a PC that stops answering for 5
  seconds) ends the link for everyone: each PC goes back to Link play with
  "The link was lost", its board restarted alone.
- A linked race **saves nothing**: records and settings changed in it are
  not kept; your own saves are loaded again after it.
- Daytona USA 2 and Scud Race Plus can both be linked. The extras that
  change the game (Scud's courses in Daytona, mirrored races, the special
  cars) are off while linked; the dome is only what you see and may differ
  between PCs.

## How the hardware behaves

The comm board sits at `0xC0000000` on Step 1.5 and later boards. The main
CPU sees three windows on it:

| Offset | What |
|---|---|
| `+0x00000-0x0FFFF` | comm RAM: one 64 KB bank of 128 KB, shared with the board's own 68000 |
| `+0x10000-0x101FF` | 16-bit registers, one in the upper half of each 32-bit word |
| `+0x20000-0x3FFFF` | the 68000's own 64 KB of RAM |

At boot the game tests the comm RAM, copies a small 68000 program into the
68000's RAM and shows COMMUNICATION BOARD : DOWNLOADED. With LINK ID
SINGLE that is all: the 68000 stays in reset. With MASTER or SLAVE the game
talks to it:

- **A mailbox.** The CPU writes `0x8000 | command << 12 | argument` to
  register 0x88, waits for register 0's bit 0, and polls 0x88 until bit 15
  clears; the low 12 bits are the answer, 0 for good.
- **A self-test** about 220 frames after power on: the board reset and
  released (register 0xC0), then commands 3, 1, 2, 3, 1, 3, 0 with comm RAM
  tests between them. Command 3 picks which bank of comm RAM the CPU sees.
- **Parameters** left in the 68000's RAM: the role (0 master, 1 slave) and
  the size of one cabinet's block, **0x350 bytes** in Power Edition,
  **0x400** in Scud Race Plus.
- **Init** (command 7). From then on, each frame, register 0x8A's top three
  bits are the **phase**: 0 linking (register 0x88's low byte must change
  every frame, or NETWORK error after 28 frames), 1 linked (NETWORK
  CHECKING for about 285 frames, then the game), anything else an error. Its
  low bits give this cabinet's number (1 = the master) and how many there
  are.
- **The data.** Every cabinet writes its own block at comm RAM 0x100 and
  reads the others' from 0x450 (Scud: 0x500), one after another, in **ring
  order**: the cabinet before it first, and **its own block, come round
  again, last**. A word at +4 must keep changing, or the game decides the
  link is dead and restarts.

The game's routines, for a look (`core/tools/dev/fn.py` prints one routine and
its callers):

```sh
core/tools/dev/fn.py 0x12ea4   # the mailbox: write register 0x88, wait for the answer
core/tools/dev/fn.py 0x18714   # the self-test
core/tools/dev/fn.py 0x18664   # which cabinet's block is in slot j
core/tools/dev/fn.py 0x94c90   # each frame's check that the link is alive
```

## How we found it out

1. **Not by running the 68000.** No emulator links Daytona 2 by running
   the board as it is: MAME's link is a debugging stand-in and
   Supermodel's real-68000 board stalls on these games. So the question
   became what the *game* asks, and the board is ours.
2. **`M3_LOG_COMM=1`** logs every register access and where in comm RAM
   the program reads and writes, with the frame and the instruction's
   address. `M3_EEPROM_POKE=18=1` makes a cabinet MASTER (record +18 is
   LINK ID, [8c](../8-front-end/8c-eeprom.md)), `=2` SLAVE.
3. **`M3_LINK_SIM=1`** turns our simulated board on with no network: a
   lone cabinet. Each time the game stopped (a NETWORK error, a wait that
   never ended), the log showed which register or RAM word it was looking
   at, and `fn.py` on that address showed what it wanted.
4. **The ring order** came last. With the others' blocks in place, both
   cabinets sat on "other car selecting" for ever: the last slot must hold
   the cabinet's **own** block, which a real ring brings back round.
5. **Poking the record** found CAR NUMBER at +19 (stored as the number
   minus one): +19 = 2 showed car 3. Two linked cabinets with one car
   number stop on an error.
6. **Scud Race Plus** stopped at NETWORK CHECKING with PE's answers. The
   same log on a lone Scud MASTER showed the same mailbox and phases, but
   its parameters asked for 0x400-byte blocks, read from 0x500: the board
   now takes the block size from the parameters.

## Our design and code

```mermaid
flowchart LR
  subgraph J2["joiner, cabinet 2"]
    G2["the game"] <-->|"comm RAM,<br/>registers"| C2["simulated board"]
  end
  subgraph H["host, cabinet 1"]
    G1["the game"] <-->|"comm RAM,<br/>registers"| C1["simulated board"]
  end
  subgraph J3["joiner, cabinet 3"]
    G3["the game"] <-->|"comm RAM,<br/>registers"| C3["simulated board"]
  end
  C2 -->|"frame, state, block"| C1
  C3 -->|"frame, state, block"| C1
  C1 -->|"frame, every state,<br/>every block"| C2
  C1 -->|"frame, every state,<br/>every block"| C3
```

**The simulated board** (`CommBoard`, `core/src/core/board/comm.*`; MAME's
`m3comm.cpp` for the memory map, BSD-3). It answers the mailbox at once
(always good). After init it ticks register 0x88's low byte each frame;
when every cabinet has sent init, all report phase 1 in the same frame.
Linked, at the end of each video frame: our block at 0x100 goes out, the
blocks that came back are written from 0x450 in ring order (our own last),
and comm RAM +4 ticks. A lost link reports phase 2, and the game shows its
own error and restarts. With LINK ID SINGLE only the mailbox runs, so a
single-player game is exactly as before.

**The network** (`net::NetLink`, `src/net/link.*`; sockets through
`core/src/core/platform/sock.h`, so Linux, Windows and Android alike):

- A **star over TCP** (port 9178, Nagle off). Joiners connect and say
  hello: the protocol, the game and Cab603's version. The host turns away
  another version ("both need the same version"), another game, or a
  ninth PC.
- **Start**: the host gives each joiner its cabinet number (2-8), the count
  and the host's 58-byte settings record.
- **Lock-step from power on**: every frame each joiner sends (frame, state,
  block); the host gathers them all and sends everyone (frame, every
  state, every block). No cabinet runs a frame ahead, so all the boards
  stay in step without anything else being sent. A frame waits at most 5 s
  for the others; then the link is lost. About 0.9 KB up and 1.7 KB down
  per cabinet per frame with two, at 57.5 frames a second.
- **The same version, exactly.** Each PC runs its own copy of the game and
  only the blocks cross, so any change in our board between versions could
  make two cabinets disagree. Two builds of one commit match.

**The EEPROM for the session**: the host's own record with LINK ID MASTER
and CAR NUMBER 1; each joiner the host's record with LINK ID SLAVE and
CAR NUMBER = its cabinet number, the CRC made again
([8c](../8-front-end/8c-eeprom.md)).

**The beacon**: once a second the host broadcasts on UDP 9179, to the LAN
and to loopback, a short message: "D2LK", the protocol, the port, how many
have joined, the game, a random id for this hosting, and the version. The
id lets a host on the same PC, heard twice, be listed once.

**The window** (`net::Lobby`, `src/net/lobby.*`; the front end's LINK and
LOBBY screens; `src/games/cab_link.cpp`). The list shows beacons heard in the last 3
seconds. Joining runs on its own thread with a 3 s wait, so the menus never
stop. The host drops joiners that leave before the start. At the start,
each window's game thread saves the player's own save files, writes the
session's EEPROM, and powers the board on linked. In the pause menu the
board keeps running with neutral inputs. On Main menu or a lost link it
restarts unlinked with the player's own EEPROM and backup RAM loaded again:
nothing of the linked session is saved.

## Try it

In chapter 1b's folder `try`, with the save folder `s` of chapter 3a. Each
cabinet gets its own copy of the save folder.

**Two cabinets on one PC**, over loopback: a host and a joiner that finds
it by its beacon, the same scripted inputs, a picture of each at frame
3000:

```sh
rm -rf s1 s2 && cp -r s s1 && cp -r s s2
P=300:coin,350:start,500-560:start,1200-1260:start,1900-3000:gas
../build/cab603_headless --link host --frames 3000 --shot 3000 --gpu 496x384 \
  --out l1 --save s1 --no-sound --press $P > l1.txt 2>&1 &
sleep 1
../build/cab603_headless --link auto --frames 3000 --shot 3000 --gpu 496x384 \
  --out l2 --save s2 --no-sound --press $P > l2.txt 2>&1
wait
grep -E '^link|frames in' l1.txt l2.txt | sed 's/; pc.*//'
magick l1/f03000.png l2/f03000.png +append linked.png
```

```text
l1.txt:link: hosting on port 9178, waiting for 2 cabinets
l1.txt:link: cabinet 2 joined
l1.txt:link: cabinet 1 of 2
l1.txt:3000 frames in 12.9 s (403% of real time)
l2.txt:link: found a host at 192.168.1.10:9178
l2.txt:link: joined 192.168.1.10:9178, waiting for the start
l2.txt:link: cabinet 2 of 2
l2.txt:3000 frames in 12.9 s (403% of real time)
```

(The address is this PC's on the LAN.) In `linked.png` both are in one
rolling start, AUTO DRIVE: on the left the host behind the white car 1,
POSITION 2/02; on the right the joiner behind the blue car 2, 1/02, the
other's car ahead of each. Each ran about four times real time while
waiting for the other every frame.

**What the game asks of the board**: a lone MASTER on the simulated
board, its comm traffic logged:

```sh
rm -rf s1 && cp -r s s1
M3_LINK_SIM=1 M3_EEPROM_POKE=18=1 M3_LOG_COMM=1 ../build/cab603_headless --frames 1500 \
  --out sim --save s1 --no-sound --press 300:coin,350:start 2> sim.err > /dev/null
grep mailbox sim.err | sed 's/ -> .*frame/ frame/' | uniq
grep -A3 '68000 RAM' sim.err | awk 'NR==4 {print "68000 RAM 0x400: role", $1 ", then", $2, $3}'
grep 'comm ram writes frame' sim.err | tail -1
```

```text
comm mailbox cmd 0 arg 000 frame 220
comm mailbox cmd 3 arg 000 frame 220
comm mailbox cmd 1 arg 000 frame 221
comm mailbox cmd 2 arg 000 frame 221
comm mailbox cmd 3 arg 001 frame 221
comm mailbox cmd 1 arg 001 frame 221
comm mailbox cmd 3 arg 000 frame 221
comm mailbox cmd 0 arg 000 frame 221
comm mailbox cmd 7 arg 000 frame 221
68000 RAM 0x400: role 0000, then 3ef0 0350
comm ram writes frame 1499: 28 at 0x0100-0x01d7 bank 0
```

The self-test and init, the parameters at 68000 RAM 0x400 (role 0, then
0x3EF0 and the block size 0x350), and each frame the game's own block
written at 0x100. Alone, it goes through the selects and waits on "please
wait" for the others.

**A joiner that leaves.** The joiner stops at frame 600; the host, with
the comm log on, notices in the same frame:

```sh
rm -rf s1 s2 && cp -r s s1 && cp -r s s2
M3_LOG_COMM=1 ../build/cab603_headless --link host --frames 1500 --shot 700,1500 \
  --out lost1 --save s1 --no-sound 2> lost1.err > /dev/null &
sleep 1
../build/cab603_headless --link auto --frames 600 --out lost2 --save s2 --no-sound > /dev/null 2>&1
wait
grep lost lost1.err
```

```text
comm link lost at frame 600
```

The game shows its error and restarts; at 700 and 1500 the host's picture
is the system screen (COMMUNICATION BOARD : DOWNLOADED, BACKUP RAM : OK,
RTC : OK), where `cab603_headless` stops (below). The window instead
restarts the board unlinked.

**Another version is turned away.** `M3_LINK_VERSION` (debug) makes a
build claim another version:

```sh
../build/cab603_headless --version
timeout 10 ../build/cab603_headless --link host --frames 60 --out v1 --save s1 \
  --no-sound 2>&1 | grep away &
sleep 1
M3_LINK_VERSION=0.0.1 ../build/cab603_headless --link auto --frames 60 --out v2 \
  --save s2 --no-sound 2>&1 | grep '^link'
wait
```

```text
Cab603 0.1.12-17-g1c1db35
link: the host runs Cab603 0.1.12-17-g1c1db35, you have 0.0.1: both need the same version
link: a PC with Cab603 0.0.1 was turned away (this PC has 0.1.12-17-g1c1db35)
link: found a host at 192.168.1.10:9178
```

Your version string is your build's, and the lines may come in another
order (the two programs write at once). The joiner gives the host's
reason; the host says whom it turned away.

**The window joins a race.** A headless host, and the window driven
through Main menu > Link play > the race heard by `M3_UI_SCRIPT`, with a
new save folder `j` as in [8a](../8-front-end/8a-menus.md):

```sh
rm -rf s1 j jshots && cp -r s s1 && mkdir -p j jshots && cp m/eeprom.bin m/settings.ini j/
timeout 60 ../build/cab603_headless --link host --frames 1200 --out hostw --save s1 \
  --no-sound > /dev/null 2>&1 &
M3_UI_SCRIPT="2:Return,3:Down,3.5:Return,7:Down,7.5:Return" M3_UI_SHOTS="3.2,6.5,8,12" \
  timeout 30 ../build/cab603 --save j --size 960x540 --unthrottled --shot-dir jshots
wait
```

| Shot | What |
|---|---|
| `ui_003.2.png` | MAIN MENU, Link play chosen |
| `ui_006.5.png` | LINK PLAY: "This PC: Cab603 …", Host a race, and under Races on your network "192.168.1.10 · 1 PC" |
| `ui_008.0.png` | LINKED RACE, fading out: "Joined 192.168.1.10:9178: waiting for the host to start the race." |
| `ui_012.0.png` | the game's settings screen: LINK ID SLAVE, CAR NUMBER 2, NETWORK CHECKING, THIS IS SLAVE MACHINE |

Run the host with `M3_LINK_VERSION=0.0.1` and take only the 6.5 s shot:
the race is listed as "192.168.1.10 · 0.0.1 · needs the same version", a
note, not a button.

## What went wrong

!!! example "Both cabinets waiting for ever"
    The first linked runs reached the car select and then sat on "other
    car selecting" on both PCs. Each had every *other* cabinet's block in
    the slots it read. The game reads one slot more: its own block, come
    round the ring again; that is how a real ring tells a cabinet its
    data went all the way round. Writing our own block last got both
    through.

!!! example "Scud stuck at NETWORK CHECKING"
    Two Scud Race Plus cabinets, linked with PE's answers, stopped at
    NETWORK CHECKING. Scud's block is 0x400 bytes, read from 0x500; PE's
    0x350 from 0x450. The block size is now read from the parameters the
    game leaves in the 68000's RAM, and the network's block is 0x400 for
    both games (protocol 3: a PC on protocol 2 is turned away).

!!! example "Pausing would lose the link"
    Lock-step means a paused board stops everyone, and after 5 s the link
    is lost. Linked, the pause menu keeps the board running with neutral
    inputs and no sound: checked with the host paused 8 s, no link lost.

!!! example "Two versions that both said yes"
    Up to protocol 3 the hello checked only the protocol and the game.
    Two releases with the same protocol could link and then disagree,
    since each runs its own copy of the board. Protocol 4 sends Cab603's
    version and the host takes only its own; an older host is recognised
    by its short answer ("the host runs an older Cab603"), and older
    beacons are listed as notes.

!!! example "The headless host stops at the system screen"
    After a lost link the game restarts itself, and on our board that
    soft restart stops at the system screen (an old fault of ours,
    TECHNICAL 2b). The window does not depend on it: it restarts the
    board from power on. Still open for `cab603_headless`.

Not checked yet: 4 or more cabinets, two PCs on a real LAN.

## Where the detail is

TECHNICAL.md 2c "The comm board", 2d "What the game asks of the comm board
for link play", 13 "Linked play" and "The same Cab603 on every PC:
protocol 4"; `core/src/core/board/comm.*` (`CommBoard`, `end_frame`, `block_size`),
`src/net/link.*` (`NetLink`, `Beacon`, `Found::why_not`),
`src/net/lobby.*`, `src/games/cab_link_pages.cpp` (the Link play and lobby pages, shown by the core's menus as a game's pages),
`src/games/cab_link.cpp` (the lobby, the start and the lost link), `core/src/core/app/run.cpp` (the pause: `app::Link`),
`src/games/cab_headless.cpp` (`cab::Headless::start_link`: `--link` in the headless tool).
