# 3b. The poll-loop skip

## What you will learn

- Where the game spends its time: mostly waiting, in loops of three to
  nine instructions.
- How a loop can be proved to do nothing but wait, from its instructions
  alone.
- How the board's time is jumped ahead over the wait, and why the result
  is the same, instruction for instruction, as running every turn.
- How we check that, and the faults the check found.

It builds on [3a](3a-interpreter.md) (the interpreter, the time base and
the decrementer). Part 4's translated code keeps the skip (chapter 4c).

## How the game behaves

A game written for a fixed machine does its frame's work and then waits
for the next frame, the end of a DMA, or a flag set by an interrupt. It
waits by **polling**: reading something in a tight loop until it changes.
On the cabinet those turns cost nothing anyone sees. For an emulator
every turn is work: with the interpreter alone, three quarters of the
board's time in the attract goes on one three-instruction loop.

Sampling the PC at the end of each run slice (`--pc-hist`) shows the
waits in Power Edition's attract:

| Where | What it waits for | Share of the time |
|---|---|---|
| `0x4CA2C`-`0x4CA34` | `DEC` to be loaded again by an interrupt handler (read `DEC`, compare with 0, branch back while negative) | ~75% |
| `0x4CA44`-`0x4CA50` | a byte in RAM that an interrupt handler changes | ~5% |
| `0x2B6C`-`0x2B84` | the Real3D DMA's busy bit, with a timeout on the time base | ~10% |

Each is a short loop ending in a conditional branch back. While it runs,
nothing changes but time: the registers it sets come out the same every
turn. It can end only when something outside it acts: an interrupt (the
board raises them between run slices, or the decrementer passes zero), a
device finishing (the DMA's busy end), or the time base reaching a value
it compares against.

## How we found it out

- **`--pc-hist FRAME`** prints where the PC was at every run slice's end
  in that frame (424 of them, one per video line): the table above.
- **`core/tools/dev/fn.py`** shows each loop and its callers, so its exit
  condition can be read.
- **The rule for "pure".** An early rule let through a `strlen` at
  `0xB9BD8`: it has no store, but it moves a pointer each turn, and the
  exactness check (below) failed. The rule became:
  every register the loop writes must be written in a turn before that
  turn reads it. A counter or a pointer carries a value from turn to
  turn, so it fails.
- **Device reads.** A read of a device can have side effects (a FIFO
  gives its next word). The bus counts device reads; a loop that read a
  device between two turns is not skipped, unless the board has marked
  that read as a pure status read (the DMA's status register).

## Our code

`Cpu::skip_poll_loop` in `core/src/core/cpu/ppc.cpp`, on unless `M3_NO_POLL_SKIP`
is set. It is looked at after every **short backward conditional branch
taken** (at most 9 instructions back, not counting on `CTR`):

1. **Two turns straight.** The same branch taken again, exactly the
   loop's length in cycles later, with no device read between. Anything
   else (an exception, a call out of the loop) starts the count again.
2. **Nothing waiting.** If interrupts are on and the decrementer has just
   passed zero, or the line is up, the exception comes first: no skip.
3. **Pure** (`poll_loop_pure`, worked out once per loop head and kept):
   only loads, moves of constants, arithmetic and logic, rotates,
   compares, `mftb` / `mfdec`, and branches out of the loop; no stores.
   Two passes over the body: the first finds every register it writes,
   the second checks that each of those is written before it is read.
4. **How far.** The jump ends at the first of: the run slice's end (where
   the board raises its interrupts), the decrementer reaching zero (with
   interrupts on), `wake_at` (a device's busy end, set by the board). It
   goes in **whole turns**: `tick(k * n)` for `k` turns of `n`
   instructions, so the cycle count, the time base and `DEC` are exactly
   where `k` real turns would have left them.
5. **An exit by time alone.** A loop that compares the time base against
   a deadline may leave in the middle of the jump. As the body is pure,
   one turn can be tried "as if `k` turns had passed" and everything put
   back (`exits_after`); halving finds the first turn that leaves, and
   the skip stops one turn before it. The loop then leaves by itself, on
   the turn the interpreter would have.

**Rotated loops.** Some loops read a register before the turn writes it
(`cmplw r2,r0; lbz r2,0(r3); beq`: the compare uses the last turn's
load). By the rule above they are not pure. But if such a loop reads no
timer, a turn that leaves every register and `CR` as they were will be
repeated identically until memory changes. So before each skip one turn
is run and undone (`fixed_point`); if nothing changed, the skip goes on
(`POLL_FIXED`). The `strlen` passes the first test but never the second:
its pointer moves.

**The delay loop.** One more loop is handled apart, in the interpreter's
main loop: `addic. rN,rN,-1` then `bne` back, a count-down the boot uses
to wait about 2.5 seconds (`skip_delay_loop`). It is not pure (it is a
counter), but its end is known: run its turns in one step, leaving the last two to set `CR0`
and the carry as they would.

## Try it

In chapter 1b's folder `try`, with the save folder `s` of chapter 3a.

**What the skip is worth.** The interpreter alone, with and without it:

```sh
M3_NO_JIT=1 ../build/cab603_headless --frames 1200 --save s --no-sound | grep -E 'frames in|poll loops'
M3_NO_JIT=1 M3_NO_POLL_SKIP=1 ../build/cab603_headless --frames 1200 --save s --no-sound | grep 'frames in'
```

On our laptop: about 190% of real time with the skip, `poll loops skipped:
78.8% of the CPU's cycles`; 52% without. Both end at `pc 00002b80`.

**Where the time goes without it.**

```sh
M3_NO_JIT=1 M3_NO_POLL_SKIP=1 ../build/cab603_headless --frames 1001 --pc-hist 1000 \
  --save s --no-sound | grep 'PC at'
```

The three addresses `0004ca2c`, `0004ca30`, `0004ca34` share ~75% of the
424 samples. From the project folder, `core/tools/dev/fn.py 4ca2c` shows the loop; `fn.py 2b6c` the
DMA wait; `fn.py 5438` a delay on the time base.

**Every loop's verdict.** `M3_POLL_LOG=1` prints each loop head once, as
it is first judged:

```sh
M3_NO_JIT=1 M3_POLL_LOG=1 ../build/cab603_headless --frames 1000 --save s --no-sound 2>&1 \
  | grep '^poll loop [0-9a-f]' | sed 's/.*: //' | sort | uniq -c
```

In the boot and attract: 77 loops `not pure`, 7 `skipped`, 3 `skipped
when at a fixed point` (`0x4C9A0`, a rotated wait for a RAM flag, and
the `strlen`).

**The check.** The same 1000 frames with the skip on and off must leave
the PC at every slice's end and the whole RAM the same. `M3_PC_FILE` with
`--pc-hist 0` writes every slice's PC and cycle count; each run gets a
fresh copy of the save folder (a run writes its EEPROM back):

```sh
for v in "" 1; do
  rm -rf s_$v; cp -r s s_$v
  env ${v:+M3_NO_POLL_SKIP=1} M3_NO_JIT=1 M3_PC_FILE=pc$v.bin ../build/cab603_headless \
    --frames 1000 --pc-hist 0 --dump-ram ram$v.bin --save s_$v --no-sound > /dev/null
done
cmp pc.bin pc1.bin && cmp ram.bin ram1.bin && echo exact
```

It prints `exact`: 425,095 slice ends, 9.8 s against 35.1 s. The skill
`check-exact` runs the same check to a race, and the recompiler's checks
after it.

## What went wrong

The check above found each of these; none showed in the pictures at
first.

!!! example "The boot 11 frames late"
    The first skip jumped every pure loop to the slice's end. The time
    base delay at `0x5438` waits for a deadline, and leaves in the middle
    of a slice: skipped to the end, it left late every time, and the boot
    reached the attract 11 frames after the interpreter. Hence step 5,
    the exit found by halving.

!!! example "The strlen"
    A string length loop has no store, and an early rule called it
    pure and jumped it: the pointer did not move as it should. Hence the rule
    on registers carried from turn to turn.

!!! example "The interrupt in the same turn"
    When the decrementer passes zero during the very turn before a skip,
    its exception is waiting. The skip went ahead and the exception was
    taken many turns late. It was the last difference found; step 2 now
    looks for it.

!!! example "A check that compared nothing"
    Our scripts turn a switch on with any `M3_NO_*` set, even to an empty
    string. The `check-exact` loop once set `M3_NO_POLL_SKIP=` (empty) for
    both runs, so for a while it compared the skip off against itself,
    and passed. It now leaves the variable unset for the "on" run
    (`env ${v:+M3_NO_POLL_SKIP=1}`). The lesson: make a check fail once on
    purpose, to see that it can.

## Where the detail is

TECHNICAL.md section 7 "Speed: the poll-loop skip" (the loops, the rule,
the switches `M3_POLL_LOG`, `M3_POLL_ONLY`, `M3_SKIP_LOG`, `M3_PC_FILE`)
and section 8 "The poll skip for rotated loops" (the fixed point, the
loops it found in each game, the measures).
