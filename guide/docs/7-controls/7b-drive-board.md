# 7b. The drive board and force feedback

## What you will learn

- The cabinet's outputs: the lamps, and the drive board, a Z80 with its
  own program that turns the wheel's motor.
- How we run that program as it is, and read what it does from the
  motor's ports: torque, gain, a shaker, the driver's own centring.
- How the decoded motor becomes force feedback on a wheel (SDL haptic
  effects) and rumble on a pad.
- How to watch it all without a wheel: the board's log, a probe that runs
  the board alone, and the virtual wheel's force log.

It builds on [7a](7a-inputs.md) (the inputs, the virtual wheel) and
[2a](../2-board/2a-board-map.md) (the I/O board). Scud Race Plus's drive
board is at the end of this chapter; its game is part 12.

## How the hardware behaves

```mermaid
flowchart LR
  PPC["main board"] -- "port E: a command byte" --> L["latch"]
  subgraph DB["drive board"]
    L --> Z["Z80, 8 MHz<br/>drive_prog.bin"]
    CTC["CTC: NMI at 500 Hz"] --> Z
    ADC["ADC: the wheel's place"] --> Z
    Z -- "ports 2E / 2A" --> MD["motor driver"]
  end
  MD --> W(("wheel"))
  W --> ADC
  Z -. "reply (port D)" .-> PPC
  PPC -- "port F" --> LA(("lamps"))
```

- **The I/O board's ports** carry the outputs. Port F is the lamps
  (start, VIEW 1-4, the leader lamp): the attract blinks the leader lamp,
  a race the lamp of the view in use. Port E is a byte to the drive
  board.
- **The drive board** is a Z80 with its own program, a CTC (timers) and
  an ADC that reads the wheel's position. The main board only says what
  is happening (race mode, a kerb, a crash, the strength); the program
  decides the torque: about nine times a frame (at each NMI from the CTC)
  it reads the wheel and writes the motor.
- **It is a servo.** In a race the program is a spring on the wheel's
  position: torque - `0x80` = 2 x (wheel - `0x80`), below `0x80` pushing
  the wheel right. The loop closes through the real wheel: the motor
  turns it, the ADC sees it, the program answers.

## How we found it out

MAME has no drive board (it sends port E to a billboard). Supermodel runs
the board and has a table of commands it calls guessed, much of it marked
TODO. So we ran the program and watched the motor:

- **The board's ports** (from Supermodel's description of the board,
  checked against what the program does): commands latched on port
  `0x28`, its reply on `0x29`, the motor's control on `0x2E` and data on
  `0x2A`. `M3_DRIVEBOARD_LOG=1` prints each port written when it changes,
  and each command (`drive: cmd 60 frame 3300`).
- **The timer.** The program stopped at frame 16, waiting for its first
  NMI. It sets the CTC's channel 1 as a **counter** of channel 0's zeros:
  16 x 250 x 4 = 16,000 cycles, 500 Hz. With counter mode modelled it
  runs, and counts its reply down to `0xCC` (ready) at frame 591.
- **One command at a time.** `core/tools/dev/drive_probe.cpp` boots the board
  alone as the game does, puts it in race mode, then sends one command at
  a fixed wheel and prints the torque before and after. Run over every
  command `0x00`-`0xAF` and two wheel positions, it gave the families
  below.
- **The centring's meaning** came from Scud Race Plus's own drive
  program, which writes a table of centring values where Daytona's never
  does (the last section).

## Our design and code

- **The board** (`core/src/core/board/drive_board.*`): the Z80 (superzazu's core, a
  fetched dependency) runs `drive_prog.bin` from the player's ROM at 8 MHz
  (Supermodel's clock; not checked), one frame at a time after the main
  board's, with the wheel's position from our steering. ROM below
  `0xE000`, RAM above; port E's writes go into the latch. The board's
  reply reaches the game only with `M3_DRIVE_REPLY=1`: with it the game
  waits at boot ("DRIVE BOARD INITIALIZING / PLEASE HANDS OFF"), which we
  leave out. So the game does not wait for the board's start-up either, and
  the board holds the commands that come before it is ready
  (`DriveBoard::hold_startup`; the case box below).
- **The motor decoded** (`DriveBoard::Motor`, each frame): the torque
  (-1..1, + pushes right; the frame's mean and its strongest write), the
  gain, the driver's centring, the shaker's strength and rate, on or off.
  The command families as the probe shows them:

  | Command | What the program does |
  |---|---|
  | `00`-`07` | its own wobbles in the torque |
  | `08`-`0F`, `10`-`17` | a stiffer / softer spring (`17` the race's normal) |
  | `20`-`2F` | the gain, 16 steps up to the MOTOR POWER setting (`0xE5` = 80 %) |
  | `30`-`3F` | the shaker (`3B`, `3F` on kerbs; what its bytes mean is a guess) |
  | `40`-`4F` | the spring off and the driver's centring off: a free wheel |
  | `50`-`57`, `60`-`67` | a constant push right / left |
  | `58`-`5F`, `68`-`6F` | the same with a jolt first |
  | `90`-`AF` | the motor off for ~3 frames |

  Running the board costs ~0.24 ms a frame on our laptop.
- **Out to the player** (`core/src/core/ui/force.*`). The game thread copies the
  decoded motor after each frame; the window's main thread calls
  `Force::update` with the wheel the steering is bound to and the open
  pads. On the **wheel** (SDL haptic, if it can do a constant force):
  - a **constant** force = torque x gain x strength,
  - a **spring** = the driver's centring x gain x strength (Scud only),
  - a **sine** = shaker x gain x strength x 0.5, its period from the
    decoded rate;

  each made once and updated when it changes by 1/256 or more (an update
  the device refuses goes again next frame); each 30 s long and started
  again every 20 s (the case box "Infinite was 0 ms" below); the
  device's own autocentre off (the program's spring replaces it). On
  **pads**, rumble: the low motor the shaker, the high motor the jolts
  (twice the difference between the frame's peak and mean torque). The
  steady spring and pushes do not rumble: they follow the stick. Outside
  a race (menus, pause) every effect stops.
- **Settings** (Controls > Force feedback): `force_strength` (off,
  25-100 %, 70 by default), `pad_rumble`, `force_reverse` (for a wheel
  that pushes away from the middle). The arcade's own MOTOR POWER (Game
  options) still sets the program's gain.

## Try it

In chapter 1b's folder `try`, with the save folders `s` (chapter 3a) and
`w` (chapter 7a: the virtual wheel bound).

**The commands and the motor in a race.** A coin at frame 1300 (an
earlier one is held: below), the autopilot steering from 2900:

```sh
P="1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-4600:gas"
M3_DRIVEBOARD_LOG=1 M3_PRINT_DRIVE=1 ../build/cab603_headless --frames 4600 --save s --drive 2900 \
  --press "$P" --no-sound > drv.log 2>&1
grep 'drive: cmd' drv.log | head -12 | awk '{printf "%s@%s ", $3, $5}'; echo
grep 'drive: cmd' drv.log | awk '{print $3}' | sort | uniq -c | sort -rn | head -8 | paste -sd' '
grep '^drive: frame' drv.log | awk '$3 >= 4000' | head -2
grep '^drive: frame' drv.log | awk '{print $11}' | sort | uniq -c
```

The commands with their frames: `cb@217 c1@264` (boot), `c2@1324 c4@1327`
(the coin), `73@3057 c6@3061 c7@3245` (the race), then `00 0c 17 09 17
...`. The most sent: `17` 35 times, `20` 16, `af` 15, `2f` 15, `0c` 8, `0b`
7, `6a` 5, `60` 5. In the race, the wheel left of the middle and the
program pushing it right:

```text
drive: frame 4001 wheel 6d torque +0.43 peak +0.44 gain 0.80 centring 0.00 vibration 0.00 0 Hz
drive: frame 4002 wheel 6d torque +0.44 peak +0.44 gain 0.80 centring 0.00 vibration 0.00 0 Hz
```

and the gain is `0.80` in 932 of the frames printed: MOTOR POWER's 80 %.

**The board alone.** Build the probe (from the source tree, once):

```sh
cd ..
gcc -O2 -c build/_deps/z80core-src/z80.c -o build/z80_probe.o
g++ -O2 -std=c++17 -Isrc/core/board -Ibuild/_deps/z80core-src core/tools/dev/drive_probe.cpp \
    core/src/core/board/drive_board.cpp build/z80_probe.o -o build/drive_probe
cd try
../build/drive_probe data/dayto2pe 0x60 0x17 0x0f 0x60 0x68 0x48 0x90
../build/drive_probe data/dayto2pe 0xa0 0x17 0x0f 0x60 0x68 0x48 0x90
```

The wheel at `60` (left of the middle) then `a0`. Each line is the torque
before and after the command, with its range over the 40 frames:

```text
cmd 17: torque 40 -> 40 (40-40) gain e5 -> e5
cmd 0f: torque 40 -> 32 (32-40) gain e5 -> e5 fc:00
cmd 60: torque 40 -> 95 (40-95) gain e5 -> e5
cmd 68: torque 40 -> a3 (40-ab) gain e5 -> e5
cmd 48: torque 40 -> 84 (40-97) gain e5 -> e5 fc:fc fd:10 fd:10
cmd 90: torque 40 -> 40 (40-40) gain e5 -> e5 ff:ff ff:ff ff:ff ...
```

The normal spring (`17`) holds `40` at wheel `60` and `c0` at `a0`: 2 x
the wheel's distance from the middle, the other way. `0f` is stiffer
(`32`, `ce`). `60` pushes left whatever the wheel (`95`), `68` the same
after a jolt to `ab`. `48` writes `fc` to the driver (centring off) and
lets the wheel go. `90` turns the motor off (`ff`).

**Force feedback on the virtual wheel.** `vwheel.py --ff` makes the wheel
declare constant, spring and sine effects and logs what the window
uploads. Bind the coin and start to the wheel too, since a `--press`
script would reset the analog inputs every frame:

```sh
sed -i 's/^pad_coin = .*/pad_coin = jbutton11@Cab603 virtual wheel/;s/^pad_start = .*/pad_start = jbutton9@Cab603 virtual wheel/' w/settings.ini
SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS=1 M3_LOG_FORCE=1 ../core/tools/dev/vwheel.py --ff ff.txt \
  --press "28:coin,30:start,52-120:gas,68-71:steer=-0.5" -- \
  ../build/cab603 --save w --frames 4800 --no-menu --size 960x540 > force.log 2>&1
grep constant ff.txt | awk '$1 > 68 && $1 < 72'
grep -E 'sine|spring' ff.txt
```

(It runs at the arcade's pace, about 80 s.) While the wheel is held half
left from 68 s, the constant force grows to push it back right:

```text
68.034 upload 0 constant 7125 dir 4000 len 30000
68.337 upload 0 constant 7614 dir 4000 len 30000
68.383 upload 0 constant 10261 dir 4000 len 30000
71.035 upload 0 constant 1140 dir 4000 len 30000
71.087 upload 0 constant 0 dir 4000 len 30000
```

(The times move by a few milliseconds from run to run: the window runs
at the arcade's pace against the real clock.) 10261 of 32767 is 0.31: a torque of 0.56 x the gain 0.8 x our 70 %. The
shaker comes as `upload 2 sine 5067 period 56`. The spring stays at 0: in
Daytona the program's torque is the spring, never the driver's.
Add `--iforce` and the virtual wheel refuses an upload that comes within
40 ms of the effect's last, as Linux's driver for I-Force wheels does:
`grep -c refused ff.txt` counts them (25 in our run), each followed by
the same upload again a frame later, and the levels end the same.
`grep -E ' play ' ff.txt` shows the constant force started again every
20 s (`1.079 play 0`, `21.090 play 0`, ...).
`force.log` has the window's side (`force: level -0.08 spring 0.00 shake
0.00`, `force: rumble ...`).

## What went wrong

!!! example "A counter, not a timer"
    The first run of the board stopped at frame 16 for good. The program
    had set the CTC's channel 1 to count channel 0's zeros (control
    `0x57`), and our CTC knew only timers; channel 1's zero is the NMI that
    runs the whole program. With counter mode the NMI comes at 500 Hz and
    the board boots to ready at frame 591.

!!! example "Full strength that was a free wheel"
    The driver's register `0xFC` takes both the shaker's bytes and the
    centring. We first read `0xFC` = `0xFC` (sent by the `40`-`4F`
    commands, at the selects and in crashes) as the centring at full
    strength. Scud's program writes a table of centring values, and across
    all of it bit 2 is set, the strength is in bits 3-6 and bit 7 is never
    set: so `0xFC`, the only value with bit 7, is the centring **off**, as
    Supermodel reads it. Daytona's selects now give a free wheel, not a
    hard spring.

!!! example "The coin before the board is ready"
    The drive board starts up by itself from power on and takes commands
    only from frame 649 (about 11 s), when its reply has counted down to
    "ready" (`0xCC`) and left it. A game that sees the reply waits for
    that; ours does not see it (we keep the "hands off" wait away), so a
    coin at frame 300 sent `C2` / `C4` at 324 / 327, the board lost them,
    and the gain stayed at full (`1.00`, not `0.80`) for the whole game:
    force feedback 25 % stronger than the cabinet's setting. Battle on the
    Edge, whose coin came at 557, had it too. Found while writing this
    chapter, with the board run alone at the game's command times: `C2`
    then `C4` sent again after 649 put it right. Now the board **holds**
    commands that come before it is ready (all but the start-up's own `CB`
    and `C1`) and gives them in order once it is, three frames apart. Run
    the first Try it with `P="300:coin,400:start,500-560:start,1200-1260:start,1900-4200:gas"`
    and `--drive 1900`: the log shows `drive: cmd c2 held frame 324`, then
    `drive: cmd c2 (held) frame 649`, and the gain is `0.80`.

!!! example "Infinite was 0 ms"
    A player's Guillemot wheel (GitHub issue #1) steered fine, and the
    kernel's `fftest` played every effect on it, but a race gave no force
    at all. Our effects were infinite, which SDL hands to Linux as a
    length of 0. Logitech's wheels and our virtual one are timed in the
    kernel, where 0 means "for ever"; the `iforce` driver (Guillemot,
    Logitech WingMan Force, Microsoft's I-Force wheels) writes the length
    into the effect it sends to the wheel, which plays it for 0 ms.
    `fftest` gives 20 s. The same driver also refuses an update until
    the wheel has answered the last one, and we had let a refused update
    go. Now every effect lasts 30 s and starts again every 20 s, and a
    refused update is sent again next frame. Read from the kernel's and
    SDL's source and checked on the virtual wheel with `--iforce`; the
    player's report on the real wheel is still to come.

!!! note "Not checked on a real wheel"
    The direction (our + pushes right, sent as a positive level on SDL's
    steering axis) is reasoned from Linux's force feedback and Logitech's
    driver, not seen on a wheel; `force_reverse` is there if it is wrong.
    Whether the frame-late spring oscillates on a real wheel is not known
    either. Nor have real pads' rumble or Windows' DirectInput been tried.

## Scud Race Plus's drive board

Scud's program is a different one on the same board, and runs on our
model unchanged: the same timer, the same handshake (`0xCC` at frame
590), the same motor ports, plus port `0x2D` (Supermodel: a deluxe
cabinet's clutch or lamps; ignored). Its differences: **no spring of the
program's own** (the torque stays at `0x7E` whatever the wheel), and the
`10`-`1F` commands set the **driver's centring** from a table chosen by
DIP switches: 0 (off) to 15. So in Scud the wheel's spring is SDL's spring
effect, and in Daytona it is the constant force following the program.

## Where the detail is

TECHNICAL.md 9: "9c. The outputs: lamps and the drive board", "9c2. The
drive board runs", "9c3. The motor decoded", "9c4. Force feedback out to
wheels and pads", "9c5. Scud Race Plus's drive board", "9c6. A coin before
the drive board is ready", "9c7. Force feedback on I-Force wheels".
