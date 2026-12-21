# 7a. Inputs, bindings, wheels

## What you will learn

- What the cabinet's controls are as the game reads them: buttons as
  bits, the wheel and pedals as three analog channels, and a 4-speed
  lever that is an H gate on four bits.
- How we found that out from the game's own TEST menu, with scripted
  inputs and no MAME port names.
- How the window turns keys, pads and wheels into those bits: bindings,
  the lever and the view kept as state, eased key steering, a wheel's
  own dead zone and range.
- How to check a wheel's numbers without owning one: a virtual wheel.

It builds on [1c](../1-use/1c-headless.md) (the headless tool and
`--press`) and [2a](../2-board/2a-board-map.md) (the board map). The wheel's
motor, the other direction, is [7b](7b-drive-board.md).

## How the cabinet behaves

The game reads its controls through the I/O board (the 315-5649): two
ports of button bits and an ADC.

| Input | Where | Bits (pressed = 0) |
|---|---|---|
| coin, test, service, start | IN0 | `01` coin, `04` test, `08` service, `10` start |
| VIEW 1-4 | IN2 | `01`..`08`: each picks a camera (bumper, bonnet, behind, far behind) |
| the 4-speed lever | IN2 | `10` left column, `20` right column, `40` upper row |
| wheel, accelerator, brake | analog 0, 1, 2 | wheel `80` the middle; pedals `00` released |

**The lever is an H gate.** Gear 1 is the upper left (`10` + `40`), 2 the
upper right (`20` + `40`), 3 the lower left (`10`), 4 the lower right
(`20`); no column bit is neutral. So the lever must be **held** in a gear,
as a real one is: a key that pressed one bit alone is neutral. `80` is
never read.

The course, car and gearbox selects are made with the wheel and the
accelerator: the course is picked by where the wheel is, not by moving
it.

## How we found it out

MAME labels IN2's bits `Shift 1`, `Shift 2` and so on. Those are labels,
not how the game reads the lever. The game itself says, in its TEST
menu's **INPUT TEST**: each switch by name with ON / OFF, and the analog
channels in hex. `cab603_headless --press` holds any input, by name or as
raw bits (`i2=40` holds IN2's bit 6; `a0=c0` sets the wheel's channel),
so one run per bit or combination, with a tile-layer picture of the
screen, gave the table above. The H gate came from a surprise: our first
keys pressed `40` or `80` alone, and the game stayed in neutral.

## Our design and code

All under `core/src/core/ui/`; the window reads the controls on its main thread
and hands the result to the board's thread each frame
([5d](../5-picture/5d-threads.md)).

- **Bindings** (`bindings.*`): about twenty actions (steer left / right,
  accelerate, brake, shift up / down, gears 1-4, change view, views 1-4,
  start, coin, test, service, Special), each with one key and one
  controller input, stored by SDL's names. A controller input is a
  gamepad name (`a`, `leftshoulder`, `leftx-`, `righttrigger`) or, for
  wheels and other joysticks that SDL does not map as a gamepad,
  `jbuttonN`, `jhatNup`, `jaxisN-` / `+` (half an axis from the middle),
  `jaxisN~+` / `~-` (a whole axis: a pedal; `~-` when it rests at the
  top, as most wheels' pedals do).
- **Bound to their device.** A joystick binding carries the device's
  name, `jaxis0-@Cab603 virtual wheel`, and reads only that device. Before,
  `jaxisN` was read from every joystick, and on our laptop the keyboard
  showed up as a 10-axis joystick with its axes at one end: steering full
  left, both pedals down.
- **Settings** (`settings.*`): `<save>/settings.ini`, read at start and
  written back in full, so it lists every setting and binding with a
  comment. A name it does not know gives a warning and keeps the
  default.
- **The controls** (`controls.*`, SDL3): every pad and joystick opened as
  it is plugged in; each frame the actions' values, and from them the
  cabinet's inputs:

  ```cpp
  // steering: keys eased (a tap is not a full turn), sticks and wheels as they are
  float target = keys_only(STEER_RIGHT) - keys_only(STEER_LEFT);
  float rate = target == 0 ? steer_rate * 2 : steer_rate;
  ...
  float steer = std::clamp(steer_keys + wheel_, -1.0f, 1.0f);
  in.analog[0] = uint8_t(std::clamp(int(std::lround(128 + steer * 127)), 0, 255));

  // the lever: up / down a gear, or straight into one
  if (pressed[SHIFT_UP]) gear_ = std::min(4, gear_ + 1);
  if (pressed[SHIFT_DOWN]) gear_ = std::max(1, gear_ - 1);
  ```

  The **lever** is a gear 1-4 kept here (it starts in 1, never neutral);
  IN2 holds that gear's two bits all the time (an automatic race ignores
  them). The **view** steps VIEW 1-4 and holds its button while the key
  is held, so the game's "VIEW held" works.
- **A wheel's numbers**: its own dead zone (`wheel_dead_zone`, 0 by
  default) and its turn for full lock (`wheel_range`, 20-100 % of the
  wheel's turn each way: a 900-degree wheel at 30 % locks at 135
  degrees). Steering from a wheel is `min(1, (|x| - dead) / (1 - dead) /
  range)`. The stick dead zone (`dead_zone`, 15) is for gamepads only.
- **The pad's Start held.** A pad's Start used to reach the game only as
  a short pulse, because holding it opens the pause menu. But the selects
  read START held (PE's TIME ATTACK: "hold the start button and decide
  with the accelerator"). Now the board's thread marks when the game is on
  a select (PE's game mode byte `0x105005` = `0x0D`), and a Start pressed
  then is held until the button comes up, with no pause.
- **What is connected**: `cab603 --controllers` lists each pad and
  joystick with its axes and buttons; `M3_LOG_PAD=1` prints every axis,
  button and hat as it moves, and the cabinet's inputs when they change.

## Try it

In chapter 1b's folder `try`, with the save folder `s` of chapter 3a.

**The game's INPUT TEST.** From the attract, TEST opens the TEST menu
with the cursor on EXIT; three SERVICE presses go down to INPUT TEST and
TEST opens it. Then the lever in gear 3, VIEW 2, the wheel at `C0` and
the accelerator down:

```sh
../build/cab603_headless --frames 1100 --save s --no-sound --shot-every 1100 --out it \
  --press "600:test,700:service,760:service,820:service,900:test,1000-1100:gear3,1000-1100:view2,1000-1100:a0=c0,1000-1100:gas"
```

`it/f01100.png` shows the INPUT TEST with `SHIFT3 ON`, `VIEW2 ON`,
`HANDLE C0H`, `ACCEL FFH`, `BRAKE 00H`. Replace the last four presses
with `1000-1100:i2=40` (the upper row's bit alone) and every SHIFT reads
OFF: neutral.

**A virtual wheel.** `core/tools/dev/vwheel.py` makes a wheel with Linux's
uinput (your user needs to be able to write `/dev/uinput`), drives it by a
timeline in seconds, and runs the program while it exists. Bind it in a
new save folder `w` (copy `s/eeprom.bin` into it first):

```sh
mkdir -p w && cp s/eeprom.bin w/
cat > w/settings.ini <<'EOF'
pad_steer_left = jaxis0-@Cab603 virtual wheel
pad_steer_right = jaxis0+@Cab603 virtual wheel
pad_accel = jaxis2~-@Cab603 virtual wheel
pad_brake = jaxis3~-@Cab603 virtual wheel
pad_shift_up = jbutton4@Cab603 virtual wheel
pad_shift_down = jbutton5@Cab603 virtual wheel
EOF
../core/tools/dev/vwheel.py --press "1-30:hat=up" -- ../build/cab603 --controllers
```

(`../core/tools` here is the source tree's.) It prints `Cab603 virtual wheel:
joystick, 4 axes (jaxis0..), 16 buttons (jbutton0..), 1 hats`. Now the
window, steering half right, the accelerator, two shifts up and one down:

```sh
SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS=1 M3_LOG_PAD=1 ../core/tools/dev/vwheel.py \
  --press "3-4:steer=0.5,5-6:gas,7:up,8:up,9:down" -- \
  ../build/cab603 --save w --size 960x540 --frames 800
```

SDL drops a joystick's events while the window has no focus, which a
window opened from a script often lacks: hence the first variable. The
log:

```text
joystick 4: jaxis0 +16384
cabinet: steer c0 gas 00 brake 00 gear 1
...
joystick 4: jaxis2 -32768
cabinet: steer 80 gas ff brake 00 gear 1
joystick 4: jbutton4
cabinet: steer 80 gas 00 brake 00 gear 2
joystick 4: jbutton4
cabinet: steer 80 gas 00 brake 00 gear 3
joystick 4: jbutton5
cabinet: steer 80 gas 00 brake 00 gear 2
```

The pedal rests at `+32767` and is pressed at `-32768`: `~-`. Now a dead
zone of 10 % and full lock at half the wheel's turn (the window rewrote
`settings.ini` with every setting, so change the lines):

```sh
sed -i 's/^wheel_dead_zone = .*/wheel_dead_zone = 10/;s/^wheel_range = .*/wheel_range = 50/' w/settings.ini
SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS=1 M3_LOG_PAD=1 ../core/tools/dev/vwheel.py \
  --press "3-4:steer=0.05,5-6:steer=0.25,7-8:steer=0.6,9-10:steer=-0.3" -- \
  ../build/cab603 --save w --size 960x540 --frames 800 | grep '^cabinet'
```

0.05 is inside the dead zone (it stays `80`); 0.25 gives `aa`, 0.6 `ff`
(past full lock), -0.3 `48`: `(0.25 - 0.1) / 0.9 / 0.5 = 0.33`, and
`128 + 0.33 x 127 = 0xAA`.

## What went wrong

!!! example "The lever stuck in neutral"
    Our first keys for the lever pressed one of IN2's top bits each, as
    MAME's names suggested (`Shift 1` = `40`, and so on). In a manual race
    the car never left neutral. The INPUT TEST showed SHIFT1-4 all OFF for
    any one bit, and the right ones for two: an H gate. The fix made the
    lever a state (the gear) whose two bits are held every frame.

!!! example "The keyboard that steered"
    On our laptop SDL lists the keyboard (a Ducky One 3) as a joystick
    with 10 axes, resting at one end. With `jaxis0-` read from every
    joystick, a wheel binding also read the keyboard's axis 0: steering
    full left and both pedals down before anything was touched. Bindings
    now carry the device's name, and a binding without one (older
    settings) still reads every joystick. A device's name can differ
    between Linux and Windows: bind again after moving the settings.

!!! note "Checked with a virtual wheel only"
    Every wheel number here was checked with `vwheel.py`, never a real
    wheel. Not checked: a real wheel's feel, and a wheel that SDL maps as a
    gamepad (it would use the stick's dead zone).

## Where the detail is

TECHNICAL.md 9: "9a. The cabinet's inputs", "9b. Bindings, settings,
controllers", "9b4. Wheels", "9b2. The pad's Start held on the selects";
TECHNICAL 5d for `vwheel.py`'s pad cousin (`vpad.py`, for Supermodel).
