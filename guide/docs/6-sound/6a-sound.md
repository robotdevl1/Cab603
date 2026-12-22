# 6a. The sound board: SCSP, 68000, DSB

## What you will learn

- The two sound boards in a Daytona USA 2 cabinet: the sound board (a
  68000 and two Yamaha SCSPs) for the effects and voices, and the
  Digital Sound Board (DSB2, another 68000) that plays the music as
  MPEG audio.
- How the main board talks to both over one serial line, and what the
  music board's commands mean (found from logs of our own runs).
- How the two are mixed, and why ours follows Supermodel's balance
  rather than MAME's.
- Why the sound runs on a thread of its own, one frame behind the
  board.

It builds on [2a](../2-board/2a-board-map.md) (the board map) and
[2c](../2-board/2c-mame.md) (MAME as the reference). The threads beside it are
[5d](../5-picture/5d-threads.md). Scud Race Plus's music board (a Z80, the
DSBZ80) is in part 12.

## How the hardware behaves

```mermaid
flowchart LR
  PPC["main board<br/>PowerPC 603"] -- "i8251 serial<br/>31,250 baud" --> S1
  PPC -- "the same bytes" --> U
  subgraph SB["sound board"]
    M68["68000<br/>11.29 MHz"] --- S1["SCSP 1<br/>+ 512 KB RAM"]
    M68 --- S2["SCSP 2<br/>+ 512 KB RAM"]
    M68 --- R["program 512 KB<br/>samples 16 MB"]
  end
  subgraph DSB["DSB2 (music)"]
    U["i8251"] --> D68["68000"]
    D68 -- "byte FIFO" --> MP["MPEG player<br/>16 MB of MP2"]
  end
  S1 --> OUT(("speakers"))
  S2 --> OUT
  MP --> OUT
```

- **The sound board.** A 68000 runs Sega's sound program. It drives two
  **SCSPs** (Yamaha YMF292, the Saturn's sound chip): each has 32 slots
  that play samples (from its own 512 KB RAM or from the 16 MB sample
  ROM) through an envelope and an LFO, a small effects DSP (reverb), three
  timers that interrupt the 68000, and a MIDI port. The first SCSP's
  MIDI port is where the main board's bytes arrive, and where the sound
  program's replies leave.
- **The serial line.** The main CPU writes bytes to an Intel 8251 UART
  at `0xF0080000` (data on even addresses, status on odd). It runs at
  MIDI's 31,250 baud: 10 bits a byte, one byte every 320 µs. The same
  wire goes to the music board.
- **The DSB2.** Another 68000, 128 KB of program, 128 KB of RAM at
  `0xF00000`, its own 8251 at `0xC00000`. A received byte raises
  interrupt 1, a 1 kHz timer interrupt 2. The program reads the bytes the
  sound board does not care about (those that start with `AE`) and tells
  an **MPEG player** what to play through a byte FIFO at `0xE00003`. The
  music is 16 MB of plain MPEG-1 Layer II frames at 32 kHz, 128 kbit/s
  stereo: a start address, an end address, play.
- **The sample rate.** The SCSP makes one sample per 256 cycles of the
  68000's 11.2896 MHz clock: 44.1 kHz. The main board makes 57.52 frames a
  second of 424 lines: 1.81 samples a line.

## How we found it out

The sound board is SegaBassNative's (our own earlier port of Sega Bass
Fishing, the same board), written from MAME's description of it. The DSB2
is new here, written from MAME's `sega/dsb2.cpp`, which knows only four
FIFO commands (start, end, play, stop) and guesses the 68000's clock (8
MHz). The rest came from our own runs:

- **`M3_LOG_DSB=1`** prints each byte the DSB2 receives (`rx ae (5.689
  s)`), each FIFO byte and each play and stop. Races logged with it gave
  the FIFO's other commands: volumes, and a start address written for the
  player already playing, which turned out to be where the piece loops.
- **`--dsb-track N`** runs the DSB2 alone and sends it `AE 10 N` after one
  second: the whole music list was found that way, 18 pieces, with their
  addresses and lengths.
- **Against MAME**, `-wavwrite` of the same run from the same SINGLE
  NVRAM: the loudness per second, from second 13 on, equal to ours within
  1%. Seconds 4-11 differ, and MAME is the one that is wrong (below).
- **The mix** measured with `--music-volume 0` and `--sfx-volume 0` (the
  window's sliders, added to the headless tool for this).

## Our design and code

All under `core/src/core/sound/`; the glue is in `core/src/core/board/model3.cpp`.

- **One 68000 core for two boards** (`m68k_bus.h`). Musashi, the 68000
  emulator we use, is one global CPU. Each board keeps its own Musashi
  context and an `M68kBus` with its memory map; before it runs, it swaps
  its context in and makes itself `g_m68k_bus`, where Musashi's memory
  callbacks go:

  ```cpp
  void SoundBoard::run(int n, std::vector<int16_t>& out) {
      if (g_m68k_bus != this) { g_m68k_bus = this; m68k_set_context(cpu_context.data()); }
      for (int i = 0; i < n; i++) {
          // one byte of the serial link every 320 us (~14 samples)
          if (!to_scsp.empty() && --byte_timer <= 0) { scsp1.midi_in(to_scsp.front()); ... byte_timer = 14; }
          m68k_execute(CYCLES_PER_SAMPLE);
          scsp1.sample(l1, r1);
          scsp2.sample(l2, r2);
          out.push_back(int16_t(std::clamp((l1 + l2) / 2, -32768, 32767)));
          ...
      }
      m68k_get_context(cpu_context.data());
  }
  ```

  The interrupt acknowledge is a callback too: the sound board answers
  "autovector", the DSB2 clears its held timer interrupt when taken.
- **The sound board** (`sound_board.*`): the 68000's map (two RAMs, two
  SCSPs, a control word, the program, the samples), the serial bytes
  paced at one per 14 samples, and the bank of sample ROM above 8 MB
  (bit 4 of the control word shows the upper half in the whole window at
  `0x800000`). `scsp.*` is the chip: slots, envelopes, LFOs, the DSP, the
  timers, the MIDI FIFO.
- **The DSB2** (`dsb2.*`): the 68000's map, its 8251, the FIFO parser and
  two MPEG players (4 and 5; the game alternates them, one fading out as
  the next starts). The frames are decoded by MAME's `mpeg_audio` (BSD-3,
  copied with its notice) and resampled from 32 to 44.1 kHz, then added
  on top of the sound board's samples. The FIFO as our logs show it:

  | Bytes | Meaning |
  |---|---|
  | `14`/`15` + 3 | start address (player 4 / 5); for the player already playing: its loop |
  | `24`/`25` + 3 | end address |
  | `74`/`75` | play |
  | `84`/`85` | stop |
  | `A0`-`A7`, `B0`-`B7` + 1 | volumes, linear, `FE` loudest (two pairs per player) |
  | `64`/`65` | before a play: unknown, ignored |

  The data byte after `Ax`/`Bx` must not be read as a command: MAME's
  parser would read `B2 75` as "play".
- **On the board's lines** (`Model3::sound_line`): each of the frame's
  424 lines runs the sound board for its 1-2 samples, scales them by the
  effects volume, then lets the DSB2 add its music.
- **On its own thread** (`Model3::SoundWorker`). In frame N the main
  CPU's UART bytes are recorded with their line instead of handed over.
  At the start of frame N+1 they go to the `sound` thread, which runs
  frame N line by line (each byte given before its line's samples) while
  the main CPU runs frame N+1; at the end of N+1 the board waits for it
  and takes its samples and its replies. The sound is one frame late (17
  ms); a reply reaches the main CPU two frames late, from the line after
  the one that made it. Between frames the thread is idle, so the menus,
  the volumes and a reset touch the boards then without locks.
  `M3_SOUND_INLINE=1` runs the sound on the game thread as before;
  `--no-sound` runs leave the boards out.
- **The menus' music** is the DSB2 alone, sent `AE 10 N` like
  `--dsb-track` (chapter [8a](../8-front-end/8a-menus.md)): the player's
  own ROM, no main board.

## Try it

In chapter 1b's folder `try`, with the save folder `s` of chapter 3a. A
small Python script prints a WAV's loudness (RMS) per second:

```sh
cat > rms.py <<'EOF'
import sys, wave, numpy as np
w = wave.open(sys.argv[1]); r = w.getframerate()
a = np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, 2).astype(float)
s = [int(np.sqrt((a[i*r:(i+1)*r]**2).mean())) for i in range(len(a)//r)]
print(r, "Hz,", len(a)/r, "s; peak", int(abs(a).max())); print(" ".join(map(str, s)))
EOF
```

**The attract's sound.** 3000 frames with `--wav`:

```sh
../build/cab603_headless --frames 3000 --save s --wav attract.wav
python3 rms.py attract.wav
```

The summary has a line for the music board, `DSB2: serial bytes 63,
plays 1, stops 5, MPEG frames 1094, last d80e02-e8de42`: one piece, the
attract's music. The loudness is silent for 5 s (the boot), then
~1100-1500, then ~1600-2400 from 19 s when the music comes in:

```text
44100 Hz, 52.15199546485261 s; peak 11984
0 0 0 0 0 1152 1422 1347 1389 1485 1182 1495 488 1224 1094 ... 1892 2234 2375 2152 ...
```

**One piece of music, alone.** `--dsb-track` runs only the DSB2; `0A`
is the select screens' music, 47 s long:

```sh
../build/cab603_headless --dsb-track 0x0A --seconds 110 --wav select.wav
python3 rms.py select.wav
```

`MPEG frames 3019, last b1427a-bcbb80`. The numbers per second repeat
every 40 s (`1268 1718 1676 1724 ...` at 47 s and again at 87 s): after
the first time through, the piece goes on from its loop start (`B2F6FA`),
not from its start.

**What the game asks for.** A race, with the DSB2's log:

```sh
P="300:coin,400:start,500-560:start,1200-1260:start,1900-4200:gas"
M3_LOG_DSB=1 ../build/cab603_headless --frames 4200 --save s --drive 1900 --press "$P" 2>dsb.log >/dev/null
grep -E 'play' dsb.log
grep rx dsb.log | awk '{print $3}' | paste -sd' ' | grep -o 'ae 10 ..'
```

Two plays, `play b1427a-bcbb80 (player 4)` (the selects) and `play
5177b0-6b2500 (player 5)` (BEGINNER's race), and four music commands:
`ae 10 00` (no music), `ae 10 0a`, `ae 10 00`, `ae 10 06`.

**The mix.** The same race three times, all, without music, without
effects:

```sh
../build/cab603_headless --frames 4200 --save s --drive 1900 --press "$P" --wav all.wav
../build/cab603_headless --frames 4200 --save s --drive 1900 --press "$P" --music-volume 0 --wav sfx.wav
../build/cab603_headless --frames 4200 --save s --drive 1900 --press "$P" --sfx-volume 0 --wav music.wav
for f in all sfx music; do python3 rms.py $f.wav | tail -1 | cut -d' ' -f30-36; done
```

Seconds 29-35 (the race's start) were, on ours:

```text
2101 2441 2338 1852 2472 1777 1329
1214 1614 1542 948 1727 1004 171
1704 1834 1763 1595 1735 1466 1316
```

The effects and the music are about as loud as each other, and the full
mix never reaches the limit (its `peak` was 15366, of 32767).

**The sound thread.** The race again, the sound on its thread and on the
game thread:

```sh
../build/cab603_headless --frames 4200 --save s --drive 1900 --press "$P" --wav thread.wav
M3_SOUND_INLINE=1 ../build/cab603_headless --frames 4200 --save s --drive 1900 --press "$P" --wav inline.wav
```

On our laptop (i7-7600U, two cores), twice each: 16.0 and 17.6 s with
the thread, 20.6 and 20.3 s inline. Lining up the two WAVs (a
cross-correlation in numpy) puts the thread's exactly 767 samples late:
17.4 ms, one board frame.

## What went wrong

!!! example "MAME's intro music that is not there"
    From the SINGLE NVRAM, MAME plays a loud 7-second piece in seconds 4-11
    (`78C136-7A7C76`); ours plays nothing. Both get `AE 10 00` at 4.59 s.
    Comparing the DSB2's RAM in both at 4.5 s (equal) and 4.7 s
    (`core/tools/mame/dsb2_ram.lua`, `M3_DSB_RAM_AT`) showed MAME's byte ring
    holding `AE 10 10 00`: the receive interrupt ran twice for some bytes.
    MAME's interrupt line is still up when the handler lowers its mask, so
    the handler is entered again and reads the byte a second time. The
    program then sees `AE 10 10`, music 10. On the board the 8251 drops
    its "byte ready" at the read and each byte is taken once: `AE 10 00`,
    no music. We kept ours.

!!! example "The effects far too quiet"
    The maintainer found the effects drowned by the music. Ours had
    MAME's balance (a race's loudness within 1% of MAME's in 12 of 13
    windows), with the effects 12-14 dB under the music. Both games set
    the SCSP's **18-bit output** (bit 8 of register 0). MAME scales the
    18-bit sum down to the 16-bit level; Supermodel keeps all 18 bits (4x),
    and its source says the music's volume is balanced against that. What
    the cabinet's amplifier did is not known; we took Supermodel's 4:1,
    with the two SCSPs' sum halved and the MPEG streams halved
    (`Dsb2::MIX = 0.5`) for headroom: effects x2, music x0.5 of before,
    no sample at the limit.

!!! example "The player's own engine, from the wrong half of the ROM"
    A player heard the other cars but not the Hornet's own engine. A race
    recorded with the effects alone was byte-equal to an older version's,
    and MAME, replaying the same drive, wrote the same pitches and levels to
    the engine's three SCSP slots: the program was run right. Those slots
    alone were 7 dB quieter than the normal car's. Logging the control word
    showed why: we had MAME's sample banks, switched by bit 5, which the
    game keeps set all the time, while bit 4 goes up only for the engine's
    main layer. Bit 4 is the real switch: the whole 8 MB window shows the
    ROM's upper half. With it both cars' engines are about equally loud,
    four times what the Hornet's was. A reference can share your bug.

!!! example "The engine over the announcer"
    The engine drowned the announcer and the team's radio, and one slider
    held them all. A sound chip's slot does not say what it plays: the 68000
    copies every voice from the ROM into small loops of RAM, in whichever
    slot is next. So the sound board now remembers which ROM address each
    512 bytes of that RAM came from. Races with the gas lifted
    (`M3_VOICE_LOG=0.25`) showed which places in the ROM follow the
    throttle, and slots playing from those have a volume of their own.

!!! example "A phone too slow for the sound"
    On a Pixel 3 the sound boards on the game thread took ~23% of a frame.
    On their own thread (every platform, the maintainer's choice) a PE race
    of 4000 frames took 21-23 s on our laptop instead of 26.5, and the
    game's RAM at the end was the same as inline (the replies' extra frame
    changes nothing the game keeps), for Scud Race Plus and Battle on the
    Edge too.

## Where the detail is

TECHNICAL.md 6: "The sample ROM's upper half"; "The sound" (the DSB2, the MPEG data, against MAME, the
FIFO, the music list, which the game plays, the mix) and "The sound on its
own thread"; TECHNICAL 15 for Scud's music board and race tunes in
Daytona 2. SegaBassNative's TECHNICAL.md for the SCSP and the sound
program's commands.
