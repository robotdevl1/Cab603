# 15a. Tests: ctest and regress

## What you will learn

- The two kinds of test Cab603 has, and why there are two: what can be
  checked with no game at all runs on every push; what needs the game runs
  on the machine that holds the player's ROMs.
- How the recompiler is checked against the interpreter on hundreds of
  random programs, and what a failure prints so it can be run again alone.
- What the other game-free tests cover: the interpreter's known answers,
  the settings file, the file helpers, linked play over loopback.
- How seven scripted races, each recorded once, tell whether a change
  moved the game or its pictures, and how a change meant to move them is
  looked at and accepted.
- How to check that a test can fail: a bug planted on purpose.

It builds on [3b](../3-cpu/3b-poll-skip.md) (the poll-loop skip and its
exactness check), [4a](../4-recompiler/4a-blocks-to-mir.md) (the
recompiler, block by block against the interpreter), the headless
program's scripted runs ([1c](../1-use/1c-headless.md)) and the test
autopilot ([12e](../12-scud/12e-race.md)). CI, which runs the
first kind on every push, is [15b](15b-ci-and-releases.md).

## How the hardware behaves

Here "the hardware" is the test's own world:

- **No game may be shared**, so nothing that holds one can be in the
  repository or on a CI runner. A test either needs no game, or it runs
  where the player's ROMs already are and keeps its recordings there.
- **Our board is deterministic.** The same inputs from the same save
  folder give the same run, frame for frame, on every run and on every
  machine (the phone included, [14a](../14-android/14a-build-and-vulkan.md)).
  So a recorded race is an exact answer, and a changed RAM means the game
  ran differently, not that the run was unlucky.
- **The GPU's pictures** repeat exactly on one machine, but another GPU
  or driver may round a few pixels otherwise. A picture is compared with a
  tolerance, the RAM without one.
- **The PowerPC's rules are written down** (the architecture books): what
  `addc` does to the carry, how `fdivs` rounds, what `fctiwz` gives for a
  number too big. Those are known answers that need no game.

## How we found it out

1. **What the game's own checks miss.** The recompiler is checked block
   by block against the interpreter ([4a](../4-recompiler/4a-blocks-to-mir.md)),
   but only in code the game runs, and only with the game. An
   instruction's corner (a carry, a flag in CR0, a NaN's bits) that the
   game never reaches is never checked there. Random programs reach such
   corners, and need no ROM.
2. **What the program word may contain.** Each random program is made of
   the instruction forms the interpreter knows; an unknown word would be
   a test of nothing, so the test fails if the interpreter meets one.
3. **Whether the check checks.** A test that always passes is worse than
   none. A bug was planted in the emitter (`srawi`'s carry tested on
   `v > 0` instead of `v < 0`) and the fuzz run: 96 of 300 programs failed,
   the first at seed 3 (run again below).
4. **The races.** Each kind of game the program can play got one race
   script: Power Edition's BEGINNER, the dome, a Scud course grafted in,
   SUPER BEGINNER with and without a special car, Battle on the Edge and
   Scud Plus. Two passes in a row gave pictures equal to the pixel on the
   laptop, so the tolerance hides no noise here; it is meant for another
   GPU or driver rounding a few pixels otherwise (a guess: not yet seen).

## Our design and code

**The tests without a game**: two programs, both registered with CTest
(`ctest --test-dir build`): `build/core603_tests` (`core/tests/core603_tests.cpp`),
the core's, which includes no part of a game, and `build/cab603_tests`
(`tests/cab603_tests.cpp`), Cab603's own. They share `core/tests/test_main.h`
(the checks and the runner). `core603_tests NAME` or `cab603_tests NAME`
runs one test:

| Test | What it checks |
|---|---|
| `ppc` (core) | the interpreter's known answers: carries, overflow and CR0, `srawi`'s carry, `rlwinm` / `rlwimi`, `cntlzw`, `divw`, `mulhwu`, compares, loads (byte-reversed, half-word algebraic), `fadd`, `fdivs` rounded to single, `fmadd`, `fctiwz`, `fsel`, `fcmpu` |
| `fuzz` (core) | the recompiler against the interpreter on 300 random programs (below) |
| `settings` (core) | the core's lines of `settings.ini` written and read back; a file edited by hand (comments, unknown keys, values out of range, CRLF line ends); a missing file |
| `settings` (Cab603) | Cab603's own lines through the core's file; the core alone skips them and keeps its own |
| `arcade_look` | the core: no set known before a game registers it; Cab603: its logo, font and title frames once registered |
| `fs` (core) | `plat::make_dir`, and `plat::replace_file` over a file that exists (Windows' rename does not) |
| `gpu_driver` (core) | a custom GPU driver's zip unpacked, listed, put in again and removed; zips that are no driver refused |
| `link` (Cab603) | linked play over loopback: a PC with another game turned away; one joined, the settings record passed on, 50 lock-step frames with both cabinets' states and blocks checked; the guest gone, the host's next frame fails |

**The fuzz**:

- A program is 8 to 47 words chosen from the seed, looped 24 times by a
  `bdnz`: integer forms with and without OE and Rc, rotates, compares, CR
  logic, `mfcr` / `mtcrf` / `mcrf` / `mcrxr`, `mtxer` / `mflr` / `mtlr`,
  loads and stores (byte-reversed, indexed, with update, `stmw`), the
  float forms in single and double (`fres`, `frsqrte`, `fcmpu` / `fcmpo`,
  `mffs`, `mtfsfi` of the rounding mode), a forward `bc`, a `bl` to a leaf.
- Registers, floats (NaN, infinities, denormals, -0, the edges of
  `fctiw`) and 128 KB of data come from the seed too.
- Each program runs twice: by the interpreter alone, and with the
  recompiler (`rec::Jit`, blocks hot after 2 runs, compiled between
  slices of 64 cycles, then waited for). The whole state (compared as
  bytes, floats as their bits), the cycle count, the time base's fraction
  and the RAM must end the same.
- A failure prints the seed, the fields that differ and the program's
  words; `core603_tests fuzz 1 SEED` runs that program alone, `fuzz N SEED`
  N programs from SEED.
- The test also fails when fewer than 100 instructions a program ran
  translated: then the recompiler was not tested.

**The game-level check** (`tools/dev/regress.sh`,
`core/tools/dev/regress_compare.py`):

- Seven runs of 4200 frames, the autopilot driving from frame 2900,
  pictures at 1500, 3000 and 4200 (the GPU's, 496 by 384) and the RAM at
  the end: `pe`, `dome`, `scud_medium`, `sb`, `sb_cat`, `bote`,
  `scudplus`. Two run at a time.
- Then, when every run was asked for, the two exactness checks
  ([3b](../3-cpu/3b-poll-skip.md), [4a](../4-recompiler/4a-blocks-to-mir.md)):
  the recompiler's whole run against the interpreter's, and the poll-loop
  skip against none.
- **A recording** is the RAM's SHA-256 and the pictures, in
  `ref/regress/<name>/`; `--accept` takes this machine's results as the
  new recording. They come from the ROMs, so they stay on the machine.
- **A run passes** when the RAM's hash is the same and each picture has
  under 0.1% of its pixels moved by more than 16 in a channel. Pictures
  that moved at all go side by side (recorded, new, the difference times
  four) into `out/regress/changes.png`.
- **When**: before a release, and after any change to the CPU, the
  recompiler, the board's timing or devices, or the renderer. A change
  meant to move the game or the picture is looked at on `changes.png`,
  then accepted.
- `M3_*` switches pass through to every run, so the check also shows what
  one switch changes.
- The EEPROMs (SINGLE, so the race starts at once) are read from `ref/` by
  default; `REGRESS_PE_NV`, `REGRESS_BOTE_NV`, `REGRESS_SCUD_NV` name
  others, and `REGRESS_REF` another folder for the recordings.

### The files

| File | What |
|---|---|
| `core/tests/core603_tests.cpp` | the core's tests without a game |
| `tests/cab603_tests.cpp` | Cab603's own tests without a game |
| `core/tests/test_main.h` | the checks, the temporary folder, the runner |
| `CMakeLists.txt` | the two programs and their CTest entries (`CAB603_TESTS=OFF` leaves them out; never on Android) |
| `tools/dev/regress.sh` | the seven races, then the exactness checks |
| `core/tools/dev/regress_compare.py` | the RAM and pictures against the recording; `changes.png` |
| `core/tools/dev/jit_exact.sh` | the recompiler's whole run against the interpreter's |

## Try it

**Setting up.** In the folder `try` beside `build/`, with `../build`
built and the three games imported into `../data`: Power Edition, Battle
on the Edge and Scud Plus (chapter [1b](../1-use/1b-import-and-play.md)).
The tests change a source file for a while: start from a clean tree.

**The tests without a game**, as CI runs them:

```sh
ctest --test-dir ../build | tail -5
../build/core603_tests fuzz
```

```text
2/2 Test #2: cab603_tests .....................   Passed    0.00 sec

100% tests passed out of 2

Total Test time (real) =   8.32 sec

fuzz
  fuzz: 300 programs, 1722642 instructions run translated
  ok
all passed
```

The same count of translated instructions every run: the programs come
from their seeds.

**A planted bug.** `srawi`'s carry made wrong in the emitter (`v > 0` in
place of `v < 0`), only the tests rebuilt; each failure's program words
cut from the lines here:

```sh
sed -i 's/"v < 0 \&\& ((u32)v << "/"v > 0 \&\& ((u32)v << "/' ../src/core/recomp/ppc_emit.cpp
git -C .. diff --stat -- src
ninja -C ../build core603_tests | tail -1
../build/core603_tests fuzz 2>&1 | grep -v 'words:' | cut -c1-90
```

```text
 core/src/core/recomp/ppc_emit.cpp | 2 +-
 1 file changed, 1 insertion(+), 1 deletion(-)
[5/5] Linking CXX executable core603_tests
fuzz
  FAIL fuzz seed 3 (again: core603_tests fuzz 1 3): interpreter/recompiler: ca 0/1
  FAIL fuzz seed 4 (again: core603_tests fuzz 1 4): interpreter/recompiler: r3 fff65fff/ff
  FAIL fuzz seed 13 (again: core603_tests fuzz 1 13): interpreter/recompiler: ca 1/0
  fuzz: 300 programs, 1722642 instructions run translated
  FAILED
96 failure(s)
```

96 of 300 programs, the first three shown (the fields that differ,
interpreter / recompiler). Seed 3 differs only in the carry; in seed 4
registers differ too. The first alone, then the emitter put back:

```sh
../build/core603_tests fuzz 1 3 > seed3.txt 2>&1; echo "exit $?"
grep -v 'words:' seed3.txt
git -C .. checkout core/src/core/recomp/ppc_emit.cpp && ninja -C ../build | tail -1
../build/core603_tests fuzz 1 3 2>&1 | tail -1
```

```text
exit 1
fuzz
  FAIL fuzz seed 3 (again: core603_tests fuzz 1 3): interpreter/recompiler: ca 0/1
  fuzz: 1 programs, 5826 instructions run translated
  FAILED
1 failure(s)
Updated 1 path from the index
[7/7] Linking CXX executable cab603
all passed
```

**The game-level check.** Its EEPROMs must be SINGLE; a new one is made
SINGLE at frame 400, so a short run from an empty save folder gives one
for each game. The variables point the script at them, and at a folder of
our own for the recordings:

```sh
for g in dayto2pe daytona2 scudplus; do
  mkdir -p nv/$g
  ../build/cab603_headless --data ../data/$g --frames 600 --out nv/$g --save nv/$g --no-sound 2>&1 | grep 'new EEPROM'
done
export REGRESS_PE_NV=$PWD/nv/dayto2pe/eeprom.bin REGRESS_BOTE_NV=$PWD/nv/daytona2/eeprom.bin \
       REGRESS_SCUD_NV=$PWD/nv/scudplus/eeprom.bin REGRESS_REF=$PWD/rec
../tools/dev/regress.sh pe
```

```text
a new EEPROM: LINK ID SINGLE
a new EEPROM: LINK ID SINGLE
a new EEPROM: LINK ID SINGLE
  pe: no recording yet (tools/dev/regress.sh --accept pe)
20 s; FAILED
```

Nothing to compare with yet. Record all seven, then check against them;
with every run asked for, the exactness checks follow:

```sh
../tools/dev/regress.sh --accept
../tools/dev/regress.sh
```

```text
  pe: recorded (3 pictures)
  dome: recorded (3 pictures)
  scud_medium: recorded (3 pictures)
  sb: recorded (3 pictures)
  sb_cat: recorded (3 pictures)
  bote: recorded (3 pictures)
  scudplus: recorded (3 pictures)
88 s; PASSED
  pe: ok
  dome: ok
  scud_medium: ok
  sb: ok
  sb_cat: ok
  bote: ok
  scudplus: ok
exactness (TECHNICAL 7, 8):
  recompiler = interpreter: ok
  poll-loop skip = none: ok
232 s; PASSED
```

About four minutes on the laptop. **A change that moves the picture**:
the lighting switched off, for one run:

```sh
M3_LIGHTING=0 ../tools/dev/regress.sh pe
```

```text
  pe: FAILED (f01500 7.65%, f03000 11.53%, f04200 0.39%)
  pictures changed: out/regress/changes.png (recorded | new | difference x4)
20 s; FAILED
```

The RAM is the same (it is not in the list): the light is only drawn,
the game ran as before. `../out/regress/changes.png` has the three
pictures in rows, recorded, new and the difference: the course select's
panels, the car on its select and the race's car moved; the 2D text and
the HUD did not. On a change meant to look like this, `--accept pe` would
take it as the new recording.

## What went wrong

!!! example "A check only the maintainer could run"
    Written for this chapter, the Try it found that `regress.sh` read its
    EEPROMs only from the maintainer's `ref/` folder (MAME's saves and
    ours) and wrote its recordings there too: a reader had neither. The
    three `REGRESS_*_NV` variables and `REGRESS_REF` came from that; the
    EEPROMs a 600-frame run makes serve as well, as the runs above show.

!!! example "Battle on the Edge's car select"
    BotE's picture at frame 3000 has a patch of a texture sheet in its top
    left. BotE is only the dome's source here, so it was recorded as it is:
    a recording says what the program does, not what it should do.

## Where the detail is

TECHNICAL.md 18 "The tests": "The tests without a game", "The game-level
check"; `tests/cab603_tests.cpp`, `tools/dev/regress.sh`,
`core/tools/dev/regress_compare.py`; the skill `check-exact` for the exactness
checks alone.
