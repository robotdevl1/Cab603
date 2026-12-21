---
paths:
  - "core/src/core/sound/**"
---
# Sound board, SCSP, DSB2, DSBZ80 (TECHNICAL 6, 14)

```
build/cab603_headless --frames 3000 --out out/a --save out/s --wav out/a.wav
build/cab603_headless ... --music-volume 0 --wav F     # effects alone (--sfx-volume 0: music alone; the sliders in %)
build/cab603_headless --dsb-track 0x0a --seconds 60 --out out/a --wav out/a.wav   # one DSB2 tune
build/cab603_headless --data data/scudplus --dsb-track 6 --seconds 60 --out out/a --wav out/a.wav   # one DSBZ80 tune (AF 6F n)
M3_AUDIO_WAV=out/ui/a.wav M3_UI_SCRIPT=... timeout 20 build/cab603 ...            # what reached the device
```
- MAME's DSB2 takes some serial bytes twice and plays attract music the game
  does not ask for: check MAME's odd behaviour before copying it.
- MAME scripts: `core/tools/mame/scsp_keys.lua`, `dsb2_fifo.lua`, `dsb2_ram.lua`, `uart_main.lua`;
  `dsbz80_ports.lua` (Scud's DSBZ80 port writes; compare with `M3_LOG_DSB=1 --data data/scudplus`).
- A Scud course in Daytona 2: `D2Board::race_music` (Scud's DSBZ80) plays the course's tune
  in place of the DSB2's BEGINNER stream (`Dsb2::swap_start`; TECHNICAL 15 "Scud's own race tune").
- The mix (TECHNICAL 6 "The mix"): SCSP at its 18-bit level (both games' DAC mode), the
  sound board halves it, DSB2 / DSBZ80 `MIX = 0.5`: effects 4:1 against MAME's balance.
- Judge sound by numbers (rms, key-ons), not by listening through long WAVs.
- The sound boards run on their own thread, one frame behind the main CPU (TECHNICAL 6 "The sound
  on its own thread"); idle between frames, so touch them only outside `run_frame`.
  `M3_SOUND_INLINE=1`: on the game thread, as before (MAME comparisons).
- Our course select over Daytona's: its select stream (`scud_graft::SELECT_STREAM`) played silent by
  `Dsb2::swap_select` from the first frame asked, the board's sound (the announcer: SCSP) queued with
  Scud's tune 6 mixed in (`carrying()` in COURSES too; TECHNICAL 15 "Daytona's voice at our select").
