---
paths:
  - "core/src/core/cpu/**"
  - "core/src/core/recomp/**"
  - "core/src/core/board/**"
  - "src/games/**"
---
# CPU, recompiler, board (TECHNICAL 2b, 2d, 4; the core's 2, 7, 8)

**The core's rule first**: `core/.claude/rules/cpu-board.md` (endianness,
the exactness checks, the recompiler's and kept code's rules, MIR patches,
the ROM mappings, the debug switches and commands); its findings
`core/docs/TECHNICAL.md` 2, 7, 8. Here, Cab603's part.

Board files: `Model3` (core) knows no game: a game's `BoardHooks`
(`board_hooks.h`; Cab603's `games/daytona/d2_board.*`, set by `d2_attach`
before `load`) patches the program, tests the EEPROM, rewrites sound bytes
and adds sound sources (TECHNICAL 18 "The core split, step 2"). EEPROM
settings `d2_eeprom.h`, program patches `d2_patches.h`,
`scud_graft.*` (a Scud course into PE's BEGINNER slot, in memory),
`scud_bowling.*` (SUPER BEGINNER's pins: ours; `car_places` for its toy
opponents). The drive board is the core's (`drive_board.*`; TECHNICAL 9c2-9c3).

- Step-dependent board code: `cfg.step` (0x15 Scud Plus, 0x21 Daytona 2); a
  change for one step must leave the other's runs unchanged.
- Code: `core/tools/dev/fn.py ADDR [--set daytona2|scudplus] [--frame N]` (one routine +
  callers). Never dump or read whole listings. Record findings in
  `tools/dev/program_map.csv`.
- A core change: committed and pushed in `core/` (or `../core603`) first,
  then the submodule bumped here; after one, `check-exact` and
  `tools/dev/regress.sh`.

```
M3_RAM_AT=4000,5000 build/cab603_headless ...                  # car blocks at 0x501080 + k x 0x1000 in the ramFFFFF.bin
M3_NO_JIT=1 M3_DL_WATCH=b40 ...                                # most of Daytona's display list is DMAed from RAM 0x660010
build/cab603_headless --data data/daytona2 ...                     # Battle on the Edge (EEPROM: ref/nv-ours/daytona2-single.bin)
build/cab603_headless --gpu --data data/scudplus ...               # Scud Plus, Step 1.5 (EEPROM: ref/nv-ours/scudplus-single.bin; TECHNICAL 14)
```
- The graft writes `crom` (in memory, patched; TECHNICAL 15).
