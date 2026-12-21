# 4d. MIR patches and ARM64

## What you will learn

- How to find where time goes in generated code on a phone, where the
  usual tools do not know the code exists.
- Our four patches to MIR: two make ARM64 code smaller and faster, two fix
  bugs that crashed it.
- Why the PowerPC's NaNs had to be made by hand, and how a NaN's sign
  showed it.

It builds on [4a](4a-blocks-to-mir.md) to [4c](4c-linking.md). Part 14
covers the rest of the Android port.

## Seeing into generated code

A profiler sees samples in the recompiler's code as addresses in an
anonymous memory map, with no names. `core/tools/dev/kept_profile.py` maps
them back: it reads `simpleperf` samples from the phone and the kept-code
file (4b), which says where each block's code is, and so gives each sample
its block and its offset in that block. Disassembling one block's code then
shows which instructions the samples fall on.

On a Pixel 3, in a race, 54% of all samples were in translated code. Of
those, at first:

- 18.7% were `mov` instructions that only built a constant for the next
  instruction;
- 13.6% were byte swaps, 11 instructions each;
- the rest went on arriving at blocks, saving registers, the code-hit test.

Both of the first two are things MIR's ARM64 back end did not know how to
do.

## The patches

MIR is fetched by CMake at a pinned version. Our patches are in
`core/src/core/recomp/mir-patches/`, listed in order in `MIR_PATCHES`, and applied
with `git apply` (skipped when already applied). Each patch's name goes
into the kept code's key, so code made by an older MIR is never loaded.

| Patch | What it does | Effect |
|---|---|---|
| `aarch64-logical-imm` | `and` / `orr` / `eor` with an immediate | Pixel 3 race 5.4% faster, kept code 7% smaller |
| `bswap-insn` | a byte-swap instruction in MIR, and builtins for it in c2mir | Pixel 3 11.4% faster; laptop about 2% |
| `aarch64-x18-android` | x18 kept out of the allocator on Android | no crash from Android's shadow call stack |
| `aarch64-leaf-lr` | a leaf function that uses x30 saves it | the Scud crash (below) |

### Logical immediates

ARM64's `and`, `orr` and `eor` can take a **bitmask immediate**: a value
made of one run of ones, rotated, repeated across 2, 4, 8, 16, 32 or 64
bits. MIR only had the three-register forms, so every mask was first
loaded with `mov` (or `mov` + `movk`). The patch adds the immediate forms
and a function, `logical_const_p`, that decides whether a value can be
encoded and returns its three fields (`N`, `immr`, `imms`). MIR's passes
already keep a constant in an instruction when the back end has a pattern
for it, so nothing else had to change.

Checked off line before it went near the game: we wrote our own decoder
from ARM's rule, decoded every valid field combination (5,334 distinct
64-bit values and 1,302 32-bit ones, the known counts), checked that
`logical_const_p` encodes each one back, and that it refuses two million
random and near-miss values. Six instructions' encodings were compared
with `llvm-mc`.

### A byte-swap instruction

The game is big-endian, so every load and store swaps bytes. MIR had no
swap instruction, and C's shifts and masks became 11 ARM64 instructions.
The patch adds two MIR instructions, `bswap` (64 bits) and `bswaps` (32),
through MIR's whole pipeline: the instruction table, MIR's own interpreter,
constant folding, `mir2c`, the ARM64 back end (`rev`) and the x86-64 one
(`bswap`). It also adds c2mir builtins, so the prelude's swap is one line:

```c
#define bs32(v) __builtin_bswap32((u32)(v))
```

How a patch on top of a patch is made:
`git -C build/_deps/mir-src add -A` with the earlier patches applied, edit,
`git diff` into the new patch, `git reset`. Each patch must apply in order
to a clean MIR, and a changed patch gets a new name.

## Why the inlined helpers did not help on ARM64

Making the helpers macros (4c) took 12% off the laptop's race and nothing
off the phone's. The profile, after the first two patches, says why: 22.9%
of the translated code's samples fall on **each block's first
instruction**. That is the cost of getting there: the dispatcher's
indirect call, the branch, and instruction-cache misses over about 20 MB of
code. It is not the work inside the block. Moving from one block to the
next is about 23% of everything, and it is paid per block entered,
whatever the block does inside. So the next gains are fewer block
entries (the poll-loop changes in 4c gave 2.5% on the phone), not cheaper
blocks.

## Try it

The patches as applied to the fetched MIR:

```sh
grep -n 'MIR_PATCHES' CMakeLists.txt
git -C build/_deps/mir-src diff --stat | tail -1
```

```text
set(MIR_PATCHES aarch64-logical-imm bswap-insn aarch64-x18-android aarch64-leaf-lr)
 9 files changed, 150 insertions(+), 8 deletions(-)
```

With an ARM64 Android phone on USB (debugging on) and your own imported
`data/` (chapter 1b), the block check runs there as on the PC:

```sh
core/tools/build_android.sh
adb shell mkdir -p /data/local/tmp/cab603
adb push build-android/cab603_headless data /data/local/tmp/cab603/
adb shell 'cd /data/local/tmp/cab603 && mkdir -p out/s &&
  M3_JIT_CHECK=1 M3_NO_JIT_CACHE=1 ./cab603_headless --frames 600 --out out/s --save out/s --no-sound' | tail -5
```

On our Pixel 3: `600 frames in 92.5 s`, `checked 8662, failed 0`. (Here
the run started from a single-cabinet save copied in; with a new one the
first 400 frames make it single.) Copying `data/` to the phone stays
between your PC and your phone: it is made from your ROMs.

## What went wrong

!!! example "A NaN's sign: which NaN wins was left to the host"
    The block check on the phone failed 10 blocks of Scud Race Plus, never
    on the laptop. The interpreter left the quiet NaN with the sign bit
    clear, the translated code with it set. The inputs, printed on the
    phone: a multiply-add whose two operands were NaN, one of them negated.
    The blocks start at Scud's 0x4f680 (a float doubled, negated, then
    three multiply-adds):

    ```
    core/tools/dev/fn.py 0x4f680 --set scudplus --no-callers
    ```

    The PowerPC returns the **first NaN operand in the order A, B, C**
    (quieted, sign kept), and a NaN born from nothing (infinity minus
    infinity, zero times infinity) is always the positive default. Our C,
    `a * c + b`, gave whichever operand the host's add favours, and a
    compiler may swap an add's operands: clang on ARM64 put `b` first, MIR
    put the product first. On x86 both picked another one, also wrong, and
    x86's own default NaN has the sign set.

    The fix covers the multiply-adds only: when the result is NaN, it is
    replaced with the PowerPC's (`nan_of` in the interpreter; the
    generated C calls the same function through `c->nan_fn`, out of line).
    Fixing every float operation inline cost 6% on the phone; the
    multiply-adds alone, out of line, about 1%. The cases still left to
    the host are written down in TECHNICAL, and none fails a check.

!!! example "Scud crashed after three and a half minutes: x30"
    The phone's app died in every Scud race after about 3.5 minutes, with
    the PC and the link register both `0x88888888`. Not on the laptop,
    not with the interpreter, and the block check flagged nothing.

    A throwaway crash handler in `cab603_headless` kept a ring of the last
    16 blocks entered, the registers, and the last block's machine code,
    disassembled with the NDK's `llvm-objdump`. The block computed four
    compares, all "less than", into the condition register, `0x88888888`,
    and MIR had put that value in **x30**, the link register, in a leaf
    function with no prologue. Its `ret` jumped to the condition register.
    The block is in Scud's colour routine, which adds four bytes of one
    word to four others and compares each sum with 256; the routine starts
    at 0x53ea0 (the block at 0x53ed0):

    ```
    core/tools/dev/fn.py 0x53ea0 --set scudplus
    ```

    In MIR's ARM64 back end x30 was allocatable and counted as
    "call-used", so a leaf function that used no callee-saved register and
    no stack got no prologue, and the return address was never saved. Any
    leaf with enough live values to reach x30 returned to garbage, on any
    ARM64 system. The patch: a leaf that uses x30 gets the prologue. On
    the way, x18 turned up holding game data: Android keeps its shadow call
    stack there, and MIR reserved it only on Apple systems. That second
    patch did not fix this crash, but it fixes a crash waiting to happen.
    Checked: the phone's headless Scud run to frame 16,000, its pictures
    byte-equal to the laptop's; then v0.1.12's app, 20,000 frames of
    scripted Scud with no crash.

## Where the detail is

TECHNICAL.md section 8: "Logical immediates in MIR's ARM64 back end", "A
byte-swap instruction in MIR", "Scud on ARM64: a NaN's sign differs",
"Scud crashed on ARM64: MIR's leaf functions and x18"; section 17: "Block
entry on ARM64 after steps 1-3".
