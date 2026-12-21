---
paths:
  - "core/src/core/sound/**"
  - "src/games/daytona/d2_board.*"
---
# Sound board, SCSP, DSB2, DSBZ80 (TECHNICAL 14, 15; the core's 6)

**The core's rule first**: `core/.claude/rules/sound.md` (the commands, the
mix, MAME's DSB2, the sound thread); findings `core/docs/TECHNICAL.md` 6.
Here, Cab603's part.

- A Scud course in Daytona 2: `D2Board::race_music` (Scud's DSBZ80) plays the course's tune
  in place of the DSB2's BEGINNER stream (`Dsb2::swap_start`; TECHNICAL 15 "Scud's own race tune").
- Our course select over Daytona's: its select stream (`scud_graft::SELECT_STREAM`) played silent by
  `Dsb2::swap_select` from the first frame asked, the board's sound (the announcer: SCSP) queued with
  Scud's tune 6 mixed in (`carrying()` in COURSES too; TECHNICAL 15 "Daytona's voice at our select").
