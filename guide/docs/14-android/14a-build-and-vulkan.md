# 14a. The Android build and Vulkan 1.1

## What you will learn

- What the development machine and the phone need, and how the board
  program is cross-compiled for ARM64 with the Android NDK.
- How to run the board on a phone from `adb shell`, and how we showed it
  runs **exactly** as on the PC, instruction for instruction.
- How fast the Pixel 3 runs the board, and where its time goes.
- Why our renderer was given a second way to draw (Vulkan 1.1's render
  passes beside 1.3's dynamic rendering), how that path is built from the
  same descriptions, and how it was checked: the same pictures, and
  Vulkan's own validation layer.
- What the Pixel 3's GPU costs a picture, by size, multisampling and bloom.

It builds on [1a](../1-use/1a-build.md) (the builds, Android's among
them), [4d](../4-recompiler/4d-mir-patches-arm64.md) (the recompiler on
ARM64) and [5c](../5-picture/5c-vulkan.md) (the renderer). The app around
the board (SDL, the menus, the zips) is [14b](14b-app.md); speed over long
play and the phone's heat are [14c](14c-speed-and-heat.md).

## How the hardware behaves

Here "the hardware" is the phone, not the arcade board:

- **The CPU is ARM64** (`arm64-v8a`). The board's code is portable C++;
  what could differ from the PC is floating point (a compiler may fuse a
  multiply and an add into one instruction, rounding once instead of
  twice), shifts by large counts, and whether a plain `char` is signed (on
  ARM64 it is not). Any of those would change a game that is run
  instruction by instruction.
- **The C library is Bionic**, not glibc; the minimum Android version
  decides which functions the NDK's stubs provide.
- **Programs started from `adb shell`** run as the shell user, may live in
  `/data/local/tmp`, and read and write files there: enough to run
  `cab603_headless` as on the PC, with no app at all.
- **The GPU's Vulkan may be old.** The test phone, a Pixel 3 (Adreno 630),
  offers **Vulkan 1.1**: no dynamic rendering (core in 1.3, which lets a
  program draw into images without making render pass and framebuffer
  objects first) and no synchronization2. Many phones and Android handhelds
  of its age are the same.
- **A phone's GPU is a tiler**: it draws the screen in small bins held on
  the chip, so its cost grows with the pixels and with how many targets
  each pixel writes.

## How we found it out

1. **The tools.** The SDK's own manager installed the NDK and the platform
   (`sdkmanager --install "ndk;30.0.16248370" "platforms;android-32"`, run
   under JDK 17: newer JDKs are not supported by the SDK tools). The NDK's
   `aarch64-linux-android31-clang++` was checked to make an ARM64 position
   independent executable.
2. **The phone** answered `adb shell getprop ro.build.version.sdk` with 34
   (Android 14) and `ro.product.cpu.abi` with `arm64-v8a`.
3. **A first build** needed API 33: our renderer called
   `vkCmdBeginRendering` directly, and the NDK's `libvulkan.so` stub has
   that name only from API 33. Everything else built under Bionic as it
   was (the memory lines' `mallinfo2` was already glibc only; on Android
   the heap figures print -1).
4. **Exactness**, in three steps against the laptop, each the same check as
   on the PC ([3b](../3-cpu/3b-poll-skip.md), [4a](../4-recompiler/4a-blocks-to-mir.md)):
   the interpreter's run of 3000 frames, its file of program counters and
   its RAM compared byte for byte with the laptop's; the recompiler checked
   block by block against the interpreter; the recompiler's whole runs
   (and one across a power on) against the interpreter's. All equal: none
   of rounding, shifts or `char` differs, and MIR's ARM64 code generator
   needed no change.
5. **Speed**, from the `--mem-every` lines of a BEGINNER race, which carry
   `t` (seconds since the start): 600 frames are about 10.4 s of the
   arcade's time.
6. **The GPU.** `pm list features` gave `vulkan.version=4198400` (1.1:
   4198400 is 1 << 22 | 1 << 12) and `cmd gpu vkjson` the device's own
   answer: Adreno 630, API 1.1.128, `VK_KHR_create_renderpass2` but neither
   `VK_KHR_dynamic_rendering` nor `VK_KHR_synchronization2`. Our renderer
   skipped every GPU below 1.3. The maintainer chose to give it a 1.1 path
   rather than leave such phones out.
7. **The frame time** was measured with `M3_DRAW_REPEAT=N
   M3_DRAW_NO_READ=1` on one saved race frame (`--from-3d`): N pictures
   drawn back to back and read back once, so the figure is the GPU's time
   a picture; the line also gives the CPU's part.
8. **Vulkan's validation layer** (the Khronos layer, Arch's
   `vulkan-validation-layers`) was run on the laptop over races on both
   paths, headless and in the window.

## Our design and code

**The build** (`core/tools/build_android.sh`):

- CMake with the NDK's toolchain file, `arm64-v8a`, API level **31**
  (Android 12), into `build-android/`. The option `D2_HEADLESS_ONLY=ON`
  builds only `cab603_headless`, without SDL; `--app` builds the app
  instead ([14b](14b-app.md)).
- The NDK's version is pinned in the script; another one beside it is
  ignored, and a CI runner's own NDK is used only when the pinned one is
  missing.
- `-ffp-contract=off` for the whole project (`CMakeLists.txt`): no fused
  multiply-adds on any compiler or CPU, so the game's floats round as on
  the PC.
- The 1.3 calls are no longer linked: `vkCmdBeginRendering` /
  `vkCmdEndRendering` are looked up with `vkGetDeviceProcAddr`, and only
  on a 1.3 GPU. That is what lets API 31 link.
- Since 2026-12-20 nothing of Vulkan is linked at all: volk loads every
  function at start, from the system's loader or from a
  `vkGetInstanceProcAddr` handed to it (`VkRenderer::use_loader`), the
  way in for custom GPU drivers on Adreno and Mali phones (issue #3):
  Settings > Display > GPU driver installs a driver zip into the app's
  internal files and, from the next start, opens it with libadrenotools
  and hands its `vkGetInstanceProcAddr` to volk
  (`core/src/core/platform/gpu_driver.cpp`). Opened directly instead (`dlopen`),
  Turnip stops at `library "libcutils.so" not found`: an app's linker
  namespace reaches only the NDK's public libraries, and drivers built
  for Android need more. libadrenotools gets around that: it loads the
  system's `libvulkan` in a namespace of its own, linked to the system's
  libraries, and hooks the moment it opens its `vulkan.*` driver module,
  so ours is opened in its place. Nothing in that is Qualcomm's, so Mali
  phones (PanVK builds for their own kernel driver) go the same way.

**Running it on a phone**: the program, the player's `data/<set>/` (made
by the import on the PC: it goes only from the PC to the phone, both the
player's) and a SINGLE EEPROM are pushed to `/data/local/tmp/<folder>/`,
and the program is run there from `adb shell` with the same arguments as on
the PC. Results come back with `adb pull` and are compared with `cmp`.

**Two ways to draw** (`core/src/core/video/vk_renderer.cpp`, `core/src/core/video/vk_passes.cpp`):

- **Choosing a GPU**: one of Vulkan 1.1 at least is taken; among GPUs of
  one kind a 1.3 one is preferred. Below 1.3, or with `M3_VK11=1` (for
  testing on a PC), `rp_path` is set: the **render pass path**. The start
  line then says `(Vulkan 1.1: render passes)`.
- **The drawing code does not know which path it is on.** It fills the 1.3
  descriptions (`VkRenderingInfo` for a pass, `VkPipelineRenderingCreateInfo`
  for a pipeline) and calls three of our functions: `begin_rendering`,
  `end_rendering` and `pipeline_target`. On the 1.3 path they hand the
  descriptions to Vulkan. On the 1.1 path they make, and keep, a **render
  pass** for the attachments' formats, sample count, load and store ops
  and layouts, and a **framebuffer** for the image views; framebuffers are
  dropped with the targets they name.
- A pipeline is given a render pass of the same formats and samples: a
  *compatible* one, which is all Vulkan asks (load ops and layouts do not
  count). A multisampled pass resolves into single-sample targets, as
  every multisampled pass of ours does.
- **Layouts**: each attachment keeps one layout from start to end of a
  render pass (its initial and final layout are the same). The barriers
  round the passes do the transitions and order one pass's stores before
  the next one's loads, exactly as with dynamic rendering, so no subpass
  dependencies are needed.
- **What 1.1 lacks, avoided on both paths**: the depth layout is
  `DEPTH_STENCIL_ATTACHMENT_OPTIMAL` (the depth-only layout is 1.2);
  synchronization2 was never used (classic barriers throughout); the
  shaders are built for `vulkan1.1` (SPIR-V 1.3). The 1.3 features are
  asked for only on the 1.3 path.

**What the validation layer found** (both fixed):

- *The window*: one "render finished" semaphore was signalled every frame,
  while the swapchain could still be holding it from the last present. Now
  there is one per swapchain image; the "image acquired" semaphore stays
  single, as the frame's fence is waited on before the next acquire.
- *Headless*: the device enabled the swapchain extension though the
  instance had no surface extension. Now only when the instance was made
  for a window.
- *Left*: `layer.frag` writes its glow output also in passes with one
  colour target (`ShaderOutputNotConsumed`, a warning). Vulkan discards
  such writes; a second shader is not worth it.

### The files

| File | What |
|---|---|
| `core/tools/build_android.sh` | the NDK build: `cab603_headless`, or `--app` the APK |
| `CMakeLists.txt` | `D2_HEADLESS_ONLY`, `-ffp-contract=off` |
| `core/src/core/video/vk_renderer.cpp` | the GPU's choice, `rp_path`, the 1.3 calls looked up |
| `core/src/core/video/vk_passes.cpp` | the 1.1 path: render passes and framebuffers from the 1.3 descriptions |

## Try it

**Setting up.** On the PC, in a folder `try` beside `build/`, with the
game imported into `../data` (chapter [1b](../1-use/1b-import-and-play.md)),
a SINGLE EEPROM as `eeprom.bin` (chapter 1c's `s/eeprom.bin` after its
run is one; ours came from MAME's SINGLE save) and a phone plugged in with
USB debugging on (`adb devices` lists it):

```sh
ln -s ../data data
```

**The build, and the phone:**

```sh
../tools/build_android.sh 2>&1 | tail -1
file ../build-android/cab603_headless | cut -d, -f1-2
adb shell 'getprop ro.product.model; getprop ro.build.version.sdk; getprop ro.product.cpu.abi'
```

```text
[1/4] the program's version
../build-android/cab603_headless: ELF 64-bit LSB pie executable, ARM aarch64
Pixel 3
34
arm64-v8a
```

(Built before, so only the version step ran. The first build takes about
20 s on the laptop.)

**Onto the phone**: the program, the EEPROM and Power Edition's memories,
into a folder of the shell user's:

```sh
adb shell mkdir -p /data/local/tmp/try/data
adb push ../build-android/cab603_headless eeprom.bin /data/local/tmp/try/ | tail -1
adb push ../data/dayto2pe /data/local/tmp/try/data/ | tail -1
```

```text
2 files pushed, 0 skipped. 82.9 MB/s (29911544 bytes in 0.344s)
../data/dayto2pe/: 13 files pushed, 0 skipped. 107.9 MB/s (251592581 bytes in 2.223s)
```

**Exact on ARM64, 1: the interpreter.** The same 3000 frames on the phone
and on the PC, each from a new save folder; every slice's program counter
and the RAM at the end, compared:

```sh
P=1300:coin,1400:start,2900-3000:gas
adb shell "cd /data/local/tmp/try && rm -rf x && mkdir x && cp eeprom.bin x/ && M3_NO_JIT=1 M3_PC_FILE=x/pc.bin ./cab603_headless --frames 3000 --pc-hist 0 --dump-ram x/ram.bin --out x --save x --no-sound --press $P 2>&1 | grep -o '^3000 frames in [0-9.]* s'"
rm -rf x && mkdir x && cp eeprom.bin x/ && M3_NO_JIT=1 M3_PC_FILE=x/pc.bin ../build/cab603_headless --frames 3000 --pc-hist 0 --dump-ram x/ram.bin --out x --save x --no-sound --press $P 2>&1 | grep -o '^3000 frames in [0-9.]* s'
adb pull -q /data/local/tmp/try/x/pc.bin phone-pc.bin; adb pull -q /data/local/tmp/try/x/ram.bin phone-ram.bin
cmp phone-pc.bin x/pc.bin && cmp phone-ram.bin x/ram.bin && echo "the phone's run is the PC's, byte for byte"
```

```text
3000 frames in 39.3 s
3000 frames in 22.5 s
the phone's run is the PC's, byte for byte
```

The phone first, then the laptop: 10 MB of program counters and 8 MB of
RAM, the same.

**2: the recompiler, block by block** against the interpreter (each block
run both ways from the same state, the results compared):

```sh
adb shell "cd /data/local/tmp/try && mkdir -p y && cp eeprom.bin y/ && M3_JIT_CHECK=1 M3_NO_JIT_CACHE=1 ./cab603_headless --frames 600 --out y --save y --no-sound --press 1300:coin 2>&1 | grep -o 'checked [0-9]*, failed [0-9]*'"
```

```text
checked 8648, failed 0
```

**3: whole runs**, the recompiler's against the interpreter's, as
`core/tools/dev/jit_exact.sh` does on the PC; then across a power on at frame
1500:

```sh
cat > jx.sh <<'E'
# the recompiler's whole run against the interpreter's (core/tools/dev/jit_exact.sh's)
F=${1:-3000}
R='700:coin,800:start,1000-1010:gas,1300-1310:gas,1500-1510:gas,1700-4200:gas'
for m in jit nojit; do rm -rf x_$m; mkdir x_$m; cp eeprom.bin x_$m/; done
M3_PC_FILE=x_jit/pc.bin ./cab603_headless --frames $F --out x_jit --save x_jit --no-sound --press $R --pc-hist 0 --dump-ram x_jit/ram.bin > x_jit/log.txt 2>&1
M3_NO_JIT=1 M3_PC_FILE=x_nojit/pc.bin ./cab603_headless --frames $F --out x_nojit --save x_nojit --no-sound --press $R --pc-hist 0 --dump-ram x_nojit/ram.bin > x_nojit/log.txt 2>&1
grep -E '^recompiler|^poll' x_jit/log.txt | cut -d';' -f1
cmp x_jit/pc.bin x_nojit/pc.bin && cmp x_jit/ram.bin x_nojit/ram.bin && echo "EXACT ($F frames)"
E
adb push jx.sh /data/local/tmp/try/ > /dev/null
adb shell "cd /data/local/tmp/try && sh jx.sh 3000 && M3_REBOOT_AT=1500 sh jx.sh 3200"
```

```text
recompiler: 81.2% of the instructions run translated
poll loops skipped: 78.8% of the CPU's cycles
EXACT (3000 frames)
recompiler: 99.5% of the instructions run translated
poll loops skipped: 81.4% of the CPU's cycles
EXACT (3200 frames)
```

The first run compiled its blocks as it went (81% translated); the second
found them kept in `cache/`.

**Speed**: a BEGINNER race with the recompiler, with the sound board and
without; each line is the frame, the seconds since the start and the
megabytes resident:

```sh
cat > sp.sh <<'E'
# a BEGINNER race, the recompiler (its cache warm from jx.sh): frame, seconds, MB resident
P=1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-6600:gas
for snd in "" --no-sound; do
  rm -rf r; mkdir r; cp eeprom.bin r/
  echo "sound: ${snd:-on}"
  ./cab603_headless --frames 6600 --mem-every 600 --out r --save r $snd --press $P 2>&1 | grep '^mem' | awk '{print $2, $4, $6}' | tail -3
done
E
adb push sp.sh /data/local/tmp/try/ > /dev/null
adb shell "cd /data/local/tmp/try && sh sp.sh"
```

```text
sound: on
5400 39.41 260.5
6000 47.13 264.2
6600 54.77 266.6
sound: --no-sound
5400 40.73 218.9
6000 46.36 218.9
6600 52.04 218.9
```

600 frames are 10.4 s of the arcade's time. Here the race took 7.7 s per
600 frames with sound (135% of real time) and 5.7 s without (182%). The
phone was warm from the runs before. Cold, the same race with sound took
5.9 s (176%): the sound board has its own thread now, so it costs the game
thread little, and **the phone's warmth** decides the rest
([14c](14c-speed-and-heat.md)). On 2026-12-11, before the speed work, it
was 95% with sound and 124% without. About 220-270 MB resident.

**The GPU**: what Android says, then the driver's own answer:

```sh
adb shell 'pm list features | grep vulkan.version'
adb shell cmd gpu vkjson > vk.json
python3 - <<'E'
import json
d = json.load(open('vk.json'))['devices'][0]
a = int(d['properties']['apiVersion'])
print(d['properties']['deviceName'], f'Vulkan {a >> 22}.{(a >> 12) & 0x3ff}.{a & 0xfff}')
ext = {e['extensionName'] for e in d['extensions']}
for n in ('VK_KHR_dynamic_rendering', 'VK_KHR_synchronization2', 'VK_KHR_create_renderpass2'):
    print(' ', n, 'yes' if n in ext else 'no')
E
```

```text
feature:android.hardware.vulkan.version=4198400
Adreno (TM) 630 Vulkan 1.1.128
  VK_KHR_dynamic_rendering no
  VK_KHR_synchronization2 no
  VK_KHR_create_renderpass2 yes
```

**The two paths draw the same**: on the PC, a race with 4x MSAA and bloom,
once with dynamic rendering and once with `M3_VK11=1`, a picture every 600
frames:

```sh
P=1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-4200:gas
for v in 0 1; do
  mkdir -p s$v && cp eeprom.bin s$v/
  M3_VK11=$v M3_MSAA=4 ../build/cab603_headless --frames 4200 --shot-every 600 --gpu 992x768 --out vk$v --save s$v --no-sound --press $P 2>&1 | grep '^GPU'
done
for f in vk1/*.png; do echo "$(basename $f): $(magick compare -metric AE $f vk0/$(basename $f) null: 2>&1) pixels differ"; done
```

```text
GPU: Intel(R) HD Graphics 620 (KBL GT2), shots 992x768
GPU: Intel(R) HD Graphics 620 (KBL GT2) (Vulkan 1.1: render passes), shots 992x768
f00600.png: 0 (0) pixels differ
f01200.png: 0 (0) pixels differ
f01800.png: 0 (0) pixels differ
f02400.png: 0 (0) pixels differ
f03000.png: 0 (0) pixels differ
f03600.png: 0 (0) pixels differ
f04200.png: 0 (0) pixels differ
```

**Vulkan's own checks** (the Khronos validation layer, installed on the
PC) over a race on each path:

```sh
P=1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-3600:gas
for v in 0 1; do
  rm -rf val$v; mkdir -p val$v && cp eeprom.bin val$v/
  VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation M3_VK11=$v M3_MSAA=4 ../build/cab603_headless --frames 3600 --shot-every 1200 --gpu 992x768 --out val$v --save val$v --no-sound --press $P > val$v.log 2>&1
  echo "M3_VK11=$v: $(grep -c 'Validation Error' val$v.log) errors"; grep -o 'Validation Warning: \[ [^]]* \]' val$v.log | sort | uniq -c
done
```

```text
M3_VK11=0: 0 errors
      3 Validation Warning: [ Undefined-Value-ShaderOutputNotConsumed-DynamicRendering ]
M3_VK11=1: 0 errors
      7 Validation Warning: [ Undefined-Value-ShaderOutputNotConsumed ]
```

Only the glow output left unread, the one warning we keep.

**The phone's time a picture**: one race frame saved on the PC, then
drawn 20 times over on the phone at each size, with and without 4x MSAA
and bloom (the 3D's figure is the GPU's; "the CPU's part" is our code's
share):

```sh
P=1300:coin,1400:start,1500-1560:start,2200-2260:start,2900-4200:gas
mkdir -p pic && cp eeprom.bin pic/
../build/cab603_headless --frames 4200 --shot 4200 --gpu 496x384 --dump-3d --out pic --save pic --no-sound --press $P > /dev/null 2>&1
cp pic/f04200.pic .
cat > ft.sh <<'E'
# the GPU's time a picture of one race frame, by size, MSAA and bloom
for s in 2160x1080 1280x720 960x540; do
  for m in "4 --bloom" "1 --bloom" "1 --no-bloom"; do set -- $m
    echo "$s msaa $1 $2: $(M3_MSAA=$1 M3_DRAW_REPEAT=20 M3_DRAW_NO_READ=1 ./cab603_headless --from-3d f04200.pic --gpu $s --wide $2 --out o 2>&1 | grep 'a picture' | sed 's/.*draw: //; s/ (.*)//')"
  done
done
E
adb push ft.sh f04200.pic /data/local/tmp/try/ > /dev/null
adb shell "cd /data/local/tmp/try && sh ft.sh"
```

```text
2160x1080 msaa 4 --bloom: 124.48 ms a picture; the CPU's part 9.68 ms
2160x1080 msaa 1 --bloom: 70.76 ms a picture; the CPU's part 8.85 ms
2160x1080 msaa 1 --no-bloom: 61.76 ms a picture; the CPU's part 8.14 ms
1280x720 msaa 4 --bloom: 66.94 ms a picture; the CPU's part 8.97 ms
1280x720 msaa 1 --bloom: 38.34 ms a picture; the CPU's part 8.19 ms
1280x720 msaa 1 --no-bloom: 33.74 ms a picture; the CPU's part 7.49 ms
960x540 msaa 4 --bloom: 48.51 ms a picture; the CPU's part 8.81 ms
960x540 msaa 1 --bloom: 27.86 ms a picture; the CPU's part 7.38 ms
960x540 msaa 1 --no-bloom: 59.11 ms a picture; the CPU's part 12.16 ms
```

The phone is held back by its GPU, mostly by pixels: 2160 by 1080 costs
about twice 720p. 4x MSAA nearly doubles every size; bloom adds 10-15%.
The last line is not bloom making things faster. The phone's clocks sit
at one of two levels, the same one each time for a given setting, and
this one lands on the slow one (see What went wrong). The laptop (HD 620), the same frame: 1920x1080
28 ms full, 17 ms plain; 960x540 11 ms and 7 ms. At 1080p plain,
`M3_TEX_FILTER=0` (the arcade's own texture filter) took the phone from
56 to 42 ms.

**The same under Turnip** (a custom driver, `vulkan.ad07xx.so` from a
driver zip, pushed beside the program): `M3_VK_DRIVER` opens it in place
of the phone's driver. Each line runs with the phone's driver, then with
Turnip at once, so both land on the same clocks:

```sh
cat > ft2.sh <<'E'
for s in 2160x1080 1280x720 960x540; do
  for m in "4 --bloom" "1 --bloom" "1 --no-bloom"; do set -- $m
    for d in sys tu; do
      if [ $d = tu ]; then export M3_VK_DRIVER=./vulkan.ad07xx.so; else unset M3_VK_DRIVER; fi
      echo "$s msaa $1 $2 $d: $(M3_MSAA=$1 M3_DRAW_REPEAT=20 M3_DRAW_NO_READ=1 ./cab603_headless --from-3d f04200.pic --gpu $s --wide $2 --out o 2>&1 | grep 'a picture' | sed 's/.*draw: //; s/ (.*)//')"
    done
  done
done
E
adb push ft2.sh /data/local/tmp/try/ > /dev/null
adb shell "cd /data/local/tmp/try && sh ft2.sh"
```

```text
2160x1080 msaa 4 --bloom sys: 124.90 ms a picture; the CPU's part 9.54 ms
2160x1080 msaa 4 --bloom tu: 66.40 ms a picture; the CPU's part 8.93 ms
2160x1080 msaa 1 --bloom sys: 70.58 ms a picture; the CPU's part 8.99 ms
2160x1080 msaa 1 --bloom tu: 40.95 ms a picture; the CPU's part 7.93 ms
...
1280x720 msaa 1 --bloom sys: 38.60 ms a picture; the CPU's part 8.32 ms
1280x720 msaa 1 --bloom tu: 56.00 ms a picture; the CPU's part 12.98 ms
...
960x540 msaa 1 --no-bloom sys: 58.98 ms a picture; the CPU's part 11.90 ms
960x540 msaa 1 --no-bloom tu: 33.95 ms a picture; the CPU's part 10.05 ms
```

On the heavy lines (4x MSAA, or the phone's full size) Turnip draws the
frame in little more than half the time, every run. The light lines go
either way, and the same way each time they are run: the slow run is the
one whose "CPU's part" rose to 10-13 ms, the sign of the phone choosing a
lower clock level for that load. The clocks cannot be held without root,
so on light settings the governor, not the driver, decides.

## What went wrong

!!! example "The NDK's stub and Vulkan 1.3"
    The first phone build needed Android 13 (API 33), only because the
    renderer called `vkCmdBeginRendering` directly and the NDK's stub
    `libvulkan.so` has that name from API 33 on. Looked up at run time on
    1.3 GPUs only, it links at API 31.

!!! example "Numbers out of range"
    On the phone, c2mir printed `warning -- number N is out of range` for
    plain constants (`0`, `4u`) while compiling blocks; never on the PC.
    c2mir reads `errno` after `strtoull`, but allocating the number's node
    in between can leave `errno` set under Bionic. The number was already
    parsed and used, and the exactness checks pass: noise on stderr only.
    It still shows (15 lines in a 3000-frame run's log).

!!! example "Counters after a power on"
    In the first runs across a power on (`M3_REBOOT_AT`), the summary said
    "0.0% translated" and "poll loops skipped 147.7%", on the PC as on the
    phone: the counters' bookkeeping across the power on. Now they are right
    (99.5% and 81.4% above).

!!! example "A save folder used twice"
    Run again for this chapter in a folder made with `mkdir -p x`, the
    phone's run differed from the laptop's at byte 213873 of the program
    counters. The phone's `x/` still held the last run's `backup.bin`, the
    board's battery-backed RAM, so its game started from another state.
    Each exact run needs a new save folder: `rm -rf x` first.

!!! example "The phone's two speeds"
    At 960 by 540 without bloom the phone took 59-60 ms a picture, every
    time; with bloom, 28 ms. Bloom does not make the drawing faster:
    `M3_LOG_GPU_TIME=1` showed the GPU's own time doubled too (19.5 to
    45 ms), and so did the CPU's part (7.5 to 12 ms). The phone's clocks
    settle at one of two levels, and nearby sizes fell on either at
    random (1024x576 fast without bloom, 864x486 slow with it). A figure
    from one size is checked against its neighbours before it is believed.

!!! example "M3_VK11=0 turned the 1.1 path on"
    The switch was first read as "set or not", so `M3_VK11=0` chose the
    1.1 path. Now `0` means off.

!!! example "Bloom with multisampling on a tiler"
    On the Pixel 3, bloom with 4x MSAA costs far more than either alone.
    The guess (not measured) is the tiler's on-chip memory: two
    multisampled colour targets and depth make many more bins. The app's
    defaults on a phone leave both off ([14b](14b-app.md)).

## Where the detail is

TECHNICAL.md 17 "Android": "Setup: the tools on the development machine",
"Setup: the phone", "Phase 1: the build for the phone", "Phase 1: the
board is exact on ARM64", "Phase 1: speed on the Pixel 3", "Phase 1: the
Pixel 3's Vulkan is 1.1", "Phase 2: the Vulkan 1.1 path", "Phase 2: the
Pixel 3's frame time", "The Vulkan validation layer's findings";
`docs/ANDROID.md` (the plan); `core/tools/build_android.sh`,
`core/src/core/video/vk_passes.cpp`, `core/src/core/video/vk_renderer.cpp`.
