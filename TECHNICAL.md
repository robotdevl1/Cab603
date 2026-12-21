# TECHNICAL.md: findings

Every finding with where it came from. Our own words; MAME 0.289 source
(`ref/mame-src`) unless said otherwise. Model 3 findings shared with Step
1.0 are in `../SegaBassNative/TECHNICAL.md` (ours); here, what is new or
different for Daytona USA 2 and Scud Race Plus.

## 1. The ROM sets (MAME 0.289 `-verifyroms`, `model3.cpp` ROM_START)

All checked 2026-12-02 against the installed MAME 0.289: `dayto2pe`,
`daytona2` and `scudplus` (with `scud`) are **good**; `segabill.zip`
(`epr-18022.ic2`, CRC 0ca70f80, the billboard's Z80 program, a light-up
sign on the cabinet) is needed only because MAME refuses a set without it.
Our port does not use it.

| Zip | MAME set | Driver config / init | Notes |
|---|---|---|---|
| `dayto2pe.zip` (47 files) | `dayto2pe` "Daytona USA 2: Power Edition", a **parent** set | `daytona2` (= `model3_21_5881` + `dsb2_config`), `init_dayto2pe` | 315-5881 key `29222cc4` |
| `daytona2.zip` | `daytona2` "Daytona USA 2: Battle on the Edge (Revision A)", parent | same config, `init_daytona2` | 315-5881 key `29250e16` |
| `scudplus.zip` | `scudplus` "Scud Race Plus / Sega Super GT Plus - Twin/DX (Revision A)", clone of `scud` | `scud` config (Step 1.5), `init_scudplus` | |
| `scud.zip` | `scud` (parent of `scudplus`) | | its program chips `epr-19731..19734` are MAME's `scudau` (Australia), so MAME calls `scud` itself bad; `scudplus` uses only its shared chips |

### 1a. `dayto2pe` chips (region `user1` is 0x8800000 bytes, 64-bit big-endian)

| Chips | user1 offset | Load | What |
|---|---|---|---|
| epr-21178..21181 (.17-.20, 2 MB each) | 0x000000 | `ROM_LOAD64_WORD_SWAP`: .20 +0, .19 +2, .18 +4, .17 +6 | CROM: the fixed program, 8 MB |
| mpr-21182..21185 (.1-.4, 4 MB) | 0x0800000 | same interleave, .4 +0 ... .1 +6 | CROM0 (16 MB) |
| mpr-21186..21189 (.5-.8) | 0x2800000 | same | CROM1 |
| mpr-21190..21193 (.9-.12) | 0x4800000 | same | CROM2 |
| mpr-21194..21197 (.13-.16) | 0x6800000 | same | CROM3 |
| mpr-21198..21205 (.26-.33, 4 MB) | user3 (32 MB) | `ROM_LOAD_VROM` (16-bit, 8-way: .27 +0, .26 +2, .29 +4, .28 +6, .31 +8, .30 +A, .33 +C, .32 +E) then `interleave_vroms()` | VROM part 1 (textures) |
| mpr-21206..21213 (.34-.41) | user4 (32 MB) | same pattern | VROM part 2 |
| epr-21325.21 (128 KB) | audiocpu | 16-bit word swap | 68000 sound program |
| mpr-21285.22, 21287.24, 21286.23, 21288.25 (4 MB) | samples at 0, 4, 8, C MB | 16-bit word swap | SCSP samples (16 MB) |
| epr-20886.ic2 (128 KB) | `dsb2:mpegcpu` | 16-bit word swap | DSB2's 68000 program (**same chip as `daytona2`'s**) |
| mpr-20887..20890 (.ic18-.ic24, 4 MB) | `dsb2:mpeg` at 0, 4, 8, C MB | plain | MPEG music and voice (16 MB; **same as `daytona2`'s**) |
| epr-20985.bin (64 KB) | `drivebd` | plain | the drive board's Z80 program (force feedback; also in `daytona2`) |

`daytona2` has the same layout with its own chips: CROM epr-20861a..20864a;
CROM0 / CROM1 are four **8 MB** chips each (mpr-20845..20852), CROM2 / CROM3
4 MB (mpr-20853..20860); VROM mpr-20870..20885; sound epr-20865.21 and
mpr-20866..20869. The two games share the DSB2 and drive board chips.

### 1b. `data/<set>/` (made by `core/tools/romtool.py` or the program, 16; checked against MAME)

`tools/romsets.json` holds each set's chips (name, CRC-32, size) and where
and how MAME loads them, read from `model3.cpp` by
`core/tools/dev/mame_romsets.py` (facts about the boards; no ROM data). The load
methods as (bytes per group, reversed, bytes skipped after each group):
`ROM_LOAD` (1, no, 0), `ROM_LOAD16_WORD_SWAP` (2, yes, 0),
`ROM_LOAD64_WORD_SWAP` (2, yes, 6), `ROM_LOAD_VROM` (2, no, 14). `ROM_COPY`
copies within a region (Scud Plus: CROM0's first 6 MB under its 2 MB
program). `romtool.py` finds the chips by CRC in any zips given and rebuilds
MAME's regions **in their as-loaded byte order** (before MAME swaps big-endian
regions to the host's order), so `user1`, `samples` and the 68000 programs
are **big-endian bytes**. Unloaded parts are zero (MAME clears regions up to
4 MB; larger ones are freshly allocated memory, also zero in practice: the
gaps compared equal).

| File | Size | What |
|---|---|---|
| `crom.bin` | 8 MB | `user1` 0-8 MB = CPU `0xFF800000-0xFFFFFFFF` |
| `crom_bank.bin` | 128 MB | `user1` from 8 MB: bank n (0-15) at n x 8 MB; the windows `0xFF000000` and (Daytona 2) `0xC3000000` show one bank. Daytona 2: CROM0-3 at banks 0, 4, 8, 12 (16 MB in Power Edition, so banks 2-3, 6-7, ... are zero; 32 MB for CROM0/1 in Battle on the Edge); Scud Plus: CROM0-3 at banks 0, 2, 4, 6 |
| `vrom.bin` | 64 MB | MAME's `m_vrom` (the Real3D's VROM) as little-endian 32-bit words: 16-bit words alternate eight from `user3` and eight from `user4`, each pair swapped. Daytona 2 fills all 64 MB; Scud Plus (16 MB parts) only the upper 32 MB, the rest zero (as MAME) |
| `snd_prog.bin`, `snd_samples.bin` | 512 KB, 16 / 12 MB | sound 68000 program, SCSP samples (big-endian) |
| `dsb_prog.bin`, `dsb_mpeg.bin` | 128 KB, 16 / 8 MB | music board: DSB2 68000 program (big-endian) or DSB1 Z80 program; MPEG audio |
| `drive_prog.bin` | 64 KB | drive board Z80 program |
| `romset.json` | | the set, board (step, CPU MHz, music board, 315-5881 key), chip CRCs, each file's size and CRC-32 |

**Checked (2026-12-02)** with `core/tools/dev/check_regions.py`: MAME 0.289 runs
each set with `core/tools/mame/region_samples.lua`, which samples 50,000 bytes
of every region; all 400,000 per set equal ours (`dayto2pe`, `daytona2`,
`scudplus`), and the VROM interleave equals MAME's loop on 200,000 groups.
MAME's Lua `region:read_u8(off)` gives the as-loaded byte order (`read_u32(0)`
of `user1` = the first four bytes of `crom.bin` as a big-endian word);
`read_u64` fails on values of 2^63 and over ("misrepresented in lua").

Seen in the data: the reset code at `0xFFF00100` (`crom.bin` + 0x700100,
`unidasm -arch powerpc`) loads "SEGA" / "M3" signatures into r29 / r30 in
both games; **Daytona 2** then uses the MPC106's configuration ports
`0xFEC00CF8` / `0xFEE00CFC`, **Scud Plus** the MPC105's `0xF0800CF8` /
`0xF0C00CF8` (as MAME's `init_model3_20` / `init_model3_15`). The sound
68000 (both): SP 0x2000, PC 0x600120 (as in Bass). The DSB2's 68000: SP
0xF0FFFE, PC 0x500. Scud Plus's CPU: 100 MHz on a 66 MHz bus
(`add_cpu_100mhz`).

## 2. The board, Step 2.1 (`model3.cpp`)

- `model3_21`: `add_cpu_166mhz` (PowerPC 603ev at 166 MHz; Step 1.0 is
  66 MHz), the base devices; `model3_21_5881` adds the 315-5881 security
  chip; `daytona2` adds the **DSB2** (Digital Sound Board 2: its own 68000
  and an MPEG audio decoder).
- `init_model3_20` (used by both Daytona inits): `interleave_vroms()`;
  banked CROM window at `0xFF000000-0xFF7FFFFF`; Real3D DMA at
  `0xC2000000-0xC20000FF`; **MPC106** config address `0xFEC00000`, data
  `0xFEE00000`, registers `0xF8FFF000`.
- `init_dayto2pe` / `init_daytona2` add a **second banked ROM window**:
  reads at `0xC3000000-0xC37FFFFF`, bank set by writing the top byte at
  `0xC3800000` (`daytona2_rombank_w`): bank = `(~byte) & 0xF`, base =
  user1 + 0x800000 + bank * 0x800000; the same write also moves the
  `0xFF000000` window. MAME's patches for both games are commented out: the
  games run unpatched.
- Memory map (`model3_10_mem` and the Step 2 additions): work RAM
  `0x00000000-0x007FFFFF`; Real3D status `0x84000000`, command `0x88000000`,
  display list `0x8E000000`, polygon RAM `0x98000000`; comm board
  `0xC0000000-0xC003FFFF` (`m3comm`); I/O 315-5649 `0xF0040000`; sound UART
  `0xF0080000`; backup SRAM `0xF00C0000`; system registers `0xF0100000`; RTC
  `0xF0140000`; 315-5881's RAM `0xF0180000-0xF019FFFF` and its registers
  `0xF01A0000`; tile generator: character RAM `0xF1000000`, tilemaps
  `0xF10F8000`, palette `0xF1100000`, video registers `0xF1180000`; fixed ROM
  `0xFF800000-0xFFFFFFFF`. **Checked in stage 2**: from power-on through the
  attract, a coin, START and the course and car select, `cab603_headless`
  reports no access outside these devices.
- The 315-5881 reads its source through `crypt_read_callback`: word `addr`
  is at `0xF0180000 + 4 * addr` (every other 32-bit word of that RAM is
  unused).

### 2a. Our board (`core/src/core/board/model3.*`, stage 2)

Started from SegaBassNative's Step 1.0 board (ours); what Step 2.1 changed:

- **What a set needs** comes from `data/<set>/romset.json`
  (`m3::Config::load`): `step` ("2.1" -> 0x21), `cpu_mhz`, `key_5881`,
  `rombank2`, `music`. One board class serves all steps.
- **CPU speed**: 166 MHz, bus 66 MHz. Time base = bus / 4, so one tick per
  10 instructions (`tb_divider = round(cpu / (bus / 4))`; MAME's
  `m_tb_divisor` comes out the same). `cycles_per_line` = cpu_hz / (57.52 Hz
  * 424 lines) = 6806. The boot screen measures the clock and reads
  **66.399 MHz** (MAME 66.400).
- **CPU version**: Step 2.x has an IBM 603R ("Goldeneye", MAME
  `PPC_MODEL_603R`, PVR `0x00071202`); the boot screen shows "MPU VER.0007
  REV.1202" as in MAME. Step 1.x keeps the 603e value.
- **SPR 268/269 writes** (the read-only time base): the boot ROM writes 0
  to 268 at `0xFFF0306C`; MAME ignores it, so do we (no log).
- **MPC106** (Step 2.x) at the addresses above; the Real3D answers PCI
  device 13 with ID `0x178611DB` (Step 1.x: `0x16C311DB`).
- **JTAG ASIC IDs** differ per step (`JtagTap::load_ids`, MAME
  `tap_set_asic_ids`).
- **Real3D DMA** at `0xC2000000` (MAME `real3d_dma_r/w`): source, dest, a
  length word that starts the copy, a busy bit that clears after
  `cpu_hz / 20000` cycles, IRQ bit; byte-swap unless bit 7 of the endian
  register. Step 1.x keeps the 53C810 at `0xF9000000` instead.
- **315-5881** (`core/src/core/board/sega5881.*`, adapted from MAME's
  `315-5881_crypt.cpp`, BSD-3, credits in the file and `THIRD_PARTY.md`):
  registers at `0xF01A0000` as 16-bit lanes of 64-bit words (lane 0 ready,
  0x10 address low, 0x12 address high, 0x18 subkey, 0x1C decrypt). Its input
  is the RAM at `0xF0180000` (word n at `+4n`). Used from the first attract
  frames on (~40 reads per frame).
- **Second ROM bank** (`rombank2`): reads at `0xC3000000`, written at
  `0xC3800000`; also moves `0xFF000000`.
- **Sound board**: Daytona's 16 MB sample ROM banks through bit 0x20 of the
  68000's control word (`SoundBoard::set_ctrl`: windows at +2/+6 MB with
  the bit, +8/+10 MB without; ROMs of 8 MB keep 2/6 MB). Not listened to
  yet (stage 4).
- **The RTC** with a fixed start date (`--rtc`, test runs) runs on emulated
  time **to the instruction** (`cpu.cycles / cpu_hz` at each read). The
  boot times the CPU against the RTC's seconds: with the RTC stepped per
  frame it read 65.794 MHz, and with no advance at all the boot never got
  past the system screen (it waits for the seconds to change).

### The PowerPC interpreter (`core/src/core/cpu/ppc.*`; written up 2026-12-17 for the guide, 3a)

- **From the books**: the PowerPC architecture books and IBM's 603e
  user's manual; MAME only for board-level values (the PVR, the time
  base divisor, the ignored SPR 268 write; 2a above). Came from
  `../SegaBassNative` (Step 1.0, a 603e at 66 MHz).
- **State**: plain fields (`ppc::State`), `XER` split into SO / OV / CA /
  byte count; the recompiler's code reads the same struct.
- **Memory**: no address translation (games map 1:1 with BATs, seen in the
  traces); BATs and segment registers stored, never used. `Bus`: 64 KB
  pages pointing at host memory holding big-endian bytes (load = index,
  `memcpy`, byte swap), else the board's `io_r*` / `io_w*`.
- **Time**: one instruction = one cycle; TB and DEC move every
  `tb_divider` instructions (10 at 166 MHz); DEC passing zero sets
  `dec_pending`. `Model3` calls `Cpu::run(target)` once per video line
  (6806 instructions) and sets `irq_line` (a level) between calls.
- **Exceptions**: `SRR0` = return PC, `SRR1` = old MSR bits, MSR keeps only
  IP and ME (LE from ILE), vector base `0xFFF00000` when MSR[IP] (the boot
  clears it); taken at the next instruction with EE on, DEC first. An
  unknown instruction or SPR is reported (20 at most) and raises 0x700.
- **Floats**: host doubles; single ops round through `float`; `fctiw`
  follows FPSCR[RN]; the multiply-adds' NaN is the PowerPC's (`nan_of`,
  section 8 "Scud on ARM64: a NaN's sign").
- **Seen** (`--break 900`, PE, new save): the first decrementer interrupt
  at frame 66 after 191,295,607 instructions, MSR 0x1000 at the vector.
  Speeds, 1200 frames, laptop: kept code ~360%, interpreter alone ~190%,
  and without the poll skip 51-52%; all end at the same PC.

### 2b. The boot, as `cab603_headless` sees it (frames at 57.52 Hz)

- 0-50 black; ~60-160 the boot ROM's header line (RAM tests, JTAG scans
  of the Real3D).
- ~170-180: the system screen: MPU / PCIB/MC versions, clock, COMMUNICATION
  BOARD : DOWNLOADED, BACKUP RAM OK, RTC OK (as MAME).
- ~190-225: GAME ASSIGNMENTS (LINK ID SINGLE etc.); ~230-255 the WARNING
  (THIS GAME IS TO BE USED ONLY IN JAPAN; COUNTRY JAPAN). Rechecked
  2026-12-17 (shots every 20 frames, a SINGLE EEPROM, new or MAME's; MAME
  shows the system screen at 180 and the WARNING at 250 too).
- 259 on: the attract (game mode 2; "The boot run fast"), 3D frames and Real3D DMA every frame; SEGA
  PRESENTS, THE HEAT IS..., INSERT COIN(S). A coin then START gives COURSE
  SELECT (a 10 s count, course chosen) then CAR SELECT: the I/O board's
  coin, START and the default analog values work.
- **LINK ID MASTER** (a new EEPROM) without a comm board: the game says
  "NETWORK BOARD NOT PRESENT", restarts, and its second pass ran a JTAG scan
  with a negative length (`0x14A44`, r6 = -3) that walked memory past 8 MB:
  a sign of a broken state, not a hardware need. With the comm board
  modelled, MASTER shows THIS IS MASTER CONTROLLER and waits for linked
  cabinets as in MAME (checked, 1500 frames). **A new EEPROM must
  be set to SINGLE** (open: by the front end through the TEST menu, or a
  known-good EEPROM image made on the player's machine; stage 7).
- The headless counter of 3D frames counts display-list ends (transfers to
  `0x88......`), ~1.8 per video frame: the game ends several DMA batches per
  frame (as Bass does, SegaBassNative's notes); the scene is built once per
  video frame. Not a fault.

### The boot run fast (2026-12-16, `src/main.cpp`)

The game mode byte (dayto2pe and daytona2 `0x105005`, scudplus `0x104005`)
is 0 or 1 through the boot's black screens with text (the boot ROM's
tests, the system screen, GAME ASSIGNMENTS and the WARNING (PE too, at
~230-255: corrected 2026-12-17); 0 to 1 at frame 212-225) and reaches 2 as the attract begins.
`cab603_headless`, first frame of mode 2: PE 259 (5 at 265, its 3D attract
by ~300), BotE 539, Scud 630 (its title by 640). The window runs the board
unthrottled (no pacing, as `--unthrottled`) from each power on until that
byte first reaches 2, seen or behind the menu; not when linked (lock-step).
The flag latches off, so a later mode 0 / 1 is never sped up. Audio is
unchanged (put only while the device queue is under 0.12 s). On this laptop,
to the end of those screens: Scud ~11.0 -> 3.0 s, BotE ~9.4 -> 3.5 s, PE
~4.5 -> 3.2 s (PE's boot is held back by its CPU timing against the RTC,
"The sound on its own thread", its "The boot is the slow part"). The board's frames are the same:
only the wall clock changes.

### 2c. The comm board (`core/src/core/board/comm.*`; MAME `m3comm.cpp`, BSD-3, MetalliC)

At `0xC0000000-0xC003FFFF` on Step 1.5 and later:
- `+0x00000-0x0FFFF`: comm RAM, one 64 KB bank of 128 KB (bank chosen by
  the board's 68000, `commbank` bit 0); MAME stores it with byte addresses
  `^3` for the 68000's side, we keep the host's order.
- `+0x10000-0x101FF`: 16-bit registers, one in the upper half of each 32-bit
  word (register = byte offset / 2, MAME's numbering), byte-swapped. Read:
  0x00 = 1 (the host waits for non-zero, then writes 0), 0x10 / 0x18 = 5
  (receive / send status), 0x82 = 0xA0, 0x88 / 0x8A = status words. Write:
  0x40-0x46 receive / send offset and size (two byte writes each), 0x88
  status 0 (releases the 68000, raises its IRQ 2), 0x8A status 1, 0xC0 the
  68000's reset (0 = hold).
- `+0x20000-0x3FFFF`: the 68000's 64 KB RAM, one 16-bit word in the upper
  half of each 32-bit word, byte-swapped.
- The boot tests the comm RAM (`0x55555555` at `0xC0000000`, pc `0x47BC`)
  and with SINGLE downloads 2182 words of 68000 program, then shows
  DOWNLOADED; the 68000 stays in reset. With no board it shows NO DEVICE.
- The 68000 itself is not run (stage 10 decision, with the maintainer): no
  emulator links Daytona 2 that way (MAME's link is debug hacks, Supermodel's
  real-68000 board stalls on these games). Our board does the 68000's part
  directly (**simulated board**, `CommBoard::link`), as found below.

### 2d. What the game asks of the comm board for link play (stage 10, PE)

Found with `M3_LOG_COMM=1` (register traffic, comm RAM access sites; ours)
and `core/tools/dev/fn.py` on a MASTER (`M3_EEPROM_POKE=18=1`) and SLAVE (`=2`)
boot; `M3_LINK_SIM=1` turns the simulated board on without a network.
- **Mailbox** (0x18698-0x18710): the host writes `0x8000 | cmd << 12 | arg`
  to reg 0x88 (twice, 0x12EA4), waits for bit 0 of reg 0 (0x12EC8, then
  writes it back clear), then polls reg 0x88 until bit 15 is clear; the
  answer's low 12 bits are the result (0 = good).
- **Self-test** (0x18714, at frame ~220 after the game's settings screen):
  board off, reg 0x88 = 0x8000, board on (reg 0xC0 = 0xFFFF), wait; then
  cmd 3,0; comm RAM test (0x12EE4, 0x5555/0xAAAA over 64 KB); cmd 1,0; cmd
  2,0; cmd 3,1; RAM test; cmd 1,1; cmd 3,0; cmd 0,0. Cmd 3 = which comm RAM
  bank the host sees (seen from the order; answering 0 to all passes).
- **Parameters** left in the 68000's RAM before the start (68000 bytes):
  +0x400 role (0 MASTER, 1 SLAVE), +0x402 0x3EF0, +0x404 0x0350 = the size
  of one cabinet's block.
- **Init**: cmd 7 (`0xF000`). Then each frame (0x93EC4-0x93F88) the host
  reads reg 0x88 and reg 0x8A. **Reg 0x8A bits 13-15 = phase**: 0 linking
  (the low byte of reg 0x88 must change every frame, else after 28 frames
  NETWORK error), 1 linked (a ~285-frame count, NETWORK CHECKING shown),
  other = error. Then **bits 0-4 = own number (1 = master)** -> 0x10062B,
  **bits 5-9 = cabinets** -> 0x10062A (both <= 18).
- **Running** (0x94C90, from 0x96F34 every frame): reg 0x8A's phase must
  stay 1 and the halfword at **comm RAM +4** (host order; 8 bytes read by
  0x921C8) must change at least every 2 checks; otherwise 0x737B5C = 0xFF
  and the game restarts (0x94128 -> 0x544C, about 1 s later).
- **Data** (0x94D34 sends, 0x94DC8 receives): blocks of 0x350 bytes.
  **Every cabinet writes its own at 0x100** (from `*0x100634`: +0, a
  0x18-byte header at +4, data from +0x64, its length at header +0x42).
  It reads **`count` blocks from 0x450** (`*0x100638`): slot j (1..count)
  at 0x100 + j * 0x350 holds cabinet `((own - 1 - j) mod count) + 1`
  (0x18664), i.e. the ring order, the one before first, and **the last
  is its own block come round again** (without it both cabinets wait on
  "other car selecting" for ever). The word at +0x70 is read before and
  after copying a block, and the copy is repeated if it changed (a guard
  against the board writing meanwhile). The bank stays 0 after the
  self-test; the header words +0, +2, +6 are not needed.
- **CAR NUMBER is record +19** (stored as the number - 1; found by poking:
  +19 = 2 shows 3). Linked cabinets with the same number stop on an
  error line ("SAME CAR NUMBER").
- A lone MASTER answered this way (one cabinet) goes through the course,
  car and AT/MT selects (MIX course offered) and then waits on "please
  wait" for the others.

### 2e. The ROMs mapped from their files (2026-12-13; `core/src/core/platform/rom_file.*`)

- **What**: the ROMs the program only reads are mapped from their files
  (`plat::RomFile`: `mmap(PROT_READ, MAP_PRIVATE)` + `MADV_RANDOM` on Linux and
  Android, `CreateFileMappingA` / `MapViewOfFile` on Windows), not read into
  the heap: the board's `crom_bank` (128 MB) and `vrom` (64 MB, used in place
  as little-endian words: the hosts are; the 64 MB copy at load is gone), the
  sound board's `samples`, the DSB's `mpeg` (`Dsb2`, `Dsbz80`), and each
  `DomePack`'s VROM (the dome, a Scud pack; a `shared_ptr` so copies of a pack
  share it). `crom.bin` (8 MB) stays in memory: it is patched and the Scud
  graft writes into it. Where mapping fails, or `M3_NO_MMAP=1`, the file is
  read into memory as before.
- **Why**: page-cache pages: only those read are in memory, the system drops
  them under pressure instead of swapping, and two mappings of one file share
  them (the pack maker's board and a loaded Scud pack). Found as the 4 GB
  phone's app killed while SB's pack was made (TECHNICAL 17).
- **Read only**: the CPU's read pages point into the mapping (`Cpu::map` with
  a const pointer: never writable). A write to these ROMs faults: never
  write them.
- **Checked**: `check-exact` (poll skip, JIT_CHECK 6711 blocks 0 failed,
  jit_exact 3000 and across a reboot, and with `M3_NO_MMAP=1`) EXACT; PE,
  BotE, Scud and SB-graft `--gpu` pictures identical to the build before;
  Scud packs 0 and 4 byte-identical; Windows under Wine (`win_check.sh race`)
  as Linux; on the Pixel 3 mapping works from the app's own folder on
  `/sdcard`.
- **Memory** (laptop headless `--gpu`, heap at frame 4000, before -> after):
  PE race 667 -> 444 MB, BotE 850 -> 667, Scud 532 -> 320, SB graft 764 ->
  469. A PE race without pictures: anonymous 424 -> 195 MB, with 71 MB of the
  mapped ROMs resident. The Pixel 3, headless PE race: RSS 419 -> 222 MB,
  the same speed (21.0 s against 21.1-23.7 s for 4000 frames).

## 3. MAME as the reference (`dayto2pe`)

- **The first boot hangs on purpose**: a new EEPROM has GAME ASSIGNMENTS >
  **LINK ID = MASTER**, so the game shows the assignments and **THIS IS MASTER
  CONTROLLER** and waits for linked cabinets indefinitely (90 s seen,
  `ref/mame-snap/pe-master`). Matters for us twice: our port must start
  single (stage 2, 7), and link play (stage 10) is this same state with real
  peers.
- `tools/mame/link_single.lua` sets LINK ID to SINGLE through the TEST menu
  and leaves it; the result is kept in `ref/mame-nv-single/` (EEPROM 128
  bytes, backup SRAM 128 KB). Reference runs use a **copy** of it.
- The TEST menu: **IN0 "Service Mode" (0x04) is TEST** (enter, choose),
  **IN0 "Service 1" (0x08) is SERVICE** (move the arrow down, wrapping).
  After it opens, the menu reads no input for ~300 frames. LINK ID cycles
  MASTER > SLAVE > LIVE > SINGLE; with SINGLE, CAR NUMBER is hidden. COUNTRY
  is shown in GAME ASSIGNMENTS but the arrow skips it (set elsewhere: to
  find).
- The system screen after the restart: "MODEL3 SYSTEM PROGRAM FOR SEGA AM
  R&D DEPT.#2 VER.2.0a", MPU VER.0007 REV.1202, PCIB/MC VER.0002 REV.0057,
  "MPU PROCESSOR CLOCK : 66.400 MHZ / MPU BUS CLOCK : 66.400 MHZ" (as MAME
  reports it; the CPU is configured at 166 MHz), "COMMUNICATION BOARD :
  DOWNLOADED.", BACKUP RAM OK, RTC OK.
- **MAME runs are not repeatable frame for frame**: the RTC reads the host's
  time. Scripts wait for what is on the screen (`testmenu.lua`,
  `link_single.lua`: `screen:pixel(x, y)`), not for fixed frames.
- `ioport field:set_value()` holds until changed. Several presses of the
  same input must be OR-ed before one `set_value` per frame (fixed in
  `shots.lua`; SegaBassNative's copy had the bug, fixed there 2026-12-15:
  each idle press undid an active one, so only the last press of an input
  worked).
- **The attract** (`ref/mame-snap/pe2`, SINGLE NVRAM, a snapshot every 300
  frames, 150 s at ~34% of real speed): frame ~600 the flagman intro; ~900
  SEGA PRESENTS; ~1500-3600 a race demo (crash, cockpit view); ~4200 the SEGA
  logo; ~4500 **the title** (DAYTONA USA 2 POWER EDITION); ~4800-7500 a
  play demo with Japanese hint text (COUNTRY JAPAN); ~7800-8700 the RANKING
  tables (ADVANCED, with "REVERSE"). MAME draws some panels of the hint text
  as grey boxes: MAME's fault (its stencil bit order, TECHNICAL.md 5).
- **MAME's backup RAM file is in another byte order** (found 2026-12-17,
  writing the guide's 2c): `nvram/dayto2pe/backup` (128 KB) holds the
  board's 64-bit words in the host's little-endian order; our
  `backup.bin` holds the board's big-endian bytes. Copied as it is, our
  boot says BACKUP RAM : BROKEN DATA HAS DETECTED. CLEAR.. (and clears it);
  reversed in 8-byte groups it says OK. The EEPROM file is the same in
  both. Our test commands copy the EEPROM only, so the game clears the
  backup RAM at its first boot (rankings empty; harmless).
- Speed: the 2D boot screens ~80-100% of real time, the 3D attract ~34% on
  this laptop: long captures go in the background.

## 4. The headless tool (`build/cab603_headless`, `core/src/core/tools/headless.cpp`)

The core's `app::headless`; the games' options and steps (the dome, Scud's
courses, the makers, `--link`, `--drive`) are Cab603's `cab::Headless`
(`src/games/cab_headless.cpp`; TECHNICAL 18 "step 6c").

```
build/cab603_headless [--data data/dayto2pe] [--save DIR] [--frames N]
                  [--shot-every N] [--shot F,...] [--out out/headless]
                  [--press FROM-UNTIL:NAME,...] [--rtc EPOCH] [--no-sound] [--wav FILE]
                  [--trace FROM:COUNT] [--log-io] [--dump-ram FILE]
                  [--break PC[:rN>HEX]] [--watch PC[:rN>HEX]]
```
- `--save DIR`: `eeprom.bin` (128 bytes, the same format as MAME's
  `nvram/dayto2pe/eeprom`) and `backup.bin` (128 KB), read at start, written
  at the end. Start runs from MAME's SINGLE EEPROM:
  `mkdir -p out/s && cp ref/mame-nv-single/dayto2pe/eeprom out/s/eeprom.bin`.
- Shots are the 2D layers only (`TileGen::draw_all`) unless `--gpu [WxH]`:
  then the Vulkan renderer draws 2D + 3D into its own image (no window,
  nothing on the desktop); `--wide` for widescreen.
- `--dump-3d` writes `fNNNNN.pic` with each shot: the Real3D memories
  (culling, display list, polygon RAM, both texture sheets) and the tile
  generator's. `--from-3d F.pic --gpu` draws that frame again in under a
  second, without running the game: the way to work on the renderer.
  `.pic` files hold game data: local only, never shared.
- `--variants`: with each GPU shot also every viewport alone (`_vpN`) and
  one with back faces kept (`_nocull`); prints per viewport the priority,
  rectangle, triangle counts and view-space depth range.
- Renderer debug switches (environment): `M3_ONLY_VP=n`, `M3_NO_CULL`,
  `M3_FULL_LIGHT`, `M3_SKIP_TEX=hex,..` (leave out polygons by our `tex0`),
  `M3_DUMP_VP=n` (print viewport n's culling nodes and polygon headers),
  `M3_CLEAR_MAGENTA` (where nothing is drawn), `M3_NO_LAYERS` (3D alone),
  `M3_NEAR=z`, `M3_DEPTH_STRICT`, `M3_NO_FOG`, `M3_SUN_MAME`.
  Tile layers: `M3_LAYERS=1` with `--from-3d` also writes each layer alone
  (`_layerN`; `M3_LAYERS=2/3/5` = draw_one's debug bits + 1: ignore the
  enable, the stencil, transparency), `M3_MASK_MAME` (MAME's stencil bit
  order), `M3_PRINT_SCROLL`.
- `--pc-hist F`: from frame F, where the CPU is at each run slice's end
  (the 16 commonest PCs; section 7).
- `--wav FILE`: the mixed sound (sound board + DSB2, 44.1 kHz stereo).
  `M3_LOG_DSB` prints the DSB2's play / stop commands; the summary has a
  DSB2 line (serial bytes, plays, stops, MPEG frames, the last stream).
- `--break` stops at PC (optionally when register N >= HEX) and prints the
  registers; `--watch` prints them each time (up to 40) and goes on. With
  `--dump-ram` the RAM can then be read (big-endian), e.g. to walk the stack
  (back chain at `0(r1)`, saved LR at `4(back)`). Quote the argument: `>` is
  the shell's. With a break set every instruction runs in the interpreter
  (the stop is exact; the summary says 0% translated). The summary's frame
  count and speed are of the frames run (fixed 2026-12-17: a break at frame
  268 of `--frames 2700` printed "2700 frames", the speed ten times too
  high).
- The summary lists unmapped 64 KB pages with the first address and PC.
- Speed: see sections 7 and 8 (the recompiler is on unless `M3_NO_JIT`).
- `recompiler:` line in the summary: the share of instructions run
  translated, blocks asked / ready / dropped, invalidations, blocks from the
  cache, compile seconds, and why the rest ran in the interpreter (after a
  stop, untranslated, cold = not compiled yet, no room before the slice's
  end or DEC).

**Study tools that keep answers short** (2026-12-02): `core/tools/dev/fn.py
ADDR` runs a game to a frame once (RAM kept in `out/ram/`), prints one
routine (at most 0x400 bytes, via MAME's `unidasm`) and every relative
`b`/`bl` to it; `core/tools/dev/crom_touch.py` sums up `M3_CROM_LOG`'s pages by
frame range; `tools/dev/program_map.csv` keeps what is known of the
programs (addresses, our notes, status guess / seen / checked). The
procedures are skills in `.claude/skills/` (`study-routine`,
`check-exact`, `mame-reference`); commands by area in `.claude/rules/`.

## 5. The picture (stage 3; `core/src/core/video/scene.*`, `vk_renderer.*`, `src/main.cpp`)

SegaBassNative's renderer (its TECHNICAL.md 8 has the Real3D formats, from
MAME, and its own findings) with what Step 1.5+ / Daytona 2 needs:

#### Step-dependent formats

- **Step-dependent formats** (MAME `draw_block`, `render_one`): culling
  nodes are two words longer from Step 1.5 (word offset 0, not 2); vertex
  positions are **13.11** fixed point from Step 1.5 (17.7 on Step 1.0).
  `Real3D::step` carries the board's step to the walker. Without these the
  attract showed no 3D at all.

#### The near plane at 0.001

- **The near plane at 0.001** (was 1.0): Daytona 2's cockpit view puts the
  dashboard, wheel and pillars 0.07-0.4 units from the eye; with 1.0 they
  were clipped and the car's outer shell showed black from inside. Found
  with `--variants` (two viewports of ~1000 triangles drew nothing; their
  depth range was -0.40..0.07) and `M3_NEAR`.

#### The frustum

- **The frustum: the clip planes' tangents, not half their angles**
  (2026-12-02; `Walker::viewport`). Viewport words 12-19 are the four
  side planes' normals (x or y, z); the side's tangent at unit depth is
  their ratio (w12/w13, w16/-w17, w14/w15, w18/-w19), and words 8-9 hold
  the same as 1/(left+right) and 1/(top+bottom) (10-11: the centre; not
  always 0.5: see "Off-centre frustums" below). MAME takes atan2 of each normal and then the
  tangent of half that angle; for the 40-degree full-screen views (tangent
  0.839 x 0.650) that drew all 3D 15% too wide and 9% too tall (narrow
  viewports barely change). Found from the course select's red corners
  (model 0x72e40b: four brackets around the origin, +-7.5 x 12.5, at x
  -22.1 / +21.7 for BEGINNER / MIX, depth 36): MAME and we put them
  1.19x too far from the screen's centre, off their cards; with the
  tangents they frame each card, and the attract's 3D wheel and pedals
  (TECHNICAL 11) sit in their 2D frames, the race's 3D rev dial on its
  2D dial and the 3D course map under its panel. Supermodel reads words
  8-11 to the same frustum. Every 3D picture is wider-angled than before.

#### Off-centre frustums

- **Off-centre frustums** (2026-12-09, the maintainer's report: AT/MT's
  AUTOMATIC badge doubled, "AUTOMATIC TIC"; `SceneViewport::cx`). The
  car select's and AT/MT's sub-rectangle viewports (each car, each
  plate: TECHNICAL 11 "Car select and AT/MT select spread") have unequal
  left and right tangents: AT/MT's 324-wide viewports at x 0 / 172 have
  l 0.42 r 0.68 / l 0.68 r 0.42, word 11 = 0.383 / 0.617 = l / (l + r),
  the place across the viewport straight ahead of the eye; car select's
  268-wide ones l 0.23 r 0.68 (0.254), the 368-wide l 0.68 r 0.57; while a
  car slides in, l or r even goes negative. We had drawn every viewport
  centred, so AT/MT's plates sat 37 px nearer the middle than their 2D
  labels and the red frame (a full-screen viewport, centred: it agreed
  with the labels), the plate's own "TIC" showing beside the label. Now
  the clip x is shifted by (l - r) / (l + r) (the vertex shader's x shift;
  the HUD spread's measures and the mirror's flip take it too): AT/MT's
  labels sit on their plates at 4:3 and 16:9; the car select's side
  plates and cars move out from the middle (EASY's plate centre 134 -> 68).
  Top and bottom were equal in every viewport of a 4200-frame run (PE and a
  Scud course) and all race viewports centred: races unchanged. MAME has
  the same fault (its label landed on the plate only because it applies
  the stale line scroll -22 doubled, below).
  - How it was found: MAME's snapshot (`ref/mame-snap/atmt`) had the label
    on the plate; ours 44 px left. Layer 1's line table there still held
    -22 from the car select (`M3_PRINT_LINES` now prints the word with
    "(off)" when bit 15 is clear), but AT/MT's register has line scroll
    off (0x80000000; car select 0x80008000), and Supermodel honours the
    bit: not the line scroll. `M3_PRINT_SPREAD` gave the plates' and the
    frame's x, `M3_PRINT_FRUSTUM` the tangents.

#### Back faces are culled only on opaque polygons

- **Back faces are culled only on opaque polygons** (MAME's rule,
  `header[6] & 0x800000`): the cockpit's windscreen glass (translucent) is
  seen from its back; culled, it was missing.

#### Culling node word 0 bit 0x80 resets the rotation

- **Culling node word 0 bit 0x80 resets the rotation**: after the node's
  own transform, the rotation goes back to the viewport's coordinate system,
  keeping position and per-axis scale (in our row-vector stack: the 3x3
  part becomes the diagonal of its row lengths). Daytona 2's hint panels
  and cockpit camera nodes use it; it moved the panels and made the cockpit
  shots match MAME's. Understood from Supermodel's New3D (read only, our
  own code); MAME lacks it.

#### Culling node word 2 bit 15: a texture offset

- **Culling node word 2 bit 15: a texture offset** for everything below
  the node (x cells bits 7-12, y cells bits 0-4, page flip bit 14, in
  32-texel cells, wrapping), and **word 0 bits 0x300 both set: node not
  drawn**. From the same reading of Supermodel; not yet seen to change a
  Daytona 2 picture. Not done from that reading: word 1 model scale (only
  renormalises lighting normals there; ours normalises anyway), LOD
  selection by distance and blending (we draw the first LOD, as MAME).
  **A LOD table's entries are models only when the node's child pointer
  has bit 24**; without it they are culling nodes to walk (Supermodel
  reads it so; found 2026-12-05 on Scud's MEDIUM, 13 such tables there,
  TECHNICAL 15 "MEDIUM's face"). Of a node table we walk the first entry
  with bit 24 (the nearest level in use), else the last. Before, every
  entry was drawn as a model, so those subtrees were lost.
- Checked with `cab603_headless --gpu` against MAME's snapshots
  (`ref/mame-snap/pe2`), frame for frame through the attract: the race
  demo (grid, cones, the red car, INTERNATIONAL SPEEDWAY, the crash with
  smoke, the fire), the cockpit views (dashboard, gauges, wheel, glove,
  windscreen reflection), the SEGA logo, the title, the play demo, the
  RANKING tables. Ours draws the smoke and some billboards MAME shows as
  grey squares or blank.

#### The tile generator's stencil (per-line column mask at `0xF7000`)

- **The tile generator's stencil (per-line column mask at `0xF7000`):
  bit 15 is the leftmost 32-pixel column, bit 0 the rightmost.** MAME has
  it the other way round (bit 0 = left; its comment cites Daytona 2's attract
  as the test), and so did our copy. Found on the play demo's hint panel
  (TIPS TO WIN): text cut at x 128-159, a stray bracket, grey boxes where
  the HANDLE and BRAKE/ACCEL boxes go (MAME the same). Layer by layer
  (`M3_LAYERS`) both layers were complete; the text rows' mask `8011` read
  from bit 15 gives the text layer columns 1-10 and 12-14, exactly the
  sentence and its bracket, and the border rows' `fff1` gives the frame
  layer columns 0-11, exactly the frame. Checked the other way too
  (`M3_MASK_MAME`): MAME's order breaks COURSE SELECT ("COU  E SELECT", as
  our stage 2 shots had it), CAR SELECT, the race HUD's lap counter and the
  "/40" under the position; ours draws all of them whole. Scud Race Plus
  (Step 1.5) agrees: its attract's AM2 badge fits our order exactly and is
  lost in MAME's (TECHNICAL 14). SegaBassNative
  (Step 1.0) now reads it this way too (2026-12-15); Bass never shows a
  lopsided mask (none in 20000 frames), so it is not seen there.
- A race played by script (`--press 700:coin,800:start,1000-1010:gas,
  1300-1310:gas,1500-1510:gas,1700-4200:gas`): COURSE SELECT, CAR SELECT,
  the AT/MT choice, GENTLEMEN START YOUR ENGINES, the rolling start (AUTO
  DRIVE), BEGINNER with the HUD (speed, tachometer, position, lap times,
  map, CONDITION), lap 2, BEST LAP, TIME EXTENSION, the car into the wall
  (no steering). Not compared with MAME frame by frame yet.

#### Texture filtering at a texture's edge

- **Texture filtering at a texture's edge** (the maintainer's 780M PC report: a
  vertical seam in the beginner course's sky, `out/sky`, frame 3300): the
  sky is panels side by side, and our bilinear filter (texel centres on
  whole numbers, neighbours wrapped round the texture) drew the last
  half-texel of each panel from the texture's other edge: a one-pixel
  line, and the clouds half a texel off across the join. Now (`model.frag`)
  texel centres are at +0.5, and the filter blends across a texture's U
  (V) edge only when the polygon header's word 3 bit 7 (bit 6) is set;
  else a pixel in the straddling pair takes the nearer texel on its own
  side (Supermodel's reading, read only: repeat/mirror against
  repeat-clamp/mirror-clamp; MAME reads bit 7 as colour modulation too,
  which is kept). Flags bits 13/14 in `SceneVertex`. The line is gone and
  the clouds go on across; checked on a race, car select, rolling start
  and the play demo (no new seams).

#### Open

- **Open**: MAME's windscreen reflection is stronger than ours. Why
  (2026-12-05): the glass (format 0, translucency 16/32, translucency mode
  0) is drawn by MAME at its texels' 1-bit alpha only (its textured
  translucent path ignores the polygon's translucency), so MAME's glass
  is opaque; Supermodel blends it at the polygon's 16/32 as we do. Kept
  (the maintainer, 2026-12-14, on the in-car view's swirl: fine as
  Supermodel draws it).

#### Contour depth

- **Contour depth** (2026-12-05; the maintainer's report: in the attract, near
  the end, cars drawn in front of a stand or fence near the camera). At
  attract frames ~3690-3760 the camera looks through a wire fence past a
  pillar at two cars; the cars covered both. The fence and pillar (vp 1,
  1.2 units away) are contour polygons whose translucency mode uses the
  texture's alpha, so they went to our translucent pass, which writes no
  depth; the cars (vp 3, same priority, 12.9 units) drawn after them won.
  MAME's contour drawing writes depth for every pixel passing the alpha
  test, wherever the polygon is queued. Now each viewport's translucent
  contour triangles are drawn first with a pipeline that blends and
  writes depth (`pipe_alpha_z`; `vk_renderer.cpp`), the other translucent
  ones after as before. Seen: wires over the cars, the pillar in front.
  24 frames (PE, BotE, Scud attract / selects / races) pixel-identical.

#### Depth ties

- **Depth ties** (2026-12-05; the maintainer's report: the tutorial after the
  first attract, "TIPS TO WIN", shows no gas / brake in its red and green
  bars). The panel's frame is tile layer 1; inside it everything is 3D in
  a priority-3 viewport: a grey box (model 0x409ddc, node 0x05cf1c, colour
  3f3f3f) and the two bars (0x3fa4ec green, 0x3fa503 red; their y scale is
  the pedal), all at z -22. The display list holds the bars **before** the
  box; with our ">=" depth test the later box won the tie and hid them.
  A strict ">" (`M3_DEPTH_STRICT`) shows the bars but loses the player's
  car's damage scratches, drawn after the body in the same model at the
  same depth (no "layered" bit, header word 6 bit 3, on either). So: ties
  go to the later polygon inside a model and to the earlier model between
  models: each viewport's opaque models are uploaded last to first, each
  model's polygons in their own order (`vk_renderer.cpp`;
  `inst_opaque_at` for the backdrop's second draw). Neither MAME (its
  "<=" tie rule; its tile layers broken there) nor Supermodel (">=") was
  seen to show the bars; the game's own order says the bars go on top.
  Seen: the green bar follows the demo's gas (frames 4500-6000). 31
  frames (PE, BotE, Scud) pixel-identical.

#### Decals: the 4-bit formats under contour

- **Decals: the 4-bit formats under contour** (2026-12-05; the maintainer's
  report "the AI cars' textures miss some detail"). The AI cars' sponsor
  names (Vantage Ground, Kenny's Burgers, Evangeline...) were scrambled
  or missing, the wrong name on the wrong car, in the attract and races.
  Found by the attract at frame 1850 against MAME (frame for frame) and
  the maintainer's video of another port (as a picture): texture RAM held the
  names right (page 1 from (128, 768): one 4-bit picture per nibble of
  each texel), so the decoding was wrong. The decals are contour
  (alpha-tested, header word 6 bit 31) polygons in formats 1-4. Our
  reading, checked against Supermodel's (read only): formats 1-4 take
  one byte of the texel, a luminance and an alpha nibble (1 low byte,
  luminance low; 2 low byte, alpha low; 3 high byte, luminance low; 4
  high byte, alpha low: 2 was MAME's copy of 1); **with contour only
  the luminance nibble counts, 15 being see-through** (the other nibble
  is another decal, so its "alpha" cut the wrong shapes). Two more
  fields make the colours: **header word 6's top byte 2 inverts the
  texture** (Supermodel's reading; the decals' black-on-white names come
  out white on clear), and **contour polygons are always tinted by the
  polygon's colour** (MAME's contour path does so; others only with word
  3 bit 7, kept), which makes "Vantage Ground" blue, "Kenny's Burgers"
  yellow, as in the video. Supermodel tints every textured polygon:
  **the default since 2026-12-05 (the maintainer's choice after the
  comparisons below); `--mame-tint` (cab603, cab603_headless) gives MAME's rule**.
  Tried, it greyed the grandstand's fence, which MAME draws light, and
  the extinguisher spray (MAME draws no spray to compare: a grey
  square). Side by side: `out/tint_compare.png` (local);
  20 more frames (PE, BotE, Scud: selects unchanged; races: the
  fences, stands, some road and the spray darker) in `out/tint/`. `model.frag` `decode`, flag bit
  26 (inverted); `scene.cpp`. Checked: 19 pictures (PE attract and race,
  BotE and Scud races) against the last commit: only the AI cars'
  decals change; BotE / Scud race frames unchanged or by a car's decal.

`build/cab603` (src/main.cpp, ours): the game in an SDL3 window with the
renderer, sound, the player's controls (section 9; F9 widescreen, F11
fullscreen, F12 picture, Esc quit are fixed), `--save DIR`, `--frames`,
`--press`, `--shot-at`, `--controllers`. Widescreen on by default. No menu
yet (stage 7).

#### Translucent polygons after every viewport's opaque ones

- **Translucent polygons after every viewport's opaque ones** (2026-12-08;
  the maintainer's bug 9: in the tutorial after the attract, the driver's arms
  and the black cabin floor drawn over the player's rear glass, not
  behind it). `M3_PICK` on the glass (`out/g9`, attract frame 4800): the
  glass (model 0x0e1ce, texture 0x109014, 16/32 translucent, depth 2.9)
  is in viewport 9 with the body; the driver (depth 4.2) is in viewport
  10, the same priority. We drew each viewport's opaque then translucent
  polygons before the next viewport, so the driver came after the glass,
  which writes no depth, and covered it. Supermodel (`New3D.cpp`, read
  only) draws a priority's opaque polygons of every viewport, then its
  translucent ones. Ours now does the same in three passes per priority
  (`vk_renderer.cpp`): every viewport's opaque, then every viewport's
  translucent contour polygons (they write depth, "Contour depth"), then
  the other translucent ones; within a pass the viewports in their order.
  Checked against the build before on 19 frames (PE attract / tutorial /
  race start, BotE race, Scud races; `magick compare -fuzz 3%`): changes
  only where a translucent polygon lay over a later viewport's opaque one:
  PE's cabins behind the glass, and BotE's dome trees (viewport 4, depth
  286) now in front of a cliff (viewport 6, depth 367) that was painted
  over them before. The attract's cockpit frame 3000 is pixel-identical.

#### Translucency layers

- **Translucency layers** (2026-12-08; the maintainer's report after bug 9: the
  player car's black floor still shows through the rear window at times).
  Seen headless (PE tutorial `out/g9` 4950 / 5850 / 6300 / 7200, Scud
  MEDIUM race 6116): a black patch inside the rear glass. `M3_PICK` there
  (attract 6300, 239,260): the glass (tex0 0x109014, depth 2.9), the
  cabin floor (0x1002cb, 5.2) and between them at 5.1 **the game's own
  shadow under the car** (72 vertices, tex0 0x1ec812, translucent dark):
  the shadow lies just above the cabin floor, so seen through the glass
  it blackened the floor.
- **Why the board does not show it** (Supermodel `New3D.cpp`,
  `R3DFrameBuffers.cpp`, `R3DShaderCommon.h`, read only): translucent
  polygons go to one of two layers by polygon header word 6 bit 17
  ("translucency pattern select"); each layer is drawn with depth test and
  depth writes on and no blending, so in a layer only the nearest
  translucent polygon of a pixel is kept; the two layers are then laid
  over the opaque picture. The glass and the shadow both have the bit
  (word 6 0x006b8000, 0x047f8781): the glass hides the shadow.
- **Ours** (`scene.cpp` flags bit 29 = that bit, translucent only;
  `vk_renderer.cpp`): each viewport's translucent triangles go contour /
  layer 0 / layer 1; per priority, after the opaque pass, the contour pass
  and layer 0 (blended as before), layer 1 is drawn twice: depth only
  (`pipe_alpha_depth`, every viewport's of the priority), then its colour
  with the usual blending pipeline, whose depth test (>=) now passes only
  the nearest (`invariant gl_Position` in `model.vert` so both passes
  agree). Layer 0 keeps blending every polygon (the board keeps its
  nearest too, but a second depth pass would need the opaque depth again;
  not needed so far). `M3_TRANS_LAYERS=0` (debug): as before.
- **Checked** (headless, rule off / on, `magick compare -fuzz 2%`): the
  patches gone (tutorial 4950-7200, MEDIUM 6116), the cabin seen grey
  through the glass; other changes under 0.2% of a picture (PE attract /
  races: the player car's glass, skid marks); Scud's own frames (pack runs
  c0 / c2 / c4) and MEDIUM's grafted race 6514-6619 unchanged or nearly.
  The window starts and runs. Not checked: the 780M PC.

#### Translucency layers: layer 0 too

- **Translucency layers: layer 0 too** (2026-12-14; the maintainer, on the
  780M PC: on the attract's last corner the cars still show in front of
  the white fence rail and netting right in front of the camera). Not
  "Contour depth" again: at frames ~3720-3750 the rail (viewport 1, 2.1
  units away, tex0 0x0e9838, texture alpha, word 6 bit 17 clear: layer 0)
  is translucent, not contour, so it wrote no depth; the cars behind it
  (viewports 3 and 8, ~60 units) are opaque and covered, but their
  translucent parts, drawn after it, were blended over it: the shadows
  under them (tex0 0x1ec812, layer 1), a black 7f000000 polygon (layer
  0) and the AI cars' glass ("The AI cars' windows", layer 1). MAME
  (frame for frame here, `ref/mame-snap/fen`) shows none of them through
  the rail.
- **The board** (Supermodel `New3D.cpp`, read only): each translucent
  layer is drawn from the opaque depth with depth writes, its nearest
  polygon per pixel kept, layer 0 as well as layer 1. **Ours now**: per
  priority, after the contour pass, layer 0 gets a depth-only pass too
  and then its colour where that depth is met; layer 1 after it as
  before, now tested against layer 0's nearest as well (so the glass and
  shadows behind the rail stay behind it). Layer 0's depth pass counts
  only **its nearly solid texels (alpha >= 0.75**, `pipe_alpha_depth0`,
  model.frag's `DEPTH_ALPHA` specialization constant): with every texel
  (1/32 up), as layer 1, the soft fire, smoke and extinguisher spray of
  the attract's crash hid each other and thinned out; at 0.75 the fire
  keeps its look and the spray is cut only behind solid flames.
  `M3_LAYER0_ALL=1` (debug): layer 0 blended whole, as before;
  `M3_LAYER0_ALPHA=a`: the threshold.
- **Checked** (headless, old against new, `compare -fuzz 3%`): the 80
  attract frames 50-4000: 29 identical; changes in the crash's fire and
  smoke (2450-2950, up to 1700 pixels of 190000) and the fence (3700-3800):
  at 3740 the rail now hides the cars' glass and shadows as MAME's does
  (MAME still shows the skid marks faintly through it: it blends every
  translucent polygon). PE race (21 frames): sparks behind sparks
  hidden. Scud (32 frames of a pack run): 12 identical; the Hornet's
  rear window shows less glare (only its nearest layer-0 glass kept),
  sparks. Not checked: the 780M PC.

#### The AI cars' windows

- **The AI cars' windows** (2026-12-08; the maintainer's bug 8: the AI cars' rear
  windows look opaque, no reflection, where the player's are glass). Not a
  fault of ours: the game draws the AI cars with models of their own (the
  program picks one per car by distance, car +0x108; not a Real3D LOD
  table: `M3_PRINT_LOD`), and even the nearest (e.g. VROM 0x13cf42, 1296
  vertices) has plain windows: untextured polygons, colour 997f7f,
  translucency 26/32, header word 6 0x006a8000 (0x006b8000 unlit, the far
  models 0x2bf734 ..), over a dark cabin and opaque dark struts (191919).
  The player's car has its glass as a model of its own (PE 0x0e1ce, BotE
  0x017b48): texture 0x109014 (page 1, 128 x 128 at x 640, y 0; the same
  in PE and BotE races), white, 16/32, header word 6 0x04428420, specular
  (shininess 1, coefficient 38). As the maintainer asked, ours draws the AI
  glass as the player's (`scene.cpp`, Step 2.x boards only): that texture,
  translucency and shine; the AI models have no texture coordinates there,
  so the texture is laid flat in model space, 70 texels a unit
  (`AI_GLASS_TEXELS`), across x and z for the rear and front windows and
  along z and y for the side ones, centred on model 0x13cf42's windows so
  no window crosses the texture's wrap. `M3_AI_GLASS=0`: the original.
  Seen at 4x (attract frame 6750's white car side on, the race start's
  blue car from behind): the sky reflection on the rear and side glass,
  the cabin faintly behind. Not compared with an arcade.

### 5a. The window's threads (`src/main.cpp`)

#### The game thread

- **The game thread** runs board frames at 57.52 Hz (sleeping when ahead,
  dropping time when 0.25 s behind), copies the keyboard's inputs in (the
  `--press` script over them), hands the 3D scene to the scene thread when a
  display list has ended (below; a pooled `shared_ptr<Scene>`, reused once
  nobody holds it),
  queues the sound, copies the texture sheets (8 MB) under a lock when the
  game changed them (111 times in a 3000-frame race), copies the tile
  memories (`TileMem`, 1.2 MB) and publishes through a triple buffer.

#### The main thread

- **The main thread** polls events and keys, takes the newest frame (none
  new: waits 1 ms), draws the tile layers from the copy
  (`TileGen::draw(TileSrc, ...)`), and has the renderer draw and present
  (`VkRenderer::draw(scene, sheet0, sheet1, changed, ui)`).

#### The tile layers, faster

- **The tile layers, faster** (pixel-identical: 21 race frames and four
  2D-heavy attract frames compared with the old drawing): the palette made
  into an RGBA table once per draw, each 8-pixel tile's word and pattern
  row fetched once, rows with an empty stencil skipped. ~8 ms -> ~2.2 ms a
  picture at 960x540 on this laptop.

#### Measured

- **Measured** (this laptop, 2 cores / 4 threads, a 3000-frame scripted
  race at 960x540): one thread 85%; two threads 84-90%: the game thread is
  the limit (board ~14 ms a frame with sound, scene ~3 ms, against 17.4).
  Headless, one thread: 127% with sound, 139% without (`--press` race).
  The board's time is the PowerPC interpreter: stage 5.

#### The scene thread (2026-12-11, Android phase 5b)

- **The 3D scene is built on a thread of its own** (`scene`; `src/main.cpp`).
  At a display list's end the game thread fills the `Scene`'s own fields
  from the board (dome, objects, toy cars, mirror, lap board), as before.
  It brings a copy of the Real3D's memories up to date and leaves both in
  a one-job mailbox; a newer job replaces one not yet taken. The scene
  thread builds the scene, and the game thread publishes the newest built
  one with each frame's tiles. So the 3D trails the 2D layers by one board
  frame (17 ms; not seen in the pictures compared). `M3_SCENE_INLINE=1`
  builds on the game thread as before.
- **Only the changed pages are copied**: `Real3D` keeps a stamp per 4 KB
  page of culling RAM, display list RAM and polygon RAM, set at the board's
  four write places (the CPU's writes at 0x8e / 0x98, the DMA to 0x8c /
  0x8e / 0x98; `power_on` stamps all). `Real3D::scene_copy()` is a copy
  without texture memories; `refresh_from(live)` copies the pages whose
  stamps differ and raises the live stamp, so later writes differ from
  every copy. Copies come from a pool (free when nobody else holds them).
  The board never reads the stamps: the recompiler is still exact
  (`jit_exact.sh 3000`).
- **Measured on this laptop** (PE BEGINNER race with the autopilot): ~100 KB
  copied a frame (422 MB over 4200 frames), which is 0.2 s of the game
  thread in all, against 13.8 s of scene building there before.
- **At the board's restart** (power on, another set) the game thread waits
  for the scene thread to be idle and drops its job and its newest scene.

#### Profiling

- **Profiling** (no perf here): gprof from `build-prof/` (CLAUDE.md), and
  `cab603_headless --insn-hist FRAME` (the PC every 1009 instructions run, by
  256-byte block). A race runs ~790k PowerPC instructions a frame after
  the poll skip; ~88% of the time is the interpreter (fetch, `step`,
  `tick`). The game reads the RTC often: `localtime_r` on every read was
  2.6%; now worked out once per second (race headless 139% -> 152%,
  no sound).
- The interpreter loop: `tick(1)` inline (no division), fetch through the
  last page used (checked against the page table), debug hooks behind one
  flag, the last poll-loop verdict cached: 152% -> 155% only. Checked
  exact: PC file and RAM equal with and without the poll skip and against
  the previous build (1200 frames). Most of the cost is decoding and
  dispatching each instruction (~12 ns each here): the next big step is
  pre-decoded blocks or the recompiler.
- `cab603 --unthrottled`: game frames as fast as they run (tests).

### 5b. Motion smoothing (stage 8; `scene_between` in `core/src/core/video/scene.cpp`, `src/main.cpp`)

The board makes 57.52 pictures a second; screens refresh at 60, 120, 144 Hz.

#### Each model drawn is an instance

- **Each model drawn is an instance** (`Scene::instances`): a key (the
  viewport's address and priority, the culling node holding the model, the
  model's address), its model-to-view matrix, its vertex ranges. Between
  consecutive scenes the keys match almost wholly (race: 1912 of 1936,
  1816 of 1836; attract 26/26, 107/107): the game keeps its culling nodes
  in place from frame to frame, so the node address identifies an object.
  A key drawn more than once is matched to the nearest untaken instance
  of that key in the earlier scene (view-space translation, up to 64
  looked at; was: in turn, which slid Scud BEGINNER DAY's bridge lamps
  across the road, TECHNICAL 15 "The bridge lamps").

#### A picture a fraction t from scene A to B

- **A picture a fraction t from scene A to B**: each instance of B found in
  A has its vertices (already in view space) moved by inverse(M_B) *
  lerp(M_A, M_B, t) (row vectors); new instances stay as in B. Lighting,
  colours, textures and the viewports are B's. A jump (translation changed
  by over 35% of its distance from the eye) is not moved; when over half a
  viewport's matched instances jump (a camera cut) the whole viewport is
  drawn as B.

#### A part that only turned too far

- **A part that only turned too far** (the 3x3 part changed by over 35%,
  the translation not: the tyres, which spin up to ~250 degrees a frame at
  race speed, about their own x axis, their place steady on the car) keeps
  B's rotation and still has its place moved (lerp of the translation).
  Before 2026-12-02 these were drawn as B while their car was drawn part
  way: the tyre sat up to a frame's motion off its car, over the body's sill
  (the maintainer's report: "wheels drew in front of the car body in parts").
  Found with `M3_SMOOTH_T=0.5` against the binary before, attract race
  frame 2060 (`M3_PRINT_SMOOTH` counts them: 11-31 a race frame, ~1.5% of
  instances; the player car's four tyres among them). The tyre's doubled
  lower edge is the game's (in the plain frames too). The plain (unsmoothed)
  attract race was compared with MAME snapshots every 10-20 frames, 1350-3600
  (`ref/mame-snap/wh*`): the cars' wheels and bodies agree everywhere (the
  close-up's black wheel well above the tyre is in MAME too). That attract
  ran frame for frame with ours there (same frame numbers), unlike race runs.
  Duplicate keys matched in turn were checked against the nearest of the
  same key over the attract: no wrong match that escapes the jump test. Checked with `cab603_headless`
  `M3_SMOOTH_T` (debug: shots drawn that fraction from the scene before):
  t=0 draws the frame before (differences only at sub-pixel edges, the 2D
  and the tyres' spin), t=0.5 in between, no cracks between a car's parts.

#### Shards in the road

- **Shards in the road: new instances placed by the camera's motion
  (fixed 2026-12-04)**: the maintainer saw thin pieces of road flicker out for a
  moment (see-through), first in Scud Race Plus on the 780M PC, then on Scud's
  courses in Daytona 2. Cause: an instance **new** in a scene (no key match
  in the one before: a road section come into the list, a pack sample
  switched, a level of detail) or **jumped** was drawn at the new frame's
  place while its matched neighbours were drawn part way, so the road
  parted for one refresh. Reproduced headless on Scud's MEDIUM in Daytona 2
  (`--scud-course 1 --drive 2900`, `M3_SMOOTH_T=0.5`, shots every 20
  frames 4000-5200): blue bars of sky across the road at 4160, 4940, 5060
  (up to 2% of the picture). Fix (`scene_between`): for still scenery
  inv(M_B) * M_A is the camera's motion, the same for every instance of a
  viewport whatever its own matrix; the commonest one among a viewport's
  matched instances (sampled ~32, tolerance 2e-3; used only when over half
  agree) gives each new or jumped instance its place in the frame before
  (M_B * K), and it is then moved part way like the rest. With it those
  frames are whole. A moving object that is new lags only a fraction of its
  own frame's motion. Scud Race Plus's own race (EXPERT start, 3400-4400):
  only the torches' fire differs (animated, new instances each frame);
  there were no road gaps in that stretch either way. `M3_PRINT_SMOOTH`
  counts the placed (4-264 a frame on MEDIUM); `M3_SMOOTH_NO_PLACE`
  (debug) draws them as before. Not seen in the window (smoothing is off
  with `--unthrottled`); the maintainer checks on the 780M PC.

#### Smoothing: the player car's wheels swapped

- **Smoothing: the player car's wheels swapped** (2026-12-14; the
  maintainer: in the attract, just after the green flag, the player car
  seen from the side in the pack has a wheel drawn wrong, "in front of
  the body", flickering on and off). Seen in the window with the
  maintainer's saves (frames 1687-1716, the yellow #41 beside #32 and
  #31): a second tyre beside the front wheel in about half the pictures;
  none with smoothing off. Headless, PE attract with MAME's SINGLE EEPROM
  (`M3_SMOOTH_T=0.5`, frames 1730-1770): the same at 1730.
- **Why**: the player car's wheels are one model per side (keys
  0x99d4f1e4 / 0x99d4f1d0 in viewport 8, the body 0x99d287.. once), two
  instances each, front and rear. `scene_between` matched a key's
  instances to the previous frame's by nearest place on the screen; with
  the camera passing the car that put the front wheel with the rear one
  (`M3_PRINT_SMOOTH_FAR`: "2.8 in the world", one wheelbase, under the
  12-unit unpairing limit), and the in-between picture drew a wheel
  between the axles. Its rotation is the new frame's (it turns too fast:
  "A part that only turned too far"), so it looked like a second tyre.
- **Now**: after the first matching, each key drawn 2-8 times in both
  frames is matched again by where each instance would have been in the
  frame before moving with the nearest thing drawn once in both frames
  within 4 units (the car's body): its prev matrix predicted as cur x
  inv(body cur) x body prev, the group's prev instances handed out nearest
  first. No such neighbour: as before. `M3_SMOOTH_NO_REMATCH=1` (debug):
  the old matching; `M3_PRINT_SMOOTH_VP=N` (debug): each instance of
  viewport N, matched or not, turned, whether its viewport has a camera
  motion. Cost (`M3_PRINT_SMOOTH`): ~0.5 ms of ~1.8 ms a picture's
  smoothing on this laptop (2025 instances: sorted key lists, a scan of
  the ~1850 once-drawn places for ~80 repeated instances).
- **Checked**: the window with the maintainer's saves, 1687-1716: the
  wheels whole in every shot; headless 1730-1770 every 2nd frame; the
  attract 1300-4000 every 100 frames against `M3_SMOOTH_NO_REMATCH`: 24
  of 28 pictures identical, the other 4 differ only at the player car's
  wheels. Not checked: the 780M PC, Scud's packs (their repeated lamps
  have still neighbours: the prediction is then the camera's motion).

#### When

- **When** (the window, `Settings::smooth`, "Smooth motion", on by
  default; off with `--unthrottled` and `M3_NO_SMOOTH`, debug): the picture
  thread keeps the last three different scenes with the time each was
  handed over, draws at every refresh (FIFO present), and shows the moment
  one frame (1/57.52 s) before now, between the two scenes either side of
  it. The 2D layers are drawn only when a new frame comes. Measured
  (`M3_PRINT_SMOOTH_T`, debug; this laptop at 60 Hz, attract race, 1145
  presents): the shown game time per present against 16.7 ms had sd 6.3 ms
  without smoothing (the 57.5/60 beat: a repeated or skipped frame) and
  3.0 ms with it (the draw-time clock itself jitters ~2.3 ms). Timing by
  the arcade's clock instead (the time a frame was due) was worse here
  (the board runs up to 90 ms behind it on this laptop during the boot's
  compiling) unless 35-60 ms late. The cost: about a frame of delay; the
  board's speed unchanged (same late frames with it on or off).
- Not checked: a 120/144 Hz screen (none here), the 780M PC.

### 5c. A modern look, kept close to the arcade (Settings; `model.frag`)

The maintainer's 780M PC report asked for better lighting and a more HD picture,
"not crazy". Each step is a Settings choice beside the arcade's look.

#### Lighting: Enhanced

- **Lighting: Enhanced** (`Settings::lighting` 1, the default;
  `RenderSettings::lighting`, `M3_LIGHTING=0|1` debug). Before (Arcade,
  0): the sun's diffuse light worked out at the vertices and interpolated,
  no specular, as MAME draws it. Enhanced: the same light per pixel from
  the interpolated normal (`SceneVertex::normal`, view space; rotated too
  by motion smoothing), and the **Real3D's own specular highlight**,
  which MAME lacks and our walker ignored. The polygon header holds it
  (fields as Supermodel's New3D reads them, read only, our own code):
  word 0 bit 7 turns it on (the same bit makes fixed shading's value
  unsigned, as we already had), word 0 bits 26-31 the coefficient
  (/63), word 6 bits 5-6 the shininess. Smooth-shaded polygons: max(N.L,
  0) to the power 8/16/32/64 times 1.6/1.6/2.4/3.2 by shininess;
  flat: the sun reflected about the face, its z (towards the eye); times
  the coefficient and the sun's intensity, added to the colour (on
  translucent polygons it raises the alpha too: glass shows the shine).
  Flags bits 15-25 in `SceneVertex` (specular, shininess, coefficient,
  lit by the sun, smooth). The diffuse light keeps our clamps (N.L >= 0;
  light at most 1). Seen: the cars' roofs, sides and headlights and the
  windscreens catch the sun (car select, rolling start, race, attract);
  track and scenery unchanged (no specular asked). Not compared with the
  real cabinet.

#### Textures: Smooth

- **Textures: Smooth** (`Settings::texture_filter` 1, the default;
  `M3_TEX_FILTER=0|1` debug). The arcade's filter is bilinear only, with
  no mipmaps (as MAME): far away, a pixel covers many texels, so the
  crowds, fences, grass and road stripes shimmer and break into dots.
  Mipmaps do not fit here: the sheets hold raw 16-bit texels whose format
  (and wrap/mirror) only the polygon says. So the shader measures the
  pixel's footprint in texels (`dFdx`/`dFdy` of the texel coordinates)
  and, past 1.25 texels, averages point samples spread over it (as many
  as its sides are long, at most 8 a side and 16 in all: a box filter),
  colours weighted by alpha; alpha-tested polygons keep the alpha test on
  the pixel's own bilinear sample. Seen (race, `out/lt` crops): the crowd
  less noisy, the fence wires joined, grass smooth; cars and near
  textures unchanged. Bilinear samples in the footprint looked the same
  and cost 4x. Timed (`cab603_headless` `M3_DRAW_REPEAT=N`, debug: N draws
  with read back; this laptop's HD 620, 1920x1080, race): 15.9 ms a
  picture arcade, 20.8 ms smooth (bilinear samples: 33.8); enhanced
  lighting +0.7 ms.

#### Textures: Sharp

- **Textures: Sharp** (`texture_filter` 2, `M3_TEX_FILTER=2`): Smooth, and
  where a texel covers 2 pixels or more (close cars, decals, the 3D HUD
  boards: at 1080p most near things) the texture upscaled in the shader:
  a Catmull-Rom bicubic over the 4x4 texels round the point (the 4 corner
  taps dropped, weights under 0.5%, each row renormalised), held within
  the nearest 2x2's range (no dark/bright rings), blended in from 2 to 3
  pixels a texel. Taps past an edge the polygon does not blend across are
  clamped to the nearer texel's own repeat (as the bilinear's rule): no
  seams (sky panels checked, `out/sky` f02400). Seen (`out/at3` f03300,
  `out/lt` f02000, `out/sky`, 1080p): the 41 on the car, Tinvalley and the
  sponsor decals, the POSITION digits crisper; no change far away. Gain
  mild: the art is painted and soft-edged, the steps of its edges stay.
  Cost on the HD 620, 1080p, 4x: 16.8 -> 32.1 ms (car select), 25.3 ->
  44.7 (race): the fetches themselves (the code untaken costs nothing;
  wrapping once a row/column instead of a tap gained nothing). Hence an
  option, not the default.
  **Tried, dropped**: an xBR level-1 pass (pixel-art corner cuts) on top:
  on this art it speckles soft outlines (the 41's shadow) and blots the
  road. **Not done, judged not worth it**: AI upscaling (ESRGAN-like) of
  decoded textures: nothing may ship, so it would run on the player's
  machine (a net, its weights, seconds a sheet), on textures the game
  uploads while it runs, decoded per polygon format into a stored RGBA
  copy (4 pages of 2048x2048 at 2x: 256 MB) beside the raw sheets.

#### Anti-aliasing

- **Anti-aliasing** (`Settings::msaa` 1/2/4/8, default 4;
  `RenderSettings::msaa`, `M3_MSAA=N` debug). The game's pass (layers, 3D,
  menus over the game) draws into a multisampled colour target, averaged
  into the picture at the pass's end (dynamic rendering's resolve), with
  a multisampled depth buffer; its pipelines are built at that sample
  count and built again when it changes (`set_output`; the menu's
  background pass stays single-sampled). The count is the most the GPU
  allows for colour and depth up to the one asked for. The 2D layers are
  unchanged (each pixel's samples alike). Alpha-tested polygons
  (fences, flags) are smoothed by **alpha to coverage** (opaque pipeline,
  multisampled only): the test against 0.97 becomes a coverage ramp about
  a pixel wide around it (`fwidth` of the alpha), the share of samples
  drawn; translucent ones keep the plain test. The fence wires soften a
  little (`out/lt` c7); no cost measured. Timed (as above, with smooth textures): off 20.6
  ms, 4x 26.0, 8x 37.5 a 1080p picture on the HD 620. Seen: the cars'
  outlines and the roll cage smooth; the HUD as before. Checked in the
  window: 2x from the settings file, then 4x/8x/off from the menu.

#### The headless tool's pictures

- **The headless tool's pictures** use `RenderSettings`' defaults: the
  enhanced look and 4x. `M3_LIGHTING=0 M3_TEX_FILTER=0 M3_MSAA=1` draws the
  arcade's (the look before stage 8's 5c, for comparisons with old shots).

### 5d. Lighting study (2026-12-07; the lighting plan Step 0)

The maintainer asked for darker tunnels and indoors, shadows and better cars. Step 0
found out what the games themselves do, on our board, against Supermodel.

#### Supermodel's picture can be captured

- **Supermodel's picture can be captured** (the window reads back black
  under GNOME Wayland): run it on a private rootful X server, `Xwayland :7
  -geometry 496x384 &`, then `DISPLAY=:7 WAYLAND_DISPLAY= SDL_VIDEODRIVER=x11
  ./supermodel ROMs/scudplus.zip -no-sound -no-dsb` and `magick import
  -display :7 -window root shot.png`. Our copy: `ref/supermodel/` (the
  binary, Config, Assets; ROMs links to `roms/`; never committed). Quit
  with SIGINT (`timeout -s INT`) or it saves no NVRAM. **SINGLE NVRAM**:
  Supermodel's `.nv` is a block file ("93C46" block: 64 words of EEPROM
  first, the same byte order as ours, at byte 131 of a fresh scudplus.nv;
  then "Backup RAM"); `ref/supermodel/scudplus-single.nv` is a fresh one
  with `ref/nv-ours/scudplus-single.bin` put in at 131: copy it to
  `NVRAM/scudplus.nv` before a run. No inputs (no keys are sent): only the
  attract, which runs in the same order as ours (SB, the Colosseum, the
  night race ~frames 7500-9600 / ~130-150 s in, rankings, title). For
  races the maintainer allowed a virtual pad (uinput): `core/tools/dev/vpad.py`, next
  bullet (it runs Supermodel in headless gamescope instead of Xwayland).
  Supermodel's default pad mapping: steering JOY1_XAXIS, gas JOY1_UP, brake
  JOY1_DOWN, START button 9, COIN button 10; our copy now has gas / brake on
  JOY1_YAXIS_NEG / _POS (analog) and no dead zones.

#### Driving Supermodel's races

- **Driving Supermodel's races** (2026-12-07; `core/tools/dev/vpad.py`, its
  header has the recipe). A uinput game pad of ours (plain ioctls; X / Y
  axes, 12 buttons from BTN_TRIGGER = SDL's button 0) with a timeline like
  `--press`; Supermodel runs inside `gamescope --backend headless` and
  pictures are `gamescopectl screenshot` (all current; GPU GL). Found on
  the way: (a) grabs of Supermodel on a rootful Xwayland are **stale** with
  the GPU's GL (8-9 of 20 grabs at 2/s differ, with or without vsync; pairs
  of shots 4-11 s apart came out identical) and llvmpipe runs it at ~1/3
  speed with half-drawn grabs; (b) Supermodel's UI inputs (screenshot, save
  / load state) do not fire from pad buttons (nothing written; game inputs
  on the same pad work), so no save states; (c) **Supermodel runs at 60 Hz
  unless `-true-hz`** (its race timer ran 4.3% ahead of ours, with or
  without `-no-vsync`); (d) its start-up varies by ~0.4 s a run: the clock
  starts at its "Extra Hardware:" line (stdout line-buffered), after which
  two runs agree to 0.03 s; (e) for the same presses its race starts ~17
  frames later than ours (timer 01"81-01"84 against our 02"11 at frame
  3000), so the steering, not the presses, is shifted (`--steer-shift 17`);
  (f) Scud's course-select gas press confirms with 1 s (the earlier "it
  does not confirm" was a stale grab). **Replaying our autopilot's lap**
  (`M3_DRIVE_LOG=FILE` on `cab603_headless --drive`: the wheel each frame)
  matches Supermodel for ~10 s of MEDIUM at full gas (frame 3500: 10"54 /
  10"88, then it leaves the road) and ~20 s at part throttle (`a1=A0` ours,
  `gas=0.627` on JOY1_YAXIS_NEG; frame 4000, then a wall; at that pace the
  time runs out before the checkpoint): open loop, the hall (~44 s in) is
  not reached. First matched pair, MEDIUM frame 3000 (the temple start,
  496x384, rows 60-310 grey mean): ours 63.5, Supermodel 66.4.

#### Viewport light along a course

- **Viewport light along a course** (`M3_PRINT_VPL=1`: every viewport's
  sun, intensity, ambient, fog and spotlight words; with `--make-scenery
  N`). Scud's intensity is 1.0 everywhere. MEDIUM's scenery ambient is
  0.502, 0.55-0.80 in a few places (not the indoor ones: 0.502 in the hall).
  **The cars' viewports (0x80015C..0x800244) keep ambient 0.6** (0.671 in
  one place), on BEGINNER NIGHT 0.6 throughout: **Scud does not darken its
  cars in tunnels or indoors**; darker cars there would be ours to add.

#### MEDIUM's hall

- **MEDIUM's hall** (the round carved hall; pack samples ~2880-3200):
  most sections are in 0x8003A0 (186-219 of them), the turning light
  ("pulsing light" in 15). Drawing Scud's own frames with every viewport
  given the steady 0x80032C's light (`M3_VP_LIGHT_FROM=80032c`, debug) =
  the graft's one light per sample: **no change** (top of the picture 61.9
  -> 62.0, 64.6 -> 64.6, 60.3 -> 57.3). So the pack's light choice is not
  why the graft's hall looks bright (the lighting plan's first guess was
  wrong). Comparing the graft's frames with Scud's at the "same" sample
  does not work: the cameras differ (Daytona's chase camera, the car's
  heading; sample 1959 is in the tunnel for Scud and past it for the
  graft), so place-by-place brightness swings both ways; over 15 places
  the lit/full-light ratio averages ~0.88 in both.

#### Supermodel's light rules we lack

- **Supermodel's light rules we lack** (its New3D shader, read only):
  (a) the light (sun x N.L + ambient) is capped at 1 only on Step 1.0
  boards: Step 1.5+ "drive brightness beyond 100%"; (b) on Step 1.5,
  polygons without lighting (header word 6 bit 16) are multiplied by 1.5,
  or with fixed shading by 1 + fixed shade + ambient. Tried as a debug
  switch (`M3_SM_LIGHT=1`; now the default for Step 1.5, next bullet): **Scud's night race comes close to Supermodel's**
  (attract frame 8000 against Supermodel's ~140 s: sky blue, road teal,
  buildings lit; ours was dull grey-green; Supermodel's road still a
  little brighter). MEDIUM's hall gets brighter with it (65.5 -> 79.3), so
  in Supermodel the arcade's hall is bright too. **The maintainer's decision
  (2026-12-07): follow Supermodel; the hall stays bright** (the designers'
  intent). (a) would also apply to Daytona 2
  (Step 2.1): not yet compared with Supermodel's Daytona.

#### Step 1.5+ light, made real

- **Step 1.5+ light, made real** (2026-12-07, the lighting plan Step 1;
  `scene.cpp` polygon walk, `model.frag` `light()`): for memories of a
  Step 1.5 board (Scud itself and Scud's packs drawn in Daytona: the pack
  keeps `step` 0x15) the light (sun x N.L + ambient) is no longer capped at
  1, per vertex and per pixel (vertex flag bit 27 tells the shader), and
  polygons without lighting are x1.5 (fixed shading: x(1 + fixed shade +
  ambient)), as Supermodel's New3D does (read, our own code). Daytona's own
  (Step 2.1: PE, BotE's dome, PE's cars on the graft) unchanged: identical
  pictures. `M3_SM_LIGHT=0` the old light, `=2` Step 2.x too (PE attract
  frame: grey 122.5 -> 123.5; not yet compared with Supermodel's Daytona).
  Checked against Supermodel's attract (`vpad.py` shots every 60 frames,
  no inputs; its attract keeps our timeline within ~50 frames): night race
  (ours f8500 / its f8510, rows 60-310 grey) **old 48, new 71, Supermodel
  75**; the airport (f9000 / f9050) **old 109, new 154, Supermodel 152**:
  the sky and road colours now agree; our planes a little whiter than
  Supermodel's. Grafted (enhanced light): MEDIUM's temple start 55 -> 63,
  its cliffs 132 -> 148, BEGINNER NIGHT 64 -> 100 and 59 -> 84. Not
  checked: Scud's own MEDIUM against `vpad.py`'s matched start; the
  window on the 780M PC. Also read there: Supermodel lets the sun's N.L go
  negative when a Mars mode word bit (0x40000) is set ("not used by
  Daytona"); not done by us.

#### The spotlight

- **The spotlight** (viewport words 0x1D-0x21; colour index word 0x20
  bits 11-13, 0 = off; MAME's notes, Supermodel draws it): Scud sets
  colour 6 (yellow) in 4-frame bursts (MEDIUM 5 bursts a lap, BEGINNER
  NIGHT 11), a 20-pixel ellipse, extent 200; size and place are set all
  the time with the colour off. PE sets colour 6 in a 110x57 viewport
  (0x8000AE) with sizes 0x14-0x7F growing (a flash). Small effects.

#### The spotlight drawn

- **The spotlight drawn** (2026-12-07, the lighting plan Step 1; `scene.cpp`
  viewport words, `vk_renderer.cpp` push constants (now 112 bytes),
  `model.frag` `spotlight()`; our code from MAME's word notes and
  Supermodel's rule, read only). The words: 0x1E / 0x1D the centre x / y
  (low 16 bits, signed 13.3, screen pixels from the top left) and the size
  (high 16 bits; the radius is 2047 / size pixels, so size 20 = ~102 px);
  0x21 the start depth's reciprocal (0x4E6E6B28 = 1e9: from the eye), 0x1F
  the extent; 0x20 bits 11-13 the colour (one bit each of R, G, B; 0 off).
  Per pixel: lobe = 1 - |(pixel - centre) / radius|^2 (0 outside), times 1
  to start + extent, beyond it 1 / (1 + beyond / (1 + extent))^2; colour x
  lobe is added to the light of lit polygons (sun or fixed shading: new
  vertex flag bit 28) in both lighting modes, capped at 1 unless the
  polygon's light is uncapped (Step 1.5, bit 27). The ellipse goes through
  the viewport's own 4:3 scale (kx, ky) about its centre, so it stays on
  the same thing in widescreen. **What the games use it for**: Scud's
  bursts are the **wall-scrape sparks** (yellow, extent 200, placed on the
  sparks; BEGINNER NIGHT pack run: 11 bursts, frames 3896-8095), and PE
  does the same in its own races (extent 200 at the sparks); PE's race
  also sets it during the start count (centre ~244,204, sizes 0x1C-0x7F
  pulsing, extent 2000; hardly visible behind the count's digits). Seen:
  Scud BEGINNER NIGHT frame 3897 (the wall and road yellow round the
  sparks, widescreen too); PE race frames 4000-4100 (count) and 4380 (a
  scrape): small changes only (54x63 px at 4380). Spot-on-fog (0x20 bits
  8-10) not drawn (Supermodel: only for ECA). Approved by the maintainer on
  the 780M PC (2026-12-10). Cost: none measured (17.09
  against 17.02 ms, 1920x1080). `M3_NO_SPOT=1` not drawn (debug);
  `M3_PRINT_VPL` in a pack run now prints `frame N` lines between frames.
  Not checked: against Supermodel's picture of the same burst.

#### The player's car shadow

- **The player's car shadow** (2026-12-07, the lighting plan 3a; `race_extras.cpp`
  `RaceExtras::at_car_node` / `after_car_node`, `RaceState::car_shadow`; before the core split step 3b `scene.cpp`). Found first: **Daytona already
  draws a shadow under every AI car** (PE: per car a depth-2 display-list
  node, e.g. 0x800EF6, with child culling node **0x3216A** (model 0x305C00,
  60 translucent textured vertices) at the matrix-table entry 5 after the
  car body's; that matrix is the body's with its **y row x 0.100** exactly,
  same translation) and **none under the player's car** (car 0: body node
  0x800E92 mat 118, wheels mats 114-117, its children 119-121, the tyre
  spray 0x800EBA; no shadow node, no hidden node; MAME's pictures show none
  either). 0x3216A's dark rectangle shows well under AI cars in the chase
  view. So 3a is: the player's car gets the same. The walk learns the
  shadow node and flatness from the AI cars' shadow nodes (rows x and z
  unit, y row 0.05-0.2 long, child a culling node; kept across frames, per
  VROM), finds the player's body as the rigid depth-2 display-list node at
  car 0's place (`RaceExtras::player_car`: car block 0x501080 +0x1C..+0x24, now
  and a picture ago, filled when `cfg.step >= 0x20`; `.pic` snapshots lack
  it), and after that node walks the shadow node at the body's matrix with
  its y row flattened, under the same parent (so in the player car's own
  viewport). Works on PE, BotE (same node found) and the grafted Scud
  courses (PE's cars). **Off by default since 2026-12-10** (maintainer:
  its hard-edged box under the bumper looked wrong next to the soft dark
  patch already under the car; Settings > Car shadow or headless
  `--car-shadow` turns it on). Seen: PE race frames 4300-7000 (chase views: the
  shadow under the car; bumper / in-car views: nothing out of place), Scud
  MEDIUM 4000 / 4600, BotE 4000 / 4600, the window at 4300. Off
  (`--no-car-shadow`, Settings > Car shadow) the picture is the same as
  before to the pixel. Cost: one 60-vertex model (not measured). Not done:
  softer edges or fading with height (the AI cars' shadows have neither;
  kept alike). Scud Race itself (step 1.5) left as it is.
  `M3_PRINT_SHADOW=1` prints the shadow nodes met (and every rigid car-like
  depth-2 node, `body dl`, with its place).
  **Bug 13 (2026-12-07): a see-through dark square with tyre smoke.** The
  tyre smoke's puffs are rigid depth-2 display-list nodes placed at the
  car (6-vertex camera-facing quads, models 0x398xxx in their own viewport,
  e.g. vp 9 on Scud MEDIUM), so the body test took the first puff: the
  shadow was drawn flattened at the puff's billboard matrix (a dark square
  facing the screen) and the real body then got none. Found with
  `M3_PICK` (a 60-vertex instance with the puff's matrix, y row x 0.1, in
  the smoke's viewport). Fix: the shadow is drawn (and counted done) only
  when the node's subtree made at least 600 vertices (a body: ~2000-6000;
  a puff: 6). Checked: `.pic` Scud MEDIUM 6480 with the car place forced
  onto a puff (`M3_PLAYER_CAR=x,y,z`, headless `--from-3d` only: a `.pic`
  lacks car 0's place) now the same as shadow off to the pixel; onto the
  body, the shadow under the car with the smoke over it (the smoke's
  viewport is drawn after the cars'); PE live race 4200-4540 unchanged to
  the pixel. Not seen in the window.

#### Light along the track

- **Light along the track** (2026-12-07, the lighting plan 2a;
  `light_bake.*`, `DomePack::probes` / `probe_at`, `scene.cpp`
  `probe_scales`, `model.frag`). Cars on Scud's courses darken in the
  mansion hall, the temple, tunnels and under bridges. **The bake**
  (`make_scenery_pack`, Scud courses 0-3; pack version 13): the pack's
  still scenery as world triangles (`pack_triangles`, `light_bake.cpp`: the
  core's `walk_node` with an identity camera, no back-face culling; moving instances, the backdrop
  0x41620-0x41820 and the sea left out; see-through polygons only if
  cut-out). Most instances are moving (MEDIUM: 56,292 of 62,003), so a
  course is only 40-130 k still triangles (the 1.3-6.7 M "all at once" counts
  the moving ones). A median-split box tree; per sample 5 probes across the
  road (the run's line, +-6, +-12 units square to its way: the run keeps
  one line, the road is up to ~40 wide; at f6500 the player's car was 17
  from the line), each 1 unit over the road found by a ray down (the
  camera is ~2 over it: the recorded view is low). A side probe a wall
  separates from the middle, off the course, or >4 in height from the
  middle is not used. Per probe: **sky** = share of 64 cosine-weighted
  rays up that escape within 600 (a ray meeting a self-lit polygon counts
  as light), **sun** = share of 8 rays in a ~2 degree cone round the
  recorded sun (pack `lights` 0-2, pointing at the sun: up is the side the
  sun is on, +y) escaping within 500 (beyond, far hills ~1000-1400 away
  blocked every sun ray). Smoothed over +-4 samples of a lane. Time: 2.2-2.7
  s a course on 4 threads (the pack run ~45 s). **Not SB** (course 4): a
  room, sky 0 everywhere, its cars would be dark all the time. **Use**:
  in any viewport below priority 3 with a Scud pack (cars are walked in
  their own viewports, not the course's), a display-list node at depth 2
  with a matrix (a car's body, wheels, shadow) looks up the probes at its
  world place (16-unit grid; two nearest within 6 in height, blended);
  everything below it takes `open = min(1, sky / 0.5)` (an open road sees
  about half the sky: banks, walls), sun x `open + (1 - open) * sun`,
  ambient x `0.35 + 0.65 * open`. Sun blocking counts only where the sky is
  hidden too: on EXPERT the low sun is behind walls on open sunlit roads,
  and a dark car on a lit road looked wrong (scenery sun shadows are 2b).
  Arcade lighting: the vertex light scaled on the CPU; Enhanced: a new
  vertex attribute (`SceneVertex::probe`, location 7) scales the sun,
  ambient and specular in `light()`. Self-lit polygons (tail lights) and
  the spotlight untouched. Elsewhere the scales are 1 (exactly the old
  arithmetic: PE, BotE, Scud itself unchanged). Setting "Baked light"
  (on), `--no-baked-light`. Seen (headless, `.pic` frames, off/on): MEDIUM
  hall and temple cars darker, canyon unchanged; BEGINNER DAY and NIGHT
  slightly darker in the glass tube and under covers; EXPERT darker under
  its bridge only. Cost: none measured (1920x1080 MEDIUM hall: 21-25 ms
  either way, run to run noise). **The hall** (the maintainer asked to include it
  and compare): contact sheet A now / B cars only / C cars + hall moderate
  / D cars + hall strong (`M3_PROBE_SCENERY=1|2` scales the pack's lit
  (2: and self-lit) polygons by the camera's middle probe, `M3_PROBE_FLOOR`
  the floor): the maintainer to choose; B is the default meanwhile. Debug:
  `M3_PRINT_BAKE=1|2|3` (summary / probes every 500 / what covers),
  `M3_PRINT_PROBE=1` (each car node's light, misses with the nearest
  probe), `M3_BAKE_UP`.

#### Flame light

- **Flame light** (2026-12-07, the maintainer's idea: if cars darken in the
  hall, the flames should light them and their surroundings; first a proof
  of concept, now **Settings > Flame light**, on by default,
  `settings.ini` `flame_light`, headless `--no-flame-light`). **The flames**: Scud MEDIUM's are pack
  objects of nodes 0x34C3E-0x34D74 / 0x35008-0x3512A (TECHNICAL 15 "flames
  come on late"); `pack_flames` (on load) walks each with an identity camera
  and keeps the middle of what it draws, one light per place (a flame steps
  through its nodes where it stands): **41 places**, 16 in the start hall
  (wall torches ~16 over the road, braziers higher) and 25 round the temple;
  their places match the drawn flames' (`M3_PICK`). **Drawing**: per
  viewport below the HUD with a Scud pack, the nearest (to the eye, within
  150) flames go into `Scene::point_lights` in view space (the course's
  camera in `draw_substitute`, a car's parent at its node; viewports with the
  same camera share one list: 7 viewports x 16 overflowed a 64-light
  buffer and the course got none); a uniform buffer (binding 2, 256 lights)
  and push constant `lights` (first, count; the block now 128 bytes);
  `model.frag` `point_lights()` adds to every lit polygon (flag 28) warm
  light (1, 0.55, 0.22) x power x (1 - d / r)^2 x facing (wrapped 0.3),
  each flame flickering on its own (three sine waves). Smoothing copies the
  frame's lights. Tuned on pictures: r 18 / power 1.2 hardly showed (x10
  needed); **r 40, power 2.5** (`M3_FLAME_R`, `M3_FLAME_I`) gives warm pools
  and a car lighting up as it passes a torch; r 50 / 3 a warmer arcade.
  With `M3_PROBE_SCENERY=1` (the hall's own darkening, by the camera's
  probe) it is the "moody" hall. **Seen** (live runs, every 10 frames,
  temple 5560-5760 and hall 6380-6580; `out/l2a/strip_*.png`): the temple
  works well; the hall from its entrance to the START arch (no flames
  there) is near black; tyre smoke stays bright white in the dark (smoke
  is self-lit); `M3_PROBE_FLOOR` hardly changes the hall (its light is
  mostly the sun term, scaled by the sun seen, 0 there). **Cost** (HD 620,
  temple frame, 1920x1080): 20.5 ms off, 46 ms with all 25 lights, **26.6
  ms with the 8 nearest** (`M3_FLAME_MAX`, default 8; picture 3.9% RMSE
  from 25), 24.7 with 4. Arcade and Enhanced lighting both take it.
  Not done: lights for other courses (only MEDIUM has flames), the
  darkening by place rather than the camera's one probe (2b), smoke.

#### Baked light on the scenery

- **Baked light on the scenery** (lighting 2b, done 2026-12-07): per
  polygon vertex of each still pack instance, sun and sky seen, stored in
  the pack (version 14: `DomePack::vlight` / `vlight_first`, 4 slots of 2
  bytes a polygon; instances + 1 offsets; moving instances, backdrop and
  sea get none). The walk counts polygons (`Walker::poly_n`, at the same
  place in `model_polys` whether baking or drawing, before any polygon is
  skipped) so draw and bake agree; `pack_polys` gives world places + face
  normal per polygon; `DomePack::substitute` points each instance at its values.
  **The bake** (`bake_scenery` in `light_bake.cpp`, after the probes, same
  tree): from each vertex 0.05 off the front face, 16 cosine-weighted rays
  about the face normal (a fixed fan per normal, so vertices shared by
  polygons of one plane agree: no seams; sky seen, a self-lit polygon met
  counts as light) and 4 toward the samples' average sun (sun seen; none
  for faces turned from the sun: 255, the shading has no sun there).
  `M3_BAKE_SKY=N` rays (debug). **Sizes / time** (this laptop, 4 threads):
  BEGINNER 46k polygons 5.8 s, MEDIUM 67k 6.5 s, EXPERT 68k 9.8 s, course 3
  69k 6.3 s (~5 M rays, 0.5-0.8 M rays/s); SB none (no probes: a room).
  **Drawing**: each vertex `scenery_scales(sun, sky)`: sun x `fill + (1 -
  fill) * sun` (fill 0.3), ambient x `floor + (1 - floor) * min(1, sky /
  0.5)` (floor 0.35); on the CPU for Arcade lighting, in `SceneVertex::probe`
  for Enhanced (the shader's `probe` was `flat`, so a polygon took one
  vertex's: now interpolated). **Cars agree**: `probe_scales` is now the
  same rule (before: the sun's blocking counted only where the sky was
  hidden too, as the scenery had no shadows): in the hall a car keeps 0.3
  of the sun like the road under it. **Self-lit polygons are untouched**:
  Scud's stone tunnels (MEDIUM's canyon tunnel) are self-lit, shaded by the
  artists (`M3_PICK`: flag 28 clear, shade 2.0), so they look as before.
  **Smoke**: the game's own self-lit see-through polygons (tyre smoke,
  spray, in a viewport of their own near the camera) take the ambient scale
  of the probe under the camera (`probe_self`, set per viewport; since
  core split step 3c the game's `ViewportLight::self`): grey in
  the hall, white outside. The `M3_PROBE_SCENERY` preview is gone.
  **Seen**: MEDIUM's hall (start, START arch, entrance) darkened smoothly
  under its roof, no blotches (a polygon-count mismatch would show as
  scattered light); the canyon road and EXPERT's open roads unchanged
  (see below for shadow sharpness); the hall entrance with no flames is dim
  but readable (the PoC's near black is gone with the fill); smoke after a
  wall hit grey in the hall (`out/l2b/hall_live.png`, live run frames
  6440-6480).

#### The head left out of the baked light

- **The head left out of the baked light** (2026-12-16, the maintainer's
  SER8 report: MEDIUM's stone head in the START hall dull and grey in
  Daytona; warm and bright in Scud's own race). `M3_PICK` on the head:
  Scud's own frame (pack-run snapshot 3150, `--data data/scudplus`) shade
  1.11-1.29; the graft (frame 3480, `--scenery 1`) 0.44 / 0.34 / 0.42, and
  1.37 with `--no-baked-light`: the bake sees the head deep under the
  hall's roof (no sky, no sun) and scales its light to a third. **Fix**:
  `DomePack::substitute` gives the head's instance (node 0x36AF6, `SCUD_MEDIUM_HEAD`
  in dome.h: an object loaded at boot, its LOD table under it, 412
  polygons) no baked values; the rest of the hall keeps them. No pack
  remade (the draw, not the bake). Checked: headless frame 3480 (head as
  in Scud, the hall unchanged) and the window (Enhanced, frames
  3470-3590).

#### Flame light's cost cut

- **Flame light's cost cut** (2026-12-07): each polygon carries a mask of
  the viewport's lights whose reach touches its bounding sphere
  (`SceneVertex::lights`, vertex attribute 8, flat), and `point_lights()`
  walks only those bits. HD 620, 1920x1080 wide, `M3_DRAW_REPEAT=40`:
  temple frame 18.2 ms off / 21.8 on (+3.6; was +6.1), hall 21.1 / 23.7 (+2.6).

#### Bloom

- **Bloom** (lighting 4a, 2026-12-07; `core/src/core/video/bloom.cpp`,
  `shaders/bloom.*`; Settings > Bloom, **on by default** (the maintainer, after a look on the 780M PC); headless
  `--bloom`): a glow round the brightest things. `model.frag` writes a
  glow mask as a second colour output (R8 `glow`, `glow_ms` resolved into
  it with MSAA; alpha the polygon's own, so translucent polygons blend
  their glow as their colour): self-lit polygons (flag 28 clear) by luma,
  `smoothstep(0.75, 1.05)`; lit ones by the light beyond white,
  `smoothstep(1.05, 1.55, max(r,g,b))` (the uncapped Step 1.5 sun, sparks,
  flame light, specular glints); times `1 - fog`. Only viewports covering
  the 4:3 picture's width glow: the 3D speedometer (a small viewport of
  its own) glowed as one white blob before that rule. With bloom on the
  frame is two passes: A (tile layer 0 + the 3D, two targets), then the
  chain (prefilter `colour * glow` at a quarter of the size, 4 bilinear
  taps; 4 halvings with the 13-tap "dual filter" weights; back up with a
  3x3 tent added level to level), then B (1 sample, no depth: the top
  level added once with one bilinear tap, times strength / 5 levels; then
  layer 1, the HUD, and the UI with `pipe_layer_1x` / `pipe_ui_1x`). Off:
  the single pass with the old pipelines (a pass's attachment count must
  match its pipelines', and a null second attachment needs
  `dynamicRenderingUnusedAttachments`: so two pipeline sets, not one).
  Bloom off draws exactly the pictures of the build before (0 pixels
  differ, `magick compare`: MEDIUM hall, BEGINNER NIGHT start, PE BEGINNER).
  Tuning (pictures): the levels summed at strength 1 (no mean) washed the
  flames white; self-lit threshold 0.6 hazed BEGINNER NIGHT's pale lit
  building whole, 0.75 keeps it to its lamps; strength 2 too much. Daylight
  courses (PE's own, Scud BEGINNER DAY) barely change.
  **Cost** (HD 620, hall frame, 1920x1080 wide, `M3_DRAW_REPEAT=100`, read
  back included; steady to 0.2 ms over 3 runs): MSAA 4 27.6 ms off, 31.7
  on (+4.1); MSAA 1 21.0 / 26.2. Of that, the second target ~2.5 ms (with
  MSAA 1 too: the second write per fragment over the hall's overdraw, not
  the multisampled memory), the split pass + chain + composite ~2 ms (a
  half-size chain and a 9-tap full-size composite were 1.4 ms more). Over
  the plan's 1.5 ms, first off by default; the maintainer liked it on the 780M PC (2026-12-07): on by default. Debug: `M3_BLOOM_STRENGTH=K`,
  `M3_BLOOM_SELF=0.75`, `M3_BLOOM_LIT=0.05` (model.frag's push `lights.z/w`).
  Not done: a cheaper mask (the glow in the colour's alpha would need
  alpha-to-coverage replaced and dual-source blending).

#### Cost now

- **Cost now** (HD 620, graft MEDIUM indoor frame, 1920x1080 wide): 15.3
  ms arcade, 18.8 ms enhanced + smooth, 27.0 ms sharp; ~16,900 opaque +
  2,400 alpha triangles a frame. **A course's sections all at once**
  (`M3_DOME_ALL=1 M3_PRINT_VP=1`): BEGINNER DAY 2.9 M triangles, MEDIUM
  1.3 M, BEGINNER NIGHT 6.7 M, EXPERT 1.9 M, SB 2.6 M (lower-detail copies
  likely counted): small enough to bake on the CPU when a pack is made.
- Debug added: `M3_PRINT_VPL`, `M3_VP_LIGHT_FROM=ADDR`, `M3_SM_LIGHT`,
  `M3_REC_KEEP_ANIMATED` (the pack keeps an animated light),
  `M3_PACK_DUMP_AT=F,G,..` (a list), `M3_PICK` prints the vertex light and
  normal.

## 6. The sound (stage 4; `core/src/core/sound/`)

- **One 68000 core for two boards.** Musashi is one global CPU; the sound
  board and the DSB2 each keep a Musashi context and swap it in for their
  run (`m68k_bus.h`: `g_m68k_bus` is the board whose 68000 runs; the
  memory and interrupt-acknowledge callbacks go to it). The interrupt
  acknowledge is now a handler (`m68kconf.h`), so the DSB2's held timer
  interrupt clears when taken; the sound board answers autovector as before.
- **The sound board**: SegaBassNative's (SCSP pair, 68000 at 11.29 MHz,
  44.1 kHz), with the 16 MB sample ROM banking (stage 2).
- **The DSB2** (`dsb2.*`, ours after MAME's `sega/dsb2.cpp`): a 68000 (MAME
  guesses 8 MHz) with a 128 KB program (`dsb_prog.bin`, big-endian; SP
  `0x00F0FFFE`, PC `0x500`) and 128 KB RAM at `0xF00000`. It hears the main
  board's sound serial line: the same bytes as the sound board (MAME wires
  the main board's i8251 TxD to both), into its own i8251 at `0xC00000`
  (odd bytes: `+1` data, `+3` status); a received byte raises IRQ 1, a
  1 kHz timer IRQ 2 (held until acknowledged). Its replies go nowhere (as in
  MAME). It drives the MPEG player through a byte FIFO at `0xE00003`:
  `0x14`/`0x15` + 3 bytes = start address, `0x24`/`0x25` + 3 = end, `0x74`
  = play, `0x84` = stop (low bit: the player number). `0xE80001` reads 1
  (MPEG status). `0xD00001` bit 3 is a bank line for MPEG ROMs over 16 MB
  (none here).
- **The MPEG data**: `dsb_mpeg.bin`, 16 MB of plain MPEG-1 Layer II frames
  (sync words `FFFC`/`FFFD`) at 32 kHz. Decoded by MAME's `mpeg_audio`
  (`core/src/core/sound/mpeg_audio.*`, copied with its BSD-3 notice; only the MAME
  include replaced), resampled linearly to 44.1 kHz, added to the sound
  board's output. A stream plays from start to end once (MAME does not
  loop either; the program restarts a piece itself, to check in a race).
- **Checked**: the attract (3000 frames, `--wav`): the program sends five
  stops and one play (`D80E02-E8DE42`, ~46 s of stream), 1095 frames
  decoded, music in the spectrum (harmonics, beat, the 16 kHz edge of
  32 kHz MP2), level ~4000 RMS with the sound board, no clipping. The
  window (`build/cab603`) runs both 68000s.
- **Against MAME** (`mame dayto2pe ... -seconds_to_run 60 -wavwrite`, from
  the SINGLE NVRAM): loudness per second from second 13 on equal to ours
  within 1% (2560/2562, 4018/4020, 4790/4793 ...): the DSB2's music, its
  decoding and the balance against the sound board are right.
- **Seconds 4-11 (the intro) differ, and MAME is the one that is wrong.**
  MAME plays a loud ~7 s MPEG piece there (`78C136-7A7C76`); ours plays
  none. The game sends `AE 10 00` at 4.59 s (both). The DSB2 program's
  receive interrupt (level 1, vector -> `0x110`) reads the i8251's data
  once, stores the byte in a ring at `0xF00000` (pointer at `0xF01004`;
  bytes other than `AE`-led ones are echoed out of its own transmitter,
  waiting on TxRDY), then `move #$2000,SR` and `rte`. In MAME the handler
  runs twice for some bytes (its read tap: `AE`, `10`, `02`, `7F` read
  twice, ring `AE 10 10 00 AE 02 02 7F 7F`; ours `... AE 10 00 AE 02 7F`):
  MAME's interrupt line is still up when the handler lowers its mask
  (MAME's i8251 clears RxRDY on the read, so the second read is a second
  interrupt). The program then sees `AE 10 10` = play music 10 hex. On the
  board the 8251 drops RxRDY at the read and each byte is taken once: `AE
  10 00` = no music (ours: stops both players, `84`/`85`). Found by
  comparing the DSB2's RAM in both at 4.5 s (equal) and 4.7 s
  (`core/tools/mame/dsb2_ram.lua`, `M3_DSB_RAM_AT`), the FIFO and UART reads
  (`core/tools/mame/dsb2_fifo.lua`), and the handler (disassembled with
  Musashi's `m68k_disassemble`, a scratch tool). The SCSP key-ons through
  the intro are the same in both (`core/tools/mame/scsp_keys.lua`,
  `M3_SCSP_LOG`): slots streamed from 8 KB loops in RAM (`x836`, SA
  `0x6E000`, `0x6C000` ...), same registers, same times (5.221 / 5.224 s).
- **The MPEG FIFO**, as our logs of a race show (MAME knows only start,
  end, play, stop; Supermodel's handler was read to check the volume and
  loop idea, nothing taken): `14`/`15` + 3 bytes start, `24`/`25` + 3
  end, `74`/`75` play, `84`/`85` stop, the low bit the player (4 or 5;
  the game alternates them per piece). `A0-A7`/`B0-B7` + 1 byte: volumes,
  `Bn` left and `An` right, linear, `FE` loudest: player 4 uses `B0/A1`
  and `B4/A5`, player 5 `B2/A3` and `B6/A7` (two pairs, front and rear
  speakers we think; we mix the louder of each side). The game fades a
  piece out in steps of `10` every 120 ms (`EE`, `DE`, ... `02`, `00`),
  then stops it. **A start address written for the playing player is its
  loop**: the select music plays `B1427A-BCBB80` and 0.64 s later gets
  start `B2F6FA`: at the end it goes on from `B2F6FA` (checked: music 0A
  for 105 s loops twice, the loudness per second repeating exactly). `64`/
  `65` before a play: unknown, ignored. The data byte of `Ax`/`Bx` must not
  be read as a command (MAME's parser would: `B2 75` would play).
- **The music list** (`cab603_headless --dsb-track N --seconds S --wav F`: the
  DSB2 alone hears `AE 10 N` after 1 s; MPEG-1 Layer II, 32 kHz stereo,
  128 kbit/s): 01 `0109E8`, 02 `1214AA`, 03 `2BC7AC`, 04 `3CDDAE`, 05
  `D80E02` (the attract, 68.9 s, no loop), 06 `5177B0` (BEGINNER's race,
  105 s), 07 `7CD0B4`, 08 `8DF436`, 09 `A29978`, 0A `B1427A` (the select
  screens, 47 s), 0B `C4213E` (name entry), 0C `CC9380`, 0D `6B2AB2`, 0E
  `E8DE44`, 0F `76FF34`, 10 `78C136` (7.1 s: MAME's intro piece), 11
  `7A7C78`, 12 `F458C6`. 02-04 and 06-0A set a loop start. Not listened
  to (by us).
- **Which the game plays** (`M3_LOG_DSB`, races of 14000 frames with the
  gas held; the course is picked by the wheel's **position** on COURSE
  SELECT, not by moving it: `a0=90` advanced, `c0` expert, `d8` MIX; full
  left beginner): 0A the selects, then the course's music (06 beginner,
  07 advanced, 08 expert; MIX began with 07), then 0B (name entry) or 10
  (expert's run ended), 09, 05 (the attract). **Never heard** in these
  runs: 01-04 (full tunes, 70-105 s from their sizes at 128 kbit/s), 0C,
  0D, 0E, 12 (~47 s), 0F (7 s), 11 (9.5 s). Not run: the dome (VIEW held
  on course select), a won race, grand prix / endurance modes; some of
  the unheard ones may be theirs.
- Serial commands seen (M3_LOG_DSB): `AE 10 nn` goes to the DSB2's program
  (`nn` = 00 no music, 05 the attract's music at D80E02); `A0 ..` are the sound
  board's (as in Bass). In a race (`--press` coin, start, gas) two streams
  play: `B1427A-BCBB80` (the select screens), then `5177B0-6B2500` (the
  race).
- **Not checked**: by ear (the maintainer); a race long enough to loop its music
  (BEGINNER's ends on time before 105 s with the scripted inputs).
- **The mix (2026-12-05)**: the maintainer found the effects far too quiet
  against the music at 100 / 100 (SUPER BEGINNER and Daytona's own races
  alike). Measured (`cab603_headless --music-volume 0` / `--sfx-volume 0`,
  added for this; BEGINNER race, 6 s windows from 30 s): effects alone
  ~550-1250 rms, music alone ~2250-3650: effects 12-14 dB under. **Ours
  was MAME's balance**: MAME's `-wavwrite` of the same race is within ~1%
  of our full mix in 12 of 13 windows (3435/3413, 3719/3702 ...). Both
  games write SCSP register 0 = `030F` (PE) / `0300` (Scud, early): bit 8
  is the **18-bit DAC mode**. MAME then outputs the 18-bit sum scaled to
  the 16-bit level (the same as 16-bit mode); Supermodel outputs it at 4x
  (the whole 18 bits), and its source says the music's volume is balanced
  to that level. What the cabinet's amplifier does is not known; we take
  Supermodel's 4:1 (the maintainer's report agrees). So: the SCSP in 18-bit mode
  gives its 18-bit level (`scsp.cpp`), the sound board halves the two
  SCSPs' sum, the DSB2 and DSBZ80 streams are halved (`MIX = 0.5`, menus
  too): effects x2, music x0.5 of before. After (same race): full mix
  ~1950-2750 rms, effects alone ~1050-2500, peaks 14.6k (SUPER BEGINNER
  17.4k), no sample at the limit (x4 / x1 would clip: the music alone
  peaks at 23.6k). The whole is ~3.5 dB quieter than before. `--dsb-track`
  RMS numbers above and in TECHNICAL 15 are from before (now half). Not
  checked: by ear (the maintainer, on the 780M PC).

### The sound board's glue (`core/src/core/sound/sound_board.*`, `m68k_bus.h`; noted 2026-12-17 for the guide's 6a)

- **The map** (the 68000's): `0x000000` SCSP 1's 512 KB RAM (the program's
  first 16 bytes copied there at reset: the vectors, as MAME), `0x100000`
  SCSP 1's registers, `0x200000` SCSP 2's RAM, `0x300000` SCSP 2,
  `0x400000` the control word, `0x600000` the 512 KB program, `0x800000`
  the samples' first 2 MB, `0xA00000` 4 MB from `bank4`, `0xE00000` 2 MB
  from `bank5`. Sample ROMs over 8 MB (PE's 16, Scud's 12) switch the
  banks with bit 5 of the control word: set, 2 / 6 MB; clear, 8 / 10 MB
  (MAME's `model3snd_ctrl`).
- **The pace**: one SCSP sample per 256 cycles of the 68000 (11.2896 MHz,
  44.1 kHz); the main board's bytes go into SCSP 1's MIDI port one every 14
  samples (10 bits at 31,250 baud); SCSP 1 interrupts the 68000, SCSP 2's
  interrupt and MIDI out are not wired. The two SCSPs' sum is halved (6
  "The mix").
- **One Musashi core** serves every 68000: each board (`SoundBoard`,
  `Dsb2`, the second `SoundBoard` for Scud's effects) keeps a Musashi context and an `M68kBus`;
  `run` swaps its context in and sets `g_m68k_bus`, where the memory and
  interrupt-acknowledge callbacks go.
- **Alone** (no main board): `play_track` (the jukebox: FF at 0.5 s, the
  game's set-up bytes at 1 s, `A0 10 nn` at 1.75 s) and `start_alone`
  (Scud's effects beside Daytona's board, TECHNICAL 15); replies dropped.
- **Measured for the guide (laptop, 2026-12-17)**: the select music alone
  (`--dsb-track 0x0A --seconds 110`) repeats its loudness per second every
  40 s from 47 s (its loop start `B2F6FA`); a 4200-frame race's WAV with
  the sound thread lines up with `M3_SOUND_INLINE=1`'s 767 samples later
  (one frame, 17.4 ms; the samples are not equal one for one); 16.0-17.6 s
  against 20.3-20.6 s inline.

### The sound on its own thread (2026-12-11; `Model3::SoundWorker`, `model3.cpp`)

- **Why**: the sound boards (Daytona's SCSP and 68000, the DSB2 or DSBZ80, Scud's
  race tunes and SB's special board) ran line by line on the game thread, ~23%
  of a frame on the Pixel 3 (TECHNICAL 17 phase 1). The maintainer chose
  (2026-12-11) to run them on a thread of their own on every platform.
- **How**: in frame N the main CPU's UART bytes (`0xF0080000`, offset 0) are
  recorded with their line (`snd_writes`) instead of being handed over. At the
  start of frame N+1 they go to the sound thread, which runs frame N line by
  line (each byte given before the samples of its line, as inline) while the
  main CPU runs frame N+1. At the end of frame N+1 `sound_wait()` waits for it
  and takes its samples into `audio` and its replies (`to_main`, tagged with the
  line that made them) into `snd_replies_due`; in frame N+2 a reply becomes
  readable from the line after the one that made it (`uart_ready` /
  `uart_reply`). So the sound lags one frame (~17 ms) and replies two frames
  (~35 ms). The thread is idle between frames: the menus, the graft
  (`dsb.swap_*`, `race_tune`), `special_sounds`, the volumes and `reset()`
  touch the boards only then, without locks. The thread starts with the first
  frame run with sound; `--no-sound` and unseen runs (`sound_enabled` off)
  stay inline, as before.
- **`M3_SOUND_INLINE=1`**: the old way, the sound on the game thread (to
  compare with MAME or with recordings made before).
- **Checked (laptop)**: runs repeat byte for byte (RAM and the WAV, two runs);
  the main RAM after a 4000-frame PE race is the same as inline, and the same
  for Scud Plus and Battle on the Edge (so the replies' lag does not change the
  game here); the sound's level per frame matches inline one frame later
  (difference ~4% of the level, against ~15% unshifted); the window's sound
  has no gap (the same 0.6 s silence of the game's own as inline); a linked
  headless race (two cabinets, /02). Speed, 4000 frames with sound, one at a
  time: PE 21-23 s against 26.5 s inline; Scud 20.0 against 23.9; BotE 21.4
  against 23.6.

## 7. Speed: the poll-loop skip (`core/src/core/cpu/ppc.cpp`)

The game spends most of its time waiting. Sampling the PC at each run
slice's end (`cab603_headless --pc-hist F`) in the attract: 65% at
`0x4CA2C-0x4CA34` (`mfdec`, `cmpwi`, `blt`: wait while DEC < 0, until an
interrupt handler reloads it), ~5% at `0x4CA44-0x4CA50` (wait for a RAM
byte that an interrupt handler changes), ~10% at `0x2B6C-0x2B84` (wait for
the Real3D DMA's busy bit, `0xC200000C`, with a time-base timeout).

The skip (`Cpu::skip_poll_loop`, on unless `M3_NO_POLL_SKIP`): at a short
(<= 9 instructions) backward conditional branch without the CTR,
- the loop body must be pure (`poll_loop_pure`): only `li`/`lis`/`addi`,
  logical immediates, `rlwinm`, `add`/`subf`/`and`/`or`/`xor`, compares,
  `lbz`/`lhz`/`lha`/`lwz` (+ indexed), `mftb`, `mfdec`, and conditional
  branches out of the loop. Every register the loop writes must be written
  before it is read in a turn (two passes: first the set written, then the
  reads), so counters and pointers (e.g. a `strlen` at `0xB9BD8`) are not
  pure. No stores.
- two turns in a row must have run straight (the cycle count advanced by
  exactly the loop's length) and read no device with side effects (the bus
  counts device reads in `io_reads`; the board takes back the DMA status
  read, which has none).
- no exception may be waiting (EE on and DEC just passed zero or the line
  up): it comes first. (Missing this was the last difference found.)
- the jump goes in whole turns to the first of: the slice's end (where the
  board raises its interrupts), DEC reaching zero (EE on), `wake_at` (the
  DMA's busy end).
- a loop may leave by time alone (a delay on the time base at
  `0x5438-0x5444`, a timeout): the body is pure, so one turn is run as if k
  turns had passed and everything is put back (`exits_after`); halving
  finds the first turn that leaves, and the skip stops just before it.
- a **rotated** loop (a register read before the turn writes it, e.g.
  0x4c9a0 `cmplw r2,r0; lbz r2,0(r3); beq`) that reads no timer is pure
  **at a fixed point** (`POLL_FIXED`, 2026-12-12): before each skip one turn
  is run (`fixed_point`, state put back); if it leaves every GPR and CR as
  they were, with no device read and no exit, every later turn is the same
  one until memory changes, and the skip goes on as above. A counter or a
  pointer (the `strlen`) never passes. Section 8 "The poll skip for
  rotated loops".

**Checked**: the PC at every slice end (425,095 of them in 1000 frames) and
the whole RAM at frame 1000 are the same as the interpreter's without the
skip (`M3_PC_FILE` + `--pc-hist 0`, `--dump-ram`, `cmp`). Earlier versions
did differ, and these tools found each fault: the time-base delay skipped
to the slice end (the boot ran 11 frames late), the `strlen` counted as
pure, the skip over a just-pending DEC exception. Speed: the attract from
~45-50% of real time to ~110% on this laptop (73-78% of the cycles
skipped).

The check (skill `check-exact` 1) must run the "on" side with
`M3_NO_POLL_SKIP` unset, not empty: any `M3_NO_*` set at all, even to "",
turns its switch off. The skill's loop set it empty for both runs (found
2026-12-12, so for a while it compared the skip off against itself);
it now uses `env ${v:+M3_NO_POLL_SKIP=1}`.

Debug switches: `M3_POLL_LOG` (each loop's verdict), `M3_POLL_ONLY=hex`
(skip only that loop head), `M3_SKIP_LOG=cycle` (each skip from then),
`M3_PROGRESS=N` (3D frames and DMA runs every N frames), `M3_STATE_AT=F`
(CPU state at frame F's start), `M3_PC_FILE` (with `--pc-hist`: the PC and
cycle count of every slice to a file, a marker per frame).

## 8. The recompiler (stage 5; `core/src/core/recomp/`)

**Where the code is** (`M3_CODE_MAP=FILE` in `cab603_headless`, a debug trace
of every word run): in a 3000-frame scripted race the game runs 65,238
distinct words, all in work RAM (`0x100-0xBB000`, plus two small pieces at
`0x55D000`), and the boot ROM's few lines at `0xFFF0xxxx`. No word run was
ever changed afterwards (the program is copied to RAM at boot, then left
alone). Only the CPU writes work RAM (the board's DMA goes to the Real3D).

**Design** (ours): blocks are translated when hot, on the player's machine.
- `ppc_emit.*`: one **basic block** (from its entry to its first branch, or
  to the first instruction we do not translate; at most 64; within a 64 KB
  page) becomes a C function `u32 f(struct ctx*)`. Registers used are
  loaded into C locals and the written ones stored back at every exit.
  Each instruction does exactly what the interpreter's does.
- **Device accesses** (any load or store that is not on a fast page, or
  crosses one) are made by the translated code itself: `ctx->rd/wr` bring
  the CPU's clock to that instruction (`tick`, devices read the cycle
  count), set the PC as the interpreter has it while running the
  instruction (pc + 4), call the bus as the interpreter's load or store
  would, and the block leaves right after it (`ctx->io`), so an interrupt
  raised or a page remapped by the access is seen at the next instruction,
  as in the interpreter. The dispatcher ticks the rest (`k - synced`).
  In `M3_JIT_CHECK` they are off (the block would touch devices twice);
  `M3_JIT_NO_IO` turns them off too. Race: 74-78M device accesses made
  this way, none left to the interpreter.
- **The contract** that keeps it exact: the function runs instructions
  0..k-1 and returns k. If it stops early (k < len) instruction k has done
  nothing, and the interpreter runs it: a store into a 64-byte line holding translated code,
  FP with MSR[FP] off, a `twi`/`tw` that traps. The time base and DEC are
  not moved inside (the caller ticks k); `mftb`/`mfdec` add the
  instructions run so far. Never translated: `sc`, `rfi`, `mtmsr`,
  `mtspr` DEC/TB/BATs, `lwarx`/`stwcx.`, string ops, `mtsr`, and the
  `addic.`/`bne` delay loop the interpreter skips (TECHNICAL 7).
- **The dispatcher** (`Cpu::run`): at each instruction, if a block is
  ready there and its whole length fits before the slice's end and before
  DEC can pass zero with EE on, it runs. So interrupts are taken at the same
  instruction as by the interpreter. After a block ending in a short
  backward `bc` taken, the poll-loop skip is tried exactly as after the
  interpreter's `bc`. A block that ran to its end goes straight on to the
  next ready block ("Block linking" below). A block start is counted only after a branch, an
  exception, a stop or an untranslated instruction (no copies of a block's
  tail); at 8 counts (`M3_JIT_HOT`) it is asked for.
- `jit.*`: the worker thread(s) take requests in batches (up to 400),
  emit C (one prelude per batch), compile with **c2mir**, link with MIR's
  generator (`MIR_set_gen_interface`, optimisation level 2, `M3_JIT_OPT`;
  measured on the race with every block compiled first: -O2 383%, -O1 348%,
  -O0 277%, while -O1 compiles only ~15% faster),
  and hand back function pointers; the game thread installs them at its
  next run slice if the words in memory are still the ones translated.
  `sqrt` and `d2_fctiw` are the only imports. Workers: one below 8
  hardware threads, else half of them less one, at most 4
  (`M3_JIT_THREADS`); niced to 10 on Linux (`M3_JIT_NICE`). On this laptop
  (2 cores, 4 threads) two workers compiled the cache faster (11.8 s
  against 19) but shared the cores with the game: the boot ran 50% of
  real time with two, 79% with one. Niceness made no difference there.
- **Code written**: `Cpu` keeps a bit per 64-byte line of RAM holding
  translated code; the interpreter's stores check it and drop every block
  over a written line (none happens in the race). Translated stores to such
  a line stop before the store instead.
- **The cache** `cache/<set>/blocks.bin` (made from the ROM: never shared;
  `M3_NO_JIT_CACHE` off): the words of every block made, in the order first
  asked for, written at exit. At start they are compiled ahead; each is
  put in as soon as it is compiled if its code is in memory (else parked
  until the game asks for it); a block asked for while still in the queue
  moves to its front. Their machine code is kept too, beside it
  (`code-<os>-<arch>.bin`, "The kept code" below): only blocks missing
  from that file are compiled at start.
- `-ffp-contract=off` for the whole build: GCC must not fuse a*b+c in the
  interpreter where MIR does not (exactness on FMA machines, ARM64).

**Checked**:
- `M3_JIT_CHECK=1`: each block's first two runs are compared with the
  interpreter from the same state (registers, all of RAM, every other
  writable page). 600 frames from power on: 8,766 runs, 0 differences
  (after the check itself was made to restore backup RAM, which the boot's
  memory test and a counter write).
- End to end, as for the poll skip (section 7): the 3000-frame scripted
  race with and without the recompiler (`M3_NO_JIT=1`), with and without
  the cache: the PC and cycle count at every slice end, and the whole RAM
  at the end, are equal.

**Speed** (this laptop, headless, the 3000-frame scripted race, no sound;
MAME is no longer running in the background, which slowed the numbers in
5a and 7: the interpreter alone is 177% now, not 155%): first run (no
cache) 275-315%, later runs (cache) ~320%, 94% of the instructions run
translated. The window (`build/cab603 --size 960x540 --unthrottled`, sound,
the same race, cache warm): 183% of arcade speed (was 84-90%); game
thread: board 19.6 s, scene 8.4 s for 3000 frames. A race picture checked
by eye at frame 2900. Block check over the whole race: 21,639 runs, 0
differences. Compile: ~1.1 ms a block (c2mir 0.4, MIR's generator 0.75 at
-O2, 0.35 at -O0); ~11,500 blocks = ~13 s on one worker thread, done during
the boot when the game runs in real time. What the interpreter still runs:
~77M instructions after a stop (device accesses), ~4M never translated.

**Steady state** (`M3_JIT_WAIT=1`: the cached blocks compiled before the
game starts; the race then runs 99.6% translated): 383% of real time with
device accesses translated, 352% without (`M3_JIT_NO_IO`). Checked exact
by `core/tools/dev/jit_exact.sh` (the PC-file + RAM comparison in one command).

Debug switches: `M3_NO_JIT`, `M3_JIT_CHECK`, `M3_JIT_WAIT`, `M3_JIT_NO_IO`, `M3_JIT_NICE=n`, `M3_JIT_HOT=n`, `M3_JIT_OPT=n`,
`M3_JIT_THREADS=n`, `M3_JIT_DUMP=FILE` (the C of every batch, appended),
`M3_JIT_TIMES` (each batch's c2mir and generator times), `M3_JIT_NEVER`
(each block start that cannot be translated, with its word),
`M3_NO_JIT_CACHE`, `M3_CODE_MAP=FILE`.

**Regions, tried and not adopted** (branch `regions-experiment`): one
function for all the blocks reachable from an entry through direct
branches (going on after calls and untranslated instructions; a `switch`
on the entry so every block start is an entry; stopping at other regions'
block starts, which cut the code compiled twice from 4.6x to 1.12x; the
budget passed in and checked per block; leaving at a pure poll loop's
branch back so the skip is still tried, which is safe for other loops: a
stale record cannot fake two straight turns). Exact (block check). But the
race with everything compiled went only 383% -> 394%: the functions ran
7.8 instructions per call against 5.5 for blocks, as calls, returns and
device accesses end most of them (the game's code is many small
functions), while MIR took 2.3x longer per instruction on the bigger
functions (49 s of compiling against 22; at -O1 375% and still slower to
compile). What would pay: calls between translated functions on the host
stack (a `bl` to a ready entry called directly, its `blr` returning when LR
is the expected address), not tried yet.

**Profile** (gprof, `build-prof`, race with everything compiled; samples in
translated code are not counted): `Cpu::run` (the dispatcher) 3.5 s of
14, `Model3::read64` 1 s, the RTC read 0.4 s, the poll skip 0.3 s.

**The boot is the slow part in real time**: in its first 200 frames it
reads the RTC 64M times (`0xFE140000`, a mirror of `0xF0140000`: it times
the CPU against the RTC's seconds, ~500k reads a frame) against 26k device
accesses a frame in a race (`M3_IO_HIST=1`: device accesses by 4 KB page).
The RTC now comes first in `read64`: the boot with everything compiled
95% -> 114% of real time. The window (`M3_LOG_LATE=1` prints each time
the game thread gave up time for running slow; the summary counts them)
at normal speed on this laptop: ~1.5 s given up between frames 90 and 185
(the boot's tests, while the compiler thread compiles the cache on the
same two cores), none in the attract or the race.

**Across a power on** (`Jit::power_on`, called by `Model3::power_on`
before the RAM is cleared): every installed block goes back to the
parked list with its compiled code and its words, and every entry is
cleared; a block becomes hot again, its words match, it is in at once.
Answers asked for before the power on are parked too. Checked:
`M3_REBOOT_AT=1500 core/tools/dev/jit_exact.sh 3200` (`cab603_headless` powers the
board on again at that frame) is exact, with 3169 blocks kept and 2
compiled after it. Before, the board made a new Jit, which compiled the
whole cache again (~11 s on this laptop) after MAIN MENU.

### The recompiler's memory (bug 18, 2026-12-09; `core/src/core/recomp/jit.cpp`)
- **Found** from the maintainer's F10 dumps (780M PC, 16 min of play: MEDIUM after
  SB, EXPERT, BEGINNER): the process held 20.2 GB (peak 22.4) of 24 GB, no
  memory or swap left; the board ran at 57 frames a second, the pictures
  fell to 5-10 a second (the picture thread waiting on the GPU, which
  shares system memory, at its lowest clock, 7-14% busy). `game.txt`:
  58,073 blocks ready. Headless, the same climb: 0.7 MB a frame in a
  plain race, ~120 MB a second with `--gpu` on MEDIUM (11.8 GB by frame
  9000); a malloc shim (LD_PRELOAD, backtraces of big allocations) put it
  in MIR (`reg_alloc`, `MIR_link`, `c2mir_compile`) on the `jit N`
  threads, in glibc's per-thread arenas.
- **Cause**: each recompiler thread kept one MIR context for its life and
  compiled every batch (up to 400 blocks, with the prelude) into it as a
  new module; MIR keeps each module's items, IR and c2mir's leftovers
  until the context is finished: ~340 KB a block (10,800 blocks: 3.7 GB).
  Every board's recompiler did it (the game's, and each pack maker's).
- **Fix**: a context per batch, finished once the batch's code is made.
  Two things must outlive it:
  - the machine code: the context gets our code allocator (`kept_code`:
    mmap / VirtualAlloc, mprotect / VirtualProtect, and an unmap that does
    nothing); MIR is built with `MIR_CODE_RESERVE_SIZE=0` (CMakeLists)
    so a context does not reserve 128 MB of address space;
  - the module's data items: c2mir turns float constants compared from
    memory (fctiwz's `b >= 2147483648.0`) into data items `.lcN`, and
    MIR's x86-64 code reads them in place: for these reserved names the
    address is `item->u.data->u.els`, inside the item's own `MIR_data`
    record (`mir-gen.c` `get_ref_value`), not `item->addr`. The context's
    allocator (`ctx_alloc`) frees everything but the records and sections
    of the batch's data items (`keep_data`, a few bytes a batch). Before
    this, the check failed 40-80 blocks a run (fctiwz results 0x7fffffff /
    0x80000000 from a freed constant), varying with heap reuse.
- **How the data reads were found**: freeing nothing passed; fresh
  contexts never finished passed; finishing only `MIR_gen` and c2mir
  passed; `MIR_finish` failed even 4 batches late, and with freed blocks
  filled with junk; ASan quiet (the reads are in translated code). The
  failing block 0xedb4's C held only fctiwz's two double constants.
- **Checked**: `M3_JIT_CHECK=1 M3_NO_JIT_CACHE=1` 600 frames five runs
  (two with `M3_JIT_WAIT=1`): 0 failed; `jit_exact.sh 3000` and the
  reboot run EXACT; Windows build and `win_check.sh jit` same as Linux.
  Memory: the plain 4500-frame race (cache off, 74 batches) 557 MB peak
  (3.8 GB before with the cache on, 27 batches); MEDIUM with `--gpu`
  9000 frames ~1.05 GB flat (11.8 GB before). The ~5 KB a frame still
  seen afterwards: next item (not a leak).

### The leftover memory growth: the cache compiled ahead (2026-12-09; the memory-growth plan)
- **Measured from inside**: `cab603_headless --mem-every N` prints a line every
  N frames: the seconds since the start (`t`, added 2026-12-11: speed per interval), RSS, malloc's heap in use (glibc `mallinfo2` uordblks + hblkhd),
  free in its arenas (fordblks), malloc's own mmaps, the recompiler's
  machine code mapped (`rec::code_bytes()`, counted in `code_map`), blocks
  ready / asked / invalidations (`plat::mem_use()`, `core/src/core/platform/threads.*`;
  Windows: RSS alone). The window's F10 `history.csv` has `rss_mb` and
  `heap_mb` columns (TECHNICAL 9b3).
- **The matrix** (`core/tools/dev/mem_matrix.sh [FRAMES] [KIND...]`, 30,000
  frames each, out/mem/): attract, BEGINNER race, race after race, Scud
  MEDIUM, the same with `--gpu 480x270`, with sound, with `M3_NO_JIT=1`.
  Heap in use flat in every one (~500 MB; ~770 MB with the GPU; ~390 MB
  without the recompiler). RSS rose only while the recompiler's mapped code
  rose, and levelled off together, at ~40,300 blocks and ~50 MB of code:
  Scud 659 -> 791 MB by frame 15,000, then 790.9 -> 791.3 MB to 30,000
  (the 0.4 MB = the ~70 new blocks asked); with the GPU 1072.4 -> 1072.8;
  interpreter only: flat from frame 2000 (416.0 MB). No renderer, sound,
  per-race or graft growth.
- **Cause**: the recompiler compiles every block in the cache file
  (`cache/<set>/blocks.bin`, ~40,000) ahead, in the background, with one
  thread on a 4-thread laptop (up to 4 on the 780M PC): ~1 block a frame here,
  so it ran through most of a 30,000-frame run. Each block's code (~1.25
  KB, page-rounded per batch) is kept for the program's life, by design.
  Bounded by the cache (it grows only by new blocks asked).
- **And**: the finished MIR contexts' memory stays free inside glibc's
  arenas (~230 MB fordblks after the cache), counted in RSS. The worker now
  calls `malloc_trim(0)` when its queue empties (glibc only;
  `M3_JIT_NO_TRIM=1` not): Scud 791 -> 599 MB, with the GPU 1072 -> 876 MB,
  flat after. `jit_exact.sh 3000` EXACT.

### The kept code: compiled blocks loaded at start (2026-12-12; stage 1b; `core/src/core/recomp/jit.cpp`)

Every start compiled the whole block cache again (`blocks.bin` holds the
PowerPC words only): ~50 s of three gold cores on the Pixel 3, heating it
into its clock cap before the race (17 "Full speed, stage 1"); ~41 s of
three laptop threads. MIR's IR kept would have saved only ~27% (c2mir 18 s
of 67 s), so the **machine code** is kept: `cache/<set>/code-<os>-<arch>.bin`
(`linux-x86_64`, `win-x86_64`, `android-arm64`; made from the ROMs on the
player's machine, never shared; `M3_NO_CODE_CACHE=1` neither reads nor
writes it).

- **What MIR bakes into code** (read in MIR's source): an item's address
  only through a reference operand (`mir-gen.c` `get_ref_value`): imports,
  data items (c2mir's `.lcN` float constants), and calls to functions it
  did not inline (the call goes to the callee's thunk; x86-64 keeps the
  thunk's address in the function's constant pool, a relative call only if
  in reach); and switch tables (`abs_address_locs`). Everything else is
  relative: x86-64's constants (sign masks) sit in a pool after the
  function, read RIP-relative; ARM64's PC-relative.
- **The check** (`not_movable`, run on every batch): a function whose MIR
  (as inlined; `MIR_gen` restores it after making the code) has no
  reference operand but a call's prototype, no SWITCH / LADDR / JMPI, in a
  module without MIR's own helpers (`mir.*` imports, added while making
  code), can be copied to any address. `M3_CODE_CACHE_LOG=1` prints per
  batch how many are movable and why the others are not.
- **The C made reference-free**: `sqrt` and `d2_fctiw` called through the
  context (`NativeCtx::sqrt_fn`, `fctiw_fn`); the float constants 0, 1,
  2^31, -2^31-1 read from `NativeCtx::k`; `codehit` without its loop
  (three 64-byte lines at most: `stmw` writes <= 128 bytes).
- **Calls MIR leaves in**: MIR stops inlining once a function has grown
  1.5x past 200 instructions, which a block's prologue reaches soon: with
  the helpers as inline functions 40% of the 43,000 blocks kept a call to
  one (blocks of 8+ instructions in 85-98% of cases). Until stage 5a step 2
  those blocks called the helpers through a table in the context (the
  `indirect` form); now the helpers are macros and nothing is called (below,
  "The helpers as macros"). The old note that lifting the inline limit gave
  wrong code at 0x34bdc was C's strict aliasing in c2mir, not the limit.
- **Capture**: `code_map` notes the maps MIR asks for during the batch
  (one context per batch, so they hold only its code and thunks); a kept
  block records its map and the offset of its code (`call_addr`, the code
  itself: blocks no longer go through their thunk).
- **The file**, written at exit when code was made (temporary file, then
  `plat::replace_file`): a header (magic, version, a key: FNV-64 of the
  prelude (the context's layout, the helpers), os-arch, MIR's tag from
  CMake `MIR_GIT_TAG`, the optimisation level), each map's bytes (page
  multiples), then per block: pc, word count (top bit: indirect form), map,
  offset, an FNV-64 of the block's C (`emit_block` under a fixed name) and
  its words. Each block's C is made again at load and compared, so an
  emitter change drops just the blocks it changes (seen: the `codehit`
  change dropped all and they were compiled again); a wrong key, short or
  unreadable file: ignored, compiled as before.
- **Load**: one map for all code (`code_map`), written, then read + run
  (`code_protect`; Android allows this for anonymous maps, MIR does the
  same), the instruction cache flushed; maps keep their 4 KB alignment
  (ARM64's ADRP); each block into `done` with serial 0 (installed if its
  code is in memory, else parked, as the blocks compiled ahead).
- **Measured**: laptop PE 40,993-41,060 blocks, 50 MB, loaded in 0.43 s
  (the C hashes included), start 41 s -> under 1 s; BotE 23,273 blocks
  29 MB 0.26 s; Scud 21,477 blocks 32 MB 0.27 s. Windows (Wine) 41,060
  blocks 0.78 s. Pixel 3: 17,937 blocks, 19 MB, 0.53 s; the headless start
  46 s -> 2 s. The first start (nothing kept) 50 s on the laptop (41 s
  before: the second compiles and the hashes).
- **Checked**: `jit_exact.sh 3000` EXACT with the code loaded, with the file
  away (made fresh) and `M3_NO_CODE_CACHE=1`; `M3_JIT_CHECK=1` on loaded
  code no failures; the Pixel 3 loaded vs its interpreter EXACT (3000
  frames); `win_check.sh kept` (made, then loaded) the same pictures and
  EEPROM as Linux. Not yet: the app's start on the phone and the gold cap
  at its race's start.

### Block linking: blocks run one after another in the dispatcher (2026-12-12; stage 5a; `Cpu::run`)

Plan `local/plans/block-linking.md`. The Pixel 3's profile (17 "Full speed,
stage 2") put 17.6% of the game thread in `Cpu::run` between blocks of 6.3
instructions.
- **MIR has no ordinary tail call**: `__builtin_jcall` (`MIR_JCALL`) jumps
  without a return address and is only for functions with no arguments and no
  result that leave by `__builtin_jret` (MIR.md "MIR_JCALL and MIR_JRET":
  for threaded interpreters; c2mir rejects arguments). Our blocks are
  `u32 f(struct ctx*)`, so "a block jumps to the next" in the generated code would
  need nested calls (the host stack growing by a frame a block, up to ~400 in
  a slice of one scan line) or a new no-argument ABI (the context in a global
  register, a MIR-made entry, the kept code taught JCALL / JRET). Not done.
- **Done instead, in the dispatcher**: after a block ran to its end (not
  stopped early, no device access), `Cpu::run` stays in an inner loop: the
  next pc's entry from `ntab`, and if it is ready and fits in the budget it
  runs at once. Leaves the loop as the outer loop would: a device access (`io`),
  a stop before an instruction (`forced`), a block ending in a short branch back
  taken (the poll-loop skip must see each turn: called there as before), no
  ready block, no room. Not with `M3_JIT_CHECK` (the old path, block by block).
- **Why it is exact**: nothing the outer loop checks between instructions
  can change between two blocks. MSR (EE) changes only by `mtmsr` / `rfi`,
  never translated; the interrupt line, `stop` and the page table only through
  device accesses, which end the chain; with EE on, DEC cannot pass zero within
  the budget, and the budget moves by k exactly as the slice's end and DEC's
  zero do (`budget -= k`); blocks are put in only at a slice's start (`poll`)
  and dropped only by the interpreter's stores.
- **The clock once a chain**: the per-block `tick` (an integer divide by
  `tb_divider` on ARM64, a hot spot in `Cpu::run`'s profile) is replaced by
  `pending`, the instructions run and not yet ticked: each block gets
  `tbf = tb_frac + pending` (its time base and DEC reads are the state's
  plus `(tbf + idx) / TBDIV`) and `synced = -pending` (a device access ticks
  `idx - synced`, `io_sync`), and `pending = k - synced` after it; one `tick`
  when the chain ends or before the poll skip. Generated code unchanged (the
  kept code stays valid).
- **Measured**: the race (`jit_exact.sh`'s presses, 3000 frames) 55.9% of
  block entries linked, 70.6% in the BEGINNER race with the autopilot. Laptop
  (headless race 3600 frames, `M3_JIT_WAIT=1`, old and new alternately): no
  change seen (14.6-15.4 s both). Pixel 3: 17 "Full speed, stage 5a".
- **Checked**: `jit_exact.sh 3000` EXACT, with `M3_REBOOT_AT=1500` 3200
  EXACT; `M3_JIT_CHECK=1 M3_NO_JIT_CACHE=1` 600 frames 6732 runs, 0 failed;
  the Pixel 3 3000 frames EXACT against its interpreter; `win_check.sh jit`
  the same pictures and EEPROM. The headless summary prints `linked N (x%)`.

### The helpers as macros: no calls in translated code (2026-12-12; stage 5a step 2; `ppc_emit.cpp` `prelude`)

Plan `local/plans/inline-helpers.md`. The Pixel 3's profile had ~13% of the
game thread in the helpers translated blocks called through the context's
table (`h_codehit` 4.0%, `h_ld32` 2.2%, `h_st32` 1.6%, `h_rs` / `h_fromf` /
`h_fprf` ~3%).
- **Macros, not functions**: the prelude's `bs32` ... `codehit` are
  `#define`s, expanded by c2mir's preprocessor, so MIR's inliner and its
  growth limit are not involved and no block calls anything. An argument used
  more than once is held in a GNU statement expression's local (`({ u32 h_v
  = (v); ... })`, `h_` names no block uses; c2mir accepts them unless
  pedantic); the puns through compound literals of the unions (`((union
  du){ .d = (x) }).u`; parameters named `x`, as `.u` / `.d` would be taken
  for them). The `indirect` form, `helper_table()`, `NativeCtx::helpers` and
  the "compiled again" pass are gone; the kept file is version 2 (old files
  dropped whole). `M3_CODE_CACHE_LOG=1`: every block movable.
- **c2mir's strict aliasing** (found here): c2mir gives each memory access
  an alias class by its C type (`get_type_alias`: every basic type but the
  char types), and MIR takes two classes that differ for memory that cannot
  overlap (`may_alias_p` in `mir-gen.c`). With `st64` and `ld32` inlined in
  one function, block 0x34bdc (`fctiwz`, `stfd` to r1+8, `lwz` from r1+0xc,
  twice) read the old word: `M3_JIT_CHECK` failed there, as when the inline
  limit was lifted before. The game's memory has no types, so after c2mir
  every memory operand of the batch's functions gets alias 0 ("may alias
  anything") before `MIR_link` (`Jit::work`). MIR is not patched.
- **Measured, laptop**: the race (headless 3600 frames, `M3_JIT_WAIT=1`,
  each build its own kept file, alternately) 13.1, 13.1, 13.7 s before,
  11.4, 11.7, 11.7 s after (-12%). Pixel 3: no change (17 "Full speed, stage 5a", step 2). The first start (nothing kept, PE, 600
  frames `M3_JIT_WAIT=1`) 90 -> 149 s, the kept file 52 -> 70 MB (Windows
  66 MB); loading unchanged (<1 s).
- **Checked**: `jit_exact.sh 3000` EXACT with the file made fresh and
  loaded, `M3_REBOOT_AT=1500` 3200 EXACT; `M3_JIT_CHECK=1 M3_NO_JIT_CACHE=1`
  600 frames 6784 runs 0 failed, BotE 4536 and Scud 1395 runs (1200 frames)
  0 failed; `win_check.sh jit` and `kept` the same pictures and EEPROM; the
  Pixel 3 3000 frames (kept code loaded) EXACT against its interpreter.
- **c2mir's "number N is out of range" warnings** (`3u`, `8`, `0xffffu`: a
  few on the laptop, 40-120 a first start on the phone, also before this
  change): c2mir parses the number right and then reads a stale `errno`;
  not set by our allocator (keeping `errno` across `ctx_malloc` / `ctx_free`
  changed nothing). Harmless: the values are right (the checks above).

### The code-hit test with two lookups (2026-12-12; `ppc_emit.cpp` `prelude`, `codehit2`)

Plan `local/plans/arm64-codegen.md` step 1. `codehit(cb, ea, len)` looks up
the translated-code bitmap (one bit a 64-byte line) for the first line
`a`, the last `z` and the middle `k = (a + z) / 2`, so `stmw` (up to 128
bytes, three lines) needs no loop. When `len` <= 64, `z - a` <= 1 and `k`
is `a`: the third lookup is wasted. `codehit2` drops it; the emitter uses
it for every store (1, 2, 4, 8 bytes), `dcbz` (32, aligned) and
an `stmw` of 16 registers or fewer; `codehit` stays for longer `stmw`.
- **Measured**: Pixel 3 race (`ab4.sh`: 3000-7000 with `--drive 2900`,
  kept code each, alternately, gold cap 0) 10.72, 10.69, 10.67 ms a frame
  after against 11.01, 11.35, 11.01 before (-2.9% median); laptop race
  (3600 frames `M3_JIT_WAIT=1`, each build its own folder and kept file)
  12.47, 12.37, 12.74 s before, 12.22, 12.21, 12.19 s after (-2.5%). Kept
  file: laptop 69.9 -> 67.5 MB, phone 25.6 -> 24.9 MB; first start 165 -> 160 s.
- **Checked**: `jit_exact.sh 3000` EXACT, `M3_REBOOT_AT=1500` 3200 EXACT;
  `M3_JIT_CHECK=1 M3_NO_JIT_CACHE=1` PE 600 frames 1198 blocks, BotE 140,
  Scud 2000 frames (race) 2575, 0 failed; the Pixel 3 3000 frames EXACT
  with the code compiled fresh and loaded from the kept file. Windows not
  run (the change is in the generated C only, the same on every system).

### Logical immediates in MIR's ARM64 back end (2026-12-12; `core/src/core/recomp/mir-patches/aarch64-logical-imm.patch`)

Plan `local/plans/arm64-codegen.md` step 2 (the maintainer's OK to patch
MIR). MIR's ARM64 back end had `and` / `orr` / `eor` only with three
registers, so every mask (the code-hit test's line index and bit, the
page lookup, the swaps' byte masks) cost a `mov` (or `mov` + `movk`)
first: 18.7% of the translated code's samples on the Pixel 3.
- **The patch** (our own, applied to MIR's fetched source by CMake: `git
  apply`, skipped when already applied; its name goes into the kept code's
  key, `M3_MIR_TAG`): pattern lines `and` / `orr` / `eor` `Rd, Rn, #imm`
  (64-bit, operand letter `G`) and `Wd, Wn, #imm` (32-bit, `g`) beside the
  register forms, and `logical_const_p`: a value is a bitmask immediate when
  it repeats in elements of 2-64 bits and an element is one run of ones,
  rotated (a 32-bit value is first doubled into 64 bits; all zeros and all
  ones are not encodable). It returns the N bit (element 64), `immr` (the
  rotation) and `imms` (the element size and ones - 1). The letters are not
  hex digits: the replacement parser reads hex as the opcode.
  MIR's passes keep a constant in an instruction when the back end has a
  pattern for it (`target_insn_ok_p`), so no other change was needed.
- **Checked off line**: every valid (N, immr, imms) decoded by the ARM
  rule (our own decoder) gives 5334 distinct 64-bit and 1302 32-bit values
  (the known counts); `logical_const_p` returns an encoding of each that
  decodes back to it, and refuses 2 million random and near-miss values
  not in the sets; six instructions' words agree with `llvm-mc`.
- **Measured**: Pixel 3 race (`ab5.sh`: frames 3000-7000 with `--drive
  2900`, kept code each, alternately, 90 s rests, gold cap 0) 10.15,
  10.14, 10.18 ms a frame against 10.74, 10.71, 10.75 for step 1 (-5.4%).
  Kept file on the phone 24.9 -> 23.2 MB (-7%: the `mov`s gone). The
  laptop's code is unchanged (x86's back end is not patched; only the
  kept file's key changes, so it is made again once).
- **Checked**: the Pixel 3 3000 frames EXACT with the code compiled fresh
  and loaded from the kept file (`ex4.sh`); `M3_JIT_CHECK=1
  M3_NO_JIT_CACHE=1` on the phone: PE 600 frames 8494 runs 0 failed, BotE
  1200 frames 4482 runs 0 failed, Scud 2000 frames 2779 runs 10 failed:
  the same 10 (blocks 0x4f680-0x4f690) without the patch, a NaN's sign
  (next heading). Laptop `jit_exact.sh 3000` EXACT; Windows builds (the
  patch applied to a clean MIR source).

### A byte-swap instruction in MIR (2026-12-12; `core/src/core/recomp/mir-patches/bswap-insn.patch`)

Plan `local/plans/arm64-codegen.md` step 3. MIR had no byte swap, so the
prelude's `bs32` (every guest load and store: the game is big-endian) was
c2mir's shifts, masks and ors: 11 ARM64 instructions, 13.6% of the
translated code's samples on the Pixel 3. Our second patch to MIR (after
`aarch64-logical-imm`; both in `MIR_PATCHES`, both names in the kept key)
adds two instructions, `bswap` (64 bits) and `bswaps` (the low 32 bits;
like the other `...S` instructions the upper half is not defined: c2mir
extends where a 64-bit value is wanted), and c2mir builtins for them:
- **Where**: `mir.h` (the codes, after `LDNEG`), `mir.c` (descriptions),
  `mir-interp.c` (MIR's interpreter: dispatch label and a case each),
  `mir-gen.c` (GVN folds a constant operand), `mir2c` (prints
  `__builtin_bswap..`), c2mir (`__builtin_bswap32` / `__builtin_bswap64`:
  one integer argument, `unsigned` / `unsigned long long` result, one
  instruction, usable in a condition like any value; `__has_builtin` knows
  them). Back ends: ARM64 `rev Wd, Wn` / `rev Xd, Xn`; x86-64 `bswap`
  (`0F C8+r`, one operand read and written: in the back end's list of
  instructions whose output is their input). x86's encoder put the `+r`
  register into the first opcode byte; it now goes into the last (the
  only other user, `mov r, imm64`, has a one-byte opcode). Other back ends
  (ppc64, s390x, riscv64) have no pattern: not built here.
- **The prelude**: `bs32(v)` is `__builtin_bswap32((u32)(v))`, `bs16(v)` is
  `__builtin_bswap32((u32)(v)) >> 16` (the low 16 bits swapped, upper
  bits ignored as before), `bs64` is `__builtin_bswap64`. `BS32E` is gone.
- **Making the patch**: `git -C build/_deps/mir-src add -A` with the first
  patch applied, edit, `git diff` (only the new changes), `git reset`. Both
  patches apply in order to a clean clone and each passes CMake's
  `git apply --reverse --check`.
- **Measured**: Pixel 3 race (`ab6.sh`, as step 2's `ab5.sh`: frames
  3000-7000, `--drive 2900`, kept code each, alternately, 90 s rests)
  8.98, 8.96, 8.99 ms a frame against 10.13, 10.18, 10.11 for step 2
  (-11.4%). Kept file on the phone 23.2 -> 20.5 MB.
  Laptop race (3600 frames `M3_JIT_WAIT=1`, each build its own folder
  and kept file, alternately) 10.49, 10.63, 10.73 s against 10.91, 10.91
  s for the build before (~-2%).
- **Checked**: laptop `jit_exact.sh 3000` EXACT, `M3_REBOOT_AT=1500` 3200
  EXACT; laptop `M3_JIT_CHECK=1 M3_NO_JIT_CACHE=1` 600 frames PE 3392
  runs, BotE 1968, Scud 895, 0 failed; the Pixel 3 3000 frames EXACT
  fresh and from the kept file (`ex5.sh`); phone JIT_CHECK (`jc5.sh`) PE
  8484 runs 0 failed, BotE 4533 0 failed, Scud 2726 10 failed (the same
  NaN-sign blocks 0x4f680-0x4f690 as before, next heading); Windows
  build under Wine (`win_check.sh jit`) the same pictures and EEPROM as
  Linux. MIR's interpreter and mir2c cases are not run by us.

### The poll skip for rotated loops; no chain break at loops it never takes (2026-12-12; ARM64 codegen step 4a; `Cpu::skip_poll_loop`)

- **What**: `poll_loop_pure` now gives three verdicts (`POLL_NO`,
  `POLL_PURE`, `POLL_FIXED`). A loop that reads a register before the
  turn writes it (a rotated loop) and reads no timer (`mftb`, `mfdec`) is
  `POLL_FIXED`: before each skip, `fixed_point` runs one turn from the
  loop's head (no tick, state and `io_reads` put back) and the skip goes
  on only if GPRs and CR come back unchanged, with no device read and no
  exit. Then every later turn is the same one until memory changes, which
  happens only where the skip stops anyway (section 7). With a timer read
  a carried value could go stale while time is jumped, so those stay
  `POLL_NO`.
- **The chain**: `skip_poll_loop` returns true for a loop it can never
  take (CTR loop, `bcl`, `POLL_NO`); the chain then clears that block's
  `last_bc`, so later turns of that loop run linked instead of leaving the
  chain for a skip that never comes. `last_bc` is used for nothing else;
  a block compiled again sets it afresh. The generated code is unchanged
  (same kept-file key).
- **Loops found**: PE 0x4c9a0-0x4c9a8 (the RAM-flag wait, 39M turns in a
  6000-frame race), 0x350b8, 0xb9bd8 (the `strlen`: verdict `POLL_FIXED`
  but the pointer moves, so the fixed-point test always fails); BotE
  0x4c6cc, 0x3022c, 0x3f97c; Scud none (`M3_POLL_LOG=1`).
- **Measured**: laptop, 3600 frames `M3_JIT_WAIT=1` (mostly boot and
  attract, race from 2900), alternately: 11.0 / 11.5 / 11.5 s -> 9.75 /
  10.03 / 10.05 s (-12%); block calls 342.5M -> 303.5M, linked 52.4% ->
  69.0% (calls from `Cpu::run` 163M -> 94M); cycles skipped 81.4% ->
  82.5%. Pixel 3 (`ab7.sh`: `hl_pl` against `hl_bs`, both kept code
  `code-v5`, frames 3000-7000 with `--drive 2900`, 90 s rests): 8.78, 8.73
  ms a frame (one run 9.40, slow throughout, boot too) against 8.99, 9.05,
  9.00 (-2.5%); frames 0-3000 13.97 s against 15.88 s (-12%); linked
  70.6% -> 83.4%.
- **Checked**: skip on against off (interpreter, 3000 frames, PC every
  slice + RAM): PE, BotE, Scud exact; laptop `jit_exact.sh 3000` EXACT,
  `M3_REBOOT_AT=1500` 3200 EXACT; Pixel 3 `ex6.sh` EXACT fresh and kept.

### Blocks that run on past a bc not taken: fewer calls, no faster (2026-12-12; ARM64 codegen step 4b; not kept)

- **Tried**: a block went on past a conditional `bc` without link (taken:
  `npc = target; n = idx + 1; goto out`); the block told the dispatcher
  how it left in `ctx.io` (1 a device access, 2 a stop the interpreter
  takes over, 3 a short `bc` back taken, which is all the poll skip needs,
  `bpc = start + 4 (k - 1)`), so `k < len` no longer meant a stop.
  `last_bc` became a count of a block's short loops (cleared only when its
  one loop is never skippable). Exact: `jit_exact` 3000 and across a
  reboot, BotE and Scud JIT against interpreter, `M3_JIT_CHECK` 3000
  frames 0 failed for all three, Windows under Wine the same, Pixel 3
  fresh and kept EXACT.
- **Past every bc** (backward ones too): laptop 3600 frames calls 303.5M
  -> 255.7M (-16%), 5.9 -> 7.1 instructions a call, but 10.3 -> 10.75 s
  (+4%): a loop's block now carries the code after the loop, so every
  turn loads and stores more registers.
- **Past forward bcs only** (backward ones end the block as before):
  laptop calls -12% (267.4M), linked 69.0% -> 64.9%, time the same
  (9.06-9.75 s against 9.17-9.23 s); entries from `Cpu::run` unchanged
  (94M). Pixel 3 race (frames 3000-7000, kept code each, 90 s rests): 8.84
  / 9.54 / 8.77 ms a frame against 9.49 / 8.74 / 8.76 (one slow run each:
  the same); calls -17% (707.7M -> 588.4M); kept file 20.5 -> 33.7 MB.
- **So**: the cost on arriving at a block (TECHNICAL 17 "Block entry on
  ARM64 after steps 1-3") is not the number of calls: a taken exit inside a
  longer block pays the same entry and exit, plus more register loads at
  entry. Not kept (bigger kept file, slower compile, no gain); the patch
  is in the maintainer's notes. Step 4c (loops inside a block) would cut
  calls the same way and is not planned on these numbers.
- **Found on the way**: blocks compiled ahead from `blocks.bin` (and kept
  code) are put in whenever memory matches, whatever the list's shape. A
  list a different block rule made (a branch inside it that the current
  emitter treats as an end) compiled to code that ran on past that branch:
  jit_exact failed with the first variant's cache present. A rule change
  must change `blocks.bin`'s magic ("2DB1") and the kept file's version.

### Scud on ARM64: a NaN's sign differs between the interpreter and translated code (2026-12-12; fixed 2026-12-13)

Found with `M3_JIT_CHECK=1` on the Pixel 3: blocks 0x4f680-0x4f690 of
Scud (`fadds f1,f1,f1; fneg f1,f1; fmadds f12,f12,f1,f15; ...`) left
quiet NaNs `7ff8...` after the interpreter and `fff8...` after the
translated code. The block's inputs (printed on the phone): f1, f15,
f16, f17 all the positive quiet NaN, f12-f14 zero. So `fmadds
f12,f12,f1,f15` has two NaN operands: f1 (negated by the fneg) and f15.

**The cause: which NaN wins was left to the host.** The PowerPC gives
the first NaN operand in the order **A, B, C** (quieted, sign kept; for
fnmadd / fnmsub too, which do not negate a NaN), and when the NaN is
born (inf - inf, 0 x inf, sqrt of a negative) the default NaN
`7ff8000000000000`. Our C `a * c + b` gives whichever operand the host's
add instruction favours, and the compiler is free to swap the add's
operands: clang on ARM64 (the interpreter) put b first, MIR put the
product first. On x86 both picked c, which is also wrong; and x86's own
default NaN is `fff8...`, so every born NaN differed from the 603 on
the PC.

**The fix, for the multiply-adds only** (fmadd, fmsub, fnmadd, fnmsub,
single and double): when the result is NaN it becomes the PowerPC's
(`nan_of` in ppc.cpp for the interpreter; the generated C calls the same
out of line, `{ double h_t = ...; if (h_t != h_t) h_t = c->nan_fn(xo5,
a, b, c); ... }`, `NativeCtx::nan_fn` = `ppc::ppc_nan`, `rs(...)` for the
single forms). After it: laptop `jit_exact` 3000 and across a reboot
EXACT; JIT_CHECK failed 0 for PE, BotE and Scud on the laptop and the
Pixel 3 (Scud had 10 there); Windows under Wine the same as Linux.

What it costs (Pixel 3, PE race frames 3000-7000 with kept code, against
the code before, which runs 35.2-35.3 s from a cool start): every float
arithmetic operation fixed, inline in the generated C (`np1`..`np3`
macros): 37.4 s, +6%, kept file 20.5 -> 23.6 MB; every operation, the
fix out of line: 36.8-36.9 s, +4%, 22.6 MB; the multiply-adds only, out
of line (kept): 35.6 s at best, about +1%, 21.9 MB.

Still left to the host (no check fails on either host): fadd / fsub /
fmul / fdiv with two NaN operands (the compiler may swap a commutative
add's or multiply's operands; nothing seen), and born NaNs outside the
multiply-adds on x86 (`fff8...`, the 603 `7ff8...`; the same in the
interpreter and translated code, so only against a real 603). Neither
is known to change the play. Not handled (both hosts quiet it the same way, so no check fails): `lfs`
of a signalling NaN; the 603 converts it to double without quieting,
the host's float-to-double conversion sets the quiet bit.

### Scud crashed on ARM64: MIR's leaf functions and x18 (2026-12-16; `core/src/core/recomp/mir-patches/aarch64-leaf-lr.patch`, `aarch64-x18-android.patch`)

- **What was seen**: the Pixel 3's app (v0.1.11) died in every Scud Race
  Plus race after ~3.5 minutes, linked or single: SIGSEGV on the game
  thread with pc = lr = 0x88888888. Daytona ran 382 s without it; the
  laptop (x86-64) never; the ARM64 `cab603_headless` on the phone did the
  same (`--data data/scudplus`, the RACE presses, `--drive 3800`), with or
  without sound, with or without the kept code, at MIR opt 0, 1 and 2 (the
  symptom moved: SIGBUS at a small address at 0 and 1), between frames
  8800 and 8900; `M3_NO_JIT=1` (the interpreter) ran on, and
  `M3_JIT_CHECK=1` flagged nothing before the crash.
- **How found**: a throwaway SIGSEGV handler in headless (a ring of the
  last 16 blocks the dispatcher entered and their native addresses, the
  registers from the ucontext, 8 KB of the last block's machine code to a
  file, disassembled with the NDK's `llvm-objcopy -I binary` +
  `llvm-objdump`). The block at guest 0x53ED0 (Scud's colour routine in
  RAM, from 0x53EA0: four bytes of a word added to four others and each
  compared with 0x100, cr0-cr7 all set, then `blt`s) compiled to a leaf
  function with **no prologue** that put the condition register in **w30**
  (`orr w30, w13, w7`) and ended in `ret`: cr = 0x88888888 (all eight
  compares "less than") became the return address.
- **The bug** (MIR `mir-gen-aarch64.c`, `target_make_prolog_epilog`): x30
  is allocatable (not fixed, and "call used", so not counted among the
  saved registers), and a leaf function that uses no callee-saved register
  and no stack slot gets no prologue, so lr is never saved. Any leaf with
  enough values live to reach x30 returns to garbage, on every ARM64 OS.
  **Fix** (`aarch64-leaf-lr.patch`): a leaf using x30 gets the prologue
  (which stores lr at [sp+8] and the epilogue loads it back).
- **Also, Android's x18**: the registers showed guest data in x18
  (0x88888880). x18 is the platform register; Android keeps its shadow call
  stack there, and MIR reserved it only for Apple. Not this crash (after
  the x18 fix the colour went to x17 and the crash stayed), but code that
  clobbers x18 breaks any platform function on that thread that uses the
  shadow stack. **Fix** (`aarch64-x18-android.patch`): fixed on Android too.
- Both patches' names are in the kept code's key: old `code-android-arm64.bin`
  files are ignored ("not for this build") and made again.
- **Checked**: the phone's headless Scud run to frame 16000 (204% of real
  time), its eight pictures (every 2000 frames) byte-equal to the laptop's
  same run; ctest. Released in v0.1.12 (2026-12-17): the CI-signed app
  installed over 0.1.11 (`adb install -r`, its data kept) ran a scripted
  Scud run of 20000 frames in the window (344 s, 101% of arcade speed, four
  races started), no crash (0.1.11 crashed at ~210 s).

### The run's statistics count from the last power on (2026-12-17; `Cpu::reset`)

- **Seen** while writing the guide's "Try it" runs: a headless race from a
  new save folder printed `213.3% of the instructions run translated`.
- **Cause**: the board powers on again at frame 400 when it makes a new
  EEPROM single (`Model3::single_if_new`), and `Cpu::reset` sets `cycles`
  to 0, while the statistics (`poll_skipped`, `native_insns`, calls,
  links, device accesses, the `interp_*` counts) went on from the first
  power on. Only the summary's percentages were wrong; runs from an
  existing EEPROM (every check and `jit_exact.sh`) never power on again.
- **Fix**: `Cpu::reset` zeroes them too, so the summary covers the span
  since the last power on. The same race then printed 99.5% translated,
  303.5M calls (5.9 instructions each), 69.0% linked, 82.5% of the cycles
  skipped: the numbers of "The poll skip for rotated loops" above.
  `jit_exact.sh 3000` EXACT after it.
- Also seen: with a new save folder headless loads the kept code twice
  (`enable_recompiler` before `single_if_new`'s run and again after
  power on), ~1.3 s each on the laptop; only on that folder's first start.

## 9. The controls (stage 6; `core/src/core/ui/`)

### 9a. The cabinet's inputs (read from the game's own INPUT TEST)

Found with `cab603_headless --press` (`iN=HEX` holds bits of IN0 / IN2) in the
TEST menu's INPUT TEST (F2; three SERVICE presses from EXIT reach it),
one bit or combination per shot. MAME's port names for IN2 (`Shift 1` =
0x40 and so on) are labels only, not how the game reads the lever.

- IN0 (active low): 0x01 coin, 0x04 test, 0x08 service, 0x10 start.
- IN2 (active low): 0x01..0x08 **VIEW1..VIEW4** (each a camera, chosen
  directly: 1 bumper, 2 bonnet, 3 behind = the game's default, 4 far
  behind; pressed during the countdown they do nothing).
- **The 4-speed lever is an H gate on four bits**: 0x10 the left column,
  0x20 the right column, 0x40 the upper row; 0x80 is not read. Gear 1 =
  0x50, 2 = 0x60, 3 = 0x10, 4 = 0x20; no column bit = neutral. (The INPUT
  TEST shows SHIFT1..4; in a MANUAL-4 race the speed readout shows the
  gear, "(1)".."(4)", checked for all four; in the rolling start an H-gate
  icon shows instead.) So the lever must be **held** in a gear: a key that
  pressed 0x40 or 0x80 alone (our first keys) was neutral.
- Analog 0 steering (0x80 centre), 1 accelerator, 2 brake (0 = released).
- The selects (course, car, AT/MT) are made with the wheel and the
  accelerator; the lever held in gear 1 all the time changes nothing
  there (a game starts and races as before).

### 9b. Bindings, settings, controllers

`core/ui/bindings.*`: the actions (steer left / right, accelerate, brake, shift
up / down, gears 1-4, change view, views 1-4, start, coin, test,
service), each one key and one controller input, stored as SDL names.
Controller inputs: gamepad names (`a`, `leftshoulder`, `leftx-`,
`righttrigger`) or, for wheels and other joysticks SDL does not map as
gamepads, `jbuttonN`, `jhatNup`, `jaxisN-`/`+` (half an axis from the
middle) and `jaxisN~+`/`~-` (the whole axis: pedals; `~-` when the pedal
rests at the top). `core/ui/settings.*`: `save/settings.ini` (dead zone, keyboard
steering speed, bindings), read at start and written back so it lists
everything; unknown names give a warning and keep the default; Escape,
F9, F11, F12 cannot be bound. `core/ui/controls.*` (SDL): opens every pad and
joystick (hot plug), reads keys from `SDL_GetKeyboardState`, and keeps:
- **the lever**: a gear 1-4 (starts in 1, never neutral); shift up / down
  move it on a press, gear N puts it straight there; IN2 holds that
  gear's bits all the time (the game ignores them in AUTOMATIC);
- **the view**: change view steps VIEW1..4 (from VIEW3, the game's
  default) and holds that button while the key is held (so "hold VIEW"
  works); view N presses that one;
- **steering**: keys eased (full lock in 1/`steer_speed` s, back twice as
  fast), plus the sticks / wheel axes outside the dead zone.
Defaults: arrows, A / Z shift, V view, F5-F8 views, 1 start, 5 coin, F2 /
F3; pad: left stick, RT / LT pedals, RB / LB shift, Y view, Start, Back
coin. `cab603 --controllers` lists what is connected; `M3_LOG_PAD=1 cab603` prints
each joystick axis / button / hat as it moves, for a wheel's numbers.
Force feedback: 9c4. Not yet: START short / long
on a pad (with the pause menu), a rebinding screen (stage 7).

### 9b4. Wheels: their own dead zone, steering range, bound to their device (2026-12-10)

Checked only with a virtual wheel (`core/tools/dev/vwheel.py`, uinput), never a
real one. A wheel is a joystick SDL does not map as a gamepad (most wheels
on Linux); its inputs are `jaxisN-`/`+` (steering), `jaxisN~-` (a pedal
resting at the top, as most wheels' pedals: 255 at rest, 0 pressed),
`jbuttonN`, `jhatN...`.

- **Bound to their device.** A joystick binding now carries the device's
  SDL name: `jaxis0-@Cab603 virtual wheel` (`Controls::joystick_moved`
  adds it; `Source::device`; the menu shows the input without it). Before,
  `jaxisN` was read from every joystick, and on this laptop the keyboard (a
  Ducky One 3) shows as a 10-axis joystick whose axes rest at one end: it
  held steering full left and both pedals down. A binding without `@`
  (older settings) still reads every joystick. A device's name can differ
  between Linux and Windows: bind again after moving the settings.
- **Settings > Controls, "Wheel and stick"**: Wheel dead zone (0 by default;
  `wheel_dead_zone`), Wheel turn for full lock (`wheel_range`, 20-100 % of
  the wheel's turn each way; a 900-degree wheel at 30 %: 135 degrees), Stick
  dead zone (`dead_zone`, 15, gamepad sticks only). Steering from a wheel:
  `min(1, (|x| - dead) / (1 - dead) / range)`.
- **Labels**: the font has no minus sign or bar arrows ("Axis 0 ?"); now
  "Axis 0 -", "Axis 0 +", "Axis 2 pedal". The column is "PAD OR WHEEL".
- `M3_LOG_PAD=1` also prints what the cabinet gets when it changes:
  `cabinet: steer 80 gas 00 brake 00 gear 1` (steer 0x80 the middle).
- Test (2026-12-10, the window, SINGLE EEPROM): bound in settings.ini,
  steer 0.5 / -1 / 0.02 gave 0xC0 / 0x01 / 0x83; gas full / half 0xFF /
  0x7B; brake 0xFF; paddles 1-2-3-2, the H shifter's 4 straight to 4. With
  dead 10 and range 50: 0.05 / 0.25 / 0.6 / -0.3 gave 0x80 / 0xAA / 0xFF /
  0x48, as the formula. Bound through the menu (UI script, wheel moved):
  `jaxis0-`, `jaxis0+`, `jaxis2~-`, `jaxis3~-`, each with `@` the device;
  the two settings stepped and saved. Not checked: a real wheel's feel, a
  wheel SDL maps as a gamepad (it would use the stick dead zone); force
  feedback: 9c4.

### 9b2. The pad's Start held on the selects

  - **The pad's Start held on the selects** (2026-12-09; step 1 of
    the Scud extras plan). Before, the pad's Start reached the
    game only as a 0.15 s pulse (`Controls::pulse_start`) and a hold of
    0.5 s opened the pause menu, so START could never be held into a
    select. Now the game thread sets `board_selecting` (dayto2pe and
    game mode 0x105005 = 0x0d) after each frame; a Start pressed while
    it is set calls `Controls::hold_start(true)` (plus the pulse, so a
    tap shorter than a frame is still seen) until the button comes up,
    wherever the window then is (our COURSES screen included), and the
    pause is not opened by that press. Other sets (Battle on the Edge,
    Scud's own program) keep the old behaviour: their select modes are
    not known. Checked in the window with `M3_UI_SCRIPT` "T-U:PadStart"
    (pushes the pad's Start events): START held 288 frames for 5 s on
    the course select, 172 for 3 s on the car select, 115 for 2 s on
    the AT/MT select, no pause; a tap in the attract a 8-frame START
    that started the game; a 1.5 s hold in the attract the pause menu.
  - **PE's own TIME ATTACK**: with START held, PE's AT/MT select shows
    "TIME ATTACK" and the line "hold the start button and decide with
    the accelerator" (seen in the window's picture). So that mode,
    unreachable from a pad before, now is. Not raced or compared with
    MAME.

### 9b3. The state dump (F10; `core/src/core/ui/state_dump.*`, `core/src/core/platform/threads.*`, 2026-12-09)
For slow play seen only on the player's machine (bug 18: SB's frame rate
falling to single digits, the CPU at 100%). F10 (fixed, everywhere in the
window; on a pad both sticks pressed in, L3 and R3, held 1 s: the phone, 17
"Phase 4") makes `<save>/dumps/YYYYMMDD-HHMMSS/` and writes:
- `info.txt`: set, window mode, frames, pictures, GPU name, window / drawn
  size, msaa, bloom, widescreen, smoothing; the threads' time so far.
- `history.csv`: the picture thread keeps a row a second for ten minutes
  (board and picture rates, board / scene ms a frame, tile layers /
  renderer ms a picture, the process's CPU %, frame, frames late, window
  mode, PE's game mode 0x105005, Scud course, special, a pack being made,
  the process's RSS and malloc's heap in use, MB):
  when it turned slow, and what changed then.
- `threads.txt` (a thread of its own, 3 s from the key): each thread's CPU
  % (Linux `/proc/self/task/*/stat`; none on Windows), state, last core,
  kernel wait (`wchan`); the machine before and after (load, memory, the
  process's RSS and context switches, each core's clock against its max,
  governor, platform profile, hwmon temperatures and power, amdgpu busy %
  and clock level). Our threads are named (`plat::name_thread`): `game`,
  `jit N` (one recompiler per board: the game's, and each maker's), `pack
  maker`, `pack loader`, `dome maker`, `dome loader`, `logo maker`,
  `course pictures`, `special maker`, `rom import`, `lobby join`, `state
  dump`; the picture thread is the process's own (`cab603`).
- `game.txt` and `ram.bin` (the game thread, told by `dump_game`): the work
  RAM at the key; then 288 frames (5 s) measured, or 30 s of wall time,
  not while paused: ms a frame for the board split by `Model3::profile`
  (main CPU, sound board, music boards, SB's special sound board; timed
  only while set), the scene and hand-over; process CPU; game state
  (modes, course, mirror, special, its sound board, Scud race music, link,
  audio queued); the Scud packs' states; PREPARE's jobs under way
  (`preparing:`, `Preparer::making`); the last scene's sizes (vertices,
  instances, objects, toys, lights); DMA / SCSI runs; the recompiler's
  counts and their growth (blocks ready, asked, dropped, invalidations,
  compile seconds: code translated again and again would show here); the
  main CPU's 40 commonest PCs at the end of its run slices
  (`pc_samples`, as `cab603_headless --pc-hist`; look them up with
  `core/tools/dev/fn.py`).
- `picture.png` (the next picture drawn), `settings.ini`, `slow.log`.
The window's title names the folder for 8 s; a line goes to the console
and `slow.log`. Checked on this laptop (window, BEGINNER race,
`M3_UI_SCRIPT="40:F10"`): every file written; the race's 5 s measured
(board 9.9 ms a frame unthrottled: CPU 7.6, sound 1.4, music 0.9); the
threads' table caught PREPARE's dome maker (93%) and its recompiler beside
the game (96%).
- **PREPARE's jobs named** (2026-12-19, written for the guide's 15c): a
  window at the arcade's pace with the dome not yet made ran the race at
  34 frames a second (board 28.6 ms a frame; the dome maker 71% of a core,
  its `jit 0` 35%, on the laptop's four threads); the slow-play line said
  only "Scud pack being made no". The slow-play line now ends `preparing
  <jobs>` and `game.txt` has `preparing: <jobs>` (or `nothing`). With
  the dome made: 57.5 frames a second, board 7.4 ms, no slow lines. `ram.bin` comes from the player's ROMs: kept out of git and
releases like any capture.

### 9c. The outputs: lamps and the drive board (not modelled yet)

`M3_IO_LOG=FROM-UNTIL cab603_headless ...` prints the 315-5649's reads and
writes (`io w 04 = c2 frame 724`: offset, value, frame). Over a 3000-frame
race the game writes port A (EEPROM, 15k), port E (74) and port F (~1 a
frame). Offsets: our 0..6 = ports A..G; port E is Supermodel's register
0x10, port F its 0x14.
- **Port F: lamps.** Supermodel's table (start 0x04, VIEW1..4 0x08..0x40,
  leader 0x80) fits what the game writes: 0x80 blinking in the attract,
  0x20 (the VIEW3 lamp, the view in use) blinking in the race, 0x01 at
  the coin (a coin counter, a guess).
- **Port E: commands to the drive board** (MAME sends port E to the
  billboard and has no drive board; Supermodel sends it to both). In our
  race: 0xCB, 0xC1 at boot; 0xC2, 0xC4, 0xC6, 0xC7 at coin / selects /
  race start (board modes); 0x00, 0x0C, 0x17; then pairs (0x09..0x0F,
  0x17); 0x2F, 0xAF; while racing 0x60 / 0x64 alternating every 8 frames,
  0x3B / 0x3F, 0x6A. Supermodel's guessed command table (for Scud Race,
  "Daytona 2 compatible", much of it marked TODO): 0x1N centring, 0x2N
  friction, 0x3N vibration, 0x5N / 0x6N turn the wheel right / left,
  0xCN board mode, 0xFN echo. Not checked against Daytona 2.
- To make force feedback exact, the drive board's own Z80 program
  (`data/dayto2pe/drive_prog.bin`) would run (a Z80 core of our own; the
  board's memory, its command latch and reply port, its NMI timer and the
  motor encoder's ports from Supermodel's model, checked against the
  program) and its motor output would drive rumble / a wheel's force.
  Later (PROGRESS).

### 9c2. The drive board runs (2026-12-10; force feedback plan step 0; `core/src/core/board/drive_board.*`)

Our model: the Z80 (superzazu's core) runs `drive_prog.bin` at 8 MHz
(Supermodel's clock; not checked) once a frame after the main board's frame;
ROM below 0xE000, RAM 0xE000-0xFFFF; port E's writes are a latch it reads on
port 0x28; its reply (port 0x29) is the game's port D only with
`M3_DRIVE_REPLY=1`. `M3_DRIVEBOARD_LOG=1` (was `M3_DRIVE_LOG`, which the
autopilot's steering log also reads) prints its port writes when they change
and the commands (`drive: cmd 60 frame 3300`), `=2` every write.

- **The timer.** The program sets the CTC's channel 0 as a timer (control
  0x07: prescaler 16, time constant 0xFA) and channel 1 as a **counter**
  (0x57, time constant 4) of channel 0's zeros; channel 1's zero is the NMI:
  16 x 250 x 4 = 16000 cycles, 500 Hz at 8 MHz, ~8.7 a frame. With counter
  mode not modelled the program stopped at frame 16 (its first wait for an
  NMI). No maskable interrupts are set up.
- **Boot**: watchdog (0xF0 = 0xBB, 0xF1 = 0x4E), 0x1C-0x1F, the 7-segment
  displays (0x20-0x23), the four ADC channels chosen once; its reply counts
  0xCF, 0xCE, 0xCD down to **0xCC (ready) at frame 591**; the wheel's motor
  is driven through 0x2E (control) and 0x2A (data): 0xFE torque (data
  around 0x80), 0xFC (0x0A, 0x0B, ...), 0xFB gain (0x05 once, then 0x85,
  0xE5, 0xFF), 0xFD, 0xF8-0xFA, 0xFF idle.
- **The game uses the reply.** With `M3_DRIVE_REPLY=1` it shows "DRIVE BOARD
  INITIALIZING / PLEASE HANDS OFF A MINUTES" under its settings (MOTOR POWER
  80 %) at boot and waits for 0xCC; pictures differ at frames 300-1500, the
  race the same by 5100. With the reply 0xFF (no board, as before) it still
  sends its commands. Over 6000 frames both send the same commands (0xCB at
  217, 0xC1, 0xC2 at 1324 the coin, 0xC4, 0x73 / 0xC6 at the race, then
  0x60 / 0x64 73 / 69 times, 0x17 35, 0x3B 8, 0x6A 8...), except that with
  the reply the game adds **0x80 and 0xB1** during the board's start.
- **0xB1 limits the motor.** With it the torque data stays in 0x4B-0xB5;
  without it 0x0C-0xF3 (514 torque writes either way, the same gains): it
  looks like the MOTOR POWER setting (80 %), a guess to check.
- **The torque in a race** swings around 0x80 by up to ~0x12 a frame or two
  apart: the program servos towards a wheel position, and the wheel (our
  steering, the ADC) does not move with the motor here; with a real wheel
  the motor turns it. At the coin (frame 1324) a sweep 0x8F down to 0x77:
  a wheel test.
- Decided for step 1: the reply stays away from the game (the game as
  before, no "hands off" wait); the strength comes from our setting.

### 9c3. The motor decoded (2026-12-10; force feedback plan step 2)

Found with `core/tools/dev/drive_probe.cpp` (the board alone: booted as the game
boots it, 0x73 and the race mode 0xC6 / 0xC7, then one command and 40 frames
at a fixed wheel; build line in its head) and a race's log
(`M3_PRINT_DRIVE=1`: the decoded state each frame it changes).

- **Torque (0x2E = 0xFE, data on 0x2A)**: written at every NMI (~9 a frame).
  **Below 0x80 pushes the wheel right** (towards higher ADC values): at rest
  in a race the program is a spring on the ADC's wheel, torque - 0x80 =
  2 x (wheel - 0x80) (wheel 0x60 gives 0x40, 0xA0 gives 0xC0), which only
  centres with that sign. The loop closes through the real wheel: the
  program reads where it is and pushes it back.
- **Gain (0xFB)**: bit 7 on, the low 7 bits the level. Commands 0x20-0x2F
  set 0x85-0xE5 in 16 steps; 0xE5 is 101 / 127 = 80 %, the MOTOR POWER
  setting's 80 % (the top the 0x73 curve allows; 0xFF before the race).
  The game drops it to 0x85 (0x20) for a moment after 0xAF, then 0x2F.
- **The game's commands in a race** (each family's low nibble a level):
  0x00-0x07 the program's own wobbles in the torque; 0x08-0x0F a stiffer
  spring (slope +2 a step), 0x10-0x17 a softer one (0x17 and 0x08 the
  normal), both writing 0xFC = 0x00; 0x2X the gain; 0x3X the shaker (below);
  **0x4X** 0xFC = 0xFC and 0xFD = 0x10, the torque near 0x7C whatever the
  wheel: the program stops its spring and 0xFC turns the **driver's
  centring off**, a free wheel (first read here as the driver's centring
  at full; corrected from Scud's program: 9c5); 0x50-0x57 and
  0x60-0x67 a **constant push** right (0x6B down to 0x5D) / left (0x95 up to
  0xA3), the spring off; 0x58-0x5F / 0x68-0x6F the same with a **jolt** first
  (down to 0x00 / up to 0xFF over a few ms); 0x70-0x8F nothing seen;
  0x90-0xAF the **motor off** (0xFF) for ~3 frames. The race alternates
  0x60 / 0x64 every 8 frames on a kerb (a wheel's surface word 0x8020....).
- **The driver's sub-registers (0xFC)**: data with bit 2 clear and bit 3
  set writes shaker sub-register `data & 3` with `data >> 4`; bit 2 set is
  the centring (9c5). 0x30-0x3F write 0-3 (last 3):
  0x30 all zero (shaker off); 0x31-0x3F pairs (0-1, 2-3) of 0x0E/0x10/0x12
  and 0x0A-0x12 (3 x 5 levels); the race uses 0x3B (0x12, 0x0A) and 0x3F
  (0x12, 0x12). Daytona's program never turns the driver's centring on. What
  the shaker's bytes mean is **a guess**: the second byte as strength
  (/0x12), the two as times on and off in 2 ms ticks (0x3B: 18 Hz).
- **0xFD**: 0x66 at boot, 0x10 with 0x4X, else 0x00; not known.
- **Decoded** (`DriveBoard::Motor`, each frame): torque and its peak
  (-1..1, + right; the frame's mean and strongest of its writes), gain, the
  driver's centring, shaker strength and rate, on / off.
- **Cost**: ~0.24 ms a frame on the laptop (i7-7600U), ~1.4 % of a frame,
  on the game thread.

### 9c4. Force feedback out to wheels and pads (2026-12-10; plan steps 3-5; `core/src/core/ui/force.*`; it lived in `src/games/daytona/` until core split step 6b)

- **The path**: the game thread copies `board.drive.motor` after each frame
  (`motor_now`, under `input_mutex`); the window's loop, after
  `Controls::update`, calls `Force::update(Controls::steer_device(),
  Controls::gamepads(), motor_now, mode == GAME)`. Not GAME (menus, pause,
  the board's attract behind the title) stops every effect. The wheel's ADC
  is the steering the player's wheel gives (`analog[0]`), so the program's
  spring closes through the real wheel, a frame late.
- **The wheel** (the joystick the steering is bound to, `@device`; a
  gamepad's own when steering is on a pad's stick): SDL haptic, opened once
  per device (closed when it goes, before Controls closes the joystick).
  Needs constant force, else it is left to rumble. Effects made once and
  updated when they change by 1/256 or more: **constant**
  (SDL_HAPTIC_STEERING_AXIS) = torque x gain x strength; **spring** =
  the driver's centring x gain x strength (Scud's race; never in Daytona,
  whose spring is the program's torque: 9c5); **sine** = shaker x gain x strength x 0.5, its period from the
  decoded rate. Device gain 100, autocentre 0 (the program's spring
  replaces it).
- **Direction**: our + (push right) goes out as a positive level. SDL's
  steering axis is Linux direction 0x4000 (seen in the virtual wheel's
  uploads); Logitech's Linux driver reads the level alone, 0x80 + level,
  where above 0x80 is taken to push right: **reasoned, not seen on a real
  wheel**. Controls > "Reverse the wheel's force" (`force_reverse`) if it
  pushes away from the middle.
- **Pads** (every open gamepad but the wheel): `SDL_RumbleGamepad`, renewed
  each frame for 100 ms: low motor = shaker x strength, high = 2 x |peak -
  mean torque| x gain x strength (the jolts). The spring and the steady
  pushes do not rumble (they follow the stick).
- **Settings** (Controls > Force feedback): `force_strength` (Off, 25, 40,
  55, 70, 85, 100; 70 by default), `pad_rumble` (on), `force_reverse`.
  The arcade's MOTOR POWER (Game options) still sets the program's gain.
- **Test** (2026-12-10, the window, `vwheel.py --ff FILE`: the virtual wheel
  declares constant, spring, sine, gain, autocentre and logs each upload;
  coin, start, gas and steering all from the wheel, since a `--press`
  script resets the analog inputs each frame): steer -1 (ADC 0x01) torque
  +0.53, upload constant +10261 (0.53 x 0.8 x 0.7); steer 0.3 (0xA6) -0.5,
  -10261; a crash's jolt -16389; the kerb's sine 5067-9121 at 55 ms; the
  spring 22937 (1.0 x 0.7) on the selects; all stopped and erased at
  quit (the spring on the selects was the old 0xFC reading: 9c5).
  `M3_LOG_FORCE=1` prints the device, the levels, rumble and stops.
  (Lengths and refused updates: 9c7.) Not checked: a real wheel (the maintainer has none: direction, whether
  the frame-late spring oscillates: then an SDL spring for the 0x0X /
  0x1X springs instead), a real pad's rumble, Windows (DirectInput
  through SDL).

### 9c5. Scud Race Plus's drive board; the driver's centring read again (2026-12-10; force feedback plan step 6)

Scud's drive program (`data/scudplus/drive_prog.bin`, not Daytona's: other
bytes) runs on the same board model unchanged: the same CTC set-up (0x07 /
0xFA, counter 0x57 / 4, the NMI at 500 Hz), the same handshake (0xCF down
to **0xCC at frame 590**), the same motor ports; port 0x2D written too
(0xFF, 0xFE, 0xFC: Supermodel calls it a deluxe cabinet's clutch / lamps;
ignored). The game's commands: 0xCB, 0xC1 at boot, 0xC2 / 0xC4 at the coin,
0x73 and 0xC7 at the race, 0x90 (motor off) round the start, then 0x1X,
0x2X, 0x4X, 0x5X / 0x6X; 0x9C at the start line.

- **Its commands** (`drive_probe data/scudplus`, as 9c3): 0x00-0x0F the
  program's wobbles, as Daytona's, but with **no spring of the program's
  own**: the torque stays at 0x7E whatever the wheel. 0x10-0x1F set the
  motor driver's own centring: 0xFD and 0xFC from a table (below); 0x17
  is entry 7 of 8, the race's normal. 0x2X gain, 0x3X shaker, 0x4X free
  wheel, 0x5X / 0x6X pushes as Daytona's (0x58-0x5F / 0x68-0x6F without
  Daytona's jolt), 0x9X motor off, 0xAX as 0x48-0x4F.
- **The centring table** (the program at 0x0F01: entry `cmd & 7` of a
  block at 0x1950 + 0x20 x DIP 1's bits 2-5 inverted; our DIP 1 0xCF, as
  Supermodel's, gives block 12 at 0x1AD0; four bytes an entry, the last
  two to 0xFD and 0xFC). Over all 16 blocks the 0xFC values run 0x0C to
  0x7C in steps of 8: bit 2 set, **strength in bits 3-6** (1-15), bit 7
  never set. So the only 0xFC with bit 7, **0xFC** itself (written by the
  0x4X commands in both programs), is the **centring off**, as Supermodel
  reads it. Our first reading (data's top nibble, bit 3 the marker) made
  0xFC full strength and missed every value with bit 3 clear (0x34, 0x44,
  ...): wrong, corrected in `DriveBoard` (`centre`). Daytona's program
  writes no centring value at all (its 0xFC data: the shaker's 0x08-0xAA,
  0x00 with its springs, 0xFC), so in Daytona the 0x4X commands (selects,
  crashes) now give a free wheel, not a full spring.
- **0xFD**: the table's other byte, 0x1B-0x2F then 0x48-0x4D as the
  centring grows (a value with a range bit?); 0x10 with 0x4X. Not known
  (Supermodel: unsure); not used.
- **A race** (`M3_PRINT_DRIVE=1 --data data/scudplus --drive 3000`): the
  centring 5 / 15 at 0xC7, 10-12 / 15 as 0x15-0x17 come, 0 on 0x47, 7-9
  with 0x11-0x14; the pushes against the turn (the autopilot steering
  right, 0x63: torque -0.21, push left).
- **The window** (`vwheel.py --ff`, `game = scudplus`): steering left, a
  push right (+570); steering right, the centring off and a push left
  growing to -5398; the spring 6080-14593 (0.33-0.8 x gain 0.8 x 70 %).
  The test needs `SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS=1` with `--size`:
  SDL drops a joystick's events while the window has no focus.

### 9c6. A coin before the drive board is ready (2026-12-17; found writing the guide's 7b; fixed)

- **What**: the drive board reports ready (`0xCC`) at frame 591; with no
  reply to the game (our default, 9c2) the game does not wait. A coin at
  frame 300 (the quick way to the selects) sends `C2` / `C4` at 324 / 327,
  before that, and the program's gain then stays at `0xFF` (decoded 1.00)
  for the whole game instead of MOTOR POWER's `0xE5` (0.80): force
  feedback 25 % stronger than the cabinet's setting.
- **How found**: `M3_PRINT_DRIVE=1` headless races from the same save,
  `--drive`: coin 300 (the guide's 5d `P`) gain 1.00 in 1344 of 1374
  frames printed; coin 1300 (`C2` at 1324) 0.80 in 932 of 1006 (both
  before the fix).
  `M3_DRIVE_REPLY=1` with coin 300: 0.80 (the game waits for the board).
  `drive_probe` (it sends `C2` after the ready) gives `0xE5` after `2F`.
- **Why** (the board alone, a scratch copy of `drive_probe` playing the
  game's command times): the program starts up by itself from power on
  (reply `0xCF` at frame 16, with or without `CB` / `C1`; `0xCC` at 591)
  and takes commands only once its reply has left `0xCC` (`0xFF` at 649,
  the gain's first write `0x05`). `C2` / `C4` before 649 (coin at 324,
  600, 640) leave the gain at `0xFF`; `C4` at 651 gives `0xE5`. Sent again
  after 649, `C2` then `C4` put it right (either alone does not). `C1`
  after the start-up starts it again (`0xCD` -> `0xCC` -> `0xFF` in ~175
  frames). A game that sees the reply (`M3_DRIVE_REPLY=1`) sends `CB`,
  then `80` at `0xCE` and `B1` at `0xCD` (answering the countdown), and
  `C2` / `C4` only after `0xCC`; with no reply it sends `CB`, `C1` and
  then the coin's commands whenever the coin comes.
- **Fixed** (`DriveBoard::hold_startup`, set when the reply is hidden):
  until the board is ready (its reply has shown `0xCC` and left it, or
  2000 frames), commands other than `CB` / `C1` are held (repeats of the
  last held one dropped, 64 at most), and once ready they go into the
  latch in order, three frames apart (the game's own spacing); a command
  sent while older ones wait queues behind them. `M3_DRIVEBOARD_LOG`
  prints `cmd c2 held` and `cmd c2 (held)` when it is given. The game is
  untouched (the board's latch is read only by the Z80).
- **Checked** (headless, `M3_PRINT_DRIVE=1`): PE coin 300: `C2` / `C4`
  held at 324 / 327, given at 649 / 652, gain 0.80 in 1298 of 1379
  frames printed (the rest the boot and the race's start, as with a late
  coin); PE coin 1300: the motor's log byte-equal to before; PE with
  `M3_DRIVE_REPLY=1`: as before (nothing held). Battle on the Edge, coin
  300 (its `C2` at 557, also before the ready: it had the bug too): held,
  given at 649, 0.80. Scud Race Plus took the coin at 634, after its
  board's ready: nothing held, 0.80. Not checked in the window with the
  virtual wheel (the same board code).

### 9c7. Force feedback on I-Force wheels: finite effects, refused updates (2026-12-19; GitHub issue #1; fixed, not yet confirmed on the wheel)

- **What**: a player's Guillemot wheel (USB `06f8:0004`, Linux's `iforce`
  driver) steered and read its pedals, `fftest` played every effect, yet
  nothing was felt in a race.
- **Why** (read from the kernel's `drivers/input/joystick/iforce/` and
  SDL3's Linux haptic code, not seen on the wheel): our effects were
  `SDL_HAPTIC_INFINITY`, which SDL sends to Linux as `replay.length = 0`.
  The kernel's software-timed wheels (`ff-memless`: Logitech's, the
  uinput virtual wheel) play 0 as "for ever"; `iforce` copies the length
  into the effect packet it sends to the wheel (`make_core`, duration in
  ms), and the kernel's I-Force protocol notes give 0 no special meaning: an
  effect of 0 ms. `fftest` uses 20 s effects, so it worked. Second:
  `iforce_upload_effect` refuses an upload (`-EAGAIN`) while the effect's
  last upload is still waiting for the wheel's answer (a status packet
  naming its memory; `mark_core_as_ready`); we dropped a refused update
  and only sent a level again when it changed by 1/256, so the wheel could
  keep a stale force.
- **Fixed** (`core/src/core/ui/force.cpp`): every effect is 30000 ms long (SDL
  clamps a length to 32767) and is run again every 20 s while it plays
  (`Force::started`); a level is kept as sent only when
  `SDL_UpdateHapticEffect` succeeds, so a refused one goes again next
  frame (`M3_LOG_FORCE=1`: `force: constant not taken (...): again`).
- **Test** (the window, the guide's 7b Try it with `vwheel.py --ff ff.txt
  --iforce`: the virtual wheel refuses an upload within 40 ms of the
  effect's last, like `iforce`, and logs each upload's length): 35
  uploads, all `len 30000`; 25 refused and sent again; the held-left
  levels as before (7125 -> 10261, back to 0 at 71 s); `play 0` at 1, 21,
  41, 61, 81 s. Not checked: the real wheel (waiting on the player's
  report); Windows (DirectInput takes INFINITE as such, and the finite
  lengths do no harm there).

## 10. The front end (stage 7; `core/src/core/ui/`, `src/main.cpp`)

From SegaBassNative's (ours): `canvas.*` (text in Outfit packed with
stb_truetype, rounded panels, the logo from the atlas; a `UiFrame` the
renderer draws with `ui.vert`/`ui.frag`), `frontend.*` (screens, items,
animation; keyboard, pad and mouse), `settings.*`, `bindings.*`. Ours for
Daytona: the items, the controls screen in sections, the background, the
logo, the modes in `main.cpp`.

- **Modes** (`main.cpp`): MENU (the title screen and menus; the board
  boots and runs its attract unseen behind them, nobody at the cabinet,
  its sound dropped, its frames not handed over), GAME (the board shown,
  the player's controls), PAUSED (the game thread idles; the last frame
  under the pause menu). PLAY and RESUME go to GAME; Esc or the pad's
  Start held 0.5 s to PAUSED (a shorter tap is the cabinet's START);
  on PE's select screens (game mode 0x105005 = 0x0d: course, car,
  AT/MT) the pad's Start is instead the cabinet's START held while the
  button is, never the pause (Esc still pauses there; see 9 "The pad's
  Start held on the selects"); in a race (PE and BotE: game mode
  0x105005 0x0e-0x11, the same byte in both; `board_racing`, 2026-12-09)
  the pad's Start going down opens the pause menu at once (the specials'
  action is on X). Scud Race Plus the same (2026-12-10, the maintainer's
  wish): its game mode 0x104005 (sampled headless, a fresh EEPROM: 5
  attract, 0x11 START and the selects (course, car, AT/MT), 0x12 loading,
  0x13 the countdown, 0x15 racing, 0x1b-0x1c after a time-out) gives
  `board_selecting` (0x11) and `board_racing` (0x13-0x15);
  MAIN MENU asks the game thread to save the NVRAM and power the board on
  again (the recompiler keeps its compiled blocks, TECHNICAL 8). `--frames`, `--press`, `--no-menu`: straight to GAME
  (tests). `--size` makes a window for this run only (not saved).
- **The main menu's layout** (2026-12-04, the maintainer's wish): the game's
  logo at the top right (640 reference pixels wide; 480 in the pause
  menu), the list on the left from y 180 (of 1080), so the 9 rows with
  Game, their hint and the key hints fit at 16:9 and 4:3 (the logo above
  the list had pushed Credits / Quit off at 16:9). The title screen's logo
  moves to that corner. Constants `MENU_LOGO_W`, `MENU_LIST_Y`.
- **Page tabs** (2026-12-04, the maintainer's wish): a page opened straight
  from the main menu (Link play, Settings, Game options, Controls, ROMs,
  Credits; Link play not for Scud) or the pause menu (Settings, Game
  options, Controls) shows its menu's pages as a row of tabs over its
  title; **L1 / R1** (the pad's shoulders), **Q / E** or **PgUp / PgDn**
  step to the previous / next page (wrapping), a click on a tab or on the
  L1 / R1 caps too (`FrontEnd::pages`, `step_page`, `draw_tabs`;
  `Nav::PrevPage` / `NextPage`). The stack keeps the menu: Back returns
  to it with the row of the page last shown. Not in the lobby, the first
  start's ROMs screen, while a key is being bound or an address typed.
- **Saves per game**: `<save>/<set>/eeprom.bin` and `backup.bin` (the set
  played: `game` in settings.ini, the main menu's Game; `--data` for one
  run). A flat `<save>/eeprom.bin` of before is copied (not moved) into
  `<save>/dayto2pe/` when that has none; `cab603_headless --save` still reads
  the folder itself.
- **Settings** in `save/settings.ini`: fullscreen (on at first),
  widescreen, show frame rate, volume, dead zone, keyboard steering
  speed, the bindings.
- **The logo** is made on the player's machine from the attract's title
  screen (frame 4400 after power on, no inputs; the whole logo shows from
  ~4350): its 3D (the title's flames and chequered band are 2D layers; the
  logo is 3D models) drawn alone twice into 1920x1440 with the
  renderer's `zoom` 0.6 (`RenderSettings::zoom`: the arcade picture
  smaller, full-screen viewports covering the whole output at the same
  scale, the lower layer as the backdrop over all of it; the "2" runs off
  the arcade's screen and is whole only zoomed out), once over black and
  once over white: alpha = 1 - (white - black), colour = black / alpha.
  Cut to its box; a thin white outline (alpha widened by a disc of
  radius width/180, white under the logo). 1047x802 now, 0.3 s (an
  older capture made the kept 1262x908; checked 2026-12-03 that the code
  before the Scud logo gives the same 1047x802). Scud Race's is made
  from its tile layers (section 14). Kept as
  `data/<set>/logo.png`. In the window: while there is none, a board of
  its own (`ui::run_to_logo`, a background thread; a new EEPROM made
  SINGLE as the course pictures do) runs the set to its title frame,
  Scud's logo made there from the tile layers, Daytona 2's title scene
  and texture sheets handed to the picture thread, which captures it
  (`ui::capture_logo`); the menus show it from then on, the name in type
  until then. Whatever the player does meanwhile (2026-12-04, the maintainer's
  780M PC report "the logos are not in the menu": before, the game's own
  board made it at its title frame only if PLAY had not been pressed
  first, ~76 s at the arcade's pace, so a player who went straight in
  never got one). Checked from an empty data folder (zips imported, PLAY
  at 3 s): Daytona's made in 59 s on this laptop beside the running game,
  shown in the pause menu; Scud's in 32 s, the same picture as before. `cab603_headless --logo
  FILE` makes it without a window (runs to the set's title frame,
  `ui::logo_frame`: 4400 Daytona 2, 4300 Scud).
- **The background** (`ui.frag`, ours): a speedway at dusk from noise:
  sky, sun, clouds, stars, grandstands with light towers and camera
  flashes, banners in the game's colours, the track in perspective with
  lane lines, a kerb and tail-light streaks moving, speed streaks,
  vignette.
- **Rebinding** (Controls): keys by SDL name; pad buttons, sticks and
  triggers pushed far; wheels and other joysticks through
  `Controls::joystick_moved()` (an axis moved far from where it rested:
  an axis resting at an end is a pedal, `jaxisN~+`/`~-`; buttons; hats).
  The pad's Start is kept for the pause menu.
- **Debug**: `M3_UI_SCRIPT="T:Key,..."` pushes key events (SDL names) at
  seconds after start; `M3_UI_SHOTS="T,..."` writes the window's picture
  then (menus too) as `ui_TTT.T.png` into `--shot-dir`.
- **The menu's music**: a second `Dsb2` of our own in `main.cpp` (16 MB
  more), run on the game thread (the 68000 core is shared, its context
  swapped) while the mode is MENU, topping the sound queue up to 0.15 s
  in 30 ms pieces; the board's own sound is dropped then. Settings > Menu
  music (`menu_music` in settings.ini): None, the tunes the game was not
  heard playing (1-4, 12, 13, 14, 18; default 18 since 2026-12-04, the maintainer's choice; 1 before) then the game's (5
  attract, 6/7/8 the courses, 10 the selects). The first tune boots the
  DSB2's program (`play_track`: music 1 s later); a change goes to the
  running program (`next_track`, ~0.25 s). A tune that ends is asked for
  again. Silent in the pause menu. `M3_AUDIO_WAV=FILE` (debug) writes all
  that went to the sound device: checked, music from 1 s on, unbroken,
  tunes switching.
- **Volumes**: Volume (all: the SDL stream's gain), Music (`Dsb2::volume`
  of the board's DSB2 and the menu's), Effects (`Model3::sfx_volume`,
  the sound board's samples scaled before the DSB2 adds its music).
  Defaults (the maintainer, 2026-12-16): Music 100, Effects 80 (`Settings`;
  one pair for every game; a settings.ini that has the lines keeps them;
  `cab603_headless` still defaults to 100 / 100, so `ref/regress` holds).
- **Menu colour** (Settings, `menu_colours` in settings.ini): yellow
  `FFFF00`, blue `00A5FF`, red `FF0000`, **red the default** (2026-12-08,
  the maintainer: the colours of Daytona 2's logo, measured on our `logo.png`:
  the "2"'s red, the flag's yellow and sky blue; before, `FFC83D` /
  `4DA8FF` / `FF4A4A`, yellow the default). The front end's accent
  (highlights, section captions, switches, sliders); the backdrop's
  banners along the wall (`ui.frag`) take the same three. The old key
  `menu_colour` is still read: 1 (blue) kept, 0 or 2 -> red (0 was only
  ever the old default).
- Not yet: the aspect choices beyond
  4:3 / wide.

### 10c. The game's own font and the attract's pictures for the menus (study, 2026-12-14)

For the "menus in game" plan (`local/plans/INGAME_MENU_PLAN.md`, branch
`ingame-menu`). Found from `--dump-3d` `.pic`s of PE's attract (SINGLE
EEPROM, frames 2000-4400) with `core/tools/dev/pic_tilemap.py` (the tile maps'
words) and `core/tools/dev/pic_font.py` (the glyphs drawn with their palette).

- **An 8x16 ASCII font** sits in the tile generator's RAM all through the
  attract: character c is the 4-bit tile word `0x1e00 | (c + 0x60)` (its
  top half) and the same with bit 15 set (its bottom half: the tile word's
  pattern is `(t << 1) | (t >> 15)`, so bit 15 picks the next pattern).
  Found from the attract's `CREDIT(S) 0` line (layer 0, map rows 45-46):
  C = 0xa3, R = 0xb2, ( = 0x88, 0 = 0x90, space 0x80. Upper and lower case,
  digits, punctuation; yellow with a dark outline in palette bank 0x1e0: only indices 1 (a black
  outline, 8,8,8) and 2 (the body, 240,192,0) are drawn, 0 is clear, so
  one entry recolours it. Some codes hold other glyphs: `#` a colon, `$` a
  semicolon, `%` a plus, `&` a full-width bar (rows 6-7), `*` an x, `-` a
  low bar (rows 13-14), `|` the END mark, `{` an &, `}` ◀, `~` ▶; `@`,
  `^`, `_` and the backquote are blank. The map's 16-bit words read
  as little-endian come out in pairs swapped against the screen's order.
- **Other lettering** seen in the same RAM, not mapped yet: a square 8x16
  font, a rounded 16x16 font, the outlined HUD letters (PRESS START
  BUTTON, TIPS TO WIN, INSERT COIN(S)), and whole italic words (TIME,
  ATTACK, COURSE, RECORD). Much of the RAM is 8-bit tiles.
- **Title pictures**: a frame's memories drawn again by `--from-3d` at
  `--gpu 1920x1080 --wide` with the four layers' scroll words zeroed (the
  `.pic`'s last 16 bytes: every layer's enable bit off) give the attract's
  3D alone, sharp at that size, the sides filled in wide; only the AM Annex
  emblem (a HUD viewport) is left. Good frames: 1950 (two cars side by
  side), 2300 (a car flipping in smoke), 2700 (a burning car and a marshal
  with an extinguisher), 3350 (#41 from behind). The attract's run is the
  same frame for frame in ours, so the numbers hold for a SINGLE EEPROM.

#### The font and the title picture made on the player's machine (2026-12-14; `core/src/core/ui/game_font.*`, `core/src/core/ui/title_picture.*`)

Plan steps 2 and 3. Both come from the logo's run (`ui::run_to_logo`, a
board of its own from power on, a new EEPROM made SINGLE, no inputs), so the
PREPARE job "its logo" makes them too (`Preparer::logo_missing` is true
while `font.png` or `title.scene` is missing; a failure leaves
`font.failed` / `title.failed` so it is not tried every start).

- **The clock is fixed** in that run (`rtc.fixed` = 2000-01-01, as
  `cab603_headless`): with the real clock the attract went another way
  (frame 1990 showed the cars behind #00, not the two side by side) and the
  vertex counts changed from run to run. Fixed, two runs write the same
  `title.scene` and `font.png` byte for byte. The logo at 4400 is not
  affected.
- **The font is gone by the title screen**: at 4400 the logo's tiles fill
  that part of the RAM, so the glyphs are cut at frame **2000**
  (`GAME_FONT_FRAME`), in the attract's race. `font.png` is 128x96, codes
  0x20-0x7f in 16 columns, 8x16 each: index 1 (the outline) black, 2 (the
  body) white, the rest clear, so the canvas's tint colours the body. Checked:
  an A has a body, the space none, no index above 2.
- **The title picture** keeps the scene built at frame **1990** (the first
  3D frame from 1990 on) and the two texture sheets of that moment, in
  `data/<set>/title.scene`: a header (sizes of `SceneVertex`,
  `SceneViewport`, `SceneInstance`: a build with other structures makes it
  again) and the vectors deflated with miniz: ~4 MB (65301 opaque + 7812
  translucent vertices). Viewports of priority 3 (the AM Annex emblem) are
  emptied. The window draws it with its renderer at 1.2x its picture's size,
  wide (`widescreen`, no HUD spread, the player's filter / lighting /
  bloom), reads it back and keeps the top, across centred at 0.568 of the
  width: the maintainer's crop. 960x540 in ~60-115 ms on the laptop's HD 620,
  1920x1080 in ~145 ms; drawn again only when the window's size changes,
  on a menu. It goes into the canvas's atlas (2048 wide): wider windows get
  it scaled down (a texture of its own is open).
- `cab603_headless --arcade-pieces DIR --gpu WxH` makes `font.png` and
  `title.scene` in DIR the same way and draws `title.png` from the file
  (`M3_LOG_TITLE=1`: the frame taken).

#### The pause menu in the arcade look (2026-12-14; `core/src/core/ui/frontend.cpp` `draw_arcade_pause`, `draw_game_rows`)

Plan step 4, first part. When the game's font is made (`Canvas::game_font_ok`),
the pause menu and the pages opened from it are drawn in the game's look
(`FrontEnd::arcade_pause`); without the font, today's look as before.

- **Layout** (in the 16:9 middle of any window shape; sizes from the font's
  whole multiples, not the window's scale, so 960x540's 2x font still fits):
  the race's picture darkened and greyed (below, "The race greyed under the
  pause"); a
  chequered band (two rows of 24-px squares at 1080) across the whole width at
  y 148 with a red line under it, **PAUSE** in the font at 5x on a black box
  over it; the logo top right over the band's end. Under it two panels
  (black at 72%, an amber line top and bottom): the pause rows on the left,
  on the right the page that is open, or a still preview of the page the
  chosen row opens (Settings, Game options, Controls), or the row's name and
  what it does. Under the panels the chosen row's hint (2x, wrapped, at most
  two lines) and the keys (↑↓ MOVE, ◀▶ CHANGE, A/ENTER SELECT, B/ESC BACK,
  L1R1/QE PAGE); the game's HUD under them is darkened more.
- **Rows**: labels upper case at 3x, amber; the chosen row a dark red bar
  with ▶ before it and its text white; on a page the pause row that opened
  it stays red, dimmer. Toggles `◀ ON  ▶` / `◀ OFF ▶` (OFF grey), choices
  `◀ VALUE ▶` in a column 14 characters from the right (moved left for a
  longer value), sliders `[==========] 80` (filled cells in the row's
  colour, the rest dark grey), section names at 2x amber with a thin line.
  A label too long for its room is drawn whole at 2x (e.g. PICTURE WIDTH at
  960x540; at 1080 all of Settings fits at 3x but WHEEL TURN FOR FULL LOCK).
  Controls: the KEYBOARD / PAD OR WHEEL names at the panel's top, the
  bindings at 2x.
- **Scrolling**: a page scrolls as before; its rows are cut at the panel's
  top and bottom (`Canvas::clip_y`, 2026-12-15) and slide in and out there;
  a row's mouse target is its part that shows.
- **Mouse**: the rows are targets as before; on a page, the pause list's
  Settings / Game options / Controls rows are page tabs (`tab_hits`).
- **Glyphs of our own**: the sheet the canvas packs has a 7th row after the
  game's six (`game_sheet_with_own`, codes 0x80-0x8D): '%', up and down
  arrows, a middle dot (0x80-0x83), a negative '?' (0x84, `GAME_MISSING`:
  a block in the text's colour with the mark cut out in black, for any
  character outside ASCII that `game_plain` does not turn into one), then
  `~ # $ @ ^ ` | { }` (0x85-0x8D), drawn in the font's style (a 6-pixel
  body in rows 1-14 as its letters, 2-pixel strokes, a black outline round
  them, 8-neighbour; 'o' in `OWN` is outline inside the body). `game_font_code` also takes ← → ‹ › as
  ◀ ▶; `game_plain` (used by `game_text` / `game_measure`) turns "…" into
  "...", dashes into '-', curly quotes plain, Latin-1 letters without accents.
  The font has lower case (the hint lines keep it).
- `FrontEnd::items_for(Screen)`: any screen's rows (the preview); `items()`
  is the current screen's.

#### The race greyed under the pause, rows cut at a panel's edge (2026-12-15; `UiFrame::game_desat`, `Canvas::clip_y`)

- **Greyed race**: the pause menu sets `UiFrame::game_desat` (frontend.cpp
  `PAUSE_GREY` 0.6) and the renderer passes it to the game's own shaders:
  `layer.frag` (a new `desat` after `index` in the layer push constant, both
  stages) and `model.frag` (`opt.x`, free since the texture filter became a
  specialisation constant). Each pixel goes that far towards its luma
  (Rec. 709 weights), after fog; bloom's glow is taken from the greyed
  colour, so it greys too. No extra pass or image: the paused race is drawn
  again every refresh anyway. Then the menu's 50% black as before. `Canvas::begin`
  resets it, so only the pause (`over_game`) greys anything.
- **Clipping**: `Canvas::clip_y(y0, y1)` / `clip_off()` cut every quad drawn
  meanwhile to that band, on the CPU: the top and bottom corners moved along
  the left and right sides with their UVs and colours (a rounded rectangle's
  UVs are positions from its centre, linear too, so its shape is kept and
  cut). `draw_game_rows` clips its rows to the panel; before, a row half out
  was not drawn at all (a gap at the panel's top while scrolling).
- Checked: the window at 960x540, a BEGINNER race paused (greyed, the HUD
  dimmed with it) and the pause's Settings scrolled both ways (rows cut at
  both edges). Not checked: the SER8, Windows, the Vulkan 1.1 path (the same
  shaders).

#### The menus at the screen's own pixels when the race is drawn smaller (2026-12-15; Android's 720 lines)

- **What**: with `render_height` (Settings > Resolution; Android's default
  720) the menus were laid out and drawn into the race's smaller picture,
  then stretched to the screen with it: on a 1080-line phone the game font's
  pixels 1.5 screen pixels each (uneven), the hints small.
- **Now**: the canvas is laid out at the window's size always (`layout`:
  `pw, ph`); `UiFrame::width/height` carry that size and the renderer maps
  the menus' pixels with it (`UiPC`), so they land right on a smaller
  picture too (the race's own overlays). Whenever a menu is up (`mode !=
  GAME`: the menus, the pause, Scud's course select) the output is the
  window's own size (`out_menu` in main.cpp's `set_output`), so the menus
  are drawn at the screen's pixels; the race goes back to `render_height`
  when it resumes (one `set_output`: the targets made again, a short wait
  at the pause and the resume). The title picture is drawn at the window's
  size; pointer positions need no `ui_k` now.
- Checked on the laptop: `render_height = 720` in 1920x1080 and 2160x1080
  (the Pixel 3's shape) windows: the menus and the pause at the window's
  size (crisp, whole pixels), the race at 1280x720. On the Pixel 3 (a debug
  build, the release app uninstalled: the maintainer's word): the first
  start (ROMs screen, zips pushed by adb, "making the menus" 0 -> 81%,
  PREPARE in the game font ~65 s in), the title, main menu, Settings, the
  game on FREE PLAY, the pause: all at 2160x1080, crisp.
- **The title picture kept**: `load_logo` dropped it each time it ran (the
  logo finished later, the main loop's start), and until it was drawn again
  (775 ms on the Pixel 3) the old-style title showed. It is kept now when it
  is the same game's; and with the game's font made the title and the main
  menu are the arcade ones always, on black until the picture is drawn.

#### After the SER8's first look: loading screen, no old background, no fades, free play (2026-12-15)

What the maintainer saw on the first start on the SER8, and what changed:
- **Squished rows** (PREPARE in Outfit, rows on top of each other): the game
  font's cell sizes (`Canvas::game_ks`) were computed only when the font was
  there, so before it every cell was 16 pixels high; and `set_logo` and the
  others zeroed the canvas scale until the next `layout()`. Now `layout()`
  sets the cells from the scale always, and the setters only mark the atlas
  stale (`atlas_stale`), the scale kept.
- **The first start's ROMs screen until the font** (a loading screen was
  tried, then dropped: the maintainer's choice): the ROMs screen stays while
  the zips are unpacked and while the starting game's font is made, with a
  row "Found: making the menus from Daytona USA 2... N%" (`RomsView::making`;
  the logo run's frames to the font, `run_to_logo`'s `frame` callback,
  `Preparer::pieces_progress`), then PREPARE in the game's font. The font
  and the title picture are written as soon as the logo's run has them
  (`run_to_logo`'s `pieces` callback, ~frame 2000 of 4400;
  `Preparer::take_pieces`), and the starting game's run goes first
  (`Preparer::first`; the dome, the other logo, Scud's pictures
  `wait_first`). Laptop, all four zips: the font at 30-40 s.
- **The ROMs screen on one screen**: each game's row names its zips
  (dayto2pe.zip, daytona2.zip, scudplus.zip and scud.zip); one note, the
  folders also looked in on one line; on ROMs and PREPARE alone the rows
  close up to fit before any scrolling (`draw_game_rows`); Outfit standing in
  is measured by its own width (labels and status values), not the font's
  cells. Checked at 1920x1080, 960x540, 800x600.
- **The old animated background** (seen for a moment after the first
  load): `Canvas::background()` now draws the title picture, darker
  (`MAIN_DARK`), or black before it is made. The renderer's own pass for the
  old background is no longer fed (still in `vk_renderer.cpp`, unused).
- **The menu's own picture** (`background/`): removed (TECHNICAL 16 "The
  menu's own picture").
- **The flash on opening a page**: `draw_arcade_menu` faded every panel and
  row in over 0.3 s on each new screen, and a page's panels were shorter than
  the main menu's (two hint lines kept): no fade now, the same panels on
  every screen.
- **Free play by default**: the first time a game's settings are taken from
  its EEPROM (no `coin_setting` in settings.ini yet), `coin_setting` becomes
  27 (free play) and goes back into the EEPROM, Daytona 2 and Scud Race Plus
  alike; a saved choice is kept. Play's line says "on free play: press start"
  then (`PLAY_FREE_HELP`).
- Checked: the window 1920x1080 from a fresh folder (all zips; none, with an
  empty HOME), 960x540 title -> main -> Settings -> back with a new save
  (coin_setting 27 written). The MinGW build compiles. Not checked: the
  SER8, Android (the menus drawn at the race's 720 lines there, then
  stretched 1.5x: the pixel font uneven).

#### The menus checked at 4:3, 16:9, 32:9, first start and Windows (2026-12-15; plan step 6)

- `M3_UI_SHOTS` of the title, main menu, pause and the pause's Settings at
  960x540, 800x600 and 1920x540 (the shot folder must exist: `make_dir` makes
  one level): all laid out right; at 800x600 the font's whole multiples
  make the rows small but readable; at 32:9 the panels stay centred, the HUD
  spread out to the sides.
- **The panels deeper over a race**: at 0.72 black the paused race's HUD
  (tile layers, greyed only 60%: AUTO DRIVE, ROLLING START!!) read through
  the rows. `game_panel`'s black is now 0.88 under the pause (`panel_black`,
  frontend.cpp), 0.72 on the main menu over the title picture.
- A fresh folder (only `roms/dayto2pe.zip`): the ROMs screen, PREPARE in
  Outfit while the logo's job runs, then the title in the arcade look
  (font.png, title.scene made, the title drawn in 112 ms on the HD 620).
- Windows (MinGW build under Wine, `core/tools/dev/win_check.sh window` and the
  pause script): the title, pause and Settings as on Linux.
- Not checked: the SER8.

#### The main menu in the arcade look (2026-12-15; `core/src/core/ui/frontend.cpp` `draw_arcade_menu`, `draw_game_credits`)

Plan step 4, second part. The pause menu's drawing became `draw_arcade_menu`,
which draws either menu: `FrontEnd::arcade_menu` is true (with the font made)
on PAUSE and MAIN, on Settings / Game options / Controls opened from either,
and on the main menu's Link play, ROMs, Credits and the lobby opened from
Link play. Without the title picture the main menu stays today's look.

- **Behind it** the title's picture, 62% darker (`MAIN_DARK`). Leaving the
  title, the picture darkens instead of fading, the logo glides from the
  sky to the menu's place (420 wide at 1080, top right of the 16:9 middle:
  `ARCADE_LOGO_X`) and the menu fades in over the title's band.
- **The band's word**: PAUSE in a pause; on the main menu MAIN MENU, or the
  open page's name (SETTINGS, LINK PLAY, LINKED RACE, ROMS, CREDITS...).
- **Right panel**: as the pause's (a preview of Settings / Game options /
  Controls, or the page itself); the Credits row previews the credits; the
  Play row shows `◀ DAYTONA USA 2 ▶` and its hint (see "The Play row" below); Link play, ROMs, Quit their name and hint. Under the panels the
  main menu shows the background jobs' line; the keys line adds L1/R1 PAGE
  wherever the page has tabs.
- **Rows the pause pages had not needed** (`draw_game_rows`): a NOTE is
  wrapped at the hints' size over as many lines as it needs (Link play's
  first amber, the rest grey); a STATUS (ROMs' games) puts its state on the
  right, amber when ready; an EDIT (the host's address) is a dark box 19
  characters wide with a line under it (white while typing, a blinking `_`),
  the text as typed (the font has lower case), "TYPE IT HERE" when empty.
- **Credits** at the hints' size, the headings amber with a line; the page
  takes one panel across both (at 960x540 the lines need the room); only
  whole lines inside the panel are drawn (the preview stops at its edge).
  `©` is written `(C)` (`game_plain`).
- Paths and names: the font lacks `# $ @ ^ ` | { } ~` (their codes hold
  other glyphs); ours stand in (below, "Glyphs of our own"), so all of
  printable ASCII shows; `_` is its low bar and `-` the full-width bar. Long ROMs names fall back to the
  hints' size and are cut ("BATTLE ON THE EDGE (THE DOME, FOR POWER ED").
- Checked in the window at 960x540, 1920x1080, 960x720, 1920x540 (main,
  Game row, previews, Link play, ROMs, Credits, Controls, Game options).
  Not checked: the lobby, the mouse, the SER8, Windows. PREPARE, the first
  start's ROMs and the Courses pop-up: below.

#### The menu colour in the arcade look (2026-12-15; `core/src/core/ui/frontend.cpp` `BARS`, `LINES`)

Settings > Menu colour (`menu_colours`: 0 yellow, 1 blue, 2 red) set only
`ACCENT`, which the Outfit-look screens use; the arcade look had its bar and
line fixed (`RED_BAR`, `RED_LINE`), so the choice changed nothing that could
be seen there. Now `FrontEnd::draw` sets both from the setting each frame:
the chosen row's bar (yellow 0x8A6A00, blue 0x0C3C96, red 0x960C0C, the
game's own) and the line under the chequered band (0xF0C000, 0x1070F0,
0xE01010). The text stays the game's amber in all three. Checked: the main
menu in each colour (`M3_UI_SHOTS`, 960x540).

#### The Play row (2026-12-16; `core/src/core/ui/frontend.cpp` `items_for(MAIN)`, `activate` `GAME`)

The maintainer's change: with more than one game made, the main menu's
Play button and Game row are one row, **Play** (id `GAME`, a CHOICE):
left / right (and a click on its `◀ NAME ▶` in the right panel, or on the
value in the Outfit menu's pill: `play_arrows_x/w`, set where drawn and
added to `hits`) change the game; Enter, A, Start or a click elsewhere on
the row play it (`Nav::Accept` passes dir 0, which on `GAME` is
`Request::Play`). Its hint is the game's text plus the coin / free-play
line; the keys line says `A PLAY` / `ENTER PLAY` on it. With one game the
row is the plain Play button as before. Tested in the window (Xwayland :7,
`vwheel.py` mapped as a gamepad by `SDL_GAMECONTROLLERCONFIG`): right steps
the game, Start boots the shown one.

#### Daytona USA 2 + Scud on the Game row (2026-12-15; since 2026-12-16 the Play row; `src/games/cab_rows.cpp` `GAME_BOTH`, `src/main.cpp` `change_game`)

The maintainer's tidy-up: Scud's courses in Daytona are chosen as a game,
not as an option. The main menu's Game row (both sets made) cycles
Daytona USA 2, Scud Race Plus, **Daytona USA 2 + Scud**; the third is
`game = dayto2pe` with `scud_courses = 1` (the setting kept, so old
settings.ini files carry over). Daytona <-> + Scud is the same board:
`SettingsChanged`, no restart; to or from Scud Race Plus: `GameChanged`,
which now also sets `scud_courses` (and wants the packs). Picking + Scud
with the packs not made opens the Courses pop-up first; its OK sets the
game to dayto2pe too, and main's `ScudAccept` restarts the board when
Scud's was running (`change_game`, shared with `GameChanged`); Cancel
leaves the Game as it was. Game options lost its Courses row
(`SCUD_COURSES` removed); Scud start shows only with + Scud. Checked in
the window: the three choices in turn (the board and logo switching), Game
options with + Scud, the pop-up from Scud Race Plus (`M3_UI_ASK=1`: OK ->
dayto2pe, `scud_courses = 1`), and a race reaching Scud's course 0 from
our select.

**The row's text by choice** (2026-12-16, the maintainer: one long hint was
too busy): the panel beside the Game row shows a short text for the game
chosen (`GAME_HELP_DAYTONA` / `_SCUD` / `_BOTH`; `main_key` bit 3 = + Scud):
what the mode is (Daytona with the optional dome; Scud Race Plus as the
arcade, with Enhanced lighting; + Scud: Scud's courses in Daytona's engine,
mirror courses) and a line each for the zips it needs.
`wrap()` now breaks lines at `\n`; the Outfit fallback (before the game's
font is made) shows it on one line. Checked in the window: the three
choices' panels.

#### PREPARE, the first start's ROMs and the Courses pop-up in the arcade look (2026-12-15; `draw_arcade_menu`, `draw_game_ask`)

- **PREPARE and the first start's ROMs** (`FrontEnd::alone_page`: no menu
  to sit beside) are drawn by `draw_arcade_menu` too: the band names the
  page (PREPARING, ROMS), the rows take **one panel across both**, the
  hint lines and keys under it; no logo until one is made (the name in type
  would run into the band). They come **before the game's font is made**:
  `arcade_menu` is true for them without it, and `Canvas::game_text` writes
  Outfit in its place, centred in the font's line, with `>` `<` for the
  font's triangles (Outfit has none). The maintainer chose this (2026-12-15)
  over an OFL pixel font or our own full ASCII; which font stands in once
  Outfit goes stays open (plan answer 5).
- **The font arrives during PREPARE**: in the first start's own loop
  (`main.cpp`, before the board) the logo job's end now loads the started
  game's logo, font and title picture at once (`load_logo`, `layout`), as
  the main loop did already; the rows change from Outfit to the game's font.
- With no title picture yet, the menus' own background (`Canvas::background`,
  or the player's picture) is behind them.
- **The Courses pop-up** (Game options > Courses, since 2026-12-15 the Game row's Daytona USA 2 + Scud; Scud's packs not made):
  in the arcade look (`draw_game_ask`, when `arcade_menu`): the menu 60%
  darker, one panel in the middle (black under it: the rows behind do not
  show through), SCUD RACE'S COURSES in white, the text wrapped at the
  hints' size in amber, OK / CANCEL side by side, the chosen one on the red
  bar with `▶`. `M3_UI_ASK=1` opens it even when the packs are made (a test
  switch, read once).
- `M3_UI_SHOTS_PREPARE` takes a list (`4,60,80`): `prepare.png`, then
  `prepare_<T>.png`.
- Checked at 960x540: the pop-up (OK, Cancel chosen), the first start's
  ROMs and PREPARE in Outfit (`out/t1/`, `out/t2/`), the font arriving.

#### Scud Race Plus: the same font, its own title picture (2026-12-15; `game_font_base`, `title_frame`, `title_centre_x`)

Plan step 5. Found from `--dump-3d` `.pic`s of Scud's attract (SINGLE
EEPROM, frames 1500, 3000, 4250) with `core/tools/dev/pic_tilemap.py` and
`core/tools/dev/pic_font.py` (now with the base word as its third argument).

- **The same 8x16 font**, pixel for pixel (every glyph 0x20-0x7f compared
  with Daytona 2's `font.png`: no pixel differs), the same odd codes (`#` a
  colon, `}` ◀ ...), the same indices (1 the outline, 2 the body). Only its
  place differs: character c is the tile word **`0x0130 + c`** (palette bank
  0x17: index 2 white), the bottom half `| 0x8000`. Found from the attract's
  `CREDIT 0` (layer 0, map rows 45-46: C = 0x173, R = 0x182, 0 = 0x160).
  The font stays in the tile RAM all through the attract (1500 to the title
  at 4250), so it is cut at the same frame 2000. `game_font_base(set)`:
  Daytona 2 0x1e60, Scud 0x0130.
- **The attract's 3D**: a race on the toy room's course (the tank, the
  teddy bear, the bowling pins), then close shots of the yellow #22 (BPR,
  elf). Scud's logo is tile layers, so the logo's run never kept 3D frames:
  it now takes the title picture's scene from any set's 3D
  (`run_to_logo`), the logo's own scene only for a 3D logo.
- **The frames are counted from the logo's run** (a new EEPROM made SINGLE,
  then power on again): `cab603_headless --dump-3d` from a SINGLE EEPROM
  file is at another moment for the same number (2320 there is the whole
  car from the side, in the logo's run a close shot), so frames are chosen
  with `M3_TITLE_FRAME=N cab603_headless --data data/scudplus
  --arcade-pieces DIR --gpu 480x270` (the switch is read once a run).
- The crop's centre across is per set (`title_centre_x`: Daytona 0.568,
  others 0.5).
- **The title frame: 1970** (the maintainer's choice, 2026-12-15; #22 coming towards the camera on the
  toy room's course, the vase and candles above it where the logo sits;
  every 30th frame 1700-2600 of the logo's run in
  `out/scf/choose_scud.png` for the maintainer to choose). Two runs write the
  same `title.scene`; the window's PREPARE makes the same `font.png` and
  `title.scene` as `--arcade-pieces`; Daytona's are unchanged. 60309 + 8004
  vertices, drawn at 1920x1080 in ~120 ms on the laptop.
- **Scud's title is drawn plain** (`title_plain`): no bloom, the arcade's
  lighting (per vertex, no specular), whatever the player's settings. With
  them the yellow car came out washed white on the roof and bonnet; plain,
  its stickers read (Lease Plan, the bonnet's). The maintainer chose frame
  1970 and asked for this (2026-12-15). Daytona's keeps the player's look.
  `draw_title_picture` takes the set (its crop and look).
- The title screen's last line names the game's years (Scud: SEGA
  1996,1997, as its attract shows).
- **Battle on the Edge** (`daytona2`) is only the dome's source, never played
  in the window: its font is not at 0x1e60 at frame 2000 (not looked further),
  so Cab603 registers a font base only for `dayto2pe` and `scudplus`
  (`cab::register_arcade_looks`; core split step 5c1).

#### The logo's pop (2026-12-15; `core/src/core/ui/pop.*`)
- **What** (the maintainer's idea): when a game's logo has just been made on
  the player's machine and appears top right, a small bubble pop plays.
  Only then: a logo loaded from `data/<set>/logo.png` at a later start is silent.
- **Made in code**, no sound file (nothing to license or ship): a sine whose pitch
  rises 700 -> 2200 Hz over 30 ms (exponentially), a 2 ms attack, a 15 ms
  fade, and a 1.5 ms click of noise at its start (an LCG, so every pop is
  the same), peak 0.8. Chosen by ear from five made with numpy (the
  maintainer: "bright tiny"; the others: 400 -> 1200 / 50 ms, 250 -> 700 /
  80 ms, one with an overtone, a double pop).
- **Played** by `ui::play_pop(volume)` on its own SDL stream (mono 44.1 kHz,
  opened on the first pop), because the first start's PREPARE loop runs
  before the game's sound stream is opened. Called in `main.cpp` where a
  logo from `take_logo()` is loaded for the game on show: the first start's
  loop and the main loop's Preparer block. The settings' volume is its gain.
- **Checked** (Linux window, `data/dayto2pe/logo.png` moved aside, the
  sound device's monitor recorded): the logo made again byte-equal, one pop
  at 32.7 s (normalised correlation with the pop's sine 0.98; elsewhere
  ~0.015); the Windows build compiles.

#### The font's place depends on COUNTRY (2026-12-17, found writing the guide's 8b)

With COUNTRY EXPORT (record +12 = 3, `M3_EEPROM_POKE="12=3"`) PE's attract
at frame 2000 has the same 8x16 font at another place: `CREDIT(S)` on layer
0, map rows 45-46, uses tile words 0x1d53 0x1d62 ... (C = 0x1d53), so
character c is `0x1d10 + c` there, not `0x1e60 + c` (JAPAN; `pic_tilemap.py`
on a `--dump-3d` of each). The window is not affected: the logo's run
(`ui::run_to_logo`) starts from a new EEPROM, which the game fills with its
own defaults (JAPAN), whatever the player's Game options. A run of
`--dump-3d` / `pic_font.py` from a save with another country needs the
other base (`pic_font.py F.pic OUT.ppm 1d10`). Not checked: USA,
INTERNATIONAL, AUSTRALIA.

### 10b. The operator settings in the EEPROM (`src/games/daytona/d2_eeprom.h`)

Found by changing one setting at a time in the game's own TEST menu (GAME
ASSIGNMENTS: 8 SERVICE presses from the top; COIN ASSIGNMENTS: 9) in
`cab603_headless` with scripted `test`/`service` presses, and comparing the
EEPROM it saved. **The game writes the EEPROM only when the TEST menu
itself is left** (its EXIT), not when a sub-screen is.

The 93C46 as 128 bytes (each 16-bit word high byte first; the file `eeprom.bin`, ours as MAME's, stores each word low byte first: swap each pair to read it so, noted 2026-12-17 for the guide's 8c):

| Bytes | What |
|---|---|
| 0-5 | "M3SEGA" |
| 6-7 | CRC-16 of bytes 12-69: polynomial 0x1021, start 0, no reflection, high byte first (fits every EEPROM made) |
| 12-69 | the settings record (58 bytes) |
| 70-127 | the same record again (not in the CRC) |

In the record (offset from byte 12): +4 set to 1 once the coin setting
was changed; +11 COIN/CREDIT SETTING #1..#27 (**#27 = FREE PLAY** on
both chutes; the attract then says FREE PLAY); +20 cabinet type
(TWIN/SPECIAL); +21 difficulty 0 easy, 1 normal, 2 hard, 3 hardest; +22
advertise (attract) sound 1/0; +23 game mode 0 normal (sprint), 1 grand
prix, 2..6 100..500 miles (the laps lines show only in normal); +26
motor power; +27 vocal 1 Mitsuyoshi, 0 Dennis; +31/+32/+33 laps of
beginner 8..16, advanced 4..12, expert 2..8; **+12 COUNTRY** 0
INTERNATIONAL, 1 JAPAN, 2 USA, 3 EXPORT, 4 AUSTRALIA; +18 LINK ID
(changing it drops the line: not mapped further). The ADDITIONAL SETTING
(credits to start, laps added per credit) was not mapped.

**COUNTRY** (found 2026-12-02 by poking each unmapped record byte with
`M3_EEPROM_POKE="OFF=VAL"`, debug, and reading the boot's GAME
ASSIGNMENTS at frame ~215): MAME's source says these program chips hold
Japan, USA and Export. Outside JAPAN the TEST menu hides VOCAL; the
game's words go English (STEER TO SELECT, GAS TO ACCEPT; MIX becomes
CHALLENGE); USA adds an age-rating screen and the boot's "only in Japan"
warning changes. The RAM keeps the record at 0x10018C and 0x1001C6
(COUNTRY 0x100198, VOCAL 0x1001A7). VOCAL is read (`M3_RAM_WATCH=1001a7`,
debug, interpreter only) at 0x79E0 (the record's CRC), 0x199B4 and
0x500E0: both of the last pick Mitsuyoshi only when **COUNTRY == JAPAN
and VOCAL == 1** (0x199A4: a table, 0xBE478 in place of 0xBE474;
0x500D4: a flag), so outside Japan the race is always Dennis (music
stream 0x1214AA in place of Mitsuyoshi's 0x5177B0; `M3_LOG_DSB`).
**`d2_patches.h`** makes the "not Japan" branch of each (0x199D0,
0x50108) a no-op in the CROM image as it loads (CROM
0x600000 + address is what the boot copies to RAM 0), only where the word
is that branch, `dayto2pe` only; `M3_NO_PATCH=1` leaves the program as
it is. Checked: EXPORT with VOCAL 1 then plays 0x5177B0, and its whole
sound over 45 s (selects, race start) is bit-identical to JAPAN with
VOCAL 1; JAPAN is unchanged (the branch is not taken there). The
recompiler's cache compares a block's words, so patched code is never
mixed with unpatched translations.
Checked: settings written by `d2_set_settings` before power on show in
the game's GAME ASSIGNMENTS (HARDEST, 300 MILES) and the attract says
FREE PLAY (`M3_GAME_SETTINGS="3,4,27"` in `cab603_headless`, debug).

The menu's **Game options** (main and pause menus) keep them in
`save/settings.ini` (difficulty, game_mode, laps_*, vocal,
attract_sound, coin_setting); at start, with none there, they are read
from the EEPROM. They go into the EEPROM before every power on. Changed
in the main menu before PLAY, the board starts again behind the menu
when the screen is left; from the pause menu they apply at MAIN MENU.

## 11. Widescreen (stage 8; `core/src/core/video/vk_renderer.cpp`, `wide_layout.*`, `src/games/daytona/hud_spread.*`)

What was there before stage 8: full-screen viewports fill the output's
width with the same scale at the centre (the 3D sees more at the sides);
the 2D layers below the 3D are drawn `layer_w` wide (the tile map goes on
sideways: it is 512 wide, so past 8 pixels it **wraps**: the other side's
columns); the layers above the 3D only their 496 middle columns.

- **The race HUD** (from `cab603_headless --dump-3d` and `--from-3d` with
  `M3_LAYERS=1` and `M3_ONLY_VP` / `M3_PRINT_VP`, debug): 2D in layers 0
  and 1 (above the 3D: lap, lap times, the speed digits and the rev
  counter's numbers, POSITION, "/40", CONDITION, messages; layer 2 is the
  sky blue below), and 3D in **priority-3 viewports**: the position
  counter (a viewport ~110x57 at ~375,17), the condition car (80x80 at
  398,118), the rev counter's dial and the course map (each a full-screen
  viewport). Course select has a priority-3 viewport too (the driver,
  82x83 at 13,286), not the counter's.
- **The spread** (`hud_spread.*`, `HudSpread`: the core's `WideLayout`
  hook, `core/src/core/video/wide_layout.h`, since the core split's step 4):
  only when the position counter's
  viewport is there (`hud_race`: a race, the attract's too). Each piece
  wholly in the left third (ends before x 169 of 496) moves left, wholly
  in the right third (starts after 327) moves right, by the width the
  window adds on that side; the rest stays (the rev counter's digits
  around 186-250 stay with its dial; the countdown; messages across the
  middle). 2D pieces: the above-layer picture's 8x8 cells with anything
  in them, joined to their 8 neighbours; the layer is rewritten (moved
  pieces, the rest cleared) and drawn its whole width. 3D: per viewport,
  a sub-rectangle by its own rectangle, a full-screen one by where its
  polygons land; moved by a clip-space shift (`model.vert` proj.w) or
  its rectangle. `RenderSettings::game_layout` (on). Checked at 16:9 and
  21:9 through a BEGINNER race (`cab603_headless --gpu 1008x432 --wide`): lap,
  times, MAX SPEED RECORD to the left edge, POSITION, CONDITION, map to
  the right; dial and speed in the middle.
- **Line scroll and the stencil** (found on ROLLING START!! and car
  select; `M3_LAYERS=15` draws a layer's whole 512-wide map unscrolled,
  `M3_PRINT_LINES` the line values, `M3_PRINT_MASK` the stencil words;
  debug). The banner is one "ROLLING START!!" ~456 px long in layer 1's
  map at x 0-455; its lines' stencil word is `ffe0ffff` (layer 1 shown in
  5 of 16 columns). The line table's words have bit 15 set on every line;
  the value is the low 9 bits. Three readings were tried:
  - ours before (the value replaces the register's x, wraps at 512, the
    stencil by map column): the banner cut after "ROLL", or in two
    pieces;
  - MAME's (the line moved by **twice** the value, signed, no wrap, the
    stencil by map column with its bit order): car select's NORMAL badge
    (lines at -22, still from frame 1110) lands 22 px right of the 3D
    NORMAL box it belongs over; MAME's own snapshot shows it off the same
    way (`ref/mame-snap/cs`), and MAME breaks CAR SELECT's title;
  - **Supermodel's** (read only: the value replaces the register's x,
    once, wrapping; the stencil fixed to the screen, bit 15 leftmost):
    the badge centred on its box, and one whole banner sliding right to
    left as MAME's snapshots show it (`ref/mame-snap/rs`). **Adopted**,
    with one difference kept from before: the stencil follows the
    *register's* x scroll (in the crash the HUD layers get register x 8;
    by screen column the "4" of "40" loses its left edge). Lines without
    line scroll are drawn exactly as before (checked: 6000 frames of
    attract, selects and race, 4:3, identical but for the banner's).
- **Banners across the window** (the maintainer's 780M PC report): ROLLING START!!
  is a marquee: its lines' value climbs 5 a frame and wraps at 512 (frames
  1850-2400: 10, 60 .. 510, 48, ..), so the banner (layer 1's map x
  0-455, the only thing on those lines; layer 0 is empty there) passes
  again and again, a copy every 512. The stencil decides which screen
  columns show layer 1; past the 4:3 picture its own 512 repeat cut the
  banner into pieces out of step (repeating the board's 512 composed
  columns did not join either: column 0 comes from the other layer). Now,
  **widescreen only**, a line that the line scroll moves is drawn with
  its stencil left out, the map's 512 repeat across the whole window, and
  `hud_spread_layer` copies such lines (`moving_rows`) whole: one clean
  marquee the full width. 4:3 is drawn as before; car select (badge lines
  at -22) is unchanged, wide too. `M3_LAYERS_WIDE` (debug) writes the
  layers as drawn at the window's width; `M3_PRINT_SPREAD`.
- **The marquee's skip** (2026-12-11, the maintainer: ROLLING START!! "cycles
  past about two times and the third-ish one skips a bit"; `MarqueeTrack`
  in `tilegen.cpp`). The banner's lines climb 5 a frame round the 512 as
  above, but at the rolling start's camera cut the game puts them back to
  0 (dome run with `--drive 3000`: 448, 453, **0**, 5, 10 at frames
  3470-3474; the only jump in 3290-3690). In 4:3 the stencil is a window
  that follows one banner across the picture (layer 1's columns open from
  the right, `fff0` .. `0000`, then close from the right, `0001` ..
  `3fff`, `fffe`: a pass about every 174 frames) and has it hidden at the
  reset, so the board never shows it. Wide, every copy is shown: all of
  them jumped ~58 pixels (`--wide` shots, the band's shift between
  frames: -5 each frame, +32 then -37 at 3472-3473). And that frame the
  value, 0, equalled the layer's own x, so the line was not taken as
  moved: drawn through its stencil, the banner went out for a frame.
  Now, widescreen only, each layer's line keeps its last value, its step
  and an offset: a step more than 2 off the last one (since 2026-12-16: not exactly 1-3 steps) while the line moves
  is a jump, taken up by the offset so the copies go on in step; one
  frame whose value equals the register's keeps a moving line moving (two
  in a row, or the line scroll off, end it and clear the offset). Checked:
  -5 every frame 3441-3520 across the reset, the banner there at 3472; it
  goes with the countdown as before; 4:3 identical (109 frames).
- **The marquee's end** (2026-12-11, the maintainer: "nice if it ended in
  the centre before the banner disappears"; then "it must be a constant
  speed throughout"). After the third pass the game holds the banner's
  lines at 453 with the stencil hiding the whole line (3666-3724), then
  turns the line scroll off (register 0x80008000 -> 0x80000000 at ~3725).
  4:3 shows nothing from 3666; wide showed the copies standing still for a
  second wherever they were. Now, wide only, a held line hidden whole by
  its stencil goes on at its own step (5 a frame) and stops on the last
  whole step before a copy's art is in the middle of the picture (under a
  step short), there till the line is taken down. An easing in (faster,
  then slowing) was tried first and turned down. The art's middle: the
  opposite of the widest empty run of map columns in the line as first
  drawn wide (every column is in a line wider than 512). Only lines the
  board once showed whole (stencil all open; their values' middle, 497
  here, is the fallback target, good to the stencil's 32-pixel columns)
  and only while the board hides them all. At its speed it may not reach
  the centre in the hold (512 at most to go, 58 frames x 5): it then goes
  with the line, still moving. Checked (1024x384 wide, every frame drawn
  from 3360: headless draws the tile layers only on frames it shoots, and
  the tracker needs them all): -5 every frame to 3683, still 3684-3722 with
  the banner centred, gone at 3723.
- **Screens that cover the picture** (`cover_sides`, the core's
  `wide_layout.cpp`: plain widescreen, used when no game layout spreads
  the frame): an above layer
  drawn over 99% of the 496x384 (SEGA PRESENTS on black, the white SEGA
  flash, fades) has its sides filled with each line's end pixels and is
  drawn its whole width; before, the 3D (drawn wide) showed beside it.
- **The tile map's hidden columns** (496-511 of its 512): a wide picture's
  sides go on with the map, so these 16 columns sit just outside the 4:3
  edges. The title screen keeps black and magenta there (two dark seams
  beside the logo). `TileGen::draw` now draws each layer alone when wide
  and compares those 16 columns with the picture's own 16 at each edge
  (how much is drawn, mean colour; `M3_PRINT_WRAP`, debug): when they look
  nothing alike, the layer is drawn again with the sides **wrapping at
  496** (the picture again, the hidden columns skipped). Title: seamless
  flames and chequers (its right "(R)" mark also shows once at the far
  left).
- **Backdrops made wide** (2026-12-04, `backdrop_width` in
  `vk_renderer.cpp`): the course and car selects' chequered background is
  not a tile layer but 3D: one untextured model of 5400 vertices (a grid of
  coloured squares) at depth 15 in viewport 0, priority 1, as wide as the
  4:3 picture plus ~57 arcade pixels a side (found with `M3_PICK=5,200`;
  `M3_LAYERS_WIDE=1` showed the layers hold only the cards and text). At
  21:9 it ended at x 201-1058 of 1260. Now in a full-screen viewport made
  wide, a model whose every opaque vertex is at one depth (a plane facing
  the camera) and which covers the 4:3 picture's width and height is drawn
  again beside itself (shifted by its own width in clip space, the HUD
  spread's push constant) out to the edges. Seamless (its square count
  even). Checked from snapshots at 21:9 and 32:9 (course select, car
  select at nine frames, with `M3_SMOOTH_T=0.5` too) and in the window at
  21:9; 4:3 and a race frame byte-identical to before.
- **Whole pictures made wide** (`picture_sides` in `tilegen.cpp`,
  `M3_PRINT_SIDES` debug; the maintainer's 780M PC report): wrapping at 496 put
  GENTLEMEN START YOUR ENGINES' letters again at the sides, and
  `cover_sides` (each line's end pixel) turned its chequers into stripes.
  Now a layer with odd hidden columns that covers 99% of the picture has
  its sides made from it, line by line:
  - its chequered band: a line whose two commonest light colours (every
    channel >= 0xC0) each cover 3% of it is chequer (the darker shade
    steps down the band: efefff, dedeff; a line whose pair no line within
    two shares takes a neighbour's). Which of the two each place of a cell
    holds is voted over all the band's lines (every repeat across and
    down), which outvotes the words over it; the repeat is the size whose
    votes agree best of 16/24/32/48/64 (GENTLEMEN: **48**, squares of 24,
    0.79 against at most 0.31), and a true chequer is fitted to the votes
    (offset and sign; 24197 of 24773). Each line is then checked against
    it at its own edges (70% of its light pixels foretold) and the band's
    lines go on out in their own two colours: seamless at the 4:3 edges;
  - other lines: one colour over half the edge's strip (light, or 90% of
    it: a black background) fills that side, or a neighbour's within 8
    lines (words' outlines at the edge); else beside the band, its
    chequer; else (flames) the line is mirrored at the edge.
  `cover_sides` keeps sides the tile generator has made. Checked at 16:9,
  21:9 and 32:9 on GENTLEMEN, the two title screens (chequers and flames
  go on across), SEGA PRESENTS (black), the selects (unchanged).
- **Words not repeated at the sides** (`wide_sides`, `one_copy_unless_marquee`
  in `tilegen.cpp`): the tile map is only 16 columns wider than the picture,
  so a wide picture's sides showed the picture's other half: THE HEAT IS
  had "EAT" and "THE" at its sides, the boot's text screens their other
  columns. After a layer is drawn wide, its background is taken (the
  commonest colour over the picture, transparent included; per line it
  failed: the big letters fill half a line), and per line:
  - a line not moved by line scroll keeps at each side what joins the
    picture's edge; past a run of 32 background pixels (counting those
    already at the edge) the rest of that side becomes background. Dense
    backgrounds and patterns go on; separate words stop;
  - a line moved by line scroll (an above layer: BACK slides in with
    motion streaks, the whole screen at line x 8 here) is seen round the
    512 map: if its content leaves a gap of at least 128 pixels it is not
    a marquee and only the copy nearest the picture's centre is kept;
    ROLLING START!! (456 of 512, gap < 128) keeps every copy.
  Whole pictures whose sides `picture_sides` made are not trimmed. Checked:
  a 4800-frame run (attract, selects, GENTLEMEN, rolling start, race) at
  1008x432 and a 7200-frame attract at 32:9 against the build before: only
  the boot text screens and THE HEAT IS changed; the window too.
- **Photographs** (Scud Race's course select and its "decided" screen,
  2026-12-03): a full-screen photo in a layer below the 3D. Its hidden
  columns are empty, so `picture_sides` made its sides, and its light sky
  lines got one-colour fills: white bars at both sides. Now a whole picture
  with **2000 or more colours** has every line mirrored at its edges
  (`PHOTO_COLOURS`; `M3_PRINT_SIDES` prints the count). Measured (whole
  pictures wide, every 50 frames): Daytona 2 PE to a race and a 9000-frame
  attract at most 353, Battle on the Edge's attract 285, Scud's car and
  mission selects (a sky gradient and a globe) 1166-1205 (left to the old
  handling: mirroring showed a sliver of the globe at the sides), Scud's
  course photo 2438. Checked at 16:9 and 21:9.
- **Scud Race's race HUD** (2026-12-03): two priority-3 viewports, the
  speed arc (272x128 at 112,8: the middle, stays) and the course map
  (160x160 at 336,192: moves right); `hud_race` takes that map as the sign
  of a race (Daytona's position counter as before), and the window turns
  the spread on for both games. 2D: lap and time go left, POSITION, the
  car count, CONDITION right, the speed digits stay. Checked at 21:9 on
  the rolling start and a BEGINNER DAY race (`--from-3d` with
  `--data data/scudplus`: without it the replay takes Daytona's textures).
  ROLLING START is a marquee in Scud too (4:3 shows it cut and sliding),
  so it repeats across the window as Daytona's.
- **Car select and AT/MT select spread** (2026-12-06, the maintainer's report
  "cars bunched together"; `hud_select`, `select_spread*` in
  `hud_spread.cpp`). At 4:3 the arcade's turntable is just as close (cars
  overlapping); wide it stayed in the 4:3 middle. What the screen is made
  of (`M3_PRINT_VP`, `--variants`, frame 2100 of the usual run): viewport 0
  the chequered plane, 1 (priority 2) the big blurred car behind; every
  car is its own **priority-3 viewport of full height and part width**
  (rectangles at x 0 / 8 / 128 / 228, widths 268-400; AT/MT 0 / 172,
  324 wide), the badges are 3D plates (7 triangles each, own viewports)
  with the chosen one's label 2D (layer 1, on rows the line scroll moves
  by -22, which the marquee rule had copied whole), the red frame a
  full-screen viewport of 17 triangles, the message box's icon a 82x83
  viewport at 13,286, and 2-triangle translucent viewports that draw
  nothing seen. Counts in `SceneViewport` are vertices, not triangles.
  - Detected: two or more priority-3 viewports at least 380 high, 200-480
    wide, 300+ opaque vertices (only the two selects in a 4200-frame run
    from boot to the race: 79 of 420 shots; course select has none).
  - Each piece goes to its distance from the middle times
    k = 1 + 0.75 x (side / 248) (side: arcade pixels added a side; 16:9
    1.28, 21:9 1.56, 32:9 2.3): a car by its polygons' x extent; plates and
    frames (under 300 vertices) and the 2D pieces between the title (y <
    40) and the message box (y >= 288) are joined when they overlap by
    half the smaller's width and height, and each group moves by its
    extent's centre (AUTOMATIC's plate sat 40 px right of its label,
    its "IC" showing: our fault, an off-centre frustum, fixed 2026-12-09,
    TECHNICAL 5 "Off-centre frustums";
    touching neighbours such as EASY's plate and NORMAL's label stay apart).
    Title, counter, message box and its icon, the translucent quads stay.
    Sub-rectangle viewports move by their rectangle, so no car is cut.
  - The 2D pieces are kept from the last layer drawn (`select_pieces`) so
    the 3D shifts agree with them on frames the layers are not redrawn.
  - Checked: shots every 10 frames through course select, steering both
    ways on the car select, AT/MT and into the race at 21:9 (504x216),
    against the build before: only the 79 select shots differ; 1260x540 and
    1920x540 (32:9) by eye: badges on their plates, cars apart, nothing
    cut. `M3_PRINT_SPREAD` prints the select's viewports and groups. Not
    looked at in the window.
  - **The doubled badge** (2026-12-06, the maintainer's 780M PC report: "some
    doubling up of the graphic above the selection at times"): for a few
    frames after the wheel moves to another car, the newly chosen badge's
    big plate grows over its small plate, whose label shows beside it
    ("SP|SPECIAL"). The same at 4:3 (ours) and in **MAME** (snapshots every
    3 frames through the car select, `AN0:Paddle=255`): the game's own
    transition, not the spread. Left as it is.
- Course and car select at 21:9 have black at the far edges (old build
  too): their chequered background is a 3D plane that ends; at 16:9 it
  reaches. Not fixed.
- **SB's bowling overlay spread on its own** (2026-12-07, the maintainer's
  report: SUPER BEGINNER's pin map torn by the ROLLING START banner on the
  780M PC). Seen headless at 16:9 (`--scud-course 4 --wide --gpu 682x384`,
  frames 3200-3480): the banner's rows are "moving rows", copied whole and
  unmoved, so the map's lower half stayed at its 4:3 place while its upper
  half went to the left edge. Our overlay (`bowling::draw_hud`) is now drawn
  into its own layer, handed to `VkRenderer::set_layers(..., overlay)`,
  spread by `hud_spread_overlay` (a piece wholly left of column 248 to the
  left edge, wholly right to the right, across it kept: the message band)
  and laid over the spread game layer. (The 0.34 line of the game's rule
  would keep the map in the middle: map + FRAME / SCORE end at ~176.)
  Checked: whole at the left edge through the banner, at the pins, the
  message in the middle; 4:3 as before.
- **Play demo HUD** (the attract's TIPS TO WIN; `out/pd`, frame 5600;
  the maintainer's report: pedals not drawn, wheel off centre): two full-screen
  priority-3 viewports (12, 13: the same four models, 228 triangles each:
  three one-quad models, white, grey 0x4d4d4d and one more, and the wheel)
  over a 2D frame per piece (layers, no scroll). The 3D wheel's centre is
  at x ~458 and the grey box's ~450, their frames' ~429 and ~426: both
  ~1.15x as far from the screen's centre (248) as the frames, and the
  wheel's yellow square is cut by the right edge. MAME's snapshot puts the
  3D in the same place (its 2D panels are grey boxes there), so the
  reading shared with MAME is suspect, not the HUD spread (4:3 too). The
  frustum was read wrongly (half the planes' angles, as MAME): settled
  2026-12-02 (TECHNICAL 5, the frustum), the wheel now in its frame.
  Debug: `M3_PRINT_FRUSTUM`, `M3_ONLY_VP`, `M3_DUMP_VP`.
- **Picture width** (Settings, `max_aspect` 0 the whole screen, 1 16:9 at
  most, 2 21:9 at most; `RenderSettings::max_aspect`, `M3_MAX_ASPECT` in
  `cab603_headless`, debug): the wide picture is drawn in a box no wider than
  that, centred, black bars beyond; full-screen viewports fill the box,
  the layers are `layer_width()` wide for it, the HUD spreads to its edges.
  `M3_NO_SPREAD=1` (`cab603_headless`, debug) turns the spread off
  (`RenderSettings::game_layout`): the HUD where the arcade draws it.
- **Cars at the sides**: in 32:9 pictures of the rolling start and the
  race, cars and scenery show in the side margins (a car at the far
  right), so no culling to 4:3 has been seen. **In motion**
  (`cab603_headless` `M3_PRINT_VANISH`, debug: every model of the main view
  that is gone in the next scene, by the x/w of its origin; 1 = the 4:3
  edge): over a BEGINNER race (frames 3300-6000, 287k vanishings, most
  distant scenery near the centre of the horizon) the count falls off
  smoothly from 1.0 to 3.0 (3127, 2801, 2558 ... 419 per 0.1), with no
  rise at the 4:3 edge: the game does not cull to its 4:3 view, so
  nothing should pop in at the wide sides. `M3_PRINT_REACH` (debug)
  counts models whose origin lies beyond 1.2/1.6/2.2 per shot (track
  pieces have origins far away: not a measure of cars). Not looked at by
  eye in the window at 32:9 (no such screen here).
- The tile layers cost more when wide (each drawn alone, the hidden
  columns compared): 4.8 ms a picture at 960x540 on this laptop (picture
  thread; the game thread is not held up).


### The course map jumped during ROLLING START (bug 26, 2026-12-10)

The maintainer (780M PC): on Scud's courses the map (bottom right) sometimes jumped
between its 4:3 place and its wide place until the banner went. The map is
a **full-screen** priority-3 viewport, so `hud_viewport_shifts` judges it by
where its polygons land; the map turns with the car (heading-up), and its
left end wandered across the right third's line (x 327.4 of 496): x0
322.8-361.9 on Scud's course 0 over frames 2600-3400 (shift 0 / 193 at
640x270), so it moved on some frames and not on others. Not the banner's
doing: the start straight's headings put the map's corner there. PE's own
BEGINNER map reaches x 322.2 too.
Now a full-screen viewport has a wider band: right if it starts after x
288 (0.58), left if it ends before x 208 (0.42); the small viewports and the
2D pieces keep the thirds. The rev counter's two full-screen viewports end
at x 219.7 and 245.7 (stay). Checked (`M3_PRINT_SPREAD=1`, which now prints
each priority-3 viewport's extent and shift, `--gpu 320x135 --wide`, frames
2600-3400): all five Scud courses and PE BEGINNER, the map moved on every
frame, the dial on none; the map's nearest point is 34 px clear of 288.
Not checked: a whole lap of every course, nor the window. Again
2026-12-17 (the guide's 9b, PE BEGINNER, every 10th frame 2600-3400 at
320x135 wide): the map's left end as far left as x 316, under the old
327.4 line; moved on all 81 frames, the dial's 162 parts on none.

### GENTLEMEN's flames flickered with chequer at the sides (bug 21, 2026-12-09)

- **Seen** (the maintainer, 780M PC, wide): on GENTLEMEN START YOUR ENGINES the
  flames' white base flickered at the sides in all four corners, flame and
  chequer in patches.
- **Cause** (`picture_sides` in `tilegen.cpp`, `M3_PRINT_SIDES=1` on
  `--from-3d` frames 3100 and 3125 of the GENTLEMEN screen, `--gpu 1008x384
  --wide`): on some frames a few lines of the flames' light base (3125:
  lines 66 and 68; the band is lines 90-~300) had two light colours over 3%
  each and passed as chequer lines; the lines round them with no light fill
  then took their chequer (the 8-line rule), so a pale chequer strip came
  and went at the flames' base.
- **Fix**: `drop_strays` keeps a chequer line only in a run of at least 16
  band lines (gaps of up to 2 lines allowed, where words cover the band),
  applied after the lines' colours are found and again after they are
  judged at the edges. Checked: 32 frames (every 4th, 3070-3198) of the
  screen at 21:9, both top and bottom flames, no strip; the title screens
  (frames 4320-4400) as before.
- **Single white lines, found again (2026-12-17**, writing the guide's 9b):
  at 21:9, every 4th frame 2076-2240 of the screen (`--save` a SINGLE
  EEPROM, the guide's press script), a side line one light colour showed
  just outside the white base: lines 314-319 at the left and 67-69 at the
  right, in 9 of 42 frames (a few frames of each 64-frame turn of the
  flames). Those lines' edge strip has one colour over half of it, a
  flame's blue (`ffffad52`, `ffff9c39`: ABGR), which is not light, so the
  "within 8 lines" rule meant for a word's dark outline (`ff000000`,
  `ff424242`, `ffbdbdbd` at lines 297-299) took the white base's fill.
  **Fix**: only a grey colour (channels within 0x20) borrows a
  neighbour's fill; a coloured one is mirrored. Checked: 0 such lines in
  those 42 frames (18 before); a 7200-frame attract and a run to the race
  (512x216 wide, every 50 / 25 frames) against the build before: 3
  pictures differ, each one side line (two GENTLEMEN frames, and the
  title screen at 4300, whose right side lost the same kind of stray
  line).

### Only marquees are drawn whole: BACK and car select's plates (2026-12-14)

- **Seen** (the maintainer, on the 780M PC): (1) in the attract, BACK of
  THE HEAT IS BACK does not land centred; (2) at car select, moving the
  cursor, the plate above the car (EASY / NORMAL / HARD / SPECIAL) shows a
  copy of itself to its right. Both widescreen only; 4:3 right.
- **Why**: the widescreen marquee tracker (`MarqueeTrack`, "The
  marquee's skip", "The marquee's end") took every line moved by line
  scroll for a marquee: drawn whole without its stencil (so the map's
  neighbouring art shows: the next plate) and every change off its step
  taken for a jump, added to an offset. BACK (layer 2, rows 256-383)
  slides in (1066-1080: steps of 48 out to x 230 of 496 and back), then
  shakes as it lands (8, 5, 8, 11, 8 ... a frame each, 1081-1110), rests
  at 8: each turn of the shake moved it ~3 pixels right, and it landed
  ~125 picture pixels right of centre. The plates (layer 1, rows ~60-90)
  rest at 490 (-22); on a move they jump to 6, ease out to 58 (steps
  8 .. 1), jump to 13 and ease back to 490 (-5 .. -1).
- **Now** a line is a marquee only after **12 changes in a row (8 until 2026-12-16) by the same
  step** (exactly, since 2026-12-16; `MARQUEE_RUN`): ROLLING START!! (+5 a frame for ~174
  frames a pass) is one, a slide, an easing or a shake is not; those are
  drawn as 4:3, through their stencil, with no offset (their sides as any
  other line's: `wide_sides`). A marquee's jump (the rolling start's
  reset, 453 -> 0) is still taken up by the offset.
- **Checked** (headless, wide, every frame drawn): car select 1990-2190
  with three cursor moves (640x360): one plate each, no copies; BACK
  (1076-1125) shakes about x 190 of 640 and rests there, as 4:3 maps it;
  ROLLING START (dome run, 1024x384, 3360-3730): -5 a frame across the
  reset at 3472, still and centred 3684-3722, gone at 3723, as before.
- **Again after many moves (2026-12-16**, the maintainer: on Daytona's and
  Scud's courses the plate over NORMAL, sometimes HARD, doubles again, only
  after hovering back and forth over the cars). Why: a move caught while the
  plate is still sliding makes the row slide 490 -> 13 by 5, 5, 5, 5, 4, 4,
  4, 3 (layer 1, rows 64+), and the +-2 match counted that as 8 equal
  steps: a marquee. The earlier check had too few moves, and headless draws
  the layers only on shot frames (`--shot` with every frame is needed for
  the tracker). Now a change counts only when it is **exactly the step**, or
  2 or 3 times it (pictures the window skipped: those are no longer jumps),
  and `MARQUEE_RUN` is 12. ROLLING START!! moves by exactly 5 (386 changes,
  no other step but its resets). Checked headless, wide, 41 moves at four
  speeds, layers drawn every frame and every other frame: no car select row
  a marquee (each speed gave one before); the race start's banner still one
  (both ways); plates by eye after 20+ moves: one each. Not checked in the
  window or on Scud's courses (the same select and code).
- **Where BACK rests, against the references**: ours (4:3) x 110-377 of
  496, i.e. line x 8 moves the map 8 pixels left (Supermodel's reading of
  the line table, read only: the same); MAME rests at 102 (its line
  scroll moves by twice the value). THE HEAT spans 51-461; the words are
  italic, so BACK looks a little left of THE HEAT in all three.

## 12. The dome (stage 9; Battle on the Edge's BEGINNER scenery)

Goal (PROGRESS): BEGINNER raced in `daytona2`'s indoor speedway, chosen by
holding VIEW on the course select. Study first: how each game loads a
course, and what differs.

- **The two sets' ROMs, compared** (`data/<set>/`, 1 KB blocks hashed):
  at equal offsets almost nothing matches; looked up anywhere in PE, some
  banked CROM regions of BotE are found whole (its 4 MB regions 6-7 and
  18-19: 100%), others half or not at all; in VROM almost no BotE block is
  found in PE (0-6%), though both games share cars and much of the look.
  Models hold texture positions in their headers, so a texture moved in
  the sheets changes the bytes of every model that uses it: static
  comparison cannot say what is "the same course". The games themselves
  are the guide.
- **How a course reaches the Real3D** (our board, `M3_DMA_LOG`, debug:
  every Real3D DMA with its source as RAM, fixed CROM or a banked CROM
  offset): in a PE BEGINNER race almost every DMA comes from **RAM**
  (culling nodes 0x8E.., polygon RAM 0x98.. 45k times, display list ends
  0x88..); the texture FIFO (0x94) is fed from banked CROM 22 times and RAM
  31 times; DMA to 0x90 gives the Real3D a list of (VROM word address,
  texture header) pairs: **textures copied from VROM** (87 lists in the
  race). So VROM holds textures as well as models, and the program first
  copies or unpacks course data from ROM into RAM itself.
- **Which banked ROM the program reads** (`M3_CROM_LOG`, debug: the
  banked windows 0xFF000000 and 0xC3000000 read through the device path;
  `cab603_headless` writes `crom_touch.bin`, the first frame each 4 KB page
  of `crom_bank.bin` was read, frame + 1). PE, coin at 1300, BEGINNER,
  race from ~3060:
  - selects (1328-1346): 6 blocks of 344-688 KB (0x252a000, 0x25d5000,
    0x41ab000, 0x49ab000, 0x6155000, 0x6955000) and small pages;
  - race load (3061-3134): **0x202000-0x467000 read in order, ~72 KB every
    2 frames** (2.6 MB, 65 frames: streamed, not all at once), 0x5fd000-
    0x675000 (480 KB) and 0x930000-0x987000 (350 KB) at 3061-3069;
  - in the race: 0x2d000-0x44000 and small pages near 0x0-0x1d9000,
    0x807000-0x9a8000.
  To compare with BotE's BEGINNER (next): its pages, then what the
  program does with them (RAM it fills, models and textures used).
  The 2.6 MB stream turned out to be **2D**: `M3_CROM_WHO=FRAME` (debug:
  PC and LR of the first read of each 64 KB of banked ROM from FRAME) puts
  it in PE's routine at 0xb6c8, which unpacks or copies tile data into the
  tile generator (0xF1000000 + n * 64); the start banners. Not the course.
- **BotE on our board**: it boots (`--data data/daytona2`) and races
  BEGINNER in the dome from the same scripted inputs as PE (coin 1300,
  start 1400, 1500-1560, 2200-2260, gas from 2900): the glass roof,
  waterfalls, FOREST DOME banners all drawn; its course map is PE's
  BEGINNER shape. Its settings record has **LINK ID at record +18** as PE
  (found by poking each byte and reading the TEST screen): 0 SINGLE (no
  waiting screen), 1 MASTER, 2 SLAVE, 3 LIVE. A new BotE EEPROM is MASTER,
  TWIN, JAPAN. Ours with SINGLE (made by `M3_EEPROM_POKE=18=0` on BotE's
  own new EEPROM) is kept in `ref/nv-ours/daytona2-single.bin` (not in
  git). MAME's `link_single.lua` stops at BotE's GAME ASSIGNMENTS (its
  arrow is elsewhere).
- **The course is VROM models placed by culling trees.** A race frame
  (`M3_PRINT_MODELS`, debug: every model drawn) has ~1950 models from
  VROM and ~20 from polygon RAM, in either game. The trees: PE DMAs ~3 MB
  of **static culling data from banked ROM into culling RAM at boot**
  (frames 207-213: 0x2c0ab28.. -> 0x8C0C0000.., 0x2d80338.. ->
  0x8C200000..), and each frame a tree from RAM (0x8E..) that points into
  it. BotE loads 0x8C200000.. at boot (from 0x409468) and two blocks when
  the course loads (0x4e9da8 -> 0x8C2DF578, 170 KB; 0x608a0c ->
  0x8C320000, 140 KB; at the attract race too). Textures: PE sends VROM
  texture lists (DMA 0x90, 87 in a race); BotE mostly texture FIFO data
  from banked ROM (73 DMAs, 3 lists).
- **The graft in the renderer works** (a frame, `--from-3d`): PE's
  BEGINNER frame drawn with BotE's course lists in place of PE's shows
  BotE's dome around PE's cars, in the right places. **Both games have the
  track in the same world coordinates.** How the frame trees are laid out
  (`M3_PRINT_TREE=N`, debug: every node holding at least N models, with
  its viewport index, flags, child, next, position):
  - each viewport's first node points to a list (link type 0x04) in
    display list RAM (0x80....) **made by the program each frame**, naming
    the course's **section nodes** in culling RAM (static, from ROM; flag
    0x10 = a translation held in the node, no matrix);
  - PE, race at the start line: viewport 1 = course with its sky (node
    0x80035c -> 0x80154a -> list, 1327 models), 2 = fences (0x800322, 495
    models), 4 = cars (0x8002ae);
  - BotE: 3 = the dome's roof (0x80040a, list 0x4804ec3), 4 = course
    (0x8003d0, 0x4804e38, 845 models), 5 = fences and trees (0x800396,
    0x4804e20), 6 = 756 models showing nothing alone (0x80035c,
    0x4804e07; leaving it out changes nothing seen), 9 = cars (0x8002ae).
  - `M3_GRAFT=data/daytona2,BOTE.pic,AT=LINK+LINK,AT=` (debug, with
    `--from-3d PE.pic`): at node AT, walk those links in BotE's memories
    (its culling RAM, polygon RAM, VROM); AT= alone draws nothing there.
    `80154a=04804ec3+04804e38+04804e20,800322=` gives the dome. Textures
    of grafted polygons use **sheet layers 2-3** (the renderer now has 4;
    scene tex0 page is bits 20-21), which hold BotE's sheets.
- **Sections over a whole race** (`M3_SECTIONS=FILE`, `M3_SECTIONS_FROM=F`,
  debug, with `--gpu`: every static node reached from display list RAM,
  keyed by its viewport's first node, frames seen; held gas laps BEGINNER
  scraping the walls, 3 laps by frame 7700 in either game):
  - **BotE**: the course's sections are in the two blocks loaded with the
    course, words **0xB7D5E-0xC8000** (under first nodes 0x80035c,
    0x800396: viewport 6 and the fences/trees) and **0xC8000-0xD09A8**
    (0x8003d0 course, 0x80040a roof); ~1950 distinct. Boot-loaded words
    0x80000-0xB7D5E are shared things (cars, effects).
  - **PE**: BEGINNER's course (road, sky, stands) is words
    **0x9000A-0x95794**, its fences **0x6369A-0x7A89C** (`M3_HIDE=LO-HI,..`,
    debug: sections in those ranges not drawn, showed which is which);
    0x30000-0x60000 are shared (cars, speedometer needle, course map).
    All loaded at boot from ROM: fixed addresses.
  - BotE's grafted sections take **no matrix from the matrix table**
    (`M3_PRINT_MATS`, debug): all are placed by translations in their
    nodes, so a copy of its culling RAM after the course load holds the
    whole dome; only the choice of sections depends on the camera.
  - During the race BotE uploads a single VROM texture now and then
    (1-5 per 500 frames); its sheets after the load are what the dome needs.
- **The dome in PE's race (first version, `cab603_headless --dome`)**:
  - **The pack** (`src/games/daytona/dome.*`, `make_dome_pack`, `cab603_headless
    --make-dome`, ~50 s on this laptop, `cache/daytona2/dome.bin`, ~30 MB,
    made from the player's ROMs: never shared): BotE on our board from a
    new EEPROM (400 frames: it writes its defaults), LINK ID SINGLE poked
    (record +18 = 0, CRC made again), power on again; then coin 1300,
    start 1400 / 1500-1560 / 2200-2260, gas 2900-7700 (three laps). Each
    frame from 3050 the walker records the sections only (no polygons,
    `Scene::record`): every static node in BotE's course range reached
    from display list RAM, with **its matrix relative to the camera**.
    The camera is the parent matrix most sections share. Culling RAM,
    polygon RAM and the sheets are kept as they are at frame 3400 (the
    course is loaded by 3086, its textures by ~3200).
  - Sections are **instances** (node + matrix, the same to 1/100 of a
    unit = one): BotE places some sections itself through display list
    nodes with matrices (`M3_PRINT_REL`, debug, `M3_RECORD_TEST`: the
    recorder on a `--from-3d` frame). Viewport 5's waterfalls and other
    objects, birds; viewport 6 = 128 copies of one node lifted 40 units.
    Drawn without these matrices, the waterfalls and part of the roof were
    missing. Moving things (birds) make many instances: 24097 over three
    laps.
  - **The swap** (`Scene::extras`: `DomePack::at_node` and `substitute`, walked by the Walker's `draw_substitute`; step 3a of the core split): PE's first section
    in its BEGINNER course range (words 0x90000-0x96000) and every later
    one, and its fences (0x60000-0x80000) once the course was seen in the
    frame, are not drawn; at the first, BotE's chosen instances are walked
    in BotE's memories under PE's camera times their matrices (their
    siblings not followed; models' textures on sheet pages 2-3; smoothing
    keys marked apart). **Choice**: the 12 recorded camera positions
    nearest PE's camera (`M3_PRINT_DOME`, debug: camera, nearest samples),
    the union of what BotE drew there. The rolling start and held gas
    drive both games along the same path (distances 0.0 at the start).
    `M3_DOME_ALL` (debug): every instance.
  - Seen: PE's BEGINNER race at 3600-6600 (two laps) with the roof,
    waterfalls, rock arch, PALM ROCK VALLEY, BotE's hoardings, PE's cars,
    HUD and timing. (Moving things standing where recorded and thin blue
    strips beside the road: fixed, below.)
  - MAME's BotE BEGINNER race (2026-12-02, `ref/mame-snap/bote/`, inputs
    as ours with start pressed repeatedly; MAME's EEPROM = our
    `ref/nv-ours/daytona2-single.bin`): no blue strips; in their place a
    **turquoise water surface** beside the road below the waterfalls. So
    our blue was the water missing.
  - **Found (2026-12-02)**: the blue was the background showing through
    (`M3_PICK=X,Y`, debug, with `--from-3d`: every triangle over that
    point of the 496x384 screen, nearest first: none there). The walker
    counted a node's **sibling** (word 8) as one level deeper, and stopped
    at depth 48: BotE's course has sibling chains longer than that
    (sections from 0xC8A6E, 0xC92E8, 0xCBA48 cut in one race frame), and
    the stream's surface was among them. Siblings now keep their node's
    depth (MAME has no limit; ours: nesting 48 and 400000 nodes a frame,
    against a chain that loops). The dome pack is recorded through the
    same walk: its version is 3, older packs are made again. Checked: our
    BotE frame 4800 and PE's BEGINNER in the dome (3000-6000): no strips,
    the water drawn; PE outdoors unchanged.
- **Moving things** (2026-12-02; `DomePack::find_moving`, `choose`): of
  the pack's 24104 instances (4410 samples, three laps), 1132 nodes have
  one instance each (still); 64 nodes have exactly 24 (rings of copies
  round one point, the roof's: still, each drawn for hundreds of frames);
  **one spinning thing** (node 0xbe8da, fixed place, 446 rotations, the
  same matrix again every **120 frames**); and **60 bird nodes**
  (0xbe6aa-0xbe8c6, ~21000 instances, each drawn in one frame only; the
  nodes 0x0a apart look like wing-flap frames). Birds come and go with
  BotE's time, not its place: drawn at samples 0-344, 802-1567 (~17 a
  frame), 2389-3156 (~8), 3216-3660 (~2), so not the same on each lap.
  Under the nearest-12 union they stood as frozen trails. Now a node with
  more than 20 instances drawn on average under 12 frames each is moving
  (worked out on load: the pack's format is unchanged); moving instances
  leave the union and are drawn from **one sample, a playhead** that steps
  one recorded frame per frame while that sample's camera is within 120
  units of PE's, else goes to the nearest sample with at least 300 after
  it (the finish line is near the start: the recording's end is no place
  to start). `M3_PRINT_DOME` prints the playhead. Seen, PE's BEGINNER in
  the dome to 6500: in the race the playhead jumped 3 times (once at a
  crash); at 4250-4290 a few birds fly across the waterfalls frame to
  frame. Not like BotE: how many birds, and when, follow BotE's recorded
  run, and a stopped car sees them start again every ~100 frames.
- **In the window** (`src/main.cpp`): when `<data>/../daytona2/vrom.bin`
  exists, a thread loads `cache/daytona2/dome.bin`, or makes it first
  (`make_dome_pack`, ~50 s here, while the menu runs); the game thread
  sets the scene's `RaceExtras::pack` (`Scene::dome` before core split
  step 3c) when the pack is ready and Settings `beginner = 1`
  (Game options > Beginner course: Outdoor / The dome); the picture thread
  hands the pack's sheets to the renderer once. Quitting while it is made
  leaves the thread to die with the program (a `.tmp` file at most).
  Checked: 960x540 widescreen, frame 4000 of a race: the dome across the
  whole width.
- **VIEW on the course select** (2026-12-02; `DomeChoice` in `dome.h`):
  - PE's course select (coin 1300, start 1400): the steering wheel's
    position picks the course directly (absolute: analog 0 at 0x80 / 0xa0 /
    0xc0 / 0xff = BEGINNER / MEDIUM / EXPERT / MIX); the choice is made by
    the gas or when the countdown runs out (frame 1924 with no input).
  - **The course byte, 0x105fc5** (RAM dumps with the four wheel
    positions, the only byte with 1/2/3/0 for BEGINNER/MEDIUM/EXPERT/MIX;
    0x500340 holds the same): written every frame of the select by the
    routine near 0xadeb0, and once more by the decision routine at 0xaded0
    (called through a pointer), which also writes 0x0a to 0x105008.
  - **The game mode, 0x105005, and its step, 0x105006** (`M3_RAM_WATCH`
    on writes over a whole game): 0x0c at the coin's start, 0x0d the
    selects (step 0x0a course select from frame 1324, 0x0b chosen, 0x0c
    car select, 0x0d-0x0e by frame 2903: later selects, not checked), 0x0e-0x11 the race (0x0f from
    3060), 0x16-0x19 after it, then 0x02-0x07 attract again. 0x10500c-f
    counts the select's time down (1 on the last frame).
  - **The corners round the chosen course** are 3D, not tiles: VROM
    model **0x72e40b** (culling node 0x7a202, its own viewport), polygons
    with their own colour (0xff0001, untextured), framing the chosen card
    (they missed it until the frustum was read right, TECHNICAL 5).
  - Ours: each frame after the board's, if mode 0x0d step 0x0a, VIEW (in2
    bits 0x0f, any of the four) held and course 1, the game is flipped
    (the last frame of the select decides) and the scene draws model
    0x72e40b blue (0x0000ff); mode below 0x0c (attract) clears the flip.
    The race is in the dome when the Beginner course setting differs from
    the flip. Checked headless: outdoor default + VIEW 1600-1930 = blue
    corners and the dome; no VIEW = red corners, outdoor; dome default +
    VIEW = blue corners, outdoor. Not checked: a whole game round to the
    attract; the window with a real key / pad held.
- **The pack made general** (2026-12-03, TECHNICAL 15): `make_scenery_pack`
  takes a `ScenerySource` (BotE's dome is one, a Scud course another); the
  file holds the board's step (version 4).
- **What a real graft needs** (next): the section lists are chosen by
  each program for its own camera, so PE's camera needs BotE's sections
  chosen some other way: every section BotE uses over a lap, with our own
  culling (frustum, distance), is the simplest. Also BotE's culling RAM,
  texture sheets and VROM as they are once BEGINNER is loaded, made on
  the player's machine by running BotE to its race (no BotE program
  running beside PE).

- **VIEW at the select from the keyboard, in the window** (2026-12-04):
  F7 (View 3) held through PE's course select (`M3_UI_SCRIPT` with a held
  key, see below) and the BEGINNER race at frame 3700 is under the dome;
  the same keys without F7, the outdoor speedway. For this, `M3_UI_SCRIPT`
  takes `T-U:KEY` (held from T to U seconds) and the keys it holds now
  reach the game's controls too (`Controls::script_keys`, OR'd into the
  keyboard state they read; pushed events alone never changed it). With
  `--press` the cabinet's inputs come from the press script only, so a
  keyboard test leaves `--press` out and times its keys at the arcade's
  pace (no `--unthrottled`): coin `22.6:5`, start `24.4:1`, `26.1-27.1:1`,
  `38.3-39.3:1`, gas `50.4-66:Up`.

### A pack made twice (2026-12-17)

- **Seen** (writing the guide's 10a): two dome packs made one after the
  other differed (24104 instances, then 24099; first different byte
  4715661, in polygon RAM). The game run itself repeated: the cameras,
  the per-sample bits and the lighting were equal byte for byte; the
  culling RAM and the sheets too. What differed: the instances' order and
  matrices of the **birds** (nodes 0xBE7EA.. in the 0xBE6AA-0xBE8C6 run,
  12 "Moving things") and 293 words of polygon RAM (0x1FD1B-0x205A9: the
  rival cars).
- **Cause**: `make_scenery_pack` and `record_special` (`src/games/daytona/dome.cpp`)
  powered their board on with the RTC reading the host's clock
  (`Rtc72421::fixed` = 0, `core/src/core/board/devices.h`); `cab603_headless` and
  the logo maker fix it at 2000-01-01 (946684800). BotE's birds and its
  rivals follow the clock (found by fixing it: the differences went).
- **Fix**: both set `rtc.fixed = PACK_CLOCK` (946684800) before power-on.
  Checked: the dome made twice and Super Beginner's pack (course 4, with
  its special cars' runs) made twice, byte for byte the same (`cmp`);
  the dome's race at 3000 and the VIEW run look as before (24102
  instances now). Packs made before stay valid (no version change): they
  are one of the runs the host's clock could give.

## 13. Linked play (stage 10; `core/src/core/board/comm.*`, `src/net/link.*`)

- **The simulated board** (`CommBoard::end_frame`, once per video frame at
  the end of `Model3::run_frame`), from section 2d: it answers the mailbox
  (cmd 3 = bank), and after init (cmd 7) ticks reg 0x88's low byte. When
  every cabinet has sent init, all report phase 1 in the same frame (reg
  0x8A = 0x2000 | count << 5 | own). Linked, each frame: our block (0x100)
  goes out, the ring order of blocks is written from 0x450 (own last), and
  comm RAM +4 ticks. Link lost: reg 0x8A = 0x4000 (phase 2), the game's
  error and restart. With `link` off (SINGLE) nothing of this runs but the
  mailbox's answer (since stage 11: Scud Plus as MASTER waits on it,
  section 14): the check-exact runs are unchanged (`jit_exact.sh 3000` EXACT).
- **The network** (`net::NetLink`, ours, POSIX sockets): a star over TCP
  (TCP_NODELAY), default port 9178. Joiners connect and say hello (protocol
  version, set name; another version or game is turned away). The host
  starts the link: each joiner gets its cabinet number (2..8), the count and
  the host's settings record (58 bytes; `d2ee::record`). Then, **lock-step
  from power on**: every frame each joiner sends (frame, state, block), the
  host gathers them and sends (frame, all states, all blocks). A frame
  waits at most 5 s for the others (`timeout_ms`), then the link is lost.
  ~0.9 KB up and 1.7 KB down per cabinet per frame at 57.5 Hz with two.
- **EEPROM per session**: host LINK ID MASTER, CAR NUMBER 1; joiners the
  host's record, then LINK ID SLAVE and CAR NUMBER = their cabinet number
  (`d2ee::set_link_id`, `set_car_number`; CRC made again).
- **Finding the host**: it broadcasts a UDP beacon once a second (port + 1:
  "D2LK", version, port, cabinets joined, set) to the LAN and to loopback;
  `auto` joins the first heard.
- **Headless**: `--link host [--link-count N]` waits for N cabinets (2 by
  default) then powers on; `--link ADDRESS|auto` joins. Checked
  (2026-12-03): two processes on this laptop, the same scripted inputs,
  both through course / car / AT/MT select ("all decided") into one
  BEGINNER race, POSITION /02, each car on the other's screen; 113% of real
  time each. `auto` found the host by its beacon. A joiner quitting at
  frame 600: the host loses the link at once (no hang), and the game's
  restart then stops at the system screen (our board's old soft-restart
  fault, section 2b, not the link's).
- **The window** (`net::Lobby`, `src/net/lobby.*`; `main.cpp`; the
  front end's LINK and LOBBY screens): Main menu > Link play lists the races
  heard (beacons from the last 3 s, one row per host by its id: a host on
  the same PC is heard by LAN address and by loopback; the LAN one is kept),
  Host a race, and an address to type (`name:port` allowed; kept in
  `settings.ini` as `link_address`, the port as `link_port`). Joining runs
  on a thread with a 3 s connection wait, so the menus never stop. The host
  drops joiners that leave before the start (`NetLink::prune`: a joiner
  sends nothing before it, so a readable socket is a closed one). START
  (host) or the host's start arriving (joiner) fades out, then the game
  thread, at the board's restart: saves the player's NVRAM, writes the
  link's EEPROM (as headless), the host sends the start, `comm.link` on,
  power on. Linked, the pause menu keeps the board running (neutral
  inputs, no sound) so the others never wait; Main menu or a lost link
  (the game thread sees `comm.link_lost`) restarts the board unlinked with
  the player's own NVRAM loaded again (the linked session's EEPROM and
  backup RAM are never saved; records set in a linked race are not kept),
  and a lost link shows the Link play screen with a notice. Protocol
  version 2 (the beacon carries a random host id); 4 since 2026-12-14
  (Cab603's version checked, below).
- Checked (2026-12-03), two windows on this laptop (`--press-menu` for the
  game's inputs, `M3_UI_SCRIPT` for the menus): the joiner found the host
  by its beacon, the host started, both raced BEGINNER (cars 1 and 2,
  POSITION /02); the host paused 8 s (longer than the 5 s timeout) with no
  link lost; the joiner leaving by Main menu sent the host to Link play
  with "The link was lost"; both EEPROMs came back byte for byte SINGLE.
  Two windows on this laptop run ~40 frames/s each (CPU and GPU shared; two
  headless runs: 113%), so a race there is slow; two PCs not yet tried.
- **Three cabinets** (2026-12-04, headless, this laptop): `--link host
  --link-count 3` and two `--link auto`, each from its own SINGLE save,
  the same presses (`1300:coin,1400:start,1500-1560:start,2200-2260:start,
  2900-4300:gas`): both joiners found the host by its beacon (cabinets 3
  and 2 by joining order), all three powered on together and at frame 4200
  raced one BEGINNER race, POSITION /03 on each, LAP 1/8 at 5.05-5.09 s;
  91-92% of real time each (three boards on two cores).
- **Battle on the Edge linked** (2026-12-04, headless): two cabinets with
  `--data data/daytona2` from `ref/nv-ours/daytona2-single.bin`, the same
  presses: car select together, one BEGINNER race, POSITION /02 on each.
  (The window offers only PE and Scud as games; BotE is the dome's source.)
- **Scud Race Plus linked** (2026-12-04). Two headless Scud cabinets
  stopped at NETWORK CHECKING (master and slave). `M3_LINK_SIM=1
  M3_EEPROM_POKE=18=1 M3_LOG_COMM=1` on a lone Scud MASTER: the same
  mailbox, self-test and init (cmd 7) as PE (TECHNICAL 2d), the phase read
  from reg 0x8A at boot, reg 0x88's ticking low byte polled for ~285
  frames (NETWORK CHECKING), then each frame its own block written at
  comm RAM 0x100 and the others read from **0x500**: Scud's block is
  **0x400 bytes** (its parameters in the 68000's RAM: +0x400 role, +0x402
  0x4000, +0x404 0x0400; PE 0x3EF0, 0x0350). The ring is otherwise PE's.
  `CommBoard::block_size()` now takes +0x404 (0x40..0x400, else 0x350);
  `LinkPort::BLOCK` (the network's block) is 0x400; protocol version 3
  (a version 2 PC is turned away). Checked: two Scud cabinets headless
  (both through course select, mission, ROLLING START, POSITION 01/02 and
  02/02 swapping); two windows (Link play now shown for Scud: host, join by
  beacon, start; a rolling start together, each car on the other's
  screen); PE's two headless cabinets as before (/02 each). The comm log's
  RAM-access list now skips Scud's comm RAM test (pc 0xC130-0xC15F) and
  holds 4000 entries.
- **An address typed** (2026-12-04, two windows): `M3_UI_SCRIPT` now
  types text (`T:=TEXT`, a text-input event); the joiner went to Host's
  address, typed 127.0.0.1, Enter, Join this address: joined, and both
  linked to the car select (cars 1 and 2).
- Checked again (2026-12-17, the guide's 11a, this laptop): two headless
  PE cabinets over loopback (`--link host` / `auto`) to one rolling start,
  POSITION 2/02 and 1/02, 403% of real time each; the window joined a
  headless host from Link play by its beacon (LINK ID SLAVE, CAR NUMBER
  2); a host claiming another version (`M3_LINK_VERSION`) listed as a
  note, "needs the same version". A headless host reports a lost link
  only with `M3_LOG_COMM=1` ("comm link lost at frame N"); its game's
  restart then stops at the system screen (section 2b), as before.
- Not checked yet: 4+ cabinets, two PCs on a real LAN, Windows (Winsock,
  stage 12).


### The same Cab603 on every PC: protocol 4 (2026-12-14; `src/net/link.*`, `src/version.h`)

- **The version**: `cab603_version()` (`src/version.h`), written into
  `build/version.cpp` by `core/tools/version.cmake` on every build (rewritten only
  when it changes, so nothing else rebuilds): CMake's `-DCAB603_VERSION=`, else
  the environment's `CAB603_VERSION` (CI: the tag; `release.yml` sets it for
  all three jobs; `build_android.sh` takes the app's `CAB603_VERSION_NAME`),
  else `git describe --tags --always --dirty` (`0.1.2-43-gb020d40-dirty`),
  else `dev`; a leading `v` dropped, at most 32 characters. Shown on the title
  screen and Link play ("This PC: Cab603 ..."); `--version` on both programs.
- **Exact equality** (the maintainer, 2026-12-14): each cabinet runs its own
  copy of the game and only the comm board's blocks cross, so any change in
  our board, patches or code between releases could change what a cabinet
  sends. Two builds of one commit match; a `-dirty` build only the same
  string. `M3_LINK_VERSION=X` (read once) makes a build claim X, for tests.
- **Hello** (joiner): MAGIC, protocol (2) = 4, set[16], version length (1),
  version. **Answer**: MAGIC, ok (1), reason (1: `net::Refused`, 2 version,
  3 game, 4 full), the host's version (length, text). Joiner's messages:
  "the host runs Cab603 X, you have Y: both need the same version", "the host
  plays another game", "the race is full". The host prints who it turned
  away (stderr; the window's lobby too).
- **Old peers fail cleanly.** A protocol 3 host reads 22 bytes, sees 4,
  answers MAGIC + 0 and closes: our joiner gets nothing after those 5 bytes
  and says "the host runs an older Cab603". Our host reads 6 bytes first;
  another protocol gets the rest of protocol 3's hello read and the old
  5-byte refusal, which a protocol 3 joiner shows as its own "another
  version or game".
- **Beacon**: protocol 3's 29 bytes (protocol field 4), then the version
  (length, text). Protocol 3 builds take only 29-byte beacons of protocol 3,
  so they never list us; we list theirs and others' (`Found::why_not`): the
  Link play list shows them as a note, not a button: "192.168.1.42 · 0.1.4
  · needs the same version" (protocol 3: "an older Cab603"). Headless
  `--link auto` still joins the first heard and is then refused, with the
  reason.
- **What else must match: nothing more** (checked in `main.cpp`): the Scud
  graft (Scud's courses, mirrored races, the specials, rolling starts, Scud
  laps) is off while linked (`scud_hook.ask` needs `link_phase == 0`); the
  dome only chooses what is drawn (`dome_choice`, the renderer); the game's
  own options are the host's settings record, sent at the start.

## 14. Scud Race Plus (stage 11; `scudplus`, Step 1.5)

- **What MAME gives it** (`model3.cpp`: `scud` machine, `init_scudplus`):
  `model3_15` = 100 MHz 603e, the base devices, the 53C810 (SCSI chip used
  only as the Real3D's DMA engine), the comm board `m3comm`; the bridge is an
  **MPC105** at `0xF0800CF8` (address) / `0xF0C00CF8` (data), registers at
  `0xF8FFF000`; the 53C810 at **`0xC1000000`** (the original `scud` at
  `0xF9000000`); no 315-5881; the music board is the **DSBZ80** (a Z80 and
  an MPEG decoder, fed by the sound UART's TXD line). Devices at
  `0xF0xxxxxx` are mirrored at `0xFExxxxxx` (`mirror(0x0e000000)`): the
  program reads the I/O board at `0xFE040000`.
- **Two board fixes made it run** (2026-12-03):
  1. The boot ROM's first act (at `0xFFF0013C`) is a PCI config read of the
     host bridge; it wants vendor 0x1057 / device 0x0001 and otherwise
     loops at `0xFFF0015C` forever. Our board reset the bridge as an MPC106
     (device 2) on every step; now Step 1.x gets MPC105 values (MAME's
     `mpc105_init`), Step 2.x the MPC106 ones as before.
  2. `Config::scsi_base`: `0xC1000000` for Step 1.5 sets other than the
     original Scud, else `0xF9000000`. Since core split step 7 (TECHNICAL 18)
     it is data: `romsets.json`'s `"scsi"`, the address the set's MAME init
     function (`init_scudplus` etc.) installs `scsi_r` at.
- **The comm board must answer without a link**: a new EEPROM is LINK ID
  MASTER (as Daytona 2); the program then sends mailbox commands (reg 0x88,
  bit 15 set) and spins at `0xC0B4` until bit 15 clears. Our simulated board
  answered only with a link set up, so the game froze (no TEST either).
  Now it always answers (the link state itself still needs a link). MAME
  runs the board's real 68000 and shows NETWORK CHECKING blinking; ours shows
  CANCELLED between the settings screens (its replies differ; fine for
  SINGLE, to be looked at for linked play). Daytona 2's SINGLE runs are
  unchanged (RAM at frame 3000 same as before but for the two clock bytes
  that differ between any two runs).
- **SINGLE EEPROM**: made by our own board through the TEST menu (frames
  from power on): TEST 1200 opens the menu (earlier presses are ignored
  while the settings screen cycles), 8 x SERVICE to GAME ASSIGNMENTS, TEST,
  SERVICE (LINK ID), TEST x2 (MASTER > SLAVE > SINGLE), SERVICE x9 to EXIT,
  TEST, SERVICE x4 to EXIT, TEST. Kept as `ref/nv-ours/scudplus-single.bin`
  (COUNTRY still JAPAN: Japanese menus and the export warning).
- **Checked** (headless `--gpu` and the window at 960x540): power on,
  attract (title, rankings, VIEW CHANGE card), a coin, course select (the
  timer picks BEGINNER), car, mission (BEGINNER / AUTOMATIC), rolling start
  and a race: 3D, textures, cars, HUD, map all as expected by eye. Speed
  headless with the recompiler ~430-800% of real time; the window,
  unthrottled, 222% on this laptop.
- **The DSBZ80 music board** (`core/src/core/sound/dsbz80.*`, 2026-12-03; MAME
  `sega/dsbz80.cpp`): a Z80 (4 MHz, MAME's guess; core superzazu/z80, MIT,
  fetched at build time) running the first 32 KB of `dsb_prog.bin` at
  0x0000, RAM at 0x8000-0xFFFF. It hears the same serial bytes as the sound
  board (the main board's UART); the i8251 is ports 0xF0 (data) / 0xF1
  (status), its RxRDY the Z80's interrupt (the program is in IM 1: RST 38h
  reads 0xF0 then 0xF1). The MPEG player is ports 0xE0 (0 stop, 1 play once,
  2 play and loop), 0xE2-0xE4 start and 0xE5-0xE7 end (bytes, high first;
  the low byte completes the address; written while playing they are the
  loop's, used when the stream ends; reading 0xE2-0xE4 gives the playing
  position), 0xE8 volume (`~v & 0x7F` of 128; the program fades with it),
  0xE9 stereo / left / right. Decoded streams are resampled to 44.1 kHz and
  added to the sound board's output (the Music volume setting).
  **Checked against MAME** (`core/tools/mame/dsbz80_ports.lua`, the same presses,
  110 s): the same port writes at the same times (1.335 s reset; course
  select at 26.2 s plays and loops 0x463745-0x49D404, its loop re-latched
  every 14.76 s in both; the race tune 0x1D4B42-0x2AE881 at 74.3 s in MAME,
  73.3 s ours, the presses landing differently). The game's serial bytes:
  `AF 6F nn` and `A0..A4 xx yy` pairs (A0 70 vv / A4 70 vv every frame in a
  race look like the engine pitch for the sound board; not studied). The
  attract sends no music (in MAME either). Listened to: not yet by ear;
  levels by numbers (music ~1300-1900 rms, peak 12.7k in a race).
- **Scud's music list** (2026-12-03): `AF 6F nn` starts music nn (seen in
  the game's own bytes: 06 at the course select, 03 for the race). The
  board alone (`--dsb-track nn` with `--data data/scudplus`, every nn 0-255
  tried) plays **music 1-9**, nothing for 0 or 0x0A-0xFF; all nine loop
  for good (400 s each). Streams: 1 000000-01CAFE, 2 0E7E41-103980,
  3 1D4B42-2AE881, 4 2AFA83-2B4942, 5 37A4C4-37FC83, 6 463745-49D404,
  7 4F5FC7-587AC6, 8 58EFC8-5C6AC7, 9 5C6F49-6B3348 (the last end; the
  loop parts of 4 and 5 are short, their intros longer). Known places:
  6 the course and car selects; the races (2026-12-03, each course chosen
  as below, `M3_LOG_DSB=1`): **1 MEDIUM, 2 BEGINNER NIGHT, 3 BEGINNER DAY,
  4 SUPER BEGINNER, 5 EXPERT**; `AF 6F 00` at 13.8 s (after the warning).
  7, 8 and 9 not placed yet (results, name entry, ending?). The menu's
  Menu music row names 1-6 so.
- **The menu's music for Scud** (`src/main.cpp`): a second DSBZ80 of the
  menu's own (`DsbZ80::play_track` / `next_track` / `track_over`, as the
  DSB2's jukebox, the bytes sent at 1.5 s after its reset) plays
  `scud_menu_music` (settings.ini, 0 none, 1-9, default 1) while Scud is
  the game; Daytona's `menu_music` stays for Daytona. The Menu music row
  edits the current game's. Checked in the window (`M3_LOG_DSB=1`): the
  menu board hears `AF 6F 06` and plays at 1.98 s.
- **Scud's course select follows the wheel's position** (2026-12-03,
  headless, `--dump-ram`; corrects an earlier note that steering did
  nothing: those runs let the wheel return to centre before the
  accelerator, and centre is BEGINNER DAY). The highlighted course is the
  wheel's absolute position, not steps: channel 0 (held 100 frames)
  0x00-0x40 SUPER BEGINNER, 0x50-0xA0 BEGINNER DAY, 0xA8-0xB0 BEGINNER
  NIGHT, 0xC0 MEDIUM, 0xD0-0xFF EXPERT (thresholds between not narrowed).
  The accelerator decides the course under the wheel at that moment; START
  does not. The course index is in work RAM 0x10FAA4 (copies 0x1804DB,
  0x1804DC): 0 BEGINNER DAY, 1 MEDIUM, 2 BEGINNER NIGHT, 3 EXPERT,
  4 SUPER BEGINNER. Laps (Japan default): SB 6, BD 4, BN 4, MEDIUM 3,
  EXPERT 3. All five checked racing with `--gpu`. Scripted: hold
  `a0=HEX` through the gas press (`1500-1720:a0=C0,1700-1710:gas`).
  In the window: a pad's stick or a wheel works as on the cabinet; the
  keyboard's eased steering reaches EXPERT (Right held) and SUPER BEGINNER
  (Left) easily, the middle courses only by holding a part turn. Not
  checked against MAME; not tried in the window.
- **Its EEPROM** (2026-12-03; its own TEST menu, GAME ASSIGNMENTS = 8
  SERVICE from the top, one change at a time, the saved EEPROM compared):
  Daytona 2's framing (M3SEGA, the same CRC-16 over bytes 12-69, the record
  twice); **COUNTRY at record +12 as in Daytona 2, but 0 JAPAN, 1 USA,
  2 EXPORT**. Record +1 went 2 -> 3 with the save (a count of writes?).
  Its GAME ASSIGNMENTS: LINK ID, CAR NUMBER, CABINET TYPE, COUNTRY,
  DIFFICULTY, ADVERTISE SOUND, GAME MODE, (outside Japan a laps block:
  SUPER BEGINNER 6, BEGINNER DAY 4, BEGINNER NIGHT 4, MEDIUM 3, EXPERT 3),
  MOTOR POWER, MULTI DISPLAY, EXIT; the cursor enters at EXIT; from
  COUNTRY to EXIT 6 SERVICE in Japan, 11 elsewhere. **USA boots as "SEGA
  SUPER GT"** (its American name) with a "produced under the supervision of
  BPR organisation" screen; the attract and menus in English.
- **Its operator settings mapped** (2026-12-03, the same way: our headless
  board through the TEST menu, `--press` TEST/SERVICE every 30 frames, one
  change a run, the saved EEPROMs compared; values read off the screens).
  Record offsets (from byte 12), mostly Daytona 2's: +11 COIN/CREDIT
  SETTING # (1..27; **#27 FREE PLAY**, both chutes; no coin-changed mark at
  +4 as Daytona's), +12 COUNTRY (0 JAPAN, 1 USA, 2 EXPORT), +19 CAR NUMBER
  minus 1, +20 CABINET TYPE (1 TWIN, 0 the other), +21 DIFFICULTY
  (0 EASY, 1 NORMAL, 2 HARD, 3 HARDEST), +22 ADVERTISE SOUND (1 ON),
  +23 GAME MODE (0 NORMAL (SPRINT), 1 GRAND PRIX, 2 ENDURANCE), +26 MOTOR
  POWER (0..5 = 50..100%, 3 = 80% default), +27 MULTI DISPLAY (0 OFF),
  **+28..+32 laps in the game's course-index order** (0x10FAA4: BEGINNER
  DAY, MEDIUM, BEGINNER NIGHT, EXPERT, SUPER BEGINNER), each from its
  default (4, 3, 4, 3, 6) up to 9, then back to the default. Record +1
  counts the saves. The laps block shows only outside Japan and only in
  NORMAL mode, and **Japan ignores it** (SB laps 7 stored: a Japan race
  shows LAP 1/6, a USA race 1/7). Free play checked: no coin, START goes
  to the course select; the attract shows FREE PLAY. `m3::ScudSettings`,
  `scud_get_settings` / `scud_set_settings` (`d2_eeprom.h`).
- **In the window** (2026-12-03, `main.cpp`): the main menu's **Game** row
  (with two or more sets made: `dayto2pe`, `scudplus`; `game` in
  settings.ini) asks the game thread to load the other set on the same
  `Model3` at its restart: `Model3::load` clears the page map (nothing of
  the last set's map stays) and the other music board's program
  (`Dsb2/DsbZ80::unload`), the recompiler is made again (its cache is per
  set), the NVRAM is the set's own (`<save>/<set>/`). ~0.5 s. Daytona-only
  parts are kept to Daytona sets: the operator settings (`d2_set_settings`
  would write Daytona's offsets into Scud's EEPROM), the dome chooser (it
  reads Daytona's RAM), the HUD spread (`RenderSettings::game_layout`),
  Link play (hidden for Scud until 2026-12-04, section 13), the logo making (Daytona's title frame).
  The menu's music stays Daytona 2's tunes. Checked in the window: switch
  both ways, play each, Region USA in Scud's EEPROM (CRC accepted by the
  game); Daytona's headless race unchanged.
- **Scud's Game options** (2026-12-03): game mode, the five courses' laps
  (their hint: USA / Export only), difficulty, free play, Region, attract
  sound; `scud_*` lines in settings.ini (`scud_known` once any is there:
  then they go into the EEPROM at power on, else the EEPROM's come into
  the menu). Daytona's rows (GAME_MODE, DIFFICULTY, FREE_PLAY,
  ATTRACT_SOUND) edit `settings.scud` while Scud is the game; the laps rows
  are `SCUD_LAPS` with the course index as the item's action. Checked in
  the window: changed rows reach settings.ini, and the EEPROM both at the
  next start and through the restart behind the menu (on leaving the
  page); Daytona's page still edits Daytona's.
- **Scud's logo** (2026-12-03, `ui::make_tile_logo`, `logo.cpp`; cut
  again 2026-12-08): the attract shows the title at ~4200-4400 after
  power on (SINGLE EEPROM, Japan); taken at **frame 4300**. It is tile
  layers only, no 3D: layer 0 INSERT COIN / credits / SEGA, **layer 1
  "plus" alone**, **layer 2 the tyre, the checks, an orange band with
  white edges across the screen (rows 110-215 of 384) and the "SCUD RACE"
  letters**, all in the same tiles (palette banks go per tile, and the
  letters' tiles use many banks shared with the tyre's: checked by
  printing each cell's bank, and with `M3_PAL_INDEX=1`). Colour alone
  fails: the letters' red/orange stripe has the band's very colours, and
  their blue top the tyre's blue glints (the first cut, by "colours not
  seen outside the band's rows", lost those parts of the letters: the
  user saw letters cut, 2026-12-08). **What works (version 2)**: each
  letter is ringed by a **pure white line (`FFFFFF`, ~1 px)**, then a
  black line on its shadow side. (1) The screen filled from its four
  edges, 4-connected, through every colour but pure white: the tyre, the
  checks, the band and the hub between letters are reached. (2) What is
  not reached and not white, in 4-connected pieces: a letter's fill when
  the piece is >= 40 pixels, lies within 40 rows of the band, and has
  >= 30% strongly coloured pixels (max-min channel > 90): the letters
  measure 0.66-0.97 (each letter is two pieces, a whitish stripe across
  at row ~159 splits them), the hub seen through the D's hole and a glint
  0.00. (3) Grown 8-connected through the white line (up to 3 pixels),
  then into dark (max < 48) up to 8 (black line, shadow). (4) The art's
  black line fades into the tyre on the side towards the light (single
  dark pixels in steps): every pixel next to the kept white line that is
  not kept is drawn black, a solid line all round. (5) Layer 1's "plus"
  over it; scaled 3x (bilinear, premultiplied) over black and white into
  `make_logo` (alpha, the outer white outline as Daytona's). 1335x498,
  0.3 s. Fails (name in type) unless the band and 5000-60000 fill pixels
  are found. **Made again when made the old way**: `ui::logo_version(set)`
  (Scud 2, Daytona 1) against `data/<set>/logo.version` (written by the
  window beside logo.png; none = 1); `Preparer::logo_missing` asks
  `logo_current`, so the next start remakes an old Scud logo on the
  Preparing screen and the window swaps it in when done. In the window
  the logo maker runs its own board (CPU only) to frame 4300. USA's
  title ("Sega Super GT") not tried: the logo is made from whatever
  Region the EEPROM has, Japan's in tests.
- **Widescreen** (2026-12-03, TECHNICAL 11: photographs, Scud Race's race
  HUD): the course photo's sides mirrored; the race HUD spread. Checked
  headless at 16:9 and 21:9 (attract, selects, rolling start, race); not
  in the window.
- **Compared with MAME** (2026-12-03; SINGLE EEPROM in both, the same
  presses: coin 1300, start 1400, accelerator held 4300-9000; shots every
  300 frames to 9000; ours `--gpu 496x384`). In MAME Scud's accelerator is
  **`AN1:P1 Pedal 1`** (no custom name; `Accelerator Pedal` silently does
  nothing and MAME's race sits at 0 km/h with ACCEL ON!). **The two runs
  agree frame for frame through the race**: course / car / mission
  selects with the same countdowns, the same course (BEGINNER DAY, the
  timer's pick), rolling start, the same race timer, speeds and places at
  every shot (e.g. 50"79 at 101 km/h, 39th), RESULT 39th and GAME OVER on
  the same shots, then the attract again. Differences (ours / MAME):
  1. **The AM2 badge** ("AM R&D DEPT.#2", attract, top right) shows in
     ours, not in MAME. It is tile layer 1 alone; lines 0-~60 have stencil
     `ffc0` (high half), so layer 1 gets 6 columns: by our bit order (bit
     15 leftmost, TECHNICAL 5) x 320-511, exactly the badge; by MAME's
     x 0-191, where layer 1 is empty. Ours is right: further evidence for
     our stencil bit order.
  2. **MAME's whole 3D is ~1.25x larger than ours** (first noted as only
     the car and the map, ~150 px against ~190 wide at 496x384; settled
     2026-12-03). Ours scaled 1.25 about the centre matches MAME's car
     *and* its arches and pillars (a side-by-side of frame 7500 / MAME
     shot 24); the scenery had only looked the same. Cause: the frustum
     formula (TECHNICAL 5, `Walker::viewport`). Scud's world viewports
     have clip planes at 50 degrees (tangent 1.19); MAME's tan(a/2)
     equivalent, 2 tan 25 = 0.93, magnifies 1.28x. Its course map viewport
     (160x160 at 336,192, tangent 1 = 45 degrees; MAME's 0.83, 1.2x)
     shows which is right: in MAME the map runs off both sides of its
     viewport, in ours it fits, centred, with a margin. Ours kept, as for
     Daytona 2's course select corners (TECHNICAL 5c). The scene walk,
     matrices, translation order and 13.11 positions are MAME's, checked
     line by line; the 0x80 rotation reset makes no difference here.
  3. The aquarium tunnel's glass: see-through with the water behind in
     ours, flat opaque blue in MAME. The car's roof and rear window:
     plain in ours, a checked/reflective texture in MAME. Ours draws a sun
     glare on the road that MAME does not. The attract's lighting a little
     brighter in ours. (MAME's NOT WORKING 3D; not looked into.)
  4. The car select's 3D preview: ours the highlighted yellow 911, MAME a
     blue car.
  MAME's snapshots are numbered by shot (f0000 = the first), not by frame.
- Not done: the SCSP effects not yet listened to;
  linked play.

## 15. Scud courses in Daytona 2: the study (stage 11 B)

Goal (PROGRESS): could a Scud course be raced in Daytona 2's program? First
where Daytona 2 keeps a course's road, AI lines and laps. Found 2026-12-03
on our board (PE, BEGINNER race from the usual scripted inputs; RAM dumps at
3600 / 3610 / 4200, `M3_RAM_WATCH` on what changed, `core/tools/dev/fn.py`).

### The cars

- **The cars**: 40 blocks of 0x1000 bytes from **0x501080** (player 1
  first; checked 2026-12-04: 40 cars on the road, the rest zero; an earlier
  note of "+0xE0" was wrong). Laps done: halfword +0x98 (0xFFFF in the
  rolling start). Position floats x, y, z at +0x1C / +0x20 / +0x24 (y up;
  BEGINNER's start straight near x -165, the car at 3600 at (16.8, 0,
  -213.8)). +0x112 halfword: the **segment** the car is in (0..190 on
  BEGINNER, wraps at the line); +0x116: offset of its point in AI line 0
  (index * 0x1C); +0x118: that line's base; +0x30: the road cell of that
  point. 0x30AB0 orders the cars by +0x112 (race positions).

### The course directory

- **The course directory: the first 0x100 bytes of the program ROM**
  (fixed CROM 0xFF800000): four entries of 0x40 bytes, 14 pointers and two zero words each (corrected 2026-12-03: not 15)
  (entry 1 at 0x40 = BEGINNER, 2 = MEDIUM, 3 = EXPERT by order; entry 0 not
  identified). Per course a record in ROM (BEGINNER 0xFFEDA18C, records
  0x50 apart from 0xFFEDA13C): five RAM addresses (0xDA3xx, 0xEAxxx: small
  tables in the program's RAM), then pointers to the 14 directory slots (so patching the directory is enough).
  **0x1ACE0-0x1AED0** (course load; at boot and at the race start) copies
  them to work RAM 0x105F80-0x105FE8 (some through one or two more
  pointers). BEGINNER's slots, what each is:
  - e0 0xFF9E2B50 -> 0x105FB4 / 0x105FB0: segment count (191), cell count
    (572), then per cell (segment, flag) halfword pairs: cell -> segment.
  - e1 0xFFCCA550 -> 0x105FAC: **eight AI lines**, eight (pointer, 0xC0)
    pairs; each line 192 points of 0x1C bytes: x, y, z, **the AI's target speed** (units a frame, corrected 2026-12-07: not a heading; TECHNICAL 15 "AI cars at EXPERT's last corner"),
    two words, a signed halfword (differs per line), the cell. Line 0's
    base also at 0x10657C. 0x200AC moves a car to the next point when it
    passes it (angle test, 0xC6F0) and 0x20508 sets its segment from the
    point's cell.

### The road surface

  - **The road surface** (0x34BDC-0x35300, ~900 lookups a frame: wheels of
    every car): e7 0xFF9E5450 -> 0x105F98, a grid header (+4 offset 512.0,
    +0x14 shift 6, +0x18 mask 63, +0x1C shift 4): **64 x 64 cells of 16
    units over x and z, -512..512**; e5 0xFF9E3450 -> 0x105F90, one
    halfword per cell (0x2000 bytes): the cell's list, at header + n * 8;
    a list is a count and 8-byte entries (polygon number, neighbour links
    within the cell). e8 0xFF9EEEB0 -> 0x105F9C: **the road polygons, 0x40
    bytes each** (1611 on BEGINNER): four corners (x, z) pairs, the four
    corners' heights, the centre (x, y, z), a halfword attribute (surface
    kind, read by the lookup's callers) and a halfword.
  - e12 0xFFD8DA70 -> 0x105FE0: **the segment quads**, 0x40 a segment,
    four corners (x, y, z) (**corrected** 2026-12-08: not the starting grid;
    "AI cars smoking on EXPERT").
  - e9 0xFFA08170 -> 0x105FA4: 3x3 identity-like floats: object placements
    (guess); e10 0xFFA1AF80 -> 0x105FA8: a count (0x11B) then 0, 1, 2, ..
    (read by 0x54BCC, 0x21A84, 0xA5D2C); e11 -> 0x105F8C (0x219D8): the
    cars' visibility table, a row per segment, a bit per camera section
    (below, "The AI cars blinking");
    e13 -> 0x105FE4 a list of pointers; e2 / e3 / e4 not identified.
  - The scenery is not in these tables: it is VROM models under culling
    nodes loaded at boot (TECHNICAL 12).

### What this means for a Scud course in Daytona

- **What this means for a Scud course in Daytona** (to be weighed after
  step 2): the road is a plain 2D grid of quads with corner heights, the AI
  lines plain point lists, all reached through one directory entry: a
  course made in this format and pointed to by a directory slot would be
  driven by the program as it is. Unknown yet: e2-e4 / e9 / e13, the
  checkpoints (time extensions), lap counting beyond the segment wrap.

### Scud Race Plus keeps its courses the same way

- **Scud Race Plus keeps its courses the same way** (step 2, 2026-12-03; our
  board, BEGINNER DAY race from `1300:coin,1400:start,1500-1720:a0=80,
  1700-1710:gas,1900-1910:gas,2100-2110:gas,2300-2310:gas,2500-:gas`, RAM
  dumps at 3600 / 3610 / 4200, `M3_RAM_WATCH`, the new `M3_ROM_WATCH`,
  `core/tools/dev/fn.py --set scudplus`):

### The cars

  - **The cars**: blocks of 0x300 bytes, the player's at **0x181200**
    (others 0x181500, 0x181800, ..; +0xC4 / +0xC8 link them). Position
    x, y, z floats at **+0x1C / +0x20 / +0x24** (y up), the same offsets as
    Daytona 2; written by 0x21C98. +0xF8 the segment (0x2A at 3600, 0x62 at
    4200), +0xFC halfwords (segment, segment x 0x1C: the AI point's
    offset); +0xF0 / +0x100 the AI line's base (0xFFC2BBC0); +0x10 a
    pointer into e11 that moves with the car (written by 0x1F9BC).

### The directory: 0xFFA00000

  - **The directory: 0xFFA00000** (the program ROM's data half, not its
    start): five entries of 0x40 bytes, 14 pointers and two zero words,
    in the course index's order (0 BEGINNER DAY, 1 MEDIUM, 2 BEGINNER
    NIGHT, 3 EXPERT, 4 SUPER BEGINNER; entry 0 holds the AI line the
    BEGINNER DAY car follows, entry 4 is a flat 304 x 640 oval). The
    current course's pointers are copied to **work RAM 0x104F00-0x104F64**
    (order: e3's value, e4, a word 0xFF400020, e11, e5, e6, e7, e8, a word
    0xFFD80040, e9, e10, e1, e0 + 8, the segment count, ..; e12 / e13 at
    0x104F60); the code reaches them through r13 (r13 - 0x30F0 = e5).
  - Slots, matched with Daytona 2's: **e0** segment count, cell count,
    (segment, flag) pairs per cell (Daytona's e0); **e1** the AI lines,
    **four** (pointer, count) pairs, points of 0x1C bytes laid out as
    Daytona's (x, y, z, heading, ..) (Daytona: eight lines); **e5** the
    grid, one halfword per cell, **128 x 128** (0x8000 bytes); **e6** one
    byte per quad (values 1, 2, 5, 6, 8, 9, 10; the 1s count equals e0's
    cell count on every course: likely the surface / kind, as the quads'
    own attribute halfword is 0 everywhere); **e7** the cell lists;
    **e8** the road quads, **0x40 bytes laid out as Daytona's** (four
    corners (x, z), four heights, the centre x, y, z); **e10** a count
    then 0, 1, 2, .. (Daytona's e10); e2 (0x800 bytes a course), e3 (one
    word: 0x500 / 0x600 / 0x500 / 0x600 / 0x400), e4, e9 (floats, near 0
    and 1: orientations?), e12 (x, y, z triples), e13 (a pointer list)
    not identified; e11 the cars' visibility table, as Daytona's (below).
  - Sizes, courses 0-4: quads 2825 / 4773 / 3460 / 3209 / 900; segments
    365 / 548 / 329 / 431 / 179; cells 738 / 1007 / 572 / 432 / 180; AI
    points a line 366 / 549 / 330 / 432 / 180. Extents up to x -562..554,
    z -627..707, heights 0..145 (MEDIUM).

### The road lookup

  - **The road lookup**: **0x246D8** (about 300 quad reads a frame): cell
    by **0x23874** = `((int x + 1024) >> 4 & 127) + (((int z + 1024) >> 4
    & 127) << 7)`, a 128 x 128 grid of 16 units over -1024..1024, its
    constants in the code (Daytona 2: 64 x 64 over -512..512, from a grid
    header); the cell's e5 halfword is a word index into e7; a list is a
    count and **4-byte entries** (quad number in the low halfword, flags in
    the high one, used as condition bits: a triangle skips the fourth
    edge) (Daytona 2: 8-byte entries with neighbour links); each quad's
    edges tested by 0x23AE8; where quads overlap (bridges) the one whose
    centre height is nearest the car's y wins. 0x23988.. reads the quads
    too (~100 reads a frame, not studied).

### What it means for step 3

  - **What it means for step 3**: the road quads and the AI points carry
    over as they are; the cell lists need repacking (4 -> 8-byte entries,
    the neighbour links made); the grid is the real difference: Scud's
    courses overrun Daytona 2's -512..512 on MEDIUM and EXPERT (BEGINNER
    DAY's x -431..208, z -548..551 also overruns in z). **Daytona 2's
    lookup 0x34BDC takes the offset (+4), the row shift (+0x14), the mask
    (+0x18) and the cell shift (+0x1C) from the grid header** (checked,
    `fn.py 34bdc`): a 128 x 128 grid is a header of 1024.0 / 7 / 127 / 4
    and a 0x8000-byte e5 for this routine. Its other callers (0x35040,
    0x35EBC) and other readers of the grid not checked for a 64 assumed.

### Step 3: Scud's BEGINNER DAY in Daytona 2's program

- **Step 3: Scud's BEGINNER DAY in Daytona 2's program** (2026-12-03;
  `tools/dev/scud_course.py`, a test ROM under `out/graft/`, never shared;
  since 2026-12-17 `--data` (default `data`) and `--out` are taken from
  where it is run, so the guide's `try` folder works; byte-equal with
  `--scud-graft 4` checked again there):

### The two formats are one engine's

  - **The two formats are one engine's**: the 14 slots match one for one
    (Daytona's e6 is empty, its pointer equal to e7's; e9 is 0x30 bytes
    a quad in both: four corner normals; e12 the quads' corners as x, y, z;
    e13 eight pointers to tables after them; the AI points' last halfword
    the cell in both; their fourth float is not a heading: 1.2-1.6 round a
    whole lap). **Daytona's cell lists, exactly** (`scud_course.py
    selftest` rebuilds BEGINNER's grid and lists from its own quads, equal
    byte for byte): e7 starts with a header of 8 words (0, offset 512.0,
    size 1024.0, cells 64.0, cell 16.0, row shift 6, mask 63, cell shift 4);
    e5's halfword n puts a cell's list at e7 + 8n (0 = the header's 0: no
    list); a list is a count, **the cell's grid number** (row x 64 +
    column), then 8-byte entries: quad number, four nibbles (per edge the
    neighbour's matching edge, F none), four bytes (per edge the
    neighbour's entry in the list, FF none); a neighbour shares the edge's
    two corners reversed. Daytona's lookup walks these links (0x34FF4).
    **The quad attribute (+0x3C)**: high byte 0x80 | the kind Scud keeps in
    e6 (Daytona's 0x81 quads are as many as its cells, as Scud's kind 1;
    0x88-0x8A as Scud's 8-10); the low byte mostly 0x04 (0x06, 0x14, 0x24,
    0x45 .. not known).

### The graft

  - **The graft**: Daytona's directory entry 1 pointed at Scud's tables put
    in Daytona's two unused 0xFF runs (0xFFDAAF30, 0x550D0 bytes;
    0xFFF3AF20, 0x650E0): e0, e2-e4, e9-e12 copied; Scud's four AI lines
    used twice for Daytona's eight; e13's pointers moved; quads with the
    attribute (0x80 | kind, 0x04); e5 / e7 rebuilt in Daytona's form for a
    128 x 128 grid (header 1024.0 / 2048.0 / 128.0 / 16.0 / 7 / 127 / 4).

### Result

  - **Result** (`--data out/graft/dayto2pe`, the usual BEGINNER presses):
    the program loads it without complaint; the **rolling start drives
    Scud's road**: AUTO DRIVE carries the player from segment 255 round to
    its grid slot at (156, 26.75, 252), segment 350 of 365, the others on
    the slots beside it (Scud's own grid place). The picture is Daytona's
    sky and HUD (its scenery stays at Daytona's places; its map is
    Daytona's). **At the green light (frame 3933) every car's position
    turns NaN**; the race clock runs, the HUD shows PIT WORK, 0 km/h.

### Where the NaN is born

  - **Where the NaN is born** (`M3_NAN_FROM=3925`, a new debug hook):
    0x2E14C in the car routine 0x2E084: it divides by the sine of
    r9 = car +0x8A + car +0x18C - car +0x18E (16-bit angles; +0x18C /
    +0x18E smoothed by 0x232B0.. / 0x23440.., reset to 0 while car +0x18
    is 0); at the start the sum is 1 unit, the sine 0, then infinity x 0.
    **Corrected 2026-12-03: a consequence, not the cause** (next item:
    the section overrun; the slope is not it).

### Scud's SUPER BEGINNER

  - **Scud's SUPER BEGINNER (course 4, a flat oval, no bridges) races
    and counts laps** (`graft --course 4`, the usual presses with the gas
    held to 9000): no NaN; the opponents lap Scud's oval on its AI lines;
    the player gets **PIT WORK** right after the start (frame ~4200; cause and fix below), then
    AUTO DRIVE leaves it lying on its side until ~6300, after which it
    drives under control (255 km/h); at frame ~8950 it crosses the line:
    **LAP 2/8, BEST LAP 01'28"579, the timer extended** (22 -> 30). So
    road, AI lines, segments, lap and checkpoint counting all work from
    Scud's tables. The picture is Daytona's BEGINNER scenery in the wrong
    places (blue sky under the road where it has none).

### Surface kinds

  - **Surface kinds** matched by where the quads lie (median width and
    extent, BEGINNER vs SUPER BEGINNER): Daytona 0x81 road with a cell
    (Scud 1), 0x88 the 0.5-wide kerb strips (Scud 8), 0x95 the outer
    8-wide band (Scud 5; Daytona never uses 0x85); 0x89 (7.7 wide, one
    stretch x -129..-37) is likely Daytona's pit lane (guess); 0x8A, 0x92,
    0x9C-0x9E and Scud's 2, 6, 9, 10 not matched (the tool maps unknown
    kinds to 0x95). Changing 5 -> 0x95 did not stop the PIT WORK.

### Why PIT IN at the start

  - **Why PIT IN at the start: Daytona's pit entry is a fixed zone in the
    program, per course** (found 2026-12-03, `M3_RAM_WATCH` / `--break` on
    the graft): **0x21DCC** tests whether the car's (x, z) lies inside four
    corners taken from a per-course pointer table at **program RAM 0xC0638**
    (index: the course byte 0x105FC4; copied from program ROM 0xFFEC0638),
    and the lap (car +0x98) is below the race's laps - 1 (0x105016); then
    0x88D68 marks the car (word +0 bit 0x00010000) and puts the pit handler
    0x88E88 at car +0xF80. Entry 0 is a dummy at (10000, 10000); BEGINNER's
    zone is x -140.3..-117.8, z -61.7..-51.6 (entry 2 near (-50, -20),
    entry 3 near (-445, 556)). Scud's oval passes through BEGINNER's zone in
    the rolling start (frame 3376); at the green (3904) 0x88E88 loads the
    pit tables (by course: 0xE184C, 0xE1884, 0xE18B4 / 0xE18C8) and sets a
    path follower 0x8C904 at car +0xF38, which steers the car along
    BEGINNER's own pit path: the heading +0x48 jumps 201 -> 14029 in a
    frame, the car is thrown over, PIT IN at 3909, PIT WORK, AUTO DRIVE.
    Not the surface: every Scud kind mapped to 0x81 still gave PIT IN
    (`--kinds`); not e2-e4 (`--keep 2,3,4`).

### Fix in the graft

  - **Fix in the graft** (`scud_course.py`, default; `--pit` keeps it):
    the course's zone pointer set to entry 0's dummy (Scud has no pits).
    SUPER BEGINNER then starts with GO!, no pit, and the player races laps
    2/8, 3/8 to RESULTS (the usual presses, gas held to 9000, no steering:
    it scrapes the edges).

### Surface kind bits

  - **Surface kind bits** (0x34C88, the road lookup after the quad walk):
    result +0xC is the quad's attribute, result +8 = `1 << ((attr >> 8) &
    15)` with bit 15 from attr bit 12 (0x8104 -> 0x0002, 0x9504 -> 0x8020,
    0x8804 -> 0x0100; 1 when no quad). The four wheels: blocks of 0x200 from
    car +0x368, +0x30 the quad, +0x34 those bits (0x32FD0), copied to car
    +0x1A4.. / +0x1B6.. by 0x272EC. Car word +0 also has 0x01000000 when the
    heading is 11-79 degrees off the AI line's (0x20BAC).

### BEGINNER DAY's NaN

  - **BEGINNER DAY's NaN: Scud's section numbers overrun Daytona's
    per-section tables** (solved 2026-12-03; `--watch PC@FRAME` /
    `:rN=HEX`, `M3_RAM_WATCH`, `--pc-hist`, both runs side by side):
    - **e10 is a section number per road quad**: a word, the section count,
      then one halfword per quad (0xFFFF a few). Daytona's BEGINNER: 283
      sections over its 1611 quads (1622 entries); Scud's BEGINNER DAY 421
      over 2825 (SUPER BEGINNER 180: in range, hence no fault there).
    - **0x53834** (each frame, the view object at 0x540F00): its +6 (a
      quad) through e10 -> a section -> 0x542E0 (swaps a few numbers from a
      per-course list) -> a pointer from Daytona's own per-section table
      [0x105F88] (283 entries on BEGINNER: the scenery's lists) -> a
      halfword list (count, offsets) copied as words to RAM 0x110000... On
      the graft from frame ~3460 (section 283 and up) the pointers are
      wild: 442-472 unknown reads (pc 0x538C0) and garbage counts of words
      written from 0x110000: memory the cars' physics uses. At ~3870 every
      car's velocity blows up at once (the heading +0x48 jumps a quarter
      turn in 0x2E084, z to ~1e11 in the integrator 0x1FFD8), the cars are
      thrown about and stop, and at the green 0x2E084's division turns them
      NaN (above).
    - **Fix in the graft** (`scud_course.py`, default; `--sections` keeps
      Scud's numbers): sections scaled into Daytona's count (v x 283 / 421)
      and the count word set to 283. **BEGINNER DAY then races**: green at
      281 km/h (frame 3900), 310 km/h at 4200, **LAP 2/8** at 7200 with a
      lap time, GAME OVER on time at 8400 (no steering, it hits the walls);
      no unknown reads. With `--sections`: 472 unknown reads, NaN at 3960.
    - Ruled out on the way: the rolling start's length. Daytona places the
      cars by **segments** before the line (0x1F874; per course records
      from program RAM 0xD9D2C: BEGINNER -114..-101, the rolling start;
      MEDIUM / EXPERT -5..15, standing), but Scud's segments are as long as
      Daytona's (lap 2794 over 365, 1510 over 191: -114 is ~910 units on
      both). 0x2E084 is a bicycle model (steer +0x8A, front slip +0x18C,
      rear +0x18E; program_map).

### Scud's scenery round the graft

- **Scud's scenery round the graft** (step 3, 2026-12-03; the plan: the
  dome's way, TECHNICAL 12, not Scud's models moved into Daytona's
  memories). The graft copies Scud's road unchanged, so Daytona's camera
  already moves in Scud's world; a section recorded in Scud's race with its
  matrix relative to Scud's camera, drawn under Daytona's camera, stands
  where Scud put it. Found on our board (Scud BEGINNER DAY, SINGLE EEPROM,
  `M3_SECTIONS`, `M3_DMA_LOG`, `M3_HIDE` / `M3_PICK` on a `--dump-3d`
  frame):

### Scud's culling RAM

  - **Scud's culling RAM**: two blocks at boot (frame 190: 0x8C0C0000, 256
    KB, and 0x8C100000, 198 KB: words 0x30000-0x4C6CE: cars, HUD, shared
    things); the attract's course at frame 700 and the race's at **frame
    2591**, both to **0x8C140000** (BEGINNER DAY 294 KB: words
    0x50000-0x624E6). That block is the road, buildings, tunnels and sky:
    hidden (`M3_HIDE=50000-63000`) the course is gone but for big panels
    with sky on them and a dark sea, which are **boot-loaded sections drawn
    under the cars' viewport** (first node 0x8002AE; the course's is
    0x8002E8): the far backdrop **0x4162E-0x41818** and the sea's tiles
    **0x4C174-0x4C2xx** (picked: node 0x4C232, VROM model 0xB86FA8). With
    0x30000-0x50000 hidden instead, the course is whole and the cars and
    HUD meter go.

### The pack is the dome's, made general

  - **The pack is the dome's, made general** (`src/games/daytona/dome.*`:
    `ScenerySource` = data dir, step, culling ranges, presses, record /
    snapshot frames; `make_scenery_pack`; `bote_dome_source()`,
    `scud_course_source(N)`). Scud's ranges: words 0x50000-0x100000, the
    backdrop 0x41620-0x41820, the sea 0x4C100-0x4C6D0. Scud's run: a new
    EEPROM, **LINK ID at record +18 as Daytona's** (a new Scud EEPROM and
    our SINGLE one differ there and at +0), poked SINGLE; coin 1300, start
    1400, the wheel at the course's place 1500-1720 (0x80 BD, 0xC0 MEDIUM,
    0xAC BN, 0xE8 EXPERT, 0x20 SB) with the gas at 1700, gas taps 1900 /
    2100 / 2300, the gas held 2500-9000; recorded from 2600, memories kept
    at 3000. The pack file now holds the board's step (version 4: the dome
    is made again once). `cab603_headless --make-scenery N` ->
    `cache/scudplus/sceneryN.bin` (BEGINNER DAY 46 s, 55 MB; SUPER
    BEGINNER 38 s); `--scenery N` draws it in place of PE's BEGINNER
    (with `--data out/graftN/dayto2pe`).

### Seen

  - **Seen** (the usual PE presses, gas held): **BEGINNER DAY** in Scud's
    city: the CG tower, the stadium, the sea wall, the glass tunnel, the
    concrete tunnel mouth, all where Daytona's cars drive, to LAP 2/8 at
    7200; **SUPER BEGINNER** in Scud's toy room (clock, bookshelves,
    windows) to RESULTS at 9000. Nearest recorded camera: BEGINNER DAY
    median 6 units, SUPER BEGINNER 0.8 (max 22); the one gap (~77 units)
    is Daytona's rolling start before Scud's grid (Daytona's car starts
    ~120 segments further back than Scud's own), which looks right still.

### All five Scud courses

  - **All five Scud courses** (2026-12-04): MEDIUM's tables (0xD3000
    bytes: quads 0x4A940, normals 0x37EF0) overran Daytona's two unused
    runs (0xB61B0); the graft now also reuses BEGINNER's own tables, which
    it replaces (0xFF9E2B50-0xFFA1E400 in one run, e1 / e12 / e13 apart),
    best fit. Fixed on the way: e11 / e12 / e13 were cut at 0x8000 bytes
    (MEDIUM's e11 is 0xEE40, EXPERT's 0xFFE0; e13's tables follow its
    pointers); now their full size, the last course's e12 (no next table)
    taken as e13's size - 0x20 (true on courses 0-3). Seen (the usual PE
    presses, gas held, no steering; `--scenery N`): **MEDIUM** in Scud's
    canyon and ruins, **BEGINNER NIGHT** in its night city and glass
    halls, **EXPERT** in its old town and aqueduct: green at speed (281 /
    312 / 229 km/h at 4000), no NaN, the cars on Scud's roads; without
    steering the player crashes and times out on lap 1 (laps not seen
    counted there; SUPER BEGINNER still races to RESULTS with the new
    placement). Scud's culling ranges (words 0x50000-0x100000) hold every
    course: packs 40-47 s, 53-67 MB. Blue gaps where Scud's camera never
    passed: MEDIUM above the road near the start and off the road, EXPERT
    left of the rolling start (cause, below: Scud's run was never steered
    round the course; fixed 2026-12-04).

### The graft in the program

  - **The graft in the program** (2026-12-04, `src/games/scud/scud_graft.*`,
    for the course select of our own, PROGRESS (B) 5): `make` ports the
    tool's graft (same placement, e10 scaling, KINDS, e5 / e7 with links)
    and gives the changed ROM ranges (16 a course); **byte-equal with
    `scud_course.py`** for courses 0-4 (`cab603_headless --scud-graft N FILE`).
    The program runs from its RAM copy, so changing `board.crom` data at
    run time is safe; the pit-zone pointers were copied to program RAM
    0xC0638 at boot, so `apply` sets the RAM copy too (BEGINNER's at
    0xC063C = course 0's dummy) and `undo` puts both back. `Hook::frame`
    (after each board frame) grafts when PE's course select is up (0x105005
    = 0x0d, 0x105006 = 0x0a; PE's tables are copied at the race start,
    later) and undoes when the mode drops below 0x0c (attract);
    `cab603_headless --scud-course N` (hook + scenery pack N, drawn only while
    grafted). Seen: course 1 grafted at frame 1325 (the select right after
    the coin), undone at 7729 (attract after GAME OVER). Pictures
    (2026-12-04): MEDIUM raced in Scud's ruins; after the undo the
    program ROM is **byte for byte Daytona's again** (the headless prints
    "ROM as before"; `undo` restores last patch first, right even if
    ranges overlapped). A second race after a Scud one (2026-12-04,
    `--scud-course-off F`: the hook's `ask` false from frame F, as the
    Courses row turned off): see below.

### Our select in place of Daytona's

  - **Our select in place of Daytona's** (2026-12-04, `Hook::ask` /
    `choose` / `inputs`): with `ask`, at PE's course select the hook only
    raises `asking` (the window will stop the board there and show our
    screen); `choose(n)` sets the course, the graft goes in on the next
    frame (still on the select), and `inputs()` passes Daytona's select on
    BEGINNER by itself: wheel 0x80, brake 0, **the gas** pulsed 4 frames off /
    4 on (released first, so the graft is in before the decision).
    **Corrected 2026-12-04** (the maintainer's 780M PC report: Daytona's select after
    ours, the gas dead, on until its timer): the hook pulsed START, which PE's
    course select ignores (its caption: choose with the wheel, decide with
    the accelerator), and held the pedals at 0, so the player's gas was lost
    too; the earlier tests passed only because their scripts pressed START
    / gas or the timer ran out. With the gas: chosen 1325, select left 1412
    (PE takes no decision before ~1409: its intro).

### What follows the select

  - **What follows the select** (`M3_RAM_WATCH=105000,16`, 2026-12-04):
    0x105008 (32 bits) is the selects' frame timer, counting down. Step
    0x0b ("course decided") lasts one frame (1411); step 0x0c then loads
    0x59 and counts a 90-frame wait in which the "course decided" picture
    stays (to ~1470), then black, then at 1501 the car select's own time,
    0x23a (570 frames), is loaded and its picture appears. So Daytona's
    screens are on from our pick to the car select (1325-1501, ~3 s).
    `Hook::hiding` (set by `choose`) stays up through steps 0x0a, 0x0b and
    0x0c while the timer is under 0x100; the window keeps our screen black
    (`CourseSelect::course_held`, `scud_passing`) and runs the board at full
    speed meanwhile (on this laptop ~4x: the black ~0.75 s), then goes
    straight to Daytona's car select. Headless prints "select left" and
    "select gone". Seen:
    chosen at frame 1325, grafted 1326, "course decided" then car select,
    race on Scud's MEDIUM (headless) and EXPERT (window,
    `M3_SCUD_COURSE=3`, the developer's stand-in for our screen: no
    scenery pack drawn there yet, Daytona's dome kept off while grafted).
    The window undoes the graft before any restart / game switch (the
    board's ROM reloaded or another set's) and starts a new hook.

### Scenery packs in the window

  - **Scenery packs in the window** (2026-12-04, `src/games/scud/scenery_packs.*`):
    one worker thread. `want(n)` (called the frame the hook's graft goes in,
    on the course select) loads course n's pack, making it first if
    `cache/scudplus/sceneryN.bin` is missing; `make_missing()` queues every
    missing pack behind it (at start-up when `M3_SCUD_COURSE=N` is set or the
    Courses option is on, or when the option is first turned on; Scud's ROMs made). One pack is
    held loaded (~55-105 MB file + Scud's 64 MB VROM); `pack(n)` gives it as
    a shared pointer, which the scene keeps (`RaceExtras::pack_hold`; `Scene::dome_hold` before
    core split step 3c) so a pack
    replaced by another stays alive while a scene shows it. The sheet pages
    2-3 handed to the renderer now follow the newest scene's pack (a Scud
    course's), else the dome's (render thread, under the sheet lock; also
    held by a shared pointer). Until the pack is ready the grafted course is
    drawn in PE's BEGINNER scenery. Seen in the window (960x540,
    unthrottled): EXPERT loaded during the car select and drawn from the
    rolling start (Scud's town); MEDIUM's pack moved aside was made in the
    background (~45 s at 100% game speed alongside) **byte-identical** to the
    headless one, then loaded and raced (ruins, canyon); PE's own BEGINNER
    outdoor and in the dome unchanged. A pack being made is not stopped at
    exit (the thread detached; the object never freed). Since 2026-12-08 the
    packs are made on the PREPARE screen, several at once (16, "One
    preparing step").

### A race before its pack is made

  - **A race before its pack is made** (the maintainer's report, 2026-12-04:
    SUPER BEGINNER without its scenery; later fine on the 780M PC): the pack
    was asked for (`want`) only when the graft went in and had the car
    select (~10 s) to be made in, while a pack takes ~45-90 s; and the
    worker finishes the pack it is on first (`make_missing` queues 0..4 at
    start-up, so SUPER BEGINNER is last). Reproduced in the window with the
    packs moved aside (`M3_SCUD_COURSE=4`): BEGINNER DAY's pack made first,
    SUPER BEGINNER's begun at frame ~4400, the race to 7000 in blue sky and
    PE's BEGINNER pieces. **Fixed**: our select's pick calls `want(n)` at
    once and the main thread (`scud_waiting`) keeps the game's course
    stopped (the hook still asking, the board halted, so the pack maker has
    the CPU) until `pack(n)` is loaded or failed; meanwhile the held black
    screen shows the course's name, "Preparing the course's scenery" (or
    "Another course's scenery is being finished first") and the worker's
    progress (`CourseSelect::course_preparing`, `preparing_other`). The 10 s
    hand-over limit counts from the pack being ready (it had fired on a
    stale time on the first try and reopened the select). Seen (960x540,
    unthrottled, no packs): SUPER BEGINNER picked, the bar for BEGINNER
    DAY's then its own (~1 min here), the race in the toy room from the
    rolling start. `M3_SCUD_COURSE=N` (the developer's path) does not wait.
    Checked on the way: Scud's own SUPER BEGINNER draws, besides the
    recorded ranges, only boot nodes 0x46400-0x48400 / 0x4A5xx / 0x4BF9x in
    course viewports: hidden, only Scud's HUD map changed (no scenery lost).

### Scud's course pictures

  - **Scud's course pictures** (2026-12-04, `ui::make_course_pictures`,
    `src/games/scud/course_pictures.*`; `cab603_headless --course-pictures DIR`): Scud's
    course select (new EEPROM, LINK ID SINGLE, coin 1300, start 1400) is
    tile layers over a 3D picture: **layer 2 the full-screen photo of the
    highlighted course** (one photo per course, 496x384, no fade once up),
    **layer 0 the title, five course cards (row 62-250 of 384, ~88x184 each,
    x 8 / 106 / 204 / 302 / 400) and the instructions**; layers 1 and 3
    empty; the red corners round the lit card are not in the layers. The
    card under the wheel **blinks**: its map field is white (~9400 white
    pixels) for about half of each ~25 frames, grey otherwise. One board
    run: the wheel held 60 frames at each of 0x20 / 0x80 / 0xAC / 0xC0 /
    0xE8 from frame 1500 (SB, BD, BN, MEDIUM, EXPERT); taken on the first
    frame (10 after the move) with 0x10FAA4 on that course and that card the
    only white one. Written `course<N>.png` (photo, RGB) and
    `course<N>_card.png` (the card, alpha), N in Scud's index (0 BD,
    1 MEDIUM, 2 BN, 3 EXPERT, 4 SB). 8 s; the same bytes on every run.
    Headings are the EEPROM's region's (a new one: Japan). The window makes
    them into `data/scudplus/` when its course select is on and they are
    missing (a detached thread, ~16 s beside the game at full speed).

### Our course select in the window

  **As it is now** (2026-12-15, `local/plans/SCUD_SELECT_PLAN.md` steps
  1-5): with Game options > Courses: Scud Race (setting `scud_courses`,
  not in linked play), Daytona's own course select runs under ours at the
  arcade's pace with neutral inputs; its cards, badges, bracket, checker
  and turning car are hidden and ours (`CourseSelect::draw`) draws
  Scud's five cards, the red bracket and the panel's two lines at the
  game's 496x384 pixels (`Canvas::game_area`), dropping in with PE's
  intro; the lit course's photo fills the below layer; Daytona's timer
  and digit time it (the board holds 24 frames before its 0 for the
  pick); the wheel or a steering stick lights a card by its place
  (Daytona's edges, BEGINNER DAY centred), keys / D-pad step, START held
  mirrors; after the pick ours stays over Daytona's "course decided"
  (cards dimmed, as picked), Daytona's map flight and car select badge
  carry Scud's map; Scud's select tune with Daytona's announcer. The
  bullets below are the history: the first (a screen of our own, the
  board stopped) was replaced by the others; the checks across screens,
  inputs and cases: "Our course select checked" below.

  - **Our course select in the window** (step (e), 2026-12-04; the first
    screen, replaced 2026-12-15 by the bullets after it;
    `FrontEnd::show_courses`, screen COURSES, since core split step 5c3 `cab::CourseSelect::open` and `FrontEnd::show_screen`; `main.cpp` mode COURSES;
    turned on by Game options > **Courses: Scud Race**, step (f): setting
    `scud_courses`, the row only in Daytona's options and only when
    `data/scudplus` is made; main.cpp keeps an atomic the game thread reads
    for the hook's `ask` (with `link_phase == 0`), set on every
    SettingsChanged, so a change applies at the next course select; the
    first time it is on, `want_scud_courses()` starts the pictures' maker and
    `make_missing()` once; `M3_SCUD_COURSE=N` still fixes a course). When the hook asks (PE's select up, nothing
    chosen), **the game thread stops the board** (no frame run while
    asking, so Daytona's own select timer does not run) and hands over with
    one atomic: 0 nothing, 1 asking (only the game thread sets it, from 0),
    2 picked (only the main thread, from 1, with the course), back to 0 when
    the game thread calls `choose()`. (Two flags were tried first: the main
    thread saw "asking" again in the frame before the game thread took the
    pick and opened the screen a second time.) The screen: our background,
    "Choose a course", the highlighted course's photo (496x384 shown 440
    lines high, cross-faded 0.22 s) with its name, the five cards (Scale2x
    in the atlas: `Canvas::set_pictures`, shelves after the logo) in Scud's
    left-to-right order SB, BD, BN, MEDIUM, EXPERT, starting on BEGINNER
    DAY (Scud's wheel centred), a 20 s countdown (pulsing from 5) that picks
    the highlighted one. Left / Right (keys, pad), the mouse (over / click),
    a wheel or stick out past half a turn (one step; again every 0.4 s
    held; keys excluded: `Controls::wheel_alone`), Enter / pad A / the
    accelerator or START just pressed (`go_pressed`) picks; no way back.
    A 0.45 s fade, then the game. Music: Scud's tune 6 (the selects) on
    the menu's DSBZ80 while it is up (logged: `AF 6F 06` at 1.97 s).
    Seen (960x540, unthrottled, the usual presses without the select's
    START): timed out to BEGINNER DAY and raced in its scenery; Right,
    Right, Enter picked MEDIUM, raced in MEDIUM's scenery; the screen
    opened once each. Not checked: a real wheel, the music by ear.
  - **Over Daytona's own select, the board running** (2026-12-15, step 2
    of `local/plans/SCUD_SELECT_PLAN.md`; replaces "the game thread stops
    the board" above): while the hook asks, the game thread **runs the
    board on** with neutral inputs (`Hook::inputs`: the wheel 0x80, no
    gas or brake, START up, so Daytona's select never moves or decides)
    and publishes its frames in mode COURSES too. Daytona's timer
    (`Hook::select_timer`, 0x105008) is published as `scud_timer` (frames
    left before the hold) once it is seen **counting down** (one less than
    the frame before, at most 0x23A): in the select's intro (mode 0x0d
    0x0a already) the word holds a leftover value (2693 seen in the
    window), which a plain "above N" test took for the timer. The main
    thread turns it into our screen's time (`CourseSelect::courses_left`,
    frames / 57.52; `open(1e6)` until known), so ours picks the lit
    card at its end; the board **holds** at `SCUD_HOLD_AT` = 24 frames
    left (no frame run) until the pick is handed over, so the graft and the
    gas pulse (~10 frames) always land before Daytona's own 0; a pick
    waiting for its scenery pack holds there too. What of Daytona's is
    hidden while ours is up, per frame: `Scene::hide` (culling-RAM ranges,
    walked like `M3_HIDE`): 0x30200-0x30310 (the checker and the turning
    car: the maintainer chose to hide the car too, 2026-12-15, so the photo
    will show whole as on Scud's own select) and 0x7A200-0x7A210 (the red
    bracket); `TileSrc::layers_off` bit 2 (the cards, the panel's box and
    best-time line) and `TileSrc::cut` (layer 0, x 64-328, y 112-128: the
    lap badges). The window draws our screen as the game's overlay
    (`select_over`: COURSES and not yet picked; the game path below the
    menu one, `fe.draw(..., over_game)` with no background of ours).
    `VkRenderer::game_area` (the 4:3 area the layers' 496x384 fill, the
    renderer's own sum) gives `Canvas::game_area` (x, y, output pixels a
    game pixel), and `Canvas::game_image` / `game_rect` draw at the game's
    pixels there, images nearest-filtered (ui.frag mode 3, `texelFetch`).
    Seen (960x540 at the arcade's pace; 1280x540): Daytona's title, digit
    (7 when ours said 8: ours ends 24 frames sooner), panel frame, caption
    and icon over black; no cards, badges, bracket, checker or car;
    picked at the timer's end (BEGINNER DAY), then the car select as
    before. A throw-away drawing of Scud's five cards with `game_image` at
    x 8 + 98 k, y 72, 88x184 sat where PE's four were, in line with its
    title and panel. The cards in the atlas are Scale2x'd (pixel_art):
    step 3 decides whether the select takes them raw. With `--unthrottled`
    the board runs the timer fast too (the select over in ~2 s).
  - **The screen at the game's pixels** (2026-12-15, step 3 of
    `local/plans/SCUD_SELECT_PLAN.md`; `CourseSelect::draw` (`src/games/scud/course_select.cpp`), which
    replaces the old screen of our own: no Outfit, background, photo,
    countdown of ours or keycap bar). Drawn over Daytona's running select
    in its 496x384 (`Canvas::game_area`), so it reads as the tile layers:
    Scud's five cards **raw** (88x184, no longer Scale2x'd in the atlas:
    nothing else draws them) at x 8 + 98 k, y 72, the lit one as made, the
    others tinted 0.55 (PE's grey 140 for its unlit cards' white); under
    the lit one the red corner brackets measured from PE's 3D bracket:
    colour (235, 0, 0), 5 px outside the card, 7 px thick, arms 23 px;
    layer 2's black panel box put back (x 106-487, y 318-368) with two
    lines in the game's font at one font pixel a game pixel
    (`Canvas::game_text_at`, nearest, any scale; `game_image_part` for
    the mirrored map band): amber "SCUD RACE  <course>" at x 116, y 322,
    white "<length> COURSE x <laps> LAPS" (lengths as Scud's cards read
    them; laps from Scud's Game options) at y 344; "MIRROR" red at the
    right of line 1 while START is held (the maps mirrored, as before);
    a grey "<-> ENTER" (pad: "<-> A") at the right of line 2 until a wheel
    is turned. **The wheel lights the course at its place** (Scud's map
    below replaced the same day by Daytona's: "Our select steered as
    Daytona's") (as Scud's own
    select, "Scud's course select follows the wheel's position"):
    `CourseSelect::course_wheel` maps `Controls::wheel_alone` to channel 0
    (0x80 + w x 127) with Scud's thresholds (midpoints of the measured
    gaps: SB to 0x48, BD to 0xA4, BN to 0xB8, MEDIUM to 0xC8, EXPERT
    above; +-2 hysteresis), once the wheel has moved 0.3 from where it
    rested when the screen opened (a pad stick bound to the steering goes
    on stepping by the menus' own stick handling: its 0.25 test skips the
    wheel call), and only when its place changes, so keys still step
    between. **The pick** is taken at once (no fade); when its scenery pack
    is ready the screen goes black as before (step 4 changes that), when
    it is still being made the select **stays up** (`select_over` also
    while `course_preparing >= 0`): the board runs on to Daytona's hold
    (its digit 0) and stays there, the panel's line 2 reading "PREPARING
    THE COURSE nn%" (or "ANOTHER COURSE FIRST") over an amber bar.
    Seen (960x540, arcade pace): keys Right and START held (BEGINNER
    NIGHT, MIRROR, maps mirrored); SB picked with its pack moved away:
    PREPARING 74% then 99% under digit 0, the pack remade byte-equal,
    then the race; a virtual wheel held at -0.8 / 0.65 / 0.32 / 0.5 / 0
    lit SB / EXPERT / BN / MEDIUM / BD. Not checked: 16:9 wide pictures
    beyond 960x540, 32:9, Android, a real wheel (plan step 5).
    **Layer 3 is off too** while ours is up: during the select's intro
    (frames ~1325-1400 after a coin at 1300) PE's cards drop in with their
    headers on layer 2 and their map halves on **layer 3** (empty once
    settled, so step 1 did not see it); their edges, wider than Scud's
    cards, showed in the gaps for about a second (the maintainer saw it;
    `M3_LAYERS=1 --from-3d` of f1390: layer 3 the four maps). With
    `layers_off` bits 2 and 3 none shows (window shots 1330-1410).
    A coin at frame 300 (the attract begins at 265) brings the select at
    325 rather than 1325 (the maintainer's tip).
  - **Scud's cards drop in with PE's** (2026-12-15; the maintainer asked
    for PE's intro on Scud's cards). PE's intro, from the scroll registers
    (`M3_PRINT_SCROLL`), `pic_tilemap.py` and a sheet every 3 frames (coin
    300, select from 325): ~355 the title and blank silver header plates
    (layer 2 rows 9-15), ~370 their lettering, ~376 the maps (layer 3 rows
    16-31) drop out from under the headers by layer 3's y scroll (126, 91,
    25, 14, 18, 0, 5, 4, 1: a fall and a bounce), both layers shaken
    sideways as they land (x scroll 12, then 508 = -4); ~400 the panel's
    box (layer 2 rows 40-46). The game thread, while ours is up, publishes
    `select_anim` (main.cpp: which of the three parts hold any tile other
    than blank 0 / 0x0020, layer 2's x and layer 3's x and y as the
    content's move, -scroll, signed); `FrontEnd::select_anim` gets it each
    frame and `CourseSelect::draw` draws each Scud card's header (rows 0-40)
    when PE's headers are up, moved by layer 2's x, and its body (rows
    40-184) when PE's maps are, moved by layer 3's x and y and cut where it
    would rise above the header's foot (it comes out from under it); the
    panel's box and lines when PE's box is; the dimming and the bracket
    only then (the scroll's 0 in mid-bounce made them flicker). Reset to
    nothing when a new ask begins. Seen in the window every 2 frames
    360-395 at the arcade's pace: as PE's.

### The photo behind Daytona's select, "course decided" shown

  - **The photo behind Daytona's select, "course decided" shown**
    (2026-12-15, step 4 of `local/plans/SCUD_SELECT_PLAN.md`; main.cpp).
    The lit course's photo (Scud's own, 496x384: the layers' size) fills
    the **below** tile-layer image wherever the layers leave it clear
    (`course_photo`, kept by `load_course_pictures`); the renderer already
    draws that image under the 3D (as SB's sky), so no renderer change:
    with the checker and turning car hidden the photo shows whole, the
    panel's icon still in front. At 4:3 one photo pixel a layer pixel;
    wide, scaled to the layers' width (nearest) and cropped top and bottom.
    Redrawn when the lit card changes (a cut), even while the board holds.
    **After the pick** the select no longer goes black: `select_over`
    covers all of mode COURSES, so ours stays over Daytona's "course
    decided" (its caption, our cards **all dimmed and no bracket**, as PE
    dims its own there) until its car select; the hides (cards, badges,
    checker, car, bracket) last while `Hook::unseen()` (step 0x0a after the
    pick, 0x0b, 0x0c's 90-frame wait) and the board runs at the arcade's
    pace (the old full-speed run under the black is kept for
    `M3_SCUD_COURSE` only). Seen in the window (960x540, arcade pace):
    BEGINNER NIGHT picked, its photo behind, "course decided" with the five
    cards dimmed, then Daytona's own map flight (below), the car select.

### Scud's map on Daytona's course decided and car select

  - **Scud's map on Daytona's course decided and car select** (2026-12-15;
    headless `--dump-3d` coin 300, start 350, gas 500: "course decided" at
    503, the flight ~560-595, the car select from ~600). After "course
    decided" PE's cards go and **the chosen course's map flies** from its
    card's place, turning, to the car select's top right corner: one
    textured quad, model 0x473819 at culling node **0x5F9D2** (priority-3
    viewport; `M3_HIDE=5f9d0-5f9e0` removes it), its texture page 0,
    **128x128 at 1664,256, format 0** (RGB555, bit 15 = transparent;
    found with a one-off print of the model's tex0 under `M3_BLUE_MODEL`).
    Where it lands, the car select (and the AT/MT select) show the course
    as a **layer 1 badge** of 5x5 tiles (map rows 2-6, columns 47-51:
    40x40 at 376,16). With a Scud course grafted both showed BEGINNER's
    green oval. Now: the card's map band (rows 40-168, columns 3-84, the
    frame left out) centred on white in 128x128 (`course_map`, mirrored
    for a mirrored pick) is written into **our copy** of texture sheet 0 at
    that place (the board's texture RAM untouched: exact) while
    `Hook::unseen()` with a course grafted, and Daytona's texels are put
    back after; the car select's badge is overwritten in the above layer
    by the same picture box-filtered to 40x40 (`Published::map_badge`,
    set while mode 0x0d shows any tile in that badge's map rectangle).
    Seen in the window: BEGINNER NIGHT's map flew (its moon icon too) and
    sat in the car select's corner; SB's on the AT/MT select.

### Daytona's voice at our select

  - **Daytona's voice at our select** (2026-12-15; the maintainer asked for
    the announcer's "please select a race course"). PE's select's sound,
    `M3_LOG_DSB=1 M3_SCSP_LOG=1` (coin 300, start 350; the select at
    5.65 s): the main board sends the DSB2 `AE 10 0A` at 5.68 s (stream
    0A, the selects' music, start 0xB1427A) and, at 6.52 / 6.66 / 6.69 s,
    `A0 12 07`, `A0 12 08`, `A0 14 37`, each with an SCSP key-on: the
    voice is the SCSP's. Effects alone (`--music-volume 0 --wav`): ~2 s of
    sound from 6.5 s with a dip at 7.4 s (two phrases), nothing after
    8.6 s. Before, the window queued nothing of the board's sound in mode
    COURSES (only Scud's tune 6). Now, while our select asks, the game
    thread sets `Dsb2::swap_select` to the select stream
    (`scud_graft::SELECT_STREAM`; the graft sets the same after the pick)
    so the DSB2 plays it silent, and COURSES takes the same path as the
    car select already did: the board's sound queued with Scud's tune
    mixed in at the stream's level (`carrying()`, now also in COURSES).
    Logged: "Scud's selects tune carried over Daytona's selects" from frame
    331 (the select's second frame of its stream). Judged by levels, not
    by ear.

### The announcer calls the Scud course

  - **The announcer calls the Scud course** (2026-12-15; the maintainer:
    "the announcer says Beginner for each selection"). Daytona's select
    sends the announcer's course call to the sound boards when it decides
    (the board's UART to them, `model3.cpp`, `M3_LOG_UART=1`, Daytona's own select headless with
    the wheel held at 0x80 / 0xA0 / 0xB8 and the gas at 600): `A0 14 3B`
    BEGINNER, `3C` MEDIUM, `3D` EXPERT, at frame 626, in step 0x0c's
    90-frame "course decided" wait (the first call, `A0 14 37` at the
    select's start, is "please select a race course"). The graft always
    passes Daytona's select on BEGINNER (its course slot), so every Scud
    course was called "Beginner". Now `D2Board::course_call`, set each frame
    by `scud_graft::Hook::frame` while Daytona's select or its decided wait
    is up (0x0d with 0x0a, 0x0b, or 0x0c and the wait under 0x100) to 3C
    for Scud's MEDIUM, 3D for its EXPERT (0 for SB, BD, BN: "Beginner" fits
    them), turns a 3B after `A0 14` into that byte before the sound boards
    get it. Checked headless (`--scud-course 1 / 3 / 0`, `--music-volume 0
    --wav`): the call sent at 435 is 3C / 3D / 3B, and 1.5 s of sound from
    there matches Daytona's own MEDIUM / EXPERT / BEGINNER call (envelope
    correlation 0.998-0.999 against 0.86-0.93 for the others, the same
    levels). Not heard by ear here. Unchanged when the graft is off
    (`course_call` 0).
    `M3_LOG_UART=1` prints each byte as the program writes it (the 3B), and
    since 2026-12-17 a line "uart: the course call sent as 3c (frame 435)"
    when the byte is swapped on its way to the sound boards.

### Our select steered as Daytona's

  - **Our select steered as Daytona's** (2026-12-15; the maintainer: hold
    the wheel / stick at an angle, as Daytona's select, not Scud's map).
    PE's select reads the wheel by its place, only on the right half:
    course byte 0x105fc5 with channel 0 held 12 frames at each value: 1
    BEGINNER up to 0x8E, 2 MEDIUM from **0x8F**, 3 EXPERT from **0xAC**,
    0 MIX from **0xC8** (the left half all BEGINNER; steps ~0x1C). Ours
    (`CourseSelect::course_wheel`) uses those edges with **BEGINNER DAY
    centred** (the maintainer, 2026-12-15: the screen opens there and the
    centre goes back to it; a first try had SB centred, Daytona's leftmost
    card): BN from 0x8F, MEDIUM from 0xAC, EXPERT from 0xC8, and SB on the
    left past PE's first step mirrored (0x70 and below), +-2 hysteresis.
    A timeout with nothing touched races BD. A pad's left
    stick bound to the steering (`Controls::steer_on_left_stick`) is read
    the same way, by its place, and no longer steps the menus there; the
    D-pad and keys still step one card. Seen with `vwheel.py` held at
    -0.5 / 0.15 / 0.35 / 0.6 / 0.85 / 0: SB, BD, BN, MEDIUM, EXPERT, SB
    (photo following); a real pad stick not tried.
    (That run had SB centred; with BD centred, 0 lights BD: "Our course
    select checked".)

### Our course select checked

  - **Our course select checked** (2026-12-15, step 5 of
    `local/plans/SCUD_SELECT_PLAN.md`; the window, the quick way: coin 300,
    START 350). **Screens**: 960x720 (4:3), 960x540 (16:9), 1920x540
    (32:9): cards, bracket, panel lines and timer digit in line with
    Daytona's title and panel in each, the photo scaled to the layers'
    width and cropped when wide; `render_height = 720` in a 1920x1080
    window (Android's way): ours at the window's pixels, crisp, in line
    with Daytona's box. **Inputs**: keys Right x2 (MEDIUM), START held at
    the pick (MIRROR, the race mirrored); a virtual wheel (`vwheel.py`, a
    save with `pad_steer_left/right` on it) at 0.6 / 0.85 lit EXPERT, back
    to 0 lit BD (0.35 is 0xAC, PE's MEDIUM edge: MEDIUM). **Cases**: the
    timeout with nothing touched raced BD (its 4 laps, Scud's scenery and
    map); a second credit after a won race asked again and raced BD again
    (headless `--scud-course 0`, the car select reading BEGINNER);
    `M3_SCUD_COURSE=3`: no screen of ours, Daytona's select passed, EXPERT
    raced; two linked windows: Daytona's own select (four cards, its own
    music) on both. A missing pack: step 3's check stands (PREPARING
    under digit 0). **Fixed on the way**: (1) after the pick, "course
    decided" drew the maps unmirrored once START was let go: the cards and
    MIRROR now show the picked state (`course_held` ? `course_mirror`);
    (2) the test autopilot (`--drive`) steered over the hook's centred
    wheel at a later select (Daytona then decided MIX under the graft): it
    is off while the hook asks or passes (window and headless); (3) a
    select opened before a link (our select up, then Main menu > Link play;
    or `--press-menu` coining the attract behind the menus) left the DSB2's
    `swap_select` on, so the linked selects played Scud's tune over a
    silenced stream: every board restart clears the swaps and
    `course_call`. **The phone** (Pixel 3, 2160x1080, `render_height` 720;
    the release app uninstalled for a dev build, the maintainer's go-ahead;
    ROMs, unpacked data and caches pushed back, fresh saves, Courses on;
    `am start ... --press 300:coin,350:start --shot-at ...`): the cards
    dropping in with PE's intro, BEGINNER DAY lit at the start, the panel
    in line with Daytona's, the timeout to BD, the car select's badge
    Scud's BD map; 94.7% of the arcade's pace. **Not checked**: a real pad
    stick, the announcer by ear.

### PE's course select, layer by layer

  - **PE's course select, layer by layer** (2026-12-15; for
    `local/plans/SCUD_SELECT_PLAN.md`): a `--dump-3d` of frame 1600 (SINGLE
    EEPROM, coin 1300, start 1400) drawn by `M3_LAYERS=1 --from-3d`, and
    again with one layer's scroll word zeroed (the `.pic`'s last 16 bytes:
    words in the order layer 1, 0, 3, 2, pairs swapped as in 10c). Layer 0:
    "COURSE SELECT", the countdown digit and the three lap badges (8 / 4 / 2,
    game y ~120). Layer 1: the instruction panel's frame and caption.
    Layer 2: the four cards (BEGINNER, MEDIUM, EXPERT, MIX; ~104x184 at y
    ~72-256), the panel's black box and the best-time line. Layer 3 empty.
    3D: the checker background, the car, the panel's square icon and the
    red corner brackets of the lit card, drawn **under** the layers.
    Scud's cards (88x184, x 8/106/204/302/400) fit the same row, so layer
    2 off and Scud's cards drawn at the game's pixels look native (mockup
    in the plan). The countdown read 7 at f1500 and 0 at ~f1900.

### PE's course select: nodes, timer, badges, the car select's map

  - **PE's course select: nodes, timer, badges, the car select's map**
    (2026-12-15, plan step 1 of `local/plans/SCUD_SELECT_PLAN.md`; SINGLE
    EEPROM, coin 1300, start 1400, `--dump-3d` every 25-50 frames, the wheel
    right 1500-1600 and left 1700-1800; `M3_PRINT_MODE`, `M3_RAM_WATCH`,
    `M3_PRINT_MODELS`, `M3_PICK`, `M3_HIDE`, `M3_LAYERS`, `pic_tilemap.py`):
    - **Modes**: 0x0d/0x0a the select from frame 1325 to 1925, then 0x0b
      (1925) and 0x0c (1926: "course decided"); the car select follows
      ~2000.
    - **The timer 0x105008** (32 bits, one less a frame, written at 0x1D9F0):
      set to 0x23A (570) at 1353 (after the intro's fade), 0 at 1923;
      "course decided" sets it to 0x59 (89). The digit shown is about
      timer / 60 (9..0). With the wheel centred the lit card is BEGINNER,
      so if the timer runs out Daytona decides BEGINNER itself: the course
      grafted onto BEGINNER is raced even if the hook's gas pulse is missed,
      as long as the graft is in before 0. The hook needs ~10 frames
      (graft next frame, gas off 4 / on 4); PE takes no decision before
      ~1409 (timer ~0x200).
    - **The red bracket**: one 48-vertex model 0x72E40B at culling node
      **0x7A202**, in the priority-3 viewport, moved by its matrix
      (T x -22.1 on BEGINNER, 21.7 on MIX at w 36); absent in the intro
      (f1400) and on "course decided". `M3_HIDE=7a200-7a210` removes it.
    - **The checker**: model 0x10B408 (5400 vertices, a flat grid at w 15)
      at culling node **0x3030C**, drawn twice (viewports at w 15 and,
      scaled 2, at w 30); the same node behind the car select.
      `M3_HIDE=30300-30310` removes it: black behind.
    - **The turning car is the background, not a small model**: nodes
      0x30208-0x302EE (body 0x30226, 3990 vertices; wheels 0x302C6-0x302E4),
      seen close up (w 2.3-6.4) in its own priority-2 viewport, pale and
      tinted the checker's colour; it covers about x 20-480 of the 496
      picture behind the cards. With the checker hidden only the corners
      are black; with 0x30200-0x30310 hidden the whole picture behind the
      layers is black. A photo put in the checker's place would show only
      in the corners while the car is drawn.
    - **The panel's icon** (wheel / pedals): priority-3 viewport, nodes
      0x5693C-0x569BE (moving), kept.
    - **The lap badges**: layer 0, tile rows 14-15 (y 112-127), screen
      columns 9-11 ("8"), 24-26 ("4"), 39 ("2", the rest of it beyond);
      nothing else on those rows. A rectangle x 64-328, y 112-128 of layer
      0 holds them (the "4" badge crosses the gap 194-204 between Scud's
      cards, so it must be hidden, not only covered).
    - **"Course decided"** (f1950): layer 0 the title (no digit) and the
      badges, layer 1 the panel's caption changed to "course decided",
      layer 2 the four cards (none bright) and the best-time line; no
      bracket. No small map on this screen.
    - **The small map is the car select's**: layer 1, a 40x40 badge at
      (376,16) (the course's outline on its colour; a grafted Scud course
      will show BEGINNER's, not checked), beside the car select's countdown. Decision 4's
      swap belongs there.
    - **Wide**: the select is not spread (`hud_select` false: one car
      viewport; `spread 0, select 0`): the layers are the 4:3 picture
      centred (at 1280x400: k = 400/384, x from 381.7), the checker's 3D
      fills the width. Canvas's game rectangle is that centred 496x384
      area at the layers' scale.

### A second select, the row turned off

  - **A second select, the row turned off** (2026-12-04): a bug found by
    reading: with `ask` false (the row off, or linked play) the hook still
    held the last pick in `want` and grafted it at the next select without
    asking. Now `Hook::frame` drops `want` whenever `ask` is false; a race
    already on a Scud course keeps it to the attract. Checked headless
    (SUPER BEGINNER, a second credit at 12000): row kept on, the select at
    12025 asks again and the second race is SUPER BEGINNER in its toy
    room; row off from frame 6000, the first race goes on to its undo at
    10489 ("ROM as before"), the select at 12025 is Daytona's own and the
    second race is Daytona's BEGINNER in its own scenery (pictures at
    14800). The window's turning-off path (pause menu) not run by hand.

### The HUD map

  - **The HUD map** (2026-12-04; our board, PE BEGINNER race and the
    graft; `M3_PICK` / `M3_PRINT_TREE` on `--dump-3d` frames, `M3_DMA_LOG`,
    `M3_RAM_WATCH`, `--watch`, the new `M3_DL_WATCH` (CPU writes to a
    display-list word)):
    - PE's map is display-list node 0x800B40 (matrix 0x21) -> culling node
      **0x557FE** (node number 0x4B5 in the program's node table at RAM
      0x711278): three VROM models. The flag and the arrow are nodes
      0x800B4A / 0x800B54 (matrices 0x22 / 0x23; node numbers 0x5A0 /
      0x5A3). The display list is built in RAM (0x660010..) and DMAed;
      matrices from RAM 0x66B040 on.
    - **The map models are in world coordinates**: the arrow's matrix taken
      into the map's frame (inverse of matrix 0x21) is exactly the player's
      (x, z) (car block +0x1C / +0x24) at three frames, the flag's another
      car's. The map turns with the car (heading-up).
    - **Routine 0x64780** draws it: translate to a fixed place (RAM
      0xCF92C: 2533.3, -1600, -4133.3), turn 90 degrees about x and by the
      car's -heading about y, translate by -centre, scale, emit the node
      number; all from a **per-course record at 0xCF950 + course * 0x18**
      (course byte 0x105FC4; RAM, a boot copy of ROM 0xFFECF950): node
      number, a float (0.3 on BEGINNER, not known), scale, centre (x, y, z).
      BEGINNER: 0x4B5, scale 4, centre (33.2, 0, -17.4) = its road's
      bounding-box centre (33.5, -17.8); MEDIUM 0x4B4, scale 2; EXPERT
      0x78A, scale 1. Scale times the road's diagonal: 2998 / 3045 / 3225.
    - **Scud's map** is the same idea: a node per course in its boot block,
      **BEGINNER DAY 0x413A4, MEDIUM 0x4152A, BEGINNER NIGHT 0x41318,
      EXPERT 0x41458, SUPER BEGINNER 0x483C6** (seen in each course's race,
      the map viewport 160x160 at 336,192), its models in world coordinates
      too (shown by the result below).
    - **Done**: the graft writes BEGINNER's record in RAM (scale 3000 / the
      Scud road's diagonal, centre its bounding box's; undone with the
      rest), and the walker draws Scud's map node from the scenery pack's
      memories (the whole culling RAM is in the pack) in place of node
      0x557FE (`DomePack::map_node`, `scud_map_node(n)`, set when a pack is
      loaded). Daytona's flag and arrow land on Scud's line on all five
      courses (`--scud-course N`, 4800 / 5400), the map turns with the car,
      and the wide HUD moves it right with the rest (960x384 `--wide`).

### Lighting and fog

  - **Lighting and fog** (2026-12-04; `M3_PRINT_VP`, `M3_RECORD_TEST`):
    - Both games keep the sun in **eye space**, worked out each frame (it
      turns with the camera). PE's BEGINNER sun taken back through the
      camera (view = world * camera * matrix 0) is the same world vector at
      three frames, (0.452, 0.892, -0.012); so the conversion is right.
    - PE's BEGINNER scenery viewports: ambient 0.922, sun 1.0, fog colour
      (0.863, 1, 1) at density 0.0001; its cars' viewports ambient 0.6.
    - Scud **changes its lighting along a course**: scenery ambient 0.506
      (BEGINNER DAY), 0.698..0.788 (SUPER BEGINNER), 0.714..0.773 (BEGINNER
      NIGHT, which also has places with fog density 0 but start 0.2 and a
      yellow colour (0.867, 0.867, 0.439): a flat 20% tint); its world sun
      differs by place too. Its cars' viewports: ambient 0.525..0.6.
    - **Done**: the pack (version 5) records per sample the lighting of the
      viewport its first section is in (world sun, intensity, ambient, fog
      colour, density, start, ambient); `DomePack::substitute` gives the nearest
      sample's into that viewport (vertex light and the shader's) when the
      pack is Scud's (`own_light`; `M3_PE_LIGHT` debug keeps PE's). Cars
      keep PE's car lighting (close to Scud's). Measured on 15 frames of
      all five courses: 2..13 levels darker on average (of 255), up to 36%
      of pixels changed (BEGINNER NIGHT's tint); the dome (BotE) unchanged.
      An older pack is not loaded: the window makes it again (`made()`
      checks the version).

### Laps, with a test autopilot

  - **Laps, with a test autopilot** (2026-12-04): `cab603_headless --drive F`
    steers player 1 from frame F toward a point of AI line 0 ahead of its
    own (car +0x116 / +0x118, the line's count from e1), heading from its
    motion; gas and brake stay the script's (`M3_DRIVE_EVERY=N` prints
    position, speed, point, lap; `M3_DRIVE_STATE=1` the flags and other
    cars). It drives Daytona's own BEGINNER at 4-5 laps before the time
    runs out at lap 5 (it scrapes and runs ~22nd: too slow to finish, on
    Daytona's own course too; GAME OVER on time is no sign of a fault).
    Two faults found with it, both in the road lookup:
    - **Triangles**: Daytona's walk 0x34FF4 tests a quad's third edge
      (corners 2-3) only when the attribute's **bit 0** is clear; all of
      Daytona's triangles (corner 3 = corner 2) and only they have it (29 /
      99 / 431 on its three courses; their low byte 0x45). The graft wrote
      0x04 everywhere, so on a Scud triangle the empty edge counted as
      "outside", the walk left through it (no neighbour) and the lookup
      failed; 0x34E30 retries at x / z + a little, then leaves the height
      as it was: the car drops to y -0.1, is put back, and stops dead
      (EXPERT at (-163.7, -466.7), quad 502; MEDIUM / BN / BD have 58-303
      triangles, SUPER BEGINNER none: the one course that ran laps). Fix:
      the low byte 0x05 on triangles (tool and program, still byte-equal).
    - **MEDIUM's road passes over itself** (its bridge: road at y 95-100
      over road at 0-3, 26 cells of 16 units; no other course of either
      game has quads overlapping in (x, z) more than 3 apart). The walk is
      flat and takes **the first island of the cell's list** that holds
      the point (entries tried in list order, by their links): with Scud's
      order the car fell from the bridge to the lower road and broke up
      (frame ~5652, (-47, 99, 72)); with the upper quads first it crashed
      under the bridge instead (checked both: `SCUD_UPPER_FIRST=1` in the
      tool). Fix in the program's graft (`Graft::levels`): those cells'
      lists kept in both orders; each frame `levels()` writes the order
      for the car nearest the cell (the player's if within 48 units; height
      above the cell's middle: upper first). Not in the tool's ROM (a test
      ROM from `scud_course.py` still has Scud's order there). Two cars on
      both levels in one cell at once: the nearer one wins (not seen).
    - Seen after both fixes (`--scud-course N --drive 3000`, gas held, to
      12000): laps counted on every course (BEGINNER DAY 2, MEDIUM 1 over
      and under its bridge, BEGINNER NIGHT 1, SUPER BEGINNER 4; EXPERT
      through its old hole, lap 1 unfinished), each ending in GAME OVER on
      time. Left: EXPERT (frame 4447) and BEGINNER NIGHT (4130) spin or are
      put back on the road when the autopilot drops its wheels off the edge
      at 320+ km/h: **Scud's four AI lines run near the road's edge** (on
      BEGINNER NIGHT all four within 2.5 units of the left edge where
      Daytona's spread over the road), and line 0 is followed tightly. The
      wheels there are on the 0x95 band, now with the triangle bit; the
      autopilot's line, not the lookup. Not looked at: AI cars on MEDIUM's
      bridge cells; whether Daytona's AI cars on Scud's edge-hugging lines
      race well.

### The blue gaps

  - **The blue gaps** (2026-12-04): not gaps off Scud's line but **Scud's
    recorded run never went round the course**: held gas without steering,
    Scud's car hit the walls and crawled (MEDIUM: ~50 units per 100 frames,
    stopped dead at sample 3700 of 6064, the camera at the origin after;
    the other courses ~3000 units of path, under one lap). Daytona's camera
    was 100-470 units from the nearest sample over most of a MEDIUM lap and
    the scenery all blue (`M3_PRINT_DOME`, distances per frame). Now the
    pack's run is **steered** (`ScenerySource::steer`, `Steerer` in
    `dome.cpp`, as `--drive`): from frame 2600 the wheel turns toward a point
    of the player's AI line ahead (Scud: car block 0x181200, line base
    +0xF0, point byte offset low half of +0xFC, e1's four (pointer, count)
    pairs from work RAM 0x104F2C; steering sign as Daytona's). Every course
    now laps two or more times by frame 9000 at 250-340 km/h
    (`M3_STEER_EVERY=N`, debug: position, speed, point). Daytona's camera's
    nearest sample over 5000 frames of `--scud-course N --drive 3000`:
    median 1.1-3.1 units, 95th percentile 6-14, max 11-42 (MEDIUM); no blue
    seen on any course. Packs 37-42 s to make.

### Yellow streaks

  - **Yellow streaks** seen with the full packs (MEDIUM, EXPERT: see-through
    yellow panels and a white beam beside the road): Scud's **sun flare**,
    nodes 0x41746-0x417b4 (a ring round the camera, viewport 0x8000E8),
    0x41624 (viewport 0x800074) and 0x41804 (5.1 units ahead of the camera
    every frame), which lie inside the backdrop range 0x41620-0x41820 but
    are drawn in **priority-3 viewports** (after the course, depth cleared:
    over everything, the HUD's level; Scud's viewport list: 0x800122,
    0x8000E8, 0x800074, 0x800000 at priority 3). Found with `M3_PICK` (an
    alpha triangle 4.3 units from the eye) and a debug print of the node
    and viewport of each model. Drawn as scenery in Daytona's viewport they
    stood in front of the road. The recorder now **takes no section from a
    priority-3 viewport** (`Walker` `vp_pri < 3`); pack version 6 (Scud's
    and the dome made again; the dome looked the same: roof, waterfalls).
    Daytona has no Scud sun flare now (not missed: it followed Scud's
    camera).

### Seen in the window

  - **Seen in the window** (2026-12-04, 960x540, unthrottled, Courses on,
    our select): MEDIUM and EXPERT show Scud's own HUD map (flag, arrow on
    the line) and Scud's lighting (MEDIUM's warm canyon, sun and clouds over
    the town). `cab603 --drive F` (the autopilot now in `src/games/daytona/drive.h`,
    shared with `cab603_headless`) took MEDIUM from the rolling start through
    the town and canyon to RESULTS (time out in lap 1, as headless); the
    attract after it Daytona's own course again (graft undone).

### The AI cars blinking

  - **The AI cars blinking** (the maintainer's 780M PC report, 2026-12-04; fixed
    the same day). Daytona decides per car each frame whether to draw it,
    in **0x42814-0x429F0**: frustum tests, then **0x21A28**, then the
    level of detail by distance into car **+0x108** (0 = not drawn; 1-4);
    0x42D28 lists only cars with +0x108 set for drawing (0x416F8). 0x21A28
    passes a car when it or the camera's car carries flag 0x200 in +0
    (set / cleared by **0x21A98** from per-course segment pairs, table at
    program RAM 0xC0558: Daytona's places where a car is always drawn),
    else asks **0x54B9C**: the camera's section (the view object
    [0x7379C8] +6, a quad, through e10) must have its bit set in the row
    car **+0x10** points at. +0x10 is set by **0x219B8**: e11 ([0x105F8C])
    + row (segment +0x112, through 0x54010: unchanged except on course 0)
    x (section count / 32 + 1) words; bit n is bit n & 31 of word n / 32,
    from the low end. **e11 is a visibility table**: a row per segment
    (rows as many as sections, the spare ones unused), a bit per camera
    section that sees a car in that segment. Scud's is the same table
    (Scud's 0x1F994 indexes it by its car +0xFA, which equals Daytona's
    segment at the same place). The graft copied Scud's e11 as it was but
    had scaled e10's section numbers to Daytona's 283 (above), so the rows
    were read 9 words wide in place of 14 (BEGINNER DAY): askew from row
    1 on, bits from other rows and sections; most near cars hidden, some
    shown as the camera crossed sections. Found by: a crashed car beside
    the road drawn at frames 4544 and 4562 and not between (BEGINNER DAY,
    `--drive 3000`); `M3_PRINT_BIG` on `--dump-3d` frames (not in the
    game's display list: the game's choice), `M3_RAM_WATCH` on that car's
    block (the writer of +0x108, then +0x10). **Fix** (graft, program and
    `scud_course.py`, still byte-equal on all five courses): when the
    sections are scaled, e11's rows are made again at Daytona's width, a
    bit set where any Scud section scaled onto it had one (only more
    cars, never fewer, than Scud's own table shows). Measured with
    `M3_PRINT_BLINK=3000` (frames 3000-8000, `--drive 3000`; car-frames
    with a car within 80 units drawn, before -> after): BEGINNER DAY
    1874 -> 13605, MEDIUM 1421 -> 15122, BEGINNER NIGHT 6094 -> 17561,
    EXPERT 1095 -> 15363, SUPER BEGINNER (180 sections: never scaled)
    22366 both. The race changes with it (0x54B9C has other callers:
    0x2D770 in the car code, 0x5ACB0..; the AI and contacts used the
    askew table too). Left: 2-7 short blinks a course over 5000 frames
    (Daytona's own BEGINNER 0): most pass the section test (the frustum,
    around crashes), one fails on Scud's own data; 0x21A98's segment pairs
    are Daytona BEGINNER's (cars always drawn at arbitrary Scud segments:
    only more drawing); 0x42D28's draw-order zones by segment (per-course
    table 0xC5114: BEGINNER 115 / 128 / 140 / 146) likewise BEGINNER's.
    Not yet seen in the window or on the 780M PC.

### Off the road: Scud's run-off was made a wall

  - **Off the road: Scud's run-off was made a wall** (2026-12-04; the
    user's 780M PC report: no going onto the grass or anything off the road).
    Scud's cross-sections: road (kind 1) | kerb (8, 0.5 wide) | a ~4-wide
    strip (kind 2 or 10; 6 between kerbs at the pit fork; 10 also BEGINNER
    DAY's pit lane) | the outer 8-wide band (5); SUPER BEGINNER has no 2 /
    6 / 10 at all. The graft gave every kind but 1 / 8 Daytona's 0x95.
    Tried with `M3_DRIVE_OFFSET=U` (new: `--drive` and the pack runs'
    steering aim U units to the right of the line; - left) and the tool's
    `--kinds 5=0xNN` on SUPER BEGINNER: with 0x95 or 0x9D the car cannot
    put a wheel on the band (stops at x 143.4, the band at 144.5), with
    0x92 / 0x8A it drives on it at ~90-100 km/h. **Scud itself**
    (`--make-scenery N` with the offset; the packs put back after): its car
    stops at the band too on SUPER BEGINNER (x -143.2): kind 5 is a wall
    in both games, the walled oval is right; on BEGINNER DAY it runs ~95-105
    km/h on kinds 2 / 10: run-off. **Fix** (graft, program and tool, still
    byte-equal on all five courses): 2, 6, 10 -> 0x8A (**6 corrected
    2026-12-16**: a wall, 0x95; "Kind 6 is a wall") (Daytona's own, ~2-4
    wide strips; slows the car as Scud does). Not 0x92: with it MEDIUM
    hangs at ~5440 after a stray read of 0x00800000 at pc 0x47270 (likely
    an effect reading one of BEGINNER's replaced tables; not followed).
    Kind 9 (1-2 quads a course) stayed 0x95 (**corrected 2026-12-05**: it is
    the pit-in bar across the pit lane's mouth, now 0x8A; "Scud's pits"). MEDIUM with the offset: the
    player's wheels on 0x8A in 104 of 440 wheel samples (before: 1).
    Daytona's 0x89 (thought its pit lane) not tried for kind 10.

### Where Scud's odd kinds lie

  - **Where Scud's odd kinds lie** (2026-12-05, quads' corners by kind,
    a scratch script over e6 / e8; for the pit plan): kind 6 only on
    BEGINNER DAY / NIGHT, a long thin strip (BD x 168..176, z -260..252;
    BN x -98..-94, z -194..338): the wall between the pit lane and the
    straight (a wall in Scud: "Kind 6 is a wall", now 0x95). Kind 9, 1-2 quads a course (BD x 176..200
    z 240..248; MEDIUM x -38..-21 z 268..284; BN x -140..-132 z 256..264;
    EXPERT x -405..-380 z -50..-30): beside where kind 6 ends on BD / BN,
    perhaps the pit's end or a box (guess; **it is the pit-in bar**, found
    below; now 0x8A, driven over). Kind 10
    (197-587 quads) lies all round each course, so it is not only the pit
    lane. SUPER BEGINNER has only kinds 1 / 5 / 8. Not yet tied to Scud's
    pit behaviour (the pit plan, PROGRESS).

### Kind 6 is a wall (2026-12-16)

  - **Kind 6 is a wall** (the maintainer's SER8 report: on BEGINNER NIGHT
    the car drove onto the pit wall by the finish line). Scud's own race,
    the pack run steered off the line (`M3_NO_PIT_RUN=1
    M3_DRIVE_OFFSET=-22 M3_STEER_EVERY=20 --make-scenery 2`, `M3_PACK_OUT`
    to a scratch file): on the start straight (x -79, heading -z) the car
    is held at x -92.6 from z 60 to z -57 (320 -> 90 km/h, scraping), and
    passes only past z -58 (a gap: the pit exit). The graft (`--scud-course
    2 --drive 3000`, the same offset) drove through at 315 km/h: the graft
    gave kind 6 Daytona's run-off 0x8A ("Off the road" above). **Fix**
    (program `kind_attr` and `scud_course.py`): 6 -> 0x95; the graft's car
    is now held at x -93.0 and let through at the same gap. Kind 6 lies only
    on BEGINNER DAY / NIGHT ("Where Scud's odd kinds lie": the pit wall, no
    longer a guess); the pit routes pass beside it, not over it.

### AI cars stopping

  - **AI cars stopping** (the same report: they smoke, crash and stop too
    easily). Measured with `--drive 3000 M3_DRIVE_STATE=1
    M3_DRIVE_EVERY=60`, frames 4000-8000: an AI car counted still when it
    moved under 20 km/h in 60 frames (of 67 samples, cars 1-7). Daytona's
    own BEGINNER: none. After the fix: BEGINNER NIGHT 3, SUPER BEGINNER 2,
    BEGINNER DAY 22 (before 23-27), MEDIUM 48, **EXPERT 139** (before
    about the same: 16-41 a car). Part of it was the walls: three of
    EXPERT's four AI lines cross kind 10 (7-31 points), a wall before.
    Not Scud's lines in general: across the road they lie as Daytona's
    (median 0.35-0.5 of the width, 2-3 units from the edge at the 5th
    percentile, both games). EXPERT's worst place: (290, 280), a climb at
    y 67-78 where line 0 runs 0.9 from the band (car 4 still there, word
    +0 0x79142881). Open: what stops them there; the point fields after
    (x, y, z) (a float ~1.4 in Daytona, 0.85-1.5 in Scud, then halfwords)
    not compared.

### What stopped them: holes in the road lookup

  - **What stopped them: holes in the road lookup** (2026-12-04). At
    EXPERT's kink (297, 72, 270; Scud's segment 216) the stuck cars' y
    jumped 71.5 / 53.5 / 35.5 from frame to frame. A car's y is **the mean
    of its four wheels' heights** (car +0x128 / +0x134 / +0x140 / +0x14C,
    times 0.25 at 0x203E4, after 0x2F850 placed the body at 0x203B0); a
    wheel whose lookup fails gets -0.1 (0x34E30), so one lost wheel takes
    18 off y. The lost wheels stood at z 271.6-271.9: inside road quad 217
    (z 271.58-282), but in grid row 80 (z 256-272), and **Scud's list for
    that cell has no quad 217**. Scud's cell lists are not complete
    covers: every course has quads that reach into a cell without being
    in its list (31-200 (quad, cell) pairs a course, up to 4.8 square
    units; kerbs most, road 10-36). Scud's cell rule also truncates x / z
    before adding 1024 (cells a unit off for negative x), Daytona's
    (0x34BDC) truncates after: `trunc(x + 1024) >> 4`. Daytona's walk has
    no fallback, so a wheel there finds no road. Found with
    `M3_RAM_WATCH` on car 2's y and wheels (the writers 0x203B4 / 0x203EC,
    0x20268..; -0.1 = 0xBDCCCCCD) and `M3_DRIVE_WHEELS=N` (new: car N's
    four wheels in the `--drive` report). **Fix** (graft, program
    `complete_cells` and tool, still byte-equal on all five courses):
    every quad whose area clipped to a cell of Daytona's grid is over
    1e-6 is added to that cell's list after Scud's own entries, by quad
    number (computed in doubles, the same operations in both;
    `scud_course.py --lists` keeps Scud's lists). Measured (as above,
    frames 4000-7000, before -> after): BEGINNER DAY 10 -> 0, MEDIUM 12
    -> 0, BEGINNER NIGHT 3 -> 0, **EXPERT 34 -> 8** (a pile-up at the
    hairpin near (141, -556), the cars out within ~3 samples), SUPER
    BEGINNER 2 -> 3 (a changed race; noise). The player's runs as far or
    further (MEDIUM 230 -> 338 km/h at frame 6960). Not yet seen in the
    window or on the 780M PC.

### Scud's objects

- **Scud's objects** (the maintainer's report, 2026-12-04: night planes,
  MEDIUM's face over the tunnel, BEGINNER DAY's sea life, SUPER BEGINNER's
  pins / tank / cat / rat missing from the grafted courses). Found on our
  board, Scud's own steered pack runs (`M3_PACK_DUMP=200`, new debug: the
  run's 3D memories every 200 frames from 2600 into `--out`; `M3_PACK_OUT`
  writes the pack elsewhere than `cache/`), each frame drawn with the
  pack's ranges hidden (`M3_HIDE=50000-100000,41620-41820,4c100-4c6d0`,
  `M3_NO_LAYERS`): much more than the report is outside the recorded
  ranges. BEGINNER DAY: yachts, palms, rocks, the bridge's cables;
  MEDIUM: waterfalls, trees, torches, statues; BEGINNER NIGHT: planes, a
  train on a bridge, red cranes, light glows; SUPER BEGINNER: pins, toy
  tank and car, cat, teddy bear; EXPERT: a few banners only.
  - They are **models in the boot-loaded blocks** (words 0x30000-0x4C6CE,
    shared by all courses, already in every pack's memories) placed by
    **per-frame display-list nodes** (SB frame 5000: the pins are viewport
    1, nodes 0x80125C-0x8012C0 each with its own matrix over model node
    0x4A518; the toys viewport 2, nodes 0x4686E..; the course is viewport
    0). Static nodes reached outside the ranges (`M3_SECTIONS`, now also
    with `--from-3d`) per 4 KB block: 0x32000-0x38000 and 0x42000-0x46000
    on every course, 0x38000-0x3E000 on BEGINNER DAY, 0x4A000-0x4B000 on
    SB. No address range separates them from the cars: hiding
    0x30000-0x40000 takes the yachts, cables, torches and train but also
    the cars' textures, and leaves palms and waterfalls (in 0x4xxxx).
  - Scud's SB pins are a game: hit by the car (they fall), a pin map on
    the tile layer bottom left counts them (the maintainer: a strike and maybe a
    mouse event after). The recording can show them only as Scud's car
    left them; hitting them with Daytona's car needs our own code.

### The objects recorded and drawn

  - **The objects recorded and drawn** (2026-12-04; the plan's steps 1-3,
    `dome.*`, `Scene::record`; packs version 7). The pack run also records,
    below priority 3, every static node reached **outside** the ranges
    (`SectionRecord::objects`): its node, its parent's matrix relative to
    the camera (as the sections') and its own origin in world space. Those
    within 8 units of one of **Scud's 40 cars** (blocks 0x181200 + n x
    0x300, n 0..39, x/y/z +0x1C/+0x20/+0x24; blocks 40+ zero) are dropped:
    the cars, their sparks and smoke (with only 8 blocks looked at,
    SUPER BEGINNER kept 100k instances; with 40, 37k). An object is one
    instance while its matrix stays within 0.01 (rotation) / 0.05
    (translation); the game's per-frame matrices are not equal to 1/100.
    Listed per sample (sparse: `obj_first` / `obj_ids`). **Moving or
    still** (decided at the pack's making, `obj_moving`): moving if seen in
    under 8 samples, or if another instance of the same node within 2
    units is never drawn in the same sample with it (a rocking toy's poses
    come round again, so each is seen in many samples: drawn as still, the
    12 nearest samples drew every pose at once, a blue blob over
    SUPER BEGINNER's road: Scud's rocking horse; standing pins are drawn
    together and stay still). Still ones: those of the 12 nearest samples,
    each once; moving ones: the playhead's sample (as the dome's birds).
    On load they join `sections` / `mats` after the course's
    (`course_sections`), so `draw_dome` (now `DomePack::substitute`) is unchanged.
    - Per course (instances; moving by samples / by poses / still): BD
      55.6k (51.5k / 3.8k / 254), MEDIUM 68.6k (67.3k / 658 / 631), BN 45.0k
      (41.6k / 2.4k / 982), EXPERT 29.3k (28.0k / 535 / 793), SB 36.6k
      (34.0k / 2.4k / 282). Packs 24-36 MB (were 19-32), ~40 s each as before.
    - Nodes 0x42A56-0x42AC4 (every course, ~6 a sample, viewport top node
      0x800274 with the sea) draw nothing: Scud's frame and ours are pixel
      equal with them hidden (`M3_HIDE` / `M3_OBJ_HIDE`). Left in.
    - **Seen** (headless, `--scud-course N --drive 3000`, frames
      3400-6600, old and new packs side by side): BEGINNER DAY the
      bridge's cables, palms, a yacht's sail; MEDIUM the torches' flames;
      BEGINNER NIGHT the plane on the apron and the fires; SUPER BEGINNER
      the pins (standing), candles, toys, the rocking horse (checked
      against Scud's own frame of that sample, `M3_PACK_DUMP_AT`); EXPERT
      little changes (few objects). No Scud car drawn anywhere. GPU: 0.1-1.5
      ms more a 1920x1080 picture on the HD 620 (`M3_DRAW_REPEAT`).
      Not seen: MEDIUM's face over the tunnel (not in these frames; it
      was never drawn: a LOD table of nodes, fixed 2026-12-05, below).

### SUPER BEGINNER's bowling game in Scud's program

  - **SUPER BEGINNER's bowling game in Scud's program** (2026-12-04,
    study for the plan; on our board, Scud's steered pack run of SB, new
    debug `M3_PACK_RAM_AT=F,..` (main RAM into `--out/ramF.bin`) and
    `M3_PRINT_NODE=HEX` (a node's objects' world origins every 100
    frames); `M3_RAM_WATCH`, `fn.py --set scudplus`; addresses in
    `program_map.csv`, `sb_*`). The pins are model node 0x4A518, ten of
    them in a triangle at x -127.5..-136.5, z 130 / 140 / 150 / 160
    (3 units across, 10 along), held up in a pinsetter (drawn y 22.9),
    lowered to the floor (~3.2) as the player's car comes near (f3975 in
    that run), lifted again after. Each pin has a record (0x151000, 0x5C
    each: state bits, position, a velocity, angles, a 3x3 rotation, the
    drawn position). The hit test: six spheres per pin (offsets turned by
    the pin's rotation) against a sphere at the car's position; a hit
    pushes the pin (0x4E06C) and marks it. **Each lap is one ball**, two
    laps a bowling frame: when the car has passed, the pins hit are
    counted; ten is a STRIKE, else the count is kept and "PIN LEFT n"
    flashes for 120 frames; a ten-frame score (strikes and spares with
    their bonuses) shown as "BOWLING SCORE n". A pin map (frame and a pin
    tile per pin standing) on the tile layer. After a strike, at the next
    lap six objects are put in a row across the lane (y 15, z 150) and
    animated (state 15): the mouse event the maintainer remembers (guess; the
    model not yet identified). It runs only while the lap is at most 20.
    Daytona's car on the grafted SB (`--scud-course 4 --drive 3000`)
    passes through the same place each lap (x -133..-138, z 120-180):
    the graft keeps Scud's world coordinates, so the pins can sit where
    Scud has them. The steered pack run hits one pin a lap (no strike).

### The bowling game in Daytona

  - **The bowling game in Daytona** (2026-12-04, plan steps 1-2;
    `src/games/scud/scud_bowling.*`, our own code, modelled on what Scud does):
    - Drawing: the pack's pin matrices are plain world matrices (identity
      rotation, translation = Scud's pin position; `M3_PRINT_PINS=1` at
      load lists them), so our pins are `RaceExtras::objects` (node 0x4A518 +
      a world matrix) drawn in `DomePack::substitute` (items) after the pack's
      sections the same way; the pack's own pin objects are left out
      (`RaceExtras::objects_hide`). Seen standing where Scud's stood; Daytona's
      car drives through them each lap.
    - Physics (ours): a pin is 3 spheres on its axis (heights 1.8 / 3.7 /
      5.1, radius 1.0-1.3) and a foot ring of 4 small ones; centre of mass
      2.6 up; moments 4.0 across, 0.6 along; gravity 40 units/s^2; 4 steps
      a board frame; impulses with friction against the deck (flat at
      0.3), between pins (big spheres only), and against Daytona's player
      car (PE's block 0x501080: 3 spheres of radius 1.2 along its heading,
      1.0 up; its velocity from the last frame's place). Arcade touch: a
      hit pin leaves at least 1.1x the car's speed along the hit and a
      little up (pure impulses gave 26 units/s from a car at 84: weak). On
      the deck rolling dies down (spin x0.98 a step); a pin asleep after 30
      slow frames; one 120 units off or 30 below is gone.
    - The pinsetter (ours, as Scud's looks): pins held at 20; lowered in
      30 frames when the car comes within 110 of the deck (heading to it);
      the ball ends when the car is 60+ away and the pins are still (or
      after 345 frames): pins not upright (axis y < 0.85) or 2+ from their
      place are down; 2 s later the standing ones are lifted, the fallen
      swept away; after the second ball or a strike all ten set again.
      A new game each time SB is raced. Player only (as Scud: the AI cars
      pass through).
    - Checked: headless `--scud-course 4 --drive 3000` to 12000:
      balls 7, 0, 4, 0, 4, 0 (the autopilot's line misses the edge pins on
      second balls), runs repeat; the window (`M3_SCUD_COURSE=4`, the
      autopilot) the same first ball and pins seen flying. `M3_NO_BOWLING=1`
      (headless) turns it off; `M3_PRINT_BOWLING=1` each ball, `=N` a trace
      every N frames.
    - **The game on screen** (step 3): ten-pin scoring (`score_of`: a
      strike adds the next two balls, a spare the next one, the tenth frame
      its bonus balls; 14 cases checked by a small test, also the 300 game);
      after ten frames the pins stay up. Our overlay (`draw_hud`, our own
      5x7 letters) drawn into the layer above the 3D right after the tile
      generator, in both programs (the window: a `Hud` copy handed with each
      frame): a pin map (lit = standing; the head pin lowest, the car's
      right on the right: from the approach lower x is to the right, found
      by the STRIKE letters below; first drawn the other way round) and FRAME / SCORE at the left middle (bottom left
      is Daytona's own: "MAX SPEED RECORD"), after a ball "STRIKE!",
      "SPARE!", "n PINS LEFT", "GUTTER" or "MISS" in the middle for 2 s
      (flashing the first second). It is drawn inside the arcade's 496
      columns like the game's HUD: widescreen's spread moves the map to the
      left edge with the rest, and a band behind the message keeps it one
      piece across the middle (without it the spread split "3 PINS LEFT").
      Seen headless (496x384) and in the window at 960x540;
      `M3_BOWLING_KNOCK=1` (debug) kicks every pin over as it lands:
      STRIKE! and the score 10 / 30 seen. Not seen: a real strike or spare
      by the autopilot (its lines pass beside the edge pins: gutters are
      real, the lane is wider than the pins). Daytona's own BEGINNER shots
      unchanged.
    - **After a strike: STRIKE in 3D letters** (step 4; "the mouse event"
      the maintainer remembered is, in Scud's program, this). Found by forcing a
      strike in Scud's own SB pack run (debug `M3_PACK_POKE=F,ADDR,VALUE..`:
      the ten pin state words 0x151000 + n x 0x5C set to 3 at frame 4200,
      before Scud counts the ball) and listing the objects near the deck
      (debug `M3_PRINT_NEAR=X,Z,R`, with their parent matrices): six nodes
      seen only then, 0x37A56 0x37A60 0x37A4C 0x379E8 0x379FC 0x379B6, the
      letters S T R I K E, at x -126 .. -141 (3 apart), z 150, scale 2,
      ~500 frames after the strike for ~1430 frames, all hopping together
      (parent y 5 .. 14.75, about 110 frames a hop) and turning a full
      circle on some hops. Scud faces them to its oval's other straight
      (read from our approach they are mirror writing). Ours
      (`Game::objects`): the same nodes from the pack's memories (the boot
      blocks every pack holds), facing the coming car, a parabola hop of
      9.8 every 55 frames from y 5, a turn every other hop; from the strike
      for 1430 frames or until the next rack is lowered. Seen headless
      (`M3_BOWLING_KNOCK=1`, frame 4360, 1984x1536 crop): "STRIKE" in cyan
      over the deck, readable from the approach.

### MEDIUM's face: a LOD table of nodes

  - **MEDIUM's face: a LOD table of nodes** (studied 2026-12-04, fixed
    2026-12-05). In Scud's MEDIUM (its own race and Daytona's graft) the
    arch past the START banner was black (a blue hole in Daytona), where
    the arcade shows a carved stone head (the maintainer's video of another
    port, looked at as a picture). **Cause**: the head hangs under a
    culling node (culling RAM 0x36a78 in Scud's pack-run frame 3200) whose
    word 0 has bit 3 (a 4-entry LOD table) and whose child pointer
    (0x036a82) lacks bit 24: the table's entries (0x36a86 near, 0x36a90
    far) are culling nodes, each with its head model in VROM (the far one
    0x1945284). Our walk drew the first entry as a model (polygon RAM
    0x36a86: nothing), so the head was never drawn. Now such entries are
    walked as nodes (TECHNICAL 5 "LOD"). How found: the head's texture
    (page 0, x 512 y 256, 128x128) was in texture RAM all race but no
    walked polygon used it; VROM polygons using it led to models
    referenced from that table.
    **What we saw through the hole was not the head**: ~50 polygons with
    the cliff texture (tex0 0xd838, x 1792 y 0) facing away from the
    camera, the back of rock behind the arch, rightly culled (as
    Supermodel; MAME culls nothing, so its grey shape there is the same
    rock). The idea of drawing back faces (2026-12-04) is dropped:
    culling stays. Checked: Scud's own MEDIUM, 32 snapshots of the pack
    run: the head from frame 3000 to 3400 and at 6400-6600 (the next
    lap), nothing else changes; Daytona's MEDIUM from the existing pack
    (version 10, no remaking needed), the head in the arch at frame 3700;
    Daytona's own BEGINNER race (7 frames 3000-4800): identical pixels.
    **The other courses** (2026-12-05): pack runs of Scud's courses 0, 2,
    3, 4 and BotE's dome (`M3_PACK_DUMP=300`, 17-21 snapshots each) drawn
    with the old and new rule: BEGINNER DAY gains the silver mouths at
    the ends of its elevated tubes (they ended in mid-air) and a
    white-sailed ship behind the buildings; EXPERT an iron railing by
    the water; BEGINNER NIGHT a few pixels (far objects); SUPER BEGINNER
    and the dome nothing. No pointer of a type the walk ignores
    (`link()`'s default) in any of these snapshots. The dome's lap looked
    at as a sheet: no holes. Debug kept: `M3_PRINT_CULL=TEX0` (tex0
    with the pack's page bits: a pack's are 0x20xxxx).

### Scud's own race tune

  - **Scud's own race tune** (2026-12-04; the maintainer's item 10). A grafted
    course played Daytona's BEGINNER music (its DSB2 stream 06,
    `5177B0-6B2500`). Now `D2Board::race_music`, a DSBZ80 of its own loaded
    from Scud's `dsb_prog.bin` / `dsb_mpeg.bin` when the graft is first
    made (window and headless), plays the course's tune in its place:
    `apply` sets `Dsb2::swap_start = 0x5177B0` and the tune (BD 3, MEDIUM 1,
    BN 2, EXPERT 5, SB 4: Scud's own race list, 14) and starts the Z80
    board silent (its program needs 1.5 s); a DSB2 play from that start
    address is muted there and the Z80 board gets `AF 6F n`, its volume
    the DSB2 player's volume registers (so Daytona's fades follow) times
    2: Scud's tunes alone are 1260-1790 rms against Daytona's 06 at 2970
    (`--dsb-track`, 5-40 s). A stop or another play on the DSB2 ends it
    (`AF 6F 00`); `undo` clears both. Checked: headless EXPERT
    (`--scud-course 3 --wav`, `M3_LOG_DSB=1`): the race play at 29.5 s of
    the board's clock, tune 5 looping, the mix 2400-2800 rms in the race
    (Daytona's own BEGINNER race 2500-3050), peak 23.7k; the window
    (`M3_SCUD_COURSE=1 M3_AUDIO_WAV=...`): tune 1, music unbroken at the
    device. Not by ear (the maintainer); not checked: Daytona's own BEGINNER after
    a Scud race (swap_start cleared, so its own 06 plays).

### SUPER BEGINNER's cat, bus, music (study, 2026-12-05)

  - **SUPER BEGINNER's cat, bus, music (study, 2026-12-05)**; the maintainer's
    780M PC test: the cat runs round the house far off (the recorded moving
    objects); in Scud it also crosses the track before the player (not
    seen in ours); a recorded Scud bus pops in and out; the pin map shows
    from the select on; a Daytona-like tune from the select through the
    race; effects drowned by the music at 100 / 100. Plan: PROGRESS.
    - Scud's own pack-run frames must be drawn with Scud's data:
      `--data data/scudplus --from-3d F.pic` (with PE's, garbage).
    - Moving SB objects seen in every sample (`M3_PRINT_OBJECTS`):
      0x3748c (two a sample, several copies at one place, always at a fixed
      offset beside the camera: a camera-attached effect, not an animal);
      0x46f1c (x ~185, y ~66, z ~260, wandering a few units; drawn alone
      with `M3_HIDE=0-46f1c,46f1d-800000`: a pair of white specks, birds or
      flies); 0x4a090 / 0x4a086 (5771 poses each) print nothing with
      `M3_PRINT_NODE` (not top objects?): the cat not yet identified.
    - Scud's 40 car blocks (0x181200 + n x 0x300) at frame 3400: +0xF2
      (16 bits) takes four values (a7f0, d110, bc80, e5a0) cycling over the
      cars. **Corrected** (2026-12-05, below): +0xF0 is the car's AI line
      pointer (0xFFC5xxxx, four lines), not a model kind; the kind is byte +5.
    - MAME's Model 3 routes the SCSPs, the DSB2 and the DSBZ80 all at 1.0
      (`model3.cpp`): MAME has no music / effects balance of its own.

### SUPER BEGINNER's music (2026-12-05; plan step 2)

  - **SUPER BEGINNER's music (2026-12-05; plan step 2)**: the
    "Daytona-sounding" tune the maintainer heard over the car / transmission
    selects was Daytona's own selects stream (0A, `B1427A`, started at its
    course select before ours, 23.1 s of the board's clock) playing on after
    our select's Scud tune 6. SB's race tune is right: 4 (Scud plays 4 on
    its own SB, TECHNICAL 14; it loops every ~50 s, `2B4943-378302`).
    Now: the graft also swaps `B1427A` (`Dsb2::swap_select`; `swap_recheck`
    swaps a stream already playing when the graft is applied), so the DSB2
    is silent over those selects; the window's menu DSBZ80, playing tune 6
    at our select, goes on mixed into the board's sound (`carrying` in
    `src/main.cpp`) at the level the game gives its 0A stream (its fades),
    until the DSB2 drops 0A; the race tune starts when the race loads (the
    DSB2's `5177B0` play: `Dsb2::race_swapped`). Scud's tunes in Daytona
    are x2 throughout (our select too; they are ~half Daytona's level).
    Checked in the window (Courses: Scud Race, SB picked; `M3_AUDIO_WAV`,
    effects 0): carried from frame 1505 (after our select) to 3016 (the AT/MT
    select seen with it), race tune 4 from 3021; the device's music
    1250-1550 rms from our select into the race, one dip at the hand-over,
    peak 12.3k. Headless (`--scud-course`) has no front end: silent over
    those selects there, race tune at 52.5 s. Logged: `music: ...` lines.
    Not checked: by ear; a pause during the carried tune.

### SUPER BEGINNER's pin map

  - **SUPER BEGINNER's pin map: Scud's art, near the pins only
    (2026-12-05; plan step 3)**. Scud's map (`sb_pin_map` 0x4E700) is a
    9 x 9 tile picture on **layer 1, column 1, row 32** (screen x 8, y
    256): tile words `0x3000`-`0x3050` row by row (8 bits a pixel, palette
    bank 0x30; the graphic loaded into character RAM by 0x336B0 with id
    0x1D0), and `0x3100` (a pin: a white ring on the lane) in place of the
    lane's tile for each pin standing. The cells: head pin row 37 column 5,
    each pin row one tile up, pins two columns apart, which is our pin
    layout (`ROW` / `COL` in `scud_bowling.cpp`) on the tile grid, so Scud's
    places table (0x7E7E0) is not needed. Found with a `.pic` of the pack
    run (frame 4250) and the debug `M3_PRINT_TILE=L,C,R,NC,NR` (the pack
    run's frames where that block of a tile map changes). **When Scud shows
    it**: on at frame 3977 (ten pins), nine at the hit (4168), off at 4356;
    then 5377-5807, 6856-7208 (on ~190 frames before the hit, off 190-430
    after). Ours: the pack run draws the lane with the lane tiles alone
    (`TileGen::tile_rgba`) and the pin tile, the first frame the map is up
    (`ScenerySource::art`), into the pack (`DomePack::hud_art`; **packs
    version 8**, all made again once); `draw_hud` draws them (our drawn map
    when a pack has none), FRAME / SCORE beside it, the whole overlay only
    from the pinsetter lowering to the pins lifted (`Hud::on`: not at the
    selects, not on the rest of the lap). Checked headless (`--scud-course 4
    --drive 3000`: off at 3900-4250, on at 4400 with the 3 pins left, at 4600
    after the second ball) and in the window at 960x540 (none at the AT/MT
    select; Scud's map at the pins, at the left edge with the HUD). Note:
    `M3_SCUD_COURSE` does not wait for a pack the worker is still making
    (after a version change the race ran in Daytona's scenery); our select
    does.

### SUPER BEGINNER's cat and rat (2026-12-05; plan step 4)

  - **SUPER BEGINNER's cat and rat (2026-12-05; plan step 4)**. Found with
    the pack run's per-node summary (debug `M3_PRINT_OBJECTS`, now with each
    node's x / y / z range, frames and how many were near cars) and
    `M3_PRINT_NEAR`: a **rat**, 8 poses (nodes 0x46454-0x46A12, 0xD2 apart,
    one a frame, y 3) and a **cat**, 24 poses (0x46F26-0x482EA, 0xDC apart,
    y 10-15), running one path round the whole room (x -174..193, z
    -307..300; the track is x +-144, z +-311), on and off the road, the cat
    ~30 frames behind the rat (at frame 4280 the cat is where the rat was
    at 4250). **On the game's clock, not the player's**: a pack run with the
    player steered 10 units off its line (`M3_DRIVE_OFFSET=-10`; the player
    at frame 4000 at (-104, -229) against (-134, -51)) gives the same path
    frame for frame; so in Scud too it crosses in front of the player only
    when they meet. The path repeats: frames 122 and 6170 of the recording
    show both at the same places. Their position is not in RAM as world
    floats near each other (held relative to something; not looked into).
    Why ours never showed the crossing: the pack dropped objects within 8
    of a car (the rat crossing in front of the cars), and moving objects
    were replayed by the playhead (tied to where Scud's car was), not by
    time. **Now**: the pack run records them as a **track**
    (`ScenerySource::track`, node ranges; `DomePack::track_*`: per recorded
    frame their nodes and world matrices, near cars too, not among the
    objects; **packs version 9**); on load `find_track_loop` picks the two
    frames (first and last thirds) where they stand nearest the same places
    (122-6170, 0.0 apart); `track_at(board frame)` adds them to the scene's
    objects every frame wherever the camera is. Checked headless
    (`--scud-course 4 --drive 3000`, `M3_PRINT_TRACK=1` with
    `M3_DRIVE_EVERY`: the player meets them at frame ~4240 on the left
    straight: the rat crossing at 4225, the cat across the road and past
    the camera at 4240-4255) and in the window at 960x540 (the same frames).

### Packs ready are loaded at once

  - **Packs ready are loaded at once** (`SceneryPacks`, 2026-12-05): making
    and loading are two threads now; before, a ready pack waited behind
    another being made (after a version change the window raced SB in
    Daytona's scenery while course 0 was remade; our select would have
    waited up to a minute). Checked in the window: SB loaded while course 0
    was being made.

### Toys kept

  - **Toys kept** (2026-12-05; the maintainer's report: SB's buses still pop
    in and out). Counted per picture (`M3_PRINT_TOYS`, now with `toys:
    picture N` lines and `toy kept`): a near toy (within 80 units ahead)
    gone for 1-5 pictures and back happened 6 times in a 9000-frame race;
    each time Daytona's display list had **no node** for that car (it
    leaves out a car whose middle is just behind the eye or at the view's
    edge: car 2 at view x -14.8, z +1.3). Its stock car would not be seen
    there, but a toy reaches further (the bus) and blinked. Not a lag in
    the car places (matching against the stretch since the last picture,
    now done, changed no hit count). Now (`race_extras.cpp` `RaceExtras::viewport_end`; before step 3b `scene.cpp` `draw_lost_toys`)
    each toy's world matrix (less its place) is kept per car; a car left
    out for up to 8 pictures and within 40 units of the eye keeps its toy,
    at its place now. Near blinks 6 -> 2 in the same race; 376 pictures
    kept a toy (131 for one picture). `bowling::car_places` gives each
    car's place now and a picture ago (6 floats a car).

### Do the toys collide?

  - **Do the toys collide?** (2026-12-05, `M3_PRINT_CLOSE=1`: each
    frame, pairs of cars whose places are within 2.5 in x, z; 9000-frame
    races with `--drive 3000`, SB grafted against Daytona's own
    BEGINNER). The player's car never came closer than 1.74 to an AI
    car on SB (1.77 on BEGINNER): Daytona's collision with the player
    works the same with the toys. **AI cars pass through each other in
    Daytona itself**: after the start, pairs closer than 0.5 in 152
    frames (10 pairs) on SB, 102 (5 pairs) on BEGINNER. With identical
    stock cars this is hardly seen; a bus inside a kart is. Not changed:
    making Daytona's AI cars push each other apart would be new
    behaviour. **Decided** (the maintainer, 2026-12-10): left as the
    game's; pushing them apart kept as an optional idea for later (plan
    first).

### Checkpoints and time

  - **Checkpoints and time** (2026-12-05; the maintainer's report (e): on a
    Scud course the player runs out of time). Found with `M3_RAM_WATCH`
    on the timers and `core/tools/dev/fn.py` (program_map lines `race_timer`,
    `course_records`, `checkpoint_*` for both games):
    - **The same scheme in both games**, frames left in a word (PE
      0x105010, Scud 0x104010), a per-course record of 0x80 bytes (PE
      program RAM 0xDA11C, Scud 0x40D0C; both boot copies of ROM, PE's
      at 0xFFE00000 + address, Scud's at 0xFFF10000 + address) whose +0xC
      is the checkpoint table: a count, then count - 1 road segments (the
      line is the last). A car whose segment passes one sets car +0 bit
      0x400; the timer is then added to.
    - **What is added differs.** PE works one amount out at the race
      start, (per-lap * laps - start) / (checkpoints * laps - 1), from a
      (start, per-lap) pair chosen by difficulty (0x1001A1; record +8),
      into 0x106254. Scud keeps a list per race length (0x100123) and
      difficulty (0x100121; 0 easy .. 3 hardest, as the times fall):
      entry 0 the start, entry k what the k-th checkpoint adds (equal
      within a race). Scud's normal race (difficulty normal; Daytona's own BEGINNER: 3420 / 749 at 8
      laps): BEGINNER DAY 4 laps, start 3420, 1672 a checkpoint, line
      only; MEDIUM 3 laps, 3420 / 812, checkpoints at segments 155 and
      302 and the line; BEGINNER NIGHT 3420 / 1520, line only; EXPERT
      3420 / 812 at 100, 220 and the line; SUPER BEGINNER 6 laps, 4560 /
      729, line only. Scud's **second amount** (table 0x43708) is not met
      in a normal race: see "Scud's second time bonus" below.
    - **The graft** (`scud_graft.cpp`, the same in `scud_course.py`:
      byte-equal) places Scud's four start times (with a per-lap time
      that gives about Scud's amount at 8 laps) and its checkpoint table
      in the ROM and points BEGINNER's record (+8, +0xC) at them, in ROM
      and in the RAM copy (`apply`, put back by `undo`). Each frame the
      hook writes Scud's amount for the difficulty into 0x106254, so it
      is exact at any lap count. Daytona's laps setting stays (8 on
      BEGINNER by default). Checked (`--scud-course 1|4 --drive 3000`,
      the timer watched): SB starts at 4560 and adds 729 a lap; MEDIUM
      starts at 3420 and adds 812 at frames 4481 and 5257 (mid-lap) and
      6698 (the line).
    - **The drive line's `time`** (2026-12-17, for the guide's 12e): the
      `--drive` report now ends with the race's frames left (PE 0x105010,
      Scud 0x104010, 32 bits). Today's build, MEDIUM: 3420 at the start,
      812 added at frames 4390, 5080 and 6560 (the autopilot's line has
      changed since the frames above).

### Scud's second time bonus

  - **Scud's second time bonus** (2026-12-09; `fn.py --set scudplus`, a
    whole-RAM listing grepped in the scratchpad, `--watch` in a BEGINNER
    DAY race). r13 = 0x108000. The checkpoint routine 0x2A4D0 adds the
    time list's entry, then, **if the word 0x1051AC (-0x2E54) is set**, a
    signed halfword from **0x43708 + course x 4 + 2 x [0x1051A0]**: per
    course two amounts, BD 85 / 28, MEDIUM 57 / 57, BN 85 / 28, EXPERT 171
    / 114, SB 57 / 0. 0x1051A0 (-0x2E60) is 0 or 1: bit 2 of byte +0x3B
    of the record at [0x10F008], also set at 0x2BB58 from an input bit
    (not identified; the AT / MT choice is a guess).
    - **Who sets the flag**: only 0x2A274, in the lap counter 0x2A174
      (car +0xFA segment now, +0xFC before, +0x99 lap, +0x10A the furthest
      segment reached this lap, 0x1051C8 / 0x1051C4 the checkpoint bits
      wanted / passed). Crossing the line forwards (segment drop over half
      the course) counts the lap through 0x2A388 and sets no flag;
      crossing it **backwards** with every checkpoint passed and +0x10A
      past half the course takes a lap off, writes 0x1C to 0x105526, runs
      0x2A388 and **sets the flag**. Cleared at 0x1CA28. So the bonus
      only follows a backward crossing of the line; not studied further.
    - **Checked**: a BEGINNER DAY race (`--watch 2a520` / `2a274`, 10000
      frames): two checkpoints passed (frames 5517, 7848) with the flag
      0, 0x2A274 never reached. **Not copied** into the graft: Daytona's
      cars cross the line forwards. Not checked: a backward crossing.
    - **Corrected 2026-12-09 (later)**: the backward crossing is Scud's
      **reverse** mode (next item). The second amount is probably the
      reverse checkpoint time; this is a guess until a reverse race shows it.

### Scud's reverse courses and special cars

  - **Scud's reverse courses and special cars** (2026-12-09; the maintainer's
    report: START held with the accelerator on the course select gives
    reverse, and on SB's car select a special car; plan in
    the Scud extras plan). Found from Scud's own program run on our
    board, with `M3_RAM_AT` dumps of runs with and without START held, a
    whole-program `unidasm` listing grepped for `-0x2E5C(r13)`, and
    `--gpu` shots:
    - **Reverse**: 0x2BB30 (called by the course select at 0x2A8F0)
      writes 0x1051A4 (-0x2E5C) = 1 when the select's counter r17 >= 0x1C
      and START is held (bit 4 of the input word 0x100080, -0x7F80).
      Holding START 1550-1720 through the gas at 1700 set it, and the
      select's course maps were drawn mirrored. The race-start reset
      at 0x2A64C clears it, together with -0x2E60 and -0x2E50.
      Readers: see "Scud's 'reverse' is a mirror" below (2026-12-09,
      later: it is not a reverse course at all).
    - **0x2BB58** (called at 0x2AF94, a later select) writes 0x1051A0
      (-0x2E60) from the same START bit. Holding START through the car
      select left it 0, so this is some other screen (not found).
    - **Special cars** (tested per car, 2026-12-09): on SB, with START
      held 2050-2115 through the car select's gas at 2100, each card
      gives its own special:

      | Card highlighted | Special |
      |---|---|
      | 911 | bus |
      | F40 | tank |
      | VIPER | cat (a black animal seen from behind) |
      | McLaren F1 | rocket car |

      Each was seen in a `--gpu` race shot at frame 4100. With START
      held, the select hides the car picture and shows a "?" under the
      cards. The player's car block (0x181200) holds the result. A plain
      911 has +1 = 0 and +5 = 4. A special has +1 = 4 and +5 = 0 bus,
      1 cat, 2 tank, 3 rocket: Scud's own car order (911, VIPER, F40,
      McLaren), not the cards' left-to-right order (+1 exactly: see "SB's
      special cars in the graft"). The cat showed 159
      km/h at frame 4100 when the others showed 67-101, so its handling
      probably differs (one shot, not measured). The bus and tank are
      among SB's recorded toy kinds; whether the cat and rocket are too is
      not checked.
    - **In our Daytona** the pad's Start is a 0.15 s pulse when tapped
      and opens the pause menu when held 0.5 s (`main.cpp`
      `START_HOLD_S`), so START could never be held into a select (fixed
      2026-12-09: TECHNICAL 9 "The pad's Start held on the selects"). Our
      COURSES screen replaces the course select. Neither feature works
      yet: see the plan.

### Scud's 'reverse' is a mirror

  - **Scud's "reverse" is a mirror mode** (2026-12-09; step 2 of
    the Scud extras plan). Scud's own program on our board,
    BEGINNER DAY from `1300:coin,1400:start,1500-1720:a0=80,
    1700-1710:gas,...,2500-:gas`, with and without `1550-1720:start`,
    `--gpu` shots and `M3_RAM_AT` dumps:
    - **The world is unchanged.** The player's car and car 1 stand at
      the same x/y/z (car block 0x181200 +0x1C) at frames 1800, 3000
      and 3450 in both runs. The grid, the rolling start, the direction
      of travel, the segments, the AI cars (car 1 the same at 3600) and
      the race time are all the same. No reverse tables exist to find.
    - **The picture is mirrored** left to right: the bridge's sea and
      the stadium on the other side, the player's car itself flipped,
      the HUD's course map flipped, the HUD text not. On the course
      select only the five course maps are flipped. There is no caption
      and the background 3D is not flipped.
    - **The steering is turned round.** The same right turn (a0=C0,
      3450-3500) from the same place moved the car +14 in world x
      forward and -7 mirrored, so on screen both turn right. 0x230B0
      negates the wheel's word 0x104480 (0x64 for that turn, the same in
      both runs) before it goes ×0x102 into the car's control block
      (+0xC0).
    - **The other readers of 0x1051A4** (r13 = 0x108000): 0x2D9A4 and
      0x3276C negate four matrix entries (f20, f23, f26, f29) before a
      matrix load: the camera's mirror. 0x2D994 takes the same path when
      bit 3 of byte 0x10FACB (+0x3B of 0x10FA90) is set, and 0x50DAC
      copies the flag into that bit. 0x3A060 negates a value into the
      halfword 0x104554 (not known; 0 in these runs). 0x3C2A8 sets cr6
      for three calls (0x3C31C / 0x3C504 / 0x3C6B4; probably the HUD
      map). 0x45094 puts it in bit 1 of a record's byte +3 together with
      0x1051AC (not known). 0x4E744 mirrors SB's pin map. 0x4FCB8 /
      0x4FD20 / 0x4FD5C / 0x4FD78 turn a car's signed side value round
      before picking sound 0x67 / 0x63 / 0x60 or 0x50: left / right
      sounds swapped (a guess from the shape). 0x2A714 is in the course
      select's own routine (the wheel-to-course table 0x66638), not the
      lap counter as first written.
    - **The second time bonus (0x1051AC) is not the reverse's**: a mirror
      race crosses the line the normal way. The guess in the plan was
      wrong. That bonus stays as "Scud's second time bonus" says.

### The mirror race in the graft

  - **The mirror race in the graft** (2026-12-09; step 3 of
    the Scud extras plan). Our COURSES screen: START (the pad's
    Start, tracked by its own button events since Start is reserved
    from the bindings, or START's key) held when a course is picked
    (A / Enter / the accelerator / the time running out) picks it
    mirrored; while held (at once: the maintainer, 2026-12-09, asked for no
    wait; it was 0.2 s), the five cards' map band (card rows 40-168 of
    184) is drawn flipped and "MIRROR" shows on the photo. START never
    picks by itself (the maintainer, 2026-12-09: a tap picking was confusing;
    only the accelerator, Enter, A, a click or the time pick).
    `CourseSelect::course_mirror` -> `scud_mirror` -> `Hook::choose(n,
    mirror)`. `Hook::mirrored()` = chosen mirrored, a Scud course on and
    PE's game mode 0x0e-0x11 (the race); each new choice resets it, so the
    attract and the selects are never mirrored.
    - **Steering**: `Hook::inputs()` turns the wheel round (0x100 - a,
      clamped) while mirrored, before the test autopilot, which steers by
      the (unchanged) world.
    - **Picture**: `Scene::mirror` (set by the window and `cab603_headless`).
      The renderer negates the projection's x for viewports of priority
      < 3 (the world; no culling, so nothing drops out) and swaps layer
      0's u (the sky below the 3D, SB's pack sky too, turns with it). The
      HUD's priority-3 viewports stay, but for the one holding PE's map
      node (`SceneViewport::course_map`, set by the walk at
      `Scene::map_node`, which the shells set to `PE_MAP_NODE`; Scud's map in its place too): flipped about its own
      middle (the x extent of its vertices in NDC; the shift push
      constant `2 * mid`). The 2D layers above (Daytona's HUD text) stay.
      SB's pin map (ours) turns its columns round (`Hud::mirror`).
    - **Checked**: `cab603_headless --scud-course 0 --drive 3000 [--mirror]`:
      the same race underneath (38th, the same drive report), the 3D and
      the map mirrored, the HUD text not (frames 3300-4000). Without the
      autopilot a0=ff 3600-3700 turns right on screen in both. SB: the
      same times and places, the pin map, the sky and the toys mirrored.
      The window: `M3_UI_SCRIPT` "28.5-31.5:1,31:Return" (START's key
      held, Enter) -> "Scud Race's 0, mirrored" and a mirrored race; a
      PadStart held + Return, START held + the accelerator ("Up") mirrored;
      a hold let go before Enter plain; a tap of either Start picks
      nothing (the screen still up 2 s later). Linked play: our select is off there.
    - **Sound** (2026-12-13, the maintainer, for headphones): the window
      swaps the board's left and right samples while `Hook::mirrored()`
      (before `put_audio`, the carried tune too), so it ends with the race
      (RESULTS and the selects as they were). Scud's own reverse swaps
      only a few effects; we swap the whole mix. `cab603_headless` leaves
      its sound alone. Checked: `M3_SCUD_COURSE=3 [M3_MIRROR=1]
      M3_AUDIO_WAV=...` to frame 4200, the left-right balance in 0.5 s
      steps: +0.83 correlated between the runs before the race, -0.76
      in it.

### SB's special cars in the graft

  - **SB's special cars in the graft** (2026-12-09; step 4 of
    the Scud extras plan). Found with Scud's own program on our
    board (`--data data/scudplus`, START held 2050-2115, the wheel on a card
    1950-2115, `M3_RAM_AT`, `--gpu`), PE's runs with RAM diffs, and the pack
    run's debug switches (skill `video-debug`):
    - **Scud's cards by the wheel**: 0x60 the 911 (bus), 0xA0 the F40
      (tank), 0xC0 the VIPER (cat), 0xE0 the McLaren (rocket car). The car
      block 0x181200: +5 = 0 bus, 1 cat, 2 tank, 3 rocket (a plain 911 4);
      +1 = 0x04 (bus, cat), 0x84 (tank), 0x94 (rocket), 0 plain; +2 0x1A
      against a plain 0x0A. Poking +5 alone in a race drew the cat on the
      911 (the game puts +1 back).
    - **Models**: the bus, tank and rocket special are the AI toys' own
      nodes (kind 9, 8 and 0x0A: **kind 0x0A is the rocket car**, not a
      Viper as first written). The cat is drawn with the **room cat's
      running poses** (0x46F26 + n x 0xDC, 24 poses, scaled 0.075) at the
      player's car node 0x30000 (an empty node whose matrix is the car's:
      the same as the rocket body's at the same moment); it steps one or
      two poses a frame (one at ~170 km/h, two at ~260: by distance, ~0.6
      units a pose). The player's model slot (polygon RAM from 0x80A, a
      256-texel block of texture sheet 1) holds the chosen car's: the 911's
      in the pack's race run, the special's in its own; culling RAM the
      same (`M3_PRINT_SPECIAL_MEM`).
    - **Scud's chase camera** in each special's axes (mean over its run
      from frame 3100, `M3_PRINT_SPECIAL_CAM`): tank and rocket 1.9 up, 4.2
      behind; cat 2.2 up, 2.7 behind; bus 4.2 up, 7.9 behind its middle.
      Daytona's near chase view (VIEW3) has its car 1.2 below and 4.1
      ahead; VIEW4 6.6 away; VIEW1 / VIEW2 within 1.5 (the bus would be
      round the eye).
    - **PE's car select**: step 0x0C (0x105006) holds the 90-frame wait,
      the car select and the AT/MT select; **0x500337** is the phase (2
      wait, 3 the car select, 4 picked by the gas or the time, 5 AT/MT, 7
      after, 9 the race) and **0x500340** the car under the cursor (0 EASY
      .. 3 SPECIAL; the wheel's position decides, the centre is NORMAL).
    - **Built**: the SB pack (**version 18**) runs Scud four more times
      (3700 frames each, at once, a board each, after the race run, whose
      board is let go first: ~95 s for SB in all here) with START held at
      each card, and records the player's car (car 0) as toy kinds 0-3;
      the cat's poses as a cycle (`DomePack::toy_cycle`), its memories as
      the pack's (only the player slot differs); Scud's chase camera per
      kind (`toy_cam`). `scud_graft::Hook::special`: START held on the
      last frame of phase 3 on SB grafted gives EASY the bus, NORMAL the
      tank, HARD the cat, SPECIAL the rocket (Scud's left-to-right order),
      reset at each course choice and in the attract; `special_now()` in
      the race -> `RaceExtras::player_toy`. The walker draws car 0 as that toy,
      hides its body nodes and its four wheels (depth-2 display-list nodes
      ~1.56 from its place); in views with the car's place within 3 of the
      eye nothing is drawn; in chase views (3-12 away) the world viewports'
      `coord` is moved in view space so the eye sits where Scud's does (x
      as Daytona's; VIEW4 that much farther: k = distance / 4.25), from
      where the toy was the picture before. Daytona's physics unchanged.
      After GOAL! both rules give way to the orbit's push ("The goal's
      orbit round a special car").
    - **Checked**: headless `--scud-course 4 --drive 3000` with START held
      1500-2100 and the wheel 00 / 80 / b0 / ff: bus, tank, cat (running),
      rocket at frame 3800, framed as in Scud's own shots; VIEW1-4 with the
      bus; `--mirror` with the cat; the window (keys only: no `--press`,
      which replaces them) START's key held through the car select on SB
      -> the tank. Not done: Scud's "?" over the cards while START is held;
      the cat's speed (Scud's looked faster); the left / right sounds;
      linked play (our select is off there).

### SB's special drawn twice

  - **SB's special drawn twice** (2026-12-09, the maintainer's 780M PC report: the
    rocket car with a second one at a right angle; the cat too). The
    walker drew the player's toy at the first depth-2 display-list node
    found at the car's place; three are there (`M3_PRINT_TOY_NEAR`, now
    with each node's forward axis): **0x800e92** the body (the car's
    matrix), **0x800eba** placed by a translation alone (no rotation: the
    world's axes), **0x800dac** 0.44 aside and 0.66 up with the car's
    rotation. Whichever came first carried the toy, and the per-viewport
    reset let a second viewport draw it again: so a second copy, or the
    only one, sideways. Now the special goes only on a node with its own
    matrix within 0.2 (sideways) of the car's place; the others are hidden
    as before. Checked: `--scud-course 4 --drive 3000` with the rocket, the
    cat and the bus, shots every 100 frames 3200-4000: one toy each,
    facing down the road.

### SB's special: the car select's frame blue

  - **The car select's frame blue while START is held** (2026-12-09, the
    user's wish, as the dome's blue corners on the course select). The
    car select's red frame round the chosen card is VROM model
    **0x72e359** (found with the debug switch `M3_BLUE_MODEL=HEX`, which
    draws a model's untextured polygons blue; AT/MT's frame is 0x72e2a7).
    `Hook::special_asked` (special >= 0 in mode 0x0d step 0x0c phase 3, SB
    grafted) -> `Scene::car_corners_blue` (since core split step 3c a `Scene::recolour`
    entry for `PE_CAR_CORNERS`) -> colour 0x0000ff. Checked
    headless: START down at 1950, the frame blue from the next picture.

### The specials' START actions

  - **The specials' START actions** (2026-12-09, the maintainer's question:
    "rocket boosts, cat meows, tank fires, bus honks?"). Scud's own
    program on our board, SB, START held 2050-2115 at the card pick (the
    pack's special presses, `scud_special_source`), then START
    3400-3460 in the race against the same run without (`--wav`, `--gpu`
    shots every 10 frames 3380-3560):
    - rocket: a flame from the nozzle while START is held, and it passes
      cars (36th at 3600 against 37th-38th);
    - tank: a car ahead hit at ~3460 (smoke there), a counter in the
      HUD's bottom row 00 -> 01 from ~3430 (likely the hits or shots);
    - cat and bus: no change in the picture; the mix differs from frame
      3400 on (a sound at once). Meow and horn not checked by ear.
    - **The code** (the same day; `M3_RAM_AT` diffs 3399-3470 with and
      without START, `M3_NO_JIT=1 M3_RAM_WATCH` on the changed bytes, a
      whole-program `unidasm` listing grepped for the special's kind
      0x104F47 (-0x30B9) and START's press edge 0x100084 (-0x7F7C)): the
      rocket's boost 0x1C304 / 0x1C2A0 (3 a race at 0x105520, 171 frames,
      drive force +0x2A4 x2 while +0xBC <= 250; the flame 0x31994 from the
      car drawing); the bus's horn and the cat's meow 0x34AC4 (START held,
      every 57 frames: sound commands 0xA01218 / 0xA01170); the tank's
      shell 0x4EA9C .. 0x4EEC4 (one for the player, reload 57 frames, life
      57, muzzle (0, 1.2, -0.5), ~2.41 units a frame plus the tank's,
      gravity 0.003, hit radius^2 by car kind at 0x7E910, the hit car's
      flag 0x20000000, the player's hits by kind at 0x10550C, model 0x77D;
      sounds fire 0xA01226, hit 0xA01227); the rocket's boost sound
      0xA01223. Sound commands go through 0x370C into the ring
      0x100180-0x1001FF and to the sound board as the three bytes A0 XX
      XX. AI tanks fire with the same code (five shells each). Details per
      routine: `tools/dev/program_map.csv`.
    Not built in our Daytona: the Scud extras plan step 5 (planned).

### Daytona's crash flip: a recorded clip drawn over the car (2026-12-09)
- **The question** (the maintainer's, for the tank's shell hit: "like how the
  cars in the attract hit the outer wall and spin up into the air").
- **Seen**: PE's attract race demo (headless, SINGLE EEPROM, `--gpu`
  shots every 15 frames 2180-2405): **car 1** (an AI car, the red one)
  hits the oval's outer wall at frame 2202 at ~220 km/h, rises about 3.3
  units, turns over and lands at ~2400; its shadow stays on the road. Car
  0 (the camera's car) just stops.
- **How** (`M3_RAM_AT` every 5-10 frames, `M3_RAM_WATCH`, the routines in
  `program_map.csv`): the car block's own place, heading and road height
  stay on the road all through (y follows the banking; 0x2039c writes it
  from 0x2f850). The flight is a **canned clip** played over the car: the
  car drawing (0x41cd4) adds, while halfword +0x8C (frames left) is not 0,
  a lift of float +0x90 and three halfword angles +0xA4 / +0xA6 / +0xA8.
  26 clips in the program ROM (a table of pointers at ROM 0xfffe0000: a
  frame count, then 16 bytes a frame: lift and angles). 0x8D934 starts
  one (+0xF0C clip, +0x8C count, +0x10A count - 0x72, +0x20C the frame
  pointer); 0x8D9C0 steps it each frame (some angles negated by +0x209
  bits 0x01 / 0x02: mirrored clips), clearing the fields and +0x2E4 bits
  0x20 / 0x40 / 0x80 at the end.
- **What starts it**: 0x8D5F0 (every car, every frame, from 0x2D9FC via
  0x8D5D8) takes car +0 bits 0x38000000 (and clears them), only with
  integer speed +0x18 >= 150 (km/h) and no 0x40 / 0x80 clip running:
  **bit 0x08000000** (a hard wall hit, set by 0x31A80) = **the flips**,
  clips 0, 1, 4, 5 (list at 0xE237C: 229 or 199 frames, up to 3.4 / 2.2
  units, upside down at the top), +0x2E4 bit 0x40, smoke byte +0x167 at
  least 0x20, a crash sound when near the player; bit 0x10000000 = flat
  spins (clips 24 / 25 by the sign of +0x18E); bit 0x20000000 = a short
  wobble (clips 8-11, 31 frames). Which clip of a list: the counter
  0x1062BD. The player's own crashes pick from other lists (0x8D2D4, by
  speed; clips 12-23, up to 5.7 units).
- **AI cars** run the same code; at 0x8D874 (0x72 frames before the clip
  ends) an AI car is put back on its line and heading, and its scrape
  mode (0x2CA40) runs meanwhile: it drives on. The demo's car stopped only
  because the demo's script set its speed cap +0x44 to 0. The clip does
  not slow the car.
- **So for the tank's shell** (plan step 5, decision (b)): OR 0x08000000
  into the hit car's +0 and the program flips it (clip, smoke, sound) if
  it is over 150 km/h; under that, the clip's fields can be written
  directly as 0x8D934 does. Read from the code and the demo, not yet
  tried on a hit (headless has no poke: the hook will be the test).

### The specials in Daytona's terms (2026-12-09; plan step 5a)
- **Scud's rocket, measured** (Scud's own SB race, the rocket card, the
  autopilot from 2600, START 3400-3405 against none; `M3_RAM_AT` every 10
  frames on car 0x181200): speed +0x34 rises 0.0075 a frame boosted
  against 0.0039 plain (x2, as the code), both to the **same top, 1.931**
  (reached at ~3460 boosted, ~3520 plain): the boost is acceleration, not
  a higher top speed. Boost frames are the byte +0x1F4 (0xAB counted down);
  0x105520 3 -> 2 at the press. The `+0xBC <= 250` test of 0x1C2A0 read 0
  all through (whatever it is, it did not stop this boost).
- **Daytona's player** (PE, SB grafted, `--drive 3000`): ~0.001 units a
  frame per frame at 260-300 km/h (+0x3C 0.0008); km/h = 216 x +0x34.
  Scud's push in km/h (its 0.0037 extra, Scud's HUD ~146 km/h a unit) is
  ~0.55 km/h a frame = **~0.0025 a frame** in Daytona's units.
- **How to push the player** (`M3_DRIVE_PUSH`, `M3_NO_JIT=1 M3_RAM_WATCH`):
  the car's physics routine is chosen by car byte +5 (0x25238, table
  0xC0E6C; the player races with 1: 0x2535C). Speed +0x34 is written by
  0x2E688 (+= +0x3C) or, while car +0 bit 0x1000 is set (SB's straights,
  from ~3637 in this run, with or without a push), by **0x27150: the
  length of the velocity +0x78..+0x80** along the road (the body's copy
  at +0xBCC +0x50, made by 0x26C88). Adding to +0x34 alone gave one
  jump, then nothing; **adding to +0x34 and scaling +0x78..+0x80 by the
  same ratio** holds: 0.0025 a frame 3620-3790 gave 267 -> 337 km/h (plain
  267 -> 306), and it kept ~336 after (a crash at 3740, the AI ahead).
- **For 5b** (a default; the maintainer to tune): the hook, after the board's
  frame, adds 0.0025 a frame for 171 frames to car 0 (+0x34 and the
  velocity scaled), only while the gas is on and +0x34 under a cap of
  1.62 (350 km/h: Daytona's car reached ~325 plain on SB; Scud's boost
  never passed its own top).
- **Scud's sound board alone** (`M3_SOUND_ALONE`, `SoundBoard::start_alone`):
  Scud's main board sends its sound board only FF (frame 60) and, at the
  coin, A0 00 02 (then A0 11 / A0 12 effect commands, A0 70 / A4 70 /
  A2 70 the engine); not Daytona's set-up block. Started alone with FF at
  0.5 s and A0 00 02 at 1 s, each command at 1.75 s plays: horn A0 12 18
  (RMS 864 after it, ~1.3 s long), meow A0 11 70 (575), shell A0 12 26
  (459), hit A0 12 27 (527), boost A0 12 23 (1405). The board alone runs
  20 s of sound in ~4 s on this laptop (ROM load included): ~20% of a
  core at most; it can stop being run while nothing plays.
- **What Scud does to a hit car**: not studied; decision (b) uses
  Daytona's own flip ("Daytona's crash flip").

### The specials' START actions built (2026-12-09; plan steps 5b, 5d)
- **The hook** (`scud_graft::Hook::specials`, each frame after the board's,
  SB with a special, PE modes 0x0f-0x11, not linked): START from the
  board's in0 bit 0x10 (press edge and held). Scud's numbers as they are
  (Scud's courses are grafted unscaled). The player's block from 0x737A7C.
  - rocket: three boosts a race (all three back when the mode drops under
    0x0e), 171 frames each; each frame with the gas over 0x20, speed +0.0025
    with the velocity scaled alike (5a), up to 1.62 (350 km/h). Seen (four
    presses 3400-4300, autopilot): boosts at 3401, 3701, 4001, the fourth
    nothing; up to 389 km/h against 322 plain (past the cap Daytona's own
    engine keeps pulling: the cap only stops the push).
  - tank: a shell at a press when none flies and 57 frames since the last;
    from the car's place +0.5 ahead, +1.2 up, at the car's velocity + 2.41
    along its heading (forward = (-sin, -cos) of halfword +0x48, 0x10000 a
    turn: checked against the velocity), falling 0.003 a frame, 57 frames.
    A hit: an AI car within 2 units across (x, z) and 3 in height (a guess:
    the shell falls under the cars' height by its end): car +0 |= 0x08000000
    (Daytona's flip, smoke and crash sound over 150 km/h), its speed x0.5
    four frames later (after the flip has read the km/h). Seen: 18 hits
    of 64 shells over a lap (a press every 60 frames); `--gpu` shots: the
    car hit at 3174 is in the air turning over in smoke by 3210.
  - bus, cat: the horn / meow at the press and every 57 frames while held.
  - each action queues its sound command (`Hook::sounds`): boost A0 12 23,
    fire A0 12 26, hit A0 12 27, meow A0 11 70, horn A0 12 18.
- **The sound** (`D2Board::special_sounds`, `special_sound`): Scud's own
  sound board (`data/scudplus`), loaded the first time an SB race with a
  special runs, started alone (`start_alone({A0 00 02})`), the commands sent
  (after its set-up if early), mixed after the race music at the effects'
  volume x `special_volume` (1.0, a default); not run after 4 s without a
  command, nor outside such a race. Checked (`--wav`, the bus, START
  3400-3470): the mix differs only 3400-3530 (two horns, difference RMS
  ~1200 against a mix ~1700-2200), the same as the plain run elsewhere.
- **The window**: the new action **Special** (`bindings.cpp`, id `special`,
  pad X, no key) holds the cabinet's START while down, only while
  `board_racing` (`Controls::racing`). Checked: a settings.ini with
  `key_special = S`, `M3_SCUD_COURSE=4`, START's key held through the car
  select (the tank; TIME ATTACK too, as START was still held at the AT/MT
  select): S taps in the race fired shells (`M3_PRINT_SHELL=1`).
- Not yet: the rocket's flame and the shell drawn (5c), the hit counters
  (5g); the cap, the hit's slowing and the sounds' level by the maintainer.


### The specials' checks (2026-12-10; plan step 5e)
- **Daytona's own courses unchanged**: BEGINNER, MEDIUM and EXPERT (course
  picked by the wheel at the select: `1500-1900:a0=a0` / `a0=c0`,
  `1800-1810:gas`), `--drive 3000`, 9000 frames, no START in the race:
  the whole RAM at the end (`--dump-ram`) byte-equal between today's build
  and 6751795 (the last before any step-5 code; a worktree, its own
  build, `M3_NO_JIT_CACHE=1` for both). Scud's courses without a special
  could not be compared so: bugs fixed since (15-25) change them on purpose.
- **The sounds** (`--wav`, SB, each special against the same special's run
  without START in the race, 10-frame windows): each differs from frame
  3399 (START at 3400), loudest peak 10519 of 32767 (no clipping); the
  cat (START held 3400-3500) only 3399-3509: two meows (3401, 3459); the
  rocket (three boosts at 3401, 3701, 4001, the fourth press nothing) and
  the tank (its third shell hit a bus at 3813) go on differing as their
  races do (speed, a flipped car). The bus had been checked when built.
- **The window** (`M3_SCUD_COURSE=4`, `key_special = S` in a test
  settings.ini, `M3_UI_SCRIPT` with START's key and Left held through the
  car select: the bus; S held 2.5 s in the race): the horn at the press
  (3427) and again with S still held (3484); no pause menu in the shot
  during the hold. `M3_PRINT_SHELL=1` now prints each repeat too ("(held)").
- Left to the maintainer (780M PC): the look and level (boost cap 350 km/h, the
  hit's slowing x0.5, the sounds' level, the shell's reach).

### Toys kept in the flip and after the finish (2026-12-10; bugs 15, 16)
- **Bug 15, a car hit by the tank's shell drawn as Daytona's while it flips**:
  the toy goes on a display-list node within 0.5 (x, z) of the car's place
  (car block +0x1C, `bowling::car_places`) and, until now, within 2 in
  height (`near_stretch`, `scene.cpp`). In the flip the body (a depth-2
  node with its own rigid matrix, e.g. 0x800e6a) rises over the place,
  which stays on the road with the shadow (a flattened node, rows' squared
  lengths summing to ~2 when tilted): 0.4 at the hit, 2.1 after ~15
  frames, a peak of 3.6 ~40 frames on, a second bounce to 3.3 (tank shell
  at 310 km/h, SB, `--drive`; found by printing each depth-2 node near the
  hit car with its rows and height, a debug print not kept). Now the
  match takes nodes from 2 below to 8 above. Checked: `--gpu` shots
  3190-3250 of the hit at 3174 (car 2): the toy flips and lands; no
  Daytona car.
- **Bug 16, the special turned into Daytona's car past the line**:
  `Hook::special_now` answers only in the race modes 0x0e-0x11; past the
  line the mode is 0x12+ (GOAL!, the results, GAME OVER). The scene now
  takes `Hook::special_drawn` (mode >= 0x0e; the special is reset below
  0x0c and at the car select); the actions, the sound board and the hit
  counters keep `special_now`. Checked: the bus over a whole SB race
  (12500 frames, finish ~11650): the bus through GOAL!, RESULTS and GAME
  OVER, framed as in the race.

### The toys turning and jumping (2026-12-15)
- **The maintainer's report**: on SB some toys turned or spun for a moment,
  some blinked off and on. Reproduced headless (`--scud-course 4 --drive
  3000`, 9000 frames; debug `M3_PRINT_TOY_YAW=1`: each toy's yaw and place
  where drawn): 531 picture-to-picture yaw jumps over 15 degrees, toys
  swapping between two headings 25-90 degrees apart for a few pictures, and
  jumps of ~1-2 units in height.
- **Cause**: the toy went on the **first rigid display-list node** matched
  to the car (within 0.5 of its place in x, z, from 2 below to 8 above:
  `near_stretch`, widened for bug 15). Daytona's **smoke and dust puffs**
  are rigid nodes near the car (0.04-0.6 to the side, 0.6-3 up, their own
  turn; one left behind stands still while the car passes through it); the
  game often lists one before the body, and the toy took its matrix for that
  picture. Seen as dust round car 5 in the stock picture (`M3_NO_TOYS=1`,
  frame 3965, the player scraping the wall), and around the tank's flips
  (bug 15): the puffs came before the body in many of the flip's pictures.
  The player's special had a looser test (within 0.2 aside); a puff 0.19
  aside, 0.68 up was met there too. It is not Daytona's crash clips: car
  +0x8C was 0 for the cars seen.
- **Where the body is** (`M3_PRINT_TOY_BODY=1`, each rigid node at a toy's
  car: aside, height, lift; 6000-frame tank and rocket runs, START every 60
  frames, 21 shell hits): an AI car's body is within 0.03 of the car's place
  in x, z (car +0x1C, now or a picture ago; up to 0.058 in a high flip), at
  y = place + 0.16 + the lift of Daytona's crash clip (float +0x90 while
  halfword +0x8C runs; "Daytona's crash flip"), within 0.06. The player's
  body shakes up to 0.12 aside every other frame (the game's own matrix:
  sideways to its travel, seen with the rocket). Smoke at the body's height
  lay 0.118+ aside of an AI car, 0.165+ of the player's. **Now** (`scene.cpp`
  `TOY_BODY_*`): only a node within 0.08 (the player's 0.13) in x, z and 0.1
  in height of there, with a rotation of its own, carries the toy; the
  other nodes at the car stay hidden. An AI car with no body in a picture
  keeps its toy from the last (`draw_lost_toys`, as before).
  `bowling::car_lifts` gives each car's lift now and a picture ago
  (`RaceExtras::toy_lifts`; window and headless).
- **Checked** headless (`--scud-course 4 --drive 3000`): Daytona's car,
  9000 frames: yaw jumps over 15 degrees 531 -> 0, height jumps over 0.8
  -> 0; toys drawn 68067 -> 67885, kept 291 -> 170 (puffs no longer stand
  in for an absent body); every gap of 1-5 pictures in a toy is 111+ units
  from the eye (far cars Daytona drops). The four specials (7000 frames,
  START every 60 frames): the player's toy drawn in every picture (with a
  0.1 limit it was missing every other picture in short runs: the shake),
  no AI jumps but the game's own (a shell hit's clip: a 50-degree kick
  easing back over 8 pictures; a spin-out of the player's car: ~19 degrees
  every picture, one way). `--gpu` shots every 3 frames of a shell's hit
  just ahead (tank, frames 3876-3945): the hit toy flips over the player's
  tank in the smoke as one piece. The window (`M3_SCUD_COURSE=4`, `--drive
  3000`, 5200 frames, 960x540 unthrottled): 26074 toys drawn, no jumps.
  Not checked: by eye in a real race on the 780M PC.

### The goal's orbit round a special car (2026-12-16)
- **The maintainer's report**: SB with a special car, after the finish the
  camera circling the car went inside it and the car vanished at times.
- **Found** (`M3_PRINT_PLAYER_TOY=1`, now with the board's frame, bus to
  the finish, ~12000 frames): from GOAL! (PE's game mode 0x105005 = 0x12,
  frame ~11415 here) Daytona's camera circles its car with the car always
  at the picture's middle (x ~ 0), 1.6 to 5.1 from the car's place. Sized
  for Daytona's car; the player's specials (`M3_PRINT_TOY_SIZE=1`) are
  bigger: **bus 3.3 wide, 3.4 tall, 9.6 long**, tank 1.8 x 2.6 x 3.7, rocket
  1.4 x 1.6 x 4.0, cat 0.5 x 1.5 x 2.8 (the AI toys' sizes noted under "Toy
  sizes" are smaller). And two of our rules misfired there: under 3 from the
  eye the toy was not drawn (the in-car rule), and between 3 and 12 the eye
  jumped to Scud's chase place for the toy, so the orbit jumped as it crossed 3.
  The in-car views (VIEW1 / VIEW2) do not list the player's car at all, apart
  from a few pictures (d ~ 1.3) while the view changes.
- **Fix** (`race_extras.cpp` `viewport_begin`; `RaceExtras::player_toy_goal`, set from
  0x105005 >= 0x12 in both binaries): after the race the world viewports'
  eye is pushed out along its own line to the toy (the toy stays where
  Daytona's camera puts it in the picture). The orbit is scaled by
  max(1, |Scud's chase camera| / 4.25), the same ratio as the chase rule
  (bus x2.1, the others ~x1), and is never nearer than max(3, 0.85 x |Scud's
  chase camera|) (bus 7.6, tank and rocket 3.9, cat 3.0). In that viewport
  the toy is never hidden. In the race the rules are unchanged.
- **Checked** headless (`--scud-course 4 --drive 3000`, gas to 12000, `--gpu`
  shots every 24-48 frames over the orbit): bus and tank whole all round the
  orbit and on RESULTS, the cat the same; the rocket (out of time: GAME OVER,
  the staff roll, which passes the car by a fixed camera, 18 -> 1.8 -> 6 away)
  at least 3.9 away. Not checked in the window by eye.

### The rocket's flame and the tank's shell recorded (2026-12-09; plan step 5c)
- **Found** (`M3_SPECIAL_ONLY=3 / 2 M3_PRINT_SPECIAL_NEW=1 ... --make-scenery
  4`: the special's own Scud run with START pressed at 3700, the objects
  within 30 of the car printed): the **rocket's flame** is 8 culling nodes
  0x31f6c-0x31fb2 (10 words apart), one a frame, the address going down,
  at (0, 0.7, 2.2) in the car's axes (0x31994's place). The **shell** is
  object 0x77d: 0x8bfc draws an object number through the table at
  0x1df488 + 4 x n, which gives culling node **0x4bf9e** (gold); seen once
  near the tank (frame 3701), as its first frames hide it behind the car.
- **Recorded** (packs **version 19**): the tank's and the rocket's own runs
  go on to frame 3900 with START pressed at 3700 (`SPECIAL_ACT`); the car is
  recorded up to 3700 as before. `ToyRecorder::act`: the nodes within 3.5 of
  the car before the press; after it, in the rocket's run, the new ones in
  the car's axes (the flame's frames) and in the tank's run node 0x4bf9e
  read from the table, its turn in the tank's axes with no place. Kinds
  **0xF0 flame** (`toy_cycle` 8, shifted lengthwise as the rocket) and
  **0xF1 shell** (`DomePack::TOY_FLAME`, `TOY_SHELL`; 4 is Scud's own kind
  for the player's plain car); kept out of the walker's fallback for a kind
  never recorded.
- **Drawn**: `RaceExtras::player_boost` (the hook boosting, the player a toy):
  `RaceExtras::draw_toy` adds one flame frame each picture after the rocket's parts
  (backwards in node order, as Scud's). The shell: `DomePack::shells_at`
  makes an object (`RaceExtras::objects`, world matrices) at the hook's shell
  place, axes along its velocity (forward -z, y up), the recorded turn
  applied; the window and `cab603_headless` add it when the player is a toy and
  a shell flies.
- **Checked** (`--scud-course 4 --drive 3000`, START 3400-3403, `--gpu`
  every 6 frames 3404-3476): the rocket's flame lit at the nozzle through
  the boost; the tank's gold shell ahead at 3404, smaller by 3410, gone
  at 3457 as the hook ends it; Scud's own tank (START at 3700) shows the
  same gold shell beside the driver's head. Not checked: the window; a hit
  seen with the shell drawn; the mirror.

### The tank's hit counters (2026-12-09; plan step 5g)
- **Scud's row** (its own SB race with the tank, shells fired, `--gpu`
  at 3800 and the tile layers alone; `M3_PRINT_TILE` on the tank's run):
  tile layer 0, columns 17-44 of rows 43-46 (x 136, y 344 of the 496 x
  384 picture), three groups 10 columns apart: an icon (3 x 3 tiles), two
  digits (each 2 x 3 tiles: tile 0x160 + 3 d + row, its right half the same
  with bit 15, the pattern's low bit) and under them "10 X", "5 X", "1 X"
  in ASCII tiles. The icons: **rocket car** (0x2350..), **tank**
  (0x2360..), **bus** (0x2330..). The counts are 0x10550C + kind: 0x105516
  (rocket car, 0x0A), 0x105514 (tank, 8), 0x105515 (bus, 9): seen 00 01 01
  after a tank and a bus were hit. "10 X" etc. look like points per hit;
  where (or whether) Scud adds them up was not looked for.
- **Built** (packs **version 20**): the tank's own pack run records the row
  once Scud shows it (`hit_row`: its icons and words, the counters' cells
  left empty, then the ten digits drawn from their tiles) as
  `DomePack::hit_art`. `Hook::toy_kinds` (the pack's `toy_kinds`, set by the
  caller): a shell's hit on car n counts by the toy it is drawn as
  (`toy_kinds[n % size]`, as the walker), 0x0A / 8 / 9 into `sp.hits[0..2]`
  (others not counted, as Scud shows only those three); cleared with the
  rest when a new race starts. `bowling::Hud::hits_on` (an SB race with the
  tank) draws the row with the counts on our overlay where Scud has it
  (`draw_hits`), also when the pins' parts are off (`Hud::shown`); the
  wide spread keeps the overlay's bottom row (from line 344) together in
  the middle.
- **Checked** (`--scud-course 4 --drive 3000`, the tank, START every 60
  frames 3400-4800): 00 00 00 at 3300; hits on tanks (cars 4, 6, ...) and
  the rocket car 9 -> 02 04 00 at 4890, as the hook's print; `--wide`
  32:9: the row centred; the rocket: no row. Not checked: the window.

### The tank's hit counters wait for the race (bug 25, 2026-12-09)
- The maintainer: on SB with the tank the counters were on screen from the car
  pick, over the "Gentlemen, start your engines" screen. `M3_PRINT_MODE=1`
  (PE's mode / submode as they change) on an SB tank run: 0x0d 0x0c car
  select to 2636, 0x0d 0x0d / 0x0e (picked) to 2793, 0x0e one frame, then
  0x0f with submodes 0-5 over the GENTLEMEN screen and **0x0f 6 from the
  first frame of the race view** (3009; pictures 3005 / 3008 / 3010).
- `Hook::race_shown` (0x0f from submode 6, 0x10, 0x11) now gates the row
  (window and headless) as well as `special_now`. Checked headless: no row
  at 2900 / 3005, the row at 3010, a hit counted by 5500. Not checked: the window.
### Toy sizes

  - **Toy sizes** (2026-12-05, `M3_PRINT_TOY_SIZE=1`: each kind's drawn
    extents in its car's axes, once): kind f (Viper) 2.0 wide, 4.5 long,
    1.15 tall; kind 8 1.84 x 3.7, 2.6 tall (the tall one: the bus, by its
    height); kind a 1.4 x 3.7, 1.57 tall. All centred on the car's place
    (the recorded wheels symmetric). No toy is longer or wider than the
    Viper, so a bus does not overhang a Daytona car's size much: the
    user's "cars drive through the buses" is not explained by size; not
    found yet (Daytona's car-to-car collision not studied).

### SUPER BEGINNER's toy opponents (2026-12-05; plan step 5)

  - **SUPER BEGINNER's toy opponents (2026-12-05; plan step 5)**. In Scud
    SB's 39 opponents are toys; in ours they were Daytona's stock cars, and
    Scud's own cars the pack recorded near the road could pop up.
    - **How each game draws a car** (`M3_PRINT_PATH=HEX`: for static
      nodes from HEX to HEX+0x2000, the display-list nodes above them; the
      depth-2 display-list nodes' own matrices (`dl` lines); the lists'
      entries): both put a car as a few display-list nodes under one
      viewport node (PE 0x8002AE, Scud 0x800274), each with the **car's world
      matrix** from the matrix table (translation = the car block's
      +0x1C/+0x20/+0x24): PE a list (body in culling RAM 0x30000-0x32000, the
      wheels as display-list children) and a shadow node 0x3216A (a matrix
      flattened in y); Scud a list (the body, wheels as children with their
      own matrices), a shadow (0x4BFE4 / 0x4A414) and more.
    - **Scud's kind of car**: byte +5 of the car block (constant all race):
      4 the player, 8 a tank (11 cars), 0x0A a white Viper (19; **corrected 2026-12-09: the rocket car**, the same nodes as the player's rocket special), 0x0F car 1,
      9 (cars 3, 8, 18, 30, 37), 0x0C car 38, 0x0E car 39. The tank is nodes
      0x4B9D6 + 0x4B9E0 (far: 0x4BF76 + 0x4BF94); the Viper a body 0x4A3CE,
      four wheels 0x4A41E-0x4A43C at (+-0.4, 0.4, +-1.1), two figures
      (0x4A40A, 0x4A400), with lesser levels of detail farther (0x4B008,
      0x4B01C); car 1 (0x0F) 0x44966 / 0x44970 / 0x458EC with wheels at
      (+-0.8, 0.3, +-1.2). `program_map.csv` `sb_toy_*`.
    - **Recorded in the pack** (**packs version 10**; `ScenerySource::toys`,
      `ToyRecorder` in `dome.cpp`, `DomePack::toy_*`): every frame, each
      object goes to the nearest car within 3 units; for a car in view with no
      other car within 3.5, its parts' matrices relative to its reference
      part (a rigid matrix, not a shadow's, within 0.3 of the car's place: a
      hopping toy is taken on the ground) are kept as its kind's when it is
      the nearest to the camera yet, and only the parts still in the same
      place the next frame (smoke and sparks drift off). SB's pack run now
      holds the gas until frame 3000 so the cars starting behind pass in view.
      **All six kinds recorded** (2026-12-09, **packs version 17**):
      - **Kind 9 is the bus** (cars 3, 8, 18, 30, 37): body 0x4C43A, wheels
        0x4C458-0x4C476, shadow 0x4C480, **inside the sea's range**
        (0x4C100-0x4C6D0), so the pack took it as scenery and only its
        dust (nodes 0x3446E-0x34504, pairs, a frame each) as objects. SB
        has no sea: its run leaves that range out (476 sections then; SB's
        floor 400). Scud places the bus by its **front axle**, the rear one
        5.8 behind: parts are taken within 5 of a car (was 3), and a
        sighting counts if no other car is within 10 (2r), or failing
        that within 5.5 (kept apart, used only for a kind with no strict
        one: car 39 runs beside car 38). Seen nearest, the bus's rear
        wheels are out of view: a sighting with all of the best's parts
        and more replaces it, one lacking some does not; a node drawn
        twice at a car (dust, skid marks) is dropped. Each kind is centred
        lengthwise on its parts in the pack (the bus moved 1.5 forward;
        Daytona's car is centred on its place).
      - **Kinds 0x0C, 0x0E** (cars 38, 39) and the bus of car 37 are the
        race leaders, ~100 segments ahead all race (the car without gas
        rolls at their pace): SB's run now **brakes to a stop from frame
        9000 to 10800** (the course already covered) so that every car
        comes round and passes it. Braking earlier (3000-3850) left the
        car stuck, rammed, the room half recorded.
      - Recorded (`M3_PRINT_TOYS=1`): tank 8 (camera 9.7), bus 9 (13.8, six
        parts), Viper a (9.7), 0x0C (14.2), 0x0E (13.9, loose), car 1's f
        (9.0). Kind 0x0C and 0x0E are small cars like car 1's (four
        wheels at +-0.7..0.8, 1.1-1.6, a body, two more parts).
      - Checked: headless `--scud-course 4 --drive 3000 --gpu` to 9000
        (a contact sheet every 200): buses whole with four wheels, the
        room whole all race. Not checked: the window, the 780M PC.
      Toy parts among the recorded objects (a car's far end past the 8-unit
      test) would be left out: none here (`M3_PRINT_TOYS=1`).
    - **Drawn** (`RaceExtras` in `race_extras.cpp`, once `Walker` in `scene.cpp`; `RaceExtras::toy_cars` from
      `bowling::car_places`: PE's 40 car blocks 0x501080 + n x 0x1000, only
      on SB): a depth-2 display-list node whose own matrix puts it at one of
      Daytona's AI cars (x, z within 0.5, y within 2) is not walked (body,
      wheels, shadow, all of it); at the first such node with a rigid matrix
      (the body's, not the flattened shadow's) the car's toy is walked in the
      pack's memories: kind = Scud car n's (n = Daytona's car number), each
      part at its recorded matrix times the PE car's. So a toy goes where
      Daytona's car goes, with its turns, its level of detail test and its
      visibility; the player's car (0) stays Daytona's. The toys' models get
      keys of their own car (the window's smoothing matches each to itself).
      Daytona's physics and car sizes unchanged (a tank is narrower than a
      stock car).
    - Checked: headless `--scud-course 4 --drive 3000` to frame 7200 (contact
      sheet every 300: tanks and Vipers where the AI cars were, no stock car
      left, the scenery whole after the run's later gas), smoothing at t=0.5,
      the window at 960x540 unthrottled (`M3_SCUD_COURSE=4`, `--drive`:
      tanks). Not seen: car 1's kind up close; on the 780M PC.

### Scud's pits (2026-12-05; the pit plan, PROGRESS)
- **Scud has working pits** (seen in our `scudplus` board, `--drive 2600`
  with `M3_DRIVE_VIA=x,z;...`, new: the autopilot aims at each point in
  turn from 40 units of the first; the autopilot now knows Scud's car block
  too): BEGINNER DAY, via (172,330) (186,260) (188,150) (188,0) (188,-200)
  (178,-320) (165,-380): the car is slowed from ~300 to ~100 km/h in the
  lane, braked to a stop at (179.5, 125) (frame ~5020), PIT WORK, the crew
  changing wheels round it, CONDITION panel, ~11 s; then it drives out
  down the lane on its own throttle and steering (the autopilot's) and
  rejoins at the straight's end. In the first lap (frame 3200) the car
  did not turn into the lane at all (the wheel at 0xFF, x unchanged; not
  followed: lap 1 passes it before the line?).
- **Pit lanes, mapped** (quads by kind, a scratch picture): each pit
  course has a lane of kind 10 beside the start straight, a **kind 9 bar
  across the lane's mouth** and on BD / BN a kind 6 strip (the pit wall).
  BD / BN / EXPERT short lanes beside the straight; MEDIUM's is long: it
  forks at the bar (x -38..-21, z 268..284) and runs north, under the
  crossing, to rejoin near z -250. SUPER BEGINNER: none.
- **Entry** (0x1CC3C, found by `M3_RAM_WATCH` on car +0xC, the handler
  pointer; the car block 0x181200): a wheel on kind 9 (car +0x19C bit
  0x200, the surface bits as Daytona's 0x34C88 makes them), the lap below
  laps - 1, a car flag clear: handler 0x1CC90 -> lane mode 0x1D5B4. So
  the bar is Scud's pit-in line, and its quads give Daytona's entry zone.
- **Stop**: in lane mode, when speed car +0x18 reaches 0 the handler goes
  to 0x1D63C / 0x1DEB8 (PIT WORK). What brakes it to the box (a box place
  or a distance) not yet found.
- **The box paths** (found by searching program RAM for the stop place
  (179.5, 125)): **0x62DCC**, per course a pointer to eight pointers, one
  per box, each a path of 16-byte points: x, z, the target speed in km/h
  (150 at the lane's mouth, down to 1, then 0 at the box), and a fourth
  float, 0 on the way and on the stop points the road's height there
  (guess: y; BD 32.6-35.2, the car's y at its stop 33.1). Box 0's path
  13 points, the others 15 (two more before the stop); the boxes 24 units
  apart along the lane (BD x 179.5, z 125 .. -43; MEDIUM x 57.5, z 84 ..
  -84; BN x -137.5, z 156 .. -12; EXPERT x -401, z -165 .. -333). The
  first point is the same for all eight (BD (181.5, 214), just past the
  kind 9 bar). SB's eight all point at one dummy (0x64CF0). The player got
  box 0 (which car gets which box: not found). The car's steering follows
  the path too (its x went 183.5 -> 179.5 while the autopilot aimed at
  188). Out of the box the player drives (no path) to the exit line.
- **Exit** (0x1E438, called in lane and pit modes): per course 8 bytes at
  program RAM 0x64FB4, a float x and a mode: 1 leave when x < it, 0 when
  x > it, 2 no pit. BD 172 / 1, MEDIUM -40 / 1, BN -95 / 0, EXPERT -365 /
  0, SB 2. Then handler 0x1DFAC .. back to racing (0x1FEE4).
- **Why the car spins in the graft now** (P2, 2026-12-05; the tool's
  graft `scud_course.py graft --course 0`, `--data out/graft0/dayto2pe`,
  the usual presses, `--drive 3000`, the same `M3_DRIVE_VIA`,
  `M3_DRIVE_STATE=1 M3_DRIVE_EVERY=3`): at the rolling start (lap 65535)
  the car does not take the detour (AUTO DRIVE; Scud's first pass likely
  the same). Next lap it enters the lane at ~270 km/h (x 176 at z 231,
  just beside the kind 9 bar, not touching it), runs down it on 0x8A
  (surface bits 0x0400), and at (197.4, 84.9), 226 km/h, hits the lane's
  outer band (Scud's kind 5 = 0x95, a wall in both games; car +0 bit 4
  set), bounces back across the lane to the road at x ~156 and nearly
  stops (6 km/h). So nothing slows the car in the lane (Scud's pit-in
  does; Daytona's zone is the dummy), and at that speed the lane's walls
  catch it. The kind 9 bar as a wall (my first guess) not seen; "put back
  on the road" not seen in this run (the maintainer's report: maybe Daytona's
  recovery after a crash). With P4 the pit-in at the bar takes the car
  over before it gets that far.

### Daytona's pit, and the graft's pit for Scud's courses (2026-12-05)
- **Daytona's own pit, seen** (its BEGINNER, `--drive 3000`,
  `M3_DRIVE_VIA=-162,-230;-145,-150;-129,-75;-129,-45`, `M3_DRIVE_VIA_FROM=4500`
  (new: the detour not before that frame; in the rolling start the game
  drives and the detour was used up): PIT IN at frame ~5010, driven to box
  0 (-122.1, 37.0), PIT WORK with the crew, ~6 s, then AUTO DRIVE out at
  ~156 km/h and handed back ~200 units on.
- **Its tables** (program RAM, exact boot copies of ROM 0xFFE00000 +
  address; per course by 0x105FC4, BEGINNER 1; program map rows):
  the entry zone 0xC0638 (four corners in order; 0x21DCC tests four
  half-planes by dot products, so any rectangle; the lap below laps - 1,
  car +0 bit 8 clear), the lane path 0xE1884 (Hermite points: x, z,
  tangent, length to the next, last flag; 0x8C544 / 0x8C35C evaluate
  them), the boxes 0xE18B4 (and 0xE18C8), the exit paths 0xE1894 /
  0xE18A4, local paths into / out of a box 0xE18DC / 0xE18EC (in world
  axes about the box, only x mirrored by a box flag bit), the lane's
  direction along z 0xE1910, three values 0xE184C (+8: 50, where the
  approach starts, measured in z only: **Daytona's pit lanes run along
  z**, as all four Scud lanes do near their boxes). Phases (car +0xF4D,
  traced by `M3_RAM_WATCH`): 0 lane path, 1 into the box, 2 at the box,
  7 the work, 4 out of the box, 5 exit path, then racing.
- **The graft's pit** (`pit_tables`, `scud_course.py` and `scud_graft.cpp`,
  byte-equal on all five courses), per Scud course whose exit mode is not
  2: the zone = the kind 9 bar's convex hull grown 1.5 units out from its
  middle (Scud tests a wheel, Daytona the car's centre: the first try
  missed by a unit); the path = Scud's box 7 path's points at full speed
  (the lane), then a walk on along the lane from 16 units past box 7 (8
  units a step, moved toward the middle of the kind 10 ground by at most
  2, a point every other step) until past Scud's exit line with open
  ground (no kind 5 / 9) to the AI line, then the AI line's points 2 and 5
  on (so the car joins along the road; tangents: the chord across each
  point, as long as the shorter segment beside it); the boxes = the stops
  of Scud's eight box paths with BEGINNER's flag words; the exit paths
  (both) = that path from past the last box; the local paths = BEGINNER's
  turned to the lane (z negated for a -z lane, x by the boxes' side; as
  Daytona's own -z course has them); the direction from the boxes' run
  along z (all four Scud lanes -1). BEGINNER's pointers in ROM and their
  RAM copies (`Graft::ram`, undone with the graft). SUPER BEGINNER: no
  pit (the dummy zone, as before). Kind 9 (the bar) is now 0x8A, the
  lane's own surface, not a wall.
- Mistakes on the way, kept: 0xE1910 first read as the boxes' side (it
  is the direction: the car jumped back 48 units after its work and drove
  to the box again); BEGINNER's exit path left in place (after the box
  the car was driven to (-124.6, 124), Daytona's own exit).
- **The end of the path**: Daytona hands the car back as it **starts the
  path's last segment** (its own BEGINNER exit too), so the path ends with
  three AI-line points: the join (40 units on from the line's point
  nearest the walk's end), 40 and 80 further. With the join nearer (two
  points on) MEDIUM's car was let go across the road and hit its wall.
- **Checked** (headless, `--drive 3000` with `M3_DRIVE_VIA` into each
  lane from `M3_DRIVE_VIA_FROM=4300` / `5000`; BEGINNER DAY by the tool's
  ROM and by the program's graft with its pack, MEDIUM / BEGINNER NIGHT /
  EXPERT by the program's graft, `--scud-course N`, packs 0-3 remade):
  every course: PIT IN at the bar, box 0 (BD (179.5, 125.5), MEDIUM
  (57.5, 84.6), BN (-137.5, 156.6), EXPERT (-401, -164.5)), PIT WORK with
  the crew, out of the box forward, AUTO DRIVE down the lane at ~156 km/h,
  handed back on the road along it, the lap counted (LAP 2/8 after),
  the race going on. BD with Scud's scenery: the crew at the box on Scud's
  bridge. No AI car took a pit (all 40 cars' flag over a BD race).
  SUPER BEGINNER: none (dummy zone, as before). Tool and program
  byte-equal on all five courses.
- **Not checked**: (mending since measured: "The pit mends the car"
  below); linked play (each cabinet
  makes the same graft); the window and the 780M PC; boxes other than 0
  (another car's box, linked). **Seen**: on EXPERT part of the lane's
  ground blue (the packs are recorded along the racing line; ground seen
  only from the lane may be missing; not followed). The test autopilot
  loses MEDIUM's corners after the pit (its line index, not kept up while
  the game drives, now taken from the nearest point; still scrapes a
  barrier there): a test-tool limit, the car is the player's by then.

- **Handed back at the box; BN's box moves narrowed** (2026-12-06, the
  user's 780M PC report: AUTO DRIVE went on past the lane's end, onto the
  road on MEDIUM / EXPERT, at ~156 km/h; on BEGINNER NIGHT the car hit the
  walls going into and out of its box). Measured (`--drive 3000`, the
  drive line now prints the pit phase, car +0xF4D): BD phase 5 (the exit
  path) ran ~500 units, z 97 to -420. **The exit path is now one segment**,
  16 units along the lane from the walk's start (16 past box 7): Daytona
  hands the car back as phase 5 starts, i.e. as soon as the car has backed
  out of its box (phase 4, ~20 units); phase 6 then until the line (the
  player's throttle, no speed limit: BD 4 km/h at the hand-back, 276 km/h
  by the lane's end, BN 243). The entry path (0xE1884) is as before.
  **BN's lane** is 8.5 units between its walls (kerb to kerb x -140.5 ..
  -131, the box at -137.5; a cross-section of Scud's quad kinds): BEGINNER's
  local paths swing up to 5 (into) / 6.6 (out of) units across; the car
  hit the left rail going in (front damaged) and ended against the right
  wall coming out. Their x is now scaled by **room / 13**, room = the
  least, over the eight boxes, of the wider side's open ground (not kind
  5 / 9) across the lane, up to 13: BN 6 (0.46), BD / MEDIUM / EXPERT 13
  (1, unchanged). Seen (headless, `--gpu` shots): BN in and out of the box
  clean, the crew at work, PIT OUT in the lane. Program and tool byte-equal
  on all five courses.

- **~3 s of AUTO DRIVE out of the box** (2026-12-08, the maintainer: the hand-back
  at ~4 km/h left the player to spin the wheels from a standstill; they
  asked for ~3 s of AUTO DRIVE up to a good speed, so a player with the gas
  down takes over smoothly). **The program reads the exit path's pointer
  (0xE1894 / 0xE18A4 + 4 by course) every frame of phase 5** (0x8CF20,
  `M3_RAM_WATCH`), and the car's box is car +0xF4C. So the graft now makes
  **eight exit paths, one per box** (`Graft::exits`, box 0's in the
  tables): from 40 units past the box along the lane, `PIT_AUTO` (70)
  units on along the walk, then a straight last segment of 16, no segment
  over 16 (one 70-unit segment: the car swerved off the path into the
  lane's wall; a first point 24 past the box, 3 units ahead of where phase
  4 leaves the car: it rocked back and sideways onto the path).
  `Hook::frame` writes the pointer of the box of a car in phase 4 or 5
  (the player's car first) over the graft's in RAM (undo puts BEGINNER's
  back). Two cars leaving different boxes at once would share one (not
  met: no AI car pits; linked, each cabinet has its own car only: below).
  **Checked** (headless, `--drive 3000` into the lane): BD box 0, phase 5
  ~170 frames (~3 s), 32 -> 156 km/h (Daytona's AUTO DRIVE top) by ~2 s,
  handed back in the lane at 156 km/h, the gas held: 182 km/h 40 frames
  later, the car straight down the lane; BN the same (~160 frames, 156 at
  the hand-back; the test autopilot then steers into BN's lane wall: a
  tool limit). MEDIUM / EXPERT: the autopilot missed the bar in two tries
  (not driven); their eight exit paths checked on kind 10 ground (box 0
  and 7, every point). Program and tool byte-equal on all five courses.
  Not checked: the window, the 780M PC, boxes other than 0 driven, linked.

- **Linked, both cabinets pitting** (2026-12-09, headless, two processes
  on this laptop: `--link host` / `--link auto`, both `--scud-course 0
  --drive 3000`, the gas held, `M3_DRIVE_VIA=172,330;186,262;186,200;188,150
  M3_DRIVE_VIA_FROM=7000`; the drive line now prints the box, car +0xF4C's
  high byte). A linked race is 2 cars, 4 laps. Both took the pit in the same
  lap: **the game gives each cabinet its own box** (host box 0 at (179.5,
  125.5), joiner box 1 at (179.5, 101.5)), PIT WORK with the crew at each,
  phase 5 at the same time on both (host frames 8025-8200, joiner
  7975-8175), each down its own box's exit path (each cabinet runs only its
  own car's pit: the player's car is picked first in `Hook::frame`), handed
  back in the lane at 173 / 161 km/h, the race going on. So box 1's exit
  path is driven too. Not checked: the window, two PCs, mending.

- **The pit lanes in the packs** (2026-12-06, the same report: MEDIUM's
  and EXPERT's lanes drawn blue, BN's in patches): the packs are recorded
  along the racing line, and the lanes are out of sight from it. The
  recording run (`scud_course_source`, `ScenerySource::Steer::via`) now
  takes the pit on the pass after the first (Scud pits from then on): from
  `via_from` (BD 5000, MEDIUM 6000, BN 5000, EXPERT 6400; the bar passed
  at ~5400 / 6650 / 5280 / 6700), within 40 units of the route's first
  point, the steerer aims at the nearest route point left, the next once
  within 10 or passed (behind and within 40; without that BN's car turned
  back for its last point and drove ~600 frames the wrong way). The route:
  the way to the kind 9 bar (Scud's pit-in then drives the car to box 0 and
  stops it ~11 s, the crew at work), then the lane past the boxes to the
  road (the graft's walk and join points, by hand). Pack version 12; the
  runs 140-160 s with four at once on this laptop (~70 s alone). Seen
  (headless `--gpu`, Daytona's pit with the new packs): MEDIUM's lane is
  the pillared hall, EXPERT's the town, BN's lane whole, BD as before.
  `M3_NO_PIT_RUN=1` debug: the racing line only. `M3_STEER_EVERY=N` prints
  the route point aimed at (via).
- **The "kart" on EXPERT** (seen in the same runs): the player's car drawn
  as chassis, wheels and driver after the test autopilot's crashes; whole
  again after PIT WORK. **Daytona's own damage** (checked 2026-12-06,
  headless `--gpu`, `M3_DRIVE_OFFSET=-14 --drive 3000` into the walls): on
  Daytona's own BEGINNER and MIX courses the panels come off a bit at a
  time (bonnet lifted, boot lid and rear window gone, the frame showing);
  Daytona's own attract demo (the crash on the oval, ~frame 11400 of a
  12000-frame run) draws a car stripped to frame, wheels and driver, the
  same "kart". Not a graft or renderer fault; not compared with MAME.

### The pit mends the car (2026-12-10; Daytona's own and Scud's four lanes)
- **The player's damage** (not the AI's +0x352, TECHNICAL 15 "What the
  smoke is"): the stage, car +0xC8 of 0x501080, is set by 0x41918 from
  bytes **0x19814D / 0x19814E / 0x19814F**: 0 when the first two are 0,
  else 2 if 0x19814F >= 4, else 1. 0x8725C recomputes 0x19814D and
  0x19814E each frame as levels 0 / 1 / 2 (any of 11 per-part bytes at
  0x19800E, resp. 0x198092, >= 30 / >= 70). The player's +0x352 grows
  with contact too, but the pit leaves it (62 before and after).
- **The repair** (`M3_NO_JIT=1 M3_RAM_WATCH=19814d,3`): 0x86DD8 at the
  end of PIT WORK zeroes the whole damage block 0x198000-0x19815B, refills
  the byte table at 0x1980A8 (0..0xA4), then copies the car model's
  vertex records back from their originals (the dents undone).
- **Measured** (headless `--drive 3000`, the gas held; the drive line now
  prints `dmg` (+0x352), `stage` and the three bytes): the autopilot's
  contact gave 02 02 00 (stage 1) before each pit; at the end of PIT WORK
  (phase 2 -> 4) 00 00 00, stage 0, on Daytona's BEGINNER (frame 5525),
  Scud BEGINNER DAY 6150, MEDIUM 8275, BEGINNER NIGHT 7325, EXPERT 7825
  (`--scud-course N`). Routes (`M3_DRIVE_VIA`, `_FROM`): Daytona's in
  "Daytona's pit" above; BD `172,330;186,262;186,200;188,150` 5500; MEDIUM
  `-63,340;-50,302;-36,290;-28,281;-15,265` 6000 (the scenery recorder's,
  `dome.cpp`; a straight line at the bar hits the fork's wall); BN
  `-88,320;-112,290;-136,265;-136,250` 4000; EXPERT
  `-351,30;-365,-10;-392,-40;-396,-100` 6700. Stage 2 before a pit not
  tried (the same clear covers it).

### Daytona's pit lane on the final lap (bug 20, 2026-12-09; Scud's courses)
- **The report** (the maintainer, 780M PC): on **Scud's** courses (seen on
  BEGINNER DAY; first misread here as Daytona's own), pitting on the
  final lap gives no pit animation, the finish counts, then the car is
  pushed out of the pit lane through the pit wall onto the track.
- **Daytona's own BEGINNER, for comparison** (run first, on the misreading):
- **Run** (headless, BEGINNER, `--drive 3000`, the race's laps 0x105016 cut
  to 2 by the new debug `M3_RAM_POKE=3300,105016,2`, the lane taken by
  `M3_DRIVE_VIA=-162,-230;-145,-150;-129,-75;-129,-45`): **the finish line
  lies before the boxes** (the lap counter turns at about (-130, -37),
  in the lane's mouth; box 0 is at (-122.1, 37.0)). Through the lane on
  laps before the last: PIT IN, box, PIT WORK, as before. On the last lap
  the line is crossed first: GOAL!, so no pit (pit phase, car +0xF4D, stays
  0) and the game's own after-the-finish AUTO DRIVE (~104 km/h) takes the
  car down the lane at x -128 to z ~130, then out at (-118, 176),
  (-67, 225) onto the road: **the same way as its own pit exit** after
  PIT WORK (in a pitted run (-118, 177), (-69, 227)). A lap earlier with
  a pit gives the same path.
- **Nothing of ours runs there**: the graft's pit hooks (`Hook::frame`)
  act only with a Scud course grafted; Daytona's course runs the game's
  program untouched. So, as far as seen, this is the game's own
  behaviour, not changed. The game's cameras after GOAL! are replay
  angles, so the walls could not be seen in the pictures; the path shows
  no crossing. Not compared with MAME (driving MAME into the lane was not
  tried).
- **BEGINNER DAY (graft), reproduced** (`--scud-course 0`, laps poked to 2,
  `M3_DRIVE_VIA=172,330;186,262;186,200;188,150 M3_DRIVE_VIA_FROM=5500`):
  the lap turns at about (183, 140), in the lane just before box 0 (179.5,
  125.5). Lap 0: PIT IN, PIT WORK, out as before. Last lap: the line in
  the lane, GOAL!, no pit; the AUTO DRIVE then takes the car from (176,
  57) at 229 km/h to (158.6, -27) at 62 km/h: sideways through the lane's
  wall (the camera outside the pack: blue) onto the road.
- **Why** (RAM at 8700-8825, `fn.py 0x2c3e4`, `0x207bc`): after GOAL! the
  player's car is driven by the AI's aim, the AI line's point ahead moved
  across by **car +0x318**, along (-dz, dx) of the line's direction
  (positive: the car on the lane's +x side heading -z; the line's angle is
  car +0x302); after the finish the game **eases +0x318 to 0 at 0.2 a
  frame** (21.8 at the line on BD, 5.3 75 frames on), so the car is drawn
  onto the AI line whatever lies between. (0x207bc can instead aim at one
  of 0x105FE4's eight per-segment lanes, chosen by car +0x2FC, when
  0x737C28 bit 0x01 / 0x04 or car +0x2E4 bit 0x800 is set; none was set
  here.) Daytona's own lane is open to its straight, so its car simply
  drifts back to the line.
- **Fix** (`finish_in_lane` in `scud_graft.cpp`, from `Hook::frame` on a
  grafted course with a pit): the graft keeps the lane's middle (Scud's box
  7 path, the walk, the join on the line: `Graft::lane`) and which road
  polygons are the lane's own ground (kind 10: `Graft::lane_ground`). From
  GOAL! (mode 0x12 on), once the player's car (0x737A7C) stands on lane
  ground (its polygon, car +0x1A0), each frame +0x318 is set to the
  lane's middle 12 units on, measured across from the AI line's point
  nearest it, until the car reaches the lane's end; the game's easing goes
  on from there. A car finishing on the road is never on lane ground, so
  it is untouched. **Checked** (BD, the same run): identical to the old
  run up to the line; after it the car runs down the lane at 104 km/h
  (x 183-188, z 57 to -195 by frame 9275), no hit, pictures clean, up to
  RESULTS. Not checked: MEDIUM, BN, EXPERT (the test autopilot misses
  their bars; the same code and tables), the window, linked.

### After the finish beside BEGINNER NIGHT's pit (2026-12-19)
- **The report** (the maintainer, SER8): BEGINNER NIGHT, the line crossed
  in the left of the road "between the track and the pit, not in the pit
  lane"; after GOAL! the AUTO DRIVE scraped the car along the pit wall
  made solid on 12-16 ("Kind 6 is a wall") and pushed it through.
- **BN's pit, across** (scratch script over Scud's quads, kinds by x at a
  z; the line at z ~160, the road heading -z): kind 5 wall | the pit lane
  proper, kind 10, x -139..-133 (the lane's middle at x -136; the kind 9
  bar at z 260) | kind 5 wall x -131..-125 | **an apron, kind 10, x
  -123..-101, z 340 to -200** | kerb | kind 2, x -99..-98 | **kind 6, x
  -97..-95, with openings at z 260..220 and -60..-100** (the pit exit) |
  kind 2 | road from x -92. The other courses' pits (BD, MEDIUM, EXPERT)
  are one wide walled lane, no apron.
- **Two faults, both reproduced** (headless, `--scud-course 2`, the race
  cut to one lap by `M3_RAM_POKE=3700,105016,1`, the car put beside the
  line by `M3_DRIVE_OFFSET`, the new debug `M3_PRINT_LANE`):
  - **On the apron** (offset -25, the line crossed at x -112): our
    `finish_in_lane` (bug 20) took it for the lane: `Graft::lane_ground`
    was **every kind 10 quad of the course** (BN 434, BD 212, MEDIUM 197,
    EXPERT 587: run-off strips all round, the apron), so it steered the
    car at the lane's middle through the wall between: scraping at x
    -123.2 from z 110 to -130 at 70-100 km/h, sparks in the pictures.
  - **On kind 2 beside the kind 6 wall** (offset -12, crossed at x -99):
    nothing of ours; the game's easing of car +0x318 to 0 (bug 20's "Why")
    drew the car at the AI line (x ~-88) through the wall: scraping at x
    -99.3 at 81-98 km/h to the opening at z -60, out through it.
- **Fix** (`finish_in_lane`, `scud_graft.cpp`): the graft keeps the walls
  (kinds 5, 6) within 40 units of the lane's box with their heights
  (quad +0x34; `Graft::lane_walls`, BN 519). (1) The lane is taken only
  with no wall on the way from the car to the lane's middle 12 units on.
  (2) Otherwise after GOAL!, when a wall lies both between the car and
  its AI line's nearest point and between it and the game's aim (the line
  point ~16 units on moved across by +0x318), +0x318 is set to the car's
  own distance across: it runs parallel until the way opens, then the
  game's easing goes on. The way is tested every half unit along the
  middle and both sides 1.5 units out; walls more than 3 units from the
  car's height are left out (MEDIUM's crossing: the other road's walls lie
  on this road in plan, at (-76..-59, 87..98); before that rule a plain
  finish there was held, though at 0 across).
- **Checked** (headless): kind 2 finish held at x -98.9 to z -57, out
  through the opening, 103-105 km/h (the AUTO DRIVE's own); apron finish
  no longer to the lane, eased to x -99 and held, out the same way, no
  sparks; bug 20's BD run unchanged (the lane taken at frame 8825, x
  183-188 down to z -204 at 104 km/h); plain finishes on BD, MEDIUM, BN,
  EXPERT and SB: no hold; ctest. Not checked: the window, linked play,
  the maintainer's own line.

### The shell's reach by the hit toy (bug 17, 2026-12-09)
- **The report** (the maintainer, 780M PC): the buses' hit boxes too small.
- **Cause**: `Hook::specials` took Scud's radius^2 4.0 for every car. Scud's
  own table (0x7E910, read by 0x4EDC0; read from `crom.bin` at Scud's RAM
  copy, 0xFFF10000 + address) has one per kind: 0-3 25, 1, 6.25, 2.25;
  4-7 4; **8 tank 6.25, 9 bus 25 (radius 5), 0x0A rocket car 2.25, 0x0B
  cat 1**; 12-15 4. Our toy kinds are Scud's (the pack's `toy_kinds`).
- **Fix**: the hit test takes `HIT_R2_KIND[toy kind & 15]` (4 with no toy
  kinds). `M3_HIT_FLAT=1` (debug) the old 4 for all; `M3_PRINT_SHELL` now
  prints each hit's distance.
- **Checked** (headless SB, the tank, START every 60 frames, frames
  3400-8900): hits at distance by kind, new / flat: bus 0.6, 2.76, 3.78,
  3.94, 4.43 / 1.24, 1.85; tank up to 2.37 / 1.90; rocket car all under
  1.41 (7 hits) / under 1.97 (12): Scud's smaller reach for the rocket car.
  Not checked: the window, the maintainer's feel.

### SB's slow second race and the slow-play report (bug 18, 2026-12-09)
- **The report** (the maintainer, 780M PC, twice): on SUPER BEGINNER, after a
  finished race, the next race's frame rate fell to single digits partway;
  not repeatable on purpose; other courses fine.
- **Not reproduced headless** (`--scud-course 4 --drive 3000 --gpu 240x135`,
  the tank, wall time each 100 frames through `stdbuf -oL` and a time stamp
  per line): three one-lap races (laps poked to 1, `M3_RAM_POKE`): 1.6, 1.4,
  1.15 s a 100 frames (faster as more code is translated); two full 6-lap
  races, START every 120 frames (a shell each reload): race 2's 2000-frame
  averages 0.9-1.43 s, race 1's 1.24-1.58; no stretch slower. Nothing of SB's
  own state (shells, sounds (capped 64), bowling, toys) grows per race.
- **Suspects, window only**: a Scud pack made again in the background (the
  packs' version rose with the last builds; `SceneryPacks::want` on each
  race's course, PREPARE's Continue makes all missing ones, up to 3 makers
  each with recompiler threads), the special's sound board, the picture
  thread (smoothing, the renderer).
- **The slow-play report** (`main.cpp`): each 5 s of play, the game thread
  counts frames run more than two frames late (not the boot's first 1200
  frames) and, over a quarter, writes one line (board and scene ms a frame,
  board max, frame, mode, course, special, its sound board, a Scud pack
  being made, and since 2026-12-19 PREPARE's jobs under way); the picture thread, under half the board's rate in
  pictures, writes one (pictures and board frames a second, tile layers
  and renderer ms a picture). Console and `<save>/slow.log`, at most 200
  lines a run; off unthrottled. Checked: a throttled window on this laptop
  wrote game lines during the boot (before the 1200-frame rule), none
  otherwise. Waiting on the maintainer's next sighting with the log.
- **The state dump** (F10, TECHNICAL 9b3, 2026-12-09): asked of the maintainer
  for the next sighting (the folder `save/dumps/<date-time>/`).
- **Found** (2026-12-09, the maintainer's dumps from MEDIUM): not SB's own: the
  recompiler kept all its MIR compiler data, ~340 KB a block, 20 GB of the
  780M PC's 24 GB after 16 minutes (the machine swapping); it showed on
  whatever course was raced once enough code was translated. Fixed:
  TECHNICAL 8 "The recompiler's memory".

### Scud's pit crew in the packs (bug 19, 2026-12-09)
- **The report** (the maintainer, 780M PC): in Scud EXPERT's pit, four Scud wheels
  drawn in the wrong place for the whole pit animation, moving towards
  Daytona's car; a small part of far scenery missing.
- **Found** (headless: EXPERT `--scud-course 3 --drive 3000`,
  `M3_DRIVE_VIA='-351,30;-365,-10;-392,-40;-396,-100' M3_DRIVE_VIA_FROM=6700`,
  the gas held: PIT IN ~7440, box 0 (-401, -164.5), PIT WORK to ~7900;
  `--dump-3d` shots, then `M3_PICK` / `M3_PRINT_MODELS` on a `.pic`): the
  silver-rimmed wheels on the ground are **pack sections**, nodes
  **0x4C3EA, 0x4C3F4, 0x4C3FE, 0x4C408** (models 0xB8D8A0-0xB8F0AD), inside
  the "sea" range 0x4C100-0x4C6D0 the packs record. In the pack runs
  (`M3_PRINT_SECTION_RANGE=4c300-4c440`, new) they are reached only during
  Scud's own pit (BD 5420-6300, MEDIUM 6680-7710, BN 5300-6130, EXPERT
  6850-7820), the same four nodes on every pit course: the wheels Scud's
  crew puts on. As objects (`M3_PRINT_NEAR` at box 0) Scud's **crew**
  stands there too from the pit's start, before the car comes (so the
  8-unit "near a car" test kept them): nodes 0x34338-0x34450,
  0x40D78-0x40EB8, wheels 0x43A4A, plus 0x333DC-0x336B6, 0x45D06-0x45E96
  near the stopped car. Every object within 8 units of box 0 is seen only
  in the pit's frames on all four courses (nothing standing there).
  Scud's car waits at its box ~720 frames, so the moving ones were drawn
  by the playhead's sample of that wait as Daytona's pit camera moved.
- **Fixed** (packs version 21): the four wheel nodes are split out of the
  recorded ranges (`SCUD_PIT_WHEELS_LO/HI`, `dome.h`), and objects within
  `car_near` (8) of the recorded car's box (`ScenerySource::box`, box 0's
  stop per course: BD (179.5, 125), MEDIUM (57.5, 84.6), BN (-137.5,
  156.6), EXPERT (-401, -164.5)) are dropped as those near a car. Seen
  (EXPERT, the same `.pic`s, new pack): no silver wheels, no blue-shirted
  Scud crew; Daytona's crew and tyres as before.
- **Far scenery**: not found. EXPERT's pit frames 7400-8050 (4:3 and
  `--wide`) show no hole; the chosen sections against `M3_DOME_ALL` differ
  only by what should not be drawn. Set aside (the maintainer, 2026-12-15):
  looked at again only with a place or an F10 dump from where it shows.

### Laps and the start on Scud's courses (2026-12-05; the maintainer's night report, item 1)
- **Scud's own starts** (our board, `--data data/scudplus`, SINGLE EEPROM,
  the course by the wheel, tile-layer shots): SUPER BEGINNER, BEGINNER DAY
  and BEGINNER NIGHT start rolling (ROLLING START, 40 cars, laps 6 / 4 / 4);
  **MEDIUM and EXPERT stand** (a 3-2-1 count from 0 km/h; LAP 1/3; 30
  and 20 cars).
- **Scud's MEDIUM grid** (its car blocks 0x181200 + n x 0x300, segment
  +0xFA, read at the count): the player 5 segments behind the line
  (543 of 548), one car a segment to the line (cars 0-5), then one every
  two segments (car 6 at 2 .. car 29 at 48), x alternating -79 / -67
  (Daytona's AI lines 0 and 3 on the graft); cars 30-39 parked away.
- **Daytona's laps** (PE, `M3_RAM_WATCH`): the race's laps 0x105016
  (halfword) are set at the race start by 0x1AF34: in a normal race
  (0x1001A3 = 0) from the byte table **0x105FCC by course** (0x105FC4;
  BEGINNER is 0x105FCD = 8, ADVANCED 4, EXPERT 2; written from the EEPROM
  by 0x39A1C at the coin); other modes from the course record's +4
  (0x1AD40; linked: 0x105FCD forced to 8 first).
- **Daytona's rolling start** is per course in **program RAM 0xC24AC**
  (8 bytes a course, boot copy of ROM 0xFFEC24AC): +0 a pointer
  (BEGINNER 0xDC3E0, the others 0xDC088), **+4 the rolling flag** (only
  BEGINNER 1), +5..+7 BEGINNER 0x5C, 4, 2 (not studied). 0x1CAF0 copies
  +4 into 0x1062CD at the start (1 from frame ~3245 to the green, cleared
  by 0x1D280); about ten routines read it. With +4 zero the race starts
  standing (GENTLEMEN.., 3, 2, 1, GO!).
- **Daytona's grids** (0xD9D2C by course, 8-byte records per car: +0 a
  car byte, +1 AI line, +3 signed segment from the line (behind it: the
  segment wraps, the lap -1), +4 a float): **ADVANCED's holds only 20
  cars**: records 20-39 repeat its places (record 20 = record 0), so on
  BEGINNER's 40 cars ADVANCED's grid put cars on each other and
  Daytona's car push (0x315xx, two cars' x / z moved apart) made the
  player's x, z NaN at the start (frame 3026); the NaN then passed the
  pit-zone test (PIT WORK at the green).
- **What we do** (`scud_graft.cpp` `rules()`, each frame while a Scud
  course is in; the old bytes put back by `undo`; not in the graft, so
  `scud_course.py`'s ROM still rolls on every course): 0x105FCD = the
  course's laps (`Hook::laps`: the window's Scud laps settings, Scud's
  own by default: SB 6, BD 4, BN 4, MEDIUM 3, EXPERT 3); on MEDIUM and
  EXPERT unless `Hook::rolling` (the window's **Scud start: Rolling**,
  `--scud-rolling` headless): BEGINNER's 0xC24AC entry = ADVANCED's, and
  BEGINNER's 40 grid records rewritten to Scud's pattern (line 0 / 3 in
  turn; segments -5..0, then 2, 4 .. 68), the other bytes kept.

### Scud MEDIUM's pulsing light (2026-12-05; the maintainer's night report, item 3)

- **Seen**: on MEDIUM, outside after the temple's first tunnel, the
  mountains pulse light and dark. The light drawn (`M3_PRINT_DOME`, now
  also each frame's "dome light": sample, world sun, ambient, fog) had a
  world sun swinging round the vertical, x from -0.34 to 0.62 and back
  every ~10 samples (y steady 0.81).
- **Cause**: MEDIUM's course sections lie in **two viewports** of Scud's
  scene. 0x80032C's sun is steady in world space (it changes by place, as
  before). **0x8003A0's sun turns round the vertical every ~10 frames
  while the camera stands still** (the grid, frames 2600-2900 of the pack
  run): an animated light, by its place the temple's (fire light; a
  guess). It holds the temple's sections (up to 293 of a frame) and some
  outside it (23-173 down to the canyon). The recorder kept the light of
  the viewport of the **first** section met, which was 0x8003A0 wherever
  it had any, and `draw_dome` (now `DomePack::substitute`) puts one sample's light on all the pack's
  sections, so the mountains (0x80032C's) took the turning sun.
  (`M3_PRINT_REC_LIGHT=1 build/cab603_headless --make-scenery 1`: per frame,
  each viewport's sections and world sun, "animated" marked.)
- **Fix** (`Scene::record`; pack version 11, old packs remade): the light
  of every viewport with sections is taken; `SectionRecord::vp_sun` keeps
  each viewport's world sun across the run and how far it moves a frame
  on average; one moving more than 0.05 (after 8 frames) is **animated**
  and passed over for a steady one; of the steady ones the one with the
  most sections. 0x80032C moves 0.0025 a frame on average and is never
  marked; 0x8003A0 is marked from its 8th frame. Lost: the temple's
  sections now take the steady sun too, not Scud's turning one (one light
  a sample for the whole pack; a light per section would need the dome
  drawn in more than one viewport).
- **Checked** (headless, `--scud-course 1 --drive 3000`): the drawn sun's
  x moves 0.0025 a frame on average from the start to frame 5400, against
  0.055 before; the canyon wall's brightness (top left of 248x192, every
  2nd frame, 3600-3760) moves smoothly 43 -> 81 -> 69 with the camera, no
  pulse. The other four packs remade: no animated viewport (only the
  run's frames 7-18, where a camera cut marks every viewport at once and
  the most sections decide, as before). Not checked: the window, MAME
  (Scud is NOT WORKING there).

### Scud MEDIUM's flames come on late (2026-12-05; the maintainer's night report, item 4)

- **Seen** (the maintainer): at the temple hairpin near the lap's end the flames
  light up only after the car is in the corner. Reproduced only by
  measure, not every pass (see the cause): the headless lap-1 pass had
  them on in time.
- **The flames** (`M3_PICK` / `M3_PRINT_MODELS` on a `--dump-3d` frame):
  camera-facing alpha billboards of boot-loaded nodes outside the course
  ranges, so pack **objects**: the far wall's **0x34C3E-0x34D74**, the
  near wall's **0x35008-0x3512A**; each flame steps through its nodes one
  a frame (its animation). Scud draws 15 of the far wall's in the hall.
- **Scud switches them on by place**: in the pack run (new debug
  `M3_PRINT_OBJ_RANGE=34c00-34e00 build/cab603_headless --make-scenery 1`:
  per frame, that range's objects reached and kept, the sample, the
  camera) none reach the scene up to frame 5382 (sample 2689, camera x
  -291.9, inside the tunnel before the hall) and 9-14 from 5385 on. The
  pack keeps exactly that (reached = kept).
- **Cause: the playhead lagged** (`DomePack::choose`): moving things
  (these flames: each (node, place) is seen in few samples) are drawn
  from one sample, the playhead, which stepped one sample a frame while
  its camera stayed within PLAY_NEAR (120 units) of ours. Daytona's car
  is a little faster than Scud's recorded one, so it fell behind until
  120 units, then jumped to the nearest. Over MEDIUM's first two laps
  (`M3_PRINT_DOME`, nearest sample against the playhead) it lagged more
  than 10 samples (~40 units) in 2909 of 4657 frames, up to 120 samples:
  the flames came on when the lagging playhead passed sample 2692, up to
  ~1.5 s after the car (in the hall, at the corner). BotE's dome the same
  (411 frames lagging, 627 ahead more than 10 samples).
- **Fix**: the playhead still steps one sample a frame, but when its
  camera is more than PLAY_SYNC (6 units, ~1.5 samples at speed) from
  ours it moves to the nearest sample from 60 back to 300 ahead (the same
  lap of the recording); standing still (the grid) it plays on in time.
- **Checked** (headless): MEDIUM to frame 9000: lagging more than 10
  samples in 2 of 4206 frames (max 11); flames drawn from 5492 (9, then
  10-14), at Scud's switching place; lap 2's hall 14-15. BotE's dome to
  6600: none lagging or ahead, moving things 6.0 a frame (6.8 before),
  pictures fine. The window (`M3_SCUD_COURSE=1`, 960x540, autopilot):
  brazier and wall flames lit as the hall comes into view. Not checked:
  the maintainer's own driving on the 780M PC; SB's moving objects (same code).

### Waterfalls look solid (2026-12-06; the maintainer's night report, item 5)

- **Seen**: MAME's BotE (`ref/mame-snap/bote/`) shows rock and palms
  through its waterfalls; our BotE (its own game, our renderer) too; our
  dome and our Scud MEDIUM graft drew them white and opaque. Scud's own
  MEDIUM through our renderer (pack-run dumps) shows thin see-through
  water: so not the renderer but the pack.
- **Found**: the waterfalls are **flipbooks**. Scud MEDIUM: a ring of
  ~10 boot-block nodes (0x43806 .. 0x43982, 0x0A or 0x1E apart) at the
  same place, each a unit lower than the last, one drawn a frame (model
  0x0A44FF3 in VROM, texture format 7 ARGB4444, polygon translucency mode
  1 = the texel's alpha, colour a8a8a8; texture place and UVs fixed: no
  texture upload, no node texture offset change; the only per-frame DMA
  is 81 KB of polygon RAM, the cars). BotE: a new vp-5 instance a frame
  (texture places e08da / e089a in turn). Each node is drawn in almost
  every sample, so the pack took them as still, and the union of the 12
  nearest samples drew the whole ring at once: `M3_PICK` on MEDIUM's
  water found 12+ translucent layers within 0.5 units, stacked opaque,
  and the water stood still.
- **Fix** (`dome.cpp` `flipbook()`, in `find_moving` at load: no pack
  remade): an instance (course section or object) drawn in at least 8
  samples whose runs of samples in a row average under 1.5 is a flipbook
  frame, so moving: drawn from the playhead's sample only (one frame of
  the ring a frame, kept with our place by the playhead). Counts
  (`M3_PRINT_FLIPBOOK`): MEDIUM 511 objects, BotE's dome 103 sections,
  BD 128 sections + 1069 objects, BN 1 + 140, EXPERT 512, SB 429.
  `M3_NO_FLIPBOOK` (debug) turns the rule off.
- **Checked** (headless): MEDIUM's water one layer, rock seen through it
  as in Scud's own, its texture place and instance changing every frame
  (flowing); BotE's dome waterfall as BotE's own; with `M3_SMOOTH_T=0.5`
  one layer too. BD, BN, EXPERT, SB at 3600-6000 (7 frames each) against
  the rule off: the same but for flapping banners (BD's START, an
  EXPERT sign) now drawn in one pose instead of several. Not checked:
  the window on the 780M PC.

### The waterfall goes out (2026-12-10; the maintainer's report)

- **Seen** (the window, the dome): on some laps, not always from the
  first, the waterfall went out for a moment as the car drove past it;
  once it had, it did so on every lap after.
- **Which waterfall**: first taken to be the two-tier one on the left early
  in the lap, coming out from behind the rock (`M3_SEC_HIDE=LO-HI`, debug:
  the playhead's course sections of those nodes not drawn; nodes
  0xBF712-0xBFF8C, 103 instances, the pack's only flipbook frames). A
  ring of 16 frames, one or two drawn a sample, each again every 16
  samples. **The one the maintainer meant** (2026-12-11) is the big one
  on the right after the Troop sign, before PALM ROCK VALLEY: nodes
  0xC0018-0xC08D8, flipbook rings; its cause was the playhead, below.
- **Cause: holes in the recording**. The ring is missing from samples
  822-828 and 2324-2330: the same place on recorded laps 2 and 3 (camera
  x -141..-133, z 205-217), just before the waterfall clears the rock.
  BotE drew less of its course in those samples (many still sections
  are missing too) and its ring stood still (a frame seen at 819 came
  again at 842, not 835). Still sections do not show it (the nearest
  samples' union), but moving ones are drawn from the playhead's sample
  only (12 "Moving things"), so for 7 frames there was no water. Lap 1 of
  the recording passes that place before its start: no hole. The
  playhead follows whichever recorded lap is near; once it ran on laps
  2-3 there it did so every lap. On the autopilot's line (`--drive 3000`,
  the low chase camera) the playhead crosses 2324-2330 at frames
  4091-4097 every lap, ~9 frames before the waterfall shows (4106): out
  of sight. Recorded lap 2's camera there is higher (y 13.8 against
  7.8-9.5), and BotE drew the ring on both sides of each hole, so it is
  in view from there: a higher camera or a later playhead shows the hole.
- **Fix** (`dome.cpp` `flipbook_holes`, `flipbook_groups`, in
  `find_moving` at load: no pack remade): flipbook frames grouped by place
  (within 40 units); for a group drawn about one frame a sample (its
  commonest gap between one frame's samples, the period, at most twice
  its frames), a run of samples with none of its frames, at most 12 long
  and shorter than the period, with frames on both sides, takes the
  frames of the sample one period before. The water flows on through the
  hole (819 bf758, ..., 822 bf8fc, 823 bf988, ... 828 bfc44, 829 the ring
  again). `M3_PRINT_FLIPBOOK` lists the holes; `M3_NO_FLIPBOOK_FILL`
  (debug) leaves them. Only the dome's pack (`DomePack::fill_flipbook_holes`,
  set by the window's and the headless tool's dome loads): Scud's packs
  have holes of their own (MEDIUM, BEGINNER NIGHT: some flipbooks blink
  every other frame in the arcade), not looked at.
- **Checked** (headless): the dome fills 14 samples (the two holes);
  without the period limit the spinning wheel (23 instances, period 120)
  was filled too, now not. In a race through the hole the playhead's
  sample has the ring frame (2 moving against 1). Not checked: the
  window with the maintainer's camera, where it was seen.
- **The big waterfall: the playhead on sample 0** (fixed 2026-12-11, from
  the maintainer's `M3_PRINT_DOME=1` log of a race where it went out on
  lap 2). It is three flipbook rings of 16 (instances at about 350 67 56,
  321 97 -14 and 261 156 -56), drawn from sample 1 of the recording. On a
  line 12.8 from recorded lap 1 there (over PLAY_FAR) the playhead looked
  for the nearest sample in the whole recording: sample 0, 11.1 away and
  ahead of the car. Sample 0 is the recorder's first frame and has none of
  the rings (24 moving sections against sample 1's 30). Each frame the
  playhead stepped to 1, found 0 nearer and went back: 7 frames with no
  waterfall (log rows 2048-2054, the video's flash: both sheets gone with
  the waterfall straight ahead). It depends on the line, so only some laps.
  The autopilot's line is nearer the recording and never went there. Now
  the playhead never takes sample 0 (`PLAY_FIRST` in `dome.cpp`; the window
  and the whole-recording search start at 1). Checked: the maintainer's
  camera path replayed through the playhead rules (2022 of 2240 frames as
  logged, the rest float rounding): before, the rings out for 2048-2053;
  after, drawn throughout (the playhead holds sample 1 a few frames, the
  water's animation pausing ~0.1 s there). Earlier guesses here (holes in
  the recording by `nodes.txt` from `M3_PRINT_SAMPLES`) were wrong: that
  list did not match the pack's own bits for these sections.

### The bridge lamps flicker (2026-12-07; the maintainer's report, item 2)

- **Seen** (the 780M PC, BEGINNER DAY): the spot lights along the bridge
  flicker across the screen horizontally. Headless shots (no smoothing)
  look like Scud's own: Scud (`--data data/scudplus`, course 0x80) draws
  node 0x32DE8 (four lamps: 0x32DF6 -> 0x32E00 near, a smaller model far)
  under per-frame nodes 0x8011xx, two groups 240 units apart, each a pair on
  each rail 28 apart (x) and 24 (z); our pack holds them as 8 still objects
  (x 142 / 170, z -136 / -112 / 104 / 128), and `choose` gives all 8 (debug
  `M3_PRINT_OBJ_NODE=32de8`); the walk draws both groups (debug
  `M3_PATH_STATIC=1 M3_PRINT_PATH=32de0`: paths through static nodes too).
- **Cause: the window's smoothing** (`scene_between`, 5b). Instances of one
  key were matched in turn, and `choose` lists the pack's still objects in
  the order of its nearest samples, which changes as they do: two lamps
  swapped partners and the picture between two frames slid one across the
  road or from one group to the other. Counted (`M3_SMOOTH_T=0.5
  M3_PRINT_SMOOTH_FAR=1`, a shot every frame 3600-4000, pairs more than 8
  apart): the lamp model's key 437 (many 267 apart), the bridge's other
  repeated models 1782; matched by nearest place: 3 and 24 (a group coming
  into view). `M3_SMOOTH_IN_TURN=1` (debug) matches in turn as before.
  Not seen in the window here; the maintainer to look on the 780M PC.

### The START board (2026-12-07; the maintainer's report, bug 14)

- **Seen** (the 780M PC, BEGINNER NIGHT): the LED board over the start line
  hard to read, its yellow letters broken, as if lit only some frames.
  Headless the same (`out/bl/night/f03600.pic`, `--scenery 2`): "START"
  with half an S at 496x384, only scraps of letters at 992x558 wide.
- **Scud's own** (pack-run dumps 3330-3347, `--data data/scudplus`): the
  board **blinks**: lit 8 frames, dark 8. One per-frame node (0x801158 at
  the start line; `M3_PATH_STATIC=1 M3_PRINT_PATH=37aa0`) points at the
  unlit board 0x37AA6 (model 0x96AD1D) or the lit one 0x37AB0 (0x96AD34),
  the only change between frames 3339 and 3340 (`M3_PRINT_MODELS` diffed).
  The pack keeps both as still objects (below the course block).
- **Cause**: runs of 8 samples are too long for the flipbook rule (runs
  under 1.5), so both were still and the nearest samples' union drew the
  lit and unlit boards together in one place: depth fighting, which
  letters survive changing with the resolution.
- **Fix** (`dome.cpp` `BlinkGaps`, in `find_moving` at load; no pack
  remade): per node, the gaps between one run's start and the next, all its
  instances together; a node whose commonest gap (the period) is 8-80
  samples and holds at least 16 gaps and 60% of the gaps under four periods
  **blinks**: its instances moving, so the playhead's sample shows the
  arcade's own blink (the playhead steps a sample a frame, so the rate is
  Scud's). Found (`M3_PRINT_FLIPBOOK=1`, now also "blinking" lines with the
  period): BEGINNER NIGHT only: the LED boards 0x37AA6 / 0x37AB0, 0x37ABA /
  0x37B3C, 0x37AEC / 0x37AF6 (every 16), and the airport's glow lights
  0x354CC, 0x354D6, 0x36D34, 0x36D52, 0x36D70 (~160 instances each, every
  40: they blink in Scud too; before, always on). The sea's sections
  0x4C3FE (DAY) / 0x4C408 (NIGHT) also passed the test at a period of 4-5:
  left out by the 8 floor. **Studied after** (the maintainer's request): not an
  animation but culling at the edge of Scud's view: their runs are
  irregular (DAY: 113 instances, runs of 1-11 samples at uneven gaps, some
  instances one run of 457; NIGHT: 109, 120 of ~170 runs a single sample,
  gaps 2-9 scattered); still, the pack draws them all, which is right for
  still scenery. The sea through BEGINNER's glass tunnel (our race, frames
  4900 / 5000) looks as in Scud's own (pack-run 4100 / 4300): no fix needed. DAY, MEDIUM,
  EXPERT, SB unchanged (no node found). `M3_NO_BLINK=1` (debug) turns it off.
- **Checked** (headless): the `.pic` draws START whole; a race (`--scud-course
  2 --drive 2900`, every 3rd frame 3540-3720) shows the board lit ~8
  frames, dark ~8, the letters whole ("3 LAPS TO GO": the message Scud
  showed there in the recorded run); `M3_SMOOTH_T=0.5` the same, no
  ghosts. Not checked: the window on the 780M PC (whether the blink looks good
  to the maintainer; a solid lit board would be the other choice: the lit node
  drawn, the unlit one hidden).

### The lap board follows Daytona's laps (bug 24, 2026-12-10)
- **Seen** (the maintainer's 780M PC, BEGINNER NIGHT, a 4-lap race): the LED board
  over the line read "2 LAPS TO GO" as the car crossed into the last lap.
- **Why**: the board is pack objects played by the playhead, so it showed
  the message of the recorded run's lap there, not ours. Scud's recording
  (2600-9000) holds only START, 3 LAPS TO GO and 2 LAPS TO GO.
- **Scud's own rule** (`M3_NO_JIT=1 M3_RAM_WATCH=1e02e0,128` on Scud's own
  race; `M3_PRINT_DL_POINT=37a00-37c00`, new: display-list words pointing
  into a culling range, printed when they change): the board's models are
  entries of a table of node pointers at RAM 0x1E02E0 (model id 0x396 + n;
  the board's from node 0x37A06, 10 words apart: 16 dark, 17 START, 18 LAPS
  TO GO, 19 FINAL LAP, 20 GOAL, 21-30 digits 0-9, 31 a blank digit).
  0x36020 picks them from a count r10 = the player's laps done (byte +0x98)
  **plus one once past half the lap** (0x35FE4: +0x10A against half a
  course count): 0 START, = laps GOAL, = laps - 1 FINAL LAP, else the laps
  to go (laps - r10) in two digits (tens blank under 10; the ones moved
  along x by a translate) and LAPS TO GO; lit 8 frames, dark 8. So the board
  ahead of the line names the lap about to begin.
- **Fix** (`DomePack::find_board` on load, `board_now` after `choose`;
  `scud_graft::Hook::lap_board`; `Scene::board_done` / `board_laps` /
  `board_frame`, set in the window and headless): the pack's recorded board
  places (`M3_PRINT_BOARD=1`: BEGINNER NIGHT's START / dark / LAPS TO GO at
  one place, the tens at (-87.19, 7.25, 168.20), the ones 2.05 along x)
  get instances of entries 16-20 and of the digits added; each frame the
  recorded pieces chosen are replaced by Scud's choice for Daytona's count:
  laps done from car +0x98 (0xFFFF in the rolling start: 0, START), plus one
  once the player's AI-line point (+0x114 / 0x1C) is past half the line's
  count (e1 0x105FAC, in the graft's ROM tables), of the race's laps
  (0x105016). Two guards (`Hook::board_half_met`, `board_laps_at`): no
  one more until a first half of a lap was met since the race began (the
  grid stands behind the line, past half: START there), nor within 30
  frames of +0x98 changing (the frame the line is crossed the AI point is
  not yet past it: a count two ahead for one frame). No pack remade; the
  other four courses hold no board piece (find_board adds nothing).
- **Checked** (headless `--scud-course 2 --drive 3000 --gpu`, 4 laps): the
  count 0 to frame 4403, then 1-4 from each half lap (4403, 6250, 8129,
  10020), no jumps at the line; pictures 60 and 52 frames before each line:
  "3 LAPS TO GO", "2 LAPS TO GO", "FINAL LAP" (a model the recording never
  had, drawn from Scud's culling RAM in the pack), "GOAL", each lit in one
  and dark in the other. The window (`M3_SCUD_COURSE=2`, `--drive`, 5000
  frames) the same count. Not checked: a mirrored race, the rolling start
  (0xFFFF read as START), a race of 10 laps or more (the tens digit).

### AI cars at EXPERT's last corner (2026-12-07; the maintainer's report, item 3)

- **Seen** (780M PC, EXPERT, Scud start Rolling): the AI cars do not take the
  bend before the line (into the Bull Ring) in the rolling start and hit its
  outer wall; many are out before the green. Reproduced headless
  (`--scud-course 3 --scud-rolling --drive 3000`, `M3_CARS=40
  M3_DRIVE_STATE=1 M3_DRIVE_EVERY=5`; a hit = speed +0x34 down more than
  0.2 in 5 frames): 14-16 hits there before the green (every car, at
  ~(-350, 345), x -354 the wall), ~2 after it all race. A second place,
  ~(120, -560), takes 12-20 hits in the race (not studied).
- **What Daytona's AI reads** (`M3_ROM_WATCH` on the line, PE BEGINNER and
  the graft): an AI point's 4th float (+0xC) is **the target speed**
  (units a frame, as car **+0x34, the speed**; 1.37 = 296 km/h): 0x21788
  sets car +0x2E0 = (target - speed) / target when under it, else 0 (lift
  off and coast, ~0.0026 a unit of the way); bit 0x40000000 of car +0 when
  over (0x20BAC). Daytona's lines: BEGINNER 1.30-1.56, EXPERT 1.02-1.55;
  Scud's (grafted) EXPERT 0.69-1.54, MEDIUM 0.86-1.64, SB 1.14-1.46.
  Steepest fall a unit (p99) about 0.005 in both games; cornering asked
  (v^2 x curvature, Menger over points 2 apart) at most ~0.03 in both.
  +0x10..+0x17 are four halfwords (+0x16: a steering bias by the turn
  ahead, read at 0x2C630; **corrected** 2026-12-07, it was noted here as
  "Daytona within +-1400, not read": see "EXPERT's second crash place"), +0x1A
  (Daytona: rising, ~3 x the index; Scud: the point index) goes to car +0x30.
- **How an AI car steers** (car 9 through the bend): the wheel car +0xC0
  (steer +0x8A = -(+0xC0) >> 3, 0x2DFA8) is moved by 0x2BF20 toward the
  angle to an aim point (+0x304, +0x308) at most +0x338 a frame (1023 /
  511); the aim (0x2C3E4) chases a target at the car's speed (0x2C538): the
  target is the line's point k ahead of the car's (0x20598: k = 1, 2, 4 ..
  until farther than 10.0 from it, 0xC2270; 0x2066C point k ahead), turned
  by the line's heading +0x302 and moved +0x318 across (0 here); 0x206A8
  (BEGINNER only, the last 8 segments: a road quad's own guide point) and
  0x207BC (a pit path, 0x20008) can replace it; +0x314 a mode (a routine
  from the table 0xC2254; 0 then 2 here). The rolling flag 0x1062CD (1
  until the green) is read at 0x2D984, 0x2E65C, 0x2F070 (a speed / grip
  block skipped), 0x251A8 (a whole routine skipped) and others. Car 9 in
  the rolling start: its aim ran on straight (z 366 -> 361) while the line
  bent away (at x -331 the line is at z ~351, the aim ~362); the wheel even
  turned the wrong way, then went to full lock (-8192) at the wall. Scud's
  points there are uneven (3-4 units apart, then 10.8; Daytona's ~7.8
  everywhere). Why the aim leaves the bend in the rolling start only is
  **not settled** (the same bend is taken in the race).
- **Fix: EXPERT's rolling grid after the bend** (`scud_graft.cpp`
  `rules()`, only EXPERT with Scud start Rolling; Scud's own EXPERT start
  is standing): records on lines 0 / 3 in turn, segment -(4 + 2 x row),
  the player (record 0) last at -42; the bend ends ~44 segments before
  the line. Checked headless: no hit before the green (was 14-16), the
  rolling start, 3-2-1 and green as before (pictures), the race's other
  place as before. Every other course keeps BEGINNER's own grid.
- **Tried, kept off**: target speeds capped by cornering and sloped down
  ahead of slow points (`fit_ai_speeds`, program and tool, byte-equal;
  `M3_AI_LAT=0.016 M3_AI_COAST=0.0026` to try, `M3_PRINT_AI_FIT=1` counts):
  it does not touch this bend (the line cuts it gently: the AI never got
  to those speeds) and lowers 67-107 points a line, which item 4 (MEDIUM's
  AI too slow) argues against. A lead for item 4: Scud's target speeds
  (+0xC) are Scud's cars'; Daytona's AI follows them as they are.

### MEDIUM's AI cars slow (2026-12-07; the maintainer's report, item 4)

- **Seen** (780M PC): on MEDIUM the AI cars are slow and too easy to pass.
- **Measured** (headless, `--scud-course 1 --drive 3000`, `M3_CARS=40
  M3_DRIVE_STATE=1 M3_DRIVE_EVERY=20`, frames 3600-9000; speed = distance
  moved over 20 frames, units a frame): the AI median 1.245 against the
  autopilot player's mean 1.33; on Daytona's own BEGINNER 1.26 against
  1.20. Scud's own MEDIUM race (`--data data/scudplus`, its car blocks
  0x300 apart) runs its AI at 1.18 and the autopilot's car at 1.16: the
  graft's AI is already as fast as Scud's own, but Daytona's car is faster
  on Scud's course than Scud's car is. Where it is lost: the long climbs
  (points 75-150 and 225-275, 140 units up, twisty): AI 1.14-1.32 where
  the player does 1.43-1.48; and the fast downhill (AI capped, below).
  The drive report now prints each AI car's target (`tgt`, its point's),
  cap and top speed; `M3_DRIVE_FORCES=N` the force terms of car N and the
  player.
- **How Daytona's AI keeps its pace** (all `M3_RAM_WATCH` on car 5's block
  and the routine read at the writer; `tools/dev/program_map.csv`):
  - speed +0x34 += +0x3C each frame (0x2E67C, the only writer); +0x3C =
    (grip +0x184 x drive + shift cut +0x188 x drive - +0x16C) x the float at
    **0xDA4F0** (0x2DE48; the same formula at 0x731F4). Drive is the engine
    curve by rpm, the gear and the pedal; +0x16C stays 0 (no slope term:
    an AI car climbs as it runs on the flat; it loses on climbs because
    they are twisty, the grip circle +0x184 taking from the drive).
  - the pedal (0x2C06C): full gas, or full brake and no gas when the speed
    is at or over the car's **cap +0x44** (~90% of frames full gas);
  - the cap (0x2C0CC) = min(the car's **top speed +0x38**, the next AI
    point's target speed passed through 0x2CD0C / 0x2CF20 / 0x2CF8C; the
    first cuts it by a cube of another car's +0x2E0, a rubber band, not
    followed);
  - the top speed comes from the race start record's +4 float (0x1F954;
    the records at 0xD9D2C that the graft's `rules()` already rewrites):
    1.30-1.45 for PE's 39 AI cars, the same on every course.
  On Daytona's BEGINNER the AI rides its cap (median 0.005 under it, 4%
  of samples braking); on MEDIUM it is 0.054 under (8% braking): it brakes
  for each slow point and gains speed back slowly.
- **Tried** (M3_AI_TOP, M3_AI_SCALE, M3_AI_GAIN: debug variables, in place
  of the table below), AI median / crash count (a car's speed down 0.2 in
  20 frames; 10 before; noisy run to run):
  targets x1.06: 1.248; x1.12: 1.284 (the cap then is the top speed);
  gain x1.5 or x2 alone: no change (the cap holds them); tops x1.10:
  1.257; tops 1.10, targets 1.08, gain 1.5: 1.304 / 36; the same, gain 2:
  1.303 / 41; **tops 1.15, targets 1.12, gain 2: 1.331 / 22**.
- **Fix** (`scud_graft.cpp` `AI_PACE`, by course; only MEDIUM changed):
  tops x1.15 (the grid records, in `rules()`), targets x1.12 (the graft's
  AI lines, in `make()` and `scud_course.py` `AI_TARGET`: byte-equal on
  all five courses), gain x2 (0xDA4F0, in `rules()`, given back with the
  other rules when the graft goes). AI median 1.331 against the player's
  1.38 (ratio 0.96, was 0.94; Daytona's BEGINNER 1.05). More crashes in
  the pack (22 against 10): left, as the maintainer is to judge it on the 780M PC.
  Not done for the other Scud courses (not reported).

### EXPERT's second crash place (2026-12-07; PROGRESS next step 1)

- **Seen** (headless, `--scud-course 3 --drive 3000`, `M3_CARS=40
  M3_DRIVE_STATE=1 M3_DRIVE_EVERY=5`, 9000 frames; a hit = speed down 0.2
  in 5 frames): 51-67 AI hits a run, 35-48 of them at ~(140, -580), points
  81-83, every car of the field on each lap, rolling or standing start.
- **Why**: each car, ~10 points before, enters AI **mode 4** (+0x314) and
  its wheel then moves at most 3 a frame (+0x338; normally 511 / 1023), so
  it runs straight on through the left-hander at points 75-85 into its wall
  (the drive report's `st` crept -3 .. -78 while the angle to the aim point
  grew by ~100 degrees). The chain, each step watched (`M3_RAM_WATCH`,
  `--break`; `tools/dev/program_map.csv`):
  - the car's front left wheel crosses onto quad 0x8AD at point ~71, a
    Scud kind 5 (outer band, our 0x95, a wall: kind bits 0x8020 under the
    mask 0x7061 at 0x31A20) lying right at the road's edge (road quads
    0x46 / 0x47 ~12.5 wide, no kerb); at a shallow angle 0x31B4C calls it a
    scrape (car +0 bit 0x20000000), 0x8D6D8 zeroes the wheel and starts a
    31-frame reaction (+0x8C);
  - while +0x8C > 0 the mode pick 0x2CA40 chooses mode 4 (time +0x316 =
    57 frames); mode 4's routine 0x2CA14 runs every frame (from the table
    0xC2254 in the aim routine) and sets the rate 3 with its own time
    +0x33A = 57, counted down only after the mode ends: ~114 frames with
    the wheel all but held. In the rolling start neither time is counted
    (0x2C284's and 0x2C5E8's counts are skipped until the green): held to
    the green.
  - why the car is there: Daytona's AI cuts curves. 0x2C630 adds to the
    angle the wheel aims for the AI point 7 ahead's halfword **+0x16 / 4**
    when |+0x16| >= 0x1000; +0x16 has the sign of the line's turn ahead in
    both games (Scud's and Daytona's lines alike: ~2.5 x the turn over 30
    units, in angle units; 190-455 points a Scud course, 1907 on PE's
    BEGINNER). Measured over a lap, AI cars sit 2-4 units inside their line
    on curves (median by 10 points). Here the line runs 5.5 units off the
    left wall and the car ~4.2 inside it. Daytona's own lines come as near
    their walls (1.5-2.5 units at places), but its roads have kerbs and
    run-off before the walls; Scud's narrow streets do not.
- **Tried**: pushing the graft's AI points out from wall edges to 3 / 3.5
  units: no change (51-61 hits): the points near this place were already
  ~5 off the left wall, and moving off the right one pushes toward it.
  Ending mode 4 early alone: worse (re-entered while +0x8C runs, the rate
  time re-armed). Capping only the rate's after-time: 23, but not in the
  rolling start.
- **Fix** (`scud_graft.cpp` `scrape_hold`, each frame with the graft, all
  five courses): an AI car in mode 4 keeps it at most 20 frames, then the
  rate 3 at most 10 more; in the rolling start the hook counts both down
  itself, ends the mode (0) and gives the rate back as 0x3FF (as 0x2C5FC
  does). `M3_AI_HOLD=N` / `M3_AI_TAIL=N` to tune, `M3_AI_HOLD=-1` the
  program's own. AI hits a run, before / after: EXPERT 51 / 17 (this place
  35 / 1-2; the rest mostly the bend into the Bull Ring in the race),
  BEGINNER 1 / 2, MEDIUM 0 / 0, course 2 5 / 8, SB 2 / 1 (one run each:
  the small counts are noise). Checked by counts only, not seen in the
  window. Linked play: the hook runs alike on every machine (lock-step).
- The drive report now prints each AI car's yaw (+0x2A) and aim angle
  (+0x33C); `M3_DRIVE_WHEELS=N` also its wheels' quads (+0x1A4..).

### EXPERT's blue block before the line (2026-12-07; the maintainer's bug 6)

- **Seen** (headless `--scud-course 3 --drive 2900`, `--wide`, shots every
  3 frames, frames 6940-6960 of lap 1, plain and `M3_SMOOTH_T=0.5` alike):
  on the last straight before the line, a band of flat blue across the far
  end of the street, between the road and the houses. Missed at first with
  shots every 20 frames (it lasts ~20 frames a lap).
- **What the blue is**: viewport 1 drawn alone (`--variants`) is the
  backdrop: sky, hills, then plain blue below them; the pack's houses and
  far road were not drawn over it. `M3_PRINT_DOME`: the nearest recorded
  camera was **31.8 units** away (sample 4030).
- **Why**: Scud's MEDIUM and EXPERT start standing just past the line
  (EXPERT's grid z -95, its pit fork at z 30; MEDIUM's grid z 278, fork
  z 340). The pack run's pit detour (`via_from`; "The pit lanes in the
  packs" above) begins at the first pass of the fork, the end of lap 1, and
  the run stopped at frame 9000 before lap 2 came back. So the road from
  the fork to the line (EXPERT ~125 units, MEDIUM ~60) was only ever seen
  from the lane, 30-40 units aside, whose sections leave out the street's
  far end. BEGINNER DAY and BEGINNER NIGHT start rolling and pass their
  last straight on the racing line before the pit (steering logs, 3125-3375
  and again 8500-8875).
- **Fix** (`scud_course_source`, pack version 15): MEDIUM's run goes on to
  frame 12100 and EXPERT's to 12200 (the gas held to the end), so they come
  round once more on the racing line after the pit (MEDIUM's stretch at
  ~11650-11800, EXPERT's ~11700-11950). Lap 2 timed out without help
  (EXPERT stopped at 11500, point 384 of 432: the pit stop costs ~700
  frames), so `ScenerySource::floor_addr / floor_value` now raises a RAM
  word every frame from `record_from`: Scud's `race_timer` (0x104010,
  frames left) kept at 600 or more. Packs: MEDIUM 34 MB, EXPERT 30 MB
  (was 26), ~115 s each with two at once. `M3_PACK_LAST=N` (debug) runs a
  pack run to frame N instead.
- **Checked** (headless, the new packs, `--wide`, `M3_SMOOTH_T=0.5`, a
  picture every 5 frames, a scan for backdrop-blue pixels below the
  horizon): EXPERT 3000-14500 (three laps to RESULT): the band gone (that
  frame's nearest sample now 3.7 units away); every other hit is real blue
  (car livery, SEGA banners, title, RESULT). MEDIUM 3000-10000 (three
  passes of its last straight): none. Not checked: the window, the 780M PC;
  whether bug 10 (MEDIUM's flames jumping on the right coming to the line,
  the same stretch) changed with it.

### SB's sky through the windows (2026-12-08; the maintainer's bug 7)

- **Seen** (headless `--scud-course 4 --drive 3000 --wide`, frames
  ~4400-5300): the living room's tall windows showed flat saturated blue
  where Scud (its own pack-run frames drawn with `--data data/scudplus`)
  shows a pale sky with clouds.
- **What the windows are**: one pack polygon behind the panes (node
  0x51388, tex0 0x449e, opaque, the same in Scud's frame and ours); its
  texture's texels are see-through (contour), so the window shows what is
  under the 3D. In Scud that is **tile layer 2**: a strip of clouds, the
  layer's whole 512-pixel width, upper ~250 lines (`M3_LAYERS=1`). In
  Daytona's race layer 2 is a flat blue fill (Daytona's sky is 3D). The
  texture data in the pack is Scud's own (byte-equal at frames 2600-5200).
- **How Scud scrolls it** (30 pack-run frames, layer 2's scroll register
  against the heading of the view rotation, `atan2(m[0][2], m[0][0])` of a
  scenery instance): y fixed at 128, no line scroll, **x = -heading x
  1536 / 360 deg, mod 512** (the strip three times round a turn): 45 deg ->
  320, 140.7 -> 424, -88.3 -> 377, -177.7 -> 246, all within 1 pixel.
- **Fix** (pack version 16): `ScenerySource::sky_layer` (SB: 2); at
  `snapshot_at` the pack run keeps the layer whole (`TileGen::draw_plane`:
  x scroll 0, its y scroll, no stencil) as `DomePack::sky_art` (512 x 384
  RGBA). `DomePack::substitute` works out the sky's x (`RaceExtras::sky_x`; `Scene::sky_x` before core
  split step 3c) from our camera's heading by
  Scud's rule (`M3_PRINT_DOME` prints it); the window and headless draw
  the strip into the below-3D layers in place of Daytona's
  (`m3::draw_sky`, wrapping round for widescreen). Only SB has one; every
  pack is made again once (version 16).
- **Checked**: the frame of the report (Daytona frame 4700, heading 138.5,
  x 433) beside Scud's own nearest frame: the same clouds in the windows,
  4:3 and 16:9.

### MEDIUM's spin at the wall before the line (2026-12-08; the maintainer's bug 11)

- **Seen** (780M PC): on MEDIUM, brushing the right wall on the straight into
  the temple (after the last corner), the car stops and spins round to
  face backwards.
- **Reproduced** (headless, `--scud-course 1 --drive 3000`,
  `M3_DRIVE_OFFSET=8`, brake 6220-6275): at frame 6479, (-58.5, 386),
  running along the wall x -57.5 about 9 degrees off it at 267 km/h, the
  car's speed fell to 120 and its heading turned ~110 degrees. (The plain
  autopilot also crashes at frame 6310 here, but that one is real: it
  runs wide through the last corner at 296 km/h into the outer band at
  ~52 degrees.)
- **Two wall tests in Daytona** (`tools/dev/program_map.csv`): a wheel on
  a wall polygon, 0x31A80 (the angle against the polygon's +0x3E; a hit
  over ~34 degrees, else a scrape), and the **car body's**, 0x333A8: each
  body point on a wall kind takes a wall line from its polygon, the hit
  graded by |velocity direction . the line's normal| (over 0.556 a hard
  crash, 0x33DD0: +0xB7 = 0x1C, the heading turned, velocity x 0.75).
  This crash came from the body test (`M3_RAM_WATCH` on car +0xB7: written
  at 0x33EB4; the drive report's new `body wall` line, with
  `M3_DRIVE_WHEELS=0`, prints the line's normal and corner).
- **Why**: which edge of a wall polygon is its face is written in the
  low byte of the attribute halfword (+0x3D): bit 0x10 << i set when edge
  i (corner i to i + 1) borders only walls (or nothing). Daytona's own
  walls: 0x74 (face edge 3), 0xD4 (1), 0xE4 (0), 0xB4 (2), 0x54 (1 and
  3), triangles 0xE5 / 0xD5 / 0x75 (edge 2 to 0); checked on all of
  PE's wall polygons against which edge borders a non-wall polygon, no
  exception. The body test reads it for triangles (table 0xC2B98, jump
  table 0xC2BA8) and, for quads, bits 0x80 + 0x20 (faces 0 / 2 instead of
  1 / 3); with none it takes edge 1-2 or 3-0, the one on the point's side
  (0x34AB4). The graft wrote 0x04 / 0x05 (no faces). Where Scud's right
  wall steps back (x -57.5 to -50 at z 384) the band is a **fan of
  triangles** round (-50, 384); edge 3-0 of each is a spoke, across the
  road; a car passing the wall's end touched the fan and was graded as
  hitting that spoke head on (normal (0, 1), the car running -z).
- **Fix** (graft, program and tool, byte-equal on all five courses): each
  0x95 polygon gets the upper nibble Daytona's rule gives (edges matched
  by exact corner bytes with the non-wall polygons'). Scud's quads come
  out 0x74 / 0xD4 (as before by side); the triangles (MEDIUM 9, EXPERT 22,
  none elsewhere) now have their face. Checked: the run above passes the
  fan at 275 km/h; a crash after it (frame 6560, (-55, 285)) is real: the
  aim had taken the car down the pit lane into the island's nose.

### AI cars smoking on EXPERT (2026-12-08; the maintainer's bug 12)

- **Seen** (780M PC): on Scud EXPERT many AI cars drive over the drawbridge
  (before the hard right) with smoking engines, and elsewhere too.
- **What the smoke is**: Daytona's own damage. Car +0x352 (halfword) holds
  damage points; 0x425D8..0x42610 sets the damage stage +0xC8 from it each
  frame: 3 when car +0 bit 0x40, else 0 under the model's first step, 1
  under its second, 2 above (steps: bytes +0x58 / +0x59 of the entry at
  0xC9098 + 4 x model +5, models >= 8; 100 / 200 for every model). The
  stage picks the damaged body (0x42A08) and goes into an effects word
  (0x2F668): stage 1 is the smoking engine. (The attract's tips warn of
  "rival cars blowing smoke": a feature, not a fault.)
- **Where the points come from** (`M3_RAM_WATCH` on car 5's +0x352):
  car-to-car contact only, 0x30FCC and 0x31230: each frame two cars
  touch, both gain (|relative velocity| x 12 (0xC25E4 / 0xC25E8)) & 7.
  The drive report now prints each AI car's damage (`dmg`).
- **Measured** (headless, `--drive 3000`, `M3_CARS=40 M3_DRIVE_STATE=1
  M3_DRIVE_EVERY=5`, frames 3000-9000, points gained by the field):
  Daytona's own BEGINNER 484 (39 cars), its EXPERT 344 (29 cars; course
  picked with `1500-1900:a0=c0,1800-1810:gas`), Scud EXPERT grafted
  **1987** (39 cars): ~4 times as much a car. Most at points 115-135 and
  365-375, and at the drawbridge (points ~60-75, y 35 -> 45). A whole
  three-lap Scud EXPERT race: 9 AI cars past 100 (worst 193).
- **Why**: Scud's narrow streets keep Daytona's AI cars bunched: they are
  in mode 2 (moving aside to pass, +0x318 up to 8-12 units) 29% of the
  time (Daytona's EXPERT 11%) and in mode 4 (the scrape hold) 3.8% (0.4%).
  **Ruled out**: fewer wall scrapes (the points' turn bias +0x16 halved or
  zeroed, `M3_AI_BIAS`, a trial since removed: mode-4 entries 117 -> 49,
  damage the same); Daytona's AI lines 4-7 (Scud's four lines given twice)
  are not used by any car (moving them aside changed nothing); the
  segment quads (e12 -> 0x105FE0, 0x40 a segment, four corners (x, y, z)
  at +0 / +0xC / +0x18 / +0x24, **not** the start grid as guessed in "The
  road surface"): the AI's road edges +0x1C0 / +0x1C4 (0x21BA0, by car
  segment +0x112) come from them, 24.2 wide on Daytona's BEGINNER, 25 on
  Scud's EXPERT, neither reaching over a wall (sampled across each).
- **Fix** (`scud_graft.cpp` `keep_ai_damage`, each frame of a race on a
  grafted course, after the board's frame): an AI car keeps 25% of the
  points it gains (the rest carried in hundredths), and its stage is set
  again by the program's rule the same frame. The player's car (and
  *0x737A7C) is left alone; linked races (no AI cars) untouched.
  `M3_AI_DAMAGE=N` (debug): percent kept, 100 the program's own. Measured:
  frames 3000-9000 1987 -> 613 points; a whole EXPERT race 9 cars past
  100 -> none (worst 65), so a car can still smoke after a bad pile-up.

### The Hornet's body on Scud's courses (bug 23, 2026-12-09)
- **What**: on a grafted Scud course PE's Hornet (the SPECIAL car, wheel
  0xFF at the car select) showed only its wheels, driver and shadow.
- **Why** (`M3_PRINT_TOY_NEAR`, `M3_PRINT_NODE_WORDS`, `M3_PRINT_PATH` on
  `--dump-3d` frames of SB and of PE's BEGINNER, both frame 3400): the
  Hornet's parts are **not** in the shared car range 0x30000-0x60000 like
  the other cars': its display-list nodes (0x800e56, 0x800e74, 0x800e92)
  point into culling words 0x63942 / 0x644xx on SB and 0x731ae / 0x731b8 on
  BEGINNER, i.e. **inside PE's fence range 0x60000-0x80000**, which a pack
  (the dome or a Scud course) drops once PE's course was met in the frame.
  The Hornet's parts hang under the cars' viewports (first nodes 0x80018c,
  0x8001c6); the fences (SB frame) under 0x80035c, PE's course under 0x800396.
- **Fix** (`race_extras.cpp`, `RaceState::car_tops`; once `scene.cpp`): a depth-2 display-list node whose
  matrix puts it at the player's car (`near_stretch`, `RaceExtras::player_car`)
  marks its viewport's first node as the cars'; the fence drop is skipped
  in such viewports (this picture's and the last's, so the walk's order
  does not matter). Needs `player_car` (the window and live headless runs;
  a `.pic` needs `M3_PLAYER_CAR`).
- **Checked**: SB and Scud course 2 with the Hornet (`--gpu`, frames
  3000-3600): body drawn, no PE fence back; the dome's BEGINNER pictures
  the same as before (a non-Hornet car). Not checked: the Hornet in the
  dome (same rule, so it was likely missing there too and now drawn); a
  linked opponent's Hornet when the player's car is another.

### The Hornet's handling is the game's own (bug 22, 2026-12-10)
- **Report**: PE's Hornet (the SPECIAL car, wheel 0xFF at the car select)
  smokes its tyres nearly all the time and is hard to steer.
- **Checked against MAME**: our autopilot drove the Hornet on PE's
  BEGINNER (`--drive 3000`, wheel 0xFF 2050-2600 and gas 2300 at the car
  select) with its steering written (`M3_DRIVE_LOG`); MAME replayed that
  timeline (`tools/mame/drive_replay.lua`, from the frame the player's car
  word +4 first reads 0x00030000, the Hornet: our 3209) and logged the car
  each frame. **1438 frames (24 s, over a lap) the same**: place within
  0.05, steer +0x8A, front / rear slip +0x18C / +0x18E equal every frame.
  So the Hornet's handling on Daytona's courses is PE's, not our board's.
- **Against the NORMAL car** (+4 0x00010000), the same autopilot,
  `M3_DRIVE_SLIP` every 10 frames, 3700-7000: BEGINNER mean |steer| 1008
  against 585, |front slip| 1341 against 699, |rear slip| 475 against 232,
  rear over 1000 33 times against 8 (the Hornet also faster: 312 km/h mean
  against 280). On Scud's course 0 (the graft) |rear| 356 against 301,
  |steer| 1267 against 804: no worse than on Daytona's own, so the graft's
  surfaces do not add to it.
- **Decision**: left as the game's; no gentler Hornet option (the
  maintainer, 2026-12-10).

## 16. The import (stage 12; `core/src/core/board/romset_import.*`)

- **What**: the program makes `data/<set>/` from the player's zips itself
  (no Python): a port of `core/tools/romtool.py` (1b). Chips found by the CRC-32
  in each zip's directory (any zip or file name; split or merged sets;
  folders give their `*.zip`), read and CRC-checked with **miniz** 3.0.2
  (MIT, fetched pinned by SHA-256), laid out by MAME's tables
  (`tools/romsets.json`, built into the program by `core/tools/embed.cmake`; a
  small ordered JSON reader in the same file). Files go to
  `<set>.part/` and are then moved into `<set>/` one by one, `romset.json`
  last (`roms::made` = it exists): an interrupted import is not taken as
  made, and files of ours already in `<set>/` (logo.png, Scud's pictures)
  stay. `romset.json` is written the way Python's `json.dump(indent=1)`
  writes it.
- **Checked** (2026-12-04): `cab603_headless --import out/imp roms` (roms/:
  dayto2pe, daytona2, scud, scudplus and an unrelated zip) wrote the three
  sets, **all 27 files byte-equal** to romtool.py's (the ROMs and
  `romset.json`), 6.3 s on this laptop.
- **A new EEPROM made SINGLE by the program** (`Model3::single_if_new`,
  2026-12-04): when the EEPROM holds no settings (no `M3SEGA` mark / CRC),
  power on, 400 frames unseen (no sound) while the game writes its defaults
  (LINK ID MASTER), LINK ID SINGLE (record +18 = 0 in both copies, CRC made
  again: `d2ee::set_link_id`), power on again, `frame` back to 0 (scripts
  count from there). **Scud's LINK ID is record +18 too**: a new Scud
  EEPROM after 400 frames and our SINGLE one (`ref/nv-ours/scudplus-single.bin`)
  differ only at record +18 (1 -> 0) and +1 (the write count, 1 -> 2); the
  same holds for PE against MAME's SINGLE NVRAM (COUNTRY Japan in both, the
  defaults). (The EEPROM file stores 16-bit words low byte first: a byte
  diff of the files shows +19 and +0.) Used by the window (first start and a
  game's first switch), `cab603_headless` (an EEPROM without settings, unless
  `M3_NEW_EEPROM=1`) and the scenery packs. **Checked**: empty save
  folders, headless PE to the car select and rolling start, Scud to its
  select and a race; the window (PE) to the rolling start. Not checked: the
  menu's Game switch to a set never played (same helper).
  **That switch was broken** (2026-12-10, the maintainer: Scud Race Plus
  chosen the first time looped its boot screen, "CANCELLED", until LINK ID
  SINGLE was set by hand): `load_nvram` kept the board's EEPROM and backup
  RAM when the save folder had no file, so Scud started with Daytona 2's
  EEPROM, valid by its mark and CRC; `single_if_new` did nothing and Scud
  wrote its defaults, LINK ID MASTER, over it (headless: Daytona's
  `eeprom.bin` in a Scud save folder: record +18 = 1, a black screen).
  Fixed: a missing file means a blank memory (0xFF). The window also puts a
  saved LINK ID other than SINGLE back to SINGLE at every start and game
  switch (`single_again`; linked play sets its own afterwards and never
  saves it), which repairs saves already broken this way.
- **The ROMs screen** (2026-12-04; `FrontEnd::show_roms`, screen ROMS,
  `ui::RomsView` filled by `main.cpp` each frame; `roms::Job`, the import on
  a thread): with no game made (`roms::made`: `romset.json`), `cab603` now sets
  up the window, GPU and front end **before** the board, runs a small loop of
  its own showing ROMS (no way back: Quit), looks in `roms/` at once and
  takes zips from **Choose zips…** (`SDL_ShowOpenFileDialog`, many, its
  answer on another thread under a mutex) or dropped on the window
  (`SDL_EVENT_DROP_FILE`); every set complete in all the paths given and not
  yet made is written (progress on the screen); the first game made starts
  the board as before (controllers found meanwhile are handed on as their
  ADDED events). Per game: Ready / Found / "N chips missing" (only when chips
  of its own were found: PE and BotE share 6) / Not found. The main menu's
  **ROMs** row opens the same screen (looked in again on opening; zips
  dropped on the main menu open it); new games join the Game row.
  **Checked** (a scratch folder with only `roms/dayto2pe.zip`): the screen,
  the import (31% at 0.8 s), the title; then with scud zips added, main
  menu > ROMs found and made Scud (Ready), Back to the ROMs row; an
  ordinary start (`--frames 3600`) unchanged. Dropping (2026-12-04):
  `M3_ROMS_DROP="T:PATH|PATH"` (tests) hands files to the screen as a drop
  does; from an empty folder `dayto2pe.zip` dropped at 2 s was imported
  (`crom.bin` byte-equal with ours) and the game started. Not checked: the
  file dialog (a person), a drop by hand, pads on that screen.
- **The package can be shared** (2026-12-04, `tools/build_ubuntu24.sh`):
  by default `cab603`, `cab603.sh`, `PLAY.txt`, the font licence and an empty
  `roms/` (3.0 MB tar.gz); no `data/`, `cache/` or EEPROM (the launcher no
  longer copies one: `single_if_new`). The script fails if the tar lists
  `data/`, `cache/` or a `.bin`, or if any 64-byte piece of a made set's
  `crom.bin` (every 64 KB, pieces of more than 8 different bytes) is found
  inside `cab603` (the check finds a piece put in on purpose). `--with-data`
  makes the old package (this machine's data and recompiler cache: never
  shared). **Checked**: the package unpacked into an empty folder with only
  `roms/dayto2pe.zip`: the ROMs screen, PE made, the title; started again
  with `--frames 3600` and the race presses: the rolling start (a new
  EEPROM made SINGLE).
- **The menu at scale 0 after the ROMs screen** (fixed 2026-12-04, seen by
  the maintainer on the 780M PC and in our shots): `Canvas::set_logo` sets the
  canvas scale to 0 (a new atlas wanted) until the next `layout()`; with
  the board now loaded after the window, `load_logo` came after the last
  `layout()`. An ordinary start was saved by a resize event re-laying it
  out; after the first start's ROMs screen nothing did, and every position
  (scaled by `s`) collapsed to the top left: the title's name over PRESS ANY
  BUTTON, the menu off the top left. `layout()` now follows `load_logo`.
  Checked: the first start's title and main menu drawn right.
- **780M PC test of the shareable package** (the maintainer, 2026-12-04): zips in
  `roms/` found, every game made; Scud courses in Daytona 2 raced. Their
  report (next tasks, PROGRESS Hand-over): Daytona's select after ours
  does not take the gas (it waits for its timer; the maintainer wants it
  skipped); AI cars flash in and out; no pit lane (the graft's dummy pit
  zone); polygons flicker in the track sometimes.
- **The sharing audit** (2026-12-04, `core/tools/dev/check_sharing.py`,
  `docs/SHARING.md`): pieces of every made game file (32 bytes every 4 KB,
  73,593 from 24 files of dayto2pe, daytona2, scudplus; fills and counting
  runs skipped) looked for at every offset of the 120 tracked files and
  `build/cab603`, `build/cab603_headless`: none (14 s). Without the counting-run
  filter one piece of Scud's program (0x383000, 16-bit 0x0169, 0x016A, ...)
  matched the four Outfit fonts and `cab603`, which hold the same run.
  Runs of 16+ bytes written as hex in text: the 315-5881 trees (MAME's)
  and CMakeLists' tags and hash, none in the game files.
  `tools/romsets.json` (MAME's ROM list: CRCs, keys) now credited in
  THIRD_PARTY.md.

### Making a release (2026-12-14; `.github/workflows/release.yml`)

- A release is a pushed `v*` tag: CI builds Linux, Windows and the Android
  APK, checks them for game data and publishes the three as a GitHub release
  named for the tag. The version shown in the menus and checked by linked
  play is the tag without its `v` (`core/tools/version.cmake`).
- **Release notes, always** (the maintainer, 2026-12-20): every release
  says in words what is new, not only GitHub's list of changes.
  `release-notes/vX.Y.Z.md` (committed before the tag): a short summary
  for players first, then `## New`, `## Fixed`, `## Changed` (and
  `## Known issues` when there are any), the lists left out when empty;
  plain words a player understands, no addresses or commit names. CI's
  first job (`notes`) stops a tag without the file (or without a `##`
  list) before anything is built; the release's text is the file, with
  GitHub's generated list of changes after it (`gh release create
  --notes-file ... --generate-notes`). Start the file with the first
  change after a release and add to it as work lands.
- The commands, from a clean `main` with the docs and the release notes committed:
  `git tag -a vX.Y.Z -m "vX.Y.Z: what is new"`, then
  `git push origin main` and `git push origin vX.Y.Z` (only `main` and the
  tag; never `--all`, never `private/*`). Follow it with
  `gh run list --workflow release.yml -L 1` / `gh run watch <id>`; the
  release: `gh release view vX.Y.Z`.
- Actions > Release > Run workflow (no tag) builds only: the packages stay
  as the run's artifacts, version 0.1 / from `git describe`.

### The common ROM folders (2026-12-13; `roms::common_folders`)

- **What**: after `roms/` and the zips chosen or dropped, the import also
  looks in the folders other programs keep arcade zips in, last, so the
  player need not copy them into ours (the maintainer's wish: EmuDeck's
  `~/Emulation/roms/model3` on Bazzite). There only zips **named** as a known
  set or its parent are opened (`dayto2pe`, `daytona2`, `scudplus`, `scud`,
  any case): a whole MAME collection (tens of thousands of zips) is not read.
  Chips found earlier win, so `roms/` comes first. The ROMs screen lists the
  folders found under "Also looked in" (home shown as `~`). Not on Android
  (the app sees only its own folder). `cab603_headless --import ROOT` with no
  paths does the same (prints `also (by name): ...`); a missing `roms/` is
  passed over (it said "not a zip: roms" until 2026-12-17). **Run again**
  (2026-12-17, the guide's 13a): a scratch HOME with `Emulation/roms/model3/dayto2pe.zip`
  and `mame/renamed.zip` (Battle on the Edge): PE made, the renamed zip
  not opened (BotE 6/47, the shared chips); the import byte-equal with
  romtool.py again (27 files, 6.3 s); a run killed at ~2 s left only
  `dayto2pe.part/` and the next run made the set.
- **Where** (those that exist): Linux: `~/Emulation/roms/` (EmuDeck) and
  `~/retrodeck/roms/` (RetroDECK), their subfolders named `model3`,
  `supermodel`, `mame` or `arcade` in any case, Model 3's first; the same
  under `/run/media/*/` and `/run/media/*/*/` and `/media/...` (an SD card or
  drive: the Deck's card is `/run/media/mmcblk0p1`); `~/.mame/roms`,
  `~/mame/roms`, MAME's Flatpak `~/.var/app/org.mamedev.MAME/.mame/roms`.
  Windows: `%USERPROFILE%\Emulation\roms\...`, `%USERPROFILE%\mame\roms`,
  and on every fixed or removable drive `X:\Emulation\roms\...` (EmuDeck
  for Windows), `X:\RetroBat\roms\...`, `X:\MAME\roms`
  (`SetErrorMode` so an empty card reader asks nothing). The folder names
  are what these programs are known to use; the Windows ones are a guess
  not checked on a real EmuDeck or RetroBat install.
- **Checked** (2026-12-13): a scratch HOME with `Emulation/roms/Model3/dayto2pe.zip`
  and `Emulation/roms/mame/{scud,scudplus,renamed,junk}.zip`: dayto2pe and
  scudplus made, the renamed and junk zips not opened; under Wine a
  `C:\Emulation\roms\Model3\dayto2pe.zip` was found and made; the ROMs
  screen's rows seen in the window.

### The menu's own picture (2026-12-13; `src/ui/backdrop.*`, `Canvas::set_backdrop`) (removed 2026-12-15)

> **Removed (2026-12-15, the maintainer's choice)**: the menus' arcade look draws the
> title picture behind them; `backdrop.*`, the Settings rows, the file dialog,
> the drop and `menu_picture` are gone (an old settings.ini's key is ignored).
> What follows is how it was.

- **What**: a PNG or JPEG of the player's behind the menus in place of the
  animated background. The folder `background/` (next to `roms/`; made at
  start; on Android in the app's own folder) holds them; Settings > Display
  > **Menu picture** cycles Animated and each picture there; **Choose a
  picture…** opens the system's file dialog (Android: its document picker,
  the usual way there, since the app's folder is hard to reach on Android
  11+) and copies the picked file in (`backdrop_copy_in` in main.cpp,
  through SDL so `content://` works); a picture dropped on the window does
  the same. Setting `menu_picture` in settings.ini: empty = the first
  picture in the folder (so one put there is used without a visit to the
  settings), `none` = animated, else a file name (gone: the first).
- **How it is drawn**: stb_image now also reads JPEG (`STBI_ONLY_JPEG`;
  UTF-8 paths on Windows). `set_backdrop` halves a big photo (box filter)
  until under ~4.7 MP and makes it opaque; `layout` crops it to the window's
  shape (centred, it fills the window), resamples it to the window's size
  (at most the atlas's 2048 wide, or the rows the atlas has left) and packs
  it last in the UI atlas. `Canvas::background` then draws it with a 25 %
  dark veil instead of the shader's background (no background pass); the
  menus' own left shade stays. The folder is read again every 2 s in the
  menus (size and time: a picture replaced under the same name is read again).
- **Checked** (2026-12-13): a 3000x2000 JPEG: title and main menu over it,
  cropped top and bottom at 16:9; Menu picture cycled to Animated (saved as
  `none`); the copy-in of a path and Android's `content://` names
  (`primary%3APictures%2Fmy%20car.JPG` -> `my car.JPG`). Linux, the Windows
  cross-build and the Android app build; not run on Windows or the phone.

### The project's name: Cab603 (2026-12-10)

The project had a working name built on the game's while it was private. Before it is
made public it is **Cab603** (an arcade cabinet and the PowerPC 603 the
board runs on), so that no game's or company's name or trademark is the
project's own. The games are named only to say what the program runs and
whose they are ("Daytona USA 2: Power Edition", "Scud Race Plus", "© SEGA",
"not affiliated with or endorsed by SEGA": README's start and end, the
packages' PLAY.txt).

Renamed with it: the CMake project `Cab603`; the programs `build/cab603`
(was `d2`) and `build/cab603_headless` (was `d2_headless`); the UI library
`cab603_ui`; the packages `dist/Cab603/` with `cab603.sh`, `dist/Cab603.tar.gz`,
`dist/Cab603-win64/Cab603.exe` and `.zip`; the window title (`Cab603 · Daytona
USA 2`), the menu's credit lines and the `settings.ini` header. Kept: the
MAME set names (`dayto2pe`, `daytona2`, `scudplus`), file names that say
what code works with (`d2_patches.h`, `d2_eeprom.h`, `scud_graft.*`,
`sega5881.*`). The saves
(`save/`) and settings keep their places and formats: nothing for a player
to move.

The repository was made ready to publish on the same day: `main` restarted
as one commit holding the files as they were, other developers are not
named (the clean-room rule is written in general terms), and the
maintainer's working notes (the day-to-day hand-over log, finished plans,
test lists, local paths) moved out of git into `local/` and
`CLAUDE.local.md`. PROGRESS.md keeps the features, the stages, the open
items and the decisions.

### One preparing step (2026-12-08; `core/src/core/ui/prepare.*`)

- **What**: what the window makes from the ROMs after the import is made in
  one go on the **PREPARE** screen ("Preparing your games"), not at
  scattered moments. `ui::Preparer` holds the jobs, each on a thread of its own:
  - each made game's **logo** (`run_to_logo`; Daytona 2's still captured on
    the window's renderer: `take_logo` in `main.cpp`, then
    `logo_written`). `make_logo_later` is gone;
  - **the dome** when its pack is not of this version
    (`make_dome_pack`, then loaded). `main.cpp`'s own thread only loads a
    current pack;
  - **Scud's courses** (pictures and the five packs, the packs on
    `SceneryPacks`' makers) only when the Courses option is on.
  
  The dome and Scud's are Cab603's, registered with the Preparer since
  step 5b of the core split (`src/games/cab_prepare.*`; below in 18).
  `add()` gives a job for each thing missing, once per run.
- **When the screen shows**: after the first import (in the ROMs loop,
  before the board exists); at start-up when anything is missing (a pack
  version change, deleted files: the board held, `board_hold`, while it is
  shown); after the main menu's ROMs page makes new games; after the
  Courses pop-up's OK. It leaves by itself when all have ended, or on
  **Continue in the background** / Back. The main menu then shows "Preparing
  in the background: N of M made". The on-demand paths stay as fallbacks
  (the name in type, PE's BEGINNER scenery, the course select's wait).
- **The Courses pop-up** (`FrontEnd::update_ask` / `draw_ask`): turning
  Courses to Scud Race while `Preparer::missing(cab::SCUD_COURSES)` (pictures or any
  pack not current) asks first, with the minutes (75 s a pack, by rounds of
  makers) and ~150 MB. OK sets the option, `Ask::ScudAccept` (a `Request::Game`; was `Request::ScudAccept`), then
  PREPARE; Cancel leaves the option off. Already on from before: made at
  start-up, no pop-up.
- **Packs made side by side**: `SceneryPacks::makers()` threads (hardware
  threads / 4, 1-3; `M3_PACK_MAKERS=N` for tests). The wanted pack is
  still taken first; a pack being made is skipped by the others.
- **The recompiler's cache** is written through a temporary file of its
  own (`blocks.bin.tmpN`). Boards of one game (the window's, logo and pack
  makers) end side by side and had shared one `.tmp` name.
- **Checked** (window, 960x540, unthrottled, scratch folders):
  - a first start with dayto2pe and daytona2 zips: import, PREPARE (logo
    and dome), on by itself to the title with the logo (~45 s with the
    board held);
  - logo and dome deleted: PREPARE at start-up, Continue at 5 s, the
    menu's "0 of 2 made", the logo appearing at ~70 s;
  - Courses: the pop-up, Cancel (still Daytona USA 2), OK: PREPARE with
    the five packs; course 0's pack **byte-identical** to the one made
    before;
  - the repo's own `cache/daytona2/dome.bin` was of an older version and
    was remade, as it should be.

### The Windows build (stage 12, begun 2026-12-04)

Cross-compiled on Linux with MinGW-w64, tried under Wine (plan: PROGRESS
stage 12). What differs between the systems lives in `core/src/core/platform/`:
- `sock.h`: the link's sockets (`src/net/link.cpp`) through `plat::sock_*`:
  POSIX on Linux, Winsock on Windows (`WSAStartup` once on the first socket,
  `closesocket`, `ioctlsocket` for non-blocking connects, `WSAPoll`,
  `WSAGetLastError` with `FormatMessage` text, char-pointer buffers). A
  socket stays an `int` (Winsock's values fit; `INVALID_SOCKET` -> -1).
  On Windows `SO_REUSEADDR` would let a second program take a TCP port in
  use, so the host's listening port does without it there (the UDP beacon
  keeps it: a host and a joiner on one PC).
- `fs.h`: `plat::make_dir` (`mkdir(p, 0755)` / `_mkdir`). MinGW has
  `dirent.h`, `stat`, `rmdir`, `usleep`, `getpid`, so the rest builds as
  is. Non-ASCII paths: the programs' manifest sets the UTF-8 code page.
- The JIT threads' lower priority: `SetThreadPriority(BELOW_NORMAL)` on
  Windows (`setpriority` on Linux).
Linux unchanged: a two-cabinet headless link (`--link host` / `auto`) to
the rolling start, /02 on both, after the change.

The build (`core/tools/build_windows.sh [--package]`, toolchain file
`core/tools/windows/mingw64.cmake`, into `build-win/`):
- SDL3 fetched and built static (`D2_FETCH_SDL`); `-static` so the .exe
  needs no MinGW DLLs; `NOMINMAX`, `WIN32_LEAN_AND_MEAN`, `_USE_MATH_DEFINES`.
- Vulkan: nothing linked (since 2026-12-20): volk opens `vulkan-1.dll`
  (the loader every GPU driver installs) at start and loads every function
  (TECHNICAL 17 "Vulkan through loaded pointers"). No Vulkan SDK, no import
  library (until then one was made by `dlltool` from the headers).
- `m68kmake` (run while building) is made with this machine's C compiler
  when cross-compiling.
- MIR builds with its own `_WIN32` code (VirtualAlloc, the Win64 calling
  convention); no `m dl` there.
- `cab603.exe` is a GUI program (`WIN32_EXECUTABLE`, `SDL_main.h` gives
  WinMain); a manifest (`core/tools/windows/app.manifest`) sets the UTF-8 code
  page (non-ASCII folder names through the narrow file calls),
  per-monitor DPI and Windows 10+.
- `--package`: `dist/Cab603-win64/` (`Cab603.exe` stripped, roms/,
  `PLAY.txt` from `tools/package/PLAY-windows.txt`, the font licence) and a
  .zip; refuses `.bin` / data / cache, and pieces of any made program ROM
  inside the exe.
Checks (`core/tools/dev/win_check.sh`, needs Wine): the import from roms/
byte-equal with Linux's `data/`; a BEGINNER race to 3600, interpreted
(`M3_NO_JIT=1`) and recompiled (`M3_JIT_WAIT=1 M3_NO_JIT_CACHE=1`), its
shots every 600 frames and EEPROM byte-equal with the Linux build's (the
board repeats frame for frame, so any difference is the port); the window
under Wine (a menu and a race picture).

**First build and checks (2026-12-04, mingw-w64-gcc, Wine on Arch):**
- Compile fixes: `localtime_r` -> `localtime_s` (the RTC, `devices.h`);
  `setenv` / `unsetenv` -> `plat::set_env` / `unset_env`
  (`core/src/core/platform/env.h`, `_putenv_s`; headless `--variants`).
- **The JIT cache was never saved on Windows**: `rename()` there fails
  when the target exists, leaving `blocks.bin.tmp`. Now
  `plat::replace_file` (`core/src/core/platform/fs.cpp`: `MoveFileExA(...,
  MOVEFILE_REPLACE_EXISTING)`; POSIX `rename`) for the cache, the dome /
  scenery packs (`dome.cpp`) and the import's moves. `windows.h` is kept
  in that .cpp: its `near` / `far` macros break other files. Seen: the
  cache's time changes after a Wine run.
- **`getenv` per polygon** (`M3_SKIP_TEX` in the scene walk; per instance
  in the smoothing; per scan line in the tile layers): Wine's C runtime
  is slow at it; the 3D scene under Wine took 90 s of 3600 frames (Linux
  13.5 s). Read once now: Wine 90 -> 6.5 s, Linux 13.5 -> 9.5 s (the
  window, 3600 frames, 960x540 unthrottled; GPU pictures byte-equal before
  and after).
- `win_check.sh`: import (24 files, three sets), the interpreted race and
  the recompiled race (shots and EEPROM): **all byte-equal with Linux**.
  The `--gpu` race (6 shots, 3D drawn): byte-equal too. A picture's GPU
  cost is alike (17.5 vs 18.5 ms at 1080p from a snapshot); the board alike
  (interpreter 30 vs 31 s).
- The window under Wine: Vulkan on the HD 620, the menu and a race
  picture right, 207% of arcade speed unthrottled. Only ~1 picture a
  second is shown there, but the Linux build through X11
  (`SDL_VIDEO_DRIVER=x11`) does the same: XWayland's presenting on this
  GNOME, not the port.
- Wine: a new prefix's `wineboot` waits for ever on the Mono / Gecko
  install prompt; `win_check.sh` sets `WINEDLLOVERRIDES="mscoree,mshtml="`.
- **Linked play, Linux with Windows** (headless, one laptop): a Linux host
  and a Wine joiner (`--link auto`: Winsock heard the beacon), then a
  Wine host and a Linux joiner (`--link 127.0.0.1`: Winsock's listening
  socket), the race presses to 4300: one BEGINNER race, POSITION /02 on
  both, 105-109% of real time; frame 4200's pictures **byte-equal between
  the two runs** (which system hosts does not matter). Two windows (the
  lobby screens) not tried across the systems: they use the same sockets.
- **The package** (`--package`, 2.9 MB zip): unpacked into an empty folder
  with only `roms/dayto2pe.zip`, `wine Cab603.exe`: the ROMs found and
  made (`crom.bin` byte-equal), the title at 20 s; `data/`, `cache/`,
  `save/` made beside the exe (so PLAY.txt says: not Program Files; and
  SmartScreen's warning, the exe being unsigned). `check_sharing.py` now
  also looks inside `build-win/*.exe` when built: nothing found.
- `cab603.exe` is a GUI program: started from a command prompt it attaches to
  it (`plat::attach_parent_console`, `core/src/core/platform/console.*`) so `--help`
  and the logs show; under Wine output goes to a pipe anyway (not tried
  on real Windows).

### MEDIUM's flames jump coming to the line (2026-12-07; the maintainer's bug 10)

- **Seen** (headless `--scud-course 1 --drive 3000`, gas held, a picture
  a frame 6500-6620, lap 1 to 2): at frame 6538 -> 6539 the flame on top of
  the near brazier pillar on the right went out and a large flame came on
  lower down beside the totem, both in one frame.
- **Why** (`M3_PRINT_DOME`, now with the playhead's distance; new debug
  `M3_PRINT_SAMPLES=LO-HI[:STEP]`: each sample's camera and its objects,
  moving / still): the same frame the playhead (moving things are drawn
  from its one sample) jumped 3973 -> 3991, and the moving objects drawn
  went 66 -> 155. Samples ~3940-3980 are the pack run's second pass
  leaving the racing line for the pit lane (camera x -56 -> -37 across
  z 316 -> 283), and from sample 3982 Scud has its pit state: 155 moving
  objects instead of 66, other flames lit. Our car on the racing line (x
  -69) was ~36 units from the playhead's camera: its sync (PLAY_SYNC,
  "flames come on late" above) searches only 60 back / 300 ahead in the
  same lap of the recording, found nothing near and took the lane's best;
  the playhead only gives up beyond PLAY_NEAR (120).
- **Fix** (`DomePack::choose`): when that window's best is still over
  PLAY_FAR (12 units), the nearest sample of the whole recording (with
  PLAY_ROOM after it) is taken if within PLAY_FAR; if none is (we are off
  every recorded line), the lap's own goes on as before (hopping to the
  global nearest each frame would switch moving things between laps).
- **Checked** (headless, playhead distances over the race, old against
  new): MEDIUM 3000-6620: across the line the playhead is on samples
  9094-9118 (the extra lap on the racing line, ~5 units), the low flame's
  pop gone; the frames >12 units away are where no sample at all is near
  (84, two wide corners). EXPERT 3000-9000: >12 units away 385 -> 139
  frames, mean on changed frames 8.6 -> 5.0. BotE's dome (PE BEGINNER
  3000-6600): >12 away 131 -> 0; on changed frames it keeps to another lap
  of the recording (mean 5.5 against 4.5, under PLAY_SYNC). Not checked:
  the window, the 780M PC. No pack change (the playhead is chosen on load).

### Flames sliding in the smoothing (2026-12-08; bug 10 again)

- **Seen** (the maintainer, 780M PC, MEDIUM): coming back to the line, as the start
  area inside the tunnel first comes into view, flames on the right still
  move from one place to another; like BEGINNER DAY's bridge lamps.
- **Cause: the window's smoothing** (`scene_between`), not the playhead
  (headless pictures without smoothing are steady). The temple's flames
  are a flipbook of small translucent models (6 vertices each) and each
  brazier shows the flipbook one step on from the next, so in the next
  frame the same model (one key) is drawn at a brazier 32-60 units away.
  Pairs are matched by key and nearest place with no limit: the picture
  between two frames drew each flame half way between two braziers.
  Measured with a new debug print (`M3_PRINT_SMOOTH_FAR=1`: each pair's
  move in the world, i.e. beyond the viewport's camera motion), MEDIUM
  6380-6560 with `M3_SMOOTH_T=0.5`: flames 32 / 48 / 60.8; the player's
  tyre smoke and cars under 9; one far flipbook (x -508, z 485) 16-24.
- **Fix** (`scene_between`): a matched pair that moved more than 12
  world units in a frame (`M3_SMOOTH_SLIDE`, debug) is two things: left
  unmatched, so it is placed by the camera's motion and shows as in the
  game's frames. Checked: in-between pictures 6444-6451 before / after,
  the floating flames gone, every flame on its brazier. Also: the
  per-frame `getenv("M3_PRINT_SMOOTH")` reads made once.

## 17. Android (on `main` since 2026-12-13; plan: `docs/ANDROID.md`)

### Setup: the tools on the development machine (phase 0)

- The Android SDK (command-line tools, `platform-tools` for `adb`) in the
  usual SDK folder (`$ANDROID_HOME`, by default `~/Android/Sdk`).
- The NDK, r27 or later. Installed with the SDK's own manager, run under a
  JDK 17 (`JAVA_HOME` pointing at it; newer JDKs are not supported by the
  SDK tools):
  `sdkmanager --install "ndk;30.0.16248370" "platforms;android-32"`
  (r30, the current stable one on 2026-12-11; `android-32` is Android 12L,
  the test phone's). Older NDKs side by side are ignored: the build script
  names the version.
- The NDK's compiler for the phone is
  `<ndk>/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android31-clang++`
  (target ARM64, API level 31): checked to make an `aarch64` PIE executable.
- JDK 17 is needed again in phase 3 (Gradle, the app).
- `glslc` as for the PC build.

### Setup: the phone

- Settings > About phone > tap Build number 7 times; Developer options >
  USB debugging on; plug in over USB and accept the computer's key
  ("Always allow").
- Check: `adb devices` lists it; `adb shell getprop ro.build.version.sdk`
  answers (31 or 32 for Android 12 / 12L).
- Charging over the laptop's USB is enough; the wall fast charger during
  speed runs heats the phone and makes it slow down sooner.
- The test phone (Pixel 3, CalyxOS) answered API **34** (Android 14), ABI
  `arm64-v8a`, 3.6 GB of memory (2026-12-11).

### Phase 1: the build for the phone (`core/tools/build_android.sh`)

- `core/tools/build_android.sh` configures CMake with the NDK's toolchain file
  (`arm64-v8a`) into `build-android/` and builds only `cab603_headless`.
  The CMake option `D2_HEADLESS_ONLY=ON` skips SDL and the window program.
- The minimum API level is **31** (Android 12). At phase 1 it was 33,
  because the renderer called Vulkan 1.3's `vkCmdBeginRendering` /
  `vkCmdEndRendering` directly and the NDK's `libvulkan.so` stub has those
  names only from API 33; since phase 2 they are looked up with
  `vkGetDeviceProcAddr` (only on a 1.3 GPU), so 31 links.
- Bionic built everything else as it is: `mallinfo2` (memory lines) was
  already only for glibc, so on Android the heap figures print -1.
- To run it: `adb push build-android/cab603_headless data/dayto2pe
  /data/local/tmp/cab603/` (the import's output from this machine: it never
  leaves the PC and the phone), a SINGLE EEPROM beside it, then from
  `adb shell` in that folder as on the PC (`data/…`, `cache/…` relative).
  Results pulled back with `adb pull` and compared with `cmp` on the PC.

### Phase 1: the board is exact on ARM64 (2026-12-11)

All on the Pixel 3, against the same runs on the laptop:
1. Interpreter (`M3_NO_JIT=1`), 3000 frames, the check-exact skill's presses:
   PC file and RAM dump **equal to the laptop's** byte for byte. So none of
   float rounding, shifts or `char` signedness differs (`-ffp-contract=off`
   holds on clang for ARM64 too). Phone 41.6 s, laptop 26.6 s.
2. Recompiler block by block (`M3_JIT_CHECK=1 M3_NO_JIT_CACHE=1`, 600 frames):
   8565 blocks checked, **0 failed**. MIR's ARM64 code generator needs no change.
3. Recompiler whole runs (`jit_exact.sh`'s presses, 3000 frames; and across a
   power on, `M3_REBOOT_AT=1500`, 3200 frames): PC file and RAM **equal** to
   the interpreter's.
- On the phone c2mir prints `warning -- number N is out of range` for plain
  constants (`0`, `4u`, …) while compiling blocks; never on the PC. Harmless:
  c2mir reads `errno` after `strtoull`, but allocating the number's node in
  between can leave `errno` set under Bionic; the value is already parsed and
  used (the checks above pass). Noise on stderr only.
- After a power on (`M3_REBOOT_AT`) the summary printed "0.0% translated" and
  "poll loops skipped 147.7%" in 2026-12-11's runs (the same on the PC: the
  counters' bookkeeping across the power on). No longer: on 2026-12-17 the
  phone's 3200-frame run across a power on printed 99.5% and 81.4%.
- Run again on 2026-12-17 for the guide (14a), the same three checks on the
  Pixel 3 (API 34): interpreter 3000 frames equal to the laptop's (phone
  39.8 s, laptop 23.5 s); 8644 blocks checked, 0 failed; whole runs of 3000
  and 3200 (power on at 1500) equal. c2mir's "out of range" warning still
  shows (15 and 38 lines).

### Phase 1: speed on the Pixel 3 (2026-12-11)

A BEGINNER race (`--press 1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-…:gas`),
10800 frames, the recompiler, warm block cache, read from the `--mem-every`
lines (which now carry `t`, seconds since the start); 600 frames are ~10.4 s
of game time:
- Without sound: ~8.4 s per 600 race frames, **~124% of real time**
  (the laptop: ~268%).
- With the sound board emulated (it runs on the game thread, in the window
  too): ~22 s per 1200 frames, **~95%**. Pinned to the four fast cores
  (`taskset f0`): the same, so Android's scheduler already keeps the game on
  them.
- The ahead compile of the warm cache (~15.9k blocks; `M3_JIT_WAIT=1`): ~35 s
  with the 3 worker threads (the laptop, 1 worker: ~77 s). A cold start
  compiles as it goes (4808 blocks took 83 s of compile time in 600 frames).
- Memory: ~450-460 MB resident in a race (up to ~940 MB briefly while the
  cache compiles); the phone has 3.6 GB.
- Not measured: a long hot run for throttling (phone temperatures are not
  readable from `adb shell` without root; `dumpsys thermalservice` did not
  update). For phase 5.
- Run again on 2026-12-17 (guide 14a; 6600 frames, warm cache): with sound
  5.9 s per 600 race frames cold (~176%), 7.7 s warm after other runs
  (~135%); without sound 5.6-5.7 s (~182%). The sound has its own thread
  since (Phase 5 / Full speed, stage 1), so it costs the game thread
  little; the phone's warmth decides the rest. 220-270 MB resident.

### Phase 1: the Pixel 3's Vulkan is 1.1

`pm list features` gives `vulkan.version=4198400` (1.1); `cmd gpu vkjson`:
Adreno 630, device API 1.1.128, no `VK_KHR_dynamic_rendering`, no
`VK_KHR_synchronization2` (`VK_KHR_create_renderpass2` is there). Our renderer
required 1.3 at phase 1 (`vk_renderer.cpp` skipped older devices). The
maintainer chose a Vulkan 1.1 path (below).

### Phase 2: the Vulkan 1.1 path (2026-12-11; `core/src/core/video/vk_passes.cpp`)

- A GPU below 1.3 is taken (1.1 at least); among GPUs of one kind a 1.3 one
  is preferred. Below 1.3 (or with `M3_VK11=1`, for testing on the PC) the
  renderer draws with **render passes and framebuffers** in place of
  dynamic rendering; the start line says `(Vulkan 1.1: render passes)`.
- How: the drawing code still fills `VkRenderingInfo` /
  `VkPipelineRenderingCreateInfo` and calls `begin_rendering` /
  `end_rendering` / `pipeline_target`. On the 1.1 path those make (and keep)
  a render pass for the attachments' formats, sample count, load / store
  ops and layouts, and a framebuffer for the views (dropped in
  `destroy_targets`). Pipelines get a render pass of the same formats and
  samples (compatible: load ops and layouts do not count); a multisampled
  one has resolve targets, as every multisampled pass of ours does.
- Each attachment keeps one layout from start to end of a render pass (its
  initial = final layout): the barriers round the passes do the
  transitions, as with dynamic rendering, and also order the passes'
  loads and stores (no subpass dependencies needed).
- The depth layout is now `DEPTH_STENCIL_ATTACHMENT_OPTIMAL` on both paths
  (`DEPTH_ATTACHMENT_OPTIMAL` is Vulkan 1.2); the 1.3 features
  (dynamic rendering, synchronization2) are asked for only on the 1.3
  path. Synchronization2 was never used (classic barriers throughout).
- Shaders are built for `vulkan1.1` (SPIR-V 1.3) for both paths; nothing in
  them needed newer.
- Checked: on the laptop (HD 620) a BEGINNER race at 992x768 with 4x MSAA
  and bloom, frames 600-4200 every 600: the 1.1 path's pictures are
  **identical** to the 1.3 path's (0 pixels differ); with MSAA off and with
  bloom off it runs without errors; the window's menu (its background's
  own pass) draws the same (only the animation's moment differs). No
  Vulkan validation layer is installed on this machine: not run under it.
- On the Pixel 3 (Adreno 630): the same race's pictures match the laptop's
  apart from GPU rounding: about 0.1-0.2% of the pixels differ, as thin
  lines along the HUD's texel edges (nearest sampling at exactly 2x lands
  on texel borders, rounded differently) and single pixels in the 3D.
- That race ended at pc `2b7c` on the phone and `2b78` on the laptop: with
  the whole cache compiled first (`M3_JIT_WAIT=1`) both end at `2b7c`. The
  last instruction's place within the idle loop depends on which blocks
  were ready yet (warm caches of 17.6k and 14.8k blocks); the pictures were
  the same.

### Phase 2: the Pixel 3's frame time (2026-12-11)

Measured with `M3_DRAW_REPEAT=N M3_DRAW_NO_READ=1` on a race frame
(`--from-3d`, BEGINNER at frame 4200, widescreen): N pictures drawn one after
another, read back once; the line also gives the CPU's part of `draw()`.
The phone's figures vary by 20-30% from run to run (its GPU clock); in ms:

| Size | 4x MSAA + bloom | MSAA off, bloom on | MSAA off, bloom off |
|---|---|---|---|
| 2160x1080 | 126-132 | 66-72 | 56-62 |
| 1920x1080 | 118 | 59 | 51 |
| 1280x720 | 64 | 34 | 29-36 |
| 960x540 | 45-52 | 25-29 | 21-32 |
| 248x192 | | | 13 |

- The CPU's part is ~3 ms at every size: the phone is **GPU-bound**, mostly
  on pixels, with a floor of ~10 ms at a tiny size (vertex work).
- At 1080p with MSAA and bloom off, the arcade's texture filter
  (`M3_TEX_FILTER=0`) saves ~25% (51 to 37 ms); the arcade's lighting
  (`M3_LIGHTING=0`) saves nothing measurable.
- Bloom with 4x MSAA costs far more than either alone (2160x1080: +60 ms),
  likely the tiler's on-chip memory: two multisampled colour targets and
  depth make many more bins (a guess, not measured).
- The laptop for comparison (HD 620, same frame): 1920x1080 full 26 ms,
  plain 17 ms; 960x540 full 10 ms, plain 7 ms.
- So on the Pixel 3 ~30 pictures a second at 720p plain at best; the game
  runs on its own thread at full speed, the pictures drop. Phase 3 needs a
  render scale and phone defaults (see `docs/ANDROID.md` phase 2).
- Again on 2026-12-17 (guide 14a, the same frame, `M3_DRAW_REPEAT=20`):
  2160x1080 124 / 71 / 62 ms, 1280x720 67 / 38 / 34, 960x540 48 / 28 / -
  (full / bloom only / plain), the GPU's figures as before; the CPU's part
  is now ~7-9 ms (was ~3 ms; not looked into: a guess is the renderer's
  work added since, as light and translucency layers). 1080p plain 56 ms,
  42 with `M3_TEX_FILTER=0`. Laptop: 1920x1080 28 / 17 ms, 960x540 11 / 7.
- **Two clock levels**: 960x540 plain took 59-60 ms every time (bloom on:
  28 ms), with `M3_LOG_GPU_TIME=1` the GPU's own time 45 ms against 19.5,
  and the CPU's part 12 against 7.5 ms. Not the renderer: the phone's clocks
  settle at one of two levels per run, by size at random (1024x576 plain
  fast, 864x486 with bloom slow). Check a figure against nearby sizes.

### The Vulkan validation layer's findings (2026-12-11)

Run with `VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation` (Arch package
`vulkan-validation-layers`) on the laptop: headless `--gpu` and the window,
a race on both the 1.3 path and the 1.1 path (`M3_VK11=1`).
- **Fixed, the window**: one "render finished" semaphore was signalled every
  frame while the swapchain could still hold it from the last present
  (`VUID-vkQueueSubmit-pSignalSemaphores-00067`). Now one per swapchain image
  (`sem_done[idx]`, made with the swapchain); `sem_acquire` stays single,
  as the frame's fence is waited before the next acquire.
- **Fixed, headless**: the device enabled `VK_KHR_swapchain` without the
  instance having `VK_KHR_surface` (`VUID-vkCreateDevice-...-01387`). Now only
  when the instance was made with a surface extension (`want_swapchain`).
- **Left**: `layer.frag` writes its glow output (location 1) also in passes
  with one colour attachment (`ShaderOutputNotConsumed`, a warning): the
  spec discards such writes; not worth a second shader.
- `M3_VK11=0` used to turn the 1.1 path on (only "set" was checked); now
  `0` means off.
After the fixes: no errors on either path, window or headless.

### Phase 3: the app (2026-12-11; `android/`, `core/tools/build_android.sh --app`)

- **The build**: our CMake builds `cab603` as `libmain.so` on Android
  (`add_library SHARED`, `OUTPUT_NAME main`; SDL 3.2.26 fetched and static
  inside, `c++_static`), in `build-android-app/`; the script strips it with
  the NDK's `llvm-strip` (41 MB -> 6 MB) into `build-android-app/jniLibs/`,
  then runs Gradle on `android/` with **SDL's own Gradle wrapper and Java
  files from the fetched SDL source** (`-Pcore603.sdlJava`, `-Pcore603.jniLibs`,
  `-Pcore603.buildDir`: nothing of SDL in git, always the same version as the
  library), and the game's part `-Pgame.dir=src/games/android` (since core
  split step 8 `android/` is the core's template, TECHNICAL 18 "step 8"). Gradle runs no native build. JDK 17 (`JAVA17_HOME`, default
  `/usr/lib/jvm/java-17-openjdk`); the first run downloads Gradle 8.12 and
  the Android Gradle plugin 8.7.3. compileSdk 33 (installed), minSdk 31.
  The manifest's `grammaticalGender` config change needs compileSdk 34: left out.
  The old debug APK is deleted first (Gradle updates it in place, keeping
  the old library's bytes as a hole: 41 MB instead of 6).
- **The app**: id `org.cab603.app`; `Cab603Activity` (Cab603's, in
  `src/games/android/java/`) extends the core's `org.core603.GameActivity`,
  which extends `SDLActivity`,
  loads only `main`, and takes the program's options from the launch
  (`adb shell am start -n org.cab603.app/.Cab603Activity --es args "'--frames
  3700 --press ...'"`: tests, as on the PC). Debug-signed (sideloaded).
- **Start-up** (`main.cpp`, `__ANDROID__`): `chdir` to
  `SDL_GetAndroidExternalStoragePath()` (`/sdcard/Android/data/org.cab603.app/files`,
  which `adb push` reaches), `roms/ data/ save/ cache/` made, stdout and
  stderr to `log.txt` there. `SDL_HINT_ORIENTATIONS` = landscape both ways:
  without it SDL asks for orientation 13 (any) for a resizable window,
  overriding the manifest. Android's back key is taken as Escape.
- **The window may not be there**: started with the phone locked, Android
  takes the surface away at once and `SDL_Vulkan_CreateSurface` crashed in
  the driver (a null `ANativeWindow`). The first surface now waits for SDL's
  window property `SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER`; SDL sets it again
  when the surface comes back but never clears it when it goes, so an event
  watch also keeps `in_background` (WILL_ENTER_BACKGROUND ..
  DID_ENTER_FOREGROUND).
  Started by `am start` with the phone locked, it still crashed in
  `Android_Vulkan_CreateSurface` (2026-12-12); fixed 2026-12-13 by making
  the surface from a window reference of our own ("Started with the phone
  locked" below).
- **Leaving the app**: `VK_ERROR_SURFACE_LOST_KHR` (from the surface's
  capabilities, acquire or present) marks the surface lost; `present()` then
  asks `VkRenderer::remake_surface` (SDL again) each picture until there is a
  window, and makes the swapchain anew. Checked: HOME, then back: the picture
  returns. (The note here said leaving opens the pause menu in a race: it
  did not, as SDL 3.2 never queues the app's life events; phase 5 below.)
- **The swapchain on a phone held sideways**: not pre-rotated (preTransform
  IDENTITY, the compositor turns it). The Pixel 3 gives the surface's size
  already sideways (2160x1080, transform 90): used as it is. Present then
  answers `VK_SUBOPTIMAL_KHR` every time; that is not taken as a reason to
  remake the swapchain when we chose not to pre-rotate (`sc_turned`).
- **Render scale**: `render_height` (settings.ini; the Display menu's
  "Resolution": Full, 1080, 720, 540): the picture drawn that many lines high
  and scaled up by the present's blit; the menus are laid out at that size
  too, pointer positions scaled (`ui_k`). Phone defaults (`Settings()` on
  Android): 720 lines, no MSAA, no bloom, the arcade's texture filter.
  Checked on the PC: a 1280x720 window with 540 draws 960x540.
- **On the Pixel 3** (debug APK, scripted race, `log.txt`): first run 82.6%
  of arcade speed (the code cache being made), second 88.2% (the board
  13-14 ms a frame in the menus, ~20 ms late in the race); the pictures
  ~20 a second at 720 lines (renderer 35-40 ms a picture). SDL: "Low latency
  audio enabled" (AAudio). The screen is kept on (`KEEP_SCREEN_ON`, SDL's
  default).
- **MIR's "number ... is out of range" warnings** in the app's log while
  translating: its C front end sets `errno = 0`, parses the number, and
  reads `errno` after work that allocates; on Android something in between
  sets it. Only a warning; the number is used as parsed (the board was exact
  on ARM64 in phase 1). Harmless; not silenced.

### The app's icon (2026-12-14; `tools/dev/make_icon.py`)

- Our own pixel art (the maintainer chose it from six drafts): a rev counter
  drawn on a 64 x 64 grid. It has a chrome rim lit from the top left, a dial
  from 0 to 9 that turns red from 7 (an amber then red band round the rim),
  the needle at 7.5 with a shadow, "RPM", and an amber gear display showing
  "2". The background is a carbon weave that darkens in four steps towards
  the corners. No logo, lettering or car from any game.
- `tools/dev/make_icon.py` draws it and writes the adaptive icon's two vector
  drawables, `src/games/android/res/drawable/ic_tacho.xml` (the foreground) and
  `ic_background.xml`, with one path per colour and one rectangle per run of
  pixels, so it stays sharp at every density. `--preview F.ppm` also writes
  the full 108 dp square. Edit the script and run it again; never edit the
  XML by hand.
- Placement: the viewport is 104 units (108 dp) and the dial sits at
  20..84, 63 px or 65.4 dp across. That keeps it inside the adaptive icon's
  66 dp safe circle, so no launcher's mask clips the rim. minSdk is 31, so
  the adaptive icon (`mipmap-anydpi-v26`) is the only one needed. The earlier
  chequered flag (`ic_flag.xml`) is gone.
- Checked: the XML parses, the APK builds and contains both drawables, and
  the preview looks right under a round mask. Seen on the Pixel 3's home
  screen (2026-12-17, v0.1.12 from the release): the round mask, the rim
  whole.

### Rebuilding the app and putting it on the phone (how-to)

For a test with a pad, from the laptop (branch `main`):
1. `git log -1 --oneline` (the build is of this commit; the app has been on `main` since 2026-12-13).
2. `core/tools/build_android.sh --app` (about a minute after the first time;
   needs the NDK and JDK 17 as above) -> `build-android-app/cab603.apk`.
3. The phone on USB with debugging on (`adb devices` lists it), then
   `adb install -r build-android-app/cab603.apk` (`-r` keeps the app's
   folder: the made games, saves, settings and the kept code stay).
4. Start "Cab603" from the phone's launcher. The first race after a new
   build is slower for a while: the kept code is made again when the
   recompiler changed (its key holds the build's version and MIR patches).
5. The pad: pair a Bluetooth pad in Android's settings (or plug a USB-C one)
   before starting the app. Menus: D-pad or left stick, A choose, B or Back
   return; Start held: pause menu; L3 + R3 held 1 s: a state dump, then
   `adb pull /sdcard/Android/data/org.cab603.app/files/save/dumps`.
   `adb pull /sdcard/Android/data/org.cab603.app/files/log.txt` for the log.
6. A new phone, or after uninstalling: the ROMs screen's "Choose zips…"
   picks the zips from the phone's files (phase 4), or
   `adb push dayto2pe.zip /sdcard/Android/data/org.cab603.app/files/roms/`.

### The APK in CI and its signing key (2026-12-13; `.github/workflows/release.yml`)

- **The job** (`android`, beside `linux` and `windows`; a `v*` tag publishes
  all three): Ubuntu 24.04, Temurin JDK 17 (`setup-java`; passed on as
  `JAVA17_HOME`), the NDK version read from `core/tools/build_android.sh`'s
  `NDK_VERSION`, platform 33 and build-tools 34.0.0 by the runner's
  `sdkmanager`, then `core/tools/build_android.sh --app [--release]` ->
  `Cab603-android-arm64.apk`. The APK is checked for files named like game
  data (CI has no game files for `check_sharing.py`).
- **Version**: on a tag, `versionName` = the tag without its `v`,
  `versionCode` = the workflow's run number (always rising), through
  `CAB603_VERSION_NAME` / `_CODE` -> `-Pcore603.versionName` / `versionCode`
  (`android/app/build.gradle`; 0.1 / 1 when not given).
- **Signing**: `--release` makes Gradle's release build (not debuggable,
  unsigned) and signs it with `apksigner` (the newest build-tools) from
  `CAB603_KEYSTORE` (a PKCS12 file; default
  `~/.config/cab603/cab603-release.p12`), `CAB603_KEYSTORE_PASS` (store and
  key the same; else read by apksigner from `cab603-release.pass` beside
  the default key, one line, chmod 600: on the maintainer's machine, so
  local release builds sign without the password on a command line),
  `CAB603_KEY_ALIAS` (default `cab603`). CI takes them from the
  repository secrets `ANDROID_KEYSTORE_BASE64` (the file, base64),
  `ANDROID_KEYSTORE_PASSWORD`, `ANDROID_KEY_ALIAS` (optional). Without the
  secrets CI makes a debug-signed APK and warns. Android installs an update
  only when it has the same key as the app installed: the key is made once and
  kept (losing it means players uninstall, losing their saves), and a
  release-signed APK does not install over the debug-signed one on the
  Pixel 3 (uninstall first, or keep testing with debug builds).
- Making the key, once (the maintainer's machine, kept outside the project):
  `keytool -genkeypair -keystore cab603-release.p12 -storetype PKCS12
  -alias cab603 -keyalg RSA -keysize 4096 -validity 10000 -dname CN=Cab603`,
  then `base64 -w0 cab603-release.p12` into the secret.
- **The NDK in CI** (2026-12-14): GitHub's runner sets `ANDROID_NDK_HOME`
  to its own NDK (27.3), whose `bits/page_size.h` defines a `PAGE_MASK`
  macro that breaks `Bus::PAGE_MASK` in `core/src/core/cpu/ppc.h`. The script now
  takes the pinned `NDK_VERSION` under the SDK whenever it is installed
  (the workflow installs it) and `ANDROID_NDK_HOME` only otherwise.
- A run started by hand (not a tag) keeps version 0.1 / 1, like a local
  build; only a tag sets the version from the tag and the run number.
- The script checks for the key (`--release`) and for JDK 17 before the
  native build (2026-12-19; before, a missing key was reported only after
  the whole library was built).
- Checked from a reader's side (2026-12-19, the guide's 15b): v0.1.12's
  APK from the release is signed CN=Cab603, `versionCode` 17 (the run
  number), `versionName` 0.1.12, not debuggable; a throwaway key with
  `CAB603_VERSION_NAME=0.0.1-try CAB603_VERSION_CODE=5` gave CN=Try,
  5 / 0.0.1-try (a minute with the native build made).
- Checked locally (2026-12-13): `--release` with a throwaway key gave a
  signed, non-debuggable APK with the version given (`aapt dump badging`,
  `apksigner verify`); the debug build unchanged (0.1 / 1, debuggable). A
  release-signed APK not run on the phone yet; the CI job not run yet (needs
  a push).
- Checked in CI (2026-12-14, run 49259684215, by hand on `main`): the three
  jobs pass; the APK is signed with the project's key (CN=Cab603, the same
  certificate as the maintainer's local `--release` build), not debuggable,
  0.1 / 1. The maintainer installed the local release build on the Pixel 3
  (the debug app uninstalled first).

### Phase 4: the zips and the menus (2026-12-11; `src/main.cpp` `ZipCopy`, `core/src/core/ui/frontend.cpp`)

- **Zips from the phone's files**: the ROMs screen's "Choose zips…" calls
  `SDL_ShowOpenFileDialog` as on the PC; SDL 3.2 makes it Android's
  `ACTION_OPEN_DOCUMENT` (the "zip" filter becomes the MIME type
  `application/zip`: other files are greyed; several may be picked) and
  answers with `content://` addresses (from Downloads:
  `content://com.android.providers.downloads.documents/document/raw%3A%2Fstorage%2Femulated%2F0%2FDownload%2Fdayto2pe.zip`).
  Our importer reads plain files only, but `SDL_IOFromFile` opens
  `content://`: `ZipCopy` (main.cpp) copies each on a thread of its own in
  1 MB blocks to `roms/picked-<name>.zip` (`.part` first, then
  `plat::replace_file`; the name from the address's last part, decoded, when
  it ends in `.zip`, else a number). The ROMs screen shows "Copying the zips
  from the phone… N MB" meanwhile; when done the import looks in `roms/`
  again (after the one running, if any: `roms_again`). Sets are known by
  their chips' CRCs, so the copy's name does not matter.
- **The copies removed** (Android only): when an import finishes and no
  game is left waiting for another zip (a set not made with some of its own
  chips found but not all: scudplus without scud.zip), every `roms/picked-*`
  is removed, this run's and earlier ones'. Zips the player put in `roms/`
  (adb, USB) are never removed.
- **Checked on the Pixel 3** (the app cleared with `pm clear`, the zip in
  the phone's Download folder, the app driven by `input keyevent` and `tap`):
  the ROMs screen, Enter on "Choose zips…", the picker (Downloads: only the
  zip selectable), the copy (89 MB, a few seconds), the import, the copy
  removed, PREPARE (the logo, ~45 s), the title, the main menu, Settings,
  Back, Play, coin (5) and start (1): the game's course select.
- **The picker's address need not name the file** (2026-12-17): picked
  from Downloads again, the address was
  `content://com.android.providers.downloads.documents/document/msf%3A1000000456`
  (a media store id, not the `raw:` path of 2026-12-11), so the copy was
  `roms/picked-1.zip`; the import knew the set by its CRCs as meant
  ("Nothing new in these zips", the copy removed). The picker opens on
  Downloads with only the zip selectable; one tap picks it and returns.
- The menus' key line still reads "ESC BACK" on the phone (Android's Back
  is Escape); a small open item.
- **Rows for the phone** (`#ifdef __ANDROID__` in `items()`): no
  Fullscreen; Quit "Close the app."; Play's help names the pad's Back and
  Start; Widescreen's and the Controls page's Back help without F9 / F11;
  "on this phone" for "on this computer"; the ROMs page names the app's
  folder (`Android/data/org.cab603.app/files/roms/`).
- **The pad in the menus**: the main loop already took the D-pad, the left
  stick, A / B, L1 / R1 and Android's Back (as Escape); the first start's own
  loop (the ROMs screen with no game made yet) now takes the left stick
  up / down too (a step each time it is pushed out, past 18000 of 32767).
  Touch reaches the menus as mouse clicks (SDL's default). Link play's
  address row opens Android's on-screen keyboard (`SDL_StartTextInput`); the
  races heard need no typing. Not checked with a real pad on the phone.
- **The state dump on a pad**: both sticks pressed in (L3 and R3) held 1 s
  (`DUMP_HOLD_S`), on every platform (9b3). Not Back + Start: Start held
  opens the pause menu. Neither stick button is bound by default. The note
  "State dump: <folder>" shows in the top right corner for 4 s once the
  dump's picture is taken (a phone has no window title; not in the picture).
  On the phone: `adb pull /sdcard/Android/data/org.cab603.app/files/save/dumps`.
  Checked on Linux with a uinput pad shaped like an Xbox 360 pad (L3 + R3
  held 2 s: one dump, every file written).

### Phase 5: the app away (2026-12-11; `src/main.cpp` `away_hold`, `came_back`)

- **What happened before**: when the app is left (HOME, screen off, a call), SDL
  blocks the main thread inside the event pump until it is back
  (`SDL_HINT_ANDROID_BLOCK_ON_PAUSE`, on by default) and pauses the audio device,
  but our game thread ran on: the attract at full speed behind the menu, a race
  on with nobody playing. The EEPROM was saved only at the end and at a game
  switch, while Android may end an app that is away without any quit event.
- **SDL 3.2 never queues the app's life events** (`SDL_SendAppEvent`:
  `TERMINATING`, `LOW_MEMORY`, `WILL/DID_ENTER_BACKGROUND/FOREGROUND` go only to
  event watches, "handled in this call stack"). A `case` for them in the
  event loop never runs: the old pause-on-leaving never worked.
- **Now**: the event watch sets `in_background` and `away_hold` on
  `WILL_ENTER_BACKGROUND`, clears `in_background` and sets `came_back` on
  `DID_ENTER_FOREGROUND`. The game thread holds while either of the first two is
  set, ahead of the pause menu's own hold (as PREPARE's `board_hold` does, the
  game clock kept from jumping), and on the first held frame saves the EEPROM (not in a
  linked session, whose EEPROM is the link's) and logs `app away: board held,
  EEPROM saved` (flushed: the log survives a kill). The main loop, at the top of
  each pass, takes `came_back`: in a race it opens the pause menu, clears the
  audio stream, then clears `away_hold` and logs `app back`. So the board
  stays held until the pause menu is up. A linked race (`link_phase 2`) is not
  held: the others are in lock-step with us. Nothing is queued for the sound
  while away. `settings.ini` needed nothing: it is saved on every change.
- **PREPARE's jobs** (the logos, the dome, Scud packs) go on while the app is
  away (~200% CPU): they are made once, and stopping them would only make the
  player wait longer. Android may end the app; they start again next time.
- **Checked on the Pixel 3**: HOME in the attract, in the menus and in a race;
  away, the app at 0.0% CPU (`top`); back, the board goes on (the state dump's
  board frame moving), in a race with the pause menu up. Screen off
  (POWER): 0.0%. HOME, then `am kill`: the EEPROM file written at the HOME
  second, the app starts again normally.
- **Checked again (2026-12-17, v0.1.12 from the release, for the guide's
  14b)**: HOME in a race; `app away: board held, EEPROM saved (frame 4867)`,
  the EEPROM file's time the HOME second; back by `am start` (the task
  brought to the front): `app back`, the pause menu up. But `top` read
  **221%** five seconds after HOME: `top -H` put it on the recompiler's
  three `jit` threads (nice 10), finishing the blocks queued at the start
  (v0.1.12's first start: its kept code "not for this build" and being
  made again). 25 s later 0.0%. So the board holds at once; translation
  already queued runs out, as PREPARE's jobs do. The multicast lock:
  "Multicast Locks held:" empty while away, `cab603-link` back in front.

### Phase 5: Wi-Fi link play (`android/`)

- The manifest had no `INTERNET` permission: linked play could not open a
  socket on the phone. Now `INTERNET`, `ACCESS_NETWORK_STATE`,
  `ACCESS_WIFI_STATE` and `CHANGE_WIFI_MULTICAST_STATE`.
- The host's beacon is a UDP broadcast (`link.cpp`); Android's Wi-Fi may drop
  broadcast and multicast unless some app holds a `MulticastLock`.
  `Cab603Activity` takes one (not counted) in `onResume` and lets it go in
  `onPause` (`dumpsys wifi`: "Multicast Locks held: cab603-link").
- **The test phone's ROM blocks new apps' network**: the Pixel 3 runs a
  privacy ROM (SDK 34) with a per-app firewall ("Datura Firewall", its own
  Firewall app). New apps get no network: `dumpsys netpolicy` showed
  `Restricted networking mode: true` and our uid with `policy=262144
  (REJECT_ALL)`, so every socket failed (the join: "Connection timed out"),
  while `adb shell nc` reached the laptop. The maintainer agreed
  (2026-12-11) to turn it on for the app: App info > Mobile data usage >
  Datura Firewall > Cab603 on (now "Default settings", like their other
  apps). A player on such a ROM must do the same: a line for the README's
  Android notes when the app is published.
- **Checked** (2026-12-11): the laptop hosting (`cab603_headless --link host`
  on 192.168.1.42); the phone's Link play page lists "192.168.1.42 · 1 PC"
  from the beacon; the join; both boards started in lock-step (the phone's
  board ran on at the game's "you can play at this seat" prompt while the
  host raced alone). A two-car race with the phone was not driven (its coin
  and start by key events at the right moment): for a session with a pad.
- **A two-car race, laptop and phone** (2026-12-16, both v0.1.11: the
  phone's app from the release APK, `adb install -r`, data kept): the
  laptop hosting (`cab603_headless --link host --gpu`, the SINGLE presses
  to frame 5400); the app's menus by `--env M3_UI_SCRIPT=6:Return,8:Down,
  9:Return,12:Down,12.5:Return` (title, Link play, the race heard) and the
  game by `--press-menu` with the same presses. The phone listed
  "192.168.1.42 · 1 PC", joined as cabinet 2 of 2; both through course and
  car select (cars 1 and 2), one BEGINNER rolling start, POSITION 1-2 /02
  swapping on both screens, each car on the other's. 5400 frames in 120 s
  on the host (78% of real time, held by the phone's pace in lock-step).
  The host ending its run: the phone's app back at Link play with "The
  link was lost: another PC left or stopped answering", its saves not
  written after the link's start.
  - **The firewall again**: the app installed afresh (uninstalled first)
    gets a new uid, and the ROM's firewall rejects it again (`dumpsys
    netpolicy`: `Policy for <uid> ... 262144 (REJECT_ALL)`): no beacon heard,
    no connection. The maintainer turned it on again. Note that every
    uid's line reads `blocked=RESTRICTED_MODE`; the one that matters is
    the policy (`REJECT_ALL` or `NONE`) and `effective=`.
  - The headless host gives up after 120 s with no joiner ("link: nobody
    came"); a joiner then gets "Connection refused". Start the host just
    before the join.
  - `svc power stayon usb` keeps the phone awake for such runs (the
    maintainer allowed it while testing; `svc power stayon false` after).
- **Full races, laptop and phone** (2026-12-16 evening):
  - **Daytona, the window as host, 8 laps**: `build/cab603 --size 1920x1080`
    with `M3_UI_SCRIPT='2:Return,4:Down,5:Return,6:Return,40:Return'`
    (title, Link play, Host a race, Start the race), `--press-menu` and
    `--drive 2900`; the phone's app joined by the beacon. One whole BEGINNER
    race: positions swapping on both screens, each car on the other's (the
    2P / 1P markers, side by side on lap 7), both finished (the phone 1st,
    the pit crew's ending; the laptop 2nd), then both back in the attract,
    still linked. `--shot-at` (board frames) on both gives pictures of the
    same moment (within 1-3 frames). For the test the laptop's build
    claimed the app's version (`M3_LINK_VERSION=0.1.11`).
  - **Scud Race Plus**: the window hosting and the app joining reached the
    course, car and AT/MT select and the rolling start together. The app
    then crashed (~3.5 minutes after it started, every time: section 8
    "Scud crashed on ARM64"), fixed in MIR, not yet in a release. With the
    fixed ARM64 `cab603_headless` on the phone as cabinet 2 and the laptop's
    headless as host, 22000 frames linked without trouble (139% of real
    time). **No whole Scud race**: our autopilot can't drive Scud's own
    courses (into the wall, wrong way, the checkpoint time running out at
    ~0'42"), single or linked: a Scud race to the finish needs a driver.
  - **Scripting note**: in Scud's linked start the AT/MT choice lasts to
    about frame 3700; `--drive` from earlier steers it onto MANUAL (the car
    then sits in neutral): start the autopilot at 3800.
- `M3_LOG_BEACON=1`: every packet on the beacon's port, and whether the port
  was bound. A failed bind is now logged once (`Lobby::search` tries again
  every frame).
- `--env NAME=VALUE` (the window, every platform): sets a debug switch where
  the environment can't be set, as for the app's launch (`--es args "'--env
  M3_SOUND_INLINE=1 ...'"`; the log's first line says `env: ...`). Note:
  `grep 'a\|b'` inside `adb shell` does not work (the quoting is lost): filter
  on the PC side (`adb shell cat F | grep -E 'a|b'`).

### Phase 5: long play and speed in the app (2026-12-11)

- **22 minutes** of PE BEGINNER races back to back (`--drive 2900`, coin and
  start every 24000 frames), F10 dumps at 10 and 22 minutes (`history.csv`,
  a row a second): no crash; 53694 board frames in 1314 s (~71% of the
  arcade's pace on average); memory 1243 -> 1302 MB resident (VmHWM
  1.73 GB; the phone had ~650 MB available). The board took 13-17 ms a
  frame in the attract (game mode 05) and **24-29 ms in a race (0x11)**,
  so races ran at ~30 board frames a second (about half speed); 16-22
  pictures a second.
- **Not heat**: the gold cores were at their full clock at the dump (2803
  MHz). Temperatures: `dumpsys thermalservice`'s "Current temperatures from
  HAL" block (the first block it prints is a stale cache: the per-minute log
  of this run read that one and is useless).
- **Where the race's time goes** (same phone, same race with the autopilot,
  ms a frame): headless without pictures 18.9 (board and sound; 92% of real
  time); headless `--gpu` 25.7 (the scene and the picture on the same
  thread); the app: the board alone ~24, the scene another 7-9 on the game
  thread. Without the autopilot (the car against the wall) the race is
  lighter (14.4). The app's game thread is at 99% of a gold core (the dump's
  `threads.txt`); the picture thread (SDLThread) ~35%, sound ~19%.
- **The sound thread in the app** (`--env M3_SOUND_INLINE=1`, runs
  alternated): 27, 26.6 and 33 board frames a second in the race: no clear
  difference, while headless it is clear (94% -> 120%, without the
  autopilot). In the app something else holds the game thread back: the
  board takes ~25% longer than headless with the picture thread and the GPU
  beside it (shared memory bandwidth? a guess), and the scene is built on
  the game thread.
- **Scud Race Plus and the dome on the phone**: both race (Scud: the board
  16 ms a frame in its race; the dome's race as PE's).
- **Next for speed**: the scene off the game thread: done ("Phase 5b"
  below).
### Phase 5b: the scene off the game thread (2026-12-11)

- **What changed**: the 3D scene is built on a thread of its own, from a copy
  of the Real3D's memories that takes only the changed pages (TECHNICAL 5a
  "The scene thread").
- **The Pixel 3, a 7000-frame PE BEGINNER race with the autopilot** (the
  hand-over's `am start ... --drive 2900` run, both ways one after the
  other):

  | | scene thread | `--env M3_SCENE_INLINE=1` |
  |---|---|---|
  | board frames a second in the race (5 s windows) | 55.6-57.5 | 37-44 |
  | board ms a frame | 17.4-17.7 | 17.3-21.6 |
  | the game thread's scene ms a frame (with the copy) | 0.0-0.1 | 4.5-6.2 |
  | time dropped for being slow / frames late | 3.1 s / 1457 | 33.3 s / 3663 |
  | slow-game lines | 4 (from frame 5913) | 19 |

  The scene thread built for 34.8 s in all (~6 ms a scene); 726 MB copied
  in 7000 frames (~100 KB a frame); 25 scenes replaced before they were
  built. **The board keeps the arcade's pace in the race now**: the 4
  slow-game lines still count frames over two frames late, but 280-284
  board frames ran in each 5 s (57.5 a second is full pace). The board's
  own time also fell in the late race (~21 ms -> 17.5 ms) with the scene
  off its core (its caches? a guess). This run's inline numbers are better
  than the earlier measurement (37-44 against ~30 frames a second); why is
  not known (heat or other apps, a guess).
- **What is left**: the pictures. ~20 a second in the race (the renderer
  ~40 ms a picture, the tile layers ~9 ms) at the app's render scale,
  while the board runs at full pace under them. Next: where the renderer's
  40 ms go on the Adreno 630 (GPU time or the CPU's recording; the render
  scale, the bloom, the shadows).

### Phase 5c: the app's pictures (2026-12-11)

- **Where a picture's time went** (`M3_LOG_GPU_TIME=1`, `--env` in the
  app: a line every 5 s from the renderer, timestamps written round
  `draw()`'s and `present()`'s submits, the CPU's waits timed): the Pixel 3's
  PE race at 1440x720 (the app's 720 lines, no MSAA, no bloom, the arcade's
  filter): ~20 pictures a second; the GPU **35-37 ms** a picture, the CPU's
  recording 4.3 ms, the present's blit 0.6 ms, the acquire 0.1 ms, the tile
  layers ~9 ms. The picture thread is serial: `present()` waits for the
  draw's fence, the next `draw()` for the present's, so the CPU's part and
  the GPU's never overlap; but the GPU was most of it.
- **Not the GPU's clock**: `M3_DRAW_GAP_MS=N` (headless, with
  `M3_DRAW_REPEAT`) idles N ms after each picture as a window does; the
  GPU's own time stayed ~18 ms with gaps of 0, 10 or 20 ms. Not texture
  uploads either (`sheets uploaded` in the line: 0-2 in 5 s of racing).
- **The cost moves with the frame**: five frames of the same autopilot race
  (`--dump-3d` on the laptop, timed on the phone with `--from-3d`): 17.6 to
  34.6 ms at 1440x720, ~80,000 triangles each. The heavy frames (a wide view
  over the stands) scale with pixels (34.6 ms at 1440x720, 13.4 at 720x360:
  ~25 ms a million pixels over ~7 ms fixed); the light ones hardly (17.6
  against 14). Both 3D viewports of a race frame are real content (the world;
  the fence and far cars), not drawn twice.
- **The shader's unused code was the cost.** Throwaway builds of
  `model.frag`, timed on two frames (5200 heavy, 5800 light; ms, each pair
  repeated to 0.1 ms): as it was 34.6 / 17.6; no `discard` 28-29 / 31.4; no
  lighting 29.7 / 32.8; one texel fetch for the bilinear 25.3 / 26.5; all
  three 7.0 / 7.6; no glow maths 33.0 / 31.9; **without the smooth and sharp
  filters' code** (never run with the arcade filter: a uniform test skipped
  it) **10.5 / 11.1**. Single cuts making the light frame slower, and dead
  code costing 3x, point at the compiled shader (its registers, so how many
  fragments the Adreno keeps in flight), not at the work done: a guess, the
  driver's compiler gives no statistics here.
- **The fix**: the filter is `model.frag`'s specialization constant
  `FILTER`; the pipelines are made for the filter in use (`pipe_filter`) and
  made again by `draw()` when the setting changes. Pictures the same to the
  pixel on the laptop for filters 0, 1 and 2 (a race frame, against the
  build before). On the phone with the arcade filter: 10.1-11.1 ms on three
  race frames (17.6-34.6 before); smooth (1) still 28-34 ms (the phone's
  default is the arcade's).
- **The app's race after it**: the GPU 11.7-12.2 ms a picture, **~31
  pictures a second** (20 before).
- **A/B in the app** (four 5200-frame races back to back, `--env
  M3_TEX_FILTER=1` / `0`, i.e. the slow shader against the fast one): smooth
  19-21 pictures a second (GPU 33-37 ms), arcade **32-34** (GPU 11.4-12.8
  ms). The board's time a frame in the race varied from run to run, not with
  the filter: the first smooth race kept the arcade's pace (no slow-game
  lines), the second ran 20.3-20.7 ms a frame, the arcade races 21.0-21.3 ms
  (time dropped 2.8 / 9.7 s smooth, 9.2 / 12.6 s arcade). Phase 5b's run
  measured 17.4-17.7 ms. Why the board is slower in some runs is not known
  (the scheduler's core choice or the memory shared with the GPU: guesses).
- **Next**: the board's 17.5 -> 21 ms in the race (which core the game
  thread gets; `threads.txt` of an F10 dump), then overlap the picture
  thread's CPU part with the GPU (draw and blit in one submit, two command
  buffers and fences), worth ~5 ms a picture.

### Full speed, stage 1: the board's spread is the phone's heat (2026-12-12)

The question (plan `local/plans/android-fullspeed.md`, stage 1): why the
board took 17.5 ms a frame in some of the Pixel 3's races and 20-21 ms in
others. **Not the core choice: heat.** Measured with the app's PE race
(5200 frames, the autopilot), sampling every 5 s each thread's share of a
core and its last core (`/proc/PID/task/*/stat`), the gold cluster's clock,
and the thermal service's cooling devices (`adb shell dumpsys
thermalservice`: `Thermal Status`, `thermal-cpufreq-4` = the gold cores'
cap, 0 = none).

- **The game thread runs at 100% of a core in the race** (it moves between
  gold cores 4-7 every few seconds; scene ~28%, sound ~23%, the window's
  thread ~60%). So a slower frame is more CPU time, not waiting.
- **Not the sound thread**: the board's wait for it at the frame's end is
  0.0 ms a frame (now in the "slow game" line: "waiting for the sound
  thread", and "its work", the sound thread's ms a frame).
- **Not the picture thread's load**: pictures capped at 20 a second
  (`M3_PICTURE_MS=50`) left the board as slow as uncapped (A/B/A/B).
- **Pinning makes nothing better**: the game thread alone on core 7
  (`M3_GAME_CPU=7`), or with scene, sound and the window's thread on 4-6:
  24-26 ms (the phone was warm by then).
- **The races slow as the phone warms**: back to back 17.2 (cold), 20.7,
  21.4, 26, 26, 24 ms; with `Thermal Status` 0 ~21 ms and the sound's work
  5.0 ms, with status 1 ~24 ms and 5.9 ms: both threads ~17% slower, a
  clock cap. `scaling_cur_freq` kept saying 2.65 GHz; the cooling device
  `thermal-cpufreq-4` showed the cap (9-13 in a warm race). The battery's
  charging limiter was on too (charging over USB during tests heats it).
- **The start's compiling heats it first**: the recompiler compiles the
  whole block cache at each start (9200 blocks), three `jit` threads at
  100% of three gold cores for ~50 s, i.e. until about the race's start;
  even from cold (cap 0) the cap was 9 by 60 s.
- **The JIT on the silver cores** (`M3_JIT_CPU=0-3`): the cap stayed 0
  until ~85 s and the board ran **17.8 ms** a frame at the race's start,
  then 21 ms as the race's own heat raised the cap to 9 (the compiling then
  took > 100 s, still running through the race).
- **So**: at full clock the board is ~17.5 ms a frame, right at the 17.4 ms
  budget, and any heat drops it to 20-24. Fixes are less work (the plan's
  stages 2 and 5), less heat at the start (compiled code kept between
  starts, or the compiling on the silver cores), and less heat overall
  (stages 3-4 make the picture thread cheaper, not hotter, if pictures are
  capped at the board's pace).
- **Testing from now on**: note `thermal-cpufreq-4` with each race and start
  races from a cool phone (cap 0); compare A/B runs alternately, never in
  blocks. The runner: a bash loop as Phase 5c's, plus a sampler of
  `/proc/<pid>/task/*/{comm,stat}` (fields 14+15 CPU ticks, 39 the core)
  and the `dumpsys thermalservice` line.
- **Test switches added** (read once at the thread's start, Linux and
  Android; ignored on Windows): `M3_GAME_CPU`, `M3_SCENE_CPU`,
  `M3_SOUND_CPU`, `M3_JIT_CPU`, `M3_MAIN_CPU` (the window's thread), each a
  core list like `4,6-7` (`plat::pin_thread`, `plat::parse_cpus`);
  `M3_PICTURE_MS=N` (the window: at most one picture every N ms).

### Full speed, stage 1b: the compiled code kept between starts (2026-12-12)

The start's compiling (stage 1's heat) is gone after the first start: the
machine code is kept in `cache/<set>/code-android-arm64.bin` (8 "The kept
code"). Headless on the Pixel 3: start 46 s (compiling the 17,937 blocks
on the gold cores) -> 2 s (0.53 s loading); loaded code EXACT against the
phone's interpreter. The app (measured in stage 2, below): the first start
compiles and writes the 22 MB code file and still raced at 97.4% of the
arcade's pace; later starts load it (no compiling) and reach the game in
at most ~8 s; the gold cap stayed 0 at the race's start and through it.

### Full speed, stage 2: the board's profile on the Pixel 3 (2026-12-12)

Plan `local/plans/android-fullspeed.md`, stage 2. The phone cool (the gold
cap `thermal-cpufreq-4` 0 before and after every run), on USB at 100%
battery (not charging), the kept code loaded.

- **Race speed, headless** (PE BEGINNER, autopilot `--drive 2900`, sound
  on, no pictures): to frame 2900 20.4 s, to 6900 66.0 s, so **11.4 ms a
  board frame in the race** (budget 17.4). Frame 3000 is the course's
  "decided" screen, 4500 mid-race (lap 1, 301 km/h): the window is the race.
- **The app's race** (5200 frames, `am start ... --drive 2900`): 97.4% of
  the arcade's pace on the first start (compiling), 97.4% on the second
  (kept code), then three races back to back with no rest: 97.7, 97.7,
  97.5%; each ~2 s dropped and 68-85 frames late in all, no "slow game"
  line in any (no 5 s window behind), board 57.6 s for 5200 frames
  (11.1 ms average with the attract); the cap stayed 0 throughout (~8
  minutes of play; battery 30 C after).
- **Why stage 1's 17.5-21 ms are not seen now** is not known. Guesses:
  stage 1's runs heated the phone by charging (its limiter was on then)
  and by the start's compiling on the gold cores; stage 1b's generated
  code differs too. Not tested A/B.
- **The profile** (`simpleperf record -p PID --duration 40`, attached 30 s
  into a headless 8000-frame run, 208,067 samples; `report --sort comm`,
  then `--comms cab603_headless --sort symbol`; the NDK's simpleperf pushed
  to `/data/local/tmp`). Threads: the game thread 77.2%, sound 19.2%, the
  three `jit` threads 3.6% (333 blocks not in the kept file, compiled in
  the race). Within the game thread:

  | where | share of the game thread |
  |---|---|
  | translated code (anonymous memory, "unknown") | 59.5% |
  | `ppc::Cpu::run`: the loop calling one block after another | 17.6% |
  | memory helpers `h_ld32/h_st32/h_ld64/h_st64/h_ld16` | 4.6% |
  | `h_codehit` (each store checked against translated code) | 3.9% |
  | float helpers `h_rs/h_fromf/h_fprf/h_bitsd/h_dbits/h_tof`, `d2_fctiw` | 4.2% |
  | the drive board (`DriveBoard`, `z80_step`) | ~2% |
  | Model 3 devices (`read64/write64`, `real3d_dma`, 315-5881) | ~1.6% |
  | poll-loop skipping (`skip_poll_loop`, `exits_after`) | 1.3% |
  | the interpreter (`step`, `op31`, `Bus::r32`) | ~1.6% |

  The recompiler's own count: 99.6% of instructions run translated, 865 M
  block calls of **6.3 instructions** on average, so `Cpu::run`'s share is
  the return to the loop after each short block (the interrupt and DEC
  checks, the table lookup, the budget, `tick`), not interpreting (0.4% of
  instructions; inferred from the counts, not annotated). Poll loops
  skipped: 77.8% of the CPU's cycles (so stage 5d is already working).
- **The sound thread** (beside the board; the board waits 0 ms for it):
  `Scsp::dsp_step` 45% of it, `Scsp::sample` 5.8%, the 68000 and its reads
  ~14%, the DSB2 ~7% (MPEG 1.9%), `__rt_sigprocmask` 2.6%.
- **Decision**: the board is no longer what holds the phone back when cool
  (11.4 ms of 17.4). Stage 5 waits. If more board speed is wanted later
  (heat, slower phones): 5a, in this order: blocks that jump to the next
  block without returning to `Cpu::run` (block linking, up to ~17%), then
  inline fast paths for `h_codehit`, RAM loads / stores and the float
  conversions (~12%). Next is a long-play check (heat over 20 minutes).

### Full speed, stage 2b: 21 minutes of races in the app, heat (2026-12-12)

Plan `local/plans/android-fullspeed.md`. The app (kept code), PE, 72000
frames: coin and start every 24000 frames (races from 2900, 26900, 50900),
`--drive 2900`, gas held to 900 frames before the next coin; the phone on
USB (99%, not charging), cool at the start (gold cap 0, CPUs ~33 C,
battery 27 C). `dumpsys thermalservice` sampled every 30 s (the "Current
temperatures from HAL" block; `thermal-cpufreq-4` the gold cores' cap).
```
P=""; for b in 0 24000 48000; do P="$P$((b+1300)):coin,$((b+1400)):start,$((b+1500))-$((b+1560)):start,$((b+2200))-$((b+2260)):start,$((b+2900))-$((b+23900)):gas,"; done
adb shell rm -f /sdcard/Android/data/org.cab603.app/files/log.txt   # else an old "game frames in" ends the wait
adb shell am start -W -n org.cab603.app/.Cab603Activity --es args "'--frames 72000 --drive 2900 --press ${P%,}'"
```

- **The whole run: 72000 frames in 1273.7 s, 98.3% of the arcade's pace**;
  21.9 s dropped for running slow, 12112 frames late; no crash; 45499
  pictures (35.7 a second on average).
- **The heat**: the gold cap 0 for the first ~4 minutes (gold up to 78 C
  in race 1), then 9, from ~11.5 minutes 13 (one sample 11), 13 at the end;
  the silver cap (`thermal-cpufreq-0`) 0 throughout. Battery 27 -> 37 C.
  The gold cores' frequency table (`cpu4/cpufreq/scaling_available_frequencies`,
  with 2803 MHz on top) puts cap 9 at ~2.0 GHz and **cap 13 at ~1.69 GHz,
  60% of full**, if the cap counts steps down that table (inferred: it
  fits the board below, not read from the driver).
  `scaling_max_freq` does not show the cap.
- **The board under the cap**: races 1 and 2 (cap 0-9, then 9-13) were
  never 5 s behind; race 3 (cap 13, from ~15 minutes) ran its board at
  **17.7-20.0 ms a frame** (28 "slow game" windows of 5 s, about 140 s
  behind, ~87% of the pace in them); the attract between races 16.4-17.5
  ms (20 windows). 11.4 ms x 2803/1690 = 18.9 ms: the board scales with
  the clock. The sound thread's work stayed 5.5-6.6 ms; the board never
  waited for it.
- **The pictures under the cap**: 9 "slow pictures" lines (from ~7
  minutes): 19.8-25.5 pictures a second while the board kept 57.4-59.3,
  the picture thread's **tile layers 25-45 ms a picture** (renderer 5-14
  ms): the CPU-built tile layers are the pictures' weak point when hot.
- **Decision**: heat does slow the phone after ~15 minutes, so the board
  needs less work: **stage 5a next** (block linking first: up to ~17% of
  the game thread, stage 2's profile; then inline fast paths for
  `h_codehit`, RAM loads / stores and the float conversions). The tile
  layers (stage 4) after, for the pictures when hot.

### Full speed, stage 5a: block linking on the Pixel 3 (2026-12-12)

Plan `local/plans/block-linking.md`; how it works: 8 "Block linking". The
headless race on the phone (PE BEGINNER, `--drive 2900`, sound on, kept code,
`--mem-every 1000`: the time from frame 3000 to 7000), builds alternately
with 60-90 s between runs, the gold cap 0 (`dumpsys thermalservice`):

| build | 4000 race frames | a frame |
|---|---|---|
| before | 46.79, 46.84, 46.79, 46.89 s | 11.71 ms |
| linked, tick per block | 44.97, 44.77, 45.26, 44.88 s | 11.24 ms |
| linked, tick per chain | 43.91, 43.92, 43.77 s | **10.96 ms (-6.4%)** |

(One more "tick per chain" run, the sixth in a row without a rest, took
45.0 s with its boot slowed too: heat, not counted.) 70.6% of block entries
linked. A profile of the first linked build (simpleperf, 30 s of the race):
`Cpu::run` still ~14% of all samples, its hot spots the divide in `tick`
(gone in the second build), the return from the block and the next entry's
load; then `h_codehit` 4.0%, `h_ld32` 2.2%, `h_st32` 1.6%, `h_rs` 1.4%,
`h_fromf` 0.9%, `h_fprf` 0.7%. Under stage 2b's cap 13 the race's board
would be ~18.2 ms (10.96 x 2803/1690), still over 17.4: the next step is the
helpers' inline fast paths (the plan's step after linking).

**Step 2, the helpers as macros** (8 "The helpers as macros"): the same
race, kept code made by each build (new: 25.6 MB, 72.7 s to make; old
22.1 MB), alternately with 90 s rests, gold cap 0:

| build | 4000 race frames | a frame |
|---|---|---|
| linked (607bcef) | 43.90, 43.75, 43.75 s | 10.95 ms |
| helpers as macros | 44.25, 44.27, 44.41 s | 11.08 ms (+1%) |

No gain on the phone (laptop -12%). simpleperf, 30 s of the race,
`--sort dso`: before, translated code 64.1% + the helpers ~13.6% (in the
binary) = 77.7%; after, translated code alone 77.7%: the inlined bodies cost
what the calls did (why: the next heading, MIR's ARM64 code); `Cpu::run`
unchanged at ~11.4%.

### Why the inlined helpers did not help on ARM64: MIR's ARM64 code (2026-12-12)

How found (`core/tools/dev/kept_profile.py`): the kept code file
(`code-android-arm64.bin`, version 2) is one executable map in the process (`load_code`), so
simpleperf's sample addresses (`simpleperf dump`, the `ip` lines) minus the
map's start (`/proc/PID/maps`, the one anonymous r-x map of the file's
size) give offsets into the file's regions laid end to end; each block's
code runs from its offset to the next block's. The NDK's `llvm-objcopy -I
binary -O elf64-littleaarch64` then `llvm-objdump -D` disassembles them.
The race on the Pixel 3 (`hl_inl`, PE BEGINNER, `--drive 2900`, kept code),
20 s from 45 s after start: 99,597 samples, 59.5% in translated code
(all threads counted); 290 of 5,164 blocks hold half of that.

- **What MIR's ARM64 back end lacks** (`mir-gen-aarch64.c`, our MIR
  `dc2c763`): no logical immediates (`and` / `orr` / `eor` only register
  forms), so every mask (`& 7`, `& 0xff00`, `& 0xffff`) is a `mov xN, #imm`
  first; no byte reverse (MIR has no byte-swap instruction at all), so each
  `bs32` is 11 instructions where clang's helper was one `rev`; a 32-bit
  result used as an index gets a `mov wN, wN` (zero extension).
- **Where the translated code's samples fall** (instruction classes; the
  classes overlap a little, samples skid): constants made by `mov #imm`
  for a logical op or compare 18.7%; block entry (callee-saved registers
  saved, the guest registers loaded from the context) 15.8% and exit 2.8%;
  byte swaps 13.6%; the code-hit checks of stores ~10.5%; `mov wN, wN` 2.8%.
- **A hot block**: 0xc8e0 (the hottest, 13 PowerPC instructions: `stfsu` and
  `stfs` of f20-f31 to the stack) is 1,140 ARM64 instructions; each store's
  usual path is ~65: the code-hit test (three bitmap bytes looked up, each
  index and bit with masks built by `mov`), the page lookup, the range
  check, the float conversion, the swap, the store. As calls (before), the
  swap and code-hit were a branch to clang's short code; inlined, MIR's
  longer code costs about the same: so no gain on the phone, while x86's MIR
  has immediate forms and the calls there cost more (laptop -12%).
- **What could be cut** (plan `local/plans/arm64-codegen.md`): the code-hit's
  middle lookup (`h_k`) is the first or the last line whenever `len` <= 64
  (every access but `stmw` / `lmw`), so two lookups do; logical immediates
  in MIR's ARM64 back end (a patch to MIR); a `rev` for the swaps (a MIR
  instruction, or a helper in the context table on ARM64 only); fewer
  block entries (more linking).
- **Step 1 done** (8 "The code-hit test with two lookups"): the race's
  board on the Pixel 3 11.0 -> 10.7 ms a frame (-2.9%), laptop -2.5%.
- **Step 2 done** (8 "Logical immediates in MIR's ARM64 back end"): our
  patch to MIR; the Pixel 3's race board 10.7 -> 10.2 ms a frame (-5.4%).
- **Step 3 done** (8 "A byte-swap instruction in MIR"): a second patch,
  `bswap` / `bswaps` (`rev` on ARM64); the Pixel 3's race board 10.1 -> 9.0 ms a frame (-11.4%).

### Block entry on ARM64 after steps 1-3: arriving at a block, not its prologue (2026-12-12)

How found: `core/tools/dev/kept_profile.py` on the Pixel 3's race (`hl_bs`, kept
code `code-v5`, PE BEGINNER, `--drive 2900`, 25 s from 45 s after start;
`simpleperf dump` run on the phone and filtered here, as the phone's grep
rejects `\s`), and temporary counters in `Cpu::run`'s chain on the laptop
(headless race, 6000 frames, autopilot; removed after).
- **The profile**: 57,875 samples, 54.0% in translated code; of those,
  entry 19.4%, `mov #imm` 8.2% (was 18.7%), exit 3.4%, `mov wN, wN` 2.5%,
  code-hit tests 9.5%. Of the entry, 7,161 samples (22.9% of the
  translated code's) are on each block's **first instruction** (`sub sp`):
  the cost of getting there (the dispatcher's indirect call, branch and
  instruction-cache misses over ~20 MB of code, sample skid), not the
  register saves after it. `Cpu::run` itself is 10.5% of the process. So
  moving from one block to the next is ~23% of all samples.
- **Spills are smaller**: loads / stores on MIR's stack frame 5.3% of the
  translated samples, the context's 3.1%. Blocks touching many registers
  copy them context -> stack at entry (0x1b08, an `lmw`-like run).
- **How blocks end** (laptop, 470M ends): 64% at a conditional branch;
  25% of all fall through (the next block starts at the next
  instruction), 23% jump back, 16% to the block's own start, nearly all
  short loops (<= 9 instructions), which leave the chain every turn so the
  poll skip can see them; only 1.2M of those turns are CTR loops.
- **One wait loop is most of them**: 0x4c9a0 (`cmplw r2,r0; lbz r2,0(r3);
  beq 0x4c9a0`; r3 = 0x73798e, main RAM, r0 = r2 = 0): 39M turns. The poll
  skip says "not pure" (`poll_loop_pure`: r2 is read before the turn writes
  it, a value carried over), but the loop is rotated: once a turn leaves r2
  as it was, every later turn does the same until an interrupt.
- Plan (`local/plans/arm64-codegen.md` step 4): 4a the poll skip for such
  loops and no chain break for loops known not to be polls (done, section
  8); 4b blocks that run on past a conditional branch not taken (tried:
  fewer calls, no faster; section 8 "Blocks that run on past a bc not
  taken"); 4c loops inside a block (not planned).

### Scud's courses on the phone, the board (2026-12-13)

- **Daytona with Scud's five courses grafted in** (`--scud-course N --drive
  3000`, 7000 frames, sound on, the PE SINGLE EEPROM): the Pixel 3's
  headless runs (`hl_nan3`, c2c7ed3) and the laptop's give **the same
  autopilot lines** (position, speed, lap, damage every 300 frames) on every
  course; laps counted (BD 1, MEDIUM 1, BN 1, EXPERT 0 at 6900, SB 2). The
  phone ran them at 184-232% of real time without pictures (the laptop
  123-129% with five at once).
- Headless needs the course's pack in `cache/scudplus/` even without
  `--gpu` (it stops with "--dome / --scenery: ... none"): on the phone, copy
  the app's packs to `/data/local/tmp/cab603/cache/scudplus/` or
  `--make-scenery N` there (SUPER BEGINNER 90 s on the Pixel 3, 5 threads).

### Scud's packs on the phone: the light bake's tree (2026-12-13; `src/games/daytona/light_bake.cpp`)

- **Seen**: the packs the app made on the Pixel 3 (2026-12-12) were not the
  laptop's: BEGINNER DAY's 149 bytes apart, all in `vlight` (the baked
  light per vertex, 367384 bytes), each by +-15 or 16 of 255, that is one
  sky ray of the 16 seen or not. SUPER BEGINNER's was the same. The laptop makes the same pack each time.
- **Why**: the light bake's ray tree is split with `std::nth_element` by
  the triangles' centres. Which order equal centres end in, and the
  order inside each half, is the library's own (libstdc++ on Linux and
  MinGW, libc++ on Android), so the leaves held their triangles in another
  order. `hit` keeps the first of two hits at exactly the same distance,
  and the triangle's "self-lit" flag (`self_lit_is_sky`) then counted the
  ray as sky on one system and not on the other.
- **Fix**: ties broken by the triangle's number and each leaf's triangles
  sorted, so the tree is the same everywhere. The fans' `cos` / `sin` are
  our own too (`det_sincos`: reduced to [-pi, pi], a Taylor series in
  double): glibc's and bionic's float `cos` / `sin` gave the same packs
  here, but nothing promises that (Windows' C library too).
- **Checked**: all five packs made on the laptop and on the Pixel 3
  (`hl_det`) are byte-identical. Against the packs made before, BEGINNER
  DAY's `vlight` moved 217 bytes (one ray each): no version bump, as
  older packs are as good (not remade).

### Started with the phone locked (2026-12-13; `src/main.cpp` `make_surface`)

- **The crash** (open since 2026-12-12, phase 3): started by `am start`
  under a secure lock screen, the app died at once in the driver's
  `CreateAndroidSurfaceKHR` (fault address 0x98) from
  `Android_Vulkan_CreateSurface`. SDL 3.2's `onNativeSurfaceDestroyed`
  (the activity's thread, under `Android_ActivityMutex`) releases the
  window and sets `native_window` to null, but leaves the window property
  `SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER` set; `SDL_Vulkan_CreateSurface`
  reads `native_window` without that lock. Our check (the property, and
  `in_background`, which the event watch sets only when SDL pumps) passed and
  the window was gone by the call: a null window to the driver.
- **Fix**: on Android the surface is ours: SDLActivity's static
  `getNativeSurface()` through JNI, `ANativeWindow_fromSurface` (our own
  reference: null when there is no surface), `vkCreateAndroidSurfaceKHR`,
  then our reference released (the Vulkan surface holds one). No window: try
  again every 50 ms (the first surface) or at the next picture
  (`remake_surface`). A swapchain that fails because the surface went while it
  was made no longer ends the program: `present()` makes it again when the
  window is back. The PC keeps `SDL_Vulkan_CreateSurface`.
- **Checked**: started under the lock screen, the app stays up waiting (no
  tombstone); unlocked, it made its swapchain and ran (600 frames).

### SUPER BEGINNER's pack on a 4 GB phone (2026-12-13; `src/games/daytona/dome.cpp`)

- **Seen**: our course select in the app works on the Pixel 3 (the
  select, SB picked, "Preparing the course's scenery" with its bar), but
  the app is killed while SB's pack is made: Android's `lowmemorykiller`
  ("device is low on swap ... thrashing"), the app at ~1.9-2.0 GB resident
  and 1.3-1.5 GB in swap; no tombstone (the phone's screen shows the game
  gone). The same from the launcher (menus, the attract), at ~80 s.
- **Peak memory of making a pack** (headless `--make-scenery N`, VmHWM):
  BEGINNER DAY 489 MB, EXPERT 506 MB, SUPER BEGINNER **1.74 GB** (phone
  and laptop alike): SB's four special cars are recorded from four boards
  run at once at the end (`record_special`, ~420 MB each).
- **Fix 1**: at most one special-car board at once per 2 GB of the
  machine's memory past the first 2 (`plat::physical_memory`; 4 GB: one,
  8 GB: three, 12 GB and more: four; `M3_SPECIAL_RUNS=N` for tests). One at
  a time: the same pack (byte-identical), the peak 659 MB on the laptop
  (46 -> 55 s) and **622 MB on the Pixel 3** (90 -> 99 s).
- **Still killed in the app** on the Pixel 3 after fix 1: the app itself
  holds 1.3-1.6 GB of native heap (`dumpsys meminfo`; 1.29 GB at 15 s,
  1.55 GB at 45 s with Courses off, growing while the recompiler makes the
  kept code again after a new build) against 419 MB for the board alone
  headless; a pack maker's board adds ~0.4-0.6 GB, and Android with its
  other apps leaves too little of the 4 GB. On the laptop the window holds
  ~1.05 GB (Courses off) and ~1.48 GB while a pack is made. Packs 0-3 were
  made in the app on 2026-12-12 (lower peaks); SB's was not.
- **Where the memory is** (a board): ROM data read into the heap (PE's
  `crom_bank` 128 MB, `vrom` 64 MB as words, sound ROMs 32 MB); a second
  set for the pack maker's board, the dome pack with BotE's VROM. Not yet
  broken down further on the phone (no heap profiler there; bionic's heap
  figures are -1 in `--mem-every`).
- **Fix 2: the ROMs mapped from their files** (TECHNICAL 2e). The app on
  the Pixel 3, Courses on, SB's pack missing, SB picked from our select by
  script, the race with the autopilot to 7000 frames: **not killed**; the
  pack made in the app (byte-identical), the race in the toy room (bus, tank,
  bowling score, laps 3/6). The peak while the pack was made and both boards'
  code compiled afresh (a new build): 2.0 GB anonymous and 1.3 GB in swap at
  ~60 s; after, in the race, ~0.4 GB anonymous. Tight on 4 GB still: the
  first start after a new build is the worst case.
- **The other courses in the app** (packs made, kept code warm, our select by
  script, the autopilot to 7000 frames): MEDIUM and EXPERT both raced with
  their scenery (ruins and canyon; the town and its tunnel), laps counted,
  **92.7% of the arcade's pace**, at most 542 / 606 MB anonymous and nothing
  swapped.
- **Scud Race Plus itself in the app** (2026-12-13, after 2e; `game =
  scudplus`, gas held: the autopilot reads Daytona's car and cannot steer
  Scud's): mission select, BEGINNER's race drawn (bridge, harbour); 7000
  frames at **99.9% of the arcade's pace**, no slow-game lines, at most 841 MB
  anonymous.
- **Was open**: SB's pack on a 4 GB phone. Ways considered: the ROMs mapped from their
  files (pages Android can drop instead of swapping; an architecture
  change: plan first); or on small machines the game's board released while
  packs are made (PREPARE alone); or packs made on the PC and copied. The
  target phones (8 GB and more) are not affected by the same limits.


### Scud's packs on a 4 GB phone, two at once (2026-12-14; `SceneryPacks::makers`)

- **Seen** (the maintainer, 2026-12-14 10:05-10:20, the release-signed app set up afresh, Courses on): the
  app killed while Scud's packs were made on the first start. Not SB: log.txt
  ends at "Scud course 0's scenery: making it" and "course 1's" right after,
  and logcat has `lowmemorykiller` killing `org.cab603.app` (2.07 GB resident,
  1.46 GB swap; "device is low on swap ... thrashing"), the recompiler making
  the kept code at the same time (c2mir's warnings in the log).
- **Why**: `SceneryPacks::makers()` gave one maker per 4 hardware threads:
  the Pixel 3 has 8, so two makers (a board each, ~0.5 GB) beside the app.
  On 2026-12-13 the packs were made one by one from our select (only the
  wanted course), so this was not seen.
- **Fix**: also at most one maker per 2 GB of memory past the first 4 (the
  phone's 3.5 GB: one; 8 GB: two; 16+ GB: the threads decide). The laptop
  (4 threads) and the SER8 (16 threads, 24 GB: three) are unchanged.
- **Checked** on the Pixel 3 with v0.1.3's app from the release (a new
  build, so the kept code made again) started with `--env M3_PACK_MAKERS=1`
  (what the fix gives it), Courses on, no packs: the five made one after
  another in ~11 min (10:29-10:40), the app never killed; 1.6 GB resident and
  ~30 MB swap at the start (the kept code and course 0), then 0.65-0.9 GB.
  The fix itself reaches the phone in the next release.
### The Pixel 3 measured again (2026-12-17; guide 14c)

The runs of the guide's chapter 14c, with today's `main` (headless built
for 14a, the app v0.1.12 from the release), the phone cool (gold cap 0
before each timed run), not charging:
- **The board's race headless**: PE BEGINNER, `--drive 2900` with
  `2900-7000:gas` pressed, sound on, kept code, the race's 4000 frames
  (3000-7000) from `--mem-every 1000`: **9.12-9.15 ms a frame** (the first
  run 9.31: 610 blocks not in the kept code compiled in it); 83.4% of block
  entries linked (70.6% at stage 5a). Three races back to back: the cap
  stayed 0, battery 34 C: the board alone does not heat this phone.
- **The autopilot steers only** (`drive.h`: gas and brake are the
  script's): `--drive` without gas pressed, the car coasts from the rolling
  start (PE 320 -> 125 km/h, 8.5 ms a frame; Scud's courses crawl at
  13-14 km/h or stop). Every run that means a race presses gas.
- **The profile** (simpleperf 20 s from 35 s): game thread 76.8%, sound
  23.2%; of the game thread translated code 75.7%, our program 23.4%, of
  which `Cpu::run` 52.6% (~12% of the game thread; 17.6% at stage 2),
  `DriveBoard::run_frame` 6.1%, `exec_opcode` 4.7%.
- **The app's pictures** (Scud's BEGINNER DAY by this phone's settings,
  `M3_LOG_GPU_TIME=1`): arcade filter GPU 12.3-15.2 ms, 31-35 pictures a
  second; smooth 31.7-44.8 ms, 17-21 a second (Phase 5c's figures hold).
- **Packs**: BEGINNER DAY's made on the phone in 72.0 s (laptop 47.7 s)
  and SUPER BEGINNER's in 100.8 s (laptop 42.1 s), both byte-identical to
  the laptop's; SB's **peak 405 MB** resident (`VmHWM` each second; 622 MB
  before the ROMs were mapped, 2e). The grafted BEGINNER DAY race: the
  same 14 autopilot lines on phone and laptop (phone 185% of real time
  without pictures, laptop 459%).

### Vulkan through loaded pointers: volk (2026-12-20; issue #3 step 1; `CMakeLists.txt`, `vk_renderer.*`)

- **Why**: custom GPU drivers on Android (issue #3, plan
  `local/plans/android-custom-driver.md`) come as a library handle at run
  time; a renderer linked against `libvulkan` cannot use them.
- **What**: **volk** (MIT, Arseny Kapoulkine; fetched at the
  `vulkan-sdk-1.3.296.0` tag, as the fetched headers) is compiled into
  `m3_video`; `VK_NO_PROTOTYPES` on it (public), so every `vk*` name is
  volk's global pointer. `VkRenderer::init` opens the loader
  (`volkInitialize`: `libvulkan.so.1`, `vulkan-1.dll`, Android's
  `libvulkan.so`), or takes a given `vkGetInstanceProcAddr`
  (`VkRenderer::use_loader`, for a custom driver, before `init`);
  `volkLoadInstanceOnly` after the instance, `volkLoadDevice` after the
  device (device calls straight to the driver: one device a process).
  Nothing links libvulkan now (Linux `ldd`, Windows imports checked);
  Windows' `dlltool` import library is gone.
- **Android's surface**: `vkCreateAndroidSurfaceKHR` is now looked up
  through our loader, not SDL's (`SDL_Vulkan_GetVkGetInstanceProcAddr`):
  with a custom driver the instance comes from a different loader. The
  desktop windows still have SDL make the surface (the same system loader
  library both ways).
- **Checked**: `tools/dev/regress.sh` all seven races and the exactness
  checks pass (pictures included); `ctest`; Windows under Wine (`win_check.sh
  race`: same, `window`: the race drawn); the Linux window (`--size
  960x540 --unthrottled`) to a race picture; the Pixel 3 headless (a race
  frame drawn right; `ft.sh` of guide 14a: the same times as before, see
  below); the app on the Pixel (a debug build, put on after uninstalling
  the release one, the maintainer's OK: the phone is for testing only;
  `dayto2pe.zip` pushed to its `files/roms/`): PREPARE, then the attract's
  3D drawn. **Not checked**: real Windows. The Pixel now holds a
  debug-signed app: a release APK needs `adb uninstall org.cab603.app` first.
- **The Pixel 3's driver and the baseline** (2026-12-20, before volk):
  `cmd gpu vkjson`: Adreno 630, API 1.1.128, driver 512.490.0 (Qualcomm's).
  `ft.sh`, ms a picture (4x MSAA + bloom / bloom / plain): 2160x1080 124.8 /
  70.4-70.9 / 62.1; 1280x720 67.0-67.3 / 38.7-38.9 / 33.8-34.2; 960x540
  48.4-48.8 / 28.0-28.1 / 58.6-59.5 (the slow clock level, as on 12-17).
  With volk: 124.5 / 70.6 / 64.3; 67.0 / 38.7 / 33.7; 48.6 / 28.1 / 59.9:
  the same within the phone's spread. Turnip (step 3) gives a630 Vulkan
  1.3, so the renderer would take its 1.3 path there.

### Custom GPU drivers: libadrenotools (2026-12-20; issue #3 steps 2-3; `core/src/core/platform/gpu_driver.*`, `main.cpp`, `frontend.cpp`)

- **What the player sees** (Android, Qualcomm and, since 2026-12-20 after v0.1.15, Arm GPUs: vendor 0x5143 or 0x13B5, `gpu_driver::supported`):
  Settings > Display, after Menu colour: **GPU driver** (System, then each
  installed driver by a short name, `Driver::short_name`: "Turnip v26.0.0
  R8"), **Install GPU driver…** (Android's document picker on a zip),
  **Remove GPU driver** (when one is chosen). A choice is used from the
  app's next start. The GPU driver row's help ends "Now: <the GPU>, <the
  driver's own name and version>" (`VkRenderer::driver_info`: Vulkan 1.2's
  driver properties, else Qualcomm's number as a Vulkan version,
  512.490.0); an install's, a removal's or a fallback's news stands in for
  the rows' help (the help has two lines).
- **The zip**: the kind the Android emulators take (AdrenoTools'
  packaging): `meta.json` (`name`, `driverVersion` or `packageVersion`,
  `libraryName`) beside the `.so`, at the root or in a folder; or else a
  zip with exactly one `.so` (we write its `meta.json`). Read whole through
  `SDL_LoadFile` (the picker's `content://`), unpacked with miniz into
  **`<internal files>/drivers/<name and version>/`**
  (`SDL_GetAndroidInternalStoragePath`, `/data/data/org.cab603.app/files`):
  Android refuses to run a `.so` from the external folder where our ROMs
  are. Unpacked into `<folder>.part` first, then moved in; a driver of
  the same name and version replaced. Paths with `..` are skipped; a
  `libraryName` with one is refused. `settings.ini`: `gpu_driver = <folder>`
  (Android only; empty: System).
- **At start** (`main.cpp`, before `VkRenderer::init`): the chosen
  driver's folder found -> `adrenotools_open_libvulkan(RTLD_NOW,
  ADRENOTOOLS_DRIVER_CUSTOM, ..., <native lib dir>/, <driver folder>/,
  <library>)` -> `dlsym(vkGetInstanceProcAddr)` -> `gpu_driver::probe`
  (an instance made and a Vulkan 1.1 GPU found with that driver alone,
  all destroyed) -> `VkRenderer::use_loader`. The native library folder
  is `ApplicationInfo.nativeLibraryDir` through JNI.
- **Fallbacks, so a bad driver never stops the app for good**: not found,
  not opened or the probe fails: the log says why, `gpu_driver` cleared and
  saved, the phone's driver used this start, the reason shown in Settings.
  `VkRenderer::init` fails with it: cleared, the app ends (the next start
  is on System). A crash inside the driver: `drivers/trying` (the driver's
  name) is written before the renderer starts and removed after 8 s of
  the main loop; found at the next start, the driver is dropped with "The
  driver X stopped the app". (Left within 8 s, a working driver is dropped
  too: the player chooses it again.)
- **libadrenotools** (BSD-2-Clause, Billy Laws; with its submodule
  liblinkernsbypass, BSD-2-Clause) is fetched at commit `8fae8ce` (master,
  2024-09) for Android only (`CMakeLists.txt`, linked into `cab603_ui`).
  Its hooks `libhook_impl.so` and `libmain_hook.so` are built with the app
  and put beside `libmain.so` (`core/tools/build_android.sh --app`, stripped):
  it loads them from the native library folder, so the APK keeps its
  libraries unpacked at install (`useLegacyPackaging = true`,
  `extractNativeLibs=true`; the APK the same size, the installed app a
  few MB larger). Its other hooks (file redirect, GPU memory import) are
  not used.
- **The tests**: `core603_tests gpu_driver` (a zip with `meta.json` in a
  folder; again over itself; a lone `.so`; refused: two `.so`s, a missing
  library, `..` in its name, not a zip; nothing half made listed; removed;
  `short_name`). `cab603_headless` takes **`M3_VK_DRIVER=lib.so`**: that
  driver opened directly, no loader, no libadrenotools, for timing a
  driver from adb's shell: a desktop ICD by `vk_icdGetInstanceProcAddr`;
  an **Android driver is a HAL module** (Turnip's `vulkan.ad07xx.so`
  exports neither `vk*` entry point, only `HMI`): its `hw_module_t`'s
  `open(.., "vk0", ..)` gives a `hwvulkan_device_t` whose
  `GetInstanceProcAddr` is used (the layouts of Android's `hardware.h` /
  `hwvulkan.h`, 64-bit, written out in `headless.cpp`). Its GPU line now
  names the driver (`driver_info`).
- **Checked on the Pixel 3** (the app, debug build): the phone's own
  driver as before ("Adreno (TM) 630", 1.1 render passes); the rows shown;
  **Install** -> the picker (Download, list view) -> the zip tapped:
  "Installed: Mesa Turnip driver v26.0.0 - R8 Vulkan 1.4.335", folder
  made, `vulkan.ad07xx.so` there; chosen (`gpu_driver` saved); the app
  started again: the hook loaded our file (logcat `hook_impl: loading
  custom driver: /data/data/org.cab603.app/files/drivers/.../vulkan.ad07xx.so`),
  `GPU: Turnip Adreno (TM) 630` (the Vulkan 1.3 path, dynamic rendering),
  the attract's 3D and the title drawn right, `drivers/trying` gone after
  8 s. Windows (`build_windows.sh`, `win_check.sh window`) and Linux
  build and run as before (the rows are Android's alone).
- **The driver tried** (step 3, the maintainer's choice: the Turnip build
  in common use now): K11MCH1's AdrenoToolsDrivers (github.com/K11MCH1/
  AdrenoToolsDrivers, the most used; 5,200 stars), release
  `v26.0.0-rc08`, **`Turnip_v26.0.0_R8.zip`** (2026-01-08; Mesa
  26.0.0-devel, base commit e9a83d530cce, Vulkan 1.4.335; zip sha256
  e634db0f…5715): `meta.json` + `vulkan.ad07xx.so` (17 MB). Newer builds
  exist from smaller sources (whitebelyash's mainline V32, 2026-09;
  MrPurple666's T31, 2026-12). We never ship or link a driver.
- **Headless under Turnip on the Pixel** (`M3_VK_DRIVER=./vulkan.ad07xx.so
  M3_DRAW_REPEAT=2 ... --from-3d f04200.pic --gpu 1280x720 --wide
  --bloom`): `GPU: Turnip Adreno (TM) 630 (turnip Mesa driver Mesa
  26.0.0-devel (git-5ac41be677))`, the race frame drawn right (HUD, cars,
  fence, sky), 58.3 ms a picture with the read-back (2 repeats: not
  comparable with the baseline's 20 repeats without the read-back).
- **Turnip's frame times** (2026-12-20; the guide 14a's `ft.sh` with each
  line run twice back to back, the phone's driver then
  `M3_VK_DRIVER=./vulkan.ad07xx.so`, 20 draws, no read-back; ms a picture,
  system / Turnip):

  | size | MSAA 4 + bloom | MSAA 1 + bloom | MSAA 1, no bloom |
  |---|---|---|---|
  | 2160x1080 | 124.9 / **66.4** | 70.6 / **41.0** | 61.9 / **35.4** |
  | 1280x720 | 67.5 / **36.9** | **38.6** / 56.0 | **34.4** / 45.8 |
  | 960x540 | 48.8 / **27.2** | **28.4** / 40.0 | 59.0 / **34.0** |

  Where the GPU is loaded hard (MSAA 4, or 2160x1080) **Turnip is 1.7-1.9x
  faster**, every run. The light lines are not a driver's speed but the
  phone's clocks: they repeat run after run (3 runs each, within 3 ms), and
  the slow one always has "the CPU's part" up at 10-13 ms (7-8 ms when
  fast), so the governor picks a lower clock level for that load pattern
  (the phone driver's 960x540 without bloom, slower than with bloom, is
  the same thing: the baseline's "two levels" are per setting, not chance).
  100 draws instead of 20 heat the phone and both drivers slow (720p MSAA 1
  bloom 45 / 53 ms). The clocks cannot be pinned without root
  (`/sys/class/kgsl/kgsl-3d0/devfreq/*` refused). So: Turnip wins on the
  heavy settings and at the phone's full size; at 720p without MSAA the
  phone's own driver is as good or better under this governor.
- **A race under Turnip in the app** (2026-12-20, the maintainer on the
  Pixel 3, the v0.1.15 release APK): Turnip v26.0.0 R8 installed through
  Settings > Display, chosen, a race driven by hand: all fine (no frame
  rates taken).

### Custom GPU drivers on Mali (2026-12-20, after v0.1.15; issue #3's reporter asked; `core/src/core/platform/gpu_driver.*`, `main.cpp`)

- **The drivers**: Mesa's PanVK upstream needs the open kernel drivers
  (panfrost / panthor), which phones do not have. Community forks add a
  backend for Arm's own kernel driver on Android (`mali_kbase`,
  `/dev/mali0`), built as driver zips for the emulators (several
  `panvk-kbase-android` forks on GitHub, Mesa 26.x, Mali v6 to v14
  claimed; experimental, their own test tables; a `vkCreateDevice` failure
  reported on an older kbase). Not in upstream Mesa (searched 2026-12-20).
- **The way in is libadrenotools, as on Adreno.** Its custom-driver path
  is not Qualcomm's: it loads `/system/lib64/libvulkan.so` in a linker
  namespace of its own linked to the default one (`linkernsbypass`) and
  hooks `android_load_sphal_library` / `android_dlopen_ext` for any name
  with `vulkan.` in it (the HAL module the system loader opens: on Mali
  phones a `vulkan.<board>.so` too), opening our library instead. Only
  its other features touch `/dev/kgsl-3d0` (GPU mappings, turbo), and we
  use none. Read in its `src/driver.cpp`, `src/hook/hook_impl.cpp`.
- **Opened directly does not do** (tried first): `dlopen` of Turnip from
  the app (`M3_GPU_DRIVER_DIRECT=1` through `--env`, the Pixel, the
  release-signed app) stops at `library "libcutils.so" not found: needed
  by .../vulkan.ad07xx.so in namespace clns-4`: an app's namespace reaches
  the NDK's public libraries only, and Android builds of Mesa need
  libcutils and the like. So `gpu_driver::open` tries libadrenotools and
  opens directly (`open_library`) only if that fails (a driver needing
  the NDK's libraries alone would still load); both reasons kept in the
  message. `open_library` is also headless' `M3_VK_DRIVER` (checked on
  the laptop: `/usr/lib/libvulkan_intel.so` drew a frame).
- **Checked**: the Pixel 3 (Adreno): Turnip through libadrenotools as
  before; forced direct: the libcutils failure, back to System with the
  reason. Settings' rows now shown for `0x13B5` too, help "Adreno and
  Mali GPUs: ...". **Not checked: any Mali phone** (we have none): the
  issue's reporter asked to try a test build. A risk to watch: if a Mali
  phone's loader opened its driver by a path the hook does not see, the
  phone's own driver would run while Settings says the custom one is
  chosen; the row's "Now:" line (the driver's own name) shows which.

## 18. The tests (2026-12-16; `tests/`, `tools/dev/regress.sh`)

Two tiers: what needs no game runs in CI on every push; what needs the
player's ROMs runs on the maintainer's machine against recordings made there.

### The tests without a game (`core/tests/core603_tests.cpp`, `tests/cab603_tests.cpp`, CTest, `.github/workflows/test.yml`)

- **What**: two programs (since core split step 8), sharing
  `core/tests/test_main.h` (`CHECK`, `CHECK_EQ`, the temporary folder, the
  runner): `build/core603_tests`, the core's, with no game header (`ppc`,
  `fuzz`, `settings` for the core's lines, `arcade_look` with no game
  registered, `fs`, `gpu_driver`), and `build/cab603_tests`, Cab603's own
  (`settings` for its lines through the core's file, `arcade_look` with its
  looks registered, `link`). `ctest --test-dir build` runs both,
  ~8 s on the laptop. Tests: `ppc` (the interpreter's known answers from the
  architecture: carries, overflow and CR0, srawi's CA, rlwinm / rlwimi,
  cntlzw, divw, mulhwu, compares, lwz / lwbrx / lha, fadd, fdivs rounded to
  single, fmadd, fctiwz, fsel, fcmpu), `fuzz` (below), `settings`
  (`settings.ini` written and read back; a hand-edited file with comments,
  unknown keys, values out of range, CRLF; a missing file), `fs`
  (`plat::make_dir`, `plat::replace_file` over an existing file), `link`
  (`net::NetLink` over loopback: a joiner with another game turned away;
  one joined, the settings record passed, 50 lock-step frames with both
  states and blocks checked; the joiner gone: the host's next frame fails).
  `core603_tests NAME` / `cab603_tests NAME` runs one.
- **The fuzz** (the recompiler is exact, TECHNICAL 8): 300 random programs,
  each a body of 8-47 words looped 24 times by bdnz: integer XO / X / D
  forms with OE and Rc, rotates, compares, CR logic, mfcr / mtcrf / mcrf /
  mcrxr, mtxer / mflr / mtlr, loads and stores (byte-reversed, indexed,
  lwzu / stwu, stmw), the float A / X forms (single and double, fres,
  frsqrte, fcmpu / fcmpo, mffs, mtfsfi of the rounding mode), forward bc,
  bl to a leaf. Registers, floats (NaN, infinities, denormals, -0, the
  fctiw edges) and 128 KB of data random from the seed. Each runs by the
  interpreter alone and with `rec::Jit` (blocks hot after 2 runs, compiled
  between 64-cycle slices, `wait_idle`); the state (memcmp, floats as
  bits), cycles, `tb_frac` and RAM must end the same. A failure prints the
  seed, the fields that differ and the words; `core603_tests fuzz 1 SEED`
  runs it alone (`fuzz N SEED`: N from SEED). ~1.7 M instructions run
  translated a pass; fewer than 100 a program fails the test (it would
  check nothing).
- Checked: a planted bug in `ppc_emit.cpp` (srawi's CA on `v > 0` in place
  of `v < 0`) failed 96 of 300 programs, the first at seed 3. All pass on
  Linux and under Wine (`ninja -C build-win core603_tests cab603_tests`, the same
  translated count). CI: `test.yml` (on pushes to `main`, pull requests;
  headless-only build: Vulkan headers and glslc, no SDL) and the release's
  Linux job runs them before packaging. `CAB603_TESTS=OFF` leaves them out;
  never built for Android.

### The guide's build and check (`guide/`, `.github/workflows/guide.yml`, 2026-12-17)

The guide is MkDocs Material 9.8.2 (pinned in `guide/requirements.txt`),
sources in `guide/docs/`, one folder per part and one page per chapter;
`mkdocs.yml` lists every page in `nav` and builds with `strict: true` and
every validation set to warn, so a link to a missing page or anchor, or a
page left out of the nav, stops the build. It builds to
`build/guide-site` (git-ignored) in about half a second. Mermaid diagrams
are `mermaid` code fences (pymdownx.superfences), drawn by Material in the
browser. CI's job (`guide.yml`, only when `guide/` or its check changes)
runs `tools/dev/check_guide.py` first: CI has no game files, so it cannot
tell game bytes from ours as `check_sharing.py` does, and instead allows no
hex run of 16 bytes or more at all, no line shaped like a listing (an
address, a colon, a 32-bit word), and only `.md .svg .css .js` files. The
site is kept as a CI artifact for 14 days; since the repo went public
(2026-12-17) a push to `main` also publishes it to Pages
(https://robotdevl1.github.io/Cab603/). `check_sharing.py` now also takes folders, looked
through file by file (`core/tools/dev/check_sharing.py build/guide-site`: 94
files, none found, 15 s).
**The pilot chapters** (2026-12-17: 1a, 4a-4d). Every "Try it" was run
on the laptop (and 4d's block check on the Pixel 3) before it was written;
the numbers quoted are those runs'. The generated C shown in 4a is our
emitter run on a block written by hand (four standard instructions, from no
game): a scratch driver calling `rec::emit_block` (`g++ -std=c++20 -Isrc
driver.cpp core/src/core/recomp/ppc_emit.cpp`), its address/word comments replaced
by the instructions. Commands for the reader start from a fresh save
folder (no `ref/` file: the program makes the EEPROM single at frame 400).
Mermaid draws only in the browser, so a syntax slip passes `--strict`:
look at the pages (`python3 -m http.server` in `build/guide-site`, then
`firefox --headless --profile DIR --no-remote --window-size 1200,4000
--screenshot out.png URL`; DIR must exist; a bad diagram shows Mermaid's
red error box).
Material prints that it reaches end of life on 2027-05-05 (fixes until
then); its successor Zensical reads the same `mkdocs.yml`. To silence the
notice: `NO_MKDOCS_2_WARNING=1`.

### The game-level check (`tools/dev/regress.sh`, `regress_compare.py`)

- **What**: seven scripted runs to 4200 frames with the autopilot from
  2900, pictures at 1500, 3000, 4200 (`--gpu 496x384`) and the RAM at the
  end: `pe` (BEGINNER), `dome`, `scud_medium` (`--scud-course 1`), `sb`
  (`--scud-course 4`), `sb_cat` (SB with the HARD special), `bote`
  (`--data data/daytona2`), `scudplus`; two at a time. Then the exactness
  checks (skill `check-exact`): `jit_exact.sh 3000` and the poll-loop skip
  against none. ~4 min on the laptop (85 s without the exactness checks).
- **Recordings**: `ref/regress/<name>/` (the RAM's SHA-256 and the
  pictures; from the ROMs, so never committed), made by
  `tools/dev/regress.sh --accept [NAME...]`. Without `ref/` (a player's
  machine, the guide's 15a): `REGRESS_PE_NV`, `REGRESS_BOTE_NV`,
  `REGRESS_SCUD_NV` name SINGLE EEPROMs (a 600-frame run from an empty
  save folder makes one: "a new EEPROM: LINK ID SINGLE"), `REGRESS_REF`
  the recordings' folder (2026-12-17). A run passes when the RAM is
  the same and each picture has under 0.1% of its pixels moved more than 16
  in a channel; the pictures that moved: `out/regress/changes.png`
  (recorded | new | difference x4).
- **When**: before a release, and after a change to the CPU, the
  recompiler, the board's timing or devices, or the renderer. A change
  meant to alter the picture or the game is checked by eye on
  `changes.png`, then accepted. Runs repeat exactly here (two passes:
  pictures identical to the pixel). `M3_*` switches pass through (e.g.
  `M3_LIGHTING=0 tools/dev/regress.sh pe` fails the three pictures 7.7%,
  11.5%, 0.4%, the RAM the same).
- Seen on the way: BotE's car select at 3000 shows a patch of a texture
  sheet in its top left (BotE is only the dome's source; recorded as it is).

### The speed baseline before the core split (2026-12-20, `caddbdb`, the laptop)

- **What**: the figures the core split (plan in `local/plans/CORE_SPLIT.md`)
  is checked against after each step, on the laptop (i7-7600U, HD 620),
  with `tools/dev/regress.sh` passing on `main` (no re-record).
- **The window**: `build/cab603 --size 960x540 --unthrottled --frames 4200`
  with regress's BEGINNER race script, a SINGLE EEPROM: 4200 frames in
  27.5 and 29.6 s (the window's own last line: "259.1% of arcade speed"),
  about 6.7 ms a game frame with its pictures.
- **The game alone**: `cab603_headless --frames 4200 --no-sound`, the same
  script: 12.7 and 13.4 s (about 3.1 ms a frame).
- **The renderer**: BEGINNER's race frame 4200 (`--dump-3d`, then
  `M3_DRAW_REPEAT=20 M3_DRAW_NO_READ=1 cab603_headless --from-3d f04200.pic --wide`):
  1920x1080 29.5 ms with bloom, 25.3 ms without; 960x540 12.1 and 9.4 ms;
  the CPU's part 1.5-2.2 ms.
- Runs vary by ~10% on the laptop (its clocks); a step that moves a figure
  by more than that is looked at.

### The core split, step 1: the folders (2026-12-20, branch `core-split`)

- **What**: the sources moved, no code changed but `#include` paths:
  `core/src/core/{cpu,recomp,board,video,sound,platform,ui,tools}` (the shared
  core) and `src/games/daytona` (`d2_eeprom.h`, `d2_patches.h`, `dome.*`,
  `light_bake.*`, `hud_spread.*`, `force.*`, `drive.h`), `src/games/scud`
  (`scud_graft.*`, `scud_bowling.*`, `scenery_packs.*`, `course_pictures.*`).
  Cab603's own shell stays at `src/`: `main.cpp` (split in step 6),
  `net/` (linked play) and `version.h`.
- **CMake**: `core603_board` (was `m3_core` without the graft, bowling, link
  and version), `core603_video` (was `m3_video` without the dome, light
  bake, packs, HUD spread), `core603_ui` (was `cab603_ui` without course
  pictures), `cab603_game` (the game files, `src/net/`, `version.cpp`). The
  core still calls into the games (scene, `Model3`, front end, headless)
  until steps 2-5 put hooks between them, so `core603_board` and
  `cab603_game` link each other: a cycle CMake allows between static
  libraries (it repeats them on the link line). The binaries keep their
  names (`cab603`, `cab603_headless`, `cab603_tests`).
- **How it was done**: a script `git mv`ed each file and rewrote each
  quoted include by resolving it against the old tree and pointing at the
  file's new place (relative, as before); the docs' paths, the rules'
  globs and the guide's likewise from the same list.
- **Checked**: `regress.sh` all seven runs and both exactness checks
  passed against the recordings made before; `ctest`; `win_check.sh all`
  52 same, none different; the Android headless and app builds (their
  warnings the same code as before); the guide `--strict` and
  `check_sharing.py`; the drive probe built from the guide's command.
  Speed (as in the baseline above): the window 24.0 and 25.2 s for 4200
  frames (before 27.5 and 29.6), the game alone 12.9 s, 960x540 with
  bloom 11.0 ms a picture: no slower.

### The core split, step 2: board hooks (2026-12-20, branch `core-split`)

- **What**: `Model3` (core) holds nothing of Daytona's or Scud's. What a
  game adds to the board is a `BoardHooks` object
  (`core/src/core/board/board_hooks.h`) in `Model3::hooks`, set before `load()`;
  without one the board runs alone. Its calls: `patch_program` (after the
  ROMs are read; not with `M3_NO_PATCH`), `settings_written` and
  `make_single` (`single_if_new`'s EEPROM test and change), `sound_byte`
  (each byte the main CPU sends the sound boards, with the two before it),
  `add_music` and `add_effects` (on the sound thread, each line's samples,
  after the music boards and after that). `Profile::special` is now
  `extra` (the F10 dump's last part: the game's effects).
- **Daytona's side**: `src/games/daytona/d2_board.*`, `D2Board`: the VOCAL
  patch, `d2ee::valid` / `set_link_id(0)`, the announcer's course call
  (`course_call`), Scud's race tunes (`race_music`, `race_tune`) and SB's
  special cars' sound board (`special_sound`, `special_sounds`), moved
  unchanged out of `Model3`. `d2_attach(board)` sets it on every board
  Cab603 makes (the window, `cab603_headless`, the logo's and the course
  pictures' runs, the dome's two); `d2_board(board)` gives it to the graft
  and the shells.
- **Not yet hooks**: the graft's and bowling's per-frame calls are made by
  the shells (`main.cpp`, `headless.cpp`) after `run_frame`, not by
  `Model3`; they need the menus' state and move with the shell (step 6). A
  per-frame or after-DMA hook is added when something calls it. Left in
  the core for later steps: the DSB2's stream swap (`dsb.swap_*`, the
  graft's), `Config::load`'s 53C810 rule naming Scud's sets (step 7: done,
  now `romsets.json`'s `"scsi"`).
- **Checked**: `regress.sh` (log in `out/regress_step2.log`); the sound,
  which regress does not compare: `--wav` of a Scud MEDIUM race and an SB
  race with a special (regress's `scud_medium` and `sb_cat` scripts),
  4200 frames, byte-equal before and after; `ctest`; `win_check.sh all`
  52 same, none different; the Android headless and app builds (clang's
  `-Wmismatched-tags` caught the forward declaration `struct Model3`:
  it is a class); the window 23.7 and 26.1 s for 4200 frames (baseline
  27.5 and 29.6; step 1 24.0 and 25.2): no slower.

### The core split, step 3a: scene extras (the dome) (2026-12-20, branch `core-split`)

- **What**: the core's scene walk (`core/src/core/video/scene.cpp`) no longer
  tests PE's culling-RAM ranges nor chooses the dome's sections. A game
  adds to the walk through a `SceneExtras` object
  (`core/src/core/video/scene_extras.h`) in `Scene::extras`; without one the
  game's scene is drawn as it is. Its calls: `at_node` (each culling node
  of the frame's own memories outside culling-RAM statics: walk it,
  `Replace` it with the walk's substitute, or `Swap` it for a node in other
  memories; a per-walk `state` word is the game's) and `substitute` (once a
  walk, at the first replaced node: the camera's world place and world ->
  view matrix in; out the memories, the items, each a node, a matrix
  relative to the camera and its baked light or none, and the viewport's
  lighting from there on or none). The Walker's `draw_substitute` keeps the
  matrix stack, the memories switch, the siblings rule (`inject_depth`),
  the lighting put into the viewport and the flame lights before the items.
- **Daytona's side**: `DomePack` is a `SceneExtras` (`dome.h/.cpp`):
  `at_node` holds the BEGINNER course and fences rule (bit 0 of the state:
  the course met; fences not in the cars' viewport) and the HUD map swap
  (`PE_MAP_NODE` for a Scud pack's `map_node`); `substitute` holds
  `choose`, `board_now`, the sky's x scroll, `light_here`, the sections
  (left out: `objects_hide`'s; no baked light for `SCUD_MEDIUM_HEAD`) and
  then `RaceExtras::objects`. The shells set `extras` with `dome` (`main.cpp`,
  `headless.cpp`).
- **Not yet behind it** (steps 3b, 3c): SB's toys, the player's toy and
  shadow, `car_tops` (the cars' viewports), the probes' light
  (`pack_lit`), flame lights and `RaceExtras::objects` themselves still read
  `Scene::dome`; `PE_MAP_NODE`'s `course_map` flag and the select
  screens' blue corners stay for the layout step (4).
- **Checked**: `regress.sh` all passed (pe, dome, scud_medium, sb, sb_cat,
  bote, scudplus; exactness); `ctest`; `win_check.sh all` 52 same, none
  different; the Android headless and app builds; the window 23.8 and
  28.0 s for 4200 frames (baseline 27.5 and 29.6): no slower.

### The core split, step 3b: the cars' nodes (toys, the special cars' camera, the car shadow) (2026-12-20, branch `core-split`)

- **What**: the core's walk no longer holds SUPER BEGINNER's toys, the
  special cars' camera, the cars' viewports (`car_tops`) or the player's
  car shadow, and `Scene` no longer holds the board's per-picture inputs
  for them (`objects`, `objects_hide`, `toy_cars`, `toy_lifts`,
  `player_toy`, `player_toy_goal`, `player_boost`, `board_*`,
  `player_car`; `scene.h` no longer includes `scud_bowling.h`);
  `scene_car_shadow` is gone from the core. New in `scene_extras.h`:
  - `begin(picture)`: once a build, first; `picture` is the core's count of
    builds (every build, with or without extras; also the flames'
    flicker clock).
  - `viewport_begin(pri, eye)`: after the viewport's coordinate system is
    made; the game may move the eye (its row 3).
  - `at_car_node(CarNode, SceneDraw&)` -> `Walk` / `Hide`: each display-list
    node at depth 2 of the frame's own memories (not recording), with its
    matrix on the stack and the probe light set, before its children.
    `CarNode`: address, word 0, child, matrix index, the viewport's first
    node, its own matrix (from the table or a translation alone,
    `placed` / `moved_only`), its parent (the stack below), the memories'
    VROM. `after_car_node(CarNode, vertices, SceneDraw&)`: after the node
    was walked (texture offset and static flag put back, probe light not
    yet).
  - `viewport_end(SceneDraw&)`: after the viewport's nodes, at node depth 2.
  - `NodeAsk::cars_viewport` is gone; `NodeAsk::top` (the viewport's first
    node) lets the game work it out.
  - `SceneDraw` (the walk as a hook sees it; `WalkDraw` in `scene.cpp`):
    `top()`, `top_view()` (its translation through the coordinate system),
    `coord()`, `scene()`, `room()`, `push(rel, base)` / `pop()`, and
    `draw(mem, node, rel, key_salt, alone)`: a node walked in other
    memories (or the frame's) at `rel` times the top, `key_salt` XORed
    into its models' keys (smoothing), `alone`: its siblings not followed.
    Matrices given as 12 floats are rebuilt as `load_matrix` builds them,
    and every product is the core's own `mul`, so the pictures are the
    same bit for bit.
- `Scene::extras` is now `std::shared_ptr<SceneExtras>`: the game's object
  for that picture, kept with the scene (the window's pool reuses it).
- **Daytona's side**: `src/games/daytona/race_extras.{h,cpp}`. `RaceExtras`
  (a scene's): the pack (`Scene::dome`), the board's inputs above, and
  the hooks, holding the moved code unchanged in order: the cars'
  viewport record, the shadow learnt from the AI cars and drawn after the
  player's body (`push` the flattened matrix on the parent, `draw` the
  shadow node with its siblings), the toys' body test, `draw_toy` (parts
  `alone`, salt `(car + 1) x 0x2545F4914F6CDD1D` as before), the toys kept
  (`viewport_end`), the special cars' camera (`viewport_begin`).
  `RaceState` (one per window / headless run): the toys' memos, the
  player's toy place, `car_tops` (after a picture without extras both rows
  are cleared, as the core's shift did), the cat's distance, the learnt
  shadow, `car_shadow` (the setting, atomic: set from the window's
  thread). `race_extras(Scene&)` makes or finds a scene's object.
  `DomePack` is no longer a `SceneExtras`: `at_node(ask, cars_viewport)`
  and `substitute(scene, race_extras, ...)` (objects and the lap board
  from it). The shells (`main.cpp`, `headless.cpp`, with `--from-3d` and
  `M3_PLAYER_CAR`) set the extras on every Daytona picture, with or
  without a pack (the car shadow needs no pack).
- `M3_PRINT_TOY_NEAR` now lists depth-2 nodes only (it went deeper
  before); `M3_PRINT_TOY_WORDS` reads the pack's culling RAM itself.
  `--variants` shots have no extras (no car shadow), as they had no dome.
- **Checked**: `regress.sh` all passed (pe, dome, scud_medium, sb, sb_cat,
  bote, scudplus; exactness); the car shadow (`--car-shadow`, pe, sb and
  dome to frame 4200, five shots each) identical to the build before; the
  shadow drawn (pe frame 4200 differs from the run without it); `ctest`;
  `win_check.sh all` 52 same, none different; the Android headless and app
  builds; the window 22.5 and 27.0 s for 4200 frames (3a: 23.8 and 28.0): no
  slower.

### The core split, step 3c: the pack's light (2026-12-20, branch `core-split`)

- **What**: the core's walk (`scene.cpp`, `scene.h`) no longer includes
  anything of Daytona's: the light along the track, the flame lights, the
  scenery's baked light, the bake walks, the sky's scroll, the HUD map's
  node and the select screens' blue corners left it. Gone from `Scene`:
  `dome`, `dome_hold`, `dome_drawn` (unread), `sky_x`, `corners_blue`,
  `car_corners_blue`; gone from the core: `scene_baked_light`,
  `scene_flame_light`. New in `scene_extras.h`:
  - `viewport_light(pri, ViewportLight&)`: at the start of each viewport
    (where `pack_lit` was worked out). `lit`: the game lights its cars
    and gives it point lights; `self`: the scale on the frame's own
    self-lit see-through polygons (smoke, spray; was `probe_self`).
  - `lights(wv, pri, out)`: a lit viewport's point lights, asked once at
    the first world -> view matrix met (a placed car's parent, or the
    substitute's camera; the coordinate system in it), 8 floats each. The
    core keeps the once-a-viewport rule, the same-matrix reuse (`last_wv`)
    and the per-polygon reach mask (at most 32).
  - `car_light(CarNode, sun, amb)`: a lit viewport's placed car node,
    after its point lights and before `at_car_node`; the scales stay on
    below it and are put back after (as before).
  - `Substitute::scales`: 512 floats, the baked bytes (sun, sky) to the
    sun's and the ambient's scales (`[b]`, `[256 + b]`), in place of the
    core's per-vertex `scenery_scales` call. Its two halves depend on one
    byte each, and the table is made with the same sums (`-ffp-contract=off`),
    so the shades are the same bit for bit.
  - `substitute` lost its `baked_light` argument (the game knows it).
  - The core's `walk_node(mem, node, m12, scene, bake)` (`scene.h`): one
    node walked alone at a world matrix, both sides of every polygon,
    `full_light` off, its vertices (and with `bake` its 16-float polygon
    records). `pack_polys`, `pack_flames` and `pack_triangles` moved to
    `light_bake.cpp` on it (they read Scud's node ranges).
  - `Scene::map_node` (the shells set `PE_MAP_NODE`: the viewport holding
    it is the course map, flipped about its middle in a mirrored race) and
    `Scene::recolour` (VROM model -> colour: the shells add
    `PE_SELECT_CORNERS` / `PE_CAR_CORNERS` blue when the dome is chosen / a
    special car asked): data the game fills, in place of Daytona's
    addresses in the walk (planned for step 4, done here to drop `dome.h`).
- **Daytona's side** (`race_extras.*`): `RaceExtras` gains `pack_hold` (the
  window's shared pointer, was `Scene::dome_hold`), `sky_x` (written by
  `DomePack::substitute`, reset in `begin`; the shells read it through
  `race_extras(const Scene&)`, null when a scene has no extras), and the
  hooks holding the moved code: `viewport_light` (Scud pack with its own
  light and probes, "Baked light" on, below the HUD; `self` from the
  probe at `DomePack::nearest`), `car_light` (`probe_at`, `M3_PRINT_PROBE`),
  `lights` (the flames, `M3_FLAME_R` / `_I` / `_MAX`, the flicker on
  `RaceState::picture`, which is the core's build count). `RaceState`
  gains `baked_light` / `flame_light` (atomic, set as `car_shadow`; copied
  in `begin`). `probe_floor`, `probe_fill`, `scenery_scales` and the table
  (`baked_scales`) are Daytona's now. `M3_PRINT_FLAMES`'s viewport line
  gives the priority only.
- Still in the core and Daytona's (later steps): `vk_renderer`'s
  `hud_spread.h` (step 4); `headless.cpp`, `settings.h`, `prepare.cpp`,
  `logo.cpp` (steps 5-6).
- **Checked**: `regress.sh` all passed (pe, dome, scud_medium, sb, sb_cat,
  bote, scudplus; exactness); the new build against the old, `--gpu`
  shots compared byte for byte (all the same): MEDIUM to frame 4200 as it
  is, with `--no-flame-light` (the flames light frame 3300: that shot
  differs from the default run), `--no-baked-light`, `--mirror`; the dome
  and SB's special-car select to 2100; the dome's blue corners (VIEW held
  at the select, frame 1700: 1752 blue pixels); `ctest`; `win_check.sh
  all` 52 same, none different; the Android headless and app builds; the
  guide (`--strict`, `check_guide.py`); the window 23.8 and 25.5 s for
  4200 frames (3b: 22.5 and 27.0): no slower.

### The core split, step 4: the renderer's layout hook (2026-12-20, branch `core-split`)

- **What**: `vk_renderer.*` no longer includes anything of the games: the
  core knows plain widescreen only (full-screen viewports fill the width;
  the above layer 4:3 in the middle unless `cover_sides` finds it covers
  the picture: moved, unchanged, from `hud_spread.cpp` to the core's
  `core/src/core/video/wide_layout.cpp`). A game's own rules come through
  `struct WideLayout` (`wide_layout.h`), one per renderer, owned by it
  (`VkRenderer::set_layout`), asked per frame, never per polygon:
  - `frame(scene, layer_w)`: once a frame, when widescreen, the setting on
    and the layers wider than 496: is this picture laid out the game's
    way? false: plain widescreen (`cover_sides` when the layers change).
  - `layers(scene, above, overlay, layer_w, moving_rows)`: when the 2D
    layers were redrawn, after `frame()` whatever it answered (so a debug
    print can show both answers); when it said true it rewrites `above`
    (then drawn its whole width) and lays out the game's own overlay (or
    null) before the core lays it over `above`.
  - `viewport_shifts(scene, side, shift)`: after `frame()` said true, per
    viewport its shift in arcade pixels.
- **Renamed**: `RenderSettings::hud_spread` -> `game_layout` (the game's
  layout used; the window on, `M3_NO_SPREAD` off, the title picture off).
  Gone from the renderer: `select_pieces` (now `HudSpread`'s).
- **Daytona's side** (`hud_spread.*`): `class HudSpread : WideLayout`
  holds `race`, `select_k` and the select's pieces; `frame` is the old
  `hud_race` / `hud_select` + `select_spread_factor`, `layers` the old
  select / race layer spread and the overlay's (SB's bowling, in a race
  only), with the `M3_PRINT_SPREAD` line, `viewport_shifts` the old
  `select_spread` / `hud_viewport_shifts`. The window (`main.cpp`, after
  `gpu.init`) and `cab603_headless` set one; the title picture's capture
  runs with `game_layout` off, as before.
- **Checked**: old and new `cab603_headless` with `--wide --gpu 896x384`
  (and one 1366x384), 13 shots each from frame 600 to 4200 (attract,
  selects, race): PE, PE with `M3_NO_SPREAD`, SB, SB's special-car select,
  MEDIUM, BotE, Scud Race: 104 pictures byte equal; SB's select held to
  2100: 18 more equal, 14 frames spread at k 1.56; the `M3_PRINT_SPREAD`
  lines the same. `regress.sh` all passed (with exactness); `ctest`;
  `win_check.sh all` 52 same, none different; the Android headless and
  app builds; the window 24.7 and 26.4 s for 4200 frames (3c: 23.8 and
  25.5; 3a: 23.8 and 28.0): within run-to-run spread.

### The core split, step 5a: the settings file's game lines (2026-12-21, branch `core-split`)

Step 5 (the front end) is split in three: **5a** the settings (this),
**5b** PREPARE's jobs and the logo's board (`prepare.cpp`, `logo.cpp` still
name the dome, Scud's packs and pictures, `d2_attach` and `d2ee`), **5c**
the pages, itself in three: **5c1** the arcade look's parameters, **5c2**
`frontend.cpp`'s Game-options and Cab603's settings rows, **5c3** Scud's
course select and the link pages.

- **What**: `core/src/core/ui/settings.h` no longer includes `d2_eeprom.h`.
  `ui::Settings` keeps the core's lines (display, volumes, `max_aspect`,
  `menu_colours`, the input lines, `gpu_driver`, the bindings and `game`,
  the game played). A game's own lines come through `struct ui::GameLines`
  (`load_line(key, text, v)`: false when not one of its; `save_lines(FILE*)`),
  passed to each call: `Settings::load(path, GameLines*)`, `save(path, const
  GameLines*)` (no pointer kept, so `Settings` copies stay plain values).
  `load` hands it every line the core does not know; `save` writes its lines
  after the core's and before the controls.
- **Cab603's lines**: `cab::Options` (`src/games/cab_settings.*`, in
  `cab603_game`): `beginner`, `scud_courses`, `scud_start`, `car_shadow`,
  `baked_light`, `flame_light`, `menu_music`, `scud_menu_music`, `link_port`,
  `link_address`, Daytona's arcade settings (`difficulty`, `laps_*`, ...,
  `game_known`) and Scud's (`scud_*`, `scud_known`); keys, defaults, clamps
  and comments as before. `main.cpp` owns one beside `settings`;
  `FrontEnd::init(Settings*, cab::Options*)` (`FrontEnd::options`).
- **The one crossing left in the settings**: `frontend.cpp` includes
  `games/cab_settings.h` for its rows until 5c registers them.
- **The file**: the same keys and values; only their order changed (the
  game's lines now together, after the core's, before the controls). An old file loads
  the same: `save/settings.ini` loaded and saved by the old and the new window,
  `grep -v '^#' | sort` equal (91 lines).
- **Checked**: `ctest` (the settings round trip now through `cab::Options`
  too, with the arcade's and Scud's settings, and a load without the game's
  lines); `regress.sh` passed (with exactness); the window's main menu,
  Settings (top and the light rows), Game options and Controls for Daytona
  and Scud, old vs new: equal (two title-time shots 0 pixels apart at 2%
  fuzz, the rest byte equal); `win_check.sh all` 52 same, none different; the Android headless and app builds.

### The core split, step 5b: PREPARE's jobs and the logo's board (2026-12-21, branch `core-split`)

- **What**: `core/src/core/ui/prepare.*` and `logo.cpp` include no game. The
  Preparer keeps its own job, each game's logo run (with the arcade look's
  font and title picture); everything else is registered by the game:
  - `ui::PrepareJob{key, name, when, thread, needed, run}`: made on a
    thread of its own after the first game's pieces (`wait_first`), once a
    run, when `add()` is given `when` (a set or a tag); `run(err, progress)`
    prints its own lines;
  - `ui::PrepareGroup{when, missing, show, start, count, row}`: rows made
    elsewhere (Scud's packs on `SceneryPacks`' makers); `show` at `add()`
    decides whether its rows appear (some made now), `missing` is what the
    Courses pop-up asks (failed packs not counted), as `scud_missing` did;
  - `Preparer::add(sets, tags)` (was `add(sets, bool scud)`), `missing(tag)`
    (was `scud_missing()`), `title` (the games' names on the rows),
    `source_sets` (sets with no logo of their own: `daytona2`), `logo_board`.
- **The logo's board**: `run_to_logo(const LogoBoard&, ...)`;
  `LogoBoard{attach, first_boot}`: `attach` before the load (Cab603's:
  `d2_attach`), `first_boot` after 400 frames of a new EEPROM (Cab603's:
  `d2ee::valid`, then LINK ID SINGLE), then power on again; empty: no first
  boot. `cab::logo_board()` gives Cab603's; `cab603_headless --arcade-pieces`
  passes it too.
- **Cab603's**: `src/games/cab_prepare.*`: `cab::add_prepare_jobs(prep,
  data_root, packs, {dome_load, dome_ready, pictures_made})` registers the
  dome (when `daytona2`), the course pictures and the packs' group (when
  `cab::SCUD_COURSES`, "scud courses"), the logo board, the titles and
  `source_sets`. `pictures_new` moved from the Preparer to `main.cpp`.
- **Same order of rows as before**: per set, its logo then its jobs (the
  dome after `daytona2`, last of the sets); then the tags' jobs, then their
  groups. The packs still start at `add()` without waiting for the first
  game's pieces (as before).
- **Checked**: `ctest`; `--arcade-pieces` for `dayto2pe` and `scudplus`:
  `font.png` and `title.scene` byte equal to `data/<set>/`'s (made by the old
  code); the first start in a fresh folder (the three zips, `scud_courses = 1`,
  `M3_UI_SHOTS_PREPARE=25,70,200`) old vs new: the same eight rows in the
  same order and states, every job made (logos, fonts, title pictures, the
  dome, the course pictures, the packs going); `regress.sh` passed (with
  exactness); `win_check.sh` 52 same, none different; the Android headless
  and app builds.
- **Seen, not from this step**: with eight rows PREPARE's list draws the
  first rows small and the top one is cut off (the old build the same).

### The core split, step 5c1: the arcade look's parameters (2026-12-21, branch `core-split`)

- **What**: the facts the arcade look takes from a game's attract are data
  the game registers: `ui::ArcadeLook` (`core/src/core/ui/arcade_look.*`):
  `logo_frame`, `logo_version`, `logo_3d`, `font_base`, `title_frame`,
  `title_centre_x`, `title_plain`; `ui::set_arcade_look(set, look)` at
  start-up (a plain map, written before any thread, read-only after),
  `ui::arcade_look(set)` (a set not registered: the defaults, nothing made:
  no logo, font or title picture).
- **The old names stay** as one-line wrappers over it (`logo_frame`,
  `logo_version`, `logo_is_3d` in `logo.h`; `game_font_base`,
  `has_game_font` in `game_font.h`; `title_frame`, `title_centre_x`,
  `title_plain` in `title_picture.h`), so their callers did not change.
  `LOGO_FRAME` / `SCUD_LOGO_FRAME` are gone. No set is named in
  `core/src/core/ui/*.h` now but `frontend.h` (5c3) and `settings.h`'s
  default `game`.
- **Cab603's**: `cab::register_arcade_looks()` (`src/games/cab_prepare.*`),
  first thing in `main.cpp`'s and `cab603_headless`'s `main`: `dayto2pe`
  4400, version 1, 3D, font 0x1e60, title 1990 at 0.568; `daytona2` 4400,
  version 1, 3D, no font, no title picture; `scudplus` 4300, version 2,
  tile layers, font 0x0130, title 1970 at 0.5, plain. The same values as before.
- **Checked**: `ctest` (a new `arcade_look` test: nothing known before the
  registration, Cab603's values after); `--arcade-pieces` for `dayto2pe` and
  `scudplus`: `font.png` and `title.scene` byte equal to `data/<set>/`'s;
  `--logo` for both, old binary vs new: byte equal; the window's title and main menu for both games, old vs
  new: the menus 0 pixels apart, the titles only in the version line;
  `regress.sh` passed (with exactness); `win_check.sh all` 52 same, none
  different; the Android headless and app builds.

### The core split, step 5c2: the game's rows in the menus (2026-12-21, branch `core-split`)

- **What**: `core/src/core/ui/frontend.cpp` includes no game and names none of
  Cab603's options. A game gives its rows through `ui::GameRows`
  (`frontend.h`), set by `FrontEnd::init(Settings*, GameRows*)`
  (`FrontEnd::rows`; `FrontEnd::options` is gone):
  - `rows(Slot, set, games, out)`: `GameRow{label, hint, kind, id, action}`
    for `Slot::Display` (Settings, after Smooth motion), `Slot::Sound`
    (after Effects) and `Slot::Arcade` (the whole Game options page; a row
    with `id < 0` is its Back). The core's lists hold `SLOT` rows there,
    filled by `FrontEnd::expand`; `rows_key` says when the game's rows
    change (the lists are kept until then);
  - `value_text`, `toggle`, `activate(set, id, action, dir)` (a CHOICE's
    `dir` already from the mouse's side, never 0; `FrontEnd::choice_dir`);
  - the main menu: `free_play(set)` (Play's line), `choices(games)`
    (`GameChoice{set, title, help, tag, ask}`), `chosen`, `choose`; an
    entry with `ask` opens the Courses pop-up when `scud_needs_prep`, whose
    OK chooses it;
  - until 5c3: `link_address()`, `link_port()`, `course_laps(n)` (the
    Link play page, our course select).
  - The row kinds are `GameRow::Kind` (`using enum` inside `FrontEnd`);
    a game row is the core's `GAME_OWN` item with the game's id in `game_id`.
- **Cab603's**: `cab::Rows` (`src/games/cab_rows.*`) over `cab::Options`:
  Car shadow, Baked light, Flame light, Menu music (Scud's tunes and
  Daytona's order), Daytona's and Scud's Game options (Beginner course,
  Scud start with Scud's ROMs and Daytona USA 2 + Scud), the Game's entries
  (the games made, then Daytona USA 2 + Scud, `tag` 1, `ask`) and their
  help texts; the free-play coin memories. Texts and steps as before.
- **A trap found**: an `Id` named `GAME_ROW` hid the canvas's font size
  `ui::GAME_ROW` (`GameSize`, `canvas.h`) inside `frontend.cpp`: every game-font row was drawn
  at the wrong size (it compiled cleanly). New ids must not reuse the
  canvas's names.
- **Checked**: `ctest`; the window by script, old binary vs new, for
  Daytona, Scud and Daytona USA 2 + Scud (27 shots: Settings at the top,
  Car shadow toggled, Menu music stepped, Game options with Scud start and
  Free play changed, the main menu's Game stepped): 0 pixels apart, the
  saved `settings.ini` equal; the Courses pop-up (`M3_UI_ASK=1`) and its
  OK: equal (one shot during the menu's fade-in 0.2% apart), `scud_courses = 1`
  saved by both; `regress.sh`; `win_check.sh all`; the Android headless
  and app builds.

### The core split, step 5c3: the course select and the link pages leave the core (2026-12-21, branch `core-split`)

- **What**: `core/src/core/ui/frontend.*` names no game: no Scud course, no
  link, no `is_scud()`. What is left of Cab603 there is the app's own
  identity (the ROMs page's zip names, the credits, the footer and the
  title's "CAB603 version" line): phase 1 step 6, the shell.
- **A game's own screen over its board**: `ui::GameScreen` (`update(in,
  t_screen, dt)`, `draw(canvas, pad_hints)`), shown by
  `FrontEnd::show_screen` (screen `OWN_SCREEN`, `on_game_screen()`); the
  front end draws the background when no game is under it and nothing
  else. Cab603's is `cab::CourseSelect` (`src/games/scud/course_select.*`):
  `draw_scud_select`, `update_courses`, `course_wheel`, `courses_left`,
  `select_anim` and the `course*` members moved as they were; laps from
  `cab::Options`. The pick keeps its one-frame wait (before, a closing
  fade of 0 s): picked at one update, `CourseChosen` at the next, then
  `course_held`.
- **A game's own pages**: `GameRows::page_count` / `page(p)` (`GamePage`:
  Outfit title, the capitals of the tab and the arcade look, `parent`
  page, `opener` row, `tab`), `page_rows(p)` (every frame, as the ROMs
  screen), `page_back(p)`, `page_shown(p)` (opened from its row or tab),
  `edit_text(id)` (an `EDIT` row's text). The core's screens `GAME_PAGE +
  p` go through the same stack, tabs, titles and arcade look as its own
  pages: `root_page` / `opens` find the main menu's row; Back selects the
  `opener` again. A row press may move: `activate(..., PageMove&)` (`open`
  a page, `back`, `fade` as Play does, `edit` a text). A `GameRow` with
  `lit` is drawn in the accent colour (Link play's first line). The main
  menu's Link play row is the game's (`Slot::Main`, after Play).
  From the shell: `show_page(p)` (with its parents under it; was
  `show_link`), `fade_out(r)` (was `link_go`), `page_on()`.
  Cab603's: `cab::Rows` (`src/games/cab_link_pages.cpp`): Link play and
  the lobby with their texts as before; `LinkView`, `notice`,
  `join_address` / `join_port` moved into `cab::Rows`.
- **Requests**: `LinkHost`, `LinkJoin`, `LinkStart`, `LinkLeave`,
  `CourseChosen` and `ScudAccept` are one `Request::Game`; the code is in
  `cab::Asks` (`src/games/cab_asks.h`, shared by `cab::Rows` and
  `cab::CourseSelect`), taken by `main.cpp`'s switch. The closing fade
  keeps its length and whether the music fades (`out_dur`, `out_music`)
  instead of testing which request it is: the same values as before.
- **The Courses pop-up**: `GameChoice::ask` is set by `cab::Rows` only
  when Scud's packs are missing (`Rows::scud_needs_prep`,
  `scud_prep_minutes`, from `main.cpp`); its words from
  `GameRows::ask_text` (Outfit: the heading and three lines; the arcade
  look: the heading in capitals, the lines joined and wrapped: the same
  text as before); OK is `ask_accept`. `GameRows::names(set)`: the title's
  name and copyright years where no logo is made. The pause menu's
  "THE LINKED RACE GOES ON" is `FrontEnd::pause_note`, set by `main.cpp`.
- **Checked**: `ctest`; the menu gate of 5c2 (27 shots, Daytona, Scud,
  both): 0 pixels, `settings.ini` equal; Link play by script (typing an
  address, Esc, a failed join and its notice, hosting, Leave, the tabs):
  equal but for the version line (the build number); the Courses pop-up
  and its OK: 0 pixels; our select at the arcade's pace (stepping, START
  held: maps mirrored, a mirrored pick, "course decided") matching the old
  build (only PE's own animated panel icon differs, wall-clock timing);
  two linked windows: host, join, the host's start reaching the joiner,
  the pause note; `regress.sh` (with exactness); `win_check.sh all`; the
  Android headless and app builds. Not checked: the Outfit look of the
  link pages (used only before the game's font is made).

### The core split, step 6a: the shell's pieces leave `main.cpp` (2026-12-21, branch `core-split`)

- **What**: the first of three parts of step 6 (plan: `local/plans/CORE_SPLIT_STEP6.md`;
  6b the `app::GameModule` interface and `app::run`, 6c the headless runner).
  Pieces of the window's shell moved out of `src/main.cpp` (2797 -> 2321
  lines) into `core/src/core/app/`, as they were, Cab603's words passed in:
  - `window.*` (`app::Window`): `SDL_Init`, the window, the renderer and
    its surface (`make_surface`, Android's own window), Android's GPU
    driver trial (`drivers/trying`, `driver_drew`), the app's away watch
    (`in_background`, `away_hold`, `came_back`: static members, set by
    the event watch); `native_lib_dir`. The title comes from `main.cpp`;
    `set_layout(HudSpread)` is called after `open` (before: between the
    renderer's start and the surface; it only keeps the object).
  - `roms_screen.*` (`app::RomsImport`): the import job, roms/ and the
    chosen or dropped zips (`drop`), the file dialog, the screen's rows;
    a set's row title and its "(scud.zip?)" are the game's (`Names`).
  - `zip_copy.h` (`app::ZipCopy`), `ui_script.h` (`app::UiScript`:
    `M3_UI_SCRIPT`, `M3_UI_SHOTS`), `slow_log.h` (`app::SlowLog`),
    `scene_worker.h` (`app::SceneWorker`: the scene thread, its mailbox
    and the Real3D copies; `M3_SCENE_INLINE` read in its constructor; its
    build time now by `steady_clock`, only a statistic).
  - CMake: `window.cpp`, `roms_screen.cpp` in `CAB603_SRCS`; `cab603`
    gets `src/` as an include folder. A `core603_app` target comes with 6b.
- **Checked**: `ctest`; the menu gate (27 shots, three configs): 0 pixels,
  `settings.ini` equal; the first start's ROMs screen (`M3_UI_SHOTS_ROMS`,
  an empty HOME): 0 pixels, the logo made; three window races by `--press`
  (BEGINNER, Scud course 3, SB with its pack) looked at beside the old
  build's (unthrottled shots land on neighbouring frames: not compared by
  pixel); `regress.sh` with exactness; `win_check.sh all`; the Android
  headless and app builds (the Android path of `window.cpp` compiled).
  Not checked: the Android app run on a phone (away and back, a driver).

### The core split, step 6b: `app::GameModule` and `app::run` (2026-12-21, branch `core-split`)

- **What**: the second of step 6's three parts (plan
  `local/plans/CORE_SPLIT_STEP6.md`). `main()`'s body is the core's
  `app::run(GameModule&, argc, argv)` (`core/src/core/app/run.cpp`, CMake
  `core603_app`, with `window.cpp`, `roms_screen.cpp`, `controls.cpp`,
  `force.cpp`, `state_dump.cpp`, `pop.cpp` and SDL); `src/main.cpp` is 13
  lines: `app::run` with a `cab::Module` (made with `new`, never freed: the
  dome's loader and the Preparer's makers may outlive `run`). The core's
  shell names no game but in comments.
- **The interface** (`core/src/core/app/game_module.h`): `app::GameModule`, its
  hooks grouped by the thread that calls them, each per frame or per
  event: identity (`name`, `version`, `sets` = the Game row, `prepare_sets`,
  `window_title`, `roms_title` / `roms_hint`, `usage`, `arg`: `--drive` is
  the game's); set-up (`register_looks`, `lines`, `rows`, `wide_layout`,
  `render_flags`, `prepare` = PREPARE's jobs, `prepare_tags`,
  `prep_looked`, `attach`, `save_moved`, `board_ready`, `stop`); the board's
  life on the game thread (`link`, `before_restart`, `set_loaded`,
  `eeprom_in`, `link_start`, `music`, `hold`, `booted`, `fast`, `inputs`,
  `after_frame`, `scene`, `slow_status`, `numbers`, `dump_state` / `dump`,
  `audio`, `sheets`, `new_extra` / `publish`); the picture (`layers_key`,
  `below`, `above`, `overlay`, `graft_sheets`); the main thread
  (`frame_start`, `frame_input`, `screen_input`, `request`,
  `settings_changed`, `arcade_changed`, `game_chosen`, `game_changed`,
  `quit_to_menu`, `pad_racing`, `pad_selecting`). `app::Shell` is what
  the shell lends them (front end, canvas, settings, Preparer, board,
  mode, restart; save folders, audio, `enter_game`, `show_screen`,
  `to_menu`, `change_game`, `prep_add` / `prep_view`, the clock), made
  before the board's first load. Modes: `MENU, GAME, PAUSED, SCREEN`
  (`COURSES` renamed: a game's `ui::GameScreen` over its running board).
  `app::Link` (`NONE, STARTING, LINKED, ENDING`) is all the shell knows of
  linked play: LINKED runs on under the pause, the PREPARE hold and the
  app away; only NONE saves the EEPROM and runs the boot fast.
- **What a frame carries**: the triple buffer's slots hold the game's
  `app::FrameExtra` (one each, made once by `new_extra`, filled by
  `publish`; Cab603's: the bowling HUD and the car select's map badge);
  the game's tile changes (`layers_off`, `cut`) go straight into the
  slot's `TileMem`. The renderer's sheet pages 2-3 come from
  `graft_sheets` (an owner pointer and a `shared_ptr<const void>` hold).
- **Cab603's** (`cab::Module`): `src/games/cab_module.{h,cpp}` (identity,
  set-up, our course select's flow, the requests: `cab::Asks`),
  `cab_race.cpp` (the menus' music boards, the select's hold, Scud's
  graft, the bowling, the dome's choice, the scene's additions, the
  carried tune and mirrored sound, the course map in the sheets' copy,
  `publish`, the picture hooks), `cab_link.cpp` (the lobby's news, the
  link set up at a restart). The statics of before (the dome, the menus'
  DSBs) are the module's static members; the game thread's function
  statics (the select timer's, the toys' last places, the map patched)
  its members.
- **Changed on the way**: `force.*` (pads and wheels' force feedback,
  no game in it) moved from `src/games/daytona/` to `core/src/core/ui/`. The
  state dump's `game.txt`: the state line's game part is the module's
  (`dump_state`), the Scud packs and the scene's objects / toy cars on
  lines of their own (`dump`); window mode 3 reads "the game's screen".
  The restart calls `single_if_new` without Daytona's EEPROM test (it
  makes the same test through the board's hooks). `--help` lists the
  game's options after the core's.
  The game-screen hook takes plain values (the wheel's place, the
  accelerator, START), not `ui::Controls`: `cab603_game` stays free of SDL
  (the Windows build has no SDL headers there).
- **Checked** (old binaries `out/old6/`, the gate scripts in the
  maintainer's notes): `ctest`; the menu gate (27 shots, Daytona, Scud,
  both): 0 pixels, `settings.ini` equal; the Courses pop-up, Cancel and
  OK (`M3_UI_ASK`): 0 pixels, `settings.ini` equal, the board switched
  back to Daytona; old and new side by side, timing apart: our select at
  the arcade's pace (stepping, START held: maps mirrored, the mirrored
  pick, "course decided", the car select), a Scud course through it with
  the autopilot, SUPER BEGINNER (pins, score, sky, toys), a dome race by
  keys (F7 at the select), a Scud Race Plus select; two linked windows
  (lobby, cabinets 1 and 2 of 2, the host's pause note, the joiner racing
  on); `regress.sh` with exactness; `win_check.sh all`; the Android
  headless and app builds. The laptop's frame times are unchanged (the
  dome run at the arcade's pace, 3800 frames: board 16.7 s old, 16.9 s
  new; renderer 43.1 s, 43.5 s; no frames late in either). Not checked:
  the Android app on a phone. The first start's ROMs screen (an empty
  HOME, `M3_UI_SHOTS_ROMS`): 0 pixels, the logo made in both.

### The core split, step 6c: `app::headless` and Cab603's `HeadlessGame` (2026-12-21, branch `core-split`)

- **What**: the last of step 6's three parts (plan
  `local/plans/CORE_SPLIT_STEP6.md`). `cab603_headless`'s body is the core's
  `app::headless(GameModule&, argc, argv)` (`core/src/core/tools/headless.cpp`,
  declared in `core/src/core/app/headless.h`); its `main` is
  `src/headless_main.cpp` (a `cab::Module`, as the window's). The core's
  tool names no game: `--version` prints `name()` and `version()`, the
  board's hooks come from `GameModule::attach`, the new-EEPROM first boot
  asks the board's hooks (`settings_written`, as the window's restart),
  the widescreen layout is `wide_layout()`, `--arcade-pieces` runs the
  game's logo board.
- **The interface**: `app::HeadlessGame` (`headless.h`), the game's part
  of the tool, from `GameModule::headless()` (null: the board alone, a
  stand-in with no hooks). Hooks in the tool's own order, so the recorded
  runs stay byte-equal: `usage`, `arg` (the game's options), `job` (a
  maker or check in place of a run; -1 goes on), `before_power` (settings
  poked, the link gathered), `start` (packs into the scenes and the
  renderer's graft sheets, before the renderer starts), `inputs` (after
  the scripted presses), `after_frame`, `scene` (before the build),
  `from_3d` (a `.pic`'s scene before its build), `below` and `overlay`
  (a `--gpu` shot's layers), `logo_board`.
- **Cab603's** (`cab::Headless`, `src/games/cab_headless.{h,cpp}`, a member
  of `cab::Module`): `--dome`, `--dome-outdoor`, `--make-dome`,
  `--scenery`, `--make-scenery`, `--scud-course` with `--mirror`,
  `--scud-rolling`, `--scud-course-off`, `--scud-graft`,
  `--course-pictures`, `--link` / `--link-port` / `--link-count`
  (`start_link`), `--drive`, `--car-shadow`, `--no-baked-light`,
  `--no-flame-light`, and the game's debug switches (`M3_GAME_SETTINGS`,
  `M3_EEPROM_POKE`, `M3_PACK_*`, `M3_PRINT_TILE`, `M3_PRINT_BLINK`,
  `M3_PRINT_MODE`, `M3_PRINT_CLOSE`, `M3_RECORD_TEST`, `M3_PLAYER_CAR`,
  `M3_NO_TOYS`, `M3_NO_BOWLING`, `M3_PE_LIGHT`, `M3_PACK_IN`,
  `M3_DRIVE_EVERY`). The `.pic` file's reader and writer are the core's
  `core/src/core/tools/picture_file.h` (`m3::dump_picture`, `load_picture`; the
  pack makers' `M3_PACK_DUMP` uses them too). The window's `--drive` stays
  `cab::Module::arg`'s.
- **Checked** (old binary `out/old6c/`): `ctest`; `regress.sh` with
  exactness (all seven runs, PASSED); old and new byte-equal: an SB race
  with the graft to frame 3200 (log, shot, `.pic`, EEPROM), `--from-3d`
  with `M3_RECORD_TEST=pe` (log and picture), `--scud-graft 2`'s ROM, two
  linked headless runs (host and joiner's RAM at frame 1500),
  `--course-pictures` (ten files), `--arcade-pieces` (font and title);
  `win_check.sh all`; the Android headless build (not run: no phone on
  adb).

### The core split, step 7: the import reads the game's sets (2026-12-21, branch `core-split`)

- **What** (plan `local/plans/CORE_SPLIT_STEP7.md`): the core names no
  set. Three things did: the import read Cab603's table built into
  `core603_board`; `Config::load` chose the 53C810's address by naming
  Scud's sets; `ui::Settings::game_set` and `FrontEnd::game` started as
  `"dayto2pe"` (and `cab603_headless`'s `--data` default).
- **The table**: `GameModule::romsets()` gives the JSON text (Cab603:
  `tools/romsets.json`, now embedded in `cab603_game`); `app::run` and
  `app::headless` hand it to `roms::use_table` first. No table: no known
  sets. `roms::board_value(set, key)` reads a set's board field.
- **The 53C810 as data**: `core/tools/dev/mame_romsets.py` finds each set's
  init function on its GAME line and the address that function installs
  `scsi_r` at: `"scsi": "c1000000"` for `scudplus`, `null` for the Step 2.1
  Daytonas (no 53C810). romtool.py and `write_set` copy every non-region
  field, so new `romset.json`s carry it (the two still byte-equal).
  `Config::load`: the folder's `"scsi"`; a folder made before the field
  asks the game's table by its set; neither: `0xF9000000`.
- **No default set**: `game_set` empty until settings.ini names one; the
  shell then takes `sets()[0]`; `cab603_headless --data` defaults to
  `data/<first set>`. settings.ini's comment on `game` names no sets.
- **Checked** (old binary `out/old7/`): `ctest`; `regress.sh` (PASSED,
  exact); a `scudplus` run to frame 3000 (`--gpu` shot, RAM) byte-equal old
  and new, both from the old data folder (no `"scsi"`: the table's) and
  from a fresh `--import` (the field's); `--import` = romtool.py
  (`diff -r` identical); the menu gate (27 shots, 0 px; `settings.ini`
  only its `game` comment); the window races old and new side by side,
  timing apart (select, Scud course, SB, dome, pop-up, Scud Race Plus); a
  first start with no settings.ini writes `game = dayto2pe`;
  `win_check.sh all` (52 same, none different).

### The core split, step 8: tests and tools (2026-12-21, branch `core-split`)

- **What** (plan `local/plans/CORE_SPLIT_STEP8.md`): the tests, the
  Android project and the tools are sorted into the core's and Cab603's.
- **Tests**: `core/tests/core603_tests.cpp` (no game header; links
  `core603_ui`) and `tests/cab603_tests.cpp` (links `cab603_game`), the
  shared part `core/tests/test_main.h` (TECHNICAL 18 "The tests without a
  game"). The core's settings test writes a made-up set; Cab603's checks
  its own lines and that the core skips them without the game. Both under
  CTest; `test.yml` and `release.yml` build both. The core still links
  `cab603_game` underneath (`core603_board`'s cycle; the front end calls
  `cab603_version()`), so `core603_tests` proves the sources, not yet
  the link.
- **Android**: `android/` is the core's template: namespace `org.core603`,
  `org.core603.GameActivity` (SDL's activity: `libmain`, the launch's
  `args`, the multicast lock), `AppTheme`, Gradle properties `core603.*`
  (`jniLibs`, `sdlJava`, `buildDir`, `versionCode`, `versionName`). The
  game's part is `-Pgame.dir` (`core/tools/build_android.sh --app` passes
  `src/games/android/`): `game.properties` (`appId`, `activity`, into the
  manifest's `${gameActivity}`), `res/` (`app_name`, the icon's
  drawables, `make_icon.py` writes them there) and `java/`
  (`org.cab603.app.Cab603Activity extends org.core603.GameActivity`,
  empty: the component keeps its name, so an installed app updates in
  place and `am start -n org.cab603.app/.Cab603Activity` still works).
- **Tools**: not moved (their paths are in the docs and the published
  guide); `tools/core603_paths.txt` (removed in phase 2, its work done) listed what phase 2's `git filter-repo`
  keeps for core603 (core/src/core/, the fonts, the core's tests, the
  template, the build helpers, the import and the hardware tools); the
  rest is Cab603's. Set names in some core tools' defaults (`fn.py`,
  `jit_exact.sh`, `mem_matrix.sh`, `win_check.sh`, `crom_touch.py`) become
  parameters in phase 2.
- **Checked**: `ctest` (both pass; the fuzz's count unchanged, 1722642
  translated); the APK built with the template: `aapt2 dump badging`
  (package, version, label, icon, launchable activity) identical to the
  build before, both classes in the dex; `make_icon.py` writes the same
  drawables to the new place. Not checked: the APK on a phone (none
  attached).


### The core split, phase 1's finish: the core names no game (2026-12-21, branch `core-split`)

What: the last places in `core/src/core/` that named Cab603 now take it from the
game, and `core603_board` no longer links `cab603_game` (the cycle CMake
allowed between the two static libraries is gone). `core603_tests` links
`core603_ui` alone and holds no `cab::` symbol (`nm -C`).

- **The menus' texts**: `ui::ProgramText` (`frontend.h`: name, version, the
  title's tagline, the arcade title's tag, the menus' bar caption, the
  credits' lines) comes from `GameModule::program_text()` through
  `FrontEnd::init`; Cab603's is `cab::Module::program_text` (the same words
  as before). The core keeps its thanks (MAME, MIR, Musashi, stb, Outfit,
  SDL, Vulkan): `credit_lines()` puts them after the game's lines, for both
  the Outfit credits and the arcade look's. With no game's text the name is
  `core603` and the optional lines are left out.
- **The program's name to others**: `plat::app_name()`
  (`core/src/core/platform/app_name.h`), set from `GameModule::name()` first thing
  in `app::run` and `app::headless`: the Vulkan instance's application name
  (`vk_renderer.cpp`, the GPU driver's probe in `gpu_driver.cpp`) and
  settings.ini's first line (`# Cab603 settings`, unchanged).
- **The recompiler's helpers** `d2_fctiw` / `d2_sqrt` are `m3_fctiw` /
  `m3_sqrt`; the MIR import is still called `"d2_fctiw"` on purpose: code
  kept on players' machines (`code-<os>-<arch>.bin`) may name it, and a
  new name would only make them translate again.

Checked: build, `ctest` (both), `regress.sh`, the window's title, main menu
and credits (arcade look) by picture; settings.ini's first line. Not
checked by picture: the Outfit title and bar caption (the arcade look is on
when the font is made, as on every machine after PREPARE).
### The core split, phase 2: core603 its own repository, Cab603's submodule `core/` (2026-12-21, branch `core-split`)

What: the core is **core603**, its own public repository
(https://github.com/robotdevl1/core603, MIT, created 2026-12-21 as the
maintainer decided), and Cab603 takes it as a git submodule at `core/`.
Cab603's own tree is the games (`src/games/`, `src/net/`, `src/main.cpp`,
`src/headless_main.cpp`), its tests, guide, docs, release tools.

- **How it was made**: `git filter-repo --paths-from-file` on a fresh clone
  of `main` (1ac506e), keeping step 8's list (`tools/core603_paths.txt`,
  now removed: its work is done) plus the names those files had before
  phase 1's moves (found from `git log -M --diff-filter=R`, followed back),
  and LICENSE, THIRD_PARTY.md, .gitignore: 102 of `main`'s commits, every
  one robotdevl1's noreply address, no name or home path in any patch;
  `check_sharing.py` on the filtered tree: 0 pieces found. Never from
  `private/history`.
- **core603's CMakeLists.txt**: Cab603's top half with its paths the
  core's own (`CORE603_DIR`, `CMAKE_CURRENT_BINARY_DIR`): the fetched
  libraries, `core603_board` (its `src/` a PUBLIC include, so a game writes
  `#include "core/board/model3.h"`), `_video`, `_ui`, **`core603_headless`**
  (`app::headless`, a library now) and `core603_app` (not with
  `D2_HEADLESS_ONLY`), `core603_tests` (`CORE603_TESTS`, on: placed in the
  top build folder, so Cab603's `build/core603_tests` and its CI test the
  core at the commit the submodule pins). It hands the game `CORE603_DIR`,
  `CORE603_WIN_RC` (the manifest), `SDL_TARGET`, `MIR_GIT_TAG`. It builds
  and tests alone (`cmake -S . -B build`), its CI the Linux build and test.
- **Cab603's CMakeLists.txt**: `CORE_DIR` (default `core/`;
  `-DCORE_DIR=../core603` for a working checkout of both), `enable_testing`
  then `add_subdirectory(${CORE_DIR} core603)`, then its own: romsets.json
  and the version embedded with the core's `tools/embed.cmake` /
  `version.cmake`, `cab603_game`, `cab603_headless` (`core603_headless` +
  `cab603_game`), `cab603_tests`, `cab603` (`core603_app`, SDL through it:
  `find_package`'s `SDL3::SDL3` is not seen outside the core's folder).
- **Includes**: the games wrote `"../../core/..."`; that found Cab603's own
  copy while both existed (a build against `../core603` still read
  Cab603's headers): now `"core/..."` everywhere, found only in the core.
- **The rest**: `build.sh` fetches the submodule if missing; CI's
  checkouts take `submodules: true`; the Android app's Gradle project is
  `core/android`; the Outfit licence `core/assets/fonts/`; `regress.sh`
  takes `REGRESS_BUILD=<dir>` (another build folder to check). The docs'
  and guide's `src/core/` paths read `core/src/core/`.
- **Left in both for now**: the build scripts and the hardware tools
  (`tools/build_*.sh`, `core/tools/windows/`, `core/tools/romtool.py`,
  `core/tools/dev/fn.py`, ...) stay in Cab603 too until core603's copies take a
  game's folders and set names as parameters (core603's CLAUDE.md "Known").
  Done for those in "phase 2 (a)" below.

Checked: core603 alone (build with no warning, `core603_tests`); Cab603 on
`../core603` and then on the submodule (build, both tests, `regress.sh`
PASSED: every race byte-equal, recompiler = interpreter, poll-loop skip
exact); the window's title screen by picture. Not checked: Windows, the
APK, the release workflow (next tag).

Next (phase 2's rest): the hardware findings and the rules move to
core603's TECHNICAL / `.claude/rules` (now in Cab603's); core603's tools
parameterised and Cab603's copies dropped; core603's CI for Windows and
Android; v0.1.17 from it with no change seen.

### The core split, phase 2 (a): core603's tools take a game's names from its `core603.conf` (2026-12-21, branch `core-split`)

What: the tools that came with the core but named Cab603 (its programs,
sets, EEPROMs, the race's inputs, `CAB603_*` variables) now read them from
**`core603.conf`** in the game's folder, and Cab603's own copies are gone:
`core/tools/build_windows.sh`, `windows/`, `build_android.sh`, `romtool.py`,
`dev/fn.py`, `dev/jit_exact.sh`, `dev/mem_matrix.sh`, `dev/win_check.sh`,
`dev/crom_touch.py` are run from Cab603's folder (the docs, guide, CI,
`build.sh`, `regress.sh` say so).

- **The file**: shell lines `KEY=value` (comments on their own lines),
  sourced by bash through `core/tools/game_conf.sh` (which finds the file
  in the folder or above, moves there, sets `CORE603` to the core's folder,
  and gives `game_eeprom SET`, `game_env NAME` = `${ENV_PREFIX}_NAME`) and
  read by `core/tools/game_conf.py` for Python. Cab603's keys: `NAME`,
  `PROGRAM`, `HEADLESS`, `ENV_PREFIX=CAB603`, `KEY_NAME=cab603`, `SETS`
  (the first the default), `EEPROM_<set>`, `ROMSETS`, `RACE` + `RACE_GAS`
  (to a BEGINNER race, gas held), `RACE_FRAME` (fn.py's 3070), `JIT_RACE`,
  `RACE_LOOP` + `RACE_LOOP_EVERY` (mem_matrix's races), `MEM_KINDS` with
  `MEM_<kind>="ENV|ARGS"` (the Scud kinds), `MEM_RACE_ARGS`,
  `ANDROID_DIR`, `WIN_PLAY`. core603's README "The tools" has an example.
- **Unchanged for players and CI**: the variables keep their names
  (`CAB603_VERSION`, `CAB603_KEYSTORE`, `_KEYSTORE_PASS`, `_KEY_ALIAS`,
  `_VERSION_NAME`, `_VERSION_CODE`), the key stays in
  `~/.config/cab603/`, the outputs keep their names (`build-win/cab603.exe`,
  `dist/Cab603-win64.zip`, `build-android-app/cab603.apk`).
  `version.cmake` takes `-DVERSION_ENV` / `-DVERSION_FUNC` (Cab603:
  `CAB603_VERSION`, `cab603_version`); `romtool.py` takes `--table`, else
  the conf's `ROMSETS`; `check_sharing.py` (core's copy) takes the programs'
  names from the conf too.
- **A fix on the way**: `mem_matrix.sh`'s summary line printed the
  memory line's 4th field, the time, as "MB RSS"; now the 6th, the RSS.
- **Still in both** then: the rest of `tools/dev/` and `tools/mame/`;
  done in (a2) below.

Checked (from Cab603's folder with core603's working copy): `romtool.py`
over roms/ byte-equal with `data/` for the three sets; `fn.py`;
`jit_exact.sh 1500` EXACT; `mem_matrix.sh 8000 race scud_nojit races`
(the races' inputs identical to the old loop's, printed side by side);
`build_windows.sh --package` (Cab603.exe, PLAY.txt, the font licence;
no game data); `build_android.sh` (the headless program) and `--app` (the APK: package,
label, launchable activity as before); `win_check.sh race` (all same) and
`window` (title and race pictures); then, on the submodule bumped: build,
`ctest`, `regress.sh` PASSED, the guide `--strict`, `check_sharing.py`.
Not checked: CI, `release.yml` (next tag).

### The core split, phase 2 (a2): the rest of the tools, core603's only (2026-12-21, branch `core-split`)

Cab603's copies of `check_sharing.py`, `check_regions.py`,
`mame_romsets.py`, `kept_profile.py`, `vpad.py`, `vwheel.py`,
`pic_tilemap.py`, `pic_font.py`, `drive_probe.cpp`, `regress_compare.py`
and the general MAME scripts are gone; everything runs
`core/tools/dev/...` and `core/tools/mame/...` (docs, guide, rules,
skills, `regress.sh`). What changed in core603 to name no game:

- `mame_romsets.py` writes the sets of the conf's `SETS`; its `BOARDS`
  table (step, clock, security, sound board) lists the Model 3 sets it
  knows and refuses one it does not. Its output for Cab603's three sets is
  byte-equal with `tools/romsets.json`.
- `check_regions.py` finds `region_samples.lua` beside itself and loads
  the conf's table (it called `romtool.load_table()` without the argument
  the function had taken since (a): fixed).
- `dsbz80_ports.lua` loads `shots.lua` from its own folder (Lua's
  `debug.getinfo(1, "S").source`, which MAME gives as `@path`), so it
  works from `ref/` as `../core/tools/mame/...`.
- `vwheel.py` names its device `<NAME> virtual wheel` from the conf
  (`Cab603 virtual wheel`, as every binding in the docs and players'
  settings has it; `core603 virtual wheel` with no conf).
- Back to Cab603 (`tools/mame/`): `link_single.lua` and `testmenu.lua`
  (Daytona 2's TEST menu, its arrow's pixels) and `drive_replay.lua` (the
  player's car block in Daytona 2's RAM).

Checked: `mame_romsets.py` byte-equal; `check_regions.py dayto2pe` OK;
`dsbz80_ports.lua` under MAME (the folder found: a test script printing
it); `vwheel.py ... --controllers` prints `Cab603 virtual wheel`; then
build, `ctest`, the guide `--strict`, `check_sharing.py`.
