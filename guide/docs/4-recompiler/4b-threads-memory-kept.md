# 4b. Threads, memory, the kept code

## What you will learn

- How the compiling is kept off the game thread: worker threads, batches,
  and why the game never waits for them.
- How a JIT can quietly eat all of a machine's memory, and how we found it.
- How compiled machine code is kept on disk between starts, and what makes
  code safe to move to another address.

It builds on [4a](4a-blocks-to-mir.md) (blocks, the C, MIR).

## The worker threads

The game thread must keep the arcade's pace; compiling can wait. So
compiling happens on other threads, and the game thread goes on
interpreting a block until its translation is ready.

```mermaid
sequenceDiagram
  participant G as game thread
  participant Q as queue
  participant W as worker (jit N)
  G->>Q: note(pc): a hot block
  Note over G: keeps interpreting it
  W->>Q: take a batch (up to 400)
  W->>W: one C module: the prelude + every block
  W->>W: c2mir, MIR's generator (-O2)
  W-->>G: function pointers
  G->>G: poll(), at the next slice:<br/>install if the words still match
```

- **How many workers**: one on a machine with fewer than 8 hardware
  threads, else half of them less one, at most 4 (`M3_JIT_THREADS`). On our
  4-thread laptop two workers compiled faster but took the cores from the
  game: the boot ran at 50% of real time with two, 79% with one.
- **Lower priority**: the workers are niced to 10 on Linux and set below
  normal on Windows. Compiling may wait; the game may not.
- **Batches**: a worker takes up to 400 requests at once and compiles them
  as one C module, so the prelude is parsed once a batch, not once a block.
- **Optimisation level 2** (`M3_JIT_OPT`): measured with everything compiled
  first, -O2 ran the race at 383% of real time, -O1 at 348%, -O0 at 277%,
  while -O1 compiled only 15% faster.

## The block list: compiled ahead at the next start

Every block made is noted, in the order first asked for, in
`cache/<set>/blocks.bin` (the PowerPC words only), written at exit. At the
next start the workers compile the whole list ahead, in the background.
Each block goes in as soon as it is compiled if its words are in memory;
otherwise it is **parked** until the game asks for it. A block the game asks
for while it is still in the queue moves to the front.

That file is made from the player's ROM, so it stays on their machine with
the rest of `cache/`.

## Memory: one MIR context per batch

The first long play test on the 780M PC ended with the machine out of
memory: 20 GB used of 24 after 16 minutes, the picture down to 5 frames a
second as the GPU (which shares system memory) waited.

How it was found:

1. `cab603_headless` showed the same climb without a window, 0.7 MB a
   frame in a plain race.
2. A small `malloc` shim, loaded with `LD_PRELOAD`, printed a backtrace
   for every large allocation. They were in MIR (`reg_alloc`, `MIR_link`,
   `c2mir_compile`), on the `jit N` threads.

The cause: each worker kept one MIR context for its life and compiled
every batch into it as a new module. MIR keeps each module's items, its
IR and c2mir's leftovers until the context is finished: about 340 KB a
block, 3.7 GB for 10,800 blocks.

The fix: **a context per batch**, finished as soon as the batch's code is
made. Two things must outlive it, and both took some finding:

- **The machine code.** The context is given our own code allocator
  (`kept_code` in `jit.cpp`: `mmap` / `VirtualAlloc` for memory, `mprotect`
  / `VirtualProtect` to make it executable, and an "unmap" that does
  nothing). MIR is built with `MIR_CODE_RESERVE_SIZE=0` so that a context
  does not reserve 128 MB of address space.
- **Some data items.** See the case box below.

`cab603_headless --mem-every N` prints a memory line every N frames (the
process's size, malloc's heap, its free space, the recompiler's code), and
`core/tools/dev/mem_matrix.sh` runs 30,000-frame sessions of every kind. After
the fix the heap is flat in all of them. What still grows is the
recompiler's code itself, and it stops when the block list is done (about
40,000 blocks, 50 MB). A worker also calls `malloc_trim(0)` when its queue
empties, which hands glibc's freed arena memory back (Scud: 791 to 599 MB).

## The kept code: machine code on disk

With the block list alone, every start compiled it all again: about 41 s of
three threads on the laptop, about 50 s on a Pixel 3, which heated the
phone into its clock cap before the first race. Keeping MIR's IR would have
saved only about a quarter of that. So the **machine code** is kept:
`cache/<set>/code-<os>-<arch>.bin` (`linux-x86_64`, `win-x86_64`,
`android-arm64`).

Machine code can be copied to another address only if it holds no absolute
address of anything outside itself. From MIR's source we found where MIR
puts such addresses:

- references to items: imports, data items (c2mir's float constants), calls
  to functions it did not inline;
- switch tables.

Everything else is relative: x86-64 reads its constants from a pool after
the function, relative to the instruction pointer, and ARM64 relative to
the PC.

So the generated C was made **reference-free**:

- the two functions it calls (`sqrt`, and float-to-integer conversion) are
  called through pointers in the context (`NativeCtx::sqrt_fn`,
  `fctiw_fn`), not as imports;
- the four float constants it needs are read from `NativeCtx::k`, not
  written as literals;
- the helpers are macros, so nothing is left as a call (chapter 4c).

Then a check, `not_movable`, runs on every function MIR makes: no
reference operand except a call's prototype, no switch, no indirect jump.
`M3_CODE_CACHE_LOG=1` prints, per batch, how many functions are movable and
why the others are not. Today every block is.

**The file** holds a header (magic, version, a key, the system, MIR's
version and patches, the optimisation level), the code's memory pages, and
per block: its address, its words, where its code is, and a hash of its C.
At load, each block's C is made again and its hash compared, so a change to
the emitter drops only the blocks it changes. A wrong key or a short file
is ignored, and the code is compiled as before. One `mmap` takes all the
code, made executable once, with the 4 KB alignment ARM64's `ADRP` needs.

**Across a power on** (`Jit::power_on`): the installed blocks go back to the
parked list with their code, and each is put in again as soon as the game
reaches it with the same words. Before this, a power on compiled the whole
list again.

## Try it

```sh
mkdir -p out/s5
M3_JIT_TIMES=1 build/cab603_headless --frames 60 --out out/t --save out/s5 --no-sound 2>&1 | grep 'kept code'
ls -l cache/dayto2pe/
```

On our laptop: `kept code: 29289 blocks, 41.0 MB, 0 changed, 1.24 s`
(twice with a new save folder: once for the short run that makes its
EEPROM a single-cabinet one, once for the game), and the folder holds `blocks.bin` (about 1 MB) and `code-linux-x86_64.bin`
(about 45 MB). Then a short run with nothing kept, to watch the batches:

```sh
M3_NO_CODE_CACHE=1 M3_NO_JIT_CACHE=1 M3_JIT_TIMES=1 M3_CODE_CACHE_LOG=1 \
  build/cab603_headless --frames 300 --out out/t --save out/s6 --no-sound 2>&1 | grep -E '^batch|code cache' | head
```

```text
code cache: batch of 9: movable 9
batch 9 blocks, 10173 bytes of C: c2mir 4.9 ms, link+gen 3.8 ms
```

Memory over a long run: `--mem-every 1000` on any headless run.

## What went wrong

!!! example "A float constant read after it was freed"
    With a context per batch, the block check failed 40 to 80 blocks a
    run, differently each time: conversions to integer gave 0x7fffffff or
    0x80000000. Freeing nothing passed; never finishing the contexts
    passed; finishing only MIR's generator and c2mir passed;
    `MIR_finish` failed, even 4 batches later. AddressSanitizer stayed
    quiet, because the bad reads were in generated code. The failing
    block's C held only two double constants. c2mir turns a float constant
    compared from memory into a data item, and MIR's x86-64 code reads
    it **in place, inside the item's own record**, not at the item's
    address. Our allocator now keeps those records (`keep_data`, a few
    bytes a batch). A use-after-free that depends on heap reuse shows up
    only sometimes, which is why the check is run several times after any
    change to `Jit::work`.

!!! example "The first start got slower"
    Making the helpers macros (4c) made each block's code bigger, so the
    first start with nothing kept went from 90 to 149 s on the laptop
    (later 160 s), and the kept file from 52 to 70 MB. Loading it stayed
    at about a second, and a player compiles the whole list only once.

## Where the detail is

TECHNICAL.md section 8: "The recompiler's memory", "The leftover memory
growth: the cache compiled ahead", "The kept code: compiled blocks loaded
at start"; section 17: "Full speed, stage 1b".
