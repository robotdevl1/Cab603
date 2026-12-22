# 14c. Speed and heat on the phone

## What you will learn

- How fast the board, the sound and the pictures run on a 2018 phone (a
  Pixel 3), and how we measured each of them.
- Why the same race was sometimes fast and sometimes slow: the phone
  lowers its own clock as it warms, and nothing in the program says so.
- Where the game thread's time goes, read with Android's profiler, and
  what that told us to do next (block linking, then MIR's ARM64 code).
- Why one unused branch of a shader cost the phone's GPU three times its
  real work.
- How Scud's courses and their scenery packs come out the same on the
  phone as on the PC, to the byte.
- What memory a 4 GB phone leaves the app, and the three times it ran out.

It builds on [14a](14a-build-and-vulkan.md) (the board on the phone, the
kept code), [14b](14b-app.md) (the app, its log and launch options),
[4c](../4-recompiler/4c-linking.md) and
[4d](../4-recompiler/4d-mir-patches-arm64.md) (the recompiler's work that
the profiles here asked for), [5d](../5-picture/5d-threads.md) (the
threads) and [12c](../12-scud/12c-scenery-packs.md) (Scud's packs).

## How the hardware behaves

Here "the hardware" is the phone:

- **The budget**: the arcade runs 57.5 frames a second, so a frame has
  17.4 ms. The board (the PowerPC, its devices, the drive board) runs on
  one thread, the sound on another, the scene and the picture on two
  more ([5d](../5-picture/5d-threads.md)).
- **Eight cores, two kinds**: four "gold" cores (up to 2.8 GHz) and four
  "silver" (slower, cooler). The scheduler moves a busy thread between
  gold cores every few seconds.
- **The phone caps its own clock when warm.** Android's thermal service
  has *cooling devices*; `thermal-cpufreq-4` is the gold cores' cap, 0 for
  none, higher for lower clocks. The cap is not shown where a program
  would look: `scaling_cur_freq` and `scaling_max_freq` kept saying full
  speed while the cap was on. The work simply takes longer.
- **What heats it**: all cores busy at once (the recompiler's threads at a
  start), the GPU, and charging over USB.
- **The GPU (an Adreno 630) shares the memory** with the CPU, and its
  driver gives no statistics about compiled shaders.
- **4 GB of memory**, of which Android and its other apps leave the app
  far less. When it runs short Android's `lowmemorykiller` ends the app
  without a crash report: the app is simply gone.

## How we found it out

1. **The app's own lines.** When the board falls 5 s behind, the app
   logs a "slow game" line (ms a frame for the board, the wait for the
   sound thread, the sound thread's own work); `M3_LOG_GPU_TIME=1` adds a
   line every 5 s from the renderer (pictures a second, the CPU's
   recording, the GPU's own time from timestamps round each submit and
   between its passes). F10 dumps hold `history.csv`, a row a second, and the
   threads' CPU shares.
2. **The headless program on the phone**, no pictures, with
   `--mem-every 1000`: a line every 1000 frames with the seconds since the
   start, so the race's 4000 frames (3000 to 7000) can be timed alone.
3. **Each thread's CPU and core**, sampled every 5 s from
   `/proc/<pid>/task/*/stat` (CPU ticks, last core), with the thermal
   service's state (`dumpsys thermalservice`: its "Current temperatures
   from HAL" and cooling-device blocks; the first block it prints is an
   old cache).
4. **Switches to pin threads** to chosen cores (`M3_GAME_CPU`,
   `M3_SCENE_CPU`, `M3_SOUND_CPU`, `M3_JIT_CPU`, `M3_MAIN_CPU`, each a list
   like `4,6-7`) and to cap the pictures (`M3_PICTURE_MS=N`), to rule
   causes out one at a time.
5. **Android's profiler**, `simpleperf` from the NDK, pushed to the phone
   and attached to the running program for 20-40 s.
6. **Frames timed alone on the GPU**: a race frame saved on the laptop
   (`--dump-3d`) and drawn again on the phone (`--from-3d`), with
   throwaway builds of the shader.
7. **A/B runs alternated, never in blocks**, from a cool phone (cap 0),
   the phone not charging: two runs of one build in a row measure the
   heat, not the build.

## Our design and code

### Long play in the app

The first long test (22 minutes of BEGINNER races back to back in the
app, F10 dumps at 10 and 22 minutes) ran without a crash, its memory
steady, but at about 71% of the arcade's pace: the board took 24-29 ms a
frame in a race, the scene 7-9 ms more on the same thread, the pictures
16-22 a second. That moved the scene to a thread of its own
([5d](../5-picture/5d-threads.md)), and opened the two questions below:
the pictures, and the board's spread.

### The pictures: an unused branch in the shader

At 1440 by 720 (the phone's 720 lines, no multisampling, no bloom) the
GPU took 35-37 ms a picture: about 20 pictures a second. Not the GPU's
clock (idling between pictures changed nothing), not texture uploads
(0-2 in 5 s). Two frames timed alone, with parts of the shader cut out
in throwaway builds: cutting the lighting, or the `discard`, or the
glow, changed little and sometimes made the frame slower; cutting **the
smooth and sharp texture filters' code, which the arcade filter never
runs** (a uniform skipped it), took the heavy frame from 34.6 to 10.5 ms.

Dead code costing three times the real work points at the compiled
shader rather than the work: our guess is its registers, so how many
fragments the GPU keeps in flight; the driver says nothing to confirm it.

**The fix**: the filter became a *specialization constant* of the model
shader (`FILTER` in `model.frag`), so each pipeline is compiled for one
filter with the others' code gone; the pipelines are made again when the
setting changes. Pictures are the same to the pixel on the laptop for
all three filters. On the phone the GPU's time fell to ~12 ms and the
app went from ~20 to **~31-35 pictures a second**. The phone's default
is the arcade's filter; the smooth one still costs ~33 ms.

### The board's spread is heat

With the pictures fixed the board took 17.5 ms a frame in some races
and 20-21 in others. Each cause was tried alone:

- **Not waiting**: the game thread is at 100% of a core in the race, and
  the board's wait for the sound thread is 0.0 ms a frame.
- **Not the picture thread**: pictures capped at 20 a second left the
  board as slow.
- **Not the core**: the game thread pinned alone on core 7, or with the
  other threads kept off its core, was no faster.
- **Heat**: races back to back slowed as the phone warmed, 17.2 ms
  (cold), 20.7, 21.4, then 24-26, and the sound thread slowed by the same
  ~17%: a clock cap on both. The cap showed only in the cooling device.
- **The start heated it first**: the recompiler then compiled the whole
  block cache at each start, three threads at 100% of three gold cores
  for ~50 s, so the cap was up before the race began. Moving them to the
  silver cores (`M3_JIT_CPU=0-3`) kept the cap at 0 until ~85 s.

The answer was less work and less heat at the start: the compiled code
kept between starts ([4b](../4-recompiler/4b-threads-memory-kept.md)), so
the second start compiles nothing; and less work in the board itself.

### The board's profile, and what it asked for

On a cool phone with the kept code, the board took **11.4 ms a frame**
in the race headless (budget 17.4). `simpleperf` on that race: the game
thread 77% of the samples, sound 19%; within the game thread, the
translated code ~60%, `Cpu::run` (the loop calling one block after the
next) 17.6%, the memory, code-hit and float helpers ~13%, the drive
board ~2%, the devices ~1.6%. Blocks averaged 6.3 PowerPC instructions,
so `Cpu::run`'s share was the cost of returning to the loop after each
short block.

Then 21 minutes of races in the app, from cool, at 98.3% of the arcade's
pace overall: the cap reached 9 after ~4 minutes and 13 after ~11, and
in the third race (cap 13, from ~15 minutes) the board took 17.7-20 ms a
frame. If the cap counts down the gold cores' table of clocks, 13 is
~1.69 GHz, 60% of full, and 11.4 ms x 2803 / 1690 = 18.9 ms: the board
scales with the clock (an inference; the driver does not say what the
cap means). The pictures suffered first: the CPU-built tile layers took
25-45 ms a picture when hot.

So the board needed less work to keep its pace on a warm phone. In
order:

1. **Block linking** ([4c](../4-recompiler/4c-linking.md)): after a block,
   `Cpu::run` runs the next one at once when nothing between them needs
   checking; one clock update a chain instead of one a block (that
   update's integer divide was a hot spot on ARM64). The race's board
   11.71 -> **10.96 ms a frame** (-6.4%), 70.6% of block entries linked.
2. **The helpers as macros**: no gain on the phone (+1%), though -12% on
   the laptop. Reading the profile into the generated code
   ([4d](../4-recompiler/4d-mir-patches-arm64.md)) showed why: MIR's
   ARM64 code built every mask constant with an extra instruction and
   swapped bytes in 11 instructions where one would do.
3. **MIR's ARM64 code** ([4d](../4-recompiler/4d-mir-patches-arm64.md)):
   the code-hit test with two lookups (10.7 ms), logical immediates in
   MIR's ARM64 back end (10.2 ms), a byte-swap instruction (**9.0 ms**).

At 9 ms the board has about half the budget spare, so a cap of 13 leaves
it inside 17.4.

### Scud's courses and packs on the phone

- **The graft** ([12b](../12-scud/12b-graft.md)) runs the same on the
  phone: Daytona with each of Scud's five courses, raced by the test
  autopilot, prints the same autopilot lines on the phone as on the
  laptop.
- **The packs** ([12c](../12-scud/12c-scenery-packs.md)) were not: the
  phone's BEGINNER DAY pack differed from the laptop's in 149 bytes of
  baked light, each by one sky ray of 16. The light bake's ray tree split
  its triangles with `std::nth_element`, and which way equal centres fall
  is the C++ library's own choice: libstdc++ on Linux and Windows, libc++
  on Android. With the leaves in another order, two hits at exactly the
  same distance were taken in another order, and a ray counted as sky on
  one system and not on the other. **Fix** (`src/games/daytona/light_bake.cpp`):
  ties broken by the triangle's number, each leaf's triangles sorted, and
  the fans' sines and cosines our own (`det_sincos`), so nothing depends
  on the system's library. All five packs are now byte-identical across
  the laptop and the phone.

### Memory on a 4 GB phone

Three limits, each found by the app being killed (the cases below):

- **SUPER BEGINNER's pack** records four special cars from four boards
  run at once, ~420 MB each: 1.74 GB at its peak. Now at most one such
  board per 2 GB of memory past the first 2 (`plat::physical_memory`;
  `M3_SPECIAL_RUNS=N` for tests): one on a 4 GB phone, four from 12 GB.
  The pack is the same either way.
- **The ROMs mapped from their files** instead of read into memory
  ([2a](../2-board/2a-board-map.md)): pages Android can drop and read
  again, where a copy in the heap had to go to swap.
- **Pack makers**: one per 4 hardware threads gave the phone two boards
  at once. Now also at most one per 2 GB past the first 4
  (`SceneryPacks::makers`; `M3_PACK_MAKERS=N` for tests).

### The files

| File | What |
|---|---|
| `core/src/core/platform/threads.*` | `plat::pin_thread`, `plat::parse_cpus`: the `M3_*_CPU` switches; `plat::physical_memory` |
| `core/src/core/video/vk_renderer.cpp`, `core/src/core/video/shaders/model.frag` | `M3_LOG_GPU_TIME`; the filter as a specialization constant, the pipelines per filter |
| `core/src/core/cpu/` (`Cpu::run`) | block linking, the clock once a chain |
| `core/src/core/recomp/mir-patches/` | our patches to MIR's ARM64 back end |
| `src/games/daytona/light_bake.cpp` | the ray tree the same on every system, `det_sincos` |
| `src/games/daytona/dome.cpp`, `src/games/scud/scenery_packs.*` | special-car boards and pack makers by memory |
| `core/src/core/app/run.cpp` (the game's words: `cab::Module::slow_status`), `core/src/core/app/slow_log.h` | the "slow game" and "slow pictures" lines (`slow.log`) |
| `core/src/core/app/window.cpp` | the surface made from the activity's own (the locked start) |

## Try it

**Setting up**: as in [14a](14a-build-and-vulkan.md): the folder `try`
beside `build/`, the program, `eeprom.bin` and Power Edition's memories
in `/data/local/tmp/try` on the phone, and its kept code made by 14a's
runs. For the app's run, the app as in [14b](14b-app.md). The phone
unlocked, awake and **cool**: check the gold cores' cap is 0 before each
timed run, and wait a few minutes if it is not (ours read 7 after 14b's
runs, 0 after ten minutes). For the Scud runs, Scud Race Plus's memories
too:

```sh
adb shell 'dumpsys thermalservice | grep -o "mValue=[0-9]*, mType=2, mName=thermal-cpufreq-4"'
adb push ../data/scudplus /data/local/tmp/try/data/ | tail -1
```

```text
mValue=0, mType=2, mName=thermal-cpufreq-4
../data/scudplus/: 23 files pushed, 0 skipped. 124.2 MB/s (241545514 bytes in 1.855s)
```

**The board's race on the phone.** A script for the phone (its shell is
`sh`, so the PC's shell does not expand anything in it): BEGINNER with
the autopilot steering and the gas held, the race's 4000 frames timed
from the memory lines, the cap before and after:

```sh
cat > rc.sh <<'EOF'
cap() { dumpsys thermalservice | grep -o 'mValue=[0-9]*, mType=2, mName=thermal-cpufreq-4' | head -1 | sed 's/mValue=\([0-9]*\).*/gold cap \1/'; }
cd /data/local/tmp/try && rm -rf r && mkdir r && cp eeprom.bin r/
cap
./cab603_headless --frames 7000 --drive 2900 --mem-every 1000 --out r --save r \
  --press 1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-7000:gas > r/log.txt 2>&1
awk '/^mem 3000 /{a=$4} /^mem 7000 /{b=$4} END{printf "race: 4000 frames in %.2f s, %.2f ms a frame\n", b-a, (b-a)/4}' r/log.txt
grep -o 'linked [0-9]* ([0-9.]*%)' r/log.txt
cap
EOF
adb push rc.sh /data/local/tmp/try/ > /dev/null
adb shell sh /data/local/tmp/try/rc.sh
adb shell "grep -o 'blocks asked [0-9]*, ready [0-9]*' /data/local/tmp/try/r/log.txt"
```

```text
gold cap 0
race: 4000 frames in 37.25 s, 9.31 ms a frame
linked 590117458 (83.4%)
gold cap 0
blocks asked 610, ready 15591
```

9.3 ms of the 17.4 budget, 83% of block entries reached by linking. The
first run compiled 610 blocks the kept code did not have (14a's runs
stopped before the race); twice more, back to back:

```sh
for i in 1 2; do adb shell sh /data/local/tmp/try/rc.sh | grep -v linked | tr '\n' ' '; echo; done
```

```text
gold cap 0 race: 4000 frames in 36.50 s, 9.12 ms a frame gold cap 0
gold cap 0 race: 4000 frames in 36.61 s, 9.15 ms a frame gold cap 0
```

Three races in a row without pictures and the cap stayed 0 (the battery
at 34 C): the board alone does not heat this phone. The heat comes with
the app, its GPU and its other threads, over many minutes.

**The profile**: the same race with `simpleperf` attached for 20 s from
35 s after the start (the NDK's `simpleperf`, pushed once from
`~/Android/Sdk/ndk/<version>/simpleperf/bin/android/arm64/` to
`/data/local/tmp`): by thread, then the game thread by file, then the top routines in
our program:

```sh
cat > pf.sh <<'EOF'
cd /data/local/tmp/try && rm -rf p && mkdir p && cp eeprom.bin p/
./cab603_headless --frames 7000 --drive 2900 --out p --save p \
  --press 1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-7000:gas > p/log.txt 2>&1 &
sleep 35
../simpleperf record -p $! --duration 20 -o p/perf.data > /dev/null 2>&1
wait
R="../simpleperf report -i p/perf.data"
$R --sort comm 2>/dev/null | grep -E '^Samples|^ *[0-9.]+%' | head -3
$R --comms cab603_headless --sort dso 2>/dev/null | grep -E '^ *[0-9.]+%' | head -2
$R --comms cab603_headless --dsos /data/local/tmp/try/cab603_headless --sort symbol 2>/dev/null | grep -E '^ *[0-9.]+%' | head -5
EOF
adb push pf.sh /data/local/tmp/try/ > /dev/null
adb shell sh /data/local/tmp/try/pf.sh
```

```text
Samples: 86356
76.80%    cab603_headless
23.20%    sound
75.72%    unknown
23.36%    /data/local/tmp/try/cab603_headless
52.56%    ppc::Cpu::run(unsigned long)
6.10%     m3::DriveBoard::run_frame(double, unsigned char)
4.65%     exec_opcode
3.41%     m3::Model3::read64(unsigned int, unsigned long)
3.39%     ppc::Bus::r32(unsigned int)
```

The game thread is named after the program. "unknown" is the translated
code: anonymous memory, no symbols, three quarters of the game thread
(about 60% before block linking; the helpers now inlined in it). The
last five are shares of our program's 23%: `Cpu::run` is about 12% of
the game thread (17.6% before linking).

**The app's pictures, filter against filter.** The app started as in
[14b](14b-app.md), with the renderer's timing line and the texture
filter forced: 0 the arcade's, 1 smooth. This phone's Game row has
Scud's courses on, so the race is on BEGINNER DAY:

```sh
L=/sdcard/Android/data/org.cab603.app/files/log.txt
for f in 0 1; do
  adb shell am force-stop org.cab603.app; adb shell rm -f $L
  adb shell am start -n org.cab603.app/.Cab603Activity --es args "'--env M3_LOG_GPU_TIME=1 --env M3_TEX_FILTER=$f --env M3_UI_SCRIPT=6:Return,8:Return --press-menu 1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-7000:gas --drive 2900'" > /dev/null
  sleep 95
  echo "filter $f:"; adb shell cat $L | grep '^gpu time' | tail -3 | sed 's/; present.*//'
done
adb shell am force-stop org.cab603.app
```

```text
filter 0:
gpu time 1440x720 msaa 1: 35.2 pictures a second; draw: wait 0.0 record 3.8 ms, GPU 12.3 ms
gpu time 1440x720 msaa 1: 32.1 pictures a second; draw: wait 0.0 record 3.9 ms, GPU 15.0 ms
gpu time 1440x720 msaa 1: 31.3 pictures a second; draw: wait 0.0 record 4.1 ms, GPU 15.2 ms
filter 1:
gpu time 1440x720 msaa 1: 20.2 pictures a second; draw: wait 0.0 record 4.4 ms, GPU 32.7 ms
gpu time 1440x720 msaa 1: 21.2 pictures a second; draw: wait 0.0 record 3.7 ms, GPU 31.7 ms
gpu time 1440x720 msaa 1: 16.7 pictures a second; draw: wait 0.0 record 3.8 ms, GPU 44.8 ms
```

The same picture, the GPU's time about two and a half times more with
the smooth filter's shader. The CPU's part (recording) is ~4 ms either
way. The cap read 0 after both runs.

**Scud's pack, the phone against the laptop.** BEGINNER DAY's pack made
on both, then compared, and against the window's own copy:

```sh
(time ../build/cab603_headless --make-scenery 0 > pack-pc.txt 2>&1) 2>&1 | grep real
adb shell "cd /data/local/tmp/try && ./cab603_headless --make-scenery 0 2>&1 | tail -1 | grep -o 'written.*'"
adb pull -q /data/local/tmp/try/cache/scudplus/scenery0.bin phone-scenery0.bin
cmp phone-scenery0.bin cache/scudplus/scenery0.bin && echo same
cmp cache/scudplus/scenery0.bin ../cache/scudplus/scenery0.bin && echo "same as the window's"
```

```text
real	0m47.706s
written: cache/scudplus/scenery0.bin (72.0 s)
same
same as the window's
```

**A grafted race, line for line.** Daytona with Scud's BEGINNER DAY, the
autopilot's line every 300 frames, on both:

```sh
P=1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-7000:gas
rm -rf g && mkdir g && cp eeprom.bin g/
../build/cab603_headless --scud-course 0 --frames 7000 --drive 3000 --out g --save g --press $P > g-pc.txt 2>&1
adb shell "cd /data/local/tmp/try && rm -rf g && mkdir g && cp eeprom.bin g/ && ./cab603_headless --scud-course 0 --frames 7000 --drive 3000 --out g --save g --press $P" > g-phone.txt 2>&1
diff <(grep '^drive' g-pc.txt) <(grep '^drive' g-phone.txt) && echo "the same $(grep -c '^drive' g-pc.txt) drive lines"
grep '^drive' g-pc.txt | awk '{print $2, $6, $7, "lap", $18, "time", $NF}' | sed -n '1p;5p;10p;14p'
grep -ho '^7000 frames in [0-9.]* s ([0-9]*% of real time)' g-pc.txt g-phone.txt
```

```text
the same 14 drive lines
3000: 31361 km/h lap 65535 time 3420
4200: 313 km/h lap 0 time 2858
5700: 320 km/h lap 1 time 3030
6900: 323 km/h lap 1 time 1830
7000 frames in 26.5 s (459% of real time)
7000 frames in 65.7 s (185% of real time)
```

(Frame 3000's speed is the rolling start's leftover.) The phone runs this race at 185% of real time
without pictures, the laptop at 459%; the race itself is the same to
the decimal.

**SUPER BEGINNER's pack on the phone, and its peak memory.** The pack
with the four special cars' boards, one at a time on this 4 GB phone; a
loop reads the process's peak resident memory (`VmHWM`) each second:

```sh
cat > sb.sh <<'EOF'
cd /data/local/tmp/try
./cab603_headless --make-scenery 4 > sb.txt 2>&1 &
P=$!; H=0
while kill -0 $P 2>/dev/null; do h=$(grep VmHWM /proc/$P/status 2>/dev/null | tr -dc 0-9); [ -n "$h" ] && H=$h; sleep 1; done
tail -c 300 sb.txt | grep -o 'written.*'
echo "peak $((H / 1024)) MB"
EOF
adb push sb.sh /data/local/tmp/try/ > /dev/null
(time ../build/cab603_headless --make-scenery 4 > sb-pc.txt 2>&1) 2>&1 | grep real
adb shell sh /data/local/tmp/try/sb.sh
adb pull -q /data/local/tmp/try/cache/scudplus/scenery4.bin phone-scenery4.bin
cmp phone-scenery4.bin cache/scudplus/scenery4.bin && echo same
```

```text
real	0m42.138s
written: cache/scudplus/scenery4.bin (100.8 s)
peak 405 MB
same
```

405 MB at the peak, where four boards at once took 1.74 GB, and 622 MB
with one board before the ROMs were mapped from their files. The laptop
(more memory, so more boards at once) made the same pack.

## What went wrong

!!! example "Started with the phone locked"
    Started by `am start` under a secure lock screen, the app died at
    once inside the Vulkan driver's `CreateAndroidSurfaceKHR`. SDL 3.2,
    when the surface goes, releases its window and clears its pointer
    under a lock, but leaves the window property we checked still set;
    and it makes the Vulkan surface from that pointer without the lock.
    Our check passed, the window went, and the driver got a null window.
    Now the app makes its surface itself: SDLActivity's own surface
    through JNI, our own reference to its window (null if there is none),
    the Vulkan surface, then our reference released. With no window it
    tries again shortly; a swapchain that fails because the surface went
    is made again when it comes back. Started locked, the app now waits;
    unlocked, it runs.

!!! example "SUPER BEGINNER's pack on a 4 GB phone"
    Our course select worked in the app, but choosing SUPER BEGINNER, whose
    pack was not made yet, ended the app a minute later: logcat had
    `lowmemorykiller` "low on swap ... thrashing", the app at ~2 GB
    resident and 1.4 GB in swap, no crash report. Measured headless, that
    pack peaked at 1.74 GB (four special-car boards at once) where the
    others stay near 0.5 GB. One board at a time on small machines
    brought it to 622 MB, but the app itself still held 1.3-1.6 GB of
    heap, mostly ROM data read into memory, and was killed again. Mapping
    the ROMs from their files instead (pages Android can drop rather than
    swap) let the pack be made in the app, and the race run in the toy
    room. Still tight: the first start after a new version, its kept
    code being compiled again at the same time, is the worst case.

!!! example "Scud's packs on a 4 GB phone, two at once"
    A fresh install of a release, Courses on, the packs made at the
    first start: the app killed after "course 0's scenery: making it" and
    "course 1's" right after it. Two pack makers at once, a board each,
    because the count followed only the threads (the Pixel 3 has eight).
    The earlier tests had made one pack at a time from our select, so
    they never saw it. The count now follows the memory too; with one
    maker the five packs were made in ~11 minutes and the app lived.

!!! example "The race that coasted"
    The first timings for this chapter ran `--drive 2900` alone: 8.5 ms
    a frame, and the grafted race crawled at 14 km/h from frame 4800,
    never finishing a lap. Not a fault: the autopilot steers only, gas
    and brake stay the script's, so the car coasted from the rolling
    start. With `2900-7000:gas` in the presses the race is a race (lap 2
    by frame 6900) and the board takes 9.1 ms, a little more work.

!!! example "A cap nobody reports"
    For a day the board's spread looked like a scheduling problem: the
    game thread pinned, the pictures capped, the sound inlined, each
    A/B inconclusive. The clock read 2.65 GHz throughout. Only the
    thermal service's cooling device showed the cap, and runs taken in
    blocks (all A, then all B) had measured the phone warming, not the
    change. Since then every timed run notes the cap and alternates A
    and B from a cool phone, not charging.

## Where the detail is

TECHNICAL.md 17 "Android": "Phase 5: long play and speed in the app",
"Phase 5b: the scene off the game thread", "Phase 5c: the app's
pictures", "Full speed, stage 1: the board's spread is the phone's heat",
"Full speed, stage 2: the board's profile on the Pixel 3", "Full speed,
stage 2b: 21 minutes of races in the app, heat", "Full speed, stage 5a:
block linking on the Pixel 3", "Why the inlined helpers did not help on
ARM64", "Scud's courses on the phone, the board", "Scud's packs on the
phone: the light bake's tree", "Started with the phone locked", "SUPER
BEGINNER's pack on a 4 GB phone", "Scud's packs on a 4 GB phone, two at
once"; TECHNICAL 8 "Block linking"; the plans `local/plans/android-fullspeed.md`
and `local/plans/arm64-codegen.md` (the maintainer's).
