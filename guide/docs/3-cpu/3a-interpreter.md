# 3a. The PowerPC 603 interpreter

## What you will learn

- What a PowerPC 603 holds (its registers) and how its instructions are
  laid out, enough to read our interpreter.
- How the game's loads and stores reach RAM, ROM and the devices, with no
  address translation at all.
- How the board's time is kept: one instruction, one cycle; the time base
  and the decrementer counting from it.
- How an interrupt or an exception is taken, and how the game returns.

It builds on [2a](../2-board/2a-board-map.md) (the memory map and the
devices) and [2b](../2-board/2b-boot.md) (the boot, which is the
interpreter's first test). The next chapter, [3b](3b-poll-skip.md), makes it
fast where the game waits; part 4 translates its work into machine code.

## How the CPU behaves

The Model 3's CPU is a **PowerPC 603**: in Step 2.1 IBM's 603R at 166 MHz,
a variant of the 603e (Scud Race Plus's Step 1.5 has a 603e at 100 MHz).
For a reader who knows C++ it is a simple machine:

- **Registers.** 32 integer registers `r0`-`r31` (32 bits) and 32 float
  registers `f0`-`f31` (doubles). Beside them: the **condition register**
  `CR` (eight 4-bit fields, each "less, greater, equal, summary overflow",
  set by compares and by instructions with a dot, like `addic.`), the
  **link register** `LR` (the return address of a call), the **count
  register** `CTR` (loop counts, indirect jumps), `XER` (carry and
  overflow), the **machine state register** `MSR` (are interrupts on? is
  the FPU on? where are the vectors?) and some hundred **special purpose
  registers** (SPRs) read and written by number with `mfspr` / `mtspr`.
- **Instructions** are all 32 bits. The top 6 bits are the **primary
  opcode**: `14` is `addi`, `32` is `lwz`, `18` is `b`, `16` is `bc` (the
  conditional branch). Four primary opcodes (19, 31, 59, 63) hold whole
  families picked by a second field: 31 is most integer register to
  register work, 63 and 59 the double and single float operations. The
  other fields name registers (5 bits each) or carry a 16-bit constant.
- **Big-endian.** The word at the lowest address holds the most
  significant byte. Our hosts (x86-64, ARM64) are little-endian, so every
  load and store of more than a byte is swapped.
- **The memory unit**: the 603 can translate addresses through BAT
  registers and page tables. Model 3 games set the BATs to map every
  address to itself (seen in the traces), so the address the program uses
  is the address on the bus.
- **Time.** A **time base** `TB` (64 bits) counts up at a quarter of the
  bus clock (66 MHz / 4 = 16.5 MHz). The **decrementer** `DEC` (32 bits)
  counts down at the same rate; when it passes zero, a decrementer
  interrupt waits. The game uses `DEC` to pace itself and `TB` to time
  things out (chapter 3b).
- **Exceptions** (interrupts included): the CPU saves the address to
  return to in `SRR0` and the old `MSR` in `SRR1`, turns interrupts off and
  jumps to a fixed **vector**. The handler ends with `rfi`, which puts both
  back.

| Vector | What |
|---|---|
| `0x100` | system reset: the first instruction after power on |
| `0x500` | the external interrupt line (the board's interrupt controller) |
| `0x700` | program: an unknown instruction, a trap (`tw`) |
| `0x800` | the FPU used while `MSR[FP]` is off |
| `0x900` | the decrementer passed zero |
| `0xC00` | a system call (`sc`) |

A vector is an offset: with `MSR[IP]` set (as at power on) the base is
`0xFFF00000`, the boot ROM; the boot clears it and the vectors are in RAM
from address 0.

```mermaid
flowchart TD
  top["next instruction"] --> irq{"MSR[EE] on and<br/>DEC passed zero<br/>or the line up?"}
  irq -- yes --> exc["SRR0, SRR1 saved;<br/>interrupts off;<br/>PC = vector"]
  exc --> fetch
  irq -- no --> fetch["fetch the word at PC<br/>(big-endian)"]
  fetch --> step["decode the opcode;<br/>do it (registers,<br/>memory, PC)"]
  step --> tick["one cycle;<br/>every 10th: TB + 1,<br/>DEC - 1"]
  tick --> top
```

## How we found it out

- **From the books, not from another emulator's code.** The PowerPC
  architecture books (the instructions and their exact flags) and IBM's
  603e user's manual (the SPRs, the time base, the exceptions) are the
  source; the clean room (chapter 0a) keeps us from copying anyone's CPU
  core.
- **MAME for the details the books leave to the board.** The processor
  version register's value (the boot shows it on the system screen:
  "MPU VER.0007 REV.1202"), the time base's rate against the CPU clock
  (MAME's divisor comes out the same as ours), and what to do when the
  boot ROM writes the read-only time base (MAME ignores it; so do we).
- **The boot ROM as the first test.** It runs a few hundred million
  instructions before the game starts, tests the CPU's speed against the
  clock (chapter 2b), and reaches the attract only if nearly everything is
  right. An instruction we had not written yet is reported once, with its
  address, and raises the program exception as the 603 would; the
  summary's "unknown reads 0, writes 0" says the same of the devices.
- **Later, the recompiler as a second opinion.** Every block of
  translated code is checked against the interpreter from the same state
  (chapter 4a): two independent writings of each instruction. When they
  disagree, the books decide which is wrong.

## Our code

All of it is in `core/src/core/cpu/ppc.h` and `core/src/core/cpu/ppc.cpp`, about 1,300 lines.

- **`State`** holds the registers as plain fields: `r[32]`, `f[32]`, `pc`,
  `lr`, `ctr`, `cr`, `msr`, the SPRs. `XER` is kept split into its carry,
  overflow and summary bits, as they are set much more often than read
  whole. The recompiler's code reads and writes the same struct (chapter
  4a).
- **`Bus`** is the memory as the CPU sees it: a table of 64 KB pages. A
  page of RAM or ROM points straight at the host memory holding its
  big-endian bytes; a load is an index, a `memcpy` and a byte swap. A page
  with no pointer goes to the board's handlers (`io_r32`, `io_w32`, ...;
  `core/src/core/board/model3.cpp`), which decode the device's address (chapter 2a).
  There is no address translation: the BATs and segment registers are
  stored when written and never consulted.
- **`Cpu::run(target)`** runs until the cycle count reaches `target`. The
  board calls it once per video line (424 lines a frame, 6806
  instructions each at 166 MHz) and raises its interrupts between calls.
  Each turn: take a waiting exception, fetch, `step(op)`, one cycle.
- **`step(op)`** is one `switch` on the primary opcode; `op19`, `op31`,
  `op59` and `op63` switch again on the extended one. Float operations run
  on the host's doubles; the single precision ones round the result
  through a `float`.
- **Time** is counted, not measured: one instruction is one cycle
  (`cycles`), and the time base moves every `tb_divider` instructions
  (10 here). It is the same on every machine, which is why our runs repeat
  frame for frame and MAME's do not (chapter 2c). The real 603 takes more
  than a cycle for some instructions (a divide, a cache miss), so more of
  the game's work fits in a frame on our board than on the cabinet; the
  game waits for each frame anyway (chapter 3b), so it does not show.

```cpp
void Cpu::tick(uint32_t n) {
    cycles += n;
    tb_frac += n;
    if (tb_frac < tb_divider) return;
    uint32_t t = tb_frac / tb_divider;
    tb_frac -= t * tb_divider;
    s.tb += t;
    uint32_t old = s.dec;
    s.dec = old - t;
    if (t > old) dec_pending = true; // passed 0 -> -1: bit 0 set
}
```

- **Exceptions** are one small function: save `SRR0` and `SRR1`, keep only
  `MSR[IP]` and `MSR[ME]`, jump to the vector under the base `MSR[IP]`
  picks. `rfi` copies them back. The interrupt line is a level: the board
  sets `irq_line` from its own controller (enable mask and pending bits),
  and the CPU takes it at the next instruction with `MSR[EE]` on.
- **Speed work** kept small: the fetch goes through the last page used
  (checked against the page table every time: a device write may change
  it), `tick(1)` is written out inline in the loop, the debug hooks are
  looked at once per call. Even so each instruction costs ~12 ns on our
  laptop, most of it decoding and dispatching: the reason for part 4.
- **Stores and translated code**: every store checks whether it hit a
  64-byte line holding translated code and, if so, tells the recompiler,
  which drops those blocks (chapter 4a).

## Try it

In chapter 1b's folder (`try`, where the import made `data`), with a
save folder `s` (a new one will do: the board sets it to SINGLE, chapter
2b).

**The first decrementer interrupt.** `--break ADDR` stops when the CPU is
about to run that address (and turns translated code off):

```sh
../build/cab603_headless --frames 300 --break 900 --save s --no-sound
```

It prints `break at 00000900 after 191295607 instructions`, the registers,
and `stopped in frame 66`: the boot's first decrementer interrupt, at the
vector in low memory (the boot ROM has cleared `MSR[IP]` by then). The
`msr` printed is `00001000`: only `MSR[ME]` is left, as the exception
left it; interrupts are off until the handler's `rfi`. The run's first
line says `CPU 166 MHz, 6806 instructions per line`.

**The interpreter alone.** `M3_NO_JIT=1` turns the recompiler off. 1200
frames (the boot and the attract), with and without:

```sh
../build/cab603_headless --frames 1200 --save s --no-sound | grep 'frames in'
M3_NO_JIT=1 ../build/cab603_headless --frames 1200 --save s --no-sound | grep 'frames in'
```

On our laptop: about 360% of real time with translated code (the
first run in a new folder compiles it as it goes: about 300%; chapter
4b), about 190% with the interpreter alone; both end with the same `pc 00002b80` and the same
counts of 3D frames and DMA runs (1924, 28349): the same board, only
faster. Add `M3_NO_POLL_SKIP=1` for the interpreter with no help at all
(52%; chapter 3b).

**Where it waits.** The loop the game spends most of its time in, from
the project folder (`fn.py` reads the project's own `data`, chapter 1c):

```sh
core/tools/dev/fn.py 4ca2c
```

Three instructions read `DEC`, compare with zero and branch back while it
is negative: the game waits for the decrementer handler to load it again.
Chapter 3b starts there.

## What went wrong

!!! example "The read-only time base written"
    The boot ROM writes 0 to SPR 268, the time base's read-only number
    (it is written through 284 and 285). Our `mtspr` reports any SPR it
    does not know, once, with its address: bringing up Step 2.1, the
    boot's first run showed this one. The books
    give the write no meaning; MAME ignores it and the boot does not
    depend on it, so we ignore it too, without a log.

!!! example "Two NaNs, two answers"
    A float multiply-add with a NaN among its inputs gives a NaN, but
    which one? The PowerPC takes the first NaN of A, B, C; the host takes
    whichever its compiler put first. On the phone, the block check
    (chapter 4a) caught a block of Scud's where the interpreter and
    translated code left NaNs of opposite signs. The
    interpreter now makes the PowerPC's choice itself (`nan_of`), and
    translated code calls the same function: chapter 4d tells the hunt.

## Where the detail is

TECHNICAL.md section 2 "The PowerPC interpreter" (this chapter's notes),
2a (CPU speed, the version, the SPR 268 writes) and 7 (the delay and poll
loops); `core/src/core/cpu/ppc.h` is commented field by field.
