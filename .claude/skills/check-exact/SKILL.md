---
name: check-exact
description: Check the board is still exact after a change to the CPU, the recompiler, the board's timing or a device's reads (poll-loop skip, recompiler against interpreter). Prints only whether runs match and the first difference.
---
# Exactness checks (TECHNICAL 7, 8)

Run each and report only pass / the first divergence; do not read the PC files.

1. Poll-loop skip: the same frames with and without `M3_NO_POLL_SKIP=1`:
   ```
   for v in "" 1; do rm -rf out/ex/s$v; mkdir -p out/ex/s$v; cp ref/mame-nv-single/dayto2pe/eeprom out/ex/s$v/eeprom.bin
     env ${v:+M3_NO_POLL_SKIP=1} M3_NO_JIT=1 M3_PC_FILE=out/ex/pc$v.bin build/cab603_headless --frames 3000 \
     --pc-hist 0 --dump-ram out/ex/ram$v.bin --out out/ex --save out/ex/s$v --no-sound --press 1300:coin,1400:start,2900-3000:gas; done
   cmp out/ex/pc.bin out/ex/pc1.bin && cmp out/ex/ram.bin out/ex/ram1.bin && echo exact
   ```
   (`env ${v:+...}`: an empty `M3_NO_POLL_SKIP=` still turns the skip off,
   as any `M3_NO_*` set at all does; a fresh save each: a run writes its EEPROM back, and a shared one
   differs in RAM 0x105052; `cmp` prints the first differing byte: report it.)
2. Recompiler, block by block: `M3_JIT_CHECK=1 M3_NO_JIT_CACHE=1 build/cab603_headless --frames 600 ... | tail -5`
3. Recompiler, whole runs including the device path: `core/tools/dev/jit_exact.sh 3000`
   and across a power on: `M3_REBOOT_AT=1500 core/tools/dev/jit_exact.sh 3200`.
4. Do it in a subagent when the outputs are long; keep only the verdict.
