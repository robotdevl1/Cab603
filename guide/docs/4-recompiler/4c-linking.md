# 4c. Linking and the dispatcher

## What you will learn

- How the dispatcher chooses, at each instruction, between translated code
  and the interpreter, and why that keeps interrupts exact.
- How blocks run one after another without returning to the main loop,
  and why that is safe.
- Why the helpers in the generated C are macros, and a few small changes
  that each saved a few percent.
- Two ideas that were exact, and not faster, and so were dropped.

It builds on [4a](4a-blocks-to-mir.md) (the contract) and
[3b](../3-cpu/3b-poll-skip.md) (the poll-loop skip).

## The dispatcher

`Cpu::run(target)` runs the CPU until the cycle count reaches `target`, the
end of a slice. At each instruction:

```mermaid
flowchart TB
  top["next instruction at pc"] --> irq{"interrupts on and<br/>DEC or the line raised?"}
  irq -- yes --> exc["take the exception"] --> top
  irq -- no --> ready{"a block ready at pc,<br/>and the last block<br/>did not stop here?"}
  ready -- no --> interp["interpret one instruction<br/>(count the block start;<br/>ask for it at 8)"] --> top
  ready -- yes --> fits{"its whole length fits<br/>before the slice's end and<br/>before DEC passes zero?"}
  fits -- no --> interp
  fits -- yes --> chain["run it, then the next<br/>ready block, and the next<br/>(the chain, below)"] --> top
```

The **budget** is the reason interrupts stay exact. Translated code cannot
take an interrupt in the middle of a block, so a block runs only if it
cannot reach the point where the interpreter would have taken one. The
budget is the smaller of the cycles left in the slice and, with interrupts
on, the cycles until DEC passes zero. Device interrupts come only from device
accesses, and a block leaves straight after one of those (4a).

When a block stopped early (`k` smaller than its length), the next
instruction is the interpreter's (`forced`): that is the contract's
"instruction k has done nothing".

## Block linking

A profile on a Pixel 3 put 17.6% of the game thread in `Cpu::run` itself,
between blocks that ran 6.3 instructions each. Two ways to cut that:

- **Jump from block to block in the generated code.** MIR has no ordinary
  tail call: its `JCALL` is only for functions with no arguments and no
  result, and our blocks are `u32 f(struct ctx*)`. Nested calls would grow
  the host stack by a frame a block, up to about 400 in a slice. Not done.
- **Stay in the dispatcher** (done). After a block ran to its end, with no
  device access, `Cpu::run` stays in an inner loop: it looks up the next
  PC's entry, and if that block is ready and fits in the budget it runs at
  once.

```c++
for (;;) {
    nctx.tbf = tb_frac + pending;
    nctx.synced = 0u - pending;
    nctx.io = 0;
    uint32_t k = b->fn(&nctx);
    pending = k - nctx.synced;
    if (nctx.io) { head = true; break; }          // left after a device access
    if (k < b->len) { forced = true; break; }     // stopped: the interpreter's turn
    // ... a short branch back: leave, so the poll skip sees each turn ...
    budget -= k;
    NativeEntry* pg2 = ntab[npc >> 16];
    if (!pg2) break;
    b = &pg2[(npc & 0xffff) >> 2];
    if (!b->fn || b->len > budget) break;
}
tick(pending);
```

**Why it is exact.** Nothing the outer loop checks between instructions can
change between two blocks of a chain:

- the MSR (and so whether interrupts are on) changes only by `mtmsr` and
  `rfi`, which are never translated;
- the interrupt line, the stop flag and the page tables change only through
  device accesses, and those end the chain;
- the budget shrinks by `k` after each block, exactly as the distance to the
  slice's end and to DEC's zero do;
- blocks are installed only at a slice's start, and dropped only by the
  interpreter's stores.

**The clock, once a chain.** Before, every block ended with a `tick`, which
on ARM64 meant an integer divide (the time base moves every 4 cycles). Now
`pending` counts the instructions run and not yet ticked. Each block is told
about them through `tbf` and `synced`, so its time-base reads and its device
accesses see the right time, and the clock is moved once when the chain ends.
The generated code did not change, so the kept code stayed valid.

## The helpers as macros

The same profile had about 13% of the game thread in small helpers that
translated blocks called: the code-hit test, 32-bit loads and stores, float
conversions.

MIR does inline functions, but it stops once a function has grown 1.5 times
past 200 instructions, and a block's prologue gets there quickly. So 40% of
blocks kept a call to some helper. Each call costs time, and on top of that
its address is baked into the code, which is why those blocks had to call
through a table (4b).

The fix: the helpers became **`#define`s** in the prelude, expanded by
c2mir's preprocessor, so nothing is left to MIR's inliner:

```c
#define bs32(v) __builtin_bswap32((u32)(v))
#define ld32(p) bs32(*(u32*)(p))
#define st32(p, v) ({ u32 h_s = bs32(v); *(u32*)(p) = h_s; })
```

An argument used more than once goes through a local of a GNU statement
expression (`({ ... })`), with an `h_` name no block uses, so it is
evaluated once. Type puns go through compound literals of unions. On the
laptop the race ran 12% faster; on the phone, no faster (chapter 4d says
why).

## The code-hit test with two lookups

Every translated store checks the bitmap of lines holding translated code
(4a). `codehit` looks at the first line, the last and the middle, because
`stmw` can store up to 128 bytes, three lines. For any store of 64 bytes or
less the middle is the first, so `codehit2` drops that lookup and is used
for all ordinary stores. On the phone 2.9% faster, on the laptop 2.5%.

## Poll loops inside a chain

A block that ends in a short branch back may be a poll loop, a loop that
waits for something. The poll-loop skip (3b) must see each turn of it, so
the chain leaves there. Two changes made this cheaper:

- **Rotated loops.** A loop that reads a register before the turn writes it
  was called "not pure" and never skipped. The busiest loop in the race
  is like this: it waits on a RAM flag, 39 million turns in a 6000-frame
  race. Such a loop (with no timer reads) is now tried once from its head,
  and the skip goes ahead only if the registers come back unchanged
  (`POLL_FIXED`). From then on every turn is the same until memory changes.
- **Loops it can never skip** (a CTR loop, a loop with a call, a timer read)
  have their block's `last_bc` cleared after the first look, so later turns
  run linked instead of leaving the chain each time.

Laptop: 12% faster, linked block entries 52% to 69%.

## Try it

The `recompiler:` line of any headless run (4a's "Try it") tells you how
the chain does:

```text
calls 303511071 (5.9 instructions each), linked 209528350 (69.0%)
```

`calls` counts translated functions entered, `linked` those entered straight
after another without going back to the outer loop. To see which loops the
skip takes and which it refuses:

```sh
M3_POLL_LOG=1 build/cab603_headless --frames 600 --out out/p --save out/s --no-sound 2>&1 | grep 'poll loop' | head
```

Each loop found prints once, with its verdict (`skipped`, `skipped when at
a fixed point`, `not pure`). In the first 600 frames (the boot and the
attract) we saw 90 loops: 7 skipped, 3 skipped at a fixed point, 80 not
pure, and 71.6% of the CPU's cycles skipped.

## What we tried, and why it went

!!! note "Regions: one function for many blocks"
    One C function for every block reachable from an entry through direct
    branches, with a `switch` on the entry. Exact, but the race went only
    from 383% to 394% of real time: calls, returns and device accesses
    still end most of the code after 7.8 instructions (5.5 for blocks),
    and MIR took 2.3 times longer per instruction on the bigger functions.
    Not kept.

!!! note "Blocks that run on past a branch not taken"
    A block went on past a conditional branch when it was not taken. Exact
    everywhere, 16% fewer calls, and 4% *slower* on the laptop: a loop's
    block now carried the code after the loop, so every turn loaded and
    stored more registers. With forward branches only: 12% fewer calls,
    the same time, and a kept file 60% bigger. The lesson (4d): the cost is
    arriving at a block, not the number of calls. Not kept.

## Where the detail is

TECHNICAL.md section 8: "Block linking", "The helpers as macros", "The
code-hit test with two lookups", "The poll skip for rotated loops", "Blocks
that run on past a bc not taken"; section 7 for the poll-loop skip itself.
