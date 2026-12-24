# Tools reference

The tools that come with Cab603's source, by folder: what each is for,
how it is run, and the chapter that uses it. All are ours (MIT). None is
needed to play; the player needs only the program and their zips.

Two rules hold for all of them:

- **What they print stays on your machine.** Several read the game's
  program or memories (`fn.py`, `pic_font.py`, the MAME scripts): their
  output is for looking at, never for committing or sharing
  ([13a](../13-import/13a-import-and-sharing.md)).
- **They print a few lines.** Each answers one question (a routine, a
  count, same or different), so its answer fits on a screen.

Some come with the core, core603 (`core/tools/`, the submodule): the
build scripts, the import and the hardware tools. They are run from
Cab603's folder, and what they need to know of the game (its programs'
names, its sets, the EEPROM each run starts from, the inputs that reach
a race) they read from `core603.conf` there.

## The programs: `core/src/core/tools/`

Built with the window by `./build.sh` ([1a](../1-use/1a-build.md)).

| File | What it is |
|---|---|
| `headless.cpp` | `build/cab603_headless`: the board with no window; pictures of the tile layers or, with `--gpu WxH`, the whole picture; scenes saved and drawn again (`--dump-3d`, `--from-3d`); the makers (`--make-dome`, `--make-scenery N`, `--arcade-pieces`); the ROM import (`--import`). `--help` lists its options. Chapter [1c](../1-use/1c-headless.md) |
| `picture_file.h` | the `.pic` files of `--dump-3d` / `--from-3d` (written and read). Chapter [1c](../1-use/1c-headless.md) |
| `cab_headless.cpp` (in `src/games/`) | Cab603's part of the headless tool: the dome, Scud's courses, the pack makers, `--link`, `--drive`. Chapter [1c](../1-use/1c-headless.md) |
| `press.h` | the `--press` scripts both programs take: `FRAME:button` or `FROM-TO:button`, comma separated. Chapter [1c](../1-use/1c-headless.md) |
| `drive.h` | the test autopilot, `--drive F`: steers player 1 along an AI line from frame F, on any course. Chapter [12e](../12-scud/12e-race.md) |
| `racer.h`, `race_log.h` | the racing driver, `--race F`: a line of its own between the road's edges, braking, passing; the race logged a line a frame |
| `image.h` | PNG writing for the shots |

## Building and packaging: `tools/`

| File | What it is |
|---|---|
| `core/tools/romtool.py` | the player's zips to `data/<set>/`, the memories as the board sees them; the program's own import does the same, byte for byte. Chapter [1b](../1-use/1b-import-and-play.md) |
| `romsets.json` | the ROM tables it reads (each set's chips, sizes and where each goes in the board's memories), made from MAME's by `dev/mame_romsets.py` |
| `version.cmake` | the version written into `src/version.h` (a tag, else `git describe`). Chapter [15b](../15-testing/15b-ci-and-releases.md) |
| `embed.cmake` | a file built into the program as bytes (`romsets.json`, the menus' font) |
| `build_ubuntu24.sh` | the portable Linux package, built in an Ubuntu 24.04 container, to `dist/`; no game data unless `--with-data`. Chapter [13a](../13-import/13a-import-and-sharing.md) |
| `core/tools/build_windows.sh` | the Windows build cross-compiled with MinGW-w64 to `build-win/`; `--package` the zip. Chapter [1a](../1-use/1a-build.md) |
| `core/tools/build_android.sh` | the ARM64 headless program for a phone; `--app [--release]` the APK. Chapters [14a](../14-android/14a-build-and-vulkan.md), [14b](../14-android/14b-app.md) |
| `package/` | the Linux package's start script and the PLAY notes (Linux and Windows) |
| `core/tools/windows/` | the MinGW toolchain file and the program's manifest |

## Developer tools: `tools/dev/`, `core/tools/dev/`

The core's tools (`core/tools/dev/`) work for any game on core603, run from
its folder (they read its `core603.conf`); `tools/dev/` holds Cab603's own.

**Study** (chapters [2a](../2-board/2a-board-map.md),
[3b](../3-cpu/3b-poll-skip.md), [8b](../8-front-end/8b-arcade-look.md),
[12b](../12-scud/12b-graft.md)):

| File | What it is |
|---|---|
| `core/tools/dev/fn.py ADDR [--set S]` | one routine of a game's program and who calls it, a few hundred lines at most (MAME's `unidasm` underneath). The way to look at any game address this guide names |
| `program_map.csv` | our map of the programs: addresses and our notes on what each routine or variable is (no code, no bytes) |
| `core/tools/dev/crom_touch.py` | which banked ROM pages a run first reads in a range of frames (from `M3_CROM_LOG`) |
| `core/tools/dev/pic_tilemap.py` | the rows of each tile layer's map in a saved scene (`.pic`) that hold something |
| `core/tools/dev/pic_font.py` | the game's 8x16 font as the tile generator holds it, from a `.pic` |
| `core/tools/video/make_video.py LIST.toml list\|look\|make\|join` | a video from a list of clips: headless runs piped into ffmpeg, title cards in the game's font, captions, music |
| `scud_course.py` | a Scud Race course written into a test copy of Daytona 2's program (the graft's first form, kept to compare with the program's own graft) |

**Checks** (chapters [4a](../4-recompiler/4a-blocks-to-mir.md),
[13a](../13-import/13a-import-and-sharing.md),
[15a](../15-testing/15a-tests.md), [15b](../15-testing/15b-ci-and-releases.md)):

| File | What it is |
|---|---|
| `regress.sh [NAME..] [--accept]` | scripted races against the same races recorded before on this machine (RAM and pictures); `core/tools/dev/regress_compare.py` does the comparing |
| `core/tools/dev/jit_exact.sh FRAMES` | the recompiler against the interpreter: the same race twice, the CPU's place and cycle count at every slice and the RAM at the end compared |
| `core/tools/dev/mem_matrix.sh` | the same long run in several kinds, a memory line every 1000 frames (memory growth) |
| `core/tools/dev/win_check.sh [import\|race\|jit\|kept\|window]` | the Windows build under Wine against the Linux build, one line a check |
| `core/tools/dev/check_regions.py` | `romtool.py`'s memories against MAME's own, by sampled bytes (needs MAME) |
| `core/tools/dev/check_sharing.py [DIR..]` | no game bytes in what is to be shared: run before every push and on a package or the built guide |
| `check_guide.py` | the guide's own check for CI: only our kinds of files, no runs of hex, no listing-shaped lines |

**Devices and inputs** (chapters [7a](../7-controls/7a-inputs.md),
[7b](../7-controls/7b-drive-board.md)):

| File | What it is |
|---|---|
| `core/tools/dev/vpad.py` | a virtual game pad (Linux uinput) driven by a timeline: drives Supermodel for comparisons |
| `core/tools/dev/vwheel.py` | a virtual racing wheel with force feedback, driven by a timeline: tests our window's wheel support (`--ff FILE` logs the effects; `--iforce` refuses quick updates as Linux's I-Force driver does) |
| `core/tools/dev/drive_probe.cpp` | the drive board alone: boots its program as the game does, puts it in race mode and prints what one command does to the motor |

**Making and measuring** (chapters [4d](../4-recompiler/4d-mir-patches-arm64.md),
[14b](../14-android/14b-app.md)):

| File | What it is |
|---|---|
| `core/tools/dev/mame_romsets.py` | reads MAME's Model 3 ROM tables into `tools/romsets.json` |
| `make_icon.py` | the Android app's icon, our own pixel art |
| `core/tools/dev/kept_profile.py` | phone profiler samples mapped to the kept code's blocks (where the time goes on ARM64) |

## MAME scripts: `core/tools/mame/`, `tools/mame/`

Lua run inside MAME, the reference (chapter [2c](../2-board/2c-mame.md)):
`mame dayto2pe -rompath DIR -autoboot_script core/tools/mame/NAME.lua -noplugins`, with settings in
environment variables each script names at its top. The core's work on any
Model 3 game; `testmenu.lua`, `link_single.lua` and `drive_replay.lua`
know Daytona 2's menus and RAM and are Cab603's (`tools/mame/`).

| File | What it is |
|---|---|
| `shots.lua` | snapshots at chosen frames, with scripted inputs: pictures to compare with ours |
| `testmenu.lua` | opens the TEST menu and runs timed inputs in it |
| `link_single.lua` | sets the game's LINK ID to SINGLE and saves the EEPROM (a new one waits forever for a link) |
| `trace.lua` | a main CPU trace (needs MAME's debugger on) |
| `drive_replay.lua` | replays our autopilot's steering (`M3_DRIVE_LOG`) and logs the player's car: MAME's physics against ours |
| `race_report.py` (`tools/dev/`) | how a logged race was driven: walls, crashes, contacts, places gained, fault-free stretches |
| `region_samples.lua` | sampled bytes of every memory region, for `check_regions.py` |
| `uart_main.lua` | the main CPU's writes to its serial port, with the time |
| `scsp_keys.lua` | the sound chip's key-ons, to compare with `M3_SCSP_LOG` |
| `dsb2_fifo.lua`, `dsb2_ram.lua` | Daytona's digital sound board: its stream bytes / its RAM at a time (compare with `M3_DSB_RAM_AT`) |
| `dsbz80_ports.lua` | Scud's digital sound board's port writes (compare with `M3_LOG_DSB`) |

## Tests: `tests/`

`core603_tests` (the core's) and `cab603_tests` (Cab603's own), built with
the rest and run by `ctest --test-dir build`: no game needed, so CI runs
them on every push. Chapter
[15a](../15-testing/15a-tests.md).
