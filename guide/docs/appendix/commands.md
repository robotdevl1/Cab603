# Commands cheat sheet

The everyday commands, by task, run from the project folder (the
chapters' "Try it" runs work in a folder of their own, `try/`, with
`../build/...`). Each line is the short form; the chapter named has the
whole story. The switches (`M3_*`) are in the
[switches appendix](switches.md), the tools in the
[tools reference](tools.md).

## Build

```sh
./build.sh                                        # configure and build into build/ (1a)
ninja -C build 2>&1 | grep -E "error|warning:"    # rebuild, errors only
build/cab603_headless --version                   # the version built in (15b)
core/tools/build_windows.sh [--package]                # Windows, cross-compiled -> build-win/, dist/Cab603-win64.zip (1a)
core/tools/dev/win_check.sh [import|race|jit|kept|window]   # the Windows build under Wine against Linux's
core/tools/build_android.sh [--app [--release]]        # ARM64 headless -> build-android/; --app the APK (14a, 14b)
tools/build_ubuntu24.sh                           # the portable Linux package -> dist/, no game data (13a)
```

## The game's files

```sh
build/cab603_headless --import data roms          # zips in roms/ -> data/<set>/ (1b)
python3 core/tools/romtool.py --list roms/*.zip        # which sets the zips make
```

The window does the same on its first start: it asks for the zips and
makes everything else (PREPARE: logos, menus, the dome, Scud's packs).

## Play and test in the window

```sh
build/cab603                                      # the menus, the last game played
build/cab603 --size 960x540 --unthrottled         # a small test window, as fast as it runs
build/cab603 --controllers                        # the pads and wheels it sees (7a)
build/cab603 --save S --frames 4000 --press "$P" --shot-at 3600 --shot-dir D   # a scripted test, no menu
```

In the window: Esc the pause menu, F9 widescreen on and off, F10 a state
dump ([15c](../15-testing/15c-debugging-tools.md)), F11 full screen, F12
a picture. `M3_UI_SCRIPT` and `M3_UI_SHOTS` press keys and take pictures
by the window's clock (test windows short: `timeout`).

## Headless runs

The script to the rolling start of a race from a new save folder (the
program makes a new EEPROM SINGLE; [1c](../1-use/1c-headless.md)):

```sh
P=300:coin,350:start,500-560:start,1200-1260:start,1900-2700:gas
build/cab603_headless --frames 2700 --shot 2600 --out o --save s --no-sound --press $P      # tile layers only
build/cab603_headless ... --gpu 960x540 [--wide]                  # the whole picture (3D too)
build/cab603_headless ... --dump-3d                               # with each shot its scene, fNNNNN.pic
build/cab603_headless --from-3d o/f02600.pic --gpu 960x540 --out o2   # that scene drawn again, no game run
build/cab603_headless ... --drive 2900                            # the autopilot steers from frame 2900 (hold gas)
M3_RACE_LOG=race.txt build/cab603_headless ... --race 2900       # the racing driver: wheel, gas and brake; then tools/dev/race_report.py race.txt --clean 6
build/cab603_headless ... --break ADDR                            # stop where the game's CPU reaches ADDR
build/cab603_headless ... --mem-every 1000                        # memory lines (4b)
```

Names in `--press`: `coin`, `start`, `test`, `service`, `view` (`view1`-`view4`),
`gear1`-`gear4` (the lever held there), `left` / `right` (steering full),
`gas`, `brake`, `aN=HEX` (analog channel N raw); `F:name` presses at frame
F, `F-G:name` holds from F to G.

The makers, each run alone:

```sh
build/cab603_headless --make-dome                 # the dome pack -> cache/daytona2/dome.bin (10a)
build/cab603_headless --make-scenery N            # Scud course N's scenery -> cache/scudplus/ (12c)
build/cab603_headless --scud-course N ...         # a Scud course raced in Daytona 2 (12b)
build/cab603_headless --arcade-pieces D --gpu 1920x1080   # the menus' font and title picture (8b)
```

## Tests

```sh
ctest --test-dir build                            # no game needed; CI runs it on every push (15a)
build/core603_tests fuzz                          # the recompiler fuzzed against the interpreter
tools/dev/regress.sh [NAME...] [--accept]         # game-level races against this machine's recordings (15a)
core/tools/dev/jit_exact.sh 3000                       # recompiler and interpreter, race against race (4a)
```

## Study

```sh
core/tools/dev/fn.py ADDR [--set daytona2]             # one routine and its callers (never whole listings)
M3_NO_JIT=1 M3_RAM_WATCH=ADDR build/cab603_headless ... 2>&1 | head -20   # who touches a RAM byte
```

MAME as the reference ([2c](../2-board/2c-mame.md)), the snapshots
script, from a SINGLE NVRAM:

```sh
mame dayto2pe -rompath roms -video none -sound none -nothrottle -seconds_to_run 150 \
  -snapshot_directory snap -nvram_directory nv -autoboot_script core/tools/mame/shots.lua -noplugins
```

## The guide

```sh
python3 -m venv build/guide-venv && build/guide-venv/bin/pip install -r guide/requirements.txt   # once
build/guide-venv/bin/mkdocs build --strict -f guide/mkdocs.yml    # -> build/guide-site
tools/dev/check_guide.py                          # the guide's own check (CI)
core/tools/dev/check_sharing.py build/guide-site       # no game bytes in the built site
```

## Sharing and releases

```sh
core/tools/dev/check_sharing.py                        # before every push: no game bytes (13a)
git tag -a vX.Y.Z -m "vX.Y.Z: what is new" && git push origin main vX.Y.Z   # CI builds and publishes (15b)
```
