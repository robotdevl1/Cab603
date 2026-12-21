---
name: study-routine
description: Find out what a part of a game's program does (who reads some ROM, writes some RAM, what a routine is) with small tools, without reading disassembly listings. Use for any reverse-engineering question about dayto2pe or daytona2 code.
---
# Studying the program, cheaply

The context is the cost: never dump or read a whole listing or a long log.

1. Look in `tools/dev/program_map.csv` first: it may be known already.
2. Find the place, by behaviour, with a one-line answer:
   - who touches a RAM byte: `M3_NO_JIT=1 M3_RAM_WATCH=ADDR build/cab603_headless ... 2>&1 | head -20`
   - who reads banked ROM: `M3_CROM_LOG=1 M3_CROM_WHO=FRAME ...`, then
     `awk '$1=="crom"{print $5,$7}' FILE | sort | uniq -c | sort -rn | head`
   - which DMAs: `M3_DMA_LOG=1 ... 2>&1 | grep '^dma' | awk ... | sort | uniq -c`
   - where the CPU spends time: `--pc-hist`, `--insn-hist`
   Always end such pipelines with a count, `head` or `tail`.
3. Read one routine: `core/tools/dev/fn.py ADDR [--set daytona2] [--frame N] [--len 80] [--whole]`
   (at most 0x400 bytes, plus who branches to it). Follow one call at a time.
4. Registers at a point: `--break 'PC'` / `--watch 'PC:rN>HEX'` (quoted; `:rN=HEX` one value, `@FRAME` from a frame).
5. Write what was learnt: a line in `tools/dev/program_map.csv` (addresses,
   our words; no code bytes) and the finding in TECHNICAL. Disassembly
   output stays in `out/` or the scratchpad, never committed.
6. Long or wide searches go to a subagent that returns only the answer.
