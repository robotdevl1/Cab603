# 4a. Blocks to C to MIR

## What you will learn

- Why an interpreter alone is not enough, and what a recompiler adds.
- How Cab603 turns a run of the game's PowerPC instructions into a C
  function, and compiles that C **on the player's machine** with MIR.
- The contract between translated code and the interpreter that keeps the
  two exactly equal, and the three ways we check it.

It builds on part 3: the interpreter ([3a](../3-cpu/3a-interpreter.md))
and the poll-loop skip ([3b](../3-cpu/3b-poll-skip.md)). The next chapters
take the recompiler further: its threads, memory and kept code
([4b](4b-threads-memory-kept.md)), how blocks run one after another
([4c](4c-linking.md)), and our patches to MIR for ARM64
([4d](4d-mir-patches-arm64.md)).

## How the game's code behaves

The Model 3's CPU is a PowerPC 603 (IBM's 603R) at 166 MHz. The interpreter decodes
and runs each instruction in turn: on our laptop that runs the board at
about twice the arcade's speed, enough for the PC but not for a phone,
and with no time to spare for the picture.

A recompiler translates the game's code into the host's machine code once,
then runs that. Before writing one we measured what the game's code does,
because a recompiler is easiest when code stays where it is:

- `M3_CODE_MAP=FILE` makes `cab603_headless` note every instruction word
  it runs. In a 3000-frame race the game ran about 65,000 distinct words,
  all in work RAM, plus a few lines of the boot ROM.
- **No word that ran was ever changed afterwards.** The program is copied
  to RAM at boot and then left alone, and only the CPU writes work RAM
  (the board's DMA goes to the 3D hardware).

So translated code can be kept as long as its words stay the same, and a
cheap check on stores is enough to notice the rare case where they do not.

## The design

```mermaid
flowchart TB
  interp["the interpreter runs<br/>an instruction"] --> head{"starts a block?<br/>(after a branch, an<br/>exception, a stop)"}
  head -- "8th time" --> note["Jit::note: read the block<br/>(to its first branch,<br/>64 instructions at most)"]
  note --> queue["the queue"]
  queue --> worker["a worker thread:<br/>emit C, c2mir, MIR's generator"]
  worker --> poll["Jit::poll, at the next slice:<br/>install if the words<br/>in memory still match"]
  poll --> entry["ntab: a function<br/>per block start"]
  entry --> dispatch["Cpu::run calls it<br/>instead of interpreting"]
```

- **A basic block** is the run of instructions from an entry to its
  first branch (included), or to the first instruction we do not translate;
  at most 64, inside one 64 KB page. `Jit::note` reads it from memory.
- **Hot blocks only.** The interpreter counts how often each block start is
  reached; at 8 (`M3_JIT_HOT`) the block is asked for. Most code runs only
  at boot or in a menu and is never worth compiling.
- **C as the intermediate language.** `ppc_emit.cpp` writes each block as a
  C function `u32 f(struct ctx*)`. C is easy to write, easy to read when
  something goes wrong (`M3_JIT_DUMP=FILE` saves every batch), and
  compilers turn it into good code.
- **MIR** (Vladimir Makarov's small JIT, fetched by the build) compiles that C
  at run time: `c2mir` turns it into MIR's own code, and MIR's generator
  makes x86-64 or ARM64 machine code. It is small and fast enough to run on
  a phone: about 1.1 ms a block on our laptop.
- **Installed between slices.** The game thread runs the board in slices
  (a scan line's worth of instructions). At the start of each,
  `Jit::poll` installs what the workers finished, if the words in memory
  are still the ones translated.

## A block in C

Here is a block we wrote by hand for this page (it is not from any game):
load a word, add one, store it back, return.

```text
lwz  r4,0(r3)
addi r4,r4,1
stw  r4,0(r3)
blr
```

This is what `emit_block` makes of it (run through our emitter; the
comments it writes, the address and word of each instruction, are shown
here as the instruction):

```c
u32 b_1000(struct ctx* c) {
  u8* st = c->st; u8** rp = c->rp; u8** wp = c->wp; const u8* cb = c->cb; u32 tbf = c->tbf;
  u32 n, npc; double fl = 0;
  u32 r3 = S32(O_R + 12);
  u32 r4 = S32(O_R + 16);
  u32 lr = S32(O_LR);
  (void)rp; (void)wp; (void)cb; (void)tbf; (void)fl;
  /* lwz r4,0(r3) */
  { u32 ea = r3 + 0x00000000u; u8* p = rp[ea >> 16];
    if (!p || (ea & 0xffffu) > 65532u) { if (!c->rd) { n = 0; npc = 0x00001000u; goto out; }
      r4 = (u32)c->rd(c, ea, 4u, 0u, 0x00001000u); { c->io = 1; n = 1; npc = 0x00001004u; goto out; } }
    r4 = ld32(p + (ea & 0xffffu)); }
  /* addi r4,r4,1 */
  r4 = r4 + 0x00000001u;
  /* stw r4,0(r3) */
  { u32 ea = r3 + 0x00000000u; u8* p = wp[ea >> 16];
    if (codehit2(cb, ea, 4)) { n = 2; npc = 0x00001008u; goto out; }
    if (!p || (ea & 0xffffu) > 65532u) { if (!c->wr) { n = 2; npc = 0x00001008u; goto out; }
      c->wr(c, ea, (u64)(r4), 4u, 2u, 0x00001008u);  { c->io = 1; n = 3; npc = 0x0000100cu; goto out; } }
    st32(p + (ea & 0xffffu), r4);  }
  /* blr */
  { u32 t = lr & ~3u;
    npc = t; }
  n = 4;
out:
  S32(O_R + 16) = r4;
  S32(O_PC) = npc;
  return n;
}
```

What to notice:

- **Registers are C locals.** Only the registers the block uses are loaded
  from the CPU state at the start (`S32(O_R + 12)` is r3), and only the ones
  it writes are stored back, once, at `out:`. MIR keeps the locals in host
  registers.
- **Memory goes through page tables.** `rp` and `wp` hold a host pointer
  per 64 KB page of the game's address space, for RAM and ROM. `ld32` and
  `st32` swap the bytes: the game is big-endian, the hosts are not.
- **Anything else is a device**: no page, or an access across a page's end.
  The block calls `c->rd` / `c->wr`, which first move the CPU's clock to
  this instruction (devices read the cycle count) and set the PC as the
  interpreter would have it. Then the block **leaves right after** (`c->io
  = 1`), so an interrupt the device raised is taken at the next instruction,
  exactly where the interpreter would take it.
- **Stores into translated code** are caught by `codehit2`: a bitmap with
  one bit per 64-byte line of RAM that holds translated code. A hit stops
  the block *before* the store, and the interpreter does it and drops the
  blocks over that line.
- **The return value `n`** is how many instructions ran.

The helpers (`ld32`, `st32`, `codehit2`, the byte swaps) are macros in a
**prelude** written once per batch of blocks, with the `struct ctx` layout
and the CPU state's field offsets (`O_R`, `O_LR`, ...). Why macros rather
than functions is a story of its own (chapter 4c).

## The contract that keeps it exact

Translated code must leave the machine in exactly the state the
interpreter would have, instruction for instruction, or races drift apart
and bugs become impossible to find. `ppc_emit.h` states the contract:

1. The function runs instructions 0 to k-1 and returns k.
2. If it stops early (k smaller than the block's length), instruction k
   **has done nothing**, the PC points at it, and the interpreter runs it.
   That covers a store into translated code, a float instruction with the
   FPU switched off, and a trap.
3. The time base and the decrementer (DEC, the CPU's timer) are not moved
   inside the block; the caller ticks k instructions after it. A read of
   them inside the block adds the instructions run so far.
4. The caller runs a block only if all of it fits before the slice's end
   and before DEC can reach zero with interrupts on. So an interrupt is
   taken at the same instruction as in the interpreter.

Some instructions are never translated, because they change what the
dispatcher depends on or are rare: `sc`, `rfi`, `mtmsr`, writes to DEC,
the time base and the BATs, `lwarx`/`stwcx.`, the string instructions,
`mtsr`, and the one delay loop the interpreter already skips (3b). A block
ends before them.

Each translated instruction does what the interpreter's does, written
again in C. Floating point is where this gets hard: the whole build uses
`-ffp-contract=off`, so the C compiler never fuses `a * b + c` in the
interpreter where MIR does not (or the other way round).

## How it is checked

Three checks, from small to large:

- **The fuzz test** (`core603_tests`, no game needed): random PowerPC
  programs run through the interpreter and through translated code from the
  same state, then compared. It runs in CI on every push.
- **The block check**, `M3_JIT_CHECK=1`: each block's first two runs are
  compared with the interpreter from the same state: all registers, all of
  RAM, every other writable page. Slow, and thorough.
- **The whole run**: a scripted race once with the recompiler and once
  without (`M3_NO_JIT=1`). The PC and cycle count at the end of every slice
  are written to a file (`M3_PC_FILE`), and RAM is dumped at the end. Both
  must be equal byte for byte. This works only because our board repeats
  itself exactly, frame for frame, from the same inputs.

## Try it

You need the game (chapter 1b). First the speed, the same race without and
with the recompiler:

```sh
P='1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-3600:gas'
M3_NO_JIT=1 build/cab603_headless --frames 3600 --out out/int --save out/s1 --no-sound --press $P
build/cab603_headless --frames 3600 --out out/jit --save out/s2 --no-sound --press $P
```

On our laptop: interpreter `3600 frames in 30.4 s (206% of real time)`;
recompiler, with the compiled code kept from an earlier run, `9.6 s (655%
of real time)`. The recompiled run also prints a line like:

```text
recompiler: 99.5% of the instructions run translated; ... calls 303511071
(5.9 instructions each), linked 209528350 (69.0%); device accesses translated 82163242; ...
```

The blocks average about 6 instructions: the game's code is many small
functions and loops.

The block check (a fresh folder, nothing kept, 600 frames):

```sh
M3_JIT_CHECK=1 M3_NO_JIT_CACHE=1 build/cab603_headless --frames 600 --out out/chk --save out/s3 --no-sound
```

It ends its `recompiler:` line with `checked 6686, failed 0`.

The whole-run comparison:

```sh
M3_PC_FILE=out/a.pc build/cab603_headless --frames 3600 --out out/a --save out/a \
  --no-sound --press $P --pc-hist 0 --dump-ram out/a.ram
M3_NO_JIT=1 M3_PC_FILE=out/b.pc build/cab603_headless --frames 3600 --out out/b --save out/b \
  --no-sound --press $P --pc-hist 0 --dump-ram out/b.ram
cmp out/a.pc out/b.pc && cmp out/a.ram out/b.ram && echo SAME
```

It prints `SAME`. (`core/tools/dev/jit_exact.sh` does the same from a fixed
save made by MAME.) To see the C, add `M3_JIT_DUMP=out/c.txt` and
`M3_NO_JIT_CACHE=1 M3_NO_CODE_CACHE=1` to a short run: it holds the
translated game code, so it stays on your machine.

## What went wrong

!!! example "C's strict aliasing, in a compiler for a machine without types"
    A block that stored a 64-bit float to the stack and then loaded 32
    bits of it back read the *old* word, but only when both helpers were
    inlined into one function. c2mir gives each memory access an alias
    class by its C type, and MIR may reorder two accesses whose classes
    differ, as C's strict aliasing rule allows. The game's memory has no
    types. The fix is in `Jit::work`: after c2mir, every memory operand of
    the batch gets alias class 0 ("may alias anything") before MIR links
    it. The block check found it, in Power Edition's road lookup (a car's
    position to a cell of the road's grid), which converts a float to an
    integer, stores it to the stack and reads the low word back, twice. To look at it with your own ROMs:

    ```
    core/tools/dev/fn.py 0x34bdc --no-callers
    ```

!!! example "Blocks compiled from an old rule"
    The block list is saved (chapter 4b) and compiled again at the next
    start. When we tried a different rule for where blocks end, an old
    list made under the earlier rule compiled to code that ran on past a
    branch the new emitter treats as an end, and the whole-run check
    failed. A change to how blocks are formed must now change the list
    file's magic number, so old lists are not used.

## Where the detail is

TECHNICAL.md section 8, "The recompiler": the design, the checks, the
speeds, the debug switches, and "Regions, tried and not adopted" (one
function for many blocks: exact, but not faster).
